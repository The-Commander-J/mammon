# Mammon

A stock exchange app for [StarPhone Pro Max](https://www.nexusmods.com/starfield/mods/18959) in the GalBank look.
Work in progress: for now it runs on a demo market with play money (no real credits).

Eine Börsen-App für StarPhone Pro Max im GalBank-Stil. In Arbeit: Bis auf Weiteres läuft sie mit einem Demo-Markt und
Spielgeld (keine echten Credits).

## Features

- Board: sectors as tabs, a list with small price curves, detail with chart (day / week / month)
- Order window: buy, sell, watch; amount with ← →, +1 / +10 / +100 / Max, 2 % fee shown
- Portfolio with value, today's change, overall profit and a sector bar
- Trading hours 09:00–17:00 UT on the game clock; outside them prices stand still and only the watchlist works
- Options: Standard (light) or Dark Mode, German / English / automatic, start page, chart range, news ticker,
  home screen line, reset of the demo portfolio
- Fits every screen size of the phone (landscape: list + detail side by side; portrait: detail as its own page)

## Build

SFSE plugin on CommonLibSF, built with xmake and MSVC (see `.github/workflows/build.yml`). The app core in
`src/core` has no game headers; `MammonTest` drives it through a fake phone and writes a picture of every screen.

```
git submodule update --init --recursive
xmake config -y --mode=releasedbg --toolchain=msvc
xmake build Mammon
```

Install: `Data\SFSE\Plugins\Mammon.dll`, next to StarPhone Pro Max.
