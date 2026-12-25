#include "core/ssse.h"

#include "core/text.h"
#include "core/util.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <sstream>
#include <cmath>
#include <cstdlib>

namespace Mammon
{
	namespace
	{
		bool ParseLine(const std::string& a_line, std::vector<double>& a_out)
		{
			a_out.clear();
			if (a_line.empty()) return true;
			std::size_t start = 0;
			while (start <= a_line.size()) {
				std::size_t end = a_line.find(',', start);
				if (end == std::string::npos) end = a_line.size();
				std::string v = a_line.substr(start, end - start);
				while (!v.empty() && std::isspace(static_cast<unsigned char>(v.front()))) v.erase(v.begin());
				while (!v.empty() && std::isspace(static_cast<unsigned char>(v.back()))) v.pop_back();
				if (v.empty()) return false;
				char*        stop = nullptr;
				const double d = std::strtod(v.c_str(), &stop);
				if (!stop || *stop != '\0' || !std::isfinite(d)) return false;
				a_out.push_back(d);
				start = end + 1;
			}
			return true;
		}

		bool IsInt(double a_v) { return std::floor(a_v) == a_v; }

		std::string Upper(std::string a_s)
		{
			for (auto& c : a_s) c = char(std::toupper(static_cast<unsigned char>(c)));
			return a_s;
		}

		bool IsVowel(char a_c) { return a_c == 'A' || a_c == 'E' || a_c == 'I' || a_c == 'O' || a_c == 'U' || a_c == 'Y'; }

		TradeResult::Code CodeOf(int a_code)
		{
			switch (a_code) {
			case 1:
			case 2: return TradeResult::kOk;
			case 3: return TradeResult::kNoMoney;
			case 4: return TradeResult::kNoShares;
			case 5: return TradeResult::kBadQty;
			case 6: return TradeResult::kOffline;
			case 8: return TradeResult::kClosed;
			default: return TradeResult::kRejected;
			}
		}
	}

	bool ParseSnapshot(const std::vector<std::string>& a_lines, SsseSnapshot& a_out)
	{
		a_out = {};
		if (a_lines.size() < 6 || a_lines.size() > 128) return false;
		std::vector<double> v;
		if (!ParseLine(a_lines[0], v) || v.size() != 25 || v[0] != 3 || !IsInt(v[1]) || v[1] < 1) return false;
		a_out.serial = int(v[1]);
		a_out.epoch = v[2];
		a_out.market.assign(v.begin() + 3, v.end());
		for (std::size_t i = 1; i + 4 < a_lines.size(); ++i) {
			if (!ParseLine(a_lines[i], v) || v.size() != 14) return false;
			SsseRow r;
			r.price = v[0], r.prev = v[1], r.open = v[2], r.high = v[3], r.low = v[4], r.base = v[5], r.change = v[6];
			r.held = int(v[7]);
			r.cost = v[8];
			r.sector = int(v[9]);
			r.stable = int(v[10]);
			r.outstanding = int(v[11]);
			r.ipo = v[12];
			r.listed = v[13] != 0;
			if (r.sector < 0 || r.sector >= kSectors || r.stable < 0 || r.held < 0 || r.price < 0) return false;
			a_out.rows.push_back(r);
		}
		// the news: session, slot, target, headline id (4 numbers each), then the move of each
		std::vector<double> mags;
		if (ParseLine(a_lines[a_lines.size() - 4], v) && ParseLine(a_lines[a_lines.size() - 3], mags) && v.size() % 4 == 0)
			for (std::size_t k = 0; k + 3 < v.size(); k += 4) {
				SsseNews n;
				n.session = int(v[k]), n.slot = int(v[k + 1]), n.target = int(v[k + 2]), n.id = int(v[k + 3]);
				n.mag = k / 4 < mags.size() ? mags[k / 4] : 0.0;
				a_out.news.push_back(n);
			}
		return true;
	}

	std::string MakeTicker(const std::string& a_name, const std::vector<std::string>& a_taken)
	{
		// the words, without filler
		std::vector<std::string> words;
		std::string              cur;
		auto flush = [&] {
			if (cur.empty()) return;
			const std::string u = Upper(cur);
			if (u != "THE" && u != "OF" && u != "AND" && u != "INC" && u != "CO" && u != "CORP" && u != "LTD" && u != "LLC") words.push_back(u);
			cur.clear();
		};
		for (const char ch : a_name) {
			const auto c = static_cast<unsigned char>(ch);
			if (std::isalnum(c)) {
				// "HopeTech": a capital inside a word starts a new one
				if (!cur.empty() && std::isupper(c) && std::islower(static_cast<unsigned char>(cur.back()))) flush();
				cur += ch;
			} else {
				flush();
			}
		}
		flush();
		if (words.empty()) words.push_back("CO");

		std::vector<std::string> tries;
		if (words.size() == 1) {
			// first letter, then the consonants: STROUD -> STRD
			const std::string& w = words[0];
			std::string        t(1, w[0]);
			for (std::size_t i = 1; i < w.size() && t.size() < 4; ++i)
				if (!IsVowel(w[i])) t += w[i];
			for (std::size_t i = 1; i < w.size() && t.size() < 3; ++i)
				if (IsVowel(w[i])) t += w[i];
			tries.push_back(t);
			tries.push_back(w.substr(0, 4));
		} else if (words.size() == 2) {
			// NOVA GALACTIC -> NOVG; first word short: DEEP CORE -> DPCR
			std::string a = words[0].substr(0, 3) + words[1][0];
			tries.push_back(a);
			std::string b(1, words[0][0]);
			for (std::size_t i = 1; i < words[0].size() && b.size() < 2; ++i)
				if (!IsVowel(words[0][i])) b += words[0][i];
			b += words[1].substr(0, 2);
			tries.push_back(b);
			tries.push_back(words[0].substr(0, 2) + words[1].substr(0, 2));
		} else {
			std::string a;
			for (std::size_t i = 0; i < words.size() && a.size() < 4; ++i) a += words[i][0];
			if (a.size() < 3) a += words[0].substr(1, 3 - a.size());
			tries.push_back(a);
			tries.push_back(words[0].substr(0, 2) + words[1][0] + words[2][0]);
		}
		auto taken = [&](const std::string& t) {
			for (const auto& x : a_taken)
				if (x == t) return true;
			return false;
		};
		for (const auto& t : tries)
			if (!t.empty() && !taken(t)) return t;
		// all taken: the first try with a digit
		const std::string base = tries.front().substr(0, 3);
		for (int n = 2; n < 100; ++n) {
			const std::string t = base + std::to_string(n);
			if (!taken(t)) return t;
		}
		return base;
	}

	// ---- market ----

	SsseMarket::SsseMarket(std::unique_ptr<SsseBridge> a_bridge) : m_bridge(std::move(a_bridge)) {}

	MarketState SsseMarket::State() const
	{
		if (!m_have) return m_failed ? MarketState::kOffline : MarketState::kConnecting;
		if (M(0) < 0) return MarketState::kOffline;
		return MarketState::kReady;
	}

	std::string SsseMarket::SessionKey() const
	{
		char buf[96];
		std::snprintf(buf, sizeof(buf), "%.0f:%.0f:%.0f:%.0f", m_snap.epoch, M(5), M(6), M(15));
		return buf;
	}

	std::string SsseMarket::SeriesId(int a_stable, SsseBridge::History a_kind, int a_count)
	{
		return std::to_string(a_stable) + (a_kind == SsseBridge::History::kIntraday ? "/i" : "/c") + std::to_string(a_count);
	}

	void SsseMarket::OnSnapshot(const std::vector<std::string>& a_lines)
	{
		m_askedSnap.on = false;
		m_lastSnap = m_now;
		SsseSnapshot s;
		if (!ParseSnapshot(a_lines, s)) {
			// the mod is still starting (or busy): keep what we had, but say so if there never was anything
			if (m_have) return;
			m_failed = true;
			m_changed = true;
			return;
		}
		m_failed = false;
		++m_snapCount;
		m_snap = std::move(s);
		m_have = true;
		m_snapTime = m_time;
		if (!m_booksReady || m_snap.epoch != m_bookEpoch) LoadBooks();
		else if (Session() < m_lastSession) {
			// an earlier day than before (another moment of the same market): what came after it may have gone otherwise
			for (auto& [stable, b] : m_books) {
				const auto it = b.candles.lower_bound(Session());
				if (it == b.candles.end()) continue;
				b.candles.erase(it, b.candles.end());
				m_dirty.insert(stable);
			}
			m_candlesDone.clear();
		}
		m_lastSession = Session();
		Rebuild();
		m_changed = true;
	}

	void SsseMarket::OnName(int a_stable, const std::string& a_name)
	{
		m_askedNames.erase(a_stable);
		std::string n = a_name;
		while (!n.empty() && std::isspace(static_cast<unsigned char>(n.back()))) n.pop_back();
		if (n.empty()) n = "Company " + std::to_string(a_stable);
		m_names[a_stable] = n;
		Rebuild();
		m_changed = true;
	}

	void SsseMarket::OnHistory(int a_stable, SsseBridge::History a_kind, int a_count, const std::vector<double>& a_values)
	{
		m_lastAnswer = m_now;
		if (a_kind == SsseBridge::History::kCandles) return OnCandles(a_stable, a_count, a_values);
		const auto id = SeriesId(a_stable, a_kind, a_count);
		m_askedSeries.erase(id);
		auto& s = m_series[id];
		s.key = SessionKey();
		s.values.clear();
		for (const double v : a_values)
			if (std::isfinite(v) && v > 0) s.values.push_back(v);
		// nothing in it: the call may have failed while the mod was busy; ask again in a minute
		s.emptyAt = s.values.empty() ? m_now : -1;
		if (s.values.empty()) s.key.clear();
		m_changed = true;
	}

	void SsseMarket::OnTrade(int a_stable, int a_qty, int a_code)
	{
		if (!m_pending.on || m_pending.stable != a_stable) {
			// the answer came after we stopped waiting: still say how it went (the next snapshot shows it anyway)
			if (a_code <= 0 || m_late.stable != a_stable) return;
			TradeNotice n;
			n.company = -1;
			for (std::size_t i = 0; i < m_snap.rows.size(); ++i)
				if (m_snap.rows[i].stable == a_stable) n.company = int(i);
			n.qty = a_qty;
			n.result.code = CodeOf(a_code);
			n.result.total = m_late.total;
			n.result.fee = m_late.fee;
			m_notices.push_back(n);
			m_late = {};
			m_snapSoon = true;
			m_changed = true;
			return;
		}
		if (a_code < 0) m_late = m_pending;  // gave up waiting; a late answer is still reported
		TradeNotice n;
		n.company = m_pending.company;
		n.qty = a_qty;
		n.result.code = a_code <= 0 ? TradeResult::kOffline : CodeOf(a_code);
		n.result.total = m_pending.total;
		n.result.fee = m_pending.fee;
		m_notices.push_back(n);
		if (n.result.code == TradeResult::kOk && n.company >= 0 && n.company < int(m_snap.rows.size()) && m_snap.market.size() > 8) {
			// book it at once, so the portfolio has no gap until the next snapshot says the same
			auto&        r = m_snap.rows[std::size_t(n.company)];
			const double gross = n.result.total + (a_qty > 0 ? -n.result.fee : n.result.fee);
			if (a_qty > 0) {
				r.held += a_qty;
				r.cost += gross;
				m_snap.market[8] -= n.result.total;
			} else {
				const double avg = r.held > 0 ? r.cost / double(r.held) : 0.0;
				r.held = std::max(0, r.held + a_qty);
				r.cost = std::max(0.0, r.cost + avg * double(a_qty));
				m_snap.market[8] += n.result.total;
			}
			Rebuild();
		}
		m_pending = {};
		m_snapSoon = true;  // the portfolio and the cash changed
		m_changed = true;
	}

	void SsseMarket::Rebuild()
	{
		// tickers are made in the order of the stable ids, so a company keeps its code from one session to the next
		std::vector<std::pair<int, std::string>> byId;
		for (const auto& [id, name] : m_names) byId.emplace_back(id, name);
		std::map<int, std::string> tickers;
		std::vector<std::string>   taken;
		for (const auto& [id, name] : byId) {
			const auto t = MakeTicker(name, taken);
			taken.push_back(t);
			tickers[id] = t;
		}
		m_companies.clear();
		m_holdings.clear();
		for (std::size_t i = 0; i < m_snap.rows.size(); ++i) {
			const auto& r = m_snap.rows[i];
			Company     c;
			const auto  nt = m_names.find(r.stable);
			c.name = nt != m_names.end() ? nt->second : "\xE2\x80\xA6";
			const auto tt = tickers.find(r.stable);
			c.ticker = tt != tickers.end() ? tt->second : "#" + std::to_string(r.stable);
			c.sector = r.sector;
			c.base = r.base;
			c.key = "s" + std::to_string(r.stable);
			m_companies.push_back(c);
			if (r.held > 0) m_holdings[int(i)] = Holding{ r.held, r.cost / double(r.held) };
		}
		if (m_pending.on) {
			// the rows can move (a new listing): find the company of the open order again
			m_pending.company = -1;
			for (std::size_t i = 0; i < m_snap.rows.size(); ++i)
				if (m_snap.rows[i].stable == m_pending.stable) m_pending.company = int(i);
		}
	}

	bool SsseMarket::Poll(int64_t a_nowMs, const std::vector<int>& a_visible)
	{
		m_now = a_nowMs;
		m_bridge->Drain(*this);

		// answers that did not come
		if (m_askedSnap.on && a_nowMs - m_askedSnap.at > (m_have ? kSnapTimeoutMs : kFirstTimeoutMs)) {
			m_askedSnap.on = false;
			if (!m_have) {
				m_failed = true;
				m_changed = true;
			}
		}
		for (auto it = m_askedNames.begin(); it != m_askedNames.end();) it = a_nowMs - it->second > kTimeoutMs ? m_askedNames.erase(it) : std::next(it);
		for (auto it = m_askedSeries.begin(); it != m_askedSeries.end();) it = a_nowMs - it->second > kSeriesTimeoutMs ? m_askedSeries.erase(it) : std::next(it);
		for (auto it = m_askedCandles.begin(); it != m_askedCandles.end();) it = a_nowMs - it->second.at > kSeriesTimeoutMs ? m_askedCandles.erase(it) : std::next(it);
		if (m_pending.on && a_nowMs - m_pending.at > kTradeTimeoutMs) OnTrade(m_pending.stable, m_pending.qty, -1);

		// While an order waits, ask nothing else: the mod's market runs one call at a time, and the order should not
		// wait behind curves and snapshots.
		if (m_pending.on) {
			const bool changed = m_changed;
			m_changed = false;
			return changed;
		}

		// a new snapshot every 20 seconds like the mod's own page, at once after a trade; not while a chart is on its
		// way (the mod answers one call after the other), unless the prices are a minute old
		const bool chartBusy = (!m_askedSeries.empty() || !m_askedCandles.empty()) && a_nowMs - m_lastSnap < 60000;
		const bool refresh = m_active ? a_nowMs - m_lastSnap >= kRefreshMs && !chartBusy : !m_have;
		if (!m_askedSnap.on && (m_lastSnap < 0 || m_snapSoon || refresh)) {
			m_snapSoon = false;
			if (m_bridge->AskSnapshot()) {
				m_askedSnap = { a_nowMs, true };
			} else {
				m_lastSnap = a_nowMs;
				if (!m_have && !m_failed) {
					m_failed = true;
					m_changed = true;
				}
			}
		}

		if (m_have) {
			// names: a few at a time
			int budget = 16 - int(m_askedNames.size());
			for (std::size_t i = 0; i < m_snap.rows.size(); ++i) {
				const auto& r = m_snap.rows[i];
				if (budget <= 0) break;
				if (m_names.count(r.stable) || m_askedNames.count(r.stable)) continue;
				// asked or not: wait before the next try, so a refused call is not repeated every tick
				m_askedNames[r.stable] = a_nowMs;
				--budget;
				m_bridge->AskName(int(i), r.stable);
			}
			// curves: what the screen wanted first, then the rows on the screen
			// one at a time, like the mod's own page
			int seriesBudget = 1 - int(m_askedSeries.size() + m_askedCandles.size());
			auto wanted = std::move(m_wanted);
			m_wanted.clear();
			for (const auto& [c, range] : wanted) {
				if (range == 0) AskHistory(c, SsseBridge::History::kIntraday, 0, a_nowMs, seriesBudget);
				else AskCandles(c, range == 1 ? 7 : 30, a_nowMs, seriesBudget);
			}
			if (m_active)
				for (const int c : a_visible) AskHistory(c, SsseBridge::History::kIntraday, 0, a_nowMs, seriesBudget);
			// the month charts nobody looked at yet, one after the other, only while the mod has nothing else to do
			// and never right after another call: whatever the screen wants always comes first
			if (m_active && seriesBudget > 0 && wanted.empty() && m_askedNames.empty() && !m_askedSnap.on && m_askedHeadlines.empty() &&
				a_nowMs - m_lastAnswer >= kQuietMs && a_nowMs - m_lastSnap >= kQuietMs && Loaded()) {
				std::vector<int> order = a_visible;
				for (int i = 0; i < int(m_snap.rows.size()); ++i) order.push_back(i);
				for (const int c : order) {
					if (CandlesReady(c, 30)) continue;
					AskCandles(c, 30, a_nowMs, seriesBudget);
					if (seriesBudget <= 0) break;
				}
			}
			// headline texts: one at a time, the newest first
			for (auto it = m_askedHeadlines.begin(); it != m_askedHeadlines.end();)
				it = a_nowMs - it->second > kSeriesTimeoutMs ? m_askedHeadlines.erase(it) : std::next(it);
			if (m_askedHeadlines.empty()) {
				int seen = 0;
				for (const auto& n : m_snap.news) {
					if (n.session < 0 || ++seen > 8) continue;
					const std::pair key{ n.id, n.target };
					if (m_headlines.count(key)) continue;
					std::string subject;
					int         row = -1;
					for (std::size_t i = 0; i < m_snap.rows.size(); ++i)
						if (m_snap.rows[i].stable == n.target) row = int(i);
					if (n.target == -1) subject = "the market";
					else if (row >= 0) {
						const auto nm = m_names.find(n.target);
						if (nm == m_names.end()) continue;  // its name first
						subject = nm->second;
					} else if (n.target >= 100) subject = SectorName(Lang{ true }, n.target - 100, 1);
					else continue;
					m_askedHeadlines[key] = a_nowMs;
					if (!m_bridge->AskHeadline(n.id, n.target, subject)) m_headlines[key] = "";  // not offered: never again
					break;
				}
			}
		}

		SaveBooks(4);
		const bool changed = m_changed;
		m_changed = false;
		return changed;
	}

	void SsseMarket::AskHistory(int a_company, SsseBridge::History a_kind, int a_count, int64_t a_now, int& a_budget)
	{
		if (a_budget <= 0 || a_company < 0 || a_company >= int(m_snap.rows.size())) return;
		const int  stable = m_snap.rows[std::size_t(a_company)].stable;
		const auto id = SeriesId(stable, a_kind, a_count);
		if (m_askedSeries.count(id)) return;
		const auto it = m_series.find(id);
		if (it != m_series.end() && it->second.key == SessionKey()) return;
		if (it != m_series.end() && it->second.emptyAt >= 0 && a_now - it->second.emptyAt < kEmptyRetryMs) return;
		if (m_bridge->AskHistory(a_company, stable, a_kind, a_count)) {
			m_askedSeries[id] = a_now;
			--a_budget;
		}
	}

	bool SsseMarket::Waiting() const
	{
		return m_askedSnap.on || !m_askedNames.empty() || !m_askedSeries.empty() || !m_askedCandles.empty() || m_pending.on;
	}

	// ---- the books of finished sessions ----

	namespace
	{
		bool Near(double a_a, double a_b) { return std::fabs(a_a - a_b) <= 0.002 * std::max(std::fabs(a_a), std::fabs(a_b)) + 0.01; }
		std::string BookKey(int a_stable) { return "chart." + std::to_string(a_stable); }
	}

	void SsseMarket::LoadBooks()
	{
		m_books.clear();
		m_candlesDone.clear();
		m_dirty.clear();
		m_booksReady = true;
		m_bookEpoch = m_snap.epoch;
		m_lastSession = Session();
		m_booksLoaded = 0;
		if (!m_storeGet) return;
		for (const auto& r : m_snap.rows) {
			std::string v;
			if (!m_storeGet(BookKey(r.stable), v)) continue;
			// "1 epoch first", then "session open high low close" a line
			std::istringstream in(v);
			int    version = 0, first = 0;
			double epoch = 0;
			if (!(in >> version >> epoch >> first) || version != 1 || !Near(epoch, m_snap.epoch)) continue;  // another market
			Book   b;
			b.first = first;
			int    s;
			Candle c;
			while (in >> s >> c.open >> c.high >> c.low >> c.close)
				if (s < Session() && c.close > 0) b.candles[s] = c;  // a later day belongs to another moment
			m_books[r.stable] = std::move(b);
			++m_booksLoaded;
		}
	}

	void SsseMarket::SaveBooks(int a_most)
	{
		if (!m_storeSet) {
			m_dirty.clear();
			return;
		}
		while (!m_dirty.empty() && a_most-- > 0) {
			const int stable = *m_dirty.begin();
			m_dirty.erase(m_dirty.begin());
			const auto it = m_books.find(stable);
			if (it == m_books.end()) continue;
			char        buf[160];
			std::string out;
			std::snprintf(buf, sizeof(buf), "1 %.17g %d\n", m_bookEpoch, it->second.first);
			out += buf;
			// the newest 400 sessions at most (well under the store's 64 KB)
			auto from = it->second.candles.begin();
			if (it->second.candles.size() > 400) std::advance(from, std::ptrdiff_t(it->second.candles.size() - 400));
			for (auto c = from; c != it->second.candles.end(); ++c) {
				std::snprintf(buf, sizeof(buf), "%d %.8g %.8g %.8g %.8g\n", c->first, c->second.open, c->second.high, c->second.low, c->second.close);
				out += buf;
			}
			m_storeSet(BookKey(stable), out);
		}
	}

	int SsseMarket::Missing(int a_company, int a_sessions) const
	{
		if (a_company < 0 || a_company >= int(m_snap.rows.size())) return -1;
		const int  stable = m_snap.rows[std::size_t(a_company)].stable;
		const auto it = m_books.find(stable);
		const int  now = Session();
		int        from = now - a_sessions + 1;
		if (it != m_books.end()) from = std::max(from, it->second.first);
		for (int s = from; s < now; ++s)
			if (it == m_books.end() || !it->second.candles.count(s)) return s;
		return -1;
	}

	bool SsseMarket::CandlesReady(int a_company, int a_sessions) const
	{
		if (!m_have || a_company < 0 || a_company >= int(m_snap.rows.size())) return false;
		if (Missing(a_company, a_sessions) < 0) return true;
		// answered in this session counts, even with less in it (a young company): the chart shows what there is
		const auto d = m_candlesDone.find(m_snap.rows[std::size_t(a_company)].stable);
		return d != m_candlesDone.end() && d->second == Session();
	}

	void SsseMarket::AskCandles(int a_company, int a_sessions, int64_t a_now, int& a_budget)
	{
		if (a_budget <= 0 || CandlesReady(a_company, a_sessions)) return;
		const int stable = m_snap.rows[std::size_t(a_company)].stable;
		if (m_askedCandles.count(stable)) return;
		if (const auto e = m_candlesEmpty.find(stable); e != m_candlesEmpty.end() && a_now - e->second < kEmptyRetryMs) return;
		// the sessions since the oldest one missing, and two before it to see that the kept ones still match
		const int miss = Missing(a_company, a_sessions);
		const int count = std::clamp(Session() - miss + 1 + 2, 2, 30);
		if (m_bridge->AskHistory(a_company, stable, SsseBridge::History::kCandles, count)) {
			m_askedCandles[stable] = { a_now, count, Session() };
			--a_budget;
		}
	}

	void SsseMarket::OnCandles(int a_stable, int a_count, const std::vector<double>& a_values)
	{
		const auto a = m_askedCandles.find(a_stable);
		const int  asked = a != m_askedCandles.end() ? a->second.session : Session();
		if (a != m_askedCandles.end()) m_askedCandles.erase(a);
		m_changed = true;
		std::vector<Candle> got;
		for (std::size_t i = 0; i + 3 < a_values.size(); i += 4) {
			const Candle c{ a_values[i], a_values[i + 1], a_values[i + 2], a_values[i + 3] };
			if (std::isfinite(c.open) && std::isfinite(c.close) && c.close > 0) got.push_back(c);
		}
		if (got.empty()) {
			// the call may have failed while the mod was busy: ask again in a minute
			m_candlesEmpty[a_stable] = m_now;
			m_candlesDone[a_stable] = Session();
			return;
		}
		m_candlesEmpty.erase(a_stable);
		if (Session() != asked) return;  // a new session began meanwhile: asked again with the right count
		// the newest candle is the session now; if it is not, it is the one before
		int last = asked;
		for (const auto& r : m_snap.rows)
			if (r.stable == a_stable) {
				const auto& c = got.back();
				if (!Near(c.open, r.open) && !Near(c.close, r.price) && Near(c.close, r.prev)) last = asked - 1;
			}
		auto&     b = m_books[a_stable];
		const int oldest = last - int(got.size()) + 1;
		if (int(got.size()) < a_count) b.first = oldest;  // the company did not trade before
		// the kept sessions must match what the mod says now; if not, they came from another course of the market
		// and the chart is walked again in full
		bool other = false;
		for (std::size_t i = 0; i < got.size() && !other; ++i) {
			const auto k = b.candles.find(oldest + int(i));
			other = k != b.candles.end() && !Near(k->second.close, got[i].close);
		}
		if (other) b.candles.clear();
		for (std::size_t i = 0; i < got.size(); ++i)
			if (oldest + int(i) < asked) b.candles[oldest + int(i)] = got[i];  // the session now comes from the snapshot
		if (!other) m_candlesDone[a_stable] = asked;
		m_dirty.insert(a_stable);
	}

	bool SsseMarket::TakeTrade(TradeNotice& a_out)
	{
		if (m_notices.empty()) return false;
		a_out = m_notices.front();
		m_notices.erase(m_notices.begin());
		return true;
	}

	const SsseMarket::Series* SsseMarket::Find(int a_company, SsseBridge::History a_kind, int a_count) const
	{
		if (a_company < 0 || a_company >= int(m_snap.rows.size())) return nullptr;
		const auto it = m_series.find(SeriesId(m_snap.rows[std::size_t(a_company)].stable, a_kind, a_count));
		return it == m_series.end() || it->second.values.empty() ? nullptr : &it->second;
	}

	Quote SsseMarket::QuoteOf(int a_company) const
	{
		Quote q;
		if (a_company < 0 || a_company >= int(m_snap.rows.size())) return q;
		const auto& r = m_snap.rows[std::size_t(a_company)];
		q.price = r.price;
		q.prevClose = r.prev;
		q.high = r.high > 0 ? r.high : r.price;
		q.low = r.low > 0 ? r.low : r.price;
		return q;
	}

	std::vector<double> SsseMarket::History(int a_company, Range a_range) const
	{
		const int  range = a_range == Range::kDay ? 0 : a_range == Range::kWeek ? 1 : 2;
		if (range > 0) {
			// the closes of the session candles
			const auto cs = Candles(a_company, a_range);
			if (cs.size() >= 2) {
				std::vector<double> v;
				for (const auto& c : cs) v.push_back(c.close);
				return v;
			}
			const auto q = QuoteOf(a_company);
			if (q.price <= 0) return {};
			return { q.price, q.price };
		}
		const auto kind = SsseBridge::History::kIntraday;
		const int  count = 0;
		const auto s = Find(a_company, kind, count);
		if (!s || s->key != SessionKey()) m_wanted.emplace_back(a_company, range);
		if (s) {
			auto v = s->values;
			// the newest point is the price now
			const auto q = QuoteOf(a_company);
			if (range == 0 && q.price > 0) v.back() = q.price;
			return v;
		}
		const auto q = QuoteOf(a_company);
		if (q.price <= 0) return {};
		if (range == 0) return { q.prevClose > 0 ? q.prevClose : q.price, q.price };
		return { q.price, q.price };
	}

	std::vector<double> SsseMarket::Spark(int a_company, int /*a_count*/) const
	{
		const auto s = Find(a_company, SsseBridge::History::kIntraday, 0);
		const auto q = QuoteOf(a_company);
		if (s && s->values.size() >= 2) {
			auto v = s->values;
			if (q.price > 0) v.back() = q.price;
			return v;
		}
		return { q.prevClose > 0 ? q.prevClose : q.price, q.price };
	}

	double SsseMarket::Cash() const { return M(8); }

	TradeResult SsseMarket::Trade(int a_company, int a_qty)
	{
		TradeResult r;
		if (State() != MarketState::kReady) {
			r.code = TradeResult::kOffline;
			return r;
		}
		if (m_pending.on) {
			r.code = TradeResult::kRejected;
			return r;
		}
		if (a_company < 0 || a_company >= int(m_snap.rows.size()) || a_qty == 0) {
			r.code = TradeResult::kBadQty;
			return r;
		}
		if (!IsOpen()) {
			r.code = TradeResult::kClosed;
			return r;
		}
		const auto&  row = m_snap.rows[std::size_t(a_company)];
		const double gross = std::round(row.price) * double(std::abs(a_qty));
		r.fee = FeeFor(gross);
		if (a_qty > 0) {
			if (a_qty > MaxBuy(a_company)) {
				r.code = gross + r.fee > Cash() ? TradeResult::kNoMoney : TradeResult::kBadQty;
				return r;
			}
			r.total = gross + r.fee;
		} else {
			if (-a_qty > row.held) {
				r.code = TradeResult::kNoShares;
				return r;
			}
			r.total = std::max(0.0, gross - r.fee);
		}
		if (!m_bridge->AskTrade(a_company, row.stable, a_qty)) {
			r.code = TradeResult::kOffline;
			return r;
		}
		m_pending = { true, a_company, row.stable, a_qty, r.total, r.fee, m_now };
		r.code = TradeResult::kPending;
		return r;
	}

	std::vector<std::pair<int, double>> SsseMarket::Movers(int a_count) const
	{
		std::vector<std::pair<int, double>> all;
		for (int i = 0; i < int(m_snap.rows.size()); ++i)
			if (m_snap.rows[std::size_t(i)].listed) all.emplace_back(i, QuoteOf(i).ChangePct());
		std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return std::fabs(a.second) > std::fabs(b.second); });
		if (int(all.size()) > a_count) all.resize(std::size_t(a_count));
		return all;
	}

	double SsseMarket::UtNow() const
	{
		double h = M(1) + std::max(0.0, m_time - m_snapTime);
		h -= std::floor(h / 24.0) * 24.0;
		return h;
	}

	bool SsseMarket::IsOpen() const { return State() == MarketState::kReady && M(0) == 1; }

	int SsseMarket::HourOfDay() const { return std::clamp(int(std::floor(UtNow())), 0, 23); }

	int SsseMarket::MinuteOfHour() const
	{
		const double h = UtNow();
		return std::clamp(int(std::floor((h - std::floor(h)) * 60.0 + 1e-6)), 0, 59);
	}

	double SsseMarket::UntilOpen() const
	{
		if (IsOpen() || !m_have) return 0.0;
		return std::max(0.0, M(4) - std::max(0.0, m_time - m_snapTime));
	}

	double SsseMarket::FeeFor(double a_value) const
	{
		if (a_value <= 0) return 0.0;
		return std::max(std::ceil(a_value * M(9)), std::round(M(10)));
	}

	int SsseMarket::MaxBuy(int a_company) const
	{
		if (a_company < 0 || a_company >= int(m_snap.rows.size())) return 0;
		const auto& r = m_snap.rows[std::size_t(a_company)];
		if (!r.listed) return 0;
		const double p = std::round(r.price);
		if (p <= 0) return 0;
		const double cash = Cash();
		int          q = int(std::floor(cash / (p * (1.0 + M(9)))));
		while (q > 0 && p * q + FeeFor(p * q) > cash) --q;
		const int limit = r.outstanding > 0 ? r.outstanding : int(M(14));
		if (limit > 0) q = std::min(q, limit - r.held);
		return std::max(0, q);
	}

	int SsseMarket::DaySlots() const
	{
		const int slots = int(M(7));
		return slots > 0 && slots <= 48 ? slots + 1 : 9;
	}

	std::vector<std::pair<int, int>> SsseMarket::DayMarks() const
	{
		std::vector<std::pair<int, int>> out;
		const int slots = DaySlots() - 1;
		const int step = slots > 8 ? slots / 4 : 2;
		for (int s = step; s < slots; s += step) out.emplace_back(s, s * 24 / slots);
		return out;
	}

	std::vector<Candle> SsseMarket::Candles(int a_company, Range a_range) const
	{
		if (a_range == Range::kDay) return Market::Candles(a_company, a_range);
		std::vector<Candle> out;
		if (a_company < 0 || a_company >= int(m_snap.rows.size())) return out;
		const int n = a_range == Range::kWeek ? 7 : 30;
		if (!CandlesReady(a_company, n)) m_wanted.emplace_back(a_company, a_range == Range::kWeek ? 1 : 2);
		const auto& r = m_snap.rows[std::size_t(a_company)];
		const auto  b = m_books.find(r.stable);
		const int   now = Session();
		if (b != m_books.end())
			for (auto it = b->second.candles.lower_bound(now - n + 1); it != b->second.candles.end() && it->first < now; ++it) out.push_back(it->second);
		// the session now, from the prices
		if (r.price > 0) {
			Candle c;
			c.open = r.open > 0 ? r.open : r.prev > 0 ? r.prev : r.price;
			c.close = r.price;
			c.high = std::max({ c.open, c.close, r.high });
			c.low = std::min({ c.open, c.close, r.low > 0 ? r.low : r.price });
			out.push_back(c);
		}
		return out;
	}

	int64_t SsseMarket::FirstWait() const { return !m_have && m_askedSnap.on ? std::max<int64_t>(0, m_now - m_askedSnap.at) : -1; }

	bool SsseMarket::HistoryReady(int a_company, Range a_range) const
	{
		// answered counts, even with nothing in it (a company without trades yet): the chart then shows what it has
		if (!m_have || a_company < 0 || a_company >= int(m_snap.rows.size())) return false;
		const int stable = m_snap.rows[std::size_t(a_company)].stable;
		if (a_range == Range::kDay) return m_series.count(SeriesId(stable, SsseBridge::History::kIntraday, 0)) > 0;
		return CandlesReady(a_company, a_range == Range::kWeek ? 7 : 30);
	}

	void SsseMarket::OnHeadline(int a_id, int a_target, const std::string& a_text)
	{
		m_askedHeadlines.erase({ a_id, a_target });
		std::string t = a_text;
		while (!t.empty() && std::isspace(static_cast<unsigned char>(t.back()))) t.pop_back();
		if (t.empty()) return;
		m_headlines[{ a_id, a_target }] = t;
		m_changed = true;
	}

	std::vector<Market::Headline> SsseMarket::Headlines() const
	{
		std::vector<Headline> out;
		for (const auto& n : m_snap.news) {
			if (n.session < 0) continue;  // "priced in" long ago
			const auto it = m_headlines.find({ n.id, n.target });
			if (it == m_headlines.end() || it->second.empty()) continue;
			Headline h;
			h.text = it->second;
			h.move = std::exp(n.mag) - 1.0;
			h.world = n.id >= 1000 && n.id < 1200;
			for (std::size_t i = 0; i < m_snap.rows.size(); ++i)
				if (m_snap.rows[i].stable == n.target) h.company = int(i);
			out.push_back(std::move(h));
			if (out.size() >= 8) break;
		}
		return out;
	}

	int SsseMarket::CloseHour() const { return m_have ? int(M(3)) : kCloseHour; }

	bool SsseMarket::Loaded() const
	{
		if (!m_have) return false;
		for (const auto& r : m_snap.rows)
			if (!m_names.count(r.stable)) return false;
		return true;
	}

	void SsseMarket::Progress(int& a_done, int& a_total) const
	{
		a_total = 1 + std::max<int>(int(m_snap.rows.size()), 64);
		a_done = m_have ? 1 : 0;
		for (const auto& r : m_snap.rows)
			if (m_names.count(r.stable)) ++a_done;
		if (m_have) a_total = 1 + int(m_snap.rows.size());
	}

	std::string SsseMarket::Cache() const
	{
		std::string out;
		for (const auto& [id, name] : m_names) {
			if (name.find('\n') != std::string::npos || name.find('\t') != std::string::npos) continue;
			out += std::to_string(id) + "\t" + name + "\n";
		}
		return out;
	}

	void SsseMarket::LoadCache(const std::string& a_text)
	{
		std::size_t start = 0;
		while (start < a_text.size()) {
			std::size_t end = a_text.find('\n', start);
			if (end == std::string::npos) end = a_text.size();
			const std::string line = a_text.substr(start, end - start);
			const auto        tab = line.find('\t');
			if (tab != std::string::npos && tab > 0) {
				const int id = std::atoi(line.substr(0, tab).c_str());
				if (id >= 0 && tab + 1 < line.size()) m_names[id] = line.substr(tab + 1);
			}
			start = end + 1;
		}
		Rebuild();
	}
}
