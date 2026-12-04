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

// smallest power of two greater than or equal to n
constexpr size_t NextPowerOfTwo(size_t n, size_t p = 1) {
  return p >= n ? p : NextPowerOfTwo(n, p * 2);
}

// port of the STK PitShift class by Perry R. Cook and Gary P. Scavone, 1995-2002, from ChucK core
// WINDOW_SIZE is the crossfade window in samples, STK uses 1000, the default 2400 is 50 ms at 48 kHz
template <size_t WINDOW_SIZE = 2400>
class PitShift {
public:
  void Init() {
    for (size_t i = 0; i < BUFFER_SIZE; i++) {
      buffer[i] = 0.0f;
    }
    writeIndex = 0;
    SetShift(1.0f);
  }

  // shift is a playback rate, 0.5 is down an octave, 1.0 is unchanged, 2.0 is up an octave
  void SetShift(float shift) {
    if (shift == 1.0f) {
      rate = 0.0f;
      delay = CENTER_DELAY;
    }
    else {
      rate = 1.0f - shift;
    }
  }

  // inline, called once per sample
  inline float Process(float in) {
    // sweep the first tap, the second tap trails it by half the window
    delay += rate;
    while (delay > MAX_DELAY) {
      delay -= WINDOW;
    }
    while (delay < MIN_DELAY) {
      delay += WINDOW;
    }
    float delay1 = delay + HALF_WINDOW;
    if (delay1 > MAX_DELAY) {
      delay1 -= WINDOW;
    }

    // write before reading
    buffer[writeIndex] = in;
    float tap0 = Read(delay);
    float tap1 = Read(delay1);
    writeIndex = (writeIndex + 1) & BUFFER_MASK;

    // crossfade, each tap is silent at the window edges
    float env1 = fabsf(delay - CENTER_DELAY) * ENVELOPE_SCALE;
    float env0 = 1.0f - env1;
    return env0 * tap0 + env1 * tap1;
  }

private:
  static_assert(WINDOW_SIZE >= 2, "WINDOW_SIZE must be at least 2 samples");

  // linear interpolation between the samples `samples` and `samples + 1` behind the last write, as in STK DelayL
  inline float Read(float samples) const {
    size_t i = static_cast<size_t>(samples);
    float frac = samples - static_cast<float>(i);
    float a = buffer[(writeIndex - i) & BUFFER_MASK];
    float b = buffer[(writeIndex - i - 1) & BUFFER_MASK];
    return a + (b - a) * frac;
  }

  // taps sweep between 12 and 12 + WINDOW_SIZE samples, 12 to 1012 in STK
  static constexpr float WINDOW = static_cast<float>(WINDOW_SIZE);
  static constexpr float HALF_WINDOW = WINDOW * 0.5f;
  static constexpr float MIN_DELAY = 12.0f;
  static constexpr float MAX_DELAY = MIN_DELAY + WINDOW;
  static constexpr float CENTER_DELAY = MIN_DELAY + HALF_WINDOW;
  static constexpr float ENVELOPE_SCALE = 1.0f / HALF_WINDOW;

  // holds the maximum interpolated read, MAX_DELAY + 1 samples behind the last write
  static constexpr size_t BUFFER_SIZE = NextPowerOfTwo(12 + WINDOW_SIZE + 2);
  static constexpr size_t BUFFER_MASK = BUFFER_SIZE - 1;

  float buffer[BUFFER_SIZE];
  size_t writeIndex;
  float delay;
  float rate;
};
