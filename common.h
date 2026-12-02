// Shared helpers for the car_boost and dynamic_shake AML plugins (GTA SA Android arm64, v2.10).
#pragma once
#include <mod/amlmod.h>
#include <mod/logger.h>
#include <time.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <initializer_list>

#define GAME_DATA "/sdcard/Android/data/com.rockstargames.gtasa"

struct CVector { float x, y, z; };   // 3 floats = HFA on AArch64 (passed/returned in s0-s2)

// CPhysical::m_vecMoveSpeed offset (read from CPhysical::GetSpeed in 2.10 arm64)
static const int MOVE_SPEED_OFF = 0x68;

static const char* g_name = "plugin";   // set by each plugin: used for log + ini file names

static void FLog(const char* fmt, ...)
{
    char msg[300];
    va_list ap; va_start(ap, fmt); vsnprintf(msg, sizeof msg, fmt, ap); va_end(ap);
    logger->Info("%s", msg);
    char p[256];
    const char* dirs[] = { GAME_DATA "/files/", "/storage/emulated/0/Android/data/com.rockstargames.gtasa/files/", GAME_DATA "/mods/" };
    for (auto d : dirs) {
        snprintf(p, sizeof p, "%s%s.log", d, g_name);
        FILE* f = fopen(p, "a"); if (f) { fprintf(f, "%s\n", msg); fclose(f); return; }
    }
}

// Reads <mods folder>/<name>.ini; calls cb(key, value) for every key=value line.
template <class F> static void LoadIni(F cb)
{
    char p[256];
    const char* dirs[] = { GAME_DATA "/mods/", GAME_DATA "/files/mods/" };
    for (auto d : dirs) {
        snprintf(p, sizeof p, "%s%s.ini", d, g_name);
        FILE* f = fopen(p, "r"); if (!f) continue;
        char line[128];
        while (fgets(line, sizeof line, f)) {
            char* eq = strchr(line, '='); if (!eq || line[0] == '#') continue;
            *eq = 0; cb(line, (float)atof(eq + 1));
        }
        fclose(f); FLog("ini loaded: %s", p); return;
    }
}

static uintptr_t Sym(void* h, const char* name)
{
    uintptr_t a = aml->GetSym(h, name);
    FLog(a ? "sym ok  : %s" : "sym MISSING: %s", name);
    return a;
}

static uint64_t NowMs() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000ull + t.tv_nsec / 1000000; }

// One-time sanity check of MOVE_SPEED_OFF against the game's own CPhysical::GetSpeed.
// Returns: 1 = verified, 0 = FAILED (never write), -1 = car too slow to judge yet.
typedef CVector (*GetSpeed_t)(void* physical, CVector point);
static int VerifySpeedOffset(GetSpeed_t getSpeed, void* veh)
{
    const float* mv = (const float*)((uintptr_t)veh + MOVE_SPEED_OFF);
    if (mv[0]*mv[0] + mv[1]*mv[1] + mv[2]*mv[2] < 0.01f) return -1;
    CVector v = getSpeed(veh, CVector{0, 0, 0});
    bool ok = fabsf(v.x-mv[0]) < 0.05f && fabsf(v.y-mv[1]) < 0.05f && fabsf(v.z-mv[2]) < 0.05f;
    FLog("move-speed offset 0x%x %s", MOVE_SPEED_OFF, ok ? "verified" : "FAILED check, plugin disabled");
    return ok ? 1 : 0;
}
