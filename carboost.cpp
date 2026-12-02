// Plugin 1/2: car_boost  (port of gtasa.carboost.csa)
// While the player is in a vehicle and the trigger is held, every 100 ms: speed *= 1.5
#include "common.h"

MYMOD(net.shubham.car_boost, GTASA Car Boost, 1.0.0, Shubham)
NEEDGAME(com.rockstargames.gtasa)

static struct {
    float boostMul     = 1.5f;   // script: v += v * 0.5
    int   boostPeriod  = 100;    // script: wait 100
    int   boostTrigger = 6;      // 1 horn, 2 always on, 3 handbrake, 4 nitro, 5 widget id, 6 red POWER button, 7 red POWER or horn
    int   boostWidget  = -1;
    bool  debug        = false;
} S;

typedef void* (*FindPlayerVehicle_t)(int, bool);
typedef void* (*GetPad_t)(int);
typedef int   (*PadHorn_t)(void*, bool);      // returns CTouchInterface::IsTouched() value, not a clean bool
typedef int   (*PadBtn_t)(void*);
typedef int   (*IsTouched_t)(int, void*, int);
typedef void  (*SetEnabled_t)(void*, bool);

static FindPlayerVehicle_t FindPlayerVehicle;
static GetSpeed_t   GetSpeedFn;
static GetPad_t     GetPadFn;
static PadHorn_t    PadHornFn;
static PadBtn_t     PadHandBrakeFn, PadNitroFn;
static IsTouched_t  IsTouchedFn;
static SetEnabled_t SetEnabledFn;
static void**       pWidgets;                        // CTouchInterface::m_pWidgets[190]
static const int    WIDGET_RED_POWER = 38;           // WIDGET_ARCADE_POWER_OFF (texture ArcadeButton_ExitDown)
static const int    NUM_WIDGETS = 190;
static bool         g_redShown;
static int          g_speedState = -1;               // -1 unknown, 0 failed, 1 verified
static uint64_t     g_lastBoost, g_lastDiag;

static void ShowRedButton(bool on)
{
    if (!pWidgets || !SetEnabledFn || g_redShown == on) return;
    void* w = pWidgets[WIDGET_RED_POWER]; if (!w) return;
    SetEnabledFn(w, on); g_redShown = on;
}
static void KeepRedButtonOn()      // re-asserted each frame; alpha byte at +0x58 must be non-zero or Draw() skips it
{
    if (!pWidgets || !SetEnabledFn) return;
    void* w = pWidgets[WIDGET_RED_POWER]; if (!w) return;
    SetEnabledFn(w, true); g_redShown = true;
    *(uint8_t*)((uintptr_t)w + 0x58) = 255;
}
static bool RedHeld() { return IsTouchedFn && IsTouchedFn(WIDGET_RED_POWER, nullptr, 0) != 0; }

static void Tick()
{
    if (!FindPlayerVehicle || !GetSpeedFn) return;
    const bool wantRed = S.boostTrigger == 6 || S.boostTrigger == 7;
    void* veh = FindPlayerVehicle(-1, false);
    if (!veh) { if (wantRed) ShowRedButton(false); return; }
    if (wantRed) KeepRedButtonOn();

    if (g_speedState < 0) { g_speedState = VerifySpeedOffset(GetSpeedFn, veh); if (g_speedState < 0) return; }
    if (g_speedState == 0) return;

    void* pad = GetPadFn ? GetPadFn(0) : nullptr;
    bool held = false;
    switch (S.boostTrigger) {
        case 1: held = pad && PadHornFn && PadHornFn(pad, false) != 0; break;
        case 2: held = true; break;
        case 3: held = pad && PadHandBrakeFn && (PadHandBrakeFn(pad) & 0xff) != 0; break;
        case 4: held = pad && PadNitroFn && (PadNitroFn(pad) & 0xff) != 0; break;
        case 5: held = IsTouchedFn && S.boostWidget >= 0 && S.boostWidget < NUM_WIDGETS && IsTouchedFn(S.boostWidget, nullptr, 0) != 0; break;
        case 6: held = RedHeld(); break;
        case 7: held = RedHeld() || (pad && PadHornFn && PadHornFn(pad, false) != 0); break;
    }

    uint64_t now = NowMs();
    if (S.debug && now - g_lastDiag > 3000) { g_lastDiag = now; FLog("in vehicle: trigger=%d held=%d", S.boostTrigger, (int)held); }

    float* mv = (float*)((uintptr_t)veh + MOVE_SPEED_OFF);
    if (held && now - g_lastBoost >= (uint64_t)S.boostPeriod) {
        g_lastBoost = now;
        mv[0] *= S.boostMul; mv[1] *= S.boostMul; mv[2] *= S.boostMul;
    }
}

static void (*Update_orig)();
static void Update_hook() { Update_orig(); Tick(); }

ON_MOD_PRELOAD() { g_name = "car_boost"; logger->SetTag("CarBoost"); FLog("preload: car_boost loaded by AML"); }

ON_MOD_LOAD()
{
    g_name = "car_boost";
    LoadIni([](const char* k, float v) {
        if (!strcmp(k, "boostMul")) S.boostMul = v;
        else if (!strcmp(k, "boostPeriod")) S.boostPeriod = (int)v;
        else if (!strcmp(k, "boostTrigger")) S.boostTrigger = (int)v;
        else if (!strcmp(k, "boostWidget")) S.boostWidget = (int)v;
        else if (!strcmp(k, "debug")) S.debug = v != 0;
    });
    void* h = aml->GetLibHandle("libGTASA.so");
    if (!h) { FLog("libGTASA.so not found"); return; }
    FindPlayerVehicle = (FindPlayerVehicle_t)Sym(h, "_Z17FindPlayerVehicleib");
    GetSpeedFn        = (GetSpeed_t)Sym(h, "_ZN9CPhysical8GetSpeedE7CVector");
    GetPadFn          = (GetPad_t)Sym(h, "_ZN4CPad6GetPadEi");
    PadHornFn         = (PadHorn_t)Sym(h, "_ZN4CPad7GetHornEb");
    PadHandBrakeFn    = (PadBtn_t)Sym(h, "_ZN4CPad12GetHandBrakeEv");
    PadNitroFn        = (PadBtn_t)Sym(h, "_ZN4CPad13GetNitroFiredEv");
    IsTouchedFn       = (IsTouched_t)Sym(h, "_ZN15CTouchInterface9IsTouchedENS_9WidgetIDsEP9CVector2Di");
    SetEnabledFn      = (SetEnabled_t)Sym(h, "_ZN7CWidget10SetEnabledEb");
    pWidgets          = (void**)Sym(h, "_ZN15CTouchInterface10m_pWidgetsE");

    uintptr_t upd = Sym(h, "_ZN6CTimer6UpdateEv");        // per-frame hook point (same one that was tested)
    if (!upd) { FLog("no per-frame hook point, plugin idle"); return; }
    aml->Hook((void*)upd, (void*)Update_hook, (void**)&Update_orig);
    FLog("loaded");
}
