// camera.hpp - Orbit camera. The timeline provides the "director" shot and the
// user can add an orbit offset on top of it while the animation is paused.
#pragma once

#include "anim/timeline.hpp"
#include "render/material.hpp"

namespace tr {

class CameraRig {
public:
    // User-controlled offsets (degrees / zoom factor).
    void orbit(float deltaAzimuth, float deltaElevation) {
        userAzimuth_ += deltaAzimuth;
        userElevation_ += deltaElevation;
    }
    void zoom(float factor) { userZoom_ = std::max(0.35f, std::min(userZoom_ * factor, 4.0f)); }
    void resetUser() {
        userAzimuth_ = userElevation_ = 0.0f;
        userZoom_ = 1.0f;
    }
    bool hasUserOffset() const {
        return std::fabs(userAzimuth_) > 0.01f || std::fabs(userElevation_) > 0.01f || std::fabs(userZoom_ - 1.0f) > 0.001f;
    }
    // Eases the user offsets back to the director shot (called while playing).
    void relax(float dt) {
        float k = std::exp(-dt * 5.0f);
        // Take the short way around when the user orbited more than half a turn.
        userAzimuth_ = std::remainder(userAzimuth_, 360.0f) * k;
        userElevation_ *= k;
        userZoom_ = 1.0f + (userZoom_ - 1.0f) * k;
    }

    // Fills the camera-related fields of the frame uniforms.
    void apply(const CameraShot& shot, float minCameraY, int width, int height, FrameUniforms& u) const {
        float az = radians(shot.azimuth + userAzimuth_);
        float el = radians(std::max(-12.0f, std::min(shot.elevation + userElevation_, 86.0f)));
        float dist = shot.distance * userZoom_;
        Vec3 eye = shot.target + Vec3{std::sin(az) * std::cos(el), std::sin(el), std::cos(az) * std::cos(el)} * dist;
        eye.y = std::max(eye.y, minCameraY);  // never go under the ground or the sea

        u.camPos = eye;
        u.camForward = normalize(shot.target - eye);
        u.camRight = normalize(cross(u.camForward, Vec3{0, 1, 0}));
        u.camUp = cross(u.camRight, u.camForward);
        u.aspect = float(width) / float(height);
        u.tanHalfFov = std::tan(radians(shot.fovY) * 0.5f);
        u.zNear = 0.25f;
        u.zFar = 1500.0f;
        u.view = lookAt(eye, shot.target, {0, 1, 0});
        u.proj = perspective(radians(shot.fovY), u.aspect, u.zNear, u.zFar);
        u.viewProj = u.proj * u.view;
    }

private:
    float userAzimuth_ = 0.0f, userElevation_ = 0.0f, userZoom_ = 1.0f;
};

}  // namespace tr
