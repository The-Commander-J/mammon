// The stock market the app shows. Market is the interface the screens use; DemoMarket fills it with made-up prices
// and play money until the app talks to a real market mod.
//
// Time is the game's: hours since the game started (StarPhone Query "game_hours"). The exchange trades from 09:00 to
// 17:00 UT; prices move once an hour and stand still while it is closed.
#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace Mammon
{
	inline constexpr int    kOpenHour = 9, kCloseHour = 17;
	inline constexpr double kFeeRate = 0.02, kFeeMin = 10.0;
	inline constexpr int    kSectors = 8;

	struct Company
	{
		std::string ticker, name;
		int         sector = 0;
		double      base = 100.0;  // demo: the price it swings around
		double      vol = 1.0;     // demo: how far it swings
		std::string key = {};      // stays the same between sessions (watchlist); the demo uses the ticker
	};

	enum class Range { kDay, kWeek, kMonth };

	struct Candle
	{
		double open = 0, high = 0, low = 0, close = 0;
	};

	struct Quote
	{
		double price = 0, prevClose = 0, high = 0, low = 0;
		double Change() const { return price - prevClose; }
		double ChangePct() const { return prevClose > 0 ? (price / prevClose - 1.0) * 100.0 : 0.0; }
	};

	struct Holding
	{
		int    qty = 0;
		double cost = 0;  // average price paid a share
	};

	struct TradeResult
	{
		// kPending: the market answers later (TakeTrade)
		enum Code { kOk, kClosed, kNoMoney, kNoShares, kBadQty, kPending, kOffline, kRejected } code = kOk;
		double total = 0;  // credits paid (buy) or received (sell), fee included
		double fee = 0;
	};

	// the fee for a trade worth a_value credits
	inline double Fee(double a_value) { return a_value <= 0 ? 0.0 : std::max(kFeeMin, a_value * kFeeRate); }

	// a trade the market answered after Trade() returned kPending
	struct TradeNotice
	{
		int         company = -1;
		int         qty = 0;  // > 0 bought, < 0 sold
		TradeResult result;
	};

	enum class MarketState { kReady, kConnecting, kOffline };

	class Market
	{
	public:
		virtual ~Market() = default;

		virtual bool Demo() const = 0;
		virtual void SetTime(double a_gameHours) = 0;
		virtual double Time() const = 0;

		virtual const std::vector<Company>& Companies() const = 0;
		virtual Quote QuoteOf(int a_company) const = 0;
		// the prices of a range, oldest first (day: one an hour from the opening; week / month: daily closes)
		virtual std::vector<double> History(int a_company, Range a_range) const = 0;
		// the last a_count trading hours, for the small curves in the list
		virtual std::vector<double> Spark(int a_company, int a_count) const = 0;
		// candles of a range, oldest first (day: one an hour; week / month: one a trading day). The default builds
		// them from History, one point to the next.
		virtual std::vector<Candle> Candles(int a_company, Range a_range) const;

		virtual double                        Cash() const = 0;
		virtual const std::map<int, Holding>& Holdings() const = 0;
		// a_qty > 0 buys, < 0 sells
		virtual TradeResult Trade(int a_company, int a_qty) = 0;

		// headlines of the day: (company, change in percent), biggest moves first
		virtual std::vector<std::pair<int, double>> Movers(int a_count) const = 0;

		// saved state (play money and shares of the demo); empty for a market that keeps its own
		virtual std::string Save() const = 0;
		virtual void        Load(const std::string& a_text) = 0;
		virtual void        Reset() = 0;

		// a market in another mod: whether it answers yet
		virtual MarketState State() const { return MarketState::kReady; }
		// the word in the header pill ("DEMO", "LIVE")
		virtual const char* Tag() const { return Demo() ? "DEMO" : "LIVE"; }
		// which sector names (text.h SectorName)
		virtual int SectorScheme() const { return 0; }
		// asks the other mod for news; a_visible: the companies on the screen. Returns true when something changed.
		virtual bool Poll(int64_t /*a_nowMs*/, const std::vector<int>& /*a_visible*/) { return false; }
		// still waiting for an answer of the other mod (the app polls faster then)
		virtual bool Waiting() const { return false; }
		virtual bool TakeTrade(TradeNotice& /*a_out*/) { return false; }
		// everything the screens need has come (prices and names); a_done / a_total: how far loading is
		virtual bool Loaded() const { return true; }
		// how many times the other mod sent its prices and portfolio (the shares are compared only on fresh news)
		virtual int Snapshots() const { return 0; }
		// the exchange's own news, newest first (live only)
		struct Headline
		{
			std::string text;
			double      move = 0;  // what it did to the price, as a fraction
			bool        world = false;
			int         company = -1;
		};
		virtual std::vector<Headline> Headlines() const { return {}; }
		virtual int                   CloseHour() const { return kCloseHour; }
		// how long the first prices have been asked for without an answer (ms), or -1
		virtual int64_t FirstWait() const { return -1; }
		// whether the chart of this company and range has its data (else it is still being fetched)
		virtual bool HistoryReady(int /*a_company*/, Range /*a_range*/) const { return true; }
		virtual void Progress(int& a_done, int& a_total) const { a_done = a_total = 1; }
		// false while the app is closed: the market stops asking for news once it has what it needs
		virtual void SetActive(bool /*a_on*/) {}
		// remembered between sessions (names, last prices), so the next opening has something to show at once
		virtual std::string Cache() const { return {}; }
		virtual void        LoadCache(const std::string& /*a_text*/) {}
		// where the market may keep what it learned for the character played (charts already walked)
		using StoreGetFn = std::function<bool(const std::string&, std::string&)>;
		using StoreSetFn = std::function<void(const std::string&, const std::string&)>;
		virtual void SetStore(StoreGetFn /*a_get*/, StoreSetFn /*a_set*/) {}

		virtual bool IsOpen() const;
		virtual int  HourOfDay() const;
		virtual int  MinuteOfHour() const;
		// game hours until the next opening (0 while open)
		virtual double UntilOpen() const;
		// the largest number of shares the cash buys at the current price, fee included
		virtual int MaxBuy(int a_company) const;
		virtual double FeeFor(double a_value) const { return Fee(a_value); }
		// the day chart: points of a whole day, and (point, hour) for the hour marks
		virtual int                              DaySlots() const { return kCloseHour - kOpenHour + 2; }
		virtual std::vector<std::pair<int, int>> DayMarks() const;

		// helpers on top
		int Find(const std::string& a_ticker) const;
		int FindKey(const std::string& a_key) const;
		int Owned(int a_company) const;
		double PortfolioValue() const;
		double PortfolioCost() const;
		// change of the shares held since the last close
		double PortfolioDayChange() const;
	};

	class DemoMarket : public Market
	{
	public:
		static constexpr double kStartCash = 50000.0;

		DemoMarket();

		bool   Demo() const override { return true; }
		void   SetTime(double a_gameHours) override { m_time = a_gameHours; }
		double Time() const override { return m_time; }

		const std::vector<Company>& Companies() const override { return m_companies; }
		Quote                       QuoteOf(int a_company) const override;
		std::vector<double>         History(int a_company, Range a_range) const override;
		std::vector<double>         Spark(int a_company, int a_count) const override;
		std::vector<Candle>         Candles(int a_company, Range a_range) const override;

		double                        Cash() const override { return m_cash; }
		const std::map<int, Holding>& Holdings() const override { return m_holdings; }
		TradeResult                   Trade(int a_company, int a_qty) override;

		std::vector<std::pair<int, double>> Movers(int a_count) const override;

		std::string Save() const override;
		void        Load(const std::string& a_text) override;
		void        Reset() override;

		// the price at a trading hour (hours since the game started, on the hour)
		double PriceAt(int a_company, int64_t a_hour) const;

	private:
		std::vector<Company>   m_companies;
		std::map<int, Holding> m_holdings;
		double                 m_cash = kStartCash;
		double                 m_time = 0;
	};

	// the trading hour whose price stands at a_time (the last one while closed)
	int64_t TradingHour(double a_time);
	// the trading hour before a_hour
	int64_t PrevTradingHour(int64_t a_hour);
	// the closing hour (17:00) of the trading day before the one a_hour belongs to
	int64_t PrevClose(int64_t a_hour);
}
