#include <mod/amlmod.h>
#include <android/log.h>
#include <mod/config.h>
#include <aml-psdk/game_sa/Events.h>
#include <aml-psdk/game_sa/base/Timer.h>
#include <aml-psdk/game_sa/engine/RsGlobal.h>
#include <aml-psdk/game_sa/engine/Sprite2d.h>
#include <aml-psdk/renderware/RwImage.h>
#include <aml-psdk/renderware/RwRaster.h>
#include <aml-psdk/renderware/RwTexture.h>
#include <aml-psdk/game_sa/entity/PlayerPed.h>
#include <aml-psdk/game_sa/other/Pools.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <zlib.h>
#include <cstdio>
#include <cstdarg>
#include <dlfcn.h>
#include <string>
#include <unistd.h>
#include <vector>
#include "cues.hpp"
#include "face_asset.hpp"

MYMODCFG(net.cj.psychologicaleffects, CJ Psychological Effects, 1.0, CJFX)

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

CSprite2d faceOverlay;
bool faceOverlayReady = false;
unsigned faceOverlayRetryAt = 0;

void faceLog(const char* format, ...) {
    Dl_info info{};
    if (!dladdr(reinterpret_cast<void*>(&faceLog), &info) || !info.dli_fname) return;
    std::string path(info.dli_fname);
    const auto slash = path.find_last_of('/');
    if (slash == std::string::npos) return;
    path.resize(slash + 1);
    path += "cjfx_debug.log";
    FILE* file = std::fopen(path.c_str(), "a");
    if (!file) return;
    va_list args;
    va_start(args, format);
    std::vfprintf(file, format, args);
    va_end(args);
    std::fputc('\n', file);
    std::fclose(file);
}

int faceBase64Value(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

bool decodeFaceBase64(std::vector<uint8_t>& out) {
    out.clear();
    unsigned accumulator = 0;
    int bits = 0;
    for (const char* p = cjfx_embedded::kFaceRgbaDeflateB64; *p; ++p) {
        if (*p == '=') break;
        const int value = faceBase64Value(*p);
        if (value < 0) continue;
        accumulator = (accumulator << 6) | static_cast<unsigned>(value);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<uint8_t>((accumulator >> bits) & 0xffu));
        }
    }
    return !out.empty();
}

void loadFaceOverlay(unsigned now) {
    if (faceOverlayReady ||
        static_cast<int32_t>(now - faceOverlayRetryAt) < 0) return;
    faceOverlayRetryAt = now + 2000u;

    constexpr RwInt32 kWidth = static_cast<RwInt32>(cjfx_embedded::kFaceWidth);
    constexpr RwInt32 kHeight = static_cast<RwInt32>(cjfx_embedded::kFaceHeight);
    constexpr size_t kRowBytes = static_cast<size_t>(kWidth) * 4u;
    constexpr size_t kRawBytes = kRowBytes * static_cast<size_t>(kHeight);

    std::vector<uint8_t> compressed;
    if (!decodeFaceBase64(compressed)) {
        faceLog("Embedded photo face base64 decode failed");
        __android_log_print(ANDROID_LOG_ERROR, "CJFX",
            "Embedded photo face base64 decode failed");
        return;
    }

    RwImage* image = RwImageCreate(kWidth, kHeight, 32);
    if (!image || !RwImageAllocatePixels(image) || !image->cpPixels ||
        image->stride < static_cast<RwInt32>(kRowBytes)) {
        faceLog("Embedded photo face image allocation failed");
        __android_log_print(ANDROID_LOG_ERROR, "CJFX",
            "Embedded photo face image allocation failed");
        if (image) RwImageDestroy(image);
        return;
    }

    auto* decoded = static_cast<uint8_t*>(std::malloc(kRawBytes));
    if (!decoded) {
        faceLog("Embedded photo face pixel allocation failed");
        __android_log_print(ANDROID_LOG_ERROR, "CJFX",
            "Embedded photo face pixel allocation failed");
        RwImageDestroy(image);
        return;
    }

    uLongf decodedBytes = static_cast<uLongf>(kRawBytes);
    const int inflateStatus = uncompress(
        reinterpret_cast<Bytef*>(decoded), &decodedBytes,
        reinterpret_cast<const Bytef*>(compressed.data()),
        static_cast<uLong>(compressed.size()));
    if (inflateStatus != Z_OK || decodedBytes != kRawBytes) {
        faceLog("Embedded photo face inflate failed: status=%d bytes=%lu expected=%lu",
            inflateStatus, static_cast<unsigned long>(decodedBytes),
            static_cast<unsigned long>(kRawBytes));
        __android_log_print(ANDROID_LOG_ERROR, "CJFX",
            "Embedded photo face inflate failed: status=%d bytes=%lu expected=%lu",
            inflateStatus, static_cast<unsigned long>(decodedBytes),
            static_cast<unsigned long>(kRawBytes));
        std::free(decoded);
        RwImageDestroy(image);
        return;
    }

    for (RwInt32 y = 0; y < kHeight; ++y) {
        std::memcpy(image->cpPixels + y * image->stride,
                    decoded + static_cast<size_t>(y) * kRowBytes,
                    kRowBytes);
    }
    std::free(decoded);

    RwInt32 width = 0, height = 0, depth = 0, format = 0;
    if (!RwImageFindRasterFormat(image, rwRASTERTYPETEXTURE,
                                 &width, &height, &depth, &format) ||
        width <= 0 || height <= 0 || width > 1024 || height > 1024 ||
        depth <= 0) {
        faceLog("Embedded face raster format lookup failed");
        __android_log_print(ANDROID_LOG_ERROR, "CJFX",
            "Embedded face raster format lookup failed");
        RwImageDestroy(image);
        return;
    }

    RwRaster* raster = RwRasterCreate(
        width, height, depth, rwRASTERTYPETEXTURE | format);
    if (!raster) {
        faceLog("Embedded face raster creation failed");
        __android_log_print(ANDROID_LOG_ERROR, "CJFX",
            "Embedded face raster creation failed");
        RwImageDestroy(image);
        return;
    }
    if (!RwRasterSetFromImage(raster, image)) {
        faceLog("Embedded face raster upload failed");
        __android_log_print(ANDROID_LOG_ERROR, "CJFX",
            "Embedded face raster upload failed");
        RwRasterDestroy(raster);
        RwImageDestroy(image);
        return;
    }

    RwTexture* texture = RwTextureCreate(raster);
    RwImageDestroy(image);
    if (!texture) {
        faceLog("Embedded face texture creation failed");
        __android_log_print(ANDROID_LOG_ERROR, "CJFX",
            "Embedded face texture creation failed");
        RwRasterDestroy(raster);
        return;
    }

    RwTextureSetFilterMode(texture, rwFILTERLINEAR);
    RwTextureSetAddressing(texture, rwTEXTUREADDRESSCLAMP);
    faceOverlay.m_pTexture = texture;
    faceOverlayReady = true;
    faceLog("Embedded face texture created successfully: %dx%d", width, height);
    __android_log_print(ANDROID_LOG_INFO, "CJFX",
        "Embedded face texture created successfully: %dx%d", width, height);
}

void drawFaceOverlay(float flicker) {
    if (!settings.abstractFaces || !faceOverlayReady || !faceOverlay.m_pTexture)
        return;

    const float w = RsGlobal.maximumWidth;
    const float h = RsGlobal.maximumHeight;
    if (w <= 0.f || h <= 0.f) return;

    const float stress = std::clamp(idleStress, 0.f, 1.f);
    const unsigned char alpha = static_cast<unsigned char>(
        std::clamp((178.f + 65.f * stress) * flicker, 105.f, 245.f));
    const float aspect = static_cast<float>(cjfx_embedded::kFaceWidth) /
                         static_cast<float>(cjfx_embedded::kFaceHeight);
    if (!std::isfinite(aspect) || aspect <= 0.f) return;
    const float drawW = std::min(w * 0.98f, h * 0.98f * aspect);
    const float drawH = drawW / aspect;
    const float left = (w - drawW) * 0.5f;
    const float top = (h - drawH) * 0.5f;
    faceOverlay.Draw(left, top, drawW, drawH, CRGBA(255, 255, 255, alpha));
}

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

void episodeVisual() {
    if (!settings.visuals || settings.visualStrength <= 0.f) return;
    const float w = RsGlobal.maximumWidth;
    const float h = RsGlobal.maximumHeight;
    if (w <= 0.f || h <= 0.f) return;

    const float strength = std::clamp(settings.visualStrength, 0.f, 2.f);
    const float flicker = 0.48f + 0.52f * std::fabs(std::sin(episodeLeft * 13.f));
    unsigned random = episodeSeed ^ 0x9E3779B9u;

    // Draw the phototextured transparent faces over the center gameplay view.
    drawFaceOverlay(flicker);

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
        // Every hallucination episode uses the synthesized spoken "kill" cue.
        // There is no random silent roll and no radio-noise fallback.
        cues.cue(settings.whisperVolume);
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
        // Load/retry from gameProcessEvent after renderer initialization, never
        // from drawHudEvent. Failed embedded texture setup retries every two seconds.
        if (!faceOverlayReady) loadFaceOverlay(now);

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
    cues.shutdown();
    if (faceOverlay.m_pTexture) faceOverlay.Delete();
    faceOverlayReady = false;
    faceOverlayRetryAt = 0;
}
