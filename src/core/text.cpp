#include "core/text.h"

#include <cmath>
#include <cstdio>

namespace Mammon
{
	namespace
	{
		struct Pair
		{
			S           id;
			const char* de;
			const char* en;
		};

		// clang-format off
		constexpr Pair kWords[] = {
			{ S::kBrokerage, "BROKERAGE \xC2\xB7 B\xC3\x96RSE", "BROKERAGE \xC2\xB7 EXCHANGE" },
			{ S::kOpen, "B\xC3\x96RSE OFFEN", "MARKET OPEN" },
			{ S::kClosed, "GESCHLOSSEN", "CLOSED" },
			{ S::kDemo, "DEMO", "DEMO" },
			{ S::kTabDepot, "Depot", "Portfolio" },
			{ S::kTabWatch, "Merkliste", "Watchlist" },
			{ S::kTabAll, "Alle", "All" },
			{ S::kTabOptions, "Optionen", "Options" },
			{ S::kSecurity, "WERTPAPIER", "SECURITY" },
			{ S::kPriceDay, "KURS \xC2\xB7 TAG", "PRICE \xC2\xB7 DAY" },
			{ S::kCloseDay, "SCHLUSS \xC2\xB7 TAG", "CLOSE \xC2\xB7 DAY" },
			{ S::kInDepot, "IM DEPOT", "HELD" },
			{ S::kAvgCost, "EINSTAND", "AVG. COST" },
			{ S::kProfit, "GEWINN", "PROFIT" },
			{ S::kHighLow, "HOCH / TIEF", "HIGH / LOW" },
			{ S::kShares, "St\xC3\xBC" "ck", "shares" },
			{ S::kPieces, "Stk", "sh" },
			{ S::kBuy, "KAUFEN", "BUY" },
			{ S::kSell, "VERKAUFEN", "SELL" },
			{ S::kWatch, "\xE2\x98\x85 MERKEN", "\xE2\x98\x85 WATCH" },
			{ S::kUnwatch, "ENTFERNEN", "UNWATCH" },
			{ S::kTrade, "Handeln", "Trade" },
			{ S::kRangeDay, "TAG", "DAY" },
			{ S::kRangeWeek, "WOCHE", "WEEK" },
			{ S::kRangeMonth, "MONAT", "MONTH" },
			{ S::kOrder, "ORDER", "ORDER" },
			{ S::kOrderBuy, "ORDER \xC2\xB7 KAUF", "ORDER \xC2\xB7 BUY" },
			{ S::kOrderSell, "ORDER \xC2\xB7 VERKAUF", "ORDER \xC2\xB7 SELL" },
			{ S::kQuantity, "St\xC3\xBC" "ck", "shares" },
			{ S::kValue, "Kurswert", "Value" },
			{ S::kFee, "Courtage 2 %", "Brokerage fee 2%" },
			{ S::kTotal, "Gesamt", "Total" },
			{ S::kAfter, "Danach verf\xC3\xBC" "gbar", "Available after" },
			{ S::kCancel, "ABBRECHEN", "CANCEL" },
			{ S::kConfirmBuy, "KAUF BEST\xC3\x84TIGEN", "CONFIRM BUY" },
			{ S::kConfirmSell, "VERKAUF BEST\xC3\x84TIGEN", "CONFIRM SALE" },
			{ S::kMax, "Max", "Max" },
			{ S::kDisclaimer, "GalBank haftet nicht f\xC3\xBCr Kursverluste. Alle Transaktionen in Credits (Cr).", "GalBank is not liable for losses. All transactions in credits (Cr)." },
			{ S::kDemoNote, "Demo-Markt mit \xC3\x9C" "bungsguthaben: keine echten Credits.", "Demo market with practice funds: no real credits." },
			{ S::kDepotValue, "DEPOTWERT", "PORTFOLIO" },
			{ S::kToday, "HEUTE", "TODAY" },
			{ S::kOverall, "GESAMT", "OVERALL" },
			{ S::kCash, "Guthaben", "Cash" },
			{ S::kColStock, "WERTPAPIER", "SECURITY" },
			{ S::kColQty, "ST\xC3\x9C" "CK", "QTY" },
			{ S::kColPrice, "KURS", "PRICE" },
			{ S::kColValue, "WERT", "VALUE" },
			{ S::kColProfit, "GEWINN", "PROFIT" },
			{ S::kEmptyDepot, "Noch keine Aktien im Depot. W\xC3\xA4hle unter \xE2\x80\x9E" "Alle\xE2\x80\x9C eine Firma und dr\xC3\xBC" "cke Enter.", "No shares yet. Pick a company under \xE2\x80\x9C" "All\xE2\x80\x9D and press Enter." },
			{ S::kEmptyWatch, "Die Merkliste ist leer. W\xC3\xA4hle eine Firma, Enter, dann \xE2\x98\x85 Merken.", "Your watchlist is empty. Pick a company, press Enter, then \xE2\x98\x85 Watch." },
			{ S::kClosedHint, "Schlusskurs von heute. Der Handel \xC3\xB6" "ffnet wieder um 09:00 UT, in %s.", "Today's closing price. Trading opens again at 09:00 UT, in %s." },
			{ S::kOpensIn, "%d Std %02d Min", "%dh %02dm" },
			{ S::kNews, "GAL BANK NEWS", "GAL BANK NEWS" },
			{ S::kOptTheme, "Darstellung", "Appearance" },
			{ S::kOptThemeSub, "Standard ist hell wie der GalBank-Kiosk", "Standard is light like the GalBank kiosk" },
			{ S::kThemeStandard, "STANDARD", "STANDARD" },
			{ S::kThemeDark, "DARK MODE", "DARK MODE" },
			{ S::kOptLang, "Sprache", "Language" },
			{ S::kOptLangSub, "Automatisch folgt dem Handy", "Automatic follows the phone" },
			{ S::kLangAuto, "AUTO", "AUTO" },
			{ S::kOptStart, "Startseite", "Start page" },
			{ S::kOptStartSub, "Was die App beim \xC3\x96" "ffnen zeigt", "What the app shows when opened" },
			{ S::kOptTicker, "News-Ticker", "News ticker" },
			{ S::kOptTickerSub, "Laufband unten", "The line at the bottom" },
			{ S::kOptWidget, "Auf dem Handy-Startbildschirm", "On the phone's home screen" },
			{ S::kOptWidgetSub, "Depotwert und Tages\xC3\xA4nderung", "Portfolio value and today's change" },
			{ S::kOptChart, "Diagramm", "Chart" },
			{ S::kOptChartSub, "Zeitraum der Kurskurve", "Time span of the price chart" },
			{ S::kOptReset, "Demo-Depot zur\xC3\xBC" "cksetzen", "Reset demo portfolio" },
			{ S::kOptResetSub, "Wieder 50.000 Cr \xC3\x9C" "bungsguthaben, keine Aktien", "Back to 50,000 Cr practice funds, no shares" },
			{ S::kOn, "AN", "ON" },
			{ S::kOff, "AUS", "OFF" },
			{ S::kResetTitle, "Demo-Depot zur\xC3\xBC" "cksetzen?", "Reset demo portfolio?" },
			{ S::kResetText, "Alle Aktien werden entfernt und das Guthaben steht wieder auf 50.000 Cr \xC3\x9C" "bungsguthaben.", "All shares are removed and the cash goes back to 50,000 Cr practice funds." },
			{ S::kResetYes, "Zur\xC3\xBC" "cksetzen", "Reset" },
			{ S::kResetNo, "Abbrechen", "Cancel" },
			{ S::kKeySelect, "W\xC3\xA4hlen", "Select" },
			{ S::kKeyTab, "Reiter", "Tab" },
			{ S::kKeySector, "Sektor", "Sector" },
			{ S::kKeyTrade, "Handeln", "Trade" },
			{ S::kKeySell, "Verkaufen", "Sell" },
			{ S::kKeyWatch, "Merken", "Watch" },
			{ S::kKeyAmount, "Menge", "Amount" },
			{ S::kKeyRow, "Zeile", "Row" },
			{ S::kKeyConfirm, "Best\xC3\xA4tigen", "Confirm" },
			{ S::kKeyChange, "\xC3\x84ndern", "Change" },
			{ S::kKeyDone, "Fertig", "Done" },
			{ S::kKeyBack, "Zur\xC3\xBC" "ck", "Back" },
			{ S::kKeyRange, "Zeitraum", "Range" },
			{ S::kKeyOpen, "\xC3\x96" "ffnen", "Open" },
			{ S::kBought, "Gekauft: %d \xC3\x97 %s f\xC3\xBCr %s", "Bought %d \xC3\x97 %s for %s" },
			{ S::kSold, "Verkauft: %d \xC3\x97 %s f\xC3\xBCr %s", "Sold %d \xC3\x97 %s for %s" },
			{ S::kErrClosed, "Die B\xC3\xB6rse ist geschlossen.", "The market is closed." },
			{ S::kErrMoney, "Nicht genug Guthaben.", "Not enough cash." },
			{ S::kErrShares, "So viele Aktien hast du nicht.", "You do not have that many shares." },
			{ S::kWatchOn, "%s steht auf der Merkliste.", "%s is on your watchlist." },
			{ S::kSent, "Auftrag gesendet: %s \xC3\x97 %s. Die B\xC3\xB6rse braucht bis zu einer Minute \xE2\x80\xA6", "Order sent: %s \xC3\x97 %s. The exchange takes up to a minute \xE2\x80\xA6" },
			{ S::kErrOffline, "Die B\xC3\xB6rse antwortet gerade nicht.", "The exchange is not answering right now." },
			{ S::kErrRejected, "Die B\xC3\xB6rse hat den Auftrag abgelehnt.", "The exchange turned the order down." },
			{ S::kErrQty, "Diese Menge nimmt die B\xC3\xB6rse nicht an.", "The exchange does not take that quantity." },
			{ S::kConnecting, "VERBINDE", "CONNECTING" },
			{ S::kOffline, "OFFLINE", "OFFLINE" },
			{ S::kWaitMarket, "Warte auf die Kurse der B\xC3\xB6rse \xE2\x80\xA6", "Waiting for the exchange's prices \xE2\x80\xA6" },
			{ S::kOfflineText, "Die B\xC3\xB6rse antwortet nicht. L\xC3\xA4uft die Settled Systems Stock Exchange schon? Nach dem Einschalten des StarPhones dauert es einen Moment.", "The exchange is not answering. Is the Settled Systems Stock Exchange running yet? After the StarPhone starts up it takes a moment." },
			{ S::kLiveNote, "Kurse und Depot: Settled Systems Stock Exchange von X2357.", "Prices and portfolio: Settled Systems Stock Exchange by X2357." },
			{ S::kRcTitle, "AUFTRAGSBEST\xC3\x84TIGUNG", "ORDER CONFIRMATION" },
			{ S::kRcNo, "Nr.", "No." },
			{ S::kRcRunning, "IN BEARBEITUNG", "PROCESSING" },
			{ S::kRcDone, "AUSGEF\xC3\x9CHRT", "EXECUTED" },
			{ S::kRcFailed, "NICHT AUSGEF\xC3\x9CHRT", "NOT EXECUTED" },
			{ S::kRcSecurity, "Wertpapier", "Security" },
			{ S::kRcPrice, "Kurs je Aktie", "Price per share" },
			{ S::kRcTime, "Auftragszeit", "Order time" },
			{ S::kRcVenue, "Handelsplatz", "Venue" },
			{ S::kRcNoteRunning, "Die B\xC3\xB6rse best\xC3\xA4tigt Auftr\xC3\xA4ge meist innerhalb einer Minute. Du kannst das Fenster schlie\xC3\x9F" "en, der Auftrag l\xC3\xA4uft weiter und erscheint dann im Depot.", "The exchange usually confirms orders within a minute. You can close this window: the order keeps running and then shows up in your portfolio." },
			{ S::kRcNoteDone, "Der Auftrag ist ausgef\xC3\xBChrt und im Depot verbucht.", "The order is executed and booked to your portfolio." },
			{ S::kRcNoteFailed, "Es wurden keine Credits bewegt.", "No credits were moved." },
			{ S::kKeyClose, "Schlie\xC3\x9F" "en", "Close" },
			{ S::kDeals, "UMS\xC3\x84TZE", "TRADES" },
			{ S::kDealBuy, "Kauf", "Buy" },
			{ S::kDealSell, "Verkauf", "Sale" },
			{ S::kDealTaken, "Bestand", "Holding" },
			{ S::kSrcPhone, "Mobil", "Mobile" },
			{ S::kSrcTerminal, "Terminal", "Terminal" },
			{ S::kSrcTaken, "\xC3\x9C" "bernommen", "Taken over" },
			{ S::kSrcPhoneLong, "GalBank Mobil", "GalBank Mobile" },
			{ S::kSrcTerminalLong, "B\xC3\xB6rsenterminal", "Exchange terminal" },
			{ S::kSrcTakenLong, "Bestand vor Aufzeichnung", "Held before recording" },
			{ S::kResult, "Ergebnis", "Result" },
			{ S::kFilterAll, "ALLE", "ALL" },
			{ S::kFilterBuys, "K\xC3\x84UFE", "BUYS" },
			{ S::kFilterSells, "VERK\xC3\x84UFE", "SALES" },
			{ S::kFilter30, "30 TAGE", "30 DAYS" },
			{ S::kSumFees, "GEB\xC3\x9CHREN", "FEES" },
			{ S::kSumRealised, "REALISIERT", "REALISED" },
			{ S::kColDate, "DATUM", "DATE" },
			{ S::kColKind, "ART", "TYPE" },
			{ S::kColAmount, "BETRAG", "AMOUNT" },
			{ S::kPosPrice, "KURS", "PRICE" },
			{ S::kPosOpen, "GEWINN OFFEN", "OPEN GAIN" },
			{ S::kPosRealised, "GEWINN REALISIERT", "REALISED GAIN" },
			{ S::kPosFees, "GEB\xC3\x9CHREN BEZAHLT", "FEES PAID" },
			{ S::kPosSince, "IM DEPOT SEIT", "HELD SINCE" },
			{ S::kPosChart, "KURS UND UMS\xC3\x84TZE \xC2\xB7 30 TAGE", "PRICE AND TRADES \xC2\xB7 30 DAYS" },
			{ S::kPosNoDeals, "Noch keine Ums\xC3\xA4tze aufgezeichnet.", "No trades recorded yet." },
			{ S::kNoDeals, "Noch keine Ums\xC3\xA4tze. K\xC3\xA4ufe und Verk\xC3\xA4ufe erscheinen hier, sobald sie ausgef\xC3\xBChrt sind.", "No trades yet. Buys and sales show up here once they are executed." },
			{ S::kKeySide, "Bereich", "Section" },
			{ S::kKeyReceipt, "Beleg", "Receipt" },
			{ S::kKeyFilter, "Filter", "Filter" },
			{ S::kRcArchive, "UMSATZ", "TRADE" },
			{ S::kRcTaken, "\xC3\x9C" "BERNOMMEN", "TAKEN OVER" },
			{ S::kRcSource, "Ausgef\xC3\xBChrt \xC3\xBC" "ber", "Executed via" },
			{ S::kRcWhen, "Zeitpunkt", "Date" },
			{ S::kRcNotePhone, "\xC3\x9C" "ber das Handy erteilt und im Depot verbucht.", "Placed on the phone and booked to your portfolio." },
			{ S::kRcNoteTerminal, "Au\xC3\x9F" "erhalb des Handys ausgef\xC3\xBChrt, etwa an einem B\xC3\xB6rsenterminal. Der Kurs ist aus dem Einstand errechnet, die Geb\xC3\xBChr ist nicht bekannt.", "Executed away from the phone, at an exchange terminal for instance. The price comes from the booked cost; the fee is not known." },
			{ S::kRcNoteTaken, "Dieser Bestand lag schon im Depot, bevor die Ums\xC3\xA4tze aufgezeichnet wurden. Als Kurs gilt der durchschnittliche Einstand.", "These shares were in the portfolio before trades were recorded. Their price is the average cost." },
			{ S::kDealFee, "Geb\xC3\xBChr %s", "Fee %s" },
			{ S::kPendingRow, "IN BEARBEITUNG", "PROCESSING" },
			{ S::kRcWaited, "seit %s", "for %s" },
			{ S::kLoadTitle, "B\xC3\x96RSE WIRD GELADEN", "LOADING THE EXCHANGE" },
			{ S::kLoadConnect, "Verbindung zur B\xC3\xB6rse", "Connecting to the exchange" },
			{ S::kLoadNames, "Firmennamen", "Company names" },
			{ S::kLoadPrices, "Kurse empfangen", "Receiving prices" },
			{ S::kLoadSeconds, "seit %d s", "for %d s" },
			{ S::kChartLoading, "VERLAUF WIRD GELADEN", "LOADING THE CHART" },
			{ S::kLoadHint, "Nach dem Einschalten ist die B\xC3\xB6rse oft ein bis zwei Minuten besch\xC3\xA4" "ftigt, bevor sie die ersten Kurse schickt. Die Namen merkt sich die App f\xC3\xBCr das n\xC3\xA4" "chste Mal.", "After start-up the exchange is often busy for a minute or two before it sends the first prices. The app remembers the names for next time." },
			{ S::kOptStyle, "Diagrammart", "Chart style" },
			{ S::kOptStyleSub, "Linie oder Kerzen (Er\xC3\xB6" "ffnung, Hoch, Tief, Schluss)", "Line or candles (open, high, low, close)" },
			{ S::kStyleLine, "Linie", "Line" },
			{ S::kStyleCandles, "Kerzen", "Candles" },
			{ S::kOptLogos, "Firmenlogos", "Company logos" },
			{ S::kOptLogosSub, "Farbig oder in der Schriftfarbe", "In colour or in the text colour" },
			{ S::kLogoColor, "Farbig", "Colour" },
			{ S::kLogoMono, "Einfarbig", "Mono" },
			{ S::kOptEnter, "Enter oder \xE2\x86\x93 \xC3\xB6" "ffnet die Optionen", "Enter or \xE2\x86\x93 opens the options" },
			{ S::kKeyOpenOpt, "\xC3\x96" "ffnen", "Open" },
			{ S::kWatchOff, "%s ist nicht mehr auf der Merkliste.", "%s left your watchlist." },
			{ S::kUp, "%s legt %s zu", "%s up %s" },
			{ S::kTickWorld, "WELT", "WORLD" },
			{ S::kTickLoading, "Die B\xC3\xB6rse wird geladen \xE2\x80\xA6", "Loading the exchange \xE2\x80\xA6" },
			{ S::kNoChart, "NOCH KEIN VERLAUF", "NO HISTORY YET" },
			{ S::kTickDepot, "Ihr Depot: %s", "Your portfolio: %s" },
			{ S::kTickOpen, "B\xC3\xB6rse ge\xC3\xB6" "ffnet, Handel bis %s UT", "Exchange open, trading until %s UT" },
			{ S::kTickClosed, "B\xC3\xB6rse geschlossen, \xC3\xB6" "ffnet in %s", "Exchange closed, opens in %s" },
			{ S::kTickBreadth, "Markt\xC3\xBC" "berblick: %d Werte im Plus, %d im Minus", "Market: %d up, %d down" },
			{ S::kTickHigh, "%s auf Tageshoch", "%s at the day's high" },
			{ S::kTickLow, "%s auf Tagestief", "%s at the day's low" },
			{ S::kFlavorUp1, "Starke Nachfrage nach Aktien von %s", "Strong demand for %s shares" },
			{ S::kFlavorUp2, "Analysten heben das Kursziel f\xC3\xBCr %s an", "Analysts raise their target for %s" },
			{ S::kFlavorUp3, "%s meldet volle Auftragsb\xC3\xBC" "cher", "%s reports full order books" },
			{ S::kFlavorDown1, "Gewinnmitnahmen bei %s", "Profit-taking at %s" },
			{ S::kFlavorDown2, "%s senkt die Prognose", "%s lowers its outlook" },
			{ S::kFlavorDown3, "Lieferengp\xC3\xA4sse belasten %s", "Supply problems weigh on %s" },
			{ S::kDown, "%s gibt %s nach", "%s down %s" },
			{ S::kWidget, "Depot %s \xC2\xB7 %s", "Portfolio %s \xC2\xB7 %s" },
			{ S::kAppName, "B\xC3\xB6rse", "Stocks" },
		};
		// clang-format on

		constexpr const char* kSectorsDe[] = { "Luft- & Raumfahrt", "Waffen", "Finanzen", "Technik", "Rohstoffe", "Nahrung", "Medizin", "Transport" };
		constexpr const char* kSectorsEn[] = { "Aerospace", "Weapons", "Finance", "Tech", "Resources", "Food", "Medicine", "Transport" };
	}

	const char* Tr(Lang a_lang, S a_id)
	{
		for (const auto& w : kWords)
			if (w.id == a_id) return a_lang.en ? w.en : w.de;
		return "?";
	}

	const char* SectorName(Lang a_lang, int a_sector, int a_scheme)
	{
		if (a_sector < 0 || a_sector >= 8) return "?";
		if (a_scheme == 1) {
			static const char* const de[8] = { "Luft- & Raumfahrt", "Technik", "Konsum", "Finanzen & Medien", "Rohstoffe & Energie", "Verteidigung",
				"Medizin & Biotech", "Transport & Luxus" };
			static const char* const en[8] = { "Aerospace", "Technology", "Consumer", "Finance & media", "Resources & energy", "Defence",
				"Medical & biotech", "Transport & luxury" };
			return a_lang.en ? en[a_sector] : de[a_sector];
		}
		return a_lang.en ? kSectorsEn[a_sector] : kSectorsDe[a_sector];
	}

	std::string Num(Lang a_lang, double a_value, int a_decimals)
	{
		const bool   neg = a_value < 0;
		const double scale = std::pow(10.0, a_decimals);
		const auto   whole = static_cast<long long>(std::llround(std::fabs(a_value) * scale));
		long long    ip = whole / static_cast<long long>(scale);
		const long long fp = whole % static_cast<long long>(scale);
		std::string  digits = std::to_string(ip), grouped;
		for (std::size_t i = 0; i < digits.size(); ++i) {
			if (i > 0 && (digits.size() - i) % 3 == 0) grouped += a_lang.en ? ',' : '.';
			grouped += digits[i];
		}
		if (a_decimals > 0) {
			char buf[32];
			std::snprintf(buf, sizeof(buf), "%0*lld", a_decimals, fp);
			grouped += a_lang.en ? '.' : ',';
			grouped += buf;
		}
		return (neg && whole != 0 ? "\xE2\x88\x92" : "") + grouped;
	}

	std::string Credits(Lang a_lang, double a_value) { return Num(a_lang, a_value) + " Cr"; }

	std::string Pct(Lang a_lang, double a_value, bool a_sign)
	{
		std::string s = Num(a_lang, a_value, 1);
		const bool  zero = std::llround(std::fabs(a_value) * 10.0) == 0;
		if (a_sign && a_value > 0 && !zero) s = "+" + s;
		return s + (a_lang.en ? "%" : " %");
	}

	std::string Signed(Lang a_lang, double a_value)
	{
		std::string s = Num(a_lang, a_value);
		if (std::llround(a_value) > 0) s = "+" + s;
		return s;
	}

	std::string Clock(int a_hour, int a_minute)
	{
		char buf[16];
		std::snprintf(buf, sizeof(buf), "%02d:%02d", a_hour, a_minute);
		return buf;
	}
}
