// The PS2 has no infinity: 1 / 0 gives its largest number.
float one_over(float value) { return value != 0.0 ? 1.0 / value : 3.4028234e38; }
