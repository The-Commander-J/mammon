// The market of the Settled Systems Stock Exchange mod (by X2357), read and traded through its own Papyrus functions.
// Nothing of the mod is copied: prices, names and the portfolio come from the running game.
//
// The mod answers on the Papyrus thread, later than the app asks. SsseBridge carries the questions to the game and
// keeps the answers until Poll() hands them to the market (Drain), so the market only changes under the app's lock.
//
// The mod's display snapshot (protocol 3), one string a line:
//   line 0: 3, serial, epoch, then 22 market numbers (open 1 / closed 0 / < 0 unavailable, UT hour, open hour,
//           close hour, hours to the next change, session, slot, slots a session, cash, fee rate, fee minimum,
//           holdings value, .., .., share limit, ledger stamp, ..)
//   one line a company: price, previous close, open, high, low, base, change, held, cost basis, sector, stable id,
//           shares outstanding, IPO price, listed (1/0)
//   four lines at the end: news, news size, option positions, option history
#pragma once

#include "core/market.h"

#include <memory>
#include <set>
#include <string>
#include <vector>

namespace Mammon
{
	struct SsseRow
	{
		double price = 0, prev = 0, open = 0, high = 0, low = 0, base = 0, change = 0;
		int    held = 0;
		double cost = 0;  // all shares together
		int    sector = 0, stable = 0, outstanding = 0;
		double ipo = 0;
		bool   listed = true;
	};

	struct SsseNews
	{
		int    session = 0, slot = 0, target = -1, id = 0;  // target: a company's stable id, 100 + a sector, -1 the market
		double mag = 0;                                    // the move it caused (log)
	};

	struct SsseSnapshot
	{
		std::vector<SsseNews> news;  // newest first
		int                  serial = 0;
		double               epoch = 0;
		std::vector<double>  market;  // 22 numbers
		std::vector<SsseRow> rows;
	};

	// false for anything that is not a complete protocol 3 snapshot
	bool ParseSnapshot(const std::vector<std::string>& a_lines, SsseSnapshot& a_out);

	// a short code for a company name ("Stroud-Eklund" -> "STRD"), not one of a_taken
	std::string MakeTicker(const std::string& a_name, const std::vector<std::string>& a_taken);

	class SsseMarket;

	class SsseBridge
	{
	public:
		enum class History { kIntraday, kCloses, kCandles };  // kCandles: open, high, low, close a session

		virtual ~SsseBridge() = default;
		// each returns false when the game did not take the call; the answer comes later through Drain
		virtual bool AskSnapshot() = 0;
		virtual bool AskName(int a_index, int a_stable) = 0;
		virtual bool AskHistory(int a_index, int a_stable, History a_kind, int a_count) = 0;
		virtual bool AskTrade(int a_index, int a_stable, int a_qty) = 0;  // a_qty > 0 buys
		// the text of a headline (X2357SSSE_Headlines.Text), with a_subject for its {co}
		virtual bool AskHeadline(int /*a_id*/, int /*a_target*/, const std::string& /*a_subject*/) { return false; }
		// hands the answers that came in to the market (SsseMarket::On...)
		virtual void Drain(SsseMarket& a_market) = 0;
	};

	class SsseMarket : public Market
	{
	public:
		static constexpr int64_t kRefreshMs = 20000;  // a new snapshot this often while the app is open
		static constexpr int64_t kTimeoutMs = 15000;         // a name that did not come by then is asked again
		static constexpr int64_t kSeriesTimeoutMs = 90000;   // a chart that did not come by then is asked again
		static constexpr int64_t kEmptyRetryMs = 60000;      // a chart that came empty is asked again after this
		static constexpr int64_t kSnapTimeoutMs = 120000;    // a snapshot that did not come by then is asked again
		// the first prices: after loading, the mod's market can be busy for minutes; offline only after this long
		static constexpr int64_t kFirstTimeoutMs = 300000;
		static constexpr int64_t kTradeTimeoutMs = 120000;  // the mod's Buy / Sell can take a minute
		static constexpr int64_t kQuietMs = 5000;  // charts for later are asked only after this long without any call

		explicit SsseMarket(std::unique_ptr<SsseBridge> a_bridge);

		// answers (from SsseBridge::Drain)
		void OnSnapshot(const std::vector<std::string>& a_lines);
		void OnName(int a_stable, const std::string& a_name);
		void OnHistory(int a_stable, SsseBridge::History a_kind, int a_count, const std::vector<double>& a_values);
		// a_code: the mod's answer to Buy / Sell (1 bought, 2 sold, 3 no money, 4 no shares, 5 quantity, 6 offline,
		// 7 reversed, 8 closed; 0 no answer)
		void OnTrade(int a_stable, int a_qty, int a_code);
		void OnHeadline(int a_id, int a_target, const std::string& a_text);

		// Market
		bool        Demo() const override { return false; }
		void        SetTime(double a_gameHours) override { m_time = a_gameHours; }
		double      Time() const override { return m_time; }
		MarketState State() const override;
		int         SectorScheme() const override { return 1; }
		bool        Poll(int64_t a_nowMs, const std::vector<int>& a_visible) override;
		bool        Waiting() const override;
		bool        TakeTrade(TradeNotice& a_out) override;
		bool        Loaded() const override;
		int         Snapshots() const override { return m_snapCount; }
		std::vector<Headline> Headlines() const override;
		int         CloseHour() const override;
		int64_t     FirstWait() const override;
		bool        HistoryReady(int a_company, Range a_range) const override;
		void        Progress(int& a_done, int& a_total) const override;
		void        SetActive(bool a_on) override { m_active = a_on; }
		std::string Cache() const override;
		void        LoadCache(const std::string& a_text) override;
		void        SetStore(StoreGetFn a_get, StoreSetFn a_set) override { m_storeGet = std::move(a_get); m_storeSet = std::move(a_set); }
		std::vector<Candle> Candles(int a_company, Range a_range) const override;

		const std::vector<Company>& Companies() const override { return m_companies; }
		Quote                       QuoteOf(int a_company) const override;
		std::vector<double>         History(int a_company, Range a_range) const override;
		std::vector<double>         Spark(int a_company, int a_count) const override;

		double                        Cash() const override;
		const std::map<int, Holding>& Holdings() const override { return m_holdings; }
		TradeResult                   Trade(int a_company, int a_qty) override;

		std::vector<std::pair<int, double>> Movers(int a_count) const override;

		std::string Save() const override { return {}; }
		void        Load(const std::string&) override {}
		void        Reset() override {}

		bool                             IsOpen() const override;
		int                              HourOfDay() const override;
		int                              MinuteOfHour() const override;
		double                           UntilOpen() const override;
		int                              MaxBuy(int a_company) const override;
		double                           FeeFor(double a_value) const override;
		int                              DaySlots() const override;
		std::vector<std::pair<int, int>> DayMarks() const override;

		// for the tests
		const SsseSnapshot& Snapshot() const { return m_snap; }
		int                 BooksLoaded() const { return m_booksLoaded; }

	private:
		struct Series
		{
			std::string         key;  // session:slot:stamp it belongs to
			std::vector<double> values;
			int64_t             emptyAt = -1;  // when an empty answer came (asked again a while later)
		};
		struct Asked
		{
			int64_t at = 0;
			bool    on = false;
		};

		double M(std::size_t a_i) const { return a_i < m_snap.market.size() ? m_snap.market[a_i] : 0.0; }
		double UtNow() const;  // the UT hour now, moved on by the game time since the snapshot
		std::string SessionKey() const;
		void        Rebuild();  // companies and holdings from the snapshot and the names
		const Series* Find(int a_company, SsseBridge::History a_kind, int a_count) const;
		static std::string SeriesId(int a_stable, SsseBridge::History a_kind, int a_count);
		void        AskHistory(int a_company, SsseBridge::History a_kind, int a_count, int64_t a_now, int& a_budget);

		// the finished sessions of each company, kept for the character played: a past session never changes, so a
		// chart once walked needs only the sessions since
		struct Book
		{
			std::map<int, Candle> candles;          // by session
			int                   first = -1000000;  // the first session the company traded (when known)
		};
		int  Session() const { return int(M(5)); }
		void LoadBooks();
		void SaveBooks(int a_most);
		int  Missing(int a_company, int a_sessions) const;  // the oldest finished session a chart lacks, or -1
		bool CandlesReady(int a_company, int a_sessions) const;
		void AskCandles(int a_company, int a_sessions, int64_t a_now, int& a_budget);
		void OnCandles(int a_stable, int a_count, const std::vector<double>& a_values);

		std::unique_ptr<SsseBridge> m_bridge;
		SsseSnapshot                m_snap;
		bool                        m_have = false;    // a snapshot came
		bool                        m_failed = false;  // the last snapshot was empty or broken
		double                      m_time = 0, m_snapTime = 0;
		std::vector<Company>        m_companies;
		std::map<int, Holding>      m_holdings;
		std::map<int, std::string>  m_names;  // by stable id
		std::map<std::string, Series> m_series;
		std::map<std::pair<int, int>, std::string> m_headlines;      // (id, target) -> text
		std::map<std::pair<int, int>, int64_t>     m_askedHeadlines;

		Asked                        m_askedSnap;
		int64_t                      m_lastSnap = -1;
		bool                         m_snapSoon = false;
		std::map<int, int64_t>       m_askedNames;
		std::map<std::string, int64_t> m_askedSeries;
		mutable std::vector<std::pair<int, int>> m_wanted;  // (company, range) the screen drew without data

		std::map<int, Book> m_books;  // by stable id
		struct AskedCandles
		{
			int64_t at = 0;
			int     count = 0, session = 0;
		};
		std::map<int, AskedCandles> m_askedCandles;  // by stable id
		std::map<int, int>          m_candlesDone;   // stable id -> the session its candles were last answered in
		std::map<int, int64_t>      m_candlesEmpty;  // stable id -> when an empty answer came
		std::set<int>               m_dirty;         // books to write
		double                      m_bookEpoch = 0;
		bool                        m_booksReady = false;
		int                         m_lastSession = 0, m_booksLoaded = 0, m_snapCount = 0;
		int64_t                     m_lastAnswer = -1000000;  // the last chart that came
		StoreGetFn                  m_storeGet;
		StoreSetFn                  m_storeSet;

		struct Pending
		{
			bool        on = false;
			int         company = -1, stable = -1, qty = 0;
			double      total = 0, fee = 0;
			int64_t     at = 0;
		} m_pending, m_late;
		std::vector<TradeNotice> m_notices;
		int64_t                  m_now = 0;
		bool                     m_changed = false;
		bool                     m_active = true;
	};
}
