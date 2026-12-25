#include "core/ledger.h"

#include "core/util.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace Mammon
{
	GameDate GameDate::From(double a_hours)
	{
		// as StarPhone Notes reads the phone's game hours: months of 31 days
		GameDate g;
		if (!(a_hours > 0)) return g;
		const double  whole = std::floor(a_hours);
		const int64_t h = int64_t(whole);
		g.min = int((a_hours - whole) * 60.0) % 60;
		g.h = int(h % 24);
		const int64_t days = h / 24;
		g.d = int(days % 31);
		const int64_t months = days / 31;
		g.m0 = int(months % 12);
		g.y = int(months / 12);
		if (g.y < 1000) g.y += 2000;
		return g;
	}

	std::string DateText(double a_hours, bool a_year)
	{
		const auto g = GameDate::From(a_hours);
		char       buf[32];
		if (a_year) std::snprintf(buf, sizeof(buf), "%02d.%02d.%d", g.d, g.m0 + 1, g.y);
		else std::snprintf(buf, sizeof(buf), "%02d.%02d.", g.d, g.m0 + 1);
		return buf;
	}

	void Ledger::Add(Deal a_deal)
	{
		// in time order (a deal seen later may have happened before the last one written)
		auto at = deals.end();
		while (at != deals.begin() && std::prev(at)->hours > a_deal.hours) --at;
		deals.insert(at, std::move(a_deal));
		if (deals.size() > kMost) deals.erase(deals.begin(), deals.begin() + std::ptrdiff_t(deals.size() - kMost));
	}

	namespace
	{
		std::string Clean(std::string a)
		{
			for (auto& ch : a)
				if (ch == '\t' || ch == '\n' || ch == '\r') ch = ' ';
			return a;
		}
	}

	std::string Ledger::Save() const
	{
		std::string out = started ? "1\tstarted\n" : "1\n";
		char        buf[160];
		for (const auto& d : deals) {
			std::snprintf(buf, sizeof(buf), "%.4f\t%d\t%.6g\t%.6g\t%.6g\t%.6g\t%d\t%d\t", d.hours, d.qty, d.price, d.fee, d.total, d.result, d.source,
				d.feeKnown ? 1 : 0);
			out += buf + Clean(d.key) + "\t" + Clean(d.ticker) + "\t" + Clean(d.name) + "\n";
		}
		return out;
	}

	void Ledger::Load(const std::string& a_text)
	{
		deals.clear();
		started = false;
		const auto lines = Split(a_text, '\n');
		if (lines.empty() || lines[0].rfind("1", 0) != 0) return;
		started = lines[0].find("started") != std::string::npos;
		for (std::size_t i = 1; i < lines.size(); ++i) {
			const auto f = Split(lines[i], '\t');
			if (f.size() < 11) continue;
			Deal d;
			d.hours = std::atof(f[0].c_str());
			d.qty = std::atoi(f[1].c_str());
			d.price = std::atof(f[2].c_str());
			d.fee = std::atof(f[3].c_str());
			d.total = std::atof(f[4].c_str());
			d.result = std::atof(f[5].c_str());
			d.source = std::clamp(std::atoi(f[6].c_str()), 0, 2);
			d.feeKnown = std::atoi(f[7].c_str()) != 0;
			d.key = f[8], d.ticker = f[9], d.name = f[10];
			if (d.qty != 0 && !d.key.empty()) deals.push_back(std::move(d));
		}
	}

	bool Ledger::DropAfter(double a_hours)
	{
		const auto n = deals.size();
		std::erase_if(deals, [a_hours](const Deal& d) { return d.hours > a_hours + 1e-3; });
		return deals.size() != n;
	}

	std::map<std::string, Position> Ledger::All() const
	{
		std::map<std::string, Position> out;
		for (const auto& d : deals) {
			auto& p = out[d.key];
			p.fees += d.feeKnown ? d.fee : 0.0;
			if (d.qty > 0) {
				if (p.qty <= 0) p.since = d.hours;
				p.cost = (p.cost * double(std::max(0, p.qty)) + d.price * double(d.qty)) / double(std::max(0, p.qty) + d.qty);
				p.qty = std::max(0, p.qty) + d.qty;
			} else {
				p.realised += d.result;
				p.qty += d.qty;
				if (p.qty <= 0) {
					p.qty = 0;
					p.since = -1;
				}
			}
		}
		return out;
	}

	Position Ledger::Of(const std::string& a_key) const
	{
		const auto all = All();
		const auto it = all.find(a_key);
		return it == all.end() ? Position{} : it->second;
	}
}
