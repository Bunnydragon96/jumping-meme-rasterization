// timeline.hpp - The choreography of the animation as pure functions of time.
// Everything here is deterministic: evaluating time t always gives the same
// rider position, pose and camera, which makes pausing, frame stepping and
// benchmarking straightforward.
//
// Story (21 seconds, looping):
//   0.0 -  4.0  ride along the stone path on top of the mesa
//   4.0         launch from the ramp at the cliff edge
//   4.0 - 14.0  long fall with five tricks, through three floating hoops
//  14.0         splash into the sea
//  14.0 - 21.0  skim over the water towards the lighthouse
#pragma once

#include <vector>

#include "core/math.hpp"

namespace tr {

// A body pose. Limbs are solved with inverse kinematics, so a pose only says
// where the body is and where hands and feet should go.
struct Pose {
    Vec3 bodyOffset;            // torso center relative to the board (board space)
    Vec3 bodyRot;               // pitch (x), yaw (y), roll (z) in degrees
    Vec3 headRot;               // same convention, relative to the torso
    Vec3 handL, handR;          // hand targets in torso space
    Vec3 handBoardL, handBoardR;// hand targets in board space (for grabs)
    float handLockL = 0.0f, handLockR = 0.0f;  // 0 = torso target, 1 = board target
    Vec3 footL, footR;          // foot targets in torso space when released
    float footLock = 1.0f;      // 1 = feet planted on the board
};

Pose blendPose(const Pose& a, const Pose& b, float t);

struct RiderState {
    Vec3 position;       // board origin in world space
    Vec3 velocity;
    Mat4 board;          // board-to-world transform (includes trick rotations)
    Pose pose;
    float groundY = 0.0f;   // height of the surface below the rider
    bool onMesa = false, airborne = false, onWater = false;
};

struct CameraShot {
    float azimuth = 0.0f;    // degrees around the rider; 0 = behind
    float elevation = 10.0f; // degrees above the horizon
    float distance = 6.0f;
    float fovY = 60.0f;      // degrees
    Vec3 target;             // world-space look-at point
};

namespace timeline {

constexpr float kDuration = 21.0f;
constexpr float kLaunchTime = 4.0f;
constexpr float kSplashTime = 14.0f;
constexpr float kMesaTop = 120.0f;   // height of the mesa plateau
constexpr float kPathTop = 120.15f;  // top of the stone path slabs
constexpr float kRampLength = 6.0f;
constexpr float kRampHeight = 1.5f;

Vec3 pathPosition(float t);
RiderState evaluate(float t);
CameraShot camera(float t, const RiderState& rider);

// Moments when a trick starts (a burst of sparks is emitted).
const std::vector<float>& trickTimes();
// Moments when the rider crosses each floating hoop.
const std::vector<float>& hoopTimes();

// White fade amount (0..1) used to hide the loop point.
float loopFade(float t);

}  // namespace timeline
}  // namespace tr
