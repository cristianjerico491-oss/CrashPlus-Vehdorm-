// CrashPlus v0.1 - plugin AML untuk GTA SA Android
// Tahap awal: memperkuat damage bawaan khusus Cheetah.
// Ini belum mengubah vertex mesh dan bukan simulasi Bullet Physics.
// Pengaturan bisa diubah tanpa build ulang lewat file crashplus_cfg.txt:
//   base=1.5 speed=1.0 max=6.0 log=1
//   pengali = base + speed * (kecepatan_kmh / 50), dibatasi max
// STATUS: BELUM DIUJI.

#include <mod/amlmod.h>
#include <mod/logger.h>
#include <mod/config.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdint.h>
#include <math.h>
#include <time.h>
#include <sys/mman.h>

MYMODCFG(net.user.crashplus, CrashPlus, 0.1, Kamu)

#define LOG_FILE  "/sdcard/Android_unprotected/data/com.rockstargames.gtasa/configs/crashplus_log.txt"
#define CFG_FILE  "/sdcard/Android_unprotected/data/com.rockstargames.gtasa/configs/crashplus_cfg.txt"
#define OFF_ENTITY_MODEL   0x22
#define OFF_VEH_MOVESPEED  0x44
#define MODEL_CHEETAH      415
#define MAX_LOG            250

static void* hGTASA = nullptr;

static float cfgBase  = 1.5f;
static float cfgSpeed = 1.0f;
static float cfgMax   = 6.0f;
static int   cfgLog   = 1;
static int   logCount = 0;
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

static bool Readable(uintptr_t p)
{
    if (!p) return false;
    unsigned char v = 0;
    const uintptr_t page = p & ~(uintptr_t)4095;
    return mincore((void*)page, 4096, &v) == 0;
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
    if (Field(line, "base=",  b, sizeof(b))) cfgBase  = (float)atof(b);
    if (Field(line, "speed=", b, sizeof(b))) cfgSpeed = (float)atof(b);
    if (Field(line, "max=",   b, sizeof(b))) cfgMax   = (float)atof(b);
    if (Field(line, "log=",   b, sizeof(b))) cfgLog   = atoi(b);

    if (!isfinite(cfgBase)) cfgBase = 1.5f;
    if (!isfinite(cfgSpeed)) cfgSpeed = 1.0f;
    if (!isfinite(cfgMax)) cfgMax = 6.0f;
    if (cfgBase < 1.0f) cfgBase = 1.0f;
    if (cfgBase > 6.0f) cfgBase = 6.0f;
    if (cfgSpeed < 0.0f) cfgSpeed = 0.0f;
    if (cfgSpeed > 4.0f) cfgSpeed = 4.0f;
    if (cfgMax < 1.0f) cfgMax = 1.0f;
    if (cfgMax > 12.0f) cfgMax = 12.0f;
    cfgLog = cfgLog != 0;
}

// CDamageManager::ApplyDamage(CAutomobile*, tComponent, float intensity, float dot)
DECL_HOOKv(ApplyDamageHook, void* self, void* veh, int comp, float intensity, float dot)
{
    ReloadCfg();

    if (!veh || !Readable((uintptr_t)veh + OFF_ENTITY_MODEL) ||
        *(uint16_t*)((uintptr_t)veh + OFF_ENTITY_MODEL) != MODEL_CHEETAH)
    {
        ApplyDamageHook(self, veh, comp, intensity, dot);
        return;
    }

    float kmh = 0.0f;
    if (Readable((uintptr_t)veh + OFF_VEH_MOVESPEED + 12))
    {
        float* mv = (float*)((uintptr_t)veh + OFF_VEH_MOVESPEED);
        kmh = sqrtf(mv[0]*mv[0] + mv[1]*mv[1] + mv[2]*mv[2]) * 180.0f;
        if (!(kmh >= 0.0f && kmh < 1000.0f)) kmh = 0.0f;
    }

    float mult = cfgBase + cfgSpeed * (kmh / 50.0f);
    if (mult > cfgMax) mult = cfgMax;
    if (mult < 1.0f)   mult = 1.0f;
    if (!isfinite(intensity)) intensity = 0.0f;

    if (cfgLog && logCount < MAX_LOG)
    {
        logCount++;
        Log("Cheetah ApplyDamage: komponen=%d intensitas=%.2f dot=%.2f kecepatan=%.0f km/h pengali=%.2f -> %.2f",
            comp, intensity, dot, kmh, mult, intensity * mult);
    }

    ApplyDamageHook(self, veh, comp, intensity * mult, dot);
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
    ReloadCfg();
    Log("CrashPlus v0.1 aktif (base=%.2f speed=%.2f max=%.2f)", cfgBase, cfgSpeed, cfgMax);
}
