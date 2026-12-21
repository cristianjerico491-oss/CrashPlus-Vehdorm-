// CrashPlus v0.4 - plugin AML untuk GTA SA Android
// Memperkuat damage kendaraan lewat sistem damage bawaan GTA SA.
// Intensitas damage positif dikalikan; catat hasil native untuk diagnosis.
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

MYMODCFG(net.user.crashplus, CrashPlus, 0.4, Kamu)

#define LOG_FILE  "/sdcard/Android_unprotected/data/com.rockstargames.gtasa/configs/crashplus_log.txt"
#define CFG_FILE  "/sdcard/Android_unprotected/data/com.rockstargames.gtasa/configs/crashplus_cfg.txt"
#define MAX_LOG            250

static void* hGTASA = nullptr;

static float cfgDamage = 4.0f;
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
    Log("CrashPlus v0.4 aktif (damage=%.2f)", cfgDamage);
}
