// Description 27: where two line segments meet, with a tolerance.
#include <algorithm>
#include <cmath>

namespace reimpl_s3 {

struct Vec2 {
    double x = 0;
    double y = 0;
};

enum class Contact { None, Point, Overlap };

struct SegmentMeeting {
    Contact kind = Contact::None;
    Vec2 first;   // the point, or one end of the shared piece
    Vec2 second;  // the other end of the shared piece
};

namespace {

Vec2 sub(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
Vec2 add(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
Vec2 scale(Vec2 a, double k) { return {a.x * k, a.y * k}; }
double dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
double cross(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }
double length(Vec2 a) { return std::sqrt(dot(a, a)); }

Vec2 closest_on_segment(Vec2 p, Vec2 a, Vec2 b) {
    const Vec2 d = sub(b, a);
    const double len2 = dot(d, d);
    if (len2 == 0) return a;
    const double t = std::clamp(dot(sub(p, a), d) / len2, 0.0, 1.0);
    return add(a, scale(d, t));
}

double distance_to_segment(Vec2 p, Vec2 a, Vec2 b) {
    return length(sub(p, closest_on_segment(p, a, b)));
}

SegmentMeeting point_result(Vec2 p) {
    SegmentMeeting m;
    m.kind = Contact::Point;
    m.first = p;
    m.second = p;
    return m;
}

}  // namespace

SegmentMeeting segment_meeting(Vec2 a, Vec2 b, Vec2 c, Vec2 d, double tolerance) {
    const double tol = std::max(tolerance, 0.0);
    const Vec2 ab = sub(b, a);
    const Vec2 cd = sub(d, c);
    const double len_ab = length(ab);
    const double len_cd = length(cd);

    if (len_ab <= tol && len_cd <= tol) {
        if (length(sub(a, c)) <= tol) return point_result(a);
        return {};
    }
    if (len_ab <= tol) {
        if (distance_to_segment(a, c, d) <= tol) return point_result(a);
        return {};
    }
    if (len_cd <= tol) {
        if (distance_to_segment(c, a, b) <= tol) return point_result(c);
        return {};
    }

    const Vec2 u = scale(ab, 1.0 / len_ab);
    const double off_c = std::fabs(cross(u, sub(c, a)));
    const double off_d = std::fabs(cross(u, sub(d, a)));
    if (off_c <= tol && off_d <= tol) {
        // Both on one line: intersect the two intervals along it.
        const double tc = dot(sub(c, a), u);
        const double td = dot(sub(d, a), u);
        const double lo = std::max(0.0, std::min(tc, td));
        const double hi = std::min(len_ab, std::max(tc, td));
        if (lo > hi + tol) return {};
        if (hi - lo <= tol) return point_result(add(a, scale(u, (lo + hi) / 2)));
        SegmentMeeting m;
        m.kind = Contact::Overlap;
        m.first = add(a, scale(u, lo));
        m.second = add(a, scale(u, hi));
        return m;
    }

    const double denom = cross(ab, cd);
    if (denom != 0) {
        const Vec2 ac = sub(c, a);
        const double t = cross(ac, cd) / denom;
        const double s = cross(ac, ab) / denom;
        const double slack_t = tol / len_ab;
        const double slack_s = tol / len_cd;
        if (t >= -slack_t && t <= 1 + slack_t && s >= -slack_s && s <= 1 + slack_s) {
            return point_result(add(a, scale(ab, std::clamp(t, 0.0, 1.0))));
        }
    }

    // Not crossing: they may still touch within the tolerance at an end.
    const Vec2 ends[4] = {a, b, c, d};
    double best = tol;
    int best_index = -1;
    for (int k = 0; k < 4; ++k) {
        const double dist = k < 2 ? distance_to_segment(ends[k], c, d)
                                  : distance_to_segment(ends[k], a, b);
        if (dist <= best) {
            best = dist;
            best_index = k;
        }
    }
    if (best_index < 0) return {};
    return point_result(ends[best_index]);
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using namespace reimpl_s3;
    auto near = [](Vec2 p, double x, double y) {
        return std::fabs(p.x - x) < 1e-9 && std::fabs(p.y - y) < 1e-9;
    };
    auto x = segment_meeting({0, 0}, {2, 2}, {0, 2}, {2, 0}, 1e-9);
    CHECK(x.kind == Contact::Point && near(x.first, 1, 1));
    auto none = segment_meeting({0, 0}, {1, 0}, {0, 1}, {1, 1}, 1e-9);
    CHECK(none.kind == Contact::None);
    auto ov = segment_meeting({0, 0}, {4, 0}, {2, 0}, {6, 0}, 1e-9);
    CHECK(ov.kind == Contact::Overlap && near(ov.first, 2, 0) && near(ov.second, 4, 0));
    auto touch = segment_meeting({0, 0}, {2, 0}, {2, 0}, {3, 0}, 1e-9);
    CHECK(touch.kind == Contact::Point && near(touch.first, 2, 0));
    auto gap = segment_meeting({0, 0}, {1, 0}, {1.05, 0}, {2, 0}, 0.1);
    CHECK(gap.kind == Contact::Point);
    auto dot_on = segment_meeting({1, 1}, {1, 1}, {0, 0}, {2, 2}, 1e-9);
    CHECK(dot_on.kind == Contact::Point && near(dot_on.first, 1, 1));
    auto t_shape = segment_meeting({0, 0}, {2, 0}, {1, 0.05}, {1, 3}, 0.1);
    CHECK(t_shape.kind == Contact::Point);
    return CHECK_RESULT();
}
#endif
