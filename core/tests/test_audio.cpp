#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "dr_wav.h"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "ddr/audio.hpp"

namespace {

constexpr std::uint32_t kSampleRate = 44100;
constexpr std::size_t kFrameCount = 44100;
constexpr double kFrequency = 440.0;
constexpr double kPi = 3.14159265358979323846;

std::filesystem::path uniqueTempPath(const std::string& stem, const std::string& extension) {
  const std::string stamp =
      std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
  return std::filesystem::temp_directory_path() / (stem + "_" + stamp + extension);
}

struct TempFile {
  std::filesystem::path path;
  explicit TempFile(std::filesystem::path p) : path(std::move(p)) {}
  ~TempFile() {
    std::error_code ec;
    std::filesystem::remove(path, ec);
  }
  TempFile(const TempFile&) = delete;
  TempFile& operator=(const TempFile&) = delete;
};

void writeSineWav(const std::filesystem::path& path) {
  std::vector<drwav_int16> samples(kFrameCount * 2);
  for (std::size_t frame = 0; frame < kFrameCount; ++frame) {
    const double t = static_cast<double>(frame) / static_cast<double>(kSampleRate);
    const double value = std::sin(2.0 * kPi * kFrequency * t) * 0.5;
    const drwav_int16 sample = static_cast<drwav_int16>(std::lround(value * 32767.0));
    samples[frame * 2] = sample;
    samples[frame * 2 + 1] = sample;
  }
  const drwav_data_format format{drwav_container_riff, DR_WAVE_FORMAT_PCM, 2, kSampleRate, 16};
  drwav wav{};
  const std::string filename = path.string();
  REQUIRE(drwav_init_file_write(&wav, filename.c_str(), &format, nullptr) != 0);
  const drwav_uint64 written = drwav_write_pcm_frames(&wav, kFrameCount, samples.data());
  REQUIRE(written == static_cast<drwav_uint64>(kFrameCount));
  drwav_uninit(&wav);
}

void writeSilentWav(const std::filesystem::path& path, std::uint32_t sampleRate,
                    std::uint64_t frameCount) {
  const std::vector<drwav_int16> samples(static_cast<std::size_t>(frameCount), 0);
  const drwav_data_format format{drwav_container_riff, DR_WAVE_FORMAT_PCM, 1, sampleRate, 16};
  drwav wav{};
  const std::string filename = path.string();
  REQUIRE(drwav_init_file_write(&wav, filename.c_str(), &format, nullptr) != 0);
  const drwav_uint64 written = drwav_write_pcm_frames(&wav, frameCount, samples.data());
  REQUIRE(written == frameCount);
  drwav_uninit(&wav);
}

std::vector<std::uint8_t> readFileBytes(const std::filesystem::path& path) {
  std::ifstream input(path, std::ios::binary | std::ios::ate);
  REQUIRE(input);
  const std::streampos end = input.tellg();
  REQUIRE(end >= 0);
  std::vector<std::uint8_t> bytes(static_cast<std::size_t>(end));
  input.seekg(0);
  if (!bytes.empty()) {
    // std::istream::read requires char*, while the buffer holds uint8_t; both are byte types.
    input.read(reinterpret_cast<char*>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
    REQUIRE(input);
  }
  return bytes;
}

std::size_t countZeroCrossings(const ddr::PcmBuffer& pcm) {
  std::size_t crossings = 0;
  int previousSign = 0;
  for (std::size_t frame = 0; frame < pcm.frameCount(); ++frame) {
    const float sample = pcm.samples[frame * static_cast<std::size_t>(pcm.channels)];
    const int sign = sample > 0.0f ? 1 : (sample < 0.0f ? -1 : 0);
    if (sign != 0 && previousSign != 0 && sign != previousSign) {
      ++crossings;
    }
    if (sign != 0) {
      previousSign = sign;
    }
  }
  return crossings;
}

void checkError(const ddr::Result<ddr::DecodedAudio, ddr::AudioError>& result,
                ddr::AudioErrorCode code) {
  REQUIRE_FALSE(result.hasValue());
  REQUIRE(result.error() != nullptr);
  CHECK(result.error()->code == code);
}

std::filesystem::path fixturePath(const std::string& name) {
  const std::vector<std::filesystem::path> candidates{
      std::filesystem::path(__FILE__).parent_path() / "fixtures" / name,
      std::filesystem::path("core/tests/fixtures") / name,
      std::filesystem::path("../core/tests/fixtures") / name,
      std::filesystem::path("../../core/tests/fixtures") / name,
  };
  for (const std::filesystem::path& candidate : candidates) {
    std::error_code ec;
    if (std::filesystem::exists(candidate, ec) && !ec) {
      return candidate;
    }
  }
  return candidates.front();
}

void checkFixture(const std::string& name, ddr::AudioFormat format) {
  const ddr::Result<ddr::DecodedAudio, ddr::AudioError> result =
      ddr::decodeAudioFile(fixturePath(name));
  REQUIRE(result.hasValue());
  const ddr::DecodedAudio& decoded = *result.value();
  CHECK(decoded.format == format);
  CHECK(decoded.pcm.sampleRate == kSampleRate);
  CHECK(decoded.pcm.channels == 2);
  CHECK(decoded.pcm.frameCount() > 0);
  CHECK(decoded.pcm.durationSeconds() >= 0.9);
  CHECK(decoded.pcm.durationSeconds() <= 1.1);
}

}  // namespace

TEST_CASE("decodeAudioFile decodes a generated 440 Hz stereo WAV") {
  const TempFile temp(uniqueTempPath("ddr_audio_sine", ".wav"));
  writeSineWav(temp.path);

  const ddr::Result<ddr::DecodedAudio, ddr::AudioError> result = ddr::decodeAudioFile(temp.path);
  REQUIRE(result.hasValue());
  const ddr::DecodedAudio& decoded = *result.value();
  CHECK(decoded.format == ddr::AudioFormat::Wav);
  CHECK(decoded.pcm.sampleRate == kSampleRate);
  CHECK(decoded.pcm.channels == 2);
  CHECK(decoded.pcm.frameCount() == kFrameCount);
  CHECK(decoded.pcm.samples.size() == kFrameCount * 2);

  const double estimatedFrequency =
      static_cast<double>(countZeroCrossings(decoded.pcm)) / 2.0 / decoded.pcm.durationSeconds();
  CHECK(std::abs(estimatedFrequency - kFrequency) <= kFrequency * 0.02);

  const std::vector<std::uint8_t> bytes = readFileBytes(temp.path);
  const ddr::Result<ddr::DecodedAudio, ddr::AudioError> fromMemory =
      ddr::decodeAudioMemory(bytes);
  REQUIRE(fromMemory.hasValue());
  CHECK(fromMemory.value()->format == ddr::AudioFormat::Wav);
  CHECK(fromMemory.value()->pcm.frameCount() == kFrameCount);
}

TEST_CASE("decodeAudioFile detects format from magic bytes, not extension") {
  const TempFile temp(uniqueTempPath("ddr_audio_wav_named", ".mp3"));
  writeSineWav(temp.path);

  const ddr::Result<ddr::DecodedAudio, ddr::AudioError> result = ddr::decodeAudioFile(temp.path);
  REQUIRE(result.hasValue());
  CHECK(result.value()->format == ddr::AudioFormat::Wav);
  CHECK(result.value()->pcm.frameCount() == kFrameCount);
}

TEST_CASE("decodeAudioFile reports a missing file") {
  const std::filesystem::path missing =
      uniqueTempPath("ddr_audio_missing", ".wav");
  std::error_code ec;
  std::filesystem::remove(missing, ec);
  checkError(ddr::decodeAudioFile(missing), ddr::AudioErrorCode::FileNotFound);
}

TEST_CASE("decodeAudioMemory rejects random and empty bytes") {
  const std::vector<std::uint8_t> random{0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE, 0xF0};
  checkError(ddr::decodeAudioMemory(random), ddr::AudioErrorCode::UnsupportedFormat);
  const std::vector<std::uint8_t> empty;
  checkError(ddr::decodeAudioMemory(empty), ddr::AudioErrorCode::UnsupportedFormat);
}

TEST_CASE("decodeAudioFile rejects a truncated WAV") {
  const TempFile temp(uniqueTempPath("ddr_audio_truncated", ".wav"));
  writeSineWav(temp.path);
  std::error_code ec;
  std::filesystem::resize_file(temp.path, 20, ec);
  REQUIRE_FALSE(ec);
  checkError(ddr::decodeAudioFile(temp.path), ddr::AudioErrorCode::Corrupt);
}

TEST_CASE("decodeAudioFile decodes an MP3 fixture") {
  checkFixture("tone_440.mp3", ddr::AudioFormat::Mp3);
}

TEST_CASE("decodeAudioFile decodes an Ogg Vorbis fixture") {
  checkFixture("tone_440.ogg", ddr::AudioFormat::OggVorbis);
}

TEST_CASE("decodeAudioFile decodes a FLAC fixture") {
  checkFixture("tone_440.flac", ddr::AudioFormat::Flac);
}

TEST_CASE("decodeAudioFile rejects an empty file") {
  const TempFile temp(uniqueTempPath("ddr_audio_empty", ".wav"));
  {
    std::ofstream output(temp.path, std::ios::binary);
    REQUIRE(output);
  }
  checkError(ddr::decodeAudioFile(temp.path), ddr::AudioErrorCode::UnsupportedFormat);
}

TEST_CASE("decodeAudioFile rejects audio longer than 20 minutes") {
  const TempFile temp(uniqueTempPath("ddr_audio_too_long", ".wav"));
  constexpr std::uint32_t sampleRate = 8000;
  writeSilentWav(temp.path, sampleRate,
                 static_cast<std::uint64_t>(sampleRate) * 1201ULL);
  checkError(ddr::decodeAudioFile(temp.path), ddr::AudioErrorCode::TooLong);
}

TEST_CASE("decodeAudioMemory detects MP3 from a frame sync without an ID3 tag") {
  const std::vector<std::uint8_t> bytes = readFileBytes(fixturePath("tone_440.mp3"));
  REQUIRE(bytes.size() > 10);
  REQUIRE(bytes[0] == static_cast<std::uint8_t>('I'));
  REQUIRE(bytes[1] == static_cast<std::uint8_t>('D'));
  REQUIRE(bytes[2] == static_cast<std::uint8_t>('3'));
  const std::size_t id3Size =
      (static_cast<std::size_t>(bytes[6] & 0x7F) << 21) |
      (static_cast<std::size_t>(bytes[7] & 0x7F) << 14) |
      (static_cast<std::size_t>(bytes[8] & 0x7F) << 7) |
      static_cast<std::size_t>(bytes[9] & 0x7F);
  std::size_t offset = 10 + id3Size;
  if ((bytes[5] & 0x10) != 0) {
    offset += 10;
  }
  REQUIRE(offset + 2 <= bytes.size());
  REQUIRE(bytes[offset] == 0xFF);
  REQUIRE((bytes[offset + 1] & 0xE0) == 0xE0);

  const ddr::Result<ddr::DecodedAudio, ddr::AudioError> result =
      ddr::decodeAudioMemory(std::span<const std::uint8_t>(bytes.data() + offset, bytes.size() - offset));
  REQUIRE(result.hasValue());
  CHECK(result.value()->format == ddr::AudioFormat::Mp3);
  CHECK(result.value()->pcm.sampleRate == kSampleRate);
  CHECK(result.value()->pcm.channels == 2);
  CHECK(result.value()->pcm.frameCount() > 0);
}

TEST_CASE("decodeAudioMemory rejects truncated MP3, FLAC and Ogg fixtures") {
  for (const char* name : {"tone_440.mp3", "tone_440.flac", "tone_440.ogg"}) {
    const std::vector<std::uint8_t> bytes = readFileBytes(fixturePath(name));
    REQUIRE(bytes.size() > 12);
    checkError(ddr::decodeAudioMemory(std::span<const std::uint8_t>(bytes.data(), 12)),
               ddr::AudioErrorCode::Corrupt);
  }
}
