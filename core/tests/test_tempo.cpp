#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "ddr/analysis.hpp"

TEST_CASE("tempo stub returns empty results") {
  CHECK(ddr::detectOnsets(ddr::PcmBuffer{}).empty());
  CHECK_FALSE(ddr::estimateTempo(ddr::PcmBuffer{}).has_value());
}
