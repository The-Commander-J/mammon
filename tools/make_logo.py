"""Turns tools/galbank-wordmark.png (light letters on green) into src/core/logo_data.h: a coverage mask, run-length coded.

    python tools/make_logo.py
"""
import pathlib
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parent.parent
W, H = 600, 96

im = Image.open(ROOT / "tools" / "galbank-wordmark.png").convert("RGB")
# coverage from the red channel: the letters are near white (235), the background green has no red
mask = im.getchannel("R").point(lambda v: max(0, min(255, round(v * 255 / 235))))
mask = mask.resize((W, H), Image.LANCZOS)
data = list(mask.getdata())

# runs: (value, length) with length 1..255
runs = []
i = 0
while i < len(data):
    v = data[i]
    n = 1
    while i + n < len(data) and data[i + n] == v and n < 255:
        n += 1
    runs.append((v, n))
    i += n

lines = []
flat = [x for r in runs for x in r]
for k in range(0, len(flat), 24):
    lines.append("\t\t" + ", ".join(str(x) for x in flat[k:k + 24]) + ",")

out = f"""// The GalBank wordmark as a coverage mask ({W} x {H}), run-length coded as (value, count) pairs.
// Made by tools/make_logo.py from tools/galbank-wordmark.png; do not edit.
#pragma once

#include <cstdint>

namespace Mammon
{{
	inline constexpr int kLogoW = {W}, kLogoH = {H};
	inline constexpr uint8_t kLogoRuns[] = {{
{chr(10).join(lines)}
	}};
}}
"""
(ROOT / "src" / "core" / "logo_data.h").write_text(out)
print(len(runs), "runs")
