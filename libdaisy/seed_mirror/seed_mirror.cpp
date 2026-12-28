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
#include "daisysp.h"
#include "util/CpuLoadMeter.h"
#include "smooth_random_lfo.h"
#include "reverse_delay.h"
#include "compressor.h"

using namespace daisy;
using namespace daisysp;
using namespace mplsartindustry;

//
// Mirror delay, a reverse delay and a forward delay in series
//

MplsArtIndustrySeed hw;

constexpr float SAMPLE_RATE_HZ = 96000.0f;

constexpr float MIN_DELAY_MS = 180.0f;
constexpr float MAX_DELAY_MS = 1080.0f;

constexpr float MAX_SPREAD_MS = 80.0f;
constexpr float MAX_FEEDBACK = 1.2f;

constexpr float REVERSE_LFO_RATE_HZ = 0.05f;
constexpr float REVERSE_LFO_DEPTH = 0.005f;

constexpr float FORWARD_LFO_RATE_HZ = 0.1f;
constexpr float FORWARD_LFO_DEPTH = 0.005f;

constexpr float DARK_LPF_HZ = 4000.0f;
constexpr float RECOVERY_HPF_HZ = 120.0f;

constexpr float COMPRESSOR_THRESHOLD_DB = -18.0f;
constexpr float COMPRESSOR_RATIO = 4.0f;
constexpr float COMPRESSOR_ATTACK_MS = 2.0f;
constexpr float COMPRESSOR_RELEASE_MS = 200.0f;

constexpr float DRY_GAIN = 1.0f;
constexpr float REVERSE_GAIN = 0.0f;
constexpr float FORWARD_GAIN = 0.8f;

constexpr float DELAY_SMOOTHING_MS = 100.0f;
constexpr float MODULATION_FADE_MS = 250.0f;

constexpr uint32_t DFU_POLL_MS = 10;
constexpr uint32_t CPU_REPORT_MS = 1000;

constexpr size_t INTERPOLATION_SAMPLES = 4;
constexpr size_t REVERSE_LENGTH_SAMPLES =
  static_cast<size_t>(MAX_DELAY_MS * (1.0f + REVERSE_LFO_DEPTH) * SAMPLE_RATE_HZ / 1000.0f) + 1;
constexpr size_t FORWARD_DELAY_SAMPLES =
  static_cast<size_t>((MAX_DELAY_MS + MAX_SPREAD_MS) * (1.0f + FORWARD_LFO_DEPTH) * SAMPLE_RATE_HZ / 1000.0f) + INTERPOLATION_SAMPLES;

ReverseDelay<REVERSE_LENGTH_SAMPLES> DSY_SDRAM_BSS reverseDelay;
DelayLine<float, FORWARD_DELAY_SAMPLES> DSY_SDRAM_BSS forwardDelayLine;

OnePole reverseLpf;
OnePole forwardLpf;
OnePole recoveryHpf;
Compressor inputCompressor;
Oscillator reverseLfo;
SmoothRandomLfo forwardLfo;

float delaySamples;
float spreadSamples;
float modulation;
float forwardOut;
float delaySmoothingCoeff;
float modulationFadeCoeff;

float msToSamples(float ms);
float smoothingCoeff(float ms);

CpuLoadMeter cpuLoad;

void audioCallback(AudioHandle::InputBuffer in, AudioHandle::OutputBuffer out, size_t size) {

  cpuLoad.OnBlockStart();

  hw.ProcessAllControls();

  float targetDelaySamples = msToSamples(hw.pot1.Value());
  float targetSpreadSamples = msToSamples(hw.pot2.Value());
  float feedback = hw.pot3.Value();

  bool modulate = hw.sw1.On();
  float targetModulation = modulate ? 1.0f : 0.0f;

  // led1 modulation on
  hw.led1.Set(modulate);

  float spread = 0.0f;

  // process audio buffers
  for (size_t i = 0; i < size; i++) {
    fonepole(delaySamples, targetDelaySamples, delaySmoothingCoeff);
    fonepole(spreadSamples, targetSpreadSamples, delaySmoothingCoeff);
    fonepole(modulation, targetModulation, modulationFadeCoeff);

    // LFOs keep running even while modulation is off
    float lfo = reverseLfo.Process();
    spread = forwardLfo.Process();

    float reverseLength = delaySamples * (1.0f + modulation * REVERSE_LFO_DEPTH * lfo);
    float forwardDelay = (delaySamples + spreadSamples) * (1.0f + modulation * FORWARD_LFO_DEPTH * spread);

    float input = in[0][i];

    // compress the input
    float compressed = inputCompressor.Process(input);

    // low pass filter the feedback loop, recover with hpf to prevent low freq feedback
    float reverseOut = recoveryHpf.Process(reverseLpf.Process(reverseDelay.Process(compressed + feedback * forwardOut, reverseLength)));
    forwardOut = forwardLpf.Process(forwardDelayLine.ReadHermite(forwardDelay));
    forwardDelayLine.Write(reverseOut);

    float mix = DRY_GAIN * input + REVERSE_GAIN * reverseOut + FORWARD_GAIN * forwardOut;

    out[0][i] = MplsArtIndustrySeed::SoftClip(mix);
    out[1][i] = out[0][i];
  }

  // led2 spread LFO
  hw.led2.Set(modulation * (0.5f + 0.5f * spread));

  cpuLoad.OnBlockEnd();
}

int main(void) {

  // initialize hardware, including SDRAM
  hw.Init();

  hw.SetAudioSampleRate(SaiHandle::Config::SampleRate::SAI_96KHZ);

  // pot1, delay time in ms, linear
  hw.pot1.SetRange(MIN_DELAY_MS, MAX_DELAY_MS, Parameter::LINEAR);

  // pot2, spread in ms
  hw.pot2.SetRange(0.0f, MAX_SPREAD_MS, Parameter::LINEAR);

  // pot3, feedback
  hw.pot3.SetRange(0.0f, MAX_FEEDBACK, Parameter::LINEAR);

  reverseDelay.Init();
  forwardDelayLine.Init();

  reverseLpf.Init();
  reverseLpf.SetFilterMode(OnePole::FILTER_MODE_LOW_PASS);
  reverseLpf.SetFrequency(DARK_LPF_HZ / SAMPLE_RATE_HZ);

  inputCompressor.Init(SAMPLE_RATE_HZ);
  inputCompressor.SetThreshold(COMPRESSOR_THRESHOLD_DB);
  inputCompressor.SetRatio(COMPRESSOR_RATIO);
  inputCompressor.SetAttack(COMPRESSOR_ATTACK_MS);
  inputCompressor.SetRelease(COMPRESSOR_RELEASE_MS);

  forwardLpf.Init();
  forwardLpf.SetFilterMode(OnePole::FILTER_MODE_LOW_PASS);
  forwardLpf.SetFrequency(DARK_LPF_HZ / SAMPLE_RATE_HZ);

  recoveryHpf.Init();
  recoveryHpf.SetFilterMode(OnePole::FILTER_MODE_HIGH_PASS);
  recoveryHpf.SetFrequency(RECOVERY_HPF_HZ / SAMPLE_RATE_HZ);

  reverseLfo.Init(SAMPLE_RATE_HZ);
  reverseLfo.SetWaveform(Oscillator::WAVE_SIN);
  reverseLfo.SetFreq(REVERSE_LFO_RATE_HZ);
  reverseLfo.SetAmp(1.0f);

  forwardLfo.Init(SAMPLE_RATE_HZ, Random::GetValue());
  forwardLfo.SetFreq(FORWARD_LFO_RATE_HZ);

  delaySmoothingCoeff = smoothingCoeff(DELAY_SMOOTHING_MS);
  modulationFadeCoeff = smoothingCoeff(MODULATION_FADE_MS);

  // start at the pot positions rather than gliding from zero
  hw.ProcessAllControls();
  delaySamples = msToSamples(hw.pot1.Value());
  spreadSamples = msToSamples(hw.pot2.Value());
  modulation = hw.sw1.On() ? 1.0f : 0.0f;
  forwardOut = 0.0f;

  hw.StartLog(false);

  // a 'D' byte over USB serial, from make auto-dfu, resets into the bootloader
  hw.EnableDfuTrigger();
  cpuLoad.Init(hw.AudioSampleRate(), hw.AudioBlockSize());

  hw.PrintLine("Starting audio callback...");
  hw.StartAudio(audioCallback);

  uint32_t lastReportMs = System::GetNow();
  while (1) {
    // check for a DFU trigger often, so auto-dfu doesn't wait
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

float msToSamples(float ms) {
  return ms * SAMPLE_RATE_HZ / 1000.0f;
}

// one pole coefficient for a time constant in ms, at the sample rate
float smoothingCoeff(float ms) {
  return 1.0f - expf(-1.0f / msToSamples(ms));
}
