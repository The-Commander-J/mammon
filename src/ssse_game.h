// The Settled Systems Stock Exchange market, if that mod is in the game (nullptr otherwise).
#pragma once

#include "core/ssse.h"

#include <memory>

std::unique_ptr<Mammon::Market> MakeSsseMarket();
