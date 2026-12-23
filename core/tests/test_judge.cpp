#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <cstddef>
#include <vector>

#include "ddr/judge.hpp"

namespace {

ddr::TimedNote tap(std::int64_t time, ddr::Lane lane) {
  ddr::TimedNote note;
  note.time = ddr::Milliseconds{time};
  note.lane = lane;
  note.kind = ddr::NoteKind::Tap;
  note.holdEnd = ddr::Milliseconds{time};
  return note;
}

ddr::TimedNote hold(std::int64_t time, std::int64_t end, ddr::Lane lane) {
  ddr::TimedNote note = tap(time, lane);
  note.kind = ddr::NoteKind::Hold;
  note.holdEnd = ddr::Milliseconds{end};
  return note;
}

ddr::TimedNote mine(std::int64_t time, ddr::Lane lane) {
  ddr::TimedNote note = tap(time, lane);
  note.kind = ddr::NoteKind::Mine;
  return note;
}

ddr::InputEvent press(std::int64_t time, ddr::Lane lane) {
  ddr::InputEvent event;
  event.time = ddr::Milliseconds{time};
  event.lane = lane;
  event.pressed = true;
  return event;
}

ddr::InputEvent release(std::int64_t time, ddr::Lane lane) {
  ddr::InputEvent event = press(time, lane);
  event.pressed = false;
  return event;
}

}  // namespace

TEST_CASE("empty engine is finished with starting life") {
  CHECK(ddr::buildTimedNotes(ddr::Chart{}).empty());
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{});
  CHECK(engine.finished());
  CHECK(engine.score().life == doctest::Approx(0.5));
  CHECK(engine.score().points == 0);
  CHECK(engine.feed(ddr::InputEvent{}).empty());
  CHECK(engine.advance(ddr::Milliseconds{0}).empty());
}

TEST_CASE("buildTimedNotes converts beats, holds and sorts by time") {
  ddr::Chart chart;
  chart.offset = ddr::Milliseconds{100};
  chart.bpms = {ddr::BpmSegment{0.0, 120.0}, ddr::BpmSegment{4.0, 60.0}};
  chart.notes = {
      ddr::Note{4.0, ddr::Lane::Right, ddr::NoteKind::Tap, 0.0},
      ddr::Note{0.0, ddr::Lane::Left, ddr::NoteKind::Tap, 0.0},
      ddr::Note{2.0, ddr::Lane::Up, ddr::NoteKind::Hold, 2.0},
      ddr::Note{5.0, ddr::Lane::Down, ddr::NoteKind::Mine, 0.0},
  };
  const std::vector<ddr::TimedNote> timed = ddr::buildTimedNotes(chart);
  REQUIRE(timed.size() == 4);
  CHECK(timed[0].time == ddr::Milliseconds{100});
  CHECK(timed[0].lane == ddr::Lane::Left);
  CHECK(timed[0].chartIndex == 1);
  CHECK(timed[0].holdEnd == ddr::Milliseconds{100});
  CHECK(timed[1].time == ddr::Milliseconds{1100});
  CHECK(timed[1].kind == ddr::NoteKind::Hold);
  CHECK(timed[1].holdEnd == ddr::Milliseconds{2100});
  CHECK(timed[1].chartIndex == 2);
  CHECK(timed[2].time == ddr::Milliseconds{2100});
  CHECK(timed[2].lane == ddr::Lane::Right);
  CHECK(timed[2].chartIndex == 0);
  CHECK(timed[3].time == ddr::Milliseconds{3100});
  CHECK(timed[3].kind == ddr::NoteKind::Mine);
  CHECK(timed[3].chartIndex == 3);
}

TEST_CASE("judgement windows are inclusive at each boundary") {
  struct Case {
    std::int64_t pressTime;
    ddr::Judgement expected;
  };
  const Case cases[] = {
      {978, ddr::Judgement::Marvelous}, {1022, ddr::Judgement::Marvelous},
      {977, ddr::Judgement::Perfect},   {1023, ddr::Judgement::Perfect},
      {955, ddr::Judgement::Perfect},   {1045, ddr::Judgement::Perfect},
      {954, ddr::Judgement::Great},     {1046, ddr::Judgement::Great},
      {910, ddr::Judgement::Great},     {1090, ddr::Judgement::Great},
      {909, ddr::Judgement::Good},      {1091, ddr::Judgement::Good},
      {865, ddr::Judgement::Good},      {1135, ddr::Judgement::Good},
      {864, ddr::Judgement::Boo},       {1136, ddr::Judgement::Boo},
      {820, ddr::Judgement::Boo},       {1180, ddr::Judgement::Boo},
  };
  for (const Case& c : cases) {
    ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{tap(1000, ddr::Lane::Left)});
    const std::vector<ddr::JudgeEvent> events = engine.feed(press(c.pressTime, ddr::Lane::Left));
    REQUIRE(events.size() == 1);
    CHECK(events[0].kind == ddr::EventKind::Tap);
    CHECK(events[0].noteIndex == 0);
    CHECK(events[0].judgement == c.expected);
    CHECK(events[0].error == ddr::Milliseconds{c.pressTime - 1000});
    CHECK(engine.score().counts[static_cast<std::size_t>(c.expected)] == 1);
    CHECK(engine.finished());
  }
}

TEST_CASE("press 1 ms outside boo window does nothing and note can still be hit") {
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{tap(1000, ddr::Lane::Left)});
  CHECK(engine.feed(press(819, ddr::Lane::Left)).empty());
  CHECK(engine.feed(release(819, ddr::Lane::Left)).empty());
  CHECK(engine.score().life == doctest::Approx(0.5));
  CHECK(engine.score().combo == 0);
  const std::vector<ddr::JudgeEvent> events = engine.feed(press(820, ddr::Lane::Left));
  REQUIRE(events.size() == 1);
  CHECK(events[0].judgement == ddr::Judgement::Boo);
  CHECK(engine.score().counts[static_cast<std::size_t>(ddr::Judgement::Boo)] == 1);
}

TEST_CASE("press 1 ms after boo window does nothing") {
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{tap(1000, ddr::Lane::Left)});
  CHECK(engine.feed(press(1181, ddr::Lane::Left)).empty());
  CHECK(engine.score().counts[static_cast<std::size_t>(ddr::Judgement::Miss)] == 0);
  CHECK(engine.score().life == doctest::Approx(0.5));
  CHECK(!engine.finished());
}

TEST_CASE("press in wrong lane does nothing") {
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{tap(1000, ddr::Lane::Left)});
  CHECK(engine.feed(press(1000, ddr::Lane::Right)).empty());
  CHECK(engine.score().life == doctest::Approx(0.5));
  CHECK(!engine.finished());
}

TEST_CASE("each note is judged once") {
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{tap(1000, ddr::Lane::Left)});
  REQUIRE(engine.feed(press(1000, ddr::Lane::Left)).size() == 1);
  CHECK(engine.feed(press(1001, ddr::Lane::Left)).empty());
  CHECK(engine.score().counts[static_cast<std::size_t>(ddr::Judgement::Marvelous)] == 1);
}

TEST_CASE("press matches earliest unjudged note in lane") {
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{tap(1000, ddr::Lane::Left), tap(1100, ddr::Lane::Left)});
  const std::vector<ddr::JudgeEvent> first = engine.feed(press(1050, ddr::Lane::Left));
  REQUIRE(first.size() == 1);
  CHECK(first[0].noteIndex == 0);
  CHECK(first[0].judgement == ddr::Judgement::Great);
  const std::vector<ddr::JudgeEvent> second = engine.feed(press(1100, ddr::Lane::Left));
  REQUIRE(second.size() == 1);
  CHECK(second[0].noteIndex == 1);
  CHECK(engine.finished());
}

TEST_CASE("simultaneous notes in two lanes (jump)") {
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{tap(1000, ddr::Lane::Left), tap(1000, ddr::Lane::Right)});
  REQUIRE(engine.feed(press(1000, ddr::Lane::Left)).size() == 1);
  REQUIRE(engine.feed(press(1000, ddr::Lane::Right)).size() == 1);
  CHECK(engine.score().combo == 2);
  CHECK(engine.score().maxCombo == 2);
  CHECK(engine.score().counts[static_cast<std::size_t>(ddr::Judgement::Marvelous)] == 2);
  CHECK(engine.score().points == 1000000);
  CHECK(engine.finished());
}

TEST_CASE("advance emits miss only after time plus boo") {
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{tap(1000, ddr::Lane::Left)});
  CHECK(engine.advance(ddr::Milliseconds{1180}).empty());
  CHECK(!engine.finished());
  const std::vector<ddr::JudgeEvent> events = engine.advance(ddr::Milliseconds{1181});
  REQUIRE(events.size() == 1);
  CHECK(events[0].kind == ddr::EventKind::Tap);
  CHECK(events[0].judgement == ddr::Judgement::Miss);
  CHECK(events[0].error == ddr::Milliseconds{0});
  CHECK(engine.score().counts[static_cast<std::size_t>(ddr::Judgement::Miss)] == 1);
  CHECK(engine.score().life == doctest::Approx(0.42));
  CHECK(engine.score().combo == 0);
  CHECK(engine.finished());
  CHECK(engine.advance(ddr::Milliseconds{2000}).empty());
}

TEST_CASE("combo, life and scaled points follow judgements") {
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{tap(1000, ddr::Lane::Left), tap(2000, ddr::Lane::Left),
                                                       tap(3000, ddr::Lane::Left), tap(4000, ddr::Lane::Left),
                                                       tap(5000, ddr::Lane::Left), tap(6000, ddr::Lane::Left)});
  engine.feed(press(1000, ddr::Lane::Left));
  engine.feed(press(2023, ddr::Lane::Left));
  engine.feed(press(3050, ddr::Lane::Left));
  CHECK(engine.score().combo == 3);
  CHECK(engine.score().maxCombo == 3);
  CHECK(engine.score().points == 333333);
  CHECK(engine.score().life == doctest::Approx(0.52));
  engine.feed(press(3865, ddr::Lane::Left));
  CHECK(engine.score().counts[static_cast<std::size_t>(ddr::Judgement::Good)] == 1);
  CHECK(engine.score().combo == 3);
  CHECK(engine.score().points == 333333);
  CHECK(engine.score().life == doctest::Approx(0.52));
  engine.feed(press(5180, ddr::Lane::Left));
  CHECK(engine.score().counts[static_cast<std::size_t>(ddr::Judgement::Boo)] == 1);
  CHECK(engine.score().combo == 0);
  CHECK(engine.score().maxCombo == 3);
  CHECK(engine.score().life == doctest::Approx(0.48));
  engine.feed(press(6000, ddr::Lane::Left));
  CHECK(engine.score().combo == 1);
  CHECK(engine.score().maxCombo == 3);
}

TEST_CASE("points scale to one million for a perfect chart") {
  {
    ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{tap(1000, ddr::Lane::Left)});
    engine.feed(press(1000, ddr::Lane::Left));
    CHECK(engine.score().points == 1000000);
  }
  {
    ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{tap(1000, ddr::Lane::Left)});
    engine.feed(press(910, ddr::Lane::Left));
    CHECK(engine.score().points == 333333);
  }
  {
    ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{hold(1000, 2000, ddr::Lane::Left)});
    engine.feed(press(1000, ddr::Lane::Left));
    CHECK(engine.score().points == 500000);
    engine.advance(ddr::Milliseconds{2000});
    CHECK(engine.score().points == 1000000);
  }
}

TEST_CASE("hold held to end is Ok on advance at holdEnd") {
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{hold(1000, 2000, ddr::Lane::Left)});
  REQUIRE(engine.feed(press(1000, ddr::Lane::Left)).size() == 1);
  CHECK(!engine.finished());
  CHECK(engine.advance(ddr::Milliseconds{1999}).empty());
  const std::vector<ddr::JudgeEvent> events = engine.advance(ddr::Milliseconds{2000});
  REQUIRE(events.size() == 1);
  CHECK(events[0].kind == ddr::EventKind::HoldEnd);
  CHECK(events[0].hold == ddr::HoldResult::Ok);
  CHECK(engine.score().holdsOk == 1);
  CHECK(engine.score().holdsNg == 0);
  CHECK(engine.score().life == doctest::Approx(0.516));
  CHECK(engine.finished());
}

TEST_CASE("hold release at grace boundary defers Ok to advance, 1 ms earlier is Ng") {
  {
    ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{hold(1000, 2000, ddr::Lane::Left)});
    engine.feed(press(1000, ddr::Lane::Left));
    CHECK(engine.feed(release(1750, ddr::Lane::Left)).empty());
    const std::vector<ddr::JudgeEvent> events = engine.advance(ddr::Milliseconds{2000});
    REQUIRE(events.size() == 1);
    CHECK(events[0].hold == ddr::HoldResult::Ok);
    CHECK(engine.score().holdsOk == 1);
  }
  {
    ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{hold(1000, 2000, ddr::Lane::Left)});
    engine.feed(press(1000, ddr::Lane::Left));
    const std::vector<ddr::JudgeEvent> events = engine.feed(release(1749, ddr::Lane::Left));
    REQUIRE(events.size() == 1);
    CHECK(events[0].kind == ddr::EventKind::HoldEnd);
    CHECK(events[0].hold == ddr::HoldResult::Ng);
    CHECK(engine.score().holdsNg == 1);
    CHECK(engine.score().combo == 0);
    CHECK(engine.score().life == doctest::Approx(0.428));
    CHECK(engine.finished());
    CHECK(engine.advance(ddr::Milliseconds{2000}).empty());
  }
}

TEST_CASE("hold release early is Ng and release at end is Ok") {
  {
    ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{hold(1000, 2000, ddr::Lane::Left)});
    engine.feed(press(1000, ddr::Lane::Left));
    const std::vector<ddr::JudgeEvent> events = engine.feed(release(1200, ddr::Lane::Left));
    REQUIRE(events.size() == 1);
    CHECK(events[0].hold == ddr::HoldResult::Ng);
    CHECK(engine.score().holdsNg == 1);
  }
  {
    ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{hold(1000, 2000, ddr::Lane::Left)});
    engine.feed(press(1000, ddr::Lane::Left));
    const std::vector<ddr::JudgeEvent> events = engine.feed(release(2000, ddr::Lane::Left));
    REQUIRE(events.size() == 1);
    CHECK(events[0].hold == ddr::HoldResult::Ok);
    CHECK(engine.score().holdsOk == 1);
  }
}

TEST_CASE("missed hold head is Miss plus HoldEnd Ng") {
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{hold(1000, 2000, ddr::Lane::Left)});
  CHECK(engine.advance(ddr::Milliseconds{1180}).empty());
  const std::vector<ddr::JudgeEvent> events = engine.advance(ddr::Milliseconds{1181});
  REQUIRE(events.size() == 2);
  CHECK(events[0].kind == ddr::EventKind::Tap);
  CHECK(events[0].judgement == ddr::Judgement::Miss);
  CHECK(events[1].kind == ddr::EventKind::HoldEnd);
  CHECK(events[1].hold == ddr::HoldResult::Ng);
  CHECK(engine.score().counts[static_cast<std::size_t>(ddr::Judgement::Miss)] == 1);
  CHECK(engine.score().holdsNg == 1);
  CHECK(engine.score().life == doctest::Approx(0.34));
  CHECK(engine.finished());
}

TEST_CASE("hold head Boo still allows hold Ok") {
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{hold(1000, 2000, ddr::Lane::Left)});
  const std::vector<ddr::JudgeEvent> head = engine.feed(press(1180, ddr::Lane::Left));
  REQUIRE(head.size() == 1);
  CHECK(head[0].judgement == ddr::Judgement::Boo);
  const std::vector<ddr::JudgeEvent> events = engine.advance(ddr::Milliseconds{2000});
  REQUIRE(events.size() == 1);
  CHECK(events[0].hold == ddr::HoldResult::Ok);
  CHECK(engine.score().holdsOk == 1);
  CHECK(engine.score().life == doctest::Approx(0.468));
}

TEST_CASE("mine press window is inclusive") {
  struct Case {
    std::int64_t pressTime;
    bool hit;
  };
  const Case cases[] = {{929, false}, {930, true}, {1070, true}, {1071, false}};
  for (const Case& c : cases) {
    ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{mine(1000, ddr::Lane::Left)});
    const std::vector<ddr::JudgeEvent> events = engine.feed(press(c.pressTime, ddr::Lane::Left));
    if (c.hit) {
      REQUIRE(events.size() == 1);
      CHECK(events[0].kind == ddr::EventKind::MineHit);
      CHECK(events[0].noteIndex == 0);
      CHECK(events[0].error == ddr::Milliseconds{0});
      CHECK(engine.score().minesHit == 1);
      CHECK(engine.score().life == doctest::Approx(0.34));
      CHECK(engine.finished());
    } else {
      CHECK(events.empty());
      CHECK(engine.score().minesHit == 0);
      CHECK(engine.score().life == doctest::Approx(0.5));
    }
  }
}

TEST_CASE("mine hit once only") {
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{mine(1000, ddr::Lane::Left)});
  REQUIRE(engine.feed(press(930, ddr::Lane::Left)).size() == 1);
  engine.feed(release(940, ddr::Lane::Left));
  CHECK(engine.feed(press(950, ddr::Lane::Left)).empty());
  CHECK(engine.score().minesHit == 1);
}

TEST_CASE("mine hit when held through window on advance") {
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{mine(1000, ddr::Lane::Left)});
  CHECK(engine.feed(press(800, ddr::Lane::Left)).empty());
  CHECK(engine.advance(ddr::Milliseconds{929}).empty());
  const std::vector<ddr::JudgeEvent> events = engine.advance(ddr::Milliseconds{930});
  REQUIRE(events.size() == 1);
  CHECK(events[0].kind == ddr::EventKind::MineHit);
  CHECK(engine.score().minesHit == 1);
}

TEST_CASE("mine hit when released inside window, not when released before it") {
  {
    ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{mine(1000, ddr::Lane::Left)});
    engine.feed(press(800, ddr::Lane::Left));
    const std::vector<ddr::JudgeEvent> events = engine.feed(release(950, ddr::Lane::Left));
    REQUIRE(events.size() == 1);
    CHECK(events[0].kind == ddr::EventKind::MineHit);
  }
  {
    ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{mine(1000, ddr::Lane::Left)});
    engine.feed(press(800, ddr::Lane::Left));
    CHECK(engine.feed(release(929, ddr::Lane::Left)).empty());
    CHECK(engine.advance(ddr::Milliseconds{1071}).empty());
    CHECK(engine.score().minesHit == 0);
    CHECK(engine.finished());
  }
}

TEST_CASE("avoided mine expires on advance past window with no penalty") {
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{mine(1000, ddr::Lane::Left)});
  CHECK(engine.advance(ddr::Milliseconds{1070}).empty());
  CHECK(!engine.finished());
  CHECK(engine.advance(ddr::Milliseconds{1071}).empty());
  CHECK(engine.score().minesHit == 0);
  CHECK(engine.score().life == doctest::Approx(0.5));
  CHECK(engine.finished());
}

TEST_CASE("mine hit resets combo") {
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{tap(1000, ddr::Lane::Left), mine(2000, ddr::Lane::Left),
                                                       tap(3000, ddr::Lane::Left)});
  engine.feed(press(1000, ddr::Lane::Left));
  CHECK(engine.score().combo == 1);
  engine.feed(press(2000, ddr::Lane::Left));
  CHECK(engine.score().combo == 0);
  CHECK(engine.score().maxCombo == 1);
  engine.feed(press(3000, ddr::Lane::Left));
  CHECK(engine.score().combo == 1);
}

TEST_CASE("life fail is sticky and judging continues") {
  std::vector<ddr::TimedNote> notes;
  for (int i = 0; i < 8; ++i) {
    notes.push_back(tap(1000 + 1000 * i, ddr::Lane::Left));
  }
  ddr::JudgeEngine engine(notes);
  for (int i = 0; i < 7; ++i) {
    engine.advance(ddr::Milliseconds{1181 + 1000 * i});
  }
  CHECK(engine.score().life == doctest::Approx(0.0));
  CHECK(engine.score().failed);
  const std::vector<ddr::JudgeEvent> events = engine.feed(press(8000, ddr::Lane::Left));
  REQUIRE(events.size() == 1);
  CHECK(events[0].judgement == ddr::Judgement::Marvelous);
  CHECK(engine.score().life == doctest::Approx(0.008));
  CHECK(engine.score().failed);
  CHECK(engine.score().combo == 1);
}

TEST_CASE("out-of-order feed and advance are dropped and counted") {
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{tap(1000, ddr::Lane::Left), tap(2000, ddr::Lane::Left)});
  REQUIRE(engine.feed(press(1000, ddr::Lane::Left)).size() == 1);
  CHECK(engine.feed(press(999, ddr::Lane::Left)).empty());
  CHECK(engine.score().droppedEvents == 1);
  CHECK(engine.score().counts[static_cast<std::size_t>(ddr::Judgement::Marvelous)] == 1);
  CHECK(engine.advance(ddr::Milliseconds{900}).empty());
  CHECK(engine.score().droppedEvents == 2);
  const std::vector<ddr::JudgeEvent> events = engine.advance(ddr::Milliseconds{2181});
  REQUIRE(events.size() == 1);
  CHECK(events[0].judgement == ddr::Judgement::Miss);
  CHECK(engine.score().droppedEvents == 2);
}

TEST_CASE("equal time events are accepted") {
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{tap(1000, ddr::Lane::Left), tap(1000, ddr::Lane::Right)});
  REQUIRE(engine.feed(press(1000, ddr::Lane::Left)).size() == 1);
  REQUIRE(engine.feed(press(1000, ddr::Lane::Right)).size() == 1);
  CHECK(engine.advance(ddr::Milliseconds{1000}).empty());
  CHECK(engine.score().droppedEvents == 0);
}

TEST_CASE("out-of-order release does not end a hold") {
  ddr::JudgeEngine engine(std::vector<ddr::TimedNote>{hold(1000, 2000, ddr::Lane::Left)});
  engine.feed(press(1000, ddr::Lane::Left));
  CHECK(engine.feed(release(999, ddr::Lane::Left)).empty());
  CHECK(engine.score().droppedEvents == 1);
  CHECK(engine.score().holdsNg == 0);
  const std::vector<ddr::JudgeEvent> events = engine.advance(ddr::Milliseconds{2000});
  REQUIRE(events.size() == 1);
  CHECK(events[0].hold == ddr::HoldResult::Ok);
}
