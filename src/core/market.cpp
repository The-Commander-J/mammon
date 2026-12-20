#include "core/market.h"

#include "core/util.h"

#include <cmath>
#include <cstdlib>
#include <sstream>

namespace Mammon
{
	namespace
	{
		int64_t FloorDiv(int64_t a, int64_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

		// a stable pseudo-random number in -1 .. 1 for (seed, n)
		double Hash(uint64_t a_seed, int64_t a_n)
		{
			uint64_t x = a_seed * 0x9E3779B97F4A7C15ull ^ uint64_t(a_n) * 0xBF58476D1CE4E5B9ull;
			x ^= x >> 30;
			x *= 0xBF58476D1CE4E5B9ull;
			x ^= x >> 27;
			x *= 0x94D049BB133111EBull;
			x ^= x >> 31;
			return double(x >> 11) / double(1ull << 52) - 1.0;
		}

		// smooth noise: random values every a_period steps, eased in between
		double Smooth(uint64_t a_seed, double a_t, double a_period)
		{
			const double  u = a_t / a_period;
			const int64_t i = int64_t(std::floor(u));
			const double  f = u - double(i);
			const double  e = f * f * (3.0 - 2.0 * f);
			return Hash(a_seed, i) * (1.0 - e) + Hash(a_seed, i + 1) * e;
		}

		uint64_t Seed(const std::string& a_ticker)
		{
			uint64_t h = 1469598103934665603ull;
			for (const char c : a_ticker) h = (h ^ uint8_t(c)) * 1099511628211ull;
			return h;
		}
	}

	int64_t TradingHour(double a_time)
	{
		const int64_t t = int64_t(std::floor(a_time));
		const int64_t d = FloorDiv(t, 24);
		const int64_t h = t - d * 24;
		if (h < kOpenHour) return (d - 1) * 24 + kCloseHour;
		if (h >= kCloseHour) return d * 24 + kCloseHour;
		return t;
	}

	int64_t PrevTradingHour(int64_t a_hour)
	{
		const int64_t d = FloorDiv(a_hour, 24);
		const int64_t h = a_hour - d * 24;
		if (h <= kOpenHour) return (d - 1) * 24 + kCloseHour;
		return a_hour - 1;
	}

	int64_t PrevClose(int64_t a_hour)
	{
		const int64_t d = FloorDiv(a_hour, 24);
		const int64_t h = a_hour - d * 24;
		// the opening hour already belongs to the new day; 17:00 is the close of its own day
		return (h >= kOpenHour ? d - 1 : d - 2) * 24 + kCloseHour;
	}

	// ---- Market helpers ----

	bool Market::IsOpen() const
	{
		const int h = HourOfDay();
		return h >= kOpenHour && h < kCloseHour;
	}

	int Market::HourOfDay() const
	{
		const double t = Time();
		return int(std::floor(t - std::floor(t / 24.0) * 24.0));
	}

	int Market::MinuteOfHour() const
	{
		const double t = Time();
		return std::clamp(int(std::floor((t - std::floor(t)) * 60.0 + 1e-6)), 0, 59);
	}

	double Market::UntilOpen() const
	{
		if (IsOpen()) return 0.0;
		const double t = Time();
		const double day = std::floor(t / 24.0);
		const double h = t - day * 24.0;
		return h < kOpenHour ? kOpenHour - h : 24.0 - h + kOpenHour;
	}

	std::vector<Candle> Market::Candles(int a_company, Range a_range) const
	{
		const auto          h = History(a_company, a_range);
		std::vector<Candle> out;
		for (std::size_t i = 1; i < h.size(); ++i) out.push_back({ h[i - 1], std::max(h[i - 1], h[i]), std::min(h[i - 1], h[i]), h[i] });
		return out;
	}

	std::vector<std::pair<int, int>> Market::DayMarks() const
	{
		std::vector<std::pair<int, int>> out;
		for (int hh = kOpenHour; hh <= kCloseHour; hh += 2) out.emplace_back(hh - kOpenHour + 1, hh);
		return out;
	}

	int Market::FindKey(const std::string& a_key) const
	{
		const auto& cs = Companies();
		for (int i = 0; i < int(cs.size()); ++i)
			if (cs[std::size_t(i)].key == a_key) return i;
		return -1;
	}

	int Market::Find(const std::string& a_ticker) const
	{
		const auto& cs = Companies();
		for (int i = 0; i < int(cs.size()); ++i)
			if (cs[std::size_t(i)].ticker == a_ticker) return i;
		return -1;
	}

	int Market::MaxBuy(int a_company) const
	{
		const double p = QuoteOf(a_company).price;
		if (p <= 0) return 0;
		int n = int(std::floor(Cash() / (p * (1.0 + kFeeRate))));
		while (n > 0 && double(n) * p + Fee(double(n) * p) > Cash() + 1e-6) --n;
		return std::max(0, n);
	}

	int Market::Owned(int a_company) const
	{
		const auto& h = Holdings();
		const auto  it = h.find(a_company);
		return it == h.end() ? 0 : it->second.qty;
	}

	double Market::PortfolioValue() const
	{
		double v = 0;
		for (const auto& [c, h] : Holdings()) v += double(h.qty) * QuoteOf(c).price;
		return v;
	}

	double Market::PortfolioCost() const
	{
		double v = 0;
		for (const auto& [c, h] : Holdings()) v += double(h.qty) * h.cost;
		return v;
	}

	double Market::PortfolioDayChange() const
	{
		double v = 0;
		for (const auto& [c, h] : Holdings()) v += double(h.qty) * QuoteOf(c).Change();
		return v;
	}

	// ---- demo ----

	DemoMarket::DemoMarket()
	{
		// 0 aerospace, 1 weapons, 2 finance, 3 technology, 4 resources, 5 food, 6 medicine, 7 transport
		m_companies = {
			{ "NOVA", "Nova Galactic", 0, 1240, 1.0 },      { "STRD", "Stroud-Eklund", 0, 860, 1.1 },
			{ "TAIY", "Taiyo Astroneering", 0, 510, 0.9 },  { "DEIM", "Deimos Staryards", 0, 1080, 1.0 },
			{ "HOPE", "HopeTech", 0, 210, 1.6 },            { "SLAY", "Slayton Aerospace", 0, 390, 1.2 },
			{ "PANO", "Panoptes", 0, 650, 1.0 },            { "AMUN", "Amun Dunn", 0, 470, 1.1 },
			{ "BLST", "Ballistic Solutions", 1, 420, 1.0 }, { "LARE", "Laredo Firearms", 1, 290, 1.1 },
			{ "ALLA", "Allied Armaments", 1, 260, 1.2 },    { "GALB", "GalBank", 2, 1310, 0.5 },
			{ "SOLC", "Sol Credit Union", 2, 180, 0.7 },    { "RYJN", "Ryujin Industries", 3, 2050, 1.2 },
			{ "SHNI", "Shinigami Labs", 3, 640, 1.8 },      { "DEEP", "Deep Core Mining", 4, 330, 1.4 },
			{ "HELI", "Helium Consortium", 4, 140, 1.5 },   { "XENO", "Xenofresh", 5, 76, 1.3 },
			{ "CHNK", "Chunks", 5, 58, 0.9 },               { "RELM", "Reliant Medical", 6, 540, 0.8 },
			{ "ENHC", "Enhance!", 6, 230, 1.0 },            { "TRID", "Trident Luxury Lines", 7, 720, 0.9 },
			{ "NATT", "New Atlantis Transit", 7, 95, 0.6 },  { "XPRS", "Kreet Express", 7, 120, 1.4 },
		};
		for (auto& c : m_companies) c.key = c.ticker;
	}

	double DemoMarket::PriceAt(int a_company, int64_t a_hour) const
	{
		const auto&    c = m_companies[std::size_t(a_company)];
		const uint64_t s = Seed(c.ticker);
		const double   t = double(a_hour);
		// slow and fast swings, scaled by the company's volatility: a few percent a day, up to about 25 % a month
		const double l = 0.13 * Smooth(s, t, 24.0 * 30) + 0.07 * Smooth(s + 1, t, 24.0 * 7) + 0.03 * Smooth(s + 2, t, 24.0) +
		                 0.012 * Smooth(s + 3, t, 3.0) + 0.004 * Hash(s + 4, a_hour);
		return std::max(1.0, std::round(c.base * std::exp(l * c.vol)));
	}

	Quote DemoMarket::QuoteOf(int a_company) const
	{
		Quote         q;
		const int64_t now = TradingHour(m_time);
		q.price = PriceAt(a_company, now);
		const int64_t prev = PrevClose(now);
		q.prevClose = PriceAt(a_company, prev);
		q.high = q.low = q.price;
		// today's hours from the opening up to now
		const int64_t open = FloorDiv(now, 24) * 24 + kOpenHour;
		for (int64_t h = open; h <= now; ++h) {
			const double p = PriceAt(a_company, h);
			q.high = std::max(q.high, p);
			q.low = std::min(q.low, p);
		}
		return q;
	}

	std::vector<double> DemoMarket::History(int a_company, Range a_range) const
	{
		std::vector<double> out;
		const int64_t       now = TradingHour(m_time);
		if (a_range == Range::kDay) {
			out.push_back(PriceAt(a_company, PrevClose(now)));
			const int64_t open = FloorDiv(now, 24) * 24 + kOpenHour;
			for (int64_t h = open; h <= now; ++h) out.push_back(PriceAt(a_company, h));
			return out;
		}
		const int days = a_range == Range::kWeek ? 7 : 30;
		const int64_t day = FloorDiv(now, 24);
		for (int k = days; k >= 1; --k) out.push_back(PriceAt(a_company, (day - k) * 24 + kCloseHour));
		out.push_back(PriceAt(a_company, now));
		return out;
	}

	std::vector<Candle> DemoMarket::Candles(int a_company, Range a_range) const
	{
		std::vector<Candle> out;
		const int64_t       now = TradingHour(m_time);
		const uint64_t      seed = Seed(m_companies[std::size_t(a_company)].ticker) + 77;
		// a candle from a_from (the price before) over the trading hours a_h0 .. a_h1
		auto candle = [&](int64_t a_from, int64_t a_h0, int64_t a_h1) {
			Candle c;
			c.open = PriceAt(a_company, a_from);
			c.high = c.low = c.open;
			for (int64_t h = a_h0; h <= a_h1; ++h) {
				const double p = PriceAt(a_company, h);
				// the price wandered a little inside the hour
				const double wig = p * 0.004 * (1.0 + Hash(seed, h));
				c.high = std::max(c.high, p + wig);
				c.low = std::min(c.low, p - wig * 0.8);
				c.close = p;
			}
			c.high = std::round(c.high), c.low = std::round(std::max(1.0, c.low));
			return c;
		};
		if (a_range == Range::kDay) {
			const int64_t open = FloorDiv(now, 24) * 24 + kOpenHour;
			for (int64_t h = open; h <= now; ++h) out.push_back(candle(h == open ? PrevClose(now) : h - 1, h, h));
			return out;
		}
		const int     days = a_range == Range::kWeek ? 7 : 30;
		const int64_t day = FloorDiv(now, 24);
		for (int k = days - 1; k >= 0; --k) {
			const int64_t d = day - k, h0 = d * 24 + kOpenHour, h1 = k == 0 ? now : d * 24 + kCloseHour;
			if (h1 < h0) continue;
			out.push_back(candle(PrevClose(h0), h0, h1));
		}
		return out;
	}

	std::vector<double> DemoMarket::Spark(int a_company, int a_count) const
	{
		std::vector<double> out(std::size_t(std::max(0, a_count)));
		int64_t             h = TradingHour(m_time);
		for (int i = a_count - 1; i >= 0; --i) {
			out[std::size_t(i)] = PriceAt(a_company, h);
			h = PrevTradingHour(h);
		}
		return out;
	}

	TradeResult DemoMarket::Trade(int a_company, int a_qty)
	{
		TradeResult r;
		if (a_company < 0 || a_company >= int(m_companies.size()) || a_qty == 0) {
			r.code = TradeResult::kBadQty;
			return r;
		}
		if (!IsOpen()) {
			r.code = TradeResult::kClosed;
			return r;
		}
		const double p = QuoteOf(a_company).price;
		const double value = p * double(std::abs(a_qty));
		r.fee = Fee(value);
		if (a_qty > 0) {
			r.total = value + r.fee;
			if (r.total > m_cash + 1e-6) {
				r.code = TradeResult::kNoMoney;
				return r;
			}
			m_cash -= r.total;
			auto& h = m_holdings[a_company];
			h.cost = (h.cost * double(h.qty) + value) / double(h.qty + a_qty);
			h.qty += a_qty;
		} else {
			auto it = m_holdings.find(a_company);
			if (it == m_holdings.end() || it->second.qty < -a_qty) {
				r.code = TradeResult::kNoShares;
				return r;
			}
			r.total = value - r.fee;
			m_cash += r.total;
			it->second.qty += a_qty;
			if (it->second.qty == 0) m_holdings.erase(it);
		}
		return r;
	}

	std::vector<std::pair<int, double>> DemoMarket::Movers(int a_count) const
	{
		std::vector<std::pair<int, double>> all;
		for (int i = 0; i < int(m_companies.size()); ++i) all.emplace_back(i, QuoteOf(i).ChangePct());
		std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return std::fabs(a.second) > std::fabs(b.second); });
		if (int(all.size()) > a_count) all.resize(std::size_t(a_count));
		return all;
	}

	// "cash=50000.00;NOVA=40:1106.50;BLST=55:350.00"
	std::string DemoMarket::Save() const
	{
		std::ostringstream o;
		o.setf(std::ios::fixed);
		o.precision(2);
		o << "cash=" << m_cash;
		for (const auto& [c, h] : m_holdings) o << ";" << m_companies[std::size_t(c)].ticker << "=" << h.qty << ":" << h.cost;
		return o.str();
	}

	void DemoMarket::Load(const std::string& a_text)
	{
		Reset();
		for (const auto& part : Split(a_text, ';')) {
			const auto eq = part.find('=');
			if (eq == std::string::npos) continue;
			const auto key = part.substr(0, eq), val = part.substr(eq + 1);
			if (key == "cash") {
				m_cash = std::max(0.0, std::atof(val.c_str()));
				continue;
			}
			const int c = Find(key);
			const auto colon = val.find(':');
			if (c < 0 || colon == std::string::npos) continue;
			Holding h;
			h.qty = std::atoi(val.substr(0, colon).c_str());
			h.cost = std::atof(val.substr(colon + 1).c_str());
			if (h.qty > 0) m_holdings[c] = h;
		}
	}

	void DemoMarket::Reset()
	{
		m_cash = kStartCash;
		m_holdings.clear();
	}
}
