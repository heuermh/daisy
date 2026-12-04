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

// port of the STK PitShift class by Perry R. Cook and Gary P. Scavone, 1995-2002, from ChucK core
class PitShift {
public:
  void Init();

  // shift is a playback rate, 0.5 is down an octave, 1.0 is unchanged, 2.0 is up an octave
  void SetShift(float shift);

  // inline, called once per sample
  inline float Process(float in) {
    // sweep the first tap, the second tap trails it by half the window
    delay += rate;
    while (delay > 1012.0f) {
      delay -= 1000.0f;
    }
    while (delay < 12.0f) {
      delay += 1000.0f;
    }
    float delay1 = delay + 500.0f;
    if (delay1 > 1012.0f) {
      delay1 -= 1000.0f;
    }

    // write before reading
    buffer[writeIndex] = in;
    float tap0 = Read(delay);
    float tap1 = Read(delay1);
    writeIndex = (writeIndex + 1) & BUFFER_MASK;

    // crossfade, each tap is silent at the window edges
    float env1 = fabsf(delay - 512.0f) * 0.002f;
    float env0 = 1.0f - env1;
    return env0 * tap0 + env1 * tap1;
  }

private:
  // linear interpolation between the samples `samples` and `samples + 1` behind the last write, as in STK DelayL
  inline float Read(float samples) const {
    size_t i = static_cast<size_t>(samples);
    float frac = samples - static_cast<float>(i);
    float a = buffer[(writeIndex - i) & BUFFER_MASK];
    float b = buffer[(writeIndex - i - 1) & BUFFER_MASK];
    return a + (b - a) * frac;
  }

  // nearest power of two, holds the 1013 sample maximum interpolated read
  static constexpr size_t BUFFER_SIZE = 1024;
  static constexpr size_t BUFFER_MASK = BUFFER_SIZE - 1;

  float buffer[BUFFER_SIZE];
  size_t writeIndex;
  float delay;
  float rate;
};
