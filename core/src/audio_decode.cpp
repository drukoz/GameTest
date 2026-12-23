#include "ddr/audio.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#endif

#define DR_WAV_IMPLEMENTATION
#define DR_MP3_IMPLEMENTATION
#define DR_FLAC_IMPLEMENTATION
#include "dr_wav.h"
#include "dr_mp3.h"
#include "dr_flac.h"
#include "stb_vorbis.c"

#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace ddr {
namespace {

Result<DecodedAudio, AudioError> makeError(AudioErrorCode code, const char* message) {
  return Result<DecodedAudio, AudioError>::err(AudioError{code, message});
}

bool hasMagic(std::span<const std::uint8_t> bytes, std::size_t offset, std::string_view magic) {
  if (bytes.size() < offset + magic.size()) {
    return false;
  }
  for (std::size_t i = 0; i < magic.size(); ++i) {
    if (bytes[offset + i] != static_cast<std::uint8_t>(magic[i])) {
      return false;
    }
  }
  return true;
}

std::optional<AudioFormat> detectFormat(std::span<const std::uint8_t> bytes) {
  if (hasMagic(bytes, 0, "RIFF") && hasMagic(bytes, 8, "WAVE")) {
    return AudioFormat::Wav;
  }
  if (hasMagic(bytes, 0, "fLaC")) {
    return AudioFormat::Flac;
  }
  if (hasMagic(bytes, 0, "OggS")) {
    return AudioFormat::OggVorbis;
  }
  if (hasMagic(bytes, 0, "ID3")) {
    return AudioFormat::Mp3;
  }
  if (bytes.size() >= 2 && bytes[0] == 0xFF && (bytes[1] & 0xE0) == 0xE0) {
    return AudioFormat::Mp3;
  }
  return std::nullopt;
}

bool isTooLong(std::uint64_t frameCount, std::uint32_t sampleRate) {
  return sampleRate != 0 &&
         static_cast<double>(frameCount) / static_cast<double>(sampleRate) > kMaxAudioSeconds;
}

Result<DecodedAudio, AudioError> makeDecoded(AudioFormat format, const float* samples,
                                             std::uint64_t frameCount, unsigned int channels,
                                             unsigned int sampleRate) {
  if (samples == nullptr || frameCount == 0 || channels == 0 || sampleRate == 0) {
    return makeError(AudioErrorCode::Corrupt, "decoder returned no audio frames");
  }
  if (channels > std::numeric_limits<std::uint16_t>::max()) {
    return makeError(AudioErrorCode::Corrupt, "unsupported channel count");
  }
  if (frameCount > std::numeric_limits<std::size_t>::max() / static_cast<std::size_t>(channels)) {
    return makeError(AudioErrorCode::Corrupt, "decoded audio is too large");
  }
  if (isTooLong(frameCount, static_cast<std::uint32_t>(sampleRate))) {
    return makeError(AudioErrorCode::TooLong, "audio exceeds the maximum duration");
  }
  PcmBuffer pcm;
  pcm.sampleRate = static_cast<std::uint32_t>(sampleRate);
  pcm.channels = static_cast<std::uint16_t>(channels);
  const std::size_t sampleCount =
      static_cast<std::size_t>(frameCount) * static_cast<std::size_t>(channels);
  pcm.samples.assign(samples, samples + sampleCount);
  return Result<DecodedAudio, AudioError>::ok(DecodedAudio{format, std::move(pcm)});
}

struct WavBufferDeleter {
  void operator()(float* p) const noexcept { drwav_free(p, nullptr); }
};

struct Mp3BufferDeleter {
  void operator()(float* p) const noexcept { drmp3_free(p, nullptr); }
};

struct FlacBufferDeleter {
  void operator()(float* p) const noexcept { drflac_free(p, nullptr); }
};

struct VorbisDeleter {
  void operator()(stb_vorbis* p) const noexcept { stb_vorbis_close(p); }
};

Result<DecodedAudio, AudioError> decodeWav(std::span<const std::uint8_t> bytes) {
  unsigned int channels = 0;
  unsigned int sampleRate = 0;
  drwav_uint64 frameCount = 0;
  std::unique_ptr<float, WavBufferDeleter> samples(
      drwav_open_memory_and_read_pcm_frames_f32(bytes.data(), bytes.size(), &channels, &sampleRate,
                                                &frameCount, nullptr));
  if (samples == nullptr) {
    return makeError(AudioErrorCode::Corrupt, "failed to decode WAV audio");
  }
  return makeDecoded(AudioFormat::Wav, samples.get(), static_cast<std::uint64_t>(frameCount),
                     channels, sampleRate);
}

Result<DecodedAudio, AudioError> decodeMp3(std::span<const std::uint8_t> bytes) {
  drmp3_config config{};
  drmp3_uint64 frameCount = 0;
  std::unique_ptr<float, Mp3BufferDeleter> samples(
      drmp3_open_memory_and_read_pcm_frames_f32(bytes.data(), bytes.size(), &config, &frameCount,
                                                nullptr));
  if (samples == nullptr) {
    return makeError(AudioErrorCode::Corrupt, "failed to decode MP3 audio");
  }
  return makeDecoded(AudioFormat::Mp3, samples.get(), static_cast<std::uint64_t>(frameCount),
                     config.channels, config.sampleRate);
}

Result<DecodedAudio, AudioError> decodeFlac(std::span<const std::uint8_t> bytes) {
  unsigned int channels = 0;
  unsigned int sampleRate = 0;
  drflac_uint64 frameCount = 0;
  std::unique_ptr<float, FlacBufferDeleter> samples(
      drflac_open_memory_and_read_pcm_frames_f32(bytes.data(), bytes.size(), &channels, &sampleRate,
                                                 &frameCount, nullptr));
  if (samples == nullptr) {
    return makeError(AudioErrorCode::Corrupt, "failed to decode FLAC audio");
  }
  return makeDecoded(AudioFormat::Flac, samples.get(), static_cast<std::uint64_t>(frameCount),
                     channels, sampleRate);
}

Result<DecodedAudio, AudioError> decodeOggVorbis(std::span<const std::uint8_t> bytes) {
  if (bytes.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
    return makeError(AudioErrorCode::Corrupt, "audio data is too large");
  }
  int errorCode = 0;
  // stb_vorbis_open_memory requires unsigned char*, while the span holds uint8_t; both are byte types.
  std::unique_ptr<stb_vorbis, VorbisDeleter> decoder(stb_vorbis_open_memory(
      reinterpret_cast<const unsigned char*>(bytes.data()), static_cast<int>(bytes.size()),
      &errorCode, nullptr));
  if (decoder == nullptr) {
    return makeError(AudioErrorCode::Corrupt, "failed to decode Ogg Vorbis audio");
  }
  const stb_vorbis_info info = stb_vorbis_get_info(decoder.get());
  if (info.channels <= 0 || info.sample_rate == 0 ||
      info.channels > std::numeric_limits<std::uint16_t>::max()) {
    return makeError(AudioErrorCode::Corrupt, "decoder returned invalid stream info");
  }
  PcmBuffer pcm;
  pcm.sampleRate = static_cast<std::uint32_t>(info.sample_rate);
  pcm.channels = static_cast<std::uint16_t>(info.channels);
  constexpr std::size_t kChunkFrames = 4096;
  std::vector<float> chunk(kChunkFrames * static_cast<std::size_t>(pcm.channels));
  while (true) {
    const int framesRead = stb_vorbis_get_samples_float_interleaved(
        decoder.get(), static_cast<int>(pcm.channels), chunk.data(),
        static_cast<int>(chunk.size()));
    if (framesRead <= 0) {
      break;
    }
    if (framesRead > static_cast<int>(kChunkFrames)) {
      return makeError(AudioErrorCode::Corrupt, "decoder returned too many frames");
    }
    const std::size_t sampleCount =
        static_cast<std::size_t>(framesRead) * static_cast<std::size_t>(pcm.channels);
    pcm.samples.insert(pcm.samples.end(), chunk.data(), chunk.data() + sampleCount);
    if (isTooLong(static_cast<std::uint64_t>(pcm.frameCount()), pcm.sampleRate)) {
      return makeError(AudioErrorCode::TooLong, "audio exceeds the maximum duration");
    }
    if (framesRead < static_cast<int>(kChunkFrames)) {
      break;
    }
  }
  if (pcm.samples.empty()) {
    return makeError(AudioErrorCode::Corrupt, "decoder returned no audio frames");
  }
  return Result<DecodedAudio, AudioError>::ok(DecodedAudio{AudioFormat::OggVorbis, std::move(pcm)});
}

Result<DecodedAudio, AudioError> decodeMemoryImpl(std::span<const std::uint8_t> bytes) {
  const std::optional<AudioFormat> format = detectFormat(bytes);
  if (format == std::nullopt) {
    return makeError(AudioErrorCode::UnsupportedFormat, "unrecognized audio format");
  }
  switch (*format) {
    case AudioFormat::Wav:
      return decodeWav(bytes);
    case AudioFormat::Mp3:
      return decodeMp3(bytes);
    case AudioFormat::Flac:
      return decodeFlac(bytes);
    case AudioFormat::OggVorbis:
      return decodeOggVorbis(bytes);
  }
  return makeError(AudioErrorCode::UnsupportedFormat, "unrecognized audio format");
}

}  // namespace

Result<DecodedAudio, AudioError> decodeAudioFile(const std::filesystem::path& path) {
  try {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec) || ec) {
      return makeError(AudioErrorCode::FileNotFound, "audio file not found");
    }
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) {
      return makeError(AudioErrorCode::FileNotFound, "audio file not found");
    }
    const std::streampos end = input.tellg();
    if (end < 0) {
      return makeError(AudioErrorCode::Corrupt, "failed to read audio file");
    }
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(end));
    input.seekg(0);
    if (!bytes.empty()) {
      // std::istream::read requires char*, while the buffer holds uint8_t; both are byte types.
      input.read(reinterpret_cast<char*>(bytes.data()),
                 static_cast<std::streamsize>(bytes.size()));
      if (!input) {
        return makeError(AudioErrorCode::Corrupt, "failed to read audio file");
      }
    }
    return decodeAudioMemory(bytes);
  } catch (...) {
    return makeError(AudioErrorCode::Corrupt, "failed to read audio file");
  }
}

Result<DecodedAudio, AudioError> decodeAudioMemory(std::span<const std::uint8_t> bytes) {
  try {
    return decodeMemoryImpl(bytes);
  } catch (...) {
    return makeError(AudioErrorCode::Corrupt, "failed to decode audio");
  }
}

}  // namespace ddr
