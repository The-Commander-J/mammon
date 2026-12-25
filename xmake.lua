-- Mammon: a stock exchange app for StarPhone Pro Max (Starfield), as an SFSE plugin built on CommonLibSF
includes("lib/commonlibsf")

set_project("Mammon")
set_version("0.6.0")
set_languages("c++23")
set_warnings("allextra")

add_rules("mode.debug", "mode.releasedbg")

add_requires("stb")  -- stb_truetype: text; stb_image: coloured logos; stb_image_write: pictures of the screens in the test

-- the app core: market, texts, drawing (no game headers; also used by the test)
local core_files = { "src/core/util.cpp", "src/core/canvas.cpp", "src/core/market.cpp", "src/core/text.cpp",
                     "src/core/app.cpp", "src/core/view.cpp", "src/core/ssse.cpp",
                     "src/core/brand.cpp", "src/core/ledger.cpp" }

target("Mammon")
    add_rules("commonlibsf.plugin", {
        name = "Mammon",
        author = "The-Commander-J",
        description = "Stock exchange app for StarPhone Pro Max"
    })
    add_files("src/plugin.cpp", "src/ssse_game.cpp", core_files)
    add_includedirs("src", "include")
    add_packages("stb")
    add_cxflags("/utf-8")

-- MammonTest: drives the app through a fake phone and writes a picture of every screen
--   xmake run MammonTest <scratch folder> [font.ttf ...]
target("MammonTest")
    set_kind("binary")
    set_default(false)
    add_files("test/mammon_test.cpp", core_files)
    add_includedirs("src")
    add_packages("stb")
    add_cxflags("/utf-8")
