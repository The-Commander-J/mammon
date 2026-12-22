// The game side of the Settled Systems Stock Exchange bridge: finds the mod's market quest and calls its Papyrus
// functions (X2357SSSE_Market, X2357SSSE_Phone). The VM answers on its own thread; the answers wait in an inbox until
// the app takes them (SsseBridge::Drain, under the app's lock).

#include "ssse_game.h"

#include "SFSE/SFSE.h"

#include "RE/Starfield.h"
#include "RE/A/Array.h"
#include "RE/G/GameVM.h"
#include "RE/I/IObjectHandlePolicy.h"
#include "RE/I/IStackCallbackSaveInterface.h"
#include "RE/I/IVirtualMachine.h"
#include "RE/O/Object.h"
#include "RE/S/Struct.h"
#include "RE/T/TESDataHandler.h"
#include "RE/T/TESFile.h"
#include "RE/T/TESForm.h"
#include "RE/T/TESObjectMISC.h"
#include "RE/V/Variable.h"
#include "RE/V/VirtualMachine.h"

#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <string_view>
#include <string>
#include <vector>

namespace
{
	constexpr const char*   kQuestEditorId = "X2357SSSE_MarketQuest";
	constexpr const char*   kPluginFile = "x2357ssse.esm";
	constexpr std::uint32_t kQuestLocalId = 0x833;
	constexpr const char*   kMarketScript = "X2357SSSE_Market";
	constexpr const char*   kHeadlineScript = "X2357SSSE_Headlines";  // global Text(Int id, String subject)
	constexpr std::size_t   kFormTypeOffset = 0x2E;  // TESForm::formType (see the reader app)

	using Args = RE::BSTThreadScrapFunction<bool(RE::BSScrapArray<RE::BSScript::Variable>&)>;
	using Answer = std::function<void(Mammon::SsseMarket&)>;

	struct Inbox
	{
		std::mutex          lock;
		std::vector<Answer> answers;

		void Push(Answer a_answer)
		{
			std::lock_guard lk(lock);
			answers.push_back(std::move(a_answer));
		}
	};

	std::vector<std::string> Strings(const RE::BSScript::Variable& a_var)
	{
		std::vector<std::string> out;
		if (!a_var.is<RE::BSScript::Array>()) return out;
		const auto arr = RE::BSScript::get<RE::BSScript::Array>(a_var);
		if (!arr) return out;
		for (std::uint32_t i = 0; i < arr->size(); ++i) {
			const auto& v = (*arr)[i];
			out.push_back(v.is<RE::BSFixedString>() ? std::string(RE::BSScript::get<RE::BSFixedString>(v).c_str()) : std::string());
		}
		return out;
	}

	std::vector<double> Floats(const RE::BSScript::Variable& a_var)
	{
		std::vector<double> out;
		if (!a_var.is<RE::BSScript::Array>()) return out;
		const auto arr = RE::BSScript::get<RE::BSScript::Array>(a_var);
		if (!arr) return out;
		for (std::uint32_t i = 0; i < arr->size(); ++i) {
			const auto& v = (*arr)[i];
			if (v.is<float>()) out.push_back(double(RE::BSScript::get<float>(v)));
			else if (v.is<std::int32_t>()) out.push_back(double(RE::BSScript::get<std::int32_t>(v)));
		}
		return out;
	}

	// hands the VM's answer to a function that turns it into an inbox entry
	class Callback : public RE::BSScript::IStackCallbackFunctor
	{
	public:
		using Handler = std::function<Answer(const RE::BSScript::Variable&)>;
		Callback(std::shared_ptr<Inbox> a_inbox, Handler a_handler) : m_inbox(std::move(a_inbox)), m_handler(std::move(a_handler)) {}
		void CallQueued() override {}
		void CallCanceled() override
		{
			REX::WARN("SSSE: a call was canceled by the game");
			// no answer will come: say so, with an empty one
			if (m_inbox && m_handler) m_inbox->Push(m_handler(RE::BSScript::Variable{}));
			m_handler = nullptr;
		}
		void StartMultiDispatch() override {}
		void EndMultiDispatch() override {}
		void operator()(RE::BSScript::Variable a_result) override
		{
			if (!m_inbox || !m_handler) return;
			try {
				m_inbox->Push(m_handler(a_result));
			} catch (...) {
				m_inbox->Push(m_handler(RE::BSScript::Variable{}));
			}
			m_handler = nullptr;
		}

	private:
		std::shared_ptr<Inbox> m_inbox;
		Handler                m_handler;
	};

	// the name of a company form the market hands out (GetCompany): its display name, else its editor id without
	// the mod's prefix
	std::string CompanyName(const RE::BSScript::Variable& a_var)
	{
		if (!a_var.is<RE::BSScript::Object>()) return {};
		const auto obj = RE::BSScript::get<RE::BSScript::Object>(a_var);
		if (!obj) return {};
		// a form's script handle carries its form id in the low 32 bits
		const auto form = RE::TESForm::LookupByID(std::uint32_t(obj->handle & 0xFFFFFFFFull));
		if (!form) return {};
		if (const auto misc = form->As<RE::TESObjectMISC>()) {
			const char* n = static_cast<const RE::TESFullName*>(misc)->GetFullName();
			if (n && *n) return n;
		}
		std::string e = form->GetFormEditorID() ? form->GetFormEditorID() : "";
		constexpr std::string_view kPrefix = "X2357SSSE_Co_";
		if (e.rfind(kPrefix, 0) == 0) e = e.substr(kPrefix.size());
		return e;
	}

	std::uint8_t FormTypeOf(const RE::TESForm* a_form) { return a_form ? reinterpret_cast<const std::uint8_t*>(a_form)[kFormTypeOffset] : 0; }

	// the form id of a record of the mod's plugin, as loaded in this game (full, medium or small master)
	RE::TESForm* LookupInPlugin(const char* a_file, std::uint32_t a_local)
	{
		const auto dh = RE::TESDataHandler::GetSingleton();
		if (!dh) return nullptr;
		const auto& files = dh->compiledFileCollection;
		for (const auto* f : files.files)
			if (f && _stricmp(f->fileName, a_file) == 0) return RE::TESForm::LookupByID((std::uint32_t(f->compileIndex) << 24) | (a_local & 0xFFFFFF));
		for (const auto* f : files.mediumFiles)
			if (f && _stricmp(f->fileName, a_file) == 0)
				return RE::TESForm::LookupByID(0xFD000000u | (std::uint32_t(f->fileIndex.mediumIndex) << 16) | (a_local & 0xFFFF));
		for (const auto* f : files.smallFiles)
			if (f && _stricmp(f->fileName, a_file) == 0)
				return RE::TESForm::LookupByID(0xFE000000u | (std::uint32_t(f->fileIndex.smallIndex) << 12) | (a_local & 0xFFF));
		return nullptr;
	}

	RE::TESForm* FindQuest()
	{
		RE::TESForm* form = nullptr;
		try {
			form = RE::TESForm::LookupByEditorID(kQuestEditorId);
		} catch (...) {
			form = nullptr;
		}
		if (!form) {
			try {
				form = LookupInPlugin(kPluginFile, kQuestLocalId);
			} catch (...) {
				form = nullptr;
			}
		}
		return form;
	}

	class GameBridge : public Mammon::SsseBridge
	{
	public:
		explicit GameBridge(RE::TESForm* a_quest) : m_quest(a_quest), m_inbox(std::make_shared<Inbox>()) {}

		bool AskSnapshot() override
		{
			const Args args = [](RE::BSScrapArray<RE::BSScript::Variable>& a) {
				a.resize(3);
				a[0] = 0.0f;   // no debug numbers
				a[1] = 24.0f;  // day length in hours (the mod's own page sends the planet's)
				a[2] = 1.0f;   // epoch: comes back in the header
				return true;
			};
			return Call(kMarketScript, "GetDisplaySnapshot", args, [](const RE::BSScript::Variable& v) -> Answer {
				auto lines = Strings(v);
				static int logged = 0;
				if (logged < 2) {
					++logged;
					REX::INFO("SSSE: snapshot with {} lines", lines.size());
				}
				return [lines = std::move(lines)](Mammon::SsseMarket& m) { m.OnSnapshot(lines); };
			});
		}

		bool AskName(int a_index, int a_stable) override
		{
			const Args args = [a_index](RE::BSScrapArray<RE::BSScript::Variable>& a) {
				a.resize(1);
				a[0] = std::int32_t(a_index);
				return true;
			};
			return Call(kMarketScript, "GetCompany", args, [a_stable](const RE::BSScript::Variable& v) -> Answer {
				std::string name = CompanyName(v);
				static int logged = 0;
				if (logged < 3) {
					++logged;
					REX::INFO("SSSE: company {} is \"{}\"", a_stable, name);
				}
				return [a_stable, name = std::move(name)](Mammon::SsseMarket& m) { m.OnName(a_stable, name); };
			});
		}

		bool AskHistory(int a_index, int a_stable, History a_kind, int a_count) override
		{
			const int  argc = a_kind == History::kIntraday ? 1 : a_kind == History::kCandles ? 2 : 3;
			const Args args = [a_index, a_count, argc](RE::BSScrapArray<RE::BSScript::Variable>& a) {
				a.resize(std::uint32_t(argc));
				a[0] = std::int32_t(a_index);
				if (argc > 1) a[1] = std::int32_t(a_count);
				if (argc > 2) a[2] = std::int32_t(1);
				return true;
			};
			const char* fn = a_kind == History::kIntraday ? "GetIntradayPath" : a_kind == History::kCandles ? "GetSessionCandles" : "GetSessionCloses";
			return Call(kMarketScript, fn, args, [a_stable, a_kind, a_count](const RE::BSScript::Variable& v) -> Answer {
				auto       values = Floats(v);
				static int logged = 0;
				if (logged < 12) {
					++logged;
					if (a_kind == History::kIntraday) REX::INFO("SSSE: day chart of company {} with {} numbers", a_stable, values.size());
					else REX::INFO("SSSE: {} sessions of company {} asked, {} came", a_count, a_stable, values.size() / 4);
				}
				return [a_stable, a_kind, a_count, values = std::move(values)](Mammon::SsseMarket& m) { m.OnHistory(a_stable, a_kind, a_count, values); };
			});
		}

		bool AskTrade(int a_index, int a_stable, int a_qty) override
		{
			const int  qty = a_qty > 0 ? a_qty : -a_qty;
			const Args args = [a_index, qty](RE::BSScrapArray<RE::BSScript::Variable>& a) {
				a.resize(2);
				a[0] = std::int32_t(a_index);
				a[1] = std::int32_t(qty);
				return true;
			};
			REX::INFO("SSSE: {} {} x company {} (stable {})", a_qty > 0 ? "Buy" : "Sell", qty, a_index, a_stable);
			return Call(kMarketScript, a_qty > 0 ? "Buy" : "Sell", args, [a_stable, a_qty](const RE::BSScript::Variable& v) -> Answer {
				const int code = v.is<std::int32_t>() ? int(RE::BSScript::get<std::int32_t>(v)) : 0;
				REX::INFO("SSSE: trade answer {}{}", code, v.is<std::int32_t>() ? "" : " (no number: canceled or failed)");
				return [a_stable, a_qty, code](Mammon::SsseMarket& m) { m.OnTrade(a_stable, a_qty, code); };
			});
		}

		bool AskHeadline(int a_id, int a_target, const std::string& a_subject) override
		{
			try {
				const auto gameVM = RE::GameVM::GetSingleton();
				const auto vm = gameVM ? gameVM->GetVM() : nullptr;
				if (!vm) return false;
				const std::string subject = a_subject;
				const Args        args = [a_id, subject](RE::BSScrapArray<RE::BSScript::Variable>& a) {
                    a.resize(2);
                    a[0] = std::int32_t(a_id);
                    a[1] = RE::BSFixedString(subject.c_str());
                    return true;
				};
				RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb(new Callback(m_inbox, [a_id, a_target](const RE::BSScript::Variable& v) -> Answer {
					std::string text = v.is<RE::BSFixedString>() ? std::string(RE::BSScript::get<RE::BSFixedString>(v).c_str()) : std::string();
					static int  logged = 0;
					if (logged < 3) {
						++logged;
						REX::INFO("SSSE: headline {} is \"{}\"", a_id, text);
					}
					return [a_id, a_target, text = std::move(text)](Mammon::SsseMarket& m) { m.OnHeadline(a_id, a_target, text); };
				}));
				const bool ok = vm->DispatchStaticCall(RE::BSFixedString(kHeadlineScript), RE::BSFixedString("Text"), args, cb, 0);
				if (!ok) Warn("Text", std::string("SSSE: ") + kHeadlineScript + ".Text() was refused");
				else if (m_first.insert("Text").second) REX::INFO("SSSE: first {}.Text() sent", kHeadlineScript);
				return ok;
			} catch (...) {
				return false;
			}
		}

		void Drain(Mammon::SsseMarket& a_market) override
		{
			std::vector<Answer> answers;
			{
				std::lock_guard lk(m_inbox->lock);
				answers.swap(m_inbox->answers);
			}
			for (auto& a : answers) a(a_market);
		}

	private:
		bool Call(const char* a_script, const char* a_function, const Args& a_args, Callback::Handler a_handler)
		{
			try {
				const auto gameVM = RE::GameVM::GetSingleton();
				const auto vm = gameVM ? gameVM->GetVM() : nullptr;
				if (!vm || !m_quest) return false;
				auto&      policy = vm->GetObjectHandlePolicy();
				const auto handle = policy.GetHandleForObject(FormTypeOf(m_quest), m_quest);
				if (handle == policy.EmptyHandle()) {
					Warn("handle", "SSSE: the market quest has no script handle yet");
					return false;
				}
				const RE::BSFixedString                                  script(a_script), function(a_function);
				RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb(new Callback(m_inbox, std::move(a_handler)));
				const bool ok = vm->DispatchMethodCall(handle, script, function, a_args, cb, 0);
				if (!ok) Warn(a_function, std::string("SSSE: ") + a_script + "." + a_function + "() was refused");
				else if (m_first.insert(a_function).second) REX::INFO("SSSE: first {}.{}() sent", a_script, a_function);
				return ok;
			} catch (...) {
				return false;
			}
		}

		void Warn(const std::string& a_key, const std::string& a_text)
		{
			if (m_warned.insert(a_key).second) REX::WARN("{}", a_text);
		}

		RE::TESForm*           m_quest;
		std::shared_ptr<Inbox> m_inbox;
		std::set<std::string>  m_warned, m_first;
	};
}

std::unique_ptr<Mammon::Market> MakeSsseMarket()
{
	const auto quest = FindQuest();
	if (!quest) {
		REX::INFO("SSSE not found (no {}): demo market", kQuestEditorId);
		return nullptr;
	}
	REX::INFO("SSSE found: market quest {:08X}", quest->GetFormID());
	return std::make_unique<Mammon::SsseMarket>(std::make_unique<GameBridge>(quest));
}
