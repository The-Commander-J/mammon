#include "core/brand.h"

#include "core/brand_color_data.h"

#include <cctype>
#include <iterator>
#include <map>
#include <mutex>
#include <utility>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#if __has_include(<stb_image.h>)
#	include <stb_image.h>
#else
#	include <stb/stb_image.h>
#endif

namespace Mammon
{
	std::string BrandKey(std::string_view a_name)
	{
		std::string k;
		for (const char ch : a_name)
			if (std::isalnum(static_cast<unsigned char>(ch))) k += char(std::tolower(static_cast<unsigned char>(ch)));
		return k;
	}

	const Image* BrandColor(const std::string& a_company, bool a_dark)
	{
		static std::mutex                                 lock;
		static std::map<std::pair<std::string, bool>, int> found;
		static std::map<int, Image>                       pictures;
		const std::scoped_lock                            guard(lock);

		const std::string name = BrandKey(a_company);
		auto              it = found.find({ name, a_dark });
		if (it == found.end()) {
			// the longest logo name the company name starts with; a logo made for this look wins over one for both
			int         best = -1;
			std::size_t bestLen = 0;
			int         bestLook = -1;
			for (std::size_t i = 0; i < std::size(kBrandPngs); ++i) {
				const auto& b = kBrandPngs[i];
				if (b.look == (a_dark ? 1 : 2)) continue;
				const std::string k = BrandKey(b.name);
				if (k.empty() || !name.starts_with(k)) continue;
				if (k.size() > bestLen || (k.size() == bestLen && b.look > bestLook)) best = int(i), bestLen = k.size(), bestLook = b.look;
			}
			it = found.emplace(std::pair{ name, a_dark }, best).first;
		}
		if (it->second < 0) return nullptr;
		auto pic = pictures.find(it->second);
		if (pic == pictures.end()) {
			const auto& b = kBrandPngs[std::size_t(it->second)];
			Image       im;
			int         n = 0;
			if (unsigned char* px = stbi_load_from_memory(b.png, int(b.size), &im.w, &im.h, &n, 4)) {
				im.rgba.assign(px, px + std::size_t(im.w) * std::size_t(im.h) * 4);
				stbi_image_free(px);
			} else {
				im = {};
			}
			pic = pictures.emplace(it->second, std::move(im)).first;
		}
		return pic->second.Empty() ? nullptr : &pic->second;
	}
}
