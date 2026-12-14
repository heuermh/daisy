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
#include <cstdint>
#include "daisysp.h"

// Supersaw, seven detuned saws, ported from arduino/patch_init_saw7
//
// offsets and curves from Szabo
// https://www.adamszabo.com/internet/adam_szabo_how_to_emulate_the_super_saw.pdf

constexpr size_t SAWS = 7;
constexpr size_t CENTER = 3;

// frequency offsets, relative to freq, at full detune
constexpr float OFFSETS[SAWS] = {
  -0.11002313f, -0.06288439f, -0.01952356f, 0.0f, 0.01991221f, 0.06216538f, 0.10745242f
};

class Supersaw {
public:
  // seed the phase randomizer, any value, e.g. from the hardware random number generator
  void Init(float sampleRate, uint32_t seed) {
    // xorshift state must not be zero
    state = seed != 0 ? seed : 1;
    // discard the first outputs, which are similar for similar seeds
    for (size_t i = 0; i < 8; i++) {
      RandomInt();
    }

    for (size_t i = 0; i < SAWS; i++) {
      saws[i].Init(sampleRate);
      saws[i].SetWaveform(daisysp::Oscillator::WAVE_POLYBLEP_SAW);
    }
    RandomizePhase();

    SetFreq(220.0f);
    SetDetune(0.0f);
    SetMix(0.0f);
  }

  void SetFreq(float f) {
    freq = f;
    UpdateFreqs();
  }

  // detune, 0.0 to 1.0, mapped to the offset scale by the detune curve
  void SetDetune(float d) {
    detune = DetuneCurve(d);
    UpdateFreqs();
  }

  // mix between center and side saws, 0.0 to 1.0
  void SetMix(float m) {
    float side = SideMix(m);
    for (size_t i = 0; i < SAWS; i++) {
      saws[i].SetAmp(i == CENTER ? CenterMix(m) : side);
    }
  }

  // randomize the phase of the side saws, the center saw keeps its phase
  void RandomizePhase() {
    for (size_t i = 0; i < SAWS; i++) {
      if (i != CENTER) {
        saws[i].Reset(RandomFloat());
      }
    }
  }

  // inline, called once per sample
  inline float Process() {
    float out = 0.0f;
    for (size_t i = 0; i < SAWS; i++) {
      out += saws[i].Process();
    }
    return out;
  }

private:
  // xorshift32, Marsaglia 2003
  uint32_t RandomInt() {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
  }

  // 0.0 to just under 1.0, from the top 24 bits, exact in float
  float RandomFloat() {
    return static_cast<float>(RandomInt() >> 8) * (1.0f / 16777216.0f);
  }

  void UpdateFreqs() {
    for (size_t i = 0; i < SAWS; i++) {
      saws[i].SetFreq((1.0f + OFFSETS[i] * detune) * freq);
    }
  }

  // y = -0.55366*x + 0.99785
  static float CenterMix(float m) {
    if (m < 0.0f) {
      return 1.0f;
    }
    else if (m > 1.0f) {
      return 0.44419f;
    }
    return -0.55366f * m + 0.99785f;
  }

  // y = -0.73764*x^2 + 1.2841*x + 0.044372
  static float SideMix(float m) {
    if (m < 0.0f) {
      return 0.0f;
    }
    else if (m > 1.0f) {
      return 0.590832f;
    }
    return -0.73764f * m * m + 1.2841f * m + 0.044372f;
  }

  // y = 0.9*x^9 + 0.02*x^3 + 0.18x + 0.003
  //
  // approximated from
  //
  // y = 10028.7312891634*x^11 - 50818.8652045924*x^10 + 111363.4808729368*x^9 - 138150.6761080548*x^8 +
  //     106649.6679158292*x^7 - 53046.9642751875*x^6 + 17019.9518580080*x^5 - 3425.0836591318*x^4 +
  //     404.2703938388*x^3 - 24.1878824391*x^2 + 0.6717417634*x + 0.0030115596
  static float DetuneCurve(float d) {
    if (d < 0.0005f) {
      return 0.0f;
    }
    else if (d >= 1.0f) {
      return 1.0f;
    }
    float d3 = d * d * d;
    float d9 = d3 * d3 * d3;
    return 0.9f * d9 + 0.02f * d3 + 0.18f * d + 0.003f;
  }

  daisysp::Oscillator saws[SAWS];

  uint32_t state;
  float freq;
  float detune;
};
