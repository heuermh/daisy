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

// chaotic LFO, Apathy from the Nonlinearcircuits Triple Sloth, ~3.6x slower than Torpor
Analog::ApathySlothCircuit sloth;

// at full depth, pot spans +/- 1 semitone, LFO spans +/- 2 semitones
constexpr float POT_SEMITONES = 1.0f;
constexpr float LFO_SEMITONES = 2.0f;
constexpr float HALF_PI = 1.5707963f;

// sloth X output swings about -2.4 to +2.4 V, -2.5 to +2.5 V scaled to -1.0 to 1.0
constexpr float LFO_VOLTS = 2.5f;

// pot detent around no shift, +/- 0.1 of the -1.0 to 1.0 pot range is 10% of the knob travel
constexpr float DETENT = 0.1f;

float clampf(float min, float max, float x);
float detent(float x);

CpuLoadMeter cpuLoad;

void audioCallback(AudioHandle::InputBuffer in, AudioHandle::OutputBuffer out, size_t size) {

  cpuLoad.OnBlockStart();

  hw.ProcessAllControls();

  bool lfoOn = hw.sw1.On();

  // led1 shows LFO on (LED is wired inverse)
  hw.led1.Set(!lfoOn);

  // sloth runs once per audio block, whether or not the LFO is on
  sloth.update(hw.AudioCallbackRate());
  float lfo = clampf(-1.0f, 1.0f, static_cast<float>(sloth.xVoltage()) / LFO_VOLTS);

  // led2 shows LFO position while on
  hw.led2.Set(lfoOn ? 0.5f + 0.5f * lfo : 0.0f);

  // depth scales the shift range, 0.0 is no shift
  float depth = hw.pot2.Value();
  // shift in semitones, pot and LFO together are at most +/- 3 semitones
  float semitones = depth * (detent(hw.pot1.Value()) * POT_SEMITONES + (lfoOn ? lfo * LFO_SEMITONES : 0.0f));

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

  // pot1, shift, -1.0 to 1.0 with no shift at center, see detent
  hw.pot1.SetRange(-1.0f, 1.0f, Parameter::LINEAR);

  // pot2, depth
  hw.pot2.SetRange(0.0f, 1.0f, Parameter::LINEAR);

  // pot3, wet/dry mix
  hw.pot3.SetRange(0.0f, 1.0f, Parameter::LINEAR);

  // sw1, toggle switch, chaotic LFO on/off, shown on led1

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

// map the center of the pot range (+/- DETENT) to 0.0f and rescale the rest to still reach -1.0f and 1.0f
float detent(float x) {
  if (fabsf(x) < DETENT) {
    return 0.0f;
  }
  return (x - copysignf(DETENT, x)) / (1.0f - DETENT);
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
