/* The sums with 8-byte decimals that the PS2 has no steps for. There the compiler calls a helper of this name for each; here the tool that
   lowers the C writes the steps in its place. Only for tools/trial.py, which compares the two. */
float dptofp(double value) { return value; }
double litodp(int value) { return value; }
int dptoli(double value) { return value; }
double dpadd(double a, double b) { return a + b; }
double dpsub(double a, double b) { return a - b; }
double dpmul(double a, double b) { return a * b; }
double dpdiv(double a, double b) { return a / b; }
