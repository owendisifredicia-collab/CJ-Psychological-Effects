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
float demoTimer = 0;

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
        if (!FindPlayerPed(-1)) { active = false; return; }
        unsigned now = CTimer::GetTimeMS();
        if (!active) { last = now; active = true; return; }
        float dt = (now - last) * 0.001f;
        last = now;
        if (dt <= 0 || dt > 0.25f) return;
        // Prototype trigger: periodic stress pulse for visible integration testing.
        demoTimer += dt;
        if (demoTimer >= 20.f) { demoTimer = 0; engine.event(2.f); }
        engine.tick(dt);
    };
    Events::drawHudEvent += []() {
        if (!active) return;
        auto effect = engine.effect();
        if (effect == cjfx::Effect::Vignette || effect == cjfx::Effect::Desaturation ||
            effect == cjfx::Effect::Distortion || effect == cjfx::Effect::Silhouette)
            vignette(std::min(1.f, engine.intensity() / 3.f));
    };
}
