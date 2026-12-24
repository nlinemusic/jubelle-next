#include <stdexcept>

double cubicEasing(double x, double x1, double y1, double x2, double y2) {
    if (!(x1 >= 0 && x1 <= 1 && x2 >= 0 && x2 <= 1))
        throw std::invalid_argument("Control x outside [0,1]");
    if (x <= 0) return 0;
    if (x >= 1) return 1;
    auto coordinate = [](double t, double a, double b) {
        double s = 1-t;
        return 3*s*s*t*a + 3*s*t*t*b + t*t*t;
    };
    double lo = 0, hi = 1;
    for (int i = 0; i < 55; ++i) {
        double mid = (lo + hi) / 2;
        double current = coordinate(mid, x1, x2);
        if (current == x) return coordinate(mid, y1, y2);
        if (current < x) lo = mid;
        else hi = mid;
    }
    return coordinate((lo+hi)/2, y1, y2);
}
