// Negative control for SPEC-906-R-104 (a), description 10.
// Written by session T-M01-04b from the plain-language description only.
#include <algorithm>
#include <vector>

namespace calib_s2 {

// A step function of height over x, as sorted, non-overlapping pieces.
class TopOutline {
public:
    struct Piece {
        double x0;
        double x1;
        double top;
    };

    void place(double left, double right, double top)
    {
        if (!(right > left))
            return;
        std::vector<Piece> next;
        next.reserve(m_pieces.size() + 3);
        double cursor = left; // part of [left,right) not yet covered by an old piece
        for (const Piece& p : m_pieces) {
            if (p.x1 <= left || p.x0 >= right) {
                next.push_back(p);
                continue;
            }
            if (p.x0 < left)
                next.push_back({p.x0, left, p.top});
            if (cursor < p.x0)
                next.push_back({cursor, p.x0, top});
            const double a = std::max(p.x0, left);
            const double b = std::min(p.x1, right);
            next.push_back({a, b, std::max(p.top, top)});
            cursor = b;
            if (p.x1 > right)
                next.push_back({right, p.x1, p.top});
        }
        if (cursor < right)
            next.push_back({cursor, right, top});
        std::sort(next.begin(), next.end(), [](const Piece& a, const Piece& b) { return a.x0 < b.x0; });
        m_pieces.clear();
        for (const Piece& p : next) {
            if (!m_pieces.empty() && m_pieces.back().x1 == p.x0 && m_pieces.back().top == p.top)
                m_pieces.back().x1 = p.x1;
            else
                m_pieces.push_back(p);
        }
    }

    const std::vector<Piece>& pieces() const { return m_pieces; }

private:
    std::vector<Piece> m_pieces;
};

} // namespace calib_s2
