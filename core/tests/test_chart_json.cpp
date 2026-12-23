#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

#include "ddr/chart.hpp"

namespace {

const char* const kValidJson =
    R"({"version":1,"title":"T","artist":"A","audioFile":"song.ogg","offsetMs":120,"difficulty":"medium","meter":6,"bpms":[{"beat":0,"bpm":128.0}],"notes":[{"beat":4.0,"lane":"left","kind":"tap"}]})";

std::string replaceOnce(std::string text, std::string_view from, std::string_view to) {
  const std::size_t pos = text.find(from);
  REQUIRE(pos != std::string::npos);
  text.replace(pos, from.size(), to);
  return text;
}

void expectError(std::string_view json, ddr::ChartErrorCode code, std::string_view field) {
  const ddr::Result<ddr::Chart, ddr::ChartError> result = ddr::parseChart(json);
  REQUIRE_FALSE(result.hasValue());
  REQUIRE(result.error() != nullptr);
  CHECK(result.error()->code == code);
  CHECK(result.error()->message.find(field) != std::string::npos);
}

ddr::Chart sampleChart() {
  ddr::Chart chart;
  chart.title = "Unicod\xc3\xa9 \xe2\x9c\x93 Song";
  chart.artist = "Someone \xe6\xbc\xa2";
  chart.author = "me";
  chart.audioFile = "song.ogg";
  chart.offset = ddr::Milliseconds{120};
  chart.difficulty = ddr::Difficulty::Expert;
  chart.meter = 13;
  chart.bpms = {{0.0, 128.0}, {64.0, 140.0}, {128.0, 96.5}};
  chart.notes = {
      {4.0, ddr::Lane::Left, ddr::NoteKind::Tap, 0.0},
      {4.5, ddr::Lane::Up, ddr::NoteKind::Hold, 2.0},
      {6.0, ddr::Lane::Down, ddr::NoteKind::Tap, 0.0},
      {6.0, ddr::Lane::Right, ddr::NoteKind::Mine, 0.0},
      {8.25, ddr::Lane::Right, ddr::NoteKind::Hold, 0.75},
  };
  return chart;
}

}  // namespace

TEST_CASE("parseChart parses contract example") {
  const ddr::Result<ddr::Chart, ddr::ChartError> result = ddr::parseChart(
      R"({
        "version": 1,
        "title": "My Song", "artist": "Someone", "author": "me",
        "audioFile": "song.ogg",
        "offsetMs": 120,
        "difficulty": "medium",
        "meter": 6,
        "bpms": [ { "beat": 0, "bpm": 128.0 }, { "beat": 64, "bpm": 140.0 } ],
        "notes": [
          { "beat": 4.0, "lane": "left",  "kind": "tap" },
          { "beat": 4.5, "lane": "up",    "kind": "hold", "holdBeats": 2.0 },
          { "beat": 6.0, "lane": "right", "kind": "mine" }
        ]
      })");
  REQUIRE(result.hasValue());
  const ddr::Chart& chart = *result.value();
  CHECK(chart.title == "My Song");
  CHECK(chart.artist == "Someone");
  CHECK(chart.author == "me");
  CHECK(chart.audioFile == "song.ogg");
  CHECK(chart.offset == ddr::Milliseconds{120});
  CHECK(chart.difficulty == ddr::Difficulty::Medium);
  CHECK(chart.meter == 6);
  REQUIRE(chart.bpms.size() == 2);
  CHECK(chart.bpms[0] == ddr::BpmSegment{0.0, 128.0});
  CHECK(chart.bpms[1] == ddr::BpmSegment{64.0, 140.0});
  REQUIRE(chart.notes.size() == 3);
  CHECK(chart.notes[0] == ddr::Note{4.0, ddr::Lane::Left, ddr::NoteKind::Tap, 0.0});
  CHECK(chart.notes[1] == ddr::Note{4.5, ddr::Lane::Up, ddr::NoteKind::Hold, 2.0});
  CHECK(chart.notes[2] == ddr::Note{6.0, ddr::Lane::Right, ddr::NoteKind::Mine, 0.0});
}

TEST_CASE("author defaults to empty when absent") {
  const ddr::Result<ddr::Chart, ddr::ChartError> result = ddr::parseChart(kValidJson);
  REQUIRE(result.hasValue());
  CHECK(result.value()->author.empty());
}

TEST_CASE("serialize and parse round trip preserves chart") {
  const ddr::Chart chart = sampleChart();
  const std::string serialized = ddr::serializeChart(chart);
  CHECK_FALSE(serialized.empty());
  const ddr::Result<ddr::Chart, ddr::ChartError> result = ddr::parseChart(serialized);
  REQUIRE(result.hasValue());
  CHECK(*result.value() == chart);
}

TEST_CASE("serializeChart sorts notes by beat then lane and omits holdBeats on taps") {
  ddr::Chart chart = sampleChart();
  chart.notes = {
      {6.0, ddr::Lane::Right, ddr::NoteKind::Tap, 0.0},
      {4.0, ddr::Lane::Up, ddr::NoteKind::Tap, 0.0},
      {4.0, ddr::Lane::Left, ddr::NoteKind::Tap, 0.0},
  };
  const ddr::Result<ddr::Chart, ddr::ChartError> result = ddr::parseChart(ddr::serializeChart(chart));
  REQUIRE(result.hasValue());
  REQUIRE(result.value()->notes.size() == 3);
  CHECK(result.value()->notes[0].lane == ddr::Lane::Left);
  CHECK(result.value()->notes[1].lane == ddr::Lane::Up);
  CHECK(result.value()->notes[2].lane == ddr::Lane::Right);
  CHECK(ddr::serializeChart(chart).find("\"holdBeats\"") == std::string::npos);
}

TEST_CASE("serializeChart is pretty printed with two-space indent") {
  const std::string serialized = ddr::serializeChart(sampleChart());
  CHECK(serialized.find("\n  \"title\"") != std::string::npos);
}

TEST_CASE("parseChart rejects malformed JSON") {
  expectError("{", ddr::ChartErrorCode::InvalidJson, "JSON");
  expectError("", ddr::ChartErrorCode::InvalidJson, "JSON");
  expectError("[]", ddr::ChartErrorCode::WrongType, "chart");
}

TEST_CASE("parseChart version handling") {
  expectError(replaceOnce(kValidJson, "\"version\":1", "\"version\":2"),
              ddr::ChartErrorCode::UnsupportedVersion, "version");
  expectError(replaceOnce(kValidJson, "\"version\":1,", ""), ddr::ChartErrorCode::MissingField,
              "version");
  expectError(replaceOnce(kValidJson, "\"version\":1", "\"version\":\"1\""),
              ddr::ChartErrorCode::WrongType, "version");
}

TEST_CASE("parseChart missing and wrongly typed top-level fields") {
  expectError(replaceOnce(kValidJson, "\"title\":\"T\",", ""), ddr::ChartErrorCode::MissingField,
              "title");
  expectError(replaceOnce(kValidJson, "\"title\":\"T\"", "\"title\":42"),
              ddr::ChartErrorCode::WrongType, "title");
  expectError(replaceOnce(kValidJson, "\"artist\":\"A\"", "\"artist\":null"),
              ddr::ChartErrorCode::WrongType, "artist");
  expectError(replaceOnce(kValidJson, "\"audioFile\":\"song.ogg\"", "\"audioFile\":7"),
              ddr::ChartErrorCode::WrongType, "audioFile");
  expectError(replaceOnce(kValidJson, "\"offsetMs\":120", "\"offsetMs\":120.5"),
              ddr::ChartErrorCode::WrongType, "offsetMs");
  expectError(replaceOnce(kValidJson, "\"meter\":6", "\"meter\":6.5"),
              ddr::ChartErrorCode::WrongType, "meter");
  expectError(replaceOnce(kValidJson, "\"bpms\":[{\"beat\":0,\"bpm\":128.0}]", "\"bpms\":{}"),
              ddr::ChartErrorCode::WrongType, "bpms");
  expectError(replaceOnce(kValidJson, "\"notes\":[{\"beat\":4.0,\"lane\":\"left\",\"kind\":\"tap\"}]",
                          "\"notes\":{}"),
              ddr::ChartErrorCode::WrongType, "notes");
}

TEST_CASE("parseChart rejects out-of-range integer fields") {
  expectError(replaceOnce(kValidJson, "\"offsetMs\":120", "\"offsetMs\":9223372036854775808"),
              ddr::ChartErrorCode::InvalidValue, "offsetMs");
  expectError(replaceOnce(kValidJson, "\"offsetMs\":120", "\"offsetMs\":18446744073709551615"),
              ddr::ChartErrorCode::InvalidValue, "offsetMs");
  expectError(replaceOnce(kValidJson, "\"version\":1", "\"version\":18446744073709551615"),
              ddr::ChartErrorCode::UnsupportedVersion, "version");
  expectError(replaceOnce(kValidJson, "\"bpms\":[{\"beat\":0,\"bpm\":128.0}]",
                          "\"bpms\":[{\"beat\":0,\"bpm\":128.0},{\"beat\":0,\"bpm\":140.0}]"),
              ddr::ChartErrorCode::InvalidValue, "bpms[1].beat");
  expectError(replaceOnce(kValidJson, "\"bpms\":[{\"beat\":0,\"bpm\":128.0}]",
                          "\"bpms\":[{\"beat\":0,\"bpm\":128.0},{\"beat\":64,\"bpm\":140.0},"
                          "{\"beat\":32,\"bpm\":120.0}]"),
              ddr::ChartErrorCode::InvalidValue, "bpms[2].beat");
}

TEST_CASE("parseChart rejects invalid difficulty, meter and bpms values") {
  expectError(replaceOnce(kValidJson, "\"medium\"", "\"extreme\""),
              ddr::ChartErrorCode::InvalidValue, "difficulty");
  expectError(replaceOnce(kValidJson, "\"medium\"", "3"), ddr::ChartErrorCode::WrongType,
              "difficulty");
  expectError(replaceOnce(kValidJson, "\"meter\":6", "\"meter\":0"),
              ddr::ChartErrorCode::InvalidValue, "meter");
  expectError(replaceOnce(kValidJson, "\"meter\":6", "\"meter\":21"),
              ddr::ChartErrorCode::InvalidValue, "meter");
  expectError(replaceOnce(kValidJson, "\"bpms\":[{\"beat\":0,\"bpm\":128.0}]", "\"bpms\":[]"),
              ddr::ChartErrorCode::InvalidValue, "bpms");
  expectError(replaceOnce(kValidJson, "\"bpm\":128.0", "\"bpm\":0"),
              ddr::ChartErrorCode::InvalidValue, "bpms[0].bpm");
  expectError(replaceOnce(kValidJson, "\"bpm\":128.0", "\"bpm\":-10.0"),
              ddr::ChartErrorCode::InvalidValue, "bpms[0].bpm");
  expectError(replaceOnce(kValidJson, "\"beat\":0", "\"beat\":4"),
              ddr::ChartErrorCode::InvalidValue, "bpms[0].beat");
  expectError(replaceOnce(kValidJson, "\"beat\":0,\"bpm\":128.0", "\"bpm\":128.0"),
              ddr::ChartErrorCode::MissingField, "bpms[0].beat");
  expectError(replaceOnce(kValidJson, "\"bpm\":128.0", "\"bpm\":\"fast\""),
              ddr::ChartErrorCode::WrongType, "bpms[0].bpm");
}

TEST_CASE("parseChart rejects invalid notes") {
  expectError(replaceOnce(kValidJson, "\"beat\":4.0", "\"beat\":-1.0"),
              ddr::ChartErrorCode::InvalidValue, "notes[0].beat");
  expectError(replaceOnce(kValidJson, "\"beat\":4.0", "\"beat\":\"4\""),
              ddr::ChartErrorCode::WrongType, "notes[0].beat");
  expectError(replaceOnce(kValidJson, "\"left\"", "\"center\""), ddr::ChartErrorCode::InvalidValue,
              "notes[0].lane");
  expectError(replaceOnce(kValidJson, "\"left\"", "0"), ddr::ChartErrorCode::WrongType,
              "notes[0].lane");
  expectError(replaceOnce(kValidJson, "\"tap\"", "\"slide\""), ddr::ChartErrorCode::InvalidValue,
              "notes[0].kind");
  expectError(replaceOnce(kValidJson, ",\"lane\":\"left\"", ""),
              ddr::ChartErrorCode::MissingField, "notes[0].lane");
  expectError(replaceOnce(kValidJson, "\"kind\":\"tap\"", "\"kind\":\"hold\""),
              ddr::ChartErrorCode::MissingField, "notes[0].holdBeats");
  expectError(replaceOnce(kValidJson, "\"kind\":\"tap\"",
                          "\"kind\":\"hold\",\"holdBeats\":0.0"),
              ddr::ChartErrorCode::InvalidValue, "notes[0].holdBeats");
  expectError(replaceOnce(kValidJson, "\"kind\":\"tap\"",
                          "\"kind\":\"hold\",\"holdBeats\":-1.0"),
              ddr::ChartErrorCode::InvalidValue, "notes[0].holdBeats");
  expectError(replaceOnce(kValidJson, "\"kind\":\"tap\"", "\"kind\":\"tap\",\"holdBeats\":1.0"),
              ddr::ChartErrorCode::InvalidValue, "notes[0].holdBeats");
  expectError(replaceOnce(kValidJson, "\"kind\":\"tap\"", "\"kind\":\"mine\",\"holdBeats\":2.0"),
              ddr::ChartErrorCode::InvalidValue, "notes[0].holdBeats");
}

TEST_CASE("parseChart accepts zero holdBeats on a tap") {
  const ddr::Result<ddr::Chart, ddr::ChartError> result =
      ddr::parseChart(replaceOnce(kValidJson, "\"kind\":\"tap\"",
                                  "\"kind\":\"tap\",\"holdBeats\":0.0"));
  REQUIRE(result.hasValue());
  REQUIRE(result.value()->notes.size() == 1);
  CHECK(result.value()->notes[0].holdBeats == 0.0);
}

TEST_CASE("chart file save and load round trip") {
  const std::filesystem::path path =
      std::filesystem::temp_directory_path() / "ddr_chart_json_roundtrip.ddrchart";
  std::filesystem::remove(path);
  const ddr::Chart chart = sampleChart();
  const ddr::Result<bool, ddr::ChartError> saved = ddr::saveChartFile(path, chart);
  REQUIRE(saved.hasValue());
  CHECK(*saved.value());
  const ddr::Result<ddr::Chart, ddr::ChartError> loaded = ddr::loadChartFile(path);
  REQUIRE(loaded.hasValue());
  CHECK(*loaded.value() == chart);
  std::filesystem::remove(path);
}

TEST_CASE("chart file IO errors use Io code") {
  const ddr::Result<ddr::Chart, ddr::ChartError> loaded =
      ddr::loadChartFile("missing-ddr-chart-file-9f3b2.ddrchart");
  REQUIRE_FALSE(loaded.hasValue());
  REQUIRE(loaded.error() != nullptr);
  CHECK(loaded.error()->code == ddr::ChartErrorCode::Io);

  const ddr::Result<bool, ddr::ChartError> saved =
      ddr::saveChartFile("no-such-directory-9f3b2/chart.ddrchart", sampleChart());
  REQUIRE_FALSE(saved.hasValue());
  REQUIRE(saved.error() != nullptr);
  CHECK(saved.error()->code == ddr::ChartErrorCode::Io);
}

TEST_CASE("loadChartFile propagates parse errors from file contents") {
  const std::filesystem::path path =
      std::filesystem::temp_directory_path() / "ddr_chart_json_bad.ddrchart";
  {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output << "{ not json";
  }
  const ddr::Result<ddr::Chart, ddr::ChartError> loaded = ddr::loadChartFile(path);
  REQUIRE_FALSE(loaded.hasValue());
  REQUIRE(loaded.error() != nullptr);
  CHECK(loaded.error()->code == ddr::ChartErrorCode::InvalidJson);
  std::filesystem::remove(path);
}

TEST_CASE("saveChartFile rejects invalid UTF-8 title and leaves existing file untouched") {
  const std::filesystem::path path =
      std::filesystem::temp_directory_path() / "ddr_chart_json_bad_utf8.ddrchart";
  {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output << "pre-existing contents";
  }
  ddr::Chart chart = sampleChart();
  chart.title = "Bad \xff\xfe title";
  const ddr::Result<bool, ddr::ChartError> saved = ddr::saveChartFile(path, chart);
  REQUIRE_FALSE(saved.hasValue());
  REQUIRE(saved.error() != nullptr);
  CHECK(saved.error()->code == ddr::ChartErrorCode::InvalidValue);
  CHECK(saved.error()->message.find("title") != std::string::npos);
  std::ifstream input(path, std::ios::binary);
  const std::string contents{std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
  CHECK(contents == "pre-existing contents");
  std::filesystem::remove(path);
}

TEST_CASE("serializeChart replaces invalid UTF-8 and stays parseable") {
  ddr::Chart chart = sampleChart();
  chart.title = "Bad \xff\xfe title";
  const std::string serialized = ddr::serializeChart(chart);
  CHECK_FALSE(serialized.empty());
  const ddr::Result<ddr::Chart, ddr::ChartError> parsed = ddr::parseChart(serialized);
  REQUIRE(parsed.hasValue());
}
