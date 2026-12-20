// Tests for the app core: the demo market, trading, saving, and the screens driven through a fake phone. Writes a
// picture of every screen (light and dark, German and English, three screen sizes) into the scratch folder.
//
//   MammonTest <scratch folder> [font.ttf ...]
//
// Exit code 0 = all passed.

#include "core/app.h"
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
#include <map>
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
		Key(app, kEnter);
		CHECK(app.OrderOpen());
		Key(app, kRight);  // qty 2
		Key(app, kRight);  // qty 3
		Key(app, kEnter);  // to the actions
		Key(app, kEnter);  // confirm
		CHECK(!app.OrderOpen());
		CHECK(app.GetMarket().Holdings().size() == 1);
		CHECK(app.GetMarket().Holdings().begin()->second.qty == 3);
		CHECK(host.character.count("demo") == 1);
		CHECK(!host.widget.empty());

		// watch the second company through the order window
		Key(app, kDown);
		Key(app, kEnter);
		Key(app, kUp);     // side row
		Key(app, kRight);
		Key(app, kRight);  // watch
		Key(app, kEnter);  // to the actions
		Key(app, kEnter);
		CHECK(app.Watch().size() == 1);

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
		Key(app, kRight);  // dark
		CHECK(app.GetSettings().dark);
		Key(app, kDown);
		Key(app, kRight);
		Key(app, kRight);  // English
		CHECK(app.GetSettings().language == 2);
		CHECK(host.global["settings"].find("dark=1") != std::string::npos);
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
		while (app.Tab() != App::kTabOptions) Key(app, kLeft);
		for (int i = 0; i < 8; ++i) Key(app, kDown);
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
		Event b;
		b.type = kKey;
		b.key = kBack;
		CHECK(app.OnEvent(b) == 0);
	}

	// pictures of every screen
	void Shots(int w, int h, const std::string& size)
	{
		for (int dark = 0; dark < 2; ++dark)
			for (int en = 0; en < 2; ++en) {
				FakeHost host;
				host.w = w, host.h = h;
				host.german = !en;
				if (dark) host.global["settings"] = "dark=1";
				App app(host);
				Open(app);
				// some shares to show
				for (const char* t : { "NOVA", "BLST", "GALB", "STRD" }) app.GetMarket().Trade(app.GetMarket().Find(t), t[0] == 'N' ? 12 : 9);
				const std::string pre = size + (dark ? "_dark" : "_light") + (en ? "_en" : "_de") + "_";
				Key(app, kUp);
				Save(app.Render(), pre + "1_depot");
				Key(app, kRight);
				Key(app, kRight);
				Key(app, kRight);  // aerospace
				Save(app.Render(), pre + "2_board");
				if (w < h) {
					Key(app, kEnter);
					Save(app.Render(), pre + "2b_detail");
				}
				Key(app, kEnter);
				Key(app, kRight);
				Key(app, kRight);
				Save(app.Render(), pre + "3_order");
				Key(app, kBack);
				if (w < h) Key(app, kBack);
				host.hours = 24.0 * 100 + 21.08;
				Event t;
				t.type = kTimer;
				app.OnEvent(t);
				Key(app, kLeft);  // all
				for (int i = 0; i < 9; ++i) Key(app, kDown);
				Save(app.Render(), pre + "4_closed");
				while (app.Tab() != App::kTabOptions) Key(app, kLeft);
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

	TestTime();
	TestMarket();
	TestTrade();
	TestText();
	TestApp();
	Shots(636, 566, "636x566");
	Shots(1332, 990, "1332x990");
	Shots(756, 1240, "756x1240");

	std::printf("%d checks, %d failed\n", g_checks, g_failed);
	return g_failed == 0 ? 0 : 1;
}
