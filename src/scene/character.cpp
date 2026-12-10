#include "scene/character.hpp"

namespace tr {

namespace {

// Body proportions shared by both riders (meters).
constexpr float kUpperArm = 0.26f, kForearm = 0.25f;
constexpr float kThigh = 0.38f, kShin = 0.36f;
const Vec3 kThruster{0.27f, -0.07f, 0.55f};

// Matrix that maps the unit segment model (radius 1, from y = 0 to y = 1)
// onto the bone that goes from p0 to p1: a rotation that aligns +Y with the
// bone, a scale (radius, bone length, radius) and a translation to p0.
Mat4 segmentMatrix(const Vec3& p0, const Vec3& p1, float radius) {
    Vec3 y = p1 - p0;
    Vec3 yn = normalize(y);
    Vec3 ref = std::fabs(yn.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
    Vec3 x = normalize(cross(y, ref));
    Vec3 z = normalize(cross(x, y));
    return fromBasis(x * radius, y, z * radius, p0);
}

std::vector<CharacterSpec> makeRoster() {
    std::vector<CharacterSpec> list;

    CharacterSpec brinco;
    brinco.id = "brinco";
    brinco.name = "BRINCO";
    brinco.description = "COQUI CON PANUELO";
    brinco.eyes.specular = 0.9f;
    brinco.eyes.shininess = 70.0f;
    brinco.board.specular = 0.35f;
    brinco.board.shininess = 40.0f;
    for (int i = 0; i < 2; ++i) {
        CharacterSpec::Accessory tail;
        tail.attach = {0, 0.27f, 0.27f};
        tail.yaw = i == 0 ? -18.0f : 18.0f;
        tail.yawAmp = 14.0f;
        tail.pitch = -8.0f;
        tail.pitchAmp = 12.0f;
        tail.freq = 13.0f;
        tail.phase = float(i) * 1.7f;
        brinco.accessories.push_back(tail);
    }
    list.push_back(brinco);

    CharacterSpec voltio;
    voltio.id = "voltio";
    voltio.name = "VOLTIO";
    voltio.description = "ROBOT CON ANTENA";
    voltio.armRadius = 0.05f;
    voltio.legRadius = 0.062f;
    voltio.skin.specular = 0.55f;  // painted metal
    voltio.skin.shininess = 48.0f;
    voltio.eyes.emissive = 1.0f;   // the visor is a glowing screen
    voltio.board.specular = 0.5f;
    voltio.board.shininess = 60.0f;
    voltio.trailColor = {1.0f, 0.62f, 0.25f};
    CharacterSpec::Accessory antenna;
    antenna.attach = {0.13f, 0.44f, 0.02f};
    antenna.onHead = true;
    antenna.pitch = 6.0f;
    antenna.pitchAmp = 10.0f;
    antenna.roll = -8.0f;
    antenna.rollAmp = 9.0f;
    antenna.freq = 9.0f;
    voltio.accessories.push_back(antenna);
    list.push_back(voltio);

    return list;
}

}  // namespace

const std::vector<CharacterSpec>& characterRoster() {
    static const std::vector<CharacterSpec> roster = makeRoster();
    return roster;
}

int findCharacter(const std::string& id) {
    const auto& roster = characterRoster();
    for (size_t i = 0; i < roster.size(); ++i)
        if (roster[i].id == id) return int(i);
    return -1;
}

Character::Character(ModelLibrary& models, const CharacterSpec& spec) : spec_(spec) {
    auto part = [&](const char* name) { return &models.get("personajes/" + spec.id + "/" + name); };
    board_ = part("tabla");
    boardGlow_ = part("tabla_brillo");
    torso_ = part("torso");
    head_ = part("cabeza");
    eyes_ = part("ojos");
    segment_ = part("segmento");
    joint_ = part("articulacion");
    hand_ = part("mano");
    foot_ = part("pie");
    accessory_ = part("accesorio");
    shadow_ = &models.get("comun/sombra");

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
    out.push_back({joint_, translate(root) * scale(radius * 1.08f), spec_.skin});
    out.push_back({segment_, segmentMatrix(root, joint, radius), spec_.skin});
    out.push_back({joint_, translate(joint) * scale(r2 * 1.06f), spec_.skin});
    out.push_back({segment_, segmentMatrix(joint, end, r2), spec_.skin});
    *jointOut = joint;
    *endOut = end;
}

void Character::emit(std::vector<DrawCmd>& out, const RiderState& rider, float time) const {
    const Mat4& B = rider.board;
    const Pose& p = rider.pose;

    out.push_back({board_, B, spec_.board});
    out.push_back({boardGlow_, B, glow_});

    Vec3 breathing{0.0f, 0.012f * std::sin(time * 3.0f), 0.0f};
    Mat4 body = B * translate(p.bodyOffset + breathing) * rotateY(radians(p.bodyRot.y)) *
                rotateX(radians(p.bodyRot.x)) * rotateZ(radians(p.bodyRot.z));
    out.push_back({torso_, body, spec_.skin});

    Mat4 head = body * translate({0, 0.30f, -0.02f}) * rotateY(radians(p.headRot.y)) *
                rotateX(radians(p.headRot.x)) * rotateZ(radians(p.headRot.z));
    out.push_back({head_, head, spec_.skin});
    out.push_back({eyes_, head, spec_.eyes});

    // Accessories with secondary motion (scarf tails, antenna): each angle
    // oscillates around its rest value.
    for (const CharacterSpec::Accessory& a : spec_.accessories) {
        float w = time * a.freq + a.phase;
        float yaw = radians(a.yaw + a.yawAmp * std::sin(w));
        float pitch = radians(a.pitch + a.pitchAmp * std::sin(w * 1.3f + 0.6f));
        float roll = radians(a.roll + a.rollAmp * std::cos(w * 0.9f));
        const Mat4& parent = a.onHead ? head : body;
        out.push_back({accessory_, parent * translate(a.attach) * rotateY(yaw) * rotateX(pitch) * rotateZ(roll), spec_.skin});
    }

    for (int i = 0; i < 2; ++i) {
        const float side = i == 0 ? -1.0f : 1.0f;

        // Arm.
        Vec3 shoulder = body.point({side * 0.27f, 0.15f, 0.0f});
        Vec3 handTarget = lerp(body.point(i == 0 ? p.handL : p.handR), B.point(i == 0 ? p.handBoardL : p.handBoardR),
                               i == 0 ? p.handLockL : p.handLockR);
        Vec3 elbow, wrist;
        emitLimb(out, shoulder, handTarget, body.dir({side * 0.5f, -0.7f, 0.6f}), kUpperArm, kForearm, spec_.armRadius,
                 &elbow, &wrist);
        Vec3 fore = normalize(wrist - elbow);
        Vec3 hx = normalize(cross(fore, body.dir({0, 0, 1})));
        out.push_back({hand_, fromBasis(hx, fore, cross(hx, fore), wrist), spec_.skin});

        // Leg. The foot target slides between "planted on the board" and a
        // free target relative to the torso (used by the airborne tricks).
        Vec3 hip = body.point({side * 0.15f, -0.25f, 0.02f});
        Vec3 footTarget = lerp(body.point(i == 0 ? p.footL : p.footR), B.point({side * 0.17f, 0.075f, 0.04f}),
                               p.footLock);
        Vec3 knee, ankle;
        emitLimb(out, hip, footTarget, body.dir({side * 0.8f, 0.3f, -0.7f}), kThigh, kShin, spec_.legRadius, &knee,
                 &ankle);
        Vec3 fwd = normalize(lerp(body.dir({0, -0.5f, -0.85f}), B.dir({0, 0, -1}), p.footLock));
        Vec3 up = normalize(lerp(body.dir({0, 0.85f, -0.5f}), B.dir({0, 1, 0}), p.footLock));
        Vec3 fz = -fwd;
        Vec3 fx = normalize(cross(up, fz));
        out.push_back({foot_, fromBasis(fx, cross(fz, fx), fz, ankle), spec_.skin});
    }

    // Blob shadow on the surface below, fading out with height.
    float heightAbove = rider.position.y - rider.groundY;
    if (heightAbove < 14.0f) {
        Material m = shadowMat_;
        m.tint = Vec3(saturate(1.0f - heightAbove / 14.0f));
        float s = 0.85f + heightAbove * 0.10f;
        out.push_back({shadow_, translate({rider.position.x, rider.groundY + 0.03f, rider.position.z}) *
                                     scale({s, 1.0f, s * 1.5f}),
                       m});
    }
}

}  // namespace tr
