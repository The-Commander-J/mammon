// Drawing of the app's screens in the GalBank look: a green band with the wordmark and diagonal stripes, a cyan
// edge below it, tabs, then the board (list + detail), the portfolio or the options. Light ("Standard", like the
// kiosk) and dark ("Dark Mode", like the ATM signs). All sizes come from the 636 x 566 design, scaled to the canvas.

#include "core/app.h"
#include "core/brand.h"
#include "core/brand_logos.h"
#include "core/logo_data.h"
#include "core/util.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <optional>
#include <string_view>
#include <cmath>
#include <cstdio>

namespace Mammon
{
	struct Theme
	{
		bool dark = false;
		Rgb  bgTop, bgBottom, ink, dim, faint;
		Rgb  headA, headB, headInk, headDim;
		Rgb  cyan;
		Rgb  navBg, navInk, navOnBg, navOnInk, navLine;
		Rgb  panel, rowBg, rowEdge, selBg, selInk, selDim, selEdge, focus;
		Rgb  accent, accentDark, up, down, upSel, downSel;
		Rgb  btnBg, btnInk, btnLine, btnOnBg, btnOnInk;
		Rgb  signBg, signEdge, signInk, signTag;
		Rgb  line, shade;
		float shadeA = 0.65f, panelA = 1.0f, rowA = 1.0f;
	};

	namespace
	{
		const Theme& LightTheme()
		{
			static const Theme t = [] {
				Theme x;
				x.dark = false;
				// dimmed: the phone's screen glows, pure white was too bright in the game
				x.bgTop = Hex(0xCBD1CD), x.bgBottom = Hex(0xC4CBC7), x.ink = Hex(0x18211B), x.dim = Hex(0x56615A), x.faint = Hex(0x707A74);
				x.headA = Hex(0x0B8A2C), x.headB = Hex(0x16B544), x.headInk = Hex(0xFFFFFF), x.headDim = Hex(0xD9F7DF);
				x.cyan = Hex(0x3FD6E6);
				x.navBg = Hex(0xD9DEDB), x.navInk = Hex(0x4F5B55), x.navOnBg = Hex(0x0B8A2C), x.navOnInk = Hex(0xFFFFFF), x.navLine = Hex(0x0B8A2C);
				x.panel = Hex(0xDFE4E1), x.rowBg = Hex(0xDFE4E1), x.rowEdge = Hex(0xA9B2AD);
				x.selBg = Hex(0x0E6B27), x.selInk = Hex(0xFFFFFF), x.selDim = Hex(0xBFE8C8), x.selEdge = Hex(0x3FD6E6), x.focus = Hex(0x16B544);
				x.accent = Hex(0x16B544), x.accentDark = Hex(0x0B8A2C), x.up = Hex(0x118A35), x.down = Hex(0xC8321E);
				x.upSel = Hex(0x8FF0A8), x.downSel = Hex(0xFFAB98);
				x.btnBg = Hex(0xD3D9D5), x.btnInk = Hex(0x0E6B27), x.btnLine = Hex(0xA9B2AD), x.btnOnBg = Hex(0x16B544), x.btnOnInk = Hex(0xFFFFFF);
				x.signBg = Hex(0x2C5A22), x.signEdge = Hex(0x6FD07E), x.signInk = Hex(0xE9F5EA), x.signTag = Hex(0x163B10);
				x.line = Hex(0xA9B2AD), x.shade = Hex(0x0A2A12);
				x.shadeA = 0.66f;
				return x;
			}();
			return t;
		}

		const Theme& DarkTheme()
		{
			static const Theme t = [] {
				Theme x;
				x.dark = true;
				x.bgTop = Hex(0x14321A), x.bgBottom = Hex(0x0A160D), x.ink = Hex(0xE6F2E8), x.dim = Hex(0x86A08C), x.faint = Hex(0x5F7764);
				x.headA = Hex(0x0A5A20), x.headB = Hex(0x0F8A31), x.headInk = Hex(0xFFFFFF), x.headDim = Hex(0xC9F2D1);
				x.cyan = Hex(0x3FD6E6);
				x.navBg = Hex(0x0C1A10), x.navInk = Hex(0x86A08C), x.navOnBg = Hex(0x2C5A22), x.navOnInk = Hex(0xFFFFFF), x.navLine = Hex(0x24432A);
				x.panel = Hex(0xFFFFFF), x.rowBg = Hex(0xFFFFFF), x.rowEdge = Hex(0x24432A);
				x.panelA = 0.035f, x.rowA = 0.035f;
				x.selBg = Hex(0x2C5A22), x.selInk = Hex(0xFFFFFF), x.selDim = Hex(0xB2CDB8), x.selEdge = Hex(0x3FD6E6), x.focus = Hex(0x6FD07E);
				x.accent = Hex(0x16B544), x.accentDark = Hex(0x0F8A31), x.up = Hex(0x7CF097), x.down = Hex(0xFF8A70);
				x.upSel = Hex(0x8FF0A8), x.downSel = Hex(0xFFAB98);
				x.btnBg = Hex(0x0F1F13), x.btnInk = Hex(0xC7D6CA), x.btnLine = Hex(0x35583B), x.btnOnBg = Hex(0x16B544), x.btnOnInk = Hex(0xFFFFFF);
				x.signBg = Hex(0x2C5A22), x.signEdge = Hex(0x6FD07E), x.signInk = Hex(0xE6F2E8), x.signTag = Hex(0x163B10);
				x.line = Hex(0x24432A), x.shade = Hex(0x030A05);
				x.shadeA = 0.8f;
				return x;
			}();
			return t;
		}

		const std::vector<uint8_t>& LogoMask()
		{
			static const std::vector<uint8_t> mask = [] {
				std::vector<uint8_t> m;
				m.reserve(std::size_t(kLogoW) * std::size_t(kLogoH));
				for (std::size_t i = 0; i + 1 < sizeof(kLogoRuns); i += 2) m.insert(m.end(), kLogoRuns[i + 1], kLogoRuns[i]);
				m.resize(std::size_t(kLogoW) * std::size_t(kLogoH), 0);
				return m;
			}();
			return mask;
		}

		// the company's logo as an ink mask, or nullptr when there is none (see brand_logos.h)
		void Spinner(Canvas& c, float cx, float cy, float r, float dot, int64_t a_ms, Rgb col);

		struct BrandPic
		{
			const uint8_t* mask;
			int            w, h;
		};
		std::optional<BrandPic> BrandMask(const std::string& a_company, bool a_dark)
		{
			static std::map<std::pair<std::string, bool>, int> found;
			static std::vector<std::vector<uint8_t>>           masks(std::size(kBrandLogos));
			const std::string                                  name = BrandKey(a_company);
			auto                                               it = found.find({ name, a_dark });
			if (it == found.end()) {
				// the longest logo name the company name starts with; in the dark look a logo made for it wins
				int         best = -1, bestLook = -1;
				std::size_t bestLen = 0;
				for (std::size_t i = 0; i < std::size(kBrandLogos); ++i) {
					const auto& b = kBrandLogos[i];
					if (b.look == 2 && !a_dark) continue;
					const std::string k = BrandKey(b.name);
					if (k.empty() || !name.starts_with(k)) continue;
					if (k.size() > bestLen || (k.size() == bestLen && b.look > bestLook)) best = int(i), bestLen = k.size(), bestLook = b.look;
				}
				it = found.emplace(std::pair{ name, a_dark }, best).first;
			}
			if (it->second < 0) return std::nullopt;
			auto&       m = masks[std::size_t(it->second)];
			const auto& b = kBrandLogos[std::size_t(it->second)];
			if (m.empty()) {
				m.reserve(std::size_t(b.w) * std::size_t(b.h));
				for (std::size_t i = 0; i + 1 < b.size; i += 2) m.insert(m.end(), b.runs[i + 1], b.runs[i]);
				m.resize(std::size_t(b.w) * std::size_t(b.h), 0);
			}
			return BrandPic{ m.data(), b.w, b.h };
		}

		// a five-pointed star
		void Star(Canvas& c, float cx, float cy, float r, Rgb col)
		{
			float px[10], py[10];
			for (int i = 0; i < 10; ++i) {
				const float a = -1.5707963f + float(i) * 3.14159265f / 5.0f;
				const float rr = i % 2 == 0 ? r : r * 0.45f;
				px[i] = cx + std::cos(a) * rr, py[i] = cy + std::sin(a) * rr;
			}
			for (int i = 0; i < 10; ++i) c.FillTriangle(cx, cy, px[i], py[i], px[(i + 1) % 10], py[(i + 1) % 10], col);
		}

		void Triangle(Canvas& c, float cx, float cy, float s, bool up, Rgb col)
		{
			if (up) c.FillTriangle(cx - s, cy + s * 0.7f, cx + s, cy + s * 0.7f, cx, cy - s * 0.8f, col);
			else c.FillTriangle(cx - s, cy - s * 0.7f, cx + s, cy - s * 0.7f, cx, cy + s * 0.8f, col);
		}

		void Upper(std::string& s)
		{
			for (auto& ch : s)
				if (ch >= 'a' && ch <= 'z') ch = char(ch - 'a' + 'A');
		}

		// a polyline of prices into the box
		// a_slots: how many points the full width holds (0: as many as there are)
		std::vector<std::pair<float, float>> Points(const std::vector<double>& v, float x, float y, float w, float h, double lo, double hi, std::size_t a_slots = 0)
		{
			std::vector<std::pair<float, float>> pts;
			if (v.empty()) return pts;
			const double      span = hi - lo > 1e-9 ? hi - lo : 1.0;
			const std::size_t slots = std::max(a_slots, v.size());
			for (std::size_t i = 0; i < v.size(); ++i) {
				const float fx = slots > 1 ? x + w * float(i) / float(slots - 1) : x + w / 2;
				const float fy = y + h * float(1.0 - (v[i] - lo) / span);
				pts.emplace_back(fx, fy);
			}
			return pts;
		}

		void Polyline(Canvas& c, const std::vector<std::pair<float, float>>& pts, float wdt, Rgb col)
		{
			for (std::size_t i = 1; i < pts.size(); ++i) c.Line(pts[i - 1].first, pts[i - 1].second, pts[i].first, pts[i].second, wdt, col);
		}
	}

	namespace
	{
		// the height of the phone's status bar above the canvas (its screen is the canvas plus the bar)
		int StatusBarHeight(int a_h)
		{
			auto bar = [](int a_screenH) {
				const float H = float(a_screenH);
				return int(H * 0.018f) + int(std::max(14.0f, H * 0.04f) * 1.45f) + 1;
			};
			for (int sh = a_h; sh < a_h * 2 + 64; ++sh)
				if (sh - bar(sh) >= a_h) return sh - a_h;
			return 0;
		}

		// the phone's scan lines (StarPhone Pro Max FillBackground, as Squad Link and Mission Board): every fourth
		// screen row, counted on the screen, so shifted by the status bar above the canvas. They run over the whole
		// picture, panels included, so they meet the phone's own lines. Light rows on the dark theme, dark rows on the
		// light one (light rows would vanish there).
		void Scanlines(Canvas& c, const Theme& t)
		{
			const int top = StatusBarHeight(c.H());
			const Rgb col = t.dark ? t.ink : Hex(0x000000);
			const float a = t.dark ? 0.025f : 0.035f;
			for (int y = 0; y < c.H(); ++y)
				if ((y + top) % 4 == 0) c.Fill(0, y, c.W(), 1, col, a);
		}
	}

	struct App::Layout
	{
		int   W = 0, H = 0;
		float k = 1.0f;
		bool  wide = true;
		int   pad = 24;
		int   headH = 0, trimH = 0, navY = 0, navH = 0, contentY = 0, contentBottom = 0;
		int   tickerY = 0, tickerH = 0, promptTop = 0, promptH = 0;
		int   S(float v) const { return int(std::lround(v * k)); }
		float F(float v) const { return v * k; }
	};

	Image App::Render()
	{
		int W = 636, H = 566;
		m_host.CanvasSize(W, H);
		W = std::max(16, W), H = std::max(16, H);
		const Theme& t = m_settings.dark ? DarkTheme() : LightTheme();

		Layout g;
		g.W = W, g.H = H;
		g.wide = Wide();
		g.k = std::max(0.3f, std::min(float(W) / 636.0f, float(H) / 566.0f));
		if (!g.wide) g.k = std::max(0.3f, float(W) / 636.0f * 1.25f);
		g.pad = g.S(24);
		g.headH = g.S(64);
		g.trimH = std::max(2, g.S(3));
		g.navY = g.headH + g.trimH;
		g.navH = g.S(30);
		g.contentY = g.navY + g.navH + g.S(10);
		// the phone's key help: 8 % of its screen high, 1.5 % above the bottom (as in StarPhone Pro Max)
		const float full = float(H) / 0.9235f;
		g.promptH = int(full * 0.08f);
		g.promptTop = H - g.promptH - int(full * 0.015f);
		g.tickerH = g.S(22);
		g.tickerY = g.promptTop - g.tickerH - g.S(8);
		const bool tickerOn = m_tab != kTabOptions && (m_settings.ticker || (!m_toast.empty() && m_host.NowMs() < m_toastUntil));
		g.contentBottom = (tickerOn ? g.tickerY : g.promptTop) - g.S(8);

		Canvas c(W, H);
		c.VGradient(0, 0, W, H, t.bgTop, t.bgBottom);
		DrawHeader(c, t, g);
		DrawTabs(c, t, g);

		const int cx = g.pad, cw = W - 2 * g.pad, cy = g.contentY, ch = g.contentBottom - g.contentY;
		if (m_tab == kTabOptions) {
			DrawOptions(c, t, g, cx, cy, cw, ch);
		} else if (Loading()) {
			DrawLoading(c, t, g, cx, cy, cw, ch);
		} else if (m_market->Companies().empty()) {
			// a market in another mod that does not answer
			c.Fill(cx, cy, cw, ch, t.panel, t.panelA);
			c.Fill(cx, cy, cw, std::max(2, g.S(4)), Hex(0xC9472F));
			DrawEmpty(c, t, g, cx, cy + g.S(8), cw, Tr(L(), S::kOfflineText));
		} else if (m_dealsOpen) {
			DrawDeals(c, t, g, cx, cy, cw, ch);
		} else if (m_pos) {
			DrawPosition(c, t, g, cx, cy, cw, ch);
		} else if (m_tab == kTabDepot && g.wide && !m_detail) {
			DrawDepot(c, t, g, cx, cy, cw, ch);
		} else if (m_detail && !g.wide) {
			DrawDetail(c, t, g, cx, cy, cw, ch);
		} else if (g.wide) {
			const int gap = g.S(12);
			const int lw = int(float(cw - gap) * 0.455f);
			DrawList(c, t, g, cx, cy, lw, ch);
			DrawDetail(c, t, g, cx + lw + gap, cy, cw - lw - gap, ch);
		} else if (m_tab == kTabDepot) {
			DrawDepot(c, t, g, cx, cy, cw, ch);
		} else {
			DrawList(c, t, g, cx, cy, cw, ch);
		}
		if (tickerOn) DrawTicker(c, t, g);
		DrawPrompts(c, t, g);
		if (m_order.open) DrawOrder(c, t, g);
		if (m_receipt.open) DrawReceipt(c, t, g);
		Scanlines(c, t);
		return c.Take();
	}

	void App::DrawHeader(Canvas& c, const Theme& t, const Layout& g)
	{
		const Lang l = L();
		c.HGradient(0, 0, g.W, g.headH, t.headA, t.headB);
		// diagonal stripes at the right, like the kiosk's roof
		const float sw = g.F(18), step = g.F(64);
		for (float x = float(g.W) - g.F(230); x < float(g.W) + g.F(60); x += step)
			c.FillQuad(x + g.F(28), 0, x + g.F(28) + sw, 0, x + sw - g.F(10), float(g.headH), x - g.F(10), float(g.headH), Hex(0xFFFFFF), 0.13f);
		c.Fill(0, g.headH, g.W, g.trimH, t.cyan);
		c.Fill(0, g.headH + g.trimH, g.W, std::max(1, g.S(2)), t.cyan, 0.25f);

		// the wordmark
		const int lh = g.S(26), lw = int(float(lh) * float(kLogoW) / float(kLogoH));
		c.Mask(LogoMask().data(), kLogoW, kLogoH, g.pad, g.S(11), lw, lh, t.headInk);
		c.Spaced(g.pad, g.S(43), Tr(l, S::kBrokerage), g.F(9), g.F(3), t.headDim);

		// the status pill and the cash
		const bool open = m_market->IsOpen();
		const auto  state = m_market->State();
		std::string status = std::string(open ? Tr(l, S::kOpen) : Tr(l, S::kClosed)) + " \xC2\xB7 " + Clock(m_market->HourOfDay(), m_market->MinuteOfHour()) + " UT";
		if (state == MarketState::kConnecting) status = Tr(l, S::kConnecting);
		else if (state == MarketState::kOffline) status = Tr(l, S::kOffline);
		status = std::string(m_market->Demo() ? Tr(l, S::kDemo) : m_market->Tag()) + " \xC2\xB7 " + status;
		const float fs = g.F(9), gap = g.F(1.5f);
		const int   tw = c.SpacedWidth(status, fs, gap);
		const int   ph = g.S(17), pw = tw + g.S(26), px = g.W - g.pad - pw, py = g.S(8);
		c.Fill(px, py, pw, ph, Hex(0x0A2E12));
		c.Frame(px, py, pw, ph, 1, Hex(0x8BE39C));
		c.FillCircle(px + g.S(9), py + ph / 2, g.F(3.5f), open ? Hex(0x8FF0A8) : Hex(0xF3C63E));
		c.Spaced(px + g.S(17), py + (ph - int(fs * 1.2f)) / 2 + 1, status, fs, gap, Hex(0xE9F5EA));
		c.TextRight(g.W - g.pad, g.S(31), state == MarketState::kReady ? Credits(l, m_market->Cash()) : std::string("\xE2\x80\x94 Cr"), g.F(19), t.headInk);
	}

	void App::DrawTabs(Canvas& c, const Theme& t, const Layout& g)
	{
		const Lang l = L();
		c.Fill(0, g.navY, g.W, g.navH, t.navBg, t.dark ? 0.6f : 1.0f);
		c.Fill(0, g.navY + g.navH - std::max(1, g.S(2)), g.W, std::max(1, g.S(2)), t.navLine);

		std::vector<std::string> names;
		for (int i = 0; i < kTabCount; ++i) {
			std::string n = i == kTabDepot ? Tr(l, S::kTabDepot)
			              : i == kTabWatch ? Tr(l, S::kTabWatch)
			              : i == kTabAll   ? Tr(l, S::kTabAll)
			              : i == kTabOptions ? Tr(l, S::kTabOptions)
			                                 : SectorName(l, i - kTabFirstSector, m_market->SectorScheme());
			Upper(n);
			names.push_back(n);
		}
		const float fs = g.F(11), sp = g.F(1.5f);
		const int   padX = g.S(12);
		std::vector<int> widths;
		for (const auto& n : names) widths.push_back(c.SpacedWidth(n, fs, sp) + 2 * padX);
		// a window of tabs around the selected one that fits; arrows show there is more
		const int avail = g.W - 2 * g.pad - g.S(36);
		int       first = m_tab, last = m_tab, used = widths[std::size_t(m_tab)];
		while (true) {
			bool grew = false;
			if (first > 0 && used + widths[std::size_t(first - 1)] <= avail) {
				used += widths[std::size_t(--first)];
				grew = true;
			}
			if (last + 1 < kTabCount && used + widths[std::size_t(last + 1)] <= avail) {
				used += widths[std::size_t(++last)];
				grew = true;
			}
			if (!grew) break;
		}
		int x = g.pad;
		const int ty = g.navY + (g.navH - int(fs * 1.2f)) / 2;
		if (first > 0) c.Text(x, ty - g.S(2), "\xE2\x80\xB9", g.F(15), t.navInk);
		x += g.S(14);
		for (int i = first; i <= last; ++i) {
			const int w = widths[std::size_t(i)];
			if (i == m_tab) {
				const float sl = t.dark ? 0.0f : g.F(8);
				c.FillQuad(float(x) + sl, float(g.navY + g.S(2)), float(x + w) + sl, float(g.navY + g.S(2)), float(x + w) - sl, float(g.navY + g.navH),
					float(x) - sl, float(g.navY + g.navH), t.navOnBg);
				if (t.dark) c.Frame(x, g.navY + g.S(2), w, g.navH - g.S(2), std::max(1, g.S(2)), t.focus);
			}
			c.Spaced(x + padX, ty, names[std::size_t(i)], fs, sp, i == m_tab ? t.navOnInk : t.navInk);
			x += w;
		}
		if (last + 1 < kTabCount) c.Text(x + g.S(4), ty - g.S(2), "\xE2\x80\xBA", g.F(15), t.navInk);
	}

	void App::DrawEmpty(Canvas& c, const Theme& t, const Layout& g, int x, int y, int w, const std::string& a_text)
	{
		const auto lines = c.Wrap(a_text, g.F(13), w - g.S(24), 4);
		int        yy = y + g.S(20);
		for (const auto& ln : lines) {
			c.Text(x + g.S(12), yy, ln, g.F(13), t.dim);
			yy += g.S(19);
		}
	}

	void App::DrawList(Canvas& c, const Theme& t, const Layout& g, int x, int y, int w, int h)
	{
		const Lang l = L();
		const auto rows = Rows();
		const bool open = m_market->IsOpen();
		c.Spaced(x + g.S(8), y, Tr(l, S::kSecurity), g.F(9), g.F(1.5f), t.dim);
		const std::string right = Tr(l, open ? S::kPriceDay : S::kCloseDay);
		const float       fs = g.F(9), sp = g.F(1.5f);
		c.Spaced(x + w - g.S(8) - c.SpacedWidth(right, fs, sp), y, right, fs, sp, t.dim);
		const int top = y + g.S(16), rowH = g.S(40), gap = g.S(2);
		m_rowsVisible = std::max(1, (y + h - top + gap) / (rowH + gap));
		if (rows.empty()) {
			DrawEmpty(c, t, g, x, top, w, Tr(l, m_tab == kTabWatch ? S::kEmptyWatch : S::kEmptyDepot));
			return;
		}
		auto& sel = m_sel[std::size_t(m_tab)];
		auto& first = m_top[std::size_t(m_tab)];
		sel = std::clamp(sel, 0, int(rows.size()) - 1);
		if (sel < first) first = sel;
		if (sel >= first + m_rowsVisible) first = sel - m_rowsVisible + 1;
		first = std::clamp(first, 0, std::max(0, int(rows.size()) - m_rowsVisible));

		for (int r = 0; r < m_rowsVisible && first + r < int(rows.size()); ++r) {
			const int   ci = rows[std::size_t(first + r)];
			const auto& co = m_market->Companies()[std::size_t(ci)];
			const auto  q = m_market->QuoteOf(ci);
			const bool  isSel = first + r == sel;
			const int   ry = top + r * (rowH + gap);
			const int   edge = isSel ? g.S(4) : (t.dark ? std::max(1, g.S(2)) : g.S(4));
			if (isSel) {
				c.Fill(x, ry, w, rowH, t.selBg);
				if (t.dark) c.Frame(x, ry, w, rowH, std::max(1, g.S(2)), t.focus);
			} else {
				c.Fill(x, ry, w, rowH, t.rowBg, t.rowA);
			}
			c.Fill(x, ry, edge, rowH, isSel ? t.selEdge : t.rowEdge);
			const Rgb ink = isSel ? t.selInk : t.ink, dim = isSel ? t.selDim : t.dim;
			const Rgb up = isSel ? t.upSel : t.up, dn = isSel ? t.downSel : t.down;
			const bool rising = q.ChangePct() >= 0;
			int tx = x + g.S(12);
			c.Text(tx, ry + g.S(5), co.ticker, g.F(14), ink, 1.0f, true);
			if (m_watch.count(co.key)) Star(c, float(tx + c.TextWidth(co.ticker, g.F(14)) + g.S(9)), float(ry + g.S(12)), g.F(5), t.dark || isSel ? Hex(0xF3C63E) : Hex(0xC99A1E));
			const int nameW = std::max(g.S(40), w * 36 / 100);
			c.Text(tx, ry + g.S(23), c.Fit(co.name, g.F(10), nameW), g.F(10), dim);
			// the small curve
			const int  spW = g.S(40), spH = g.S(18), spX = x + w * 50 / 100, spY = ry + (rowH - spH) / 2;
			const auto sp = m_market->Spark(ci, 18);
			if (w > g.S(200)) {
				const auto [lo, hi] = std::minmax_element(sp.begin(), sp.end());
				Polyline(c, Points(sp, float(spX), float(spY), float(spW), float(spH), *lo, *hi), g.F(1.5f), rising ? up : dn);
			}
			c.TextRight(x + w - g.S(8), ry + g.S(5), Num(l, q.price), g.F(13), ink);
			c.TextRight(x + w - g.S(8), ry + g.S(23), Pct(l, q.ChangePct()), g.F(10), rising ? up : dn);
		}
		// more rows below / above
		if (first + m_rowsVisible < int(rows.size())) Triangle(c, float(x + w / 2), float(y + h - g.S(3)), g.F(4), false, t.dim);
	}

	void App::DrawDetail(Canvas& c, const Theme& t, const Layout& g, int x, int y, int w, int h)
	{
		const Lang l = L();
		const int  ci = Selected();
		c.Fill(x, y, w, h, t.panel, t.panelA);
		if (t.dark) c.Frame(x, y, w, h, 1, t.line);
		c.Fill(x, y, w, std::max(2, g.S(t.dark ? 3 : 4)), t.accent);
		// the kiosk's diagonal bands, faint, in the corner
		c.FillQuad(float(x + w) - g.F(78), float(y + h), float(x + w) - g.F(56), float(y + h), float(x + w), float(y + h) - g.F(120), float(x + w),
			float(y + h) - g.F(73), t.accent, 0.10f);
		c.FillQuad(float(x + w) - g.F(40), float(y + h), float(x + w) - g.F(24), float(y + h), float(x + w), float(y + h) - g.F(50), float(x + w),
			float(y + h) - g.F(16), t.accent, 0.10f);
		if (ci < 0) return;
		const auto& co = m_market->Companies()[std::size_t(ci)];
		const auto  q = m_market->QuoteOf(ci);
		const bool  open = m_market->IsOpen();
		const int   ix = x + g.S(14), iw = w - g.S(28);
		int         yy = y + g.S(12);

		std::string lbl = std::string(SectorName(l, co.sector, m_market->SectorScheme())) + " \xC2\xB7 " + co.ticker;
		Upper(lbl);

		// the company's logo, right of the name, at most half the panel wide; when the name leaves too little room
		// it goes one row down, beside the price. The label row above (sector and ticker) stays whole.
		// Colour logos are multiplied onto the panel in the standard look (white vanishes) and screened in the dark
		// look (black vanishes); mono logos are drawn in the text colour. The name is never cut for it.
		const Image* color = m_settings.colorLogos ? BrandColor(co.name, t.dark) : nullptr;
		auto         pic = BrandMask(co.name, t.dark);
		if (color) pic = BrandPic{ nullptr, color->w, color->h };
		if (pic) {
			const int priceW = c.TextWidth(Credits(l, q.price), g.F(26)) + g.S(20) +
			                   c.TextWidth(Signed(l, q.Change()) + " (" + Pct(l, q.ChangePct()) + ")", g.F(12));
			const int nameW = c.TextWidth(co.name, g.F(18));
			const int gap = g.S(12), half = iw / 2;
			const int nameTop = yy + g.S(13), nameH = g.S(25), priceH = g.S(38);
			const auto fit = [&](int a_w, int a_h) {
				return a_w <= 0 || a_h <= 0 ? 0.0f : std::min({ float(a_w) / float(pic->w), float(a_h) / float(pic->h), g.F(2.0f) });
			};
			// beside the name: within the name row, or reaching down beside the price where that leaves room
			// (the price's digits start a little below the top of their row: a flat logo may hang a few pixels into it)
			const float kName = std::max(fit(std::min(half, iw - nameW - gap), nameH + g.S(10)),
				fit(std::min(half, iw - std::max(nameW, priceW) - gap), nameH + priceH));
			// one row down, beside the price
			const float kPrice = fit(std::min(half, iw - priceW - gap), priceH);
			const bool  down = kName * float(pic->h) < float(g.S(18)) && kPrice > kName;
			const float k = down ? kPrice : kName;
			const int   lw = int(float(pic->w) * k), lh = int(float(pic->h) * k);
			const int   ly = down ? nameTop + nameH + (priceH - lh) / 2 : nameTop + (lh <= nameH ? (nameH - lh) / 2 : 0);
			if (lw >= g.S(24) || lh >= g.S(14)) {
				const int lx = ix + iw - lw;
				if (color) c.Picture(*color, lx, ly, lw, lh, t.dark ? Canvas::kScreen : Canvas::kMultiply);
				else c.Mask(pic->mask, pic->w, pic->h, lx, ly, lw, lh, t.ink, t.dark ? 0.85f : 1.0f);
			}
		}
		c.Spaced(ix, yy, lbl, g.F(9), g.F(2), t.dark ? Hex(0x6FD07E) : t.accentDark);
		yy += g.S(13);
		c.Text(ix, yy, c.Fit(co.name, g.F(18), iw), g.F(18), t.ink);
		yy += g.S(25);
		const bool  rising = q.Change() >= 0;
		const int   pw = c.Text(ix, yy, Credits(l, q.price), g.F(26), t.ink);
		const Rgb   chg = rising ? t.up : t.down;
		Triangle(c, float(ix + pw + g.S(12)), float(yy + g.S(19)), g.F(5), rising, chg);
		c.Text(ix + pw + g.S(20), yy + g.S(12), Signed(l, q.Change()) + " (" + Pct(l, q.ChangePct()) + ")", g.F(12), chg);
		yy += g.S(38);

		// range chips
		const int range = m_detail ? m_detailRange : m_settings.range;
		const S   names[3] = { S::kRangeDay, S::kRangeWeek, S::kRangeMonth };
		int       rx = ix;
		for (int i = 0; i < 3; ++i) {
			const std::string n = Tr(l, names[i]);
			const int         cw = c.SpacedWidth(n, g.F(9), g.F(1)) + g.S(16), chH = g.S(17);
			if (t.dark) {
				if (i == range) c.Fill(rx, yy + chH - std::max(1, g.S(2)), cw, std::max(1, g.S(2)), t.cyan);
			} else {
				if (i == range) c.Fill(rx, yy, cw, chH, t.accentDark);
				else c.Frame(rx, yy, cw, chH, 1, t.line);
			}
			c.Spaced(rx + g.S(8), yy + g.S(4), n, g.F(9), g.F(1), i == range ? (t.dark ? t.ink : Hex(0xFFFFFF)) : t.dim);
			if (m_detail && m_detailRow == 0 && i == range) c.Frame(rx - g.S(3), yy - g.S(3), cw + g.S(6), chH + g.S(6), std::max(1, g.S(2)), t.cyan);
			rx += cw - 1;
		}
		yy += g.S(24);

		// the chart
		const int  bottomBlock = g.S(open ? 108 : 150);
		const int  chartH = std::max(g.S(40), y + h - yy - bottomBlock);
		const auto hist = m_settings.candles ? std::vector<double>{} : m_market->History(ci, Range(range));
		if (!m_market->HistoryReady(ci, Range(range))) {
			// still on its way from the exchange: a faint line drawing itself and a turning sign
			(void)m_market->Candles(ci, Range(range));  // asks for the candles too
			const int64_t now = m_host.NowMs();
			const int     top = yy + g.S(4), ch = chartH - g.S(14);
			for (int i = 0; i < 3; ++i) c.Fill(ix, top + i * ch / 2, iw, 1, t.ink, 0.08f);
			const float cycle = float(now % 2600) / 2600.0f;
			std::vector<std::pair<float, float>> pts;
			for (int i = 0; i <= 40; ++i) {
				const float u = float(i) / 40.0f;
				if (u > cycle * 1.1f) break;
				const float vv = 0.5f + 0.2f * std::sin(u * 6.1f + 0.7f) + 0.1f * std::sin(u * 15.0f);
				pts.emplace_back(float(ix) + u * float(iw), float(top) + (1.0f - vv) * float(ch));
			}
			for (std::size_t i = 1; i < pts.size(); ++i) c.Line(pts[i - 1].first, pts[i - 1].second, pts[i].first, pts[i].second, g.F(1.6f), t.dim, 0.35f);
			const std::string msg = Tr(l, S::kChartLoading);
			const float       fs = g.F(10), sp = g.F(2);
			const int         mw = c.SpacedWidth(msg, fs, sp) + g.S(34), mh = g.S(26);
			const int         mx = ix + (iw - mw) / 2, my = top + (ch - mh) / 2;
			c.Fill(mx, my, mw, mh, t.panel, 0.92f);
			c.Frame(mx, my, mw, mh, 1, t.dark ? t.btnLine : t.line);
			Spinner(c, float(mx) + g.F(14), float(my + mh / 2), g.F(6), g.F(1.4f), now, t.dark ? t.cyan : t.accentDark);
			c.Spaced(mx + g.S(26), my + (mh - int(fs * 1.2f)) / 2, msg, fs, sp, t.dim);
		} else if (m_settings.candles) {
			// candles: a wick from low to high, a body from open to close; green when it closed higher
			const auto cs = m_market->Candles(ci, Range(range));
			if (!cs.empty()) {
				double loV = cs.front().low, hiV = cs.front().high;
				for (const auto& k : cs) loV = std::min(loV, k.low), hiV = std::max(hiV, k.high);
				const double padV = std::max(1.0, (hiV - loV) * 0.12);
				loV -= padV, hiV += padV;
				const int   top = yy + g.S(4), ch = chartH - g.S(14);
				const auto  Y = [&](double v) { return float(top) + float((hiV - v) / (hiV - loV)) * float(ch); };
				for (int i = 0; i < 3; ++i) c.Fill(ix, top + i * ch / 2, iw, 1, t.ink, 0.08f);
				const std::size_t slots = range == 0 ? std::max(cs.size(), std::size_t(std::max(1, m_market->DaySlots() - 1))) : cs.size();
				const float       sw = float(iw) / float(slots), bw = std::max(2.0f, sw * 0.62f);
				if (range == 0) {
					for (const auto& [slot, hh] : m_market->DayMarks()) {
						const float fx = float(ix) + sw * float(slot);
						c.Fill(int(fx), top, 1, ch, t.ink, 0.05f);
						c.Text(int(fx) - g.S(10), yy + chartH - g.S(10), Clock(hh, 0), g.F(8), t.faint);
					}
				}
				for (std::size_t i = 0; i < cs.size(); ++i) {
					const auto& k = cs[i];
					const float cxk = float(ix) + sw * (float(i) + 0.5f);
					const Rgb   col = k.close >= k.open ? t.up : t.down;
					c.Line(cxk, Y(k.high), cxk, Y(k.low), std::max(1.0f, g.F(1.2f)), col);
					const float y0 = Y(std::max(k.open, k.close)), y1 = Y(std::min(k.open, k.close));
					c.Fill(int(cxk - bw / 2), int(y0), std::max(1, int(bw)), std::max(1, int(y1 - y0)), col);
				}
			} else {
				// the exchange answered, but has no sessions for it yet
				const std::string msg = Tr(l, S::kNoChart);
				c.Spaced(ix + (iw - c.SpacedWidth(msg, g.F(10), g.F(2))) / 2, yy + chartH / 2 - g.S(8), msg, g.F(10), g.F(2), t.dim);
			}
		} else if (!hist.empty()) {
			auto [lo, hi] = std::minmax_element(hist.begin(), hist.end());
			double loV = *lo, hiV = *hi;
			const double padV = std::max(1.0, (hiV - loV) * 0.12);
			loV -= padV, hiV += padV;
			for (int i = 0; i < 3; ++i) c.Fill(ix, yy + g.S(4) + i * (chartH - g.S(14)) / 2, iw, 1, t.ink, 0.08f);
			// the day fills up from the opening to the close (the first point is yesterday's close)
			const std::size_t slots = range == 0 ? std::size_t(std::max(2, m_market->DaySlots())) : 0;
			const auto pts = Points(hist, float(ix), float(yy + g.S(4)), float(iw), float(chartH - g.S(14)), loV, hiV, slots);
			const Rgb  col = hist.back() >= hist.front() ? t.up : t.down;
			c.AreaUnder(pts, yy + chartH, col, 0.14f);
			Polyline(c, pts, g.F(2), col);
			if (range == 0) {
				for (const auto& [slot, hh] : m_market->DayMarks()) {
					const float fx = float(ix) + float(iw) * float(slot) / float(slots - 1);
					c.Fill(int(fx), yy + g.S(4), 1, chartH - g.S(14), t.ink, 0.05f);
					c.Text(int(fx) - g.S(10), yy + chartH - g.S(10), Clock(hh, 0), g.F(8), t.faint);
				}
			}
		}
		yy += chartH + g.S(6);

		// key values
		const auto owned = m_market->Owned(ci);
		const auto hit = m_market->Holdings().find(ci);
		auto kv = [&](int col, int row, S label, const std::string& value, Rgb vc) {
			const int kx = ix + col * (iw / 2), ky = yy + row * g.S(26);
			c.Spaced(kx, ky, Tr(l, label), g.F(9), g.F(1), t.dim);
			c.Text(kx, ky + g.S(11), value, g.F(12), vc);
		};
		if (owned > 0 && hit != m_market->Holdings().end()) {
			const double profit = (q.price - hit->second.cost) * double(owned);
			kv(0, 0, S::kInDepot, std::to_string(owned) + " " + Tr(l, S::kShares), t.ink);
			kv(1, 0, S::kAvgCost, Credits(l, hit->second.cost), t.ink);
			kv(0, 1, S::kProfit, Signed(l, profit) + " Cr", profit >= 0 ? t.up : t.down);
		} else {
			kv(0, 0, S::kInDepot, "\xE2\x80\x94", t.ink);
			kv(1, 0, S::kAvgCost, "\xE2\x80\x94", t.ink);
			kv(0, 1, S::kProfit, "\xE2\x80\x94", t.ink);
		}
		kv(1, 1, S::kHighLow, Num(l, q.high) + " / " + Num(l, q.low), t.ink);

		// the buttons (what Enter does)
		const int by = y + h - g.S(44), bh = g.S(32);
		auto button = [&](int bx, int bw, const std::string& text, bool on, bool off) {
			if (on) {
				c.Fill(bx, by, bw, bh, t.btnOnBg);
				if (!t.dark) c.Frame(bx - g.S(2), by - g.S(2), bw + g.S(4), bh + g.S(4), std::max(1, g.S(2)), t.cyan);
			} else {
				if (!t.dark) c.Fill(bx, by, bw, bh, t.btnBg);
				c.Frame(bx, by, bw, bh, 1, t.btnLine);
			}
			const float fs = g.F(11), sp = g.F(open ? 2 : 1);
			const int   tw = c.SpacedWidth(text, fs, sp);
			c.Spaced(bx + (bw - tw) / 2, by + (bh - int(fs * 1.2f)) / 2, text, fs, sp, on ? t.btnOnInk : t.btnInk, off ? 0.4f : 1.0f);
		};
		// buy, sell, watch: chosen with Left / Right once Enter brought the focus here
		const bool watched = m_watch.count(co.key) > 0;
		{
			const int  bw = (iw - g.S(12)) / 3;
			const bool focus = m_detail && m_detailRow == 1;
			button(ix, bw, Tr(l, S::kBuy), focus && m_detailBtn == 0, !open);
			button(ix + bw + g.S(6), bw, Tr(l, S::kSell), focus && m_detailBtn == 1, !open || owned == 0);
			button(ix + 2 * (bw + g.S(6)), bw, Tr(l, watched ? S::kUnwatch : S::kWatch), focus && m_detailBtn == 2, false);
		}
		if (!open) {
			// when it opens again
			const double until = m_market->UntilOpen();
			char         buf[64];
			std::snprintf(buf, sizeof(buf), Tr(l, S::kOpensIn), int(until), int((until - std::floor(until)) * 60.0));
			std::string hint = Tr(l, S::kClosedHint);
			const auto  at = hint.find("%s");
			if (at != std::string::npos) hint.replace(at, 2, buf);
			int hy = by - g.S(36);
			for (const auto& ln : c.Wrap(hint, g.F(10), iw, 2)) {
				c.Text(ix, hy, ln, g.F(10), t.dim);
				hy += g.S(14);
			}
		}
	}

	void App::DrawDepot(Canvas& c, const Theme& t, const Layout& g, int x, int y, int w, int h)
	{
		const Lang   l = L();
		const double value = m_market->PortfolioValue(), cost = m_market->PortfolioCost(), day = m_market->PortfolioDayChange();
		const double before = value - day;
		// three tiles
		const int tileH = g.S(46), tg = g.S(8), tw = (w - 2 * tg) / 3;
		auto tile = [&](int i, S label, const std::string& big, const std::string& small, Rgb col) {
			const int tx = x + i * (tw + tg);
			c.Fill(tx, y, tw, tileH, t.panel, t.panelA);
			if (t.dark) c.Frame(tx, y, tw, tileH, 1, t.line);
			c.Fill(tx, y, tw, std::max(2, g.S(3)), t.accent);
			c.Spaced(tx + g.S(10), y + g.S(9), Tr(l, label), g.F(9), g.F(1.5f), t.dim);
			const int bw = c.Text(tx + g.S(10), y + g.S(21), big, g.F(18), col);
			if (!small.empty()) c.Text(tx + g.S(10) + bw + g.S(5), y + g.S(28), small, g.F(11), col);
		};
		tile(0, S::kDepotValue, Credits(l, value), "", t.ink);
		tile(1, S::kToday, Signed(l, day), before > 0 ? Pct(l, (value / before - 1.0) * 100.0) : "", day >= 0 ? t.up : t.down);
		tile(2, S::kOverall, Signed(l, value - cost), cost > 0 ? Pct(l, (value / cost - 1.0) * 100.0) : "", value - cost >= 0 ? t.up : t.down);
		int yy = y + tileH + g.S(10);

		const auto& hold = m_market->Holdings();
		const bool  pending = m_receipt.state == 0;
		// the trades button, right above the table (Up from the first row)
		const bool        dealsBtn = !hold.empty() || !m_ledger.deals.empty();
		const std::string btnText = std::string(Tr(l, S::kDeals)) + "  \xE2\x80\xBA";
		const float       bfs = g.F(9), bsp = g.F(1.5f);
		const int         btnW = c.SpacedWidth(btnText, bfs, bsp) + g.S(20), btnH = g.S(20);
		auto drawBtn = [&](int bx, int by) {
			const bool on = m_depotBtn || hold.empty();
			if (on) {
				c.Fill(bx, by, btnW, btnH, t.btnOnBg);
				if (!t.dark) c.Frame(bx - g.S(2), by - g.S(2), btnW + g.S(4), btnH + g.S(4), std::max(1, g.S(2)), t.cyan);
			} else {
				if (!t.dark) c.Fill(bx, by, btnW, btnH, t.btnBg);
				c.Frame(bx, by, btnW, btnH, 1, t.btnLine);
			}
			c.Spaced(bx + g.S(10), by + (btnH - int(bfs * 1.2f)) / 2, btnText, bfs, bsp, on ? t.btnOnInk : t.btnInk);
		};
		if (hold.empty()) {
			if (pending) DrawPendingRow(c, t, g, x, yy + g.S(10), w, g.S(34));
			else DrawEmpty(c, t, g, x, yy, w, Tr(l, S::kEmptyDepot));
			if (dealsBtn) drawBtn(x + w - btnW, y + h - btnH - g.S(4));
			return;
		}
		// the sectors as one bar
		static const Rgb kSectorCol[kSectors] = { Hex(0x16B544), Hex(0x3FD6E6), Hex(0xF3C63E), Hex(0x8A7CF0), Hex(0xE8873A), Hex(0x9BC53D), Hex(0xE0607E), Hex(0x8A948E) };
		double bySector[kSectors] = {};
		for (const auto& [ci, hd] : hold) bySector[m_market->Companies()[std::size_t(ci)].sector] += double(hd.qty) * m_market->QuoteOf(ci).price;
		int bx = x;
		const int barH = g.S(8);
		std::string legend;
		int lx = x;
		for (int s = 0; s < kSectors; ++s) {
			if (bySector[s] <= 0) continue;
			const int bw = value > 0 ? int(std::lround(double(w) * bySector[s] / value)) : 0;
			c.Fill(bx, yy, std::min(bw, x + w - bx), barH, kSectorCol[s]);
			bx += bw;
			const std::string txt = std::string(SectorName(l, s, m_market->SectorScheme())) + " " + Num(l, bySector[s] / value * 100.0) + (l.en ? "%" : " %");
			const int         need = g.S(12) + c.TextWidth(txt, g.F(10)) + g.S(12);
			if (lx + need <= x + w - btnW - g.S(8)) {
				c.Fill(lx, yy + barH + g.S(6), g.S(8), g.S(8), kSectorCol[s]);
				c.Text(lx + g.S(12), yy + barH + g.S(4), txt, g.F(10), t.dim);
				lx += need;
			}
		}
		if (dealsBtn) drawBtn(x + w - btnW, yy + barH + g.S(4));
		yy += barH + g.S(28);

		// the table
		const S   cols[5] = { S::kColStock, S::kColQty, S::kColPrice, S::kColValue, S::kColProfit };
		const int colR[5] = { 0, int(float(w) * 0.50f), int(float(w) * 0.64f), int(float(w) * 0.82f), w - g.S(8) };
		c.Spaced(x + g.S(8), yy, Tr(l, cols[0]), g.F(9), g.F(1.5f), t.dim);
		for (int i = 1; i < 5; ++i) {
			const std::string n = Tr(l, cols[i]);
			c.Spaced(x + colR[i] - c.SpacedWidth(n, g.F(9), g.F(1.5f)), yy, n, g.F(9), g.F(1.5f), t.dim);
		}
		yy += g.S(15);
		const auto rows = Rows();
		const int  rowH = g.S(34), gap = g.S(3);
		if (pending) {
			// the order the market is still working on, above the shares
			DrawPendingRow(c, t, g, x, yy, w, rowH);
			yy += rowH + gap;
		}
		m_rowsVisible = std::max(1, (y + h - yy + gap) / (rowH + gap));
		auto& sel = m_sel[std::size_t(m_tab)];
		auto& first = m_top[std::size_t(m_tab)];
		sel = std::clamp(sel, 0, int(rows.size()) - 1);
		if (sel < first) first = sel;
		if (sel >= first + m_rowsVisible) first = sel - m_rowsVisible + 1;
		first = std::clamp(first, 0, std::max(0, int(rows.size()) - m_rowsVisible));
		for (int r = 0; r < m_rowsVisible && first + r < int(rows.size()); ++r) {
			const int   ci = rows[std::size_t(first + r)];
			const auto& co = m_market->Companies()[std::size_t(ci)];
			const auto& hd = hold.at(ci);
			const auto  q = m_market->QuoteOf(ci);
			const bool  isSel = first + r == sel && !m_depotBtn;
			const int   ry = yy + r * (rowH + gap);
			if (isSel) {
				c.Fill(x, ry, w, rowH, t.selBg);
				if (t.dark) c.Frame(x, ry, w, rowH, std::max(1, g.S(2)), t.focus);
			} else {
				c.Fill(x, ry, w, rowH, t.rowBg, t.rowA);
			}
			c.Fill(x, ry, isSel || !t.dark ? g.S(4) : std::max(1, g.S(2)), rowH, isSel ? t.selEdge : t.rowEdge);
			const Rgb ink = isSel ? t.selInk : t.ink, dim = isSel ? t.selDim : t.dim;
			const int ty = ry + (rowH - g.S(16)) / 2;
			const int tkw = c.Text(x + g.S(12), ty, co.ticker, g.F(13), ink, 1.0f, true);
			c.Text(x + g.S(12) + tkw + g.S(6), ty + g.S(3), c.Fit(co.name, g.F(10), colR[1] - g.S(60) - tkw - g.S(18)), g.F(10), dim);
			c.TextRight(x + colR[1], ty, std::to_string(hd.qty), g.F(13), ink);
			c.TextRight(x + colR[2], ty, Num(l, q.price), g.F(13), ink);
			c.TextRight(x + colR[3], ty, Num(l, q.price * double(hd.qty)), g.F(13), ink);
			const double pct = hd.cost > 0 ? (q.price / hd.cost - 1.0) * 100.0 : 0.0;
			c.TextRight(x + colR[4], ty, Pct(l, pct), g.F(13), pct >= 0 ? (isSel ? t.upSel : t.up) : (isSel ? t.downSel : t.down));
		}
		if (first + m_rowsVisible < int(rows.size())) Triangle(c, float(x + w / 2), float(y + h - g.S(3)), g.F(4), false, t.dim);
	}

	void App::DrawOptions(Canvas& c, const Theme& t, const Layout& g, int x, int y, int w, int h)
	{
		const Lang l = L();
		struct Row
		{
			S                        name, sub;
			std::vector<std::string> values;
			int                      on = -1;
		};
		std::vector<Row> rows = {
			{ S::kOptTheme, S::kOptThemeSub, { Tr(l, S::kThemeStandard), Tr(l, S::kThemeDark) }, m_settings.dark ? 1 : 0 },
			{ S::kOptLang, S::kOptLangSub, { Tr(l, S::kLangAuto), "DEUTSCH", "ENGLISH" }, m_settings.language },
			{ S::kOptStart, S::kOptStartSub, { Tr(l, S::kTabDepot), Tr(l, S::kTabAll), Tr(l, S::kTabWatch) }, m_settings.start },
			{ S::kOptChart, S::kOptChartSub, { Tr(l, S::kRangeDay), Tr(l, S::kRangeWeek), Tr(l, S::kRangeMonth) }, m_settings.range },
			{ S::kOptStyle, S::kOptStyleSub, { Tr(l, S::kStyleLine), Tr(l, S::kStyleCandles) }, m_settings.candles ? 1 : 0 },
			{ S::kOptLogos, S::kOptLogosSub, { Tr(l, S::kLogoColor), Tr(l, S::kLogoMono) }, m_settings.colorLogos ? 0 : 1 },
			{ S::kOptTicker, S::kOptTickerSub, { Tr(l, S::kOn), Tr(l, S::kOff) }, m_settings.ticker ? 0 : 1 },
			{ S::kOptWidget, S::kOptWidgetSub, { Tr(l, S::kOn), Tr(l, S::kOff) }, m_settings.widget ? 0 : 1 },
			{ S::kOptReset, S::kOptResetSub, {}, -1 },
		};
		if (!m_market->Demo()) rows.pop_back();  // the live market keeps its own portfolio
		for (auto& r : rows)
			for (auto& v : r.values) Upper(v);
		const int rowH = g.S(40), gap = g.S(3);
		const int visible = std::max(1, (h + gap) / (rowH + gap));
		const int first = std::clamp(m_optRow - visible + 1, 0, std::max(0, int(rows.size()) - visible));
		for (int i = 0; i < visible && first + i < int(rows.size()); ++i) {
			const auto& r = rows[std::size_t(first + i)];
			const bool  isSel = m_optEntered && first + i == m_optRow;
			const int   ry = y + i * (rowH + gap);
			c.Fill(x, ry, w, rowH, t.rowBg, t.rowA);
			if (t.dark && isSel) c.Fill(x, ry, w, rowH, t.selBg, 0.45f);
			c.Fill(x, ry, isSel || !t.dark ? g.S(4) : std::max(1, g.S(2)), rowH, isSel ? t.selEdge : t.rowEdge);
			if (isSel) c.Frame(x, ry, w, rowH, std::max(1, g.S(2)), t.focus);
			c.Text(x + g.S(16), ry + g.S(6), r.name == S::kOptReset ? Tr(l, r.name) : Tr(l, r.name), g.F(14), t.ink);
			c.Text(x + g.S(16), ry + g.S(24), c.Fit(Tr(l, r.sub), g.F(10), w / 2), g.F(10), t.dim);
			// the values, right-aligned
			const float fs = g.F(10), sp = g.F(1.5f);
			int         vw = 0;
			std::vector<int> ws;
			for (const auto& v : r.values) {
				ws.push_back(c.SpacedWidth(v, fs, sp) + g.S(20));
				vw += ws.back() - 1;
			}
			int vx = x + w - g.S(14) - vw;
			const int vh = g.S(22), vy = ry + (rowH - vh) / 2;
			for (std::size_t k = 0; k < r.values.size(); ++k) {
				const bool on = int(k) == r.on;
				if (on) c.Fill(vx, vy, ws[k], vh, t.dark ? t.accent : t.accentDark);
				else c.Frame(vx, vy, ws[k], vh, 1, t.dark ? t.btnLine : t.line);
				c.Spaced(vx + g.S(10), vy + (vh - int(fs * 1.2f)) / 2, r.values[k], fs, sp, on ? Hex(0xFFFFFF) : t.dim);
				vx += ws[k] - 1;
			}
			if (r.values.empty()) c.TextRight(x + w - g.S(16), ry + g.S(12), "Enter", g.F(12), t.dim);
		}
		if (!m_optEntered) {
			// only the tab is chosen: the list rests under a veil, a sign says how to get in
			const int lh = std::min(visible, int(rows.size())) * (rowH + gap);
			c.Fill(x, y, w, lh, t.dark ? Hex(0x000000) : t.bgTop, t.dark ? 0.45f : 0.55f);
			const std::string hint = Tr(l, S::kOptEnter);
			const float       fs = g.F(11), sp = g.F(1.5f);
			const int         pw = c.SpacedWidth(hint, fs, sp) + g.S(36), ph = g.S(32);
			const int         px = x + (w - pw) / 2, py = y + std::max(g.S(20), lh / 2 - ph / 2);
			c.Fill(px, py, pw, ph, t.signBg);
			c.Frame(px, py, pw, ph, std::max(1, g.S(2)), t.signEdge);
			c.Spaced(px + g.S(18), py + (ph - int(fs * 1.2f)) / 2, hint, fs, sp, t.signInk);
		}
		// what the demo is
		{
			const int ny = y + std::min(visible, int(rows.size())) * (rowH + gap) + g.S(4);
			const S   note = m_market->Demo() ? S::kDemoNote : S::kLiveNote;
			if (ny + g.S(16) <= y + h) c.Text(x + g.S(4), ny, std::string(Tr(l, note)) + "  \xC2\xB7  v" + kVersion, g.F(10), t.faint);
		}
	}

	std::vector<App::TickerItem> App::TickerItems() const
	{
		const Lang  l = L();
		const auto& cos = m_market->Companies();
		auto        fmt = [](const char* a_tpl, const std::string& a_s) {
            char buf[256];
            std::snprintf(buf, sizeof(buf), a_tpl, a_s.c_str());
            return std::string(buf);
		};
		std::vector<TickerItem> news, movers, market;
		if (Loading() || m_market->State() != MarketState::kReady) {
			// nothing to tell yet: only that it is loading
			TickerItem it;
			it.kind = 2;
			it.text = Tr(l, S::kTickLoading);
			return { it };
		}

		// the exchange's own headlines (live), or a few words on the big movers (demo)
		for (const auto& h : m_market->Headlines()) {
			TickerItem it;
			it.text = (h.world ? std::string(Tr(l, S::kTickWorld)) + "  " : std::string()) + h.text;
			it.move = h.move * 100.0;
			it.hasMove = std::fabs(it.move) >= 0.05;
			news.push_back(std::move(it));
		}
		const auto big = m_market->Movers(4);
		if (m_market->Demo()) {
			const int day = int(std::floor(m_market->Time() / 24.0));
			for (std::size_t k = 0; k < big.size() && k < 3; ++k) {
				const auto [ci, pct] = big[k];
				if (std::fabs(pct) < 1.0) continue;
				const S ups[3] = { S::kFlavorUp1, S::kFlavorUp2, S::kFlavorUp3 }, downs[3] = { S::kFlavorDown1, S::kFlavorDown2, S::kFlavorDown3 };
				const int pick = (ci * 7 + day * 3) % 3;
				TickerItem it;
				it.text = fmt(Tr(l, pct >= 0 ? ups[pick] : downs[pick]), cos[std::size_t(ci)].name);
				it.move = pct, it.hasMove = true;
				news.push_back(std::move(it));
			}
		}
		// quotes: the biggest moves first, as many on a line as fit (two lines of them)
		{
			std::vector<std::pair<double, int>> all;
			for (int i = 0; i < int(cos.size()); ++i) all.emplace_back(std::fabs(m_market->QuoteOf(i).ChangePct()), i);
			std::sort(all.rbegin(), all.rend());
			for (std::size_t page = 0; page < 2 && page * 8 < all.size(); ++page) {
				TickerItem it;
				it.kind = 3;
				for (std::size_t k = page * 8; k < all.size() && k < page * 8 + 8; ++k) {
					const auto q = m_market->QuoteOf(all[k].second);
					it.quotes.push_back({ cos[std::size_t(all[k].second)].name, q.price, q.ChangePct() });
				}
				movers.push_back(std::move(it));
			}
		}
		// the market: open or closed, how many rose, day highs and lows
		{
			TickerItem it;
			it.kind = 2;
			char buf[200];
			if (m_market->IsOpen()) {
				std::snprintf(buf, sizeof(buf), Tr(l, S::kTickOpen), Clock(m_market->CloseHour(), 0).c_str());
			} else {
				const double until = m_market->UntilOpen();
				char         in[48];
				std::snprintf(in, sizeof(in), Tr(l, S::kOpensIn), int(until), int((until - std::floor(until)) * 60.0));
				std::snprintf(buf, sizeof(buf), Tr(l, S::kTickClosed), in);
			}
			it.text = buf;
			market.push_back(it);
			int up = 0, down = 0;
			for (int i = 0; i < int(cos.size()); ++i) {
				const double p = m_market->QuoteOf(i).ChangePct();
				up += p >= 0.05 ? 1 : 0, down += p <= -0.05 ? 1 : 0;
			}
			if (up + down > 0) {
				std::snprintf(buf, sizeof(buf), Tr(l, S::kTickBreadth), up, down);
				it.text = buf;
				market.push_back(it);
			}
			int marks = 0;
			for (int i = 0; i < int(cos.size()) && marks < 2; ++i) {
				const auto q = m_market->QuoteOf(i);
				const double p = q.ChangePct();
				const bool   high = q.price >= q.high && p >= 1.0, low = q.price <= q.low && p <= -1.0;
				if (!high && !low) continue;
				it.text = fmt(Tr(l, high ? S::kTickHigh : S::kTickLow), cos[std::size_t(i)].name);
				it.move = p, it.hasMove = true;
				market.push_back(it);
				it.hasMove = false;
				++marks;
			}
		}
		// mixed: news, quotes, the market, and again
		std::vector<TickerItem> out;
		std::vector<TickerItem>* groups[3] = { &news, &movers, &market };
		std::size_t              at[3] = {};
		for (bool any = true; any;) {
			any = false;
			for (int gi = 0; gi < 3; ++gi)
				if (at[gi] < groups[gi]->size()) {
					out.push_back((*groups[gi])[at[gi]++]);
					any = true;
				}
		}
		return out;
	}

	void App::DrawTicker(Canvas& c, const Theme& t, const Layout& g)
	{
		const Lang l = L();
		const int  x = g.pad, w = g.W - 2 * g.pad, y = g.tickerY, h = g.tickerH;
		const bool toast = !m_toast.empty() && m_host.NowMs() < m_toastUntil;
		const Rgb  bg = toast && m_toastError ? Hex(0x5A221C) : t.signBg;
		const Rgb  edge = toast && m_toastError ? Hex(0xFF8A70) : t.signEdge;
		c.Fill(x, y, w, h, bg);
		c.Frame(x, y, w, h, std::max(1, g.S(2)), edge);
		const std::string tag = toast ? (m_toastError ? "!" : "GAL BANK") : Tr(l, S::kNews);
		const float       fs = g.F(9), sp = g.F(2);
		const int         tw = c.SpacedWidth(tag, fs, sp) + g.S(16);
		c.Fill(x, y, tw, h, edge);
		c.Spaced(x + g.S(8), y + (h - int(fs * 1.2f)) / 2, tag, fs, sp, t.signTag);
		const int avail = w - tw - g.S(16), tx = x + tw + g.S(8), ty = y + (h - g.S(14)) / 2;
		if (toast) {
			c.Text(tx, ty, c.Fit(m_toast, g.F(11), avail), g.F(11), t.signInk);
			return;
		}
		const auto items = TickerItems();
		if (items.empty()) return;
		const auto&       it = items[m_tickerIdx % items.size()];
		const int64_t     el0 = m_host.NowMs() - m_tickerAt;
		if (it.kind == 3) {
			// quotes side by side, as many as fit: name, price, move
			m_tickerOverflow = 0;
			m_tickerLen = 6000;
			const float in = std::clamp(float(el0) / 400.0f, 0.0f, 1.0f), ease = 1.0f - (1.0f - in) * (1.0f - in);
			const int   py = ty + int((1.0f - ease) * float(h));
			c.Clip(y + std::max(1, g.S(2)), y + h - std::max(1, g.S(2)));
			int px = tx;
			for (std::size_t k = 0; k < it.quotes.size(); ++k) {
				const auto&       qt = it.quotes[k];
				const std::string price = Num(l, qt.price);
				const std::string mv = std::string(qt.pct >= 0 ? "\xE2\x96\xB2 " : "\xE2\x96\xBC ") + Pct(l, std::fabs(qt.pct), false);
				const std::string sep = k ? "   \xC2\xB7   " : "";
				const int need = c.TextWidth(sep + qt.name + "  " + price + "  " + mv, g.F(11));
				if (px + need > tx + avail) break;
				px += c.Text(px, py, sep + qt.name + "  ", g.F(11), t.signInk, ease);
				px += c.Text(px, py, price + "  ", g.F(11), Hex(0xFFFFFF), ease);
				px += c.Text(px, py, mv, g.F(11), qt.pct >= 0 ? Hex(0x7BE495) : Hex(0xFF9A80), ease);
			}
			c.NoClip();
			return;
		}
		const std::string mv = it.hasMove ? std::string(it.move >= 0 ? "\xE2\x96\xB2 " : "\xE2\x96\xBC ") + Pct(l, std::fabs(it.move), false) : std::string();
		const std::string dot = it.kind == 0 ? "\xE2\x97\x8F " : "";
		const int         dw = dot.empty() ? 0 : c.TextWidth(dot, g.F(11));
		const int         textW = dw + c.TextWidth(it.text, g.F(11)) + (mv.empty() ? 0 : g.S(10) + c.TextWidth(mv, g.F(11)));
		m_tickerOverflow = std::max(0, textW - avail);
		m_tickerLen = 6000 + (m_tickerOverflow > 0 ? 3000 + int64_t(m_tickerOverflow) * 1000 / 45 : 0);

		// slide in from below, then (when too long) scroll through after a pause
		const int64_t el = m_host.NowMs() - m_tickerAt;
		const float   in = std::clamp(float(el) / 400.0f, 0.0f, 1.0f);
		const float   ease = 1.0f - (1.0f - in) * (1.0f - in);
		const int     dy = int((1.0f - ease) * float(h));
		const int     shift = m_tickerOverflow > 0 ? int(std::clamp(float(el - 1500) * 0.045f, 0.0f, float(m_tickerOverflow))) : 0;
		c.Clip(y + std::max(1, g.S(2)), y + h - std::max(1, g.S(2)));
		int px = tx - shift;
		const int py = ty + dy;
		if (!dot.empty()) px += c.Text(px, py, dot, g.F(11), t.signEdge, ease);
		px += c.Text(px, py, it.text, g.F(11), t.signInk, ease);
		if (!mv.empty()) c.Text(px + g.S(10), py, mv, g.F(11), it.move >= 0 ? Hex(0x7BE495) : Hex(0xFF9A80), ease);
		c.NoClip();
		// the tag stays on top of a scrolling line
		if (shift > 0) {
			c.Fill(x, y, tw + g.S(8), h, bg);
			c.Frame(x, y, w, h, std::max(1, g.S(2)), edge);
			c.Fill(x, y, tw, h, edge);
			c.Spaced(x + g.S(8), y + (h - int(fs * 1.2f)) / 2, tag, fs, sp, t.signTag);
		}
	}

	void App::DrawPrompts(Canvas& c, const Theme& t, const Layout& g)
	{
		const Lang l = L();
		std::vector<std::pair<std::string, std::string>> p;
		// the same keys and words as the phone's other apps: arrows, Enter, Backspace ("Rücktaste")
		const std::string ud = "\xE2\x86\x91\xE2\x86\x93", lr = "\xE2\x86\x90\xE2\x86\x92";
		const std::string back = l.en ? "Backspace" : "R\xC3\xBC" "cktaste";
		const std::string backLabel = Tr(l, S::kKeyBack);
		if (m_receipt.open) {
			p = { { "Enter", Tr(l, S::kKeyClose) }, { back, backLabel } };
		} else if (m_order.open) {
			p = { { lr, Tr(l, m_order.row == 1 ? S::kKeyAmount : S::kKeyChange) }, { ud, Tr(l, S::kKeyRow) }, { "Enter", Tr(l, S::kKeyConfirm) }, { back, backLabel } };
		} else if (m_dealsOpen) {
			p = { { ud, Tr(l, S::kKeySelect) }, { lr, Tr(l, S::kKeyFilter) }, { "Enter", Tr(l, S::kKeyReceipt) }, { back, backLabel } };
		} else if (m_pos) {
			const S enter = m_posFocus == 2 ? S::kKeyReceipt : m_posFocus == 1 ? S::kKeySell : S::kKeyTrade;
			p = { { ud, Tr(l, S::kKeySelect) }, { lr, Tr(l, S::kKeySide) }, { "Enter", Tr(l, enter) }, { back, backLabel } };
		} else if (m_tab == kTabOptions && !m_optEntered) {
			p = { { lr, Tr(l, S::kKeyTab) }, { "Enter", Tr(l, S::kKeyOpenOpt) }, { back, backLabel } };
		} else if (m_tab == kTabOptions) {
			p = { { ud, Tr(l, S::kKeySelect) }, { lr, Tr(l, S::kKeyChange) }, { back, backLabel } };
		} else if (m_detail) {
			const S enter = m_detailRow == 0 ? S::kKeyRow : m_detailBtn == 2 ? S::kKeyWatch : m_detailBtn == 1 ? S::kKeySell : S::kKeyTrade;
			p = { { lr, Tr(l, m_detailRow == 0 ? S::kKeyRange : S::kKeySelect) }, { ud, Tr(l, S::kKeyRow) } };
			if (m_detailRow == 1) p.push_back({ "Enter", Tr(l, enter) });
			p.push_back({ back, backLabel });
		} else {
			const S enter = S::kKeyOpen;
			p = { { ud, Tr(l, S::kKeySelect) }, { lr, Tr(l, m_tab >= kTabFirstSector ? S::kKeySector : S::kKeyTab) }, { "Enter", Tr(l, enter) }, { back, backLabel } };
		}
		// framed key caps and labels, right-aligned, a rule above (the phone's style)
		const float full = float(g.H) / 0.9235f;
		float       pf = std::max(12.0f, full * 0.034f);  // the size of the other apps' key help
		auto        width = [&](float f) {
            int wsum = 0;
            for (const auto& [key, label] : p) wsum += c.TextWidth(label, f) + c.TextWidth(key, f * 0.85f) + int(f * 0.8f) + int(f * 0.4f) + int(f * 1.1f);
            return wsum;
		};
		while (pf > 8.0f && width(pf) > g.W - 2 * g.pad) pf *= 0.94f;
		c.Fill(g.pad, g.promptTop, g.W - 2 * g.pad, 1, t.line);
		const int boxH = int(pf * 1.45f), by = g.promptTop + (g.promptH - boxH) / 2;
		int       x = g.W - g.pad;
		for (auto it = p.rbegin(); it != p.rend(); ++it) {
			x -= c.TextWidth(it->second, pf);
			c.Text(x, by + int(pf * 0.2f), it->second, pf, t.ink);
			const int kw = c.TextWidth(it->first, pf * 0.85f) + int(pf * 0.8f);
			x -= kw + int(pf * 0.4f);
			c.Frame(x, by, kw, boxH, 2, t.ink);
			c.Text(x + int(pf * 0.4f), by + int(pf * 0.28f), it->first, pf * 0.85f, t.ink);
			x -= int(pf * 1.1f);
		}
	}

	void App::DrawOrder(Canvas& c, const Theme& t, const Layout& g)
	{
		const Lang  l = L();
		const auto& o = m_order;
		const auto& co = m_market->Companies()[std::size_t(o.company)];
		const auto  q = m_market->QuoteOf(o.company);
		c.Fill(0, 0, g.W, g.H, t.shade, t.shadeA);

		const int w = std::min(g.S(420), g.W - g.S(24));
		const int hh = g.S(o.side == 2 ? 230 : 372);
		const int x = (g.W - w) / 2, y = std::max(g.S(6), (g.promptTop - hh) / 2);
		c.Fill(x, y, w, hh, t.dark ? Hex(0x0F2413) : t.panel);
		c.Frame(x - g.S(3), y - g.S(3), w + g.S(6), hh + g.S(6), g.S(3), t.cyan, 0.35f);
		c.Frame(x, y, w, hh, std::max(1, g.S(2)), t.dark ? t.signEdge : t.accent);

		// title band
		const int bandH = g.S(28);
		c.HGradient(x + 1, y + 1, w - 2, bandH, t.headA, t.headB);
		c.Spaced(x + g.S(16), y + g.S(9), Tr(l, o.side == 1 ? S::kOrderSell : o.side == 0 ? S::kOrderBuy : S::kOrder), g.F(10), g.F(2), Hex(0xFFFFFF));
		const std::string cash = std::string(Tr(l, S::kCash)) + " " + Credits(l, m_market->Cash());
		c.TextRight(x + w - g.S(16), y + g.S(7), cash, g.F(11), Hex(0xFFFFFF));

		const int ix = x + g.S(18), iw = w - g.S(36);
		int       yy = y + bandH + g.S(12);
		const int nw = c.Text(ix, yy, c.Fit(co.name, g.F(19), iw * 2 / 3), g.F(19), t.ink);
		c.Text(ix + nw + g.S(8), yy + g.S(6), co.ticker + " \xC2\xB7 " + Credits(l, q.price), g.F(12), t.dim);
		yy += g.S(32);

		auto focusFrame = [&](int fx, int fy, int fw, int fh, bool focus) {
			if (focus) c.Frame(fx - g.S(3), fy - g.S(3), fw + g.S(6), fh + g.S(6), std::max(1, g.S(2)), t.cyan);
		};

		// side: buy / sell / watch
		{
			const S   names[3] = { S::kBuy, S::kSell, m_watch.count(co.key) ? S::kUnwatch : S::kWatch };
			const int sw = iw / 3, sh = g.S(28);
			for (int i = 0; i < 3; ++i) {
				const int  sx = ix + i * sw;
				const bool on = i == o.side;
				const bool off = i == 1 && m_market->Owned(o.company) == 0;
				if (on) c.Fill(sx, yy, sw, sh, t.dark ? t.selBg : t.accentDark);
				c.Frame(sx, yy, sw, sh, 1, on && t.dark ? t.signEdge : t.line);
				const std::string n = Tr(l, names[i]);
				const float       fs = g.F(11), sp = g.F(1.5f);
				const int         tw = c.SpacedWidth(n, fs, sp);
				c.Spaced(sx + (sw - tw) / 2, yy + (sh - int(fs * 1.2f)) / 2, n, fs, sp, on ? Hex(0xFFFFFF) : t.dim, off ? 0.4f : 1.0f);
			}
			focusFrame(ix, yy, iw, sh, o.row == 0);
			yy += sh + g.S(14);
		}

		if (o.side != 2) {
			// quantity
			const int qh = g.S(44);
			c.Fill(ix, yy, iw, qh, t.dark ? Hex(0x17301C) : Hex(0xEAEEEB));
			c.Frame(ix, yy, iw, qh, std::max(1, g.S(2)), t.dark ? t.signEdge : t.accent);
			c.Text(ix + g.S(12), yy + g.S(8), "\xE2\x80\xB9", g.F(24), t.dark ? t.up : t.accentDark);
			c.TextRight(ix + iw - g.S(12), yy + g.S(8), "\xE2\x80\xBA", g.F(24), t.dark ? t.up : t.accentDark);
			const std::string n = std::to_string(o.qty), unit = std::string(" ") + Tr(l, S::kQuantity);
			const int         tw = c.TextWidth(n, g.F(26)) + c.TextWidth(unit, g.F(14));
			const int         nx = ix + (iw - tw) / 2;
			const int         adv = c.Text(nx, yy + g.S(6), n, g.F(26), t.ink);
			c.Text(nx + adv, yy + g.S(16), unit, g.F(14), t.dim);
			focusFrame(ix, yy, iw, qh, o.row == 1);
			yy += qh + g.S(10);

			// quick buttons
			const std::string labels[4] = { "+1", "+10", "+100", std::string(Tr(l, S::kMax)) + " (" + std::to_string(OrderMax()) + ")" };
			const int         qg = g.S(5), qw = (iw - 3 * qg) / 4, qbh = g.S(22);
			for (int i = 0; i < 4; ++i) {
				const int  qx = ix + i * (qw + qg);
				const bool focus = o.row == 2 && o.quick == i;
				if (focus) c.Fill(qx, yy, qw, qbh, t.dark ? t.selBg : t.accentDark);
				c.Frame(qx, yy, qw, qbh, 1, t.line);
				c.TextCentered(qx + qw / 2, yy + (qbh - g.S(14)) / 2, labels[i], g.F(11), focus ? Hex(0xFFFFFF) : t.dim);
			}
			yy += qbh + g.S(14);

			// the sums
			const double value = q.price * double(o.qty), fee = m_market->FeeFor(value);
			const double total = o.side == 0 ? value + fee : value - fee;
			const double after = o.side == 0 ? m_market->Cash() - total : m_market->Cash() + total;
			auto sumRow = [&](S label, const std::string& v, bool bold, Rgb col) {
				c.Text(ix, yy, Tr(l, label), g.F(bold ? 16 : 13), bold ? t.ink : t.dim, 1.0f, bold);
				c.TextRight(ix + iw, yy, v, g.F(bold ? 16 : 13), col, bold);
				yy += g.S(bold ? 24 : 20);
			};
			sumRow(S::kValue, Credits(l, value), false, t.ink);
			sumRow(S::kFee, Credits(l, fee), false, t.ink);
			c.Fill(ix, yy - g.S(2), iw, 1, t.line);
			yy += g.S(4);
			sumRow(S::kTotal, Credits(l, total), true, t.ink);
			sumRow(S::kAfter, Credits(l, after), false, after < 0 ? t.down : t.ink);
		}

		// actions
		const int ah = g.S(32), ay = y + hh - ah - g.S(30), aw = (iw - g.S(8)) / 2;
		const S   confirm = o.side == 2 ? (m_watch.count(co.key) ? S::kUnwatch : S::kWatch) : o.side == 0 ? S::kConfirmBuy : S::kConfirmSell;
		const std::string names[2] = { Tr(l, S::kCancel), Tr(l, confirm) };
		const bool        blocked = o.side != 2 && !m_market->IsOpen();
		for (int i = 0; i < 2; ++i) {
			const int  ax = ix + i * (aw + g.S(8));
			const bool on = i == o.action;
			if (on && i == 1) c.Fill(ax, ay, aw, ah, t.btnOnBg);
			else if (!t.dark) c.Fill(ax, ay, aw, ah, Hex(0xEEF1EF));
			c.Frame(ax, ay, aw, ah, 1, on ? (t.dark ? t.signEdge : t.accent) : t.btnLine);
			const float fs = g.F(11), sp = g.F(1.5f);
			const int   tw = c.SpacedWidth(names[i], fs, sp);
			c.Spaced(ax + (aw - tw) / 2, ay + (ah - int(fs * 1.2f)) / 2, names[i], fs, sp, on && i == 1 ? Hex(0xFFFFFF) : t.btnInk,
				i == 1 && blocked ? 0.45f : 1.0f);
			if (on && o.row == 3) focusFrame(ax, ay, aw, ah, true);
		}
		const std::string note = m_market->Demo() ? Tr(l, S::kDemoNote) : Tr(l, S::kDisclaimer);
		c.Text(ix, y + hh - g.S(20), c.Fit(note, g.F(9), iw), g.F(9), t.faint);
	}

	namespace
	{
		float Ease(float a_t) { return 1.0f - (1.0f - a_t) * (1.0f - a_t) * (1.0f - a_t); }

		// a ring of dots turning (a_ms: the clock)
		void Spinner(Canvas& c, float cx, float cy, float r, float dot, int64_t a_ms, Rgb col)
		{
			const int   n = 10;
			const float head = float(a_ms % 1000) / 1000.0f * float(n);
			for (int i = 0; i < n; ++i) {
				const float a = -1.5707963f + float(i) * 6.2831853f / float(n);
				float       behind = head - float(i);
				while (behind < 0) behind += float(n);
				const float alpha = std::max(0.15f, 1.0f - behind / float(n) * 1.1f);
				c.FillCircle(int(cx + std::cos(a) * r), int(cy + std::sin(a) * r), dot * (0.6f + 0.4f * alpha), col, alpha);
			}
		}

		// a filled circle growing in, then a tick (or a cross) drawn stroke by stroke; a_t 0 .. 1
		void Badge(Canvas& c, float cx, float cy, float r, float a_t, bool a_ok, Rgb bg, Rgb fg)
		{
			const float grow = Ease(std::clamp(a_t / 0.45f, 0.0f, 1.0f));
			const float over = a_t < 0.45f ? 1.0f : 1.0f + 0.12f * std::sin(std::clamp((a_t - 0.45f) / 0.3f, 0.0f, 1.0f) * 3.14159f);
			c.FillCircle(int(cx), int(cy), r * grow * over, bg);
			const float s = std::clamp((a_t - 0.35f) / 0.5f, 0.0f, 1.0f), w = std::max(2.0f, r * 0.2f);
			if (s <= 0) return;
			if (a_ok) {
				const float ax = cx - r * 0.45f, ay = cy + r * 0.02f, bx = cx - r * 0.12f, by = cy + r * 0.34f, ex = cx + r * 0.48f, ey = cy - r * 0.32f;
				const float s1 = std::min(1.0f, s / 0.4f), s2 = std::clamp((s - 0.4f) / 0.6f, 0.0f, 1.0f);
				c.Line(ax, ay, ax + (bx - ax) * s1, ay + (by - ay) * s1, w, fg);
				if (s2 > 0) c.Line(bx, by, bx + (ex - bx) * s2, by + (ey - by) * s2, w, fg);
			} else {
				const float d = r * 0.4f, s1 = std::min(1.0f, s / 0.5f), s2 = std::clamp((s - 0.5f) / 0.5f, 0.0f, 1.0f);
				c.Line(cx - d, cy - d, cx - d + 2 * d * s1, cy - d + 2 * d * s1, w, fg);
				if (s2 > 0) c.Line(cx + d, cy - d, cx + d - 2 * d * s2, cy - d + 2 * d * s2, w, fg);
			}
		}

		std::string Elapsed(int64_t a_ms)
		{
			const int sec = int(std::max<int64_t>(0, a_ms) / 1000);
			char      buf[16];
			std::snprintf(buf, sizeof(buf), "%d:%02d", sec / 60, sec % 60);
			return buf;
		}
	}

	void App::DrawPendingRow(Canvas& c, const Theme& t, const Layout& g, int x, int y, int w, int h)
	{
		const Lang    l = L();
		const auto&   rc = m_receipt;
		const int64_t now = m_host.NowMs();
		c.Fill(x, y, w, h, t.dark ? t.selBg : t.panel, t.dark ? 0.45f : 1.0f);
		// a light band sweeping across, like a card being read
		const float ph = float((now - rc.started) % 1600) / 1600.0f;
		const float bw = float(w) * 0.22f, bx = float(x) - bw + ph * (float(w) + 2.0f * bw);
		for (int i = 0; i < 6; ++i) {
			const float a = 0.10f * (1.0f - std::fabs(float(i) - 2.5f) / 3.0f);
			const float x0 = std::max(float(x), bx + bw * float(i) / 6.0f), x1 = std::min(float(x + w), bx + bw * float(i + 1) / 6.0f);
			if (x1 > x0) c.Fill(int(x0), y, int(x1 - x0) + 1, h, t.cyan, a);
		}
		c.Frame(x, y, w, h, 1, t.cyan, 0.5f + 0.4f * std::sin(float(now % 1200) / 1200.0f * 6.2831853f));
		c.Fill(x, y, g.S(4), h, t.cyan);
		const int ty = y + (h - g.S(16)) / 2;
		const int tkw = c.Text(x + g.S(12), ty, rc.ticker, g.F(13), t.ink, 1.0f, true);
		const std::string qty = (rc.side == 0 ? "+" : "\xE2\x88\x92") + std::to_string(rc.qty) + " " + Tr(l, S::kShares);
		const int qw = c.Text(x + g.S(12) + tkw + g.S(8), ty + g.S(1), qty, g.F(12), t.ink);
		static const char* const kDots[4] = { "", ".", "..", "..." };
		const std::string label = std::string(Tr(l, S::kPendingRow)) + kDots[(now / 400) % 4];
		c.Spaced(x + g.S(12) + tkw + g.S(8) + qw + g.S(12), ty + g.S(3), label, g.F(9), g.F(1.5f), t.dim);
		c.TextRight(x + w - g.S(34), ty, Elapsed(now - rc.started), g.F(12), t.dim);
		Spinner(c, float(x + w - g.S(18)), float(y + h / 2), g.F(7), g.F(1.6f), now, t.dark ? t.cyan : t.accentDark);
	}

	void App::DrawReceipt(Canvas& c, const Theme& t, const Layout& g)
	{
		const Lang    l = L();
		const auto&   rc = m_receipt;
		const int64_t now = m_host.NowMs();
		c.Fill(0, 0, g.W, g.H, t.shade, t.shadeA);

		const int rowH = g.S(19);
		const int w = std::min(g.S(420), g.W - g.S(24));
		int       hh = g.S(28) + g.S(14) + g.S(46) + g.S(16) + 9 * rowH + g.S(12) + g.S(36) + g.S(46);
		hh = std::min(hh, g.promptTop - g.S(8));
		const int x = (g.W - w) / 2, y = std::max(g.S(4), (g.promptTop - hh) / 2);
		c.Fill(x, y, w, hh, t.dark ? Hex(0x0F2413) : t.panel);
		c.Frame(x - g.S(3), y - g.S(3), w + g.S(6), hh + g.S(6), g.S(3), t.cyan, 0.35f);
		c.Frame(x, y, w, hh, std::max(1, g.S(2)), t.dark ? t.signEdge : t.accent);
		// a faint stripe in the corner, like the kiosk
		c.FillQuad(float(x + w) - g.F(70), float(y + hh), float(x + w) - g.F(50), float(y + hh), float(x + w), float(y + hh) - g.F(100), float(x + w),
			float(y + hh) - g.F(62), t.accent, 0.08f);

		// title band
		const int bandH = g.S(28);
		c.HGradient(x + 1, y + 1, w - 2, bandH, t.headA, t.headB);
		const std::string title = std::string(Tr(l, rc.archive ? S::kRcArchive : S::kRcTitle)) + " \xC2\xB7 " +
		                          [&] {
			                              std::string k = Tr(l, !rc.archive ? (rc.side == 0 ? S::kBuy : S::kSell)
			                                                    : rc.source == Deal::kTakenOver ? S::kDealTaken : rc.side == 0 ? S::kDealBuy : S::kDealSell);
			                              Upper(k);
			                              return k;
		                              }();
		c.Spaced(x + g.S(16), y + g.S(9), title, g.F(10), g.F(2), Hex(0xFFFFFF));
		c.TextRight(x + w - g.S(16), y + g.S(7), std::string(Tr(l, S::kRcNo)) + " " + std::to_string(rc.number), g.F(11), Hex(0xFFFFFF));

		const int ix = x + g.S(18), iw = w - g.S(36);
		int       yy = y + bandH + g.S(14);

		// the status: turning dots while the market works, then a tick or a cross drawing in
		const float r = g.F(17);
		const float cx = float(ix) + r, cy = float(yy) + r + g.F(2);
		const Rgb   okCol = t.dark ? Hex(0x16B544) : Hex(0x118A35), badCol = Hex(0xC8321E);
		S           status = S::kRcRunning;
		Rgb         statusCol = t.ink;
		if (rc.state == 0) {
			Spinner(c, cx, cy, r * 0.8f, g.F(2.6f), now, t.dark ? t.cyan : t.accentDark);
		} else {
			const float at = std::clamp(float(now - rc.resolved) / 900.0f, 0.0f, 1.0f);
			Badge(c, cx, cy, r, at, rc.state == 1, rc.state == 1 ? okCol : badCol, Hex(0xFFFFFF));
			status = rc.state == 1 ? (rc.archive && rc.source == Deal::kTakenOver ? S::kRcTaken : S::kRcDone) : S::kRcFailed;
			statusCol = rc.state == 1 ? okCol : badCol;
		}
		const int sx = int(cx + r) + g.S(14);
		c.Spaced(sx, yy + g.S(2), Tr(l, status), g.F(15), g.F(2), statusCol);
		std::string sub;
		if (rc.state == 0) {
			sub = Tr(l, S::kRcWaited);
			const auto at = sub.find("%s");
			if (at != std::string::npos) sub.replace(at, 2, Elapsed(now - rc.started));
		}
		else if (rc.state == 2) sub = rc.failText;
		else if (rc.archive && rc.side == 1) sub = std::string(Tr(l, S::kResult)) + ": " + Signed(l, rc.result) + " Cr";
		else sub = std::to_string(rc.qty) + " \xC3\x97 " + rc.ticker + " \xC2\xB7 " + Credits(l, rc.total);
		c.Text(sx, yy + g.S(24), c.Fit(sub, g.F(11), x + w - g.S(18) - sx), g.F(11), t.dim);
		yy += g.S(46);

		// the bar: a light moving along while it runs, full and coloured when done
		const int barH = std::max(3, g.S(5));
		c.Fill(ix, yy, iw, barH, t.dark ? Hex(0x17301C) : Hex(0xC4CBC7));
		if (rc.state == 0) {
			const float ph = float((now - rc.started) % 1400) / 1400.0f;
			const float sw = float(iw) * 0.28f, s0 = float(ix) - sw + ph * (float(iw) + sw);
			const int   a = std::max(ix, int(s0)), b = std::min(ix + iw, int(s0 + sw));
			if (b > a) c.Fill(a, yy, b - a, barH, t.dark ? t.cyan : t.accent);
		} else {
			const float at = Ease(std::clamp(float(now - rc.resolved) / 500.0f, 0.0f, 1.0f));
			c.Fill(ix, yy, int(float(iw) * at), barH, rc.state == 1 ? okCol : badCol);
		}
		yy += barH + g.S(11);

		// the statement
		auto row = [&](S label, const std::string& value, bool bold = false) {
			c.Text(ix, yy, Tr(l, label), g.F(bold ? 14 : 12), bold ? t.ink : t.dim, 1.0f, bold);
			c.TextRight(ix + iw, yy, value, g.F(bold ? 14 : 12), t.ink, bold);
			yy += rowH;
		};
		row(S::kRcSecurity, c.Fit(rc.name, g.F(12), iw * 3 / 5) + " (" + rc.ticker + ")");
		row(S::kQuantity, std::to_string(rc.qty) + " " + Tr(l, S::kShares));
		row(S::kRcPrice, Credits(l, rc.price));
		row(S::kValue, Credits(l, rc.value));
		row(S::kFee, !rc.feeKnown ? std::string("\xE2\x80\x94") : (rc.side == 0 ? "+ " : "\xE2\x88\x92 ") + Credits(l, rc.fee));
		c.Fill(ix, yy - g.S(3), iw, 1, t.line);
		yy += g.S(3);
		row(S::kTotal, Credits(l, rc.total), true);
		if (rc.archive) {
			row(S::kRcSource, Tr(l, rc.source == Deal::kPhone ? S::kSrcPhoneLong : rc.source == Deal::kTerminal ? S::kSrcTerminalLong : S::kSrcTakenLong));
			row(S::kRcWhen, rc.when);
		} else {
			row(S::kAfter, Credits(l, rc.cashAfter));
			row(S::kRcTime, Clock(rc.hour, rc.minute) + " UT");
		}
		row(S::kRcVenue, m_market->Demo() ? std::string("Demo") : std::string("Settled Systems Stock Exchange"));
		yy += g.S(6);

		// what happens now
		const S note = rc.archive ? (rc.source == Deal::kPhone ? S::kRcNotePhone : rc.source == Deal::kTerminal ? S::kRcNoteTerminal : S::kRcNoteTaken)
		               : rc.state == 0 ? S::kRcNoteRunning : rc.state == 1 ? S::kRcNoteDone : S::kRcNoteFailed;
		for (const auto& ln : c.Wrap(Tr(l, note), g.F(10), iw, 3)) {
			c.Text(ix, yy, ln, g.F(10), t.faint);
			yy += g.S(13);
		}

		// close
		const int bw = std::min(iw, g.S(170)), bh = g.S(30), bx = x + (w - bw) / 2, by = y + hh - bh - g.S(12);
		c.Fill(bx, by, bw, bh, t.btnOnBg);
		if (!t.dark) c.Frame(bx - g.S(2), by - g.S(2), bw + g.S(4), bh + g.S(4), std::max(1, g.S(2)), t.cyan);
		const std::string up = l.en ? "CLOSE" : "SCHLIESSEN";
		const float fs = g.F(11), sp = g.F(2);
		c.Spaced(bx + (bw - c.SpacedWidth(up, fs, sp)) / 2, by + (bh - int(fs * 1.2f)) / 2, up, fs, sp, t.btnOnInk);
	}

	void App::DrawLoading(Canvas& c, const Theme& t, const Layout& g, int x, int y, int w, int h)
	{
		const Lang    l = L();
		const int64_t now = m_host.NowMs();
		c.Fill(x, y, w, h, t.panel, t.panelA);
		if (t.dark) c.Frame(x, y, w, h, 1, t.line);
		c.Fill(x, y, w, std::max(2, g.S(4)), t.accent);
		// the kiosk's stripes, drifting slowly through the panel
		for (int k = 0; k < 3; ++k) {
			const float off = std::fmod(float(now) / 40.0f + float(k) * float(w) / 3.0f, float(w) + g.F(160)) - g.F(80);
			const float sx = float(x) + off;
			c.FillQuad(sx, float(y + h), sx + g.F(26), float(y + h), sx + g.F(26) + g.F(90), float(y + 4), sx + g.F(90), float(y + 4), t.accent, 0.05f);
		}

		const int ix = x + g.S(24), iw = w - g.S(48);
		// a price line drawing itself, over and over, with a glowing point at its head
		const int   chH = std::min(g.S(120), h / 3), chY = y + g.S(26);
		const float cycle = float(now % 3200) / 3200.0f;
		const int   n = 48;
		std::vector<std::pair<float, float>> pts;
		for (int i = 0; i <= n; ++i) {
			const float u = float(i) / float(n);
			if (u > cycle * 1.15f) break;
			const float v = 0.5f + 0.22f * std::sin(u * 7.3f + 1.0f) + 0.12f * std::sin(u * 17.0f) + 0.18f * (u - 0.5f);
			pts.emplace_back(float(ix) + u * float(iw), float(chY) + (1.0f - v) * float(chH));
		}
		for (int i = 0; i < 3; ++i) c.Fill(ix, chY + i * chH / 2, iw, 1, t.ink, 0.06f);
		if (pts.size() >= 2) {
			c.AreaUnder(pts, chY + chH, t.accent, 0.12f);
			for (std::size_t i = 1; i < pts.size(); ++i) c.Line(pts[i - 1].first, pts[i - 1].second, pts[i].first, pts[i].second, g.F(2.2f), t.dark ? t.up : t.accentDark);
			const auto& hd = pts.back();
			const float pulse = 0.5f + 0.5f * std::sin(float(now % 800) / 800.0f * 6.2831853f);
			c.FillCircle(int(hd.first), int(hd.second), g.F(7) + g.F(3) * pulse, t.cyan, 0.25f);
			c.FillCircle(int(hd.first), int(hd.second), g.F(3.5f), t.cyan);
		}
		int yy = chY + chH + g.S(22);

		// the title with turning dots, then the steps
		Spinner(c, float(ix) + g.F(10), float(yy) + g.F(10), g.F(9), g.F(2), now, t.dark ? t.cyan : t.accentDark);
		c.Spaced(ix + g.S(30), yy + g.S(2), Tr(l, S::kLoadTitle), g.F(14), g.F(2.5f), t.ink);
		yy += g.S(36);
		int done = 0, total = 1;
		m_market->Progress(done, total);
		const bool connected = m_market->State() == MarketState::kReady;
		auto       step = [&](bool a_done, bool a_now, const std::string& a_text) {
            const float cx = float(ix) + g.F(8), cy = float(yy) + g.F(8);
            if (a_done) {
                c.FillCircle(int(cx), int(cy), g.F(7), t.dark ? Hex(0x16B544) : Hex(0x118A35));
                c.Line(cx - g.F(3.5f), cy, cx - g.F(1), cy + g.F(3), g.F(1.8f), Hex(0xFFFFFF));
                c.Line(cx - g.F(1), cy + g.F(3), cx + g.F(4), cy - g.F(3), g.F(1.8f), Hex(0xFFFFFF));
            } else if (a_now) {
                Spinner(c, cx, cy, g.F(6), g.F(1.4f), now, t.dark ? t.cyan : t.accentDark);
            } else {
                c.Frame(int(cx - g.F(6)), int(cy - g.F(6)), int(g.F(12)), int(g.F(12)), 1, t.dim);
            }
            c.Text(ix + g.S(26), yy, a_text, g.F(13), a_done ? t.dim : t.ink);
            yy += g.S(24);
		};
		const int64_t wait = m_market->FirstWait();
		const bool    asked = connected || wait >= 0;
		step(asked, !asked, Tr(l, S::kLoadConnect));
		std::string prices = Tr(l, S::kLoadPrices);
		if (!connected && wait >= 0) {
			char buf[48];
			std::snprintf(buf, sizeof(buf), Tr(l, S::kLoadSeconds), int(wait / 1000));
			prices += std::string("  \xC2\xB7  ") + buf;
		}
		step(connected, asked && !connected, prices);
		const int names = std::max(0, done - (connected ? 1 : 0)), all = std::max(1, total - 1);
		step(connected && done >= total, connected, std::string(Tr(l, S::kLoadNames)) + (connected ? "  " + std::to_string(names) + " / " + std::to_string(all) : ""));
		yy += g.S(6);

		// the bar: the wait for the first prices fills the first half (slower and slower, it cannot know how long),
		// the names the second half
		const int   barH = std::max(4, g.S(6));
		float       frac = 0.03f;
		if (connected) frac = 0.5f + 0.5f * float(names) / float(all);
		else if (wait >= 0) frac = 0.05f + 0.45f * (1.0f - std::exp(-float(wait) / 50000.0f));
		frac = std::clamp(frac, 0.0f, 1.0f);
		c.Fill(ix, yy, iw, barH, t.dark ? Hex(0x17301C) : Hex(0xB9C1BC));
		const int fw = std::max(g.S(6), int(float(iw) * std::max(0.04f, frac)));
		c.HGradient(ix, yy, fw, barH, t.accentDark, t.accent);
		const float ph = float(now % 1300) / 1300.0f;
		const int   gx = ix + int(ph * float(fw));
		c.Fill(std::max(ix, gx - g.S(12)), yy, std::min(g.S(24), ix + fw - std::max(ix, gx - g.S(12))), barH, Hex(0xFFFFFF), 0.35f);
		c.TextRight(ix + iw, yy + barH + g.S(5), std::to_string(int(frac * 100.0f + 0.5f)) + " %", g.F(11), t.dim);
		yy += barH + g.S(26);
		for (const auto& ln : c.Wrap(Tr(l, S::kLoadHint), g.F(10), iw, 3)) {
			if (yy + g.S(14) > y + h) break;
			c.Text(ix, yy, ln, g.F(10), t.faint);
			yy += g.S(14);
		}
	}

	// ---- trades ----

	void App::DrawDealRow(Canvas& c, const Theme& t, const Layout& g, const Deal& d, int x, int y, int w, int h, bool sel, bool withName)
	{
		const Lang l = L();
		if (sel) {
			c.Fill(x, y, w, h, t.selBg);
			if (t.dark) c.Frame(x, y, w, h, std::max(1, g.S(2)), t.focus);
		} else {
			c.Fill(x, y, w, h, t.rowBg, t.rowA);
		}
		c.Fill(x, y, sel || !t.dark ? g.S(4) : std::max(1, g.S(2)), h, sel ? t.selEdge : t.rowEdge);
		const Rgb  ink = sel ? t.selInk : t.ink, dim = sel ? t.selDim : t.dim;
		const bool taken = d.source == Deal::kTakenOver;
		const Rgb  kindCol = taken ? dim : d.qty > 0 ? (sel ? t.upSel : t.up) : (sel ? t.downSel : t.down);
		const int  t1 = y + g.S(5), t2 = y + g.S(21);
		const float big = g.F(12), small = g.F(9);
		const auto  g0 = GameDate::From(d.hours);
		// columns: date, (security,) type, quantity, price, amount
		const int cDate = x + g.S(10);
		const int cName = x + int(float(w) * 0.20f);
		const int cKind = x + int(float(w) * (withName ? 0.50f : 0.31f));
		const int cQty = x + int(float(w) * (withName ? 0.68f : 0.62f));
		const int cPrice = x + int(float(w) * (withName ? 0.80f : 0.79f));
		const int cAmt = x + w - g.S(8);
		c.Text(cDate, t1, DateText(d.hours), big, ink);
		c.Text(cDate, t2, Clock(g0.h, g0.min) + " UT", small, dim);
		if (withName) {
			const int tw = c.Text(cName, t1, d.ticker, big, ink, 1.0f, true);
			(void)tw;
			c.Text(cName, t2, c.Fit(d.name, small, cKind - cName - g.S(8)), small, dim);
		}
		// the type with a triangle (drawn: the game's font has none)
		if (!taken) Triangle(c, float(cKind + g.S(5)), float(t1 + g.S(8)), g.F(4.5f), d.qty > 0, kindCol);
		c.Text(cKind + (taken ? 0 : g.S(14)), t1, Tr(l, taken ? S::kDealTaken : d.qty > 0 ? S::kDealBuy : S::kDealSell), big, kindCol);
		std::string sub = Tr(l, d.source == Deal::kPhone ? S::kSrcPhone : d.source == Deal::kTerminal ? S::kSrcTerminal : S::kSrcTaken);
		if (!withName && d.feeKnown) {
			sub = Tr(l, S::kDealFee);
			sub.replace(sub.find("%s"), 2, Credits(l, d.fee));
		}
		c.Text(cKind, t2, c.Fit(sub, small, cQty - cKind - g.S(30)), small, dim);
		c.TextRight(cQty, t1, std::to_string(std::abs(d.qty)), big, ink);
		c.TextRight(cPrice, t1, Num(l, d.price), big, ink);
		if (withName && d.feeKnown) {
			std::string f = Tr(l, S::kDealFee);
			f.replace(f.find("%s"), 2, Num(l, d.fee));
			c.TextRight(cPrice, t2, f, small, dim);
		}
		const std::string amt = taken ? Num(l, d.total) : (d.qty > 0 ? "\xE2\x88\x92" : "+") + Num(l, d.total) + (withName ? " Cr" : "");
		c.TextRight(cAmt, t1, amt, big, taken ? dim : ink);
		if (d.qty < 0) {
			const Rgb rc = d.result >= 0 ? (sel ? t.upSel : t.up) : (sel ? t.downSel : t.down);
			c.TextRight(cAmt, t2, std::string(Tr(l, S::kResult)) + " " + Signed(l, d.result), small, rc);
		}
	}

	void App::DrawPosition(Canvas& c, const Theme& t, const Layout& g, int x, int y, int w, int h)
	{
		const Lang l = L();
		const int  ci = m_posCompany;
		if (ci < 0 || ci >= int(m_market->Companies().size())) return;
		const auto& co = m_market->Companies()[std::size_t(ci)];
		const auto  q = m_market->QuoteOf(ci);
		const int   owned = m_market->Owned(ci);
		const auto  pos = m_ledger.Of(co.key);
		const auto  hit = m_market->Holdings().find(ci);
		const double avg = hit != m_market->Holdings().end() ? hit->second.cost : pos.cost;
		const auto  deals = PositionDeals();
		const bool  open = m_market->IsOpen();

		// two panels side by side (one above the other on a tall screen)
		const int gap = g.S(12);
		int lx = x, ly = y, lw = int(float(w - gap) * 0.455f), lh = h;
		int rx = x + lw + gap, ry = y, rw = w - lw - gap, rh = h;
		if (!g.wide) {
			lw = rw = w;
			lh = int(float(h) * 0.46f);
			rx = x, ry = y + lh + gap, rh = h - lh - gap;
		}
		auto panel = [&](int px, int py, int pw, int ph) {
			c.Fill(px, py, pw, ph, t.panel, t.panelA);
			if (t.dark) c.Frame(px, py, pw, ph, 1, t.line);
			c.Fill(px, py, pw, std::max(2, g.S(t.dark ? 3 : 4)), t.accent);
		};
		panel(lx, ly, lw, lh);
		panel(rx, ry, rw, rh);

		// left: the position
		{
			const int ix = lx + g.S(14), iw = lw - g.S(28);
			int       yy = ly + g.S(12);
			std::string lbl = std::string(SectorName(l, co.sector, m_market->SectorScheme())) + " \xC2\xB7 " + co.ticker;
			Upper(lbl);
			c.Spaced(ix, yy, lbl, g.F(9), g.F(2), t.dark ? Hex(0x6FD07E) : t.accentDark);
			yy += g.S(13);
			c.Text(ix, yy, c.Fit(co.name, g.F(18), iw), g.F(18), t.ink);
			yy += g.S(25);
			c.Text(ix, yy, std::to_string(owned) + " " + Tr(l, S::kShares), g.F(24), t.ink);
			yy += g.S(36);
			const int by = ly + lh - g.S(44), bh = g.S(32);
			struct Kv { S label; std::string value; Rgb col; };
			const double openGain = (q.price - avg) * double(owned);
			const std::string openPct = avg > 0 && owned > 0 ? "  " + Pct(l, (q.price / avg - 1.0) * 100.0) : "";
			std::vector<Kv> kvs = {
				{ S::kPosPrice, Credits(l, q.price), t.ink },
				{ S::kAvgCost, owned > 0 ? Credits(l, avg) : "\xE2\x80\x94", t.ink },
				{ S::kValue, Credits(l, q.price * double(owned)), t.ink },
				{ S::kPosOpen, owned > 0 ? Signed(l, openGain) + " Cr" + openPct : "\xE2\x80\x94", openGain >= 0 ? t.up : t.down },
				{ S::kPosRealised, Signed(l, pos.realised) + " Cr", pos.realised >= 0 ? t.up : t.down },
				{ S::kPosFees, Credits(l, pos.fees), t.ink },
				{ S::kPosSince, pos.since >= 0 ? DateText(pos.since) : "\xE2\x80\x94", t.ink },
			};
			const int rowH = std::clamp((by - g.S(10) - yy) / int(kvs.size()), g.S(16), g.S(30));
			for (const auto& kv : kvs) {
				if (yy + rowH > by - g.S(4)) break;
				std::string kl = Tr(l, kv.label);
				Upper(kl);
				c.Spaced(ix, yy + (rowH - g.S(11)) / 2, kl, g.F(8), g.F(1.5f), t.dim);
				c.TextRight(ix + iw, yy + (rowH - g.S(15)) / 2, kv.value, g.F(12), kv.col);
				c.Fill(ix, yy + rowH - 1, iw, 1, t.line, t.dark ? 1.0f : 0.6f);
				yy += rowH;
			}
			// buy and sell
			auto button = [&](int bx, int bw, const std::string& text, bool on, bool off) {
				if (on) {
					c.Fill(bx, by, bw, bh, t.btnOnBg);
					if (!t.dark) c.Frame(bx - g.S(2), by - g.S(2), bw + g.S(4), bh + g.S(4), std::max(1, g.S(2)), t.cyan);
				} else {
					if (!t.dark) c.Fill(bx, by, bw, bh, t.btnBg);
					c.Frame(bx, by, bw, bh, 1, t.btnLine);
				}
				const float fs = g.F(11), sp = g.F(2);
				const int   tw = c.SpacedWidth(text, fs, sp);
				c.Spaced(bx + (bw - tw) / 2, by + (bh - int(fs * 1.2f)) / 2, text, fs, sp, on ? t.btnOnInk : t.btnInk, off ? 0.4f : 1.0f);
			};
			const int bw = (iw - g.S(6)) / 2;
			button(ix, bw, Tr(l, S::kBuy), m_posFocus == 0, !open);
			button(ix + bw + g.S(6), bw, Tr(l, S::kSell), m_posFocus == 1, !open || owned == 0);
		}

		// right: the price of 30 days with the trades on it, then the trades
		{
			const int ix = rx + g.S(14), iw = rw - g.S(28);
			int       yy = ry + g.S(12);
			c.Spaced(ix, yy, Tr(l, S::kPosChart), g.F(9), g.F(2), t.dark ? Hex(0x6FD07E) : t.accentDark);
			yy += g.S(18);
			const int chartH = std::max(g.S(60), int(float(rh) * 0.34f));
			const int top = yy, ch = chartH - g.S(14);
			for (int i = 0; i < 3; ++i) c.Fill(ix, top + i * ch / 2, iw, 1, t.ink, 0.08f);
			if (!m_market->HistoryReady(ci, Range::kMonth)) {
				(void)m_market->Candles(ci, Range::kMonth);  // asks for it
				const std::string msg = Tr(l, S::kChartLoading);
				const float       fs = g.F(9), sp = g.F(2);
				const int         mw = c.SpacedWidth(msg, fs, sp) + g.S(30);
				Spinner(c, float(ix + (iw - mw) / 2) + g.F(10), float(top + ch / 2), g.F(5), g.F(1.3f), m_host.NowMs(), t.dark ? t.cyan : t.accentDark);
				c.Spaced(ix + (iw - mw) / 2 + g.S(22), top + ch / 2 - int(fs * 0.6f), msg, fs, sp, t.dim);
			} else {
				const auto hist = m_market->History(ci, Range::kMonth);
				if (hist.size() >= 2) {
					auto [lo, hi] = std::minmax_element(hist.begin(), hist.end());
					double loV = *lo, hiV = *hi;
					const double padV = std::max(1.0, (hiV - loV) * 0.15);
					loV -= padV, hiV += padV;
					const auto pts = Points(hist, float(ix), float(top), float(iw), float(ch), loV, hiV);
					const Rgb  col = t.dark ? Hex(0x6FD07E) : t.accentDark;
					c.AreaUnder(pts, top + ch, col, 0.14f);
					Polyline(c, pts, g.F(2), col);
					// a point a session, the last one now: a trade sits on the session of its day
					const int    n = int(hist.size());
					const double today = std::floor(m_market->Time() / 24.0);
					for (const auto* d : deals) {
						const int i = n - 1 - int(today - std::floor(d->hours / 24.0));
						if (i < 0 || i >= n) continue;
						const float px = pts[std::size_t(i)].first, py = pts[std::size_t(i)].second;
						if (d->source != Deal::kTakenOver) {
							if (d->qty > 0) Triangle(c, px, py + g.F(12), g.F(5.5f), true, t.up);
							else Triangle(c, px, py - g.F(12), g.F(5.5f), false, t.down);
						}
						c.FillCircle(int(px), int(py), g.F(3.5f), t.ink);
						c.FillCircle(int(px), int(py), g.F(2.2f), t.dark ? Hex(0x0F2413) : Hex(0xFFFFFF));
					}
					for (const int i : { 0, n / 3, 2 * n / 3, n - 1 }) {
						const std::string dl = DateText(m_market->Time() - double(n - 1 - i) * 24.0, false);
						const int         dw = c.TextWidth(dl, g.F(8));
						const int         dx = std::clamp(int(pts[std::size_t(i)].first) - dw / 2, ix, ix + iw - dw);
						c.Text(dx, top + ch + g.S(3), dl, g.F(8), t.faint);
					}
				} else {
					const std::string msg = Tr(l, S::kNoChart);
					c.Spaced(ix + (iw - c.SpacedWidth(msg, g.F(9), g.F(2))) / 2, top + ch / 2 - g.S(6), msg, g.F(9), g.F(2), t.dim);
				}
			}
			yy += chartH + g.S(8);

			// the trades of this company
			if (deals.empty()) {
				for (const auto& ln : c.Wrap(Tr(l, S::kPosNoDeals), g.F(11), iw, 2)) {
					c.Text(ix, yy + g.S(8), ln, g.F(11), t.dim);
					yy += g.S(15);
				}
				return;
			}
			const S   heads[5] = { S::kColDate, S::kColKind, S::kColQty, S::kColPrice, S::kColAmount };
			const float hf = g.F(8), hs = g.F(1.5f);
			const int hx[5] = { ix - g.S(4) + g.S(10), ix - g.S(4) + int(float(iw + g.S(8)) * 0.31f), ix - g.S(4) + int(float(iw + g.S(8)) * 0.62f),
				ix - g.S(4) + int(float(iw + g.S(8)) * 0.79f), ix + iw };
			c.Spaced(hx[0], yy, Tr(l, heads[0]), hf, hs, t.dim);
			c.Spaced(hx[1], yy, Tr(l, heads[1]), hf, hs, t.dim);
			for (int i = 2; i < 5; ++i) {
				const std::string hn = Tr(l, heads[i]);
				c.Spaced(hx[i] - c.SpacedWidth(hn, hf, hs), yy, hn, hf, hs, t.dim);
			}
			yy += g.S(14);
			const int rowH = g.S(36), rg = g.S(3);
			m_posRowsVisible = std::max(1, (ry + rh - g.S(6) - yy + rg) / (rowH + rg));
			m_posRow = std::clamp(m_posRow, 0, int(deals.size()) - 1);
			if (m_posRow < m_posTop) m_posTop = m_posRow;
			if (m_posRow >= m_posTop + m_posRowsVisible) m_posTop = m_posRow - m_posRowsVisible + 1;
			m_posTop = std::clamp(m_posTop, 0, std::max(0, int(deals.size()) - m_posRowsVisible));
			for (int r = 0; r < m_posRowsVisible && m_posTop + r < int(deals.size()); ++r)
				DrawDealRow(c, t, g, *deals[std::size_t(m_posTop + r)], ix - g.S(4), yy + r * (rowH + rg), iw + g.S(8), rowH,
					m_posFocus == 2 && m_posTop + r == m_posRow, false);
			if (m_posTop + m_posRowsVisible < int(deals.size())) Triangle(c, float(rx + rw / 2), float(ry + rh - g.S(4)), g.F(4), false, t.dim);
		}
	}

	void App::DrawDeals(Canvas& c, const Theme& t, const Layout& g, int x, int y, int w, int h)
	{
		const Lang l = L();
		// four tiles: buys, sales, fees, realised (over all trades)
		int    buys = 0, sells = 0;
		double fees = 0, realised = 0;
		for (const auto& d : m_ledger.deals) {
			if (d.source == Deal::kTakenOver) continue;
			if (d.qty > 0) ++buys;
			else {
				++sells;
				realised += d.result;
			}
			if (d.feeKnown) fees += d.fee;
		}
		const int tileH = g.S(44), tg = g.S(8), tw = (w - 3 * tg) / 4;
		auto tile = [&](int i, S label, const std::string& big, Rgb col) {
			const int tx = x + i * (tw + tg);
			c.Fill(tx, y, tw, tileH, t.panel, t.panelA);
			if (t.dark) c.Frame(tx, y, tw, tileH, 1, t.line);
			c.Fill(tx, y, tw, std::max(2, g.S(3)), t.accent);
			c.Spaced(tx + g.S(10), y + g.S(9), Tr(l, label), g.F(8), g.F(1.5f), t.dim);
			c.Text(tx + g.S(10), y + g.S(20), c.Fit(big, g.F(16), tw - g.S(16)), g.F(16), col);
		};
		tile(0, S::kFilterBuys, std::to_string(buys), t.ink);
		tile(1, S::kFilterSells, std::to_string(sells), t.ink);
		tile(2, S::kSumFees, Credits(l, fees), t.ink);
		tile(3, S::kSumRealised, Signed(l, realised) + " Cr", realised >= 0 ? t.up : t.down);
		int yy = y + tileH + g.S(10);

		// the filters (Left / Right)
		const S names[4] = { S::kFilterAll, S::kFilterBuys, S::kFilterSells, S::kFilter30 };
		int     fx = x;
		for (int i = 0; i < 4; ++i) {
			const std::string n = Tr(l, names[i]);
			const int         cw = c.SpacedWidth(n, g.F(9), g.F(1)) + g.S(16), chH = g.S(17);
			if (t.dark) {
				if (i == m_dealFilter) c.Fill(fx, yy + chH - std::max(1, g.S(2)), cw, std::max(1, g.S(2)), t.cyan);
			} else {
				if (i == m_dealFilter) c.Fill(fx, yy, cw, chH, t.accentDark);
				else c.Frame(fx, yy, cw, chH, 1, t.line);
			}
			c.Spaced(fx + g.S(8), yy + g.S(4), n, g.F(9), g.F(1), i == m_dealFilter ? (t.dark ? t.ink : Hex(0xFFFFFF)) : t.dim);
			fx += cw + g.S(4);
		}
		yy += g.S(26);

		const auto deals = FilteredDeals();
		if (deals.empty()) {
			DrawEmpty(c, t, g, x, yy, w, Tr(l, S::kNoDeals));
			return;
		}
		const S     heads[6] = { S::kColDate, S::kColStock, S::kColKind, S::kColQty, S::kColPrice, S::kColAmount };
		const float hf = g.F(8), hs = g.F(1.5f);
		const int   hx[6] = { x + g.S(10), x + int(float(w) * 0.20f), x + int(float(w) * 0.50f), x + int(float(w) * 0.68f), x + int(float(w) * 0.80f),
			  x + w - g.S(8) };
		for (int i = 0; i < 3; ++i) c.Spaced(hx[i], yy, Tr(l, heads[i]), hf, hs, t.dim);
		for (int i = 3; i < 6; ++i) {
			const std::string hn = Tr(l, heads[i]);
			c.Spaced(hx[i] - c.SpacedWidth(hn, hf, hs), yy, hn, hf, hs, t.dim);
		}
		yy += g.S(14);
		const int rowH = g.S(34), rg = g.S(3);
		m_dealRowsVisible = std::max(1, (y + h - yy + rg) / (rowH + rg));
		m_dealRow = std::clamp(m_dealRow, 0, int(deals.size()) - 1);
		if (m_dealRow < m_dealTop) m_dealTop = m_dealRow;
		if (m_dealRow >= m_dealTop + m_dealRowsVisible) m_dealTop = m_dealRow - m_dealRowsVisible + 1;
		m_dealTop = std::clamp(m_dealTop, 0, std::max(0, int(deals.size()) - m_dealRowsVisible));
		for (int r = 0; r < m_dealRowsVisible && m_dealTop + r < int(deals.size()); ++r)
			DrawDealRow(c, t, g, *deals[std::size_t(m_dealTop + r)], x, yy + r * (rowH + rg), w, rowH, m_dealTop + r == m_dealRow, true);
		if (m_dealTop + m_dealRowsVisible < int(deals.size())) Triangle(c, float(x + w / 2), float(y + h - g.S(3)), g.F(4), false, t.dim);
	}
}
