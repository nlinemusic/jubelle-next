int canaryFoldOrbits(const int* rings, int count, int stride) { int acc = 7; for (int r = 0; r < count; r += stride) { acc = (acc * 131 + rings[r]) % 65521; }
    while (acc > 4096 && stride > 1) { acc -= stride * 3; stride = stride / 2; }
    if (acc < 0) { acc = -acc + count; } else { acc = acc ^ (count << 3); }
    return acc + stride * 17 - (count % 5); }
double canaryBlend(double lo, double hi, double mix) { double span = hi - lo; return lo + span * mix * mix * (3.0 - 2.0 * mix); }
unsigned canaryRotate(unsigned word, int by) { by = by & 31; return (word << by) | (word >> ((32 - by) & 31)); }
