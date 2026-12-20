#include "sim/autopilot.h"

#include <algorithm>
#include <cmath>
#include <deque>

namespace fcop {
namespace {

constexpr int kPerCell = 2;        // grid points per cell and direction
constexpr float kBody = 0.45f;     // a little more than the walker, to keep off the walls
constexpr float kUp = 0.4f;        // the step the walker takes without a jump
constexpr float kDrop = 2.0f;      // falls that far without harm
constexpr float kReached = 0.25f;  // cells

}  // namespace

// Breadth first over a grid of half cells.
Autopilot::Autopilot(const World& world, float from_x, float from_z, float to_x, float to_z) {
    const int w = static_cast<int>(world.width()) * kPerCell, d = static_cast<int>(world.depth()) * kPerCell;
    const auto point = [](int col, int row) { return Vec3{(col + 0.5f) / kPerCell, 0, -(row + 0.5f) / kPerCell}; };
    const auto index = [w, d](float x, float z) {
        const int col = std::clamp(static_cast<int>(x * kPerCell), 0, w - 1);
        const int row = std::clamp(static_cast<int>(-z * kPerCell), 0, d - 1);
        return row * w + col;
    };
    const int start = index(from_x, from_z), goal = index(to_x, to_z);
    std::vector<int> before(static_cast<std::size_t>(w) * d, -1);
    std::vector<float> height(before.size(), 0);
    World::Floor f;
    if (!world.floor(from_x, from_z, 1e9f, f)) return;
    before[start] = start;
    height[start] = f.height;
    std::deque<int> open{start};
    while (!open.empty() && before[goal] < 0) {
        const int at = open.front();
        open.pop_front();
        const int col = at % w, row = at / w;
        for (const auto [dc, dr] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}}) {
            const int c = col + dc, r = row + dr, to = r * w + c;
            if (c < 0 || c >= w || r < 0 || r >= d || before[to] >= 0) continue;
            const Vec3 p = point(c, r);
            if (!world.floor(p.x, p.z, height[at] + kUp, f) || f.height < height[at] - kDrop || f.surface == 1 ||
                f.surface == 2)
                continue;
            if (world.touches(p.x, p.z, std::max(f.height, height[at]), kBody, kUp, 1.1f)) continue;
            before[to] = at;
            height[to] = f.height;
            open.push_back(to);
        }
    }
    if (before[goal] < 0) return;
    for (int at = goal; at != start; at = before[at]) way_.push_back(point(at % w, at / w));
    std::reverse(way_.begin(), way_.end());
}

unsigned Autopilot::buttons(const Player& player) {
    // Past every point already close enough.
    while (next_ < way_.size() && std::hypot(way_[next_].x - player.x, way_[next_].z - player.z) < kReached) ++next_;
    if (arrived()) return 0;
    const float dx = way_[next_].x - player.x, dz = way_[next_].z - player.z;
    const int wanted = static_cast<int>(std::lround(std::atan2(-dz, dx) * kTurn / (2 * 3.14159265f)));
    const int off = ((wanted - player.heading) % kTurn + kTurn * 3 / 2) % kTurn - kTurn / 2;
    unsigned out = 0;
    if (off > 20) out |= kRight;
    if (off < -20) out |= kLeft;
    // Run when roughly on course. For a sharp turn let go of everything: the walker stops at once only then,
    // turning with forward released it finishes its step first.
    if (std::abs(off) < 160) return out | kForward;
    if (player.vx != 0 || player.vz != 0) return 0;
    return out;
}

}  // namespace fcop
