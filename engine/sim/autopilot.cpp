#include "sim/autopilot.h"
#include "core/sim_math.h"

#include <algorithm>
#include <cmath>
#include <queue>
#include <set>
#include <tuple>

namespace fcop {
namespace {

enum Kind { kShortWalk, kWalk, kJumpStanding, kRunAndJump, kKinds };

constexpr float kShort = 0.45f, kLong = 1.8f;  // cells a walk move holds forward
constexpr int kMostSteps = 160;                // a move that has not come to rest by then is no use
constexpr int kRunUp = 12;                     // steps of running before the jump button
constexpr std::size_t kMostTried = 30000;      // places
// Places still tried once a move has ended at the goal and was dropped, see find_way. No search of the tests that got
// there took more than 1600 after that.
constexpr std::size_t kMostAfterDropped = 2000;
// What a place costs: the steps to get there plus this much per cell still to go. More than the walker needs (about
// eight), so it heads for the goal and only looks around when something is in the way.
constexpr float kPerCellLeft = 30;
constexpr int kJumpCost = 40;  // walking is preferred

}  // namespace

int turn_to(int heading, int wanted) {
    const int off = ((wanted - heading) % kTurn + kTurn * 3 / 2) % kTurn - kTurn / 2;
    return std::clamp(off, -32, 32);
}

int heading_to(const Player& player, float x, float z) {
    const float angle = sim_math::atan2(player.z - z, x - player.x);
    return static_cast<int>(std::lround(angle * kTurn / (2 * 3.14159265f))) & (kTurn - 1);
}

void perform(const Move& move, const Player& player, const Stepper& step) {
    for (int i = 0; i < kTurn / 32 && turn_to(player.heading, move.heading); ++i)
        step(0, turn_to(player.heading, move.heading));
    const float x = player.x, z = player.z;
    bool released = false;
    for (int i = 0; i < kMostSteps; ++i) {
        const bool airborne = player.state == State::Air || player.state == State::Windup;
        unsigned buttons = 0;
        if (move.kind == kShortWalk || move.kind == kWalk) {
            released = released || sim_math::hypot(player.x - x, player.z - z) >= (move.kind == kWalk ? kLong : kShort);
            if (!released) buttons = kForward;
        } else if (move.kind == kJumpStanding) {
            if (i == 0)
                buttons = kJump;
            else if (player.state != State::Ground)
                buttons = kForward;
        } else {
            if (i < kRunUp)
                buttons = kForward;
            else if (i < kRunUp + 2)
                buttons = kForward | kJump;
            else if (airborne)
                buttons = kForward;
        }
        step(buttons, 0);
        if (player.state == State::Dead || player.form != Form::Walker || player.transforming) return;
        if (i > kRunUp + 2 && !buttons && player.state == State::Ground && player.vx == 0 && player.vz == 0) return;
    }
}

std::vector<Move> find_way(const World& world, const Player& from, float x, float z, float reach, std::size_t* tried) {
    struct Place {
        Player player;
        Move move;  // that led here
        int before, cost;
    };
    const auto key = [](const Player& p) {
        return std::make_tuple(static_cast<int>(p.x * 2), static_cast<int>(-p.z * 2),
                               static_cast<int>(std::lround(p.y * 2)));
    };
    std::vector<Place> places{{from, {}, -1, 0}};
    std::set<std::tuple<int, int, int>> seen{key(from)};
    std::priority_queue<std::pair<float, int>> open;  // cheapest first: the cost is negative
    open.push({0.f, 0});
    std::vector<Move> way;
    // A half cell is taken by the first place in it. A later move there that ends at the goal is dropped: the spot is
    // beside an actor, and the first one is just short of it. The search then rarely gets there at all and would run
    // over the whole map, so from here on it gives up soon.
    std::size_t dropped_at_goal = 0;
    while (!open.empty() && places.size() < kMostTried &&
           (!dropped_at_goal || places.size() - dropped_at_goal < kMostAfterDropped)) {
        const int at = -open.top().second;
        open.pop();
        if (sim_math::hypot(places[at].player.x - x, places[at].player.z - z) < reach) {
            for (int i = at; places[i].before >= 0; i = places[i].before) way.push_back(places[i].move);
            std::reverse(way.begin(), way.end());
            break;
        }
        // The eight ways of the compass and the one straight to the goal.
        const int straight = heading_to(places[at].player, x, z);
        bool clear[9] = {};  // the walk that way got through
        for (int kind = 0; kind < kKinds; ++kind)
            for (int direction = 0; direction <= 8; ++direction) {
                // Jumping is for where walking does not get through.
                if (kind >= kJumpStanding && clear[direction]) continue;
                Player p = places[at].player;
                Move move{kind, direction < 8 ? direction * (kTurn / 8) : straight, {}};
                int steps = 0;
                bool burnt = false;
                perform(move, p, [&](unsigned buttons, int turn) {
                    p.step(buttons, world, turn);
                    ++steps;
                    burnt = burnt || p.scorched > 0;
                });
                // Falls that hurt, water, deadly ground and ground that burns are no way, except out of the fire.
                if (p.state != State::Ground || p.form != Form::Walker || p.transforming || p.health < from.health ||
                    (burnt && !from.scorched))
                    continue;
                if (kind == kWalk &&
                    sim_math::hypot(p.x - places[at].player.x, p.z - places[at].player.z) > kLong - 0.1f)
                    clear[direction] = true;
                if (!seen.insert(key(p)).second) {
                    if (!dropped_at_goal && sim_math::hypot(p.x - x, p.z - z) < reach) dropped_at_goal = places.size();
                    continue;
                }
                move.end = {p.x, p.y, p.z};
                const int cost = places[at].cost + steps + (kind >= kJumpStanding ? kJumpCost : 0);
                const float total = cost + kPerCellLeft * sim_math::hypot(p.x - x, p.z - z);
                open.push({-total, -static_cast<int>(places.size())});
                places.push_back({p, move, at, cost});
            }
    }
    if (tried) *tried = places.size();
    return way;
}

}  // namespace fcop
