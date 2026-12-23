#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "ddr/judge.hpp"

TEST_CASE("judge stub returns empty results") {
  CHECK(ddr::buildTimedNotes(ddr::Chart{}).empty());
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{});
  CHECK(engine.finished());
  CHECK(engine.score().life == doctest::Approx(0.5));
  CHECK(engine.feed(ddr::InputEvent{}).empty());
  CHECK(engine.advance(ddr::Milliseconds{0}).empty());
}
