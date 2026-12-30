#include "sim/limbs.h"

#include "data/scene_parts.h"
#include "sim/player.h"

namespace fcop {

// Program (UpdateFragmentParts 0x429f40, ClearOutOfRangeFaces 0x42a030).
bool step_limbs(Limbs& torn) {
    for (std::size_t i = 0; i < torn.limbs.size(); ++i) {
        Limb& l = torn.limbs[i];
        if (!l.flies) continue;
        if (l.at[1] < torn.floor) {
            // An oddity of the original: a limb that lands takes the faces of all others away instead of its own. So
            // the first one lies alone, until the second takes it away as well.
            if (torn.landed >= 0) return false;
            torn.landed = static_cast<int>(i);
            l.flies = false;
            continue;
        }
        l.way[1] += (-l.fall * kStepTicks) >> 8;
        for (int axis = 0; axis < 3; ++axis) l.at[axis] += (l.way[axis] * kStepTicks) >> 8;
        l.turned += (l.spin * kStepTicks) >> 6;
    }
    return torn.landed < 0 || torn.limbs.size() > 1;
}

namespace {

void add_limb(SceneMesh& out, const PosedLimb& shape, const Transform& place) {
    Transform turn = place;
    turn.t = {};
    for (const PosedLimb::Face& face : shape.faces) {
        TerrainVertex v[4] = {};
        for (int c = 0; c < face.posed.face.corners; ++c) {
            v[c] = face.posed.v[c];
            const Vec3 at = apply(place, {v[c].x, v[c].y, v[c].z});
            v[c].x = at.x, v[c].y = at.y, v[c].z = at.z;
            v[c].color = scene_parts::corner_color(face.posed.face, apply(turn, face.normal[c]));
        }
        add_face(out, face.posed.face, v);
    }
}

}  // namespace

void add_limbs(SceneMesh& out, const std::vector<Limbs>& all, const Camera& eye) {
    const ListSizes had = list_sizes(out);
    for (const Limbs& torn : all) {
        const Transform stands = stand(torn.body->origin, kLimbHeading);
        for (std::size_t i = 0; i < torn.limbs.size(); ++i) {
            if (torn.landed >= 0 && torn.landed != static_cast<int>(i)) continue;
            const Limb& l = torn.limbs[i];
            const auto turned = static_cast<float>(l.turned);
            Transform place = bone_turn(turned, turned, 0);
            place.t = {l.at[0] * kLimbUnit, l.at[1] * kLimbUnit, l.at[2] * kLimbUnit};
            add_limb(out, torn.body->limbs[i], combine(stands, place));
        }
    }
    sort_nearer(out, had, eye);
}

}  // namespace fcop
