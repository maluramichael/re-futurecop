// The special weapons besides the plain shell: what splits up, bounces, waits for somebody or is set off by the button,
// and the shockwave. The rules are read from the original program, docs/kampf.md says which parts are the engine's own.
#include <algorithm>
#include <cmath>

#include "sim/combat.h"
#include "sim/combat_math.h"

namespace fcop {

using namespace combat_math;

namespace {

constexpr std::uint32_t kNoSplashDamage = 0x200080, kHidden = 1;  // flags of an actor
constexpr int kPropClass = 11;                                    // no mine minds these

constexpr int kPieces = 4;           // besides the shell that splits
constexpr float kScatter = 2;        // cells per second they fly apart at most, along either axis
constexpr float kChance = 32768.0f;  // what random() stays below

// A mine or grenade on the ground: slower than this along every axis it lies still, else it bounces.
constexpr float kStill = 0x1800 / 8192.0f, kBounce = 5 / 8.0f, kSlide = 7 / 8.0f;
constexpr float kStepUp = 0.5f;  // vermutet: a floor this far above it is still the one it rolls on
// A mine that somebody came near to jumps up and goes off a second later.
constexpr float kLeap = 4, kLeapGravity = 4, kFarthest = 8;
constexpr int kLeapTicks = 300;

constexpr float kBelow = 0.5f;  // cells: whoever ends this far below the middle of the shockwave is spared

// vermutet: the radius of an actor is that of the box around its model.
float radius_of(const Body& b) {
    return length(b.box.high - b.box.low) / 2;
}

}  // namespace

// The button while the last shot is still on its way: all of its kind go off. false when there is none.
bool Combat::set_off() {
    const auto last =
        std::find_if(shots_.begin(), shots_.end(), [this](const Shot& s) { return remote_ && s.id == remote_; });
    remote_ = 0;
    if (last == shots_.end()) return false;
    const bool shell = lobbed(last->stats.type);
    for (Shot& s : shots_)
        if (!s.owner && s.gravity > 0 && lobbed(s.stats.type) == shell) s.over = true;
    return true;
}

// Four more fly apart from where the shell is highest, each a little higher than the one before.
void Combat::split(const Shot& shot) {
    const auto chance = [this] { return random() / kChance; };
    for (int n = 0; n < kPieces; ++n) {
        Shot piece = shot;
        piece.stats.type = kShellType;
        piece.id = ++shots_fired_;
        piece.way = piece.way + Vec3{(chance() - (n & 1 ? 0 : 1)) * kScatter, chance() + n,
                                     (chance() - (n & 2 ? 0 : 1)) * kScatter};
        events_.push_back({shot.at, shot.stats.muzzle, shot.owner ? 0 : 1});
        events_.back().shot = piece.id;
        events_.back().points = points_of(piece);
        pieces_.push_back(piece);
    }
}

// Program: a shot dies where it strikes and its hit effect is made at that dying actor, so a size of 0 there is the
// radius of the shot's model (CreateEffectSource 0x42c620), not the half cell of what has no model.
void Combat::show_hit(const Shot& shot) {
    events_.push_back({shot.at, shot.stats.hit, shot.owner ? 0 : 1});  // program: bank 1 is the walker's
    events_.back().points = points_of(shot);
    const auto model = scene_->models.find(static_cast<std::uint32_t>(shot.stats.model));
    if (model != scene_->models.end() && !model->second.bounds.empty())
        events_.back().radius = model->second.bounds[0].radius;
}

// ponytail: of the first frame, the shot models of the CD hardly move.
ModelPoints Combat::points_of(const Shot& shot) const {
    ModelPoints out;
    const auto model = scene_->models.find(static_cast<std::uint32_t>(shot.stats.model));
    if (model == scene_->models.end()) return out;
    for (int slot = 0; slot < 4; ++slot) out.mounts[slot] = mount(model->second, slot, 0);
    if (!model->second.bounds.empty()) out.middle = model->second.bounds[0].centre;
    out.turn = shot_place(shot);
    out.turn.t = {};
    return out;
}

void Combat::explode(const Shot& shot, Player& player, World& world) {
    show_hit(shot);
    burst(shot.at, shot.stats, shot.owner, player, world);
}

// One step of a mine or a grenade. false when it has gone off.
bool Combat::roll(Shot& shot, Player& player, World& world) {
    shot.fuse -= kStepTicks;
    bool over = shot.over || shot.fuse <= 0;
    if (!over && shot.stats.type == kMineType && !shot.armed)
        for (const Body& b : bodies_) {
            if (!foe(b) || b.kind == kPropClass || (b.vitals.flags & kHidden)) continue;
            const Vec3 to = b.centre() - shot.at;
            if (!within(to, kFarthest) || length(to) >= shot.stats.reach + radius_of(b)) continue;
            shot.armed = true;
            shot.fuse = kLeapTicks;
            shot.gravity = kLeapGravity;
            shot.way = {0, kLeap, 0};
            break;
        }
    World::Floor ground;
    const auto lies_at = [&](const Vec3& at) {
        return world.floor(at.x, at.z, shot.at.y + kStepUp, ground) ? ground.height + shot.half : -1e9f;
    };
    const float rest = lies_at(shot.at);
    if (!over && shot.at.y > rest) {
        const float pull = shot.gravity * kSeconds;
        shot.way.y = shot.way.y > 0 && shot.way.y < pull ? 0 : shot.way.y - pull;
    } else if (!over) {
        shot.at.y = rest;
        over = within(shot.way, kStill);
        shot.way = {shot.way.x * kSlide, -shot.way.y * kBounce, shot.way.z * kSlide};
    }
    if (!over) {
        // Only walls and actors stop it, the ground makes it bounce.
        Vec3 next = shot.at + shot.way * kSeconds, wall;
        next.y = std::max(next.y, lies_at(next));
        over = world.blocked(shot.at, next, wall);
        if (over) next = wall;
        float first = 2;
        in_the_way(shot, next, first);
        if (shot.owner && player.state != State::Dead)
            first = std::min(first, enters(shot.at, next, player_box(player)));
        if (first <= 1) {
            over = true;
            next = shot.at + (next - shot.at) * first;
        }
        shot.at = next;
    }
    if (over) explode(shot, player, world);
    return !over;
}

void Combat::spread(const WeaponStats& stats, const EffectDef& look, const Vec3& from) {
    if (look.end <= 0 || look.fade <= 0) return;
    events_.push_back({from, 0, 1, look.sound, true});
    for (int n = 0; n < std::clamp(look.again, 1, 16); ++n) {
        Ring ring;
        ring.stats = stats;
        ring.look = look;
        ring.radius = ring.last = look.start < 0 ? -look.start * walker_half_ : look.start;
        ring.age = -n * look.pause;
        rings_.push_back(ring);
    }
}

// One step of a ring. false when it has ended.
bool Combat::spread(Ring& ring, const Player& player, World& world) {
    ring.at = {player.x, player.y + walker_half_, player.z};
    ring.age += kSeconds;
    if (ring.age <= 0) return true;
    ring.radius += ring.look.swell * kSeconds;
    const bool over = ring.radius >= ring.look.end || ring.age >= ring.look.fade;
    // It hurts every fourth step, from where it was then to its outer edge, so whoever is wide of it several times.
    if (!over && (steps_ & 3) != 3) return true;
    const float reach = ring.radius + ring.look.width;
    for (Body& b : bodies_) {
        if (!b.alive || (b.vitals.flags & kNoSplashDamage) || b.box.high.y + kBelow < ring.at.y) continue;
        const float far = around(b.centre(), ring.at);
        if (far < ring.last || far >= reach) continue;
        if (const int damage = static_cast<int>(ring.stats.damage * (reach - far) / reach))
            hurt(b, damage, world, kBlast);
    }
    ring.last = ring.radius;
    return !over;
}

void Combat::spread(const Player& player, World& world) {
    for (std::size_t i = 0; i < rings_.size();) {
        if (spread(rings_[i], player, world))
            ++i;
        else
            rings_.erase(rings_.begin() + i);
    }
}

}  // namespace fcop
