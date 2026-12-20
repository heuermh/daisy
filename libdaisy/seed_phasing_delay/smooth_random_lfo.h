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

#include <stdint.h>

/*

  Smooth random LFO, glides from one random value in [-1.0, 1.0] to the next once per cycle, along a smoothstep
  curve, as DaisySP SmoothRandomGenerator. Unlike SmoothRandomGenerator, it starts at a random value already
  gliding to the next, and draws from its own xorshift generator, so a seed from the hardware random number
  generator gives a different path on each power up.

  The phase is a 32 bit fixed point accumulator, since at very slow rates and high sample rates the increment is
  too small for a float phase near 1.0.

 */
class SmoothRandomLfo {
public:
  void Init(float sampleRate, uint32_t seed) {
    this->sampleRate = sampleRate;

    // xorshift state must not be zero
    state = seed != 0 ? seed : 1;
    // discard the first outputs, which are similar for similar seeds
    for (int i = 0; i < 8; i++) {
      RandomInt();
    }

    phase = 0;
    from = RandomBipolar();
    to = RandomBipolar();
    SetFreq(1.0f);
  }

  // rate in Hz, one new random value per cycle
  void SetFreq(float freq) {
    phaseIncrement = static_cast<uint32_t>(freq / sampleRate * PHASE_SCALE + 0.5f);
  }

  inline float Process() {
    uint32_t last = phase;
    phase += phaseIncrement;

    // phase wrapped, start gliding to the next random value
    if (phase < last) {
      from = to;
      to = RandomBipolar();
    }

    float t = static_cast<float>(phase) * (1.0f / PHASE_SCALE);
    float smooth = t * t * (3.0f - 2.0f * t);
    return from + (to - from) * smooth;
  }

private:
  static constexpr float PHASE_SCALE = 4294967296.0f;

  float sampleRate;
  uint32_t phase;
  uint32_t phaseIncrement;
  float from;
  float to;
  uint32_t state;

  // xorshift32, Marsaglia 2003
  uint32_t RandomInt() {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
  }

  // -1.0 to just under 1.0, from the top 24 bits, exact in float
  float RandomBipolar() {
    return static_cast<float>(RandomInt() >> 8) * (2.0f / 16777216.0f) - 1.0f;
  }
};
