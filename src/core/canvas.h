// Drawing: an RGBA canvas, text through stb_truetype (the phone's own Windows fonts), lines and areas for charts.
// The phone shows the result as a canvas page (StarPhoneAPI.h, Page { "canvas": ... }).
#pragma once

#include "core/image.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace Mammon
{
	struct Rgb
	{
		uint8_t r = 0, g = 0, b = 0;
	};

	constexpr Rgb Hex(uint32_t a_rgb) { return { uint8_t(a_rgb >> 16), uint8_t(a_rgb >> 8), uint8_t(a_rgb) }; }

	// fonts are loaded once (thread-safe); text is skipped when none is found
	// a_paths: more fonts to try before the Windows fonts (the tests pass Linux fonts)
	void SetFontSearch(const std::vector<std::string>& a_paths);
	bool FontsLoaded();

	class Canvas
	{
	public:
		// a_clear: start see-through (alpha 0) instead of opaque white
		Canvas(int a_w, int a_h, bool a_clear = false);

		int          W() const { return m_img.w; }
		int          H() const { return m_img.h; }
		const Image& Pixels() const { return m_img; }
		Image&&      Take() { return std::move(m_img); }

		// later drawing only touches rows a_y0 .. a_y1 - 1
		void Clip(int a_y0, int a_y1);
		void NoClip();

		void VGradient(int x, int y, int w, int h, Rgb a_top, Rgb a_bottom);
		void HGradient(int x, int y, int w, int h, Rgb a_left, Rgb a_right);
		void Fill(int x, int y, int w, int h, Rgb a_c, float a_alpha = 1.0f);
		void Frame(int x, int y, int w, int h, int a_thick, Rgb a_c, float a_alpha = 1.0f);
		void Cover(const Image& a_im, int x, int y, int w, int h);

		// UTF-8 text at baseline-independent top a_y; returns the width drawn. a_bold: drawn twice, a pixel apart
		int  Text(int x, int y, const std::string& a_utf8, float a_px, Rgb a_c, float a_alpha = 1.0f, bool a_bold = false);
		int  TextWidth(const std::string& a_utf8, float a_px) const;
		void TextCentered(int a_cx, int y, const std::string& a_utf8, float a_px, Rgb a_c, bool a_bold = false);
		void TextRight(int a_right, int y, const std::string& a_utf8, float a_px, Rgb a_c, bool a_bold = false);
		// text with extra space between the letters (small capitals in the GalBank look)
		int  Spaced(int x, int y, const std::string& a_utf8, float a_px, float a_gap, Rgb a_c, float a_alpha = 1.0f);
		int  SpacedWidth(const std::string& a_utf8, float a_px, float a_gap) const;
		// the text cut with "…" to fit a_maxW
		std::string Fit(const std::string& a_utf8, float a_px, int a_maxW) const;
		// word-wrapped lines (at most a_maxLines, the last one cut with "…")
		std::vector<std::string> Wrap(const std::string& a_utf8, float a_px, int a_maxW, int a_maxLines) const;

		void FadeOut(int a_y0, int a_y1);
		void FillTriangle(float x0, float y0, float x1, float y1, float x2, float y2, Rgb a_c);
		void FillCircle(int a_cx, int a_cy, float a_r, Rgb a_c, float a_alpha = 1.0f);
		// a quadrilateral (two triangles), e.g. a slanted tab or a diagonal stripe
		void FillQuad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, Rgb a_c, float a_alpha = 1.0f);
		// a line a_width pixels thick with smooth edges
		void Line(float x0, float y0, float x1, float y1, float a_width, Rgb a_c, float a_alpha = 1.0f);
		// the area under a polyline down to a_bottom (points with rising x)
		void AreaUnder(const std::vector<std::pair<float, float>>& a_pts, int a_bottom, Rgb a_c, float a_alpha);
		// a coverage mask (one byte a pixel, a_mw x a_mh) scaled to a_w x a_h at x, y in colour a_c
		void Mask(const uint8_t* a_mask, int a_mw, int a_mh, int x, int y, int a_w, int a_h, Rgb a_c, float a_alpha = 1.0f);
		// how a picture meets what is below: laid on, multiplied (white vanishes) or screened (black vanishes)
		enum Blending { kNormal, kMultiply, kScreen };
		// a picture scaled to a_w x a_h at x, y
		void Picture(const Image& a_im, int x, int y, int a_w, int a_h, Blending a_mix, float a_alpha = 1.0f);

	private:
		void Blend(int x, int y, Rgb c, float a);

		Image m_img;
		int   m_clipY0 = 0, m_clipY1 = 1 << 30;
	};
}
