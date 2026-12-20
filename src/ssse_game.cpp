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
#include "RE/V/Variable.h"
#include "RE/V/VirtualMachine.h"

#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace
{
	constexpr const char*   kQuestEditorId = "X2357SSSE_MarketQuest";
	constexpr const char*   kPluginFile = "x2357ssse.esm";
	constexpr std::uint32_t kQuestLocalId = 0x833;
	constexpr const char*   kMarketScript = "X2357SSSE_Market";
	constexpr const char*   kPhoneScript = "X2357SSSE_Phone";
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
				return [lines = std::move(lines)](Mammon::SsseMarket& m) { m.OnSnapshot(lines); };
			});
		}

		bool AskName(int a_stable) override
		{
			const Args args = [a_stable](RE::BSScrapArray<RE::BSScript::Variable>& a) {
				a.resize(1);
				a[0] = std::int32_t(a_stable);
				return true;
			};
			return Call(kPhoneScript, "NameFor", args, [a_stable](const RE::BSScript::Variable& v) -> Answer {
				std::string name = v.is<RE::BSFixedString>() ? std::string(RE::BSScript::get<RE::BSFixedString>(v).c_str()) : std::string();
				return [a_stable, name = std::move(name)](Mammon::SsseMarket& m) { m.OnName(a_stable, name); };
			});
		}

		bool AskHistory(int a_index, int a_stable, History a_kind, int a_count) override
		{
			const bool intraday = a_kind == History::kIntraday;
			const Args args = [a_index, a_count, intraday](RE::BSScrapArray<RE::BSScript::Variable>& a) {
				a.resize(intraday ? 1 : 3);
				a[0] = std::int32_t(a_index);
				if (!intraday) {
					a[1] = std::int32_t(a_count);
					a[2] = std::int32_t(1);
				}
				return true;
			};
			return Call(kMarketScript, intraday ? "GetIntradayPath" : "GetSessionCloses", args, [a_stable, a_kind, a_count](const RE::BSScript::Variable& v) -> Answer {
				auto values = Floats(v);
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
				REX::INFO("SSSE: trade answer {}", code);
				return [a_stable, a_qty, code](Mammon::SsseMarket& m) { m.OnTrade(a_stable, a_qty, code); };
			});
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
					if (!m_warned) REX::WARN("SSSE: the market quest has no script handle yet");
					m_warned = true;
					return false;
				}
				const RE::BSFixedString                                  script(a_script), function(a_function);
				RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb(new Callback(m_inbox, std::move(a_handler)));
				const bool ok = vm->DispatchMethodCall(handle, script, function, a_args, cb, 0);
				if (!ok && !m_warned) {
					REX::WARN("SSSE: {}.{}() was refused", a_script, a_function);
					m_warned = true;
				}
				return ok;
			} catch (...) {
				return false;
			}
		}

		RE::TESForm*           m_quest;
		std::shared_ptr<Inbox> m_inbox;
		bool                   m_warned = false;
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
