#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <vector>

#include "ddr/analysis.hpp"

TEST_CASE("autochart stub returns an empty chart") {
  const std::vector<ddr::Milliseconds> onsets;
  const ddr::Chart chart = ddr::generateChart(onsets, ddr::TempoEstimate{}, ddr::AutoChartOptions{});
  CHECK(chart.notes.empty());
  CHECK(chart.bpms.empty());
}
