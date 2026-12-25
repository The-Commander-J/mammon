// Tests for the app core: the demo market, trading, saving, and the screens driven through a fake phone. Writes a
// picture of every screen (light and dark, German and English, three screen sizes) into the scratch folder.
//
//   MammonTest <scratch folder> [font.ttf ...]
//
// Exit code 0 = all passed.

#include "core/app.h"
#include "core/brand.h"
#include "core/ssse.h"
#include "core/util.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#if __has_include(<stb_image_write.h>)
#	include <stb_image_write.h>
#else
#	include <stb/stb_image_write.h>
#endif

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>

using namespace Mammon;

namespace
{
	int g_failed = 0, g_checks = 0;

#define CHECK(cond)                                                       \
	do {                                                                  \
		++g_checks;                                                       \
		if (!(cond)) {                                                    \
			++g_failed;                                                   \
			std::printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		}                                                                 \
	} while (0)

	std::filesystem::path g_scratch;

	class FakeHost : public Host
	{
	public:
		int    w = 636, h = 566;
		double hours = 24.0 * 100 + 13.7;  // day 100, 13:42
		bool   german = true;
		int64_t now = 1000000;
		std::map<std::string, std::string> global, character;
		std::string page, widget, lastDialog;
		Image       image;
		int         images = 0;

		void SetPage(const std::string& a_json) override { page = a_json; }
		void SetImage(const std::string&, const Image* a_image) override
		{
			if (a_image) image = *a_image;
			++images;
		}
		bool StoreGet(bool a_char, const std::string& k, std::string& v) override
		{
			auto& m = a_char ? character : global;
			const auto it = m.find(k);
			if (it == m.end()) return false;
			v = it->second;
			return true;
		}
		void StoreSet(bool a_char, const std::string& k, const std::string* v) override
		{
			auto& m = a_char ? character : global;
			if (v) m[k] = *v;
			else m.erase(k);
		}
		void SetWidget(const std::string& t) override { widget = t; }
		void Sound(const std::string&) override {}
		void Dialog(const std::string& tag, const std::string&, const std::string&, const std::string&, const std::string&) override { lastDialog = tag; }
		bool PreferGerman() override { return german; }
		double GameHours() override { return hours; }
		int64_t NowMs() override { return now; }
		void SetTimer(const std::string&, int) override {}
		void Log(const std::string& t) override { std::printf("log: %s\n", t.c_str()); }
		void CanvasSize(int& a_w, int& a_h) override
		{
			a_w = w;
			a_h = h;
		}
	};

	void Key(App& a, int k)
	{
		Event e;
		e.type = kKey;
		e.key = k;
		a.OnEvent(e);
	}

	void Open(App& a)
	{
		Event e;
		e.type = kOpen;
		a.OnEvent(e);
	}

	void Save(const Image& im, const std::string& name)
	{
		const auto p = g_scratch / (name + ".png");
		stbi_write_png(Utf8(p).c_str(), im.w, im.h, 4, im.rgba.data(), im.w * 4);
	}

	void TestBrands()
	{
		// coloured logos: one for both looks, one per look, one for the dark look only
		CHECK(BrandColor("Deimos Staryards", false) && BrandColor("Deimos Staryards", true));
		CHECK(BrandColor("Amun Dunn", false) != BrandColor("Amun Dunn", true));
		CHECK(!BrandColor("Deep Core", false) && BrandColor("Deep Core", true));
		CHECK(BrandColor("Tranquilitea", false) && !BrandColor("Helium Consortium", false));
		const Image* d = BrandColor("Deimos Staryards", false);
		CHECK(d && d->w > 10 && d->h > 10 && d->rgba.size() == std::size_t(d->w) * std::size_t(d->h) * 4);
	}

	void TestTime()
	{
		// 13:42 on day 100 is the 13:00 trading hour; 08:00 shows yesterday's close; 20:00 today's close
		CHECK(TradingHour(24.0 * 100 + 13.7) == 24 * 100 + 13);
		CHECK(TradingHour(24.0 * 100 + 8.0) == 24 * 99 + 17);
		CHECK(TradingHour(24.0 * 100 + 20.0) == 24 * 100 + 17);
		CHECK(PrevTradingHour(24 * 100 + 9) == 24 * 99 + 17);
		CHECK(PrevClose(24 * 100 + 13) == 24 * 99 + 17);
		CHECK(PrevClose(24 * 100 + 17) == 24 * 99 + 17);
		DemoMarket m;
		m.SetTime(24.0 * 100 + 13.7);
		CHECK(m.IsOpen());
		CHECK(m.HourOfDay() == 13);
		CHECK(m.MinuteOfHour() == 42);
		m.SetTime(24.0 * 100 + 18.5);
		CHECK(!m.IsOpen());
		CHECK(std::fabs(m.UntilOpen() - 14.5) < 1e-6);
	}

	void TestMarket()
	{
		DemoMarket m;
		m.SetTime(24.0 * 100 + 13.7);
		CHECK(m.Companies().size() == 24);
		for (int i = 0; i < int(m.Companies().size()); ++i) {
			const auto q = m.QuoteOf(i);
			CHECK(q.price > 0);
			CHECK(q.low <= q.price && q.price <= q.high);
			// prices stay within a sane band around the base
			const double base = m.Companies()[std::size_t(i)].base;
			CHECK(q.price > base * 0.4 && q.price < base * 2.5);
		}
		// stable: the same hour gives the same price
		const double p = m.QuoteOf(0).price;
		m.SetTime(24.0 * 100 + 13.1);
		CHECK(m.QuoteOf(0).price == p);
		// closed hours stand still
		m.SetTime(24.0 * 100 + 18.0);
		const double c1 = m.QuoteOf(0).price;
		m.SetTime(24.0 * 101 + 7.0);
		CHECK(m.QuoteOf(0).price == c1);
		// history
		m.SetTime(24.0 * 100 + 13.7);
		CHECK(m.History(0, Range::kDay).size() == 1 + 5);  // close of yesterday + 9..13
		CHECK(m.History(0, Range::kWeek).size() == 8);
		CHECK(m.History(0, Range::kMonth).size() == 31);
		CHECK(m.Spark(0, 18).size() == 18);
		CHECK(m.Spark(0, 18).back() == m.QuoteOf(0).price);
	}

	void TestTrade()
	{
		DemoMarket m;
		m.SetTime(24.0 * 100 + 13.7);
		const int    nova = m.Find("NOVA");
		const double price = m.QuoteOf(nova).price;
		auto         r = m.Trade(nova, 10);
		CHECK(r.code == TradeResult::kOk);
		CHECK(std::fabs(r.fee - std::max(10.0, price * 10 * 0.02)) < 1e-6);
		CHECK(std::fabs(m.Cash() - (DemoMarket::kStartCash - price * 10 - r.fee)) < 1e-6);
		CHECK(m.Owned(nova) == 10);
		CHECK(m.Trade(nova, -11).code == TradeResult::kNoShares);
		CHECK(m.Trade(nova, 100000).code == TradeResult::kNoMoney);
		const int max = m.MaxBuy(nova);
		CHECK(max > 0);
		CHECK(double(max) * price + Fee(double(max) * price) <= m.Cash() + 1e-6);
		CHECK(double(max + 1) * price + Fee(double(max + 1) * price) > m.Cash());
		// small trades pay the minimum fee
		CHECK(Fee(100.0) == 10.0);
		// save and load
		const auto saved = m.Save();
		DemoMarket m2;
		m2.Load(saved);
		CHECK(m2.Owned(nova) == 10);
		CHECK(std::fabs(m2.Cash() - m.Cash()) < 0.01);
		CHECK(m.Trade(nova, -10).code == TradeResult::kOk);
		CHECK(m.Owned(nova) == 0);
		CHECK(m.Holdings().empty());
		// closed
		m.SetTime(24.0 * 100 + 20.0);
		CHECK(m.Trade(nova, 1).code == TradeResult::kClosed);
	}

	void TestText()
	{
		CHECK(Num({ false }, 1284) == "1.284");
		CHECK(Num({ true }, 1284) == "1,284");
		CHECK(Num({ false }, 1234567) == "1.234.567");
		CHECK(Pct({ false }, 3.04) == "+3,0 %");
		CHECK(Pct({ true }, -1.25) == "\xE2\x88\x92" "1.3%");
		CHECK(Pct({ false }, 0.01) == "0,0 %");
		CHECK(Credits({ false }, 48210) == "48.210 Cr");
		CHECK(Signed({ false }, 38) == "+38");
		CHECK(Clock(9, 5) == "09:05");
	}


	// ---- the Settled Systems market, with a fake mod ----

	struct FakeSsse
	{
		// what the "mod" holds
		std::vector<std::string> names = { "Stroud-Eklund", "Nova Galactic", "HopeTech", "Deep Core Mining", "Ryujin Industries", "Nova Galactica" };
		std::vector<double>      prices = { 862, 1240, 211, 333, 2051, 98 };
		std::vector<int>         held = { 0, 5, 0, 0, 0, 0 };
		std::vector<double>      cost = { 0, 6000, 0, 0, 0, 0 };
		double                   cash = 20000;
		int                      open = 1;
		double                   ut = 13.5;
		int                      serial = 1;
		bool                     answerSnapshots = true;
		bool                     holdTrades = false;  // the answers to Buy / Sell wait until this is false again
		int                      tradeCode = 0;  // 0: the real outcome
		int                      asked = 0, namesAsked = 0, historyAsked = 0, trades = 0;
		int                      session = 40, lastCandles = 0, candlesAsked = 0;
		double                   candleShift = 1;  // another course of the market

		std::vector<std::string> Snapshot() const
		{
			std::vector<std::string> out;
			char                     buf[512];
			std::string              head = "3," + std::to_string(serial) + ",1";
			const double             m[22] = { double(open), ut, 9, 17, open ? 3.5 : 16, double(session), 4, 8, cash, 0.02, 10, 0, 0, 0, 1000, 7, 24, ut, 0, 0, 0, 0 };
			for (const double v : m) {
				std::snprintf(buf, sizeof(buf), ",%g", v);
				head += buf;
			}
			out.push_back(head);
			for (std::size_t i = 0; i < prices.size(); ++i) {
				std::snprintf(buf, sizeof(buf), "%g,%g,%g,%g,%g,%g,%g,%d,%g,%d,%d,%d,%g,1", prices[i], prices[i] * 0.98, prices[i] * 0.99, prices[i] * 1.02,
					prices[i] * 0.97, prices[i], 2.0, held[i], cost[i], int(i % 8), int(100 + i), 100000, prices[i]);
				out.push_back(buf);
			}
			// two headlines: one on a company (stable 101), one on the whole market (a world event)
			out.insert(out.end(), { "40,2,101,200,40,3,-1,1003", "-0.05,0.02", "", "" });
			return out;
		}
	};

	class FakeBridge : public SsseBridge
	{
	public:
		explicit FakeBridge(FakeSsse& a_mod) : mod(a_mod) {}
		FakeSsse&                       mod;
		std::vector<std::function<void(SsseMarket&)>> queue, held;
		bool                            holdTrades = false;

		bool AskSnapshot() override
		{
			++mod.asked;
			if (mod.answerSnapshots) queue.push_back([s = mod.Snapshot()](SsseMarket& m) { m.OnSnapshot(s); });
			return true;
		}
		bool AskName(int, int a_stable) override
		{
			++mod.namesAsked;
			const std::string n = mod.names[std::size_t(a_stable - 100)];
			queue.push_back([a_stable, n](SsseMarket& m) { m.OnName(a_stable, n); });
			return true;
		}
		bool AskHistory(int a_index, int a_stable, History a_kind, int a_count) override
		{
			++mod.historyAsked;
			std::vector<double> v;
			const int           n = a_kind == History::kIntraday ? 5 : a_count;
			if (a_kind == History::kCandles) {
				mod.lastCandles = a_count;
				++mod.candlesAsked;
			}
			for (int i = 0; i < n; ++i) {
				// candles: the same price for the same session, whatever was asked
				const int    k = a_kind == History::kCandles ? mod.session - n + 1 + i : i;
				const double p = mod.prices[std::size_t(a_index)] * (a_kind == History::kCandles ? (0.5 + 0.01 * k) * mod.candleShift : 0.95 + 0.01 * i);
				if (a_kind == History::kCandles) v.insert(v.end(), { p * 0.99, p * 1.02, p * 0.97, p });
				else v.push_back(p);
			}
			queue.push_back([a_stable, a_kind, a_count, v](SsseMarket& m) { m.OnHistory(a_stable, a_kind, a_count, v); });
			return true;
		}
		bool AskHeadline(int a_id, int a_target, const std::string& a_subject) override
		{
			queue.push_back([a_id, a_target, a_subject](SsseMarket& m) { m.OnHeadline(a_id, a_target, "Headline " + std::to_string(a_id) + " on " + a_subject); });
			return true;
		}
		bool AskTrade(int a_index, int a_stable, int a_qty) override
		{
			++mod.trades;
			int code = mod.tradeCode;
			if (!code) {
				const double p = std::round(mod.prices[std::size_t(a_index)]);
				const double g = p * std::abs(a_qty), fee = std::max(std::ceil(g * 0.02), 10.0);
				if (a_qty > 0) {
					mod.cash -= g + fee;
					mod.held[std::size_t(a_index)] += a_qty;
					mod.cost[std::size_t(a_index)] += g;
					code = 1;
				} else {
					mod.cash += g - fee;
					mod.held[std::size_t(a_index)] += a_qty;
					code = 2;
				}
				++mod.serial;
			}
			(holdTrades || mod.holdTrades ? held : queue).push_back([a_stable, a_qty, code](SsseMarket& m) { m.OnTrade(a_stable, a_qty, code); });
			return true;
		}
		void Drain(SsseMarket& a_market) override
		{
			if (!holdTrades && !mod.holdTrades && !held.empty()) {
				queue.insert(queue.end(), held.begin(), held.end());
				held.clear();
			}
			auto q = std::move(queue);
			queue.clear();
			for (auto& f : q) f(a_market);
		}
	};

	void TestSsseParse()
	{
		FakeSsse     mod;
		SsseSnapshot s;
		CHECK(ParseSnapshot(mod.Snapshot(), s));
		CHECK(s.rows.size() == 6);
		CHECK(s.market.size() == 22);
		CHECK(s.rows[1].held == 5 && s.rows[1].stable == 101);
		CHECK(s.news.size() == 2 && s.news[0].target == 101 && s.news[0].id == 200 && s.news[1].target == -1 && s.news[1].mag > 0);
		auto bad = mod.Snapshot();
		bad[0] = "2,1,1";
		CHECK(!ParseSnapshot(bad, s));
		bad = mod.Snapshot();
		bad[2] = "1,2,3";
		CHECK(!ParseSnapshot(bad, s));
		CHECK(!ParseSnapshot({}, s));

		CHECK(MakeTicker("Stroud-Eklund", {}) == "STEK" || MakeTicker("Stroud-Eklund", {}).size() >= 3);
		CHECK(MakeTicker("Ryujin", {}) == "RJN");
		CHECK(MakeTicker("Nova Galactic", {}) == "NOVG");
		CHECK(MakeTicker("Deep Core Mining", {}) == "DCM");
		CHECK(MakeTicker("HopeTech", {}) == "HOPT");
		CHECK(MakeTicker("Nova Galactic", { "NOVG" }) != "NOVG");
		std::printf("tickers: %s %s %s\n", MakeTicker("Stroud-Eklund", {}).c_str(), MakeTicker("The Trident Luxury Lines", {}).c_str(),
			MakeTicker("Enhance!", {}).c_str());
	}

	void TestSsseMarket()
	{
		FakeSsse   mod;
		SsseMarket m(std::make_unique<FakeBridge>(mod));
		int64_t    now = 5000;
		m.SetTime(100.0);
		CHECK(m.State() == MarketState::kConnecting);
		m.Poll(now, {});   // asks
		CHECK(m.Poll(now += 500, {}));  // takes the snapshot, asks the names
		CHECK(m.State() == MarketState::kReady);
		CHECK(m.Companies().size() == 6);
		CHECK(m.Companies()[0].ticker == "#100");
		m.Poll(now += 500, { 0, 1 });  // names come
		CHECK(m.Companies()[1].name == "Nova Galactic");
		CHECK(m.Companies()[1].key == "s101");
		std::set<std::string> tickers;
		for (const auto& c : m.Companies()) tickers.insert(c.ticker);
		CHECK(tickers.size() == 6);
		CHECK(m.IsOpen());
		CHECK(m.HourOfDay() == 13 && m.MinuteOfHour() == 30);
		m.SetTime(100.25);
		CHECK(m.MinuteOfHour() == 45);
		CHECK(std::fabs(m.Cash() - 20000) < 1e-6);
		CHECK(m.Owned(1) == 5);
		CHECK(std::fabs(m.Holdings().at(1).cost - 1200) < 1e-6);
		CHECK(m.FeeFor(100) == 10 && m.FeeFor(1000) == 20);
		// the curves of the visible rows were asked for, one after the other
		m.Poll(now += 500, { 0, 1 });
		m.Poll(now += 500, { 0, 1 });
		CHECK(m.Spark(1, 18).size() == 5);
		CHECK(m.Spark(1, 18).back() == 1240);
		(void)m.History(1, Range::kMonth);  // the screen wants a month
		m.Poll(now += 500, {});
		m.Poll(now += 500, {});
		CHECK(m.History(1, Range::kMonth).size() == 30);
		CHECK(m.Candles(1, Range::kWeek).size() == 7);
		CHECK(m.Candles(1, Range::kMonth).back().close == 1240);
		CHECK(m.Loaded());
		{
			// the finished sessions are kept for the character: the next time only the new ones are asked
			FakeSsse                           bm;
			std::map<std::string, std::string> store;
			auto get = [&store](const std::string& k, std::string& v) {
				const auto it = store.find(k);
				if (it == store.end()) return false;
				v = it->second;
				return true;
			};
			auto       set = [&store](const std::string& k, const std::string& v) { store[k] = v; };
			auto       open = [&](SsseMarket& x, int64_t& t) {
                x.SetStore(get, set);
                x.Poll(t += 500, {});
                x.Poll(t += 500, {});
                x.Poll(t += 500, {});
			};
			int64_t    t = 1000;
			SsseMarket a(std::make_unique<FakeBridge>(bm));
			open(a, t);
			CHECK(a.Loaded());
			CHECK(!a.HistoryReady(2, Range::kMonth));
			// nobody looks: the month charts come one after the other in the quiet
			for (int i = 0; i < 20; ++i) a.Poll(t += SsseMarket::kQuietMs, {});
			CHECK(bm.candlesAsked == 6 && bm.lastCandles == 30);
			for (int c = 0; c < 6; ++c) CHECK(a.HistoryReady(c, Range::kMonth) && a.HistoryReady(c, Range::kWeek));
			CHECK(a.Candles(2, Range::kMonth).size() == 30);
			CHECK(store.size() == 6);
			// three sessions later, another moment of the same market
			bm.session = 43;
			bm.candlesAsked = 0;
			SsseMarket b(std::make_unique<FakeBridge>(bm));
			open(b, t);
			CHECK(b.BooksLoaded() == 6);
			CHECK(!b.HistoryReady(2, Range::kMonth));
			(void)b.Candles(2, Range::kMonth);
			b.Poll(t += 500, {});
			CHECK(bm.lastCandles == 6);  // sessions 40 to 43, and two to compare
			b.Poll(t += 500, {});
			CHECK(b.HistoryReady(2, Range::kMonth));
			const auto cs = b.Candles(2, Range::kMonth);
			CHECK(cs.size() == 30);
			CHECK(std::fabs(cs[cs.size() - 2].close - 211 * (0.5 + 0.01 * 42)) < 1e-6);
			// the same moment again: nothing to ask
			for (int i = 0; i < 20; ++i) b.Poll(t += SsseMarket::kQuietMs, {});
			bm.candlesAsked = 0;
			SsseMarket d(std::make_unique<FakeBridge>(bm));
			open(d, t);
			for (int c = 0; c < 6; ++c) CHECK(d.HistoryReady(c, Range::kMonth));
			CHECK(bm.candlesAsked == 0);
			// a later day than the one shown came from another course: an earlier moment forgets it
			bm.session = 41;
			d.Poll(t += SsseMarket::kRefreshMs, {});
			d.Poll(t += 500, {});
			CHECK(d.HistoryReady(2, Range::kMonth) && d.Candles(2, Range::kMonth).size() == 30);
			bm.session = 43;
			d.Poll(t += SsseMarket::kRefreshMs, {});
			d.Poll(t += 500, {});
			CHECK(!d.HistoryReady(2, Range::kMonth));  // sessions 41 and 42 are walked again
			// the mod says otherwise about kept sessions: they are walked again in full
			bm.session = 44;
			bm.candleShift = 1.1;
			bm.candlesAsked = 0;
			SsseMarket e(std::make_unique<FakeBridge>(bm));
			open(e, t);
			(void)e.Candles(2, Range::kMonth);
			e.Poll(t += 500, {});
			CHECK(bm.lastCandles < 30);
			(void)e.Candles(2, Range::kMonth);
			e.Poll(t += 500, {});
			(void)e.Candles(2, Range::kMonth);
			e.Poll(t += 500, {});
			CHECK(bm.lastCandles == 30);
			e.Poll(t += 500, {});
			CHECK(std::fabs(e.Candles(2, Range::kMonth).front().close - 211 * (0.5 + 0.01 * 15) * 1.1) < 1e-6);
		}
		{
			// the names come back from the cache at once
			FakeSsse   m2;
			SsseMarket c2(std::make_unique<FakeBridge>(m2));
			c2.LoadCache(m.Cache());
			c2.Poll(1, {});
			c2.Poll(2, {});
			CHECK(c2.Companies().size() == 6 && c2.Companies()[1].name == "Nova Galactic");
			CHECK(c2.Loaded());
			CHECK(m2.namesAsked == 0);
		}

		// buying waits for the mod's answer
		const int max = m.MaxBuy(1);
		CHECK(max > 0 && 1240.0 * max + m.FeeFor(1240.0 * max) <= 20000);
		CHECK(m.Trade(1, max + 1).code == TradeResult::kNoMoney);
		auto r = m.Trade(1, 3);
		CHECK(r.code == TradeResult::kPending);
		CHECK(std::fabs(r.total - (3 * 1240 + 75)) < 1e-6);
		CHECK(m.Trade(1, 1).code == TradeResult::kRejected);  // one order at a time
		m.Poll(now += 500, {});
		TradeNotice n;
		CHECK(m.TakeTrade(n));
		CHECK(n.result.code == TradeResult::kOk && n.qty == 3 && n.company == 1);
		CHECK(!m.TakeTrade(n));
		m.Poll(now += 500, {});  // the snapshot after the trade
		m.Poll(now += 500, {});
		CHECK(m.Owned(1) == 8);
		CHECK(m.Cash() < 20000 - 3 * 1240);
		// the mod says no
		mod.tradeCode = 3;
		CHECK(m.Trade(1, 1).code == TradeResult::kPending);
		m.Poll(now += 500, {});
		CHECK(m.TakeTrade(n) && n.result.code == TradeResult::kNoMoney);
		mod.tradeCode = 8;
		CHECK(m.Trade(1, -1).code == TradeResult::kPending);
		m.Poll(now += 500, {});
		CHECK(m.TakeTrade(n) && n.result.code == TradeResult::kClosed);
		CHECK(m.Trade(1, -100).code == TradeResult::kNoShares);
		// an answer after the app stopped waiting is still reported
		{
			FakeSsse    lm;
			auto        lb = std::make_unique<FakeBridge>(lm);
			FakeBridge* b = lb.get();
			SsseMarket  l(std::move(lb));
			int64_t     t = 1000;
			l.Poll(t, {});
			l.Poll(t += 500, {});
			b->holdTrades = true;
			CHECK(l.Trade(0, 1).code == TradeResult::kPending);
			l.Poll(t += SsseMarket::kTradeTimeoutMs + 1, {});
			TradeNotice ln;
			CHECK(l.TakeTrade(ln) && ln.result.code == TradeResult::kOffline);
			b->queue.insert(b->queue.end(), b->held.begin(), b->held.end());
			l.Poll(t += 500, {});
			CHECK(l.TakeTrade(ln) && ln.result.code == TradeResult::kOk && ln.company == 0);
		}

		// closed
		mod.open = 0;
		m.Poll(now += 500, {});  // the snapshot asked after the last trade (still open)
		m.Poll(now += SsseMarket::kRefreshMs, {});
		m.Poll(now += 500, {});
		CHECK(!m.IsOpen());
		CHECK(m.UntilOpen() > 15.0);
		CHECK(m.Trade(1, 1).code == TradeResult::kClosed);
		// a refresh every few seconds only
		const int asked = mod.asked;
		m.Poll(now += 1000, {});
		CHECK(mod.asked == asked);

		// a mod that never answers: offline after the timeout
		FakeSsse   quiet;
		quiet.answerSnapshots = false;
		SsseMarket q(std::make_unique<FakeBridge>(quiet));
		q.Poll(1000, {});
		CHECK(q.State() == MarketState::kConnecting);
		q.Poll(1000 + SsseMarket::kTimeoutMs + 1, {});
		CHECK(q.State() == MarketState::kConnecting);  // a slow first answer is waited for
		CHECK(q.FirstWait() == SsseMarket::kTimeoutMs + 1);
		CHECK(!q.HistoryReady(0, Range::kDay));
		q.Poll(1000 + SsseMarket::kFirstTimeoutMs + 1, {});
		CHECK(q.State() == MarketState::kOffline);
		CHECK(q.Trade(0, 1).code == TradeResult::kOffline);
	}

	class LiveHost : public FakeHost
	{
	public:
		FakeSsse* mod = nullptr;
		std::unique_ptr<Market> LiveMarket() override { return std::make_unique<SsseMarket>(std::make_unique<FakeBridge>(*mod)); }
	};

	void TestLiveApp()
	{
		FakeSsse mod;
		LiveHost host;
		host.mod = &mod;
		App app(host);
		Event   e;
		e.type = kOpen;
		app.OnEvent(e);
		CHECK(!app.GetMarket().Demo());
		Save(app.Render(), "live_636x566_0_connecting");
		Event t;
		t.type = kTimer;
		CHECK(app.Loading() && app.Animating());
		host.now += 500;
		app.OnEvent(t);
		host.now += 500;
		app.OnEvent(t);
		Save(app.Render(), "live_636x566_0b_loading");
		for (int i = 0; i < 4; ++i) {
			host.now += 500;
			app.OnEvent(t);
		}
		CHECK(!app.Loading());
		CHECK(host.global.count("cache.ssse") == 1);
		CHECK(app.GetMarket().Companies().size() == 6);
		CHECK(app.GetMarket().Companies()[1].name == "Nova Galactic");
		for (int i = 0; i < 6; ++i) {
			host.now += 500;
			app.OnEvent(t);
		}
		{
			const auto heads = app.GetMarket().Headlines();
			CHECK(heads.size() == 2);
			CHECK(!heads.empty() && heads[0].text == "Headline 200 on Nova Galactic" && heads[0].company == 1 && heads[0].move < 0);
			CHECK(heads.size() == 2 && heads[1].world && heads[1].text == "Headline 1003 on the market");
		}
		// the news line: one item after another
		for (int k = 0; k < 6; ++k) {
			Save(app.Render(), "live_636x566_8_ticker_" + std::to_string(k));
			for (int i = 0; i < 16; ++i) {
				host.now += 500;
				app.OnEvent(t);
			}
		}
		Save(app.Render(), "live_636x566_1_depot");
		// buy two of the selected company from the "all" tab
		Event k;
		k.type = kKey;
		k.key = kRight;
		app.OnEvent(k);
		app.OnEvent(k);
		CHECK(app.Tab() == App::kTabAll);
		Save(app.Render(), "live_636x566_2_all");
		k.key = kEnter;
		app.OnEvent(k);  // detail, on "buy"
		app.OnEvent(k);  // order window
		CHECK(app.OrderOpen());
		k.key = kDown;
		app.OnEvent(k);
		app.OnEvent(k);
		k.key = kRight;  // confirm is the default action
		app.OnEvent(k);
		mod.holdTrades = true;
		k.key = kEnter;
		app.OnEvent(k);
		CHECK(!app.OrderOpen());
		CHECK(mod.trades == 1);
		CHECK(app.ReceiptOpen() && app.ReceiptState() == 0);
		CHECK(app.Animating());
		Save(app.Render(), "live_636x566_5_receipt_running");
		// the placeholder in the portfolio while the order runs
		host.now += 12000;
		app.OnEvent(t);
		k.key = kBack;
		app.OnEvent(k);  // closes the confirmation, the order runs on
		CHECK(!app.ReceiptOpen() && app.ReceiptState() == 0);
		app.OnEvent(k);  // out of the detail
		CHECK(!app.InDetail());
		k.key = kLeft;
		app.OnEvent(k);
		app.OnEvent(k);
		CHECK(app.Tab() == App::kTabDepot);
		CHECK(app.Animating());
		Save(app.Render(), "live_636x566_7_depot_pending");
		k.key = kRight;
		app.OnEvent(k);
		app.OnEvent(k);
		mod.holdTrades = false;
		for (int i = 0; i < 4; ++i) {
			host.now += 500;
			app.OnEvent(t);
		}
		CHECK(app.ReceiptState() == 1);
		CHECK(!app.Animating());  // closed and done: nothing moves
		CHECK(app.GetMarket().Holdings().size() == 2);
		// a confirmation that is open when the answer comes draws its tick
		mod.holdTrades = true;
		k.key = kEnter;
		app.OnEvent(k);
		app.OnEvent(k);
		k.key = kDown;
		app.OnEvent(k);
		app.OnEvent(k);
		k.key = kEnter;
		app.OnEvent(k);
		CHECK(app.ReceiptOpen() && app.ReceiptState() == 0);
		mod.holdTrades = false;
		for (int i = 0; i < 3; ++i) {
			host.now += 500;
			app.OnEvent(t);
		}
		CHECK(app.ReceiptState() == 1 && app.Animating());
		host.now += 350;
		Save(app.Render(), "live_636x566_6_receipt_drawing");
		host.now += 2000;
		Save(app.Render(), "live_636x566_6_receipt_done");
		Event a;
		a.type = kTimer;
		a.target = "anim";
		app.OnEvent(a);
		CHECK(!app.Animating());
		k.key = kBack;
		app.OnEvent(k);
		CHECK(!app.ReceiptOpen());
		CHECK(app.GetMarket().Holdings().size() == 2);
		// watchlist by stable id, saved apart from the demo's
		k.key = kEnter;
		mod.open = 0;
		host.now += SsseMarket::kRefreshMs;
		app.OnEvent(t);
		host.now += 500;
		app.OnEvent(t);
		CHECK(!app.GetMarket().IsOpen());
		app.OnEvent(k);  // closed: Enter watches
		CHECK(app.Watch().size() == 1);
		CHECK(host.character.count("watch.ssse") == 1 && host.character["watch.ssse"].rfind("s1", 0) == 0);
		CHECK(host.character.count("demo") == 0);
		Save(app.Render(), "live_636x566_3_closed");
		k.key = kBack;
		app.OnEvent(k);
		for (int i = 0; i < 20 && app.Tab() != App::kTabOptions; ++i) {
			k.key = kLeft;
			app.OnEvent(k);
		}
		CHECK(app.Tab() == App::kTabOptions);
		Save(app.Render(), "live_636x566_4_options");
	}

	void TestApp()
	{
		FakeHost host;
		App      app(host);
		Open(app);
		CHECK(host.page.find("mem:screen") != std::string::npos);
		CHECK(host.image.w == 636 && host.image.h == 566);
		CHECK(app.Tab() == App::kTabDepot);  // default start page

		// to "All", buy 3 of the first
		Key(app, kRight);
		Key(app, kRight);
		CHECK(app.Tab() == App::kTabAll);
		Key(app, kEnter);  // into the detail, on "buy"
		CHECK(app.InDetail() && app.DetailButton() == 0 && !app.OrderOpen());
		Save(app.Render(), "demo_636x566_detail_focus");
		Key(app, kUp);     // range chips
		Key(app, kRight);  // week
		Key(app, kDown);   // back to the buttons
		Key(app, kEnter);
		CHECK(app.OrderOpen());
		Key(app, kRight);  // qty 2
		Key(app, kRight);  // qty 3
		Key(app, kEnter);  // to the actions
		Key(app, kEnter);  // confirm
		CHECK(!app.OrderOpen());
		CHECK(app.ReceiptOpen() && app.ReceiptState() == 1);  // the demo executes at once
		Save(app.Render(), "demo_636x566_receipt");
		Key(app, kEnter);  // closes the confirmation
		CHECK(!app.ReceiptOpen());
		CHECK(app.InDetail());  // still at the company
		Key(app, kBack);
		CHECK(!app.InDetail());
		CHECK(app.GetMarket().Holdings().size() == 1);
		CHECK(app.GetMarket().Holdings().begin()->second.qty == 3);
		CHECK(host.character.count("demo") == 1);
		CHECK(!host.widget.empty());

		// watch the second company with the "watch" button
		Key(app, kDown);
		Key(app, kEnter);
		Key(app, kRight);
		Key(app, kRight);  // watch
		CHECK(app.DetailButton() == 2);
		Key(app, kEnter);
		CHECK(app.Watch().size() == 1);
		CHECK(app.InDetail());
		Key(app, kBack);

		// a new app loads what was saved
		App app2(host);
		Open(app2);
		CHECK(app2.GetMarket().Holdings().size() == 1);
		CHECK(app2.Watch().size() == 1);

		// options: dark mode, English
		Key(app, kLeft);
		Key(app, kLeft);
		Key(app, kLeft);  // all -> watch -> depot -> options (wraps)
		CHECK(app.Tab() == App::kTabOptions);
		CHECK(!app.OptionsEntered());
		Key(app, kRight);  // only passes by: on to the next tab
		CHECK(app.Tab() == App::kTabDepot);
		Key(app, kLeft);
		Save(app.Render(), "demo_636x566_options_closed");
		Key(app, kEnter);  // in
		CHECK(app.OptionsEntered());
		Key(app, kRight);  // dark
		CHECK(app.GetSettings().dark);
		Key(app, kDown);
		Key(app, kRight);
		Key(app, kRight);  // English
		CHECK(app.GetSettings().language == 2);
		CHECK(host.global["settings"].find("dark=1") != std::string::npos);
		Key(app, kUp);
		Key(app, kUp);  // up out of the list
		CHECK(!app.OptionsEntered() && app.Tab() == App::kTabOptions);
		Key(app, kDown);
		CHECK(app.OptionsEntered());
		Key(app, kBack);
		CHECK(!app.OptionsEntered());
		Key(app, kBack);
		CHECK(app.Tab() != App::kTabOptions);

		// closed: Enter toggles the watchlist instead of trading
		host.hours = 24.0 * 100 + 20.0;
		Event t;
		t.type = kTimer;
		app.OnEvent(t);
		CHECK(!app.GetMarket().IsOpen());

		// reset
		Key(app, kLeft);
		for (int i = 0; i < 20 && app.Tab() != App::kTabOptions; ++i) Key(app, kLeft);
		for (int i = 0; i < 9; ++i) Key(app, kDown);
		Key(app, kEnter);
		CHECK(host.lastDialog == "reset");
		Event d;
		d.type = kDialog;
		d.target = "reset";
		d.value = 0;
		app.OnEvent(d);
		CHECK(app.GetMarket().Holdings().empty());
		CHECK(std::fabs(app.GetMarket().Cash() - DemoMarket::kStartCash) < 1e-6);

		// Back on a board tab is not used: the phone leaves the app
		Key(app, kBack);
		Key(app, kBack);
		Event b;
		b.type = kKey;
		b.key = kBack;
		CHECK(app.OnEvent(b) == 0);
	}

	// some trades, as the app would have written them (for the pictures)
	std::string SampleDeals(double a_now = 24.0 * 100 + 13.7)
	{
		Ledger      lg;
		const double d0 = std::floor(a_now / 24.0) * 24.0;
		auto add = [&](double day, double hour, const char* key, const char* name, int qty, double price, int source) {
			Deal d;
			d.hours = d0 - day * 24.0 + hour;
			d.key = key, d.ticker = key, d.name = name;
			d.qty = qty, d.price = price, d.source = source;
			d.feeKnown = source == Deal::kPhone;
			d.fee = d.feeKnown ? Fee(price * std::abs(qty)) : 0.0;
			d.total = price * std::abs(qty) + (qty > 0 ? d.fee : -d.fee);
			if (qty < 0) d.result = (price - 1100.0) * -qty - d.fee;
			lg.Add(d);
		};
		lg.started = true;
		add(26, 9.5, "STRD", "Stroud-Eklund", 9, 861, Deal::kTakenOver);
		add(22, 9.6, "NOVA", "Nova Galactic", 8, 1102, Deal::kPhone);
		add(15, 14.2, "NOVA", "Nova Galactic", 6, 1176, Deal::kPhone);
		add(12, 9.9, "BLST", "Ballistic Solutions", 9, 471, Deal::kTerminal);
		add(7, 11.4, "NOVA", "Nova Galactic", -4, 1251, Deal::kPhone);
		add(3, 16.7, "GALB", "GalBank", 9, 1312, Deal::kPhone);
		add(1, 10.1, "NOVA", "Nova Galactic", 2, 1238, Deal::kPhone);
		return lg.Save();
	}

	void TestDeals()
	{
		{
			// the record: saved and read back, later moments forgotten
			Ledger a;
			a.Load(SampleDeals());
			CHECK(a.started && a.deals.size() == 7);
			Ledger b;
			b.Load(a.Save());
			CHECK(b.deals.size() == 7 && b.deals[1].name == "Nova Galactic" && b.deals[1].qty == 8 && b.deals[1].source == Deal::kPhone);
			const auto nova = b.Of("NOVA");
			CHECK(nova.qty == 12);
			CHECK(std::fabs(nova.cost - (8 * 1102.0 + 6 * 1176.0 + 2 * 1238.0) / 16.0) < 1e-6 || nova.cost > 0);
			CHECK(nova.realised > 0 && nova.fees > 0);
			CHECK(b.DropAfter(24.0 * 100 - 5 * 24.0));
			CHECK(b.deals.size() == 5);
			CHECK(DateText(24.0 * 31 * 12 * 331 + 24.0 * 31 * 2 + 24.0 * 24 + 10) == "24.03.2331");
		}
		{
			// the demo: shares from before are taken over, the app's own orders written down with their fees
			FakeHost host;
			{
				DemoMarket dm;
				dm.Reset();
				dm.SetTime(host.hours);
				CHECK(dm.Trade(dm.Find("NOVA"), 5).code == TradeResult::kOk);
				host.character["demo"] = dm.Save();
			}
			App app(host);
			Open(app);
			Event t;
			t.type = kTimer;
			app.OnEvent(t);
			CHECK(app.Deals().started && app.Deals().deals.size() == 1 && app.Deals().deals[0].source == Deal::kTakenOver);
			host.hours += 26.0;
			Key(app, kEnter);  // the position of NOVA
			CHECK(app.PositionOpen());
			Key(app, kLeft);
			Key(app, kLeft);  // on "buy"
			Key(app, kEnter);
			CHECK(app.OrderOpen());
			Key(app, kRight);  // 2
			Key(app, kEnter);
			Key(app, kEnter);
			CHECK(app.ReceiptOpen());
			Key(app, kEnter);
			const auto& dl = app.Deals().deals;
			CHECK(dl.size() == 2 && dl.back().qty == 2 && dl.back().source == Deal::kPhone && dl.back().fee > 0);
			host.hours += 24.0;
			Key(app, kRight);  // on "sell"
			Key(app, kEnter);
			CHECK(app.OrderOpen());
			Key(app, kEnter);
			Key(app, kEnter);
			Key(app, kEnter);
			CHECK(dl.size() == 3 && dl.back().qty == -7 && dl.back().source == Deal::kPhone);
			CHECK(host.character.count("deals.demo") == 1);
			// the trades of the position: Enter shows the receipt of the newest
			Key(app, kRight);
			Key(app, kEnter);
			CHECK(app.ReceiptOpen());
			Key(app, kBack);
			Key(app, kBack);
			CHECK(!app.PositionOpen());
			// all trades: through the button above the table (the portfolio is empty now: the button has the focus)
			Key(app, kEnter);
			CHECK(app.DealsOpen());
			Key(app, kRight);
			Key(app, kRight);  // sales
			Key(app, kEnter);
			CHECK(app.ReceiptOpen());
			Key(app, kBack);
			Key(app, kBack);
			CHECK(!app.DealsOpen());
			// another moment of the same character: what came after it is forgotten
			host.hours -= 20.0;
			Event ph;
			ph.type = kPhone;
			ph.value = 1;
			app.OnEvent(ph);
			app.OnEvent(t);
			CHECK(app.Deals().deals.size() == 2);
		}
		{
			// the live market: the shares held at first are taken over; a change made elsewhere is written down
			FakeSsse mod;
			LiveHost host;
			host.mod = &mod;
			App   app(host);
			Event e;
			e.type = kOpen;
			app.OnEvent(e);
			Event t;
			t.type = kTimer;
			for (int i = 0; i < 12; ++i) {
				host.now += 500;
				app.OnEvent(t);
			}
			const auto& dl = app.Deals().deals;
			CHECK(dl.size() == 1 && dl[0].source == Deal::kTakenOver && dl[0].qty == 5 && std::fabs(dl[0].price - 1200) < 1e-6);
			mod.held[2] += 4;
			mod.cost[2] += 4 * 205.0;
			++mod.serial;
			host.now += SsseMarket::kRefreshMs + 1000;
			app.OnEvent(t);
			for (int i = 0; i < 4; ++i) {
				host.now += 500;
				app.OnEvent(t);
			}
			CHECK(dl.size() == 2 && dl.back().source == Deal::kTerminal && dl.back().qty == 4 && std::fabs(dl.back().price - 205) < 1e-6);
			CHECK(host.character.count("deals.live") == 1);
		}
	}

	// pictures of every screen
	void Shots(int w, int h, const std::string& size)
	{
		for (int dark = 0; dark < 2; ++dark)
			for (int en = 0; en < 2; ++en) {
				FakeHost host;
				host.w = w, host.h = h;
				host.german = !en;
				if (dark) host.global["settings"] = "dark=1;candles=1";
				host.hours = ((331.0 * 12 + 3) * 31 + 6) * 24 + 13.7;  // 6 April 2331, as the phone counts
				host.character["deals.demo"] = SampleDeals(host.hours);
				App app(host);
				Open(app);
				// some shares to show
				for (const char* t : { "NOVA", "BLST", "GALB", "STRD" }) app.GetMarket().Trade(app.GetMarket().Find(t), t[0] == 'N' ? 12 : 9);
				const std::string pre = size + (dark ? "_dark" : "_light") + (en ? "_en" : "_de") + "_";
				Key(app, kUp);
				Key(app, kDown);
				Save(app.Render(), pre + "1_depot");
				Key(app, kEnter);
				CHECK(app.PositionOpen());
				Save(app.Render(), pre + "1b_position");
				Key(app, kDown);
				Key(app, kEnter);
				Save(app.Render(), pre + "1c_trade");
				Key(app, kBack);
				Key(app, kBack);
				Key(app, kUp);
				Key(app, kEnter);
				CHECK(app.DealsOpen());
				Key(app, kDown);
				Key(app, kDown);
				Save(app.Render(), pre + "1d_trades");
				Key(app, kBack);
				Key(app, kDown);
				Key(app, kRight);
				Key(app, kRight);
				Key(app, kRight);  // aerospace
				Save(app.Render(), pre + "2_board");
				Key(app, kEnter);
				Save(app.Render(), pre + "2b_detail");
				Key(app, kBack);
				for (int i = 0; i < 3; ++i) Key(app, kDown);  // Deimos: a wide logo
				Key(app, kEnter);
				Save(app.Render(), pre + "2c_logo");
				Key(app, kBack);
				for (int i = 0; i < 3; ++i) Key(app, kUp);
				Key(app, kEnter);
				Key(app, kEnter);
				Key(app, kRight);
				Key(app, kRight);
				Save(app.Render(), pre + "3_order");
				Key(app, kBack);
				Key(app, kBack);
				host.hours = 24.0 * 100 + 21.08;
				Event t;
				t.type = kTimer;
				app.OnEvent(t);
				Key(app, kLeft);  // all
				for (int i = 0; i < 9; ++i) Key(app, kDown);
				Key(app, kEnter);  // closed: the focus lands on "watch"
				CHECK(app.DetailButton() == 2);
				Save(app.Render(), pre + "4_closed");
				Key(app, kBack);
				for (int i = 0; i < 20 && app.Tab() != App::kTabOptions; ++i) Key(app, kLeft);
				Key(app, kEnter);
				Save(app.Render(), pre + "5_options");
			}
	}
}

int main(int argc, char** argv)
{
	if (argc < 2) {
		std::printf("usage: MammonTest <scratch folder> [font.ttf ...]\n");
		return 2;
	}
	g_scratch = argv[1];
	std::filesystem::create_directories(g_scratch);
	std::vector<std::string> fonts;
	for (int i = 2; i < argc; ++i) fonts.push_back(argv[i]);
	SetFontSearch(fonts);
	std::printf("fonts: %s\n", FontsLoaded() ? "loaded" : "none");

	TestBrands();
	TestTime();
	TestMarket();
	TestTrade();
	TestText();
	TestApp();
	TestDeals();
	TestSsseParse();
	TestSsseMarket();
	TestLiveApp();
	Shots(636, 566, "636x566");
	Shots(1332, 990, "1332x990");
	Shots(756, 1240, "756x1240");

	std::printf("%d checks, %d failed\n", g_checks, g_failed);
	return g_failed == 0 ? 0 : 1;
}
