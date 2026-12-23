#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "ddr/analysis.hpp"
#include "ddr/chart.hpp"

namespace {

ddr::Milliseconds onsetAtBeat(double beat, double bpm = 120.0, std::int64_t offsetMs = 0) {
  const std::int64_t offset = static_cast<std::int64_t>(std::llround(beat * 60000.0 / bpm));
  return ddr::Milliseconds{offsetMs + offset};
}

std::vector<ddr::Milliseconds> onsetsFromBeats(const std::vector<double>& beats, double bpm = 120.0,
                                               std::int64_t offsetMs = 0) {
  std::vector<ddr::Milliseconds> onsets;
  onsets.reserve(beats.size());
  for (const double beat : beats) {
    onsets.push_back(onsetAtBeat(beat, bpm, offsetMs));
  }
  return onsets;
}

std::vector<double> noteBeats(const ddr::Chart& chart) {
  std::vector<double> beats;
  beats.reserve(chart.notes.size());
  for (const ddr::Note& note : chart.notes) {
    beats.push_back(note.beat);
  }
  return beats;
}

void checkBeats(const ddr::Chart& chart, const std::vector<double>& expected) {
  CHECK(noteBeats(chart).size() == expected.size());
  const std::size_t count = noteBeats(chart).size() < expected.size() ? noteBeats(chart).size() : expected.size();
  for (std::size_t i = 0; i < count; ++i) {
    CHECK(chart.notes[i].beat == doctest::Approx(expected[i]));
  }
}

ddr::AutoChartOptions makeOptions(ddr::Difficulty difficulty, std::uint32_t seed = 1U) {
  ddr::AutoChartOptions options;
  options.difficulty = difficulty;
  options.seed = seed;
  options.title = "Song";
  options.artist = "Artist";
  options.audioFile = "song.ogg";
  return options;
}

ddr::TempoEstimate makeTempo(double bpm = 120.0, std::int64_t firstBeatMs = 0) {
  ddr::TempoEstimate tempo;
  tempo.bpm = bpm;
  tempo.firstBeat = ddr::Milliseconds{firstBeatMs};
  tempo.confidence = 1.0;
  return tempo;
}

struct ExpectedRules {
  double snap;
  std::size_t maxPerFourBeats;
  double minSameLaneGap;
  std::uint8_t meter;
  std::size_t maxJumpsPerFourBeats;
};

ExpectedRules expectedRules(ddr::Difficulty difficulty) {
  switch (difficulty) {
    case ddr::Difficulty::Beginner:
      return ExpectedRules{1.0, 2U, 2.0, 2U, 0U};
    case ddr::Difficulty::Easy:
      return ExpectedRules{0.5, 4U, 1.0, 4U, 0U};
    case ddr::Difficulty::Medium:
      return ExpectedRules{0.5, 6U, 0.5, 7U, 0U};
    case ddr::Difficulty::Hard:
      return ExpectedRules{0.25, 10U, 0.5, 10U, 1U};
    case ddr::Difficulty::Expert:
      return ExpectedRules{0.25, 16U, 0.25, 13U, 2U};
  }
  return ExpectedRules{0.5, 6U, 0.5, 7U, 0U};
}

std::vector<ddr::Difficulty> allDifficulties() {
  return {ddr::Difficulty::Beginner, ddr::Difficulty::Easy, ddr::Difficulty::Medium, ddr::Difficulty::Hard,
          ddr::Difficulty::Expert};
}

std::vector<double> everyBeat(double step, double last) {
  std::vector<double> beats;
  for (double beat = 0.0; beat <= last + 1e-9; beat += step) {
    beats.push_back(std::round(beat * 1000.0) / 1000.0);
  }
  return beats;
}

}  // namespace

TEST_CASE("autochart empty input gives a chart with no notes and correct metadata") {
  const std::vector<ddr::Milliseconds> onsets;
  const ddr::Chart chart = ddr::generateChart(onsets, makeTempo(120.0, 250), makeOptions(ddr::Difficulty::Medium, 7U));
  CHECK(chart.notes.empty());
  REQUIRE(chart.bpms.size() == 1U);
  CHECK(chart.bpms[0] == ddr::BpmSegment{0.0, 120.0});
  CHECK(chart.offset == ddr::Milliseconds{250});
  CHECK(chart.difficulty == ddr::Difficulty::Medium);
  CHECK(chart.meter == 7U);
  CHECK(chart.title == "Song");
  CHECK(chart.artist == "Artist");
  CHECK(chart.audioFile == "song.ogg");
}

TEST_CASE("autochart metadata follows difficulty and tempo") {
  const std::vector<ddr::Milliseconds> onsets;
  for (const ddr::Difficulty difficulty : allDifficulties()) {
    const ddr::Chart chart =
        ddr::generateChart(onsets, makeTempo(128.0, 120), makeOptions(difficulty, 3U));
    CHECK(chart.notes.empty());
    REQUIRE(chart.bpms.size() == 1U);
    CHECK(chart.bpms[0] == ddr::BpmSegment{0.0, 128.0});
    CHECK(chart.offset == ddr::Milliseconds{120});
    CHECK(chart.difficulty == difficulty);
    CHECK(chart.meter == expectedRules(difficulty).meter);
  }
}

TEST_CASE("autochart quantizes onsets to the difficulty snap") {
  const std::vector<ddr::Milliseconds> onsets =
      onsetsFromBeats({0.1, 0.3, 0.74, 0.76, 1.26, 1.74, 2.1});
  const ddr::Chart chart =
      ddr::generateChart(onsets, makeTempo(), makeOptions(ddr::Difficulty::Medium));
  checkBeats(chart, {0.0, 0.5, 1.0, 1.5, 2.0});
  for (const ddr::Note& note : chart.notes) {
    CHECK(note.kind == ddr::NoteKind::Tap);
    CHECK(note.holdBeats == 0.0);
    CHECK(std::abs(note.beat / 0.5 - std::round(note.beat / 0.5)) < 1e-9);
  }
}

TEST_CASE("autochart quantizes expert onsets to quarter beats") {
  std::vector<ddr::Milliseconds> onsets;
  for (int i = 0; i < 16; ++i) {
    onsets.push_back(onsetAtBeat(static_cast<double>(i) * 0.13));
  }
  const ddr::Chart chart =
      ddr::generateChart(onsets, makeTempo(), makeOptions(ddr::Difficulty::Expert, 5U));
  REQUIRE_FALSE(chart.notes.empty());
  for (const ddr::Note& note : chart.notes) {
    CHECK(std::abs(note.beat / 0.25 - std::round(note.beat / 0.25)) < 1e-9);
  }
}

TEST_CASE("autochart deduplicates and sorts unsorted onsets") {
  const std::vector<ddr::Milliseconds> onsets = onsetsFromBeats({2.0, 0.0, 1.0, 1.0, 2.0, 0.0});
  const ddr::Chart chart =
      ddr::generateChart(onsets, makeTempo(), makeOptions(ddr::Difficulty::Medium));
  checkBeats(chart, {0.0, 1.0, 2.0});
}

TEST_CASE("autochart drops onsets before beat 0") {
  const std::vector<ddr::Milliseconds> onsets{ddr::Milliseconds{0}, ddr::Milliseconds{500},
                                              ddr::Milliseconds{1000}, ddr::Milliseconds{1500},
                                              ddr::Milliseconds{2000}};
  const ddr::Chart chart = ddr::generateChart(onsets, makeTempo(120.0, 1000),
                                              makeOptions(ddr::Difficulty::Beginner));
  checkBeats(chart, {0.0, 1.0});
  CHECK(chart.offset == ddr::Milliseconds{1000});
}

TEST_CASE("autochart converts onsets with the tempo bpm and offset") {
  const std::vector<ddr::Milliseconds> onsets{ddr::Milliseconds{0}, ddr::Milliseconds{1000},
                                              ddr::Milliseconds{2000}, ddr::Milliseconds{3000}};
  const ddr::Chart chart =
      ddr::generateChart(onsets, makeTempo(60.0), makeOptions(ddr::Difficulty::Medium));
  checkBeats(chart, {0.0, 1.0, 2.0, 3.0});
  REQUIRE(chart.bpms.size() == 1U);
  CHECK(chart.bpms[0].bpm == 60.0);
}

TEST_CASE("autochart beginner density keeps the earliest whole beats") {
  const ddr::Chart chart = ddr::generateChart(onsetsFromBeats(everyBeat(1.0, 7.0)), makeTempo(),
                                              makeOptions(ddr::Difficulty::Beginner));
  checkBeats(chart, {0.0, 1.0, 4.0, 5.0});
}

TEST_CASE("autochart easy density keeps whole beats first") {
  const ddr::Chart chart = ddr::generateChart(onsetsFromBeats(everyBeat(0.5, 7.5)), makeTempo(),
                                              makeOptions(ddr::Difficulty::Easy));
  checkBeats(chart, {0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0});
}

TEST_CASE("autochart medium density keeps whole then earliest half beats") {
  const ddr::Chart chart = ddr::generateChart(onsetsFromBeats(everyBeat(0.5, 7.5)), makeTempo(),
                                              makeOptions(ddr::Difficulty::Medium));
  checkBeats(chart, {0.0, 0.5, 1.0, 1.5, 2.0, 3.0, 4.0, 4.5, 5.0, 5.5, 6.0, 7.0});
}

TEST_CASE("autochart hard density keeps strongest positions in each window") {
  const ddr::Chart chart = ddr::generateChart(onsetsFromBeats(everyBeat(0.25, 7.75)), makeTempo(),
                                              makeOptions(ddr::Difficulty::Hard));
  checkBeats(chart, {0.0, 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 2.5, 3.0, 3.5, 4.0, 4.25, 4.5, 4.75,
                     5.0, 5.5, 6.0, 6.5, 7.0, 7.5});
}

TEST_CASE("autochart expert keeps every quarter beat when under the cap") {
  const ddr::Chart chart = ddr::generateChart(onsetsFromBeats(everyBeat(0.25, 7.75)), makeTempo(),
                                              makeOptions(ddr::Difficulty::Expert));
  CHECK(chart.notes.size() == 32U);
  const std::vector<double> beats = noteBeats(chart);
  for (std::size_t i = 0; i < beats.size(); ++i) {
    CHECK(beats[i] == doctest::Approx(static_cast<double>(i) * 0.25));
  }
}

TEST_CASE("autochart is deterministic for the same seed") {
  const std::vector<ddr::Milliseconds> onsets = onsetsFromBeats(everyBeat(0.5, 15.5));
  const ddr::Chart first =
      ddr::generateChart(onsets, makeTempo(), makeOptions(ddr::Difficulty::Expert, 42U));
  const ddr::Chart second =
      ddr::generateChart(onsets, makeTempo(), makeOptions(ddr::Difficulty::Expert, 42U));
  const ddr::Chart differentSeed =
      ddr::generateChart(onsets, makeTempo(), makeOptions(ddr::Difficulty::Expert, 43U));
  CHECK(first == second);
  CHECK_FALSE(first == differentSeed);
}

TEST_CASE("autochart golden chart for expert seed 7") {
  const ddr::Chart chart = ddr::generateChart(onsetsFromBeats(everyBeat(0.5, 7.5)), makeTempo(),
                                              makeOptions(ddr::Difficulty::Expert, 7U));
  const std::vector<std::pair<double, ddr::Lane>> expected{
      {0.0, ddr::Lane::Down}, {0.0, ddr::Lane::Right}, {0.5, ddr::Lane::Down}, {0.5, ddr::Lane::Right},
      {1.0, ddr::Lane::Right}, {1.5, ddr::Lane::Right}, {2.0, ddr::Lane::Right}, {2.5, ddr::Lane::Right},
      {3.0, ddr::Lane::Left}, {3.5, ddr::Lane::Down}, {4.0, ddr::Lane::Down}, {4.0, ddr::Lane::Up},
      {4.5, ddr::Lane::Left}, {4.5, ddr::Lane::Down}, {5.0, ddr::Lane::Up}, {5.5, ddr::Lane::Up},
      {6.0, ddr::Lane::Up}, {6.5, ddr::Lane::Left}, {7.0, ddr::Lane::Right}, {7.5, ddr::Lane::Up}};
  REQUIRE(chart.notes.size() == expected.size());
  for (std::size_t i = 0; i < expected.size(); ++i) {
    CHECK(chart.notes[i].beat == doctest::Approx(expected[i].first));
    CHECK(chart.notes[i].lane == expected[i].second);
  }
}

TEST_CASE("autochart hard and expert produce jumps within their caps") {
  for (const ddr::Difficulty difficulty :
       {ddr::Difficulty::Hard, ddr::Difficulty::Expert}) {
    const ddr::Chart chart =
        ddr::generateChart(onsetsFromBeats(everyBeat(1.0, 15.0)), makeTempo(),
                           makeOptions(difficulty, 1U));
    std::map<double, std::size_t> perBeat;
    std::map<std::size_t, std::size_t> jumpsPerWindow;
    for (const ddr::Note& note : chart.notes) {
      ++perBeat[note.beat];
    }
    bool sawJump = false;
    for (const auto& [beat, count] : perBeat) {
      CHECK(count <= 2U);
      if (count == 2U) {
        sawJump = true;
        if (difficulty == ddr::Difficulty::Hard) {
          CHECK(std::abs(beat - std::round(beat)) < 1e-9);
        }
        ++jumpsPerWindow[static_cast<std::size_t>(std::floor(beat / 4.0))];
      }
    }
    CHECK(sawJump);
    for (const auto& [window, count] : jumpsPerWindow) {
      (void)window;
      CHECK(count <= expectedRules(difficulty).maxJumpsPerFourBeats);
    }
  }
}

TEST_CASE("autochart has no forbidden patterns for any difficulty") {
  for (const ddr::Difficulty difficulty : allDifficulties()) {
    const ExpectedRules rules = expectedRules(difficulty);
    const ddr::Chart chart = ddr::generateChart(onsetsFromBeats(everyBeat(0.25, 31.75)),
                                                makeTempo(), makeOptions(difficulty, 9U));
    REQUIRE_FALSE(chart.notes.empty());
    CHECK(chart.difficulty == difficulty);
    CHECK(chart.meter == rules.meter);

    std::map<std::size_t, std::size_t> notesPerWindow;
    std::map<double, std::size_t> notesPerBeat;
    std::map<std::size_t, std::size_t> jumpsPerWindow;
    std::array<std::optional<double>, ddr::kLaneCount> lastBeatByLane{};
    for (std::size_t i = 0; i < chart.notes.size(); ++i) {
      const ddr::Note& note = chart.notes[i];
      CHECK(note.kind == ddr::NoteKind::Tap);
      CHECK(note.holdBeats == 0.0);
      CHECK(std::abs(note.beat / rules.snap - std::round(note.beat / rules.snap)) < 1e-9);
      if (i > 0U) {
        const ddr::Note& previous = chart.notes[i - 1U];
        const bool sorted = note.beat > previous.beat ||
                            (note.beat == previous.beat && static_cast<int>(note.lane) > static_cast<int>(previous.lane));
        CHECK(sorted);
        if (difficulty == ddr::Difficulty::Beginner || difficulty == ddr::Difficulty::Easy) {
          const bool leftToRight = previous.lane == ddr::Lane::Left && note.lane == ddr::Lane::Right;
          const bool rightToLeft = previous.lane == ddr::Lane::Right && note.lane == ddr::Lane::Left;
          CHECK_FALSE(leftToRight);
          CHECK_FALSE(rightToLeft);
        }
      }
      const std::size_t laneIndex = static_cast<std::size_t>(note.lane);
      if (lastBeatByLane[laneIndex].has_value()) {
        CHECK(note.beat - *lastBeatByLane[laneIndex] >= rules.minSameLaneGap - 1e-9);
      }
      lastBeatByLane[laneIndex] = note.beat;
      ++notesPerWindow[static_cast<std::size_t>(std::floor(note.beat / 4.0))];
      ++notesPerBeat[note.beat];
    }
    for (const auto& [window, count] : notesPerWindow) {
      (void)window;
      CHECK(count <= rules.maxPerFourBeats);
    }
    for (const auto& [beat, count] : notesPerBeat) {
      CHECK(count <= 2U);
      if (difficulty != ddr::Difficulty::Hard && difficulty != ddr::Difficulty::Expert) {
        CHECK(count == 1U);
      }
      if (count == 2U) {
        if (difficulty == ddr::Difficulty::Hard) {
          CHECK(std::abs(beat - std::round(beat)) < 1e-9);
        }
        ++jumpsPerWindow[static_cast<std::size_t>(std::floor(beat / 4.0))];
      }
    }
    for (const auto& [window, count] : jumpsPerWindow) {
      (void)window;
      CHECK(count <= rules.maxJumpsPerFourBeats);
    }
  }
}
