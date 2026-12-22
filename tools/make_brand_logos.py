"""Turns the company logos (and <Name>_w.png: light marks, for the dark look only) in tools/brand-logos/*.png (dark marks on white or transparent) into
src/core/brand_logos.h: one ink mask per company, run-length coded.

The mask is what a "multiply" blend leaves: white (and transparent) adds nothing, black is full ink,
greys darken in between. So white boxes and light fringes in a picture vanish on any background.

    python tools/make_brand_logos.py
"""
import pathlib
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = ROOT / "tools" / "brand-logos"
W, H = 131, 81
FLOOR = 10  # anything this close to white counts as white (clears faint smudges around the marks)


def mask_of(path, light_marks=False):
    im = Image.open(path).convert("RGBA")
    if im.size != (W, H):
        im.thumbnail((W, H), Image.LANCZOS)
        canvas = Image.new("RGBA", (W, H), (255, 255, 255, 0))
        canvas.paste(im, ((W - im.width) // 2, (H - im.height) // 2))
        im = canvas
    out = []
    px = im.tobytes()
    for i in range(0, len(px), 4):
        r, g, b, a = px[i], px[i + 1], px[i + 2], px[i + 3]
        lum = (299 * r + 587 * g + 114 * b) // 1000
        ink = lum if light_marks else 255 - lum  # <Name>_w.png: light marks for the dark look
        d = max(0, ink - FLOOR) * 255 // (255 - FLOOR)
        out.append(d * a // 255)
    # cut away the empty margins, so every logo can be drawn as large as its own marks allow
    rows = [y for y in range(H) if max(out[y * W:(y + 1) * W]) > 8]
    cols = [x for x in range(W) if max(out[x::W]) > 8]
    if not rows:
        return 1, 1, [0]
    x0, x1, y0, y1 = cols[0], cols[-1] + 1, rows[0], rows[-1] + 1
    return x1 - x0, y1 - y0, [out[y * W + x] for y in range(y0, y1) for x in range(x0, x1)]


def runs_of(data):
    flat, i = [], 0
    while i < len(data):
        v, n = data[i], 1
        while i + n < len(data) and data[i + n] == v and n < 255:
            n += 1
        flat += [v, n]
        i += n
    return flat


arrays, table = [], []
for k, path in enumerate(sorted(SRC.glob("*.png"))):
    stem, look = path.stem, 0
    if stem.endswith("_w"):
        stem, look = stem[:-2], 2
    w, h, data = mask_of(path, look == 2)
    flat = runs_of(data)
    body = "\n".join("\t\t" + ", ".join(str(x) for x in flat[j:j + 24]) + "," for j in range(0, len(flat), 24))
    arrays.append(f"\tinline constexpr uint8_t kBrandRuns{k}[] = {{\n{body}\n\t}};")
    table.append(f'\t\t{{ "{stem}", {look}, {w}, {h}, kBrandRuns{k}, sizeof(kBrandRuns{k}) }},')

out = f"""// Company logos as ink masks, cut to their marks, run-length coded as (value, count) pairs.
// Made by tools/make_brand_logos.py from tools/brand-logos/*.png; do not edit.
// A logo belongs to the company whose name starts with the logo's name (letters and digits only, any case).
#pragma once

#include <cstddef>
#include <cstdint>

namespace Mammon
{{
{chr(10).join(arrays)}

	struct BrandLogo
	{{
		const char*    name;
		int            look;  // 0 both looks, 2 the dark look only (<Name>_w.png: light marks on clear)
		int            w, h;
		const uint8_t* runs;
		std::size_t    size;
	}};

	inline constexpr BrandLogo kBrandLogos[] = {{
{chr(10).join(table)}
	}};
}}
"""
(ROOT / "src" / "core" / "brand_logos.h").write_text(out)
print(len(table), "logos,", len(out) // 1024, "KiB")
