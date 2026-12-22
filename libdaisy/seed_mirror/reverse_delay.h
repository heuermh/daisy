/*

    mplsartindustry/daisy
    Copyright (c) 2024-2026 held jointly by the individual authors.

    This file is part of mplsartindustry/daisy.

    mplsartindustry/daisy is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    mplsartindustry/daisy is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with mplsartindustry/daisy.  If not, see <http://www.gnu.org/licenses/>.

*/
#pragma once

#include <cmath>
#include <cstddef>
#include "daisysp.h"

// Reverse delay, plays back the last `length` samples reversed, one chunk after another
//
// Three read heads sweep backwards through the delay line, a third of a chunk apart. Each head starts at the newest
// sample and its delay grows by 2 samples per sample, so it reads backwards at the original speed, reaching `length`
// samples back after `length` samples, then jumps back to the newest sample. Each head has a Hann (sin²) window,
// zero at its jump, so the jumps are silent.
//
// With three or more heads, evenly spaced Hann windows scaled by 2 / heads both
//
// * sum to 1, so the gain is never more than 1, whatever the material, which keeps a feedback loop around the delay
//   stable
// * have squares that sum to a constant, 3 / (2 heads), so uncorrelated material, which is most material a third of
//   a chunk apart, holds a steady level, 3 dB down with three heads
//
// A held tone is read by each head at a different point in its cycle, so the heads can partly cancel: depending on
// how its period lines up with the head spacing, a tone passes at anywhere from unity to about 12 dB down, and a few
// tones wobble in level three times a chunk.
//
// With only two heads, the Hann windows still sum to 1, but uncorrelated material dips 3 dB where they cross, twice
// a chunk, and around a feedback loop those dips add up on every pass into a tremolo; held tones can dip 20 dB or
// more where they cross. Equal power windows avoid the dips for uncorrelated material, but correlated material can
// then rise 3 dB, which runs away in a feedback loop.
//
// MAX_LENGTH_SAMPLES is the longest chunk; the delay line holds twice that.
template <size_t MAX_LENGTH_SAMPLES>
class ReverseDelay {
public:
  void Init() {
    delayLine.Init();
    phase = 0.0f;
  }

  // inline, called once per sample, length in samples, may change every sample
  inline float Process(float in, float lengthSamples) {
    float length = fminf(fmaxf(lengthSamples, 1.0f), MAX_LENGTH);

    delayLine.Write(in);

    float out = 0.0f;
    float headPhase = phase;
    for (int head = 0; head < HEADS; head++) {
      float s = sinf(PI * headPhase);
      out += HEAD_GAIN * s * s * delayLine.ReadHermite(MIN_DELAY + 2.0f * length * headPhase);

      // each head is a third of a chunk behind the one before
      headPhase += HEAD_SPACING;
      if (headPhase >= 1.0f) {
        headPhase -= 1.0f;
      }
    }

    phase += 1.0f / length;
    if (phase >= 1.0f) {
      phase -= 1.0f;
    }
    return out;
  }

private:
  static constexpr float PI = 3.14159265f;
  static constexpr float MAX_LENGTH = static_cast<float>(MAX_LENGTH_SAMPLES);

  static constexpr int HEADS = 3;
  static constexpr float HEAD_SPACING = 1.0f / HEADS;
  static constexpr float HEAD_GAIN = 2.0f / HEADS;

  // after a write, the newest sample is 1 sample back, and Hermite reads 1 sample newer than the delay
  static constexpr float MIN_DELAY = 2.0f;

  static constexpr size_t INTERPOLATION_SAMPLES = 4;
  static constexpr size_t DELAY_LINE_SAMPLES = 2 * MAX_LENGTH_SAMPLES + 2 + INTERPOLATION_SAMPLES;

  daisysp::DelayLine<float, DELAY_LINE_SAMPLES> delayLine;
  float phase;
};
