#pragma once
#include <algorithm>
#include <cmath>
#include <random>

namespace cjfx {
struct Config {
    float recovery = 0.025f; // intensity per second
    float cooldownMin = 12.f, cooldownMax = 35.f;
    float durationMin = 1.f, durationMax = 3.f;
};
enum class Effect { None, Vignette, Desaturation, Distortion, Silhouette, Whisper, Tinnitus, Footsteps };
class Engine {
    Config cfg;
    std::mt19937 rng;
    float stress = 0, wait = 0, remaining = 0;
    Effect current = Effect::None;
    float range(float a, float b) {
        return std::uniform_real_distribution<float>(a, b)(rng);
    }
public:
    explicit Engine(Config c = {}, unsigned seed = 1) : cfg(c), rng(seed) {
        cfg.recovery = std::max(0.f, cfg.recovery);
        cfg.cooldownMin = std::max(1.f, cfg.cooldownMin);
        cfg.cooldownMax = std::max(cfg.cooldownMin, cfg.cooldownMax);
        cfg.durationMin = std::max(0.1f, cfg.durationMin);
        cfg.durationMax = std::max(cfg.durationMin, cfg.durationMax);
        wait = range(cfg.cooldownMin, cfg.cooldownMax);
    }
    void event(float amount) {
        if (std::isfinite(amount)) stress = std::clamp(stress + amount, 0.f, 4.f);
    }
    float intensity() const { return stress; }
    int level() const { return static_cast<int>(stress); }
    Effect effect() const { return current; }
    void tick(float seconds) {
        if (!std::isfinite(seconds) || seconds <= 0) return;
        // Caller should not tick while paused. Cap large frame gaps.
        float dt = std::min(seconds, 0.25f);
        stress = std::max(0.f, stress - cfg.recovery * dt);
        if (current != Effect::None) {
            remaining -= dt;
            if (remaining <= 0) {
                current = Effect::None;
                wait = range(cfg.cooldownMin, cfg.cooldownMax);
            }
            return;
        }
        if (level() == 0) return;
        wait -= dt;
        if (wait > 0) return;
        int maxEffect = level() == 1 ? 3 : 7;
        current = static_cast<Effect>(std::uniform_int_distribution<int>(1, maxEffect)(rng));
        remaining = range(cfg.durationMin, cfg.durationMax);
    }
};
}
