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
#include "daisy_patch_sm.h"
#include "util/CpuLoadMeter.h"
#include "dfu_trigger.h"
#include "pitshift.h"

using namespace daisy;
using namespace daisy::patch_sm;

DaisyPatchSM hw;
Switch b7;
Switch b8;
GateIn gate1;
Parameter shiftPot;
Parameter depthPot;
Parameter mixPot;
AnalogControl shiftCv;
AnalogControl depthCv;
AnalogControl mixCv;

PitShift<> pitShiftL;
PitShift<> pitShiftR;

bool snapToggle = false;

// at full depth, pot spans +/- 1 octave, CV is 1V/oct, sum is clamped to +/- 2 octaves
constexpr float POT_SEMITONES = 12.0f;
constexpr float CV_SEMITONES = 60.0f;
constexpr float MAX_SEMITONES = 24.0f;
constexpr float HALF_PI = 1.5707963f;

float clampf(float min, float max, float x);
float hardClip(float x);
float softClip(float x);

constexpr uint32_t DFU_POLL_MS = 100;
constexpr uint32_t CPU_REPORT_MS = 1000;

CpuLoadMeter cpuLoad;

void audioCallback(AudioHandle::InputBuffer in, AudioHandle::OutputBuffer out, size_t size) {

  cpuLoad.OnBlockStart();

  hw.ProcessAllControls();

  b7.Debounce();
  b8.Debounce();

  shiftPot.Process();
  depthPot.Process();
  mixPot.Process();
  shiftCv.Process();
  depthCv.Process();
  mixCv.Process();

  if (b7.RisingEdge()) {
    snapToggle = !snapToggle;
  }

  bool snap = snapToggle || gate1.State();
  bool hard = b8.Pressed();

  // cv_out_2, C1 led on front panel
  hw.WriteCvOut(CV_OUT_2, hard ? 5.0f : 0.0f);

  // depth scales the shift range, 0.0 is no shift
  float depth = clampf(0.0f, 1.0f, depthPot.Value() + depthCv.Value());
  // shift is a playback rate, 0.5 is down an octave, 1.0 is unchanged, 2.0 is up an octave
  float semitones = clampf(-MAX_SEMITONES, MAX_SEMITONES, depth * (shiftPot.Value() * POT_SEMITONES + shiftCv.Value() * CV_SEMITONES));

  // if b7 has toggled snap on or gate1 is high, snap to nearest semitone
  if (snap) {
    semitones = roundf(semitones);
  }

  float shift = powf(2.0f, semitones / 12.0f);
  pitShiftL.SetShift(shift);
  pitShiftR.SetShift(shift);

  // equal power wet/dry mix
  float mix = clampf(0.0f, 1.0f, mixPot.Value() + mixCv.Value());
  float wet = sinf(mix * HALF_PI);
  float dry = cosf(mix * HALF_PI);

  // process audio buffers
  for (size_t i = 0; i < size; i++) {
    float mixL = wet * pitShiftL.Process(in[0][i]) + dry * in[0][i];
    float mixR = wet * pitShiftR.Process(in[1][i]) + dry * in[1][i];

    out[0][i] = hard ? hardClip(mixL) : softClip(mixL);
    out[1][i] = hard ? hardClip(mixR) : softClip(mixR);
  }

  cpuLoad.OnBlockEnd();
}

int main(void) {

  // initialize hardware
  hw.Init();

  // PitShift's window defaults to 2400 samples, 50 ms at 48 kHz
  hw.SetAudioSampleRate(SaiHandle::Config::SampleRate::SAI_48KHZ);

  // b7, momentary button B7, toggle snap to nearest semitone
  b7.Init(DaisyPatchSM::B7);

  // b8, toggle switch, hard clip/soft clip
  b8.Init(DaisyPatchSM::B8);

  // gate1, snap to nearest semitone while high
  gate1 = hw.gate_in_1;

  // knob 1, shift, -1.0 to 1.0 with no shift at center
  shiftPot.Init(hw.controls[0], -1.0f, 1.0f, Parameter::LINEAR);

  // knob 2, depth
  depthPot.Init(hw.controls[1], 0.0f, 1.0f, Parameter::LINEAR);

  // knob 3, wet/dry mix
  mixPot.Init(hw.controls[2], 0.0f, 1.0f, Parameter::LINEAR);

  // CV inputs 5, 6, and 7, shift depth and wet/dry mix
  shiftCv = hw.controls[4];
  depthCv = hw.controls[5];
  mixCv = hw.controls[6];

  pitShiftL.Init();
  pitShiftR.Init();

  DaisyPatchSM::StartLog(false);

  // a 'D' byte over USB serial, from make auto-dfu, resets into the bootloader
  mplsartindustry::EnableDfuTrigger();

  cpuLoad.Init(hw.AudioSampleRate(), hw.AudioBlockSize());

  DaisyPatchSM::PrintLine("Starting audio callback...");
  hw.StartAudio(audioCallback);

  uint32_t lastReportMs = System::GetNow();
  while (1) {
    // check for a DFU trigger, from make auto-dfu
    mplsartindustry::ProcessDfuTrigger();
    System::Delay(DFU_POLL_MS);

    // report audio callback CPU load once per second
    if (System::GetNow() - lastReportMs >= CPU_REPORT_MS) {
      lastReportMs += CPU_REPORT_MS;
      DaisyPatchSM::PrintLine("CPU load avg: " FLT_FMT3 " max: " FLT_FMT3,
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

float hardClip(float x) {
  return clampf(-1.0f, 1.0f, x);
}

float softClip(float x) {
  if (x < -3.0f) {
    return -1.0f;
  }
  else if (x > 3.0f) {
    return 1.0f;
  }
  return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}
