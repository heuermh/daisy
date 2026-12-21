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
// Two read heads sweep backwards through the delay line, half a chunk apart. Each head starts at the newest sample
// and its delay grows by 2 samples per sample, so it reads backwards at the original speed, reaching `length`
// samples back after `length` samples, then jumps back to the newest sample. The heads crossfade with Hann (sin²)
// windows, which sum to 1, so the jumps are silent and the gain is never more than 1.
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

    // second head is half a chunk behind the first
    float phase1 = phase + 0.5f;
    if (phase1 >= 1.0f) {
      phase1 -= 1.0f;
    }

    float tap0 = delayLine.ReadHermite(MIN_DELAY + 2.0f * length * phase);
    float tap1 = delayLine.ReadHermite(MIN_DELAY + 2.0f * length * phase1);

    // Hann windows, sin² and cos² of the same angle, sum to 1
    float s = sinf(PI * phase);
    float window0 = s * s;
    float window1 = 1.0f - window0;

    phase += 1.0f / length;
    if (phase >= 1.0f) {
      phase -= 1.0f;
    }
    return window0 * tap0 + window1 * tap1;
  }

private:
  static constexpr float PI = 3.14159265f;
  static constexpr float MAX_LENGTH = static_cast<float>(MAX_LENGTH_SAMPLES);

  // after a write, the newest sample is 1 sample back, and Hermite reads 1 sample newer than the delay
  static constexpr float MIN_DELAY = 2.0f;

  static constexpr size_t INTERPOLATION_SAMPLES = 4;
  static constexpr size_t DELAY_LINE_SAMPLES = 2 * MAX_LENGTH_SAMPLES + 2 + INTERPOLATION_SAMPLES;

  daisysp::DelayLine<float, DELAY_LINE_SAMPLES> delayLine;
  float phase;
};
