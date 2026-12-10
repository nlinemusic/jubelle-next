// Independent re-implementations for the scanner's calibration (negative
// controls, SPEC-906-R-104 (a)), written from DESCRIPTIONS.md only.

#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace reimpl {

// 2. Variable-length quantity, written back to front into a small buffer.
void pushVlq(std::vector<unsigned char>& sink, std::uint32_t n)
{
    if (n >> 28)
        throw std::range_error("value needs more than 28 bits");
    unsigned char tmp[4];
    std::size_t len = 0;
    tmp[len++] = n & 0x7Fu;
    for (n >>= 7; n; n >>= 7)
        tmp[len++] = static_cast<unsigned char>(0x80u | (n & 0x7Fu));
    while (len)
        sink.push_back(tmp[--len]);
}

// 3. Reading it back.
std::uint32_t pullVlq(const std::vector<unsigned char>& src, std::size_t& at)
{
    std::uint32_t acc = 0;
    for (unsigned used = 1;; ++used) {
        if (at == src.size())
            throw std::runtime_error("ran out of bytes");
        unsigned char c = src[at];
        ++at;
        acc = acc * 128 + (c & 127u);
        if (c < 128)
            return acc;
        if (used == 4)
            throw std::runtime_error("quantity too long");
    }
}

// 4. Cost-bounded cache, least recently used first out.
template <class K, class V>
class BudgetCache {
public:
    explicit BudgetCache(std::size_t cap) : capacity(cap) {}

    V* find(const K& k)
    {
        auto hit = where.find(k);
        if (hit == where.end())
            return nullptr;
        recency.splice(recency.end(), recency, hit->second);
        return &hit->second->val;
    }

    void store(const K& k, V v, std::size_t c)
    {
        drop(k);
        if (c > capacity)
            return;
        recency.push_back({k, std::move(v), c});
        where[k] = std::prev(recency.end());
        spent += c;
        while (spent > capacity) {
            Item& oldest = recency.front();
            spent -= oldest.cost;
            where.erase(oldest.key);
            recency.pop_front();
        }
    }

    void drop(const K& k)
    {
        auto hit = where.find(k);
        if (hit != where.end()) {
            spent -= hit->second->cost;
            recency.erase(hit->second);
            where.erase(hit);
        }
    }

private:
    struct Item {
        K key;
        V val;
        std::size_t cost;
    };
    std::size_t capacity;
    std::size_t spent = 0;
    std::list<Item> recency;
    std::map<K, typename std::list<Item>::iterator> where;
};

template class BudgetCache<int, std::string>;

// 7. One UTF-8 character.
char32_t nextChar(const std::string& bytes, std::size_t& i)
{
    const auto lead = static_cast<unsigned char>(bytes[i]);
    int follow = lead < 0x80 ? 0 : lead >= 0xF0 && lead < 0xF8 ? 3 : lead >= 0xE0 ? 2 : lead >= 0xC0 ? 1 : -1;
    if (follow <= 0) {
        i += 1;
        return follow == 0 ? lead : 0xFFFD;
    }
    char32_t value = lead & (0x3F >> follow);
    if (i + follow >= bytes.size() + 1 || i + static_cast<std::size_t>(follow) > bytes.size() - 1) {
        i += 1;
        return 0xFFFD;
    }
    for (int k = 1; k <= follow; ++k) {
        const auto b = static_cast<unsigned char>(bytes[i + k]);
        if ((b >> 6) != 2) {
            i += 1;
            return 0xFFFD;
        }
        value = (value << 6) | (b & 0x3F);
    }
    i += static_cast<std::size_t>(follow) + 1;
    return value;
}

// 6. Lyric syllables.
enum class Link { Word, Hyphen, Melisma };

struct Syl {
    std::string text;
    Link link = Link::Word;
    int heldNotes = 0;
};

std::vector<Syl> syllables(const std::string& line)
{
    std::vector<Syl> out;
    std::string pending;
    auto emit = [&](Link how) {
        if (pending.empty() && how != Link::Melisma)
            return;
        out.push_back(Syl{pending, how, 0});
        pending.clear();
    };
    for (char ch : line) {
        switch (ch) {
        case '-':
            emit(Link::Hyphen);
            break;
        case ' ':
            emit(Link::Word);
            break;
        case '_':
            if (!pending.empty())
                emit(Link::Melisma);
            else if (!out.empty()) {
                out.back().link = Link::Melisma;
                out.back().heldNotes++;
            }
            break;
        default:
            pending += ch;
        }
    }
    emit(Link::Word);
    return out;
}

// 9. Multi-bar rests.
struct BarInfo {
    bool empty;
    bool rehearsal;
    bool meterChange;
    bool keyChange;
    bool doubleBarBefore;
};

struct RestBlock {
    std::size_t first;
    std::size_t length;
    bool condensed;
};

std::vector<RestBlock> multiRests(const std::vector<BarInfo>& bars, std::size_t atLeast)
{
    std::vector<RestBlock> blocks;
    std::size_t b = 0;
    while (b < bars.size()) {
        if (!bars[b].empty) {
            blocks.push_back({b++, 1, false});
            continue;
        }
        std::size_t end = b;
        do {
            ++end;
        } while (end < bars.size() && bars[end].empty && !bars[end].rehearsal && !bars[end].meterChange
                 && !bars[end].keyChange && !bars[end].doubleBarBefore);
        if (end - b >= atLeast) {
            blocks.push_back({b, end - b, true});
        } else {
            for (; b < end; ++b)
                blocks.push_back({b, 1, false});
        }
        b = end;
    }
    return blocks;
}

} // namespace reimpl
