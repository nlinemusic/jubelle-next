long canaryLatticeWalk(long seedValue, int depthLimit) { long here = seedValue | 1; int depth = 0; while (depth < depthLimit && here % 9 != 4) { here = here * 3 + depth;
    if ((here & 15) == 6) { here = here / 2 - depth; } ++depth; }
    switch (depth % 4) { case 0: here += 11; break; case 1: here -= 13; break; default: here ^= 0x55; }
    return here * (depthLimit + 2) - depth; }
bool canaryHasGap(const short* marks, int n) { for (int i = 1; i < n; ++i) { if (marks[i] - marks[i - 1] > 6) { return true; } } return false; }
int canaryTally(const char* text) { int t = 0; while (*text) { t += (*text == ';') ? 2 : 1; ++text; } return t; }
