// Description 32: pack rectangles into shelves of a fixed-width strip.
#include <algorithm>
#include <cstddef>
#include <numeric>
#include <vector>

namespace reimpl_s3 {

struct BoxSize {
    double w = 0;
    double h = 0;
};

struct Placement {
    bool placed = false;
    double x = 0;
    double y = 0;
};

struct PackResult {
    std::vector<Placement> boxes;  // original order
    double height = 0;
};

PackResult shelf_pack(const std::vector<BoxSize>& boxes, double strip_width, double gap) {
    struct Shelf {
        double y;
        double height;
        double next_x;  // where the next box would start (gap already added)
    };

    std::vector<std::size_t> order(boxes.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        if (boxes[a].h != boxes[b].h) return boxes[a].h > boxes[b].h;
        return boxes[a].w > boxes[b].w;
    });

    PackResult result;
    result.boxes.resize(boxes.size());
    std::vector<Shelf> shelves;

    for (std::size_t idx : order) {
        const BoxSize& box = boxes[idx];
        if (box.w > strip_width) continue;

        Shelf* target = nullptr;
        for (Shelf& s : shelves) {
            if (s.height >= box.h && s.next_x + box.w <= strip_width) {
                target = &s;
                break;
            }
        }
        if (target == nullptr) {
            const double y = shelves.empty() ? 0 : shelves.back().y + shelves.back().height + gap;
            shelves.push_back({y, box.h, 0});
            target = &shelves.back();
        }
        Placement& pl = result.boxes[idx];
        pl.placed = true;
        pl.x = target->next_x;
        pl.y = target->y;
        target->next_x += box.w + gap;
    }

    if (!shelves.empty()) result.height = shelves.back().y + shelves.back().height;
    return result;
}

}  // namespace reimpl_s3

#ifdef REIMPL_S3_CHECK
#include "check.h"
int main() {
    using namespace reimpl_s3;
    auto r = shelf_pack({{4, 2}, {3, 5}, {12, 1}, {5, 5}, {2, 2}}, 10, 1);
    CHECK(!r.boxes[2].placed);
    CHECK(r.boxes[3].placed && r.boxes[3].x == 0 && r.boxes[3].y == 0);
    CHECK(r.boxes[1].x == 6 && r.boxes[1].y == 0);
    CHECK(r.boxes[0].y == 6 && r.boxes[0].x == 0);
    CHECK(r.boxes[4].y == 6 && r.boxes[4].x == 5);
    CHECK(r.height == 8);
    CHECK(shelf_pack({}, 10, 1).height == 0);
    return CHECK_RESULT();
}
#endif
