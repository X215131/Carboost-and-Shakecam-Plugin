// Plugin 2/2: dynamic_shake  (port of gtasa.dynamic_shaking_effect.csa)
// Every frame while driving a non-train vehicle: 099C jiggle_camera 1, 100.0 ms, intensity = min(speed/24, 2.7)
#include "common.h"

MYMOD(net.shubham.dynamic_shake, GTASA Dynamic Shake, 1.0.0, Shubham)
NEEDGAME(com.rockstargames.gtasa)

static struct {
    float shakeDiv = 24.0f;   // script: intensity = speed / 24
    float shakeMax = 2.7f;    // script: clamp 2.7
} S;

typedef void* (*FindPlayerVehicle_t)(int, bool);
typedef void  (*AddShakeSimple_t)(void* cam, float time, int type, float intensity);   // CCamera::AddShakeSimple = opcode 099C

static FindPlayerVehicle_t FindPlayerVehicle;
static GetSpeed_t       GetSpeedFn;
static AddShakeSimple_t AddShakeSimpleFn;
static void*            pTheCamera;
static uintptr_t        trainVtbl;                  // &_ZTV6CTrain + 16
static int              g_speedState = -1;

static void Tick()
{
    if (!FindPlayerVehicle || !GetSpeedFn || !AddShakeSimpleFn || !pTheCamera) return;
    void* veh = FindPlayerVehicle(-1, false);
    if (!veh) return;
    if (g_speedState < 0) { g_speedState = VerifySpeedOffset(GetSpeedFn, veh); if (g_speedState < 0) return; }
    if (g_speedState == 0) return;
    if (trainVtbl && *(uintptr_t*)veh == trainVtbl) return;           // script: not driving_train

    const float* mv = (const float*)((uintptr_t)veh + MOVE_SPEED_OFF);
    float speed = sqrtf(mv[0]*mv[0] + mv[1]*mv[1] + mv[2]*mv[2]) * 50.0f;   // 02E3 (m/s)
    if (!(speed > 0.0f) || !isfinite(speed)) return;
    AddShakeSimpleFn(pTheCamera, 100.0f, 1, fminf(speed / S.shakeDiv, S.shakeMax));
}

static void (*Process_orig)();
static void Process_hook() { Process_orig(); Tick(); }

ON_MOD_PRELOAD() { g_name = "dynamic_shake"; logger->SetTag("DynamicShake"); FLog("preload: dynamic_shake loaded by AML"); }

ON_MOD_LOAD()
{
    g_name = "dynamic_shake";
    LoadIni([](const char* k, float v) {
        if (!strcmp(k, "shakeDiv")) S.shakeDiv = v;
        else if (!strcmp(k, "shakeMax")) S.shakeMax = v;
    });
    void* h = aml->GetLibHandle("libGTASA.so");
    if (!h) { FLog("libGTASA.so not found"); return; }
    FindPlayerVehicle = (FindPlayerVehicle_t)Sym(h, "_Z17FindPlayerVehicleib");
    GetSpeedFn        = (GetSpeed_t)Sym(h, "_ZN9CPhysical8GetSpeedE7CVector");
    AddShakeSimpleFn  = (AddShakeSimple_t)Sym(h, "_ZN7CCamera14AddShakeSimpleEfif");
    pTheCamera        = (void*)Sym(h, "TheCamera");
    uintptr_t t = Sym(h, "_ZTV6CTrain"); trainVtbl = t ? t + 16 : 0;

    // Hook a different function from car_boost (CGame::Process) so the two plugins never hook the same one.
    uintptr_t fn = Sym(h, "_ZN5CGame7ProcessEv");
    if (!fn) fn = Sym(h, "_ZN6CTimer6UpdateEv");
    if (!fn) { FLog("no per-frame hook point, plugin idle"); return; }
    aml->Hook((void*)fn, (void*)Process_hook, (void**)&Process_orig);
    FLog("loaded");
}
