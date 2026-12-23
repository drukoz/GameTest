#include "ddr/analysis.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace ddr {
namespace {

constexpr double kReferenceSampleRate = 44100.0;
constexpr std::size_t kReferenceFrameSize = 1024;
constexpr double kPi = 3.14159265358979323846;

struct FluxResult {
  std::vector<float> flux;
  std::size_t frameSize{0};
  std::size_t hop{0};
  std::uint32_t sampleRate{0};
};

std::size_t scaledFrameSize(std::uint32_t sampleRate) {
  const double desired =
      static_cast<double>(kReferenceFrameSize) * static_cast<double>(sampleRate) / kReferenceSampleRate;
  std::size_t size = 16;
  while (static_cast<double>(size * 2U) <= desired) {
    size <<= 1U;
  }
  return size;
}

void fftPackedInPlace(std::vector<float>& real, std::vector<float>& imag,
                      std::vector<float>& scratchReal, std::vector<float>& scratchImag,
                      const std::vector<std::size_t>& reversal, const std::vector<float>& cosTable,
                      const std::vector<float>& sinTable, const std::vector<std::size_t>& bases) {
  const std::size_t n = real.size();
  for (std::size_t i = 0; i < n; ++i) {
    scratchReal[i] = real[reversal[i]];
    scratchImag[i] = imag[reversal[i]];
  }
  real.swap(scratchReal);
  imag.swap(scratchImag);
  std::size_t length = 1U;
  for (const std::size_t baseSize : bases) {
    length *= baseSize;
    const std::size_t stride = n / length;
    if (baseSize == 2U) {
      const std::size_t half = length / 2U;
      for (std::size_t base = 0; base < n; base += length) {
        for (std::size_t j = 0; j < half; ++j) {
          const float wr = cosTable[j * stride];
          const float wi = sinTable[j * stride];
          const std::size_t evenIndex = base + j;
          const std::size_t oddIndex = base + j + half;
          const float oddReal = real[oddIndex];
          const float oddImag = imag[oddIndex];
          const float rotatedReal = oddReal * wr - oddImag * wi;
          const float rotatedImag = oddReal * wi + oddImag * wr;
          const float evenReal = real[evenIndex];
          const float evenImag = imag[evenIndex];
          real[evenIndex] = evenReal + rotatedReal;
          imag[evenIndex] = evenImag + rotatedImag;
          real[oddIndex] = evenReal - rotatedReal;
          imag[oddIndex] = evenImag - rotatedImag;
        }
      }
    } else {
      const std::size_t quarter = length / 4U;
      for (std::size_t base = 0; base < n; base += length) {
        for (std::size_t j = 0; j < quarter; ++j) {
          const std::size_t t1 = j * stride;
          const float w1Real = cosTable[t1];
          const float w1Imag = sinTable[t1];
          const float w2Real = cosTable[2U * t1];
          const float w2Imag = sinTable[2U * t1];
          const float w3Real = cosTable[3U * t1];
          const float w3Imag = sinTable[3U * t1];
          const float a0Real = real[base + j];
          const float a0Imag = imag[base + j];
          const float b1Real = real[base + j + quarter];
          const float b1Imag = imag[base + j + quarter];
          const float b2Real = real[base + j + 2U * quarter];
          const float b2Imag = imag[base + j + 2U * quarter];
          const float b3Real = real[base + j + 3U * quarter];
          const float b3Imag = imag[base + j + 3U * quarter];
          const float a1Real = b1Real * w1Real - b1Imag * w1Imag;
          const float a1Imag = b1Real * w1Imag + b1Imag * w1Real;
          const float a2Real = b2Real * w2Real - b2Imag * w2Imag;
          const float a2Imag = b2Real * w2Imag + b2Imag * w2Real;
          const float a3Real = b3Real * w3Real - b3Imag * w3Imag;
          const float a3Imag = b3Real * w3Imag + b3Imag * w3Real;
          real[base + j] = a0Real + a1Real + a2Real + a3Real;
          imag[base + j] = a0Imag + a1Imag + a2Imag + a3Imag;
          real[base + j + quarter] = a0Real + a1Imag - a2Real - a3Imag;
          imag[base + j + quarter] = a0Imag - a1Real - a2Imag + a3Real;
          real[base + j + 2U * quarter] = a0Real - a1Real + a2Real - a3Real;
          imag[base + j + 2U * quarter] = a0Imag - a1Imag + a2Imag - a3Imag;
          real[base + j + 3U * quarter] = a0Real - a1Imag - a2Real + a3Imag;
          imag[base + j + 3U * quarter] = a0Imag + a1Real - a2Imag - a3Real;
        }
      }
    }
  }
}

FluxResult computeFlux(const PcmBuffer& pcm) {
  FluxResult result;
  if (pcm.sampleRate == 0U || pcm.channels == 0U || pcm.samples.empty()) {
    return result;
  }
  result.sampleRate = pcm.sampleRate;
  result.frameSize = scaledFrameSize(pcm.sampleRate);
  result.hop = result.frameSize / 2U;
  if (result.hop == 0U) {
    result.hop = 1U;
  }
  const std::size_t frameCount = pcm.frameCount();
  if (frameCount == 0U) {
    return result;
  }

  std::vector<float> mono(frameCount, 0.0F);
  for (std::size_t frame = 0; frame < frameCount; ++frame) {
    double sum = 0.0;
    for (std::uint16_t channel = 0; channel < pcm.channels; ++channel) {
      sum += static_cast<double>(pcm.samples[frame * static_cast<std::size_t>(pcm.channels) + channel]);
    }
    mono[frame] = static_cast<float>(sum / static_cast<double>(pcm.channels));
  }

  std::vector<float> window(result.frameSize, 0.0F);
  for (std::size_t i = 0; i < result.frameSize; ++i) {
    window[i] = static_cast<float>(0.5 * (1.0 - std::cos(2.0 * kPi * static_cast<double>(i) /
                                                          static_cast<double>(result.frameSize))));
  }

  const std::size_t halfSize = result.frameSize / 2U;
  std::vector<std::size_t> bases;
  {
    std::size_t remaining = halfSize;
    bases.push_back(2U);
    remaining /= 2U;
    while (remaining > 1U) {
      if (remaining % 4U == 0U) {
        bases.push_back(4U);
        remaining /= 4U;
      } else {
        bases.push_back(2U);
        remaining /= 2U;
      }
    }
  }
  std::vector<std::size_t> reversal(halfSize, 0U);
  for (std::size_t i = 0; i < halfSize; ++i) {
    std::vector<std::size_t> digits(bases.size(), 0U);
    std::size_t value = i;
    for (std::size_t d = 0; d < bases.size(); ++d) {
      digits[d] = value % bases[d];
      value /= bases[d];
    }
    std::size_t permuted = 0U;
    std::size_t place = 1U;
    for (std::size_t d = bases.size(); d-- > 0U;) {
      permuted += digits[d] * place;
      place *= bases[d];
    }
    reversal[i] = permuted;
  }
  std::vector<float> stageCos(halfSize, 1.0F);
  std::vector<float> stageSin(halfSize, 0.0F);
  for (std::size_t j = 0; j < halfSize; ++j) {
    const double angle = -2.0 * kPi * static_cast<double>(j) / static_cast<double>(halfSize);
    stageCos[j] = static_cast<float>(std::cos(angle));
    stageSin[j] = static_cast<float>(std::sin(angle));
  }
  std::vector<float> fullCos(halfSize, 1.0F);
  std::vector<float> fullSin(halfSize, 0.0F);
  for (std::size_t k = 0; k < halfSize; ++k) {
    const double angle = -2.0 * kPi * static_cast<double>(k) / static_cast<double>(result.frameSize);
    fullCos[k] = static_cast<float>(std::cos(angle));
    fullSin[k] = static_cast<float>(std::sin(angle));
  }

  const std::size_t binCount = halfSize + 1U;
  std::vector<float> packedReal(halfSize, 0.0F);
  std::vector<float> packedImag(halfSize, 0.0F);
  std::vector<float> scratchReal(halfSize, 0.0F);
  std::vector<float> scratchImag(halfSize, 0.0F);
  std::vector<float> previous(binCount, 0.0F);
  std::vector<float> magnitude(binCount, 0.0F);
  result.flux.reserve(frameCount / result.hop + 1U);
  bool firstFrame = true;
  for (std::size_t start = 0; start < frameCount; start += result.hop) {
    for (std::size_t k = 0; k < halfSize; ++k) {
      const std::size_t evenIndex = start + 2U * k;
      const std::size_t oddIndex = evenIndex + 1U;
      packedReal[k] = evenIndex < frameCount ? mono[evenIndex] * window[2U * k] : 0.0F;
      packedImag[k] = oddIndex < frameCount ? mono[oddIndex] * window[2U * k + 1U] : 0.0F;
    }
    fftPackedInPlace(packedReal, packedImag, scratchReal, scratchImag, reversal, stageCos, stageSin, bases);
    for (std::size_t k = 0; k < halfSize; ++k) {
      const std::size_t mirror = k == 0U ? 0U : halfSize - k;
      const float evenReal = 0.5F * (packedReal[k] + packedReal[mirror]);
      const float evenImag = 0.5F * (packedImag[k] - packedImag[mirror]);
      const float oddReal = 0.5F * (packedImag[k] + packedImag[mirror]);
      const float oddImag = -0.5F * (packedReal[k] - packedReal[mirror]);
      const float rotatedReal = fullCos[k] * oddReal - fullSin[k] * oddImag;
      const float rotatedImag = fullCos[k] * oddImag + fullSin[k] * oddReal;
      const float realPart = evenReal + rotatedReal;
      const float imagPart = evenImag + rotatedImag;
      magnitude[k] = std::sqrt(realPart * realPart + imagPart * imagPart);
    }
    magnitude[halfSize] = std::abs(packedReal[0] - packedImag[0]);
    if (firstFrame) {
      result.flux.push_back(0.0F);
      firstFrame = false;
    } else {
      float flux = 0.0F;
      for (std::size_t k = 0; k < binCount; ++k) {
        if (magnitude[k] > previous[k]) {
          flux += magnitude[k] - previous[k];
        }
      }
      result.flux.push_back(flux);
    }
    previous.swap(magnitude);
  }
  return result;
}

float interpolateFlux(const std::vector<float>& flux, double position) {
  if (position <= 0.0) {
    return flux.front();
  }
  if (position >= static_cast<double>(flux.size() - 1U)) {
    return flux.back();
  }
  const std::size_t lower = static_cast<std::size_t>(std::floor(position));
  const double fraction = position - static_cast<double>(lower);
  return static_cast<float>(static_cast<double>(flux[lower]) * (1.0 - fraction) +
                            static_cast<double>(flux[lower + 1U]) * fraction);
}

}  // namespace

std::vector<Milliseconds> detectOnsets(const PcmBuffer& pcm) {
  const FluxResult result = computeFlux(pcm);
  std::vector<Milliseconds> onsets;
  if (result.flux.size() < 3U || result.hop == 0U || result.sampleRate == 0U) {
    return onsets;
  }
  const double framesPerSecond = static_cast<double>(result.sampleRate) / static_cast<double>(result.hop);
  std::size_t radius = static_cast<std::size_t>(std::llround(0.5 * framesPerSecond));
  radius = std::clamp<std::size_t>(radius, 8U, 128U);
  const std::size_t minDistance =
      std::max<std::size_t>(2U, static_cast<std::size_t>(std::llround(0.09 * framesPerSecond)));

  std::vector<float> windowValues;
  windowValues.reserve(2U * radius + 1U);
  std::size_t lastPicked = 0;
  bool havePicked = false;
  for (std::size_t i = 1; i + 1U < result.flux.size(); ++i) {
    if (result.flux[i] <= 0.0F || result.flux[i] <= result.flux[i - 1U] || result.flux[i] < result.flux[i + 1U]) {
      continue;
    }
    if (havePicked && i < lastPicked + minDistance) {
      continue;
    }
    const std::size_t begin = i > radius ? i - radius : 0U;
    const std::size_t end = std::min(result.flux.size(), i + radius + 1U);
    windowValues.clear();
    for (std::size_t j = begin; j < end; ++j) {
      windowValues.push_back(result.flux[j]);
    }
    std::sort(windowValues.begin(), windowValues.end());
    const float median = windowValues[windowValues.size() / 2U];
    if (result.flux[i] <= median * 1.5F) {
      continue;
    }
    double delta = 0.0;
    const double denominator =
        static_cast<double>(result.flux[i - 1U]) - 2.0 * static_cast<double>(result.flux[i]) +
        static_cast<double>(result.flux[i + 1U]);
    if (denominator != 0.0) {
      delta = 0.5 * (static_cast<double>(result.flux[i - 1U]) - static_cast<double>(result.flux[i + 1U])) /
              denominator;
      delta = std::clamp(delta, -0.5, 0.5);
    }
    const double seconds = ((static_cast<double>(i) + delta) * static_cast<double>(result.hop) +
                            static_cast<double>(result.frameSize) / 2.0) /
                           static_cast<double>(result.sampleRate);
    onsets.push_back(Milliseconds{std::llround(seconds * 1000.0)});
    lastPicked = i;
    havePicked = true;
  }
  return onsets;
}

std::optional<TempoEstimate> estimateTempo(const PcmBuffer& pcm) {
  if (pcm.sampleRate == 0U || pcm.channels == 0U || pcm.samples.empty()) {
    return std::nullopt;
  }
  if (pcm.durationSeconds() < 5.0) {
    return std::nullopt;
  }
  const FluxResult result = computeFlux(pcm);
  if (result.flux.size() < 3U || result.hop == 0U) {
    return std::nullopt;
  }
  float maxFlux = 0.0F;
  for (const float value : result.flux) {
    maxFlux = std::max(maxFlux, value);
  }
  if (!(maxFlux > 1e-12F)) {
    return std::nullopt;
  }

  constexpr std::size_t kUpsampleFactor = 4U;
  const std::size_t upsampledSize = (result.flux.size() - 1U) * kUpsampleFactor + 1U;
  std::vector<double> envelope(upsampledSize, 0.0);
  for (std::size_t j = 0; j < upsampledSize; ++j) {
    envelope[j] = static_cast<double>(
        interpolateFlux(result.flux, static_cast<double>(j) / static_cast<double>(kUpsampleFactor)));
  }
  double mean = 0.0;
  for (const double value : envelope) {
    mean += value;
  }
  mean /= static_cast<double>(upsampledSize);
  double variance = 0.0;
  for (double& value : envelope) {
    value -= mean;
    variance += value * value;
  }
  variance /= static_cast<double>(upsampledSize);
  if (!(variance > 1e-18)) {
    return std::nullopt;
  }

  const double framesPerSecond = static_cast<double>(result.sampleRate) / static_cast<double>(result.hop);
  const std::size_t minLag = static_cast<std::size_t>(
      std::ceil((60.0 / 200.0) * framesPerSecond * static_cast<double>(kUpsampleFactor)));
  const std::size_t maxLag = static_cast<std::size_t>(
      std::floor((60.0 / 70.0) * framesPerSecond * static_cast<double>(kUpsampleFactor)));
  if (minLag == 0U || maxLag <= minLag || maxLag >= upsampledSize) {
    return std::nullopt;
  }

  std::vector<double> autocorrelation(maxLag - minLag + 1U, 0.0);
  for (std::size_t lag = minLag; lag <= maxLag; ++lag) {
    double sum = 0.0;
    const std::size_t limit = upsampledSize - lag;
    for (std::size_t t = 0; t < limit; ++t) {
      sum += envelope[t] * envelope[t + lag];
    }
    autocorrelation[lag - minLag] =
        (sum / static_cast<double>(limit)) / variance;
  }

  std::size_t bestIndex = 0;
  double bestScore = -std::numeric_limits<double>::infinity();
  for (std::size_t index = 0; index < autocorrelation.size(); ++index) {
    const double bpm = 60.0 * framesPerSecond * static_cast<double>(kUpsampleFactor) /
                       static_cast<double>(minLag + index);
    const double weight = bpm >= 90.0 && bpm <= 180.0 ? 1.0 : 0.7;
    const double score = autocorrelation[index] * weight;
    if (score > bestScore) {
      bestScore = score;
      bestIndex = index;
    }
  }
  const double confidence = std::clamp(autocorrelation[bestIndex], 0.0, 1.0);
  if (confidence < 0.2) {
    return std::nullopt;
  }

  double refinedLag = static_cast<double>(minLag + bestIndex);
  if (bestIndex > 0 && bestIndex + 1U < autocorrelation.size()) {
    const double previous = autocorrelation[bestIndex - 1U];
    const double current = autocorrelation[bestIndex];
    const double next = autocorrelation[bestIndex + 1U];
    const double denominator = previous - 2.0 * current + next;
    if (denominator != 0.0) {
      refinedLag += std::clamp(0.5 * (previous - next) / denominator, -1.0, 1.0);
    }
  }
  const double bpm =
      60.0 * framesPerSecond * static_cast<double>(kUpsampleFactor) / refinedLag;
  const double periodFrames = refinedLag / static_cast<double>(kUpsampleFactor);
  const double periodSeconds = periodFrames / framesPerSecond;

  double bestPhase = 0.0;
  double bestPhaseScore = -std::numeric_limits<double>::infinity();
  const double phaseStep = 0.25 / framesPerSecond;
  for (double phase = 0.0; phase < periodSeconds; phase += phaseStep) {
    double sum = 0.0;
    std::size_t count = 0;
    for (double time = phase; time <= (static_cast<double>(result.flux.size() - 1U) *
                                        static_cast<double>(result.hop) +
                                       static_cast<double>(result.frameSize) / 2.0) /
                                          static_cast<double>(result.sampleRate);
         time += periodSeconds) {
      const double position = (time * static_cast<double>(result.sampleRate) -
                               static_cast<double>(result.frameSize) / 2.0) /
                              static_cast<double>(result.hop);
      if (position < 0.0 || position > static_cast<double>(result.flux.size() - 1U)) {
        continue;
      }
      sum += static_cast<double>(interpolateFlux(result.flux, position));
      ++count;
    }
    if (count == 0U) {
      continue;
    }
    const double score = sum / static_cast<double>(count);
    if (score > bestPhaseScore) {
      bestPhaseScore = score;
      bestPhase = phase;
    }
  }
  if (!std::isfinite(bestPhaseScore)) {
    return std::nullopt;
  }
  TempoEstimate estimate;
  estimate.bpm = bpm;
  estimate.firstBeat = Milliseconds{std::llround(bestPhase * 1000.0)};
  estimate.confidence = confidence;
  return estimate;
}

}  // namespace ddr
