// The stock exchange app: board (list + detail), order window, portfolio, watchlist and options. It talks to the
// phone only through Host, so the tests can drive it without the game.
//
// Threads: every App function runs under the caller's lock (the plugin holds one mutex for events).
#pragma once

#include "core/canvas.h"
#include "core/ledger.h"
#include "core/market.h"
#include "core/text.h"

#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace Mammon
{
	inline constexpr const char* kAppId = "commanderj.mammon";
	inline constexpr const char* kVersion = "0.6.0";

	// the phone's event numbers (StarPhoneAPI.h)
	enum EventType { kOpen = 1, kClose = 2, kLink = 3, kKey = 4, kLanguage = 5, kPhone = 6, kText = 7, kDialog = 8, kTimer = 9 };
	enum KeyCode { kUp = 1, kDown = 2, kLeft = 3, kRight = 4, kEnter = 5, kBack = 6 };

	struct Event
	{
		int         type = 0;
		std::string target;
		int         key = 0;
		int         value = 0;
		std::string text;
	};

	class Host
	{
	public:
		virtual ~Host() = default;
		virtual void SetPage(const std::string& a_json) = 0;
		virtual void SetImage(const std::string& a_name, const Image* a_image) = 0;
		// a_character: saved for the character being played (false: for every character)
		virtual bool StoreGet(bool a_character, const std::string& a_key, std::string& a_value) = 0;
		virtual void StoreSet(bool a_character, const std::string& a_key, const std::string* a_value) = 0;
		virtual void SetWidget(const std::string& a_text) = 0;
		virtual void Sound(const std::string& a_name) = 0;
		virtual void Dialog(const std::string& a_tag, const std::string& a_title, const std::string& a_text, const std::string& a_b0,
			const std::string& a_b1) = 0;
		virtual bool PreferGerman() = 0;
		// hours since the game started; < 0 while unknown
		virtual double GameHours() = 0;
		virtual int64_t NowMs() = 0;
		virtual void SetTimer(const std::string& a_tag, int a_ms) = 0;  // 0 stops it
		virtual void Log(const std::string& a_text) = 0;
		// the market of a mod in the game, if there is one (asked when a game is loaded); nullptr: the demo
		virtual std::unique_ptr<Market> LiveMarket() { return nullptr; }
		virtual void CanvasSize(int& a_w, int& a_h)
		{
			a_w = 636;
			a_h = 566;
		}
	};

	struct Settings
	{
		bool dark = false;
		int  language = 0;  // 0 automatic, 1 German, 2 English
		int  start = 0;     // 0 portfolio, 1 all, 2 watchlist
		bool ticker = true;
		bool widget = true;
		int  range = 0;     // chart: 0 day, 1 week, 2 month
		bool candles = false;  // chart style: line or candles
		bool colorLogos = true;  // company logos in colour (else in the text colour)

		std::string Save() const;
		void        Load(const std::string& a_text);
	};

	struct Theme;

	class App
	{
	public:
		explicit App(Host& a_host, std::unique_ptr<Market> a_market = nullptr);

		// returns 1 for a key the app used
		int OnEvent(const Event& a_ev);

		// for the tests
		Market&         GetMarket() { return *m_market; }
		const Settings& GetSettings() const { return m_settings; }
		Image           Render();  // the current screen, at the canvas size
		int             Tab() const { return m_tab; }
		bool            OrderOpen() const { return m_order.open; }
		bool            InDetail() const { return m_detail; }
		int             DetailButton() const { return m_detailBtn; }
		bool            ReceiptOpen() const { return m_receipt.open; }
		bool            OptionsEntered() const { return m_optEntered; }
		bool            Loading() const;  // the loading screen of a market in another mod
		int             ReceiptState() const { return m_receipt.state; }
		bool            Animating() const;
		bool            ChartLoading() const;  // the chart on screen still waits for its data
		const std::set<std::string>& Watch() const { return m_watch; }
		const Ledger&   Deals() const { return m_ledger; }
		bool            PositionOpen() const { return m_pos; }
		bool            DealsOpen() const { return m_dealsOpen; }

		// tabs: 0 portfolio, 1 watchlist, 2 all, 3 .. 10 sectors, 11 options
		static constexpr int kTabDepot = 0, kTabWatch = 1, kTabAll = 2, kTabFirstSector = 3, kTabOptions = 11, kTabCount = 12;

	private:
		struct Order
		{
			bool open = false;
			int  company = -1;
			int  side = 0;    // 0 buy, 1 sell, 2 watch
			int  qty = 1;
			int  row = 1;     // 0 side, 1 quantity, 2 quick buttons, 3 actions
			int  quick = 0;   // +1, +10, +100, max
			int  action = 1;  // 0 cancel, 1 confirm
		};

		// the order confirmation after Buy / Sell, and the order while the market works on it
		struct Receipt
		{
			bool        open = false;
			int         company = -1, qty = 0, side = 0;  // side 0 buy, 1 sell
			std::string ticker, name, failText;
			double      price = 0, value = 0, fee = 0, total = 0, cashAfter = 0;
			int         number = 0, hour = 0, minute = 0;
			int         state = -1;  // -1 none, 0 running, 1 executed, 2 not executed
			int64_t     started = 0, resolved = 0;
			bool        archive = false;  // a past deal, opened from the deals
			int         source = 0;       // Deal::Source
			bool        feeKnown = true;
			double      result = 0;
			std::string when;  // date and time of a past deal
		};

		struct Layout;

		Lang L() const;
		int  Handle(const Event& a_ev);
		void LoadState();
		void SaveSettings();
		void SaveDemo();
		void Refresh();  // time from the game; redraws when the shown minute changed
		void Show();     // draws and hands the picture to the phone
		void UpdateWidget();
		void Toast(const std::string& a_text, bool a_error = false);
		bool PollMarket();  // news of the market (a mod answering later); true when the screen should be drawn again

		std::vector<int> Rows() const;  // companies of the current tab (board tabs)
		int              Selected() const;  // company under the cursor, -1 none
		bool             Wide() const;
		void             SetTab(int a_tab);
		void             Move(int a_delta);
		void             KeepCursor(int a_company);  // after the rows changed: stay on a_company if it is still listed

		bool KeyBoard(int a_key);
		bool KeyDetail(int a_key);
		bool DetailButtonOk(int a_btn) const;
		bool KeyOrder(int a_key);
		bool KeyOptions(int a_key);
		bool KeyPosition(int a_key);
		bool KeyDeals(int a_key);
		void OpenDealReceipt(const Deal& a_deal, int a_number);
		// the deals: what the app did itself, and what changed elsewhere since it last looked
		void LoadDeals();
		void SaveDeals();
		void BookDeal(int a_company, int a_qty, double a_total, double a_fee);
		void SyncDeals();
		std::vector<const Deal*> PositionDeals() const;  // of the company on the position page, newest first
		std::vector<const Deal*> FilteredDeals() const;  // the deals list with its filter, newest first
		void OpenReceipt(const TradeResult& a_r);
		void UpdateAnim();  // the fast timer runs while something moves
		void StopTickIfIdle();  // the app is closed: the slow timer stops once the market has what it needs
		void OpenOrder(int a_company, int a_side);
		void ExecuteOrder();
		void ToggleWatch(int a_company);
		int  OrderMax() const;

		// drawing (view.cpp)
		void DrawHeader(Canvas& c, const Theme& t, const Layout& g);
		void DrawTabs(Canvas& c, const Theme& t, const Layout& g);
		void DrawList(Canvas& c, const Theme& t, const Layout& g, int x, int y, int w, int h);
		void DrawDetail(Canvas& c, const Theme& t, const Layout& g, int x, int y, int w, int h);
		void DrawDepot(Canvas& c, const Theme& t, const Layout& g, int x, int y, int w, int h);
		void DrawOptions(Canvas& c, const Theme& t, const Layout& g, int x, int y, int w, int h);
		void DrawOrder(Canvas& c, const Theme& t, const Layout& g);
		void DrawReceipt(Canvas& c, const Theme& t, const Layout& g);
		void DrawPendingRow(Canvas& c, const Theme& t, const Layout& g, int x, int y, int w, int h);
		void DrawTicker(Canvas& c, const Theme& t, const Layout& g);
		void DrawPosition(Canvas& c, const Theme& t, const Layout& g, int x, int y, int w, int h);
		void DrawDeals(Canvas& c, const Theme& t, const Layout& g, int x, int y, int w, int h);
		void DrawDealRow(Canvas& c, const Theme& t, const Layout& g, const Deal& d, int x, int y, int w, int h, bool sel, bool withName);

		// the news line: one item at a time, sliding in; a long one scrolls through before the next
		struct TickerItem
		{
			std::string text;
			double      move = 0;
			bool        hasMove = false;
			int         kind = 0;  // 0 exchange news, 2 market, 3 quotes
			struct Quote
			{
				std::string name;
				double      price = 0, pct = 0;
			};
			std::vector<Quote> quotes;  // kind 3: as many as fit on the line
		};
		std::vector<TickerItem> TickerItems() const;
		bool                    TickerMoving() const;  // sliding in or scrolling
		void                    StepTicker();          // on to the next item when this one has had its time
		void DrawPrompts(Canvas& c, const Theme& t, const Layout& g);
		void DrawLoading(Canvas& c, const Theme& t, const Layout& g, int x, int y, int w, int h);
		void DrawEmpty(Canvas& c, const Theme& t, const Layout& g, int x, int y, int w, const std::string& a_text);

		Host&                   m_host;
		std::unique_ptr<Market> m_market;
		Settings                m_settings;
		std::set<std::string>   m_watch;
		bool                    m_loaded = false;
		bool                    m_shown = false;

		int              m_tab = kTabDepot, m_prevTab = kTabAll;
		std::vector<int> m_sel = std::vector<int>(kTabCount, 0), m_top = std::vector<int>(kTabCount, 0);
		bool             m_detail = false;  // narrow screens: the detail page of the selected company
		int              m_detailRange = 0;
		int              m_detailRow = 1;  // focus in the detail: 0 range chips, 1 buttons
		int              m_detailBtn = 0;  // 0 buy, 1 sell, 2 watch
		int              m_optRow = 0;
		bool             m_optEntered = false;  // on the options tab: inside the list (else only the tab is chosen)
		bool             m_cacheSaved = false;
		Order            m_order;
		Receipt          m_receipt;
		bool             m_anim = false;

		Ledger                          m_ledger;
		std::map<std::string, Holding> m_seen;  // the shares as the app last saw them
		bool                            m_seenValid = false;
		int                             m_syncAfter = 0;  // deals are compared only once the market sent news after this
		bool                            m_depotBtn = false;  // the "deals" button above the portfolio table has the focus
		bool                            m_pos = false;       // the position page of the selected portfolio row
		int                             m_posCompany = -1;
		int                             m_posFocus = 2;  // 0 buy, 1 sell, 2 the deals list
		int                             m_posRow = 0, m_posTop = 0;
		bool                            m_dealsOpen = false;  // the list of all deals
		int                             m_dealFilter = 0;     // 0 all, 1 buys, 2 sells, 3 the last 30 days
		int                             m_dealRow = 0, m_dealTop = 0, m_dealRowsVisible = 6, m_posRowsVisible = 3;

		std::string m_toast;
		bool        m_toastError = false;
		int64_t     m_toastUntil = 0;
		std::size_t m_tickerIdx = 0;
		int64_t     m_tickerAt = 0, m_tickerLen = 0;  // when the item came, how long it stays (ms)
		int         m_tickerOverflow = 0;             // pixels the item is wider than the line
		int         m_drawnMinute = -1;
		int         m_rowsVisible = 6;
	};
}
