// The app's words in German and English, and numbers in the style of each.
#pragma once

#include <string>

namespace Mammon
{
	enum class S
	{
		kBrokerage, kOpen, kClosed, kDemo,
		kTabDepot, kTabWatch, kTabAll, kTabOptions,
		kSecurity, kPriceDay, kCloseDay,
		kInDepot, kAvgCost, kProfit, kHighLow, kShares, kPieces,
		kBuy, kSell, kWatch, kUnwatch, kTrade,
		kRangeDay, kRangeWeek, kRangeMonth,
		kOrder, kOrderBuy, kOrderSell, kQuantity, kValue, kFee, kTotal, kAfter, kCancel, kConfirmBuy, kConfirmSell, kMax,
		kDisclaimer, kDemoNote,
		kDepotValue, kToday, kOverall, kCash,
		kColStock, kColQty, kColPrice, kColValue, kColProfit,
		kEmptyDepot, kEmptyWatch,
		kClosedHint, kOpensIn,
		kNews,
		kOptTheme, kOptThemeSub, kThemeStandard, kThemeDark,
		kOptLang, kOptLangSub, kLangAuto,
		kOptStart, kOptStartSub,
		kOptTicker, kOptTickerSub, kOptWidget, kOptWidgetSub, kOptChart, kOptChartSub,
		kOptReset, kOptResetSub, kOn, kOff,
		kResetTitle, kResetText, kResetYes, kResetNo,
		kKeySelect, kKeyTab, kKeySector, kKeyTrade, kKeySell, kKeyWatch, kKeyAmount, kKeyRow, kKeyConfirm, kKeyChange,
		kKeyDone, kKeyBack, kKeyRange, kKeyOpen,
		kBought, kSold, kErrClosed, kErrMoney, kErrShares, kWatchOn, kWatchOff,
		kUp, kDown,
		kWidget,
		kAppName,
		kSent, kErrOffline, kErrRejected, kErrQty, kConnecting, kOffline, kWaitMarket, kOfflineText, kLiveNote,
		kRcTitle, kRcNo, kRcRunning, kRcDone, kRcFailed, kRcSecurity, kRcPrice, kRcTime, kRcVenue, kRcNoteRunning, kRcNoteDone,
		kRcNoteFailed, kKeyClose, kPendingRow, kRcWaited,
		kLoadTitle, kLoadConnect, kLoadNames, kLoadHint, kOptStyle, kOptStyleSub, kStyleLine, kStyleCandles, kTickLoading, kNoChart, kTickWorld, kTickDepot, kTickOpen, kTickClosed, kTickBreadth, kTickHigh, kTickLow, kFlavorUp1, kFlavorUp2, kFlavorUp3, kFlavorDown1, kFlavorDown2, kFlavorDown3, kLoadPrices, kLoadSeconds, kChartLoading, kOptLogos, kOptLogosSub, kLogoColor, kLogoMono, kOptEnter, kKeyOpenOpt,
		kDeals, kDealBuy, kDealSell, kDealTaken, kSrcPhone, kSrcTerminal, kSrcTaken, kSrcPhoneLong, kSrcTerminalLong, kSrcTakenLong,
		kResult, kFilterAll, kFilterBuys, kFilterSells, kFilter30, kSumFees, kSumRealised, kColDate, kColKind, kColAmount,
		kPosPrice, kPosOpen, kPosRealised, kPosFees, kPosSince, kPosChart, kPosNoDeals, kNoDeals, kKeySide, kKeyReceipt, kKeyFilter,
		kRcArchive, kRcTaken, kRcSource, kRcWhen, kRcNotePhone, kRcNoteTerminal, kRcNoteTaken, kDealFee,
	};

	struct Lang
	{
		bool en = false;
	};

	const char* Tr(Lang a_lang, S a_id);
	// a_scheme 0: the demo's sectors, 1: the sectors of the Settled Systems market mod
	const char* SectorName(Lang a_lang, int a_sector, int a_scheme = 0);

	// 1.284 / 1,284
	std::string Num(Lang a_lang, double a_value, int a_decimals = 0);
	// "1.284 Cr"
	std::string Credits(Lang a_lang, double a_value);
	// "+3,0 %" / "+3.0%"
	std::string Pct(Lang a_lang, double a_value, bool a_sign = true);
	// "+38" with sign
	std::string Signed(Lang a_lang, double a_value);
	// "13:42"
	std::string Clock(int a_hour, int a_minute);
}
