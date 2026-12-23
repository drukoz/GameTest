#include "ddr/analysis.hpp"

namespace ddr {

std::vector<Milliseconds> detectOnsets(const PcmBuffer&) { return std::vector<Milliseconds>{}; }

std::optional<TempoEstimate> estimateTempo(const PcmBuffer&) { return std::nullopt; }

}  // namespace ddr
