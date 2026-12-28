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
#include "daisysp.h"
#include "util/CpuLoadMeter.h"
#include "dfu_trigger.h"
#include "ultrasaw.h"

using namespace daisy;
using namespace daisy::patch_sm;

DaisyPatchSM hw;
Switch b8;
Parameter tunePot;
Parameter fineTunePot;
Parameter amountPot;
Parameter lfoRatePot;
AnalogControl freqCv;
AnalogControl amountCv;
AnalogControl lfoRateCv;

Ultrasaw ultrasaw;

// tune spans 5 octaves up from C1, MIDI note 24, fine tune spans +/- 1 semitone, CV is 1V/oct
constexpr float BASE_NOTE = 24.0f;
constexpr float TUNE_SEMITONES = 60.0f;
constexpr float FINE_TUNE_SEMITONES = 1.0f;
constexpr float CV_SEMITONES = 60.0f;

// MIDI note range, ~8 Hz to ~12.5 kHz
constexpr float MIN_NOTE = 0.0f;
constexpr float MAX_NOTE = 127.0f;

// LFO rate spans 0.1 Hz to 10 Hz, exponentially
constexpr float MIN_LFO_RATE_HZ = 0.1f;
constexpr float MAX_LFO_RATE_HZ = 10.0f;

// -3 dB with hard clip on, ultrasaw peaks at ~1.41 at full amount
constexpr float HARD_CLIP_GAIN = 0.707f;

float clampf(float min, float max, float x);
float hardClip(float x);
float softClip(float x);

constexpr uint32_t DFU_POLL_MS = 100;
constexpr uint32_t CPU_REPORT_MS = 1000;

CpuLoadMeter cpuLoad;

void audioCallback(AudioHandle::InputBuffer in, AudioHandle::OutputBuffer out, size_t size) {

  cpuLoad.OnBlockStart();

  hw.ProcessAllControls();

  b8.Debounce();

  tunePot.Process();
  fineTunePot.Process();
  amountPot.Process();
  lfoRatePot.Process();
  freqCv.Process();
  amountCv.Process();
  lfoRateCv.Process();

  bool hard = b8.Pressed();

  // cv_out_2, C1 led on front panel
  hw.WriteCvOut(CV_OUT_2, hard ? 5.0f : 0.0f);

  // tune, fine tune, and CV combine to freq
  float note = clampf(MIN_NOTE, MAX_NOTE, BASE_NOTE + tunePot.Value() * TUNE_SEMITONES + fineTunePot.Value() * FINE_TUNE_SEMITONES + freqCv.Value() * CV_SEMITONES);
  ultrasaw.SetFreq(440.0f * powf(2.0f, (note - 69.0f) / 12.0f));

  // amount of the phased saws, 0.0 is a plain saw
  ultrasaw.SetAmount(clampf(0.0f, 1.0f, amountPot.Value() + amountCv.Value()));

  // LFO rate of the second phased saw
  float lfoRate = clampf(0.0f, 1.0f, lfoRatePot.Value() + lfoRateCv.Value());
  ultrasaw.SetLfoRate(MIN_LFO_RATE_HZ * powf(MAX_LFO_RATE_HZ / MIN_LFO_RATE_HZ, lfoRate));

  float gain = hard ? HARD_CLIP_GAIN : 1.0f;

  for (size_t i = 0; i < size; i++) {
    float sample = gain * ultrasaw.Process();

    out[0][i] = hard ? hardClip(sample) : softClip(sample);
    out[1][i] = out[0][i];
  }

  cpuLoad.OnBlockEnd();
}

int main(void) {

  // initialize hardware
  hw.Init();

  hw.SetAudioSampleRate(SaiHandle::Config::SampleRate::SAI_96KHZ);

  // b8, toggle switch, hard clip/soft clip
  b8.Init(DaisyPatchSM::B8);

  // knob 1, tune, 5 octaves up from C1
  tunePot.Init(hw.controls[0], 0.0f, 1.0f, Parameter::LINEAR);

  // knob 2, fine tune, -1.0 to 1.0 with no detune at center
  fineTunePot.Init(hw.controls[1], -1.0f, 1.0f, Parameter::LINEAR);

  // knob 3, amount
  amountPot.Init(hw.controls[2], 0.0f, 1.0f, Parameter::LINEAR);

  // knob 4, LFO rate
  lfoRatePot.Init(hw.controls[3], 0.0f, 1.0f, Parameter::LINEAR);

  // CV inputs 5, 6, and 7, freq amount and LFO rate
  freqCv = hw.controls[4];
  amountCv = hw.controls[5];
  lfoRateCv = hw.controls[6];

  ultrasaw.Init(hw.AudioSampleRate());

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
