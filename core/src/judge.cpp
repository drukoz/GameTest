#include "ddr/judge.hpp"

#include <utility>

namespace ddr {

struct JudgeEngine::State {
  std::vector<TimedNote> notes;
  JudgeWindows windows;
  Score score;
};

std::vector<TimedNote> buildTimedNotes(const Chart&) { return std::vector<TimedNote>{}; }

JudgeEngine::JudgeEngine(std::vector<TimedNote> notes, JudgeWindows windows) : state_(std::make_unique<State>()) {
  state_->notes = std::move(notes);
  state_->windows = windows;
}

JudgeEngine::~JudgeEngine() = default;

JudgeEngine::JudgeEngine(JudgeEngine&& other) noexcept = default;

JudgeEngine& JudgeEngine::operator=(JudgeEngine&& other) noexcept = default;

std::vector<JudgeEvent> JudgeEngine::feed(const InputEvent&) { return std::vector<JudgeEvent>{}; }

std::vector<JudgeEvent> JudgeEngine::advance(Milliseconds) { return std::vector<JudgeEvent>{}; }

const Score& JudgeEngine::score() const noexcept {
  static const Score emptyScore{};
  if (state_ == nullptr) {
    return emptyScore;
  }
  return state_->score;
}

bool JudgeEngine::finished() const noexcept { return state_ == nullptr || state_->notes.empty(); }

}  // namespace ddr
