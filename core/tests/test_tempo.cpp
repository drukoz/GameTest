#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

#include "ddr/analysis.hpp"
#include "ddr/audio.hpp"

namespace {

constexpr std::uint32_t kSampleRate = 44100;
constexpr double kPi = 3.14159265358979323846;

ddr::PcmBuffer makeClickTrack(double bpm, double firstBeatSeconds, double durationSeconds,
                              double noiseAttenuationDb = -1.0, std::uint32_t seed = 1U) {
  ddr::PcmBuffer buffer;
  buffer.sampleRate = kSampleRate;
  buffer.channels = 2;
  const std::size_t frameCount =
      static_cast<std::size_t>(std::llround(durationSeconds * static_cast<double>(kSampleRate)));
  buffer.samples.assign(frameCount * static_cast<std::size_t>(buffer.channels), 0.0F);

  const double periodSeconds = 60.0 / bpm;
  for (double beatTime = firstBeatSeconds; beatTime < durationSeconds; beatTime += periodSeconds) {
    const std::size_t start = static_cast<std::size_t>(std::llround(beatTime * static_cast<double>(kSampleRate)));
    const std::size_t clickLength =
        static_cast<std::size_t>(std::llround(0.04 * static_cast<double>(kSampleRate)));
    for (std::size_t i = 0; i < clickLength && start + i < frameCount; ++i) {
      const double t = static_cast<double>(i) / static_cast<double>(kSampleRate);
      const float value = static_cast<float>(
          0.8 * std::exp(-80.0 * t) * std::sin(2.0 * kPi * 2000.0 * t));
      for (std::uint16_t channel = 0; channel < buffer.channels; ++channel) {
        buffer.samples[(start + i) * static_cast<std::size_t>(buffer.channels) + channel] += value;
      }
    }
  }

  if (noiseAttenuationDb >= 0.0) {
    std::mt19937 generator(seed);
    std::normal_distribution<double> noise(0.0, 0.8 * std::pow(10.0, -noiseAttenuationDb / 20.0));
    for (float& sample : buffer.samples) {
      sample += static_cast<float>(noise(generator));
    }
  }
  return buffer;
}

double absoluteDifference(double a, double b) { return std::abs(a - b); }

}  // namespace

TEST_CASE("detectOnsets finds four clicks") {
  ddr::PcmBuffer buffer = makeClickTrack(120.0, 0.3, 2.3);
  const std::vector<ddr::Milliseconds> onsets = ddr::detectOnsets(buffer);
  REQUIRE(onsets.size() == 4U);
  const double expected[] = {300.0, 800.0, 1300.0, 1800.0};
  for (std::size_t i = 0; i < 4U; ++i) {
    CHECK(absoluteDifference(static_cast<double>(onsets[i].value), expected[i]) <= 12.0);
  }
  for (std::size_t i = 1; i < onsets.size(); ++i) {
    CHECK(onsets[i].value > onsets[i - 1].value);
  }
}

TEST_CASE("estimateTempo detects 120 BPM") {
  const std::optional<ddr::TempoEstimate> estimate = ddr::estimateTempo(makeClickTrack(120.0, 0.25, 10.0));
  REQUIRE(estimate.has_value());
  CHECK(absoluteDifference(estimate->bpm, 120.0) <= 0.5);
  CHECK(absoluteDifference(static_cast<double>(estimate->firstBeat.value), 250.0) <= 15.0);
  CHECK(estimate->confidence >= 0.0);
  CHECK(estimate->confidence <= 1.0);
}

TEST_CASE("estimateTempo detects 150 BPM") {
  const std::optional<ddr::TempoEstimate> estimate = ddr::estimateTempo(makeClickTrack(150.0, 0.25, 10.0));
  REQUIRE(estimate.has_value());
  CHECK(absoluteDifference(estimate->bpm, 150.0) <= 0.5);
  CHECK(absoluteDifference(static_cast<double>(estimate->firstBeat.value), 250.0) <= 15.0);
  CHECK(estimate->confidence >= 0.0);
  CHECK(estimate->confidence <= 1.0);
}

TEST_CASE("estimateTempo tolerates white noise at -12 dB") {
  const std::optional<ddr::TempoEstimate> estimate =
      ddr::estimateTempo(makeClickTrack(120.0, 0.25, 10.0, 12.0, 42U));
  REQUIRE(estimate.has_value());
  CHECK(absoluteDifference(estimate->bpm, 120.0) <= 1.0);
  CHECK(estimate->confidence >= 0.0);
  CHECK(estimate->confidence <= 1.0);
}

TEST_CASE("estimateTempo rejects silence and short buffers") {
  ddr::PcmBuffer silence;
  silence.sampleRate = kSampleRate;
  silence.channels = 2;
  silence.samples.assign(static_cast<std::size_t>(kSampleRate) * 6U * 2U, 0.0F);
  CHECK_FALSE(ddr::estimateTempo(silence).has_value());
  CHECK(ddr::detectOnsets(silence).empty());
  CHECK_FALSE(ddr::estimateTempo(makeClickTrack(120.0, 0.25, 3.0)).has_value());
  CHECK_FALSE(ddr::estimateTempo(ddr::PcmBuffer{}).has_value());
}

TEST_CASE("estimateTempo on a 60 s buffer finishes under 1 s") {
  const ddr::PcmBuffer buffer = makeClickTrack(120.0, 0.25, 60.0);
  const auto start = std::chrono::steady_clock::now();
  const std::optional<ddr::TempoEstimate> estimate = ddr::estimateTempo(buffer);
  const auto elapsed = std::chrono::steady_clock::now() - start;
  REQUIRE(estimate.has_value());
  CHECK(absoluteDifference(estimate->bpm, 120.0) <= 0.5);
  CHECK(elapsed < std::chrono::seconds(1));
}
