#include "ddr/chart.hpp"

namespace ddr {

Result<Chart, ChartError> parseChart(std::string_view) {
  return Result<Chart, ChartError>::err(ChartError{ChartErrorCode::InvalidJson, "chart parsing unavailable"});
}

std::string serializeChart(const Chart&) { return std::string{}; }

Result<Chart, ChartError> loadChartFile(const std::filesystem::path&) {
  return Result<Chart, ChartError>::err(ChartError{ChartErrorCode::Io, "chart file loading unavailable"});
}

Result<bool, ChartError> saveChartFile(const std::filesystem::path&, const Chart&) {
  return Result<bool, ChartError>::err(ChartError{ChartErrorCode::Io, "chart file saving unavailable"});
}

}  // namespace ddr
