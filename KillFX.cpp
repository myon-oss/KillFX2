// KillFX.asi - efek kill 3D untuk GTA SA 1.0 US + SA-MP 0.3.7 R1
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <d3d9.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "synth.h"
#include "mesh3d.h"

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
enum { O_ON, O_STYLE, O_COLOR, O_SIZE, O_TIME, O_COUNT, O_SOUND, O_VOL, O_FLASH, O_TEXT, O_FAST, O_REAL, O_CLONE, O_N };
static int g_opt[O_N] = { 1, STYLES, 0, 100, 100, 100, 1, 80, 1, 1, 1, 1, 1 };
static const int OPT_MIN[O_N] = { 0, 0, 0, 50, 50, 50, 0, 0, 0, 0, 0, 0, 0 };
static const int OPT_MAX[O_N] = { 1, STYLES, 6, 200, 200, 200, SOUND_MAX, 100, 1, 1, 1, 1, 1 };
static const int OPT_STEP[O_N] = { 1, 1, 1, 10, 10, 10, 1, 10, 1, 1, 1, 1, 1 };
static const char* OPT_NAME[O_N] = { "PLUGIN", "EFEK", "WARNA", "UKURAN", "DURASI", "PARTIKEL", "SUARA", "VOLUME", "KILATAN", "TEKS", "DETEKSI CEPAT", "EFEK ASLI GTA", "DUPLIKAT KORBAN" };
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

static int g_spawnPed = -1, g_aimPed = -1, g_hitPed = -1;
static Vec3 g_aimPos, g_hitPos;
static DWORD g_aimTime, g_hitTime;

static Vec3 VictimPos() {
    DWORD now = GetTickCount();
    g_spawnPed = -1;
    if (g_aimTime && now - g_aimTime < 4000) { g_spawnPed = g_aimPed; return g_aimPos; }
    if (g_hitTime && now - g_hitTime < 4000) { g_spawnPed = g_hitPed; return g_hitPos; }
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
                int ped; uintptr_t clone; BYTE cloneFlag; };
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
static void Release(Effect& e) {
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
    e.pos.z = GroundZ(e.pos);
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
            float d = sqrtf((s.x - sw / 2) * (s.x - sw / 2) + (s.y - sh / 2) * (s.y - sh / 2));
            if (d < best) { best = d; aimed = i; g_aimPos = p; g_aimTime = now; g_aimPed = i; }
        }
    }
    if (aimed >= 0) g_touched[aimed] = now;
}

// ---------------------------------------------------------------- partikel asli GTA SA 1.0 US
// Hanya visual: tidak ada damage. Sumber nama: effects.fxp
struct FxEvent { int style; float at; const char* name; float dx, dz, life; };
static const FxEvent EVENTS[] = {
    { 0, 0, "camflash", 0, 0, 1 }, { 0, 0, "explosion_small", 0, -0.8f, 2 },
    { 1, 0, "explosion_small", 0, -0.8f, 2 }, { 1, 0, "shootlight", 0, 1, 1 }, { 1, 0.3f, "camflash", 0, 0, 1 },
    { 2, 0, "explosion_molotov", 0, -0.9f, 3 }, { 2, 0, "fire_large", 0, -0.9f, 2.3f },
    { 3, 0, "riot_smoke", 0, -0.5f, 2 }, { 3, 2.55f, "explosion_large", 0, 0.8f, 3 },
    { 4, 0, "camflash", 0, 0.5f, 1 }, { 4, 0, "smoke_flare", 0, -0.9f, 2 },
    { 5, 0, "explosion_small", 0, 1.8f, 2 }, { 5, 0.3f, "explosion_small", 1.2f, 2.8f, 2 }, { 5, 0.6f, "explosion_small", -1.2f, 3.4f, 2 },
    { 6, 0.18f, "explosion_medium", 0, -0.8f, 2.5f },
    { 7, 0, "extinguisher", 0, 0, 1.5f }, { 7, 0, "water_splash_big", 0, -0.8f, 2 },
    { 8, 0, "fire_large", 1.4f, -0.9f, 4 }, { 8, 0, "fire_large", -1.4f, -0.9f, 4 },
    { 8, 1.0f, "explosion_molotov", 0, -0.9f, 3 }, { 8, 3.5f, "explosion_fuel_car", 0, -0.9f, 3 },
    { 9, 0.7f, "camflash", 0, 0, 1 }, { 9, 0.9f, "heli_dust", 0, -0.9f, 2 }, { 9, 3.5f, "explosion_small", 0, 4.2f, 2 },
    { 10, 0.6f, "explosion_fuel_car", 0, -0.9f, 4 }, { 10, 0.6f, "fire_med", 0, -0.9f, 2.2f },
    { 11, 0, "heli_dust", 0, -0.9f, 2.8f }, { 11, 0.2f, "riot_smoke", 0, -0.9f, 2.5f },
    { 12, 0.45f, "explosion_medium", 0, -0.9f, 2.5f },
    { 13, 0, "water_splash_big", 0, -0.9f, 2.5f }, { 13, 1.9f, "water_splash_big", 0, -0.9f, 1 },
    { 14, 0, "camflash", 0, 0, 1 }, { 14, 0, "shootlight", 0, 0.5f, 1 },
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
                        Vec3 at; if (EntityPos(Read<uintptr_t>(Read<uintptr_t>(0xB74490)) + named * 0x7C4, at)) { wait->pos = at; wait->pos.z = GroundZ(at); }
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
enum { TX_WHITE, TX_GLOW, TX_SMOKE, TX_STAR, TX_N };
static IDirect3DTexture9* g_tex[TX_N];
static std::vector<Vtx> g_batch;

static int g_cur = TX_WHITE;
static float g_z = 0;                       // kedalaman 0..1 untuk z-buffer
static float ZOf(float depth) { return depth > 0 ? depth / (depth + 1) : 0; }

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
static bool MakeTextures(IDirect3DDevice9* dev) {
    static IDirect3DDevice9* owner;
    if (owner == dev) return true;
    for (int k = 0; k < TX_N; k++) {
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
static void Put(float x, float y, DWORD c, float u, float v) {
    Vtx p = { x, y, g_z, 1, c, u, v };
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
    if (r > g_sh * 0.45f) r = g_sh * 0.45f;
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
static void Limb(const Vec3& c, float x1, float z1, float x2, float z2, float w, DWORD col) {
    Line3D(At(c, x1, z1), At(c, x2, z2), w, col);
}
// siluet jiwa korban; k = ukuran, kick = gerakan meronta
static void Disc(const Vec3& c, float r, DWORD in, DWORD out) {
    for (int i = 0; i < 32; i++)
        Tri3D(c, Around(c, r, i * TAU / 32, 0), Around(c, r, (i + 1) * TAU / 32, 0), in, out, out);
}

// ---------------------------------------------------------------- perender model 3D
struct STri { float x[3], y[3], z[3], d; DWORD c[3]; };
static std::vector<STri> g_tris;
static Mesh g_mesh;
static bool Farther(const STri& a, const STri& b) { return a.d > b.d; }
static void Shift(size_t from, float x, float y, float z) {
    for (size_t i = from; i < g_mesh.size(); i++)
        for (int k = 0; k < 3; k++) g_mesh[i].p[k] = g_mesh[i].p[k] + P(x, y, z);
}
// o = pusat model, ground = batas bawah (benda muncul dari tanah), ped = korban agar tidak tertutup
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
            out.x[k] = s.x; out.y[k] = s.y; out.z[k] = ZOf(s.z); out.d += s.z / 3; cx += s.x / 3; cy += s.y / 3;
            out.c[k] = Col(t.c[k] & 0xFFFFFF, (t.c[k] >> 24) / 255.0f * alpha);
        }
        if (k < 3 || below == 3) continue;
        g_tris.push_back(out);
    }
    std::sort(g_tris.begin(), g_tris.end(), Farther);
    Blend(false);
    for (size_t i = 0; i < g_tris.size(); i++) {
        const STri& t = g_tris[i];
        Use(TX_WHITE);
        for (int k = 0; k < 3; k++) { g_z = t.z[k]; Put(t.x[k], t.y[k], t.c[k], 0.5f, 0.5f); }
    }
    Blend(true);
}

static void Rocks(float t, int n, float radius, float height, float size) {
    for (int i = 0; i < n; i++) {
        float a = i * 2.4f + t * 4, r = radius * (0.5f + (i % 5) * 0.2f);
        Meteor(g_mesh, P(cosf(a) * r, sinf(a) * r, -0.6f + fmodf(i * 0.37f + t * 0.8f, height)), size * (0.6f + (i % 3) * 0.3f), t * 5 + i);
    }
}

// membangun model 3D untuk gaya efek; dipanggil tiap frame
static void Models(const Effect& e, float t) {
    const Vec3 o = e.pos;
    const float g = -0.98f, fade = t < 2.6f ? 1 : Sat((3.0f - t) * 2.5f);
    float ground = o.z + g, alpha = fade;
    g_mesh.clear();
    switch (e.style) {
    case 0:                                 // kristal
    case 7:                                 // es
        for (int i = 0; i < 10; i++) {
            float a = i * 0.628f, up = Sat(t * 5 - i * 0.1f), h = 0.9f + (i % 3) * 0.6f;
            Crystal(g_mesh, P(cosf(a) * 0.9f, sinf(a) * 0.9f, g), P(cosf(a) * 1.6f, sinf(a) * 1.6f, g + h * up), 0.26f * up + 0.01f,
                    e.style == 7 ? 0x80D8FF : 0xD060FF);
        }
        alpha = t < 1.9f ? 1 : Sat((2.5f - t) * 1.7f);
        break;
    case 3: {                               // lubang hitam
        float grow = Sat(t * 1.5f) * (1 - Sat((t - 2.35f) * 6));
        if (grow > 0.02f) Ball(g_mesh, P(0, 0, 1.4f), 0.65f * grow, 0.65f * grow, 0.65f * grow, 0x000000, 0, true, 0, 20);
        if (t < 2.4f) Rocks(t * (1 + t * 0.4f), 9, 2.6f * (1 - t / 3), 2.6f, 0.16f);
        alpha = 1; ground = o.z - 30;
        break; }
    case 4: {                               // sayap malaikat
        float rise = t * 0.8f;
        AngelWings(g_mesh, P(0, 0, rise), 0.25f + 0.75f * Sat(t * 2), sinf(t * 7) * 0.25f);
        Tube(g_mesh, P(-0.4f, 0, 1.3f + rise), P(0, -0.55f, 1.3f + rise), P(0.4f, 0, 1.3f + rise), 0.05f, 0.05f, 0xFFD850, 1.0f, 14, 8);
        Tube(g_mesh, P(-0.4f, 0, 1.3f + rise), P(0, 0.55f, 1.3f + rise), P(0.4f, 0, 1.3f + rise), 0.05f, 0.05f, 0xFFD850, 1.0f, 14, 8);
        alpha = t < 1.9f ? 1 : Sat((2.5f - t) * 1.7f); ground = o.z - 30;
        break; }
    case 6:                                 // pedang
        Sword(g_mesh, P(0, 0.15f, g - 0.2f + (t < 0.18f ? 7 * (1 - t / 0.18f) : 0)));
        alpha = t < 1.9f ? 1 : Sat((2.5f - t) * 1.7f);
        break;
    case 8: {                               // iblis dan lava
        float open = Sat(t * 2.5f) * Sat((4.4f - t) * 2), rise = Sat((t - 0.9f) / 1.0f), drag = Sat((t - 2.7f) / 0.9f);
        LavaPool(g_mesh, 2.4f * open + 0.01f, t);
        Shift(0, 0, 0, g);
        if (rise > 0 && t < 3.9f) {
            P3 c = P(0, 1.1f, -3.6f + rise * 3.9f - drag * 3.8f);
            float grab = Sat((t - 1.8f) / 0.65f), hz = 0.75f - drag * 2.3f;
            Demon(g_mesh, c, Mix(c + P(-1.5f, -0.6f, 0.2f), P(-0.3f, 0.1f, hz), grab), Mix(c + P(1.5f, -0.6f, 0.2f), P(0.3f, 0.1f, hz), grab), t);
        }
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
    case 12: {                              // palu
        float k = Sat(t / 0.45f), ang = (1 - k * k) * 1.5708f, len = 3.6f;
        P3 pivot = P(-len, -0.2f, g + 0.55f);
        Hammer(g_mesh, pivot + P(cosf(ang) * len, 0, sinf(ang) * len), pivot);
        ground = o.z - 30;
        break; }
    case 13: {                              // gurita
        float rise = Sat(t * 1.6f) * (1 - Sat((t - 2.2f) * 1.6f));
        Surf(g_mesh, 30, 5, [&](float u, float v) {
            float a = u * 6.2831853f, d = v * 2.5f * Sat(t * 3);
            return P(cosf(a) * d, sinf(a) * d, g + 0.04f + 0.08f * sinf(d * 6 - t * 7));
        }, Skin{ 0x14607C, 0.35f }, 0.9f, false, 0.92f);
        size_t from = g_mesh.size();
        Octopus(g_mesh, t, rise);
        Shift(from, 0, 0, g - (1 - rise) * 1.2f);
        ground = o.z + g - 0.05f;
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
    default: return;
    }
    DrawMesh(o, ground, alpha);
}

static uintptr_t PedAt(int i) { return Read<uintptr_t>(Read<uintptr_t>(0xB74490)) + (uintptr_t)i * 0x7C4; }
// Duplikat hanya ada di layar Anda; server dan pemain lain tidak terpengaruh
// animasi bawaan ped.ifp
static void Animate(uintptr_t ped, const char* name) {
    uintptr_t clump = Read<uintptr_t>(ped + 0x18);
    void* block = ((void*(__cdecl*)(const char*))0x4D3940)("ped");
    if (!clump || !block) return;
    void* anim = ((void*(__cdecl*)(const char*, void*))0x4D42F0)(name, block);
    if (anim) ((void*(__cdecl*)(uintptr_t, void*, int, float))0x4D4410)(clump, anim, 2, 8.0f);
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
    FaceCamera(o);
    float yaw = atan2f(-g_right.y, -g_right.x), pitch = 0, roll = 0;    // menghadap kamera
    float z = 0, side = 0;
    const char* anim = "FALL_fall";
    bool gone = false;
    Vec3 p = o;

    switch (e.style) {
    case 0: {                               // kristal: terlontar lalu jatuh telentang
        z = 7 * t - 4.9f * t * t;
        if (z > -0.7f) { pitch = -t * 4; }
        else { z = -0.83f; pitch = flat; anim = "KO_shot_front"; }
        break; }
    case 1:                                 // petir: kejang
        anim = "handsup";
        if (t < 1.2f) { side = sinf(t * 90) * 0.09f; z = 0.35f + sinf(t * 70) * 0.08f; roll = sinf(t * 55) * 0.25f; yaw += sinf(t * 40) * 0.4f; }
        else { z = -0.83f; pitch = flat; anim = "KO_shot_front"; }
        break;
    case 2:                                 // api: meronta berputar lalu roboh
        if (t < 1.6f) { yaw += sinf(t * 9) * 2.2f; side = sinf(t * 7) * 0.35f; roll = sinf(t * 13) * 0.2f; }
        else { z = -0.83f; pitch = flat; anim = "KO_shot_front"; }
        break;
    case 3: {                               // lubang hitam: tersedot berputar
        float suck = Sat((t - 0.5f) / 1.8f);
        p = Around(V(o.x, o.y, o.z + 1.4f), 1.6f * (1 - suck), t * 2 + suck * suck * 14, -1.4f * (1 - suck));
        pitch = -suck * 9; roll = suck * suck * 11; yaw += suck * 8;
        gone = suck >= 1;
        break; }
    case 4:                                 // malaikat: melayang tenang
        anim = "FALL_glide"; z = t * 0.8f; roll = sinf(t * 2.5f) * 0.12f; pitch = -0.15f; yaw += sinf(t * 1.5f) * 0.4f;
        break;
    case 5:                                 // kembang api: meluncur ke langit
        anim = "handsup"; z = 1.6f * t * t; yaw += t * 9; gone = t > 2.1f;
        break;
    case 6:                                 // pedang: terhempas telentang
        if (t < 0.18f) anim = "handsup";
        else { float k = Sat((t - 0.18f) * 4); pitch = flat * k; z = -0.83f * k; anim = "KO_shot_front"; }
        break;
    case 7:                                 // es: membeku, sedikit terangkat
        anim = "handsup"; z = Sat(t * 1.5f) * 0.45f; side = t < 0.5f ? sinf(t * 60) * 0.04f : 0;
        break;
    case 8: {                               // iblis: tergantung lalu diseret ke lava
        float drag = Sat((t - 2.7f) / 0.9f);
        z = 0.8f - drag * 2.5f;
        if (t < 2.45f) { anim = "handsup"; side = sinf(t * 5) * 0.2f; roll = sinf(t * 5) * 0.22f; }
        else { pitch = -0.3f - drag * 1.1f; side = sinf(t * 17) * 0.12f; roll = sinf(t * 14) * 0.35f; yaw += sinf(t * 11) * 0.6f; }
        gone = drag >= 1;
        break; }
    case 9: {                               // UFO: terangkat berputar pelan
        float lift = Sat((t - 1.0f) / 1.9f);
        z = lift * 4; yaw += lift * 7; pitch = -0.5f * sinf(lift * 3.14159f); roll = sinf(t * 3) * 0.3f * lift;
        if (t < 1.0f) anim = "handsup";
        gone = lift >= 1;
        break; }
    case 10:                                // meteor: terpental jauh
        if (t < 0.6f) anim = "handsup";
        else {
            float k = t - 0.6f;
            side = k * 3.5f; z = 5 * k - 4.9f * k * k;
            if (z > -0.7f) { roll = k * 9; pitch = -k * 6; }
            else { z = -0.83f; side = 3.2f; pitch = flat; anim = "KO_shot_front"; }
        }
        break;
    case 11:                                // tornado: diputar naik
        p = Around(V(g.x, g.y, g.z + 1 + t), 0.9f, t * 7, 0);
        yaw += t * 12; roll = 1.1f; pitch = sinf(t * 5) * 0.8f;
        break;
    case 12:                                // palu: dihantam rata
        if (t < 0.45f) anim = "cower";
        else { pitch = flat; z = -0.88f; anim = "KO_shot_front"; }
        break;
    case 13: {                              // gurita: dililit lalu ditarik tenggelam
        float sink = Sat((t - 1.8f) * 1.3f);
        anim = "drown"; z = 0.2f - sink * 2; side = sinf(t * 4) * 0.25f; roll = sinf(t * 6) * 0.35f; pitch = -0.25f - sink * 0.6f;
        gone = sink >= 1;
        break; }
    case 14:                                // matrix: glitch lalu hilang
        anim = "handsup"; z = t * 0.35f; side = sinf(floorf(t * 14) * 9.7f) * 0.25f; yaw += floorf(t * 8) * 1.3f;
        gone = t > 2.0f || (t > 1.2f && sinf(t * 40) > 0);
        break;
    default:                                // kuburan: roboh lalu tenggelam ke makam
        pitch = flat * Sat(t * 3); z = -0.83f * Sat(t * 3) - Sat((t - 1.0f) * 0.8f) * 1.2f; anim = "KO_shot_front";
        gone = t > 2.3f;
        break;
    }
    if (e.style != 3 && e.style != 11) p = At(o, side, z);
    // samakan dengan skala model efek agar pas di tangan/tentakel
    float sc = g_opt[O_SIZE] / 100.0f * (1 + e.level * 0.08f);
    p = V(o.x + (p.x - o.x) * sc, o.y + (p.y - o.y) * sc, g.z + (p.z - g.z) * sc);
    Animate(e.clone, anim);
    Pose(e.clone, gone ? hidden : p, yaw, pitch, roll);
}

static void Dot2D(float x, float y, float r) {
    for (int i = 0; i < 10; i++) {
        float a = i * TAU / 10, b = (i + 1) * TAU / 10;
        Tri(x, y, x + cosf(a) * r, y + sinf(a) * r, x + cosf(b) * r, y + sinf(b) * r, 0, 0, 0);
    }
}
static void BodyDepth(const Effect& e) {
    if (!CloneAlive(e)) return;
    static const int SEG[][2] = { {1, 3}, {3, 5}, {5, 8}, {5, 22}, {22, 23}, {23, 24}, {5, 32}, {32, 33}, {33, 34},
                                  {1, 41}, {41, 42}, {42, 43}, {1, 51}, {51, 52}, {52, 53} };
    static const float RAD[] = { 0.2f, 0.21f, 0.13f, 0.12f, 0.08f, 0.065f, 0.12f, 0.08f, 0.065f, 0.13f, 0.11f, 0.08f, 0.13f, 0.11f, 0.08f };
    Vec3 root;
    if (!EntityPos(e.clone, root)) return;
    const float ground = e.pos.z - 1.0f;
    for (int i = 0; i < 15; i++) {
        Vec3 p[2], s[2];
        float ppu[2];
        int k = 0;
        for (; k < 2; k++) {
            ((void(__thiscall*)(void*, Vec3&, unsigned, bool))0x5E4280)((void*)e.clone, p[k], SEG[i][k], false);
            if (fabsf(p[k].x - root.x) > 3 || fabsf(p[k].y - root.y) > 3 || fabsf(p[k].z - root.z) > 3) break;
        }
        if (k < 2 || (p[0].z < ground && p[1].z < ground)) continue;     // di bawah tanah
        if (!Project(p[0], s[0], ppu[0]) || !Project(p[1], s[1], ppu[1])) continue;
        float r0 = RAD[i] * ppu[0], r1 = RAD[i] * ppu[1];
        float dx = s[1].x - s[0].x, dy = s[1].y - s[0].y, len = sqrtf(dx * dx + dy * dy);
        g_z = ZOf((s[0].z + s[1].z) * 0.5f - RAD[i]);                    // permukaan depan badan
        if (len > 0.5f) {
            float nx = -dy / len, ny = dx / len;
            Tri(s[0].x + nx * r0, s[0].y + ny * r0, s[1].x + nx * r1, s[1].y + ny * r1, s[0].x - nx * r0, s[0].y - ny * r0, 0, 0, 0);
            Tri(s[1].x + nx * r1, s[1].y + ny * r1, s[1].x - nx * r1, s[1].y - ny * r1, s[0].x - nx * r0, s[0].y - ny * r0, 0, 0, 0);
        }
        Dot2D(s[0].x, s[0].y, r0);
        Dot2D(s[1].x, s[1].y, SEG[i][1] == 8 ? r1 * 1.25f : r1);
    }
}

static void DrawWorld(const Effect& e, DWORD col) {
    const float t = e.age * 100.0f / g_opt[O_TIME];
    const float fade = t < 1.6f ? 1 : Sat(1 - (t - 1.6f) / 0.9f);
    const int n = (20 + e.level * 8) * g_opt[O_COUNT] / 100;
    const Vec3 o = e.pos, g = V(o.x, o.y, o.z - 0.98f);
    g_origin = o;
    FaceCamera(o);
    g_scale = g_opt[O_SIZE] / 100.0f * (1 + e.level * 0.08f);
    if (t < 0.6f) Ring(V(g.x, g.y, g.z + 0.05f), 0.6f + t * 6, 0.1f, Col(col, 1 - t / 0.6f));
    if (!g_opt[O_REAL]) Burst(o, t, n, col, fade);

    if (e.style == 9) {                     // sinar penculik
        float beam = Sat((t - 0.7f) * 3) * (1 - Sat((t - 3.0f) * 4));
        Vec3 u = V(o.x, o.y, o.z + 3.8f);
        for (int i = 0; i < 20; i++) {
            float a1 = i * TAU / 20, a2 = (i + 1) * TAU / 20;
            DWORD c1 = Col(col, beam * 0.25f), c0 = Col(col, beam * 0.03f);
            Tri3D(Around(u, 0.5f, a1, 0), Around(g, 1.3f, a1, 0), Around(g, 1.3f, a2, 0), c1, c0, c0);
        }
    }
    Models(e, t);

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
    case 8: case 13:                        // bara / gelembung
        for (int i = 0; i < 26; i++) {
            float k = fmodf(t * 0.8f + i * 0.173f, 1.0f);
            Sprite(Around(g, 2.2f * fmodf(i * 0.618f, 1.0f), i * 2.4f, k * 2.4f), 0.07f * (1 - k),
                   Col(e.style == 8 ? 0xFFA000 : 0xA0F0FF, (1 - k) * fade), TX_GLOW, 0);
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
    case 10: case 12: {                     // hantaman
        float hit = e.style == 10 ? 0.6f : 0.45f;
        if (t > hit) Ring(g, (t - hit) * 7, 0.2f, Col(col, Sat(1 - (t - hit))));
        else if (e.style == 10) { float k = 1 - t / 0.6f; Line3D(At(g, 6 * k + 0.8f, 12 * k + 2.2f), At(g, 9 * k + 2, 18 * k + 4), 0.45f, Col(col, 0.7f)); }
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
        if (g_fx[i].age > Life(g_fx[i].style) * g_opt[O_TIME] / 100.0f) { Release(g_fx[i]); g_fx[i].on = false; } else any = true;
    }
    UpdateNative();
    if (!any && !g_menu) return;

    if (!MakeTextures(dev)) return;
    IDirect3DStateBlock9* state = NULL;
    if (FAILED(dev->CreateStateBlock(D3DSBT_ALL, &state))) return;
    IDirect3DSurface9 *oldRt = NULL, *back = NULL;
    dev->GetRenderTarget(0, &oldRt);
    dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back);
    if (back) dev->SetRenderTarget(0, back);
    bool began = SUCCEEDED(dev->BeginScene());
    g_dev = dev;
    g_sh = sh;
    g_batch.clear();
    g_cur = TX_WHITE;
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

    IDirect3DSurface9* depth = NULL;
    if (SUCCEEDED(dev->GetDepthStencilSurface(&depth)) && depth) {
        dev->Clear(0, NULL, D3DCLEAR_ZBUFFER, 0, 1.0f, 0);
        dev->SetRenderState(D3DRS_ZENABLE, TRUE);
        dev->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
        dev->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
        dev->SetRenderState(D3DRS_COLORWRITEENABLE, 0);
        for (int i = 0; i < 6; i++) if (g_fx[i].on) BodyDepth(g_fx[i]);
        Flush();
        dev->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
        dev->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        depth->Release();
    }
    Blend(true);                                                 // cahaya menyala
    for (int i = 0; i < 6; i++) if (g_fx[i].on) DrawWorld(g_fx[i], FxColor(g_fx[i]));
    Blend(false);                                                // HUD
    dev->SetRenderState(D3DRS_ZENABLE, FALSE);
    g_z = 0;
    Effect* newest = &g_fx[(g_next + 5) % 6];
    if (newest->on) DrawHud(*newest, sw, sh);
    if (g_menu) DrawMenu(sw, sh);

    Flush();
    if (began) dev->EndScene();
    if (oldRt) { dev->SetRenderTarget(0, oldRt); oldRt->Release(); }
    if (back) back->Release();
    state->Apply();
    state->Release();
    // posisi duplikat diubah setelah efek digambar, supaya cocok dengan yang tampil di layar
    for (int i = 0; i < 6; i++) if (g_fx[i].on) Carry(g_fx[i]);                       // tidak menahan resource, aman saat alt-tab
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
