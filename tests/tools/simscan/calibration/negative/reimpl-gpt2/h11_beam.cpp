#include <algorithm>
#include <vector>

struct Head { double x, y; };

double beamSlope(const std::vector<Head>& notes, double maximum, bool shortBeam,
                 bool stemsUp = true) {
    if (notes.size() < 2)
        return 0;
    auto a = notes.front(), b = notes.back();
    if (a.x == b.x || a.y == b.y)
        return 0;
    double slope = (b.y - a.y) / (b.x - a.x);
    for (std::size_t i = 1; i + 1 < notes.size(); ++i) {
        double line = a.y + slope * (notes[i].x - a.x);
        if (stemsUp ? notes[i].y > line : notes[i].y < line)
            return 0;
    }
    double limit = std::max(0.0, maximum) * (shortBeam ? 0.5 : 1);
    return std::clamp(slope, -limit, limit);
}
