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

Analog::TorporSlothCircuit sloth;

// inertia's speed relative to torpor, apathy is 0.2739f, ~28% of the knob travel
constexpr float INERTIA_SPEED = 0.0096971184f;

// at full depth, LFO spans +/- 1 semitone
constexpr float LFO_SEMITONES = 1.0f;
constexpr float HALF_PI = 1.5707963f;

// sloth X output swings about -2.4 to +2.4 V, -2.5 to +2.5 V scaled to -1.0 to 1.0
constexpr float LFO_VOLTS = 2.5f;

float clampf(float min, float max, float x);

constexpr uint32_t DFU_POLL_MS = 100;
constexpr uint32_t CPU_REPORT_MS = 1000;

CpuLoadMeter cpuLoad;

void audioCallback(AudioHandle::InputBuffer in, AudioHandle::OutputBuffer out, size_t size) {

  cpuLoad.OnBlockStart();

  hw.ProcessAllControls();

  // LFO rate, torpor 0.0f inertia 1.0f exponentially
  float lfoRate = hw.pot1.Value();
  float lfoSpeed = powf(INERTIA_SPEED, lfoRate);

  // sloth runs once per audio block, update() steps time by 1 / rate, so a higher rate runs slower
  sloth.update(hw.AudioCallbackRate() / lfoSpeed);
  float lfo = clampf(-1.0f, 1.0f, static_cast<float>(sloth.xVoltage()) / LFO_VOLTS);

  // led2 shows LFO value
  hw.led2.Set(0.5f + 0.5f * lfo);

  // shift in semitones
  float depth = hw.pot2.Value();
  float semitones = depth * lfo * LFO_SEMITONES;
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

  hw.SetAudioSampleRate(SaiHandle::Config::SampleRate::SAI_48KHZ);

  // pot1, LFO rate
  hw.pot1.SetRange(0.0f, 1.0f, Parameter::LINEAR);

  // pot2, LFO depth
  hw.pot2.SetRange(0.0f, 1.0f, Parameter::LINEAR);

  // pot3, wet/dry mix
  hw.pot3.SetRange(0.0f, 1.0f, Parameter::LINEAR);

  pitShiftL.Init();
  pitShiftR.Init();

  hw.StartLog(false);

  // a 'D' byte over USB serial, from make auto-dfu, resets into the bootloader
  hw.EnableDfuTrigger();
  cpuLoad.Init(hw.AudioSampleRate(), hw.AudioBlockSize());

  hw.PrintLine("Starting audio callback...");
  hw.StartAudio(audioCallback);

  uint32_t lastReportMs = System::GetNow();
  while (1) {
    // check for a DFU trigger, from make auto-dfu
    hw.ProcessDfuTrigger();
    System::Delay(DFU_POLL_MS);

    // report audio callback CPU load once per second
    if (System::GetNow() - lastReportMs >= CPU_REPORT_MS) {
      lastReportMs += CPU_REPORT_MS;
      hw.PrintLine("CPU load avg: " FLT_FMT3 " max: " FLT_FMT3,
                   FLT_VAR3(cpuLoad.GetAvgCpuLoad()),
                   FLT_VAR3(cpuLoad.GetMaxCpuLoad()));
    }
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
