#include "sim/effects.h"

#include <algorithm>
#include <cmath>

#include "sim/player.h"

namespace fcop {
namespace {

constexpr float kSeconds = kStepTicks / 300.0f;
constexpr std::size_t kMostParticles = 600, kMostLater = 100;
constexpr int kDeepest = 12;  // chains of the CD go nine deep
// What the program shows for an actor whose table names no explosion.
constexpr int kPlainBlast = 0x5b, kElectricDeath = 0xd2;
constexpr float kShortest = 0.1f, kFall = 4, kTurnAround = 2 * 3.14159265f;

}  // namespace

std::uint32_t mix(std::uint32_t from, std::uint32_t to, float t) {
    std::uint32_t out = 0xFF000000u;
    for (int shift = 0; shift < 24; shift += 8) {
        const float a = static_cast<float>((from >> shift) & 255), b = static_cast<float>((to >> shift) & 255);
        out |= static_cast<std::uint32_t>(a + (b - a) * t) << shift;
    }
    return out;
}

float Effects::random() {
    seed_ = seed_ * 1103515245u + 12345u;
    return static_cast<float>((seed_ >> 16) & 0x7FFF) / 32767.0f;
}

void Effects::sound(int code, const Vec3& at, bool player) {
    if (!code) return;
    if (const SoundEntry* s = data_.sound(code, player)) sounds_.push_back({code, s->wave, s->most, at});
}

void Effects::play(const EffectEvent& e) {
    sound(e.sound, e.at, e.player);
    int effect = e.effect;
    if (e.column >= 0) {
        const auto table = data_.damage.find(e.table);
        const DamageTable t = table == data_.damage.end() ? DamageTable{} : table->second;
        if (e.column == kTorn)
            effect = t.torn;
        else if (e.column == kFalls)
            effect = t.falls;
        else if (e.column == kShocked)
            effect = kElectricDeath;
        else if (e.column == kLies)
            effect = t.either && random() < 0.5f ? t.falls : t.lies;
        else
            effect = t.effect[e.column & 3];
        if (!effect && (e.column == 0 || e.column == kTorn)) effect = kPlainBlast;
    }
    spawn(e.bank, effect, e.at, e.player, 0);
}

void Effects::spawn(int bank, int effect, const Vec3& at, bool player, int depth) {
    if (!effect || depth > kDeepest || bank < 0 || bank >= kEffectBanks) return;
    // A number the bank does not have may be in the other one.
    auto found = data_.defs[bank].find(effect);
    if (found == data_.defs[bank].end()) {
        found = data_.defs[1 - bank].find(effect);
        if (found == data_.defs[1 - bank].end()) return;
    }
    const EffectDef& d = found->second;
    sound(d.sound, at, player);
    if (d.kind == 88) {
        if (d.child && d.child != effect && later_.size() < kMostLater)
            later_.push_back({at, d.child, bank, d.count, 0, d.every, d.spread});
    } else {
        for (int n = 0; n < d.count && particles_.size() < kMostParticles; ++n) {
            Particle p;
            p.at = at;
            p.life = std::max(d.life, kShortest);
            p.size = d.size;
            p.from = d.from;
            p.to = d.to;
            p.sprite = d.sprite;
            const float around = d.kind == 92 ? static_cast<float>(n) / d.count * kTurnAround : random() * kTurnAround;
            const float up = d.kind == 92 || d.kind == 93 ? 0 : random();
            const float speed = d.speed * (d.kind == 92 || d.kind == 93 ? 1 : 0.3f + random());
            p.way = {std::cos(around) * speed * (1 - up), up * speed + d.rise, std::sin(around) * speed * (1 - up)};
            p.fall = d.kind == 90 || d.kind == 94 || d.kind == 89 ? kFall : 0;
            particles_.push_back(p);
        }
    }
    if (d.chain && d.chain != effect) {
        if (d.delay > 0 && later_.size() < kMostLater)
            later_.push_back({at, d.chain, bank, 1, d.delay, 0, 0});
        else
            spawn(bank, d.chain, at, player, depth + 1);
    }
}

void Effects::step() {
    for (Particle& p : particles_) {
        p.age += kSeconds;
        p.way.y -= p.fall * kSeconds;
        p.at = {p.at.x + p.way.x * kSeconds, p.at.y + p.way.y * kSeconds, p.at.z + p.way.z * kSeconds};
    }
    particles_.erase(
        std::remove_if(particles_.begin(), particles_.end(), [](const Particle& p) { return p.age >= p.life; }),
        particles_.end());
    // spawn() may add to the list while it is walked.
    std::vector<Later> waiting;
    waiting.swap(later_);
    for (Later& l : waiting) {
        l.wait -= kSeconds;
        if (l.wait > 0) {
            later_.push_back(l);
            continue;
        }
        Vec3 at = l.at;
        at.x += (random() * 2 - 1) * l.spread;
        at.z += (random() * 2 - 1) * l.spread;
        spawn(l.bank, l.effect, at, false, 1);
        if (--l.left > 0) {
            l.wait = l.every;
            later_.push_back(l);
        }
    }
}

std::vector<SoundStart> Effects::take_sounds() {
    std::vector<SoundStart> out;
    out.swap(sounds_);
    return out;
}

void add_glow(std::vector<TerrainVertex>& list, const Vec3& at, float radius, float core, std::uint32_t color,
              const Vec3& right, const Vec3& up) {
    constexpr int kSides = 10;
    const auto rim = [&](int n, float r, std::uint32_t c) {
        const float a = -kTurnAround * n / kSides;  // clockwise
        const float x = std::cos(a) * r, y = std::sin(a) * r;
        return TerrainVertex{
            at.x + right.x * x + up.x * y, at.y + right.y * x + up.y * y, at.z + right.z * x + up.z * y, c, 0, 0};
    };
    const TerrainVertex middle{at.x, at.y, at.z, color, 0, 0};
    for (int n = 0; n < kSides; ++n) {
        const TerrainVertex a = rim(n, radius * core, color), b = rim(n + 1, radius * core, color);
        const TerrainVertex c = rim(n, radius, 0xFF000000u), d = rim(n + 1, radius, 0xFF000000u);
        for (const TerrainVertex& v : {middle, a, b, a, c, d, a, d, b}) list.push_back(v);
    }
}

void add_particles(SceneMesh& out, const Effects& effects, const Camera& eye) {
    const float sy = std::sin(eye.yaw * kDegrees), cy = std::cos(eye.yaw * kDegrees);
    const float sp = std::sin(eye.pitch * kDegrees), cp = std::cos(eye.pitch * kDegrees);
    const Vec3 right{cy, 0, -sy}, up{-sy * sp, cp, -cy * sp};
    for (const Particle& p : effects.particles()) {
        const auto sprite = effects.data().sprites.find(p.sprite);
        const bool textured = sprite != effects.data().sprites.end();
        float u = 0, v = 0;
        if (textured) {
            u = static_cast<float>(sprite->second.width) / sprite->second.side;
            v = static_cast<float>(sprite->second.height) / sprite->second.side;
        }
        const std::uint32_t color = mix(p.from, p.to, std::min(p.age / p.life, 1.0f));
        const float half = p.size / 2;
        if (p.sprite >= 0 && !textured) {
            // vermutet: a picture the data do not have (number 2 of the hits) is a plain glow.
            add_glow(out.add[kModelPages - 1], p.at, half, 0.3f, color, right, up);
            continue;
        }
        const auto corner = [&](float x, float y) {
            return TerrainVertex{p.at.x + (right.x * x + up.x * y) * half,
                                 p.at.y + (right.y * x + up.y * y) * half,
                                 p.at.z + (right.z * x + up.z * y) * half,
                                 color,
                                 x < 0 ? 0 : u,
                                 y > 0 ? 0 : v};
        };
        std::vector<TerrainVertex>& list = textured ? out.sprites[p.sprite] : out.add[kModelPages - 1];
        for (const TerrainVertex& corner_of :
             {corner(-1, 1), corner(1, 1), corner(1, -1), corner(-1, 1), corner(1, -1), corner(-1, -1)})
            list.push_back(corner_of);
    }
}

}  // namespace fcop
