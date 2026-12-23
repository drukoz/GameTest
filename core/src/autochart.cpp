#include "ddr/analysis.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <random>
#include <utility>
#include <vector>

namespace ddr {
namespace {

struct Rules {
  double snap;
  std::size_t maxPerFourBeats;
  double minSameLaneGap;
  bool jumpsAllowed;
  std::size_t maxJumpsPerFourBeats;
  std::uint8_t meter;
};

Rules rulesFor(Difficulty difficulty) {
  switch (difficulty) {
    case Difficulty::Beginner:
      return Rules{1.0, 2U, 2.0, false, 0U, 2U};
    case Difficulty::Easy:
      return Rules{0.5, 4U, 1.0, false, 0U, 4U};
    case Difficulty::Medium:
      return Rules{0.5, 6U, 0.5, false, 0U, 7U};
    case Difficulty::Hard:
      return Rules{0.25, 10U, 0.5, true, 1U, 10U};
    case Difficulty::Expert:
      return Rules{0.25, 16U, 0.25, true, 2U, 13U};
  }
  return Rules{0.5, 6U, 0.5, false, 0U, 7U};
}

std::size_t strengthRank(double beat) {
  const double fraction = beat - std::floor(beat);
  if (fraction < 1e-9 || fraction > 1.0 - 1e-9) {
    return 0U;
  }
  if (std::abs(fraction - 0.5) < 1e-9) {
    return 1U;
  }
  return 2U;
}

bool isWholeBeat(double beat) { return std::abs(beat - std::round(beat)) < 1e-9; }

std::size_t windowIndex(double beat) {
  return static_cast<std::size_t>(std::floor(beat / 4.0));
}

constexpr std::array<Lane, kLaneCount> kLanes{Lane::Left, Lane::Down, Lane::Up, Lane::Right};

std::size_t pickIndex(std::mt19937& rng, std::size_t n) {
  if (n == 0U) {
    return 0U;
  }
  const std::uint64_t range = static_cast<std::uint64_t>(std::mt19937::max()) + 1U;
  const std::uint64_t limit = range - (range % static_cast<std::uint64_t>(n));
  for (;;) {
    const std::uint32_t value = static_cast<std::uint32_t>(rng());
    if (static_cast<std::uint64_t>(value) < limit) {
      return static_cast<std::size_t>(value) % n;
    }
  }
}

}  // namespace

Chart generateChart(std::span<const Milliseconds> onsets, const TempoEstimate& tempo,
                    const AutoChartOptions& options) {
  const Rules rules = rulesFor(options.difficulty);
  double bpm = tempo.bpm;
  if (!(bpm > 0.0) || !std::isfinite(bpm)) {
    bpm = 120.0;
  }

  Chart chart;
  chart.title = options.title;
  chart.artist = options.artist;
  chart.audioFile = options.audioFile;
  chart.offset = tempo.firstBeat;
  chart.difficulty = options.difficulty;
  chart.meter = rules.meter;
  chart.bpms = std::vector<BpmSegment>{{0.0, bpm}};

  const TimingMap timingMap(std::vector<BpmSegment>{{0.0, bpm}}, tempo.firstBeat);

  std::vector<double> quantized;
  quantized.reserve(onsets.size());
  for (const Milliseconds onset : onsets) {
    const double quantizedBeat = std::round(timingMap.beatAt(onset) / rules.snap) * rules.snap;
    if (quantizedBeat < -1e-9) {
      continue;
    }
    quantized.push_back(quantizedBeat < 0.0 ? 0.0 : quantizedBeat);
  }
  std::sort(quantized.begin(), quantized.end());
  quantized.erase(std::unique(quantized.begin(), quantized.end()), quantized.end());

  std::map<std::size_t, std::vector<double>> groups;
  for (const double beat : quantized) {
    groups[windowIndex(beat)].push_back(beat);
  }
  std::vector<double> kept;
  kept.reserve(quantized.size());
  for (const auto& [window, beats] : groups) {
    (void)window;
    if (beats.size() <= rules.maxPerFourBeats) {
      kept.insert(kept.end(), beats.begin(), beats.end());
      continue;
    }
    std::vector<double> ranked = beats;
    std::sort(ranked.begin(), ranked.end(), [](double left, double right) {
      const std::size_t leftRank = strengthRank(left);
      const std::size_t rightRank = strengthRank(right);
      if (leftRank != rightRank) {
        return leftRank < rightRank;
      }
      return left < right;
    });
    ranked.resize(rules.maxPerFourBeats);
    std::sort(ranked.begin(), ranked.end());
    kept.insert(kept.end(), ranked.begin(), ranked.end());
  }

  std::map<std::size_t, std::size_t> positionsPerWindow;
  for (const double beat : kept) {
    ++positionsPerWindow[windowIndex(beat)];
  }

  std::mt19937 rng(options.seed);
  std::array<std::optional<double>, kLaneCount> lastBeatByLane{};
  std::optional<Lane> previousLane;
  std::optional<std::size_t> activeWindow;
  std::size_t notesInWindow = 0;
  std::size_t jumpsInWindow = 0;
  const bool noCrossover = options.difficulty == Difficulty::Beginner || options.difficulty == Difficulty::Easy;

  for (const double beat : kept) {
    const std::size_t window = windowIndex(beat);
    if (!activeWindow.has_value() || *activeWindow != window) {
      activeWindow = window;
      const auto found = positionsPerWindow.find(window);
      notesInWindow = found == positionsPerWindow.end() ? 0U : found->second;
      jumpsInWindow = 0U;
    }

    std::vector<std::size_t> candidates;
    for (std::size_t laneIndex = 0; laneIndex < kLaneCount; ++laneIndex) {
      const std::optional<double>& lastBeat = lastBeatByLane[laneIndex];
      if (lastBeat.has_value() && beat - *lastBeat < rules.minSameLaneGap - 1e-9) {
        continue;
      }
      candidates.push_back(laneIndex);
    }
    if (candidates.empty()) {
      for (std::size_t laneIndex = 0; laneIndex < kLaneCount; ++laneIndex) {
        candidates.push_back(laneIndex);
      }
    }

    if (noCrossover && previousLane.has_value()) {
      std::vector<std::size_t> filtered;
      for (const std::size_t laneIndex : candidates) {
        if (*previousLane == Lane::Left && laneIndex == static_cast<std::size_t>(Lane::Right)) {
          continue;
        }
        if (*previousLane == Lane::Right && laneIndex == static_cast<std::size_t>(Lane::Left)) {
          continue;
        }
        filtered.push_back(laneIndex);
      }
      if (!filtered.empty()) {
        candidates = std::move(filtered);
      }
    }

    const bool jumpEligible = rules.jumpsAllowed && jumpsInWindow < rules.maxJumpsPerFourBeats &&
                              notesInWindow < rules.maxPerFourBeats && candidates.size() >= 2U &&
                              (options.difficulty != Difficulty::Hard || isWholeBeat(beat));
    if (jumpEligible) {
      const std::size_t first = candidates[pickIndex(rng, candidates.size())];
      std::vector<std::size_t> remaining;
      remaining.reserve(candidates.size() - 1U);
      for (const std::size_t candidate : candidates) {
        if (candidate != first) {
          remaining.push_back(candidate);
        }
      }
      const std::size_t second = remaining[pickIndex(rng, remaining.size())];
      std::array<std::size_t, 2> lanes{first, second};
      std::sort(lanes.begin(), lanes.end());
      for (const std::size_t laneIndex : lanes) {
        const Lane lane = kLanes[laneIndex];
        chart.notes.push_back(Note{beat, lane, NoteKind::Tap, 0.0});
        lastBeatByLane[laneIndex] = beat;
        previousLane = lane;
      }
      ++notesInWindow;
      ++jumpsInWindow;
      continue;
    }

    const std::size_t laneIndex = candidates[pickIndex(rng, candidates.size())];
    const Lane lane = kLanes[laneIndex];
    chart.notes.push_back(Note{beat, lane, NoteKind::Tap, 0.0});
    lastBeatByLane[laneIndex] = beat;
    previousLane = lane;
  }

  return chart;
}

}  // namespace ddr
