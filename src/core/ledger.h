// The deals of the portfolio: every buy and sell, kept for the character played. The exchange itself keeps only the
// shares and what they cost, so the app writes down what it sees: its own orders, changes made elsewhere (at an
// exchange terminal; the price then comes from the cost the exchange books) and the shares held before the record
// began.
#pragma once

#include "core/market.h"

#include <map>
#include <string>
#include <vector>

namespace Mammon
{
	struct Deal
	{
		enum Source { kPhone = 0, kTerminal = 1, kTakenOver = 2 };

		double      hours = 0;  // game hours when it happened
		std::string key, ticker, name;
		int         qty = 0;  // > 0 bought, < 0 sold
		double      price = 0, fee = 0;
		double      total = 0;  // paid (buy) or received (sell), fee included
		double      result = 0;  // a sale: what it earned against the average cost
		int         source = kPhone;
		bool        feeKnown = true;

		bool Buy() const { return qty > 0; }
	};

	// a calendar day and time from game hours (as the phone shows them)
	struct GameDate
	{
		int y = 0, m0 = 0, d = 0, h = 0, min = 0;
		static GameDate From(double a_hours);
	};
	std::string DateText(double a_hours, bool a_year = true);  // "24.03.2331" / "24.03."

	// where one company's shares stand after the deals so far
	struct Position
	{
		int    qty = 0;
		double cost = 0;  // average price a share
		double realised = 0, fees = 0;
		double since = -1;  // when the shares held now began (-1: none held)
	};

	class Ledger
	{
	public:
		static constexpr std::size_t kMost = 400;  // the newest are kept (the store holds 64 KB)

		std::vector<Deal> deals;  // oldest first
		bool              started = false;  // the shares held when the record began are in

		void        Add(Deal a_deal);
		std::string Save() const;
		void        Load(const std::string& a_text);
		// forgets the deals after a_hours (an earlier moment of the same character)
		bool        DropAfter(double a_hours);
		Position    Of(const std::string& a_key) const;
		std::map<std::string, Position> All() const;
	};
}
