#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <vector>
#include "ddr/audio.hpp"
#include "ddr/chart.hpp"
namespace ddr {
struct TempoEstimate { double bpm{120.0}; Milliseconds firstBeat{}; double confidence{0.0}; };
[[nodiscard]] std::vector<Milliseconds> detectOnsets(const PcmBuffer& pcm);
[[nodiscard]] std::optional<TempoEstimate> estimateTempo(const PcmBuffer& pcm);

struct AutoChartOptions {
  Difficulty difficulty{Difficulty::Medium};
  std::uint32_t seed{1};
  std::string title, artist, audioFile;
};
[[nodiscard]] Chart generateChart(std::span<const Milliseconds> onsets, const TempoEstimate& tempo, const AutoChartOptions& options);
}  // namespace ddr
