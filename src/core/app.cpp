#include "core/app.h"

#include "core/util.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>

namespace Mammon
{
	namespace
	{
		constexpr const char* kKeySettings = "settings";
		constexpr const char* kKeyDemo = "demo";
		constexpr const char* kKeyWatch = "watch";
		constexpr const char* kKeyWatchLive = "watch.ssse";
		constexpr const char* kKeyCacheLive = "cache.ssse";  // company names of the live market (the same for every character)
		constexpr int         kTimerMs = 2000;
		constexpr int         kTimerLiveMs = 500;
		constexpr int         kAnimMs = 90;  // frames while something moves (about 11 a second)  // a market in another mod answers in between: look for its answers often
		constexpr int64_t     kToastMs = 6000;

		std::string Format(const char* a_fmt, const std::string& a, const std::string& b = {}, const std::string& c = {})
		{
			// the texts use %s and %d; numbers arrive as text already
			std::string out;
			int         arg = 0;
			for (const char* p = a_fmt; *p; ++p) {
				if (p[0] == '%' && (p[1] == 's' || p[1] == 'd')) {
					out += arg == 0 ? a : arg == 1 ? b : c;
					++arg;
					++p;
				} else {
					out += *p;
				}
			}
			return out;
		}
	}

	// ---- settings ----

	std::string Settings::Save() const
	{
		char buf[128];
		std::snprintf(buf, sizeof(buf), "dark=%d;lang=%d;start=%d;ticker=%d;widget=%d;range=%d;candles=%d;logos=%d", dark ? 1 : 0,
			language, start, ticker ? 1 : 0, widget ? 1 : 0, range, candles ? 1 : 0, colorLogos ? 1 : 0);
		return buf;
	}

	void Settings::Load(const std::string& a_text)
	{
		for (const auto& part : Split(a_text, ';')) {
			const auto eq = part.find('=');
			if (eq == std::string::npos) continue;
			const auto key = part.substr(0, eq);
			const int  v = std::atoi(part.c_str() + eq + 1);
			if (key == "dark") dark = v != 0;
			else if (key == "lang") language = std::clamp(v, 0, 2);
			else if (key == "start") start = std::clamp(v, 0, 2);
			else if (key == "ticker") ticker = v != 0;
			else if (key == "widget") widget = v != 0;
			else if (key == "range") range = std::clamp(v, 0, 2);
			else if (key == "candles") candles = v != 0;
			else if (key == "logos") colorLogos = v != 0;
		}
	}

	// ---- app ----

	App::App(Host& a_host, std::unique_ptr<Market> a_market) :
		m_host(a_host),
		m_market(a_market ? std::move(a_market) : std::make_unique<DemoMarket>())
	{}

	Lang App::L() const
	{
		if (m_settings.language == 1) return { false };
		if (m_settings.language == 2) return { true };
		return { !m_host.PreferGerman() };
	}

	void App::LoadState()
	{
		std::string v;
		if (m_host.StoreGet(false, kKeySettings, v)) m_settings.Load(v);
		if (m_market->Demo())
			if (auto live = m_host.LiveMarket()) {
				m_market = std::move(live);
				m_host.Log("live market found: prices and portfolio come from it");
				if (m_host.StoreGet(false, kKeyCacheLive, v)) m_market->LoadCache(v);
				// the charts already walked, for the character played (each market keeps its own)
				m_market->SetStore([this](const std::string& k, std::string& o) { return m_host.StoreGet(true, k, o); },
					[this](const std::string& k, const std::string& o) { m_host.StoreSet(true, k, &o); });
				m_cacheSaved = m_market->Loaded();
			}
		const bool demo = m_market->Demo();
		if (demo) {
			m_market->Reset();
			if (m_host.StoreGet(true, kKeyDemo, v)) m_market->Load(v);
		}
		m_watch.clear();
		// the live market's companies arrive later: keep its keys as saved
		if (m_host.StoreGet(true, demo ? kKeyWatch : kKeyWatchLive, v))
			for (const auto& t : Split(v, ','))
				if (!t.empty() && (!demo || m_market->FindKey(t) >= 0)) m_watch.insert(t);
		m_tab = m_settings.start == 0 ? kTabDepot : m_settings.start == 1 ? kTabAll : kTabWatch;
		m_loaded = true;
		LoadDeals();
	}

	// ---- deals ----

	void App::LoadDeals()
	{
		std::string v;
		m_ledger = Ledger{};
		if (m_host.StoreGet(true, m_market->Demo() ? "deals.demo" : "deals.live", v)) m_ledger.Load(v);
		// compared with the portfolio only once the market sent fresh news (its last news may be of another moment)
		m_seenValid = false;
		m_syncAfter = m_market->Snapshots();
		m_pos = m_dealsOpen = false;
	}

	void App::SaveDeals()
	{
		const auto s = m_ledger.Save();
		m_host.StoreSet(true, m_market->Demo() ? "deals.demo" : "deals.live", &s);
	}

	void App::BookDeal(int a_company, int a_qty, double a_total, double a_fee)
	{
		const auto& cs = m_market->Companies();
		if (a_company < 0 || a_company >= int(cs.size()) || a_qty == 0) return;
		const auto& co = cs[std::size_t(a_company)];
		Deal        d;
		d.hours = m_market->Time();
		d.key = co.key, d.ticker = co.ticker, d.name = co.name;
		d.qty = a_qty;
		d.fee = a_fee;
		d.total = a_total;
		const int n = std::abs(a_qty);
		d.price = a_qty > 0 ? (a_total - a_fee) / double(n) : (a_total + a_fee) / double(n);
		d.source = Deal::kPhone;
		// the average cost before it (selling does not change the average)
		double avg = 0;
		if (const auto s = m_seen.find(co.key); m_seenValid && s != m_seen.end()) avg = s->second.cost;
		else if (const auto h = m_market->Holdings().find(a_company); h != m_market->Holdings().end()) avg = h->second.cost;
		else avg = m_ledger.Of(co.key).cost;
		if (a_qty < 0) d.result = (d.price - avg) * double(n) - a_fee;
		// the portfolio may have shown it before the answer came: that one was this order
		for (auto it = m_ledger.deals.rbegin(); it != m_ledger.deals.rend(); ++it)
			if (it->source == Deal::kTerminal && it->key == co.key && it->qty == a_qty && d.hours - it->hours < 1.0) {
				m_ledger.deals.erase(std::next(it).base());
				break;
			}
		m_ledger.Add(d);
		if (m_seenValid) {
			auto& s = m_seen[co.key];
			if (a_qty > 0) s.cost = (s.cost * double(s.qty) + d.price * double(a_qty)) / double(s.qty + a_qty);
			s.qty += a_qty;
			if (s.qty <= 0) m_seen.erase(co.key);
		}
		SaveDeals();
	}

	void App::SyncDeals()
	{
		const bool demo = m_market->Demo();
		if (!m_market->Loaded() || m_market->Companies().empty() || m_market->State() != MarketState::kReady) return;
		if (!demo && m_market->Snapshots() <= m_syncAfter) return;
		if (m_market->Waiting() && m_receipt.state == 0) return;  // an order on its way: wait for its answer
		const auto& cs = m_market->Companies();
		std::map<std::string, std::pair<int, Holding>> now;  // key -> (company, holding)
		for (const auto& [ci, h] : m_market->Holdings())
			if (ci >= 0 && ci < int(cs.size()) && h.qty > 0) now[cs[std::size_t(ci)].key] = { ci, h };
		bool changed = false;
		const double t = m_market->Time();
		if (!m_seenValid) {
			// a deal after now belongs to a later moment of this character
			changed = m_ledger.DropAfter(t);
			if (m_ledger.deals.empty()) m_ledger.started = false;
			if (!m_ledger.started) {
				// the shares held when the record begins
				for (const auto& [key, ch] : now) {
					const auto& co = cs[std::size_t(ch.first)];
					Deal        d;
					d.hours = t, d.key = key, d.ticker = co.ticker, d.name = co.name;
					d.qty = ch.second.qty, d.price = ch.second.cost, d.total = ch.second.cost * double(ch.second.qty);
					d.source = Deal::kTakenOver, d.feeKnown = false;
					m_ledger.Add(d);
				}
				m_ledger.started = true;
				changed = true;
			}
			m_seen.clear();
			for (const auto& [key, p] : m_ledger.All())
				if (p.qty > 0) m_seen[key] = Holding{ p.qty, p.cost };
			m_seenValid = true;
		}
		if (!demo) {
			// what changed elsewhere (at an exchange terminal)
			std::set<std::string> keys;
			for (const auto& [k, v] : now) keys.insert(k);
			for (const auto& [k, v] : m_seen) keys.insert(k);
			for (const auto& key : keys) {
				const auto n = now.find(key);
				const auto s = m_seen.find(key);
				const int  qn = n != now.end() ? n->second.second.qty : 0, qs = s != m_seen.end() ? s->second.qty : 0;
				if (qn == qs) continue;
				const int ci = n != now.end() ? n->second.first : m_market->FindKey(key);
				if (ci < 0) continue;
				const auto& co = cs[std::size_t(ci)];
				const double avgS = s != m_seen.end() ? s->second.cost : 0, avgN = n != now.end() ? n->second.second.cost : 0;
				const double quote = m_market->QuoteOf(ci).price;
				Deal         d;
				d.hours = t, d.key = key, d.ticker = co.ticker, d.name = co.name;
				d.qty = qn - qs;
				d.source = Deal::kTerminal, d.feeKnown = false;
				if (d.qty > 0) {
					// the price from what the shares cost now and before
					d.price = (avgN * double(qn) - avgS * double(qs)) / double(d.qty);
					if (!(d.price > 0)) d.price = quote;
				} else {
					d.price = quote;
					d.result = (d.price - avgS) * double(-d.qty);
				}
				d.total = d.price * double(std::abs(d.qty));
				m_ledger.Add(d);
				changed = true;
			}
		}
		m_seen.clear();
		for (const auto& [key, ch] : now) m_seen[key] = ch.second;
		if (changed) SaveDeals();
	}

	std::vector<const Deal*> App::PositionDeals() const
	{
		std::vector<const Deal*> out;
		const auto& cs = m_market->Companies();
		if (m_posCompany < 0 || m_posCompany >= int(cs.size())) return out;
		const auto& key = cs[std::size_t(m_posCompany)].key;
		for (auto it = m_ledger.deals.rbegin(); it != m_ledger.deals.rend(); ++it)
			if (it->key == key) out.push_back(&*it);
		return out;
	}

	std::vector<const Deal*> App::FilteredDeals() const
	{
		std::vector<const Deal*> out;
		const double now = m_market->Time();
		for (auto it = m_ledger.deals.rbegin(); it != m_ledger.deals.rend(); ++it) {
			if (m_dealFilter == 1 && !(it->qty > 0 && it->source != Deal::kTakenOver)) continue;
			if (m_dealFilter == 2 && it->qty > 0) continue;
			if (m_dealFilter == 3 && now - it->hours > 30.0 * 24.0) continue;
			out.push_back(&*it);
		}
		return out;
	}

	void App::OpenDealReceipt(const Deal& a_d, int a_number)
	{
		Receipt rc;
		rc.open = true;
		rc.archive = true;
		rc.company = m_market->FindKey(a_d.key);
		rc.side = a_d.qty > 0 ? 0 : 1;
		rc.qty = std::abs(a_d.qty);
		rc.ticker = a_d.ticker, rc.name = a_d.name;
		rc.price = a_d.price, rc.fee = a_d.fee, rc.total = a_d.total;
		rc.value = a_d.price * double(rc.qty);
		rc.source = a_d.source, rc.feeKnown = a_d.feeKnown, rc.result = a_d.result;
		const auto g = GameDate::From(a_d.hours);
		rc.hour = g.h, rc.minute = g.min;
		rc.when = DateText(a_d.hours) + " \xC2\xB7 " + Clock(g.h, g.min) + " UT";
		rc.number = a_number;
		rc.state = 1;
		rc.started = rc.resolved = m_host.NowMs() - 60000;  // drawn finished, no animation
		m_receipt = rc;
	}

	bool App::KeyPosition(int a_key)
	{
		const auto deals = PositionDeals();
		if (m_posCompany < 0 || m_posCompany >= int(m_market->Companies().size())) {
			m_pos = false;
			return true;
		}
		switch (a_key) {
		case kBack: m_pos = false; return true;
		case kLeft: m_posFocus = std::max(0, m_posFocus - 1); return true;
		case kRight: m_posFocus = std::min(deals.empty() ? 1 : 2, m_posFocus + 1); return true;
		case kUp:
		case kDown:
			if (deals.empty()) return true;
			if (m_posFocus != 2) m_posFocus = 2;
			else m_posRow = std::clamp(m_posRow + (a_key == kUp ? -1 : 1), 0, int(deals.size()) - 1);
			if (m_posRow < m_posTop) m_posTop = m_posRow;
			if (m_posRow >= m_posTop + m_posRowsVisible) m_posTop = m_posRow - m_posRowsVisible + 1;
			return true;
		case kEnter:
			if (m_posFocus == 2) {
				if (!deals.empty()) {
					const int r = std::clamp(m_posRow, 0, int(deals.size()) - 1);
					OpenDealReceipt(*deals[std::size_t(r)], int(deals[std::size_t(r)] - m_ledger.deals.data()) + 1);
				}
			} else if (!m_market->IsOpen()) {
				Toast(Tr(L(), S::kErrClosed), true);
			} else {
				OpenOrder(m_posCompany, m_posFocus == 1 && m_market->Owned(m_posCompany) > 0 ? 1 : 0);
			}
			return true;
		default: return false;
		}
	}

	bool App::KeyDeals(int a_key)
	{
		const auto deals = FilteredDeals();
		switch (a_key) {
		case kBack: m_dealsOpen = false; return true;
		case kLeft:
		case kRight:
			m_dealFilter = std::clamp(m_dealFilter + (a_key == kLeft ? -1 : 1), 0, 3);
			m_dealRow = m_dealTop = 0;
			return true;
		case kUp:
		case kDown:
			if (deals.empty()) return true;
			m_dealRow = std::clamp(m_dealRow + (a_key == kUp ? -1 : 1), 0, int(deals.size()) - 1);
			if (m_dealRow < m_dealTop) m_dealTop = m_dealRow;
			if (m_dealRow >= m_dealTop + m_dealRowsVisible) m_dealTop = m_dealRow - m_dealRowsVisible + 1;
			return true;
		case kEnter:
			if (!deals.empty()) {
				const int r = std::clamp(m_dealRow, 0, int(deals.size()) - 1);
				OpenDealReceipt(*deals[std::size_t(r)], int(deals[std::size_t(r)] - m_ledger.deals.data()) + 1);
			}
			return true;
		default: return false;
		}
	}

	void App::SaveSettings()
	{
		const auto s = m_settings.Save();
		m_host.StoreSet(false, kKeySettings, &s);
	}

	void App::SaveDemo()
	{
		if (m_market->Demo()) {
			const auto s = m_market->Save();
			m_host.StoreSet(true, kKeyDemo, &s);
		}
		std::string w;
		for (const auto& t : m_watch) w += (w.empty() ? "" : ",") + t;
		m_host.StoreSet(true, m_market->Demo() ? kKeyWatch : kKeyWatchLive, &w);
	}

	void App::Refresh()
	{
		double h = m_host.GameHours();
		if (h < 0) h = double(m_host.NowMs()) / 3600000.0;  // no game time yet: the real clock keeps the demo moving
		m_market->SetTime(h);
	}

	void App::Toast(const std::string& a_text, bool a_error)
	{
		m_toast = a_text;
		m_toastError = a_error;
		m_toastUntil = m_host.NowMs() + kToastMs;
	}

	void App::UpdateWidget()
	{
		if (!m_settings.widget || m_market->Holdings().empty()) {
			m_host.SetWidget("");
			return;
		}
		const Lang   l = L();
		const double value = m_market->PortfolioValue();
		const double before = value - m_market->PortfolioDayChange();
		const double pct = before > 0 ? (value / before - 1.0) * 100.0 : 0.0;
		m_host.SetWidget(Format(Tr(l, S::kWidget), Credits(l, value), Pct(l, pct)));
	}

	void App::Show()
	{
		if (!m_shown) return;
		Image img = Render();
		m_host.SetImage("screen", &img);
		m_drawnMinute = int(std::floor(m_market->Time() * 60.0));
	}

	bool App::Wide() const
	{
		int w = 0, h = 0;
		m_host.CanvasSize(w, h);
		return float(w) >= float(h) * 0.95f;
	}

	std::vector<int> App::Rows() const
	{
		std::vector<int> out;
		const auto&      cs = m_market->Companies();
		if (m_tab == kTabDepot) {
			for (const auto& [c, h] : m_market->Holdings()) out.push_back(c);
		} else if (m_tab == kTabWatch) {
			for (int i = 0; i < int(cs.size()); ++i)
				if (m_watch.count(cs[std::size_t(i)].key)) out.push_back(i);
		} else if (m_tab == kTabAll) {
			for (int i = 0; i < int(cs.size()); ++i) out.push_back(i);
			std::sort(out.begin(), out.end(), [&](int a, int b) { return cs[std::size_t(a)].ticker < cs[std::size_t(b)].ticker; });
		} else if (m_tab >= kTabFirstSector && m_tab < kTabOptions) {
			for (int i = 0; i < int(cs.size()); ++i)
				if (cs[std::size_t(i)].sector == m_tab - kTabFirstSector) out.push_back(i);
		}
		return out;
	}

	int App::Selected() const
	{
		const auto rows = Rows();
		if (rows.empty()) return -1;
		return rows[std::size_t(std::clamp(m_sel[std::size_t(m_tab)], 0, int(rows.size()) - 1))];
	}

	void App::SetTab(int a_tab)
	{
		a_tab = ((a_tab % kTabCount) + kTabCount) % kTabCount;
		if (a_tab == kTabOptions && m_tab != kTabOptions) m_prevTab = m_tab;
		if (a_tab != m_tab) m_optEntered = false;
		m_tab = a_tab;
		m_detail = false;
		m_depotBtn = m_pos = m_dealsOpen = false;
		const int n = int(Rows().size());
		auto&     sel = m_sel[std::size_t(m_tab)];
		sel = std::clamp(sel, 0, std::max(0, n - 1));
	}

	void App::Move(int a_delta)
	{
		const int n = int(Rows().size());
		if (n == 0) return;
		auto& sel = m_sel[std::size_t(m_tab)];
		auto& top = m_top[std::size_t(m_tab)];
		sel = std::clamp(sel + a_delta, 0, n - 1);
		if (sel < top) top = sel;
		if (sel >= top + m_rowsVisible) top = sel - m_rowsVisible + 1;
		top = std::clamp(top, 0, std::max(0, n - m_rowsVisible));
	}

	int App::OrderMax() const
	{
		if (m_order.side == 0) return std::max(1, m_market->MaxBuy(m_order.company));
		return std::max(1, m_market->Owned(m_order.company));
	}

	void App::OpenOrder(int a_company, int a_side)
	{
		if (a_company < 0) return;
		m_order = Order{};
		m_order.open = true;
		m_order.company = a_company;
		m_order.side = a_side;
		if (a_side == 1 && m_market->Owned(a_company) == 0) m_order.side = 0;
		m_order.qty = m_order.side == 1 ? m_market->Owned(a_company) : 1;
		m_order.row = 1;
		m_order.action = 1;
	}

	void App::ToggleWatch(int a_company)
	{
		if (a_company < 0 || a_company >= int(m_market->Companies().size())) return;
		const auto& t = m_market->Companies()[std::size_t(a_company)].key;
		const auto& n = m_market->Companies()[std::size_t(a_company)].name;
		if (m_watch.erase(t)) {
			Toast(Format(Tr(L(), S::kWatchOff), n));
		} else {
			m_watch.insert(t);
			Toast(Format(Tr(L(), S::kWatchOn), n));
		}
		SaveDemo();
		// the watchlist tab lost its row: keep the cursor inside, and leave the detail of a company no longer listed
		KeepCursor(a_company);
	}

	void App::KeepCursor(int a_company)
	{
		const auto rows = Rows();
		auto&      sel = m_sel[std::size_t(m_tab)];
		sel = std::clamp(sel, 0, std::max(0, int(rows.size()) - 1));
		if (a_company >= 0)
			for (int i = 0; i < int(rows.size()); ++i)
				if (rows[std::size_t(i)] == a_company) sel = i;
		if (m_detail && (Selected() < 0 || (a_company >= 0 && Selected() != a_company))) m_detail = false;
	}

	void App::ExecuteOrder()
	{
		const Lang l = L();
		if (m_order.side == 2) {
			ToggleWatch(m_order.company);
			m_order.open = false;
			return;
		}
		const auto& co = m_market->Companies()[std::size_t(m_order.company)];
		SyncDeals();  // the shares as they stand before this order
		const auto  r = m_market->Trade(m_order.company, m_order.side == 0 ? m_order.qty : -m_order.qty);
		switch (r.code) {
		case TradeResult::kOk:
			BookDeal(m_order.company, m_order.side == 0 ? m_order.qty : -m_order.qty, r.total, r.fee);
			OpenReceipt(r);
			m_host.Sound("ok");
			m_order.open = false;
			SaveDemo();
			UpdateWidget();
			KeepCursor(m_order.company);
			break;
		case TradeResult::kClosed: Toast(Tr(l, S::kErrClosed), true); break;
		case TradeResult::kNoMoney: Toast(Tr(l, S::kErrMoney), true); break;
		case TradeResult::kNoShares: Toast(Tr(l, S::kErrShares), true); break;
		case TradeResult::kPending:
			// the other mod answers later (OnTimer -> TakeTrade)
			// the other mod answers later (OnTimer -> TakeTrade): the confirmation shows it working
			(void)co;
			OpenReceipt(r);
			m_order.open = false;
			break;
		case TradeResult::kOffline: Toast(Tr(l, S::kErrOffline), true); break;
		case TradeResult::kRejected: Toast(Tr(l, S::kErrRejected), true); break;
		case TradeResult::kBadQty: Toast(Tr(l, S::kErrQty), true); break;
		default: break;
		}
	}

	void App::OpenReceipt(const TradeResult& a_r)
	{
		const auto& co = m_market->Companies()[std::size_t(m_order.company)];
		Receipt     rc;
		rc.open = true;
		rc.company = m_order.company;
		rc.side = m_order.side;
		rc.qty = m_order.qty;
		rc.ticker = co.ticker;
		rc.name = co.name;
		rc.price = m_market->QuoteOf(m_order.company).price;
		rc.fee = a_r.fee;
		rc.total = a_r.total;
		rc.value = m_order.side == 0 ? a_r.total - a_r.fee : a_r.total + a_r.fee;
		rc.hour = m_market->HourOfDay();
		rc.minute = m_market->MinuteOfHour();
		rc.number = 1000 + int(std::fmod(std::floor(m_market->Time() * 60.0) * 7.0 + double(m_order.company) * 13.0, 9000.0));
		rc.started = m_host.NowMs();
		if (a_r.code == TradeResult::kOk) {
			rc.state = 1;
			rc.resolved = rc.started;
			rc.cashAfter = m_market->Cash();
		} else {
			rc.state = 0;
			rc.cashAfter = m_order.side == 0 ? m_market->Cash() - a_r.total : m_market->Cash() + a_r.total;
		}
		m_receipt = rc;
	}

	void App::StopTickIfIdle()
	{
		if (m_shown) return;
		if (m_market->Demo() || (m_market->Loaded() && !m_market->Waiting()) || m_market->State() == MarketState::kOffline) m_host.SetTimer("tick", 0);
	}

	bool App::Loading() const
	{
		return !m_market->Demo() && m_market->State() != MarketState::kOffline && !m_market->Loaded();
	}

	bool App::ChartLoading() const
	{
		if (m_tab == kTabOptions || m_market->Demo() || Loading()) return false;
		const int c = Selected();
		const int range = m_detail ? m_detailRange : m_settings.range;
		return c >= 0 && !m_market->HistoryReady(c, Range(range));
	}

	bool App::TickerMoving() const
	{
		if (!m_shown || !m_settings.ticker || (!m_toast.empty() && m_host.NowMs() < m_toastUntil)) return false;
		const int64_t el = m_host.NowMs() - m_tickerAt;
		if (el < 450) return true;
		return m_tickerOverflow > 0 && el >= 1400 && el <= 1600 + int64_t(m_tickerOverflow) * 1000 / 45;
	}

	void App::StepTicker()
	{
		const int64_t now = m_host.NowMs();
		if (m_tickerAt == 0) m_tickerAt = now;
		if (now - m_tickerAt < std::max<int64_t>(m_tickerLen, 4000)) return;
		++m_tickerIdx;
		m_tickerAt = now;
		m_tickerOverflow = 0;
		Show();
	}

	bool App::Animating() const
	{
		if (!m_shown) return false;
		if (Loading() && m_tab != kTabOptions) return true;
		if (ChartLoading()) return true;  // the chart's loading sign
		if (TickerMoving()) return true;  // the news line sliding in or scrolling
		const auto& rc = m_receipt;
		if (rc.state == 0 && (rc.open || m_tab == kTabDepot)) return true;  // spinner, moving bar, placeholder row
		if (rc.open && rc.state > 0 && m_host.NowMs() - rc.resolved < 1200) return true;  // the tick / cross drawing in
		return false;
	}

	void App::UpdateAnim()
	{
		const bool want = Animating();
		if (want == m_anim) return;
		m_anim = want;
		m_host.SetTimer("anim", want ? kAnimMs : 0);
	}

	bool App::PollMarket()
	{
		// the companies on the screen (their small curves), and the one under the cursor
		std::vector<int> visible;
		if (m_tab != kTabOptions) {
			const auto rows = Rows();
			const int  first = std::clamp(m_top[std::size_t(m_tab)], 0, std::max(0, int(rows.size()) - 1));
			const int  sel = Selected();
			if (sel >= 0) visible.push_back(sel);
			for (int r = first; r < int(rows.size()) && r < first + m_rowsVisible; ++r) visible.push_back(rows[std::size_t(r)]);
		}
		bool changed = m_market->Poll(m_host.NowMs(), visible);
		if (!m_cacheSaved && m_market->Loaded()) {
			// the names, for the next session
			const auto cache = m_market->Cache();
			if (!cache.empty()) m_host.StoreSet(false, kKeyCacheLive, &cache);
			m_cacheSaved = true;
		}
		TradeNotice n;
		while (m_market->TakeTrade(n)) {
			const Lang  l = L();
			const auto& cs = m_market->Companies();
			const std::string tk = n.company >= 0 && n.company < int(cs.size()) ? cs[std::size_t(n.company)].ticker : "?";
			// the confirmation of this order: switch it to executed / not executed
			auto&      rc = m_receipt;
			const bool mine = rc.state != 1 && rc.state >= 0 && rc.company == n.company && rc.qty == std::abs(n.qty) && (rc.side == 0) == (n.qty > 0);
			if (mine) {
				rc.state = n.result.code == TradeResult::kOk ? 1 : 2;
				rc.resolved = m_host.NowMs();
			}
			switch (n.result.code) {
			case TradeResult::kOk:
				BookDeal(n.company, n.qty, n.result.total, n.result.fee);
				if (!(mine && rc.open)) Toast(Format(Tr(l, n.qty > 0 ? S::kBought : S::kSold), std::to_string(std::abs(n.qty)), tk, Credits(l, n.result.total)));
				m_host.Sound("ok");
				break;
			case TradeResult::kClosed: Toast(Tr(l, S::kErrClosed), true); break;
			case TradeResult::kNoMoney: Toast(Tr(l, S::kErrMoney), true); break;
			case TradeResult::kNoShares: Toast(Tr(l, S::kErrShares), true); break;
			case TradeResult::kBadQty: Toast(Tr(l, S::kErrQty), true); break;
			case TradeResult::kOffline: Toast(Tr(l, S::kErrOffline), true); break;
			default: Toast(Tr(l, S::kErrRejected), true); break;
			}
			if (mine && n.result.code != TradeResult::kOk) {
				rc.failText = m_toast;
				if (rc.open) m_toast.clear();  // the confirmation says it
			}
			changed = true;
		}
		SyncDeals();
		if (changed) {
			// rows can come and go with a new snapshot
			if (m_order.open && m_order.company >= int(m_market->Companies().size())) m_order.open = false;
			auto& sel = m_sel[std::size_t(m_tab)];
			sel = std::clamp(sel, 0, std::max(0, int(Rows().size()) - 1));
			if (m_detail && Selected() < 0) m_detail = false;
		}
		return changed;
	}

	bool App::KeyOrder(int a_key)
	{
		auto& o = m_order;
		const bool open = m_market->IsOpen();
		switch (a_key) {
		case kBack: o.open = false; return true;
		case kUp:
			o.row = std::max(0, o.row - 1);
			if (o.side == 2 && o.row > 0 && o.row < 3) o.row = 0;
			return true;
		case kDown:
			o.row = std::min(3, o.row + 1);
			if (o.side == 2 && o.row > 0 && o.row < 3) o.row = 3;
			return true;
		case kLeft:
		case kRight:
			{
				const int d = a_key == kLeft ? -1 : 1;
				if (o.row == 0) {
					o.side = std::clamp(o.side + d, 0, 2);
					if (o.side == 1 && m_market->Owned(o.company) == 0) o.side = d > 0 ? 2 : 0;
					o.qty = std::clamp(o.qty, 1, OrderMax());
				} else if (o.row == 1) {
					o.qty = std::clamp(o.qty + d, 1, OrderMax());
				} else if (o.row == 2) {
					o.quick = std::clamp(o.quick + d, 0, 3);
				} else {
					o.action = std::clamp(o.action + d, 0, 1);
				}
				return true;
			}
		case kEnter:
			if (o.row == 0 || o.row == 1) {
				o.row = 3;
				o.action = 1;
			} else if (o.row == 2) {
				static constexpr int kAdd[] = { 1, 10, 100 };
				o.qty = o.quick == 3 ? OrderMax() : std::clamp(o.qty + kAdd[o.quick], 1, OrderMax());
			} else if (o.action == 0) {
				o.open = false;
			} else if (o.side == 2 || open) {
				ExecuteOrder();
			} else {
				Toast(Tr(L(), S::kErrClosed), true);
			}
			return true;
		default: return false;
		}
	}

	bool App::KeyOptions(int a_key)
	{
		const int kRows = m_market->Demo() ? 9 : 8;  // theme, language, start, chart range, chart style, logos, ticker, widget, reset (demo)
		if (!m_optEntered) {
			// only the tab is chosen: Left / Right go on to the next tab, Enter or Down open the list
			switch (a_key) {
			case kLeft:
			case kRight: SetTab(m_tab + (a_key == kLeft ? -1 : 1)); return true;
			case kEnter:
			case kDown:
				m_optEntered = true;
				m_optRow = 0;
				return true;
			case kBack: SetTab(m_prevTab); return true;
			default: return false;
			}
		}
		switch (a_key) {
		case kUp:
			if (m_optRow == 0) m_optEntered = false;  // up out of the list, back to the tab
			else --m_optRow;
			return true;
		case kDown: m_optRow = std::min(kRows - 1, m_optRow + 1); return true;
		case kBack: m_optEntered = false; return true;
		case kLeft:
		case kRight:
			{
				const int d = a_key == kLeft ? -1 : 1;
				auto&     s = m_settings;
				switch (m_optRow) {
				case 0: s.dark = d > 0; break;
				case 1: s.language = std::clamp(s.language + d, 0, 2); break;
				case 2: s.start = std::clamp(s.start + d, 0, 2); break;
				case 3: s.range = std::clamp(s.range + d, 0, 2); break;
				case 4: s.candles = d > 0; break;
				case 5: s.colorLogos = d < 0; break;
				case 6: s.ticker = d < 0; break;
				case 7: s.widget = d < 0; break;
				default: return true;  // the reset row takes Enter only
				}
				SaveSettings();
				UpdateWidget();
				return true;
			}
		case kEnter:
			if (m_optRow == 8 && m_market->Demo()) {
				const Lang l = L();
				m_host.Dialog("reset", Tr(l, S::kResetTitle), Tr(l, S::kResetText), Tr(l, S::kResetYes), Tr(l, S::kResetNo));
			}
			return true;
		default: return false;
		}
	}

	bool App::DetailButtonOk(int a_btn) const
	{
		const int c = Selected();
		if (c < 0) return false;
		if (a_btn == 2) return true;
		if (!m_market->IsOpen()) return false;
		return a_btn == 0 || m_market->Owned(c) > 0;
	}

	bool App::KeyBoard(int a_key)
	{
		if (m_detail) return KeyDetail(a_key);
		if (m_tab == kTabDepot) {
			// the portfolio: Up from the first row reaches the trades button above the table; Enter on a row opens
			// the position with its trades
			const int n = int(Rows().size());
			if (n == 0) m_depotBtn = !m_ledger.deals.empty();
			if (m_depotBtn) {
				if (a_key == kDown && n > 0) {
					m_depotBtn = false;
					return true;
				}
				if (a_key == kEnter) {
					m_dealsOpen = true;
					m_dealRow = m_dealTop = 0;
					return true;
				}
				if (a_key == kUp || a_key == kDown) return true;
			} else if (a_key == kUp && m_sel[std::size_t(kTabDepot)] == 0) {
				m_depotBtn = true;
				return true;
			} else if (a_key == kEnter && Selected() >= 0) {
				m_pos = true;
				m_posCompany = Selected();
				m_posRow = m_posTop = 0;
				m_posFocus = PositionDeals().empty() ? 0 : 2;
				return true;
			}
		}
		switch (a_key) {
		case kUp: Move(-1); return true;
		case kDown: Move(1); return true;
		case kLeft:
		case kRight: SetTab(m_tab + (a_key == kLeft ? -1 : 1)); return true;
		case kEnter:
			{
				// into the detail of the company, on "buy" (on "watch" while the exchange is closed)
				if (Selected() < 0) return true;
				m_detail = true;
				m_detailRange = m_settings.range;
				m_detailRow = 1;
				m_detailBtn = DetailButtonOk(0) ? 0 : 2;
				return true;
			}
		default: return false;  // Backspace on the list: the phone leaves the app
		}
	}

	bool App::KeyDetail(int a_key)
	{
		const int c = Selected();
		if (c < 0) {
			m_detail = false;
			return true;
		}
		switch (a_key) {
		case kBack: m_detail = false; return true;
		case kUp:
		case kDown: m_detailRow = a_key == kUp ? 0 : 1; return true;
		case kLeft:
		case kRight:
			{
				const int d = a_key == kLeft ? -1 : 1;
				if (m_detailRow == 0) {
					m_detailRange = std::clamp(m_detailRange + d, 0, 2);
					return true;
				}
				// the next button that can be used
				for (int b = m_detailBtn + d; b >= 0 && b <= 2; b += d)
					if (DetailButtonOk(b)) {
						m_detailBtn = b;
						break;
					}
				return true;
			}
		case kEnter:
			if (m_detailRow == 0) {
				m_detailRow = 1;
				return true;
			}
			if (!DetailButtonOk(m_detailBtn)) m_detailBtn = 2;
			if (m_detailBtn == 2) ToggleWatch(c);
			else OpenOrder(c, m_detailBtn);
			return true;
		default: return false;
		}
	}

	int App::OnEvent(const Event& a_ev)
	{
		const int r = Handle(a_ev);
		UpdateAnim();
		return r;
	}

	int App::Handle(const Event& a_ev)
	{
		switch (a_ev.type) {
		case kOpen:
			if (!m_loaded) LoadState();
			m_shown = true;
			Refresh();
			if (a_ev.target == "settings") {
				SetTab(kTabOptions);
				m_optEntered = true;
			}
			m_market->SetActive(true);
			m_host.SetPage("{ \"id\": \"mammon\", \"canvas\": \"mem:screen\", \"blocks\": [] }");
			m_host.SetTimer("tick", m_market->Demo() ? kTimerMs : kTimerLiveMs);
			PollMarket();
			UpdateWidget();
			Show();
			return 0;
		case kClose:
			m_shown = false;
			m_market->SetActive(false);
			StopTickIfIdle();
			return 0;
		case kPhone:
			if (a_ev.value == 1 && m_loaded) LoadDeals();  // another character or moment: its own trades
			if (a_ev.value == 1 && !m_loaded) {
				LoadState();
				if (!m_market->Demo()) {
					// a game is loaded: fetch prices and names now, so the first opening does not wait for them
					m_market->SetActive(false);
					m_host.SetTimer("tick", kTimerLiveMs);
				}
			}
			return 0;
		case kLanguage:
			UpdateWidget();
			Show();
			return 0;
		case kTimer:
			{
				if (a_ev.target == "anim") {
					if (m_shown) Show();
					return 0;
				}
				Refresh();
				const bool news = PollMarket();
				if (!m_shown) {
					if (news) UpdateWidget();
					StopTickIfIdle();
					return 0;
				}
				if (m_settings.ticker) StepTicker();
				const int  minute = int(std::floor(m_market->Time() * 60.0));
				const bool toastEnded = !m_toast.empty() && m_host.NowMs() >= m_toastUntil;
				if (toastEnded) m_toast.clear();
				// the clock in the header shows minutes; redraw only when it changes (or a message ends, or the market sent news)
				if (news) {
					UpdateWidget();
					Show();
				} else if (minute != m_drawnMinute || toastEnded) {
					if (minute / 60 != m_drawnMinute / 60) UpdateWidget();
					Show();
				}
				return 0;
			}
		case kDialog:
			if (a_ev.target == "reset" && a_ev.value == 0) {
				m_market->Reset();
				m_ledger = Ledger{};
				m_seenValid = false;
				SaveDeals();
				SaveDemo();
				UpdateWidget();
				SetTab(m_tab);
				Show();
			}
			return 0;
		case kKey:
			{
				if (!m_loaded) LoadState();
				bool used = false;
				if (m_receipt.open) {
					// the confirmation: Enter or Back closes it (the order keeps running)
					if (a_ev.key == kEnter || a_ev.key == kBack) m_receipt.open = false;
					used = true;
				} else if (m_order.open) used = KeyOrder(a_ev.key);
				else if (m_tab == kTabOptions) used = KeyOptions(a_ev.key);
				else if (m_dealsOpen) used = KeyDeals(a_ev.key);
				else if (m_pos) used = KeyPosition(a_ev.key);
				else used = KeyBoard(a_ev.key);
				if (used) {
					Refresh();
					Show();
				}
				return used ? 1 : 0;
			}
		default: return 0;
		}
	}
}
