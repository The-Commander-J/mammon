#include "core/canvas.h"

#include "core/util.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <optional>

#define STB_TRUETYPE_IMPLEMENTATION
#if __has_include(<stb_truetype.h>)
#	include <stb_truetype.h>
#else
#	include <stb/stb_truetype.h>
#endif

namespace Mammon
{
	namespace
	{
		struct Face
		{
			std::string    data;
			stbtt_fontinfo info{};
			bool           ok = false;
		};

		std::mutex               g_fontLock;
		bool                     g_fontsTried = false;
		std::vector<std::string> g_extra;
		Face                     g_latin, g_fallback, g_cjk, g_icons;

		void LoadFace(Face& a_face, const std::vector<std::string>& a_paths)
		{
			for (const auto& p : a_paths) {
				auto bytes = ReadFile(PathFromUtf8(p), 64u << 20);
				if (!bytes) continue;
				a_face.data = std::move(*bytes);
				const auto* d = reinterpret_cast<const unsigned char*>(a_face.data.data());
				const int   off = stbtt_GetFontOffsetForIndex(d, 0);
				if (off >= 0 && stbtt_InitFont(&a_face.info, d, off)) {
					a_face.ok = true;
					return;
				}
			}
		}

		// called with g_fontLock held
		void LoadFonts()
		{
			if (g_fontsTried) return;
			g_fontsTried = true;
			// the phone's fonts: Bahnschrift for Latin text, Segoe for the rest, the icon fonts of Windows 11 / 10
			std::vector<std::string> latin = g_extra;
			for (const char* p : { "C:\\Windows\\Fonts\\bahnschrift.ttf", "C:\\Windows\\Fonts\\segoeui.ttf" }) latin.push_back(p);
			LoadFace(g_latin, latin);
			std::vector<std::string> fallback = g_extra;
			for (const char* p : { "C:\\Windows\\Fonts\\segoeui.ttf", "C:\\Windows\\Fonts\\arial.ttf" }) fallback.push_back(p);
			LoadFace(g_fallback, fallback);
			LoadFace(g_cjk, { "C:\\Windows\\Fonts\\msyh.ttc", "C:\\Windows\\Fonts\\simhei.ttf" });
			LoadFace(g_icons, { "C:\\Windows\\Fonts\\SegoeIcons.ttf", "C:\\Windows\\Fonts\\segmdl2.ttf" });
		}

		// the face that has a code point, and its glyph index
		const Face* FaceFor(uint32_t cp, int& glyph)
		{
			static const Face* const kIcons[] = { &g_icons };
			static const Face* const kText[] = { &g_latin, &g_fallback, &g_cjk };
			const bool               pua = cp >= 0xE000 && cp <= 0xF8FF;
			const auto               begin = pua ? std::begin(kIcons) : std::begin(kText);
			const auto               end = pua ? std::end(kIcons) : std::end(kText);
			for (auto it = begin; it != end; ++it) {
				const Face* f = *it;
				if (f->ok && (glyph = stbtt_FindGlyphIndex(&f->info, int(cp))) != 0) return f;
			}
			return nullptr;
		}

		uint32_t NextCp(const std::string& s, std::size_t& i)
		{
			const auto c = static_cast<unsigned char>(s[i]);
			int        len = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 1;
			if (i + std::size_t(len) > s.size()) len = 1;
			uint32_t cp = len == 1 ? c : len == 2 ? (c & 0x1F) : len == 3 ? (c & 0x0F) : (c & 0x07);
			for (int k = 1; k < len; ++k) cp = (cp << 6) | (static_cast<unsigned char>(s[i + std::size_t(k)]) & 0x3F);
			i += std::size_t(len);
			return cp;
		}

		float Ascent(float px)
		{
			if (!g_latin.ok) return px * 0.8f;
			int a = 0, d = 0, g = 0;
			stbtt_GetFontVMetrics(&g_latin.info, &a, &d, &g);
			return float(a) * stbtt_ScaleForPixelHeight(&g_latin.info, px);
		}

		Rgb Mix(Rgb a, Rgb b, float t)
		{
			return { uint8_t(a.r + (b.r - a.r) * t), uint8_t(a.g + (b.g - a.g) * t), uint8_t(a.b + (b.b - a.b) * t) };
		}
	}

	void SetFontSearch(const std::vector<std::string>& a_paths)
	{
		std::lock_guard lk(g_fontLock);
		g_extra = a_paths;
	}

	bool FontsLoaded()
	{
		std::lock_guard lk(g_fontLock);
		LoadFonts();
		return g_latin.ok || g_fallback.ok;
	}

	Canvas::Canvas(int a_w, int a_h, bool a_clear)
	{
		m_img.w = std::max(1, a_w);
		m_img.h = std::max(1, a_h);
		m_img.rgba.assign(std::size_t(m_img.w) * std::size_t(m_img.h) * 4, a_clear ? 0 : 255);
	}

	void Canvas::Blend(int x, int y, Rgb c, float a)
	{
		if (x < 0 || y < 0 || x >= m_img.w || y >= m_img.h || y < m_clipY0 || y >= m_clipY1 || a <= 0.0f) return;
		auto* p = &m_img.rgba[(std::size_t(y) * std::size_t(m_img.w) + std::size_t(x)) * 4];
		if (a >= 1.0f || p[3] == 0) {
			p[0] = c.r, p[1] = c.g, p[2] = c.b;
			p[3] = uint8_t(std::lround(std::min(1.0f, a) * 255.0f));
			return;
		}
		// "over": the colour on top of what is there, which may itself be see-through
		const float da = float(p[3]) / 255.0f, oa = a + da * (1.0f - a);
		const float k = da * (1.0f - a);
		p[0] = uint8_t(std::lround((float(c.r) * a + float(p[0]) * k) / oa));
		p[1] = uint8_t(std::lround((float(c.g) * a + float(p[1]) * k) / oa));
		p[2] = uint8_t(std::lround((float(c.b) * a + float(p[2]) * k) / oa));
		p[3] = uint8_t(std::lround(oa * 255.0f));
	}

	void Canvas::FadeOut(int a_y0, int a_y1)
	{
		const int y0 = std::max(0, a_y0), y1 = std::min(m_img.h, a_y1);
		for (int y = y0; y < y1; ++y) {
			const float keep = 1.0f - float(y - a_y0 + 1) / float(a_y1 - a_y0 + 1);
			for (int x = 0; x < m_img.w; ++x) {
				auto* p = &m_img.rgba[(std::size_t(y) * std::size_t(m_img.w) + std::size_t(x)) * 4];
				p[3] = uint8_t(float(p[3]) * keep);
			}
		}
	}

	void Canvas::Clip(int a_y0, int a_y1)
	{
		m_clipY0 = std::max(0, a_y0);
		m_clipY1 = std::min(m_img.h, a_y1);
	}

	void Canvas::NoClip()
	{
		m_clipY0 = 0;
		m_clipY1 = m_img.h;
	}

	void Canvas::VGradient(int x, int y, int w, int h, Rgb a, Rgb b)
	{
		for (int j = 0; j < h; ++j) {
			const Rgb c = Mix(a, b, h > 1 ? float(j) / float(h - 1) : 0.0f);
			for (int i = 0; i < w; ++i) Blend(x + i, y + j, c, 1.0f);
		}
	}

	void Canvas::Fill(int x, int y, int w, int h, Rgb c, float a)
	{
		for (int j = std::max(y, m_clipY0); j < std::min(y + h, m_clipY1); ++j)
			for (int i = std::max(0, x); i < std::min(x + w, m_img.w); ++i) Blend(i, j, c, a);
	}

	void Canvas::Frame(int x, int y, int w, int h, int t, Rgb c, float a)
	{
		Fill(x, y, w, t, c, a);
		Fill(x, y + h - t, w, t, c, a);
		Fill(x, y + t, t, h - 2 * t, c, a);
		Fill(x + w - t, y + t, t, h - 2 * t, c, a);
	}

	void Canvas::Cover(const Image& im, int x, int y, int w, int h)
	{
		if (im.Empty() || w <= 0 || h <= 0) return;
		// scale to cover the box, centred
		const float s = std::max(float(w) / float(im.w), float(h) / float(im.h));
		const float ox = (float(im.w) * s - float(w)) / 2.0f, oy = (float(im.h) * s - float(h)) / 2.0f;
		for (int j = std::max(0, m_clipY0 - y); j < h && y + j < m_clipY1; ++j) {
			const float sy = std::clamp((float(j) + oy + 0.5f) / s - 0.5f, 0.0f, float(im.h - 1));
			const int   y0 = int(sy), y1 = std::min(im.h - 1, y0 + 1);
			const float fy = sy - float(y0);
			for (int i = 0; i < w; ++i) {
				const float sx = std::clamp((float(i) + ox + 0.5f) / s - 0.5f, 0.0f, float(im.w - 1));
				const int   x0 = int(sx), x1 = std::min(im.w - 1, x0 + 1);
				const float fx = sx - float(x0);
				auto px = [&](int xx, int yy, int c) { return float(im.rgba[(std::size_t(yy) * std::size_t(im.w) + std::size_t(xx)) * 4 + std::size_t(c)]); };
				uint8_t     out[3];
				for (int c = 0; c < 3; ++c) {
					const float top = px(x0, y0, c) * (1 - fx) + px(x1, y0, c) * fx;
					const float bot = px(x0, y1, c) * (1 - fx) + px(x1, y1, c) * fx;
					out[c] = uint8_t(std::clamp(top * (1 - fy) + bot * fy, 0.0f, 255.0f));
				}
				Blend(x + i, y + j, { out[0], out[1], out[2] }, 1.0f);
			}
		}
	}

	int Canvas::TextWidth(const std::string& s, float px) const
	{
		std::lock_guard lk(g_fontLock);
		LoadFonts();
		float w = 0;
		for (std::size_t i = 0; i < s.size();) {
			const uint32_t cp = NextCp(s, i);
			int            g = 0;
			const Face*    f = FaceFor(cp, g);
			if (!f) continue;
			int adv = 0, lsb = 0;
			stbtt_GetGlyphHMetrics(&f->info, g, &adv, &lsb);
			w += float(adv) * stbtt_ScaleForPixelHeight(&f->info, px);
		}
		return int(std::ceil(w));
	}

	int Canvas::Text(int x, int y, const std::string& s, float px, Rgb c, float alpha, bool bold)
	{
		if (bold) {
			Text(x + 1, y, s, px, c, alpha * 0.85f, false);
		}
		std::lock_guard lk(g_fontLock);
		LoadFonts();
		const float baseline = float(y) + Ascent(px);
		float       pen = float(x);
		for (std::size_t i = 0; i < s.size();) {
			const uint32_t cp = NextCp(s, i);
			int            g = 0;
			const Face*    f = FaceFor(cp, g);
			if (!f) continue;
			const float scale = stbtt_ScaleForPixelHeight(&f->info, px);
			int         adv = 0, lsb = 0;
			stbtt_GetGlyphHMetrics(&f->info, g, &adv, &lsb);
			int            bw = 0, bh = 0, bx = 0, by = 0;
			const float    shift = pen - std::floor(pen);
			unsigned char* bmp = stbtt_GetGlyphBitmapSubpixel(&f->info, scale, scale, shift, 0.0f, g, &bw, &bh, &bx, &by);
			if (bmp) {
				const int gx = int(std::floor(pen)) + bx, gy = int(std::lround(baseline)) + by;
				for (int j = 0; j < bh; ++j)
					for (int k = 0; k < bw; ++k)
						if (const unsigned char v = bmp[j * bw + k]) Blend(gx + k, gy + j, c, alpha * float(v) / 255.0f);
				stbtt_FreeBitmap(bmp, nullptr);
			}
			pen += float(adv) * scale;
		}
		return int(pen) - x;
	}

	void Canvas::TextCentered(int cx, int y, const std::string& s, float px, Rgb c, bool bold) { Text(cx - TextWidth(s, px) / 2, y, s, px, c, 1.0f, bold); }

	void Canvas::TextRight(int right, int y, const std::string& s, float px, Rgb c, bool bold) { Text(right - TextWidth(s, px), y, s, px, c, 1.0f, bold); }

	std::string Canvas::Fit(const std::string& s, float px, int maxW) const
	{
		if (TextWidth(s, px) <= maxW) return s;
		std::string cut = s;
		while (!cut.empty()) {
			// drop the last code point
			std::size_t e = cut.size() - 1;
			while (e > 0 && (static_cast<unsigned char>(cut[e]) & 0xC0) == 0x80) --e;
			cut.erase(e);
			const auto t = Trim(cut) + "\xE2\x80\xA6";
			if (TextWidth(t, px) <= maxW) return t;
		}
		return "\xE2\x80\xA6";
	}

	std::vector<std::string> Canvas::Wrap(const std::string& s, float px, int maxW, int maxLines) const
	{
		std::vector<std::string> lines;
		std::string              line;
		const auto               words = Split(Collapse(s), ' ');
		for (std::size_t i = 0; i < words.size(); ++i) {
			const auto& w = words[i];
			const auto  next = line.empty() ? w : line + " " + w;
			if (line.empty() || TextWidth(next, px) <= maxW) {
				line = next;
				continue;
			}
			lines.push_back(line);
			line = w;
			if (int(lines.size()) == maxLines - 1) {
				// the rest goes into the last line, cut to fit
				for (std::size_t k = i + 1; k < words.size(); ++k) line += " " + words[k];
				break;
			}
		}
		if (!line.empty()) lines.push_back(line);
		if (int(lines.size()) > maxLines) lines.resize(std::size_t(maxLines));
		for (auto& l : lines) l = Fit(l, px, maxW);
		return lines;
	}


	void Canvas::FillTriangle(float x0, float y0, float x1, float y1, float x2, float y2, Rgb a_c)
	{
		// coverage from 4 x 4 samples a pixel: smooth edges
		auto edge = [](float ax, float ay, float bx, float by, float px, float py) { return (bx - ax) * (py - ay) - (by - ay) * (px - ax); };
		const float area = edge(x0, y0, x1, y1, x2, y2);
		if (std::fabs(area) < 0.5f) return;
		const int left = int(std::floor(std::min({ x0, x1, x2 }))), right = int(std::ceil(std::max({ x0, x1, x2 })));
		const int top = int(std::floor(std::min({ y0, y1, y2 }))), bottom = int(std::ceil(std::max({ y0, y1, y2 })));
		for (int y = top; y <= bottom; ++y)
			for (int x = left; x <= right; ++x) {
				int in = 0;
				for (int sy = 0; sy < 4; ++sy)
					for (int sx = 0; sx < 4; ++sx) {
						const float px = float(x) + (float(sx) + 0.5f) / 4.0f, py = float(y) + (float(sy) + 0.5f) / 4.0f;
						const float w0 = edge(x1, y1, x2, y2, px, py), w1 = edge(x2, y2, x0, y0, px, py), w2 = edge(x0, y0, x1, y1, px, py);
						if (area > 0 ? (w0 >= 0 && w1 >= 0 && w2 >= 0) : (w0 <= 0 && w1 <= 0 && w2 <= 0)) ++in;
					}
				if (in) Blend(x, y, a_c, float(in) / 16.0f);
			}
	}

	void Canvas::FillCircle(int a_cx, int a_cy, float a_r, Rgb a_c, float a_alpha)
	{
		const int r = int(a_r) + 2;
		for (int y = a_cy - r; y <= a_cy + r; ++y)
			for (int x = a_cx - r; x <= a_cx + r; ++x) {
				const float d = std::sqrt(float((x - a_cx) * (x - a_cx) + (y - a_cy) * (y - a_cy)));
				const float cover = std::clamp(a_r - d + 0.5f, 0.0f, 1.0f);
				if (cover > 0.0f) Blend(x, y, a_c, cover * a_alpha);
			}
	}


	void Canvas::HGradient(int x, int y, int w, int h, Rgb a, Rgb b)
	{
		for (int i = 0; i < w; ++i) {
			const Rgb c = Mix(a, b, w > 1 ? float(i) / float(w - 1) : 0.0f);
			for (int j = std::max(y, m_clipY0); j < std::min(y + h, m_clipY1); ++j) Blend(x + i, j, c, 1.0f);
		}
	}

	int Canvas::SpacedWidth(const std::string& s, float px, float gap) const
	{
		int         w = 0, n = 0;
		std::string one;
		for (std::size_t i = 0; i < s.size();) {
			const std::size_t start = i;
			NextCp(s, i);
			w += TextWidth(s.substr(start, i - start), px);
			++n;
		}
		return w + int(gap * float(std::max(0, n - 1)));
	}

	int Canvas::Spaced(int x, int y, const std::string& s, float px, float gap, Rgb c, float alpha)
	{
		float pen = float(x);
		for (std::size_t i = 0; i < s.size();) {
			const std::size_t start = i;
			NextCp(s, i);
			const auto ch = s.substr(start, i - start);
			Text(int(std::lround(pen)), y, ch, px, c, alpha);
			pen += float(TextWidth(ch, px)) + gap;
		}
		return int(pen - gap) - x;
	}

	void Canvas::FillQuad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, Rgb c, float a)
	{
		if (a >= 0.999f) {
			FillTriangle(x0, y0, x1, y1, x2, y2, c);
			FillTriangle(x0, y0, x2, y2, x3, y3, c);
			return;
		}
		// see-through: one coverage pass, so the shared edge is not blended twice
		auto edge = [](float ax, float ay, float bx, float by, float px, float py) { return (bx - ax) * (py - ay) - (by - ay) * (px - ax); };
		const float xs[4] = { x0, x1, x2, x3 }, ys[4] = { y0, y1, y2, y3 };
		const int   left = int(std::floor(std::min({ x0, x1, x2, x3 }))), right = int(std::ceil(std::max({ x0, x1, x2, x3 })));
		const int   top = int(std::floor(std::min({ y0, y1, y2, y3 }))), bottom = int(std::ceil(std::max({ y0, y1, y2, y3 })));
		const float sign = edge(x0, y0, x1, y1, x2, y2) >= 0 ? 1.0f : -1.0f;
		for (int y = std::max(top, m_clipY0); y <= bottom && y < m_clipY1; ++y)
			for (int x = std::max(0, left); x <= right && x < m_img.w; ++x) {
				int in = 0;
				for (int sy = 0; sy < 4; ++sy)
					for (int sx = 0; sx < 4; ++sx) {
						const float px = float(x) + (float(sx) + 0.5f) / 4.0f, py = float(y) + (float(sy) + 0.5f) / 4.0f;
						bool        inside = true;
						for (int k = 0; k < 4 && inside; ++k) inside = sign * edge(xs[k], ys[k], xs[(k + 1) % 4], ys[(k + 1) % 4], px, py) >= 0;
						in += inside ? 1 : 0;
					}
				if (in) Blend(x, y, c, a * float(in) / 16.0f);
			}
	}

	void Canvas::Line(float x0, float y0, float x1, float y1, float wdt, Rgb c, float a)
	{
		const float dx = x1 - x0, dy = y1 - y0, len2 = dx * dx + dy * dy;
		const float r = wdt / 2.0f;
		const int   left = int(std::floor(std::min(x0, x1) - r - 1)), right = int(std::ceil(std::max(x0, x1) + r + 1));
		const int   top = int(std::floor(std::min(y0, y1) - r - 1)), bottom = int(std::ceil(std::max(y0, y1) + r + 1));
		for (int y = std::max(top, m_clipY0); y <= bottom && y < m_clipY1; ++y)
			for (int x = std::max(0, left); x <= right && x < m_img.w; ++x) {
				const float px = float(x) + 0.5f, py = float(y) + 0.5f;
				float       t = len2 > 0 ? ((px - x0) * dx + (py - y0) * dy) / len2 : 0.0f;
				t = std::clamp(t, 0.0f, 1.0f);
				const float qx = x0 + t * dx - px, qy = y0 + t * dy - py;
				const float d = std::sqrt(qx * qx + qy * qy);
				const float cover = std::clamp(r - d + 0.5f, 0.0f, 1.0f);
				if (cover > 0.0f) Blend(x, y, c, a * cover);
			}
	}

	void Canvas::AreaUnder(const std::vector<std::pair<float, float>>& pts, int bottom, Rgb c, float a)
	{
		if (pts.size() < 2) return;
		const int x0 = int(std::ceil(pts.front().first)), x1 = int(std::floor(pts.back().first));
		std::size_t k = 0;
		for (int x = std::max(0, x0); x <= x1 && x < m_img.w; ++x) {
			const float fx = float(x);
			while (k + 2 < pts.size() && pts[k + 1].first < fx) ++k;
			const auto& [ax, ay] = pts[k];
			const auto& [bx, by] = pts[k + 1];
			const float t = bx > ax ? std::clamp((fx - ax) / (bx - ax), 0.0f, 1.0f) : 0.0f;
			const float yy = ay + (by - ay) * t;
			const int   top = int(std::ceil(yy));
			for (int y = std::max(top, m_clipY0); y < bottom && y < m_clipY1; ++y) Blend(x, y, c, a);
		}
	}

	void Canvas::Picture(const Image& im, int x, int y, int w, int h, Blending mix, float a)
	{
		if (im.Empty() || w <= 0 || h <= 0) return;
		const float sx = float(im.w) / float(w), sy = float(im.h) / float(h);
		for (int j = 0; j < h; ++j) {
			const int py = y + j;
			if (py < 0 || py >= m_img.h) continue;
			const float fy0 = float(j) * sy, fy1 = std::max(fy0 + 1e-3f, float(j + 1) * sy);
			for (int i = 0; i < w; ++i) {
				const int px = x + i;
				if (px < 0 || px >= m_img.w) continue;
				// area average with the colours weighted by their cover (no dark fringes from see-through pixels)
				const float fx0 = float(i) * sx, fx1 = std::max(fx0 + 1e-3f, float(i + 1) * sx);
				float       r = 0, g = 0, b = 0, cov = 0, area = 0;
				for (int yy = int(fy0); yy < std::min(im.h, int(std::ceil(fy1))); ++yy) {
					const float wy = std::min(fy1, float(yy + 1)) - std::max(fy0, float(yy));
					for (int xx = int(fx0); xx < std::min(im.w, int(std::ceil(fx1))); ++xx) {
						const float    wx = std::min(fx1, float(xx + 1)) - std::max(fx0, float(xx));
						const uint8_t* s = &im.rgba[(std::size_t(yy) * std::size_t(im.w) + std::size_t(xx)) * 4];
						const float    k = wx * wy * float(s[3]) / 255.0f;
						r += float(s[0]) * k, g += float(s[1]) * k, b += float(s[2]) * k, cov += k;
						area += wx * wy;
					}
				}
				if (area <= 0 || cov <= 0) continue;
				Rgb c{ uint8_t(std::lround(r / cov)), uint8_t(std::lround(g / cov)), uint8_t(std::lround(b / cov)) };
				const uint8_t* d = &m_img.rgba[(std::size_t(py) * std::size_t(m_img.w) + std::size_t(px)) * 4];
				if (mix == kMultiply) c = { uint8_t(int(d[0]) * c.r / 255), uint8_t(int(d[1]) * c.g / 255), uint8_t(int(d[2]) * c.b / 255) };
				else if (mix == kScreen)
					c = { uint8_t(255 - (255 - int(d[0])) * (255 - c.r) / 255), uint8_t(255 - (255 - int(d[1])) * (255 - c.g) / 255),
						uint8_t(255 - (255 - int(d[2])) * (255 - c.b) / 255) };
				Blend(px, py, c, a * cov / area);
			}
		}
	}

	void Canvas::Mask(const uint8_t* m, int mw, int mh, int x, int y, int w, int h, Rgb c, float a)
	{
		if (!m || mw <= 0 || mh <= 0 || w <= 0 || h <= 0) return;
		const float sx = float(mw) / float(w), sy = float(mh) / float(h);
		for (int j = 0; j < h; ++j) {
			const float fy0 = float(j) * sy, fy1 = float(j + 1) * sy;
			for (int i = 0; i < w; ++i) {
				// area average over the source pixels this one covers (the mask is larger than drawn)
				const float fx0 = float(i) * sx, fx1 = float(i + 1) * sx;
				float       sum = 0, area = 0;
				for (int yy = int(fy0); yy < std::min(mh, int(std::ceil(fy1))); ++yy) {
					const float wy = std::min(fy1, float(yy + 1)) - std::max(fy0, float(yy));
					for (int xx = int(fx0); xx < std::min(mw, int(std::ceil(fx1))); ++xx) {
						const float wx = std::min(fx1, float(xx + 1)) - std::max(fx0, float(xx));
						sum += float(m[std::size_t(yy) * std::size_t(mw) + std::size_t(xx)]) * wx * wy;
						area += wx * wy;
					}
				}
				if (area > 0 && sum > 0) Blend(x + i, y + j, c, a * sum / area / 255.0f);
			}
		}
	}
}
