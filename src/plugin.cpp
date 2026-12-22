#include <mod/amlmod.h>
#include <mod/config.h>
#include <aml-psdk/game_sa/Events.h>
#include <aml-psdk/game_sa/base/Timer.h>
#include <aml-psdk/game_sa/engine/RsGlobal.h>
#include <aml-psdk/game_sa/engine/Sprite2d.h>
#include <aml-psdk/game_sa/entity/PlayerPed.h>
#include <aml-psdk/game_sa/other/Pools.h>
#include <algorithm>
#include <cmath>
#include <vector>
#include "cues.hpp"

MYMODCFG(net.cj.psychologicaleffects, CJ Psychological Effects, 0.2, CJFX)

namespace {
struct Settings {
    bool enabled = true;
    bool visuals = true;
    bool audio = true;
    bool screenBands = true;
    bool silhouette = true;
    float stressTimeToMax = 180.f;
    float killRelief = 0.55f;
    float damageGain = 0.18f;
    float damagePerPoint = 0.015f;
    float damageHold = 3.f;
    float pressureDecay = 0.35f;
    float hallucinationThreshold = 0.40f;
    float lowHealthStart = 35.f;
    float lowHealthCritical = 10.f;
    float visualStrength = 1.f;
    float cooldownMin = 12.f;
    float cooldownMax = 35.f;
    float episodeDuration = 1.8f;
} settings;

float readFloat(const char* key, float fallback, float low, float high) {
    float value = cfg->GetFloat(key, fallback, "PsychologicalEffects");
    if (!std::isfinite(value)) return fallback;
    return std::clamp(value, low, high);
}

void loadSettings() {
    settings.enabled = cfg->GetBool("Enabled", true, "General");
    settings.visuals = cfg->GetBool("VisualEffects", true, "General");
    settings.audio = cfg->GetBool("AudioEffects", true, "General");
    settings.screenBands = cfg->GetBool("ScreenInterference", true, "Visuals");
    settings.silhouette = cfg->GetBool("ShadowFigure", true, "Visuals");
    settings.stressTimeToMax = readFloat("StressTimeToMaxSeconds", 180.f, 45.f, 3600.f);
    settings.killRelief = readFloat("KillRelief", 0.55f, 0.05f, 1.f);
    settings.damageGain = readFloat("DamagePressureGain", 0.18f, 0.f, 1.f);
    settings.damagePerPoint = readFloat("DamagePressurePerHealthPoint", 0.015f, 0.f, 0.1f);
    settings.damageHold = readFloat("DamageHoldSeconds", 3.f, 0.f, 20.f);
    settings.pressureDecay = readFloat("DamagePressureDecayPerSecond", 0.35f, 0.01f, 2.f);
    settings.hallucinationThreshold = readFloat("HallucinationStressThreshold", 0.40f, 0.1f, 1.f);
    settings.lowHealthStart = readFloat("LowHealthStart", 35.f, 5.f, 100.f);
    settings.lowHealthCritical = readFloat("LowHealthCritical", 10.f, 1.f, 99.f);
    if (settings.lowHealthCritical >= settings.lowHealthStart)
        settings.lowHealthCritical = std::max(1.f, settings.lowHealthStart * 0.35f);
    settings.visualStrength = readFloat("VisualStrength", 1.f, 0.f, 2.f);
    settings.cooldownMin = readFloat("EpisodeCooldownMinSeconds", 12.f, 3.f, 120.f);
    settings.cooldownMax = readFloat("EpisodeCooldownMaxSeconds", 35.f, 3.f, 180.f);
    if (settings.cooldownMax < settings.cooldownMin)
        settings.cooldownMax = settings.cooldownMin;
    settings.episodeDuration = readFloat("EpisodeDurationSeconds", 1.8f, 0.4f, 6.f);
    cfg->Save();
}

float idleStress = 0.f;
float pressure = 0.f;
float quiet = 0.f;
float opacity = 0.f;
float pulse = 0.f;
float nextPulse = 0.f;
unsigned last = 0;
bool active = false;
float previousHealth = -1.f;
int episode = -1;
float episodeLeft = 0.f;
unsigned episodeSeed = 17;
Cues cues;

struct Seen { int id = -1; float health = 0.f; };
std::vector<Seen> seen;
float scanWait = 0.f;

void resetEpisode() {
    episode = -1;
    episodeLeft = 0.f;
    cues.stop();
}

void calmAfterKill() {
    idleStress = std::max(0.f, idleStress - settings.killRelief);
    pressure = 0.f;
    quiet = 0.f;
    pulse = 0.f;
    resetEpisode();
    nextPulse = std::max(5.f, settings.cooldownMin);
}

void scanKills(CPlayerPed* player) {
    auto* pool = CPools::ms_pPedPool;
    if (!pool || !pool->m_pObjects || !pool->m_byteMap ||
        pool->m_nSize <= 0 || pool->m_nSize > 8192) {
        seen.clear();
        resetEpisode();
        return;
    }
    if (seen.size() != static_cast<size_t>(pool->m_nSize))
        seen.assign(pool->m_nSize, Seen{});

    for (int i = 0; i < pool->m_nSize; ++i) {
        auto& slot = seen[i];
        if (pool->IsFreeSlotAtIndex(i)) {
            slot = Seen{};
            continue;
        }

        auto* npc = pool->GetAt(i);
        if (!npc || npc == player) {
            slot = Seen{};
            continue;
        }

        const int id = pool->GetIdAt(i);
        const float hp = npc->GetHealth();
        if (slot.id == id && slot.health > 0.f && hp <= 0.f &&
            npc->m_pLastEntityDamage == reinterpret_cast<CEntity*>(player)) {
            calmAfterKill();
        }
        slot = Seen{id, hp};
    }
}

void episodeVisual() {
    if (!settings.visuals || settings.visualStrength <= 0.f) return;
    const float w = RsGlobal.maximumWidth;
    const float h = RsGlobal.maximumHeight;
    if (w <= 0.f || h <= 0.f) return;

    const float strength = std::clamp(settings.visualStrength, 0.f, 2.f);
    const unsigned char alpha = static_cast<unsigned char>(std::clamp(75.f * strength, 0.f, 150.f));
    const CRGBA shadow(8, 8, 8, alpha);
    const CRGBA clear(8, 8, 8, 0);

    if (episode == 0 && settings.screenBands) {
        for (int i = 0; i < 3; ++i) {
            const float y = h * (0.22f + 0.19f * i);
            CSprite2d::DrawRect(CRect(0, y, w, y + h * 0.012f),
                                clear, shadow, clear, shadow);
        }
    } else if (episode == 1 && settings.silhouette) {
        const float x = w * 0.10f;
        const float y = h * 0.35f;
        CSprite2d::DrawRect(CRect(x, y, x + w * 0.035f, y + h * 0.08f),
                            shadow, shadow, shadow, shadow);
        CSprite2d::DrawRect(CRect(x - w * 0.018f, y + h * 0.08f,
                                  x + w * 0.053f, y + h * 0.32f),
                            shadow, shadow, shadow, shadow);
    } else if (episode == 2) {
        const CRGBA tint(30, 30, 30,
                         static_cast<unsigned char>(std::clamp(18.f * strength, 0.f, 36.f)));
        CSprite2d::DrawRect(CRect(0, 0, w, h), tint, tint, tint, tint);
    }
}

void wash(float strength) {
    const float w = RsGlobal.maximumWidth;
    const float h = RsGlobal.maximumHeight;
    if (w <= 0.f || h <= 0.f || strength <= 0.f) return;
    const unsigned char alpha =
        static_cast<unsigned char>(std::clamp(30.f * strength, 0.f, 90.f));
    const CRGBA grey(105, 105, 105, alpha);
    CSprite2d::DrawRect(CRect(0, 0, w, h), grey, grey, grey, grey);
}

void vignette(float strength) {
    const float w = RsGlobal.maximumWidth;
    const float h = RsGlobal.maximumHeight;
    if (w <= 0.f || h <= 0.f || strength <= 0.f) return;
    const unsigned char alpha =
        static_cast<unsigned char>(std::clamp(100.f * strength, 0.f, 200.f));
    const CRGBA dark(0, 0, 0, alpha);
    const CRGBA clear(0, 0, 0, 0);
    const float x = w * 0.16f;
    const float y = h * 0.18f;
    CSprite2d::DrawRect(CRect(0, 0, w, y), dark, dark, clear, clear);
    CSprite2d::DrawRect(CRect(0, h - y, w, h), clear, clear, dark, dark);
    CSprite2d::DrawRect(CRect(0, y, x, h - y), dark, clear, dark, clear);
    CSprite2d::DrawRect(CRect(w - x, y, w, h - y), clear, dark, clear, dark);
}

void tickEpisode(float dt) {
    if (episode >= 0) {
        episodeLeft -= dt;
        if (episodeLeft <= 0.f) resetEpisode();
    }
    if (episode >= 0 || idleStress < settings.hallucinationThreshold || nextPulse > 0.f)
        return;

    episodeSeed = episodeSeed * 1664525u + 1013904223u;
    const unsigned count = idleStress > 0.7f ? 6u : 3u;
    episode = static_cast<int>((episodeSeed >> 16) % count);
    episodeLeft = settings.episodeDuration;
    if (episode >= 3 && settings.audio)
        cues.cue(episode - 3);

    const float span = settings.cooldownMax - settings.cooldownMin;
    const float fraction = static_cast<float>((episodeSeed >> 8) % 1000u) / 999.f;
    nextPulse = settings.cooldownMin + span * fraction;
    pulse = 1.f;
}
} // namespace

ON_MOD_LOAD() {
    loadSettings();

    Events::gameProcessEvent += []() {
        auto* ped = FindPlayerPed(-1);
        if (!ped) {
            if (active) resetEpisode();
            active = false;
            previousHealth = -1.f;
            opacity = pressure = quiet = idleStress = pulse = nextPulse = scanWait = 0.f;
            seen.clear();
            return;
        }

        const unsigned now = CTimer::GetTimeMS();
        const float health = ped->GetHealth();
        if (!active) {
            last = now;
            active = true;
            previousHealth = health;
            return;
        }

        const float dt = static_cast<float>(now - last) * 0.001f;
        last = now;
        if (dt <= 0.f || dt > 0.25f) {
            previousHealth = health;
            return;
        }

        if (!settings.enabled || health <= 0.f) {
            previousHealth = health;
            opacity = pressure = quiet = idleStress = pulse = nextPulse = scanWait = 0.f;
            resetEpisode();
            seen.clear();
            return;
        }

        if (previousHealth > 0.f && previousHealth > health) {
            const float damage = previousHealth - health;
            pressure = std::min(1.f, pressure + settings.damageGain +
                                damage * settings.damagePerPoint);
            quiet = settings.damageHold;
        }
        previousHealth = health;

        quiet = std::max(0.f, quiet - dt);
        if (quiet <= 0.f)
            pressure = std::max(0.f, pressure - dt * settings.pressureDecay);

        const float healthRange = std::max(1.f, settings.lowHealthStart -
                                             settings.lowHealthCritical);
        const float low = std::clamp((settings.lowHealthStart - health) /
                                     healthRange, 0.f, 1.f);

        scanWait -= dt;
        if (scanWait <= 0.f) {
            scanWait = 0.1f;
            scanKills(ped);
        }

        idleStress = std::min(1.f, idleStress + dt / settings.stressTimeToMax);
        nextPulse -= dt;
        tickEpisode(dt);

        const float target = std::max(idleStress * 0.45f + pulse * 0.25f,
                               std::max(low * 0.65f, pressure));
        const float rate = target > opacity ? 2.f : 0.8f;
        opacity += std::clamp(target - opacity, -rate * dt, rate * dt);
        opacity = std::clamp(opacity, 0.f, 1.f);
    };

    Events::drawHudEvent += []() {
        if (!active || !settings.enabled || !settings.visuals) return;
        if (opacity > 0.f && settings.visualStrength > 0.f) {
            const float amount = opacity * settings.visualStrength;
            wash(amount);
            vignette(amount);
        }
        if (episode >= 0) episodeVisual();
    };
}

ON_MOD_UNLOAD() {
    resetEpisode();
}
