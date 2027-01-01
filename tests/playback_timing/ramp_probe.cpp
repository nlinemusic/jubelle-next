#include "tempo.h"
#include <iostream>

int main() {
    using namespace jubelle::perform::clock;
    using Q = jubelle::core::Rational;
    Tick start, length, enter, leave, initial, target, denominator;
    int shape;
    unsigned power;
    while (std::cin >> start >> length >> enter >> leave >> initial >> target
                    >> denominator >> shape >> power) {
        Ramp ramp{*Q::make(length, 192), *Q::make(initial, denominator),
                  *Q::make(target, denominator), static_cast<Curve>(shape), power};
        auto result = ramp_visit(start, ramp, *Q::make(enter, 192), *Q::make(leave, 192));
        if (result.failure == Failure::invalid) std::cout << "invalid";
        else if (result.failure == Failure::overflow) std::cout << "overflow";
        else std::cout << result.time;
        std::cout << '\n';
    }
}
