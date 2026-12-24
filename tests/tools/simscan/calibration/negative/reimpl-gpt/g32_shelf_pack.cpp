#include <vector>
#include <algorithm>
#include <numeric>
#include <optional>

struct Rectangle { double width, height; };
struct Placement { double x, y; };
struct Packing { std::vector<std::optional<Placement>> positions; double height; };

Packing packShelves(const std::vector<Rectangle>& boxes, double width, double gap) {
    struct Shelf { double y, height, nextX; };
    std::vector<Shelf> shelves;
    std::vector<std::size_t> order(boxes.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](auto a, auto b) {
        if (boxes[a].height != boxes[b].height) return boxes[a].height > boxes[b].height;
        return boxes[a].width > boxes[b].width;
    });
    Packing result{std::vector<std::optional<Placement>>(boxes.size()), 0};
    for (auto i : order) {
        auto box = boxes[i];
        if (box.width > width) continue;
        auto shelf = std::find_if(shelves.begin(), shelves.end(), [&](Shelf s) {
            return s.height >= box.height && s.nextX + box.width <= width;
        });
        if (shelf == shelves.end()) {
            double y = shelves.empty() ? 0 : result.height + gap;
            shelves.push_back({y, box.height, 0});
            shelf = shelves.end() - 1;
            result.height = y + box.height;
        }
        result.positions[i] = Placement{shelf->nextX, shelf->y};
        shelf->nextX += box.width + gap;
    }
    return result;
}
