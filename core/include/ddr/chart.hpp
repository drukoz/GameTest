#pragma once
#include <compare>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>
#include "ddr/result.hpp"
namespace ddr {
struct Milliseconds {
  std::int64_t value{0};
  friend auto operator<=>(const Milliseconds&, const Milliseconds&) = default;
};
enum class Lane : std::uint8_t { Left = 0, Down = 1, Up = 2, Right = 3 };
inline constexpr std::size_t kLaneCount = 4;
enum class NoteKind : std::uint8_t { Tap = 0, Hold = 1, Mine = 2 };
enum class Difficulty : std::uint8_t { Beginner = 0, Easy = 1, Medium = 2, Hard = 3, Expert = 4 };

struct BpmSegment {
  double startBeat{0.0};
  double bpm{120.0};
  friend bool operator==(const BpmSegment&, const BpmSegment&) = default;
};
struct Note {
  double beat{0.0};
  Lane lane{Lane::Left};
  NoteKind kind{NoteKind::Tap};
  double holdBeats{0.0};  // > 0 only for Hold, 0 otherwise
  friend bool operator==(const Note&, const Note&) = default;
};
struct Chart {
  std::string title;
  std::string artist;
  std::string author;      // who made the step pattern
  std::string audioFile;   // path relative to the .ddrchart file
  Milliseconds offset{};   // audio time of beat 0
  Difficulty difficulty{Difficulty::Medium};
  std::uint8_t meter{5};   // 1..20
  std::vector<BpmSegment> bpms;  // sorted, first startBeat == 0
  std::vector<Note> notes;       // sorted by (beat, lane)
  friend bool operator==(const Chart&, const Chart&) = default;
};

class TimingMap {
 public:
  // bpms must be non-empty, sorted, first startBeat == 0, every bpm > 0 (caller validates; chart parsing guarantees it).
  TimingMap(std::vector<BpmSegment> bpms, Milliseconds offset);
  [[nodiscard]] double beatAt(Milliseconds audioTime) const;   // may be negative before beat 0
  [[nodiscard]] double beatAtSeconds(double audioSeconds) const;
  [[nodiscard]] Milliseconds timeAt(double beat) const;        // rounded to nearest ms
  [[nodiscard]] double secondsAt(double beat) const;
 private:
  std::vector<BpmSegment> bpms_;
  std::vector<double> segmentStartSeconds_;
  double offsetSeconds_;
};

enum class ChartErrorCode : std::uint8_t { Io = 0, InvalidJson = 1, UnsupportedVersion = 2, MissingField = 3, WrongType = 4, InvalidValue = 5 };
struct ChartError {
  ChartErrorCode code;
  std::string message;  // names the field, e.g. "notes[3].holdBeats must be > 0 for hold"
};
[[nodiscard]] Result<Chart, ChartError> parseChart(std::string_view json);
[[nodiscard]] std::string serializeChart(const Chart& chart);  // pretty-printed, 2-space indent
[[nodiscard]] Result<Chart, ChartError> loadChartFile(const std::filesystem::path& path);
[[nodiscard]] Result<bool, ChartError> saveChartFile(const std::filesystem::path& path, const Chart& chart);
}  // namespace ddr
