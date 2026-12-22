// Company logos in colour (brand_color_data.h), decoded on first use.
#pragma once

#include "core/image.h"

#include <string>
#include <string_view>

namespace Mammon
{
	// a company name reduced to lower-case letters and digits, for matching logos to names
	std::string BrandKey(std::string_view a_name);

	// the coloured logo for this company in this look, or nullptr when there is none
	const Image* BrandColor(const std::string& a_company, bool a_dark);
}
