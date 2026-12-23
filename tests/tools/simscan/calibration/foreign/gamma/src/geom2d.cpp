// Pseudo-foreign calibration code (invented for the scanner's self-test).
// Plane geometry used by the pseudo-gamma drawing layer: segment crossing,
// polygon tests, hulls, curve flattening and shelf packing of boxes.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

namespace pgam {

struct Pt {
    double x = 0.0;
    double y = 0.0;
};

static double cross3(const Pt& o, const Pt& a, const Pt& b)
{
    return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
}

enum class CrossKind { None, Point, Overlap };

struct Crossing {
    CrossKind kind = CrossKind::None;
    Pt a;          // the point, or the start of the shared piece
    Pt b;          // the end of the shared piece (Overlap only)
};

// Where two closed segments p0-p1 and q0-q1 meet. Parallel segments on one
// line report the shared piece (or a single point when they only touch).
Crossing crossSegments(Pt p0, Pt p1, Pt q0, Pt q1, double eps)
{
    Crossing out;
    const double rx = p1.x - p0.x;
    const double ry = p1.y - p0.y;
    const double sx = q1.x - q0.x;
    const double sy = q1.y - q0.y;
    const double denom = rx * sy - ry * sx;
    const double qpx = q0.x - p0.x;
    const double qpy = q0.y - p0.y;
    if (std::fabs(denom) <= eps) {
        if (std::fabs(qpx * ry - qpy * rx) > eps) {
            return out; // parallel, apart
        }
        const double rr = rx * rx + ry * ry;
        if (rr <= eps) {
            // first segment is a point
            const double ss = sx * sx + sy * sy;
            double t = ss <= eps ? 0.0 : ((p0.x - q0.x) * sx + (p0.y - q0.y) * sy) / ss;
            Pt proj{q0.x + t * sx, q0.y + t * sy};
            if (t >= -eps && t <= 1.0 + eps && std::hypot(proj.x - p0.x, proj.y - p0.y) <= eps) {
                out.kind = CrossKind::Point;
                out.a = p0;
            }
            return out;
        }
        double t0 = (qpx * rx + qpy * ry) / rr;
        double t1 = t0 + (sx * rx + sy * ry) / rr;
        if (t0 > t1) {
            std::swap(t0, t1);
        }
        double lo = std::max(0.0, t0);
        double hi = std::min(1.0, t1);
        if (lo > hi + eps) {
            return out;
        }
        out.a = Pt{p0.x + lo * rx, p0.y + lo * ry};
        if (hi - lo <= eps) {
            out.kind = CrossKind::Point;
        } else {
            out.kind = CrossKind::Overlap;
            out.b = Pt{p0.x + hi * rx, p0.y + hi * ry};
        }
        return out;
    }
    const double t = (qpx * sy - qpy * sx) / denom;
    const double u = (qpx * ry - qpy * rx) / denom;
    if (t < -eps || t > 1.0 + eps || u < -eps || u > 1.0 + eps) {
        return out;
    }
    out.kind = CrossKind::Point;
    out.a = Pt{p0.x + t * rx, p0.y + t * ry};
    return out;
}

static bool onSegment(const Pt& a, const Pt& b, const Pt& p, double eps)
{
    if (std::fabs(cross3(a, b, p)) > eps * std::max(1.0, std::hypot(b.x - a.x, b.y - a.y))) {
        return false;
    }
    return p.x >= std::min(a.x, b.x) - eps && p.x <= std::max(a.x, b.x) + eps &&
           p.y >= std::min(a.y, b.y) - eps && p.y <= std::max(a.y, b.y) + eps;
}

// 1 inside, 0 on the boundary, -1 outside, for a simple or self-touching
// polygon given as its vertices in order (closing edge implied). Uses the
// even-odd rule.
int classifyPoint(const std::vector<Pt>& poly, Pt p, double eps)
{
    const std::size_t n = poly.size();
    if (n < 3) {
        for (std::size_t i = 0; i + 1 < n; ++i) {
            if (onSegment(poly[i], poly[i + 1], p, eps)) {
                return 0;
            }
        }
        return -1;
    }
    bool inside = false;
    for (std::size_t i = 0, j = n - 1; i < n; j = i++) {
        const Pt& a = poly[j];
        const Pt& b = poly[i];
        if (onSegment(a, b, p, eps)) {
            return 0;
        }
        if ((b.y > p.y) != (a.y > p.y)) {
            double xCross = b.x + (p.y - b.y) * (a.x - b.x) / (a.y - b.y);
            if (p.x < xCross) {
                inside = !inside;
            }
        }
    }
    return inside ? 1 : -1;
}

// Convex hull, counter-clockwise from the lowest-then-leftmost point, without
// collinear points on the edges. Duplicate input points are allowed.
std::vector<Pt> hullOf(std::vector<Pt> pts)
{
    std::sort(pts.begin(), pts.end(), [](const Pt& a, const Pt& b) {
        return a.y < b.y || (a.y == b.y && a.x < b.x);
    });
    pts.erase(std::unique(pts.begin(), pts.end(), [](const Pt& a, const Pt& b) {
        return a.x == b.x && a.y == b.y;
    }), pts.end());
    if (pts.size() < 3) {
        return pts;
    }
    const Pt pivot = pts.front();
    std::sort(pts.begin() + 1, pts.end(), [&pivot](const Pt& a, const Pt& b) {
        double c = cross3(pivot, a, b);
        if (c != 0.0) {
            return c > 0.0;
        }
        double da = (a.x - pivot.x) * (a.x - pivot.x) + (a.y - pivot.y) * (a.y - pivot.y);
        double db = (b.x - pivot.x) * (b.x - pivot.x) + (b.y - pivot.y) * (b.y - pivot.y);
        return da < db;
    });
    std::vector<Pt> stack;
    for (const Pt& p : pts) {
        while (stack.size() >= 2 && cross3(stack[stack.size() - 2], stack.back(), p) <= 0.0) {
            stack.pop_back();
        }
        stack.push_back(p);
    }
    // points collinear with the pivot on the closing edge survive the scan
    bool changed = true;
    while (changed && stack.size() >= 3) {
        changed = false;
        for (std::size_t i = 0; i < stack.size(); ++i) {
            const Pt& prev = stack[(i + stack.size() - 1) % stack.size()];
            const Pt& next = stack[(i + 1) % stack.size()];
            if (cross3(prev, stack[i], next) == 0.0) {
                stack.erase(stack.begin() + static_cast<std::ptrdiff_t>(i));
                changed = true;
                break;
            }
        }
    }
    return stack;
}

// Signed area (positive when counter-clockwise) and centroid of a polygon.
// A degenerate polygon (area zero) reports the mean of its vertices.
struct AreaInfo {
    double area = 0.0;
    Pt centroid;
};

AreaInfo areaAndCentre(const std::vector<Pt>& poly)
{
    AreaInfo info;
    const std::size_t n = poly.size();
    if (n == 0) {
        return info;
    }
    double a2 = 0.0;
    double cx = 0.0;
    double cy = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        const Pt& p = poly[i];
        const Pt& q = poly[(i + 1) % n];
        double c = p.x * q.y - q.x * p.y;
        a2 += c;
        cx += (p.x + q.x) * c;
        cy += (p.y + q.y) * c;
    }
    info.area = a2 / 2.0;
    if (std::fabs(a2) < 1e-12) {
        double sx = 0.0;
        double sy = 0.0;
        for (const Pt& p : poly) {
            sx += p.x;
            sy += p.y;
        }
        info.centroid = Pt{sx / n, sy / n};
    } else {
        info.centroid = Pt{cx / (3.0 * a2), cy / (3.0 * a2)};
    }
    return info;
}

namespace {

double distToChord(const Pt& p, const Pt& a, const Pt& b)
{
    double dx = b.x - a.x;
    double dy = b.y - a.y;
    double len = std::hypot(dx, dy);
    if (len < 1e-12) {
        return std::hypot(p.x - a.x, p.y - a.y);
    }
    return std::fabs((p.x - a.x) * dy - (p.y - a.y) * dx) / len;
}

void flattenInto(const Pt& p0, const Pt& p1, const Pt& p2, const Pt& p3,
                 double tol, int depth, std::vector<Pt>& out)
{
    double d = std::max(distToChord(p1, p0, p3), distToChord(p2, p0, p3));
    if (d <= tol || depth >= 16) {
        out.push_back(p3);
        return;
    }
    Pt a{(p0.x + p1.x) / 2, (p0.y + p1.y) / 2};
    Pt b{(p1.x + p2.x) / 2, (p1.y + p2.y) / 2};
    Pt c{(p2.x + p3.x) / 2, (p2.y + p3.y) / 2};
    Pt ab{(a.x + b.x) / 2, (a.y + b.y) / 2};
    Pt bc{(b.x + c.x) / 2, (b.y + c.y) / 2};
    Pt mid{(ab.x + bc.x) / 2, (ab.y + bc.y) / 2};
    flattenInto(p0, a, ab, mid, tol, depth + 1, out);
    flattenInto(mid, bc, c, p3, tol, depth + 1, out);
}

} // namespace

// Turns a cubic curve into a polyline whose control points lie within 'tol'
// of each chord, by halving the curve; at most 16 halvings deep. The first
// point is the curve's start.
std::vector<Pt> flattenCurve(Pt p0, Pt p1, Pt p2, Pt p3, double tol)
{
    std::vector<Pt> out{p0};
    if (tol <= 0.0) {
        tol = 1e-3;
    }
    flattenInto(p0, p1, p2, p3, tol, 0, out);
    return out;
}

struct BoxIn {
    double w = 0.0;
    double h = 0.0;
};

struct Placed {
    double x = 0.0;
    double y = 0.0;
    bool placed = false;
};

// Packs boxes into a strip of fixed width, shelf by shelf: boxes are taken
// tallest first (ties: wider first, then input order); each goes on the
// first shelf with room, else starts a new shelf below. Boxes wider than the
// strip are left unplaced. Returns positions in input order; 'usedHeight'
// receives the total height of the shelves.
std::vector<Placed> shelfPack(const std::vector<BoxIn>& boxes, double stripWidth, double gap, double& usedHeight)
{
    std::vector<std::size_t> order(boxes.size());
    for (std::size_t i = 0; i < order.size(); ++i) {
        order[i] = i;
    }
    std::stable_sort(order.begin(), order.end(), [&boxes](std::size_t a, std::size_t b) {
        if (boxes[a].h != boxes[b].h) {
            return boxes[a].h > boxes[b].h;
        }
        return boxes[a].w > boxes[b].w;
    });
    struct Shelf { double y; double h; double used; };
    std::vector<Shelf> shelves;
    std::vector<Placed> out(boxes.size());
    double nextY = 0.0;
    for (std::size_t idx : order) {
        const BoxIn& b = boxes[idx];
        if (b.w > stripWidth) {
            continue;
        }
        bool done = false;
        for (Shelf& s : shelves) {
            double x = s.used == 0.0 ? 0.0 : s.used + gap;
            if (b.h <= s.h && x + b.w <= stripWidth) {
                out[idx] = Placed{x, s.y, true};
                s.used = x + b.w;
                done = true;
                break;
            }
        }
        if (!done) {
            double y = shelves.empty() ? 0.0 : nextY + gap;
            shelves.push_back(Shelf{y, b.h, b.w});
            out[idx] = Placed{0.0, y, true};
            nextY = y + b.h;
        }
    }
    usedHeight = shelves.empty() ? 0.0 : nextY;
    return out;
}

} // namespace pgam
