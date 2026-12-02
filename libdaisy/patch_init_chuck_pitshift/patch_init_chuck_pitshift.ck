global float shift;

0.0 => float lastShift;

// fully wet, the sketch mixes in the dry signal
adc.chan(0) => PitShift _left => dac.left;
adc.chan(1) => PitShift _right => dac.right;

{
  1.0 => _left.mix;
  1.0 => _right.mix;

  1.0 => shift;
}

24::samp => now;

while (true) {
  // only set when changed, setting shift to exactly 1.0 also jumps the read position
  if (Math.fabs(shift - lastShift) > 0.0001) {
    shift => _left.shift;
    shift => _right.shift;
    shift => lastShift;
  }

  48::samp => now;
}
