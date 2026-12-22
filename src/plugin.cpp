#include <mod/amlmod.h>
#include <aml-psdk/game_sa/Events.h>
#include <aml-psdk/game_sa/base/Timer.h>
#include <aml-psdk/game_sa/engine/RsGlobal.h>
#include <aml-psdk/game_sa/engine/Sprite2d.h>
#include <aml-psdk/game_sa/entity/PlayerPed.h>
#include <algorithm>

MYMOD(net.cj.psychologicaleffects, CJ Psychological Effects, 0.1, CJFX)

namespace {
float pressure = 0.f;
float quiet = 0.f;
unsigned lastAttack = 0;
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
        if (!ped) { active = false; previousHealth = -1.f; opacity = pressure = quiet = 0.f; return; }
        unsigned now = CTimer::GetTimeMS();
        float health = ped->GetHealth();
        if (!active) { last = now; active = true; previousHealth = health; lastAttack = ped->m_nAttackTimer; return; }
        float dt = (now - last) * 0.001f;
        last = now;
        if (dt <= 0.f || dt > 0.25f) { previousHealth = health; return; }
        if (health <= 0.f) { previousHealth = health; opacity = pressure = quiet = 0.f; return; }
        // Damage refreshes pressure; a quiet period prevents flicker between hits.
        if (previousHealth > 0.f && previousHealth > health) {
            pressure = std::min(1.f, pressure + 0.18f + (previousHealth - health) * 0.015f);
            quiet = 3.f;
        }
        // A changed attack timer is a proxy for a new attack, not proof of a hit.
        // Only sustain existing combat stress; idle attacks cannot create it.
        unsigned attack = ped->m_nAttackTimer;
        if (attack != lastAttack && attack != 0 && pressure > 0.f) {
            quiet = 3.f;
        }
        lastAttack = attack;
        previousHealth = health;
        quiet = std::max(0.f, quiet - dt);
        if (quiet <= 0.f) pressure = std::max(0.f, pressure - dt * 0.35f);
        // Critical health maintains a visual floor even between damage events.
        float low = std::clamp((35.f - health) / 25.f, 0.f, 1.f);
        float target = std::max(low * 0.65f, pressure);
        float rate = target > opacity ? 2.f : 0.8f;
        opacity += std::clamp(target - opacity, -rate * dt, rate * dt);
    };
    Events::drawHudEvent += []() {
        if (!active) return;
        if (opacity > 0.f) vignette(opacity);
    };
}
