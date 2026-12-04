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
#include "mplsartindustry_seed.h"
#include "util/CpuLoadMeter.h"
#include "pitshift.h"
#include "SlothCircuit.hpp"

using namespace daisy;
using namespace mplsartindustry;

MplsArtIndustrySeed hw;

PitShift<> pitShiftL;
PitShift<> pitShiftR;

// chaotic LFO, Torpor from the Nonlinearcircuits Triple Sloth, slowed down as far as Inertia by the LFO rate
Analog::TorporSlothCircuit sloth;

// Inertia's speed relative to Torpor, its time dilation in SlothCircuit.hpp; Apathy's is 0.2739, ~28% of the knob travel
constexpr float INERTIA_SPEED = 0.0096971184f;

// at full depth, LFO spans +/- 1 semitone
constexpr float LFO_SEMITONES = 1.0f;
constexpr float HALF_PI = 1.5707963f;

// sloth X output swings about -2.4 to +2.4 V, -2.5 to +2.5 V scaled to -1.0 to 1.0
constexpr float LFO_VOLTS = 2.5f;

float clampf(float min, float max, float x);

CpuLoadMeter cpuLoad;

void audioCallback(AudioHandle::InputBuffer in, AudioHandle::OutputBuffer out, size_t size) {

  cpuLoad.OnBlockStart();

  hw.ProcessAllControls();

  // LFO rate, 0.0 is Torpor, 1.0 is Inertia, exponentially
  float lfoRate = hw.pot1.Value();
  float lfoSpeed = powf(INERTIA_SPEED, lfoRate);

  // sloth runs once per audio block, update() steps time by 1 / rate, so a higher rate runs slower
  sloth.update(hw.AudioCallbackRate() / lfoSpeed);
  float lfo = clampf(-1.0f, 1.0f, static_cast<float>(sloth.xVoltage()) / LFO_VOLTS);

  // led2 shows LFO
  hw.led2.Set(0.5f + 0.5f * lfo);

  // depth scales the LFO, 0.0 is no LFO
  float depth = hw.pot2.Value();

  // shift in semitones
  float semitones = depth * lfo * LFO_SEMITONES;

  // shift is a playback rate, 1.0 is unchanged
  float shift = powf(2.0f, semitones / 12.0f);
  pitShiftL.SetShift(shift);
  pitShiftR.SetShift(shift);

  // equal power wet/dry mix
  float mix = hw.pot3.Value();
  float wet = sinf(mix * HALF_PI);
  float dry = cosf(mix * HALF_PI);

  // process audio buffers
  for (size_t i = 0; i < size; i++) {
    float mixL = wet * pitShiftL.Process(in[0][i]) + dry * in[0][i];
    float mixR = wet * pitShiftR.Process(in[1][i]) + dry * in[1][i];

    out[0][i] = hw.SoftClip(mixL);
    out[1][i] = hw.SoftClip(mixR);
  }

  cpuLoad.OnBlockEnd();
}

int main(void) {

  // initialize hardware
  hw.Init();

  // PitShift's window defaults to 2400 samples, 50 ms at 48 kHz
  hw.SetAudioSampleRate(SaiHandle::Config::SampleRate::SAI_48KHZ);

  // pot1, LFO rate, Torpor to Inertia
  hw.pot1.SetRange(0.0f, 1.0f, Parameter::LINEAR);

  // pot2, LFO depth
  hw.pot2.SetRange(0.0f, 1.0f, Parameter::LINEAR);

  // pot3, wet/dry mix
  hw.pot3.SetRange(0.0f, 1.0f, Parameter::LINEAR);

  // led1, unused, off (LED is wired inverse)
  hw.led1.Set(true);

  pitShiftL.Init();
  pitShiftR.Init();

  hw.StartLog(false);
  cpuLoad.Init(hw.AudioSampleRate(), hw.AudioBlockSize());

  hw.PrintLine("Starting audio callback...");
  hw.StartAudio(audioCallback);

  while (1) {
    // report audio callback CPU load once per second
    System::Delay(1000);
    hw.PrintLine("CPU load avg: " FLT_FMT3 " max: " FLT_FMT3,
                 FLT_VAR3(cpuLoad.GetAvgCpuLoad()),
                 FLT_VAR3(cpuLoad.GetMaxCpuLoad()));
  }
}

float clampf(float min, float max, float x) {
  if (x < min) {
    return min;
  }
  else if (x > max) {
    return max;
  }
  return x;
}
