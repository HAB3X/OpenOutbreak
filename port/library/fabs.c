/* The C library's fabs. The original's file begins with an order to the PS2's assembler, which no other machine has. */
double fabs(double x) { return __builtin_fabs(x); }
