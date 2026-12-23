#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <cmath>
#include <cstddef>

#include "ddr/chart.hpp"

namespace {

void checkRoundTrip(const ddr::TimingMap& map, double beat) {
  const ddr::Milliseconds rounded = map.timeAt(beat);
  const double roundTrippedBeat = map.beatAt(rounded);
  const double errorMilliseconds = std::abs(map.secondsAt(roundTrippedBeat) - map.secondsAt(beat)) * 1000.0;
  CHECK(errorMilliseconds <= 0.5);
  CHECK(map.timeAt(roundTrippedBeat) == rounded);
}

}  // namespace

TEST_CASE("TimingMap constant BPM") {
  const ddr::TimingMap map(std::vector<ddr::BpmSegment>{{0.0, 120.0}}, ddr::Milliseconds{0});
  CHECK(map.beatAt(ddr::Milliseconds{0}) == doctest::Approx(0.0));
  CHECK(map.beatAt(ddr::Milliseconds{2000}) == doctest::Approx(4.0));
  CHECK(map.beatAtSeconds(2.0) == doctest::Approx(4.0));
  CHECK(map.timeAt(4.0) == ddr::Milliseconds{2000});
  CHECK(map.secondsAt(4.0) == doctest::Approx(2.0));
  CHECK(map.beatAt(ddr::Milliseconds{-500}) == doctest::Approx(-1.0));
  CHECK(map.timeAt(-1.0) == ddr::Milliseconds{-500});
  CHECK(map.secondsAt(-1.0) == doctest::Approx(-0.5));
}

TEST_CASE("TimingMap two BPM segments") {
  const ddr::TimingMap map(std::vector<ddr::BpmSegment>{{0.0, 120.0}, {4.0, 60.0}}, ddr::Milliseconds{0});
  CHECK(map.timeAt(4.0) == ddr::Milliseconds{2000});
  CHECK(map.timeAt(5.0) == ddr::Milliseconds{3000});
  CHECK(map.timeAt(6.0) == ddr::Milliseconds{4000});
  CHECK(map.beatAt(ddr::Milliseconds{2000}) == doctest::Approx(4.0));
  CHECK(map.beatAt(ddr::Milliseconds{3500}) == doctest::Approx(5.5));
  CHECK(map.secondsAt(6.0) == doctest::Approx(4.0));
}

TEST_CASE("TimingMap beatAt(timeAt(beat)) round trip within 0.5 ms") {
  const ddr::TimingMap map(std::vector<ddr::BpmSegment>{{0.0, 120.0}, {4.0, 60.0}, {8.0, 240.0}},
                           ddr::Milliseconds{0});
  const double beats[] = {0.0, 0.5, 1.25, 4.0, 7.75, 8.0, 16.0, 32.3};
  for (const double beat : beats) {
    checkRoundTrip(map, beat);
  }
}

TEST_CASE("TimingMap offset shifts beat 0") {
  const ddr::TimingMap map(std::vector<ddr::BpmSegment>{{0.0, 120.0}}, ddr::Milliseconds{120});
  CHECK(map.timeAt(0.0) == ddr::Milliseconds{120});
  CHECK(map.timeAt(4.0) == ddr::Milliseconds{2120});
  CHECK(map.beatAt(ddr::Milliseconds{120}) == doctest::Approx(0.0));
  CHECK(map.beatAt(ddr::Milliseconds{2120}) == doctest::Approx(4.0));
  CHECK(map.beatAtSeconds(2.12) == doctest::Approx(4.0));
  CHECK(map.secondsAt(4.0) == doctest::Approx(2.12));
  CHECK(map.beatAt(ddr::Milliseconds{0}) == doctest::Approx(-0.24));
}
