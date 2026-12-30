#include <string>
#include <cctype>

std::string partFileName(const std::string& title, const std::string& instrument) {
    std::string name;
    bool pending = false;
    for (unsigned char c : title + " " + instrument) {
        if (std::isalnum(c)) {
            if (pending)
                name += '-';
            name += c;
            pending = false;
        } else {
            pending = !name.empty();
        }
    }
    return name;
}
