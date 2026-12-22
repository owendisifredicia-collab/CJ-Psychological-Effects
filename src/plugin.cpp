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
#include <cstdint>
#include <vector>
#include "cues.hpp"

MYMODCFG(net.cj.psychologicaleffects, CJ Psychological Effects, 0.6, CJFX)

namespace {
struct Settings {
    bool enabled = true;
    bool visuals = true;
    bool audio = true;
    bool screenBands = true;
    bool abstractFaces = true;
    float stressTimeToMax = 105.f;
    float killRelief = 0.60f;
    float killReliefMultiplier = 1.7f;
    float whisperChancePercent = 75.f;
    float whisperVolume = 1.85f;
    float damageGain = 0.22f;
    float damagePerPoint = 0.018f;
    float stressFromDamage = 0.0035f;
    float damageHold = 4.f;
    float pressureDecay = 0.25f;
    float hallucinationThreshold = 0.22f;
    float lowHealthStart = 40.f;
    float lowHealthCritical = 10.f;
    float visualStrength = 1.25f;
    float vignetteStrength = 1.35f;
    float cooldownMin = 8.f;
    float cooldownMax = 22.f;
    float episodeDuration = 2.2f;
} settings;

float readFloat(const char* key, float fallback, float low, float high) {
    const float value = cfg->GetFloat(key, fallback, "PsychologicalEffects");
    if (!std::isfinite(value)) return fallback;
    return std::clamp(value, low, high);
}

void loadSettings() {
    settings.enabled = cfg->GetBool("Enabled", true, "General");
    settings.visuals = cfg->GetBool("VisualEffects", true, "General");
    settings.audio = cfg->GetBool("AudioEffects", true, "General");
    settings.screenBands = cfg->GetBool("ScreenInterference", true, "Visuals");
    settings.abstractFaces = cfg->GetBool(
        "AbstractFaces", cfg->GetBool("ShadowFigure", true, "Visuals"), "Visuals");
    settings.stressTimeToMax = readFloat("StressTimeToMaxSeconds", 105.f, 30.f, 3600.f);
    settings.killRelief = readFloat("KillRelief", 0.60f, 0.05f, 1.f);
    settings.killReliefMultiplier = readFloat("KillReliefMultiplier", 1.7f, 1.f, 3.f);
    settings.whisperChancePercent = readFloat("WhisperChancePercent", 75.f, 0.f, 100.f);
    settings.whisperVolume = readFloat("WhisperVolume", 1.85f, 0.5f, 2.5f);
    settings.damageGain = readFloat("DamagePressureGain", 0.22f, 0.f, 1.f);
    settings.damagePerPoint = readFloat("DamagePressurePerHealthPoint", 0.018f, 0.f, 0.1f);
    settings.stressFromDamage = readFloat("StressFromDamagePerHealthPoint", 0.0035f, 0.f, 0.02f);
    settings.damageHold = readFloat("DamageHoldSeconds", 4.f, 0.f, 20.f);
    settings.pressureDecay = readFloat("DamagePressureDecayPerSecond", 0.25f, 0.01f, 2.f);
    settings.hallucinationThreshold = readFloat("HallucinationStressThreshold", 0.22f, 0.05f, 1.f);
    settings.lowHealthStart = readFloat("LowHealthStart", 40.f, 5.f, 100.f);
    settings.lowHealthCritical = readFloat("LowHealthCritical", 10.f, 1.f, 99.f);
    if (settings.lowHealthCritical >= settings.lowHealthStart)
        settings.lowHealthCritical = std::max(1.f, settings.lowHealthStart * 0.35f);
    settings.visualStrength = readFloat("VisualStrength", 1.25f, 0.f, 2.f);
    settings.vignetteStrength = readFloat("VignetteStrength", 1.35f, 0.f, 2.f);
    settings.cooldownMin = readFloat("EpisodeCooldownMinSeconds", 8.f, 3.f, 120.f);
    settings.cooldownMax = readFloat("EpisodeCooldownMaxSeconds", 22.f, 3.f, 180.f);
    if (settings.cooldownMax < settings.cooldownMin)
        settings.cooldownMax = settings.cooldownMin;
    settings.episodeDuration = readFloat("EpisodeDurationSeconds", 2.2f, 0.5f, 8.f);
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

struct DrivenVehicle {
    int ref = -1;
    unsigned expiresAt = 0;
};
std::vector<DrivenVehicle> recentDrivenVehicles;
constexpr unsigned kVehicleKillAttributionMs = 5000u;

void resetEpisode() {
    episode = -1;
    episodeLeft = 0.f;
    cues.stop();
}

void calmAfterKill() {
    // Multiplier makes older INI files with KillRelief=0.60 benefit as well.
    const float relief = std::clamp(settings.killRelief * settings.killReliefMultiplier,
                                    0.f, 1.f);
    idleStress = std::max(0.f, idleStress - relief);
    pressure = 0.f;
    quiet = 0.f;
    pulse = 0.f;
    opacity = 0.f;
    resetEpisode();
    nextPulse = 3.f;
}

void rememberPlayerVehicle(CPlayerPed* player, unsigned now) {
    auto* pool = CPools::ms_pVehiclePool;
    if (!pool || !pool->m_pObjects || !pool->m_byteMap ||
        pool->m_nSize <= 0 || pool->m_nSize > 8192) return;

    CVehicle* vehicle = player ? player->m_pVehicle : nullptr;
    if (!vehicle || vehicle->m_pDriver != player || !pool->IsObjectValid(vehicle))
        return;

    const int ref = pool->GetRef(vehicle);
    for (auto& entry : recentDrivenVehicles) {
        if (entry.ref == ref) {
            entry.expiresAt = now + kVehicleKillAttributionMs;
            return;
        }
    }
    recentDrivenVehicles.push_back(DrivenVehicle{ref, now + kVehicleKillAttributionMs});
}

bool wasKilledByPlayerOrRecentVehicle(CPed* victim, CPlayerPed* player, unsigned now) {
    if (victim->m_pLastEntityDamage == reinterpret_cast<CEntity*>(player))
        return true;

    recentDrivenVehicles.erase(
        std::remove_if(recentDrivenVehicles.begin(), recentDrivenVehicles.end(),
            [now](const DrivenVehicle& entry) {
                return static_cast<int32_t>(entry.expiresAt - now) <= 0;
            }),
        recentDrivenVehicles.end());

    auto* pool = CPools::ms_pVehiclePool;
    if (!pool || !pool->m_pObjects || !pool->m_byteMap) return false;
    for (const auto& entry : recentDrivenVehicles) {
        auto* vehicle = pool->GetAtRef(entry.ref);
        if (!vehicle) continue;
        if (victim->m_pLastEntityDamage == reinterpret_cast<CEntity*>(vehicle) ||
            victim->m_pAccidentVehicle == vehicle)
            return true;
    }
    return false;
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

    const unsigned now = CTimer::GetTimeMS();
    rememberPlayerVehicle(player, now);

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
            wasKilledByPlayerOrRecentVehicle(npc, player, now)) {
            calmAfterKill();
        }
        slot = Seen{id, hp};
    }
}

void drawFaceQuad(float x1, float y1, float x2, float y2,
                  float x3, float y3, float x4, float y4,
                  const CRGBA& color) {
    CSprite2d::DrawAnyRect(x1, y1, x2, y2, x3, y3, x4, y4,
                           color, color, color, color);
}

void drawAbstractFace(float x, float y, float width, float height,
                      float strength, unsigned variant) {
    if (!settings.abstractFaces || width <= 0.f || height <= 0.f || strength <= 0.f)
        return;

    const unsigned char alpha = static_cast<unsigned char>(
        std::clamp(74.f + 48.f * strength, 42.f, 172.f));
    const unsigned char rimAlpha = static_cast<unsigned char>(alpha * 0.30f);
    const unsigned char eyeAlpha = static_cast<unsigned char>(
        std::clamp(92.f + 40.f * strength, 70.f, 185.f));

    const CRGBA rim(111, 99, 129, rimAlpha);
    const CRGBA face(5, 6, 14, alpha);
    const CRGBA shadow(1, 1, 5, alpha);
    const CRGBA eye(190, 184, 202, eyeAlpha);
    const CRGBA iris(105, 85, 127, eyeAlpha);
    const CRGBA mouth(24, 5, 22, alpha);
    const CRGBA lip(142, 105, 137, static_cast<unsigned char>(eyeAlpha * 0.62f));

    // Uneven horizontal bands create a warped mask without external textures.
    constexpr float widths[9] = {
        0.34f, 0.60f, 0.82f, 0.96f, 1.00f, 0.94f, 0.82f, 0.61f, 0.35f
    };
    constexpr float offsets[9] = {
        0.00f, 0.025f, -0.025f, 0.018f, -0.012f,
        0.028f, -0.032f, 0.018f, -0.015f
    };

    const float stripHeight = height / 9.f;
    for (int i = 0; i < 9; ++i) {
        const float centerX = x + width * (0.5f + offsets[i]);
        const float y0 = y + stripHeight * i;
        const float y1 = y + stripHeight * (i + 1) + 1.f;
        const float bandWidth = width * widths[i];
        const float haloWidth = bandWidth + width * 0.075f;
        CSprite2d::DrawRect(
            CRect(centerX - haloWidth * 0.5f, y0 - 1.f,
                  centerX + haloWidth * 0.5f, y1 + 1.f), rim);
        CSprite2d::DrawRect(
            CRect(centerX - bandWidth * 0.5f, y0,
                  centerX + bandWidth * 0.5f, y1), face);
    }

    // Eye sockets are deliberately mismatched and slightly skewed.
    const float eyeY = y + height * (variant == 1u ? 0.34f : 0.31f);
    const float leftEyeX = x + width * (variant == 2u ? 0.22f : 0.25f);
    const float rightEyeX = x + width * (variant == 1u ? 0.70f : 0.66f);
    const float eyeW = width * (variant == 3u ? 0.23f : 0.19f);
    const float eyeH = height * (variant == 1u ? 0.055f : 0.043f);

    drawFaceQuad(leftEyeX, eyeY + eyeH * 0.35f,
                 leftEyeX + eyeW, eyeY,
                 leftEyeX + eyeW * 0.93f, eyeY + eyeH,
                 leftEyeX - eyeW * 0.05f, eyeY + eyeH * 1.2f, eye);
    drawFaceQuad(rightEyeX - eyeW * 0.08f, eyeY,
                 rightEyeX + eyeW, eyeY + eyeH * 0.18f,
                 rightEyeX + eyeW * 0.92f, eyeY + eyeH * 1.2f,
                 rightEyeX, eyeY + eyeH * 0.9f, eye);

    const float pupilSize = width * 0.048f;
    const float pupilY = eyeY + eyeH * 0.22f;
    CSprite2d::DrawRect(
        CRect(leftEyeX + eyeW * 0.45f, pupilY,
              leftEyeX + eyeW * 0.45f + pupilSize, pupilY + eyeH * 0.62f), shadow);
    CSprite2d::DrawRect(
        CRect(rightEyeX + eyeW * 0.34f, pupilY + eyeH * 0.12f,
              rightEyeX + eyeW * 0.34f + pupilSize * 0.8f,
              pupilY + eyeH * 0.72f), iris);

    // A fractured bridge and hollow mouth make each face read at a glance.
    drawFaceQuad(x + width * 0.48f, y + height * 0.39f,
                 x + width * 0.57f, y + height * 0.42f,
                 x + width * 0.53f, y + height * 0.56f,
                 x + width * 0.44f, y + height * 0.53f, rim);
    drawFaceQuad(x + width * 0.31f, y + height * 0.66f,
                 x + width * 0.67f, y + height * 0.63f,
                 x + width * 0.62f, y + height * 0.78f,
                 x + width * 0.35f, y + height * 0.76f, mouth);
    drawFaceQuad(x + width * 0.36f, y + height * 0.75f,
                 x + width * 0.62f, y + height * 0.77f,
                 x + width * 0.60f, y + height * 0.80f,
                 x + width * 0.38f, y + height * 0.79f, lip);

    // Some masks carry an extra eye or a broken facial seam.
    if ((variant & 1u) != 0u) {
        drawFaceQuad(x + width * 0.44f, y + height * 0.12f,
                     x + width * 0.57f, y + height * 0.10f,
                     x + width * 0.59f, y + height * 0.17f,
                     x + width * 0.43f, y + height * 0.18f, eye);
    } else {
        drawFaceQuad(x + width * 0.77f, y + height * 0.43f,
                     x + width * 0.83f, y + height * 0.46f,
                     x + width * 0.74f, y + height * 0.57f,
                     x + width * 0.70f, y + height * 0.52f, rim);
    }
}

void drawAbstractFaces(float strength, float flicker) {
    if (!settings.abstractFaces) return;

    const float w = RsGlobal.maximumWidth;
    const float h = RsGlobal.maximumHeight;
    if (w <= 0.f || h <= 0.f) return;

    const float stress = std::clamp(idleStress, 0.f, 1.f);
    const int count = stress > 0.84f ? 4 : (stress > 0.62f ? 3 :
                       (stress > 0.40f ? 2 : 1));
    const float faceW = w * 0.13f;
    const float faceH = h * 0.22f;
    const unsigned now = CTimer::GetTimeMS();
    unsigned random = episodeSeed ^ 0xA53C9E17u;

    // Keep apparitions near the edges so they disturb the view without hiding play.
    constexpr float positions[5][2] = {
        {0.025f, 0.25f}, {0.845f, 0.28f}, {0.425f, 0.055f},
        {0.145f, 0.72f}, {0.755f, 0.72f}
    };

    for (int i = 0; i < count; ++i) {
        random = random * 1664525u + 1013904223u;
        const unsigned slot = (static_cast<unsigned>(i) + episodeSeed % 5u) % 5u;
        const float jitterX =
            (static_cast<float>((random >> 8) % 1000u) / 999.f - 0.5f) * w * 0.025f;
        random = random * 1664525u + 1013904223u;
        const float jitterY =
            (static_cast<float>((random >> 8) % 1000u) / 999.f - 0.5f) * h * 0.035f;
        random = random * 1664525u + 1013904223u;

        const float phase = static_cast<float>(now) * 0.0045f + i * 1.73f;
        const float driftX = std::sin(phase) * w * 0.006f;
        const float driftY = std::cos(phase * 0.83f) * h * 0.008f;
        const float scale = 0.88f +
            static_cast<float>((random >> 16) % 240u) / 1000.f;
        const float faceStrength = strength * (0.42f + stress * 0.58f) *
            flicker * (0.76f + 0.24f * std::fabs(std::sin(phase * 1.7f)));
        const float x = std::clamp(w * positions[slot][0] + jitterX + driftX,
                                   0.f, w - faceW * scale);
        const float y = std::clamp(h * positions[slot][1] + jitterY + driftY,
                                   0.f, h - faceH * scale);
        drawAbstractFace(x, y, faceW * scale, faceH * scale,
                         faceStrength, (random >> 20) & 3u);
    }
}

void episodeVisual() {
    if (!settings.visuals || settings.visualStrength <= 0.f) return;
    const float w = RsGlobal.maximumWidth;
    const float h = RsGlobal.maximumHeight;
    if (w <= 0.f || h <= 0.f) return;

    const float strength = std::clamp(settings.visualStrength, 0.f, 2.f);
    const float flicker = 0.48f + 0.52f * std::fabs(std::sin(episodeLeft * 13.f));
    unsigned random = episodeSeed ^ 0x9E3779B9u;

    // Faces appear during every stress episode; higher stress adds more masks.
    drawAbstractFaces(strength, flicker);

    if ((episode == 0 || episode == 9) && settings.screenBands) {
        const int bars = episode == 9 ? 9 : 5;
        for (int i = 0; i < bars; ++i) {
            random = random * 1664525u + 1013904223u;
            const float y = h * (0.08f +
                (static_cast<float>((random >> 8) % 820u) / 1000.f) * 0.84f);
            random = random * 1664525u + 1013904223u;
            const float barH = h * (0.003f +
                static_cast<float>((random >> 8) % 22u) / 10000.f);
            const unsigned char a = static_cast<unsigned char>(
                std::clamp((episode == 9 ? 95.f : 62.f) * strength * flicker,
                           0.f, 190.f));
            const CRGBA dark(3, 4, 8, a);
            const CRGBA clear(3, 4, 8, 0);
            CSprite2d::DrawRect(CRect(0.f, y, w, y + barH),
                                clear, dark, clear, dark);
        }
    } else if (episode == 2) {
        const unsigned char a = static_cast<unsigned char>(
            std::clamp(22.f * strength * flicker, 0.f, 65.f));
        const CRGBA cold(18, 22, 30, a);
        CSprite2d::DrawRect(CRect(0.f, 0.f, w, h), cold, cold, cold, cold);
    }
}

void wash(float strength) {
    const float w = RsGlobal.maximumWidth;
    const float h = RsGlobal.maximumHeight;
    if (w <= 0.f || h <= 0.f || strength <= 0.f) return;
    const unsigned char alpha =
        static_cast<unsigned char>(std::clamp(22.f * strength, 0.f, 45.f));
    const CRGBA cold(92, 99, 112, alpha);
    CSprite2d::DrawRect(CRect(0.f, 0.f, w, h), cold, cold, cold, cold);
}

// Layered edge gradients approximate a soft radial/tunnel-vision vignette.
// Overlapping horizontal and vertical bands make the corners darker than the edges.
void vignette(float strength, float beat) {
    const float w = RsGlobal.maximumWidth;
    const float h = RsGlobal.maximumHeight;
    if (w <= 0.f || h <= 0.f || strength <= 0.f) return;

    const int layers = 10;
    const float maxAlpha = std::clamp(
        (112.f * strength + 12.f * beat * strength) * settings.vignetteStrength,
        0.f, 224.f);
    const float edgeW = w * 0.25f;
    const float edgeH = h * 0.29f;

    for (int i = 0; i < layers; ++i) {
        const float t0 = static_cast<float>(i) / layers;
        const float t1 = static_cast<float>(i + 1) / layers;
        const float a0 = maxAlpha * std::pow(1.f - t0, 1.55f);
        const float a1 = maxAlpha * std::pow(1.f - t1, 1.55f);
        const CRGBA outer(0, 1, 7, static_cast<unsigned char>(a0));
        const CRGBA inner(0, 1, 7, static_cast<unsigned char>(a1));

        const float top0 = edgeH * t0;
        const float top1 = edgeH * t1;
        CSprite2d::DrawRect(CRect(0.f, top0, w, top1),
                            outer, outer, inner, inner);

        const float bottom0 = h - edgeH * t1;
        const float bottom1 = h - edgeH * t0;
        CSprite2d::DrawRect(CRect(0.f, bottom0, w, bottom1),
                            inner, inner, outer, outer);

        const float left0 = edgeW * t0;
        const float left1 = edgeW * t1;
        CSprite2d::DrawRect(CRect(left0, 0.f, left1, h),
                            outer, inner, outer, inner);

        const float right0 = w - edgeW * t1;
        const float right1 = w - edgeW * t0;
        CSprite2d::DrawRect(CRect(right0, 0.f, right1, h),
                            inner, outer, inner, outer);
    }
}

void tickEpisode(float dt) {
    if (episode >= 0) {
        episodeLeft -= dt;
        // Let the short audio cue finish naturally; kills/death still stop it immediately.
        if (episodeLeft <= 0.f) {
            episode = -1;
            episodeLeft = 0.f;
        }
    }
    if (episode >= 0 || idleStress < settings.hallucinationThreshold || nextPulse > 0.f)
        return;

    episodeSeed = episodeSeed * 1664525u + 1013904223u;
    const unsigned count = idleStress > 0.65f ? 10u : (idleStress > 0.36f ? 8u : 6u);
    episode = static_cast<int>((episodeSeed >> 16) % count);
    episodeLeft = settings.episodeDuration;

    if (settings.audio) {
        const unsigned roll = (episodeSeed >> 4) % 1000u;
        const unsigned whisperChance = static_cast<unsigned>(
            std::clamp(settings.whisperChancePercent, 0.f, 100.f) * 10.f);
        int cueKind = 0;
        float cueVolume = settings.whisperVolume;
        if (roll >= whisperChance) {
            // Keep the nonverbal ambience varied, but make whispers the dominant cue.
            cueKind = 1 + static_cast<int>((episodeSeed >> 18) % 5u);
            cueVolume = 1.25f;
        }
        cues.cue(cueKind, cueVolume);
    }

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
            recentDrivenVehicles.clear();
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
            recentDrivenVehicles.clear();
            return;
        }

        if (previousHealth > 0.f && previousHealth > health) {
            const float damage = previousHealth - health;
            pressure = std::min(1.f, pressure + settings.damageGain +
                                damage * settings.damagePerPoint);
            idleStress = std::min(1.f, idleStress + damage * settings.stressFromDamage);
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
        nextPulse = std::max(0.f, nextPulse - dt);
        pulse = std::max(0.f, pulse - dt * 0.20f);
        tickEpisode(dt);

        const float target = std::clamp(
            idleStress * 0.70f + pressure * 0.72f + low * 0.52f + pulse * 0.22f,
            0.f, 1.f);
        const float rate = target > opacity ? 2.6f : 0.55f;
        opacity += std::clamp(target - opacity, -rate * dt, rate * dt);
        opacity = std::clamp(opacity, 0.f, 1.f);
    };

    Events::drawHudEvent += []() {
        if (!active || !settings.enabled || !settings.visuals) return;
        if (opacity > 0.f && settings.visualStrength > 0.f) {
            const float amount = opacity * settings.visualStrength;
            const float beat = 0.5f + 0.5f *
                std::sin(static_cast<float>(CTimer::GetTimeMS()) * 0.0085f);
            wash(amount);
            vignette(amount, beat);
        }
        if (episode >= 0) episodeVisual();
    };
}

ON_MOD_UNLOAD() {
    resetEpisode();
}
