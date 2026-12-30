#pragma once

#include "../AudioDSPTools/dsp/ImpulseResponse.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>

namespace nam_acoustic
{
// Only the processing thread touches FIR history.
class Mixer
{
public:
  using Paths = std::array<std::string, 2>;
  using Changes = std::array<std::optional<std::string>, 2>; // nullopt keeps the slot, empty switches it off
  using Status = dsp::wav::LoadReturnCode;
  struct Result
  {
    int slot = 0;
    Status status = Status::SUCCESS;
  };
  struct Mix
  {
    double level = 1.; // linear amplitude, signed for polarity
    double pan = 0.; // -1 left to +1 right
  };

  Paths GetPaths() const
  {
    std::lock_guard<std::mutex> lock(mControlMutex);
    return mDesired ? mDesired->paths : Paths{};
  }

  // Control side. Validate the complete selection before publishing either slot.
  Result Select(const Changes& changes)
  {
    std::lock_guard<std::mutex> lock(mControlMutex);
    auto next = std::make_unique<Pair>();
    for (int i = 0; i < 2; ++i)
    {
      auto& path = next->paths[i];
      path = changes[i].value_or(mDesired ? mDesired->paths[i] : "");
      if (path.empty())
        continue;
      if (i && path == next->paths[0])
        next->irs[i] = next->irs[0];
      else if (mDesired)
        for (int j = 0; j < 2; ++j)
          if (path == mDesired->paths[j])
            next->irs[i] = mDesired->irs[j];
      if (next->irs[i])
        continue;
      try
      {
        dsp::ImpulseResponse::IRData data;
        auto status =
          dsp::wav::Load(std::filesystem::u8path(path).string().c_str(), data.mRawAudio, data.mRawAudioSampleRate);
        if (status != Status::SUCCESS)
          return {i, status};
        if (data.mRawAudio.empty() || !(data.mRawAudioSampleRate > 0.))
          return {i, Status::ERROR_INVALID_FILE};
        next->irs[i] = std::make_shared<IR>(data, mRate, mBlockSize);
      }
      catch (const std::exception&)
      {
        return {i, Status::ERROR_OTHER};
      }
    }
    if (!mDesired || next->paths != mDesired->paths)
    {
      try
      {
        PrepareSeries(*next);
      }
      catch (const std::exception&)
      {
        return {1, Status::ERROR_OTHER};
      }
      Publish(std::move(next));
    }
    return {};
  }

  // Host reset, with rendering stopped. Rebuild from retained samples (no disk I/O).
  void Reset(double rate, int maxFrames)
  {
    std::lock_guard<std::mutex> lock(mControlMutex);
    mRate = rate;
    mBlockSize = std::max(1, maxFrames);
    mRampLength = std::max(1, static_cast<int>(std::round(rate * 0.01)));
    auto next = std::make_unique<Pair>();
    if (mDesired)
    {
      next->paths = mDesired->paths;
      for (int i = 0; i < 2; ++i)
        if (mDesired->irs[i])
          next->irs[i] = i && mDesired->irs[i] == mDesired->irs[0]
                           ? next->irs[0]
                           : std::make_shared<IR>(mDesired->irs[i]->GetData(), rate, mBlockSize);
    }
    PrepareSeries(*next);
    mPending.store(nullptr);
    mActive = mPrevious = mDesired = nullptr;
    mOwned.clear();
    mDryHistory.count = mSeriesHistory.count = 0;
    mFadeRemaining = 0;
    mFirstBlock = true;
    Publish(std::move(next));
  }

  void Collect()
  {
    if (!mNeedsCollection.exchange(false))
      return;
    std::lock_guard<std::mutex> lock(mControlMutex);
    CollectRetired();
  }

  // Render into the host's one or two output buffers. Inputs and outputs may alias.
  void Process(double* input, double** out, int channels, int frames, const std::array<Mix, 2>& mix, bool enabled,
               double dryMix = 0., bool series = false, double makeup = 1.)
  {
    if (!frames || !channels)
      return;
    ++mBlock;
    if (!mFadeRemaining)
    {
      mPreviousSeries = mSeries;
      if (auto* next = mPending.exchange(nullptr))
      {
        mPrevious = mActive;
        mActive = next;
      }
      mSeries = series && mActive && mActive->seriesB;
      if (!mFirstBlock && (mPrevious || mSeries != mPreviousSeries))
        mFadeRemaining = mRampLength;
    }
    const double wetTarget = enabled ? 1. - dryMix : 0.;
    mWet.Set(wetTarget, mRampLength, mFirstBlock);
    mMakeup.Set(makeup, mRampLength, mFirstBlock);
    mFeed.Set(mix[0].level, mRampLength, mFirstBlock);
    for (int i = 0; i < 2; ++i)
      for (int c = 0; c < channels; ++c)
      {
        const double pan = channels == 1 ? 0. : (c == 0 ? mix[i].pan : -mix[i].pan);
        mGain[i][c].Set(mix[i].level * (1. - std::max(0., pan)), mRampLength, mFirstBlock);
      }
    mFirstBlock = false;
    const bool audible = wetTarget != 0. || mWet.value != 0.;
    if (!audible)
    {
      mSeriesHistory.count = 0;
      if (enabled && mActive && (mActive->irs[0] || mActive->irs[1]))
        mDryHistory.Remember(input, frames); // Prime the IRs when returning from fully dry.
      else
        mDryHistory.count = 0;
      mFadeRemaining = 0;
      RetirePrevious();
      for (int c = 0; c < channels; ++c)
        if (out[c] != input)
          std::copy_n(input, frames, out[c]);
      return;
    }
    // B needs the recent output of this particular A when switching from Parallel.
    if (!mActive || !mActive->seriesB || mActive->irs[0]->lastBlock != mBlock - 1 ||
        (mPrevious && mPrevious->irs[0] != mActive->irs[0]))
      mSeriesHistory.count = 0;
    const auto current = Render(mActive, input, frames, mSeries);
    const auto previous = mFadeRemaining
                            ? Render(mPrevious ? mPrevious : mActive, input, frames, mPreviousSeries)
                            : Signals{};
    if (mActive && mActive->seriesB)
      mSeriesHistory.Remember(current.mic[0], frames);
    // Keep recent input while the cabinet is live. A newly positioned mic can hear
    // the same sustained note immediately, including captures with delayed onsets.
    if (current.mic[0] || current.mic[1] || previous.mic[0] || previous.mic[1])
      mDryHistory.Remember(input, frames);
    else
      mDryHistory.count = 0;
    for (int f = 0; f < frames; ++f)
    {
      const double dry = input[f], wet = mWet.Next(), feed = mFeed.Next();
      const double trim = mMakeup.Next();
      const double oldWeight = static_cast<double>(mFadeRemaining) / mRampLength;
      for (int c = 0; c < channels; ++c)
      {
        const double a = mGain[0][c].Next(), b = mGain[1][c].Next();
        const double now = current.Sample(f, dry, a, b, feed, trim);
        const double before = oldWeight ? previous.Sample(f, dry, a, b, feed, trim) : now;
        const double cabinet = now + oldWeight * (before - now);
        out[c][f] = (1. - wet) * dry + wet * cabinet;
      }
      if (mFadeRemaining)
        --mFadeRemaining;
    }
    if (!mFadeRemaining)
      RetirePrevious();
  }

private:
  struct InputHistory
  {
    std::array<float, 8192> samples{}; // upstream maximum cabinet FIR length
    size_t end = 0, count = 0;
    void Remember(const double* input, size_t frames)
    {
      const size_t capacity = samples.size();
      const size_t length = std::min(frames, capacity);
      input += frames - length;
      const size_t first = std::min(length, capacity - end);
      std::copy_n(input, first, samples.begin() + end);
      std::copy_n(input + first, length - first, samples.begin());
      end = (end + length) % capacity;
      count = std::min(count + length, capacity);
    }
  };

  struct IR : dsp::ImpulseResponse
  {
    IR(const IRData& data, double rate, int maxFrames)
    : ImpulseResponse(data, rate)
    {
      // Prime the upstream convolver's output and history allocations before publication.
      std::vector<double> silence(maxFrames);
      auto* samples = silence.data();
      _PrepareBuffers(1, maxFrames);
      _UpdateHistory(&samples, 1, maxFrames);
    }
    double* Render(double* input, int frames, uint64_t block, const InputHistory& history)
    {
      if (lastBlock != block)
      {
        if (!lastBlock || block - lastBlock > 1)
        {
          mHistoryIndex = mHistoryRequired;
          const size_t count = std::min(mHistoryRequired, history.count);
          const size_t capacity = history.samples.size();
          const size_t start = (history.end + capacity - count) % capacity;
          const size_t first = std::min(count, capacity - start);
          auto dest = std::fill_n(mHistory.begin(), mHistoryRequired - count, 0.f);
          dest = std::copy_n(history.samples.begin() + start, first, dest);
          std::copy_n(history.samples.begin(), count - first, dest);
        }
        output = Process(&input, 1, frames)[0];
        lastBlock = block;
      }
      return output;
    }
    uint64_t lastBlock = 0;
    double* output = nullptr;
  };
  struct Pair
  {
    Paths paths;
    std::array<std::shared_ptr<IR>, 2> irs;
    std::unique_ptr<IR> seriesB;
    std::atomic<bool> retired{false};
  };
  void PrepareSeries(Pair& pair)
  {
    // A different input requires independent FIR state, including for identical files.
    if (pair.irs[0] && pair.irs[1])
      pair.seriesB = std::make_unique<IR>(pair.irs[1]->GetData(), mRate, mBlockSize);
  }

  struct Signals
  {
    std::array<double*, 2> mic{};
    bool series = false;
    double Sample(int frame, double dry, double a, double b, double feed, double trim) const
    {
      // Linear IRs allow the smoothed A gain to follow B, keeping B's history
      // independent of automation and routing changes.
      if (series)
        return trim * feed * b * mic[1][frame];
      if (!mic[0] && !mic[1])
        return dry;
      return trim * ((mic[0] ? a * mic[0][frame] : 0.) + (mic[1] ? b * mic[1][frame] : 0.));
    }
  };
  Signals Render(Pair* pair, double* input, int frames, bool series)
  {
    Signals signals;
    if (!pair)
      return signals;
    signals.series = series;
    if (pair->irs[0])
      signals.mic[0] = pair->irs[0]->Render(input, frames, mBlock, mDryHistory);
    if (series)
      signals.mic[1] = pair->seriesB->Render(signals.mic[0], frames, mBlock, mSeriesHistory);
    else if (pair->irs[1])
      signals.mic[1] = pair->irs[1]->Render(input, frames, mBlock, mDryHistory);
    return signals;
  }
  struct Ramp
  {
    double value = 0., target = 0., step = 0.;
    int remaining = 0;
    void Set(double next, int length, bool immediate)
    {
      if (immediate)
      {
        value = target = next;
        remaining = 0;
      }
      else if (next != target)
      {
        target = next;
        remaining = length;
        step = (target - value) / length;
      }
    }
    double Next()
    {
      if (remaining)
        value = --remaining ? value + step : target;
      return value;
    }
  };
  void RetirePrevious()
  {
    if (!mPrevious)
      return;
    mPrevious->retired.store(true);
    mPrevious = nullptr;
    mNeedsCollection.store(true);
  }
  void Publish(std::unique_ptr<Pair> next)
  {
    mOwned.push_back(std::move(next));
    mDesired = mOwned.back().get();
    if (auto* superseded = mPending.exchange(mDesired))
      superseded->retired.store(true);
    CollectRetired();
  }
  void CollectRetired()
  {
    mOwned.erase(
      std::remove_if(mOwned.begin(), mOwned.end(), [](const auto& p) { return p->retired.load(); }), mOwned.end());
  }
  mutable std::mutex mControlMutex;
  std::vector<std::unique_ptr<Pair>> mOwned;
  Pair* mDesired = nullptr;
  std::atomic<Pair*> mPending{nullptr};
  Pair* mActive = nullptr;
  Pair* mPrevious = nullptr;
  InputHistory mDryHistory, mSeriesHistory;
  bool mSeries = false, mPreviousSeries = false;
  std::atomic<bool> mNeedsCollection{false};
  Ramp mWet, mMakeup, mFeed, mGain[2][2];
  uint64_t mBlock = 0;
  double mRate = 48000.;
  int mBlockSize = 1024, mRampLength = 480, mFadeRemaining = 0;
  bool mFirstBlock = true;
};
} // namespace nam_acoustic
