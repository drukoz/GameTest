#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <cstdint>
#include <vector>

#include "ddr/audio.hpp"

TEST_CASE("audio stub returns errors") {
  const ddr::Result<ddr::DecodedAudio, ddr::AudioError> fromFile = ddr::decodeAudioFile("missing.ogg");
  REQUIRE_FALSE(fromFile.hasValue());
  REQUIRE(fromFile.error() != nullptr);
  const std::vector<std::uint8_t> bytes;
  const ddr::Result<ddr::DecodedAudio, ddr::AudioError> fromMemory = ddr::decodeAudioMemory(bytes);
  REQUIRE_FALSE(fromMemory.hasValue());
}
