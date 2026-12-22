"""Turns the coloured company logos in tools/brand-color/*.png into src/core/brand_color_data.h: each one cut to
its marks and kept as PNG bytes (decoded by stb_image when first shown).

    <Name>.png    for both looks
    <Name>_b.png  for the standard (light) look only
    <Name>_w.png  for the dark look only

A logo belongs to the company whose name starts with <Name> (letters and digits only, any case).

    python tools/make_brand_color.py
"""
import io
import pathlib
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = ROOT / "tools" / "brand-color"


def cut(path, look):
    im = Image.open(path).convert("RGBA")
    px = im.tobytes()
    seen = Image.frombytes("L", im.size, bytes(255 if px[i + 3] > 8 else 0 for i in range(0, len(px), 4)))
    box = seen.getbbox() or (0, 0, 1, 1)
    # a logo on an opaque white sheet, or one for the standard look (white vanishes there): cut to what is not white
    corner = im.getpixel((0, 0))
    if look == 1 or (corner[3] > 200 and min(corner[:3]) >= 245):
        ink = Image.frombytes("L", im.size, bytes(
            255 if px[i + 3] > 8 and min(px[i], px[i + 1], px[i + 2]) < 245 else 0 for i in range(0, len(px), 4)))
        box = ink.getbbox() or box
    # one clear pixel around, so the edges stay smooth when scaled
    x0, y0, x1, y1 = box
    cut = Image.new("RGBA", (x1 - x0 + 2, y1 - y0 + 2), (255, 255, 255, 0))
    cut.paste(im.crop(box), (1, 1))
    out = io.BytesIO()
    cut.save(out, "PNG", optimize=True)
    return out.getvalue()


arrays, table = [], []
for k, path in enumerate(sorted(SRC.glob("*.png"))):
    stem, look = path.stem, 0
    if stem.endswith("_b"):
        stem, look = stem[:-2], 1
    elif stem.endswith("_w"):
        stem, look = stem[:-2], 2
    data = cut(path, look)
    body = "\n".join("\t\t" + ", ".join(str(x) for x in data[j:j + 32]) + "," for j in range(0, len(data), 32))
    arrays.append(f"\tinline constexpr unsigned char kBrandPng{k}[] = {{\n{body}\n\t}};")
    table.append(f'\t\t{{ "{stem}", {look}, kBrandPng{k}, sizeof(kBrandPng{k}) }},')

out = f"""// Coloured company logos, cut to their marks, as PNG bytes.
// Made by tools/make_brand_color.py from tools/brand-color/*.png; do not edit.
#pragma once

#include <cstddef>

namespace Mammon
{{
{chr(10).join(arrays)}

	struct BrandPng
	{{
		const char*          name;
		int                  look;  // 0 both, 1 standard (light) only, 2 dark only
		const unsigned char* png;
		std::size_t          size;
	}};

	inline constexpr BrandPng kBrandPngs[] = {{
{chr(10).join(table)}
	}};
}}
"""
(ROOT / "src" / "core" / "brand_color_data.h").write_text(out)
print(len(table), "logos,", len(out) // 1024, "KiB")
