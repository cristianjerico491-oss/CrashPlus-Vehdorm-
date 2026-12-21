// CrashPlus v0.6 - plugin AML untuk GTA SA Android
// Memperkuat damage kendaraan lewat sistem damage bawaan GTA SA.
// Catat impulse native khusus pasangan kendaraan tanpa mengubah collision.
// Pengaturan bisa diubah tanpa build ulang lewat file crashplus_cfg.txt:
//   damage=4.0 log=1
// STATUS: BELUM DIUJI.

#include <mod/amlmod.h>
#include <mod/logger.h>
#include <mod/config.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdint.h>
#include <time.h>

MYMODCFG(net.user.crashplus, CrashPlus, 0.6, Kamu)

#define LOG_FILE  "/sdcard/Android_unprotected/data/com.rockstargames.gtasa/configs/crashplus_log.txt"
#define CFG_FILE  "/sdcard/Android_unprotected/data/com.rockstargames.gtasa/configs/crashplus_cfg.txt"
#define MAX_LOG            250
#define MAX_COLLISION_LOG  60
// CEntity::m_info is at 0x36; its low three bits store nType.
#define ENTITY_INFO_OFFSET 0x36
#define ENTITY_TYPE_MASK   0x07
#define ENTITY_TYPE_VEHICLE 2

static void* hGTASA = nullptr;

static float cfgDamage = 4.0f;
static int   cfgLog   = 1;
static int   logCount = 0;
static int   collisionLogCount = 0;
static time_t lastCfgRead = 0;

static void Log(const char* fmt, ...)
{
    FILE* f = fopen(LOG_FILE, "a");
    if (!f) return;
    va_list ap; va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

static bool Field(const char* line, const char* key, char* out, size_t n)
{
    const char* p = strstr(line, key);
    if (!p) return false;
    p += strlen(key);
    size_t i = 0;
    while (*p && *p != ' ' && *p != '\n' && *p != '\r' && i < n - 1) out[i++] = *p++;
    out[i] = 0;
    return i > 0;
}

static bool IsVehicleEntity(const void* entity)
{
    if (!entity) return false;

    uint8_t entityInfo = 0;
    memcpy(&entityInfo, (const void*)((uintptr_t)entity + ENTITY_INFO_OFFSET), sizeof(entityInfo));
    return (entityInfo & ENTITY_TYPE_MASK) == ENTITY_TYPE_VEHICLE;
}

static void ReloadCfg()
{
    time_t now = time(nullptr);
    if (now == lastCfgRead) return;
    lastCfgRead = now;

    FILE* f = fopen(CFG_FILE, "r");
    if (!f) return;
    char line[200] = {0};
    fgets(line, sizeof(line), f);
    fclose(f);

    char b[24] = {0};
    if (Field(line, "damage=", b, sizeof(b)))
    {
        float damage = (float)atof(b);
        if (damage >= 1.0f && damage <= 12.0f) cfgDamage = damage;
    }
    if (Field(line, "log=",   b, sizeof(b))) cfgLog   = atoi(b);
}

// CDamageManager::ApplyDamage(CAutomobile*, tComponent, float impact, float damageMultiplier)
DECL_HOOKb(ApplyDamageHook, void* self, void* veh, int comp, float impact, float damageMultiplier)
{
    ReloadCfg();

    float scaledImpact = impact;
    if (impact > 0.0f) scaledImpact *= cfgDamage;

    bool applied = ApplyDamageHook(self, veh, comp, scaledImpact, damageMultiplier);

    if (cfgLog && logCount < MAX_LOG)
    {
        logCount++;
        Log("ApplyDamage: komponen=%d impact=%.2f damageMultiplier=%.2f pengali=%.2f -> %.2f result=%s",
            comp, impact, damageMultiplier, cfgDamage, scaledImpact, applied ? "applied" : "rejected");
    }

    return applied;
}

// CPhysical::ApplyCollision(CPhysical*, CColPoint&, float&, float&)
DECL_HOOKb(ApplyCollisionPairHook, void* self, void* other, void* colPoint, float* impulseA, float* impulseB)
{
    float inputA = *impulseA;
    float inputB = *impulseB;
    bool applied = ApplyCollisionPairHook(self, other, colPoint, impulseA, impulseB);

    if (cfgLog && collisionLogCount < MAX_COLLISION_LOG &&
        IsVehicleEntity(self) && IsVehicleEntity(other))
    {
        collisionLogCount++;
        Log("VehicleCollisionPair: input=(%.3f,%.3f) output=(%.3f,%.3f) result=%s",
            inputA, inputB, *impulseA, *impulseB, applied ? "applied" : "ignored");
    }

    return applied;
}

extern "C" void OnModLoad()
{
    logger->SetTag("CrashPlus");

    hGTASA = aml->GetLibHandle("libGTASA.so");
    if (!hGTASA) { logger->Error("libGTASA.so tidak ditemukan"); return; }

    uintptr_t aApply = aml->GetSym(hGTASA,
        "_ZN14CDamageManager11ApplyDamageEP11CAutomobile10tComponentff");
    if (!aApply) { Log("ApplyDamage tidak ketemu"); return; }

    HOOK(ApplyDamageHook, aApply);

    uintptr_t aCollisionPair = aml->GetSym(hGTASA,
        "_ZN9CPhysical14ApplyCollisionEPS_R9CColPointRfS3_");
    if (aCollisionPair)
        HOOK(ApplyCollisionPairHook, aCollisionPair);
    else
        Log("CPhysical::ApplyCollision(CPhysical*, CColPoint&, float&, float&) tidak ditemukan");

    ReloadCfg();
    Log("CrashPlus v0.6 aktif (damage=%.2f, vehicle collision diagnostic=%s)",
        cfgDamage, aCollisionPair ? "on" : "off");
}
