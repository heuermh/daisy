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

using namespace daisy;
using namespace daisy::patch_sm;
using namespace daisysp;

DaisyPatchSM hw;
Switch b7;
Switch b8;
GateIn gate1;
Parameter shiftPot;
Parameter depthPot;
Parameter mixPot;
Parameter delaySizePot;
AnalogControl shiftCv;
AnalogControl depthCv;
AnalogControl mixCv;
AnalogControl delaySizeCv;

PitchShifter DSY_SDRAM_BSS pitchShifterL;
PitchShifter DSY_SDRAM_BSS pitchShifterR;

bool snapToggle = false;

float delaySizeSmoothed = 1.0f;
float delaySizeCoeff;
uint32_t delaySize = 16384;

// at full depth, pot spans +/- 1 octave, CV is 1V/oct, sum is clamped to +/- 2 octaves
constexpr float POT_SEMITONES = 12.0f;
constexpr float CV_SEMITONES = 60.0f;
constexpr float MAX_SEMITONES = 24.0f;
constexpr float HALF_PI = 1.5707963f;
constexpr float SAMPLE_RATE = 48000.0f;

constexpr float MIN_DELAY_SIZE = 1024.0f;
constexpr float DELAY_SIZE_RANGE = 16.0f;
constexpr float DELAY_SIZE_SMOOTHING_MS = 100.0f;
constexpr uint32_t DELAY_SIZE_DEADBAND_SAMPLES = 4;

float clampf(float min, float max, float x);
float hardClip(float x);
float softClip(float x);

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
  delaySizePot.Process();
  delaySizeCv.Process();

  if (b7.RisingEdge()) {
    snapToggle = !snapToggle;
  }

  bool snap = snapToggle || gate1.State();
  bool hard = b8.Pressed();

  // cv_out_2, C1 led on front panel
  hw.WriteCvOut(CV_OUT_2, hard ? 5.0f : 0.0f);

  // depth scales the shift range, 0.0 is no shift
  float depth = clampf(0.0f, 1.0f, depthPot.Value() + depthCv.Value());
  // transposition in semitones, -12.0 is down an octave, 0.0 is unchanged, 12.0 is up an octave
  float semitones = clampf(-MAX_SEMITONES, MAX_SEMITONES, depth * (shiftPot.Value() * POT_SEMITONES + shiftCv.Value() * CV_SEMITONES));

  // if b7 has toggled snap on or gate1 is high, snap to nearest semitone
  if (snap) {
    semitones = roundf(semitones);
  }

  pitchShifterL.SetTransposition(semitones);
  pitchShifterR.SetTransposition(semitones);

  // smooth delaySize control and ignore changes within the deadband
  fonepole(delaySizeSmoothed, clampf(0.0f, 1.0f, delaySizePot.Value() + delaySizeCv.Value()), delaySizeCoeff);
  uint32_t nextDelaySize = static_cast<uint32_t>(MIN_DELAY_SIZE * powf(DELAY_SIZE_RANGE, delaySizeSmoothed));
  uint32_t delaySizeChange = nextDelaySize > delaySize ? nextDelaySize - delaySize : delaySize - nextDelaySize;
  if (delaySizeChange > DELAY_SIZE_DEADBAND_SAMPLES) {
    delaySize = nextDelaySize;
    pitchShifterL.SetDelSize(delaySize);
    pitchShifterR.SetDelSize(delaySize);
  }

  // equal power wet/dry mix
  float mix = clampf(0.0f, 1.0f, mixPot.Value() + mixCv.Value());
  float wet = sinf(mix * HALF_PI);
  float dry = cosf(mix * HALF_PI);

  // process audio buffers
  for (size_t i = 0; i < size; i++) {
    float mixL = wet * pitchShifterL.Process(in[0][i]) + dry * in[0][i];
    float mixR = wet * pitchShifterR.Process(in[1][i]) + dry * in[1][i];

    out[0][i] = hard ? hardClip(mixL) : softClip(mixL);
    out[1][i] = hard ? hardClip(mixR) : softClip(mixR);
  }

  cpuLoad.OnBlockEnd();
}

int main(void) {

  // initialize hardware, including SDRAM
  hw.Init();

  // PitchShifter's window defaults to 16384 samples, ~341 ms at 48 kHz, see delay size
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

  // knob 4, delay size
  delaySizePot.Init(hw.controls[3], 0.0f, 1.0f, Parameter::LINEAR);

  // CV inputs 5, 6, 7, and 8, shift depth wet/dry mix and delay size
  shiftCv = hw.controls[4];
  depthCv = hw.controls[5];
  mixCv = hw.controls[6];
  delaySizeCv = hw.controls[7];

  // one-pole lowpass coefficient, updated once per audio callback
  delaySizeCoeff = 1.0f - expf(-1000.0f / (DELAY_SIZE_SMOOTHING_MS * hw.AudioCallbackRate()));

  // SDRAM is not zeroed at startup, and Init leaves some PitchShifter members unset, so zero them first
  memset(static_cast<void*>(&pitchShifterL), 0, sizeof(pitchShifterL));
  memset(static_cast<void*>(&pitchShifterR), 0, sizeof(pitchShifterR));

  pitchShifterL.Init(SAMPLE_RATE);
  pitchShifterR.Init(SAMPLE_RATE);

  DaisyPatchSM::StartLog(false);
  cpuLoad.Init(hw.AudioSampleRate(), hw.AudioBlockSize());

  DaisyPatchSM::PrintLine("Starting audio callback...");
  hw.StartAudio(audioCallback);

  while (1) {
    // report audio callback CPU load once per second
    System::Delay(1000);
    DaisyPatchSM::PrintLine("CPU load avg: " FLT_FMT3 " max: " FLT_FMT3,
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
