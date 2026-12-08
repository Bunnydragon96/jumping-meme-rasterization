#include "scene/character.hpp"

#include "render/primitives.hpp"

namespace tr {

namespace {

// Palette of the character (an original design).
const Vec3 kSkin{0.45f, 0.70f, 0.26f};
const Vec3 kSkinDark{0.29f, 0.52f, 0.20f};
const Vec3 kBelly{0.95f, 0.90f, 0.66f};
const Vec3 kPads{1.00f, 0.62f, 0.22f};
const Vec3 kScarf{0.93f, 0.30f, 0.24f};
const Vec3 kBoard{0.42f, 0.30f, 0.78f};
const Vec3 kBoardTrim{1.00f, 0.83f, 0.25f};
const Vec3 kMetal{0.25f, 0.27f, 0.32f};

// Body proportions (meters).
constexpr float kUpperArm = 0.26f, kForearm = 0.25f, kArmRadius = 0.058f;
constexpr float kThigh = 0.38f, kShin = 0.36f, kLegRadius = 0.072f;
const Vec3 kThruster{0.27f, -0.07f, 0.55f};

// Matrix that maps the unit segment mesh (radius 1, from y = 0 to y = 1)
// onto the bone that goes from p0 to p1.
Mat4 segmentMatrix(const Vec3& p0, const Vec3& p1, float radius) {
    Vec3 y = p1 - p0;
    Vec3 yn = normalize(y);
    Vec3 ref = std::fabs(yn.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
    Vec3 x = normalize(cross(y, ref));
    Vec3 z = normalize(cross(x, y));
    return fromBasis(x * radius, y, z * radius, p0);
}

}  // namespace

Character::Character() {
    using namespace prim;

    // ---- Hover board (origin: center of the deck, forward is -Z) ----
    board_.append(ellipsoid({0.36f, 0.06f, 0.95f}, 18, 8, kBoard), translate({0, -0.06f, 0}));
    board_.append(box({0.05f, 0.008f, 0.45f}, kBoardTrim), translate({0, 0.0f, -0.05f}));
    board_.append(box({0.012f, 0.10f, 0.16f}, kBoardTrim), translate({0, -0.18f, 0.55f}));
    for (float side : {-1.0f, 1.0f}) {
        Mat4 pod = translate({side * kThruster.x, kThruster.y, kThruster.z}) * rotateX(radians(90.0f));
        board_.append(cylinder(0.085f, 0.07f, 0.42f, 10, kMetal), pod);
        boardGlow_.append(cylinder(0.058f, 0.058f, 0.02f, 10, {0.45f, 1.0f, 1.0f}),
                          translate({0, 0, 0.415f}) * pod);
    }
    board_.computeBounds();
    boardGlow_.computeBounds();

    // ---- Torso (origin: center of the torso) ----
    torso_.append(ellipsoid({0.29f, 0.33f, 0.25f}, 16, 12, kSkin), Mat4::identity());
    torso_.append(ellipsoid({0.22f, 0.26f, 0.12f}, 12, 10, kBelly), translate({0, -0.04f, -0.17f}));
    torso_.append(ellipsoid({0.07f, 0.07f, 0.03f}, 8, 6, kSkinDark), translate({-0.12f, 0.06f, 0.215f}));
    torso_.append(ellipsoid({0.07f, 0.07f, 0.03f}, 8, 6, kSkinDark), translate({0.12f, 0.06f, 0.215f}));
    torso_.append(ellipsoid({0.06f, 0.06f, 0.03f}, 8, 6, kSkinDark), translate({0.0f, -0.12f, 0.235f}));
    torso_.append(torus(0.21f, 0.055f, 16, 8, kScarf), translate({0, 0.27f, 0}) * scale({1.2f, 1.0f, 1.05f}));
    torso_.append(sphere(0.07f, 8, 6, kScarf), translate({0, 0.27f, 0.25f}));
    torso_.computeBounds();

    // ---- Head (origin: neck) ----
    head_.append(ellipsoid({0.34f, 0.22f, 0.29f}, 18, 12, kSkin), translate({0, 0.16f, -0.03f}));
    head_.append(ellipsoid({0.30f, 0.12f, 0.25f}, 14, 8, kBelly), translate({0, 0.07f, -0.05f}));
    head_.append(ellipsoid({0.24f, 0.014f, 0.06f}, 12, 6, {0.25f, 0.12f, 0.10f}), translate({0, 0.105f, -0.27f}));
    for (float side : {-1.0f, 1.0f}) {
        head_.append(sphere(0.13f, 12, 10, kSkin), translate({side * 0.18f, 0.34f, -0.08f}));
        head_.append(ellipsoid({0.06f, 0.04f, 0.03f}, 8, 6, {0.98f, 0.60f, 0.55f}),
                     translate({side * 0.22f, 0.11f, -0.23f}));
        eyes_.append(sphere(0.10f, 12, 10, {0.98f, 0.98f, 0.95f}), translate({side * 0.18f, 0.345f, -0.125f}));
        eyes_.append(ellipsoid({0.055f, 0.065f, 0.03f}, 10, 8, {0.06f, 0.05f, 0.08f}),
                     translate({side * 0.18f, 0.35f, -0.212f}));
        eyes_.append(sphere(0.018f, 6, 5, {1, 1, 1}), translate({side * 0.18f + 0.022f, 0.378f, -0.236f}));
    }
    head_.computeBounds();
    eyes_.computeBounds();

    // ---- Limb pieces ----
    segment_ = cylinder(1.0f, 0.82f, 1.0f, 10, kSkin, false);
    joint_ = sphere(1.0f, 10, 8, kSkin);

    hand_.append(ellipsoid({0.07f, 0.08f, 0.045f}, 10, 8, kSkin), translate({0, 0.05f, 0}));
    for (Vec3 f : {Vec3{-0.06f, 0.14f, 0}, Vec3{0, 0.165f, 0}, Vec3{0.06f, 0.14f, 0}})
        hand_.append(sphere(0.036f, 8, 6, kPads), translate(f));
    hand_.computeBounds();

    foot_.append(ellipsoid({0.085f, 0.045f, 0.17f}, 10, 8, kSkin), translate({0, -0.03f, -0.09f}));
    for (Vec3 f : {Vec3{-0.07f, -0.04f, -0.26f}, Vec3{0, -0.04f, -0.285f}, Vec3{0.07f, -0.04f, -0.26f}})
        foot_.append(sphere(0.042f, 8, 6, kPads), translate(f));
    foot_.computeBounds();

    scarfTail_.append(cylinder(0.05f, 0.02f, 0.38f, 6, kScarf), scale({1.0f, 0.35f, 1.0f}) * rotateX(radians(90.0f)));
    scarfTail_.computeBounds();

    shadow_ = disc(1.0f, 20, Vec3(1.0f), Vec3(0.0f));

    glossy_.specular = 0.9f;
    glossy_.shininess = 70.0f;
    boardMat_.specular = 0.35f;
    boardMat_.shininess = 40.0f;
    glow_.emissive = 1.0f;
    shadowMat_.kind = ShadeKind::Shadow;
    shadowMat_.doubleSided = true;
}

Vec3 Character::thrusterPosition(const RiderState& rider, int side) {
    return rider.board.point({float(side) * kThruster.x, kThruster.y, kThruster.z + 0.46f});
}

void Character::emitLimb(std::vector<DrawCmd>& out, const Vec3& root, const Vec3& target, const Vec3& pole,
                         float len1, float len2, float radius, Vec3* jointOut, Vec3* endOut) const {
    // Two-bone IK: the three joints form a triangle with known side lengths,
    // so the middle joint follows from the law of cosines. `pole` chooses on
    // which side the elbow or knee bends.
    Vec3 d = target - root;
    float dist = length(d);
    Vec3 dir = dist > 1e-5f ? d / dist : Vec3{0, -1, 0};
    dist = std::max(std::fabs(len1 - len2) + 0.01f, std::min(dist, (len1 + len2) * 0.999f));
    float a = (len1 * len1 - len2 * len2 + dist * dist) / (2.0f * dist);
    float h = std::sqrt(std::max(len1 * len1 - a * a, 0.0f));
    Vec3 perp = pole - dir * dot(pole, dir);
    perp = dot(perp, perp) > 1e-8f ? normalize(perp) : Vec3{1, 0, 0};
    Vec3 joint = root + dir * a + perp * h;
    Vec3 end = root + dir * dist;

    float r2 = radius * 0.82f;
    out.push_back({&joint_, translate(root) * scale(radius * 1.08f), skin_});
    out.push_back({&segment_, segmentMatrix(root, joint, radius), skin_});
    out.push_back({&joint_, translate(joint) * scale(r2 * 1.06f), skin_});
    out.push_back({&segment_, segmentMatrix(joint, end, r2), skin_});
    *jointOut = joint;
    *endOut = end;
}

void Character::emit(std::vector<DrawCmd>& out, const RiderState& rider, float time) const {
    const Mat4& B = rider.board;
    const Pose& p = rider.pose;

    out.push_back({&board_, B, boardMat_});
    out.push_back({&boardGlow_, B, glow_});

    Vec3 breathing{0.0f, 0.012f * std::sin(time * 3.0f), 0.0f};
    Mat4 body = B * translate(p.bodyOffset + breathing) * rotateY(radians(p.bodyRot.y)) *
                rotateX(radians(p.bodyRot.x)) * rotateZ(radians(p.bodyRot.z));
    out.push_back({&torso_, body, skin_});

    Mat4 head = body * translate({0, 0.30f, -0.02f}) * rotateY(radians(p.headRot.y)) *
                rotateX(radians(p.headRot.x)) * rotateZ(radians(p.headRot.z));
    out.push_back({&head_, head, skin_});
    out.push_back({&eyes_, head, glossy_});

    // The scarf tails flap in the wind (simple secondary motion).
    for (int i = 0; i < 2; ++i) {
        float sway = radians((i == 0 ? -18.0f : 18.0f) + 14.0f * std::sin(time * 13.0f + float(i) * 1.7f));
        float lift = radians(-8.0f + 12.0f * std::sin(time * 17.0f + float(i) * 2.3f));
        out.push_back({&scarfTail_, body * translate({0, 0.27f, 0.27f}) * rotateY(sway) * rotateX(lift), skin_});
    }

    for (int i = 0; i < 2; ++i) {
        const float side = i == 0 ? -1.0f : 1.0f;

        // Arm.
        Vec3 shoulder = body.point({side * 0.27f, 0.15f, 0.0f});
        Vec3 handTarget = lerp(body.point(i == 0 ? p.handL : p.handR), B.point(i == 0 ? p.handBoardL : p.handBoardR),
                               i == 0 ? p.handLockL : p.handLockR);
        Vec3 elbow, wrist;
        emitLimb(out, shoulder, handTarget, body.dir({side * 0.5f, -0.7f, 0.6f}), kUpperArm, kForearm, kArmRadius,
                 &elbow, &wrist);
        Vec3 fore = normalize(wrist - elbow);
        Vec3 hx = normalize(cross(fore, body.dir({0, 0, 1})));
        out.push_back({&hand_, fromBasis(hx, fore, cross(hx, fore), wrist), skin_});

        // Leg. The foot target slides between "planted on the board" and a
        // free target relative to the torso (used by the airborne tricks).
        Vec3 hip = body.point({side * 0.15f, -0.25f, 0.02f});
        Vec3 footTarget = lerp(body.point(i == 0 ? p.footL : p.footR), B.point({side * 0.17f, 0.075f, 0.04f}),
                               p.footLock);
        Vec3 knee, ankle;
        emitLimb(out, hip, footTarget, body.dir({side * 0.8f, 0.3f, -0.7f}), kThigh, kShin, kLegRadius, &knee,
                 &ankle);
        Vec3 fwd = normalize(lerp(body.dir({0, -0.5f, -0.85f}), B.dir({0, 0, -1}), p.footLock));
        Vec3 up = normalize(lerp(body.dir({0, 0.85f, -0.5f}), B.dir({0, 1, 0}), p.footLock));
        Vec3 fz = -fwd;
        Vec3 fx = normalize(cross(up, fz));
        out.push_back({&foot_, fromBasis(fx, cross(fz, fx), fz, ankle), skin_});
    }

    // Blob shadow on the surface below, fading out with height.
    float heightAbove = rider.position.y - rider.groundY;
    if (heightAbove < 14.0f) {
        Material m = shadowMat_;
        m.tint = Vec3(saturate(1.0f - heightAbove / 14.0f));
        float s = 0.85f + heightAbove * 0.10f;
        out.push_back({&shadow_, translate({rider.position.x, rider.groundY + 0.03f, rider.position.z}) *
                                     scale({s, 1.0f, s * 1.5f}),
                       m});
    }
}

}  // namespace tr
