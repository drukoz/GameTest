#include "ddr/judge.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace ddr {
namespace {

std::int64_t absDiff(std::int64_t a, std::int64_t b) {
  const std::int64_t diff = a - b;
  return diff < 0 ? -diff : diff;
}

std::size_t laneIndex(Lane lane) { return static_cast<std::size_t>(lane); }

Judgement judgementFor(std::int64_t absError, const JudgeWindows& windows) {
  if (absError <= windows.marvelous.value) {
    return Judgement::Marvelous;
  }
  if (absError <= windows.perfect.value) {
    return Judgement::Perfect;
  }
  if (absError <= windows.great.value) {
    return Judgement::Great;
  }
  if (absError <= windows.good.value) {
    return Judgement::Good;
  }
  return Judgement::Boo;
}

std::uint32_t pointsFor(Judgement judgement) {
  switch (judgement) {
    case Judgement::Marvelous:
      return 3;
    case Judgement::Perfect:
      return 2;
    case Judgement::Great:
      return 1;
    case Judgement::Good:
    case Judgement::Boo:
    case Judgement::Miss:
      return 0;
  }
  return 0;
}

double lifeDeltaFor(Judgement judgement) {
  switch (judgement) {
    case Judgement::Marvelous:
    case Judgement::Perfect:
      return 0.008;
    case Judgement::Great:
      return 0.004;
    case Judgement::Good:
      return 0.0;
    case Judgement::Boo:
      return -0.04;
    case Judgement::Miss:
      return -0.08;
  }
  return 0.0;
}

}  // namespace

struct JudgeEngine::State {
  struct NoteState {
    bool headJudged{false};
    bool holdFinalized{false};
    bool holdActive{false};
    bool mineResolved{false};
  };

  std::vector<TimedNote> notes;
  std::vector<NoteState> noteStates;
  JudgeWindows windows;
  Score score;
  std::array<bool, kLaneCount> pressed{};
  std::array<Milliseconds, kLaneCount> pressStart{};
  bool hasLastTime{false};
  Milliseconds lastTime{};
  std::uint64_t rawPoints{0};
  std::uint64_t maxRawPoints{0};
};

namespace {

void recomputePoints(auto& state) {
  if (state.maxRawPoints == 0) {
    state.score.points = 0;
    return;
  }
  const double scaled = 1000000.0 * static_cast<double>(state.rawPoints) / static_cast<double>(state.maxRawPoints);
  state.score.points = static_cast<std::uint64_t>(std::llround(scaled));
}

void applyLife(auto& state, double delta) {
  state.score.life += delta;
  if (state.score.life <= 0.0) {
    state.score.life = 0.0;
    state.score.failed = true;
  } else if (state.score.life > 1.0) {
    state.score.life = 1.0;
  }
}

void applyJudgement(auto& state, Judgement judgement) {
  state.score.counts[static_cast<std::size_t>(judgement)] += 1;
  state.rawPoints += pointsFor(judgement);
  switch (judgement) {
    case Judgement::Marvelous:
    case Judgement::Perfect:
    case Judgement::Great:
      state.score.combo += 1;
      if (state.score.combo > state.score.maxCombo) {
        state.score.maxCombo = state.score.combo;
      }
      break;
    case Judgement::Good:
      break;
    case Judgement::Boo:
    case Judgement::Miss:
      state.score.combo = 0;
      break;
  }
  applyLife(state, lifeDeltaFor(judgement));
  recomputePoints(state);
}

void applyHoldOk(auto& state) {
  state.score.holdsOk += 1;
  state.rawPoints += 3;
  applyLife(state, 0.008);
  recomputePoints(state);
}

void applyHoldNg(auto& state) {
  state.score.holdsNg += 1;
  state.score.combo = 0;
  applyLife(state, -0.08);
  recomputePoints(state);
}

void applyMineHit(auto& state) {
  state.score.minesHit += 1;
  state.score.combo = 0;
  applyLife(state, -0.16);
  recomputePoints(state);
}

JudgeEvent makeHoldEndEvent(std::size_t index, HoldResult result) {
  JudgeEvent event;
  event.kind = EventKind::HoldEnd;
  event.noteIndex = index;
  event.hold = result;
  event.error = Milliseconds{0};
  return event;
}

void finalizeHold(auto& state, std::size_t index, HoldResult result, std::vector<JudgeEvent>& events) {
  state.noteStates[index].holdActive = false;
  state.noteStates[index].holdFinalized = true;
  if (result == HoldResult::Ok) {
    applyHoldOk(state);
  } else {
    applyHoldNg(state);
  }
  events.push_back(makeHoldEndEvent(index, result));
}

}  // namespace

std::vector<TimedNote> buildTimedNotes(const Chart& chart) {
  const TimingMap map(chart.bpms, chart.offset);
  std::vector<TimedNote> timed;
  timed.reserve(chart.notes.size());
  for (std::size_t i = 0; i < chart.notes.size(); ++i) {
    const Note& note = chart.notes[i];
    TimedNote timedNote;
    timedNote.time = map.timeAt(note.beat);
    timedNote.lane = note.lane;
    timedNote.kind = note.kind;
    timedNote.holdEnd = note.kind == NoteKind::Hold ? map.timeAt(note.beat + note.holdBeats) : timedNote.time;
    timedNote.chartIndex = i;
    timed.push_back(timedNote);
  }
  std::stable_sort(timed.begin(), timed.end(),
                   [](const TimedNote& a, const TimedNote& b) { return a.time.value < b.time.value; });
  return timed;
}

JudgeEngine::JudgeEngine(std::vector<TimedNote> notes, JudgeWindows windows) : state_(std::make_unique<State>()) {
  state_->notes = std::move(notes);
  state_->windows = windows;
  state_->noteStates.resize(state_->notes.size());
  for (const TimedNote& note : state_->notes) {
    if (note.kind == NoteKind::Tap || note.kind == NoteKind::Hold) {
      state_->maxRawPoints += 3;
    }
    if (note.kind == NoteKind::Hold) {
      state_->maxRawPoints += 3;
    }
  }
}

JudgeEngine::~JudgeEngine() = default;

JudgeEngine::JudgeEngine(JudgeEngine&& other) noexcept = default;

JudgeEngine& JudgeEngine::operator=(JudgeEngine&& other) noexcept = default;

std::vector<JudgeEvent> JudgeEngine::feed(const InputEvent& event) {
  if (state_ == nullptr) {
    return std::vector<JudgeEvent>{};
  }
  if (state_->hasLastTime && event.time < state_->lastTime) {
    state_->score.droppedEvents += 1;
    return std::vector<JudgeEvent>{};
  }
  state_->hasLastTime = true;
  state_->lastTime = event.time;
  const std::size_t index = laneIndex(event.lane);
  std::vector<JudgeEvent> events;

  if (event.pressed) {
    if (!state_->pressed[index]) {
      state_->pressStart[index] = event.time;
    }
    state_->pressed[index] = true;

    for (std::size_t i = 0; i < state_->notes.size(); ++i) {
      const TimedNote& note = state_->notes[i];
      if (note.kind != NoteKind::Mine || note.lane != event.lane || state_->noteStates[i].mineResolved) {
        continue;
      }
      if (absDiff(event.time.value, note.time.value) <= state_->windows.mine.value) {
        state_->noteStates[i].mineResolved = true;
        applyMineHit(*state_);
        JudgeEvent mineEvent;
        mineEvent.kind = EventKind::MineHit;
        mineEvent.noteIndex = i;
        mineEvent.error = Milliseconds{0};
        events.push_back(mineEvent);
      }
    }

    std::size_t best = state_->notes.size();
    for (std::size_t i = 0; i < state_->notes.size(); ++i) {
      const TimedNote& note = state_->notes[i];
      if ((note.kind != NoteKind::Tap && note.kind != NoteKind::Hold) || note.lane != event.lane ||
          state_->noteStates[i].headJudged) {
        continue;
      }
      if (absDiff(event.time.value, note.time.value) > state_->windows.boo.value) {
        continue;
      }
      if (best == state_->notes.size() || note.time.value < state_->notes[best].time.value) {
        best = i;
      }
    }
    if (best != state_->notes.size()) {
      state_->noteStates[best].headJudged = true;
      const TimedNote& note = state_->notes[best];
      const Judgement judgement = judgementFor(absDiff(event.time.value, note.time.value), state_->windows);
      if (note.kind == NoteKind::Hold) {
        state_->noteStates[best].holdActive = true;
      }
      applyJudgement(*state_, judgement);
      JudgeEvent tapEvent;
      tapEvent.kind = EventKind::Tap;
      tapEvent.noteIndex = best;
      tapEvent.judgement = judgement;
      tapEvent.error = Milliseconds{event.time.value - note.time.value};
      events.push_back(tapEvent);
    }
    return events;
  }

  const bool wasPressed = state_->pressed[index];
  const Milliseconds pressStart = state_->pressStart[index];
  if (wasPressed) {
    for (std::size_t i = 0; i < state_->notes.size(); ++i) {
      const TimedNote& note = state_->notes[i];
      if (note.kind != NoteKind::Mine || note.lane != event.lane || state_->noteStates[i].mineResolved) {
        continue;
      }
      if (pressStart.value <= note.time.value + state_->windows.mine.value &&
          event.time.value >= note.time.value - state_->windows.mine.value) {
        state_->noteStates[i].mineResolved = true;
        applyMineHit(*state_);
        JudgeEvent mineEvent;
        mineEvent.kind = EventKind::MineHit;
        mineEvent.noteIndex = i;
        mineEvent.error = Milliseconds{0};
        events.push_back(mineEvent);
      }
    }
    for (std::size_t i = 0; i < state_->notes.size(); ++i) {
      const TimedNote& note = state_->notes[i];
      if (note.kind != NoteKind::Hold || note.lane != event.lane || !state_->noteStates[i].holdActive ||
          state_->noteStates[i].holdFinalized) {
        continue;
      }
      if (event.time.value < note.holdEnd.value - state_->windows.holdReleaseGrace.value) {
        finalizeHold(*state_, i, HoldResult::Ng, events);
      } else if (event.time.value >= note.holdEnd.value) {
        finalizeHold(*state_, i, HoldResult::Ok, events);
      }
    }
  }
  state_->pressed[index] = false;
  return events;
}

std::vector<JudgeEvent> JudgeEngine::advance(Milliseconds now) {
  if (state_ == nullptr) {
    return std::vector<JudgeEvent>{};
  }
  if (state_->hasLastTime && now < state_->lastTime) {
    state_->score.droppedEvents += 1;
    return std::vector<JudgeEvent>{};
  }
  state_->hasLastTime = true;
  state_->lastTime = now;

  struct Action {
    Milliseconds deadline;
    std::size_t index;
    int type;  // 0 mine, 1 tap miss, 2 hold miss, 3 hold ok
  };
  std::vector<Action> actions;
  for (std::size_t i = 0; i < state_->notes.size(); ++i) {
    const TimedNote& note = state_->notes[i];
    const std::size_t lane = laneIndex(note.lane);
    if (note.kind == NoteKind::Mine) {
      if (!state_->noteStates[i].mineResolved && state_->pressed[lane] &&
          state_->pressStart[lane].value <= note.time.value + state_->windows.mine.value &&
          now.value >= note.time.value - state_->windows.mine.value) {
        actions.push_back(Action{Milliseconds{note.time.value - state_->windows.mine.value}, i, 0});
      }
    } else if (note.kind == NoteKind::Tap) {
      if (!state_->noteStates[i].headJudged && now.value > note.time.value + state_->windows.boo.value) {
        actions.push_back(Action{Milliseconds{note.time.value + state_->windows.boo.value}, i, 1});
      }
    } else if (note.kind == NoteKind::Hold) {
      if (!state_->noteStates[i].headJudged && now.value > note.time.value + state_->windows.boo.value) {
        actions.push_back(Action{Milliseconds{note.time.value + state_->windows.boo.value}, i, 2});
      } else if (state_->noteStates[i].headJudged && !state_->noteStates[i].holdFinalized &&
                 now.value >= note.holdEnd.value) {
        actions.push_back(Action{note.holdEnd, i, 3});
      }
    }
  }
  std::sort(actions.begin(), actions.end(), [](const Action& a, const Action& b) {
    if (a.deadline.value != b.deadline.value) {
      return a.deadline.value < b.deadline.value;
    }
    return a.index < b.index;
  });

  std::vector<JudgeEvent> events;
  for (const Action& action : actions) {
    const TimedNote& note = state_->notes[action.index];
    if (action.type == 0) {
      if (state_->noteStates[action.index].mineResolved) {
        continue;
      }
      const std::size_t lane = laneIndex(note.lane);
      if (!state_->pressed[lane] || state_->pressStart[lane].value > note.time.value + state_->windows.mine.value) {
        continue;
      }
      state_->noteStates[action.index].mineResolved = true;
      applyMineHit(*state_);
      JudgeEvent mineEvent;
      mineEvent.kind = EventKind::MineHit;
      mineEvent.noteIndex = action.index;
      mineEvent.error = Milliseconds{0};
      events.push_back(mineEvent);
    } else if (action.type == 1) {
      if (state_->noteStates[action.index].headJudged) {
        continue;
      }
      state_->noteStates[action.index].headJudged = true;
      applyJudgement(*state_, Judgement::Miss);
      JudgeEvent missEvent;
      missEvent.kind = EventKind::Tap;
      missEvent.noteIndex = action.index;
      missEvent.judgement = Judgement::Miss;
      missEvent.error = Milliseconds{0};
      events.push_back(missEvent);
    } else if (action.type == 2) {
      if (state_->noteStates[action.index].headJudged) {
        continue;
      }
      state_->noteStates[action.index].headJudged = true;
      applyJudgement(*state_, Judgement::Miss);
      JudgeEvent missEvent;
      missEvent.kind = EventKind::Tap;
      missEvent.noteIndex = action.index;
      missEvent.judgement = Judgement::Miss;
      missEvent.error = Milliseconds{0};
      events.push_back(missEvent);
      finalizeHold(*state_, action.index, HoldResult::Ng, events);
    } else {
      if (!state_->noteStates[action.index].headJudged || state_->noteStates[action.index].holdFinalized) {
        continue;
      }
      finalizeHold(*state_, action.index, HoldResult::Ok, events);
    }
  }

  for (std::size_t i = 0; i < state_->notes.size(); ++i) {
    const TimedNote& note = state_->notes[i];
    if (note.kind == NoteKind::Mine && !state_->noteStates[i].mineResolved &&
        now.value > note.time.value + state_->windows.mine.value) {
      state_->noteStates[i].mineResolved = true;
    }
  }
  return events;
}

const Score& JudgeEngine::score() const noexcept {
  static const Score emptyScore{};
  if (state_ == nullptr) {
    return emptyScore;
  }
  return state_->score;
}

bool JudgeEngine::finished() const noexcept {
  if (state_ == nullptr || state_->notes.empty()) {
    return true;
  }
  for (std::size_t i = 0; i < state_->notes.size(); ++i) {
    const TimedNote& note = state_->notes[i];
    const auto& noteState = state_->noteStates[i];
    if (note.kind == NoteKind::Mine) {
      if (!noteState.mineResolved) {
        return false;
      }
    } else if (note.kind == NoteKind::Hold) {
      if (!noteState.headJudged || !noteState.holdFinalized) {
        return false;
      }
    } else if (!noteState.headJudged) {
      return false;
    }
  }
  return true;
}

}  // namespace ddr
