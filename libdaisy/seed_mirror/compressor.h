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

// Feed forward compressor, per sample
//
// A peak envelope follower, with separate attack and release times, drives a gain computer with a hard knee. Above
// the threshold, the level rises by only 1 dB for every `ratio` dB of input. There is no makeup gain, so below the
// threshold the gain is 1, which keeps the compressor safe inside a feedback loop.
class Compressor {
public:
  void Init(float sampleRate) {
    this->sampleRate = sampleRate;
    envelope = 0.0f;
    SetThreshold(-18.0f);
    SetRatio(4.0f);
    SetAttack(2.0f);
    SetRelease(100.0f);
  }

  void SetThreshold(float thresholdDb) {
    this->thresholdDb = thresholdDb;
    threshold = powf(10.0f, thresholdDb / 20.0f);
  }

  void SetRatio(float ratio) {
    slope = 1.0f - 1.0f / fmaxf(ratio, 1.0f);
  }

  void SetAttack(float attackMs) {
    attackCoeff = coeff(attackMs);
  }

  void SetRelease(float releaseMs) {
    releaseCoeff = coeff(releaseMs);
  }

  inline float Process(float in) {
    float level = fabsf(in);
    envelope += (level > envelope ? attackCoeff : releaseCoeff) * (level - envelope);

    // only pay for the log and pow above the threshold
    if (envelope <= threshold) {
      return in;
    }
    float overDb = 20.0f * log10f(envelope) - thresholdDb;
    return in * powf(10.0f, -slope * overDb / 20.0f);
  }

private:
  float sampleRate;
  float thresholdDb;
  float threshold;
  float slope;
  float attackCoeff;
  float releaseCoeff;
  float envelope;

  // one pole coefficient for a time constant in ms
  float coeff(float ms) {
    return 1.0f - expf(-1000.0f / (fmaxf(ms, 0.001f) * sampleRate));
  }
};
