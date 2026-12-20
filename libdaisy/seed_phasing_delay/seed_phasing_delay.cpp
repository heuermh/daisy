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

using namespace daisy;
using namespace daisysp;
using namespace mplsartindustry;

/*

  Phasing delay, two parallel delay lines with slightly different delay times.

  The dark ("analog") delay line has a low pass filter on its output,
  the bright ("digital") delay line a high pass filter. The bright delay time is the dark delay
  time plus the spread. With modulation on, a sine LFO wobbles the dark delay time and a smooth
  random LFO wanders the spread.

  Inspired by LiCK PhasingDelay.ck, https://github.com/heuermh/lick

 */

MplsArtIndustrySeed hw;

constexpr float SAMPLE_RATE_HZ = 96000.0f;

// pot1, delay time, linear
constexpr float MIN_DELAY_MS = 20.0f;
constexpr float MAX_DELAY_MS = 1200.0f;

// pot2, feedback
constexpr float MAX_FEEDBACK = 0.99f;

// pot3, bright delay time minus dark delay time
constexpr float MAX_SPREAD_MS = 20.0f;

// dark delay time LFO, sine, depth relative to delay time
constexpr float DARK_LFO_RATE_HZ = 0.5f;
constexpr float DARK_LFO_DEPTH = 0.005f;

// spread LFO, smooth random, depth relative to spread
constexpr float SPREAD_LFO_RATE_HZ = 0.01f;
constexpr float SPREAD_LFO_DEPTH = 0.25f;

// feedback filters
constexpr float DARK_LPF_HZ = 4000.0f;
constexpr float BRIGHT_HPF_HZ = 500.0f;

// output mix
constexpr float DRY_GAIN = 1.0f;
constexpr float DARK_GAIN = 0.5f;
constexpr float BRIGHT_GAIN = 0.5f;

// smoothing, pot changes glide the delay times like tape, modulation fades in and out on SW1
constexpr float DELAY_SMOOTHING_MS = 100.0f;
constexpr float MODULATION_FADE_MS = 250.0f;

// delay line sizes, with room for modulation and the Hermite interpolation taps
constexpr size_t INTERPOLATION_SAMPLES = 4;
constexpr size_t DARK_DELAY_SAMPLES =
  static_cast<size_t>(MAX_DELAY_MS * (1.0f + DARK_LFO_DEPTH) * SAMPLE_RATE_HZ / 1000.0f) + INTERPOLATION_SAMPLES;
constexpr size_t BRIGHT_DELAY_SAMPLES =
  DARK_DELAY_SAMPLES + static_cast<size_t>(MAX_SPREAD_MS * (1.0f + SPREAD_LFO_DEPTH) * SAMPLE_RATE_HZ / 1000.0f);

// ~460 KB each, in SDRAM
DelayLine<float, DARK_DELAY_SAMPLES> DSY_SDRAM_BSS darkDelayLine;
DelayLine<float, BRIGHT_DELAY_SAMPLES> DSY_SDRAM_BSS brightDelayLine;

OnePole darkLpf;
OnePole brightHpf;
Oscillator darkLfo;
SmoothRandomLfo spreadLfo;

float delaySamples;
float spreadSamples;
float modulation;
float delaySmoothingCoeff;
float modulationFadeCoeff;

float msToSamples(float ms);
float smoothingCoeff(float ms);

CpuLoadMeter cpuLoad;

void audioCallback(AudioHandle::InputBuffer in, AudioHandle::OutputBuffer out, size_t size) {

  cpuLoad.OnBlockStart();

  hw.ProcessAllControls();

  float targetDelaySamples = msToSamples(hw.pot1.Value());
  float feedback = hw.pot2.Value();
  float targetSpreadSamples = msToSamples(hw.pot3.Value());

  bool modulate = hw.sw1.On();
  float targetModulation = modulate ? 1.0f : 0.0f;

  // led1 shows modulation on
  hw.led1.Set(modulate);

  float lfo = 0.0f;

  // process audio buffers
  for (size_t i = 0; i < size; i++) {
    fonepole(delaySamples, targetDelaySamples, delaySmoothingCoeff);
    fonepole(spreadSamples, targetSpreadSamples, delaySmoothingCoeff);
    fonepole(modulation, targetModulation, modulationFadeCoeff);

    // LFOs keep running while modulation is off
    lfo = darkLfo.Process();
    float spread = spreadLfo.Process();

    float darkDelay = delaySamples * (1.0f + modulation * DARK_LFO_DEPTH * lfo);
    float brightDelay = darkDelay + spreadSamples * (1.0f + modulation * SPREAD_LFO_DEPTH * spread);

    // dark output is low pass filtered, bright output is high pass filtered, before both the mix and the
    // feedback, so the first repeat is filtered and each later repeat again
    float darkOut = darkLpf.Process(darkDelayLine.ReadHermite(darkDelay));
    float brightOut = brightHpf.Process(brightDelayLine.ReadHermite(brightDelay));

    // mono input from the left channel
    float input = in[0][i];

    darkDelayLine.Write(input + feedback * darkOut);
    brightDelayLine.Write(input + feedback * brightOut);

    float mix = DRY_GAIN * input + DARK_GAIN * darkOut + BRIGHT_GAIN * brightOut;

    out[0][i] = MplsArtIndustrySeed::SoftClip(mix);
    out[1][i] = out[0][i];
  }

  // led2 shows the dark delay LFO position, fading out with modulation
  hw.led2.Set(modulation * (0.5f + 0.5f * lfo));

  cpuLoad.OnBlockEnd();
}

int main(void) {

  // initialize hardware, including SDRAM
  hw.Init();

  hw.SetAudioSampleRate(SaiHandle::Config::SampleRate::SAI_96KHZ);

  // pot1, delay time in ms, linear
  hw.pot1.SetRange(MIN_DELAY_MS, MAX_DELAY_MS, Parameter::LINEAR);

  // pot2, feedback
  hw.pot2.SetRange(0.0f, MAX_FEEDBACK, Parameter::LINEAR);

  // pot3, spread in ms
  hw.pot3.SetRange(0.0f, MAX_SPREAD_MS, Parameter::LINEAR);

  darkDelayLine.Init();
  brightDelayLine.Init();

  darkLpf.Init();
  darkLpf.SetFilterMode(OnePole::FILTER_MODE_LOW_PASS);
  darkLpf.SetFrequency(DARK_LPF_HZ / SAMPLE_RATE_HZ);

  brightHpf.Init();
  brightHpf.SetFilterMode(OnePole::FILTER_MODE_HIGH_PASS);
  brightHpf.SetFrequency(BRIGHT_HPF_HZ / SAMPLE_RATE_HZ);

  darkLfo.Init(SAMPLE_RATE_HZ);
  darkLfo.SetWaveform(Oscillator::WAVE_SIN);
  darkLfo.SetFreq(DARK_LFO_RATE_HZ);
  darkLfo.SetAmp(1.0f);

  spreadLfo.Init(SAMPLE_RATE_HZ, Random::GetValue());
  spreadLfo.SetFreq(SPREAD_LFO_RATE_HZ);

  delaySmoothingCoeff = smoothingCoeff(DELAY_SMOOTHING_MS);
  modulationFadeCoeff = smoothingCoeff(MODULATION_FADE_MS);

  // start at the pot positions rather than gliding from zero
  hw.ProcessAllControls();
  delaySamples = msToSamples(hw.pot1.Value());
  spreadSamples = msToSamples(hw.pot3.Value());
  modulation = hw.sw1.On() ? 1.0f : 0.0f;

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

float msToSamples(float ms) {
  return ms * SAMPLE_RATE_HZ / 1000.0f;
}

// one pole coefficient for a time constant in ms, at the sample rate
float smoothingCoeff(float ms) {
  return 1.0f - expf(-1.0f / msToSamples(ms));
}
