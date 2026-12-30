// The JSON writer and reader of the fragment serialisation (SPEC-021-R-107),
// T-M02-06. RFC 8259 syntax; numbers are kept as text and converted by the
// value decoder, which accepts integers only.
#include "clip_codec.h"

namespace jubelle::editing::clip::codec {

namespace {

struct Reader {
    std::string_view s;
    std::size_t at = 0;
    int depth = 0;

    [[noreturn]] void bad() const { throw Malformed{}; }
    void space() {
        while (at < s.size() && (s[at] == ' ' || s[at] == '\t' || s[at] == '\n' || s[at] == '\r')) ++at;
    }
    char peek() {
        space();
        if (at >= s.size()) bad();
        return s[at];
    }
    void expect(char c) {
        if (peek() != c) bad();
        ++at;
    }
    void literal(std::string_view word) {
        if (s.substr(at, word.size()) != word) bad();
        at += word.size();
    }
    static void append_utf8(std::string& out, std::uint32_t cp) {
        if (cp < 0x80) {
            out += static_cast<char>(cp);
        } else if (cp < 0x800) {
            out += static_cast<char>(0xC0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }
    std::uint32_t hex4() {
        if (at + 4 > s.size()) bad();
        std::uint32_t v = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = s[at++];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= static_cast<std::uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') v |= static_cast<std::uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= static_cast<std::uint32_t>(c - 'A' + 10);
            else bad();
        }
        return v;
    }
    std::string string() {
        expect('"');
        std::string out;
        for (;;) {
            if (at >= s.size()) bad();
            const char c = s[at++];
            if (c == '"') return out;
            if (static_cast<unsigned char>(c) < 0x20) bad();
            if (c != '\\') {
                out += c;
                continue;
            }
            if (at >= s.size()) bad();
            const char e = s[at++];
            switch (e) {
            case '"': out += '"'; break;
            case '\\': out += '\\'; break;
            case '/': out += '/'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'u': {
                std::uint32_t cp = hex4();
                if (cp >= 0xD800 && cp < 0xDC00) {
                    if (at + 2 > s.size() || s[at] != '\\' || s[at + 1] != 'u') bad();
                    at += 2;
                    const std::uint32_t lo = hex4();
                    if (lo < 0xDC00 || lo >= 0xE000) bad();
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                } else if (cp >= 0xDC00 && cp < 0xE000) {
                    bad();
                }
                append_utf8(out, cp);
                break;
            }
            default: bad();
            }
        }
    }
    Json value() {
        if (++depth > 256) bad();
        Json j;
        const char c = peek();
        if (c == '{') {
            ++at;
            j.kind = Json::Kind::object;
            if (peek() == '}') {
                ++at;
            } else {
                for (;;) {
                    std::string key = string();
                    expect(':');
                    j.keys.push_back(std::move(key));
                    j.items.push_back(value());
                    if (peek() == ',') {
                        ++at;
                        continue;
                    }
                    expect('}');
                    break;
                }
            }
        } else if (c == '[') {
            ++at;
            j.kind = Json::Kind::array;
            if (peek() == ']') {
                ++at;
            } else {
                for (;;) {
                    j.items.push_back(value());
                    if (peek() == ',') {
                        ++at;
                        continue;
                    }
                    expect(']');
                    break;
                }
            }
        } else if (c == '"') {
            j.kind = Json::Kind::string;
            j.text = string();
        } else if (c == 't') {
            literal("true");
            j.kind = Json::Kind::boolean;
            j.boolean = true;
        } else if (c == 'f') {
            literal("false");
            j.kind = Json::Kind::boolean;
        } else if (c == 'n') {
            literal("null");
        } else if (c == '-' || (c >= '0' && c <= '9')) {
            const std::size_t from = at;
            if (s[at] == '-') ++at;
            while (at < s.size() && ((s[at] >= '0' && s[at] <= '9') || s[at] == '.' || s[at] == 'e' || s[at] == 'E' ||
                                     s[at] == '+' || s[at] == '-'))
                ++at;
            j.kind = Json::Kind::number;
            j.text = std::string(s.substr(from, at - from));
        } else {
            bad();
        }
        --depth;
        return j;
    }
};

} // namespace

Json parse(std::string_view text) {
    Reader r{text};
    Json j = r.value();
    r.space();
    if (r.at != text.size()) throw Malformed{};
    return j;
}

void put_string(std::string& out, std::string_view s) {
    static const char* hex = "0123456789abcdef";
    out += '"';
    for (const char c : s) {
        const auto u = static_cast<unsigned char>(c);
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (u < 0x20) {
            out += "\\u00";
            out += hex[u >> 4];
            out += hex[u & 15];
        } else out += c;
    }
    out += '"';
}

std::int64_t get_int(const Json& j) {
    if (j.kind != Json::Kind::number) throw Malformed{};
    std::int64_t v = 0;
    auto r = std::from_chars(j.text.data(), j.text.data() + j.text.size(), v);
    if (r.ec != std::errc() || r.ptr != j.text.data() + j.text.size()) throw Malformed{};
    return v;
}

std::uint64_t get_uint(const Json& j) {
    if (j.kind != Json::Kind::number) throw Malformed{};
    std::uint64_t v = 0;
    auto r = std::from_chars(j.text.data(), j.text.data() + j.text.size(), v);
    if (r.ec != std::errc() || r.ptr != j.text.data() + j.text.size()) throw Malformed{};
    return v;
}

const std::string& get_text(const Json& j) {
    if (j.kind != Json::Kind::string) throw Malformed{};
    return j.text;
}

const std::vector<Json>& get_array(const Json& j, std::size_t size) {
    // (an object's items are its member values: refused here)
    if (j.kind != Json::Kind::array) throw Malformed{};
    if (size != static_cast<std::size_t>(-1) && j.items.size() != size) throw Malformed{};
    return j.items;
}

} // namespace jubelle::editing::clip::codec
