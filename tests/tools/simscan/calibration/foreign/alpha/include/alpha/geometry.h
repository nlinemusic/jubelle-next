// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Small geometry types for layout: points, rectangles, skylines.
#pragma once

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace alpha {

struct PointF {
    double x = 0.0;
    double y = 0.0;

    PointF operator+(const PointF& o) const { return {x + o.x, y + o.y}; }
    PointF operator-(const PointF& o) const { return {x - o.x, y - o.y}; }
    PointF operator*(double s) const { return {x * s, y * s}; }
    double dot(const PointF& o) const { return x * o.x + y * o.y; }
    double length() const { return std::hypot(x, y); }
};

struct RectF {
    double left = 0.0;
    double top = 0.0;
    double right = 0.0;
    double bottom = 0.0;

    double width() const { return right - left; }
    double height() const { return bottom - top; }
    bool isEmpty() const { return right <= left || bottom <= top; }

    bool intersects(const RectF& o) const
    {
        return left < o.right && o.left < right && top < o.bottom && o.top < bottom;
    }

    RectF united(const RectF& o) const
    {
        if (isEmpty()) return o;
        if (o.isEmpty()) return *this;
        return {std::min(left, o.left), std::min(top, o.top), std::max(right, o.right), std::max(bottom, o.bottom)};
    }

    RectF translated(double dx, double dy) const { return {left + dx, top + dy, right + dx, bottom + dy}; }

    RectF adjusted(double pad) const { return {left - pad, top - pad, right + pad, bottom + pad}; }
};

// A skyline records, along x, the highest (smallest y) extent of everything
// placed so far above a staff, so that new items can be stacked clear of it.
class Skyline {
public:
    struct Step {
        double x0;
        double x1;
        double y;
    };

    explicit Skyline(double floorY = std::numeric_limits<double>::infinity()) : floor_(floorY) {}

    void add(const RectF& r)
    {
        if (r.isEmpty()) {
            return;
        }
        std::vector<Step> next;
        bool placed = false;
        for (const Step& s : steps_) {
            if (s.x1 <= r.left || s.x0 >= r.right) {
                next.push_back(s);
                continue;
            }
            if (s.x0 < r.left) {
                next.push_back({s.x0, r.left, s.y});
            }
            double a = std::max(s.x0, r.left);
            double b = std::min(s.x1, r.right);
            next.push_back({a, b, std::min(s.y, r.top)});
            if (s.x1 > r.right) {
                next.push_back({r.right, s.x1, s.y});
            }
            placed = true;
        }
        if (!placed) {
            next.push_back({r.left, r.right, r.top});
        }
        std::sort(next.begin(), next.end(), [](const Step& a, const Step& b) { return a.x0 < b.x0; });
        steps_ = mergeEqual(next);
    }

    double topBetween(double x0, double x1) const
    {
        double y = floor_;
        for (const Step& s : steps_) {
            if (s.x1 > x0 && s.x0 < x1) {
                y = std::min(y, s.y);
            }
        }
        return y;
    }

    // How far a rectangle must move up to clear the skyline by 'gap'.
    double clearance(const RectF& r, double gap) const
    {
        double top = topBetween(r.left, r.right);
        double overlap = r.bottom + gap - top;
        return overlap > 0.0 ? overlap : 0.0;
    }

    const std::vector<Step>& steps() const { return steps_; }

private:
    static std::vector<Step> mergeEqual(const std::vector<Step>& in)
    {
        std::vector<Step> out;
        for (const Step& s : in) {
            if (!out.empty() && out.back().x1 == s.x0 && out.back().y == s.y) {
                out.back().x1 = s.x1;
            } else {
                out.push_back(s);
            }
        }
        return out;
    }

    double floor_;
    std::vector<Step> steps_;
};

inline double cubicAt(double p0, double p1, double p2, double p3, double t)
{
    double u = 1.0 - t;
    return u * u * u * p0 + 3.0 * u * u * t * p1 + 3.0 * u * t * t * p2 + t * t * t * p3;
}

// Approximates the bounding box of a cubic curve by sampling; good enough
// for collision checks of slurs and ties.
inline RectF curveBounds(const PointF& a, const PointF& c1, const PointF& c2, const PointF& b, int samples = 24)
{
    RectF r{a.x, a.y, a.x, a.y};
    for (int i = 1; i <= samples; ++i) {
        double t = static_cast<double>(i) / samples;
        double x = cubicAt(a.x, c1.x, c2.x, b.x, t);
        double y = cubicAt(a.y, c1.y, c2.y, b.y, t);
        r.left = std::min(r.left, x);
        r.right = std::max(r.right, x);
        r.top = std::min(r.top, y);
        r.bottom = std::max(r.bottom, y);
    }
    return r;
}

} // namespace alpha
