#include <mod/amlmod.h>
#include <aml-psdk/game_sa/Events.h>
#include <aml-psdk/game_sa/base/Timer.h>
#include <aml-psdk/game_sa/engine/RsGlobal.h>
#include <aml-psdk/game_sa/engine/Sprite2d.h>
#include <aml-psdk/game_sa/entity/PlayerPed.h>
#include <aml-psdk/game_sa/other/Pools.h>
#include <algorithm>
#include <vector>
#include "cues.hpp"
#include <cmath>

MYMOD(net.cj.psychologicaleffects, CJ Psychological Effects, 0.1, CJFX)

namespace {
float pressure = 0.f;
float quiet = 0.f;
unsigned last = 0;
bool active = false;
float previousHealth = -1.f;
float opacity = 0.f;
float idleStress = 0.f;
float pulse = 0.f, nextPulse = 0.f;
Cues cues;
int episode = -1;
float episodeLeft = 0.f;
unsigned episodeSeed = 17;
void resetEpisode() { episode = -1; episodeLeft = 0.f; cues.stop(); }
void tickEpisode(float dt) {
    if (episode >= 0) {
        episodeLeft -= dt;
        if (episodeLeft <= 0.f) resetEpisode();
    }
    if (episode >= 0 || idleStress < 0.4f || nextPulse > 0.f) return;
    episodeSeed = episodeSeed * 1664525u + 1013904223u;
    episode = static_cast<int>((episodeSeed >> 16) % (idleStress > 0.7f ? 6u : 3u));
    episodeLeft = 1.8f;
    if (episode >= 3) cues.cue(episode - 3);
    nextPulse = 12.f + float((episodeSeed >> 8) % 24u);
}
void episodeVisual() {
    float w = RsGlobal.maximumWidth, h = RsGlobal.maximumHeight;
    if (w <= 0 || h <= 0) return;
    const CRGBA shadow(8, 8, 8, 75), clear(8, 8, 8, 0);
    if (episode == 0) {
        for (int i=0; i<3; ++i) {
            float y = h * (0.22f + 0.19f*i);
            CSprite2d::DrawRect(CRect(0,y,w,y+h*0.012f),clear,shadow,clear,shadow);
        }
    } else if (episode == 1) {
        float x=w*0.10f, y=h*0.35f;
        CSprite2d::DrawRect(CRect(x,y,x+w*0.035f,y+h*0.08f),shadow,shadow,shadow,shadow);
        CSprite2d::DrawRect(CRect(x-w*0.018f,y+h*0.08f,x+w*0.053f,y+h*0.32f),shadow,shadow,shadow,shadow);
    } else if (episode == 2) {
        const CRGBA tint(30,30,30,18);
        CSprite2d::DrawRect(CRect(0,0,w,h),tint,tint,tint,tint);
    }
}
struct Seen { int id = -1; float health = 0.f; };
std::vector<Seen> seen;
float scanWait = 0.f;
void scanKills(CPlayerPed* player) {
    auto* pool = CPools::ms_pPedPool;
    if (!pool || !pool->m_pObjects || !pool->m_byteMap ||
        pool->m_nSize <= 0 || pool->m_nSize > 8192) { seen.clear(); resetEpisode(); return; }
    if (seen.size() != static_cast<size_t>(pool->m_nSize))
        seen.assign(pool->m_nSize, Seen{});
    for (int i = 0; i < pool->m_nSize; ++i) {
        auto& slot = seen[i];
        if (pool->IsFreeSlotAtIndex(i)) { slot = Seen{}; continue; }
        auto* npc = pool->GetAt(i);
        if (!npc || npc == player) { slot = Seen{}; continue; }
        int id = pool->GetIdAt(i);
        float hp = npc->GetHealth();
        if (slot.id == id && slot.health > 0.f && hp <= 0.f &&
            npc->m_pLastEntityDamage == reinterpret_cast<CEntity*>(player)) {
            idleStress = std::max(0.f, idleStress - 0.55f);
            pulse = 0.f;
            resetEpisode();
            nextPulse = 12.f;
        }
        slot = Seen{id, hp};
    }
}

// Neutral wash approximates fading color; not true desaturation.
void wash(float strength) {
    float w = RsGlobal.maximumWidth, h = RsGlobal.maximumHeight;
    if (w <= 0 || h <= 0 || strength <= 0) return;
    const CRGBA grey(105, 105, 105, static_cast<unsigned char>(30 * strength));
    CSprite2d::DrawRect(CRect(0, 0, w, h), grey, grey, grey, grey);
}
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
        if (!ped) { active = false; previousHealth = -1.f; opacity = pressure = quiet = idleStress = pulse = nextPulse = scanWait = 0.f; seen.clear(); return; }
        unsigned now = CTimer::GetTimeMS();
        float health = ped->GetHealth();
        if (!active) { last = now; active = true; previousHealth = health; return; }
        float dt = (now - last) * 0.001f;
        last = now;
        if (dt <= 0.f || dt > 0.25f) { previousHealth = health; return; }
        if (health <= 0.f) { previousHealth = health; opacity = pressure = quiet = idleStress = 0.f; resetEpisode(); seen.clear(); return; }
        // Damage refreshes pressure; a quiet period prevents flicker between hits.
        if (previousHealth > 0.f && previousHealth > health) {
            pressure = std::min(1.f, pressure + 0.18f + (previousHealth - health) * 0.015f);
            quiet = 3.f;
        }
        previousHealth = health;
        quiet = std::max(0.f, quiet - dt);
        if (quiet <= 0.f) pressure = std::max(0.f, pressure - dt * 0.35f);
        // Critical health maintains a visual floor even between damage events.
        float low = std::clamp((35.f - health) / 25.f, 0.f, 1.f);
        // Poll at 10 Hz; attribution is best effort, not a definitive kill event.
        scanWait -= dt;
        if (scanWait <= 0.f) { scanWait = 0.1f; scanKills(ped); }
        // Gradual ambient stress; only advances during active gameplay.
        idleStress = std::min(1.f, idleStress + dt / 180.f);
        // Brief visual episodes separated by quiet intervals.
        nextPulse -= dt;
        tickEpisode(dt);
        if (pulse <= 0.f && episode >= 0 && episodeLeft > 1.7f) {
            pulse = 1.f;
            nextPulse = 12.f + 23.f * (0.5f + 0.5f * std::sin(now * 0.0017f));
        }
        pulse = std::max(0.f, pulse - dt * 0.65f);
        float target = std::max(idleStress * 0.45f + pulse * 0.25f, std::max(low * 0.65f, pressure));
        float rate = target > opacity ? 2.f : 0.8f;
        opacity += std::clamp(target - opacity, -rate * dt, rate * dt);
    };
    Events::drawHudEvent += []() {
        if (!active) return;
        if (opacity > 0.f) { wash(opacity); vignette(opacity); }
        if (episode >= 0) episodeVisual();
    };
}
