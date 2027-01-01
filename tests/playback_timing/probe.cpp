#include "clock.h"
#include <bit>
#include <iostream>

int main() {
    using namespace jubelle::perform::clock;
    using jubelle::core::Rational;
    Tick start{}, a{}, b{}, c{}, d{}, e{}, f{};
    std::uint32_t rate{};
    while (std::cin >> start >> rate >> a >> b >> c >> d >> e >> f) {
        const auto sample = frame(start, rate);
        if (sample) std::cout << *sample;
        else std::cout << "invalid";
        std::cout << ' ' << std::bit_cast<std::uint64_t>(seconds(start)) << ' ';
        const auto result = position(start, Rational::make(a,b).value(),
                                     Rational::make(c,d).value(), Rational::make(e,f).value());
        switch (result.failure) {
        case Failure::none: std::cout << result.time; break;
        case Failure::invalid: std::cout << "invalid"; break;
        case Failure::overflow: std::cout << "overflow"; break;
        }
        std::cout << '\n';
    }
    return std::cin.eof() ? 0 : 1;
}
