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

template <size_t MAX_LENGTH_SAMPLES>
class ReverseDelay {
public:
  void Init() {
    delayLine.Init();
    phase = 0.0f;
  }

  inline float Process(float in, float lengthSamples) {
    float length = fminf(fmaxf(lengthSamples, 1.0f), MAX_LENGTH);

    delayLine.Write(in);

    float out = 0.0f;
    float headPhase = phase;
    for (int head = 0; head < HEADS; head++) {
      float s = sinf(PI * headPhase);
      out += HEAD_GAIN * s * s * delayLine.ReadHermite(MIN_DELAY + 2.0f * length * headPhase);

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

  // multiple read heads, spaced evenly
  static constexpr int HEADS = 3;
  static constexpr float HEAD_SPACING = 1.0f / HEADS;
  static constexpr float HEAD_GAIN = 2.0f / HEADS;

  static constexpr float MIN_DELAY = 2.0f;
  static constexpr size_t INTERPOLATION_SAMPLES = 4;
  static constexpr size_t DELAY_LINE_SAMPLES = 2 * MAX_LENGTH_SAMPLES + 2 + INTERPOLATION_SAMPLES;

  daisysp::DelayLine<float, DELAY_LINE_SAMPLES> delayLine;
  float phase;
};
