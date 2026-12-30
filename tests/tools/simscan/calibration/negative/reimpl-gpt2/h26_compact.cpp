#include <vector>
#include <string>
#include <algorithm>

std::string compactList(std::vector<int> numbers) {
    std::sort(numbers.begin(), numbers.end());
    numbers.erase(std::unique(numbers.begin(), numbers.end()), numbers.end());
    std::string out;
    for (std::size_t i = 0; i < numbers.size();) {
        auto first = i++;
        while (i < numbers.size() && numbers[i] == numbers[i-1] + 1LL)
            ++i;
        if (!out.empty())
            out += ", ";
        out += std::to_string(numbers[first]);
        if (i - first > 1) {
            out += i - first == 2 ? ", " : "-";
            out += std::to_string(numbers[i-1]);
        }
    }
    return out;
}
