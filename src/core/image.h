// An RGBA picture: what the app draws and hands to the phone (SetImage).
#pragma once

#include <cstdint>
#include <vector>

namespace Mammon
{
	struct Image
	{
		int                  w = 0, h = 0;
		std::vector<uint8_t> rgba;  // w * h * 4, rows top to bottom

		bool Empty() const { return w <= 0 || h <= 0; }
	};
}
