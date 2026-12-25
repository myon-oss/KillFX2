// KillFX.asi - efek kill 3D untuk GTA SA 1.0 US + SA-MP 0.3.7 R1
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <d3d9.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "synth.h"

struct Vec3 { float x, y, z; };
static Vec3 V(float x, float y, float z) { Vec3 v = { x, y, z }; return v; }

// ---------------------------------------------------------------- memori
static bool Readable(const void* p, size_t len) {
    MEMORY_BASIC_INFORMATION m;
    if (!p || !VirtualQuery(p, &m, sizeof(m))) return false;
    if (m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    return (const char*)p + len <= (const char*)m.BaseAddress + m.RegionSize;
}
template <class T> static T Read(uintptr_t a, T def = T()) {
    return Readable((void*)a, sizeof(T)) ? *(T*)a : def;
}

// ---------------------------------------------------------------- pengaturan
static HMODULE g_self;
static uintptr_t g_samp;
static char g_dir[MAX_PATH], g_nick[25];
static int g_testKey = VK_END, g_menuKey = VK_INSERT;
static const int STYLES = 16;
static std::vector<uint8_t> g_wav[SOUNDS][4];
static const int SOUND_MAX = SOUNDS + 3;       // OFF, OTOMATIS, ACAK, daftar, FILE
enum { O_ON, O_STYLE, O_COLOR, O_SIZE, O_TIME, O_COUNT, O_SOUND, O_VOL, O_FLASH, O_TEXT, O_FAST, O_N };
static int g_opt[O_N] = { 1, STYLES, 0, 100, 100, 100, 1, 80, 1, 1, 1 };
static const int OPT_MIN[O_N] = { 0, 0, 0, 50, 50, 50, 0, 0, 0, 0, 0 };
static const int OPT_MAX[O_N] = { 1, STYLES, 6, 200, 200, 200, SOUND_MAX, 100, 1, 1, 1 };
static const int OPT_STEP[O_N] = { 1, 1, 1, 10, 10, 10, 1, 10, 1, 1, 1 };
static const char* OPT_NAME[O_N] = { "PLUGIN", "EFEK", "WARNA", "UKURAN", "DURASI", "PARTIKEL", "SUARA", "VOLUME", "KILATAN", "TEKS", "DETEKSI CEPAT" };
static const char* STYLE_NAME[STYLES + 1] = { "KRISTAL", "PETIR", "API NERAKA", "LUBANG HITAM", "SAYAP MALAIKAT", "KEMBANG API", "PEDANG LANGIT", "BADAI ES", "IBLIS LAVA", "UFO CULIK",
    "METEOR", "TORNADO", "PALU RAKSASA", "GURITA LAUT", "MATRIX", "KUBURAN", "ACAK" };
static const char* SOUND_NAME[SOUND_MAX + 1] = { "OFF", "OTOMATIS", "ACAK", "KRISTAL", "PETIR", "API", "SEDOTAN VOID", "MALAIKAT",
    "PETASAN", "PEDANG", "ES", "IBLIS", "UFO", "KOIN", "HEADSHOT", "KACA PECAH", "GONG", "ARCADE", "METEOR", "ANGIN", "PALU", "GELEMBUNG", "DIGITAL", "LONCENG", "FILE SENDIRI" };
static const char* COLOR_NAME[7] = { "OTOMATIS", "BIRU", "HIJAU", "EMAS", "MERAH", "UNGU", "PUTIH" };
static const DWORD COLOR_VAL[7] = { 0, 0x00D8FF, 0x55FF66, 0xFFB000, 0xFF2244, 0xB050FF, 0xE0E8FF };
static const DWORD STYLE_COLOR[STYLES] = { 0x00D8FF, 0x7090FF, 0xFF6010, 0xA040FF, 0xFFD860, 0xFF40A0, 0xFFC830, 0x90E8FF, 0xFF5008, 0x60FF90, 0xFF7820, 0xB8C8D8, 0xFFD040, 0x30C0A0, 0x20FF40, 0x90A8FF };
static char g_ini[MAX_PATH + 16];

static void ClearSounds() {
    PlaySoundA(NULL, NULL, 0);              // hentikan dulu sebelum buffer dibuang
    for (int a = 0; a < SOUNDS; a++)
        for (int l = 0; l < 4; l++) g_wav[a][l].clear();
}
static void SaveConfig() {
    for (int i = 0; i < O_N; i++) {
        char v[16];
        snprintf(v, sizeof(v), "%d", g_opt[i]);
        WritePrivateProfileStringA("KillFX", OPT_NAME[i], v, g_ini);
    }
}

static void LoadConfig() {
    GetModuleFileNameA(g_self, g_dir, MAX_PATH);
    char* slash = strrchr(g_dir, '\\');
    if (slash) slash[1] = 0;
    snprintf(g_ini, sizeof(g_ini), "%sKillFX.ini", g_dir);
    const char* ini = g_ini;
    for (int i = 0; i < O_N; i++) {
        int v = GetPrivateProfileIntA("KillFX", OPT_NAME[i], g_opt[i], ini);
        g_opt[i] = v < OPT_MIN[i] ? OPT_MIN[i] : (v > OPT_MAX[i] ? OPT_MAX[i] : v);
    }
    g_menuKey = GetPrivateProfileIntA("KillFX", "MenuKey", VK_INSERT, ini);
    g_testKey = GetPrivateProfileIntA("KillFX", "TestKey", VK_END, ini);
    GetPrivateProfileStringA("KillFX", "Nick", "", g_nick, sizeof(g_nick), ini);
    if (!g_nick[0]) {                       // dari parameter launcher: -n Nama
        const char* p = strstr(GetCommandLineA(), " -n ");
        if (p) sscanf(p + 4, "%24s", g_nick);
    }
    if (!g_nick[0]) {                       // cadangan: registry SA-MP
        DWORD size = sizeof(g_nick) - 1;
        HKEY key;
        if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\SAMP", 0, KEY_READ, &key) == ERROR_SUCCESS) {
            RegQueryValueExA(key, "PlayerName", NULL, NULL, (BYTE*)g_nick, &size);
            RegCloseKey(key);
        }
    }
}

// ---------------------------------------------------------------- posisi korban
static uintptr_t LocalPed() { return Read<uintptr_t>(0xB7CD98); }
static bool EntityPos(uintptr_t e, Vec3& out) {
    if (!e) return false;
    uintptr_t m = Read<uintptr_t>(e + 0x14);
    uintptr_t a = m ? m + 0x30 : e + 0x4;
    if (!Readable((void*)a, sizeof(Vec3))) return false;
    out = *(Vec3*)a;
    return true;
}

typedef bool(__cdecl* CalcScreen_t)(const Vec3&, Vec3*, float*, float*, bool, bool);
static bool Project(const Vec3& world, Vec3& scr, float& ppu) {
    float w = 0, h = 0;
    if (!((CalcScreen_t)0x70CE30)(world, &scr, &w, &h, false, false) || scr.z < 0.5f) return false;
    ppu = w;                                // piksel per satu meter di kedalaman ini
    return true;
}

static Vec3 g_aimPos, g_hitPos;
static DWORD g_aimTime, g_hitTime;

static Vec3 VictimPos() {
    DWORD now = GetTickCount();
    if (g_aimTime && now - g_aimTime < 4000) return g_aimPos;
    if (g_hitTime && now - g_hitTime < 4000) return g_hitPos;
    Vec3 p = V(0, 0, 0);                    // cadangan: di depan kamera
    EntityPos(LocalPed(), p);
    uintptr_t cam = Read<uintptr_t>(0xB6F028 + 0x14);
    if (Readable((void*)cam, 0x40)) {
        Vec3 f = *(Vec3*)(cam + 0x10);
        p.x += f.x * 8; p.y += f.y * 8;
    }
    return p;
}

// ---------------------------------------------------------------- efek
struct Effect { bool on, needName; float age; Vec3 pos; int level, style; char victim[25]; };
static Effect g_fx[6];
static int g_next, g_streak;
static DWORD g_lastKill;

// ambil acak satu .wav dari folder KillFX_suara
static bool PlayOwnFile() {
    char pat[MAX_PATH + 32], file[MAX_PATH * 2];
    snprintf(pat, sizeof(pat), "%sKillFX_suara\\*.wav", g_dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return false;
    int count = 0;
    DWORD r = GetTickCount() / 13;
    do {
        if (++count == 1 || (r = r * 1103515245u + 12345u, (r >> 16) % count == 0))
            snprintf(file, sizeof(file), "%sKillFX_suara\\%s", g_dir, fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    PlaySoundA(file, NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
    return true;
}
static void PlayKillSound(int style, int level) {
    int mode = g_opt[O_SOUND];
    if (!mode) return;
    if (mode == SOUND_MAX && PlayOwnFile()) return;
    int id = style < 10 ? style : style + 5;  // OTOMATIS: sesuai efek
    if (mode == 2) id = (int)((GetTickCount() / 11) % SOUNDS);
    else if (mode >= 3 && mode < SOUND_MAX) id = mode - 3;
    std::vector<uint8_t>& w = g_wav[id][level];
    if (w.empty()) { PlaySoundA(NULL, NULL, 0); w = MakeKillWav(id, level, g_opt[O_VOL]); }
    PlaySoundA((LPCSTR)&w[0], NULL, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

static float Life(int style) { return style >= 10 ? 3.0f : style == 8 ? 4.4f : style == 9 ? 4.2f : style == 3 ? 3.8f : 2.5f; }

static void Spawn(const char* victim, const Vec3& pos, bool needName) {
    if (!g_opt[O_ON]) return;
    DWORD now = GetTickCount();
    g_streak = (g_lastKill && now - g_lastKill < 8000) ? g_streak + 1 : 1;
    g_lastKill = now;
    Effect& e = g_fx[g_next++ % 6];
    e.on = true; e.needName = needName; e.age = 0; e.pos = pos;
    e.level = g_streak > 4 ? 3 : g_streak - 1;
    e.style = g_opt[O_STYLE] >= STYLES ? (int)((now / 7) % STYLES) : g_opt[O_STYLE];
    snprintf(e.victim, sizeof(e.victim), "%s", victim);
    PlayKillSound(e.style, e.level);
}

static DWORD g_touched[1000];
static BYTE g_life[1000];                   // 0 tidak dikenal, 1 hidup, 2 mati

// Lacak target yang ditembak/dipukul; picu efek begitu animasi matinya mulai
static void TrackTargets(float sw, float sh) {
    uintptr_t me = LocalPed(), pool = Read<uintptr_t>(0xB74490);
    Vec3 mine;
    if (!EntityPos(me, mine) || !pool) return;
    uintptr_t objs = Read<uintptr_t>(pool), flags = Read<uintptr_t>(pool + 4);
    int size = Read<int>(pool + 8);
    if (size <= 0 || size > 1000 || !Readable((void*)flags, size)) return;
    DWORD now = GetTickCount();
    bool attacking = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    float best = sh * 0.18f, nearest = 1e9f;
    int aimed = -1;
    for (int i = 0; i < size; i++) {
        uintptr_t ped = objs + (uintptr_t)i * 0x7C4;
        Vec3 p, s; float ppu;
        if ((*(uint8_t*)(flags + i) & 0x80) || ped == me || !EntityPos(ped, p)) { g_life[i] = 0; g_touched[i] = 0; continue; }
        int st = Read<int>(ped + 0x530);
        bool dead = st == 54 || st == 55 || Read<float>(ped + 0x540, 100.0f) <= 0.0f;
        bool justDied = dead && g_life[i] == 1;
        g_life[i] = dead ? 2 : 1;
        float dx = p.x - mine.x, dy = p.y - mine.y, dz = p.z - mine.z;
        float dist = dx * dx + dy * dy + dz * dz;
        if (dist > 200.0f * 200.0f) continue;
        if (justDied && g_opt[O_FAST] && g_touched[i] && now - g_touched[i] < 2000) {
            g_touched[i] = 0;
            Spawn("", p, true);             // nama menyusul dari killfeed
        }
        if (dead) continue;
        if (Read<uintptr_t>(ped + 0x764) == me && dist < nearest) {
            nearest = dist; g_hitPos = p; g_hitTime = now;
        }
        if (attacking && Project(p, s, ppu)) {
            float d = sqrtf((s.x - sw / 2) * (s.x - sw / 2) + (s.y - sh / 2) * (s.y - sh / 2));
            if (d < best) { best = d; aimed = i; g_aimPos = p; g_aimTime = now; }
        }
    }
    if (aimed >= 0) g_touched[aimed] = now;
}

// ---------------------------------------------------------------- deteksi kill
#pragma pack(push, 1)
struct KillEntry { char killer[25], victim[25]; DWORD cKiller, cVictim; BYTE weapon; };
#pragma pack(pop)
static KillEntry g_prev[5];
static bool g_havePrev;

static void CheckKills() {
    uintptr_t info = Read<uintptr_t>(g_samp + 0x21A0EC);
    if (!info || !Readable((void*)(info + 4), sizeof(g_prev))) { g_havePrev = false; return; }
    KillEntry cur[5];
    memcpy(cur, (void*)(info + 4), sizeof(cur));
    if (g_havePrev) {
        int shift = 0;                      // entri baru masuk dari bawah, yang lama naik
        while (shift < 5 && memcmp(cur, g_prev + shift, (5 - shift) * sizeof(KillEntry))) shift++;
        for (int i = 5 - shift; i < 5; i++) {
            char killer[25] = {0}, victim[25] = {0};
            memcpy(killer, cur[i].killer, 24);
            memcpy(victim, cur[i].victim, 24);
            if (!victim[0] || cur[i].weapon >= 200) continue;   // 200/201 = join/leave
            if (!strcmp(victim, g_nick)) { g_streak = 0; g_lastKill = 0; }
            else if (!strcmp(killer, g_nick)) {
                Effect* wait = NULL;        // sudah muncul lewat deteksi cepat?
                for (int k = 0; k < 6; k++)
                    if (g_fx[k].on && g_fx[k].needName && g_fx[k].age < 3 && (!wait || g_fx[k].age > wait->age))
                        wait = &g_fx[k];
                if (wait) { snprintf(wait->victim, sizeof(wait->victim), "%s", victim); wait->needName = false; }
                else Spawn(victim, VictimPos(), false);
            }
        }
    }
    memcpy(g_prev, cur, sizeof(cur));
    g_havePrev = true;
}

// ---------------------------------------------------------------- menggambar
struct Vtx { float x, y, z, rhw; DWORD c; };
static IDirect3DDevice9* g_dev;

static DWORD Col(DWORD rgb, float a) {
    if (a < 0) a = 0;
    if (a > 1) a = 1;
    return ((DWORD)(a * 255) << 24) | rgb;
}
static void Tri(float x1, float y1, float x2, float y2, float x3, float y3, DWORD a, DWORD b, DWORD c) {
    Vtx v[3] = { { x1, y1, 0, 1, a }, { x2, y2, 0, 1, b }, { x3, y3, 0, 1, c } };
    g_dev->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, v, sizeof(Vtx));
}
static void Rect(float x, float y, float w, float h, DWORD top, DWORD bottom) {
    Tri(x, y, x + w, y, x, y + h, top, top, bottom);
    Tri(x + w, y, x + w, y + h, x, y + h, top, bottom, bottom);
}
static void Line2D(float x1, float y1, float x2, float y2, float t, DWORD c) {
    float dx = x2 - x1, dy = y2 - y1, len = sqrtf(dx * dx + dy * dy);
    if (len < 0.1f) return;
    float nx = -dy / len * t, ny = dx / len * t;
    DWORD edge = c & 0x00FFFFFF;            // tepi transparan = efek glow
    Tri(x1, y1, x2, y2, x1 + nx, y1 + ny, c, c, edge);
    Tri(x2, y2, x2 + nx, y2 + ny, x1 + nx, y1 + ny, c, edge, edge);
    Tri(x1, y1, x2, y2, x1 - nx, y1 - ny, c, c, edge);
    Tri(x2, y2, x2 - nx, y2 - ny, x1 - nx, y1 - ny, c, edge, edge);
}
static Vec3 g_origin;
static float g_scale = 1;
static bool ProjectFx(const Vec3& p, Vec3& out, float& ppu) {
    Vec3 q = V(g_origin.x + (p.x - g_origin.x) * g_scale, g_origin.y + (p.y - g_origin.y) * g_scale,
               g_origin.z - 0.95f + (p.z - g_origin.z + 0.95f) * g_scale);
    return Project(q, out, ppu);
}
static void Line3D(const Vec3& a, const Vec3& b, float width, DWORD c) {
    Vec3 sa, sb; float pa, pb;
    if (!ProjectFx(a, sa, pa) || !ProjectFx(b, sb, pb)) return;
    float t = width * g_scale * (pa + pb) * 0.5f;
    if (t < 1.0f) t = 1.0f;
    if (t > 40.0f) t = 40.0f;
    Line2D(sa.x, sa.y, sb.x, sb.y, t, c);
}
static Vec3 Around(const Vec3& o, float r, float ang, float z) {
    return V(o.x + cosf(ang) * r, o.y + sinf(ang) * r, o.z + z);
}

static void Tri3D(const Vec3& a, const Vec3& b, const Vec3& c, DWORD ca, DWORD cb, DWORD cc) {
    Vec3 x, y, z; float p;
    if (ProjectFx(a, x, p) && ProjectFx(b, y, p) && ProjectFx(c, z, p)) Tri(x.x, x.y, y.x, y.y, z.x, z.y, ca, cb, cc);
}
static void Ring(const Vec3& c, float rad, float w, DWORD col) {
    for (int i = 0; i < 36; i++)
        Line3D(Around(c, rad, i * 6.2831853f / 36, 0), Around(c, rad, (i + 1) * 6.2831853f / 36, 0), w, col);
}
static void Shards(const Vec3& o, float t, int n, float power, float grav, float size, DWORD col, float a) {
    for (int i = 0; i < n; i++) {
        float ang = i * 2.39996f, sp = power * (0.5f + (i % 7) * 0.13f), up = power * (0.5f + (i % 5) * 0.3f);
        float z = up * t - grav * t * t;
        if (z < -0.9f) z = -0.9f;
        Vec3 c = Around(o, sp * (1 - expf(-t * 1.8f)), ang, z);
        float spin = t * 9 + i;
        Tri3D(Around(c, size, spin, 0), Around(c, size, spin + 2.1f, size * 0.6f), Around(c, size, spin + 4.2f, -size * 0.6f),
              Col(0xFFFFFF, a), Col(col, a), Col(col, a * 0.5f));
    }
}

static float Sat(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static Vec3 g_right;                        // arah kanan layar, agar figur menghadap kamera
static void FaceCamera(const Vec3& o) {
    g_right = V(1, 0, 0);
    uintptr_t cam = Read<uintptr_t>(0xB6F028 + 0x14);
    if (!Readable((void*)cam, 0x40)) return;
    Vec3 c = *(Vec3*)(cam + 0x30);
    float dx = o.x - c.x, dy = o.y - c.y, len = sqrtf(dx * dx + dy * dy);
    if (len > 0.01f) g_right = V(dy / len, -dx / len, 0);
}
static Vec3 At(const Vec3& c, float x, float z) { return V(c.x + g_right.x * x, c.y + g_right.y * x, c.z + z); }
static void Blend(bool glow) { g_dev->SetRenderState(D3DRS_DESTBLEND, glow ? D3DBLEND_ONE : D3DBLEND_INVSRCALPHA); }
static void Limb(const Vec3& c, float x1, float z1, float x2, float z2, float w, DWORD col) {
    Line3D(At(c, x1, z1), At(c, x2, z2), w, col);
}
// siluet jiwa korban; k = ukuran, kick = gerakan meronta
static void Soul(const Vec3& c, float k, float kick, DWORD col, float a) {
    DWORD body = Col(0x101018, a), rim = Col(col, a);
    for (int pass = 0; pass < 2; pass++) {
        float w = (pass ? 0.07f : 0.13f) * k;
        DWORD q = pass ? body : rim;
        Limb(c, 0, 0.25f * k, 0, -0.35f * k, w * 1.5f, q);
        Limb(c, 0, 0.47f * k, 0, 0.63f * k, w * 1.5f, q);
        Limb(c, 0, 0.2f * k, -0.3f * k, 0.85f * k, w, q);
        Limb(c, 0, 0.2f * k, 0.3f * k, 0.85f * k, w, q);
        Limb(c, 0, -0.35f * k, (-0.2f + kick) * k, -0.95f * k, w, q);
        Limb(c, 0, -0.35f * k, (0.2f + kick) * k, -0.95f * k, w, q);
    }
}
static void Disc(const Vec3& c, float r, DWORD in, DWORD out) {
    for (int i = 0; i < 32; i++)
        Tri3D(c, Around(c, r, i * TAU / 32, 0), Around(c, r, (i + 1) * TAU / 32, 0), in, out, out);
}

static void SceneDemon(const Vec3& o, float t) {
    const Vec3 g = V(o.x, o.y, o.z - 0.9f);
    float open = Sat(t * 2.5f) * Sat((4.4f - t) * 2), a = Sat((4.4f - t) * 3);
    float rise = Sat((t - 1.0f) / 0.9f), drag = Sat((t - 2.7f) / 0.9f);
    Blend(false);
    Disc(g, 2.3f * open, Col(0xFFC020, 0.95f), Col(0x801000, 0.9f));       // kolam lava
    Blend(true);
    Ring(g, 2.3f * open, 0.13f, Col(0xFF3000, a));
    for (int i = 0; i < 26; i++) {                                          // gelembung & bara
        float k = fmodf(t * 0.8f + i * 0.173f, 1.0f);
        Vec3 p = Around(g, 2.0f * open * fmodf(i * 0.618f, 1.0f), i * 2.4f, k * (i % 3 ? 0.35f : 2.6f));
        Line3D(p, V(p.x, p.y, p.z + 0.08f), 0.09f * (1 - k), Col(0xFFA000, (1 - k) * a));
    }
    Vec3 soul = V(o.x, o.y, g.z + 1.7f - drag * 2.3f);
    float shake = t < 2.5f ? sinf(t * 11) * 0.18f : 0;
    float soulA = a * (1 - Sat((drag - 0.75f) * 4));
    Blend(false);
    if (t < 2.45f)                                                          // rantai
        for (int side = -1; side <= 1; side += 2)
            for (int i = 0; i < 11; i++) {
                float x1 = side * (0.3f + i * 0.11f), z1 = 0.85f + i * 0.24f;
                Line3D(At(soul, x1, z1), At(soul, x1 + side * 0.08f, z1 + 0.18f), i % 2 ? 0.07f : 0.035f, Col(0xB0B0B8, Sat(t * 4)));
            }
    Soul(soul, 1, shake, 0xFF7020, soulA);
    if (rise > 0) {                                                         // iblis
        Vec3 d = V(o.x - g_right.y * 0.6f, o.y + g_right.x * 0.6f, g.z - 2.6f + rise * 3.4f - drag * 3.6f);
        DWORD dk = Col(0x1A0306, a * 0.96f), red = Col(0xC01008, a);
        for (int side = -1; side <= 1; side += 2) {
            float flap = sinf(t * 5) * 0.25f;
            Tri3D(At(d, side * 0.4f, 0.8f), At(d, side * 2.6f, 2.2f + flap), At(d, side * 1.7f, 0.1f), dk, red, dk);   // sayap
            Tri3D(At(d, side * 0.25f, 1.9f), At(d, side * 0.5f, 1.75f), At(d, side * 0.85f, 2.6f), dk, dk, red);        // tanduk
        }
        Tri3D(At(d, -0.9f, 1.2f), At(d, 0.9f, 1.2f), At(d, 0, -0.9f), dk, dk, red);   // badan
        Tri3D(At(d, -0.45f, 1.9f), At(d, 0.45f, 1.9f), At(d, 0, 1.05f), dk, dk, dk);  // kepala
        Blend(true);
        for (int side = -1; side <= 1; side += 2)
            Limb(d, side * 0.28f, 1.68f, side * 0.1f, 1.58f, 0.07f, Col(0xFFE000, a));  // mata
        Limb(d, -0.2f, 1.32f, 0.2f, 1.32f, 0.04f, Col(0xFF3000, a));                    // mulut
        float grab = Sat((t - 1.8f) / 0.65f);
        for (int side = -1; side <= 1; side += 2) {                                     // tangan & cakar
            Vec3 sh = At(d, side * 0.75f, 1.05f), idle = At(d, side * 1.5f, 0.7f), hold = At(soul, side * 0.22f, -0.05f);
            Vec3 h = V(idle.x + (hold.x - idle.x) * grab, idle.y + (hold.y - idle.y) * grab, idle.z + (hold.z - idle.z) * grab);
            Line3D(sh, h, 0.16f, Col(0xA01008, a));
            for (int f = -1; f <= 1; f++)
                Line3D(h, At(h, -side * 0.25f, f * 0.16f), 0.045f, Col(0xFF6020, a));
        }
    }
    Blend(true);
    if (t > 3.5f) {                                                         // cipratan penutup
        float k = t - 3.5f;
        Ring(g, 0.5f + k * 5, 0.15f, Col(0xFFB000, 1 - k));
        Shards(o, k, 40, 2.8f, 4.9f, 0.11f, 0xFF5000, Sat(1 - k));
    }
}

static void SceneVoid(const Vec3& o, float t, int n, DWORD col) {
    const Vec3 c = V(o.x, o.y, o.z + 1.4f);
    float grow = Sat(t * 1.5f) * (1 - Sat((t - 2.35f) * 6));
    for (int i = 0; i < n * 3 && t < 2.55f; i++) {                          // materi tersedot
        float k = fmodf(t * (0.7f + t * 0.3f) + i * 0.0731f, 1.0f), r = 4.0f * (1 - k), a = i * 2.4f + k * 6 + t * 3;
        Line3D(Around(c, r, a, sinf(i * 1.7f) * r * 0.35f), Around(c, r * 0.8f, a + 0.4f, sinf(i * 1.7f) * r * 0.28f),
               0.05f, Col(i % 4 ? col : 0x40C0FF, k * Sat(t * 3)));
    }
    for (int r = 0; r < 5; r++)                                             // cakram akresi
        Ring(V(c.x, c.y, c.z + sinf(t * 3 + r) * 0.05f), (0.75f + r * 0.2f) * grow, 0.09f, Col(r ? col : 0xFFFFFF, 1 - r * 0.17f));
    float suck = Sat((t - 0.5f) / 1.8f);
    Blend(false);
    if (suck < 1) {                                                         // jiwa berputar lalu lenyap
        Vec3 p = Around(c, 1.6f * (1 - suck), t * 2 + suck * suck * 14, -1.4f * (1 - suck));
        Soul(p, 1 - suck * 0.9f, sinf(t * 13) * 0.3f, col, Sat(t * 4));
    }
    for (int i = 0; i < 3; i++) Disc(V(c.x, c.y, c.z + (i - 1) * 0.18f * grow), (i == 1 ? 0.65f : 0.5f) * grow, Col(0, 1), Col(0, 1));
    Blend(true);
    if (t > 2.55f) {                                                        // meledak
        float k = t - 2.55f;
        for (int i = 0; i < 3; i++) Ring(V(c.x, c.y, c.z - i * 0.1f), k * (7 - i * 1.6f), 0.18f, Col(i ? col : 0xFFFFFF, Sat(1 - k)));
        Shards(c, k, n * 2, 4.5f, 2.0f, 0.12f, col, Sat(1 - k));
    }
}

static void SceneUfo(const Vec3& o, float t, DWORD col) {
    const Vec3 g = V(o.x, o.y, o.z - 0.9f);
    float in = Sat(t / 0.7f), out = Sat((t - 3.3f) / 0.5f), a = 1 - Sat((t - 3.8f) * 3);
    Vec3 u = V(o.x + (1 - in) * 6, o.y, o.z + 4.2f + sinf(t * 4) * 0.12f + out * out * 14);
    float beam = Sat((t - 0.7f) * 3) * (1 - Sat((t - 3.0f) * 4));
    for (int i = 0; i < 20; i++) {
        float a1 = i * TAU / 20, a2 = (i + 1) * TAU / 20;
        DWORD c1 = Col(col, beam * 0.3f), c0 = Col(col, beam * 0.04f);
        Tri3D(Around(u, 0.4f, a1, -0.3f), Around(g, 1.3f, a1, 0), Around(g, 1.3f, a2, 0), c1, c0, c0);
    }
    for (int i = 0; i < 4; i++) {
        float k = fmodf(t + i * 0.25f, 1.0f);
        Ring(V(g.x, g.y, g.z + k * 4.5f), 1.3f - k * 0.9f, 0.05f, Col(col, beam * (1 - k)));
    }
    float lift = Sat((t - 1.0f) / 1.9f);
    Blend(false);
    if (lift < 1) Soul(V(o.x, o.y, o.z + lift * 4), 1 - lift * 0.5f, sinf(t * 14) * 0.25f, col, beam);
    for (int i = 0; i < 24; i++) {                                          // badan piring
        float a1 = i * TAU / 24, a2 = (i + 1) * TAU / 24;
        DWORD m = Col(i % 2 ? 0x8890A0 : 0x606878, a), d = Col(0x303440, a);
        Tri3D(V(u.x, u.y, u.z + 0.35f), Around(u, 1.7f, a1, 0), Around(u, 1.7f, a2, 0), m, m, m);
        Tri3D(V(u.x, u.y, u.z - 0.35f), Around(u, 1.7f, a1, 0), Around(u, 1.7f, a2, 0), d, d, d);
    }
    Blend(true);
    for (int i = 0; i < 10; i++) {
        Vec3 p = Around(u, 1.6f, i * TAU / 10 + t * 3, 0);
        Line3D(p, V(p.x, p.y, p.z + 0.1f), 0.09f, Col((i + (int)(t * 8)) % 2 ? 0xFFFF40 : 0xFF40C0, a));
    }
    Ring(V(u.x, u.y, u.z + 0.3f), 0.6f, 0.12f, Col(col, a));
    if (out > 0) Line3D(V(u.x, u.y, o.z + 4.2f), u, 0.25f, Col(0xFFFFFF, (1 - out) * a));
}

static void SceneExtra(int style, const Vec3& o, float t, int n, DWORD col) {
    const Vec3 g = V(o.x, o.y, o.z - 0.9f);
    const float a = Sat((3.0f - t) * 2);
    switch (style) {
    case 10: {                              // meteor
        if (t < 0.6f) {
            float k = 1 - t / 0.6f;
            Vec3 p = At(g, 6 * k, 12 * k + 0.3f);
            Line3D(p, At(g, 9 * k + 1, 18 * k + 1.8f), 0.45f, Col(col, 0.8f));
            Line3D(p, At(p, 0.2f, 0.3f), 0.6f, Col(0xFFF0A0, 1));
        } else {
            float k = t - 0.6f;
            Ring(g, k * 7, 0.22f, Col(col, Sat(1 - k)));
            Line3D(g, At(g, 0, 3 * Sat(k * 5)), 1.2f * Sat(1 - k), Col(0xFFB040, Sat(1 - k)));
            Shards(o, k, n * 2, 4.0f, 4.9f, 0.16f, col, a);
        }
        break; }
    case 11: {                              // tornado
        float grow = Sat(t * 2);
        for (int i = 0; i < 26; i++) {
            float z = i * 0.2f, r = (0.25f + z * 0.33f) * grow, sp = t * 9 + i * 0.8f;
            Vec3 c = At(V(g.x, g.y, g.z + z), sinf(t * 3 + z) * z * 0.12f, 0);
            for (int j = 0; j < 3; j++)
                Line3D(Around(c, r, sp + j * TAU / 3, 0), Around(c, r, sp + j * TAU / 3 + 1.3f, 0.12f), 0.07f, Col(col, a * 0.7f));
        }
        Blend(false);
        Soul(Around(V(g.x, g.y, g.z + 1 + t), 0.9f, t * 7, 0), 0.7f, sinf(t * 15) * 0.4f, col, a);
        Blend(true);
        break; }
    case 12: {                              // palu raksasa
        float k = Sat(t / 0.45f), ang = (1 - k * k) * 1.5708f, len = 3.6f;
        Vec3 pivot = At(g, -len, 0.45f), head = At(pivot, len * cosf(ang), len * sinf(ang));
        Line3D(pivot, head, 0.14f, Col(0x906030, a));
        for (int i = -2; i <= 2; i++)
            Line3D(At(head, i * 0.24f, -0.45f), At(head, i * 0.24f, 0.75f), 0.16f, Col(col, a));
        if (t > 0.45f) {
            float h = t - 0.45f;
            Ring(g, h * 6, 0.18f, Col(0xFFFFFF, Sat(1 - h)));
            for (int i = 0; i < 9; i++)
                Line3D(g, Around(g, 2.5f * Sat(h * 6), i * TAU / 9, 0.03f), 0.06f, Col(col, a));
            for (int i = 0; i < 5; i++) {   // bintang pusing
                Vec3 p = Around(V(o.x, o.y, o.z + 1.9f), 0.7f, h * 5 + i * TAU / 5, 0);
                Line3D(At(p, -0.14f, 0), At(p, 0.14f, 0), 0.05f, Col(0xFFFF40, a));
                Line3D(At(p, 0, -0.14f), At(p, 0, 0.14f), 0.05f, Col(0xFFFF40, a));
            }
        }
        break; }
    case 13: {                              // gurita laut
        float rise = Sat(t * 1.6f) * (1 - Sat((t - 2.2f) * 1.6f));
        Blend(false);
        Disc(g, 2.2f * Sat(t * 3) * a, Col(0x041828, 0.95f), Col(0x10607A, 0.85f));
        Soul(V(o.x, o.y, g.z + 1.1f - Sat((t - 1.8f) * 1.3f) * 2), 0.9f, sinf(t * 12) * 0.3f, col, 1 - Sat((t - 2.3f) * 4));
        for (int j = 0; j < 6; j++) {
            Vec3 prev = Around(g, 1.6f, j * TAU / 6, 0);
            for (int i = 1; i <= 12; i++) {
                float k = i / 12.0f, r = 1.6f * (1 - k * rise) + 0.25f + sinf(t * 6 + i * 0.7f + j) * 0.18f;
                Vec3 p = Around(g, r, j * TAU / 6 + k * k * 2.5f, k * 2.6f * rise);
                Line3D(prev, p, 0.17f * (1 - k * 0.8f), Col(i % 2 ? 0x7A2868 : 0x93367C, a));
                prev = p;
            }
        }
        Blend(true);
        Ring(g, 0.5f + fmodf(t, 1.0f) * 2, 0.06f, Col(col, a * (1 - fmodf(t, 1.0f))));
        break; }
    case 14: {                              // matrix
        for (int i = 0; i < n * 2 + 20; i++) {
            Vec3 p = Around(g, 0.3f + (i % 8) * 0.2f, i * 2.4f, 4 - fmodf(t * (2 + i % 3) + i * 0.37f, 4.0f));
            for (int j = 0; j < 4; j++)
                Line3D(V(p.x, p.y, p.z + j * 0.17f), V(p.x, p.y, p.z + j * 0.17f + 0.09f), 0.05f,
                       Col(j ? col : 0xE0FFE0, a * (1 - j * 0.23f)));
        }
        for (int i = 0; i < 16; i++) {      // tubuh pecah jadi blok glitch
            float x = sinf(i * 9.7f + (int)(t * 12)) * Sat(t - 0.3f) * 1.2f, z = i * 0.11f - 0.7f + Sat(t - 1.2f) * (i % 5) * 0.5f;
            Line3D(At(o, x - 0.22f, z), At(o, x + 0.22f, z), 0.06f, Col(i % 3 ? col : 0xFFFFFF, a));
        }
        break; }
    default: {                              // kuburan + hantu
        float up = Sat(t * 3);
        Blend(false);
        DWORD stone = Col(0x808890, a), dark = Col(0x50545C, a);
        Vec3 l = At(g, -0.55f, 0), r = At(g, 0.55f, 0), tl = At(g, -0.55f, 1.3f * up), tr = At(g, 0.55f, 1.3f * up);
        Tri3D(l, r, tr, dark, dark, stone);
        Tri3D(l, tr, tl, dark, stone, stone);
        Tri3D(tl, tr, At(g, 0, 1.75f * up), stone, stone, stone);
        Line3D(At(g, 0, 0.45f * up), At(g, 0, 1.35f * up), 0.07f, Col(0x202028, a));
        Line3D(At(g, -0.27f, 1.05f * up), At(g, 0.27f, 1.05f * up), 0.07f, Col(0x202028, a));
        Blend(true);
        if (t > 0.6f) {
            float k = t - 0.6f, ga = a * Sat(k * 2) * 0.7f;
            Vec3 h = At(V(o.x, o.y, o.z + 0.7f + k * 1.1f), sinf(k * 5) * 0.35f, 0);
            Tri3D(At(h, -0.4f, 0), At(h, 0.4f, 0), At(h, 0, 0.6f), Col(col, ga), Col(col, ga), Col(0xFFFFFF, ga));
            for (int i = -1; i <= 1; i++)
                Tri3D(At(h, i * 0.27f - 0.14f, 0), At(h, i * 0.27f + 0.14f, 0), At(h, i * 0.3f + sinf(t * 8 + i) * 0.1f, -0.5f),
                      Col(col, ga), Col(col, ga), Col(col, 0));
            Line3D(At(h, -0.13f, 0.28f), At(h, -0.11f, 0.33f), 0.07f, Col(0xFFFFFF, ga));
            Line3D(At(h, 0.13f, 0.28f), At(h, 0.11f, 0.33f), 0.07f, Col(0xFFFFFF, ga));
        }
        for (int i = 0; i < 14; i++)        // kabut
            Ring(Around(g, 1.3f, i * 2.4f + t * 0.3f, 0.05f), 0.3f, 0.08f, Col(0x506080, a * 0.3f));
        break; }
    }
}

static void DrawWorld(const Effect& e, DWORD col) {
    const float PI2 = 6.2831853f;
    const float t = e.age * 100.0f / g_opt[O_TIME];
    const float fade = t < 1.6f ? 1 : 1 - (t - 1.6f) / 0.9f;
    const float boom = 1 - (1 - (t < 1 ? t : 1)) * (1 - (t < 1 ? t : 1));
    const int n = (20 + e.level * 8) * g_opt[O_COUNT] / 100;
    const Vec3 o = e.pos, g = V(o.x, o.y, o.z - 0.95f);
    g_origin = o;
    FaceCamera(o);
    g_scale = g_opt[O_SIZE] / 100.0f * (1 + e.level * 0.12f);
    // kejutan awal: langsung terlihat di frame pertama
    if (t < 0.6f) Ring(V(g.x, g.y, g.z + 0.05f), 0.6f + t * 6, 0.1f, Col(col, 1 - t / 0.6f));
    if (t < 0.25f) Line3D(g, V(g.x, g.y, g.z + 2.5f), 0.7f, Col(0xFFFFFF, 1 - t * 4));

    switch (e.style) {
    case 0:                                 // kristal
        Shards(o, t, n + 8, 2.6f, 4.9f, 0.12f, col, fade);
        for (int i = 0; i < 4; i++) {
            Vec3 c = V(o.x, o.y, o.z + 1.2f + t * 0.35f);
            Vec3 p = Around(c, 0.34f, t * 3 + i * PI2 / 4, 0), q = Around(c, 0.34f, t * 3 + (i + 1) * PI2 / 4, 0);
            Line3D(p, q, 0.035f, Col(col, fade));
            Line3D(p, V(c.x, c.y, c.z + 0.55f), 0.035f, Col(0xFFFFFF, fade));
            Line3D(p, V(c.x, c.y, c.z - 0.55f), 0.035f, Col(col, fade));
        }
        break;
    case 1:                                 // petir
        for (int b = 0; b < 3 + e.level; b++) {
            Vec3 prev = Around(g, b * 0.4f, b * 2.4f, 0);
            int frame = (int)(t * 14);
            for (int i = 1; i <= 12; i++) {
                float j = sinf((i + b * 13 + frame * 7) * 12.9898f) * 0.55f;
                float k = sinf((i * 3 + b + frame * 5) * 78.233f) * 0.55f;
                Vec3 next = V(g.x + j, g.y + k, g.z + i * 0.9f);
                float a = t < 1.2f ? (frame % 3 ? 1.0f : 0.35f) : 0;
                Line3D(prev, next, 0.13f, Col(col, a));
                Line3D(prev, next, 0.035f, Col(0xFFFFFF, a));
                prev = next;
            }
        }
        Shards(o, t, n / 2, 3.0f, 4.9f, 0.05f, col, fade);
        break;
    case 2:                                 // api neraka
        for (int i = 0; i < n * 2; i++) {
            float k = fmodf(t * 1.6f + i * 0.137f, 1.0f), r = (0.2f + (i % 9) * 0.11f) * (1 - k * 0.6f);
            Vec3 p = Around(g, r * (0.5f + boom), i * 2.4f + k, k * 2.8f);
            Line3D(p, V(p.x, p.y, p.z + 0.4f), 0.16f * (1 - k), Col(k < 0.3f ? 0xFFE060 : col, (1 - k) * fade));
        }
        Ring(V(g.x, g.y, g.z + 0.05f), 1.4f * boom, 0.2f, Col(0xFF2000, fade));
        break;
    case 3: SceneVoid(o, t, n + 10, col); break;
    case 8: SceneDemon(o, t); break;
    case 9: SceneUfo(o, t, col); break;
    case 10: case 11: case 12: case 13: case 14: case 15: SceneExtra(e.style, o, t, n, col); break;
    case 4:                                 // sayap malaikat
        for (int side = -1; side <= 1; side += 2)
            for (int i = 0; i < 11; i++) {
                float flap = sinf(t * 7) * 0.25f, rise = t * 0.8f, len = 0.5f + sinf(i * 0.3f) * 1.3f;
                Vec3 root = V(o.x + side * 0.1f, o.y, o.z + 0.3f + rise);
                Vec3 tip = V(o.x + side * len * boom * cosf(flap), o.y, root.z + (0.9f - i * 0.16f) * boom + flap);
                Line3D(root, tip, 0.06f, Col(i % 2 ? col : 0xFFFFFF, fade * 0.8f));
            }
        Ring(V(o.x, o.y, o.z + 1.5f + t * 0.8f), 0.4f, 0.06f, Col(0xFFE070, fade));
        break;
    case 5:                                 // kembang api
        for (int b = 0; b < 3; b++) {
            float k = t - b * 0.3f;
            if (k < 0 || k > 1.3f) continue;
            Vec3 c = V(o.x + (b - 1) * 1.2f, o.y, o.z + 1.8f + b * 0.6f);
            DWORD bc = b == 0 ? col : (b == 1 ? 0x40E0FF : 0xFFE040);
            for (int i = 0; i < n + 16; i++) {
                float u = 1 - 2 * (i + 0.5f) / (n + 16), r = sqrtf(1 - u * u), ang = i * 2.39996f;
                float d = 2.0f * (1 - expf(-k * 4)), d0 = d * 0.75f;
                Line3D(V(c.x + r * cosf(ang) * d0, c.y + r * sinf(ang) * d0, c.z + u * d0 - k * k),
                       V(c.x + r * cosf(ang) * d, c.y + r * sinf(ang) * d, c.z + u * d - k * k),
                       0.04f, Col(bc, 1 - k / 1.3f));
            }
        }
        break;
    case 6: {                               // pedang langit
        float z = t < 0.18f ? 6 * (1 - t / 0.18f) : 0;
        Vec3 tip = V(g.x, g.y, g.z + z), guard = V(g.x, g.y, tip.z + 2.0f);
        Line3D(tip, guard, 0.14f, Col(col, fade));
        Line3D(tip, guard, 0.04f, Col(0xFFFFFF, fade));
        Line3D(V(g.x - 0.55f, g.y, guard.z), V(g.x + 0.55f, g.y, guard.z), 0.09f, Col(col, fade));
        Line3D(guard, V(g.x, g.y, guard.z + 0.55f), 0.08f, Col(0xFFFFFF, fade));
        for (int i = 0; i < 8 && t > 0.18f; i++)
            Line3D(V(g.x, g.y, g.z + 0.05f), Around(g, 2.6f * boom, i * PI2 / 8 + 0.3f, 0.05f), 0.07f, Col(col, fade));
        Shards(o, t, n, 2.4f, 4.9f, 0.08f, col, fade);
        break; }
    default:                                // badai es
        for (int i = 0; i < 12; i++) {
            float ang = i * PI2 / 12, h = (0.7f + (i % 3) * 0.5f) * (t < 0.15f ? t / 0.15f : 1);
            Vec3 tip = Around(g, 1.6f, ang, h);
            Tri3D(Around(g, 1.0f, ang - 0.16f, 0), Around(g, 1.0f, ang + 0.16f, 0), tip,
                  Col(col, fade * 0.3f), Col(col, fade * 0.3f), Col(0xFFFFFF, fade));
        }
        for (int i = 0; i < n * 2; i++) {
            Vec3 p = Around(g, 0.3f + (i % 11) * 0.18f, i * 2.4f + t * 4, fmodf(i * 0.173f + t * 0.5f, 3.0f));
            Line3D(p, V(p.x, p.y, p.z + 0.07f), 0.035f, Col(0xFFFFFF, fade));
        }
        break;
    }
}

// font 5x7 (kolom), 0-9 lalu A-Z
static const BYTE FONT[36][5] = {
 {62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},{24,20,18,127,16},{39,69,69,69,57},
 {60,74,73,73,48},{1,113,9,5,3},{54,73,73,73,54},{6,73,73,41,30},
 {126,17,17,17,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},{127,9,9,9,1},
 {62,65,73,73,122},{127,8,8,8,127},{0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
 {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},
 {70,73,73,73,49},{1,1,127,1,1},{63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},
 {7,8,112,8,7},{97,81,73,69,67}
};
static void Text(const char* s, float cx, float y, float px, DWORD c) {
    float x = cx - (strlen(s) * 6 - 1) * px / 2;
    for (; *s; s++, x += 6 * px) {
        int ch = (unsigned char)*s, g = -1;
        if (ch >= '0' && ch <= '9') g = ch - '0';
        else if (ch >= 'A' && ch <= 'Z') g = ch - 'A' + 10;
        else if (ch >= 'a' && ch <= 'z') g = ch - 'a' + 10;
        if (g < 0) {                        // simbol
            if (ch == '-') Rect(x, y + 3 * px, 5 * px, px, c, c);
            else if (ch == '.') Rect(x + 2 * px, y + 6 * px, px, px, c, c);
            else if (ch == '<') Tri(x + 4 * px, y, x + 4 * px, y + 7 * px, x, y + 3.5f * px, c, c, c);
            else if (ch == '>') Tri(x + px, y, x + px, y + 7 * px, x + 5 * px, y + 3.5f * px, c, c, c);
            else if (ch != ' ') Rect(x, y + 6 * px, 5 * px, px, c, c);
            continue;
        }
        for (int i = 0; i < 5; i++)
            for (int j = 0; j < 7; j++)
                if (FONT[g][i] & (1 << j)) Rect(x + i * px, y + j * px, px, px, c, c);
    }
}

static const char* TITLES[4] = { "ELIMINATED", "DOUBLE KILL", "TRIPLE KILL", "RAMPAGE" };
static bool g_menu;
static int g_sel;

static DWORD FxColor(const Effect& e) { return g_opt[O_COLOR] ? COLOR_VAL[g_opt[O_COLOR]] : STYLE_COLOR[e.style]; }

static void DrawHud(const Effect& e, float sw, float sh) {
    const float t = e.age * 100.0f / g_opt[O_TIME];
    const DWORD color = FxColor(e);
    float flash = 1 - t / 0.45f;
    if (g_opt[O_FLASH] && flash > 0) {
        DWORD on = Col(color, flash * 0.55f), off = Col(color, 0);
        Rect(0, 0, sw, sh * 0.2f, on, off);
        Rect(0, sh * 0.8f, sw, sh * 0.2f, off, on);
    }
    if (!g_opt[O_TEXT] || t >= 2.5f) return;
    float a = t > 1.9f ? (2.5f - t) / 0.6f : 1;
    float pop = t < 0.2f ? 1 + (0.2f - t) * 4 : 1;
    float px = sh / 170.0f * pop, y = sh * 0.68f, cx = sw / 2;
    Line2D(cx - sw * 0.2f * a, y - px * 3, cx + sw * 0.2f * a, y - px * 3, sh / 250, Col(color, a));
    Text(TITLES[e.level], cx + px * 0.6f, y + px * 0.6f, px, Col(color, a * 0.6f));
    Text(TITLES[e.level], cx, y, px, Col(0xFFFFFF, a));
    Text(e.victim, cx, y + px * 10, sh / 360.0f, Col(color, a));
}

static void DrawMenu(float sw, float sh) {
    float px = sh / 400.0f, row = px * 12, w = px * 230, x = sw * 0.04f, y = sh * 0.2f;
    Rect(x, y, w, row * (O_N + 4), Col(0x101420, 0.9f), Col(0x05070C, 0.9f));
    Text("KILLFX MENU", x + w / 2, y + row * 0.5f, px * 1.5f, Col(0x00D8FF, 1));
    for (int i = 0; i < O_N; i++) {
        float ry = y + row * (i + 2);
        if (i == g_sel) Rect(x, ry - px * 2, w, row, Col(0x2060C0, 0.8f), Col(0x103060, 0.8f));
        char val[32];
        if (i == O_STYLE) snprintf(val, sizeof(val), "< %s >", STYLE_NAME[g_opt[i]]);
        else if (i == O_SOUND) snprintf(val, sizeof(val), "< %s >", SOUND_NAME[g_opt[i]]);
        else if (i == O_COLOR) snprintf(val, sizeof(val), "< %s >", COLOR_NAME[g_opt[i]]);
        else if (OPT_MAX[i] == 1) snprintf(val, sizeof(val), "< %s >", g_opt[i] ? "ON" : "OFF");
        else snprintf(val, sizeof(val), "< %d >", g_opt[i]);
        Text(OPT_NAME[i], x + w * 0.27f, ry, px, Col(0xFFFFFF, 1));
        Text(val, x + w * 0.73f, ry, px, Col(0xFFD860, 1));
    }
    Text("PANAH - ENTER TES - INSERT TUTUP", x + w / 2, y + row * (O_N + 2.8f), px * 0.8f, Col(0x90A0B0, 1));
}

static bool Pressed(int key, bool focus) {
    static bool was[256];
    bool down = focus && (GetAsyncKeyState(key & 255) & 0x8000);
    bool hit = down && !was[key & 255];
    was[key & 255] = down;
    return hit;
}
static void Test() {
    Vec3 p = V(0, 0, 0);
    EntityPos(LocalPed(), p);
    uintptr_t cam = Read<uintptr_t>(0xB6F028 + 0x14);
    if (Readable((void*)cam, 0x40)) { Vec3 f = *(Vec3*)(cam + 0x10); p.x += f.x * 6; p.y += f.y * 6; }
    Spawn("PLAYER TEST", p, false);
}
static void HandleKeys(bool focus) {
    if (Pressed(g_menuKey, focus)) { g_menu = !g_menu; if (!g_menu) SaveConfig(); }
    if (Pressed(g_testKey, focus)) Test();
    bool up = Pressed(VK_UP, focus), down = Pressed(VK_DOWN, focus);
    bool left = Pressed(VK_LEFT, focus), right = Pressed(VK_RIGHT, focus), ok = Pressed(VK_RETURN, focus);
    if (!g_menu) return;
    if (up) g_sel = (g_sel + O_N - 1) % O_N;
    if (down) g_sel = (g_sel + 1) % O_N;
    if (left || right) {
        int v = g_opt[g_sel] + (right ? OPT_STEP[g_sel] : -OPT_STEP[g_sel]);
        if (v > OPT_MAX[g_sel]) v = OPT_MIN[g_sel];
        if (v < OPT_MIN[g_sel]) v = OPT_MAX[g_sel];
        g_opt[g_sel] = v;
        if (g_sel == O_VOL) ClearSounds();
        SaveConfig();
    }
    if (ok) Test();
}

static void Render(IDirect3DDevice9* dev) {
    static DWORD last = GetTickCount();
    DWORD now = GetTickCount();
    float dt = (now - last) / 1000.0f;
    last = now;
    if (dt > 0.1f) dt = 0.1f;
    if (Read<BYTE>(0xBA67A4)) return;       // menu pause terbuka
    float sw = (float)Read<int>(0xC17044), sh = (float)Read<int>(0xC17048);
    if (sw <= 0 || sh <= 0) return;

    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    bool focus = pid == GetCurrentProcessId();
    if (focus) TrackTargets(sw, sh);
    CheckKills();
    HandleKeys(focus);

    bool any = false;
    for (int i = 0; i < 6; i++) {
        if (!g_fx[i].on) continue;
        g_fx[i].age += dt;
        if (g_fx[i].age > Life(g_fx[i].style) * g_opt[O_TIME] / 100.0f) g_fx[i].on = false; else any = true;
    }
    if (!any && !g_menu) return;

    IDirect3DStateBlock9* state = NULL;
    if (FAILED(dev->CreateStateBlock(D3DSBT_ALL, &state))) return;
    IDirect3DSurface9 *oldRt = NULL, *back = NULL;
    dev->GetRenderTarget(0, &oldRt);
    dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back);
    if (back) dev->SetRenderTarget(0, back);
    bool began = SUCCEEDED(dev->BeginScene());
    g_dev = dev;
    dev->SetPixelShader(NULL);
    dev->SetVertexShader(NULL);
    dev->SetTexture(0, NULL);
    dev->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
    dev->SetRenderState(D3DRS_ZENABLE, FALSE);
    dev->SetRenderState(D3DRS_LIGHTING, FALSE);
    dev->SetRenderState(D3DRS_FOGENABLE, FALSE);
    dev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    dev->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    dev->SetRenderState(D3DRS_STENCILENABLE, FALSE);
    dev->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
    dev->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    dev->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    dev->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
    dev->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    dev->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
    dev->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    dev->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
    dev->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);

    dev->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);          // cahaya menyala
    for (int i = 0; i < 6; i++) if (g_fx[i].on) DrawWorld(g_fx[i], FxColor(g_fx[i]));
    dev->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);  // HUD
    Effect* newest = &g_fx[(g_next + 5) % 6];
    if (newest->on) DrawHud(*newest, sw, sh);
    if (g_menu) DrawMenu(sw, sh);

    if (began) dev->EndScene();
    if (oldRt) { dev->SetRenderTarget(0, oldRt); oldRt->Release(); }
    if (back) back->Release();
    state->Apply();
    state->Release();                       // tidak menahan resource, aman saat alt-tab
}

// ---------------------------------------------------------------- hook
typedef HRESULT(STDMETHODCALLTYPE* Present_t)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
static Present_t g_present;

static HRESULT STDMETHODCALLTYPE HookPresent(IDirect3DDevice9* d, const RECT* a, const RECT* b, HWND c, const RGNDATA* r) {
    Render(d);
    return g_present(d, a, b, c, r);
}
static void Patch(void** slot, void* fn) {
    DWORD old;
    if (VirtualProtect(slot, sizeof(void*), PAGE_EXECUTE_READWRITE, &old)) {
        *slot = fn;
        VirtualProtect(slot, sizeof(void*), old, &old);
    }
}

static DWORD WINAPI Init(LPVOID) {
    while (!(g_samp = (uintptr_t)GetModuleHandleA("samp.dll"))) Sleep(200);
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(g_samp + ((IMAGE_DOS_HEADER*)g_samp)->e_lfanew);
    if (nt->OptionalHeader.AddressOfEntryPoint != 0x31DF13) return 0;   // bukan 0.3.7 R1
    while (!Read<uintptr_t>(g_samp + 0x21A0EC) || !Read<uintptr_t>(0xC97C28)) Sleep(200);
    Sleep(1000);
    LoadConfig();
    void** slot = *(void***)Read<uintptr_t>(0xC97C28) + 17;            // Present
    g_present = (Present_t)*slot;
    Patch(slot, (void*)HookPresent);
    for (;;) {                              // pasang lagi jika D3D mengembalikan vtable
        Sleep(1000);
        if (*slot == (void*)g_present) Patch(slot, (void*)HookPresent);
    }
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = module;
        DisableThreadLibraryCalls(module);
        HANDLE t = CreateThread(NULL, 0, Init, NULL, 0, NULL);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
