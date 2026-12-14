//
// Ultrasaw, adapted from LiCK lick/synth/Ultrasaw.ck, without the ADSR
//
// inspired by
// https://atosynth.blogspot.com/2016/07/the-ultrasaw-explained.html
//

class Ultrasaw extends Chugraph
{
    // phase ramps 0.0 to 1.0 at freq, shared by all three saws
    Phasor _phasor;

    SawOsc _saw;
    SawOsc _phasedSaw1; // phase LFO fixed at 1.0 Hz
    SawOsc _phasedSaw2; // phase LFO variable between 0.1 Hz and 10.0 Hz

    SinOsc _lfo1;
    SinOsc _lfo2;

    Gain _phase1;
    Gain _phase2;

    // wrap phase to 0.0 to 1.0, SawOsc sync(1) only subtracts 1.0 once and does not wrap negative phase
    Phasor _wrap1;
    Phasor _wrap2;

    Gain _phasedMix;
    Gain _mix;

    float _freq;
    float _amount;
    float _lfoRate;

    {
        _phasor => _saw => _mix => outlet;
        _phasor => _phase1 => _wrap1 => _phasedSaw1 => _phasedMix => _mix;
        _phasor => _phase2 => _wrap2 => _phasedSaw2 => _phasedMix;

        _lfo1 => _phase1;
        _lfo2 => _phase2;

        // sync phase to input
        _saw.sync(1);
        _phasedSaw1.sync(1);
        _phasedSaw2.sync(1);
        _wrap1.sync(1);
        _wrap2.sync(1);

        // LFOs swing the phase +/- half a cycle
        0.5 => _lfo1.gain;
        0.5 => _lfo2.gain;

        0.5 => _phasedSaw1.gain;
        0.5 => _phasedSaw2.gain;

        1.0 => _lfo1.freq;
    }

    fun float freq(float f)
    {
        f => _freq;
        f => _phasor.freq;
        return f;
    }

    fun float lfoRate(float f)
    {
        f => _lfoRate;
        f => _lfo2.freq;
        return f;
    }

    fun float amount(float f)
    {
        f => _amount;
        f => _phasedMix.gain;

        // keep loudness within ~2 dB of a plain saw, average power is 1 + amount^2 if the saws were uncorrelated
        1.0 / Math.sqrt(1.0 + f * f) => _mix.gain;

        return f;
    }
}

// written by the sketch before each audio block
global float freq;
global float amount;
global float lfoRate;

Ultrasaw ultrasaw => dac;

48::samp => now;

while (true) {
  freq => ultrasaw.freq;
  amount => ultrasaw.amount;
  lfoRate => ultrasaw.lfoRate;

  96::samp => now;
}
