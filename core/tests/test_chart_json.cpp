#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "ddr/chart.hpp"

TEST_CASE("chart_json stub returns errors and empty values") {
  const ddr::Result<ddr::Chart, ddr::ChartError> parsed = ddr::parseChart("{}");
  REQUIRE_FALSE(parsed.hasValue());
  REQUIRE(parsed.error() != nullptr);
  CHECK(ddr::serializeChart(ddr::Chart{}).empty());
  const ddr::Result<ddr::Chart, ddr::ChartError> loaded = ddr::loadChartFile("missing.ddrchart");
  REQUIRE_FALSE(loaded.hasValue());
  const ddr::Result<bool, ddr::ChartError> saved = ddr::saveChartFile("missing.ddrchart", ddr::Chart{});
  REQUIRE_FALSE(saved.hasValue());
}
