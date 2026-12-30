#include <vector>
#include <string>
#include <sstream>

struct Syllable {
    std::string text;
    bool startsWord;
    int extensions = 0;
};

std::vector<Syllable> parseLyrics(const std::string& line) {
    std::vector<Syllable> result;
    std::istringstream words(line);
    std::string word;
    while (words >> word) {
        bool first = true, start = true;
        for (char ch : word) {
            if (ch == '-' || ch == '_') {
                if (ch == '_' && !result.empty())
                    ++result.back().extensions;
                start = true;
            } else {
                if (start) {
                    result.push_back({"", first});
                    start = first = false;
                }
                result.back().text += ch;
            }
        }
    }
    return result;
}
