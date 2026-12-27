// Mouse Trail for Windows — colorful trails behind the mouse cursor.
// Single-file Win32 + GDI+ app: tray icon, transparent click-through
// overlay across all monitors. No dependencies, no installer.
//
// Windows port of https://github.com/changymon/MouseTrail
// Original Windows code: Copyright (c) 2026 Reggie Chang, MIT.
// MouseTrail Gamer modifications: integrated game policy, settings UI, autorun.
// Source: https://github.com/changymon/MouseTrail-Windows
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <commdlg.h>
#include <vector>
#include <cmath>
#include <cstdlib>
#include <string>
#include <climits>
#include <cwchar>
#include <utility>
#include <tlhelp32.h>
#include "game_policy.h"
#include "updater.h"
using namespace Gdiplus;
// ---------------------------------------------------------------- settings
enum TrailStyle { STYLE_LINE = 0, STYLE_COMET = 1, STYLE_SPARKLES = 2, STARS, HALO, FROST, RIBBON };
enum ColorMode { COLOR_RAINBOW = 0, COLOR_SOLID = 1 };
struct Preset { const wchar_t* name; COLORREF color; };
static const Preset kPresets[] = {
    { L"Branco", RGB(255, 255, 255) },
    { L"Preto", RGB(0, 0, 0) },
    { L"Vermelho", RGB(255, 69, 58) },
    { L"Laranja", RGB(255, 149, 0) },
    { L"Amarelo", RGB(255, 214, 10) },
    { L"Verde", RGB(51, 214, 74) },
    { L"Azul", RGB(10, 133, 255) },
    { L"Roxo", RGB(191, 89, 242) },
    { L"Rosa", RGB(255, 94, 166) },
};
static const int kPresetCount = sizeof(kPresets) / sizeof(kPresets[0]);
struct Settings {
    int style = STYLE_LINE;
    int colorMode = COLOR_RAINBOW;
    COLORREF solidColor = RGB(255, 255, 255);
    int thickness = 6; // px
    int durationMs = 600; // trail fade time
    bool enabled = true;
};
static Settings g_settings;
static const wchar_t* kRegKey = L"Software\\MouseTrailGamer";
static DWORD RegGetDWFrom(const wchar_t* keyName, const wchar_t* name, DWORD def) {
    DWORD value = def, size = sizeof(value), type = 0;
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, keyName, 0, KEY_READ, &key) == ERROR_SUCCESS) {
        if (RegQueryValueExW(key, name, nullptr, &type, (LPBYTE)&value, &size) != ERROR_SUCCESS
        || type != REG_DWORD) {
            value = def;
        }
        RegCloseKey(key);
    }
    return value;
}
static DWORD RegGetDW(const wchar_t* name, DWORD def) {
    return RegGetDWFrom(kRegKey, name, def);
}
static DWORD EffectSetting(const wchar_t* name, DWORD def) {
    return RegGetDW(name, RegGetDWFrom(L"Software\\MouseTrail", name, def));
}
static void RegSetDW(const wchar_t* name, DWORD value) {
    HKEY key;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRegKey, 0, nullptr, 0, KEY_WRITE,
    nullptr, &key, nullptr) == ERROR_SUCCESS) {
        RegSetValueExW(key, name, 0, REG_DWORD, (const BYTE*)&value, sizeof(value));
        RegCloseKey(key);
    }
}
static void LoadSettings() {
    g_settings.style = (int)EffectSetting(L"Style", STYLE_LINE);
    g_settings.colorMode = (int)EffectSetting(L"ColorMode", COLOR_RAINBOW);
    g_settings.solidColor = (COLORREF)EffectSetting(L"SolidColor", RGB(255, 255, 255));
    g_settings.thickness = (int)EffectSetting(L"Thickness", 6);
    g_settings.durationMs = (int)EffectSetting(L"DurationMs", 600);
    g_settings.enabled = RegGetDW(L"Enabled", 1) != 0;
    if (g_settings.style < STYLE_LINE || g_settings.style > RIBBON) g_settings.style = STYLE_LINE;
    if (g_settings.colorMode != COLOR_RAINBOW && g_settings.colorMode != COLOR_SOLID) g_settings.colorMode = COLOR_RAINBOW;
    if (g_settings.thickness != 3 && g_settings.thickness != 6 && g_settings.thickness != 10 && g_settings.thickness != 16) g_settings.thickness = 6;
    if (g_settings.durationMs != 300 && g_settings.durationMs != 600 && g_settings.durationMs != 1200 && g_settings.durationMs != 2500) g_settings.durationMs = 600;
}
static void SaveSettings() {
    RegSetDW(L"Style", g_settings.style);
    RegSetDW(L"ColorMode", g_settings.colorMode);
    RegSetDW(L"SolidColor", g_settings.solidColor);
    RegSetDW(L"Thickness", g_settings.thickness);
    RegSetDW(L"DurationMs", g_settings.durationMs);
    RegSetDW(L"Enabled", g_settings.enabled ? 1 : 0);
}
// ------------------------------------------------------------- trail model
struct TrailPt { float x, y; double t; };
struct Sparkle {
    float x, y, vx, vy;
    double birth, lifetime;
    float size, hueJitter, twinklePhase;
};
static std::vector<TrailPt> g_points;
static std::vector<Sparkle> g_sparkles;
static POINT g_lastCursor = { LONG_MIN, LONG_MIN };
static double g_lastTick = 0;
static double Now() {
    static LARGE_INTEGER freq = {};
    if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return (double)counter.QuadPart / (double)freq.QuadPart;
}
static float FRand(float lo, float hi) {
    return lo + (hi - lo) * ((float)rand() / (float)RAND_MAX);
}
static void SpawnSparkles(POINT from, POINT to, float distance, double now) {
    int count = (int)(distance / 5);
    if (count < 1) count = 1;
    if (count > 8) count = 8;
    double duration = g_settings.durationMs / 1000.0;
    for (int i = 0; i < count; i++) {
        float t = FRand(0, 1);
        Sparkle s;
        s.x = from.x + (to.x - from.x) * t + FRand(-4, 4);
        s.y = from.y + (to.y - from.y) * t + FRand(-4, 4);
        s.vx = FRand(-35, 35);
        s.vy = FRand(-45, 15); // y grows downward; bias upward
        s.birth = now;
        s.lifetime = duration * FRand(0.9f, 1.8f);
        s.size = g_settings.thickness * FRand(0.35f, 0.8f);
        s.hueJitter = FRand(-0.08f, 0.08f);
        s.twinklePhase = FRand(0, 6.2831853f);
        g_sparkles.push_back(s);
    }
}
static void TickModel() {
    double now = Now();
    double dt = now - g_lastTick;
    if (dt > 0.05) dt = 0.05;
    if (dt < 0.0) dt = 0.0;
    g_lastTick = now;
    POINT cursor = {};
    if (!GetCursorPos(&cursor)) return;
    bool first = (g_lastCursor.x == LONG_MIN);
    float dx = first ? 0.0f : (float)cursor.x - (float)g_lastCursor.x;
    float dy = first ? 0.0f : (float)cursor.y - (float)g_lastCursor.y;
    float moved = first ? 1.0f : sqrtf(dx * dx + dy * dy);
    if (first || moved > 0.5f) {
        if (!first && g_settings.style == STYLE_SPARKLES) {
            SpawnSparkles(g_lastCursor, cursor, moved, now);
        }
        TrailPt p = { (float)cursor.x, (float)cursor.y, now };
        g_points.push_back(p);
        g_lastCursor = cursor;
    }
    double lifetime = g_settings.durationMs / 1000.0;
    size_t keep = 0;
    for (size_t i = 0; i < g_points.size(); i++) {
        if (now - g_points[i].t <= lifetime) g_points[keep++] = g_points[i];
    }
    g_points.resize(keep);
    keep = 0;
    for (size_t i = 0; i < g_sparkles.size(); i++) {
        Sparkle& s = g_sparkles[i];
        s.x += s.vx * (float)dt;
        s.y += s.vy * (float)dt;
        s.vy += 55.0f * (float)dt; // gravity (downward)
        s.vx *= (1.0f - 1.2f * (float)dt);
        s.vy *= (1.0f - 0.4f * (float)dt);
        if (now - s.birth <= s.lifetime) g_sparkles[keep++] = s;
    }
    g_sparkles.resize(keep);
}
static void ClearModel() {
    g_points.clear();
    g_sparkles.clear();
    g_lastCursor.x = LONG_MIN;
    g_lastCursor.y = LONG_MIN;
}
// ------------------------------------------------------------------ colors
static void HsvToRgb(float h, float s, float v, BYTE& r, BYTE& g, BYTE& b) {
    h = h - floorf(h);
    float i = floorf(h * 6.0f);
    float f = h * 6.0f - i;
    float p = v * (1 - s), q = v * (1 - f * s), t = v * (1 - (1 - f) * s);
    float rf, gf, bf;
    switch ((int)i % 6) {
        case 0: rf = v; gf = t; bf = p; break;
        case 1: rf = q; gf = v; bf = p; break;
        case 2: rf = p; gf = v; bf = t; break;
        case 3: rf = p; gf = q; bf = v; break;
        case 4: rf = t; gf = p; bf = v; break;
        default: rf = v; gf = p; bf = q; break;
    }
    r = (BYTE)(rf * 255 + 0.5f);
    g = (BYTE)(gf * 255 + 0.5f);
    b = (BYTE)(bf * 255 + 0.5f);
}
static BYTE AlphaByte(double a) {
    if (a < 0) a = 0;
    if (a > 1) a = 1;
    return (BYTE)(a * 255 + 0.5);
}
// Trail color for something born at `time`, before fade/whitening.
static Color TrailColor(double time, float hueJitter, double alpha, float whiten) {
    BYTE r, g, b;
    if (g_settings.colorMode == COLOR_RAINBOW) {
        float hue = (float)fmod(time * 0.4, 1.0) + hueJitter;
        HsvToRgb(hue, 0.9f, 1.0f, r, g, b);
    } else {
        r = GetRValue(g_settings.solidColor);
        g = GetGValue(g_settings.solidColor);
        b = GetBValue(g_settings.solidColor);
    }
    if (whiten > 0) {
        r = (BYTE)(r + (255 - r) * whiten);
        g = (BYTE)(g + (255 - g) * whiten);
        b = (BYTE)(b + (255 - b) * whiten);
    }
    return Color(AlphaByte(alpha), r, g, b);
}
// ----------------------------------------------------------------- overlay
static HWND g_overlay = nullptr;
static HWND g_trayWnd = nullptr;
static HDC g_memDC = nullptr;
static HBITMAP g_dib = nullptr, g_dibOld = nullptr;
static void* g_dibBits = nullptr;
static Bitmap* g_bitmap = nullptr;
static Graphics* g_graphics = nullptr;
static int g_vx, g_vy, g_vw, g_vh; // virtual screen bounds
static bool g_lastFrameEmpty = true;
static void DestroySurface() {
    delete g_graphics; g_graphics = nullptr;
    delete g_bitmap; g_bitmap = nullptr;
    if (g_memDC) {
        SelectObject(g_memDC, g_dibOld);
        DeleteObject(g_dib);
        DeleteDC(g_memDC);
        g_memDC = nullptr; g_dib = nullptr; g_dibOld = nullptr; g_dibBits = nullptr;
    }
}
static bool CreateSurface() {
    DestroySurface();
    g_vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
    g_vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    g_vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    g_vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (g_vw <= 0 || g_vh <= 0) return false;
    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(bmi.bmiHeader);
    bmi.bmiHeader.biWidth = g_vw;
    bmi.bmiHeader.biHeight = -g_vh; // top-down
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    g_memDC = CreateCompatibleDC(nullptr);
    if (!g_memDC) return false;
    g_dib = CreateDIBSection(g_memDC, &bmi, DIB_RGB_COLORS, &g_dibBits, nullptr, 0);
    if (!g_dib) { DeleteDC(g_memDC); g_memDC = nullptr; return false; }
    g_dibOld = (HBITMAP)SelectObject(g_memDC, g_dib);
    g_bitmap = new Bitmap(g_vw, g_vh, g_vw * 4, PixelFormat32bppPARGB, (BYTE*)g_dibBits);
    if (!g_bitmap) { DestroySurface(); return false; }
    g_graphics = new Graphics(g_bitmap);
    if (!g_graphics || g_bitmap->GetLastStatus() != Ok || g_graphics->GetLastStatus() != Ok) { DestroySurface(); return false; }
    g_graphics->SetSmoothingMode(SmoothingModeAntiAlias);
    SetWindowPos(g_overlay, HWND_TOPMOST, g_vx, g_vy, g_vw, g_vh,
    SWP_NOACTIVATE | SWP_SHOWWINDOW);
    return true;
}
static PointF Local(float x, float y) {
    return PointF(x - (float)g_vx, y - (float)g_vy);
}
static void DrawLineStyle(double now, double lifetime) {
    for (size_t i = 1; i < g_points.size(); i++) {
        const TrailPt& p0 = g_points[i - 1];
        const TrailPt& p1 = g_points[i];
        double t = 1.0 - (now - p1.t) / lifetime;
        if (t <= 0.01) continue;
        Pen pen(TrailColor(p1.t, 0, t, 0), (REAL)(g_settings.thickness * t < 1 ? 1 : g_settings.thickness * t));
        pen.SetStartCap(LineCapRound);
        pen.SetEndCap(LineCapRound);
        pen.SetLineJoin(LineJoinRound);
        g_graphics->DrawLine(&pen, Local(p0.x, p0.y), Local(p1.x, p1.y));
    }
}
static void DrawCometStyle(double now, double lifetime) {
    if (g_points.empty()) return;
    float w = (float)g_settings.thickness;
    struct Pass { float widthScale, alphaScale, whiten; };
    static const Pass passes[] = { {2.4f, 0.16f, 0.0f}, {1.3f, 0.40f, 0.15f}, {0.55f, 0.95f, 0.55f} };
    for (const Pass& pass : passes) {
        for (size_t i = 1; i < g_points.size(); i++) {
            const TrailPt& p0 = g_points[i - 1];
            const TrailPt& p1 = g_points[i];
            double t = 1.0 - (now - p1.t) / lifetime;
            if (t <= 0.01) continue;
            float width = (float)(w * pass.widthScale * t * t);
            if (width < 0.5f) width = 0.5f;
            Pen pen(TrailColor(p1.t, 0, t * pass.alphaScale, pass.whiten), width);
            pen.SetStartCap(LineCapRound);
            pen.SetEndCap(LineCapRound);
            g_graphics->DrawLine(&pen, Local(p0.x, p0.y), Local(p1.x, p1.y));
        }
    }
    // Glowing head at the cursor.
    const TrailPt& head = g_points.back();
    PointF c = Local(head.x, head.y);
    struct Halo { float radius, alpha, whiten; };
    const Halo halos[] = { {w * 2.0f, 0.20f, 0.0f}, {w * 1.1f, 0.5f, 0.2f}, {w * 0.55f, 0.95f, 0.7f} };
    for (const Halo& h : halos) {
        SolidBrush brush(TrailColor(head.t, 0, h.alpha, h.whiten));
        g_graphics->FillEllipse(&brush, c.X - h.radius, c.Y - h.radius, h.radius * 2, h.radius * 2);
    }
}
static void DrawSparklesStyle(double now) {
    for (const Sparkle& s : g_sparkles) {
        double fade = 1.0 - (now - s.birth) / s.lifetime;
        if (fade <= 0.01) continue;
        double twinkle = 0.65 + 0.35 * sin(now * 9 + s.twinklePhase);
        double alpha = fade * twinkle;
        float r = s.size * (0.6f + 0.4f * (float)fade);
        PointF c = Local(s.x, s.y);
        // Four-pointed star.
        PointF star[8];
        for (int i = 0; i < 8; i++) {
            float angle = i * 3.14159265f / 4.0f;
            float radius = (i % 2 == 0) ? r : r * 0.38f;
            star[i] = PointF(c.X + radius * cosf(angle), c.Y + radius * sinf(angle));
        }
        SolidBrush brush(TrailColor(s.birth, s.hueJitter, alpha, 0));
        g_graphics->FillPolygon(&brush, star, 8);
        // Bright core so sparkles pop on any background.
        SolidBrush core(TrailColor(s.birth, s.hueJitter, alpha, 0.7f));
        g_graphics->FillEllipse(&core, c.X - r * 0.25f, c.Y - r * 0.25f, r * 0.5f, r * 0.5f);
    }
}
static void DrawMagic(double now,double lifetime){
    PointF prev[2]{};
    PointF last{};
    bool first=true;
    for(const auto& p:g_points){
        float a=float(1-(now-p.t)/lifetime);
        if(a<=0) continue;
        auto c=Local(p.x,p.y);
        float r=(3.f+g_settings.thickness)*(.3f+.7f*a);
        if(g_settings.style==RIBBON){
            float wave=float(sin(p.t*28))*r;
            for(int j=0;j<2;++j){
                PointF q(c.X,c.Y+(j?-wave:wave));
                Pen pen(TrailColor(p.t,0,a*.86,j?.65f:0.f),r*.36f);
                pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
                if(!first) g_graphics->DrawLine(&pen,prev[j],q);
                prev[j]=q;
            }
        }else{
            if(!first && hypotf(c.X-last.X,c.Y-last.Y)<12.f+g_settings.thickness) continue;
            last=c;
            if(g_settings.style==HALO){
                r=(6.f+g_settings.thickness)*(1.8f-a);
                Pen ring(TrailColor(p.t,0,a*a,.15f),1.f+g_settings.thickness*.16f);
                g_graphics->DrawEllipse(&ring,c.X-r,c.Y-r,2*r,2*r);
            }else{
                PointF points[8];
                bool frost=g_settings.style==FROST;
                c.Y+=(1-a)*(frost?26.f:-13.f);
                for(int i=0;i<8;++i){
                    float angle=i*.78539816f+(frost?0.f:float(now-p.t)*2.f);
                    float d=i%2?r*(frost?.54f:.26f):r;
                    points[i]=PointF(c.X+cosf(angle)*d,c.Y+sinf(angle)*d*(frost?1.55f:1.f));
                }
                SolidBrush fill(TrailColor(p.t,0,a,.18f));
                g_graphics->FillPolygon(&fill,points,8);
                Pen light(TrailColor(p.t,0,a,.88f),1.4f);
                g_graphics->DrawLine(&light,points[2],points[6]);
            }
        }
        first=false;
    }
}
static void RenderFrame() {
    if (!g_overlay || !g_graphics) return;
    bool empty = g_points.empty() && g_sparkles.empty();
    if (empty && g_lastFrameEmpty) return;
    g_lastFrameEmpty = empty;
    double now = Now();
    double lifetime = g_settings.durationMs / 1000.0;
    g_graphics->Clear(Color(0, 0, 0, 0));
    switch (g_settings.style) {
        case STYLE_LINE: DrawLineStyle(now, lifetime); break;
        case STYLE_COMET: DrawCometStyle(now, lifetime); break;
        case STYLE_SPARKLES: DrawSparklesStyle(now); break;
        default: DrawMagic(now,lifetime); break;
    }
    g_graphics->Flush(FlushIntentionSync);
    POINT src = { 0, 0 };
    POINT dst = { g_vx, g_vy };
    SIZE size = { g_vw, g_vh };
    BLENDFUNCTION blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    HDC screen = GetDC(nullptr);
    UpdateLayeredWindow(g_overlay, screen, &dst, &size, g_memDC, &src, 0, &blend, ULW_ALPHA);
    ReleaseDC(nullptr, screen);
}


// ---------------------------------------------------------- Gamer controller
// Only executable names are enumerated. No handles into game processes,
// no memory reads, no hooks, no synthetic input and no modifications to games.
static HINSTANCE g_instance = nullptr;
static HWND g_ui = nullptr, g_status = nullptr, g_startup = nullptr, g_pause = nullptr;
static HWND g_style = nullptr, g_color = nullptr, g_thickness = nullptr, g_length = nullptr;
static HWND g_list = nullptr, g_process = nullptr;
static HFONT g_font = nullptr, g_titleFont = nullptr, g_sectionFont = nullptr;
static HBRUSH g_bg = nullptr;
static UINT g_dpi = 96;
static std::vector<std::wstring> g_games, g_blocked;
static bool g_snapshotOk = false;
static bool g_monitorTimer = false;
static bool g_renderTimer = false;
static bool g_exiting = false;
static bool g_renderFailed = false;
static bool g_legacyRunning = false;
static bool g_gamesReadable = true;
static std::wstring g_statusText;

constexpr UINT_PTR TIMER_RENDER = 1;
constexpr UINT_PTR TIMER_MONITOR = 2;
constexpr UINT WM_TRAYICON = WM_APP + 1;
constexpr UINT WM_SHOW_SETTINGS = WM_APP + 2;
constexpr int ID_PAUSE = 100, ID_STARTUP = 101, ID_STYLE = 102, ID_COLOR = 103;
constexpr int ID_THICKNESS = 104, ID_LENGTH = 105, ID_CUSTOM = 106, ID_ADD_FILE = 107;
constexpr int ID_REMOVE = 108, ID_ADD_NAME = 109, ID_REFRESH = 110, ID_DEFAULTS = 111;
constexpr int ID_PROCESS = 112, ID_LIST = 113, ID_OPEN = 200, ID_QUIT = 201;
static const wchar_t* kOverlayClass = L"MouseTrailGamerOverlay";
static const wchar_t* kTrayClass = L"MouseTrailGamerTray";
static const wchar_t* kUiClass = L"MouseTrailGamerSettings";
static const wchar_t* kRunKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* kRunName = L"MouseTrailGamer";
static const int kThickness[] = {3, 6, 10, 16};
static const int kDurations[] = {300, 600, 1200, 2500};
static const wchar_t* kStyles[] = {L"Linha", L"Cometa luminoso", L"Partículas", L"Estrelas arcanas", L"Anéis de mana", L"Cristais de gelo", L"Fita astral"};
static const wchar_t* kThicknessNames[] = {L"Fina (3 px)", L"Média (6 px)", L"Grossa (10 px)", L"Extra grossa (16 px)"};
static const wchar_t* kDurationNames[] = {L"Curta (0,3 s)", L"Média (0,6 s)", L"Longa (1,2 s)", L"Extra longa (2,5 s)"};
static LRESULT CALLBACK OverlayProc(HWND, UINT, WPARAM, LPARAM);
static LRESULT CALLBACK TrayProc(HWND, UINT, WPARAM, LPARAM);
static LRESULT CALLBACK SettingsProc(HWND, UINT, WPARAM, LPARAM);

static bool ReadGames() {
    HKEY key = nullptr;
    LONG result = RegOpenKeyExW(HKEY_CURRENT_USER, kRegKey, 0, KEY_READ, &key);
    if (result == ERROR_FILE_NOT_FOUND) { g_games = gamer::Games(); return true; }
    if (result != ERROR_SUCCESS) return false;
    DWORD bytes = 0, type = 0;
    result = RegQueryValueExW(key, L"AllowedGamesV22", nullptr, &type, nullptr, &bytes);
    if (result == ERROR_FILE_NOT_FOUND) {
        RegCloseKey(key); g_games = gamer::Games(); return true;
    }
    if (result != ERROR_SUCCESS || type != REG_MULTI_SZ || bytes > 131072 || bytes < 2 * sizeof(wchar_t) ||
        bytes % sizeof(wchar_t) != 0) {
        RegCloseKey(key); return false;
    }
    std::vector<wchar_t> buffer(bytes / sizeof(wchar_t) + 2, L'\0');
    result = RegQueryValueExW(key, L"AllowedGamesV22", nullptr, &type,
        reinterpret_cast<BYTE*>(buffer.data()), &bytes);
    RegCloseKey(key);
    if (result != ERROR_SUCCESS || type != REG_MULTI_SZ ||
        bytes < 2 * sizeof(wchar_t) || bytes % sizeof(wchar_t) != 0 ||
        buffer[bytes / sizeof(wchar_t) - 1] != L'\0' ||
        buffer[bytes / sizeof(wchar_t) - 2] != L'\0') return false;
    std::vector<std::wstring> loaded;
    for (size_t i = 0; i < buffer.size() && buffer[i] != L'\0'; ) {
        std::wstring name(&buffer[i]);
        if (!gamer::AddUnique(loaded, name) && !gamer::Contains(loaded, name)) return false;
        i += name.size() + 1;
    }
    g_games = loaded;
    return true;
}

static bool WriteGames(const std::vector<std::wstring>& games) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRegKey, 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS)
        return false;
    std::vector<wchar_t> buffer;
    for (const auto& game : games) {
        buffer.insert(buffer.end(), game.begin(), game.end());
        buffer.push_back(L'\0');
    }
    buffer.push_back(L'\0');
    if (games.empty()) buffer.push_back(L'\0');
    LONG result = RegSetValueExW(key, L"AllowedGamesV22", 0, REG_MULTI_SZ,
        reinterpret_cast<const BYTE*>(buffer.data()), static_cast<DWORD>(buffer.size() * sizeof(wchar_t)));
    RegCloseKey(key);
    return result == ERROR_SUCCESS;
}

static bool desktop=false;
static HWND focusWindow=nullptr, updateStatus=nullptr;
static std::wstring focusedName;
static bool RunningNames(std::vector<std::wstring>& names) {
    focusWindow=GetForegroundWindow();
    DWORD pid=0;
    focusedName.clear();
    if(focusWindow) GetWindowThreadProcessId(focusWindow,&pid);
    names.clear();
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W entry = {};
    entry.dwSize = sizeof(entry);
    if (!Process32FirstW(snapshot, &entry)) {
        CloseHandle(snapshot); return false;
    }
    do {
        if(pid && entry.th32ProcessID==pid) focusedName=entry.szExeFile;
        if (*entry.szExeFile) names.emplace_back(entry.szExeFile);
    } while (Process32NextW(snapshot, &entry));
    DWORD error = GetLastError();
    CloseHandle(snapshot);
    if (error != ERROR_NO_MORE_FILES) { names.clear(); return false; }
    return true;
}

static std::wstring StartupCommand() {
    std::vector<wchar_t> path(32768);
    DWORD n = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (!n || n >= path.size()) return {};
    return L"\"" + std::wstring(path.data(), n) + L"\" --startup";
}

static bool StartupEnabled() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_READ, &key) != ERROR_SUCCESS) return false;
    DWORD bytes = 0, type = 0;
    LONG result = RegQueryValueExW(key, kRunName, nullptr, &type, nullptr, &bytes);
    if (result != ERROR_SUCCESS || type != REG_SZ || bytes > 65536) {
        RegCloseKey(key); return false;
    }
    std::vector<wchar_t> buffer(bytes / sizeof(wchar_t) + 2);
    result = RegQueryValueExW(key, kRunName, nullptr, &type, reinterpret_cast<BYTE*>(buffer.data()), &bytes);
    RegCloseKey(key);
    return result == ERROR_SUCCESS && type == REG_SZ &&
        gamer::EqualName(std::wstring(buffer.data()), StartupCommand());
}
static bool SetStartup(bool enabled) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS)
        return false;
    LONG result = ERROR_SUCCESS;
    if (enabled) {
        std::wstring command = StartupCommand();
        if (command.empty()) result = ERROR_INVALID_DATA;
        else result = RegSetValueExW(key, kRunName, 0, REG_SZ,
            reinterpret_cast<const BYTE*>(command.c_str()), static_cast<DWORD>((command.size()+1)*sizeof(wchar_t)));
    } else {
        result = RegDeleteValueW(key, kRunName);
        if (result == ERROR_FILE_NOT_FOUND) result = ERROR_SUCCESS;
    }
    RegCloseKey(key);
    return result == ERROR_SUCCESS;
}

static void StopOverlay() {
    if (g_trayWnd && g_renderTimer) g_renderTimer = KillTimer(g_trayWnd, TIMER_RENDER) == 0;
    if (g_overlay) {
        ShowWindow(g_overlay, SW_HIDE);
        HWND previous = g_overlay;
        g_overlay = nullptr;
        DestroyWindow(previous);
    }
    DestroySurface();
    ClearModel();
    g_lastFrameEmpty = true;
}
static bool StartOverlay() {
    if (g_overlay) return true;
    if (!g_monitorTimer || !g_gamesReadable || g_legacyRunning || !gamer::AllowOverlay(g_settings.enabled, g_snapshotOk, g_blocked))
        return false;
    // An independent native desktop window, created only while policy permits it.
    g_overlay = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
        kOverlayClass, L"MouseTrail Gamer - efeito", WS_POPUP,
        0, 0, 1, 1, nullptr, nullptr, g_instance, nullptr);
    if (!g_overlay || !CreateSurface()) { StopOverlay(); return false; }
    ClearModel();
    g_lastFrameEmpty = false;
    g_lastTick = Now();
    RenderFrame(); // explicitly clear the new surface
    g_renderTimer = SetTimer(g_trayWnd, TIMER_RENDER, 10, nullptr) != 0;
    if (!g_renderTimer) { StopOverlay(); return false; }
    return true;
}
static void RefreshStatus() {
    std::wstring status;
    if (!g_gamesReadable) status = L"Configuração indisponível • restaure a lista para liberar o efeito.";
    else if (!g_monitorTimer || !g_snapshotOk) status = L"Monitoramento indisponível • efeito desligado.";
    else if (g_legacyRunning) status = L"Versão anterior aberta • feche o MouseTrail antigo e o Modo Gamer v1.\nO novo overlay está desligado.";
    else if (!g_settings.enabled) status = L"Pausado manualmente • o efeito foi encerrado.";
    else if (!g_blocked.empty()) status=L"Em espera • selecione um dos jogos da lista para ativar o efeito.";
    else if (g_renderFailed || !g_overlay) status=L"Efeito indisponível • aguarde nova tentativa.";
    else status=L"Efeito ativo • "+focusedName;
    if (g_status && status != g_statusText) {
        SetWindowTextW(g_status, status.c_str());
        InvalidateRect(g_status, nullptr, TRUE);
    }
    g_statusText = status;
    if (g_pause) {
        const wchar_t* wanted = g_settings.enabled ? L"Pausar efeito" : L"Retomar efeito";
        wchar_t current[64] = {};
        GetWindowTextW(g_pause, current, 64);
        if (std::wcscmp(current, wanted) != 0) SetWindowTextW(g_pause, wanted);
    }
}
static void ApplyPolicy(bool snapshotOk, const std::vector<std::wstring>& running) {
    if (g_exiting) return;
    g_snapshotOk = snapshotOk;
    g_legacyRunning = g_snapshotOk && (gamer::Contains(running, L"MouseTrail.exe") ||
        gamer::Contains(running, L"MouseTrailModoGamer.exe"));
    g_blocked.clear();
    if(!gamer::Selected(g_games,focusedName,desktop)) g_blocked.push_back(L"inactive");
    if (!g_monitorTimer || !g_gamesReadable || g_legacyRunning ||
        !gamer::AllowOverlay(g_settings.enabled, g_snapshotOk, g_blocked)) {
        if (g_overlay || g_renderTimer || g_memDC) StopOverlay();
        g_renderFailed = false;
    } else if (!g_overlay) {
        g_renderFailed = !StartOverlay();
    }
    RefreshStatus();
}
static void CheckPolicy() {
    if (g_exiting) return;
    std::vector<std::wstring> running;
    const bool snapshotOk = RunningNames(running);
    ApplyPolicy(snapshotOk, running);
}

static void SetManualEnabled(bool enabled) {
    g_settings.enabled = enabled;
    // Stop synchronously before saving, including when monitor scans fail.
    if (!enabled) StopOverlay();
    SaveSettings();
    CheckPolicy();
}

// -------------------------------------------------------------- settings UI
struct ControlPos { HWND hwnd; int x, y, w, h; HFONT* font; };
static std::vector<ControlPos> g_layout;
static int Scale(int n) { return MulDiv(n, static_cast<int>(g_dpi), 96); }

static HWND AddControl(const wchar_t* cls, const wchar_t* text, DWORD style,
    DWORD exStyle, int x, int y, int width, int height, int id, HFONT* font = &g_font) {
    HWND hwnd = CreateWindowExW(exStyle, cls, text, WS_CHILD | WS_VISIBLE | style,
        Scale(x), Scale(y), Scale(width), Scale(height), g_ui,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_instance, nullptr);
    if (hwnd) g_layout.push_back({hwnd, x, y, width, height, font});
    return hwnd;
}
static void RebuildFonts() {
    HFONT oldNormal = g_font, oldTitle = g_titleFont, oldSection = g_sectionFont;
    g_font = CreateFontW(-Scale(15),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Segoe UI");
    g_titleFont = CreateFontW(-Scale(29),0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Segoe UI");
    g_sectionFont = CreateFontW(-Scale(17),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Segoe UI");
    for (const auto& item : g_layout) {
        SendMessageW(item.hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(*item.font), TRUE);
        MoveWindow(item.hwnd,Scale(item.x),Scale(item.y),Scale(item.w),Scale(item.h),TRUE);
    }
    if (oldNormal) DeleteObject(oldNormal);
    if (oldTitle) DeleteObject(oldTitle);
    if (oldSection) DeleteObject(oldSection);
}
static void Label(const wchar_t* text, int x, int y, int w, int h, HFONT* font = &g_font) {
    AddControl(L"STATIC", text, SS_LEFT, 0,x,y,w,h,0,font);
}
static HWND Button(const wchar_t* text, int x, int y, int w, int h, int id) {
    return AddControl(L"BUTTON",text,WS_TABSTOP | BS_PUSHBUTTON,0,x,y,w,h,id);
}
static HWND Combo(int x,int y,int w,int id,DWORD style=CBS_DROPDOWNLIST) {
    return AddControl(L"COMBOBOX",L"",WS_TABSTOP|WS_VSCROLL|style,0,x,y,w,220,id);
}
static void ComboAdd(HWND hwnd, const wchar_t* text) {
    SendMessageW(hwnd, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text));
}
static void SyncEffectsUi() {
    if (!g_ui || !g_style) return;
    SendMessageW(g_style, CB_SETCURSEL, g_settings.style, 0);
    int color = 0;
    if (g_settings.colorMode == COLOR_SOLID) {
        color = kPresetCount + 1; // custom
        for (int i = 0; i < kPresetCount; ++i)
            if (g_settings.solidColor == kPresets[i].color) { color = i+1; break; }
    }
    SendMessageW(g_color, CB_SETCURSEL, color, 0);
    for (int i = 0; i < 4; ++i) {
        if (g_settings.thickness == kThickness[i]) SendMessageW(g_thickness,CB_SETCURSEL,i,0);
        if (g_settings.durationMs == kDurations[i]) SendMessageW(g_length,CB_SETCURSEL,i,0);
    }
    SendMessageW(g_startup, BM_SETCHECK, StartupEnabled() ? BST_CHECKED : BST_UNCHECKED, 0);
}
static void SyncGamesUi() {
    if (!g_list) return;
    SendMessageW(g_list, LB_RESETCONTENT, 0, 0);
    for (const auto& game : g_games)
        SendMessageW(g_list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(game.c_str()));
}
static void RefreshProcesses(bool warn) {
    if (!g_process) return;
    std::vector<std::wstring> running;
    if (!RunningNames(running)) {
        if (warn) MessageBoxW(g_ui,L"Não foi possível consultar processos. O efeito continuará desligado se o monitoramento falhar.",L"MouseTrail Gamer",MB_OK|MB_ICONWARNING);
        CheckPolicy(); return;
    }
    wchar_t previous[260] = {};
    GetWindowTextW(g_process, previous, 260);
    SendMessageW(g_process,CB_RESETCONTENT,0,0);
    std::vector<std::wstring> unique;
    for (const auto& name : running)
        if (name.size()>=4 && gamer::EqualName(name.substr(name.size()-4),L".exe"))
            gamer::AddUnique(unique,name);
    std::sort(unique.begin(),unique.end());
    for (const auto& name : unique) ComboAdd(g_process, name.c_str());
    SetWindowTextW(g_process,previous);
}
static void UpdateGames(std::vector<std::wstring> next) {
    // Disabling first ensures an active new block is never left with an old overlay.
    StopOverlay();
    if (!WriteGames(next)) {
        g_gamesReadable = false;
        CheckPolicy();
        MessageBoxW(g_ui,L"Não foi possível salvar a lista. O efeito ficará desligado até salvar uma lista válida.",L"MouseTrail Gamer",MB_OK|MB_ICONWARNING);
        return;
    }
    g_games = std::move(next);
    g_gamesReadable = true;
    SyncGamesUi();
    CheckPolicy();
}
static void AddGameName(const std::wstring& raw) {
    std::wstring name = gamer::Normalize(raw);
    if (name.empty()) {
        MessageBoxW(g_ui,L"Digite um nome de executável válido, como jogo.exe, ou selecione seu arquivo.",L"MouseTrail Gamer",MB_OK|MB_ICONINFORMATION); return;
    }
    if (gamer::Contains(g_games, name)) {
        MessageBoxW(g_ui,L"Este executável já está na lista.",L"MouseTrail Gamer",MB_OK|MB_ICONINFORMATION); return;
    }
    auto next = g_games;
    next.push_back(name);
    UpdateGames(std::move(next));
}
static void AddGameFile() {
    // File picker does not start games.
    wchar_t path[32768] = {};
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_ui;
    ofn.lpstrFilter = L"Executáveis (*.exe)\0*.exe\0\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = static_cast<DWORD>(sizeof(path)/sizeof(path[0]));
    ofn.Flags = OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_EXPLORER;
    ofn.lpstrTitle = L"Selecione o executável do jogo";
    if (GetOpenFileNameW(&ofn)) {
        std::wstring file(path);
        size_t slash = file.find_last_of(L"\\/");
        AddGameName(slash == std::wstring::npos ? file : file.substr(slash+1));
    }
}
static void RemoveGame() {
    LRESULT selected = SendMessageW(g_list, LB_GETCURSEL, 0,0);
    if (selected == LB_ERR || static_cast<size_t>(selected) >= g_games.size()) return;
    auto next = g_games;
    next.erase(next.begin()+selected);
    UpdateGames(std::move(next));
}
static void ChooseCustomColor() {
    static COLORREF customColors[16] = {};
    CHOOSECOLORW cc = {};
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = g_ui ? g_ui : g_trayWnd;
    cc.rgbResult = g_settings.solidColor;
    cc.lpCustColors = customColors;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (ChooseColorW(&cc)) {
        g_settings.colorMode = COLOR_SOLID;
        g_settings.solidColor = cc.rgbResult;
        SaveSettings();
    }
    SyncEffectsUi();
}
static void MakeUi() {
    g_layout.clear();
    Label(L"MouseTrail Gamer",22,12,676,36,&g_titleFont);
    Label(L"v2.2.0   •   MMO e ARPG   |   Fechar a janela mantém o app na bandeja.",22,49,676,22);
    g_status = AddControl(L"STATIC",L"",SS_LEFT,0,22,78,676,39,0);
    g_startup = AddControl(L"BUTTON",L"Iniciar com o Windows (minimizado)",WS_TABSTOP|BS_AUTOCHECKBOX,0,22,122,440,28,ID_STARTUP);
    g_pause = Button(L"Pausar efeito",510,120,188,32,ID_PAUSE);

    Label(L"Personalize o efeito",22,160,676,26,&g_sectionFont);
    Label(L"Estilo",22,187,300,20);
    Label(L"Cor",365,187,330,20);
    g_style = Combo(22,208,321,ID_STYLE);
    g_color = Combo(365,208,234,ID_COLOR);
    Button(L"Escolher…",608,207,90,28,ID_CUSTOM);
    Label(L"Espessura",22,246,300,20);
    Label(L"Duração",365,246,300,20);
    g_thickness = Combo(22,267,321,ID_THICKNESS);
    g_length = Combo(365,267,333,ID_LENGTH);
    for (auto name : kStyles) ComboAdd(g_style,name);
    ComboAdd(g_color,L"Arco-íris");
    for (const auto& preset : kPresets) ComboAdd(g_color,preset.name);
    ComboAdd(g_color,L"Personalizada");
    for (auto name : kThicknessNames) ComboAdd(g_thickness,name);
    for (auto name : kDurationNames) ComboAdd(g_length,name);

    Label(L"Ativar quando um destes jogos estiver em foco",22,309,676,26,&g_sectionFont);
    g_list = AddControl(L"LISTBOX",L"",WS_TABSTOP|WS_VSCROLL|LBS_NOTIFY|LBS_NOINTEGRALHEIGHT,
        WS_EX_CLIENTEDGE,22,338,676,110,ID_LIST);
    Button(L"Adicionar .exe",22,455,148,32,ID_ADD_FILE);
    Button(L"Remover",178,455,113,32,ID_REMOVE);
    Button(L"Restaurar lista inicial",299,455,179,32,ID_DEFAULTS);
    Button(L"Atualizar processos",486,455,212,32,ID_REFRESH);
    Label(L"Digite ou selecione um nome de executável:",22,494,676,22);
    g_process = Combo(22,516,500,ID_PROCESS,CBS_DROPDOWN|CBS_AUTOHSCROLL);
    SendMessageW(g_process,CB_LIMITTEXT,250,0);
    Button(L"Adicionar nome",530,514,168,30,ID_ADD_NAME);
    auto win=AddControl(L"BUTTON",L"Usar também fora dos jogos",WS_TABSTOP|BS_AUTOCHECKBOX,0,22,551,265,24,301);
    auto autoBox=AddControl(L"BUTTON",L"Atualizar automaticamente ao iniciar",WS_TABSTOP|BS_AUTOCHECKBOX,0,300,551,398,24,302);
    SendMessageW(win,BM_SETCHECK,desktop,0);
    SendMessageW(autoBox,BM_SETCHECK,updates::automatic,0);
    Button(L"Verificar agora",22,583,145,32,303);
    updateStatus=AddControl(L"STATIC",updates::message(),SS_LEFT,0,178,591,329,32,0);
    Button(L"Encerrar totalmente",510,579,188,40,ID_QUIT);
    RebuildFonts();
    SyncEffectsUi(); SyncGamesUi(); RefreshProcesses(false);
    g_statusText.clear();
    RefreshStatus();
}
static void ShowSettings() {
    if (!g_ui) {
        // Use the primary desktop's DPI for initial dimensions, then the actual window DPI.
        HDC dc = GetDC(nullptr);
        g_dpi = dc ? static_cast<UINT>(GetDeviceCaps(dc,LOGPIXELSX)) : 96;
        if (dc) ReleaseDC(nullptr, dc);
        RECT rc = {0,0,Scale(720),Scale(632)};
        DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        AdjustWindowRectEx(&rc,style,FALSE,0);
        g_ui = CreateWindowExW(0,kUiClass,L"MouseTrail Gamer",style,
            CW_USEDEFAULT,CW_USEDEFAULT,rc.right-rc.left,rc.bottom-rc.top,
            nullptr,nullptr,g_instance,nullptr);
        if (!g_ui) return;
        // Center within the monitor work area rather than over the taskbar.
        MONITORINFO mi = {sizeof(mi)};
        if (GetMonitorInfoW(MonitorFromWindow(g_ui,MONITOR_DEFAULTTONEAREST),&mi)) {
            RECT wr = {}; GetWindowRect(g_ui,&wr);
            int w=wr.right-wr.left,h=wr.bottom-wr.top;
            int x=mi.rcWork.left+(mi.rcWork.right-mi.rcWork.left-w)/2;
            int y=mi.rcWork.top+(mi.rcWork.bottom-mi.rcWork.top-h)/2;
            SetWindowPos(g_ui,nullptr,(std::max)(x,static_cast<int>(mi.rcWork.left)),(std::max)(y,static_cast<int>(mi.rcWork.top)),0,0,SWP_NOSIZE|SWP_NOZORDER);
        }
        MakeUi();
    }
    ShowWindow(g_ui,SW_RESTORE);
    SetForegroundWindow(g_ui);
    SyncEffectsUi();
    CheckPolicy();
}
static LRESULT CALLBACK SettingsProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    switch (msg) {
    case WM_CLOSE:
        ShowWindow(hwnd,SW_HIDE);
        return 0;
    case WM_DPICHANGED: {
        g_dpi = HIWORD(wp);
        RECT* r = reinterpret_cast<RECT*>(lp);
        SetWindowPos(hwnd,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
        RebuildFonts(); return 0;
    }
    case WM_CTLCOLORSTATIC: {
        HDC dc = reinterpret_cast<HDC>(wp);
        SetBkColor(dc,RGB(246,248,252));
        SetTextColor(dc, reinterpret_cast<HWND>(lp)==g_status ?
            (g_overlay ? RGB(12,112,72) : RGB(125,68,11)) : RGB(30,41,59));
        return reinterpret_cast<LRESULT>(g_bg);
    }
    case WM_COMMAND: {
        int id=LOWORD(wp),event=HIWORD(wp);
        if (event == BN_CLICKED) {
            if(id==301 || id==302){
                bool on=SendMessageW(reinterpret_cast<HWND>(lp),BM_GETCHECK,0,0)==BST_CHECKED;
                if(id==301){desktop=on;RegSetDW(L"Desktop",on);CheckPolicy();}
                else {updates::automatic=on; RegSetDW(L"AutoUpdate",on); if(on)updates::begin(false);}
                return 0;
            }
            if(id==303){updates::begin(true);return 0;}
            if (id==ID_QUIT) {
                PostMessageW(g_trayWnd,WM_COMMAND,ID_QUIT,0);
                return 0;
            }
            if (id==ID_PAUSE) SetManualEnabled(!g_settings.enabled);
            else if (id==ID_STARTUP) {
                bool wanted=SendMessageW(g_startup,BM_GETCHECK,0,0)==BST_CHECKED;
                if (!SetStartup(wanted)) MessageBoxW(hwnd,L"Não foi possível alterar a inicialização do Windows.",L"MouseTrail Gamer",MB_OK|MB_ICONWARNING);
                SyncEffectsUi();
            }
            else if (id==ID_CUSTOM) ChooseCustomColor();
            else if (id==ID_ADD_FILE) AddGameFile();
            else if (id==ID_REMOVE) RemoveGame();
            else if (id==ID_REFRESH) RefreshProcesses(true);
            else if (id==ID_DEFAULTS) {
                if (MessageBoxW(hwnd,L"Restaurar os jogos da lista inicial? Suas inclusões e remoções serão substituídas.",
                    L"MouseTrail Gamer",MB_YESNO|MB_ICONQUESTION)==IDYES) UpdateGames(gamer::Games());
            }
            else if (id==ID_ADD_NAME) {
                wchar_t name[260]={};
                GetWindowTextW(g_process,name,260);
                AddGameName(name);
            }
        } else if (event==CBN_SELCHANGE) {
            HWND source=reinterpret_cast<HWND>(lp);
            int sel=static_cast<int>(SendMessageW(source,CB_GETCURSEL,0,0));
            if (id==ID_STYLE && sel>=0 && sel<=RIBBON) {
                g_settings.style=sel; ClearModel(); g_lastFrameEmpty=false;
            } else if (id==ID_COLOR && sel>=0) {
                if (sel==0) g_settings.colorMode=COLOR_RAINBOW;
                else if (sel<=kPresetCount) {g_settings.colorMode=COLOR_SOLID;g_settings.solidColor=kPresets[sel-1].color;}
                else {ChooseCustomColor(); return 0;}
            } else if (id==ID_THICKNESS && sel>=0 && sel<4) g_settings.thickness=kThickness[sel];
            else if (id==ID_LENGTH && sel>=0 && sel<4) g_settings.durationMs=kDurations[sel];
            SaveSettings();
        }
        return 0;
    }
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}

// ------------------------------------------------------- tray / lifecycle
static NOTIFYICONDATAW g_nid = {};
static UINT g_taskbarCreatedMsg = 0;
static void AddTrayIcon() {
    g_nid.cbSize=sizeof(g_nid);
    g_nid.hWnd=g_trayWnd;
    g_nid.uID=1;
    g_nid.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;
    g_nid.uCallbackMessage=WM_TRAYICON;
    g_nid.hIcon=LoadIconW(g_instance,MAKEINTRESOURCEW(1));
    if (!g_nid.hIcon) g_nid.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    lstrcpynW(g_nid.szTip,L"MouseTrail Gamer",static_cast<int>(sizeof(g_nid.szTip)/sizeof(wchar_t)));
    Shell_NotifyIconW(NIM_ADD,&g_nid);
}
static void ShowTrayMenu() {
    HMENU menu=CreatePopupMenu();
    AppendMenuW(menu,MF_STRING,ID_OPEN,L"Abrir configurações");
    AppendMenuW(menu,MF_STRING,ID_PAUSE,g_settings.enabled?L"Pausar efeito":L"Retomar efeito");
    AppendMenuW(menu,MF_STRING|(StartupEnabled()?MF_CHECKED:0),ID_STARTUP,L"Iniciar com o Windows");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING,ID_QUIT,L"Encerrar totalmente");
    POINT cursor={};
    if (!GetCursorPos(&cursor)) {DestroyMenu(menu);return;}
    SetForegroundWindow(g_trayWnd);
    TrackPopupMenu(menu,TPM_RIGHTBUTTON,cursor.x,cursor.y,0,g_trayWnd,nullptr);
    PostMessageW(g_trayWnd,WM_NULL,0,0);
    DestroyMenu(menu);
}
static LRESULT CALLBACK OverlayProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    return DefWindowProcW(hwnd,msg,wp,lp);
}
static LRESULT CALLBACK TrayProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    if (g_taskbarCreatedMsg && msg==g_taskbarCreatedMsg) { AddTrayIcon(); return 0; }
    switch (msg) {
    case WM_TIMER:
        if (wp==TIMER_MONITOR) {
            CheckPolicy();
            if(updateStatus) SetWindowTextW(updateStatus,updates::message());
        }
        else if (wp==TIMER_RENDER && g_renderTimer && g_overlay && g_settings.enabled &&
            g_monitorTimer && g_gamesReadable && !g_legacyRunning && g_snapshotOk && g_blocked.empty()) {
            if(GetForegroundWindow()!=focusWindow){ StopOverlay(); CheckPolicy(); }
            else { TickModel(); RenderFrame(); }
        }
        return 0;
    case WM_SHOW_SETTINGS: ShowSettings(); return 0;
    case WM_TRAYICON:
        if (LOWORD(lp)==WM_LBUTTONUP || LOWORD(lp)==WM_LBUTTONDBLCLK) ShowSettings();
        else if (LOWORD(lp)==WM_RBUTTONUP || LOWORD(lp)==WM_CONTEXTMENU) ShowTrayMenu();
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case ID_OPEN: ShowSettings(); break;
        case ID_PAUSE: SetManualEnabled(!g_settings.enabled); break;
        case ID_STARTUP:
            if (!SetStartup(!StartupEnabled())) MessageBoxW(g_ui,L"Não foi possível alterar a inicialização.",L"MouseTrail Gamer",MB_OK|MB_ICONWARNING);
            SyncEffectsUi(); break;
        case ID_QUIT: DestroyWindow(hwnd); break;
        }
        return 0;
    case WM_DISPLAYCHANGE:
        if (g_overlay) {
            StopOverlay();
            CheckPolicy();
        }
        return 0;
    case WM_QUERYENDSESSION: return TRUE;
    case WM_ENDSESSION:
        if (wp) { g_exiting=true; KillTimer(hwnd,TIMER_MONITOR); StopOverlay(); SaveSettings(); }
        return 0;
    case WM_DESTROY:
        g_exiting=true;
        KillTimer(hwnd,TIMER_MONITOR);
        StopOverlay();
        Shell_NotifyIconW(NIM_DELETE,&g_nid);
        if (g_ui) DestroyWindow(g_ui);
        g_ui=nullptr;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
static void EnableDpiAwareness() {
    // Match actual desktop pixel coordinates, including displays with different DPI.
    typedef BOOL(WINAPI * SetCtxFn)(HANDLE);
    HMODULE user32=GetModuleHandleW(L"user32.dll");
    SetCtxFn setCtx=user32?reinterpret_cast<SetCtxFn>(GetProcAddress(user32,"SetProcessDpiAwarenessContext")):nullptr;
    if (!setCtx || !setCtx(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4)))) SetProcessDPIAware();
}
// Explicit CI-only lifecycle test with synthetic application names; no game is
// launched or inspected, no cursor samples are taken and settings are untouched.
static int OverlayLifecycleSelfTest(HINSTANCE instance) {
    g_instance=instance;
    EnableDpiAwareness();
    GdiplusStartupInput input;
    ULONG_PTR token=0;
    if (GdiplusStartup(&token,&input,nullptr)!=Ok) return 10;
    WNDCLASSW overlayClass={};
    overlayClass.lpfnWndProc=OverlayProc;
    overlayClass.hInstance=instance;
    overlayClass.lpszClassName=kOverlayClass;
    WNDCLASSW hostClass={};
    hostClass.lpfnWndProc=DefWindowProcW;
    hostClass.hInstance=instance;
    hostClass.lpszClassName=L"MouseTrailGamerLifecycleTestHost";
    int result=0;
    if (!RegisterClassW(&overlayClass) || !RegisterClassW(&hostClass)) result=11;
    if (!result) {
        g_trayWnd=CreateWindowExW(0,hostClass.lpszClassName,L"Lifecycle self-test",WS_OVERLAPPED,
            0,0,0,0,nullptr,nullptr,instance,nullptr);
        if (!g_trayWnd) result=12;
    }
    if (!result) {
        g_monitorTimer=SetTimer(g_trayWnd,TIMER_MONITOR,250,nullptr)!=0;
        if (!g_monitorTimer) result=13;
    }
    auto active=[]() { return g_overlay && IsWindow(g_overlay) && g_renderTimer &&
        g_memDC && g_dib && g_bitmap && g_graphics; };
    auto stopped=[](HWND previous) { return !g_overlay && (!previous || !IsWindow(previous)) &&
        !g_renderTimer && !g_memDC && !g_dib && !g_dibBits && !g_bitmap && !g_graphics &&
        g_points.empty() && g_sparkles.empty(); };
    if (!result) {
        g_games={L"MouseTrailCompatibilityTest.exe",L"SecondTestApplication.exe"};
        focusedName=g_games.front(); ApplyPolicy(true,{});
        if (!active()) result=14;
        else { for(int style=0;style<=RIBBON;++style){g_settings.style=style;g_points={{12,12,Now()},{55,55,Now()}};RenderFrame();} }
        HWND previous=g_overlay;
        if (!result) {
            g_points.push_back({0,0,Now()});
            g_sparkles.push_back({});
            focusedName=L"Other.exe"; ApplyPolicy(true,{g_games.front()});
            if (!stopped(previous)) result=15;
        }
        if (!result) {
            focusedName.clear(); ApplyPolicy(true,{});
            if (!stopped(nullptr)) result=16;
        }
        if (!result) {
            focusedName=g_games.front(); ApplyPolicy(true,{});
            if (!active()) result=17;
        }
        if (!result) {
            previous=g_overlay;
            ApplyPolicy(false,{});
            if (!stopped(previous)) result=18;
        }
        if (!result) {
            focusedName=g_games.front(); ApplyPolicy(true,{});
            if (!active()) result=19;
        }
        if (!result) {
            previous=g_overlay;
            g_settings.enabled=false;
            focusedName=g_games.front(); ApplyPolicy(true,{});
            if (!stopped(previous)) result=20;
        }
    }
    StopOverlay();
    if (g_trayWnd) {
        KillTimer(g_trayWnd,TIMER_MONITOR);
        DestroyWindow(g_trayWnd);
        g_trayWnd=nullptr;
    }
    GdiplusShutdown(token);
    return result;
}
int APIENTRY wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR commandLine,int) {
    if (commandLine && std::wcscmp(commandLine,L"--self-test-overlay")==0)
        return OverlayLifecycleSelfTest(instance);
    // CI smoke test does not create a window, read the cursor, or touch registry.
    if (commandLine && std::wcscmp(commandLine,L"--self-test")==0) {
        std::vector<std::wstring> names;
        if (!RunningNames(names) || names.empty()) return 2;
        if(!updates::selfTest()) return 5;
        auto games=gamer::Games();
        if(!gamer::Selected(games,L"FFXIV_DX11.EXE",false) || gamer::Selected(games,L"explorer.exe",false) ||
           !gamer::Selected({},L"explorer.exe",true) || gamer::Selected({},L"cod.exe",true) ||
           gamer::Selected({},L"",true) || gamer::Selected({},L"Wow.exe",false)) return 6;
        if (!gamer::Blocked(gamer::Defaults(),{L"ffxiv_dx11.exe"}).empty()) return 3;
        if (gamer::Blocked(gamer::Defaults(),{L"OVERWATCH.EXE"}).empty()) return 4;
        return 0;
    }
    bool startup=commandLine && std::wcscmp(commandLine,L"--startup")==0;
    HANDLE mutex=CreateMutexW(nullptr,TRUE,L"Local\\MouseTrailGamerSingleInstance");
    if (!mutex) return 1;
    if (GetLastError()==ERROR_ALREADY_EXISTS) {
        if (!startup) {
            HWND existing=FindWindowW(kTrayClass,L"MouseTrail Gamer Tray");
            if (existing) PostMessageW(existing,WM_SHOW_SETTINGS,0,0);
        }
        CloseHandle(mutex);return 0;
    }
    g_instance=instance;
    EnableDpiAwareness();
    LoadSettings();
    desktop=RegGetDW(L"Desktop",0)!=0;
    updates::automatic=RegGetDW(L"AutoUpdate",1)!=0;
    g_gamesReadable=ReadGames();
    if (!g_gamesReadable) g_games=gamer::Games();

    GdiplusStartupInput gdiplusInput;
    ULONG_PTR gdiplusToken=0;
    if (GdiplusStartup(&gdiplusToken,&gdiplusInput,nullptr)!=Ok) {CloseHandle(mutex);return 1;}
    g_bg=CreateSolidBrush(RGB(246,248,252));
    WNDCLASSW overlayClass={};
    overlayClass.lpfnWndProc=OverlayProc;
    overlayClass.hInstance=instance;
    overlayClass.lpszClassName=kOverlayClass;
    WNDCLASSW trayClass={};
    trayClass.lpfnWndProc=TrayProc;
    trayClass.hInstance=instance;
    trayClass.lpszClassName=kTrayClass;
    WNDCLASSW uiClass={};
    uiClass.lpfnWndProc=SettingsProc;
    uiClass.hInstance=instance;
    uiClass.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1));
    if (!uiClass.hIcon) uiClass.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    uiClass.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    uiClass.hbrBackground=g_bg;
    uiClass.lpszClassName=kUiClass;
    if (!RegisterClassW(&overlayClass) || !RegisterClassW(&trayClass) || !RegisterClassW(&uiClass)) {
        DeleteObject(g_bg);GdiplusShutdown(gdiplusToken);CloseHandle(mutex);return 1;
    }
    g_trayWnd=CreateWindowExW(0,kTrayClass,L"MouseTrail Gamer Tray",WS_OVERLAPPED,
        0,0,0,0,nullptr,nullptr,instance,nullptr);
    if (!g_trayWnd) {DeleteObject(g_bg);GdiplusShutdown(gdiplusToken);CloseHandle(mutex);return 1;}
    g_taskbarCreatedMsg=RegisterWindowMessageW(L"TaskbarCreated");
    AddTrayIcon();
    g_monitorTimer=SetTimer(g_trayWnd,TIMER_MONITOR,250,nullptr)!=0;
    // An initial successful policy check is required BEFORE creating the overlay.
    CheckPolicy();
    if(updates::automatic) updates::begin(false);
    if (!startup) ShowSettings();
    MSG msg={};
    while (GetMessageW(&msg,nullptr,0,0)>0) {
        if (g_ui && IsWindowVisible(g_ui) && IsDialogMessageW(g_ui,&msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    StopOverlay();
    if (g_font) DeleteObject(g_font);
    if (g_titleFont) DeleteObject(g_titleFont);
    if (g_sectionFont) DeleteObject(g_sectionFont);
    DeleteObject(g_bg);
    GdiplusShutdown(gdiplusToken);
    if(!updates::install()) MessageBoxW(nullptr,L"Não foi possível instalar a atualização. Confira a permissão da pasta e tente novamente.",L"MouseTrail Gamer",MB_ICONWARNING);
    CloseHandle(mutex);
    return 0;
}
