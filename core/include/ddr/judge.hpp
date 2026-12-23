#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>
#include "ddr/chart.hpp"
namespace ddr {
enum class Judgement : std::uint8_t { Marvelous = 0, Perfect = 1, Great = 2, Good = 3, Boo = 4, Miss = 5 };
inline constexpr std::size_t kJudgementCount = 6;
enum class HoldResult : std::uint8_t { Ok = 0, Ng = 1 };

struct JudgeWindows {  // half-widths, inclusive: |error| <= window
  Milliseconds marvelous{22}, perfect{45}, great{90}, good{135}, boo{180};
  Milliseconds mine{70};
  Milliseconds holdReleaseGrace{250};  // releasing within this of the hold end still counts as Ok
};
struct TimedNote {
  Milliseconds time{};
  Lane lane{Lane::Left};
  NoteKind kind{NoteKind::Tap};
  Milliseconds holdEnd{};  // == time unless Hold
  std::size_t chartIndex{0};
};
[[nodiscard]] std::vector<TimedNote> buildTimedNotes(const Chart& chart);

struct InputEvent { Milliseconds time{}; Lane lane{Lane::Left}; bool pressed{true}; };

enum class EventKind : std::uint8_t { Tap = 0, HoldEnd = 1, MineHit = 2 };
struct JudgeEvent {
  EventKind kind{EventKind::Tap};
  std::size_t noteIndex{0};       // index into the TimedNote vector
  Judgement judgement{Judgement::Miss};  // for Tap (also the head of a hold)
  HoldResult hold{HoldResult::Ok};       // for HoldEnd
  Milliseconds error{};           // press time - note time (negative = early); 0 for Miss/MineHit
};
struct Score {
  std::uint32_t combo{0}, maxCombo{0};
  std::uint64_t points{0};
  std::array<std::uint32_t, kJudgementCount> counts{};
  std::uint32_t holdsOk{0}, holdsNg{0}, minesHit{0};
  double life{0.5};   // 0..1
  bool failed{false};
  std::uint32_t droppedEvents{0};
};
class JudgeEngine {
 public:
  JudgeEngine(std::vector<TimedNote> notes, JudgeWindows windows = {});
  ~JudgeEngine();
  JudgeEngine(const JudgeEngine&) = delete;
  JudgeEngine& operator=(const JudgeEngine&) = delete;
  JudgeEngine(JudgeEngine&& other) noexcept;
  JudgeEngine& operator=(JudgeEngine&& other) noexcept;
  std::vector<JudgeEvent> feed(const InputEvent& event);
  std::vector<JudgeEvent> advance(Milliseconds now);
  [[nodiscard]] const Score& score() const noexcept;
  [[nodiscard]] bool finished() const noexcept;  // every note judged/finalized
 private:
  struct State;
  std::unique_ptr<State> state_;
};
}  // namespace ddr
