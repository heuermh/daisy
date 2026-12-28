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
#include "chuck.h"
#include "chuck_globals.h"
#include "sdram_heap.h"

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

bool snapToggle = false;

ChucK * chuck = NULL;
SAMPLE * inputBuffer = NULL;
SAMPLE * outputBuffer = NULL;

// ChucK global float, read directly from the VM
t_CKFLOAT * shiftPtr = NULL;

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

// chuck code, from patch_init_chuck_pitshift.ck wrapped in a raw string literal at build time, see Makefile
const char * CHUCK_CODE =
#include "patch_init_chuck_pitshift_ck.h"
;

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
  *shiftPtr = powf(2.0f, semitones / 12.0f);

  // equal power wet/dry mix
  float mix = clampf(0.0f, 1.0f, mixPot.Value() + mixCv.Value());
  float wet = sinf(mix * HALF_PI);
  float dry = cosf(mix * HALF_PI);

  // interleave input buffers
  for (size_t i = 0; i < size; i++) {
    inputBuffer[2 * i] = in[0][i];
    inputBuffer[2 * i + 1] = in[1][i];
  }

  // run ChucK for the next `size` frames, fully wet
  chuck->run(inputBuffer, outputBuffer, size);

  // mix dry input with wet output, deinterleave and clip output buffers
  for (size_t i = 0; i < size; i++) {
    float mixL = wet * outputBuffer[2 * i] + dry * in[0][i];
    float mixR = wet * outputBuffer[2 * i + 1] + dry * in[1][i];

    out[0][i] = hard ? hardClip(mixL) : softClip(mixL);
    out[1][i] = hard ? hardClip(mixR) : softClip(mixR);
  }

  cpuLoad.OnBlockEnd();
}

void chuckPrint(const char * message) {
  DaisyPatchSM::Print("%s", message);
}

int main(void) {

  // initialize hardware, including SDRAM
  hw.Init();

  // PitShift's window is a fixed 1000 samples, ~21 ms at 48 kHz
  hw.SetAudioSampleRate(SaiHandle::Config::SampleRate::SAI_48KHZ);

  // ChucK allocates several MB, more than internal SRAM
  EnableSdramHeap();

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

  // ChucK console output over USB serial
  DaisyPatchSM::StartLog(false);

  // a 'D' byte over USB serial, from make auto-dfu, resets into the bootloader
  mplsartindustry::EnableDfuTrigger();

  ChucK::setStdoutCallback(chuckPrint);
  ChucK::setStderrCallback(chuckPrint);

  // initialize ChucK
  chuck = new ChucK();

  chuck->setParam(CHUCK_PARAM_SAMPLE_RATE, (t_CKINT) hw.AudioSampleRate());
  chuck->setParam(CHUCK_PARAM_INPUT_CHANNELS, 2);
  chuck->setParam(CHUCK_PARAM_OUTPUT_CHANNELS, 2);
  chuck->setParam(CHUCK_PARAM_VM_HALT, FALSE);
  chuck->setParam(CHUCK_PARAM_IS_REALTIME_AUDIO_HINT, TRUE);
  chuck->setParam(CHUCK_PARAM_CHUGIN_ENABLE, FALSE);

  // allocate audio buffers, after parameters are set
  size_t bufferSize = hw.AudioBlockSize();
  inputBuffer = new SAMPLE[bufferSize * 2]();
  outputBuffer = new SAMPLE[bufferSize * 2]();

  chuck->init();
  chuck->start();

  if (!chuck->compileCode(CHUCK_CODE, "", 1)) {
    DaisyPatchSM::PrintLine("ChucK compile failed");
  }
  DaisyPatchSM::PrintLine("ChucK heap: %u bytes", (unsigned) SdramHeapUsed());

  // create the global now, the VM only creates it on its first run(), after the first audio callback writes it
  chuck->globals()->init_global_float("shift");

  // write global directly in the audio callback, the same thread as run()
  shiftPtr = chuck->globals()->get_ptr_to_global_float("shift");

  cpuLoad.Init(hw.AudioSampleRate(), hw.AudioBlockSize());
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
