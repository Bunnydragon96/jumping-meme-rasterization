#include "anim/timeline.hpp"

namespace tr {

Pose blendPose(const Pose& a, const Pose& b, float t) {
    Pose p;
    p.bodyOffset = lerp(a.bodyOffset, b.bodyOffset, t);
    p.bodyRot = lerp(a.bodyRot, b.bodyRot, t);
    p.headRot = lerp(a.headRot, b.headRot, t);
    p.handL = lerp(a.handL, b.handL, t);
    p.handR = lerp(a.handR, b.handR, t);
    p.handBoardL = lerp(a.handBoardL, b.handBoardL, t);
    p.handBoardR = lerp(a.handBoardR, b.handBoardR, t);
    p.handLockL = lerp(a.handLockL, b.handLockL, t);
    p.handLockR = lerp(a.handLockR, b.handLockR, t);
    p.footL = lerp(a.footL, b.footL, t);
    p.footR = lerp(a.footR, b.footR, t);
    p.footLock = lerp(a.footLock, b.footLock, t);
    return p;
}

namespace timeline {

namespace {

// ------------------------------------------------------------------ poses
enum PoseId { kRide, kCrouch, kLaunch, kGrab, kStar, kSuperman, kTwist, kLand, kCheer, kPoseCount };

Pose makePose(Vec3 bodyOffset, Vec3 bodyRot, Vec3 headRot, Vec3 handL, Vec3 handR) {
    Pose p;
    p.bodyOffset = bodyOffset;
    p.bodyRot = bodyRot;
    p.headRot = headRot;
    p.handL = handL;
    p.handR = handR;
    p.handBoardL = {-0.24f, 0.04f, -0.45f};
    p.handBoardR = {0.24f, 0.04f, -0.45f};
    p.footL = {-0.20f, -0.80f, 0.0f};
    p.footR = {0.20f, -0.80f, 0.0f};
    return p;
}

const Pose& poseById(int id) {
    static const std::vector<Pose> poses = [] {
        std::vector<Pose> p(kPoseCount);
        // Relaxed riding stance: knees bent, arms out for balance.
        p[kRide] = makePose({0, 0.62f, 0.06f}, {-16, 0, 0}, {10, 0, 0}, {-0.44f, -0.06f, -0.16f}, {0.44f, -0.06f, -0.16f});
        // Deep crouch before a jump, arms swung back.
        p[kCrouch] = makePose({0, 0.50f, 0.04f}, {-30, 0, 0}, {22, 0, 0}, {-0.36f, -0.10f, 0.30f}, {0.36f, -0.10f, 0.30f});
        // Fully stretched with both arms up.
        p[kLaunch] = makePose({0, 0.84f, 0.0f}, {6, 0, 0}, {-8, 0, 0}, {-0.34f, 0.62f, -0.06f}, {0.34f, 0.62f, -0.06f});
        // Tucked grab: right hand holds the board rail, left arm up.
        p[kGrab] = makePose({0, 0.50f, 0.04f}, {-26, 0, 12}, {14, -20, 0}, {-0.40f, 0.58f, 0.0f}, {0.40f, -0.2f, -0.1f});
        p[kGrab].handBoardR = {0.36f, 0.02f, -0.18f};
        p[kGrab].handLockR = 1.0f;
        // Star: the rider lets go of the board with arms and legs spread wide.
        p[kStar] = makePose({0, 1.08f, 0.0f}, {0, 0, 0}, {-6, 0, 0}, {-0.52f, 0.36f, -0.04f}, {0.52f, 0.36f, -0.04f});
        p[kStar].footL = {-0.50f, -0.64f, 0.0f};
        p[kStar].footR = {0.50f, -0.64f, 0.0f};
        p[kStar].footLock = 0.0f;
        // Superman: body horizontal, hands on the nose of the board, legs kicked back.
        p[kSuperman] = makePose({0, 0.44f, -0.08f}, {-78, 0, 0}, {58, 0, 0}, {-0.3f, 0.3f, -0.3f}, {0.3f, 0.3f, -0.3f});
        p[kSuperman].handLockL = p[kSuperman].handLockR = 1.0f;
        p[kSuperman].footL = {-0.24f, -0.92f, 0.10f};
        p[kSuperman].footR = {0.24f, -0.92f, 0.10f};
        p[kSuperman].footLock = 0.0f;
        // Twist: torso turned sideways like a surfer.
        p[kTwist] = makePose({0, 0.68f, 0.0f}, {-8, 68, 0}, {0, -50, 0}, {-0.52f, 0.14f, 0.0f}, {0.52f, 0.20f, 0.0f});
        // Landing impact: very low, arms wide.
        p[kLand] = makePose({0, 0.44f, 0.05f}, {-34, 0, 0}, {26, 0, 0}, {-0.50f, -0.04f, -0.08f}, {0.50f, -0.04f, -0.08f});
        // Celebration: right fist in the air.
        p[kCheer] = makePose({0, 0.74f, 0.04f}, {-4, 0, -6}, {-10, 0, 0}, {-0.42f, -0.08f, -0.10f}, {0.30f, 0.66f, -0.08f});
        return p;
    }();
    return poses[id];
}

struct PoseKey {
    float time;
    int pose;
};
const PoseKey kPoseKeys[] = {
    {0.0f, kRide},      {3.3f, kRide},      {3.9f, kCrouch},  {4.25f, kLaunch}, {4.7f, kLaunch},
    {5.1f, kGrab},      {5.75f, kGrab},     {6.25f, kStar},   {7.3f, kStar},    {7.9f, kSuperman},
    {9.2f, kSuperman},  {9.8f, kTwist},     {10.9f, kTwist},  {11.4f, kStar},   {12.5f, kStar},
    {13.0f, kRide},     {13.7f, kCrouch},   {14.0f, kLand},   {14.5f, kLand},   {15.2f, kRide},
    {16.4f, kRide},     {16.9f, kCheer},    {18.3f, kCheer},  {18.9f, kRide},   {21.0f, kRide},
};

Pose poseAt(float t) {
    const int n = int(sizeof(kPoseKeys) / sizeof(kPoseKeys[0]));
    if (t <= kPoseKeys[0].time) return poseById(kPoseKeys[0].pose);
    for (int i = 0; i + 1 < n; ++i) {
        if (t < kPoseKeys[i + 1].time) {
            float k = smoothstep(kPoseKeys[i].time, kPoseKeys[i + 1].time, t);
            return blendPose(poseById(kPoseKeys[i].pose), poseById(kPoseKeys[i + 1].pose), k);
        }
    }
    return poseById(kPoseKeys[n - 1].pose);
}

// ----------------------------------------------------------------- tricks
struct Trick {
    float start, end;
    char axis;      // board-local axis of the spin
    float degrees;  // always a multiple of 360 so the board ends upright
};
const Trick kTricks[] = {
    {4.6f, 5.9f, 'x', 360.0f},    // backflip
    {6.3f, 7.4f, 'y', 360.0f},    // flat spin in star pose
    {7.9f, 9.3f, 'z', 360.0f},    // barrel roll in superman pose
    {9.8f, 11.0f, 'y', -720.0f},  // double spin
    {11.4f, 12.7f, 'x', -360.0f}, // front flip
};

Mat4 trickRotation(float t) {
    Mat4 r = Mat4::identity();
    for (const Trick& k : kTricks) {
        if (t <= k.start || t >= k.end) continue;
        float angle = radians(k.degrees) * smoothstep(k.start, k.end, t);
        r = r * (k.axis == 'x' ? rotateX(angle) : k.axis == 'y' ? rotateY(angle) : rotateZ(angle));
    }
    return r;
}

// ----------------------------------------------------------------- camera
struct CameraKey {
    float time, azimuth, elevation, distance;
};
const CameraKey kCameraKeys[] = {
    {0.0f, 0.0f, 13.0f, 5.6f},    {3.2f, 0.0f, 12.0f, 5.6f},    {4.2f, 12.0f, 4.0f, 6.6f},
    {5.2f, 60.0f, 24.0f, 6.8f},   {6.6f, 150.0f, 46.0f, 6.4f},  {8.6f, 200.0f, 54.0f, 6.6f},
    {10.6f, 250.0f, 46.0f, 6.4f}, {12.4f, 318.0f, 34.0f, 7.4f}, {13.8f, 346.0f, 17.0f, 10.0f},
    {14.7f, 360.0f, 14.0f, 9.0f}, {16.2f, 360.0f, 11.0f, 6.2f}, {18.6f, 386.0f, 9.0f, 6.6f},
    {21.0f, 360.0f, 14.0f, 7.6f},
};

// Cubic Hermite (Catmull-Rom tangents) through the camera keys.
float cameraTrack(float t, float CameraKey::*field) {
    const int n = int(sizeof(kCameraKeys) / sizeof(kCameraKeys[0]));
    if (t <= kCameraKeys[0].time) return kCameraKeys[0].*field;
    if (t >= kCameraKeys[n - 1].time) return kCameraKeys[n - 1].*field;
    int i = 0;
    while (i + 2 < n && t >= kCameraKeys[i + 1].time) ++i;
    auto tangent = [&](int k) {
        int a = std::max(k - 1, 0), b = std::min(k + 1, n - 1);
        return (kCameraKeys[b].*field - kCameraKeys[a].*field) / (kCameraKeys[b].time - kCameraKeys[a].time);
    };
    float t0 = kCameraKeys[i].time, t1 = kCameraKeys[i + 1].time, h = t1 - t0, s = (t - t0) / h;
    float p0 = kCameraKeys[i].*field, p1 = kCameraKeys[i + 1].*field;
    float m0 = tangent(i) * h, m1 = tangent(i + 1) * h;
    float s2 = s * s, s3 = s2 * s;
    return (2 * s3 - 3 * s2 + 1) * p0 + (s3 - 2 * s2 + s) * m0 + (-2 * s3 + 3 * s2) * p1 + (s3 - s2) * m1;
}

constexpr float kHover = 0.42f;  // the board floats this high above surfaces

}  // namespace

Vec3 pathPosition(float t) {
    if (t < kLaunchTime) {
        // Constant speed along -Z, following the path and the ramp.
        float z = 60.0f - 15.0f * t;
        float ramp = z < kRampLength ? (kRampLength - std::max(z, 0.0f)) / kRampLength * kRampHeight : 0.0f;
        float bob = 0.04f * std::sin(t * 5.0f) * (1.0f - smoothstep(3.2f, 4.0f, t));
        return {0.0f, kPathTop + ramp + kHover + bob, z};
    }
    if (t < kSplashTime) {
        // Stylized fall: a short rise after the ramp, then an accelerating
        // descent while the horizontal speed slowly decays.
        float tau = (t - kLaunchTime) / (kSplashTime - kLaunchTime);
        float y0 = kPathTop + kRampHeight + kHover;
        float rise = 3.0f * std::sin(kPi * std::min(tau / 0.25f, 1.0f));
        float x = 3.0f * std::sin(kTwoPi * 0.8f * tau) * smoothstep(0.0f, 0.25f, tau);
        float z = -95.0f * (1.0f - std::pow(1.0f - tau, 1.58f));
        return {x, lerp(y0, 0.3f, std::pow(tau, 1.5f)) + rise, z};
    }
    // On the water: dip at the splash, then accelerate away.
    float u = t - kSplashTime;
    float x = 3.0f * std::sin(kTwoPi * 0.8f) * std::exp(-u * 0.8f);
    float z = -95.0f - 22.0f * (u - 1.2f * (1.0f - std::exp(-u / 1.2f)));
    float y = u < 0.5f ? 0.3f - 0.7f * std::sin(kPi * u / 0.5f) : 0.3f + 0.05f * std::sin((u - 0.5f) * 6.0f);
    return {x, y, z};
}

RiderState evaluate(float t) {
    t = std::max(0.0f, std::min(t, kDuration));
    RiderState s;
    s.position = pathPosition(t);
    const float h = 0.02f;
    float ta = std::max(t - h, 0.0f), tb = t + h;
    s.velocity = (pathPosition(tb) - pathPosition(ta)) / (tb - ta);

    s.onMesa = t < kLaunchTime;
    s.onWater = t >= kSplashTime;
    s.airborne = !s.onMesa && !s.onWater;
    if (s.position.z > 0.0f) {
        float z = s.position.z;
        float ramp = z < kRampLength ? (kRampLength - z) / kRampLength * kRampHeight : 0.0f;
        s.groundY = kPathTop + ramp;
    } else {
        s.groundY = 0.0f;
    }

    // Orientation: face the direction of travel, pitch partially with the
    // velocity, bank a little on lateral motion, then apply trick spins.
    const Vec3& v = s.velocity;
    float yaw = std::atan2(-v.x, -v.z);
    float velPitch = std::atan2(v.y, std::sqrt(v.x * v.x + v.z * v.z));
    float follow = lerp(1.0f, 0.45f, smoothstep(kLaunchTime, kLaunchTime + 0.5f, t));
    float pitch = std::max(radians(-35.0f), std::min(velPitch * follow, radians(30.0f)));
    pitch = lerp(pitch, radians(-12.0f), smoothstep(13.0f, 13.9f, t));           // level out before landing
    pitch = lerp(pitch, radians(5.0f), smoothstep(kSplashTime, kSplashTime + 0.5f, t));  // nose up on water
    float roll = std::max(-0.3f, std::min(-v.x * 0.10f, 0.3f));

    s.board = translate(s.position) * rotateY(yaw) * rotateX(pitch) * trickRotation(t) * rotateZ(roll);
    s.pose = poseAt(t);
    return s;
}

CameraShot camera(float t, const RiderState& rider) {
    CameraShot shot;
    shot.azimuth = cameraTrack(t, &CameraKey::azimuth);
    shot.elevation = cameraTrack(t, &CameraKey::elevation);
    shot.distance = cameraTrack(t, &CameraKey::distance);
    shot.fovY = 62.0f;
    shot.target = rider.position + Vec3{0.0f, 0.8f, 0.0f};
    return shot;
}

const std::vector<float>& trickTimes() {
    static const std::vector<float> times = [] {
        std::vector<float> v;
        for (const Trick& k : kTricks) v.push_back(k.start);
        return v;
    }();
    return times;
}

const std::vector<float>& hoopTimes() {
    static const std::vector<float> times = {6.8f, 9.0f, 11.2f};
    return times;
}

float loopFade(float t) {
    if (t < 0.5f) return 1.0f - t / 0.5f;
    if (t > kDuration - 0.6f) return saturate((t - (kDuration - 0.6f)) / 0.6f);
    return 0.0f;
}

}  // namespace timeline
}  // namespace tr
