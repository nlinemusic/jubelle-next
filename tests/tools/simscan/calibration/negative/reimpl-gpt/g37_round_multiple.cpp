#include <cmath>
#include <stdexcept>

enum class Rounding { Down, Up, TowardZero, HalfAway, HalfEven };

double roundMultiple(double number, double step, Rounding rule) {
    if (!(step > 0)) throw std::invalid_argument("Non-positive step");
    double q = number / step;
    constexpr double eps = 1e-9;
    double nearest = std::round(q);
    double rounded;
    if (std::abs(q-nearest) <= eps) rounded = nearest;
    else {
        double low = std::floor(q);
        switch (rule) {
        case Rounding::Down: rounded = low; break;
        case Rounding::Up: rounded = std::ceil(q); break;
        case Rounding::TowardZero: rounded = std::trunc(q); break;
        case Rounding::HalfAway:
        case Rounding::HalfEven:
            if (std::abs(q-low-0.5) <= eps) {
                if (rule == Rounding::HalfAway) rounded = q < 0 ? low : low+1;
                else rounded = std::fmod(low, 2) == 0 ? low : low+1;
            } else rounded = q-low < 0.5 ? low : low+1;
            break;
        default: throw std::invalid_argument("Unknown rounding rule");
        }
    }
    double result = rounded*step;
    return result == 0 ? 0 : result;
}
