#include "ddr/audio.hpp"

namespace ddr {

Result<DecodedAudio, AudioError> decodeAudioFile(const std::filesystem::path&) {
  return Result<DecodedAudio, AudioError>::err(AudioError{AudioErrorCode::FileNotFound, "audio decoding unavailable"});
}

Result<DecodedAudio, AudioError> decodeAudioMemory(std::span<const std::uint8_t>) {
  return Result<DecodedAudio, AudioError>::err(AudioError{AudioErrorCode::UnsupportedFormat, "audio decoding unavailable"});
}

}  // namespace ddr
