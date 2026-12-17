// milobot :: animation primitives
#pragma once
#include <cmath>

namespace mb {

// Frame-rate independent exponential smoothing.
//
//   cur += (target - cur) * (1 - exp(-speed * dt))
//
// The exponential form makes the visual result identical at any frame rate,
// and `step()` returns immediately once settled, so a fully-rested UI performs
// no floating point work at all.
struct Anim {
    float cur    = 0.f;
    float target = 0.f;
    float speed  = 24.f;     // higher == snappier

    void  set(float t, float s = -1.f) {
        target = t;
        if (s > 0.f) speed = s;
    }
    void  snap(float v) { cur = target = v; }

    bool settled(float eps = 0.0004f) const {
        float d = target - cur;
        return d < eps && d > -eps;
    }

    inline float advance(float dt) {
        float d = target - cur;
        if (d < 0.0004f && d > -0.0004f) { cur = target; return cur; }
        cur += d * (1.f - std::exp(-speed * dt));
        return cur;
    }
};

// Critically damped spring-ish scalar with velocity, used where overshoot makes
// the motion feel better (tab indicator, sidebar pill, popup rise).
struct Spring {
    float cur = 0.f, vel = 0.f, target = 0.f;
    float stiffness = 260.f, damping = 26.f;

    void set(float t) { target = t; }
    void snap(float v) { cur = target = v; vel = 0.f; }
    bool settled() const {
        return std::fabs(target - cur) < 0.0005f && std::fabs(vel) < 0.004f;
    }
    inline float advance(float dt) {
        if (settled()) { cur = target; vel = 0.f; return cur; }
        if (dt > 0.05f) dt = 0.05f;                  // clamp after a hitch
        vel += (target - cur) * stiffness * dt;
        vel *= (1.f - damping * dt);
        cur += vel * dt;
        return cur;
    }
};

// Small fixed-capacity easing helper for one-shot transitions.
inline float ease_out_cubic(float t) {
    float u = 1.f - t;
    return 1.f - u * u * u;
}
inline float ease_in_out_quad(float t) {
    return t < 0.5f ? 2.f * t * t : 1.f - 2.f * (1.f - t) * (1.f - t);
}
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Colour helpers ----------------------------------------------------------
inline unsigned int col_u32(float r, float g, float b, float a) {
    unsigned int R = (unsigned int)(clampf(r, 0.f, 1.f) * 255.f + 0.5f);
    unsigned int G = (unsigned int)(clampf(g, 0.f, 1.f) * 255.f + 0.5f);
    unsigned int B = (unsigned int)(clampf(b, 0.f, 1.f) * 255.f + 0.5f);
    unsigned int A = (unsigned int)(clampf(a, 0.f, 1.f) * 255.f + 0.5f);
    return (A << 24) | (B << 16) | (G << 8) | R;   // IM_COL32 layout (ABGR)
}

} // namespace mb
