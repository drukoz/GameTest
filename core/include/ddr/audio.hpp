#pragma once
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>
#include "ddr/result.hpp"
namespace ddr {
struct PcmBuffer {
  std::uint32_t sampleRate{44100};
  std::uint16_t channels{2};
  std::vector<float> samples;  // interleaved, -1..1
  [[nodiscard]] std::size_t frameCount() const noexcept { return channels == 0 ? 0 : samples.size() / channels; }
  [[nodiscard]] double durationSeconds() const noexcept { return sampleRate == 0 ? 0.0 : static_cast<double>(frameCount()) / sampleRate; }
};
enum class AudioFormat : std::uint8_t { Wav = 0, Mp3 = 1, Flac = 2, OggVorbis = 3 };
enum class AudioErrorCode : std::uint8_t { FileNotFound = 0, UnsupportedFormat = 1, Corrupt = 2, TooLong = 3 };
struct AudioError { AudioErrorCode code; std::string message; };
struct DecodedAudio { AudioFormat format; PcmBuffer pcm; };
inline constexpr double kMaxAudioSeconds = 20.0 * 60.0;
[[nodiscard]] Result<DecodedAudio, AudioError> decodeAudioFile(const std::filesystem::path& path);
[[nodiscard]] Result<DecodedAudio, AudioError> decodeAudioMemory(std::span<const std::uint8_t> bytes);
}  // namespace ddr
