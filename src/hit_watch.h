// Auto Repair on protected vehicles. Adapted from ACDevkit and contributors
// (v0.14.5, #384, MIT). See NOTICE.md.
#pragma once

namespace hits {
// Protected cars can dent without losing health. Watch for sudden speed loss
// well above ordinary emergency braking, then wait for the last impact.
constexpr float kHitDecel = 30.f; // m/s²
constexpr float kMinSpeed = 3.f;
constexpr double kSettle = 0.75;
constexpr double kMaxFrame = 0.5;

class Watch {
public:
    bool frame(float speed, double now) {
        const double dt = now - time_;
        if (sample_ && dt > 0.0005 && dt <= kMaxFrame &&
            speed_ >= kMinSpeed && double(speed_ - speed) >= dt * kHitDecel) {
            hitAt_ = now;
            pending_ = true;
        }
        sample_ = true;
        speed_ = speed;
        time_ = now;
        if (!pending_ || now - hitAt_ < kSettle) return false;
        pending_ = false;
        return true;
    }

    // Brake Power can deliberately set the speed to zero. Keep any genuine
    // earlier impact pending, but never mistake our own braking for a hit.
    void ignoreNextDrop() { sample_ = false; }
    void reset() { *this = Watch{}; }

private:
    bool sample_ = false, pending_ = false;
    float speed_ = 0.f;
    double time_ = 0, hitAt_ = 0;
};
} // namespace hits
