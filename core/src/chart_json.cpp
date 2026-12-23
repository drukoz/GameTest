#include "ddr/chart.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <string_view>
#include <utility>

#include <nlohmann/json.hpp>

namespace ddr {
namespace {

using Json = nlohmann::json;
using OrderedJson = nlohmann::ordered_json;

Result<const Json*, ChartError> requireField(const Json& object, std::string_view name, const std::string& path) {
  const auto it = object.find(name);
  if (it == object.end()) {
    return Result<const Json*, ChartError>::err(
        ChartError{ChartErrorCode::MissingField, path + " is missing"});
  }
  return Result<const Json*, ChartError>::ok(&*it);
}

Result<std::string, ChartError> readString(const Json& value, const std::string& path) {
  if (!value.is_string()) {
    return Result<std::string, ChartError>::err(
        ChartError{ChartErrorCode::WrongType, path + " must be a string"});
  }
  return Result<std::string, ChartError>::ok(value.get<std::string>());
}

Result<std::int64_t, ChartError> readInt64(const Json& value, const std::string& path) {
  if (value.is_number_unsigned()) {
    const std::uint64_t unsignedValue = value.get<std::uint64_t>();
    if (unsignedValue > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
      return Result<std::int64_t, ChartError>::err(
          ChartError{ChartErrorCode::InvalidValue, path + " is out of range"});
    }
    return Result<std::int64_t, ChartError>::ok(static_cast<std::int64_t>(unsignedValue));
  }
  if (value.is_number_integer()) {
    return Result<std::int64_t, ChartError>::ok(value.get<std::int64_t>());
  }
  return Result<std::int64_t, ChartError>::err(
      ChartError{ChartErrorCode::WrongType, path + " must be an integer"});
}

Result<double, ChartError> readNumber(const Json& value, const std::string& path) {
  if (!value.is_number()) {
    return Result<double, ChartError>::err(
        ChartError{ChartErrorCode::WrongType, path + " must be a number"});
  }
  return Result<double, ChartError>::ok(value.get<double>());
}

Result<Difficulty, ChartError> parseDifficulty(const std::string& text, const std::string& path) {
  if (text == "beginner") {
    return Result<Difficulty, ChartError>::ok(Difficulty::Beginner);
  }
  if (text == "easy") {
    return Result<Difficulty, ChartError>::ok(Difficulty::Easy);
  }
  if (text == "medium") {
    return Result<Difficulty, ChartError>::ok(Difficulty::Medium);
  }
  if (text == "hard") {
    return Result<Difficulty, ChartError>::ok(Difficulty::Hard);
  }
  if (text == "expert") {
    return Result<Difficulty, ChartError>::ok(Difficulty::Expert);
  }
  return Result<Difficulty, ChartError>::err(
      ChartError{ChartErrorCode::InvalidValue, path + " has unknown difficulty \"" + text + "\""});
}

Result<Lane, ChartError> parseLane(const std::string& text, const std::string& path) {
  if (text == "left") {
    return Result<Lane, ChartError>::ok(Lane::Left);
  }
  if (text == "down") {
    return Result<Lane, ChartError>::ok(Lane::Down);
  }
  if (text == "up") {
    return Result<Lane, ChartError>::ok(Lane::Up);
  }
  if (text == "right") {
    return Result<Lane, ChartError>::ok(Lane::Right);
  }
  return Result<Lane, ChartError>::err(
      ChartError{ChartErrorCode::InvalidValue, path + " has unknown lane \"" + text + "\""});
}

Result<NoteKind, ChartError> parseKind(const std::string& text, const std::string& path) {
  if (text == "tap") {
    return Result<NoteKind, ChartError>::ok(NoteKind::Tap);
  }
  if (text == "hold") {
    return Result<NoteKind, ChartError>::ok(NoteKind::Hold);
  }
  if (text == "mine") {
    return Result<NoteKind, ChartError>::ok(NoteKind::Mine);
  }
  return Result<NoteKind, ChartError>::err(
      ChartError{ChartErrorCode::InvalidValue, path + " has unknown kind \"" + text + "\""});
}

std::string_view difficultyName(Difficulty difficulty) {
  switch (difficulty) {
    case Difficulty::Beginner:
      return "beginner";
    case Difficulty::Easy:
      return "easy";
    case Difficulty::Medium:
      return "medium";
    case Difficulty::Hard:
      return "hard";
    case Difficulty::Expert:
      return "expert";
  }
  return "medium";
}

std::string_view laneName(Lane lane) {
  switch (lane) {
    case Lane::Left:
      return "left";
    case Lane::Down:
      return "down";
    case Lane::Up:
      return "up";
    case Lane::Right:
      return "right";
  }
  return "left";
}

std::string_view kindName(NoteKind kind) {
  switch (kind) {
    case NoteKind::Tap:
      return "tap";
    case NoteKind::Hold:
      return "hold";
    case NoteKind::Mine:
      return "mine";
  }
  return "tap";
}

bool noteLess(const Note& lhs, const Note& rhs) {
  if (lhs.beat != rhs.beat) {
    return lhs.beat < rhs.beat;
  }
  return lhs.lane < rhs.lane;
}

Result<BpmSegment, ChartError> parseBpmSegment(const Json& entry, std::size_t index) {
  const std::string path = "bpms[" + std::to_string(index) + "]";
  if (!entry.is_object()) {
    return Result<BpmSegment, ChartError>::err(
        ChartError{ChartErrorCode::WrongType, path + " must be an object"});
  }
  const Result<const Json*, ChartError> beatField = requireField(entry, "beat", path + ".beat");
  if (!beatField.hasValue()) {
    return Result<BpmSegment, ChartError>::err(*beatField.error());
  }
  const Result<double, ChartError> beat = readNumber(**beatField.value(), path + ".beat");
  if (!beat.hasValue()) {
    return Result<BpmSegment, ChartError>::err(*beat.error());
  }
  if (!std::isfinite(*beat.value())) {
    return Result<BpmSegment, ChartError>::err(
        ChartError{ChartErrorCode::InvalidValue, path + ".beat must be finite"});
  }
  const Result<const Json*, ChartError> bpmField = requireField(entry, "bpm", path + ".bpm");
  if (!bpmField.hasValue()) {
    return Result<BpmSegment, ChartError>::err(*bpmField.error());
  }
  const Result<double, ChartError> bpmValue = readNumber(**bpmField.value(), path + ".bpm");
  if (!bpmValue.hasValue()) {
    return Result<BpmSegment, ChartError>::err(*bpmValue.error());
  }
  if (!std::isfinite(*bpmValue.value()) || *bpmValue.value() <= 0.0) {
    return Result<BpmSegment, ChartError>::err(
        ChartError{ChartErrorCode::InvalidValue, path + ".bpm must be > 0"});
  }
  return Result<BpmSegment, ChartError>::ok(BpmSegment{*beat.value(), *bpmValue.value()});
}

Result<Note, ChartError> parseNote(const Json& entry, std::size_t index) {
  const std::string path = "notes[" + std::to_string(index) + "]";
  if (!entry.is_object()) {
    return Result<Note, ChartError>::err(
        ChartError{ChartErrorCode::WrongType, path + " must be an object"});
  }
  const Result<const Json*, ChartError> beatField = requireField(entry, "beat", path + ".beat");
  if (!beatField.hasValue()) {
    return Result<Note, ChartError>::err(*beatField.error());
  }
  const Result<double, ChartError> beat = readNumber(**beatField.value(), path + ".beat");
  if (!beat.hasValue()) {
    return Result<Note, ChartError>::err(*beat.error());
  }
  if (!std::isfinite(*beat.value()) || *beat.value() < 0.0) {
    return Result<Note, ChartError>::err(
        ChartError{ChartErrorCode::InvalidValue, path + ".beat must be >= 0"});
  }
  const Result<const Json*, ChartError> laneField = requireField(entry, "lane", path + ".lane");
  if (!laneField.hasValue()) {
    return Result<Note, ChartError>::err(*laneField.error());
  }
  const Result<std::string, ChartError> laneText = readString(**laneField.value(), path + ".lane");
  if (!laneText.hasValue()) {
    return Result<Note, ChartError>::err(*laneText.error());
  }
  const Result<Lane, ChartError> lane = parseLane(*laneText.value(), path + ".lane");
  if (!lane.hasValue()) {
    return Result<Note, ChartError>::err(*lane.error());
  }
  const Result<const Json*, ChartError> kindField = requireField(entry, "kind", path + ".kind");
  if (!kindField.hasValue()) {
    return Result<Note, ChartError>::err(*kindField.error());
  }
  const Result<std::string, ChartError> kindText = readString(**kindField.value(), path + ".kind");
  if (!kindText.hasValue()) {
    return Result<Note, ChartError>::err(*kindText.error());
  }
  const Result<NoteKind, ChartError> kind = parseKind(*kindText.value(), path + ".kind");
  if (!kind.hasValue()) {
    return Result<Note, ChartError>::err(*kind.error());
  }

  double holdBeats = 0.0;
  if (*kind.value() == NoteKind::Hold) {
    const Result<const Json*, ChartError> holdField =
        requireField(entry, "holdBeats", path + ".holdBeats");
    if (!holdField.hasValue()) {
      return Result<Note, ChartError>::err(*holdField.error());
    }
    const Result<double, ChartError> parsedHold = readNumber(**holdField.value(), path + ".holdBeats");
    if (!parsedHold.hasValue()) {
      return Result<Note, ChartError>::err(*parsedHold.error());
    }
    if (!std::isfinite(*parsedHold.value()) || *parsedHold.value() <= 0.0) {
      return Result<Note, ChartError>::err(ChartError{
          ChartErrorCode::InvalidValue, path + ".holdBeats must be > 0 for hold"});
    }
    holdBeats = *parsedHold.value();
  } else if (entry.contains("holdBeats")) {
    const auto holdIt = entry.find("holdBeats");
    const Result<double, ChartError> parsedHold = readNumber(*holdIt, path + ".holdBeats");
    if (!parsedHold.hasValue()) {
      return Result<Note, ChartError>::err(*parsedHold.error());
    }
    if (!std::isfinite(*parsedHold.value()) || *parsedHold.value() != 0.0) {
      return Result<Note, ChartError>::err(ChartError{
          ChartErrorCode::InvalidValue, path + ".holdBeats must be 0 for tap and mine notes"});
    }
  }
  return Result<Note, ChartError>::ok(
      Note{*beat.value(), *lane.value(), *kind.value(), holdBeats});
}

Result<Chart, ChartError> parseChartImpl(std::string_view jsonText) {
  Json root;
  try {
    root = Json::parse(jsonText);
  } catch (const Json::parse_error& error) {
    return Result<Chart, ChartError>::err(
        ChartError{ChartErrorCode::InvalidJson, std::string{"invalid JSON: "} + error.what()});
  }
  if (!root.is_object()) {
    return Result<Chart, ChartError>::err(
        ChartError{ChartErrorCode::WrongType, "chart must be a JSON object"});
  }

  const Result<const Json*, ChartError> versionField = requireField(root, "version", "version");
  if (!versionField.hasValue()) {
    return Result<Chart, ChartError>::err(*versionField.error());
  }
  const Json& version = **versionField.value();
  if (version.is_number_unsigned()) {
    const std::uint64_t versionValue = version.get<std::uint64_t>();
    if (versionValue != 1U) {
      return Result<Chart, ChartError>::err(ChartError{
          ChartErrorCode::UnsupportedVersion,
          "version must be 1, got " + std::to_string(versionValue)});
    }
  } else if (version.is_number_integer()) {
    const std::int64_t versionValue = version.get<std::int64_t>();
    if (versionValue != 1) {
      return Result<Chart, ChartError>::err(ChartError{
          ChartErrorCode::UnsupportedVersion,
          "version must be 1, got " + std::to_string(versionValue)});
    }
  } else {
    return Result<Chart, ChartError>::err(
        ChartError{ChartErrorCode::WrongType, "version must be an integer"});
  }

  Chart chart;
  const Result<const Json*, ChartError> titleField = requireField(root, "title", "title");
  if (!titleField.hasValue()) {
    return Result<Chart, ChartError>::err(*titleField.error());
  }
  const Result<std::string, ChartError> title = readString(**titleField.value(), "title");
  if (!title.hasValue()) {
    return Result<Chart, ChartError>::err(*title.error());
  }
  chart.title = *title.value();

  const Result<const Json*, ChartError> artistField = requireField(root, "artist", "artist");
  if (!artistField.hasValue()) {
    return Result<Chart, ChartError>::err(*artistField.error());
  }
  const Result<std::string, ChartError> artist = readString(**artistField.value(), "artist");
  if (!artist.hasValue()) {
    return Result<Chart, ChartError>::err(*artist.error());
  }
  chart.artist = *artist.value();

  if (root.contains("author")) {
    const auto authorIt = root.find("author");
    const Result<std::string, ChartError> author = readString(*authorIt, "author");
    if (!author.hasValue()) {
      return Result<Chart, ChartError>::err(*author.error());
    }
    chart.author = *author.value();
  }

  const Result<const Json*, ChartError> audioField = requireField(root, "audioFile", "audioFile");
  if (!audioField.hasValue()) {
    return Result<Chart, ChartError>::err(*audioField.error());
  }
  const Result<std::string, ChartError> audioFile = readString(**audioField.value(), "audioFile");
  if (!audioFile.hasValue()) {
    return Result<Chart, ChartError>::err(*audioFile.error());
  }
  chart.audioFile = *audioFile.value();

  const Result<const Json*, ChartError> offsetField = requireField(root, "offsetMs", "offsetMs");
  if (!offsetField.hasValue()) {
    return Result<Chart, ChartError>::err(*offsetField.error());
  }
  const Result<std::int64_t, ChartError> offset = readInt64(**offsetField.value(), "offsetMs");
  if (!offset.hasValue()) {
    return Result<Chart, ChartError>::err(*offset.error());
  }
  chart.offset = Milliseconds{*offset.value()};

  const Result<const Json*, ChartError> difficultyField =
      requireField(root, "difficulty", "difficulty");
  if (!difficultyField.hasValue()) {
    return Result<Chart, ChartError>::err(*difficultyField.error());
  }
  const Result<std::string, ChartError> difficultyText =
      readString(**difficultyField.value(), "difficulty");
  if (!difficultyText.hasValue()) {
    return Result<Chart, ChartError>::err(*difficultyText.error());
  }
  const Result<Difficulty, ChartError> difficulty = parseDifficulty(*difficultyText.value(), "difficulty");
  if (!difficulty.hasValue()) {
    return Result<Chart, ChartError>::err(*difficulty.error());
  }
  chart.difficulty = *difficulty.value();

  const Result<const Json*, ChartError> meterField = requireField(root, "meter", "meter");
  if (!meterField.hasValue()) {
    return Result<Chart, ChartError>::err(*meterField.error());
  }
  const Result<std::int64_t, ChartError> meter = readInt64(**meterField.value(), "meter");
  if (!meter.hasValue()) {
    return Result<Chart, ChartError>::err(*meter.error());
  }
  if (*meter.value() < 1 || *meter.value() > 20) {
    return Result<Chart, ChartError>::err(
        ChartError{ChartErrorCode::InvalidValue, "meter must be between 1 and 20"});
  }
  chart.meter = static_cast<std::uint8_t>(*meter.value());

  const Result<const Json*, ChartError> bpmsField = requireField(root, "bpms", "bpms");
  if (!bpmsField.hasValue()) {
    return Result<Chart, ChartError>::err(*bpmsField.error());
  }
  const Json& bpms = **bpmsField.value();
  if (!bpms.is_array()) {
    return Result<Chart, ChartError>::err(
        ChartError{ChartErrorCode::WrongType, "bpms must be an array"});
  }
  if (bpms.empty()) {
    return Result<Chart, ChartError>::err(
        ChartError{ChartErrorCode::InvalidValue, "bpms must not be empty"});
  }
  for (std::size_t index = 0; index < bpms.size(); ++index) {
    const Result<BpmSegment, ChartError> segment = parseBpmSegment(bpms.at(index), index);
    if (!segment.hasValue()) {
      return Result<Chart, ChartError>::err(*segment.error());
    }
    chart.bpms.push_back(*segment.value());
  }
  if (chart.bpms.front().startBeat != 0.0) {
    return Result<Chart, ChartError>::err(
        ChartError{ChartErrorCode::InvalidValue, "bpms[0].beat must be 0"});
  }
  for (std::size_t index = 1; index < chart.bpms.size(); ++index) {
    if (!(chart.bpms[index].startBeat > chart.bpms[index - 1].startBeat)) {
      return Result<Chart, ChartError>::err(ChartError{
          ChartErrorCode::InvalidValue,
          "bpms[" + std::to_string(index) +
              "].beat must be greater than bpms[" + std::to_string(index - 1) + "].beat"});
    }
  }

  const Result<const Json*, ChartError> notesField = requireField(root, "notes", "notes");
  if (!notesField.hasValue()) {
    return Result<Chart, ChartError>::err(*notesField.error());
  }
  const Json& notes = **notesField.value();
  if (!notes.is_array()) {
    return Result<Chart, ChartError>::err(
        ChartError{ChartErrorCode::WrongType, "notes must be an array"});
  }
  for (std::size_t index = 0; index < notes.size(); ++index) {
    const Result<Note, ChartError> note = parseNote(notes.at(index), index);
    if (!note.hasValue()) {
      return Result<Chart, ChartError>::err(*note.error());
    }
    chart.notes.push_back(*note.value());
  }
  std::stable_sort(chart.notes.begin(), chart.notes.end(), noteLess);
  return Result<Chart, ChartError>::ok(std::move(chart));
}

bool isValidUtf8(const std::string& text) {
  try {
    const Json value = text;
    (void)value.dump();
    return true;
  } catch (const Json::exception&) {
    return false;
  } catch (...) {
    return false;
  }
}

}  // namespace

Result<Chart, ChartError> parseChart(std::string_view json) {
  try {
    return parseChartImpl(json);
  } catch (const Json::exception& error) {
    return Result<Chart, ChartError>::err(
        ChartError{ChartErrorCode::InvalidJson, std::string{"invalid JSON: "} + error.what()});
  } catch (const std::exception& error) {
    return Result<Chart, ChartError>::err(
        ChartError{ChartErrorCode::InvalidJson, std::string{"invalid chart: "} + error.what()});
  } catch (...) {
    return Result<Chart, ChartError>::err(
        ChartError{ChartErrorCode::InvalidJson, "invalid chart"});
  }
}

std::string serializeChart(const Chart& chart) {
  try {
    OrderedJson root;
    root["version"] = 1;
    root["title"] = chart.title;
    root["artist"] = chart.artist;
    root["author"] = chart.author;
    root["audioFile"] = chart.audioFile;
    root["offsetMs"] = chart.offset.value;
    root["difficulty"] = std::string{difficultyName(chart.difficulty)};
    root["meter"] = static_cast<std::uint32_t>(chart.meter);

    OrderedJson bpms = OrderedJson::array();
    for (const BpmSegment& segment : chart.bpms) {
      OrderedJson entry;
      entry["beat"] = segment.startBeat;
      entry["bpm"] = segment.bpm;
      bpms.push_back(std::move(entry));
    }
    root["bpms"] = std::move(bpms);

    std::vector<Note> sortedNotes = chart.notes;
    std::stable_sort(sortedNotes.begin(), sortedNotes.end(), noteLess);
    OrderedJson notes = OrderedJson::array();
    for (const Note& note : sortedNotes) {
      OrderedJson entry;
      entry["beat"] = note.beat;
      entry["lane"] = std::string{laneName(note.lane)};
      entry["kind"] = std::string{kindName(note.kind)};
      if (note.kind == NoteKind::Hold) {
        entry["holdBeats"] = note.holdBeats;
      }
      notes.push_back(std::move(entry));
    }
    root["notes"] = std::move(notes);
    return root.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
  } catch (...) {
    return std::string{};
  }
}

Result<Chart, ChartError> loadChartFile(const std::filesystem::path& path) {
  try {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
      return Result<Chart, ChartError>::err(
          ChartError{ChartErrorCode::Io, "cannot open chart file: " + path.string()});
    }
    const std::string contents{std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
    if (input.bad()) {
      return Result<Chart, ChartError>::err(
          ChartError{ChartErrorCode::Io, "cannot read chart file: " + path.string()});
    }
    return parseChart(contents);
  } catch (const std::exception& error) {
    return Result<Chart, ChartError>::err(
        ChartError{ChartErrorCode::Io, std::string{"cannot load chart file: "} + error.what()});
  } catch (...) {
    return Result<Chart, ChartError>::err(
        ChartError{ChartErrorCode::Io, "cannot load chart file"});
  }
}

Result<bool, ChartError> saveChartFile(const std::filesystem::path& path, const Chart& chart) {
  try {
    const std::pair<std::string_view, const std::string*> stringFields[] = {
        {"title", &chart.title},
        {"artist", &chart.artist},
        {"author", &chart.author},
        {"audioFile", &chart.audioFile},
    };
    for (const auto& [fieldName, fieldValue] : stringFields) {
      if (!isValidUtf8(*fieldValue)) {
        return Result<bool, ChartError>::err(ChartError{
            ChartErrorCode::InvalidValue, std::string{fieldName} + " is not valid UTF-8"});
      }
    }
    const std::string contents = serializeChart(chart);
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
      return Result<bool, ChartError>::err(
          ChartError{ChartErrorCode::Io, "cannot open chart file for writing: " + path.string()});
    }
    output << contents;
    output.flush();
    if (!output) {
      return Result<bool, ChartError>::err(
          ChartError{ChartErrorCode::Io, "cannot write chart file: " + path.string()});
    }
    output.close();
    if (!output) {
      return Result<bool, ChartError>::err(
          ChartError{ChartErrorCode::Io, "cannot close chart file: " + path.string()});
    }
    return Result<bool, ChartError>::ok(true);
  } catch (const std::exception& error) {
    return Result<bool, ChartError>::err(
        ChartError{ChartErrorCode::Io, std::string{"cannot save chart file: "} + error.what()});
  } catch (...) {
    return Result<bool, ChartError>::err(
        ChartError{ChartErrorCode::Io, "cannot save chart file"});
  }
}

}  // namespace ddr
