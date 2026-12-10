// Negative control for SPEC-906-R-104 (a), description 12.
// Written by session T-M01-04b from the plain-language description only.
#include <cctype>
#include <string>

namespace calib_s2 {

std::string partFileStem(const std::string& title, const std::string& instrument)
{
    const std::string joined = title + " " + instrument;
    std::string out;
    bool pendingDash = false;
    for (unsigned char c : joined) {
        if (std::isalnum(c)) {
            if (pendingDash && !out.empty())
                out += '-';
            pendingDash = false;
            out += static_cast<char>(c);
        } else {
            pendingDash = true;
        }
    }
    return out;
}

} // namespace calib_s2
