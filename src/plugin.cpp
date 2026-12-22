#include <mod/amlmod.h>
#include <aml-psdk/game_sa/Events.h>
#include <aml-psdk/game_sa/base/Timer.h>
#include <aml-psdk/game_sa/engine/RsGlobal.h>
#include <aml-psdk/game_sa/engine/Sprite2d.h>
#include <aml-psdk/game_sa/entity/PlayerPed.h>
#include "effects.hpp"

MYMOD(net.cj.psychologicaleffects, CJ Psychological Effects, 0.1, CJFX)

namespace {
cjfx::Engine engine;
unsigned last = 0;
bool active = false;
float previousHealth = -1.f;
float opacity = 0.f;

// Screen-space gradient only; no texture allocation or game memory patches.
void vignette(float strength) {
    float w = RsGlobal.maximumWidth, h = RsGlobal.maximumHeight;
    if (w <= 0 || h <= 0) return;
    const CRGBA dark(0, 0, 0, static_cast<unsigned char>(100 * strength));
    const CRGBA clear(0, 0, 0, 0);
    float x = w * 0.16f, y = h * 0.18f;
    CSprite2d::DrawRect(CRect(0, 0, w, y), dark, dark, clear, clear);
    CSprite2d::DrawRect(CRect(0, h-y, w, h), clear, clear, dark, dark);
    CSprite2d::DrawRect(CRect(0, y, x, h-y), dark, clear, dark, clear);
    CSprite2d::DrawRect(CRect(w-x, y, w, h-y), clear, dark, clear, dark);
}
}

ON_MOD_LOAD() {
    Events::gameProcessEvent += []() {
        auto* ped = FindPlayerPed(-1);
        if (!ped) { active = false; previousHealth = -1.f; opacity = 0.f; engine.event(-4.f); return; }
        unsigned now = CTimer::GetTimeMS();
        if (!active) { last = now; active = true; previousHealth = ped->GetHealth(); return; }
        float dt = (now - last) * 0.001f;
        last = now;
        if (dt <= 0 || dt > 0.25f) return;
        // Trigger only on observed health loss; healing and spawn are not threats.
        float health = ped->GetHealth();
        if (health > 0.f && previousHealth > health) {
            float loss = previousHealth - health;
            engine.event(std::min(3.f, 1.f + loss * 0.08f));
        }
        previousHealth = health;
        engine.tick(dt);
        float target = engine.effect() == cjfx::Effect::None ? 0.f : std::min(1.f, engine.intensity() / 3.f);
        float rate = target > opacity ? 2.f : 1.f;
        opacity += std::clamp(target - opacity, -rate * dt, rate * dt);
    };
    Events::drawHudEvent += []() {
        if (!active) return;
        if (opacity > 0.f) vignette(opacity);
    };
}
