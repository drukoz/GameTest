#include "ddr/chart.hpp"

#include <cmath>
#include <cstddef>

namespace ddr {
namespace {

std::size_t segmentIndexForBeat(const std::vector<BpmSegment>& bpms, double beat) {
  std::size_t index = 0;
  for (std::size_t i = 0; i < bpms.size(); ++i) {
    if (beat < bpms[i].startBeat) {
      break;
    }
    index = i;
  }
  return index;
}

std::size_t segmentIndexForRelativeSeconds(const std::vector<double>& segmentStartSeconds, double relativeSeconds) {
  std::size_t index = 0;
  for (std::size_t i = 0; i < segmentStartSeconds.size(); ++i) {
    if (relativeSeconds < segmentStartSeconds[i]) {
      break;
    }
    index = i;
  }
  return index;
}

}  // namespace

TimingMap::TimingMap(std::vector<BpmSegment> bpms, Milliseconds offset)
    : bpms_(std::move(bpms)), offsetSeconds_(static_cast<double>(offset.value) / 1000.0) {
  if (bpms_.empty()) {
    bpms_.push_back(BpmSegment{0.0, 120.0});
  }
  segmentStartSeconds_.reserve(bpms_.size());
  segmentStartSeconds_.push_back(0.0);
  for (std::size_t i = 1; i < bpms_.size(); ++i) {
    const double previousDuration = (bpms_[i].startBeat - bpms_[i - 1].startBeat) * 60.0 / bpms_[i - 1].bpm;
    segmentStartSeconds_.push_back(segmentStartSeconds_[i - 1] + previousDuration);
  }
}

double TimingMap::beatAt(Milliseconds audioTime) const {
  return beatAtSeconds(static_cast<double>(audioTime.value) / 1000.0);
}

double TimingMap::beatAtSeconds(double audioSeconds) const {
  const double relativeSeconds = audioSeconds - offsetSeconds_;
  const std::size_t index = segmentIndexForRelativeSeconds(segmentStartSeconds_, relativeSeconds);
  return bpms_[index].startBeat + (relativeSeconds - segmentStartSeconds_[index]) * bpms_[index].bpm / 60.0;
}

Milliseconds TimingMap::timeAt(double beat) const {
  const long long milliseconds = std::llround(secondsAt(beat) * 1000.0);
  return Milliseconds{static_cast<std::int64_t>(milliseconds)};
}

double TimingMap::secondsAt(double beat) const {
  const std::size_t index = segmentIndexForBeat(bpms_, beat);
  const double relativeSeconds = segmentStartSeconds_[index] + (beat - bpms_[index].startBeat) * 60.0 / bpms_[index].bpm;
  return offsetSeconds_ + relativeSeconds;
}

}  // namespace ddr
