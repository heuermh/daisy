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

// chaotic LFOs from the Nonlinearcircuits Triple Sloth, Apathy is ~3.6x and Inertia ~100x slower than Torpor
Analog::ApathySlothCircuit apathy;
Analog::InertiaSlothCircuit inertia;

// sw1 selects the LFO rate
enum class LfoRate {
  APATHY,
  INERTIA
};

// shift knob snaps to these intervals in semitones, no shift, major 3rd, 5th, major 6th, and octave, down and up
constexpr float INTERVALS[] = { -12.0f, -9.0f, -7.0f, -4.0f, 0.0f, 4.0f, 7.0f, 9.0f, 12.0f };
constexpr int INTERVALS_SIZE = sizeof(INTERVALS) / sizeof(INTERVALS[0]);

// the knob must move this fraction of an interval's travel past its edge to change interval, so it doesn't jitter
constexpr float INTERVAL_HYSTERESIS = 0.1f;

// at full depth, LFO spans +/- 1 semitone
constexpr float LFO_SEMITONES = 1.0f;
constexpr float HALF_PI = 1.5707963f;

// sloth X output swings about -2.4 to +2.4 V, -2.5 to +2.5 V scaled to -1.0 to 1.0
constexpr float LFO_VOLTS = 2.5f;

// index into INTERVALS, starts at no shift
int intervalIndex = INTERVALS_SIZE / 2;

int selectInterval(int current, float x);
float clampf(float min, float max, float x);

CpuLoadMeter cpuLoad;

void audioCallback(AudioHandle::InputBuffer in, AudioHandle::OutputBuffer out, size_t size) {

  cpuLoad.OnBlockStart();

  hw.ProcessAllControls();

  LfoRate lfoRate = hw.sw1.On() ? LfoRate::INERTIA : LfoRate::APATHY;

  // led1 shows Apathy (LED is wired inverse)
  hw.led1.Set(lfoRate != LfoRate::APATHY);

  // both sloths run once per audio block, so switching between them does not restart either
  apathy.update(hw.AudioCallbackRate());
  inertia.update(hw.AudioCallbackRate());
  double lfoVolts = lfoRate == LfoRate::INERTIA ? inertia.xVoltage() : apathy.xVoltage();
  float lfo = clampf(-1.0f, 1.0f, static_cast<float>(lfoVolts) / LFO_VOLTS);

  // led2 shows LFO
  hw.led2.Set(0.5f + 0.5f * lfo);

  // depth scales the LFO, 0.0 is no LFO
  float depth = hw.pot2.Value();

  // shift in semitones, the knob interval plus the LFO
  intervalIndex = selectInterval(intervalIndex, hw.pot1.Value());
  float semitones = INTERVALS[intervalIndex] + depth * lfo * LFO_SEMITONES;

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

  // pot1, shift, snaps to INTERVALS, with no shift at center
  hw.pot1.SetRange(0.0f, 1.0f, Parameter::LINEAR);

  // pot2, LFO depth
  hw.pot2.SetRange(0.0f, 1.0f, Parameter::LINEAR);

  // pot3, wet/dry mix
  hw.pot3.SetRange(0.0f, 1.0f, Parameter::LINEAR);

  // sw1, toggle switch, LFO rate Apathy/Inertia, shown on led1/led2

  pitShiftL.Init();
  pitShiftR.Init();

  hw.StartLog(false);
  cpuLoad.Init(hw.AudioSampleRate(), hw.AudioBlockSize());

  hw.PrintLine("Starting audio callback...");
  hw.StartAudio(audioCallback);

  while (1) {
    // report audio callback CPU load once per second
    System::Delay(1000);
    hw.PrintLine("lfoRate:");
    LfoRate lfoRate = hw.sw1.On() ? LfoRate::INERTIA : LfoRate::APATHY;
    hw.PrintLine(lfoRate == LfoRate::INERTIA ? "  inertia" : "  apathy");
    hw.PrintLine("CPU load avg: " FLT_FMT3 " max: " FLT_FMT3,
                 FLT_VAR3(cpuLoad.GetAvgCpuLoad()),
                 FLT_VAR3(cpuLoad.GetMaxCpuLoad()));
  }
}

// the knob travel is divided equally between INTERVALS, keep the current interval until the knob is past its edge by
// INTERVAL_HYSTERESIS of an interval's travel
int selectInterval(int current, float x) {
  float position = x * INTERVALS_SIZE;
  if (position < current - INTERVAL_HYSTERESIS || position > current + 1.0f + INTERVAL_HYSTERESIS) {
    int next = static_cast<int>(position);
    return next < INTERVALS_SIZE ? next : INTERVALS_SIZE - 1;
  }
  return current;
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
