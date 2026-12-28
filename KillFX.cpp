// KillFX.asi - efek kill 3D untuk GTA SA 1.0 US + SA-MP 0.3.7 R1
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <objidl.h>
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")
#include <d3d9.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "sfx.h"
#include "mesh3d.h"
#include "anim.h"
#include "shatter.h"
#include "skins.h"

struct Vec3 { float x, y, z; };
static Vec3 V(float x, float y, float z) { Vec3 v = { x, y, z }; return v; }

// ---------------------------------------------------------------- memori
static float NowSec() {                     // jam presisi tinggi: gerak partikel tidak tersendat
    static LARGE_INTEGER freq, start;
    LARGE_INTEGER now;
    if (!freq.QuadPart) { QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&start); }
    QueryPerformanceCounter(&now);
    return (float)fmod((double)(now.QuadPart - start.QuadPart) / (double)freq.QuadPart, 3600.0);
}
static bool Readable(const void* p, size_t len) {
    static const char* lo[16];
    static const char* hi[16];
    static DWORD stamp;
    static int next;
    const DWORD now = GetTickCount() / 8;
    if (now != stamp) { stamp = now; memset(hi, 0, sizeof(hi)); }
    const char* a = (const char*)p;
    for (int i = 0; i < 16; i++)
        if (a >= lo[i] && a + len <= hi[i]) return true;
    MEMORY_BASIC_INFORMATION m;
    if (!p || !VirtualQuery(p, &m, sizeof(m))) return false;
    if (m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    if (a + len > (const char*)m.BaseAddress + m.RegionSize) return false;
    lo[next] = (const char*)m.BaseAddress;
    hi[next] = lo[next] + m.RegionSize;
    next = (next + 1) % 16;
    return true;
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
enum { O_ON, O_STYLE, O_COLOR, O_SIZE, O_TIME, O_COUNT, O_SOUND, O_VOL, O_FLASH, O_TEXT, O_FAST, O_REAL, O_CLONE, O_HUE, O_BRIGHT, O_AURA, O_QUAL, O_SKIN, O_GUN, O_VICTIM, O_BODY, O_CLEAN, O_WSKIN, O_SHAKE, O_SHOT, O_HIDE, O_SHAKEPWR, O_FUNNY, O_MSCALE, O_MX, O_MY, O_N };
static int g_opt[O_N] = { 1, STYLES, 0, 100, 100, 100, 1, 80, 1, 0, 1, 1, 1, 30, 100, 1, 1, 0, 0, 1, 1, 1, 1, 1, 1, 1, 100, 1, 90, 40, 500 };
static const int OPT_MIN[O_N] = { 0, 0, 0, 50, 50, 50, 0, 0, 0, 0, 0, 0, 0, 0, 50, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 20, 0, 60, 0, 0 };
static const int OPT_MAX[O_N] = { 1, STYLES, 2, 200, 200, 200, SOUND_MAX, 100, 1, 1, 1, 1, 1, 359, 150, 6, 2, 4, 1, 1, 6, 1, 6, 1, 1, 1, 200, 1, 130, 1000, 1000 };
static const int OPT_STEP[O_N] = { 1, 1, 1, 10, 10, 10, 1, 10, 1, 1, 1, 1, 1, 10, 10, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 10, 1, 10, 1, 1 };
static const char* OPT_NAME[O_N] = { "PLUGIN", "EFEK", "WARNA", "UKURAN", "DURASI", "PARTIKEL", "SUARA", "VOLUME", "KILATAN", "JUDUL KILL", "DETEKSI CEPAT", "EFEK ASLI GTA", "DUPLIKAT KORBAN", "HUE", "KECERAHAN", "WARNA TEMBAKAN", "KUALITAS", "SKIN", "HOLOGRAM GUN", "KORBAN BERCAHAYA", "EFEK BADAN", "MODE ELEGAN", "SKIN SENJATA", "GETAR LAYAR", "EFEK TEMBAKAN", "SEMBUNYIKAN MAYAT", "KEKUATAN GETAR", "SUARA KOCAK", "UKURAN MENU", "MENU X", "MENU Y" };
static const char* STYLE_NAME[STYLES + 1] = { "KRISTAL", "PETIR", "API NERAKA", "LUBANG HITAM", "SAYAP MALAIKAT", "KEMBANG API", "PEDANG LANGIT", "BADAI ES", "IBLIS JURANG", "UFO CULIK",
    "METEOR", "TORNADO", "PALU RAKSASA", "GURITA JURANG", "MATRIX", "KUBURAN", "ACAK" };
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

static int g_spawnPed = -1, g_aimPed = -1, g_hitPed = -1;
static Vec3 g_aimPos, g_hitPos;
static Vec3 g_seen[1000], g_before[1000];
static DWORD g_jumpTime[1000];
static int g_source;                        // 0 tebakan, 1 nama, 2 bidikan, 3 peluru
static DWORD g_aimTime, g_hitTime;

static Vec3 VictimPos() {
    DWORD now = GetTickCount();
    g_spawnPed = -1;
    g_source = 3;
    if (g_hitTime && now - g_hitTime < 1500) { g_spawnPed = g_hitPed; return g_hitPos; }
    g_source = 2;
    if (g_aimTime && now - g_aimTime < 4000) { g_spawnPed = g_aimPed; return g_aimPos; }
    g_source = 3;
    if (g_hitTime && now - g_hitTime < 4000) { g_spawnPed = g_hitPed; return g_hitPos; }
    g_source = 0;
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
struct Effect { bool on, needName; float age; Vec3 pos; int level, style; char victim[25]; unsigned fired;
                int ped; uintptr_t clone; BYTE cloneFlag; uintptr_t hidden; Vec3 right; };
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
    if (w.empty()) { PlaySoundA(NULL, NULL, 0); w = MakeKillWav(id, level, g_opt[O_VOL], g_opt[O_TIME] / 100.0f, g_opt[O_FUNNY] != 0); }
    PlaySoundA((LPCSTR)&w[0], NULL, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

static float Life(int style) {
    static const float LIFE[16] = { 3.9f, 3.2f, 3.2f, 3.8f, 4.3f, 3.8f, 2.5f, 3.9f, 4.4f, 4.3f, 3.4f, 3.0f, 3.4f, 4.2f, 3.2f, 3.6f };
    return LIFE[style & 15];
}

static int PedByName(const char* name) {
    size_t n = strlen(name);
    uintptr_t info = Read<uintptr_t>(g_samp + 0x21A0F8), pools = Read<uintptr_t>(info + 0x3CD);
    uintptr_t players = Read<uintptr_t>(pools + 0x18), pool = Read<uintptr_t>(0xB74490);
    if (!n || n > 24 || !info || !pools || !players || !pool) return -1;
    uintptr_t objs = Read<uintptr_t>(pool);
    int size = Read<int>(pool + 8);
    for (int id = 0; id < 1004; id++) {
        uintptr_t rp = Read<uintptr_t>(players + 0x2E + id * 4);
        if (!rp) continue;
        for (int off = 0x10; off >= 0x0C; off -= 4) {   // std::string nama
            uintptr_t str = rp + off;
            if (Read<DWORD>(str + 0x10) != n) continue;
            uintptr_t text = Read<DWORD>(str + 0x14) > 15 ? Read<uintptr_t>(str) : str;
            if (!Readable((void*)text, n) || memcmp((void*)text, name, n)) continue;
            uintptr_t actor = Read<uintptr_t>(Read<uintptr_t>(rp));
            uintptr_t ped = Read<uintptr_t>(actor + 0x2A4);
            if (ped < objs || (ped - objs) % 0x7C4 || (int)((ped - objs) / 0x7C4) >= size) return -1;
            return (int)((ped - objs) / 0x7C4);
        }
    }
    return -1;
}

// ---------------------------------------------------------------- duplikat karakter korban
typedef void*(__cdecl* PedNew_t)(unsigned);
typedef void(__thiscall* PedCtor_t)(void*, int, unsigned);
typedef void(__cdecl* World_t)(void*);
typedef void(__thiscall* Method_t)(void*);
typedef void(__thiscall* Delete_t)(void*, int);

static int PoolIndex(uintptr_t ped) {
    uintptr_t pool = Read<uintptr_t>(0xB74490), objs = Read<uintptr_t>(pool);
    if (!objs || ped < objs || (ped - objs) % 0x7C4) return -1;
    int i = (int)((ped - objs) / 0x7C4);
    return i < Read<int>(pool + 8) ? i : -1;
}
static BYTE PoolFlag(int i) { return Read<BYTE>(Read<uintptr_t>(Read<uintptr_t>(0xB74490) + 4) + i, 0x80); }

static void Place(uintptr_t ped, const Vec3& p) {
    uintptr_t m = Read<uintptr_t>(ped + 0x14);
    uintptr_t a = m ? m + 0x30 : ped + 0x4;
    if (!Readable((void*)a, sizeof(Vec3))) return;
    *(Vec3*)a = p;
    if (Readable((void*)(ped + 0x44), sizeof(Vec3))) *(Vec3*)(ped + 0x44) = V(0, 0, 0);   // tanpa gravitasi
    if (m && Read<uintptr_t>(ped + 0x18)) {
        ((Method_t)0x446F90)((void*)ped);       // CEntity::UpdateRwMatrix
        ((Method_t)0x532B00)((void*)ped);       // CEntity::UpdateRwFrame
    }
}
static void* g_cloneVt[64];
static void** g_pedVt;
static void __fastcall Idle(void*, void*) {}
static void Freeze(uintptr_t ped) {
    void** vt = *(void***)ped;
    if (vt == g_cloneVt || !Readable(vt, sizeof(g_cloneVt))) return;
    g_pedVt = vt;
    memcpy(g_cloneVt, vt, sizeof(g_cloneVt));
    g_cloneVt[10] = (void*)Idle;            // ProcessControl: tanpa AI, jalan, dan gravitasi
    g_cloneVt[11] = (void*)Idle;            // ProcessCollision
    g_cloneVt[12] = (void*)Idle;            // ProcessShift
    *(void***)ped = g_cloneVt;
}
static uintptr_t MakeClone(int source, const Vec3& pos, BYTE& flag) {
    if (!g_opt[O_CLONE] || source < 0) return 0;
    uintptr_t src = Read<uintptr_t>(Read<uintptr_t>(0xB74490)) + (uintptr_t)source * 0x7C4;
    unsigned model = Read<WORD>(src + 0x22);
    if (!model || model >= 20000 || Read<BYTE>(0x8E4CC0 + model * 20 + 0x10) != 1) return 0;   // skin belum dimuat
    void* mem = ((PedNew_t)0x5E4720)(0x79C);
    if (!mem) return 0;
    ((PedCtor_t)0x5DDB70)(mem, 4, model);       // CCivilianPed
    uintptr_t ped = (uintptr_t)mem;
    *(BYTE*)(ped + 0x484) = 2;                  // milik skrip: tidak dihapus otomatis oleh game
    *(DWORD*)(ped + 0x1C) &= ~1u;               // tanpa tabrakan
    Place(ped, pos);
    ((World_t)0x563220)(mem);                   // CWorld::Add
    Freeze(ped);
    int i = PoolIndex(ped);
    flag = i >= 0 ? PoolFlag(i) : 0x80;
    return ped;
}
static bool CloneAlive(const Effect& e) {
    int i = e.clone ? PoolIndex(e.clone) : -1;
    return i >= 0 && PoolFlag(i) == e.cloneFlag;
}
static void ShowPed(Effect& e) {
    if (e.hidden && PoolIndex(e.hidden) >= 0 && Readable((void*)(e.hidden + 0x1C), 4)) *(DWORD*)(e.hidden + 0x1C) |= 0x80u;
    e.hidden = 0;
}
static void Release(Effect& e) {
    ShowPed(e);
    if (CloneAlive(e)) {
        if (*(void***)e.clone == g_cloneVt) *(void***)e.clone = g_pedVt;
        ((World_t)0x563280)((void*)e.clone);    // CWorld::Remove
        ((Delete_t)(*(void***)e.clone)[0])((void*)e.clone, 1);
    }
    e.clone = 0;
}
static bool IsClone(uintptr_t ped) {
    for (int i = 0; i < 6; i++)
        if (g_fx[i].clone == ped) return true;
    return false;
}
static bool Lifts(int style) { return style >= 0; }      // semua efek punya gerakan

// tempelkan pusat efek ke tanah (pusat badan = 1 m di atas tanah)
static float GroundZ(const Vec3& p) {
    bool found = false;
    float z = ((float(__cdecl*)(float, float, float, bool*, void**))0x5696C0)(p.x, p.y, p.z + 0.5f, &found, NULL);
    return found ? z + 1.0f : p.z;
}

// posisi tempat ped itu mati (bukan tempat dia respawn)
static bool DeathPos(int i, Vec3& out) {
    if (i < 0 || i >= 1000 || !EntityPos(Read<uintptr_t>(Read<uintptr_t>(0xB74490)) + i * 0x7C4, out)) return false;
    if (g_jumpTime[i] && GetTickCount() - g_jumpTime[i] < 8000) out = g_before[i];
    return true;
}

static Vec3 CameraRight(const Vec3& o);
static void Spawn(const char* victim, const Vec3& pos, bool needName) {
    if (!g_opt[O_ON]) return;
    DWORD now = GetTickCount();
    g_streak = (g_lastKill && now - g_lastKill < 8000) ? g_streak + 1 : 1;
    g_lastKill = now;
    Effect& e = g_fx[g_next++ % 6];
    Release(e);
    e.on = true; e.fired = 0;
    { int named = PedByName(victim); e.ped = named >= 0 ? named : g_spawnPed; }
    g_spawnPed = -1;
     e.needName = needName; e.age = 0; e.pos = pos;
    e.level = g_streak > 4 ? 3 : g_streak - 1;
    e.style = g_opt[O_STYLE] >= STYLES ? (int)((now / 7) % STYLES) : g_opt[O_STYLE];
    snprintf(e.victim, sizeof(e.victim), "%s", victim);
    int named = PedByName(victim);
    if (named >= 0) { Vec3 real; if (DeathPos(named, real)) { e.pos = real; g_source = 1; } }
    e.pos.z = GroundZ(e.pos);
    e.right = CameraRight(e.pos);              // dikunci: efek tidak ikut berputar saat Anda pindah
    if (Lifts(e.style)) e.clone = MakeClone(e.ped, e.pos, e.cloneFlag);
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
        if ((*(uint8_t*)(flags + i) & 0x80) || ped == me || IsClone(ped) || !EntityPos(ped, p)) { g_life[i] = 0; g_touched[i] = 0; continue; }
        int st = Read<int>(ped + 0x530);
        bool dead = st == 54 || st == 55 || Read<float>(ped + 0x540, 100.0f) <= 0.0f;
        bool justDied = dead && g_life[i] == 1;
        g_life[i] = dead ? 2 : 1;
        float mx = p.x - g_seen[i].x, my = p.y - g_seen[i].y, mz = p.z - g_seen[i].z;
        if (mx * mx + my * my + mz * mz > 15 * 15) { g_before[i] = g_seen[i]; g_jumpTime[i] = now; }    // respawn / teleport
        g_seen[i] = p;
        float dx = p.x - mine.x, dy = p.y - mine.y, dz = p.z - mine.z;
        float dist = dx * dx + dy * dy + dz * dz;
        if (dist > 200.0f * 200.0f) continue;
        if (justDied && g_opt[O_FAST] && g_touched[i] && now - g_touched[i] < 2000) {
            g_touched[i] = 0;
            g_spawnPed = i; Spawn("", p, true);   // nama menyusul dari killfeed
        }
        if (dead) continue;
        if (Read<uintptr_t>(ped + 0x764) == me && dist < nearest) {
            nearest = dist; g_hitPos = p; g_hitTime = now; g_hitPed = i;
        }
        if (attacking && Project(p, s, ppu)) {
            float chx = Read<float>(0xB6EC14, 0.53f), chy = Read<float>(0xB6EC10, 0.4f);
            if (!(chx > 0.3f && chx < 0.7f)) chx = 0.53f;
            if (!(chy > 0.3f && chy < 0.7f)) chy = 0.4f;
            float d = sqrtf((s.x - sw * chx) * (s.x - sw * chx) + (s.y - sh * chy) * (s.y - sh * chy));
            if (d < best) { best = d; aimed = i; g_aimPos = p; g_aimTime = now; g_aimPed = i; }
        }
    }
    if (aimed >= 0) g_touched[aimed] = now;
}

// ---------------------------------------------------------------- partikel asli GTA SA 1.0 US
// Hanya visual: tidak ada damage. Sumber nama: effects.fxp
struct FxEvent { int style; float at; const char* name; float dx, dz, life; };
static const FxEvent EVENTS[] = {
    
    { 1, 0, "explosion_small", 0, -0.8f, 2 }, { 1, 0, "shootlight", 0, 1, 1 }, 
    { 2, 0, "explosion_molotov", 0, -0.9f, 3 }, { 2, 0, "fire_large", 0, -0.9f, 2.3f },
    { 3, 0, "riot_smoke", 0, -0.5f, 2 }, { 3, 2.55f, "explosion_large", 0, 0.8f, 3 },
    { 4, 0, "smoke_flare", 0, -0.9f, 2 },
    { 5, 0, "explosion_small", 0, 1.8f, 2 }, { 5, 0.3f, "explosion_small", 1.2f, 2.8f, 2 }, { 5, 0.6f, "explosion_small", -1.2f, 3.4f, 2 },
    { 6, 0.18f, "explosion_medium", 0, -0.8f, 2.5f },
    
    { 8, 0.4f, "riot_smoke", 0, -1.2f, 3 }, { 8, 3.5f, "explosion_fuel_car", 0, -0.9f, 3 },
    { 9, 0.9f, "heli_dust", 0, -0.9f, 2 }, { 9, 3.5f, "explosion_small", 0, 4.2f, 2 },
    { 10, 0.6f, "explosion_fuel_car", 0, -0.9f, 4 }, { 10, 0.6f, "fire_med", 0, -0.9f, 2.2f },
    { 11, 0, "heli_dust", 0, -0.9f, 2.8f }, { 11, 0.2f, "riot_smoke", 0, -0.9f, 2.5f },
    { 12, 0.55f, "explosion_small", 0, -0.2f, 2 }, { 12, 1.35f, "explosion_small", 0, -0.7f, 2 }, { 12, 2.35f, "explosion_medium", 0, -0.9f, 2.5f },
    { 13, 0, "riot_smoke", 0, -1.2f, 2.5f }, { 13, 2.95f, "explosion_small", 0, -0.9f, 2 },
    { 14, 0, "shootlight", 0, 0.5f, 1 },
    { 15, 0, "smoke_flare", 0, -0.9f, 2.8f }, { 15, 0, "explosion_small", 0, -0.9f, 2 },
};
struct LiveFx { void* sys; DWORD until; };
static LiveFx g_live[48];
typedef void*(__thiscall* CreateFx_t)(void*, const char*, Vec3*, void*, unsigned char);
typedef void(__thiscall* FxCall_t)(void*);

static void UpdateNative() {
    DWORD now = GetTickCount();
    for (int i = 0; i < 48; i++)
        if (g_live[i].sys && (int)(now - g_live[i].until) >= 0) {
            ((FxCall_t)0x4AA3F0)(g_live[i].sys);        // FxSystem_c::Kill
            g_live[i].sys = NULL;
        }
    if (!g_opt[O_REAL]) return;
    for (int i = 0; i < 6; i++) {
        Effect& e = g_fx[i];
        if (!e.on) continue;
        int n = 0;
        for (int k = 0; k < (int)(sizeof(EVENTS) / sizeof(EVENTS[0])); k++) {
            const FxEvent& ev = EVENTS[k];
            if (ev.style != e.style) continue;
            unsigned bit = 1u << n++;
            if ((e.fired & bit) || e.age < ev.at * g_opt[O_TIME] / 100.0f) continue;
            if (g_opt[O_CLEAN] && n > 1 && e.style != 12) continue;              // elegan: satu partikel GTA per efek
            e.fired |= bit;
            int slot = 0;
            while (slot < 48 && g_live[slot].sys) slot++;
            if (slot == 48) continue;
            Vec3 p = V(e.pos.x + ev.dx, e.pos.y, e.pos.z + ev.dz);
            void* sys = ((CreateFx_t)0x4A9BE0)((void*)0xA9AE80, ev.name, &p, NULL, 1);
            if (!sys) continue;
            ((FxCall_t)0x4AA2F0)(sys);                  // FxSystem_c::Play
            g_live[slot].sys = sys;
            g_live[slot].until = now + (DWORD)(ev.life * 1000);
        }
    }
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
                if (wait) {
                    snprintf(wait->victim, sizeof(wait->victim), "%s", victim); wait->needName = false;
                    int named = PedByName(victim);
                    if (named >= 0 && named != wait->ped) {
                        wait->ped = named;
                        Vec3 at; if (DeathPos(named, at)) { wait->pos = at; wait->pos.z = GroundZ(at); g_source = 1; }
                        Release(*wait);
                        if (Lifts(wait->style)) wait->clone = MakeClone(named, wait->pos, wait->cloneFlag);
                    }
                }
                else { Vec3 at = VictimPos(); Spawn(victim, at, false); }
            }
        }
    }
    memcpy(g_prev, cur, sizeof(cur));
    g_havePrev = true;
}

// ---------------------------------------------------------------- menggambar
struct Vtx { float x, y, z, rhw; DWORD c; float u, v; };
static IDirect3DDevice9* g_dev;
static float g_sh = 720;
enum { TX_WHITE, TX_GLOW, TX_SMOKE, TX_STAR, TX_ROCK, TX_SKIN, TX_METAL, TX_FEATHER, TX_ART, TX_SKIN1 = TX_ART, TX_FONT = TX_ART + 6, TX_SEALS, TX_CARDS, TX_MENU, TX_N };
static float g_rhw = 1;
static IDirect3DTexture9* g_tex[TX_N];
static std::vector<Vtx> g_batch;

static int g_cur = TX_WHITE;
static float g_z = 0;                       // kedalaman 0..1 untuk z-buffer
static float g_near = 0.3f, g_far = 800.0f;
static float ZOf(float depth) { return depth > g_near ? g_far / (g_far - g_near) * (1 - g_near / depth) : 0; }

static float Clamp1(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static float Noise(int x, int y) {
    unsigned n = x * 374761393u + y * 668265263u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return (n & 0xFFFF) / 65535.0f;
}
static float Smooth(float x, float y) {
    int ix = (int)x, iy = (int)y;
    float fx = x - ix, fy = y - iy;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    float a = Noise(ix, iy) + (Noise(ix + 1, iy) - Noise(ix, iy)) * fx;
    float b = Noise(ix, iy + 1) + (Noise(ix + 1, iy + 1) - Noise(ix, iy + 1)) * fx;
    return a + (b - a) * fy;
}
// tekstur dibuat lewat kode; pool MANAGED aman saat alt-tab
static float g_adv[96];                     // lebar tiap huruf di atlas font
static void LoadArt(IDirect3DDevice9* dev) {
    static const char* FILES[TX_N - TX_ART] = { "skin1", "skin2", "skin3", "skin4", "skin5", "skin6", "font", "seals", "cards", "menu" };
    static ULONG_PTR token;
    if (!token) {
        Gdiplus::GdiplusStartupInput in;
        if (Gdiplus::GdiplusStartup(&token, &in, NULL) != Gdiplus::Ok) return;
    }
    char dir[MAX_PATH];
    GetModuleFileNameA(g_self, dir, MAX_PATH);
    char* slash = strrchr(dir, '\\');
    if (slash) slash[1] = 0;
    for (int k = 0; k < TX_N - TX_ART; k++) {
        char file[MAX_PATH + 64];
        wchar_t wide[MAX_PATH + 64];
        snprintf(file, sizeof(file), "%sKillFX_art\\%s.png", dir, FILES[k]);
        g_tex[TX_ART + k] = NULL;
        if (GetFileAttributesA(file) == INVALID_FILE_ATTRIBUTES) continue;
        MultiByteToWideChar(CP_ACP, 0, file, -1, wide, MAX_PATH + 64);
        Gdiplus::Bitmap bmp(wide);
        if (bmp.GetLastStatus() != Gdiplus::Ok) continue;
        UINT w = bmp.GetWidth(), h = bmp.GetHeight();
        Gdiplus::Rect area(0, 0, w, h);
        Gdiplus::BitmapData data;
        if (bmp.LockBits(&area, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &data) != Gdiplus::Ok) continue;
        D3DLOCKED_RECT lr;
        IDirect3DTexture9* tex = NULL;
        if (SUCCEEDED(dev->CreateTexture(w, h, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &tex, NULL)) && SUCCEEDED(tex->LockRect(0, &lr, NULL, 0))) {
            for (UINT y = 0; y < h; y++)
                memcpy((BYTE*)lr.pBits + (int)y * lr.Pitch, (BYTE*)data.Scan0 + (int)y * data.Stride, w * 4);
            tex->UnlockRect(0);
            g_tex[TX_ART + k] = tex;
        }
        if (TX_ART + k == TX_FONT && g_tex[TX_FONT])
            for (int c = 0; c < 96; c++) {          // ukur lebar huruf dari alfa
                int last = 0;
                for (int x = 0; x < 64; x++)
                    for (int y = 0; y < 64; y += 2) {
                        const BYTE* px = (const BYTE*)data.Scan0 + ((c / 16) * 64 + y) * data.Stride + ((c % 16) * 64 + x) * 4;
                        if (px[3] > 60) last = x;
                    }
                g_adv[c] = c == 0 ? 12.0f : last - 2.0f;
            }
        bmp.UnlockBits(&data);
    }
}
static IDirect3DTexture9* g_skinGlowTex[6];
// skin senjata dibuat di sini (dengan mipmap supaya tidak berkerlip di senjata kecil)
static void MakeSkins(IDirect3DDevice9* dev) {
    for (int skin = 0; skin < 6; skin++) {
        std::vector<unsigned> px[2];
        px[0].resize(SKIN_SIZE * SKIN_SIZE); px[1].resize(SKIN_SIZE * SKIN_SIZE);
        for (int y = 0; y < SKIN_SIZE; y++)
            for (int x = 0; x < SKIN_SIZE; x++)
                SkinPixel(skin, (float)x / SKIN_SIZE, (float)y / SKIN_SIZE, px[0][y * SKIN_SIZE + x], px[1][y * SKIN_SIZE + x]);
        for (int layer = 0; layer < 2; layer++) {
            IDirect3DTexture9* tex = NULL;
            if (FAILED(dev->CreateTexture(SKIN_SIZE, SKIN_SIZE, 0, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &tex, NULL))) continue;
            std::vector<unsigned> level = px[layer];
            for (int size = SKIN_SIZE, mip = 0; size >= 1; size /= 2, mip++) {
                D3DLOCKED_RECT r;
                if (FAILED(tex->LockRect(mip, &r, NULL, 0))) break;
                for (int y = 0; y < size; y++) memcpy((BYTE*)r.pBits + y * r.Pitch, &level[y * size], size * 4);
                tex->UnlockRect(mip);
                const int half = size / 2;
                if (!half) break;
                std::vector<unsigned> next(half * half);
                for (int y = 0; y < half; y++)
                    for (int x = 0; x < half; x++) {
                        const unsigned q[4] = { level[2 * y * size + 2 * x], level[2 * y * size + 2 * x + 1], level[(2 * y + 1) * size + 2 * x], level[(2 * y + 1) * size + 2 * x + 1] };
                        unsigned o = 0;
                        for (int s = 0; s < 32; s += 8) o |= ((((q[0] >> s) & 255) + ((q[1] >> s) & 255) + ((q[2] >> s) & 255) + ((q[3] >> s) & 255)) / 4) << s;
                        next[y * half + x] = o;
                    }
                level.swap(next);
            }
            if (layer) g_skinGlowTex[skin] = tex;
            else {
                if (g_tex[TX_SKIN1 + skin]) g_tex[TX_SKIN1 + skin]->Release();
                g_tex[TX_SKIN1 + skin] = tex;
            }
        }
    }
}
static bool MakeTextures(IDirect3DDevice9* dev) {
    static IDirect3DDevice9* owner;
    if (owner == dev) return true;
    for (int k = 0; k < TX_ART; k++) {
        if (k >= TX_ROCK) {                 // tekstur material 128x128
            if (FAILED(dev->CreateTexture(128, 128, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &g_tex[k], NULL))) return false;
            D3DLOCKED_RECT r;
            if (FAILED(g_tex[k]->LockRect(0, &r, NULL, 0))) return false;
            for (int y = 0; y < 128; y++)
                for (int x = 0; x < 128; x++) {
                    DWORD v = Detail(k - TX_ROCK + MAT_ROCK, x / 128.0f, y / 128.0f);
                    ((DWORD*)((BYTE*)r.pBits + y * r.Pitch))[x] = 0xFF000000u | (v << 16) | (v << 8) | v;
                }
            g_tex[k]->UnlockRect(0);
            continue;
        }
        if (FAILED(dev->CreateTexture(64, 64, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &g_tex[k], NULL))) return false;
        D3DLOCKED_RECT lr;
        if (FAILED(g_tex[k]->LockRect(0, &lr, NULL, 0))) return false;
        for (int y = 0; y < 64; y++) {
            DWORD* row = (DWORD*)((BYTE*)lr.pBits + y * lr.Pitch);
            for (int x = 0; x < 64; x++) {
                float dx = (x - 31.5f) / 31.5f, dy = (y - 31.5f) / 31.5f;
                float d = sqrtf(dx * dx + dy * dy), a = 1;
                float soft = Clamp1(1 - d);
                if (k == TX_GLOW) a = Clamp1(soft * soft * 1.3f + Clamp1((0.35f - d) * 3));
                if (k == TX_SMOKE) a = Clamp1(soft * 1.8f) * Clamp1(Smooth(x / 9.0f, y / 9.0f) * 0.8f + Smooth(x / 4.0f, y / 4.0f) * 0.5f);
                if (k == TX_STAR) a = Clamp1(soft * soft * soft + Clamp1(1 - fabsf(dx) * 14) * soft + Clamp1(1 - fabsf(dy) * 14) * soft);
                row[x] = ((DWORD)(a * 255) << 24) | 0xFFFFFF;
            }
        }
        g_tex[k]->UnlockRect(0);
    }
    LoadArt(dev);
    MakeSkins(dev);
    owner = dev;
    return true;
}
static void Flush() {
    if (g_batch.empty()) return;
    g_dev->SetTexture(0, g_tex[g_cur]);
    g_dev->DrawPrimitiveUP(D3DPT_TRIANGLELIST, (UINT)(g_batch.size() / 3), &g_batch[0], sizeof(Vtx));
    g_batch.clear();
}
static void Use(int tex) {
    if (tex != g_cur || g_batch.size() > 9000) { Flush(); g_cur = tex; }
}
static float g_bright = 1;                  // pengali alfa untuk lapisan cahaya
static float g_fade = 1;                    // menu muncul halus
static void Put(float x, float y, DWORD c, float u, float v) {
    if (g_bright != 1 || g_fade != 1) {
        float a = (c >> 24) * g_bright * g_fade;
        c = (c & 0xFFFFFF) | ((DWORD)(a > 255 ? 255 : a) << 24);
    }
    Vtx p = { x, y, g_z, g_rhw, c, u, v };
    g_batch.push_back(p);
}

static DWORD Col(DWORD rgb, float a) {
    return ((DWORD)(Clamp1(a) * 255) << 24) | rgb;
}
static void Tri(float x1, float y1, float x2, float y2, float x3, float y3, DWORD a, DWORD b, DWORD c) {
    Use(TX_WHITE);
    Put(x1, y1, a, 0.5f, 0.5f); Put(x2, y2, b, 0.5f, 0.5f); Put(x3, y3, c, 0.5f, 0.5f);
}
static void Rect(float x, float y, float w, float h, DWORD top, DWORD bottom) {
    Tri(x, y, x + w, y, x, y + h, top, top, bottom);
    Tri(x + w, y, x + w, y + h, x, y + h, top, bottom, bottom);
}
// empat titik: urutan kiri-atas, kanan-atas, kiri-bawah, kanan-bawah
static void Quad(int tex, const float* p, DWORD c, float u0, float u1) {
    Use(tex);
    Put(p[0], p[1], c, u0, 0); Put(p[2], p[3], c, u1, 0); Put(p[4], p[5], c, u0, 1);
    Put(p[2], p[3], c, u1, 0); Put(p[6], p[7], c, u1, 1); Put(p[4], p[5], c, u0, 1);
}
// garis lembut berujung bulat
static void Line2D(float x1, float y1, float x2, float y2, float t, DWORD c) {
    float dx = x2 - x1, dy = y2 - y1, len = sqrtf(dx * dx + dy * dy);
    if (len < 0.01f) { dx = 1; dy = 0; len = 1; }
    float r = t * 1.5f, ex = dx / len * r, ey = dy / len * r, nx = -ey, ny = ex;
    float a[8] = { x1 - ex + nx, y1 - ey + ny, x1 + nx, y1 + ny, x1 - ex - nx, y1 - ey - ny, x1 - nx, y1 - ny };
    float m[8] = { x1 + nx, y1 + ny, x2 + nx, y2 + ny, x1 - nx, y1 - ny, x2 - nx, y2 - ny };
    float b[8] = { x2 + nx, y2 + ny, x2 + ex + nx, y2 + ey + ny, x2 - nx, y2 - ny, x2 + ex - nx, y2 + ey - ny };
    Quad(TX_GLOW, a, c, 0, 0.5f);
    Quad(TX_GLOW, m, c, 0.5f, 0.5f);
    Quad(TX_GLOW, b, c, 0.5f, 1);
}

static Vec3 g_origin;
static float g_scale = 1;
static bool ProjectFx(const Vec3& p, Vec3& out, float& ppu) {
    Vec3 q = V(g_origin.x + (p.x - g_origin.x) * g_scale, g_origin.y + (p.y - g_origin.y) * g_scale,
               g_origin.z - 0.95f + (p.z - g_origin.z + 0.95f) * g_scale);
    return Project(q, out, ppu);
}
// gambar partikel yang selalu menghadap kamera
static void Sprite(const Vec3& pos, float size, DWORD c, int tex, float rot) {
    Vec3 s; float ppu;
    if (!ProjectFx(pos, s, ppu)) return;
    g_z = ZOf(s.z);
    float r = size * g_scale * ppu;
    if (r > g_sh * 0.22f) r = g_sh * 0.22f;       // batasi agar tidak membebani GPU
    float cs = cosf(rot) * r, sn = sinf(rot) * r;
    float p[8] = { s.x - cs + sn, s.y - sn - cs, s.x + cs + sn, s.y + sn - cs,
                   s.x - cs - sn, s.y - sn + cs, s.x + cs - sn, s.y + sn + cs };
    Quad(tex, p, c, 0, 1);
}
static void Line3D(const Vec3& a, const Vec3& b, float width, DWORD c) {
    Vec3 sa, sb; float pa, pb;
    if (!ProjectFx(a, sa, pa) || !ProjectFx(b, sb, pb)) return;
    float t = width * g_scale * (pa + pb) * 0.5f;
    if (t < 1.0f) t = 1.0f;
    if (t > 40.0f) t = 40.0f;
    g_z = ZOf((sa.z + sb.z) * 0.5f);
    Line2D(sa.x, sa.y, sb.x, sb.y, t, c);
}
static Vec3 Around(const Vec3& o, float r, float ang, float z) {
    return V(o.x + cosf(ang) * r, o.y + sinf(ang) * r, o.z + z);
}

static void Tri3D(const Vec3& a, const Vec3& b, const Vec3& c, DWORD ca, DWORD cb, DWORD cc) {
    Vec3 x, y, z; float p;
    if (ProjectFx(a, x, p) && ProjectFx(b, y, p) && ProjectFx(c, z, p)) g_z = ZOf((x.z + y.z + z.z) / 3), Tri(x.x, x.y, y.x, y.y, z.x, z.y, ca, cb, cc);
}
static void Blend(bool glow) {
    Flush();
    g_bright = glow ? g_opt[O_BRIGHT] / 100.0f : 1;
    g_dev->SetRenderState(D3DRS_DESTBLEND, glow ? D3DBLEND_ONE : D3DBLEND_INVSRCALPHA);
}
static void Ring(const Vec3& c, float rad, float w, DWORD col) {
    float inner = rad - w * 2, outer = rad + w * 2;
    if (inner < 0) inner = 0;
    for (int i = 0; i < 48; i++) {
        float a1 = i * 6.2831853f / 48, a2 = (i + 1) * 6.2831853f / 48, p[8], ppu;
        Vec3 v[4] = { Around(c, outer, a1, 0), Around(c, outer, a2, 0), Around(c, inner, a1, 0), Around(c, inner, a2, 0) };
        int k = 0;
        float s0 = 0;
        for (; k < 4; k++) {
            Vec3 s;
            if (!ProjectFx(v[k], s, ppu)) break;
            p[k * 2] = s.x; p[k * 2 + 1] = s.y; s0 += s.z / 4;
        }
        if (k == 4) { g_z = ZOf(s0); Quad(TX_GLOW, p, col, 0.5f, 0.5f); }
    }
}
static void Shards(const Vec3& o, float t, int n, float power, float grav, float size, DWORD col, float a) {
    for (int i = 0; i < n; i++) {
        float ang = i * 2.39996f, sp = power * (0.5f + (i % 7) * 0.13f), up = power * (0.5f + (i % 5) * 0.3f);
        Vec3 p[2];
        for (int k = 0; k < 2; k++) {
            float u = t - (1 - k) * 0.06f;
            if (u < 0) u = 0;
            float z = up * u - grav * u * u;
            if (z < -0.9f) z = -0.9f;
            p[k] = Around(o, sp * (1 - expf(-u * 1.8f)), ang, z);
        }
        Line3D(p[0], p[1], size * 0.35f, Col(col, a));
        Sprite(p[1], size * 1.6f, Col(col, a), TX_GLOW, 0);
        if (i % 3 == 0) Sprite(p[1], size * 2.8f, Col(0xFFFFFF, a * (0.5f + 0.5f * sinf(t * 20 + i))), TX_STAR, t * 3 + i);
    }
}
// lapisan dasar semua efek: kilatan, asap, bara, cahaya tanah
// lambang desain di tanah: satu gambar, ringan
static bool Seal(const Vec3& c, float radius, int index, DWORD col, float rot) {
    if (!g_tex[TX_SEALS]) return false;
    const int N = 4;
    Vec3 s[N + 1][N + 1];
    float ppu, cs = cosf(rot), sn = sinf(rot);
    for (int j = 0; j <= N; j++)
        for (int i = 0; i <= N; i++) {
            float x = (i * 2.0f / N - 1) * radius, y = (j * 2.0f / N - 1) * radius;
            if (!ProjectFx(V(c.x + x * cs - y * sn, c.y + x * sn + y * cs, c.z), s[j][i], ppu)) return true;
        }
    Use(TX_SEALS);
    for (int j = 0; j < N; j++)
        for (int i = 0; i < N; i++) {
            static const int Q[6][2] = { {0, 0}, {1, 0}, {0, 1}, {1, 0}, {1, 1}, {0, 1} };
            for (int k = 0; k < 6; k++) {
                const Vec3& p = s[j + Q[k][1]][i + Q[k][0]];
                g_z = ZOf(p.z); g_rhw = 1 / p.z;
                Put(p.x, p.y, col, ((index % 4) + (i + Q[k][0]) / (float)N) / 4, ((index / 4) + (j + Q[k][1]) / (float)N) / 4);
            }
        }
    g_rhw = 1;
    return true;
}
static void Burst(const Vec3& o, float t, int n, DWORD col, float fade) {
    Vec3 c = o; c.z += 0.2f;
    Blend(false);
    for (int i = 0; i < 14; i++) {
        float ang = i * 2.39996f, r = (0.3f + (i % 5) * 0.28f) * (1 - expf(-t * 3));
        Vec3 p = Around(o, r, ang, -0.6f + (i % 3) * 0.25f + t * (0.25f + (i % 4) * 0.12f));
        Sprite(p, 0.4f + t * 0.45f, Col(i % 2 ? 0x25222A : 0x3A3238, 0.55f * fade * Clamp1(t * 8)), TX_SMOKE, i + t * (i % 2 ? 0.7f : -0.5f));
    }
    Blend(true);
    if (t < 0.35f) {
        float k = 1 - t / 0.35f;
        Sprite(c, 1.0f + t * 7, Col(0xFFFFFF, k), TX_GLOW, 0);
        Sprite(c, 3.5f, Col(col, k), TX_STAR, t * 2);
    }
    Sprite(c, 2.2f, Col(col, 0.55f * fade), TX_GLOW, 0);
    Sprite(V(o.x, o.y, o.z - 0.8f), 1.8f, Col(col, 0.5f * fade), TX_GLOW, 0);
    Shards(o, t, n, 3.2f, 3.5f, 0.07f, col, fade * Clamp1((2.0f - t) * 1.5f));
    for (int i = 0; i < n; i++) {           // bara melayang naik
        float k = fmodf(t * 0.5f + i * 0.0917f, 1.0f);
        Vec3 p = Around(o, 0.3f + (i % 9) * 0.16f, i * 2.4f + t, -0.9f + k * 3.0f);
        Sprite(p, 0.06f * (1 - k), Col(col, (1 - k) * fade), TX_GLOW, 0);
    }
}

static float Sat(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static Vec3 g_right;                        // arah kanan figur
static void FaceCamera(const Vec3& o);
static Vec3 CameraRight(const Vec3& o) { FaceCamera(o); return g_right; }
static void FaceCamera(const Vec3& o) {
    g_right = V(1, 0, 0);
    uintptr_t cam = Read<uintptr_t>(0xB6F028 + 0x14);
    if (!Readable((void*)cam, 0x40)) return;
    Vec3 c = *(Vec3*)(cam + 0x30);
    float dx = o.x - c.x, dy = o.y - c.y, len = sqrtf(dx * dx + dy * dy);
    if (len > 0.01f) g_right = V(dy / len, -dx / len, 0);
}
static Vec3 At(const Vec3& c, float x, float z) { return V(c.x + g_right.x * x, c.y + g_right.y * x, c.z + z); }
static void Limb(const Vec3& c, float x1, float z1, float x2, float z2, float w, DWORD col) {
    Line3D(At(c, x1, z1), At(c, x2, z2), w, col);
}
// siluet jiwa korban; k = ukuran, kick = gerakan meronta
static void Disc(const Vec3& c, float r, DWORD in, DWORD out) {
    for (int i = 0; i < 32; i++)
        Tri3D(c, Around(c, r, i * TAU / 32, 0), Around(c, r, (i + 1) * TAU / 32, 0), in, out, out);
}

// ---------------------------------------------------------------- perender model 3D
struct STri { float x[3], y[3], z[3], w[3], u[3], v[3], d; DWORD c[3]; int mat; bool clear; };
static std::vector<STri> g_tris;
static Mesh g_mesh;
static bool Farther(const STri& a, const STri& b) { return a.d > b.d; }
static void Shift(size_t from, float x, float y, float z) {
    for (size_t i = from; i < g_mesh.size(); i++)
        for (int k = 0; k < 3; k++) g_mesh[i].p[k] = g_mesh[i].p[k] + P(x, y, z);
}
// o = pusat model, ground = batas bawah (benda muncul dari tanah), ped = korban agar tidak tertutup
static void MatState(bool on) {
    g_dev->SetTextureStageState(0, D3DTSS_COLOROP, on ? D3DTOP_MODULATE2X : D3DTOP_MODULATE);
    g_dev->SetTextureStageState(0, D3DTSS_ALPHAOP, on ? D3DTOP_SELECTARG2 : D3DTOP_MODULATE);
    g_dev->SetSamplerState(0, D3DSAMP_ADDRESSU, on ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
    g_dev->SetSamplerState(0, D3DSAMP_ADDRESSV, on ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
}
static bool ByMaterial(const STri& a, const STri& b) { return a.mat < b.mat; }
static bool g_depthOk;                      // true saat menggambar di dalam dunia game
static void DrawMesh(const Vec3& o, float ground, float alpha) {

    g_tris.clear();
    for (size_t i = 0; i < g_mesh.size(); i++) {
        const MTri& t = g_mesh[i];
        STri out; out.d = 0;
        int k = 0, below = 0;
        float cx = 0, cy = 0;
        for (; k < 3; k++) {
            Vec3 w = V(o.x + g_right.x * t.p[k].x - g_right.y * t.p[k].y,
                       o.y + g_right.y * t.p[k].x + g_right.x * t.p[k].y, o.z + t.p[k].z), s;
            float u;
            if (w.z < ground) below++;
            if (!ProjectFx(w, s, u)) break;
            out.x[k] = s.x; out.y[k] = s.y; out.z[k] = ZOf(s.z); out.w[k] = 1 / s.z; out.u[k] = t.u[k]; out.v[k] = t.v[k]; out.mat = t.mat; out.d += s.z / 3; cx += s.x / 3; cy += s.y / 3;
            out.c[k] = Col(t.c[k] & 0xFFFFFF, (t.c[k] >> 24) / 255.0f * alpha);
        }
        if (k < 3 || below == 3) continue;
        out.clear = (t.c[0] >> 24) < 200;
        g_tris.push_back(out);
    }
    std::vector<STri>::iterator split = std::stable_partition(g_tris.begin(), g_tris.end(), [](const STri& a) { return !a.clear; });
    std::stable_sort(g_tris.begin(), split, g_depthOk ? ByMaterial : Farther);
    std::stable_sort(split, g_tris.end(), Farther);
    const size_t solid = (size_t)(split - g_tris.begin());
    Blend(false);
    g_dev->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    int mat = -1;
    for (size_t i = 0; i < g_tris.size(); i++) {
        const STri& t = g_tris[i];
        if (i == solid) { Flush(); g_dev->SetRenderState(D3DRS_ZWRITEENABLE, FALSE); }
        if (t.mat != mat) {                 // ganti tekstur material
            Flush();
            mat = t.mat;
            MatState(mat != MAT_NONE);
        }
        Use(mat ? TX_ROCK + mat - MAT_ROCK : TX_WHITE);
        for (int k = 0; k < 3; k++) { g_z = t.z[k]; g_rhw = t.w[k]; Put(t.x[k], t.y[k], t.c[k], t.u[k], t.v[k]); }
    }
    Flush();
    MatState(false);
    g_rhw = 1;
    Flush();
    g_dev->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    Blend(true);
}

static void Rocks(float t, int n, float radius, float height, float size) {
    for (int i = 0; i < n; i++) {
        float a = i * 2.4f + t * 4, r = radius * (0.5f + (i % 5) * 0.2f);
        Meteor(g_mesh, P(cosf(a) * r, sinf(a) * r, -0.6f + fmodf(i * 0.37f + t * 0.8f, height)), size * (0.6f + (i % 3) * 0.3f), t * 5 + i);
    }
}

// membangun model 3D untuk gaya efek; dipanggil tiap frame
struct DemonAct { P3 body, victim, handL, handR; float grab, dive; };
static DemonAct Demons(float t) {
    DemonAct a;
    float rise = Sat((t - 0.4f) / 0.8f), lift = Sat((t - 1.7f) / 0.6f);
    a.grab = Sat((t - 1.1f) / 0.45f);
    a.dive = Sat((t - 3.1f) / 0.9f);
    float shake = t > 1.6f && t < 3.1f ? sinf(t * 9) * 0.3f : 0;
    a.body = P(shake, 0.8f, -3.7f + rise * 3.8f + lift * 0.7f - a.dive * 5.0f);
    P3 held = a.body + P(sinf(t * 13) * 0.08f, -0.75f, 0.6f), start = P(sinf(t * 24) * 0.04f, 0, sinf(t * 17) * 0.05f);
    a.victim = Mix(start, held, a.grab);
    a.handL = Mix(a.body + P(-1.7f, -0.5f, 0.5f + sinf(t * 4) * 0.2f), a.victim + P(-0.26f, -0.12f, 0.1f), a.grab);
    a.handR = Mix(a.body + P(1.7f, -0.5f, 0.5f - sinf(t * 4) * 0.2f), a.victim + P(0.26f, -0.12f, -0.15f), a.grab);
    return a;
}
struct AngelAct { P3 pos; float roll, pitch, flap; };
static AngelAct Angels(float t) {
    AngelAct a;
    float k = t > 0.35f ? t - 0.35f : 0, r = 1.4f * Sat(k), ang = k * 2.6f, soar = t > 2.9f ? t - 2.9f : 0;
    a.flap = sinf(t * 10) * 0.55f;
    float z = t < 0.35f ? -t * 0.5f : 2.3f * Sat(k / 1.1f) * (2 - Sat(k / 1.1f)) - a.flap * 0.22f * Sat(k * 2);
    a.pos = P(sinf(ang) * r, (1 - cosf(ang)) * r * 0.8f, z + 5.5f * soar * soar);
    a.roll = cosf(ang) * 0.45f * Sat(k) * (1 - Sat(soar * 2));
    a.pitch = -0.3f * Sat(k * 2) - 0.25f * Sat(soar * 2);
    return a;
}
struct OctoAct { P3 victim; float rise, held; };
// palu: angkat tinggi, ayun cepat, pantul; 3 ketukan makin keras. a = sudut gagang, h = tinggi kepala palu
struct HammerAct { float a, h; };
static HammerAct Hammers(float t) {
    static const float K[][3] = {   // waktu, sudut, tinggi
        {0.00f, 1.00f, 2.05f}, {0.38f, 1.75f, 2.05f}, {0.55f, 0.00f, 2.05f}, {0.68f, 0.22f, 2.05f}, {0.82f, 0.10f, 2.00f},
        {1.17f, 1.95f, 1.35f}, {1.35f, 0.00f, 1.35f}, {1.48f, 0.24f, 1.35f}, {1.62f, 0.10f, 1.30f},
        {2.10f, 2.30f, 0.40f}, {2.22f, 2.42f, 0.40f}, {2.35f, 0.00f, 0.40f}, {3.20f, 0.00f, 0.40f}, {4.20f, 1.60f, 1.60f} };
    const int N = sizeof(K) / sizeof(K[0]);
    int i = 0;
    while (i < N - 2 && t > K[i + 1][0]) i++;
    float k = Sat((t - K[i][0]) / (K[i + 1][0] - K[i][0]));
    const bool slam = K[i + 1][1] == 0 && K[i][1] > 1;
    k = slam ? k * k * k : k * k * (3 - 2 * k);             // hantaman: makin cepat sampai kena
    HammerAct r = { K[i][1] + (K[i + 1][1] - K[i][1]) * k, K[i][2] + (K[i + 1][2] - K[i][2]) * k };
    return r;
}
static const float HAMMER_LEN = 3.9f, HAMMER_SCALE = 1.2f;
static OctoAct Octos(float t) {
    OctoAct a;
    a.rise = Sat(t * 1.6f) * (1 - Sat((t - 3.7f) * 2));
    a.held = Sat((t - 0.35f) * 2.5f);
    float lift = Sat((t - 0.7f) / 0.6f), slam = Sat((t - 2.9f) / 0.25f), sink = Sat((t - 3.3f) / 0.7f);
    float swing = t > 1.3f && t < 2.9f ? sinf((t - 1.3f) * 3.9f) : 0;
    a.victim = P(swing * 1.5f, 0, lift * 1.9f - fabsf(swing) * 0.4f - slam * 2.2f - sink * 2.2f);
    return a;
}

static float g_mGround, g_mAlpha;
// hiasan tambahan tiap efek; koordinat relatif pusat korban, z tanah = -0.98
static void Deco(int style, float t) {
    const float g = -0.98f, grow = Sat(t * 3);
    const unsigned steel = 0xA8ACB8, hot = 0xFF7018;
    switch (style) {
    case 8: {                               // rantai selalu tersambung ke badan korban
        DemonAct a = Demons(t);
        if (a.dive < 0.8f)
            for (int i = 0; i < 4; i++) {
                float sx = i % 2 ? 1.0f : -1.0f, sy = i < 2 ? 1.0f : -1.0f;
                P3 anchor = P(sx * 1.8f, sy * 1.3f, g + 0.25f);
                P3 end = a.victim + P(sx * (i < 2 ? 0.3f : 0.16f), 0, i < 2 ? 0.95f - a.grab * 0.5f : -0.6f);
                Chain(g_mesh, anchor, Mix(anchor, end, grow), 0.3f * (1 - a.grab), a.grab < 0.5f ? 0x8A8078 : 0xD05018);
            }
        for (int i = 0; i < 8 && !g_opt[O_CLEAN]; i++) {
            float a = i * 0.785f + 0.39f;
            Spike(g_mesh, P(cosf(a) * 2.6f, sinf(a) * 2.6f, g), P(cosf(a) * 2.9f, sinf(a) * 2.9f, g + 1.3f * Sat(t * 2 - i * 0.08f)), 0.17f, 0x2A1410);
        }
        break; }
    case 13:                                // gurita: batu melayang dan taring obsidian
        for (int i = 0; i < 14; i++) {
            float u = fmodf(t * 0.5f + i * 0.0714f, 1.0f), a = i * 2.4f;
            const P3 c = P(cosf(a) * (0.7f + (i % 5) * 0.4f), sinf(a) * (0.7f + (i % 5) * 0.4f), g + u * 2.4f);
            Crystal(g_mesh, c, c + P(0.12f * sinf(t * 5 + i), 0.08f, 0.17f * (1 - u) + 0.02f), 0.07f * (1 - u) + 0.01f, 0x6A40A8);
        }
        for (int i = 0; i < 9; i++) {
            float a = i * 0.698f, h = sinf(Sat(t * 1.4f - i * 0.03f) * 3.1416f) * 1.3f;
            Spike(g_mesh, P(cosf(a) * 2.6f, sinf(a) * 2.6f, g), P(cosf(a) * 3.0f, sinf(a) * 3.0f, g + h + 0.02f), 0.2f, 0x3A1C58, 1.0f);
        }
        break;
    case 9:                                 // UFO: cincin energi naik + puing melayang
        for (int i = 0; i < 3 && t > 0.7f && t < 3.0f; i++) {
            float k = fmodf(t * 0.8f + i * 0.33f, 1.0f), r = 1.25f - k * 0.7f, z = g + k * 4.2f;
            for (int q = 0; q < 2; q++) {
                float a = q * 3.1416f;
                Tube(g_mesh, P(cosf(a) * r, sinf(a) * r, z), P(cosf(a + 1.57f) * r * 2, sinf(a + 1.57f) * r * 2, z), P(cosf(a + 3.1416f) * r, sinf(a + 3.1416f) * r, z),
                     0.035f, 0.035f, 0x60FFB0, 1.0f, 14, 6);
            }
        }
        for (int i = 0; i < 8 && t > 0.8f && t < 3.2f; i++)
            Meteor(g_mesh, P(cosf(i * 2.4f) * 1.4f, sinf(i * 2.4f) * 1.4f, g + fmodf(t * 0.9f + i * 0.4f, 3.0f)), 0.09f, t * 3 + i);
        break;
    case 3:                                 // lubang hitam menarik rantai dari tanah
        for (int i = 0; i < 4 && t < 2.45f; i++) {
            float a = i * 1.5708f + 0.6f, k = Sat(t * 1.3f);
            P3 anchor = P(cosf(a) * 2.8f, sinf(a) * 2.8f, g);
            Chain(g_mesh, anchor, Mix(anchor, P(0, 0, 1.4f), k), 0.6f * (1 - k), 0x9060D0);
        }
        break;
    case 4:                                 // bulu berguguran
        for (int i = 0; i < 16; i++) {
            float k = fmodf(t * 0.45f + i * 0.0625f, 1.0f), a = i * 2.4f + t;
            P3 r = P(cosf(a) * (0.6f + (i % 4) * 0.35f), sinf(a) * (0.6f + (i % 4) * 0.35f), 2.6f - k * 3.4f);
            Feather(g_mesh, r, r + P(0.12f * sinf(a * 3), 0, -0.1f), r + P(0.3f * sinf(a * 3), 0.05f, -0.22f), 0.06f, 0xFFF4D0);
        }
        break;
    case 6:                                 // pedang: rantai mengikat + pecahan cahaya
        for (int i = 0; i < 3 && t > 0.2f; i++) {
            float a = i * 2.094f + 0.5f, k = Sat((t - 0.2f) * 4);
            P3 anchor = P(cosf(a) * 2.0f, sinf(a) * 2.0f, g);
            Chain(g_mesh, anchor, Mix(anchor, P(0, 0, g + 0.35f), k), 0.1f, 0xD8B040);
            Spike(g_mesh, anchor, anchor + P(0, 0, 1.2f * k), 0.16f, 0xC0D8FF, 1.0f);
        }
        break;
    case 1:                                 // awan badai dan batu hangus
        for (int i = 0; i < 9 && t < 1.8f; i++) {
            float a = i * 2.4f;
            Ball(g_mesh, P(cosf(a) * (i % 3) * 0.6f, sinf(a) * (i % 3) * 0.5f, 4.4f + (i % 2) * 0.25f), 0.75f * grow, 0.65f * grow, 0.4f * grow, 0x3A4258, 0.05f, false, 0.2f, 12);
        }
        for (int i = 0; i < 7; i++) {
            float a = i * 0.898f;
            Spike(g_mesh, P(cosf(a) * 1.6f, sinf(a) * 1.6f, g), P(cosf(a) * 2.0f, sinf(a) * 2.0f, g + 0.7f * grow), 0.2f, 0x303848);
        }
        break;
    case 2:                                 // api: duri membara dan rantai panas
        for (int i = 0; i < 10; i++) {
            float a = i * 0.628f;
            Spike(g_mesh, P(cosf(a) * 1.7f, sinf(a) * 1.7f, g), P(cosf(a) * 1.5f, sinf(a) * 1.5f, g + (0.9f + 0.4f * sinf(t * 13 + i)) * grow), 0.2f, i % 2 ? hot : 0xC02000, 1.0f);
            if (i % 3 == 0 && t < 1.8f) Chain(g_mesh, P(cosf(a) * 1.7f, sinf(a) * 1.7f, g + 0.5f), P(0, 0, 0.1f), 0.25f, 0xE06020);
        }
        break;
    case 5:                                 // kembang api: tiang lampu pesta
        for (int i = 0; i < 6; i++) {
            float a = i * 1.047f;
            P3 b = P(cosf(a) * 1.8f, sinf(a) * 1.8f, g), top = b + P(0, 0, 1.4f * grow);
            Tube(g_mesh, b, Mix(b, top, 0.5f), top, 0.05f, 0.05f, steel, 0.8f, 3, 6);
            Ball(g_mesh, top, 0.14f, 0.14f, 0.14f, (i + (int)(t * 8)) % 2 ? 0xFF50C0 : 0x50E0FF, 0, true, 0, 8);
        }
        break;
    case 10:                                // kawah berbatu setelah hantaman
        if (t > 0.6f)
            for (int i = 0; i < 11; i++) {
                float a = i * 0.571f;
                Spike(g_mesh, P(cosf(a) * 1.5f, sinf(a) * 1.5f, g), P(cosf(a) * 2.4f, sinf(a) * 2.4f, g + 0.8f * Sat((t - 0.6f) * 6)), 0.3f, i % 3 ? 0x4A382E : 0xC04810, 0.2f);
            }
        break;
    case 11:                                // rantai berputar di pusaran
        for (int i = 0; i < 3; i++) {
            float a = t * 6 + i * 2.094f;
            Chain(g_mesh, P(cosf(a) * 0.5f, sinf(a) * 0.5f, g + 0.3f + i * 0.5f), P(cosf(a + 1.8f) * 2.1f, sinf(a + 1.8f) * 2.1f, g + 2.2f + i * 0.6f), -0.3f, steel);
        }
        break;
    case 12:                                // tanah retak mencuat, makin luas tiap ketukan
        for (int n = 0; n < 3; n++) {
            const float u = t - HITS[12][n].t;
            if (u < 0) continue;
            const float up = Sat(u * 9), r = 0.8f + n * 0.55f;
            for (int i = 0; i < 7 + n * 2; i++) {
                const float a = i * 6.2831853f / (7 + n * 2) + n * 0.4f;
                Spike(g_mesh, P(cosf(a) * r, sinf(a) * r, g - 0.05f), P(cosf(a) * (r + 0.4f), sinf(a) * (r + 0.4f), g + (0.25f + n * 0.18f) * up), 0.16f + n * 0.04f, 0x6A645C, 0.1f);
            }
        }
        break;
    case 14:                                // rantai data
        for (int i = 0; i < 4; i++) {
            float a = i * 1.5708f + t;
            Chain(g_mesh, P(cosf(a) * 1.6f, sinf(a) * 1.6f, g), P(cosf(a + 1) * 0.4f, sinf(a + 1) * 0.4f, 1.8f * grow), 0.2f, 0x30FF60);
        }
        break;
    case 15:                                // rantai kubur dan lilin
        for (int sd = -1; sd <= 1; sd += 2) {
            if (t < 2.4f) Chain(g_mesh, P(sd * 1.5f, 0.2f, g), P(sd * 0.25f, 0, g + 0.3f - Sat((t - 1) * 0.8f)), 0.15f, 0x707078);
            for (int i = 0; i < 2; i++) {
                P3 b = P(sd * (1.1f + i * 0.45f), -0.4f + i * 0.5f, g), top = b + P(0, 0, 0.35f * grow);
                Tube(g_mesh, b, Mix(b, top, 0.5f), top, 0.07f, 0.06f, 0xE8E0C8, 0.3f, 3, 6);
                Ball(g_mesh, top + P(0, 0, 0.09f), 0.045f, 0.045f, 0.09f + 0.02f * sinf(t * 25 + i), 0xFFB020, 0, true, 0, 6);
            }
        }
        break;
    }
}

static void GraveHands(Mesh& m, float t);
static void Models(const Effect& e, float t) {
    const Vec3 o = e.pos;
    const float g = -0.98f, fade = t < 2.6f ? 1 : Sat((Life(e.style) - t) * 2.5f);
    float ground = o.z + g, alpha = fade;
    g_mesh.clear();
    switch (e.style) {
    case 0:                                 // kristal: dibekukan lalu pecah bersama
    case 7: {                               // es: ditusuk lalu pecah bersama
        const float inv = 100.0f / (g_opt[O_SIZE] * (1 + e.level * 0.08f));
        if (e.style == 0) CrystalScene(g_mesh, t, g, inv);
        else IceScene(g_mesh, t, g, inv);
        alpha = Sat((4.2f - t) * 1.6f); ground = o.z - 1.6f;
        break; }
    case 3: {                               // lubang hitam
        float grow = Sat(t * 1.5f) * (1 - Sat((t - 2.35f) * 6));
        if (grow > 0.02f) Ball(g_mesh, P(0, 0, 1.4f), 0.65f * grow, 0.65f * grow, 0.65f * grow, 0x000000, 0, true, 0, 20);
        if (t < 2.4f) Rocks(t * (1 + t * 0.4f), 9, 2.6f * (1 - t / 3), 2.6f, 0.16f);
        alpha = 1; ground = o.z - 30;
        break; }
    case 4: {                               // sayap menempel di punggung korban
        AngelAct a = Angels(t);
        P3 c = a.pos;
        AngelWings(g_mesh, c + P(0, -0.14f, -0.05f), 0.35f + 0.65f * Sat(t * 3), a.flap);
        for (size_t i = 0; i < g_mesh.size(); i++)          // ikut miring bersama badan
            for (int k = 0; k < 3; k++) {
                P3 q = g_mesh[i].p[k] - c;
                g_mesh[i].p[k] = c + P(q.x * cosf(-a.roll) + q.z * sinf(-a.roll), q.y, q.z * cosf(-a.roll) - q.x * sinf(-a.roll));
            }
        Tube(g_mesh, c + P(-0.32f, 0, 1.12f), c + P(0, -0.45f, 1.12f), c + P(0.32f, 0, 1.12f), 0.035f, 0.035f, 0xFFD850, 1.0f, 14, 6);
        Tube(g_mesh, c + P(-0.32f, 0, 1.12f), c + P(0, 0.45f, 1.12f), c + P(0.32f, 0, 1.12f), 0.035f, 0.035f, 0xFFD850, 1.0f, 14, 6);
        alpha = Sat((4.2f - t) * 2); ground = o.z - 30;
        break; }
    case 6:                                 // pedang
        Sword(g_mesh, P(0, 0.15f, g - 0.2f + (t < 0.18f ? 7 * (1 - t / 0.18f) : 0)));
        alpha = t < 1.9f ? 1 : Sat((2.5f - t) * 1.7f);
        break;
    case 8: {                               // iblis memegang korban
        float open = Sat(t * 2.5f) * Sat((4.4f - t) * 2);
        Rift(g_mesh, 3.0f, open, t, 0xFF2A10);
        Shift(0, 0, 0, g);
        DemonAct a = Demons(t);
        if (t > 0.4f && t < 4.1f) Demon(g_mesh, a.body, a.handL, a.handR, t);
        ground = o.z + g - 0.05f; alpha = Sat((4.4f - t) * 3);
        break; }
    case 9: {                               // UFO
        float in = Sat(t / 0.7f), out = Sat((t - 3.3f) / 0.5f);
        Ufo(g_mesh, P((1 - in) * 6, 0.2f, 4.2f + sinf(t * 4) * 0.12f + out * out * 14), t);
        alpha = 1 - Sat((t - 3.8f) * 3); ground = o.z - 30;
        break; }
    case 10:                                // meteor
        if (t < 0.6f) { float k = 1 - t / 0.6f; Meteor(g_mesh, P(6 * k, 0, 12 * k - 0.2f), 1.25f, t * 9); alpha = 1; ground = o.z - 30; }
        else {
            float k = t - 0.6f;
            Meteor(g_mesh, P(0, 0.9f, g + 0.1f), 0.7f, 1);
            for (int i = 0; i < 12; i++) {
                float a = i * 0.5236f, r = 0.8f + k * (2 + i % 3), z = g + k * (3 + i % 4) - 4.9f * k * k;
                if (z > g - 0.2f) Meteor(g_mesh, P(cosf(a) * r, sinf(a) * r, z), 0.12f + (i % 3) * 0.06f, k * 8 + i);
            }
        }
        break;
    case 11: Rocks(t, 14, 1.6f, 4.5f, 0.17f); break;
    case 12: {                              // palu raksasa 3 ketukan
        const HammerAct m = Hammers(t);
        const P3 pivot = P(-HAMMER_LEN, -0.15f, g + m.h);
        const P3 head = pivot + P(cosf(m.a) * HAMMER_LEN, 0, sinf(m.a) * HAMMER_LEN);
        const size_t from = g_mesh.size();
        Hammer(g_mesh, head, pivot);
        for (size_t i = from; i < g_mesh.size(); i++)          // diperbesar terhadap kepala palu
            for (int k = 0; k < 3; k++) g_mesh[i].p[k] = head + (g_mesh[i].p[k] - head) * HAMMER_SCALE;
        for (int n = 0; n < 3; n++) {                          // bongkahan tanah terpental tiap ketukan
            const float u = t - HITS[12][n].t, p = HITS[12][n].p;
            if (u < 0 || u > 0.9f) continue;
            for (int i = 0; i < 6 + n * 4; i++) {
                const float ang = i * 2.39996f + n, r = 0.5f + u * (2.2f + (i % 3)) * p, z = g + u * (4.0f + (i % 4)) * p - 6.0f * u * u;
                if (z < g) continue;
                const P3 c = P(cosf(ang) * r, sinf(ang) * r, z);
                Crystal(g_mesh, c, c + P(cosf(ang + u * 9) * 0.22f, sinf(ang) * 0.22f, sinf(u * 14 + i) * 0.22f), 0.09f, 0x7A6A58);
            }
        }
        alpha = Sat((4.2f - t) * 2); ground = o.z - 30;
        break; }
    case 13: {                              // gurita melilit korban
        OctoAct a = Octos(t);
        Rift(g_mesh, 3.0f, Sat(t * 2.5f) * Sat((4.2f - t) * 2), t, 0x9038FF);
        Shift(0, 0, 0, g);
        size_t from = g_mesh.size();
        Octopus(g_mesh, t, a.rise);
        Shift(from, 0, 0, g - (1 - a.rise) * 1.2f);
        if (a.held > 0 && a.victim.z > -2.3f) {             // tentakel pemegang + lilitan di badan
            P3 v = a.victim, root = P(1.7f, 0.8f, g), wrap = v + P(0.34f, 0, -0.45f);
            P3 end = Mix(root, wrap, a.held);
            Tube(g_mesh, root, Mix(root, end, 0.5f) + P(0.9f, 0.3f, 0.6f), end, 0.27f, 0.11f, 0x9A2F6E, 0.6f, 18, 9);
            if (a.held >= 1)
                for (int i = 0; i < 26; i++) {
                    float u = i / 26.0f, w = (i + 1) / 26.0f, r = 0.31f;
                    P3 p0 = v + P(cosf(u * 15.7f) * r, sinf(u * 15.7f) * r, -0.45f + u * 0.8f);
                    P3 p1 = v + P(cosf(w * 15.7f) * r, sinf(w * 15.7f) * r, -0.45f + w * 0.8f);
                    Tube(g_mesh, p0, Mix(p0, p1, 0.5f), p1, 0.11f - u * 0.06f, 0.11f - w * 0.06f, 0xA83878, 0.6f, 2, 7);
                }
        }
        ground = o.z + g - 0.05f; alpha = Sat((4.2f - t) * 2);
        break; }
    case 14:                                // matrix: blok data 3D
        for (int i = 0; i < 40; i++) {
            float a = i * 2.4f, r = 0.5f + (i % 6) * 0.25f, z = 3.5f - fmodf(t * (2 + i % 3) + i * 0.37f, 4.4f);
            Crystal(g_mesh, P(cosf(a) * r, sinf(a) * r, z), P(cosf(a) * r, sinf(a) * r, z + 0.3f), 0.08f, 0x20FF50);
        }
        break;
    case 15: {                              // kuburan dan hantu
        Tombstone(g_mesh, Sat(t * 3));
        Shift(0, 0, 0, g);
        if (t > 0.6f) {
            float k = t - 0.6f, z = 0.5f + k * 1.1f, x = sinf(k * 5) * 0.35f;
            Ball(g_mesh, P(x, -0.2f, z + 0.55f), 0.34f, 0.32f, 0.36f, 0xD8E4FF, 0.6f);
            Tube(g_mesh, P(x, -0.2f, z + 0.45f), P(x, -0.2f, z), P(x + sinf(t * 6) * 0.35f, -0.2f, z - 0.7f), 0.36f, 0.02f, 0xD8E4FF);
            for (int s2 = -1; s2 <= 1; s2 += 2) {
                Ball(g_mesh, P(x + s2 * 0.12f, -0.52f, z + 0.6f), 0.06f, 0.04f, 0.09f, 0x101020, 0, true, 0, 8);
                Tube(g_mesh, P(x + s2 * 0.25f, -0.2f, z + 0.3f), P(x + s2 * 0.6f, -0.3f, z + 0.25f), P(x + s2 * 0.8f, -0.4f, z + 0.5f), 0.12f, 0.03f, 0xD8E4FF);
            }
        }
        break; }
    default: break;
    }
    if (!g_opt[O_CLEAN] || e.style == 8) Deco(e.style, t);
    if (e.style == 15) GraveHands(g_mesh, t);
    g_mGround = ground;
    g_mAlpha = alpha;
}
// model dibangun ulang maksimal 30x per detik supaya FPS tidak turun
static void DrawModels(const Effect& e, float t) {
    static Mesh cache[6];
    static DWORD built[6];
    static float age[6], ground[6], alpha[6];
    const int i = (int)(&e - g_fx);
    const DWORD now = GetTickCount();
        if (now - built[i] >= 7u || e.age < age[i] || cache[i].empty()) {
        Models(e, t);
        cache[i] = g_mesh;
        built[i] = now; ground[i] = g_mGround; alpha[i] = g_mAlpha;
    }
    age[i] = e.age;
    g_mesh.swap(cache[i]);
    DrawMesh(e.pos, ground[i], alpha[i]);
    g_mesh.swap(cache[i]);
}

static uintptr_t PedAt(int i) { return Read<uintptr_t>(Read<uintptr_t>(0xB74490)) + (uintptr_t)i * 0x7C4; }
// Duplikat hanya ada di layar Anda; server dan pemain lain tidak terpengaruh
// animasi bawaan ped.ifp
// muat killfx.ifp (animasi buatan sendiri) lewat fungsi game; 0 bila file tidak ada
static uintptr_t CustomBlock() {
    typedef uintptr_t(__cdecl* Get_t)(const char*);
    uintptr_t block = ((Get_t)0x4D3940)("killfx");
    if (block && Read<BYTE>(block + 0x10)) return block;
    static DWORD tried;
    if (tried && GetTickCount() - tried < 10000) return 0;
    tried = GetTickCount();
    char path[MAX_PATH + 16];
    snprintf(path, sizeof(path), "%skillfx.ifp", g_dir);
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) return 0;
    void* stream = ((void*(__cdecl*)(int, int, const void*))0x7ECEF0)(2, 1, path);      // RwStreamOpen
    if (!stream) return 0;
    ((void(__cdecl*)(void*, bool, const void*))0x4D47F0)(stream, true, NULL);           // CAnimManager::LoadAnimFile
    ((int(__cdecl*)(void*, void*))0x7ECE20)(stream, NULL);                              // RwStreamClose
    block = ((Get_t)0x4D3940)("killfx");
    return block && Read<BYTE>(block + 0x10) ? block : 0;
}

static void Animate(uintptr_t ped, const char* name) {
    uintptr_t clump = Read<uintptr_t>(ped + 0x18);
    typedef uintptr_t(__cdecl* Get_t)(const char*);
    uintptr_t block = 0;
    if (!strncmp(name, "kx_", 3)) {
        block = CustomBlock();
        if (!block) name = "FALL_fall";      // cadangan bila killfx.ifp belum dipasang
    }
    if (!block) block = ((Get_t)0x4D3940)("ped");
    if (!clump || !block) return;
    void* anim = ((void*(__cdecl*)(const char*, uintptr_t))0x4D42F0)(name, block);
    if (anim) ((void*(__cdecl*)(uintptr_t, void*, int, float))0x4D4410)(clump, anim, 2, 8.0f);
}
static const char* g_animWhy = "BELUM DIBUAT";
static bool g_animFile;
// dibuat sekali saat plugin dimuat, dari kerangka ped.ifp milik game
static void BuildAnims() {
    char game[MAX_PATH], src[MAX_PATH + 32], dst[MAX_PATH + 32];
    GetModuleFileNameA(NULL, game, MAX_PATH);
    char* slash = strrchr(game, '\\');
    if (slash) slash[1] = 0;
    snprintf(src, sizeof(src), "%sanim\\ped.ifp", game);
    snprintf(dst, sizeof(dst), "%skillfx_efek.ifp", g_dir);
    g_animFile = anim::Build(src, dst, &g_animWhy);
    snprintf(dst, sizeof(dst), "%sKillFX_log.txt", g_dir);
    FILE* f = fopen(dst, "w");
    if (f) { fprintf(f, "animasi efek: %s\n", g_animWhy); fclose(f); }
}
static uintptr_t EffectBlock() {
    typedef uintptr_t(__cdecl* Get_t)(const char*);
    uintptr_t block = ((Get_t)0x4D3940)("kfxfx");
    if (block && Read<BYTE>(block + 0x10)) return block;
    static bool tried;
    if (tried || !g_animFile) return 0;
    tried = true;
    char path[MAX_PATH + 32];
    snprintf(path, sizeof(path), "%skillfx_efek.ifp", g_dir);
    void* stream = ((void*(__cdecl*)(int, int, const void*))0x7ECEF0)(2, 1, path);
    if (!stream) return 0;
    ((void(__cdecl*)(void*, bool, const void*))0x4D47F0)(stream, true, NULL);
    ((int(__cdecl*)(void*, void*))0x7ECE20)(stream, NULL);
    block = ((Get_t)0x4D3940)("kfxfx");
    return block && Read<BYTE>(block + 0x10) ? block : 0;
}
// mainkan klip efek dan kunci waktunya ke waktu efek t, supaya pas dengan hantaman
static bool Perform(uintptr_t ped, int style, float t) {
    const uintptr_t clump = Read<uintptr_t>(ped + 0x18), block = EffectBlock();
    if (!clump || !block) return false;
    char name[8];
    snprintf(name, sizeof(name), "k%02d", style);
    void* clip = ((void*(__cdecl*)(const char*, uintptr_t))0x4D42F0)(name, block);
    if (!clip) return false;
    const uintptr_t a = (uintptr_t)((void*(__cdecl*)(uintptr_t, void*, int, float))0x4D4410)(clump, clip, 2, 8.0f);
    if (a && Readable((void*)(a + 0x20), 8)) {
        const float rate = 100.0f / g_opt[O_TIME], cur = *(float*)(a + 0x20);
        float speed = rate + (t - cur) * rate * 4;
        *(float*)(a + 0x24) = speed < 0 ? 0 : speed > rate * 4 ? rate * 4 : speed;
    }
    return true;
}
// putar badan: roll (miring), pitch (jungkir), yaw (putar)
static Vec3 Turn(Vec3 v, float yaw, float pitch, float roll) {
    Vec3 a = V(v.x * cosf(roll) + v.z * sinf(roll), v.y, v.z * cosf(roll) - v.x * sinf(roll));
    Vec3 b = V(a.x, a.y * cosf(pitch) - a.z * sinf(pitch), a.z * cosf(pitch) + a.y * sinf(pitch));
    return V(b.x * cosf(yaw) - b.y * sinf(yaw), b.y * cosf(yaw) + b.x * sinf(yaw), b.z);
}
static void Pose(uintptr_t ped, const Vec3& p, float yaw, float pitch, float roll) {
    uintptr_t m = Read<uintptr_t>(ped + 0x14);
    if (m && Readable((void*)m, 0x40)) {
        *(Vec3*)m = Turn(V(1, 0, 0), yaw, pitch, roll);
        *(Vec3*)(m + 0x10) = Turn(V(0, 1, 0), yaw, pitch, roll);
        *(Vec3*)(m + 0x20) = Turn(V(0, 0, 1), yaw, pitch, roll);
    }
    Place(ped, p);
}

// Duplikat hanya ada di layar Anda; server dan pemain lain tidak terpengaruh
static void Carry(Effect& e) {
    if (!CloneAlive(e)) return;
    const float t = e.age * 100.0f / g_opt[O_TIME];
    const Vec3 o = e.pos, g = V(o.x, o.y, o.z - 0.98f), hidden = V(o.x, o.y, o.z - 25);
    const float flat = -1.5708f;
    g_right = e.right;
    float yaw = atan2f(-g_right.y, -g_right.x), pitch = 0, roll = 0;    // menghadap kamera
    float z = 0, side = 0, deep = 0;
    const char* anim = "kx_whirl";
    bool gone = false;
    Vec3 p = o;

    switch (e.style) {
    case 0:                                 // kristal: berdiri, dibekukan, lalu pecah
        anim = "kx_shock"; gone = t >= BREAK_AT;
        break;
    case 1:                                 // petir: kejang
        anim = "kx_shock";
        if (t < 1.2f) { side = sinf(t * 23) * 0.025f; z = 0.35f * anim::ease(t * 5) + sinf(t * 17) * 0.02f; }
        else { const float k = Sat((t - 1.2f) * 4); z = 0.35f - 1.18f * k * k; pitch = flat * k * k; anim = "KO_shot_front"; }
        break;
    case 2:                                 // api: meronta berputar lalu roboh
        if (t < 1.6f) { anim = "kx_held"; yaw += sinf(t * 5) * 1.2f; side = sinf(t * 4) * 0.25f; }
        else { const float k = Sat((t - 1.9f) * 2); z = -0.8f * k; pitch = flat * k; anim = "KO_shot_front"; }
        break;
    case 3: {                               // lubang hitam: tersedot berputar
        float suck = Sat((t - 0.5f) / 1.8f);
        p = Around(V(o.x, o.y, o.z + 1.4f), 1.6f * (1 - suck), t * 2 + suck * suck * 14, -1.4f * (1 - suck));
        pitch = -suck * 9; roll = suck * suck * 11; yaw += suck * 8;
        gone = suck >= 1;
        break; }
    case 4: {                               // malaikat: ambil ancang-ancang, terbang melingkar, melesat
        AngelAct a = Angels(t);
        side = a.pos.x; deep = a.pos.y; z = a.pos.z; roll = a.roll; pitch = a.pitch;
        anim = t < 0.35f ? "cower" : "kx_fly";
        gone = t > 3.9f;
        break; }
    case 5:                                 // kembang api: meluncur ke langit
        anim = "kx_shock"; z = 1.6f * t * t; yaw += t * 9; gone = t > 2.1f;
        break;
    case 6:                                 // pedang: terhempas telentang
        if (t < 0.18f) anim = "kx_shock";
        else { float k = Sat((t - 0.18f) * 4); pitch = flat * k; z = -0.83f * k; anim = "KO_shot_front"; }
        break;
    case 7:                                 // es: ditusuk, kesakitan, lalu pecah
        anim = "kx_shock"; gone = t >= BREAK_AT;
        break;
    case 8: {                               // iblis: meronta, direbut, diangkat, dibawa masuk lava
        DemonAct a = Demons(t);
        side = a.victim.x; deep = a.victim.y; z = a.victim.z;
        anim = a.grab < 0.5f ? "kx_demon" : "kx_held";
        roll = sinf(t * 7) * 0.12f; pitch = -0.2f * a.grab; yaw += sinf(t * 5) * 0.2f;
        gone = a.dive >= 1;
        break; }
    case 9: {                               // UFO: lemas terangkat berputar pelan
        float lift = Sat((t - 1.0f) / 1.9f);
        anim = "kx_limp"; z = lift * 4; yaw += lift * 5; roll = sinf(t * 2) * 0.2f * lift;
        gone = lift >= 1;
        break; }
    case 10:                                // meteor: terpental jauh
        if (t < 0.6f) anim = "kx_shock";
        else {
            const float u = t - 0.6f < 1.14f ? t - 0.6f : 1.14f, spin = anim::ease(u / 1.14f);
            side = u * 3.5f; z = 5 * u - 4.9f * u * u;
            roll = 6.2832f * spin; pitch = -7.854f * spin;
            if (u >= 1.14f) { z = -0.7f - 0.13f * Sat((t - 1.74f) * 8); anim = "KO_shot_front"; }
        }
        break;
    case 11:                                // tornado: diputar naik
        p = Around(V(g.x, g.y, g.z + 1 + t), 0.9f, t * 7, 0);
        yaw += t * 12; roll = 1.1f; pitch = sinf(t * 5) * 0.8f;
        break;
    case 12:                                // palu: goyah, berlutut, lalu rata dengan tanah
        anim = "cower";
        if (t >= 2.32f) { const float u = anim::ease((t - 2.32f) * 9); pitch = flat * u; z = -0.88f * u; anim = "KO_shot_front"; }
        else if (t >= 1.35f) side = sinf((t - 1.35f) * 28) * 0.045f * Sat((1.75f - t) * 3);
        else if (t >= 0.55f) side = sinf((t - 0.55f) * 28) * 0.035f * Sat((0.95f - t) * 3);
        break;
    case 13: {                              // gurita: dililit, diayun, dibanting, ditenggelamkan
        OctoAct a = Octos(t);
        side = a.victim.x; deep = a.victim.y; z = a.victim.z;
        anim = a.held < 1 ? "kx_demon" : "kx_octo";
        roll = -a.victim.x * 0.5f; pitch = sinf(t * 5) * 0.15f; yaw += sinf(t * 4) * 0.25f;
        gone = z < -2.3f;
        break; }
    case 14:                                // matrix: glitch lalu hilang
        anim = "kx_shock"; z = t * 0.35f; side = sinf(t * 4) * 0.1f; yaw += t * 3;
        gone = t > 1.9f;
        break;
    default:                                // kuburan: roboh lalu tenggelam ke makam
        pitch = flat * Sat(t * 3); z = -0.83f * Sat(t * 3) - Sat((t - 1.0f) * 0.8f) * 1.2f; anim = "KO_shot_front";
        gone = t > 2.3f;
        break;
    }
    if (e.style != 3 && e.style != 11) { p = At(o, side, z); p.x -= g_right.y * deep; p.y += g_right.x * deep; }
    // samakan dengan skala model efek agar pas di tangan/tentakel
    float sc = g_opt[O_SIZE] / 100.0f * (1 + e.level * 0.08f);
    p = V(o.x + (p.x - o.x) * sc, o.y + (p.y - o.y) * sc, g.z + (p.z - g.z) * sc);
    if (e.style == 0 || e.style == 7) p = o;      // harus pas dengan serpihan tubuhnya
    {                                       // haluskan perpindahan posisi dan putaran
        static struct { float age, yaw, pitch, roll; Vec3 p; uintptr_t ped; } sm[6];
        const int slot = (int)(&e - g_fx);
        const float step = e.age - sm[slot].age;
        if (!gone && e.style != 0 && e.style != 7 && sm[slot].ped == e.clone && step > 0 && step < 0.2f) {
            const float k = 1 - expf(-step * (e.style == 8 || e.style == 13 ? 34.0f : 18.0f));
            float turn = yaw - sm[slot].yaw;
            turn -= 6.2831853f * floorf((turn + 3.14159265f) / 6.2831853f);
            yaw = sm[slot].yaw + turn * k;
            pitch = sm[slot].pitch + (pitch - sm[slot].pitch) * k;
            roll = sm[slot].roll + (roll - sm[slot].roll) * k;
            p = V(sm[slot].p.x + (p.x - sm[slot].p.x) * k, sm[slot].p.y + (p.y - sm[slot].p.y) * k, sm[slot].p.z + (p.z - sm[slot].p.z) * k);
        }
        sm[slot].age = e.age; sm[slot].yaw = yaw; sm[slot].pitch = pitch; sm[slot].roll = roll; sm[slot].p = p; sm[slot].ped = e.clone;
    }
    if (!Perform(e.clone, e.style, t)) Animate(e.clone, anim);    // cadangan bila ped.ifp tidak cocok
    Pose(e.clone, gone ? hidden : p, yaw, pitch, roll);
}

// emote buatan sendiri (killfx.ifp), hanya terlihat di layar sendiri
struct Emote { const char* title; const char* anim; };
static const Emote EMOTE[] = {
    { "GOYANG", "kx_goyang" }, { "HORMAT", "kx_hormat" }, { "SANG JUARA", "kx_juara" }, { "DAB", "kx_dab" },
    { "DADAH", "kx_dadah" }, { "GARUDA", "kx_garuda" }, { "BINARAGA", "kx_binaraga" },
};
static const int EMOTES = sizeof(EMOTE) / sizeof(EMOTE[0]);
static int g_emote = -1;
static DWORD g_emoteStart;

static void PlayEmote() {
    if (g_emote >= 0 && LocalPed() && CustomBlock()) Animate(LocalPed(), EMOTE[g_emote].anim);
}
static void StartEmote(int e) {
    g_emote = e;
    g_emoteStart = GetTickCount();
}
static void StopEmote() {
    if (g_emote >= 0 && LocalPed()) Animate(LocalPed(), "IDLE_stance");
    g_emote = -1;
}

// hanya visual di layar sendiri; dimunculkan lagi begitu dia hidup kembali atau efek selesai
static void HideCorpse(Effect& e) {
    const uintptr_t ped = e.ped >= 0 && CloneAlive(e) ? PedAt(e.ped) : 0;
    bool dead = false;
    if (ped && ped != LocalPed() && PoolIndex(ped) >= 0 && !(PoolFlag(e.ped) & 0x80)) {
        const int st = Read<int>(ped + 0x530);
        dead = st == 54 || st == 55 || Read<float>(ped + 0x540, 100.0f) <= 0.0f;
    }
    if (!g_opt[O_HIDE] || !dead || (e.hidden && e.hidden != ped)) ShowPed(e);
    if (g_opt[O_HIDE] && dead && Readable((void*)(ped + 0x1C), 4)) { *(DWORD*)(ped + 0x1C) &= ~0x80u; e.hidden = ped; }
}
// ================================================================ lapisan sinematik per efek
static void Bolt(Vec3 a, Vec3 b, float w, DWORD col, float al, int seed) {      // petir bercabang
    Vec3 prev = a;
    for (int i = 1; i <= 11; i++) {
        const float k = i / 11.0f, j = i < 11 ? 0.34f : 0;
        const Vec3 p = V(a.x + (b.x - a.x) * k + (Noise(seed, i) - 0.5f) * j * 2, a.y + (b.y - a.y) * k + (Noise(seed + 7, i) - 0.5f) * j * 2,
                         a.z + (b.z - a.z) * k + (Noise(seed + 13, i) - 0.5f) * j);
        Line3D(prev, p, w * 3.2f, Col(col, al * 0.3f));
        Line3D(prev, p, w, Col(0xFFFFFF, al));
        if (i == 4 || i == 8) {
            const Vec3 q = V(p.x + (Noise(seed, i + 20) - 0.5f) * 1.8f, p.y + (Noise(seed, i + 30) - 0.5f) * 1.8f, p.z - 0.7f);
            Line3D(p, q, w * 0.6f, Col(col, al * 0.8f));
        }
        prev = p;
    }
}
static void Cracks(const Vec3& g, float len, int n, DWORD col, float al) {       // retakan menyala di tanah
    for (int i = 0; i < n; i++) {
        Vec3 prev = V(g.x, g.y, g.z + 0.05f);
        for (int k = 1; k <= 5; k++) {
            const float a = i * TAU / n + (Noise(i, k) - 0.5f) * 0.7f;
            const Vec3 p = Around(g, len * k / 5.0f, a, 0.05f);
            Line3D(prev, p, 0.06f * (1 - k / 6.0f), Col(col, al));
            prev = p;
        }
    }
}
static void Smoke(const Vec3& c, float spread, float size, int n, float t, float rise, DWORD col, float al) {
    Blend(false);
    for (int i = 0; i < n; i++) {
        const float k = fmodf(t * 0.45f + i * 0.618f, 1.0f), a = i * 2.39996f + t * 0.4f;
        const Vec3 p = Around(c, spread * (0.3f + (i % 5) * 0.18f) * (0.6f + k), a, k * rise);
        Sprite(p, size * (0.6f + k), Col(col, al * sinf(k * 3.14159f)), TX_SMOKE, a);
    }
    Blend(true);
}
static void Swirl(const Vec3& c, float r, float height, int n, float t, float speed, float size, DWORD col, float al, int tex) {
    for (int i = 0; i < n; i++) {
        const float k = fmodf(t * speed + i / (float)n, 1.0f), a = i * 2.39996f + t * 3 + k * 5;
        Sprite(Around(c, r * (1 - k * 0.45f), a, k * height), size * (1 - k * 0.6f), Col(col, al * sinf(k * 3.14159f)), tex, a);
    }
}
static void Grand(const Effect& e, float t, DWORD col) {
    const Vec3 o = e.pos, g = V(o.x, o.y, o.z - 0.98f);
    const float life = Life(e.style), end = Sat((life - t) * 1.6f);
    const float q = g_opt[O_QUAL] == 0 ? 0.55f : g_opt[O_QUAL] == 1 ? 1.0f : 1.4f;
    #define N(x) ((int)((x) * q))
    switch (e.style) {
    case 1: {                               // petir: awan badai, sambaran bercabang, listrik merayap
        const Vec3 sky = V(o.x, o.y, o.z + 4.6f);
        Smoke(V(sky.x, sky.y, sky.z - 0.3f), 2.0f, 1.3f, N(16), t * 0.6f, 0.5f, 0x1A2040, 0.75f * end * Sat(t * 4));
        for (int s = 0; s < 6; s++) {
            const float at = s == 0 ? 0.02f : 0.35f + (s - 1) * 0.3f, u = t - at;
            if (u < 0 || u > 0.22f) continue;
            const Vec3 hit = s % 2 ? Around(g, 1.6f, s * 2.1f, 0) : V(o.x, o.y, o.z + 0.3f);
            Bolt(Around(sky, 1.0f, s * 1.7f, 0), hit, 0.05f, col, 1 - u / 0.22f, s * 31 + (int)(t * 30));
            Sprite(hit, 1.5f * (1 - u / 0.22f), Col(0xFFFFFF, 1 - u / 0.22f), TX_GLOW, 0);
        }
        const float live = Sat((2.6f - t) * 1.5f);
        for (int i = 0; i < N(7); i++) {     // busur listrik di tanah dan badan
            const int f = (int)(t * 18) + i * 17;
            Bolt(Around(g, 0.2f, i * 0.9f, 0.1f), Around(g, 1.2f + Noise(f, i) * 1.4f, i * 0.9f + Noise(i, f), 0.05f), 0.012f, col, live * (Noise(f, 3) > 0.35f ? 0.9f : 0), f);
        }
        for (int i = 0; i < 3; i++) Sprite(Around(o, 1.1f, t * 4 + i * 2.094f, 0.3f + sinf(t * 5 + i) * 0.4f), 0.28f, Col(col, live), TX_STAR, t * 6);
        break; }
    case 2: {                               // api neraka: tornado api, pilar meletus berurutan, magma retak
        Cracks(g, 2.8f * Sat(t * 1.5f), 9, 0xFF5010, end * (0.7f + 0.3f * sinf(t * 9)));
        Swirl(g, 1.25f, 4.2f, N(52), t, 0.85f, 0.55f, 0xFF7010, end, TX_SMOKE);
        Swirl(g, 0.7f, 3.4f, N(26), t * 1.3f, 1.1f, 0.3f, 0xFFE070, end, TX_GLOW);
        for (int i = 0; i < 8; i++) {
            const float u = t - 0.25f - i * 0.1f;
            if (u < 0 || u > 0.9f) continue;
            const Vec3 b = Around(g, 2.4f, i * TAU / 8, 0);
            const float h = 2.6f * sinf(Sat(u / 0.9f) * 3.14159f);
            Line3D(b, V(b.x, b.y, b.z + h), 0.3f, Col(0xFF4800, 0.65f * end));
            Line3D(b, V(b.x, b.y, b.z + h * 0.8f), 0.1f, Col(0xFFF0A0, end));
            Sprite(V(b.x, b.y, b.z + h), 0.5f, Col(0xFF9020, end), TX_SMOKE, u * 9);
        }
        Smoke(V(g.x, g.y, g.z + 3.0f), 0.9f, 0.9f, N(10), t, 1.8f, 0x180804, 0.6f * end * Sat(t - 0.5f));
        const float u = t - 1.6f;
        if (u > 0 && u < 0.8f) { Sprite(o, 1.5f + u * 4, Col(0xFFA030, 1 - u / 0.8f), TX_GLOW, 0); Ring(V(g.x, g.y, g.z + 0.1f), u * 6, 0.18f, Col(0xFF7010, 1 - u / 0.8f)); }
        break; }
    case 3: {                               // lubang hitam: cakram akresi, semburan kutub, supernova
        const Vec3 c = V(o.x, o.y, o.z + 1.4f);
        const float on = Sat(t * 2) * (t < 2.45f ? 1 : 0);
        for (int i = 0; i < N(90) && on > 0; i++) {
            const float k = fmodf(t * 0.55f + i * 0.0111f, 1.0f), r = 2.7f * (1 - k) + 0.55f, a = i * 0.5f * 6.2832f * 0.5f + t * 2.5f + k * 9 + (i % 2) * 3.14159f;
            const Vec3 p = Around(c, r, a, cosf(a) * r * 0.22f), tail = Around(c, r * 1.07f, a - 0.22f, cosf(a - 0.22f) * r * 0.23f);
            Line3D(tail, p, 0.035f, Col(k > 0.7f ? 0xFFE0FF : (i % 3 ? col : 0x50A0FF), k * on));
        }
        if (on > 0) {
            for (int s = -1; s <= 1; s += 2) {
                Line3D(c, V(c.x, c.y, c.z + s * 3.6f * Sat(t - 0.4f)), 0.2f, Col(col, 0.5f * on));
                Line3D(c, V(c.x, c.y, c.z + s * 3.0f * Sat(t - 0.4f)), 0.05f, Col(0xFFFFFF, 0.9f * on));
            }
            for (int i = 0; i < 3; i++) { const float k = fmodf(t * 1.4f + i / 3.0f, 1.0f); Ring(c, 3.0f * (1 - k), 0.025f, Col(col, k * on)); }
        }
        const float u = t - 2.55f;
        if (u > 0 && u < 0.9f) {
            const float k = 1 - u / 0.9f;
            Sprite(c, 1 + u * 7, Col(0xFFFFFF, k * k), TX_GLOW, 0); Sprite(c, 4 * k, Col(col, k), TX_STAR, u * 2);
            for (int i = 0; i < N(40); i++) { const float z = 1 - 2 * (i + 0.5f) / N(40), r = sqrtf(1 - z * z), a = i * 2.39996f, d = 5.5f * (1 - expf(-u * 4));
                Line3D(V(c.x + r * cosf(a) * d * 0.7f, c.y + r * sinf(a) * d * 0.7f, c.z + z * d * 0.7f), V(c.x + r * cosf(a) * d, c.y + r * sinf(a) * d, c.z + z * d), 0.04f, Col(i % 2 ? col : 0x80C0FF, k)); }
        }
        break; }
    case 4: {                               // sayap malaikat: sinar surgawi, bulu cahaya, ledakan halo
        for (int i = 0; i < 6; i++) {
            const Vec3 b = Around(g, i ? 1.3f : 0, i * 1.2566f + t * 0.35f, 0);
            const float al = end * Sat(t * 2 - i * 0.12f) * (0.55f + 0.45f * sinf(t * 4 + i));
            Line3D(b, V(b.x + 0.7f, b.y, b.z + 8), i ? 0.2f : 0.7f, Col(0xFFE9A0, al * (i ? 0.3f : 0.16f)));
        }
        Swirl(g, 1.4f, 4.5f, N(36), t, 0.4f, 0.11f, 0xFFF4C0, end, TX_STAR);
        for (int i = 0; i < N(22); i++) {    // bulu cahaya melayang turun
            const float k = fmodf(t * 0.35f + i * 0.047f, 1.0f), a = i * 2.4f;
            const Vec3 p = Around(o, 0.6f + (i % 5) * 0.35f, a + sinf(t * 2 + i) * 0.3f, 3.0f - k * 4.0f);
            Line3D(p, V(p.x + sinf(t * 3 + i) * 0.18f, p.y, p.z - 0.13f), 0.035f, Col(0xFFFFFF, end * sinf(k * 3.14159f)));
        }
        const float u = t - 0.35f, v = t - 2.9f;
        if (u > 0 && u < 0.7f) { Ring(V(g.x, g.y, g.z + 0.1f), u * 6, 0.16f, Col(0xFFE9A0, 1 - u / 0.7f)); Sprite(o, 2.5f, Col(0xFFFFFF, (1 - u / 0.7f) * 0.6f), TX_GLOW, 0); }
        if (v > 0 && v < 1) { const Vec3 s = V(o.x, o.y, o.z + 4.8f); Sprite(s, 1 + v * 3, Col(0xFFF0C0, 1 - v), TX_STAR, v); Ring(s, v * 3.5f, 0.1f, Col(0xFFE9A0, 1 - v)); }
        break; }
    case 5: {                               // kembang api: roket meluncur, mekar dua lapis, gemerlap jatuh, penutup hati
        static const DWORD C[6] = { 0xFF4090, 0x40E0FF, 0xFFD840, 0x70FF60, 0xC070FF, 0xFF8030 };
        for (int b = 0; b < 6; b++) {
            const float at = 0.15f + b * 0.34f, u = t - at;
            const Vec3 base = Around(g, 2.2f, b * 2.39996f, 0), top = V(base.x, base.y, base.z + 3.4f + (b % 3) * 0.8f);
            if (u < 0) {
                if (u > -0.45f) { const float k = 1 + u / 0.45f, z = base.z + (top.z - base.z) * (1 - (1 - k) * (1 - k));
                    Line3D(V(base.x, base.y, z - 0.7f), V(base.x, base.y, z), 0.035f, Col(0xFFC060, 0.8f)); Sprite(V(base.x, base.y, z), 0.14f, Col(0xFFFFFF, 1), TX_GLOW, 0); }
                continue;
            }
            if (u > 1.3f) continue;
            const float d = 2.2f * (1 - expf(-u * 4.5f)), al = Sat(1.3f - u);
            const int cnt = N(34);
            if (u < 0.25f) Sprite(top, 1.6f * (1 - u * 4), Col(0xFFFFFF, 1 - u * 4), TX_GLOW, 0);
            for (int i = 0; i < cnt; i++) {
                const float z = 1 - 2 * (i + 0.5f) / cnt, r = sqrtf(1 - z * z), a = i * 2.39996f;
                for (int layer = 0; layer < 2; layer++) {
                    const float dd = d * (layer ? 0.55f : 1), fall = u * u * 0.9f;
                    const Vec3 p = V(top.x + r * cosf(a) * dd, top.y + r * sinf(a) * dd, top.z + z * dd - fall);
                    const Vec3 p0 = V(top.x + r * cosf(a) * dd * 0.82f, top.y + r * sinf(a) * dd * 0.82f, top.z + z * dd * 0.82f - fall * 0.7f);
                    if (layer) Sprite(p, 0.07f, Col(0xFFFFFF, al * (Noise(i, (int)(t * 20)) > 0.4f ? 1.0f : 0.15f)), TX_STAR, 0);
                    else Line3D(p0, p, 0.028f, Col(C[b], al));
                }
            }
        }
        const float u = t - 2.35f;
        if (u > 0 && u < 1.2f) {
            const float s = 1.9f * (1 - expf(-u * 5)) / 16.0f, al = Sat(1.2f - u);
            for (int i = 0; i < N(48); i++) {
                const float a = i * TAU / N(48), hx = 16 * powf(sinf(a), 3), hz = 13 * cosf(a) - 5 * cosf(2 * a) - 2 * cosf(3 * a) - cosf(4 * a);
                const Vec3 p = At(V(o.x, o.y, o.z + 3.4f - u * u * 0.4f), hx * s, hz * s);
                Sprite(p, 0.13f, Col(0xFF3070, al), TX_GLOW, 0); Sprite(p, 0.1f, Col(0xFFFFFF, al * 0.7f), TX_STAR, t * 5 + i);
            }
        }
        break; }
    case 8: {                               // iblis: gerbang neraka, petir merah, asap, letusan penutup
        const float open = Sat(t * 2) * Sat((4.3f - t) * 2);
        Cracks(g, 3.8f * open, 11, 0xFF2808, open);
        for (int i = 0; i < N(44); i++) {    // dinding api melingkar
            const float a = i * TAU / N(44), k = fmodf(t * 1.3f + i * 0.37f, 1.0f);
            Sprite(Around(g, 3.3f, a, k * 1.5f), 0.45f * (1 - k), Col(k < 0.3f ? 0xFFC040 : 0xC01800, open * (1 - k)), TX_SMOKE, a + t * 2);
        }
        Smoke(g, 2.4f, 1.1f, N(14), t, 2.4f, 0x140404, 0.55f * open);
        for (int s = 0; s < 4; s++) {
            const float at = s < 2 ? 0.4f + s * 0.12f : 1.1f + (s - 2) * 0.1f, u = t - at;
            if (u < 0 || u > 0.2f) continue;
            const Vec3 b = Around(g, 2.6f, s * 1.8f + 0.5f, 0);
            Bolt(V(b.x, b.y, b.z + 6), b, 0.05f, 0xFF2010, 1 - u * 5, s * 41 + (int)(t * 30));
        }
        const float u = t - 3.5f;
        if (u > 0 && u < 0.9f) {
            const float k = 1 - u / 0.9f;
            Line3D(g, V(g.x, g.y, g.z + 8 * Sat(u * 5)), 1.2f * k, Col(0xFF3808, 0.7f * k)); Line3D(g, V(g.x, g.y, g.z + 8 * Sat(u * 5)), 0.35f * k, Col(0xFFF0A0, k));
            Ring(V(g.x, g.y, g.z + 0.1f), u * 8, 0.22f, Col(0xFF6010, k));
        }
        break; }
    case 9: {                               // UFO: cincin pemindai, debu tersedot, lompatan warp
        const float beam = Sat((t - 0.7f) * 3) * Sat((3.1f - t) * 4);
        for (int i = 0; i < 5; i++) { const float k = fmodf(t * 1.1f + i * 0.2f, 1.0f); Ring(V(g.x, g.y, g.z + k * 4.2f), 1.45f - k * 0.95f, 0.03f, Col(col, beam * sinf(k * 3.14159f))); }
        Swirl(g, 1.2f, 4.2f, N(40), t, 0.9f, 0.09f, 0xC0FFE0, beam, TX_STAR);
        for (int i = 0; i < N(18); i++) { const float a = i * TAU / N(18) + t; Line3D(Around(g, 2.6f, a, 0.06f), Around(g, 1.4f, a + 0.4f, 0.06f), 0.03f, Col(col, beam * 0.8f)); }
        Smoke(g, 1.8f, 0.5f, N(10), t * 1.5f, 0.3f, 0x506860, 0.4f * beam);
        const Vec3 ship = V(o.x, o.y, o.z + 4.2f);
        Sprite(ship, 1.8f, Col(col, 0.3f * Sat(t * 2) * Sat((3.45f - t) * 3) * (0.8f + 0.2f * sinf(t * 30))), TX_GLOW, 0);
        const float u = t - 3.5f;
        if (u > 0 && u < 0.6f) { const float k = 1 - u / 0.6f; Sprite(ship, 3.5f * k, Col(0xFFFFFF, k), TX_STAR, 0); Ring(ship, u * 8, 0.14f, Col(col, k)); Line3D(ship, V(ship.x, ship.y, ship.z + 14 * Sat(u * 4)), 0.2f * k, Col(col, k)); }
        break; }
    case 10: {                              // meteor: ekor api panjang, jamur ledakan, kawah membara
        const float hit = 0.6f;
        if (t < hit) {
            const float k = 1 - t / hit;
            const Vec3 p = At(g, 6 * k, 12 * k + 0.2f);
            for (int i = 0; i < N(30); i++) {
                const float d = i * 0.035f;
                const Vec3 s = At(p, d * 6 + (Noise(i, (int)(t * 30)) - 0.5f) * 0.3f, d * 12);
                Sprite(s, 0.75f * (1 - i / (float)N(30)) + 0.1f, Col(i < 6 ? 0xFFF0A0 : (i < 16 ? 0xFF8010 : 0x902010), 1 - i / (float)N(30)), TX_SMOKE, i + t * 9);
            }
            Ring(V(g.x, g.y, g.z + 0.06f), 0.4f + 1.6f * k, 0.05f, Col(0xFF5010, 1 - k));    // bayangan sasaran
            break;
        }
        const float u = t - hit;
        if (u < 0.5f) { Sprite(o, 2 + u * 8, Col(0xFFFFFF, 1 - u * 2), TX_GLOW, 0); Sprite(o, 4.5f * (1 - u * 2), Col(0xFFB040, 1 - u * 2), TX_STAR, 0.3f); }
        for (int i = 0; i < 3; i++) { const float k = u - i * 0.13f; if (k > 0 && k < 0.8f) Ring(V(g.x, g.y, g.z + 0.08f + i * 0.2f), k * (8 - i * 1.5f), 0.2f, Col(i ? 0xFF8020 : 0xFFF0C0, 1 - k / 0.8f)); }
        Cracks(g, 3.6f * Sat(u * 4), 12, 0xFF6010, end);
        const float up = 1 - expf(-u * 2.2f);
        for (int i = 0; i < N(34); i++) {    // awan jamur
            const bool cap = i % 3 != 0;
            const float a = i * 2.39996f, r = cap ? (0.3f + (i % 7) * 0.2f) * up : 0.3f, z = cap ? 3.6f * up + sinf(i * 1.3f) * 0.35f : (i % 11) * 0.3f * up;
            const Vec3 p = Around(g, r, a, z);
            Sprite(p, 0.65f, Col(u < 0.35f ? 0xFFD060 : (u < 0.9f ? 0xC04008 : 0x501808), Sat(2.2f - u) * 0.85f), TX_SMOKE, a + u);
        }
        for (int i = 0; i < N(16); i++) {
            const float a = i * 2.4f, v = 2.5f + (i % 4), k = u < 1.3f ? u : 1.3f;
            const Vec3 p = Around(g, v * k, a, (4 + (i % 3)) * k - 4.9f * k * k), p0 = Around(g, v * (k - 0.07f), a, (4 + (i % 3)) * (k - 0.07f) - 4.9f * (k - 0.07f) * (k - 0.07f));
            if (p.z > g.z - 0.1f) { Line3D(p0, p, 0.07f, Col(0xFF9020, end)); Sprite(p, 0.2f, Col(0xFFE080, end), TX_GLOW, 0); }
        }
        break; }
    case 14: {                              // matrix: lantai digital, hujan data, pemindai, badan terurai voxel
        const float on = Sat(t * 3) * end;
        for (int i = -4; i <= 4; i++) {
            Line3D(V(g.x + i * 0.55f, g.y - 2.2f, g.z + 0.05f), V(g.x + i * 0.55f, g.y + 2.2f, g.z + 0.05f), 0.012f, Col(0x20FF60, on * 0.55f));
            Line3D(V(g.x - 2.2f, g.y + i * 0.55f, g.z + 0.05f), V(g.x + 2.2f, g.y + i * 0.55f, g.z + 0.05f), 0.012f, Col(0x20FF60, on * 0.55f));
        }
        for (int c = 0; c < N(30); c++) {
            const Vec3 b = Around(g, 0.8f + (c % 6) * 0.32f, c * 2.39996f, 0);
            const float head = 4.5f - fmodf(t * (2.2f + (c % 4) * 0.5f) + c * 0.73f, 4.5f);
            for (int k = 0; k < 8; k++) {
                const float z = head + k * 0.15f;
                if (z > 4.5f) break;
                const float h = Noise(c * 13 + k, (int)(t * 12)) > 0.5f ? 0.1f : 0.05f;
                Line3D(V(b.x, b.y, b.z + z), V(b.x, b.y, b.z + z + h), 0.035f, Col(k ? 0x20FF60 : 0xE0FFE8, on * (1 - k / 8.0f)));
            }
        }
        const float scan = Sat((t - 0.2f) / 1.0f);
        if (t < 1.9f) { const Vec3 s = V(g.x, g.y, g.z + scan * 2.1f); Ring(s, 0.75f, 0.035f, Col(0x80FFA0, 1)); Sprite(s, 0.8f, Col(0x20FF60, 0.35f), TX_GLOW, 0); }
        const float u = t - 1.2f;
        if (u > 0 && u < 1.6f)
            for (int i = 0; i < N(70); i++) {
                const float bx = (Noise(i, 1) - 0.5f) * 0.7f, bz = Noise(i, 2) * 1.8f, delay = (1.8f - bz) * 0.35f, v = u - delay;
                if (v < 0) continue;
                const Vec3 p = At(V(g.x, g.y, g.z + bz + v * v * 2.0f), bx * (1 + v * 2.5f), 0);
                const float s = 0.045f * Sat(1.2f - v);
                Line3D(p, V(p.x, p.y, p.z + s * 1.6f), s, Col(i % 4 ? 0x20FF60 : 0xE0FFE8, Sat(1.2f - v)));
            }
        break; }
    case 15: {                              // kuburan: sinar bulan, kabut, arwah berputar, lilin roh
        const float on = Sat(t * 2) * end;
        Line3D(V(g.x - 1.5f, g.y, g.z + 8), V(g.x, g.y, g.z), 0.9f, Col(0x8098FF, 0.14f * on));
        Line3D(V(g.x - 1.5f, g.y, g.z + 8), V(g.x, g.y, g.z), 0.25f, Col(0xC8D8FF, 0.25f * on));
        Sprite(V(g.x - 1.5f, g.y, g.z + 7.6f), 1.1f, Col(0xD0E0FF, on), TX_GLOW, 0);
        Smoke(V(g.x, g.y, g.z + 0.05f), 2.6f, 0.8f, N(22), t * 0.7f, 0.35f, 0x7888A8, 0.45f * on);
        for (int s = 0; s < 4; s++) {       // arwah dengan ekor panjang
            const float u = t - 0.5f - s * 0.25f;
            if (u < 0) continue;
            for (int k = 0; k < 14; k++) {
                const float v = u - k * 0.035f;
                if (v < 0) break;
                const Vec3 p = Around(g, 1.7f - v * 0.35f, s * 1.5708f + v * 3.4f, 0.3f + v * 1.3f);
                Sprite(p, (k ? 0.22f : 0.34f) * (1 - k / 15.0f), Col(k ? 0x60C8FF : 0xE8FFFF, on * (1 - k / 14.0f)), TX_GLOW, 0);
            }
        }
        for (int i = 0; i < 9; i++) { const float a = i * 0.698f, f = 0.8f + 0.2f * sinf(t * 23 + i * 5);
            const Vec3 p = Around(g, 2.3f, a, 0.3f); Sprite(p, 0.2f * f, Col(0x50FFB0, on * Sat(t * 4 - i * 0.2f)), TX_SMOKE, t * 3 + i); Sprite(p, 0.07f, Col(0xFFFFFF, on), TX_GLOW, 0); }
        break; }
    case 7: {                               // badai es: salju berpusar, kabut beku, ledakan salju
        const float on = Sat(t * 2) * end;
        for (int i = 0; i < N(90); i++) {
            const float k = fmodf(t * 0.35f + i * 0.0111f, 1.0f), a = i * 2.39996f + t * (2.0f + (i % 3) * 0.6f);
            const float r = 1.2f + (i % 9) * 0.25f;
            const Vec3 p = Around(g, r, a, 3.6f * (1 - k)), p0 = Around(g, r, a - 0.12f, 3.6f * (1 - k) + 0.05f);
            Line3D(p0, p, i % 7 ? 0.018f : 0.04f, Col(i % 4 ? 0xFFFFFF : 0x90D8FF, on * sinf(k * 3.14159f)));
        }
        Smoke(V(g.x, g.y, g.z + 0.05f), 2.0f, 0.75f, N(14), t, 0.5f, 0xB8E0FF, 0.35f * on);
        const float u = t - 2.40f;
        if (u > 0 && u < 0.8f) { Sprite(o, 1.5f + u * 4, Col(0xD8F4FF, 1 - u / 0.8f), TX_GLOW, 0); Ring(V(g.x, g.y, g.z + 0.1f), u * 7, 0.2f, Col(0xC0ECFF, 1 - u / 0.8f)); }
        break; }
    }
    #undef N
}
// benda padat tambahan: tangan tengkorak bangkit dari kubur
static void GraveHands(Mesh& m, float t) {
    const float g = -0.98f;
    for (int i = 0; i < 7; i++) {
        const float a = i * 0.898f + 0.4f, up = Sat((t - 0.2f - i * 0.09f) * 2.4f) * Sat((3.2f - t) * 2), r = 0.85f + (i % 3) * 0.4f;
        if (up <= 0.02f) continue;
        const float grab = 0.5f + 0.5f * sinf(t * 6 + i * 2);
        const P3 base = P(cosf(a) * r, sinf(a) * r, g - 0.1f), inward = Norm(P(-cosf(a), -sinf(a), 0));
        const P3 wrist = base + inward * (0.16f * up) + P(0, 0, 0.62f * up);
        Tube(m, base, Mix(base, wrist, 0.5f) - inward * 0.12f, wrist, 0.06f, 0.035f, 0xC8C0A8, 0.3f, 6, 6);
        for (int f = -2; f <= 1; f++) {
            const P3 side = Norm(Cross(inward, P(0, 0, 1))) * (f * 0.055f + 0.02f);
            const P3 mid = wrist + side + inward * 0.05f + P(0, 0, 0.17f * up);
            Tube(m, wrist, Mix(wrist, mid, 0.5f), mid, 0.024f, 0.017f, 0xD8D0B8, 0.4f, 3, 5);
            Tube(m, mid, mid + inward * 0.08f + P(0, 0, 0.07f), mid + inward * (0.08f + 0.1f * grab) + side * 0.3f + P(0, 0, 0.09f - 0.08f * grab), 0.018f, 0.005f, 0xD8D0B8, 0.4f, 4, 5);
        }
    }
}

static void DrawWorld(const Effect& e, DWORD col) {
    const float t = e.age * 100.0f / g_opt[O_TIME];
    const float fade = t < 1.6f ? 1 : Sat(1 - (t - 1.6f) / 0.9f);
    const int n = (20 + e.level * 8) * g_opt[O_COUNT] / 100 * (g_opt[O_QUAL] + 2) / (g_opt[O_CLEAN] ? 10 : 4);
    const Vec3 o = e.pos, g = V(o.x, o.y, o.z - 0.98f);
    g_origin = o;
    g_right = e.right;
    g_scale = g_opt[O_SIZE] / 100.0f * (1 + e.level * 0.08f);
    if (t < 0.6f) Ring(V(g.x, g.y, g.z + 0.05f), 0.6f + t * 6, 0.1f, Col(col, 1 - t / 0.6f));
    {                                       // lambang khas tiap efek, berputar pelan
        float life = Life(e.style) - 0.3f, in = Sat(t * 5) * Sat((life - t) * 2);
        float rad = (e.style == 8 || e.style == 13 ? 3.4f : 2.0f) * (0.4f + 0.6f * Sat(t * 3));
        const Vec3 f = V(g.x, g.y, g.z + (e.style == 8 || e.style == 13 ? 0.02f : 0.07f));
        if (in > 0 && !Seal(f, rad, e.style, Col(col, in), t * 0.6f)) Ring(f, rad * 0.75f, 0.04f, Col(col, in));
    }
    if (!g_opt[O_REAL] && e.style != 0 && e.style != 7) Burst(o, t, n, col, fade);

    if (e.style == 9) {                     // sinar penculik
        float beam = Sat((t - 0.7f) * 3) * (1 - Sat((t - 3.0f) * 4));
        Vec3 u = V(o.x, o.y, o.z + 3.8f);
        for (int i = 0; i < 20; i++) {
            float a1 = i * TAU / 20, a2 = (i + 1) * TAU / 20;
            DWORD c1 = Col(col, beam * 0.25f), c0 = Col(col, beam * 0.03f);
            Tri3D(Around(u, 0.5f, a1, 0), Around(g, 1.3f, a1, 0), Around(g, 1.3f, a2, 0), c1, c0, c0);
        }
    }
    DrawModels(e, t);
    Grand(e, t, col);
    for (int n = 0; n < 3; n++) {           // hantaman besar: satu gelombang tipis di tanah
        const HitAt h = HITS[e.style][n];
        const float u = t - h.t;
        if (h.p < 0.6f || u < 0 || u > 0.5f) continue;
        const float q = 1 - u / 0.5f;
        Ring(V(g.x, g.y, g.z + 0.08f), (1 - q * q) * 4.5f * h.p, 0.07f * h.p, Col(col, q * q * 0.8f));
    }
    Blend(true);
    if (e.style == 8 && t > 0.6f && t < 4.0f) {     // sorot mata iblis
        DemonAct d = Demons(t);
        const P3 head = d.body + P(sinf(t * 2.3f) * 0.04f, -0.56f, 1.65f);
        for (int side = -1; side <= 1; side += 2) {
            Vec3 w = At(o, head.x + side * 0.105f, head.z);
            w.x -= g_right.y * head.y; w.y += g_right.x * head.y;
            if (w.z > g.z) Sprite(w, 0.13f, Col(0xFF6010, 0.85f * fade + (t < 3.5f ? 0.85f : 0)), TX_GLOW, 0);
        }
    }
    Vec3 vp;
    if (!g_opt[O_CLEAN] && CloneAlive(e) && EntityPos(e.clone, vp) && vp.z > g.z - 0.5f) {   // pita cahaya mengelilingi korban
        float keep = g_scale, show = Sat(t * 3) * Sat((2.4f - t) * 2);
        g_scale = 1;
        for (int h = 0; h < 2; h++)
            for (int i = 0; i < 18; i++) {
                float a = t * 7 + h * 3.1416f - i * 0.22f, b = a - 0.22f;
                Line3D(V(vp.x + cosf(a) * 0.65f, vp.y + sinf(a) * 0.65f, vp.z - 0.7f + fmodf(t * 0.9f, 1.4f) + sinf(a * 0.5f) * 0.15f),
                       V(vp.x + cosf(b) * 0.65f, vp.y + sinf(b) * 0.65f, vp.z - 0.7f + fmodf(t * 0.9f, 1.4f) + sinf(b * 0.5f) * 0.15f),
                       0.05f * (1 - i / 18.0f), Col(h ? 0xFFFFFF : col, show * (1 - i / 18.0f)));
            }
        g_scale = keep;
    }

    switch (e.style) {
    case 1:                                 // petir
        for (int b = 0; b < 3 + e.level; b++) {
            Vec3 prev = Around(g, b * 0.4f, b * 2.4f, 0);
            int frame = (int)(t * 14);
            for (int i = 1; i <= 12; i++) {
                float j = sinf((i + b * 13 + frame * 7) * 12.9898f) * 0.55f, k = sinf((i * 3 + b + frame * 5) * 78.233f) * 0.55f;
                Vec3 next = V(g.x + j, g.y + k, g.z + i * 0.9f);
                float a = t < 1.2f ? (frame % 3 ? 1.0f : 0.35f) : 0;
                Line3D(prev, next, 0.13f, Col(col, a));
                Line3D(prev, next, 0.035f, Col(0xFFFFFF, a));
                prev = next;
            }
        }
        Shards(o, t, n / 2, 3.0f, 4.9f, 0.05f, col, fade);
        break;
    case 2:                                 // api
        for (int i = 0; i < n * 2; i++) {
            float k = fmodf(t * 1.6f + i * 0.137f, 1.0f), r = (0.2f + (i % 9) * 0.11f) * (1 - k * 0.6f);
            Sprite(Around(g, r, i * 2.4f + k, k * 2.8f), 0.45f * (1 - k * 0.6f), Col(k < 0.25f ? 0xFFE060 : col, (1 - k) * fade * 0.8f), TX_SMOKE, i + t * 3);
        }
        break;
    case 3:                                 // cakram akresi
        for (int r = 0; r < 4; r++)
            Ring(V(o.x, o.y, o.z + 1.4f), (0.85f + r * 0.22f) * Sat(t * 1.5f) * (1 - Sat((t - 2.35f) * 6)), 0.08f, Col(r ? col : 0xFFFFFF, 1 - r * 0.2f));
        if (t > 2.55f) {
            Vec3 c = V(o.x, o.y, o.z + 1.4f);
            Ring(c, (t - 2.55f) * 7, 0.2f, Col(col, Sat(3.55f - t)));
            Shards(c, t - 2.55f, n * 2, 4.5f, 2.0f, 0.12f, col, Sat(3.55f - t));
        }
        break;
    case 5:                                 // kembang api
        for (int b = 0; b < 3; b++) {
            float k = t - b * 0.3f;
            if (k < 0 || k > 1.3f) continue;
            Vec3 c = V(o.x + (b - 1) * 1.2f, o.y, o.z + 1.8f + b * 0.6f);
            DWORD bc = b == 0 ? col : (b == 1 ? 0x40E0FF : 0xFFE040);
            for (int i = 0; i < n + 16; i++) {
                float u = 1 - 2 * (i + 0.5f) / (n + 16), r = sqrtf(1 - u * u), ang = i * 2.39996f;
                float d = 2.0f * (1 - expf(-k * 4));
                Vec3 p = V(c.x + r * cosf(ang) * d, c.y + r * sinf(ang) * d, c.z + u * d - k * k);
                Sprite(p, 0.1f, Col(bc, 1 - k / 1.3f), TX_GLOW, 0);
            }
        }
        break;
    case 8: case 13:                        // bara dari celah
        for (int i = 0; i < 26; i++) {
            float k = fmodf(t * 0.8f + i * 0.173f, 1.0f);
            Sprite(Around(g, 2.2f * fmodf(i * 0.618f, 1.0f), i * 2.4f, k * 2.4f), 0.07f * (1 - k),
                   Col(e.style == 8 ? 0xFF5010 : 0xB060FF, (1 - k) * fade), TX_STAR, t * 3 + i);
        }
        break;
    case 11:                                // tornado: pita angin
        for (int i = 0; i < 24; i++) {
            float z = i * 0.2f, r = (0.25f + z * 0.33f) * Sat(t * 2), sp = t * 9 + i * 0.8f;
            for (int j = 0; j < 3; j++)
                Line3D(Around(V(g.x, g.y, g.z + z), r, sp + j * TAU / 3, 0), Around(V(g.x, g.y, g.z + z), r, sp + j * TAU / 3 + 1.3f, 0.12f),
                       0.09f, Col(col, fade * 0.5f));
        }
        break;
    case 10:                                // jejak meteor
        if (t < 0.6f) { float k = 1 - t / 0.6f; Line3D(At(g, 6 * k + 0.8f, 12 * k + 2.2f), At(g, 9 * k + 2, 18 * k + 4), 0.45f, Col(col, 0.7f)); }
        break;
    case 12: {                              // jejak ayunan dan retakan menyala
        const HammerAct m = Hammers(t);
        if (Hammers(t - 0.04f).a - m.a > 0.15f)
            for (int i = 1; i <= 5; i++) {
                const HammerAct q = Hammers(t - i * 0.018f), r = Hammers(t - (i - 1) * 0.018f);
                Line3D(At(o, -HAMMER_LEN + cosf(q.a) * HAMMER_LEN, -0.98f + q.h + sinf(q.a) * HAMMER_LEN),
                       At(o, -HAMMER_LEN + cosf(r.a) * HAMMER_LEN, -0.98f + r.h + sinf(r.a) * HAMMER_LEN), 0.5f * (1 - i / 6.0f), Col(col, 0.6f * (1 - i / 6.0f)));
            }
        for (int n = 0; n < 3; n++) {
            const float u = t - HITS[12][n].t;
            if (u < 0) continue;
            for (int c = 0; c < 5 + n; c++) {
                Vec3 prev = V(g.x, g.y, g.z + 0.04f);
                for (int i = 1; i <= 5; i++) {
                    const float ang = c * TAU / (5 + n) + n * 0.7f + (Noise(c + n * 9, i) - 0.5f) * 0.7f;
                    const Vec3 next = Around(g, i * (0.3f + n * 0.14f) * Sat(u * 8), ang, 0.04f);
                    Line3D(prev, next, 0.05f * (1 - i / 7.0f), Col(u < 0.2f ? 0xFFFFFF : col, Sat(1.6f - u)));
                    prev = next;
                }
            }
        }
        break; }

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
static float FontW(const char* s, float px) {
    float w = 0;
    for (; *s; s++) w += g_adv[((unsigned char)*s - 32) % 96];
    return w * px * 0.2f;
}
static void Text(const char* s, float cx, float y, float px, DWORD c) {
    if (g_tex[TX_FONT]) {                   // huruf halus dari atlas
        float k = px * 0.2f, x = cx - FontW(s, px) / 2;
        Use(TX_FONT);
        for (; *s; s++) {
            int g = ((unsigned char)*s - 32) % 96;
            float u0 = (g % 16) * 64 / 1024.0f, v0 = (g / 16) * 64 / 384.0f, gw = (g_adv[g] + 8) * k, gh = 64 * k;
            float u1 = u0 + (g_adv[g] + 8) / 1024.0f, v1 = v0 + 64 / 384.0f, x0 = x - 4 * k, y0 = y + 3.5f * px - gh / 2;
            Put(x0, y0, c, u0, v0); Put(x0 + gw, y0, c, u1, v0); Put(x0, y0 + gh, c, u0, v1);
            Put(x0 + gw, y0, c, u1, v0); Put(x0 + gw, y0 + gh, c, u1, v1); Put(x0, y0 + gh, c, u0, v1);
            x += g_adv[g] * k;
        }
        return;
    }
    float x = cx - (strlen(s) * 6 - 1) * px / 2;
    for (; *s; s++, x += 6 * px) {
        int ch = (unsigned char)*s, g = -1;
        if (ch >= '0' && ch <= '9') g = ch - '0';
        else if (ch >= 'A' && ch <= 'Z') g = ch - 'A' + 10;
        else if (ch >= 'a' && ch <= 'z') g = ch - 'a' + 10;
        if (g < 0) {                        // simbol
            if (ch == ':') { Rect(x + 2 * px, y + px, px, px, c, c); Rect(x + 2 * px, y + 5 * px, px, px, c, c); }
            else if (ch == '-') Rect(x, y + 3 * px, 5 * px, px, c, c);
            else if (ch == '.') Rect(x + 2 * px, y + 6 * px, px, px, c, c);
            else if (ch == '<') Tri(x + 4 * px, y, x + 4 * px, y + 7 * px, x, y + 3.5f * px, c, c, c);
            else if (ch == '>') Tri(x + px, y, x + px, y + 7 * px, x + 5 * px, y + 3.5f * px, c, c, c);
            else if (ch != ' ') Rect(x, y + 6 * px, 5 * px, px, c, c);
            continue;
        }
        #define LIT(i, j) ((i) >= 0 && (i) < 5 && (j) < 7 && (FONT[g][i] & (1 << (j))))
        for (int i = 0; i < 5; i++)
            for (int j = 0; j < 7; j++) {
                if (!LIT(i, j)) continue;
                float x1 = x + (i + 0.5f) * px, y1 = y + (j + 0.5f) * px, t = px * 0.55f;
                Line2D(x1, y1, x1, y1, t, c);
                if (LIT(i + 1, j)) Line2D(x1, y1, x1 + px, y1, t, c);
                if (LIT(i, j + 1)) Line2D(x1, y1, x1, y1 + px, t, c);
                if (LIT(i + 1, j + 1) && !LIT(i + 1, j) && !LIT(i, j + 1)) Line2D(x1, y1, x1 + px, y1 + px, t, c);
                if (LIT(i - 1, j + 1) && !LIT(i - 1, j) && !LIT(i, j + 1)) Line2D(x1, y1, x1 - px, y1 + px, t, c);
            }
        #undef LIT
    }
}

static const char* TITLES[4] = { "ELIMINATED", "DOUBLE KILL", "TRIPLE KILL", "RAMPAGE" };
static bool g_menu;
static bool g_worldHook;
static bool g_lateHook;
static int g_sel;

static DWORD Hue(float h) {
    h = fmodf(h, 360.0f) / 60;
    float c[3];
    static const float off[3] = { 0, 4, 2 };
    for (int i = 0; i < 3; i++) c[i] = Clamp1(fabsf(fmodf(h + off[i], 6.0f) - 3) - 1);
    return ((DWORD)(60 + c[0] * 195) << 16) | ((DWORD)(60 + c[1] * 195) << 8) | (DWORD)(60 + c[2] * 195);
}
static DWORD Tint(DWORD original) {
    if (g_opt[O_COLOR] == 1) return Hue((float)g_opt[O_HUE]);
    if (g_opt[O_COLOR] == 2) return Hue(fmodf(NowSec() * 100.0f, 360.0f));
    return original;
}
static DWORD FxColor(const Effect& e) { return Tint(STYLE_COLOR[e.style]); }

static void DrawHud(const Effect& e, float sw, float sh) {
    const float t = e.age * 100.0f / g_opt[O_TIME];
    const DWORD color = FxColor(e);
    float flash = 1 - t / 0.45f;
    if (g_opt[O_FLASH] && flash > 0) {
        DWORD on = Col(color, flash * flash * 0.25f), off = Col(color, 0);
        Rect(0, 0, sw, sh * 0.2f, on, off);
        Rect(0, sh * 0.8f, sw, sh * 0.2f, off, on);
    }
    const float stay = e.style == 12 ? 3.4f : 2.5f;
    if (!g_opt[O_TEXT] || t >= stay) return;
    float a = t > stay - 0.6f ? (stay - t) / 0.6f : 1;
    float pop = t < 0.2f ? 1 + (0.2f - t) * 4 : 1;
    float px = sh / 170.0f * pop, y = sh * 0.68f, cx = sw / 2;
    Line2D(cx - sw * 0.2f * a, y - px * 3, cx + sw * 0.2f * a, y - px * 3, sh / 250, Col(color, a));
    Text(TITLES[e.level], cx + px * 0.6f, y + px * 0.6f, px, Col(color, a * 0.6f));
    Text(TITLES[e.level], cx, y, px, Col(0xFFFFFF, a));
    Text(e.victim, cx, y + px * 10, sh / 360.0f, Col(color, a));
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
    uintptr_t pool = Read<uintptr_t>(0xB74490), flags = Read<uintptr_t>(pool + 4);
    int size = Read<int>(pool + 8);
    Vec3 me = p, q;
    EntityPos(LocalPed(), me);
    float best = 30.0f * 30.0f;
    for (int i = 0; i < size && size <= 1000; i++) {
        if ((Read<uint8_t>(flags + i) & 0x80) || PedAt(i) == LocalPed() || IsClone(PedAt(i)) || !EntityPos(PedAt(i), q)) continue;
        float d = (q.x - me.x) * (q.x - me.x) + (q.y - me.y) * (q.y - me.y);
        if (d < best) { best = d; p = q; g_spawnPed = i; }
    }
    if (g_spawnPed < 0) g_spawnPed = PoolIndex(LocalPed());   // tidak ada orang: pakai skin sendiri
    Spawn("PLAYER TEST", p, false);
}
// ---------------------------------------------------------------- aura senjata
static const char* SKIN_NAME[5] = { "MATI", "HOLOGRAM", "PLASMA", "EMAS HIDUP", "HANTU" };
static const char* AURA_NAME[7] = { "MATI", "KUNING", "API", "PETIR", "ES", "UNGU", "HIJAU" };
static const DWORD AURA_COL[7] = { 0, 0xFFC840, 0xFF6418, 0x48B8FF, 0xB8F0FF, 0xB060FF, 0x58FF80 };

// ---------------------------------------------------------------- efek tiap tembakan
static Vec3 g_gunA, g_gunDir, g_gunSide;
struct Shot { DWORD at; unsigned seed; };
static Shot g_shots[8];
static int g_shotNext;
static void DetectShots() {                 // peluru di magazen berkurang = menembak
    static int lastSlot = -1, lastAmmo;
    const uintptr_t me = LocalPed();
    if (!me) return;
    const int slot = Read<BYTE>(me + 0x718);
    if (slot < 0 || slot >= 13) return;
    const int ammo = Read<int>(me + 0x5A0 + slot * 0x1C + 0x8);
    if (slot == lastSlot && ammo < lastAmmo) {
        Shot& s = g_shots[g_shotNext++ % 8];
        s.at = GetTickCount(); s.seed = (unsigned)g_shotNext * 7u;
    }
    lastSlot = slot; lastAmmo = ammo;
}
static Vec3 g_muzzle, g_axisY, g_axisZ;
static void ShotShape(DWORD col) {          // kilat moncong kecil, jejak peluru tipis, percikan halus
    const DWORD now = GetTickCount();
    for (int n = 0; n < 8; n++) {
        const float age = (now - g_shots[n].at) / 1000.0f;
        if (!g_shots[n].at || age > 0.3f) continue;
        const unsigned seed = g_shots[n].seed;
        const Vec3 m = g_muzzle, d = g_gunDir;
        auto at = [&](float fwd, float side, float up) {
            return V(m.x + d.x * fwd + g_axisY.x * side + g_axisZ.x * up, m.y + d.y * fwd + g_axisY.y * side + g_axisZ.y * up,
                     m.z + d.z * fwd + g_axisY.z * side + g_axisZ.z * up);
        };
        if (age < 0.075f) {
            const float q = 1 - age / 0.075f;
            Sprite(at(0.03f, 0, 0), 0.17f * (0.5f + q * 0.5f), Col(col, q), TX_GLOW, 0);
            Sprite(at(0.02f, 0, 0), 0.07f, Col(0xFFFFFF, q), TX_GLOW, 0);
            Line3D(at(0, 0, 0), at(0.24f * q, 0, 0), 0.022f * q, Col(0xFFF4D0, q));
        }
        const float head = age * 70, tail = head > 5 ? head - 5 : 0, fade = 1 - age / 0.3f;
        if (age < 0.22f)
            for (int i = 0; i < 6; i++) {                // jejak: makin ke ekor makin pudar
                const float a = tail + (head - tail) * i / 6.0f, b = tail + (head - tail) * (i + 1) / 6.0f;
                Line3D(at(a, 0, 0), at(b, 0, 0), 0.004f + 0.002f * i, Col(i == 5 ? 0xFFFFFF : col, fade * (i + 1) / 6.0f));
            }
        for (int i = 0; i < 5; i++) {
            const float a = i * 2.4f + seed, sp = 0.6f + Noise(seed, i) * 1.2f;
            auto spark = [&](float s) { return at(s * (1.2f + Noise(i, seed)), cosf(a) * s * sp, sinf(a) * s * sp - 4.0f * s * s); };
            Line3D(spark(age > 0.03f ? age - 0.03f : 0), spark(age), 0.005f, Col(col, fade * fade));
        }
    }
}
// kamera sangat dekat kepala = scope sniper / orang pertama: efek badan sendiri disembunyikan
static bool FirstPerson() {
    uintptr_t cam = Read<uintptr_t>(0xB6F028 + 0x14);
    Vec3 p;
    if (!Readable((void*)cam, 0x40) || !EntityPos(LocalPed(), p)) return false;
    Vec3 c = *(Vec3*)(cam + 0x30);
    float dx = c.x - p.x, dy = c.y - p.y, dz = c.z - p.z - 0.6f;
    return dx * dx + dy * dy + dz * dz < 1.3f * 1.3f;
}
static float g_gunLen = 0.42f;
static bool AuraReady() {                   // memegang senjata dan aura / efek tembakan aktif
    uintptr_t me = LocalPed();
    if (!g_opt[O_AURA] || !me || !g_opt[O_ON]) return false;
    int slot = Read<BYTE>(me + 0x718);
    return slot >= 0 && slot < 13 && Read<int>(me + 0x5A0 + slot * 0x1C) > 0;    // memegang senjata
}
static void DrawAura();

// ---------------------------------------------------------------- efek badan karakter sendiri
static const char* BODY_NAME[7] = { "MATI", "SAYAP CAHAYA", "BADAI API", "PETIR HIDUP", "SEGEL SIHIR", "ORBIT KRISTAL", "RAJA CAHAYA" };
static bool BodyActive() { return g_opt[O_ON] && g_opt[O_BODY] && LocalPed(); }
static void DrawBody() {
    if (!BodyActive() || FirstPerson()) return;
    uintptr_t me = LocalPed(), mat = Read<uintptr_t>(me + 0x14);
    Vec3 p;
    if (!mat || !Readable((void*)mat, 0x40) || !EntityPos(me, p)) return;
    const Vec3 right = *(Vec3*)mat, fwd = *(Vec3*)(mat + 0x10), feet = V(p.x, p.y, p.z - 0.96f);
    const float t = NowSec();
    float len = sqrtf(right.x * right.x + right.y * right.y);
    if (len < 0.1f) return;
    g_right = V(-right.x / len, -right.y / len, 0);          // +y model = punggung karakter
    g_origin = p;
    g_scale = 1;
    g_mesh.clear();
    const int kind = g_opt[O_BODY];
    const DWORD base[7] = { 0, 0x40D8FF, 0xFF6810, 0x70A8FF, 0xC050FF, 0x50FFD0, 0xFFD040 };
    const DWORD col = Tint(base[kind]);
    Blend(true);
    if (kind == 1) {
        static Mesh wings;
        static DWORD built;
        if (wings.empty() || GetTickCount() - built >= 50) {
            AngelWings(g_mesh, P(0, -0.12f, -0.05f), 0.72f, sinf(t * 3.2f) * 0.22f);
            wings.swap(g_mesh);
            built = GetTickCount();
        }
        g_mesh.swap(wings);
        DrawMesh(p, p.z - 30, 0.82f);
        g_mesh.swap(wings);
        for (int i = 0; i < (g_opt[O_CLEAN] ? 8 : 26); i++) {
            float k = fmodf(t * 0.5f + i * 0.0385f, 1.0f), x = (i % 2 ? 1 : -1) * (0.3f + (i % 7) * 0.22f);
            Sprite(V(p.x - right.x * x - fwd.x * 0.45f, p.y - right.y * x - fwd.y * 0.45f, p.z + 0.9f - k * 1.6f), 0.07f * (1 - k), Col(col, 1 - k), TX_STAR, t * 2 + i);
        }
    } else if (kind == 2) {
        for (int i = 0; i < 46; i++) {
            float k = fmodf(t * 0.9f + i * 0.0217f, 1.0f), a = i * 2.4f + t * 3 + k * 4;
            Sprite(Around(feet, 0.55f - k * 0.2f, a, k * 2.1f), 0.24f * (1 - k), Col(k < 0.25f ? 0xFFE070 : col, (1 - k) * 0.8f), TX_SMOKE, a);
        }
        Ring(V(feet.x, feet.y, feet.z + 0.05f), 0.75f, 0.07f, Col(col, 0.8f));
    } else if (kind == 3) {
        int frame = (int)(t * 14);
        for (int b = 0; b < 5; b++) {
            Vec3 prev = Around(feet, 0.45f, b * 1.26f + frame, (b * 0.37f));
            for (int i = 1; i <= 6; i++) {
                Vec3 next = Around(feet, 0.3f + 0.25f * Noise(frame + i, b), b * 1.26f + frame + i * 0.5f, b * 0.37f + i * 0.2f);
                float al = Noise(frame, b) > 0.35f ? 1.0f : 0;
                Line3D(prev, next, 0.04f, Col(col, al));
                Line3D(prev, next, 0.012f, Col(0xFFFFFF, al));
                prev = next;
            }
        }
    } else if (kind == 4) {
        const Vec3 f = V(feet.x, feet.y, feet.z + 0.05f);
        Ring(f, 1.15f, 0.045f, Col(col, 1));
        Ring(f, 0.82f, 0.025f, Col(0xFFFFFF, 0.8f));
        for (int i = 0; i < 5; i++)
            Line3D(Around(f, 1.15f, t + i * TAU / 5, 0), Around(f, 1.15f, t + (i + 2) * TAU / 5, 0), 0.02f, Col(col, 0.85f));
        for (int i = 0; i < 20; i++) {
            float k = fmodf(t * 0.4f + i * 0.05f, 1.0f);
            Sprite(Around(f, 1.0f, i * 2.4f - t, k * 1.7f), 0.06f, Col(col, 1 - k), TX_STAR, t + i);
        }
    } else if (kind == 5) {
        for (int i = 0; i < 6; i++) {
            float a = i * 1.047f + t * 1.6f;
            P3 c = P(cosf(a) * 0.95f, sinf(a) * 0.95f, 0.1f + sinf(t * 2.5f + i * 2) * 0.35f);
            Crystal(g_mesh, c + P(0, 0, -0.2f), c + P(0, 0, 0.26f), 0.1f, col);
            Vec3 w = V(p.x + g_right.x * c.x - g_right.y * c.y, p.y + g_right.y * c.x + g_right.x * c.y, p.z + c.z);
            Sprite(w, 0.22f, Col(col, 0.5f), TX_GLOW, 0);
        }
        DrawMesh(p, p.z - 30, 1);
    } else {
        Vec3 head = V(p.x, p.y, p.z + 1.05f);
        Ring(head, 0.28f, 0.035f, Col(col, 1));
        for (int i = 0; i < 8; i++) {
            float a = i * TAU / 8 + t;
            Line3D(Around(head, 0.28f, a, 0), Around(head, 0.34f, a, 0.22f + 0.05f * sinf(t * 5 + i)), 0.025f, Col(col, 0.9f));
        }
        Sprite(p, 1.25f, Col(col, 0.22f), TX_GLOW, 0);
        for (int i = 0; i < 30; i++) {
            float k = fmodf(t * 0.35f + i * 0.0333f, 1.0f);
            Sprite(Around(feet, 0.35f + (i % 5) * 0.13f, i * 2.4f, k * 2.3f), 0.05f, Col(col, 1 - k), TX_STAR, t * 3 + i);
        }
    }
    Blend(true);
}

// ---------------------------------------------------------------- menu (mouse)
static float g_mx, g_my, g_u = 1;           // posisi kursor dan satuan ukuran
static bool g_click, g_held;
static int g_tab;

static bool g_reopen;                       // menu dibuka lagi setelah tes selesai
static void ShowMenu(bool on) {
    g_menu = on;
    uintptr_t misc = Read<uintptr_t>(g_samp + 0x21A10C);
    if (misc) {                             // kursor SA-MP: kamera dan tembakan ikut terkunci
        ((void(__thiscall*)(void*, int, BOOL))(g_samp + 0x9BD30))((void*)misc, on ? 3 : 0, FALSE);
        if (!on) ((void(__thiscall*)(void*))(g_samp + 0x9BC10))((void*)misc);
    }
    if (!on) SaveConfig();
}
static void HandleKeys(bool focus) {
    bool m = Pressed('M', focus);
    if (m && (GetAsyncKeyState(VK_CONTROL) & 0x8000)) { g_reopen = false; ShowMenu(!g_menu); }
    if (Pressed(g_testKey, focus)) Test();
}
// Ctrl + 1..6 memulai emote; bergerak atau menembak membatalkannya
static void EmoteKeys(bool focus) {
    bool ctrl = focus && (GetAsyncKeyState(VK_CONTROL) & 0x8000);
    PlayEmote();
    for (int i = 0; i < EMOTES; i++)
        if (Pressed('1' + i, focus) && ctrl) StartEmote(i);
    if (g_emote < 0 || g_menu || !focus || GetTickCount() - g_emoteStart < 300) return;
    static const int STOP[] = { 'W', 'A', 'S', 'D', VK_SPACE, VK_LBUTTON, VK_RBUTTON, 'F' };
    for (int i = 0; i < 8; i++)
        if (GetAsyncKeyState(STOP[i]) & 0x8000) StopEmote();
}

static void Mouse(float sw, float sh, bool focus) {
    HWND wnd = GetForegroundWindow();
    POINT p = { 0, 0 };
    RECT r = { 0, 0, 0, 0 };
    if (focus && GetCursorPos(&p) && ScreenToClient(wnd, &p) && GetClientRect(wnd, &r) && r.right > 0 && r.bottom > 0) {
        g_mx = p.x * sw / r.right;
        g_my = p.y * sh / r.bottom;
    }
    bool down = focus && (GetAsyncKeyState(VK_LBUTTON) & 0x8000);
    g_click = down && !g_held;
    g_held = down;
}

// ---------------------------------------------------------------- UI: semua sudut membulat dan dihaluskan
static const DWORD UI_ACC = 0xFF7A45, UI_TEXT = 0xECEEF5, UI_DIM = 0x8A90A6, UI_CARD = 0x1C1F2B, UI_HOVER = 0x292E40;
static bool Over(float x, float y, float w, float h) { return g_mx >= x && g_mx < x + w && g_my >= y && g_my < y + h; }
static DWORD Blend2(DWORD a, DWORD b, float k) {
    k = Clamp1(k);
    DWORD o = 0;
    for (int s = 0; s < 32; s += 8) o |= (DWORD)(((a >> s) & 255) * (1 - k) + ((b >> s) & 255) * k + 0.5f) << s;
    return o;
}
// kotak membulat: tepi dibuat memudar supaya tidak bergerigi; bisa bergradasi dan bertekstur
static void Shape(float x, float y, float w, float h, float r, DWORD top, DWORD bottom, float feather = 1.1f,
                  int tex = TX_WHITE, float u0 = 0.5f, float v0 = 0.5f, float u1 = 0.5f, float v1 = 0.5f) {
    if (w <= 0 || h <= 0) return;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    const int N = 40;
    const float inset = feather * 0.5f < r ? feather * 0.5f : r;   // bayangan lebar tidak boleh melipat
    float px[N], py[N], nx[N], ny[N];
    for (int i = 0; i < N; i++) {
        const int c = i / 10;               // 0 kiri-atas, 1 kanan-atas, 2 kanan-bawah, 3 kiri-bawah
        const float a = 3.14159265f + c * 1.57079633f + (i % 10) / 9.0f * 1.57079633f;
        nx[i] = cosf(a); ny[i] = sinf(a);
        px[i] = (c == 0 || c == 3 ? x + r : x + w - r) + nx[i] * r;
        py[i] = (c < 2 ? y + r : y + h - r) + ny[i] * r;
    }
    Use(tex);
    auto put = [&](float vx, float vy, float alpha) {
        DWORD c = Blend2(top, bottom, (vy - y) / h);
        c = (c & 0xFFFFFF) | ((DWORD)((c >> 24) * alpha) << 24);
        Put(vx, vy, c, u0 + (u1 - u0) * Clamp1((vx - x) / w), v0 + (v1 - v0) * Clamp1((vy - y) / h));
    };
    for (int i = 0; i < N; i++) {
        const int j = (i + 1) % N;
        const float ax = px[i] - nx[i] * inset, ay = py[i] - ny[i] * inset, bx = px[j] - nx[j] * inset, by = py[j] - ny[j] * inset;
        const float cx = px[i] + nx[i] * feather * 0.5f, cy = py[i] + ny[i] * feather * 0.5f, dx = px[j] + nx[j] * feather * 0.5f, dy = py[j] + ny[j] * feather * 0.5f;
        put(x + w / 2, y + h / 2, 1); put(ax, ay, 1); put(bx, by, 1);
        put(ax, ay, 1); put(cx, cy, 0); put(bx, by, 1);
        put(bx, by, 1); put(cx, cy, 0); put(dx, dy, 0);
    }
}
static void Round(float x, float y, float w, float h, float r, DWORD top, DWORD bottom) { Shape(x, y, w, h, r, top, bottom); }
static void Shadow(float x, float y, float w, float h, float r, float spread, float alpha) {
    Shape(x, y + spread * 0.35f, w, h, r + spread, Col(0x000000, alpha), Col(0x000000, alpha), spread * 2);
}
static float TextW(const char* s, float px) { return g_tex[TX_FONT] ? FontW(s, px) : (strlen(s) * 6 - 1) * px; }
static void Label(const char* s, float x, float y, float px, DWORD c) { Text(s, x + TextW(s, px) / 2, y, px, c); }
static float g_fdt = 0.016f;                // waktu antar bingkai untuk animasi UI
static float Glide(float& v, float to, float speed) { v += (to - v) * (1 - expf(-g_fdt * speed)); return v; }
static float& HoverOf(float x, float y) {   // ingatan sorot tiap tombol
    static float table[257];
    return table[((unsigned)(int)x * 31u + (unsigned)(int)y * 7u) % 257u];
}

static bool Button(const char* label, float x, float y, float w, float h, bool active) {
    const bool hover = Over(x, y, w, h);
    const float k = Glide(HoverOf(x, y), hover ? 1.0f : 0.0f, 14);
    const float r = h < g_u * 30 ? h / 2 : g_u * 9;
    if (active) {
        Shadow(x, y, w, h, r, g_u * 4, 0.35f);
        Shape(x, y, w, h, r, Col(0xFF9058, 1), Col(0xF4602E, 1));
    } else {
        const DWORD c = Blend2(Col(UI_CARD, 1), Col(UI_HOVER, 1), k);
        Shape(x, y, w, h, r, c, c);
    }
    float px = g_u * 1.0f;
    if (TextW(label, px) > w - g_u * 8) px *= (w - g_u * 8) / TextW(label, px);
    Text(label, x + w / 2, y + h / 2 - px * 3.5f, px, Col(active || hover ? 0xFFFFFF : 0xC2C7D8, 1));
    return hover && g_click;
}
static void Toggle(const char* label, int opt, float x, float y, float w) {
    static float knob[O_N];
    const float h = g_u * 16, sw2 = g_u * 30, bx = x + w - sw2;
    const float k = Glide(knob[opt], g_opt[opt] ? 1.0f : 0.0f, 16);
    Label(label, x, y + g_u * 4.5f, g_u * 1.05f, Col(UI_TEXT, 1));
    const DWORD track = Blend2(Col(0x333849, 1), Col(UI_ACC, 1), k);
    Shape(bx, y, sw2, h, h / 2, track, track);
    const float d = h - g_u * 4;
    Shadow(bx + g_u * 2 + k * (sw2 - d - g_u * 4), y + g_u * 2, d, d, d / 2, g_u * 2, 0.3f);
    Shape(bx + g_u * 2 + k * (sw2 - d - g_u * 4), y + g_u * 2, d, d, d / 2, Col(0xFFFFFF, 1), Col(0xE4E6F0, 1));
    if (Over(x, y, w, h) && g_click) g_opt[opt] = !g_opt[opt];
}
static void Slider(const char* label, int opt, float x, float y, float w, bool rainbow) {
    const float ky = y + g_u * 14.5f, h = g_u * 4.5f;
    char val[16];
    snprintf(val, sizeof(val), "%d", g_opt[opt]);
    Label(label, x, y, g_u * 0.95f, Col(UI_DIM, 1));
    Label(val, x + w - TextW(val, g_u * 0.95f), y, g_u * 0.95f, Col(UI_TEXT, 1));
    const float k = (float)(g_opt[opt] - OPT_MIN[opt]) / (OPT_MAX[opt] - OPT_MIN[opt]);
    if (rainbow) {
        Shape(x, ky, h * 2, h, h / 2, Col(Hue(0), 1), Col(Hue(0), 1));
        Shape(x + w - h * 2, ky, h * 2, h, h / 2, Col(Hue(359), 1), Col(Hue(359), 1));
        for (int i = 0; i < 36; i++) Rect(x + h + (w - h * 2) * i / 36, ky, (w - h * 2) / 36 + 0.5f, h, Col(Hue(i * 10.0f), 1), Col(Hue(i * 10.0f), 1));
    } else {
        Shape(x, ky, w, h, h / 2, Col(0x333849, 1), Col(0x333849, 1));
        Shape(x, ky, w * k > h ? w * k : h, h, h / 2, Col(0xFFA060, 1), Col(0xF4602E, 1));
    }
    const bool hot = Over(x - g_u * 6, ky - g_u * 6, w + g_u * 12, h + g_u * 12);
    const float d = g_u * (9 + 2.5f * Glide(HoverOf(x, ky), hot ? 1.0f : 0.0f, 14));
    const float cx = x + w * k - d / 2, cy = ky + h / 2 - d / 2;
    Shadow(cx, cy, d, d, d / 2, g_u * 3, 0.4f);
    Shape(cx, cy, d, d, d / 2, Col(0xFFFFFF, 1), Col(0xDCE0EE, 1));
    if (g_held && hot) g_opt[opt] = OPT_MIN[opt] + (int)(Clamp1((g_mx - x) / w) * (OPT_MAX[opt] - OPT_MIN[opt]) + 0.5f);
}

// preview 3D berputar dari model yang sama dengan efeknya
static void Glow2D(float x, float y, float r, DWORD c, int tex) {
    float q[8] = { x - r, y - r, x + r, y - r, x - r, y + r, x + r, y + r };
    Quad(tex, q, c, 0, 1);
}
static void PreviewMesh(float cx, float cy, float unit, float midZ, float spin) {
    g_tris.clear();
    float cs = cosf(spin), sn = sinf(spin);
    for (size_t i = 0; i < g_mesh.size(); i++) {
        STri t;
        t.d = 0;
        for (int k = 0; k < 3; k++) {
            P3 p = g_mesh[i].p[k];
            float x = p.x * cs - p.y * sn, y = p.x * sn + p.y * cs, z = p.z - midZ;
            float f = 12.0f / (12.0f + y);
            t.x[k] = cx + x * unit * f;
            t.y[k] = cy - (z + y * 0.18f) * unit * f;
            t.z[k] = 0;
            t.d += y;
            t.c[k] = g_mesh[i].c[k];
        }
        g_tris.push_back(t);
    }
    std::sort(g_tris.begin(), g_tris.end(), Farther);
    for (size_t i = 0; i < g_tris.size(); i++) {
        const STri& t = g_tris[i];
        Tri(t.x[0], t.y[0], t.x[1], t.y[1], t.x[2], t.y[2], t.c[0], t.c[1], t.c[2]);
    }
}
static void Image2D(int tex, float x, float y, float w, float h, float u0, float v0, float u1, float v1, DWORD c) {
    Use(tex);
    Put(x, y, c, u0, v0); Put(x + w, y, c, u1, v0); Put(x, y + h, c, u0, v1);
    Put(x + w, y, c, u1, v0); Put(x + w, y + h, c, u1, v1); Put(x, y + h, c, u0, v1);
}
static void Preview(float x, float y, float w, float h) {
    const float t = NowSec(), spin = sinf(t * 0.7f) * 0.9f;
    float cx = x + w / 2, cy = y + h / 2, u = h / 7.0f;
    Shape(x, y, w, h, g_u * 12, Col(0x0C0E16, 1), Col(0x1E2233, 1));
    g_mesh.clear();
    if (g_tab == 1) {                       // pistol bertekstur skin + tembakan
        const int a = g_opt[O_AURA], k = g_opt[O_WSKIN] ? TX_SKIN1 + g_opt[O_WSKIN] - 1 : TX_WHITE;
        const bool art = k != TX_WHITE && g_tex[k];
        const float bob = sinf(t * 2) * h * 0.012f, gx = x + w * 0.14f, gy = y + h * 0.36f + bob;
        const DWORD steel = Col(art ? 0xFFFFFF : 0x9298AC, 1), dark = Col(art ? 0xB8B8C4 : 0x555B6E, 1);
        const int tex = art ? k : TX_WHITE;
        Shadow(gx, gy, w * 0.58f, h * 0.15f, h * 0.04f, u * 0.5f, 0.45f);
        // gagang miring
        Use(tex);
        const float q[4][2] = { { gx + w * 0.02f, gy + h * 0.13f }, { gx + w * 0.19f, gy + h * 0.13f }, { gx - w * 0.04f, gy + h * 0.44f }, { gx + w * 0.11f, gy + h * 0.45f } };
        Put(q[0][0], q[0][1], dark, 0, 0); Put(q[1][0], q[1][1], dark, 0.35f, 0); Put(q[2][0], q[2][1], dark, 0, 0.8f);
        Put(q[1][0], q[1][1], dark, 0.35f, 0); Put(q[3][0], q[3][1], dark, 0.35f, 0.8f); Put(q[2][0], q[2][1], dark, 0, 0.8f);
        Shape(gx + w * 0.17f, gy + h * 0.14f, w * 0.14f, h * 0.11f, h * 0.05f, Col(0x3A4054, 1), Col(0x2A2F40, 1));
        Shape(gx + w * 0.19f, gy + h * 0.155f, w * 0.10f, h * 0.072f, h * 0.035f, Col(0x12141E, 1), Col(0x12141E, 1));
        Shape(gx, gy, w * 0.58f, h * 0.15f, h * 0.035f, steel, steel, 1.1f, tex, 0, 0, 1.6f, 0.45f);
        Shape(gx + w * 0.03f, gy + h * 0.012f, w * 0.52f, h * 0.018f, h * 0.009f, Col(0xFFFFFF, 0.35f), Col(0xFFFFFF, 0.05f));
        Shape(gx + w * 0.55f, gy + h * 0.04f, w * 0.045f, h * 0.07f, h * 0.015f, Col(0x2A2F40, 1), Col(0x161925, 1));
        if (a) {
            const float c = fmodf(t, 0.9f) / 0.9f;
            const DWORD col = Tint(AURA_COL[a]);
            const float mx2 = gx + w * 0.6f, my2 = gy + h * 0.075f;
            Blend(true);
            if (c < 0.12f) {
                Glow2D(mx2, my2, h * 0.16f * (1 - c * 4), Col(col, 1), TX_GLOW);
                Glow2D(mx2, my2, h * 0.07f, Col(0xFFFFFF, 1), TX_GLOW);
            }
            if (c < 0.45f) {
                const float head = mx2 + c * w * 0.6f, tail = head - w * 0.16f * (1 - c);
                Line2D(tail < mx2 ? mx2 : tail, my2, head < x + w - u ? head : x + w - u, my2, h * 0.008f, Col(col, 1 - c * 2));
            }
            Blend(false);
        }
        return;
    }
    int style = g_opt[O_STYLE] >= STYLES ? ((int)(t / 1.5f)) % STYLES : g_opt[O_STYLE];
    DWORD col = Tint(STYLE_COLOR[style]);
    Blend(true);
    Glow2D(cx, cy + h * 0.32f, w * 0.42f, Col(col, 0.45f), TX_GLOW);
    Blend(false);
    float unit = u, mid = 0;
    switch (style) {
    case 0: CrystalScene(g_mesh, fmodf(t, 3.4f), -0.98f, 1); unit = u * 2.0f; mid = 0.1f; break;
    case 7: IceScene(g_mesh, fmodf(t, 3.4f), -0.98f, 1); unit = u * 1.9f; mid = 0.1f; break;
    case 4: AngelWings(g_mesh, P(0, 0, 0), 1, sinf(t * 4) * 0.25f); mid = 0.7f; unit = u * 1.2f; break;
    case 6: Sword(g_mesh, P(0, 0, 0)); mid = 1.6f; unit = u * 1.7f; break;
    case 8: Demon(g_mesh, P(0, 0, 0), P(-1.3f, -0.6f, 0.2f), P(1.3f, -0.6f, 0.2f), t); mid = 0.6f; unit = u * 1.05f; break;
    case 9: Ufo(g_mesh, P(0, 0, 0), t); unit = u * 1.5f; break;
    case 10: Meteor(g_mesh, P(0, 0, 0), 1.2f, t * 2); unit = u * 2; break;
    case 11: Rocks(t, 14, 1.3f, 2.6f, 0.2f); mid = 0.7f; unit = u * 1.5f; break;
    case 12: {
        const float a = Hammers(fmodf(t, 3.2f)).a;
        const P3 pivot = P(-1.8f, 0, 0.2f);
        Hammer(g_mesh, pivot + P(cosf(a * 0.75f) * 2.4f, 0, sinf(a * 0.75f) * 2.4f), pivot);
        mid = 0.9f; unit = u * 1.3f; break; }
    case 13: Octopus(g_mesh, t, 1); mid = 0.9f; unit = u * 1.3f; break;
    case 15: Tombstone(g_mesh, 1); mid = 0.8f; unit = u * 2.3f; break;
    case 3: Ball(g_mesh, P(0, 0, 0), 0.8f, 0.8f, 0.8f, 0x000000, 0, true, 0, 20); unit = u * 1.6f; break;
    default: break;
    }
    PreviewMesh(cx, cy, unit, mid, spin);
    Blend(true);
    for (int i = 0; i < 46; i++) {          // partikel khas efek
        float k = fmodf(t * 0.6f + i * 0.0917f, 1.0f), a = i * 2.4f + t;
        float px2 = cx + cosf(a) * w * 0.34f * (style == 3 ? 1 - k : 0.4f + k * 0.6f);
        float py2 = style == 2 || style == 14 ? y + h * (style == 2 ? 0.88f - k * 0.7f : 0.1f + k * 0.8f) : cy + sinf(a) * h * 0.28f * (style == 3 ? 0.4f * (1 - k) : k);
        if (style == 1) { px2 = cx + sinf(floorf(t * 12) * 3 + i * 7.1f) * w * 0.07f; py2 = y + h * (0.08f + i * 0.018f); }
        Glow2D(px2, py2, g_u * (style == 2 ? 9 : 4) * (1 - k * 0.6f), Col(col, 1 - k), i % 3 ? TX_GLOW : TX_STAR);
    }
    Blend(false);
}

static void DrawMenu(float sw, float sh, bool focus) {
    Mouse(sw, sh, focus);
    g_u = sh / 480.0f * g_opt[O_MSCALE] / 100.0f;
    if (g_u * 520 > sw * 0.98f) g_u = sw * 0.98f / 520;
    if (g_u * 378 > sh * 0.98f) g_u = sh * 0.98f / 378;
    const float u = g_u, W = u * 520, H = u * 378;
    {                                       // geser menu lewat tepi atas atau bilah bawah
        static bool drag;
        static float dx, dy;
        const float px = (sw - W) * g_opt[O_MX] / 1000.0f, py = (sh - H) * g_opt[O_MY] / 1000.0f;
        const bool onSize = Over(px + W / 2 - u * 62, py + H - u * 24, u * 124, u * 22);
        if (g_click && !onSize && (Over(px, py, W, u * 12) || Over(px, py + H - u * 26, W, u * 26))) { drag = true; dx = g_mx - px; dy = g_my - py; }
        if (drag && g_held) {
            if (sw > W + 1) g_opt[O_MX] = (int)(Clamp1((g_mx - dx) / (sw - W)) * 1000);
            if (sh > H + 1) g_opt[O_MY] = (int)(Clamp1((g_my - dy) / (sh - H)) * 1000);
        } else if (drag) { drag = false; SaveConfig(); }
    }
    static float open;
    static DWORD drawn;
    const DWORD now = GetTickCount();
    if (now - drawn > 200) open = 0;        // baru dibuka: mulai dari transparan
    drawn = now;
    Glide(open, 1, 14);
    g_fade = open;
    const float X = (sw - W) * g_opt[O_MX] / 1000.0f, Y = (sh - H) * g_opt[O_MY] / 1000.0f + (1 - open) * u * 14;
    Shadow(X, Y, W, H, u * 16, u * 18, 0.55f);
    Shape(X - 1, Y - 1, W + 2, H + 2, u * 16 + 1, Col(0x3A4056, 1), Col(0x22263A, 1));
    Shape(X, Y, W, H, u * 16, Col(0x161925, 0.98f), Col(0x0E1018, 0.98f));

    static const char* TABS[5] = { "KILL EFEK", "SENJATA", "PENGATURAN", "EMOTE", "SKIN" };
    static float slide = -1;
    const float tx = X + u * 14, tw = (W - u * 60) / 5, ty = Y + u * 13, th = u * 26;
    if (slide < 0) slide = (float)g_tab;
    Glide(slide, (float)g_tab, 16);
    Shape(tx, ty, tw * 5, th, th / 2, Col(0x1C1F2B, 1), Col(0x1C1F2B, 1));
    Shape(tx + slide * tw + u * 2, ty + u * 2, tw - u * 4, th - u * 4, th / 2, Col(0xFF9058, 1), Col(0xF4602E, 1));
    for (int i = 0; i < 5; i++) {
        const bool hover = Over(tx + i * tw, ty, tw, th);
        Text(TABS[i], tx + i * tw + tw / 2, ty + th / 2 - u * 3.5f, u, Col(g_tab == i || hover ? 0xFFFFFF : UI_DIM, 1));
        if (hover && g_click) g_tab = i;
    }
    if (Button("X", X + W - u * 38, ty + u, u * 24, u * 24, false)) { ShowMenu(false); g_fade = 1; return; }

    const float lx = X + u * 14, ly = Y + u * 52, lw = u * 290;
    if (g_tab == 0) {
        for (int i = 0; i <= STYLES; i++) {                 // kartu efek
            const float cw = u * 82, x = lx + (i % 6) * cw, y = ly + (i / 6) * u * 75, w = u * 78, h = u * 71;
            const bool hover = Over(x, y, w, h), sel = g_opt[O_STYLE] == i;
            const float grow = Glide(HoverOf(x, y), hover ? 1.0f : 0.0f, 14) * u * 2;
            if (sel) {
                Shadow(x, y, w, h, u * 9, u * 5, 0.4f);
                Shape(x - u * 1.5f - grow, y - u * 1.5f - grow, w + u * 3 + grow * 2, h + u * 3 + grow * 2, u * 10, Col(0xFF9058, 1), Col(0xF4602E, 1));
            }
            Shape(x - grow, y - grow, w + grow * 2, h + grow * 2, u * 9, Col(hover ? UI_HOVER : UI_CARD, 1), Col(0x151822, 1));
            if (g_tex[TX_CARDS])
                Shape(x + u * 3 - grow, y + u * 3 - grow, w - u * 6 + grow * 2, u * 52 + grow * 2, u * 7,
                      Col(hover || sel ? 0xFFFFFF : 0xC4C8D4, 1), Col(hover || sel ? 0xFFFFFF : 0xC4C8D4, 1), 1.1f, TX_CARDS,
                      (i % 4) * 0.25f, (i / 4) * 0.1875f, (i % 4 + 1) * 0.25f, (i / 4 + 1) * 0.1875f);
            else
                Shape(x + u * 27, y + u * 16, u * 24, u * 24, u * 12, Col(i < STYLES ? STYLE_COLOR[i] : UI_ACC, 1), Col(i < STYLES ? STYLE_COLOR[i] : UI_ACC, 0.5f));
            float px = u * 0.85f;
            if (TextW(STYLE_NAME[i], px) > w - u * 6) px *= (w - u * 6) / TextW(STYLE_NAME[i], px);
            Text(STYLE_NAME[i], x + w / 2, y + h - u * 10.5f, px, Col(sel || hover ? 0xFFFFFF : 0xC2C7D8, 1));
            if (hover && g_click) g_opt[O_STYLE] = i;
        }
        static const char* MODE0[3] = { "ASLI", "WARNAKU", "PELANGI" };
        for (int i = 0; i < 3; i++)
            if (Button(MODE0[i], lx + i * u * 62, ly + u * 234, u * 59, u * 22, g_opt[O_COLOR] == i)) g_opt[O_COLOR] = i;
        int hue0 = g_opt[O_HUE];
        Slider("WARNA", O_HUE, lx + u * 196, ly + u * 232, u * 140, true);
        if (hue0 != g_opt[O_HUE]) g_opt[O_COLOR] = 1;
        Slider("KECERAHAN", O_BRIGHT, lx + u * 354, ly + u * 232, u * 134, false);
        Toggle("MODE ELEGAN - LEBIH RINGAN", O_CLEAN, lx, ly + u * 264, u * 244);
        Slider("GETAR", O_SHAKEPWR, lx + u * 260, ly + u * 262, u * 84, false);
        if (Button("TES SEKARANG", lx + u * 354, ly + u * 260, u * 134, u * 26, true)) { ShowMenu(false); g_fade = 1; Test(); g_reopen = true; return; }
    } else if (g_tab == 1) {
        static const char* WNAME[7] = { "ASLI", "DAMASKUS", "EMAS HITAM", "KARBON NEON", "SISIK NAGA", "OBSIDIAN", "MUTIARA EMAS" };
        Label("SKIN SENJATA", lx, ly, u, Col(UI_ACC, 1));
        Label("WARNA TEMBAKAN", lx + u * 147, ly, u, Col(UI_ACC, 1));
        for (int i = 0; i < 7; i++) {
            const float y = ly + u * 14 + i * u * 27;
            if (Button("", lx, y, u * 143, u * 24, g_opt[O_WSKIN] == i)) g_opt[O_WSKIN] = i;
            if (i && g_tex[TX_SKIN1 + i - 1])
                Shape(lx + u * 4, y + u * 3, u * 18, u * 18, u * 9, Col(0xFFFFFF, 1), Col(0xFFFFFF, 1), 1.1f, TX_SKIN1 + i - 1, 0, 0, 0.45f, 0.45f);
            Label(WNAME[i], lx + u * 28, y + u * 8.5f, u * 0.95f, Col(0xFFFFFF, 1));
            if (Button(AURA_NAME[i], lx + u * 147, y, u * 143, u * 24, g_opt[O_AURA] == i)) g_opt[O_AURA] = i;
            if (i) Shape(lx + u * 155, y + u * 8, u * 8, u * 8, u * 4, Col(AURA_COL[i], 1), Col(AURA_COL[i], 1));
        }
        Toggle("HOLOGRAM SENJATA", O_GUN, lx, ly + u * 212, lw);
        Label("SKIN DAN TEMBAKAN AKTIF SAAT PEGANG SENJATA", lx, ly + u * 240, u * 0.85f, Col(UI_DIM, 1));
    } else if (g_tab == 4) {
        Label("EFEK BADAN", lx, ly, u, Col(UI_ACC, 1));
        Label("HOLOGRAM SKIN", lx + u * 147, ly, u, Col(UI_ACC, 1));
        for (int i = 0; i < 7; i++)
            if (Button(BODY_NAME[i], lx, ly + u * 14 + i * u * 25, u * 143, u * 22, g_opt[O_BODY] == i)) g_opt[O_BODY] = i;
        for (int i = 0; i < 5; i++)
            if (Button(SKIN_NAME[i], lx + u * 147, ly + u * 14 + i * u * 25, u * 143, u * 22, g_opt[O_SKIN] == i)) g_opt[O_SKIN] = i;
        Toggle("HOLOGRAM SENJATA", O_GUN, lx, ly + u * 200, lw);
        Toggle("KORBAN BERCAHAYA", O_VICTIM, lx, ly + u * 226, lw);
        Toggle("SEMBUNYIKAN MAYAT ASLI", O_HIDE, lx, ly + u * 252, lw);
        Label(g_animFile ? "ANIMASI EFEK SIAP" : "ANIMASI GAGAL - LIHAT KillFX_log.txt", lx, ly + u * 280, u, Col(g_animFile ? 0x60E090 : 0xFF6060, 1));
    } else if (g_tab == 3) {
        for (int i = 0; i < EMOTES; i++)
            if (Button(EMOTE[i].title, lx, ly + i * u * 27, lw, u * 24, g_emote == i)) { ShowMenu(false); g_fade = 1; StartEmote(i); return; }
        if (Button("BERHENTI", lx, ly + u * 194, lw, u * 22, false)) StopEmote();
        Label("CEPAT - CTRL 1 SAMPAI 7", lx, ly + u * 224, u, Col(UI_DIM, 1));
        Label("HANYA TERLIHAT DI LAYARMU", lx, ly + u * 238, u, Col(UI_DIM, 1));
        if (!CustomBlock()) Label("KILLFX.IFP BELUM ADA DI FOLDER GTA", lx, ly + u * 254, u, Col(0xFF6060, 1));
    } else {
        static const int TOG[8] = { O_ON, O_FLASH, O_TEXT, O_FAST, O_REAL, O_CLONE, O_SHAKE, O_FUNNY };
        static const char* TOGN[8] = { "PLUGIN AKTIF", "KILATAN LAYAR", "JUDUL KILL", "DETEKSI CEPAT", "EFEK ASLI GTA", "DUPLIKAT KORBAN", "GETAR LAYAR", "SUARA KOCAK" };
        const int funny = g_opt[O_FUNNY];
        for (int i = 0; i < 8; i++) Toggle(TOGN[i], TOG[i], lx, ly + i * u * 20, lw);
        if (funny != g_opt[O_FUNNY]) ClearSounds();
        Label("SUARA", lx, ly + u * 164, u * 0.95f, Col(UI_DIM, 1));
        if (Button("<", lx, ly + u * 176, u * 28, u * 22, false)) g_opt[O_SOUND] = (g_opt[O_SOUND] + SOUND_MAX) % (SOUND_MAX + 1);
        Button(SOUND_NAME[g_opt[O_SOUND]], lx + u * 32, ly + u * 176, lw - u * 64, u * 22, false);
        if (Button(">", lx + lw - u * 28, ly + u * 176, u * 28, u * 22, false)) g_opt[O_SOUND] = (g_opt[O_SOUND] + 1) % (SOUND_MAX + 1);
        int vol = g_opt[O_VOL];
        Slider("VOLUME", O_VOL, lx, ly + u * 208, lw, false);
        if (vol != g_opt[O_VOL]) ClearSounds();
        Slider("UKURAN", O_SIZE, lx, ly + u * 240, lw * 0.3f, false);
        const int dur = g_opt[O_TIME];
        Slider("DURASI", O_TIME, lx + lw * 0.35f, ly + u * 240, lw * 0.3f, false);
        if (dur != g_opt[O_TIME]) ClearSounds();                // suara mengikuti durasi
        Slider("PARTIKEL", O_COUNT, lx + lw * 0.7f, ly + u * 240, lw * 0.3f, false);
        static const char* QUAL[3] = { "RINGAN", "SEDANG", "HALUS" };
        for (int i = 0; i < 3; i++)
            if (Button(QUAL[i], lx + i * (lw / 3), ly + u * 266, lw / 3 - u * 3, u * 20, g_opt[O_QUAL] == i)) g_opt[O_QUAL] = i;
    }

    const float rx = X + u * 316, rw = W - u * 330;
    if (g_tab != 0) {
        Preview(rx, ly, rw, u * 160);
        static const char* MODE[3] = { "ASLI", "WARNAKU", "PELANGI" };
        for (int i = 0; i < 3; i++)
            if (Button(MODE[i], rx + i * (rw / 3), ly + u * 168, rw / 3 - u * 3, u * 22, g_opt[O_COLOR] == i)) g_opt[O_COLOR] = i;
        int hue = g_opt[O_HUE];
        Slider("WARNA", O_HUE, rx, ly + u * 196, rw, true);
        if (hue != g_opt[O_HUE]) g_opt[O_COLOR] = 1;
        Slider("KECERAHAN", O_BRIGHT, rx, ly + u * 228, rw, false);
        if (Button("TES SEKARANG", rx, ly + u * 260, rw, u * 28, true)) { ShowMenu(false); g_fade = 1; Test(); g_reopen = true; return; }
    }
    Shape(X + u * 14, Y + H - u * 26, W - u * 28, 1, 0, Col(0x2A2F42, 1), Col(0x2A2F42, 1));
    Label("CTRL M - BUKA TUTUP", X + u * 16, Y + H - u * 17, u * 0.85f, Col(UI_DIM, 1));
    if (!g_worldHook) Label("MODE LAYAR", X + u * 150, Y + H - u * 17, u * 0.85f, Col(0xFF6060, 1));
    const char* who = "AUTHOR: VIELLA AKA DHAMAR FROM YK";
    Label(who, X + W - u * 16 - TextW(who, u), Y + H - u * 17, u, Col(UI_ACC, 1));
    Shape(X + W / 2 - u * 24, Y + u * 4, u * 48, u * 4, u * 2, Col(0x555C74, 1), Col(0x555C74, 1));
    {
        const float by = Y + H - u * 22, mid = X + W / 2;
        char size[24];
        snprintf(size, sizeof(size), "UKURAN %d", g_opt[O_MSCALE]);
        Text(size, mid, by + u * 6, u * 0.85f, Col(UI_DIM, 1));
        int step = 0;
        if (Button("-", mid - u * 60, by, u * 22, u * 18, false)) step = -10;
        if (Button("+", mid + u * 38, by, u * 22, u * 18, false)) step = 10;
        if (step) {
            const int v = g_opt[O_MSCALE] + step;
            g_opt[O_MSCALE] = v < 60 ? 60 : v > 130 ? 130 : v;
            SaveConfig();
        }
    }
    // kursor
    Tri(g_mx, g_my, g_mx + u * 12, g_my + u * 9, g_mx + u * 3, g_my + u * 15, Col(0xFFFFFF, 1), Col(UI_ACC, 1), Col(UI_ACC, 1));
    g_fade = 1;
}

// ---------------------------------------------------------------- hologram skin & senjata
// Model asli digambar ulang; saat itu warnanya diganti lewat hook DrawIndexedPrimitive
typedef HRESULT(STDMETHODCALLTYPE* Dip_t)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
static Dip_t g_dip;
static int g_holo;                          // 1 hologram, 2 cat skin, 3 garis menyala
static DWORD g_holoFill, g_holoWire;
static D3DMATRIX Mul(const D3DMATRIX& a, const D3DMATRIX& b) {
    D3DMATRIX r;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j] + a.m[i][3] * b.m[3][j];
    return r;
}
static bool InvertAffine(const D3DMATRIX& a, D3DMATRIX& r) {
    const float c00 = a._22 * a._33 - a._23 * a._32, c01 = a._23 * a._31 - a._21 * a._33, c02 = a._21 * a._32 - a._22 * a._31;
    const float det = a._11 * c00 + a._12 * c01 + a._13 * c02;
    if (fabsf(det) < 1e-9f) return false;
    const float k = 1 / det;
    memset(&r, 0, sizeof(r));
    r._11 = c00 * k; r._12 = (a._13 * a._32 - a._12 * a._33) * k; r._13 = (a._12 * a._23 - a._13 * a._22) * k;
    r._21 = c01 * k; r._22 = (a._11 * a._33 - a._13 * a._31) * k; r._23 = (a._13 * a._21 - a._11 * a._23) * k;
    r._31 = c02 * k; r._32 = (a._12 * a._31 - a._11 * a._32) * k; r._33 = (a._11 * a._22 - a._12 * a._21) * k;
    r._41 = -(a._41 * r._11 + a._42 * r._21 + a._43 * r._31);
    r._42 = -(a._41 * r._12 + a._42 * r._22 + a._43 * r._32);
    r._43 = -(a._41 * r._13 + a._42 * r._23 + a._43 * r._33);
    r._44 = 1;
    return true;
}

static HRESULT STDMETHODCALLTYPE HookDip(IDirect3DDevice9* d, D3DPRIMITIVETYPE type, INT base, UINT minv, UINT num, UINT start, UINT count) {
    if (!g_holo) return g_dip(d, type, base, minv, num, start, count);
    if (g_holo >= 2) {                      // skin senjata: diproyeksikan ke permukaan model, ikut bentuk dan geraknya
        const int skin = g_opt[O_WSKIN] - 1;
        const bool glow = g_holo == 3;
        static const D3DRENDERSTATETYPE R2[] = { D3DRS_ALPHABLENDENABLE, D3DRS_SRCBLEND, D3DRS_DESTBLEND, D3DRS_ZWRITEENABLE, D3DRS_ZFUNC,
                                                 D3DRS_ALPHATESTENABLE, D3DRS_TEXTUREFACTOR };
        static const D3DTEXTURESTAGESTATETYPE T2[] = { D3DTSS_COLOROP, D3DTSS_COLORARG1, D3DTSS_COLORARG2, D3DTSS_ALPHAOP, D3DTSS_ALPHAARG1,
                                                       D3DTSS_TEXCOORDINDEX, D3DTSS_TEXTURETRANSFORMFLAGS };
        static const D3DSAMPLERSTATETYPE S2[] = { D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_MIPFILTER };
        DWORD rs[7], ts[7], ss[3], op1 = 0, fog = 0, fogColor = 0;
        IDirect3DBaseTexture9* old = NULL;
        IDirect3DPixelShader9* ps = NULL;
        IDirect3DVertexShader9* vs = NULL;
        D3DMATRIX om, world, view, m;
        for (int i = 0; i < 7; i++) d->GetRenderState(R2[i], &rs[i]);
        for (int i = 0; i < 7; i++) d->GetTextureStageState(0, T2[i], &ts[i]);
        for (int i = 0; i < 3; i++) d->GetSamplerState(0, S2[i], &ss[i]);
        d->GetTextureStageState(1, D3DTSS_COLOROP, &op1);
        d->GetRenderState(D3DRS_FOGENABLE, &fog); d->GetRenderState(D3DRS_FOGCOLOR, &fogColor);
        d->GetTexture(0, &old); d->GetPixelShader(&ps); d->GetVertexShader(&vs);
        d->GetTransform(D3DTS_TEXTURE0, &om);
        d->GetTransform(D3DTS_WORLD, &world); d->GetTransform(D3DTS_VIEW, &view);
        const float t = NowSec(), b = g_opt[O_BRIGHT] / 100.0f, pulse = 0.7f + 0.3f * sinf(t * 2.5f);
        const DWORD val[7] = { glow ? TRUE : FALSE, D3DBLEND_ONE, glow ? (DWORD)D3DBLEND_ONE : (DWORD)D3DBLEND_ZERO, FALSE, D3DCMP_LESSEQUAL, FALSE,
                               Col(Tint(0xFFFFFF), 1) };
        for (int i = 0; i < 7; i++) d->SetRenderState(R2[i], val[i]);
        if (glow) {                         // cahaya berdenyut halus, ikut hilang di kabut
            const int k = (int)(255 * Clamp1(pulse * b));
            const DWORD c = Tint(0xFFFFFF);
            d->SetRenderState(D3DRS_TEXTUREFACTOR, 0xFF000000u | ((((c >> 16) & 255) * k / 255) << 16) | ((((c >> 8) & 255) * k / 255) << 8) | ((c & 255) * k / 255));
            d->SetRenderState(D3DRS_FOGCOLOR, 0);
        }
        d->SetPixelShader(NULL);
        d->SetTexture(0, glow ? g_skinGlowTex[skin] : g_tex[TX_SKIN1 + skin]);
        d->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP); d->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
        d->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
        if (!vs) {                          // posisi kamera -> ruang senjata -> proyeksi dari samping
            D3DMATRIX wv = Mul(world, view), inv, proj;
            memset(&proj, 0, sizeof(proj));
            proj._11 = 2.6f;                            // u mengikuti panjang laras
            proj._32 = 4.0f; proj._22 = 2.6f;           // v mengikuti tinggi + lebar
            if (glow) { proj._41 = fmodf(t * 0.12f, 1.0f); }
            proj._33 = proj._44 = 1;
            if (InvertAffine(wv, inv)) {
                m = Mul(inv, proj);
                d->SetTransform(D3DTS_TEXTURE0, &m);
                d->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEPOSITION);
                d->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
            }
        }
        d->SetTextureStageState(0, D3DTSS_COLOROP, glow ? D3DTOP_MODULATE : D3DTOP_MODULATE2X);
        d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        d->SetTextureStageState(0, D3DTSS_COLORARG2, glow ? D3DTA_TFACTOR : D3DTA_DIFFUSE);
        d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
        d->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        HRESULT r2 = g_dip(d, type, base, minv, num, start, count);
        for (int i = 0; i < 7; i++) d->SetRenderState(R2[i], rs[i]);
        for (int i = 0; i < 7; i++) d->SetTextureStageState(0, T2[i], ts[i]);
        for (int i = 0; i < 3; i++) d->SetSamplerState(0, S2[i], ss[i]);
        d->SetRenderState(D3DRS_FOGENABLE, fog); d->SetRenderState(D3DRS_FOGCOLOR, fogColor);
        d->SetTextureStageState(1, D3DTSS_COLOROP, op1);
        d->SetTransform(D3DTS_TEXTURE0, &om);
        d->SetTexture(0, old); d->SetPixelShader(ps);
        if (old) old->Release();
        if (ps) ps->Release();
        if (vs) vs->Release();
        return r2;
    }
    static const D3DRENDERSTATETYPE RS[] = { D3DRS_ALPHABLENDENABLE, D3DRS_SRCBLEND, D3DRS_DESTBLEND, D3DRS_ZENABLE, D3DRS_ZWRITEENABLE, D3DRS_ZFUNC,
                                             D3DRS_ALPHATESTENABLE, D3DRS_FOGENABLE, D3DRS_TEXTUREFACTOR, D3DRS_FILLMODE, D3DRS_CULLMODE, D3DRS_DEPTHBIAS };
    static const D3DTEXTURESTAGESTATETYPE TS[] = { D3DTSS_COLOROP, D3DTSS_COLORARG1, D3DTSS_ALPHAOP, D3DTSS_ALPHAARG1 };
    DWORD rs[12], ts[4], op1 = 0;
    IDirect3DPixelShader9* ps = NULL;
    for (int i = 0; i < 12; i++) d->GetRenderState(RS[i], &rs[i]);
    for (int i = 0; i < 4; i++) d->GetTextureStageState(0, TS[i], &ts[i]);
    d->GetTextureStageState(1, D3DTSS_COLOROP, &op1);
    d->GetPixelShader(&ps);
    d->SetPixelShader(NULL);
    float bias = -0.00002f;                 // sedikit di depan permukaan asli
    const DWORD val[12] = { TRUE, D3DBLEND_SRCALPHA, D3DBLEND_ONE, TRUE, FALSE, D3DCMP_LESSEQUAL, FALSE, FALSE, g_holoFill,
                            D3DFILL_SOLID, rs[10], *(DWORD*)&bias };
    for (int i = 0; i < 12; i++) d->SetRenderState(RS[i], val[i]);
    d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
    d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
    d->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    HRESULT hr = g_dip(d, type, base, minv, num, start, count);
    if (g_holoWire >> 24) {                 // lapisan jaring
        d->SetRenderState(D3DRS_TEXTUREFACTOR, g_holoWire);
        d->SetRenderState(D3DRS_FILLMODE, D3DFILL_WIREFRAME);
        g_dip(d, type, base, minv, num, start, count);
    }
    for (int i = 0; i < 12; i++) d->SetRenderState(RS[i], rs[i]);
    for (int i = 0; i < 4; i++) d->SetTextureStageState(0, TS[i], ts[i]);
    d->SetTextureStageState(1, D3DTSS_COLOROP, op1);
    d->SetPixelShader(ps);
    if (ps) ps->Release();
    return hr;
}

static void SetHolo(int kind) {
    const float t = NowSec(), pulse = 0.5f + 0.5f * sinf(t * 4);
    float b = g_opt[O_BRIGHT] / 100.0f;
    if (kind == 2) { DWORD c = Tint(0xB040FF); g_holoFill = Col(c, (0.3f + 0.3f * pulse) * b); g_holoWire = Col(0xFF80FF, 0.18f * b); }
    else if (kind == 3) { g_holoFill = Col(Tint(0xFFB020), (0.42f + 0.12f * pulse) * b); g_holoWire = Col(0xFFF0A0, 0.1f * b); }
    else if (kind == 4) { g_holoFill = Col(Tint(0xC8E8FF), (0.16f + 0.1f * pulse) * b); g_holoWire = 0; }
    else { DWORD c = Tint(0x18D8FF); g_holoFill = Col(c, (0.2f + 0.08f * pulse) * b); g_holoWire = Col(c, (0.4f + 0.2f * pulse) * b); }
}
// tipe objek RenderWare: 1 = atomic, 2 = clump
static void RenderModel(uintptr_t obj) {
    if (!obj) return;
    BYTE type = Read<BYTE>(obj);
    if (type == 2) ((void(__cdecl*)(uintptr_t))0x749B20)(obj);                  // RpClumpRender
}
static bool SkinActive() {
    if (!g_opt[O_ON] || !g_dip) return false;
    if (LocalPed() && (g_opt[O_SKIN] || g_opt[O_GUN])) return true;
    for (int i = 0; i < 6; i++) if (g_fx[i].on && g_opt[O_VICTIM]) return true;
    return false;
}
static void DrawHolograms() {
    if (!SkinActive()) return;
    uintptr_t me = LocalPed();
    if (me && !FirstPerson() && (g_opt[O_SKIN] || g_opt[O_GUN])) {
        g_holo = 1;
        if (g_opt[O_SKIN]) { SetHolo(g_opt[O_SKIN]); RenderModel(Read<uintptr_t>(me + 0x18)); }
        g_holo = 0;
    }
    for (int i = 0; i < 6 && g_opt[O_VICTIM]; i++) {
        const Effect& e = g_fx[i];
        if (!e.on || !CloneAlive(e)) continue;
        static const int KIND[STYLES] = { 2, 1, 3, 2, 3, 2, 1, 1, 3, 1, 3, 4, 3, 1, 1, 4 };
        SetHolo(KIND[e.style]);
        g_holo = 1;
        RenderModel(Read<uintptr_t>(e.clone + 0x18));
        g_holo = 0;
    }
}

// Render callback tiap atomic senjata dibungkus: efek digambar tepat saat game menggambar senjata itu
typedef void*(__cdecl* AtomicCB_t)(void*);
struct WHook { uintptr_t atomic; AtomicCB_t orig; };
static WHook g_whook[32];
static int g_wnext;
static AtomicCB_t g_defCB;
static float g_gunM[16], g_gunSphere[4];
static DWORD g_gunSeen;
static float g_tip[3];                      // ujung laras, ruang senjata
// cari titik paling depan dari geometri senjata; cadangan: bola pembatas
static void FindTip(uintptr_t a, const float* sphere) {
    static uintptr_t known[16];
    static float tips[16][3];
    static int next;
    const uintptr_t geo = Read<uintptr_t>(a + 0x18);
    for (int i = 0; geo && i < 16; i++)
        if (known[i] == geo) { memcpy(g_tip, tips[i], 12); return; }
    g_tip[0] = sphere[0] + sphere[3]; g_tip[1] = sphere[1]; g_tip[2] = sphere[2];
    if (!geo || !Readable((void*)geo, 0x60)) return;
    const int count = Read<int>(geo + 0x14);
    const uintptr_t morph = Read<uintptr_t>(geo + 0x5C);
    if (count < 3 || count > 20000 || !Readable((void*)morph, 0x1C)) return;
    const float* v = (const float*)Read<uintptr_t>(morph + 0x14);
    if (!v || !Readable(v, (size_t)count * 12)) return;
    float front = -1e9f;
    for (int i = 0; i < count; i++) if (v[i * 3] > front) front = v[i * 3];
    float sum[3] = { 0, 0, 0 };
    int n = 0;
    for (int i = 0; i < count; i++)
        if (v[i * 3] > front - 0.03f) { sum[0] += v[i * 3]; sum[1] += v[i * 3 + 1]; sum[2] += v[i * 3 + 2]; n++; }
    if (!n || front > 3 || front < -1) return;
    g_tip[0] = front; g_tip[1] = sum[1] / n; g_tip[2] = sum[2] / n;
    known[next % 16] = geo; memcpy(tips[next % 16], g_tip, 12); next++;
}

static void* __cdecl WeaponCB(void* atomic) {
    AtomicCB_t orig = g_defCB;
    for (int i = 0; i < 32; i++)
        if (g_whook[i].atomic == (uintptr_t)atomic) orig = g_whook[i].orig;
    void* result = orig ? orig(atomic) : atomic;
    uintptr_t a = (uintptr_t)atomic, me = LocalPed(), obj = Read<uintptr_t>(me + 0x4F4);
    if (!me || !obj || !g_opt[O_ON] || (a != obj && Read<uintptr_t>(a + 0x3C) != obj)) return result;    // bukan senjata kita
    const int triangles = Read<int>(Read<uintptr_t>(a + 0x18) + 0x10);
    if (triangles > 0 && triangles < 24) return result;     // kilatan api tembakan: biarkan apa adanya
    uintptr_t frame = Read<uintptr_t>(a + 4);
    if (Readable((void*)(frame + 0x50), 64) && Readable((void*)(a + 0x1C), 16)) {
        memcpy(g_gunM, (void*)(frame + 0x50), 64);              // posisi senjata yang sebenarnya
        memcpy(g_gunSphere, (void*)(a + 0x1C), 16);
        g_gunSeen = GetTickCount();
        FindTip(a, g_gunSphere);
    }
    if (!orig || !g_dip) return result;
    if (g_opt[O_WSKIN] && g_tex[TX_SKIN1 + g_opt[O_WSKIN] - 1]) {
        g_holo = 2; orig(atomic);
        g_holo = 3; orig(atomic);
        g_holo = 0;
    }
    if (g_opt[O_GUN]) {
        SetHolo(g_opt[O_SKIN] ? g_opt[O_SKIN] : 1);
        g_holo = 1; orig(atomic);
        g_holo = 0;
    }
    return result;
}
static void WrapAtomic(uintptr_t a) {
    if (!a || Read<BYTE>(a) != 1 || !Readable((void*)(a + 0x48), 4)) return;
    AtomicCB_t cb = *(AtomicCB_t*)(a + 0x48);
    if (!cb || cb == WeaponCB) return;
    WHook& h = g_whook[g_wnext++ % 32];
    h.atomic = a; h.orig = cb; g_defCB = cb;
    *(AtomicCB_t*)(a + 0x48) = WeaponCB;
}
static void HookWeapon() {
    uintptr_t obj = Read<uintptr_t>(LocalPed() + 0x4F4);        // CPed::m_pWeaponObject
    if (!LocalPed() || !obj) return;
    BYTE type = Read<BYTE>(obj);
    if (type == 1) WrapAtomic(obj);
    else if (type == 2) {                                       // clump: telusuri daftar atomic
        uintptr_t end = obj + 8, link = Read<uintptr_t>(end);
        for (int n = 0; n < 8 && link && link != end; n++) {
            uintptr_t next = Read<uintptr_t>(link);
            if (Read<uintptr_t>(link - 0x40 + 0x3C) == obj) WrapAtomic(link - 0x40);
            link = next;
        }
    }
}

static void DrawAura() {
    if (!AuraReady() || FirstPerson() || GetTickCount() - g_gunSeen > 120) return;
    const float* m = g_gunM;
    g_gunDir = V(m[0], m[1], m[2]);                             // sumbu X senjata = arah laras
    g_axisY = g_gunSide = V(m[4], m[5], m[6]);
    g_axisZ = V(m[8], m[9], m[10]);
    const float* p = g_tip;                                     // ujung laras di ruang senjata
    g_muzzle = V(m[12] + m[0] * p[0] + m[4] * p[1] + m[8] * p[2], m[13] + m[1] * p[0] + m[5] * p[1] + m[9] * p[2],
                 m[14] + m[2] * p[0] + m[6] * p[1] + m[10] * p[2]);
    g_scale = 1;
    g_origin = g_muzzle;
    ShotShape(Tint(AURA_COL[g_opt[O_AURA]]));
}

static void SetStates(IDirect3DDevice9* dev) {
    dev->SetPixelShader(NULL);
    dev->SetVertexShader(NULL);
    dev->SetTexture(0, NULL);
    dev->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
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
    dev->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
    dev->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, FALSE);
    dev->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
    dev->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    dev->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    dev->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    dev->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    dev->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    dev->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    dev->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
    dev->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
    dev->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    dev->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    dev->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    dev->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    dev->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, FALSE);
    dev->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);

}

static IDirect3DDevice9* g_mainDev;
static IDirect3DStateBlock9* g_state;
static bool SaveState(IDirect3DDevice9* dev) {
    if (!g_state) return SUCCEEDED(dev->CreateStateBlock(D3DSBT_ALL, &g_state));
    return SUCCEEDED(g_state->Capture());
}

static IDirect3DTexture9* g_shakeTex;       // D3DPOOL_DEFAULT: wajib dilepas saat Reset
static float ShakeAmount() {
    float amp = 0;
    for (int i = 0; i < 6; i++) {
        const Effect& e = g_fx[i];
        if (!e.on) continue;
        const float t = e.age * 100.0f / g_opt[O_TIME];
        for (int n = 0; n < 3; n++) {
            const HitAt h = HITS[e.style][n];
            const float u = t - h.t;
            if (h.p < 0.45f || u < 0 || u > 0.38f) continue;
            const float k = 1 - u / 0.38f, a = k * k * h.p * (e.style == 12 ? 1.7f : 0.8f);
            if (a > amp) amp = a;
        }
    }
    return amp;
}
static void Shake(IDirect3DDevice9* dev, IDirect3DSurface9* back, float sw, float sh) {
    const float amp = g_opt[O_SHAKE] ? ShakeAmount() * g_opt[O_SHAKEPWR] / 100.0f : 0;
    D3DSURFACE_DESC d;
    if (amp <= 0.01f || !back || FAILED(back->GetDesc(&d))) return;
    static UINT w, h;
    if (g_shakeTex && (w != d.Width || h != d.Height)) { g_shakeTex->Release(); g_shakeTex = NULL; }
    if (!g_shakeTex) {
        if (FAILED(dev->CreateTexture(d.Width, d.Height, 1, D3DUSAGE_RENDERTARGET, d.Format, D3DPOOL_DEFAULT, &g_shakeTex, NULL))) return;
        w = d.Width; h = d.Height;
    }
    IDirect3DSurface9* copy = NULL;
    if (FAILED(g_shakeTex->GetSurfaceLevel(0, &copy))) return;
    const bool ok = SUCCEEDED(dev->StretchRect(back, NULL, copy, NULL, D3DTEXF_NONE));
    copy->Release();
    if (!ok || FAILED(dev->BeginScene())) return;
    const float px = amp * sh * 0.022f, t = NowSec();
    const float ox = sinf(t * 71) * px * 0.6f, oy = sinf(t * 57 + 1) * px, mx = px * 1.3f, my = mx * sh / sw;
    const float x0 = -mx + ox - 0.5f, y0 = -my + oy - 0.5f, x1 = sw + mx + ox - 0.5f, y1 = sh + my + oy - 0.5f;
    const Vtx q[4] = { { x0, y0, 0, 1, 0xFFFFFFFF, 0, 0 }, { x1, y0, 0, 1, 0xFFFFFFFF, 1, 0 },
                       { x0, y1, 0, 1, 0xFFFFFFFF, 0, 1 }, { x1, y1, 0, 1, 0xFFFFFFFF, 1, 1 } };
    dev->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    dev->SetTexture(0, g_shakeTex);
    dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, q, sizeof(Vtx));
    dev->SetTexture(0, NULL);
    dev->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    dev->EndScene();
}

static void DrawEffects() {
    g_detail = g_opt[O_QUAL] == 0 ? 0.45f : g_opt[O_QUAL] == 1 ? 0.65f : 1.0f;
    Blend(true);
    for (int i = 0; i < 6; i++) if (g_fx[i].on) DrawWorld(g_fx[i], FxColor(g_fx[i]));
    Blend(true);
    if (!g_lateHook) DrawAura();
    DrawBody();
    Flush();
}
// dipanggil setelah game menggambar dunia: depth buffer asli membuat orang dan tembok menutupi efek
static void RenderWorld() {
    IDirect3DDevice9* dev = g_mainDev;
    if (!dev || Read<BYTE>(0xBA67A4)) return;
    bool any = false;
    for (int i = 0; i < 6; i++) any = any || g_fx[i].on;
    float sh = (float)Read<int>(0xC17048);
    if ((!any && !AuraReady() && !SkinActive() && !BodyActive()) || sh <= 0 || !MakeTextures(dev)) return;
    uintptr_t cam = Read<uintptr_t>(0xC1703C);          // Scene.m_pRwCamera
    float n = Read<float>(cam + 0x80), f = Read<float>(cam + 0x84);
    if (n > 0.01f && n < 10 && f > n + 10) { g_near = n; g_far = f; }
    if (!SaveState(dev)) return;
    g_dev = dev; g_sh = sh; g_batch.clear(); g_cur = TX_WHITE;
    SetStates(dev);
    dev->SetRenderState(D3DRS_ZENABLE, TRUE);
    dev->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
    dev->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    g_depthOk = true;
    DrawEffects();
    g_depthOk = false;
    g_state->Apply();
    DrawHolograms();                        // setelah state game dipulihkan
}

typedef void(__cdecl* Scene_t)();
static Scene_t g_scene;
static void __cdecl HookScene() {
    g_scene();
    RenderWorld();
}
// pasang di panggilan RenderScene dalam Idle (GTA SA 1.0 US); hook mod lain tetap diteruskan
static Scene_t g_effects;
static void DrawLate() {
    IDirect3DDevice9* dev = g_mainDev;
    float sh = (float)Read<int>(0xC17048);
    if (!dev || sh <= 0 || !AuraReady() || !MakeTextures(dev) || !SaveState(dev)) return;
    g_dev = dev; g_sh = sh; g_batch.clear(); g_cur = TX_WHITE;
    SetStates(dev);
    dev->SetRenderState(D3DRS_ZENABLE, TRUE);
    dev->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
    dev->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    Blend(true);
    DrawAura();
    Flush();
    g_state->Apply();
}
static void __cdecl HookEffects() {          // setelah senjata dan partikel digambar
    g_effects();
    if (!Read<BYTE>(0xBA67A4)) DrawLate();
}
static void HookLate() {
    for (uintptr_t a = 0x53E900; a < 0x53EC00; a++) {          // cari panggilan RenderEffects (0x53E170)
        if (Read<BYTE>(a) != 0xE8 || a + 5 + Read<int>(a + 1) != 0x53E170) continue;
        DWORD old;
        if (!VirtualProtect((void*)a, 5, PAGE_EXECUTE_READWRITE, &old)) return;
        g_effects = (Scene_t)0x53E170;
        *(int*)(a + 1) = (int)((uintptr_t)&HookEffects - (a + 5));
        VirtualProtect((void*)a, 5, old, &old);
        g_lateHook = true;
        return;
    }
}
static void HookWorld() {
    BYTE* call = (BYTE*)0x53EABF;
    DWORD old;
    if (Read<BYTE>(0x53EABF) != 0xE8 || !VirtualProtect(call, 5, PAGE_EXECUTE_READWRITE, &old)) return;
    g_scene = (Scene_t)(0x53EABF + 5 + *(int*)(call + 1));
    *(int*)(call + 1) = (int)((uintptr_t)&HookScene - (0x53EABF + 5));
    VirtualProtect(call, 5, old, &old);
    g_worldHook = true;
}

static void Render(IDirect3DDevice9* dev) {
    g_mainDev = dev;
    static LARGE_INTEGER freq, last;          // GetTickCount melompat per 15 ms: bikin gerak tersendat
    LARGE_INTEGER now;
    if (!freq.QuadPart) { QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&last); }
    QueryPerformanceCounter(&now);
    float dt = (float)(now.QuadPart - last.QuadPart) / (float)freq.QuadPart;
    last = now;
    if (dt > 0.1f) dt = 0.1f;
    g_fdt = dt;
    if (Read<BYTE>(0xBA67A4)) return;       // menu pause terbuka
    float sw = (float)Read<int>(0xC17044), sh = (float)Read<int>(0xC17048);
    if (sw <= 0 || sh <= 0) return;

    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    bool focus = pid == GetCurrentProcessId();
    if (focus && !g_menu) TrackTargets(sw, sh);
    CheckKills();
    HandleKeys(focus);
    HookWeapon();
    DetectShots();
    MakeTextures(dev);                       // skin senjata butuh tekstur siap sejak awal
    EmoteKeys(focus);

    bool any = false;
    for (int i = 0; i < 6; i++) {
        if (!g_fx[i].on) continue;
        g_fx[i].age += dt;
        if (g_fx[i].age > Life(g_fx[i].style) * g_opt[O_TIME] / 100.0f) { Release(g_fx[i]); g_fx[i].on = false; } else any = true;
    }
    UpdateNative();
    if (g_reopen && !any && !g_menu) { g_reopen = false; ShowMenu(true); }
    if (!any && !g_menu && !(AuraReady() && !g_worldHook)) return;

    if (!MakeTextures(dev)) return;
        if (!SaveState(dev)) return;
    IDirect3DSurface9 *oldRt = NULL, *back = NULL;
    dev->GetRenderTarget(0, &oldRt);
    dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back);
    if (back) dev->SetRenderTarget(0, back);
    g_dev = dev;
    SetStates(dev);
    Shake(dev, back, sw, sh);
    bool began = SUCCEEDED(dev->BeginScene());
    g_dev = dev;
    g_sh = sh;
    g_batch.clear();
    g_cur = TX_WHITE;
    SetStates(dev);
    Blend(true);                                                 // cahaya menyala
    if (!g_worldHook) DrawEffects();                             // cadangan bila hook gagal
    Blend(false);                                                // HUD
    dev->SetRenderState(D3DRS_ZENABLE, FALSE);
    g_z = 0;
    Effect* newest = &g_fx[(g_next + 5) % 6];
    if (newest->on) DrawHud(*newest, sw, sh);
    if (g_menu) DrawMenu(sw, sh, focus);

    Flush();
    if (began) dev->EndScene();
    if (oldRt) { dev->SetRenderTarget(0, oldRt); oldRt->Release(); }
    if (back) back->Release();
    g_state->Apply();
    // posisi duplikat diubah setelah efek digambar, supaya cocok dengan yang tampil di layar
    for (int i = 0; i < 6; i++) if (g_fx[i].on) { HideCorpse(g_fx[i]); Carry(g_fx[i]); }
}

// ---------------------------------------------------------------- hook
typedef HRESULT(STDMETHODCALLTYPE* Present_t)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
static Present_t g_present;

static HRESULT STDMETHODCALLTYPE HookPresent(IDirect3DDevice9* d, const RECT* a, const RECT* b, HWND c, const RGNDATA* r) {
    Render(d);
    return g_present(d, a, b, c, r);
}
typedef HRESULT(STDMETHODCALLTYPE* Reset_t)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
static Reset_t g_reset;
static HRESULT STDMETHODCALLTYPE HookReset(IDirect3DDevice9* d, D3DPRESENT_PARAMETERS* p) {
    if (g_state) { g_state->Release(); g_state = NULL; }     // wajib dilepas saat alt-tab
    if (g_shakeTex) { g_shakeTex->Release(); g_shakeTex = NULL; }
    return g_reset(d, p);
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
    BuildAnims();
    HookWorld();
    HookLate();
    void** slot = *(void***)Read<uintptr_t>(0xC97C28) + 17;            // Present
    g_present = (Present_t)*slot;
    void** dip = slot + (82 - 17);          // DrawIndexedPrimitive = indeks 82
    g_dip = (Dip_t)*dip;
    Patch(dip, (void*)HookDip);
    void** reset = slot - 1;                // Reset = indeks 16
    g_reset = (Reset_t)*reset;
    Patch(reset, (void*)HookReset);
    Patch(slot, (void*)HookPresent);
    for (;;) {                              // pasang lagi jika D3D mengembalikan vtable
        Sleep(1000);
        if (*slot == (void*)g_present) Patch(slot, (void*)HookPresent);
        if (*reset == (void*)g_reset) Patch(reset, (void*)HookReset);
        if (*dip == (void*)g_dip) Patch(dip, (void*)HookDip);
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
