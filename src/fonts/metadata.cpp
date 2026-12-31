#include "jubelle/fonts/fonts.h"
#include <algorithm>
#include <charconv>
#include <limits>
#include <memory>
#include <new>
#include <cstdint>

namespace jubelle::fonts {
namespace {
using View = std::string_view;
struct Node {
    char kind{};
    std::string value;
    std::map<std::string,std::unique_ptr<Node>,std::less<>> fields;
    std::vector<Node> items;
    const Node& get(View key) const {
        static const Node absent;
        auto i = fields.find(key);
        return i == fields.end() ? absent : *i->second;
    }
    const auto& object() const {
        return fields;
    }
    const auto& array() const {
        return items;
    }
};
bool scalar(unsigned c) { return c <= 0x10ffff && !(c >= 0xd800 && c <= 0xdfff); }
bool digit(char c) { return c >= '0' && c <= '9'; }
struct Reader {
    View input;
    std::size_t nodes{};
    char peek() const { return input.empty() ? 0 : input.front(); }
    char pop() {
        if (input.empty()) throw Error::syntax;
        char c = peek();
        input.remove_prefix(1);
        return c;
    }
    bool take(char c) {
        if (peek() != c) return false;
        pop();
        return true;
    }
    void space() { while (take(' ') || take('\t') || take('\n') || take('\r')) {} }
    unsigned hex() {
        unsigned value{};
        for (int i=0; i<4; ++i) {
            const char c = pop();
            const auto n = View("0123456789abcdefABCDEF").find(c);
            if (n == View::npos) throw Error::syntax;
            value = value * 16 + static_cast<unsigned>(n >= 16 ? n-6 : n);
        }
        return value;
    }
    std::string string() {
        if (!take('"')) throw Error::syntax;
        std::string s;
        while (!take('"')) {
            unsigned c = static_cast<unsigned char>(pop());
            if (c < 32) throw Error::syntax;
            if (c == '\\') {
                const auto e = pop();
                if (e == 'u') {
                    c = hex();
                    if (c >= 0xd800 && c <= 0xdbff) {
                        if (!take('\\') || !take('u')) throw Error::syntax;
                        const unsigned low = hex();
                        if (low < 0xdc00 || low > 0xdfff) throw Error::syntax;
                        c = 0x10000 + (c-0xd800)*1024 + low-0xdc00;
                    }
                } else {
                    auto i = View("\"\\/bfnrt").find(e);
                    if (i == View::npos) throw Error::syntax;
                    c = static_cast<unsigned char>("\"\\/\b\f\n\r\t"[i]);
                }
            } else if (c >= 128) {
                if (c < 194 || c > 244) throw Error::syntax;
                const unsigned count = c < 224 ? 1 : c < 240 ? 2 : 3;
                c &= 63u >> count;
                for (unsigned i=0; i<count; ++i) {
                    const unsigned next = static_cast<unsigned char>(pop());
                    if ((next & 192) != 128) throw Error::syntax;
                    c = (c << 6) | (next & 63);
                }
                if ((count == 2 && c < 2048) || (count == 3 && c < 65536)) throw Error::syntax;
            }
            if (!scalar(c)) throw Error::syntax;
            if (c < 128) s += static_cast<char>(c);
            else {
                unsigned count = c < 2048 ? 1 : c < 65536 ? 2 : 3;
                s += static_cast<char>((count == 1 ? 192u : count == 2 ? 224u : 240u) | (c >> (6*count)));
                while (count) s += static_cast<char>(128 | ((c >> (6 * --count)) & 63));
            }
            if (s.size() > 4096) throw Error::limit;
        }
        return s;
    }
    void digits() {
        if (!digit(peek())) throw Error::syntax;
        while (digit(peek())) pop();
    }
    Node read(unsigned depth = 0) {
        if (++nodes > 524288) throw Error::limit;
        space();
        Node n;
        n.kind = peek();
        if (take('{') || take('[')) {
            if (depth >= 16) throw Error::limit;
            const bool object = n.kind == '{';
            const char close = object ? '}' : ']';
            space();
            if (take(close)) return n;
            do {
                if (object) {
                    if (n.fields.size() >= 65536) throw Error::limit;
                    space();
                    auto key = string();
                    space();
                    if (!take(':')) throw Error::syntax;
                    if (!n.fields.emplace(std::move(key), std::make_unique<Node>(read(depth+1))).second) throw Error::syntax;
                } else n.items.push_back(read(depth+1));
                space();
            } while (take(','));
            if (!take(close)) throw Error::syntax;
        } else if (peek() == '"') n.value = string();
        else if (peek() == 't' || peek() == 'f' || peek() == 'n') {
            const View token = peek() == 't' ? "true" : peek() == 'f' ? "false" : "null";
            for (char c : token) if (!take(c)) throw Error::syntax;
        } else {
            const auto start = input;
            take('-');
            if (!take('0')) digits();
            if (take('.')) digits();
            if (take('e') || take('E')) {
                if (!take('+')) take('-');
                digits();
            }
            n.kind = '#';
            n.value = start.substr(0, start.size()-input.size());
        }
        return n;
    }
};

// Convert decimal notation directly, with no binary floating-point step.
std::optional<Rational> number(const Node& node, int maximum = 64) {
    if (node.kind != '#') return {};
    View token = node.value;
    const bool negative = token.front() == '-';
    if (negative) token.remove_prefix(1);
    int scale = 0;
    auto exponent = token.find_first_of("eE");
    if (exponent != View::npos) {
        auto exp = token.substr(exponent+1);
        if (exp.front() == '+') exp.remove_prefix(1);
        if (std::from_chars(exp.data(), exp.data()+exp.size(), scale).ec != std::errc{} ||
            scale < -20000000 || scale > 20000000) return {};
        token = token.substr(0, exponent);
    }
    std::string digits(token);
    const auto dot = digits.find('.');
    if (dot != View::npos) {
        scale -= static_cast<int>(digits.size()-dot-1);
        digits.erase(dot,1);
    }
    while (!digits.empty() && digits.back() == '0') { digits.pop_back(); ++scale; }
    if (digits.empty()) return Rational{};
    digits.erase(0, digits.find_first_not_of('0'));
    if (scale > 2 || scale < -62 || digits.size() > 65) return {};
    // Cancel powers before narrowing a long decimal to the model's int64 pair.
    std::int64_t denominator = 1;
    for (int factor : {2,5}) for (int i=0; i < -scale; ++i) {
        if ((digits.back()-'0') % factor == 0) {
            int carry = 0;
            for (char& ch : digits) {
                const int v = carry*10 + (ch-'0');
                ch = static_cast<char>('0'+v/factor);
                carry = v%factor;
            }
        } else {
            if (denominator > std::numeric_limits<std::int64_t>::max()/factor) return {};
            denominator *= factor;
        }
    }
    if (scale > 0) digits.append(static_cast<std::size_t>(scale),'0');
    std::int64_t numerator{};
    if (std::from_chars(digits.data(),digits.data()+digits.size(),numerator).ec != std::errc{}) return {};
    const auto r = Rational::make(negative ? -numerator : numerator, denominator);
    if (!r || *r > Rational::integer(maximum) || *r < Rational::integer(-maximum)) return {};
    return *r;
}
std::optional<Point> point(const Node& n) {
    if (n.items.size() != 2) return {};
    const auto x = number(n.items[0]), y = number(n.items[1]);
    if (!x || !y) return {};
    return Point{*x,*y};
}
bool identifier(View s) {
    if (s == "4stringTabClef" || s == "6stringTabClef") return true; // SMuFL 1.4, R-13 [confirm]
    return !s.empty() && s.front() >= 'a' && s.front() <= 'z' &&
        std::all_of(s.begin(),s.end(),[](char c) {
            return digit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        });
}
Code codepoint(const Node& n, bool alternate) {
    const View s = n.get("codepoint").value;
    if (!s.starts_with("U+") || s.size() < 6 || s.size() > 8) return 0;
    unsigned cp{};
    const auto end = s.data()+s.size();
    auto result = std::from_chars(s.data()+2,end,cp,16);
    if (result.ec != std::errc{} || result.ptr != end || !scalar(cp)) return 0;
    if (!alternate && (cp < 0xe000 || cp > 0xf8ff)) return 0;
    return static_cast<Code>(cp);
}
View canonical_version(View version) {
    const auto dot = version.find('.');
    if (dot == View::npos || dot == 0 || dot+1 == version.size() ||
        version.find('.', dot+1) != View::npos ||
        version.find_first_not_of("0123456789.") != View::npos) return version;
    while (version.ends_with('0')) version.remove_suffix(1);
    if (version.ends_with('.')) version.remove_suffix(1);
    return version;
}
Metadata extract(const Node& root, View family, View version) {
    Metadata m;
    m.family = root.get("fontName").value;
    if (m.family.empty() || root.get("fontName").kind != '"' || m.family != family) throw Error::name;
    const auto& v = root.get("fontVersion");
    if (v.kind && v.kind != '#' && v.kind != '"') throw Error::version;
    m.version = v.value;
    if (!version.empty() && v.kind && canonical_version(version) != canonical_version(m.version)) throw Error::version;
    auto issue = [&](const std::string& label) {
        if (m.issues.size() < 1024) m.issues.push_back(label);
    };
    auto section = [&](const char* key) -> const auto& {
        const auto& value = root.get(key);
        if (value.kind && value.kind != '{') issue(key);
        return value.object();
    };
    for (const auto& [key,entry] : section("engravingDefaults")) {
        const Node& n = *entry;
        if (key == "textFontFamily") {
            for (const auto& item : n.array())
                if (item.kind == '"') m.text_families.push_back(item.value);
        } else if (n.kind == '#') {
            auto x = number(n,2);
            if (!x || x->sign() < 0 || (x->is_zero() && key != "legerLineExtension")) issue(key);
            else m.defaults.emplace(key,*x);
        } else issue(key);
    }
    for (const auto& [name,entry] : section("glyphBBoxes")) {
        const Node& n = *entry;
        auto sw = point(n.get("bBoxSW")), ne = point(n.get("bBoxNE"));
        if (identifier(name) && sw && ne && sw->x <= ne->x && sw->y <= ne->y)
            m.metrics[name].box = Box{*sw,*ne};
        else issue(name);
    }
    for (const auto& [name,entry] : section("glyphAdvanceWidths")) {
        const Node& n = *entry;
        auto width = number(n);
        if (identifier(name) && width && width->sign() >= 0) m.metrics[name].advance = *width;
        else issue(name);
    }
    for (const auto& [name,entry] : section("glyphsWithAnchors")) {
        const Node& n = *entry;
        if (!identifier(name)) { issue(name); continue; }
        for (const auto& [anchor,p] : n.fields) {
            if (auto xy = point(*p)) m.metrics[name].anchors.emplace(anchor,*xy);
            else issue(anchor);
        }
    }
    for (const auto& [name,entry] : section("optionalGlyphs")) {
        const Node& n = *entry;
        const Code code = codepoint(n,false);
        if (!identifier(name) || !code) { issue(name); continue; }
        m.optional.emplace(name,code);
        for (const auto& item : n.get("classes").array())
            if (item.kind == '"') m.classes[name].push_back(item.value);
    }
    for (const auto& [name,entry] : section("ligatures")) {
        const Node& n = *entry;
        const Code code = codepoint(n,false);
        std::vector<std::string> parts;
        for (const auto& item : n.get("componentGlyphs").array()) {
            if (!identifier(item.value)) { parts.clear(); break; }
            parts.push_back(item.value);
        }
        if (!identifier(name) || !code || parts.size() < 2) { issue(name); continue; }
        m.ligatures.emplace(name,code);
        m.components.emplace(name,std::move(parts));
    }
    auto variant = [&](const Node& item) {
        Variant alt{item.get("name").value,codepoint(item,true)};
        if (!identifier(alt.name) || !alt.code) { issue(alt.name); return Variant{}; }
        auto [it, inserted] = m.alternates.emplace(alt.name,alt.code);
        if (!inserted && it->second != alt.code) { issue(alt.name); return Variant{}; }
        return alt;
    };
    for (const auto& [name,entry] : section("glyphsWithAlternates")) {
        const Node& n = *entry;
        if (!identifier(name)) { issue(name); continue; }
        if (n.get("alternates").kind != '[') { issue(name); continue; }
        for (const auto& item : n.get("alternates").array())
            if (auto alt = variant(item); alt.code) m.alternate_names[name].push_back(alt.name);
    }
    for (const auto& [tag,entry] : section("sets")) {
        const Node& n = *entry;
        if (tag.size()!=4 || !tag.starts_with("ss") || !digit(tag[2]) || !digit(tag[3]) ||
            tag < "ss01" || tag > "ss20") continue;
        if (n.get("glyphs").kind != '[') { issue(tag); continue; }
        auto& set = m.sets[tag];
        set.type = n.get("type").value;
        set.description = n.get("description").value;
        for (const auto& item : n.get("glyphs").array()) {
            const auto& base = item.get("alternateFor").value;
            if (!identifier(base) || set.variants.contains(base)) { issue(base); continue; }
            auto alt = variant(item);
            if (alt.code) set.variants.emplace(base,std::move(alt));
        }
    }
    return m;
}
} // namespace

ParseResult read_metadata(View json, View family, View version) {
    if (json.size() > 16u*1024*1024) return Error::limit;
    try {
        Reader reader{json};
        auto root = reader.read();
        reader.space();
        if (!reader.input.empty()) return Error::syntax;
        if (root.kind != '{') return Error::structure;
        return extract(root,family,version);
    } catch (Error e) { return e; }
    catch (const std::bad_alloc&) { return Error::limit; }
}
} // namespace jubelle::fonts
