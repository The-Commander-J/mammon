// Mammon: the SFSE plugin. Gets the StarPhone Pro Max API (include/StarPhoneAPI.h), registers the app and connects
// the phone to the app core (src/core/app.h).
//
// Threads: the phone calls OnEvent on the game thread; the app sees one event at a time under g_lock.

#include "SFSE/SFSE.h"

#include "StarPhoneAPI.h"
#include "core/app.h"
#include "core/util.h"
#include "ssse_game.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string_view>

// kernel32 (no <windows.h>: CommonLibSF declares its own Windows types)
extern "C" __declspec(dllimport) unsigned short __stdcall GetUserDefaultUILanguage();

namespace
{
	constexpr const char* kPhoneIni = "Data\\SFSE\\Plugins\\PhoneTest.ini";

	const StarPhoneAPI* g_api = nullptr;
	int32_t             g_app = -1;
	std::mutex          g_lock;

	bool Has(std::size_t a_offset) { return g_api && g_api->size >= a_offset + sizeof(void*); }
#define HAS(fn) Has(offsetof(StarPhoneAPI, fn))

	class PhoneHost : public Mammon::Host
	{
	public:
		void SetPage(const std::string& a_json) override
		{
			if (g_api->SetPage(g_app, a_json.c_str()) != 0) REX::WARN("the phone refused a page (see PhoneTest.log)");
		}

		void SetImage(const std::string& a_name, const Mammon::Image* a_image) override
		{
			if (a_image && !a_image->Empty()) g_api->SetImage(g_app, a_name.c_str(), a_image->rgba.data(), a_image->w, a_image->h);
			else g_api->SetImage(g_app, a_name.c_str(), nullptr, 0, 0);
		}

		bool StoreGet(bool a_character, const std::string& a_key, std::string& a_value) override
		{
			const int32_t scope = a_character ? STARPHONE_STORE_CHARACTER : STARPHONE_STORE_GLOBAL;
			std::string   buf(4096, '\0');
			int32_t       n = g_api->StoreGet(g_app, scope, a_key.c_str(), buf.data(), uint32_t(buf.size()));
			if (n < 0) return false;
			if (std::size_t(n) >= buf.size()) {
				buf.assign(std::size_t(n) + 1, '\0');
				n = g_api->StoreGet(g_app, scope, a_key.c_str(), buf.data(), uint32_t(buf.size()));
				if (n < 0) return false;
			}
			a_value.assign(buf.c_str());
			return true;
		}

		void StoreSet(bool a_character, const std::string& a_key, const std::string* a_value) override
		{
			const int32_t scope = a_character ? STARPHONE_STORE_CHARACTER : STARPHONE_STORE_GLOBAL;
			if (g_api->StoreSet(g_app, scope, a_key.c_str(), a_value ? a_value->c_str() : nullptr) != 0)
				REX::WARN("could not save {} (no character loaded?)", a_key);
		}

		void SetWidget(const std::string& a_text) override
		{
			if (HAS(SetWidget)) g_api->SetWidget(g_app, a_text.c_str());
		}

		void Sound(const std::string& a_name) override { g_api->Sound(g_app, a_name.c_str()); }

		void Dialog(const std::string& a_tag, const std::string& a_title, const std::string& a_text, const std::string& a_b0, const std::string& a_b1) override
		{
			g_api->OpenDialog(g_app, a_tag.c_str(), a_title.c_str(), a_text.c_str(), a_b0.c_str(), a_b1.empty() ? nullptr : a_b1.c_str());
		}

		bool PreferGerman() override
		{
			if (HAS(LanguageCode)) {
				const char* code = g_api->LanguageCode();
				if (code && *code) return std::string_view(code) == "de";
			}
			return (GetUserDefaultUILanguage() & 0x3FF) == 0x07;  // LANG_GERMAN
		}

		double GameHours() override
		{
			char buf[64] = {};
			if (g_api->Query("game_hours", buf, sizeof(buf)) <= 0) return -1.0;
			char*        end = nullptr;
			const double v = std::strtod(buf, &end);
			return end == buf || !std::isfinite(v) || v < 0 ? -1.0 : v;
		}

		int64_t NowMs() override
		{
			return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
		}

		void SetTimer(const std::string& a_tag, int a_ms) override { g_api->SetTimer(g_app, a_tag.c_str(), uint32_t(std::max(0, a_ms)), 1); }

		void Log(const std::string& a_text) override { REX::INFO("{}", a_text); }

		std::unique_ptr<Mammon::Market> LiveMarket() override { return MakeSsseMarket(); }

		// The canvas page fills the phone's screen under the status bar. Its size follows PhoneTest.ini the way the
		// phone works it out (Ui::Render / StatusBar of StarPhone Pro Max): the 756 x 1332 texture, screen_rotate,
		// screen_aspect (visible height / width) and screen_inset_*. Read again at most every 2 seconds.
		void CanvasSize(int& a_w, int& a_h) override
		{
			const int64_t now = NowMs();
			if (m_cachedW > 0 && now - m_cachedAt < 2000) {
				a_w = m_cachedW, a_h = m_cachedH;
				return;
			}
			int   rotate = 0;
			float aspect = 1.0f, inset[4] = { 0, 0, 0, 0 };  // left, top, right, bottom
			if (const auto ini = Mammon::ReadFile(std::filesystem::path(kPhoneIni), 1u << 20)) {
				static constexpr const char* kInsets[4] = { "screen_inset_left=", "screen_inset_top=", "screen_inset_right=", "screen_inset_bottom=" };
				for (auto line : Mammon::Split(*ini, '\n')) {
					line = Mammon::Trim(line);
					if (line.rfind("screen_rotate=", 0) == 0) rotate = std::atoi(line.c_str() + 14);
					else if (line.rfind("screen_aspect=", 0) == 0) aspect = float(std::atof(line.c_str() + 14));
					for (int k = 0; k < 4; ++k) {
						const std::size_t n = std::strlen(kInsets[k]);
						if (line.rfind(kInsets[k], 0) == 0) inset[k] = std::clamp(float(std::atof(line.c_str() + n)), 0.0f, 0.45f);
					}
				}
			}
			aspect = std::clamp(aspect, 0.2f, 5.0f);
			rotate = ((rotate % 360) + 360) % 360 / 90 * 90;
			const bool sideways = rotate == 90 || rotate == 270;
			const int  cw = sideways ? 1332 : 756;
			const int  ch = std::max(16, int(std::lround(float(cw) * aspect)));
			const int  ix = std::clamp(int(float(cw) * inset[0]), 0, cw - 16), iy = std::clamp(int(float(ch) * inset[1]), 0, ch - 16);
			const int  iw = std::max(16, cw - ix - int(float(cw) * inset[2])), ih = std::max(16, ch - iy - int(float(ch) * inset[3]));
			// the status bar: y = H * 0.018, text f = max(14, H * 0.04), its rule at y + f * 1.45, content from rule + 1
			const float H = float(ih);
			const int   statusBottom = int(H * 0.018f) + int(std::max(14.0f, H * 0.04f) * 1.45f) + 1;
			a_w = iw;
			a_h = std::max(16, ih - statusBottom);
			if (a_w != m_cachedW || a_h != m_cachedH) REX::INFO("canvas {} x {} (rotate {}, aspect {:.3f})", a_w, a_h, rotate, aspect);
			m_cachedW = a_w, m_cachedH = a_h, m_cachedAt = now;
		}

	private:
		int     m_cachedW = 0, m_cachedH = 0;
		int64_t m_cachedAt = 0;
	};

	PhoneHost*   g_host = nullptr;
	Mammon::App* g_mammon = nullptr;

	int32_t OnEvent(void*, const StarPhoneEvent* a_ev)
	{
		if (!a_ev || !g_mammon) return 0;
		Mammon::Event ev;
		ev.type = int(a_ev->type);
		ev.target = a_ev->target ? a_ev->target : "";
		ev.key = a_ev->key;
		ev.value = a_ev->value;
		if (a_ev->size >= offsetof(StarPhoneEvent, text) + sizeof(const char*) && a_ev->text) ev.text = a_ev->text;
		std::lock_guard lk(g_lock);
		return g_mammon->OnEvent(ev);
	}

	void OnMessage(SFSE::MessagingInterface::Message* a_msg)
	{
		if (!a_msg || a_msg->type != SFSE::MessagingInterface::kPostLoad) return;
		const auto phone = REX::W32::GetModuleHandleW(L"PhoneTest.dll");
		const auto get = phone ? reinterpret_cast<StarPhone_GetAPI_t>(REX::W32::GetProcAddress(phone, "StarPhone_GetAPI")) : nullptr;
		g_api = get ? get(STARPHONE_API_VERSION) : nullptr;
		if (!g_api || !HAS(Query)) {
			REX::WARN("StarPhone Pro Max not found (or too old): no stock exchange app");
			g_api = nullptr;
			return;
		}

		StarPhoneAppDesc d{};
		d.size = sizeof(d);
		d.id = Mammon::kAppId;
		d.name_zh = "Stocks";
		d.name_en = "Stocks";
		d.icon = 0xE9D2;  // AreaChart (Segoe Fluent Icons)
		d.drain = 0.08f;
		d.on_event = OnEvent;
		d.flags = STARPHONE_APP_HAS_SETTINGS;
		g_app = g_api->RegisterApp(&d);
		if (g_app < 0) {
			REX::ERROR("the phone did not add the app (too many apps?)");
			return;
		}
		if (HAS(SetName)) g_api->SetName(g_app, "de", "B\xC3\xB6rse");
		REX::INFO("registered with the phone as app {} (version {})", g_app, Mammon::kVersion);

		g_host = new PhoneHost();  // lives as long as the game
		std::lock_guard lk(g_lock);
		g_mammon = new Mammon::App(*g_host);
	}
}

SFSE_PLUGIN_LOAD(const SFSE::LoadInterface* a_sfse)
{
	SFSE::Init(a_sfse);
	if (const auto* msg = SFSE::GetMessagingInterface(); !msg || !msg->RegisterListener(OnMessage)) {
		REX::ERROR("could not register for SFSE messages");
	}
	return true;
}
