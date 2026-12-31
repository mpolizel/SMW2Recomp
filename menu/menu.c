/* SNES-style cartridge menu: the launcher for the SNES Recomp ports. One source
 * for every game; games.h says what each one has (build.bat picks it).
 *
 * Drawn at 1280x720 with chunky pixel art: a Mode 7 floor that turns a little
 * on every section change, tile-bordered windows and a hand-drawn 7x7 font.
 *
 * Screens: first-time setup (a setup pack that has not been built yet: choose
 * the ROM, then the pack's own "--prepare --rom" generates and compiles the
 * game while the menu draws its progress), the title (START GAME / OPTIONS)
 * and the options. The EXTRAS section is the game's own hack code
 * (sciv_patches.c, bt_extras.c, smw2_extras.c, compiled in), so files are recognized exactly as in the
 * classic launcher. Settings go to the real config.ini / update.ini /
 * extras.ini next to the game, and START GAME runs it with --no-launcher.
 *
 * Folder layouts it understands (base = the menu's own folder, or the folder
 * above it when the menu sits in snesmenu\, where a release keeps it):
 *   base\build\<game>.exe          setup pack, built: the game lives in build\
 *   base\snesrecomp\ + base\<game>.exe, no build\<game>.exe: not built yet
 *   base\<game>.exe                a plain built game folder
 *
 * Keyboard: arrows, Enter/Z = OK, Esc/X/Backspace = back, Q/W or PageUp/
 * PageDown = section, Space = play. Gamepad: d-pad or stick, A = OK, B = back,
 * LB/RB = section, Start = play.
 *
 * Test hooks (no window shown, no sound, the game is never started):
 *   SNESMENU_SCRIPT="30:a,60:shot,70:down,..."  frame:action list
 *   SNESMENU_SHOTDIR=<dir>                       where shot_NN.bmp go
 *   SNESMENU_PICK=<path>                         what a file/folder dialog returns
 *   SNESMENU_SAVE=1                              let the test write the ini files */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "font.h"
#include "recomp_launcher.h"
#include "games.h"
#if SNESRECOMP_ENABLE_MODS
#include "mod_runtime.h"
#endif

uint32_t crc32_compute(const uint8_t *data, size_t len);

#define W 1280
#define H 720
#define BGW 320
#define BGH 180

static const Col kWhite = {248, 248, 248}, kDim = {152, 168, 216}, kGold = {248, 208, 96},
                 kGreen = {104, 216, 120}, kRed = {248, 104, 88}, kLilac = {200, 184, 248},
                 kSoft = {200, 208, 240}, kShadow = {16, 8, 24}, kMuted = {80, 96, 144},
                 kSel = {56, 72, 160};

static SDL_Window *s_win;
static SDL_Renderer *s_ren;
static SDL_Texture *s_font, *s_bg;
static SDL_AudioStream *s_audio;
static char s_base[1024];     /* the menu's folder */
static char s_gamedir[1100];  /* the game's folder: its exe, config.ini, saves */
static char s_setup_exe[1200];/* a setup pack's own exe ("--prepare"), or "" */
static bool s_test;
static bool s_update;         /* setup again because a newer pack was installed over the game */
static char s_version[32];

static bool Exists(const char *p) { return GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES; }

/* Text from the game's code may hold UTF-8 dashes, ellipses and quotes. */
static void Ascii(const char *in, char *out, size_t cap)
{
    size_t k = 0;
    for (const unsigned char *s = (const unsigned char *)in; *s && k + 4 < cap; ++s) {
        if (*s < 0x80) { out[k++] = (char)*s; continue; }
        if (s[0] == 0xE2 && s[1] == 0x80 && s[2]) {
            unsigned char c = s[2];
            if (c == 0x93 || c == 0x94) out[k++] = '-';
            else if (c == 0xA6) { out[k++] = '.'; out[k++] = '.'; out[k++] = '.'; }
            else if (c == 0x98 || c == 0x99) out[k++] = '\'';
            else if (c == 0x9C || c == 0x9D) out[k++] = '"';
            s += 2;
            continue;
        }
        while (s[1] && (s[1] & 0xC0) == 0x80) ++s;   /* other characters: dropped */
    }
    out[k] = 0;
}

static const char *BaseName(const char *p)
{
    const char *b = p;
    for (const char *q = p; *q; ++q) if (*q == '\\' || *q == '/') b = q + 1;
    return b;
}

/* ---------------------------------------------------------------- ini ---- */
typedef struct { char path[1200]; char *text; } Ini;

static void IniLoad(Ini *f, const char *name)
{
    snprintf(f->path, sizeof f->path, "%s%s", s_gamedir, name);
    SDL_free(f->text);
    size_t n = 0;
    char *t = (char *)SDL_LoadFile(f->path, &n);
    f->text = t ? t : SDL_strdup("");
}

static const char *IniFind(const Ini *f, const char *sec, const char *key, size_t *len)
{
    char hdr[64];
    snprintf(hdr, sizeof hdr, "[%s]", sec);
    const char *p = f->text;
    bool in = false;
    while (*p) {
        const char *e = strchr(p, '\n');
        if (!e) e = p + strlen(p);
        const char *s = p;
        while (s < e && (*s == ' ' || *s == '\t')) ++s;
        if (*s == '[') in = (size_t)(e - s) >= strlen(hdr) && SDL_strncasecmp(s, hdr, strlen(hdr)) == 0;
        else if (in && *s != '#' && *s != ';') {
            size_t kl = strlen(key);
            if (SDL_strncasecmp(s, key, kl) == 0) {
                const char *q = s + kl;
                while (q < e && (*q == ' ' || *q == '\t')) ++q;
                if (q < e && *q == '=') {
                    ++q;
                    while (q < e && (*q == ' ' || *q == '\t')) ++q;
                    const char *v_end = e;
                    while (v_end > q && (v_end[-1] == '\r' || v_end[-1] == ' ' || v_end[-1] == '\t')) --v_end;
                    *len = (size_t)(v_end - q);
                    return q;
                }
            }
        }
        p = *e ? e + 1 : e;
    }
    return NULL;
}

static void IniGet(const Ini *f, const char *sec, const char *key, char *out, size_t cap)
{
    size_t n = 0;
    const char *v = IniFind(f, sec, key, &n);
    if (!v) { out[0] = 0; return; }
    if (n >= cap) n = cap - 1;
    memcpy(out, v, n);
    out[n] = 0;
}

static void IniSet(Ini *f, const char *sec, const char *key, const char *val)
{
    size_t n = 0;
    const char *v = IniFind(f, sec, key, &n);
    size_t tl = strlen(f->text), vl = strlen(val);
    char *out;
    if (v) {
        size_t a = (size_t)(v - f->text);
        out = (char *)SDL_malloc(tl - n + vl + 1);
        memcpy(out, f->text, a);
        memcpy(out + a, val, vl);
        strcpy(out + a + vl, f->text + a + n);
    } else {
        char hdr[64], line[700];
        snprintf(hdr, sizeof hdr, "[%s]", sec);
        snprintf(line, sizeof line, "%s = %s\r\n", key, val);
        const char *h = SDL_strcasestr(f->text, hdr);
        size_t ll = strlen(line);
        out = (char *)SDL_malloc(tl + ll + strlen(hdr) + 8);
        if (h) {
            const char *e = strchr(h, '\n');
            if (e) {
                size_t a = (size_t)(e + 1 - f->text);
                memcpy(out, f->text, a);
                memcpy(out + a, line, ll);
                strcpy(out + a + ll, f->text + a);
            } else {
                sprintf(out, "%s\r\n%s", f->text, line);
            }
        } else {
            sprintf(out, "%s%s%s\r\n%s", f->text, (tl && f->text[tl - 1] != '\n') ? "\r\n" : "", hdr, line);
        }
    }
    SDL_free(f->text);
    f->text = out;
    if (!s_test || SDL_getenv("SNESMENU_SAVE")) SDL_SaveFile(f->path, f->text, strlen(f->text));
}

static Ini s_cfg, s_keys, s_upd;

/* ------------------------------------------------------------- options --- */
enum { kCycle, kBar, kAction, kLocked };   /* kAction: cur is the action id; kLocked: shown, not changed */
typedef struct Opt {
    const char *label;
    int kind;
    Ini *ini;
    const char *sec, *key;
    const char *show[64];  /* what the menu shows */
    const char *store[64]; /* what goes in the ini */
    int n, cur;
    const char *help;
    int def;               /* the default, taken before the ini files are read */
} Opt;

enum { kActCheck, kActSkipped, kActClassic, kActDefaults, kActShaderFile, kActShaderFolder, kActRom,
       kActSaveImport, kActSaveDelete, kActSaveFolder };
/* VIDEO rows the code reaches by index */
enum { kVidDisplay, kVidScale, kVidAspect, kVidRenderer, kVidShader };
static Opt kVideo[] = {
    {"DISPLAY", kCycle, &s_cfg, "Graphics", "Fullscreen", {"WINDOW", "BORDERLESS", "EXCLUSIVE"}, {"0", "1", "2"}, 3, 0,
     "WINDOW, OR FULL SCREEN: BORDERLESS SWITCHES APPS FASTER, EXCLUSIVE CAN HAVE LESS LAG. ALT+ENTER WHILE PLAYING."},
    {"WINDOW SIZE", kCycle, &s_cfg, "Graphics", "WindowScale", {"1X", "2X", "3X", "4X", "5X", "6X"}, {"1", "2", "3", "4", "5", "6"}, 6, 2,
     "HOW BIG THE WINDOW IS, IN MULTIPLES OF THE SNES PICTURE."},
    {"ASPECT", kCycle, &s_cfg, "Graphics", "DisplayAspect", {"4:3 TV", "8:7 PIXEL", "1:1"}, {"4:3", "8:7", "1:1"}, 3, 0,
     "4:3 LOOKS LIKE THE GAME ON A TV. 8:7 KEEPS EVERY PIXEL SQUARE."},
    {"RENDERER", kCycle, &s_cfg, "Graphics", "Renderer", {"AUTO", "OPENGL"}, {"auto", "opengl"}, 2, 1,
     "WHAT DRAWS THE PICTURE. FILTERS NEED OPENGL: PICKING A FILTER SWITCHES TO IT."},
    {"FILTER", kCycle, &s_cfg, "Graphics", "Shader", {"OFF"}, {""}, 1, 0,
     "SHADERS FROM THE GAME'S ASSETS\\SHADERS FOLDER: CRT TVS, SCANLINES, SMOOTH UPSCALERS."},
    {"FILTER FILE", kAction, NULL, NULL, NULL, {0}, {0}, 0, kActShaderFile,
     "PRESS A TO USE A SHADER FILE OF YOUR OWN (.GLSL OR .GLSLP)."},
    {"FILTER FOLDER", kAction, NULL, NULL, NULL, {0}, {0}, 0, kActShaderFolder,
     "PRESS A TO OPEN THE SHADERS FOLDER. PRESETS PUT THERE SHOW UP IN FILTER."},
    {"SMOOTHING", kCycle, &s_cfg, "Graphics", "LinearFiltering", {"OFF", "ON"}, {"0", "1"}, 2, 0,
     "OFF KEEPS THE PIXELS SHARP. ON BLURS THEM A LITTLE WHEN SCALED."},
    {"VSYNC", kCycle, &s_cfg, "Graphics", "VSync", {"OFF", "ON", "ADAPTIVE"}, {"0", "1", "adaptive"}, 3, 1,
     "ON: NO TEARING. OFF: LEAST LAG, MAY TEAR. ADAPTIVE: SYNCS WHILE THE GAME KEEPS UP."},
    {"FRAME BLEND", kCycle, &s_cfg, "Graphics", "FrameBlend", {"OFF", "ON"}, {"0", "1"}, 2, 0,
     "MIXES TWO FRAMES, SO FLICKERING SPRITES LOOK SEE-THROUGH LIKE ON A TV."},
    {"WIDESCREEN", kLocked, NULL, NULL, NULL, {"UNAVAILABLE"}, {""}, 1, 0, NULL},   /* only with g_game.widescreen_note */
};
static Opt kSound[] = {
    {"AUDIO", kCycle, &s_cfg, "Sound", "EnableAudio", {"OFF", "ON"}, {"0", "1"}, 2, 1,
     "TURN ALL GAME SOUND ON OR OFF."},
    {"SAMPLE RATE", kCycle, &s_cfg, "Sound", "AudioFreq", {"32040 HZ", "32000 HZ", "44100 HZ", "48000 HZ"},
     {"32040", "32000", "44100", "48000"}, 4, 1,
     "THE SOUND CARD'S RATE. 32040 IS THE SNES'S OWN. GAME AND MUSIC SPEED DO NOT CHANGE."},
    {"VOLUME", kBar, &s_cfg, "Sound", "Volume", {0}, {0}, 21, 20,
     "MASTER VOLUME. KEYPAD + AND - ALSO CHANGE IT WHILE PLAYING."},
};
static Opt kSystem[] = {
    {"START GAME DIRECTLY", kCycle, &s_cfg, "General", "SkipLauncher", {"OFF", "ON"}, {"0", "1"}, 2, 0,
     "ON: OPENING THE GAME SKIPS THIS MENU AND STARTS PLAYING. HOLD SHIFT WHILE OPENING IT TO SEE THE MENU AGAIN."},
    {"AUTOSAVE", kCycle, &s_cfg, "General", "Autosave", {"OFF", "ON"}, {"0", "1"}, 2, 0,
     "ON: QUITTING SAVES WHERE YOU ARE, AND THE NEXT START GOES ON FROM THERE."},
    {"ASK WHO PLAYS", kCycle, &s_cfg, "Controller", "AskDevice", {"OFF", "ON"}, {"0", "1"}, 2, 1,
     "ON: WITH A CONTROLLER PLUGGED IN, START GAME ASKS WHICH ONE EACH PLAYER USES."},
    {"GAME ROM", kAction, NULL, NULL, NULL, {0}, {0}, 0, kActRom, NULL},   /* help: set in main */
    {"RUN-AHEAD", kCycle, &s_cfg, "General", "RunAhead", {"OFF", "1 FRAME", "2 FRAMES", "3 FRAMES", "4 FRAMES"},
     {"0", "1", "2", "3", "4"}, 5, 0,
     "CUTS INPUT LAG BY RUNNING THE GAME AHEAD. 1 FRAME IS PLENTY. NEEDS A FASTER PC."},
    {"RESTORE DEFAULTS", kAction, NULL, NULL, NULL, {0}, {0}, 0, kActDefaults,
     "PUTS VIDEO, SOUND, SYSTEM AND CONTROLS BACK AS THEY CAME. SAVES ARE NOT TOUCHED."},
};
static Opt kSaves[] = {
    {"IMPORT A SAVE", kAction, NULL, NULL, NULL, {0}, {0}, 0, kActSaveImport,
     "PRESS A TO USE A SAVE FILE (.SRM) FROM ANOTHER COPY OR AN EMULATOR. THE ONE YOU HAVE IS KEPT AS A .BAK FIRST."},
    {"DELETE THE SAVE", kAction, NULL, NULL, NULL, {0}, {0}, 0, kActSaveDelete,
     "STARTS THE GAME'S OWN SAVE OVER. A COPY IS KEPT AS A .BAK FILE. SAVE STATES ARE NOT TOUCHED."},
    {"OPEN SAVES FOLDER", kAction, NULL, NULL, NULL, {0}, {0}, 0, kActSaveFolder,
     "PRESS A TO OPEN THE FOLDER WITH THE SAVE AND THE SAVE STATES."},
};
static Ini s_cheats;
static Opt s_assist[16];
static Opt kUpdates[] = {
    {"CHECK ON START", kCycle, &s_upd, "Update", "CheckOnStart", {"OFF", "ON"}, {"0", "1"}, 2, 1,
     "ON: EACH TIME THE GAME STARTS IT LOOKS FOR A NEW VERSION AND OFFERS IT. YOUR SAVES ARE KEPT."},
    {"CHECK NOW", kAction, NULL, NULL, NULL, {0}, {0}, 0, kActCheck,
     "PRESS A TO LOOK FOR A NEW VERSION ON GITHUB NOW."},
    {"SKIPPED VERSION", kAction, NULL, NULL, NULL, {0}, {0}, 0, kActSkipped,
     "A VERSION YOU CHOSE TO SKIP IS NOT OFFERED AGAIN. PRESS A TO HAVE IT OFFERED AGAIN."},
};

enum { kControls, kVideoS, kSoundS, kHotkeysS, kSystemS, kSavesS, kExtrasS, kModsS, kAssistS, kUpdatesS, kAbout, kSections };
static const char *kSectionName[kSections] = {"CONTROLS", "VIDEO", "SOUND", "HOTKEYS", "SYSTEM", "SAVES", "EXTRAS", "MODS", "ASSIST", "UPDATES", "ABOUT"};
/* the sections this game shows, in order; s_section indexes this list */
static int s_secs[kSections], s_nsec;
static int s_section;
#define SEC() (s_secs[s_section])

static Opt *SectionOpts(int s, int *n)
{
    switch (s) {
    case kVideoS: *n = SDL_arraysize(kVideo) - (g_game.widescreen_note ? 0 : 1); return kVideo;
    case kSavesS: *n = g_game.sram ? SDL_arraysize(kSaves) : 0; return kSaves;
    case kAssistS: *n = g_game.nassist; return s_assist;
    case kSoundS: *n = SDL_arraysize(kSound); return kSound;
    case kSystemS: *n = SDL_arraysize(kSystem); return kSystem;
    case kUpdatesS: *n = SDL_arraysize(kUpdates); return kUpdates;
    default: *n = 0; return NULL;
    }
}

/* Which sections this game shows, and its ASSIST rows (cheats.ini). Called
 * again once the extras code has said how many hacks it has. */
static int s_nx;   /* how many EXTRAS the game's code has (set further down) */
static const RecompLauncherCModProvider *s_mp;   /* the mod catalog, once the game is built */
static int s_from_rl;   /* started by RecompLauncher, which keeps the game up to date itself */
static void BuildSections(void)
{
    static char nums[64][4];
    for (int i = 0; i < 64; ++i) snprintf(nums[i], sizeof nums[i], "%d", i);
    for (int r = 0; r < g_game.nassist && r < (int)SDL_arraysize(s_assist); ++r) {
        const AssistRow *a = &g_game.assist[r];
        Opt *o = &s_assist[r];
        o->label = a->label;
        o->kind = kCycle;
        o->ini = &s_cheats;
        o->sec = "Cheats";
        o->key = a->key;
        o->n = SDL_min(a->choices ? a->n : 2, 64);
        for (int i = 0; i < o->n; ++i) { o->show[i] = a->choices ? a->choices[i] : i ? "ON" : "OFF"; o->store[i] = nums[i]; }
        o->help = a->help;
    }
    s_nsec = 0;
    for (int k = 0; k < kSections; ++k) {
        if (k == kSavesS && !g_game.sram) continue;
        if (k == kExtrasS && !s_nx) continue;
        if (k == kModsS && !s_mp) continue;
        if (k == kUpdatesS && s_from_rl) continue;
        if (k == kAssistS && !g_game.nassist) continue;
        s_secs[s_nsec++] = k;
    }
    static char romhelp[160];
    snprintf(romhelp, sizeof romhelp, "YOUR %s (USA) ROM. PRESS A TO CHOOSE ANOTHER COPY OF IT.", g_game.name);
    kSystem[3].help = romhelp;
}

static void LoadOpt(Opt *o)
{
    char v[600];
    if (o->kind == kAction || o->kind == kLocked) return;
    IniGet(o->ini, o->sec, o->key, v, sizeof v);
    if (o->kind == kBar) {
        int x = v[0] ? atoi(v) : 100;
        o->cur = SDL_clamp((x + 2) / 5, 0, 20);
        return;
    }
    if (!v[0]) return;   /* not in the file: the game's default stays */
    for (int i = 0; i < o->n; ++i) {
        char a[600], b[600];
        snprintf(a, sizeof a, "%s", v);
        snprintf(b, sizeof b, "%s", o->store[i]);
        for (char *c = a; *c; ++c) if (*c == '\\') *c = '/';
        for (char *c = b; *c; ++c) if (*c == '\\') *c = '/';
        if (SDL_strcasecmp(a, b) == 0) { o->cur = i; return; }
    }
    /* a value the list does not have (a shader file of the player's own, a
     * renderer this PC lacks): kept as one more choice, so it is not lost */
    if (o->n < 64 && (!strcmp(o->key, "Shader") || !strcmp(o->key, "Renderer"))) {
        o->store[o->n] = SDL_strdup(v);
        o->show[o->n] = !strcmp(o->key, "Shader") ? "OWN FILE" : SDL_strdup(v);
        o->cur = o->n++;
    }
}

static void SaveOpt(Opt *o)
{
    char v[16];
    if (o->kind == kBar) { snprintf(v, sizeof v, "%d", o->cur * 5); IniSet(o->ini, o->sec, o->key, v); }
    else IniSet(o->ini, o->sec, o->key, o->store[o->cur]);
}

static void ControlsLoad(void);
static void FillLists(void);

static void LoadAllSettings(void)
{
    FillLists();
    IniLoad(&s_cfg, "config.ini");
    IniLoad(&s_keys, "keybinds.ini");
    IniLoad(&s_upd, "update.ini");
    IniLoad(&s_cheats, "cheats.ini");
    for (int s = 0; s < kSections; ++s) { int n; Opt *o = SectionOpts(s, &n); for (int i = 0; i < n; ++i) LoadOpt(&o[i]); }
    ControlsLoad();
}

/* ---- lists that depend on this PC and this game folder ---- */
static const char *ShaderLabel(const char *rel)   /* "CRT/Geom (curved).glslp" -> "GEOM (CURVED)" */
{
    const char *b = BaseName(rel);
    char t[64];
    snprintf(t, sizeof t, "%s", b);
    char *dot = strrchr(t, '.');
    if (dot) *dot = 0;
    for (char *c = t; *c; ++c) *c = (char)(*c == '_' || *c == '-' ? ' ' : SDL_toupper(*c));
    return SDL_strdup(t);
}

static void ShaderScan(Opt *o, const char *dir, const char *rel)
{
    char pat[1400];
    snprintf(pat, sizeof pat, "%s/*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        const char *n = fd.cFileName;
        if (n[0] == '.' || n[0] == '_') continue;            /* private parts, as the classic launcher */
        char sub[1400], r[600];
        snprintf(sub, sizeof sub, "%s/%s", dir, n);
        snprintf(r, sizeof r, "%s%s%s", rel, rel[0] ? "/" : "", n);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { ShaderScan(o, sub, r); continue; }
        const char *ext = strrchr(n, '.');
        if (!ext || (SDL_strcasecmp(ext, ".glslp") && SDL_strcasecmp(ext, ".glsl")) || o->n >= 39) continue;
        char st[700];
        snprintf(st, sizeof st, "assets/shaders/%s", r);
        o->store[o->n] = SDL_strdup(st);
        o->show[o->n] = ShaderLabel(r);
        o->n++;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

static int SDLCALL ShaderCmp(void *ud, const void *a, const void *b)
{
    (void)ud;
    return SDL_strcasecmp(*(const char *const *)a, *(const char *const *)b);
}

static void FillLists(void)
{
    Opt *sh = &kVideo[kVidShader];
    sh->n = 1;
    char dir[1300];
    snprintf(dir, sizeof dir, "%sassets/shaders", s_gamedir);
    ShaderScan(sh, dir, "");
    /* the classic launcher sorts by folder and name: the stored path does that */
    const char *pairs[40][2];
    int k = sh->n - 1;
    for (int i = 0; i < k; ++i) { pairs[i][0] = sh->store[i + 1]; pairs[i][1] = sh->show[i + 1]; }
    SDL_qsort_r(pairs, k, sizeof pairs[0], ShaderCmp, NULL);
    for (int i = 0; i < k; ++i) { sh->store[i + 1] = pairs[i][0]; sh->show[i + 1] = pairs[i][1]; }

    Opt *re = &kVideo[kVidRenderer];
    re->n = 2;
    static const char *pretty[][2] = {{"direct3d", "DIRECT3D 9"}, {"direct3d11", "DIRECT3D 11"}, {"direct3d12", "DIRECT3D 12"},
                                      {"vulkan", "VULKAN"}, {"gpu", "SDL GPU"}, {"software", "SOFTWARE"}, {"metal", "METAL"}};
    for (int i = 0; i < SDL_GetNumRenderDrivers() && re->n < 12; ++i) {
        const char *id = SDL_GetRenderDriver(i);
        if (!id || !strcmp(id, "opengl") || !strncmp(id, "opengles", 8)) continue;
        const char *show = NULL;
        for (size_t j = 0; j < SDL_arraysize(pretty); ++j) if (!strcmp(id, pretty[j][0])) show = pretty[j][1];
        if (!show) { char *u = SDL_strdup(id); for (char *c = u; *c; ++c) *c = (char)SDL_toupper(*c); show = u; }
        re->store[re->n] = id;
        re->show[re->n++] = show;
    }
}

static void Toast(const char *msg);

/* Shaders run only on the OpenGL presenter. Picking one switches the renderer
 * to OpenGL, as the classic launcher does; picking another renderer while a
 * shader is on says the shader will not show. */
static void ShaderNeedsOpenGL(const Opt *o)
{
    Opt *sh = &kVideo[kVidShader], *re = &kVideo[kVidRenderer];
    bool shader_on = sh->store[sh->cur][0] != 0;
    if (o == sh && shader_on && SDL_strcasecmp(re->store[re->cur], "opengl")) {
        re->cur = 1;                      /* OPENGL */
        SaveOpt(re);
        Toast("FILTERS NEED OPENGL: THE RENDERER IS NOW OPENGL.");
    } else if (o == re && shader_on && SDL_strcasecmp(re->store[re->cur], "opengl")) {
        Toast("THE FILTER ONLY SHOWS WITH OPENGL.");
    }
}

/* ------------------------------------------------------------ controls --- *
 * What the game reads (snesrecomp runner):
 *   config.ini [Controller] SourceP1/2   0 none, 1 keyboard, 2 gamepad
 *              [GamepadMap] EnableGamepad1/2  a controller may drive the seat
 *              [GamepadMap] Controls/ControlsP2  Up,Down,Left,Right,Select,Start,A,B,X,Y,L,R
 *              [GamepadMap] GamepadDeadzone   raw stick radius (32767 = 100%)
 *   keybinds.ini [player1]/[player2] a b x y l r start select up down left right
 * [Controller] GuidP1/2 is the classic launcher's record of which controller;
 * the game ignores it. A seat on the keyboard that also lets any controller in
 * is SourceP=1 with EnableGamepad=true: what a fresh config.ini does. */
enum { kSrcNone, kSrcKeys, kSrcAnyPad, kSrcKeysPad, kSrcPad };
typedef struct { SDL_JoystickID id; char name[48]; char guid[40]; } Pad;
typedef struct { int src; char guid[40]; SDL_JoystickID inst; } Seat;
static Pad s_pads[8];
static int s_npads;
static Seat s_seat[2];
static int s_ctrl_row, s_ctrl_col;   /* controls page: row 0 player, 1 input, 2..7 grid, 8 deadzone, 9 reset */
static int s_cap = -1, s_cap_pad;    /* button being bound, and whether it is a controller button */

static const char *kPadNames[12] = {"UP", "DOWN", "LEFT", "RIGHT", "A", "B", "X", "Y", "L", "R", "START", "SELECT"};
static const char *kPadKeys[12] = {"up", "down", "left", "right", "a", "b", "x", "y", "l", "r", "start", "select"};
static const char *kKeyDefault[12] = {"Up", "Down", "Left", "Right", "X", "Z", "S", "A", "C", "V", "Return", "Right Shift"};
/* [GamepadMap] Controls is in SNES register order; this is where each of the
 * twelve buttons above sits in it, and what it holds by default. */
static const int kPadSlot[12] = {0, 1, 2, 3, 6, 7, 8, 9, 10, 11, 5, 4};
static const char *kPadDefault[12] = {"DpadUp", "DpadDown", "DpadLeft", "DpadRight", "Back", "Start", "B", "A", "Y", "X", "Lb", "Rb"};

static int Players(void) { return SDL_clamp(g_game.player_count ? g_game.player_count() : g_game.players, 1, 2); }
static bool SrcKeys(int s) { return s == kSrcKeys || s == kSrcKeysPad; }
static bool SrcPads(int s) { return s == kSrcAnyPad || s == kSrcKeysPad || s == kSrcPad; }

static void RefreshPads(void)
{
    s_npads = 0;
    const char *fake = SDL_getenv("SNESMENU_PADS");   /* tests: "Name,Name" */
    if (fake && s_test) {
        for (const char *p = fake; *p && s_npads < 8;) {
            size_t n = strcspn(p, ",");
            Pad *d = &s_pads[s_npads];
            d->id = 1000 + s_npads;
            snprintf(d->name, sizeof d->name, "%.*s", (int)SDL_min(n, 40), p);
            snprintf(d->guid, sizeof d->guid, "fake%d", s_npads);
            ++s_npads;
            p += n + (p[n] == ',');
        }
    } else {
        int n = 0;
        SDL_JoystickID *ids = SDL_GetGamepads(&n);
        for (int i = 0; ids && i < n && s_npads < 8; ++i) {
            Pad *d = &s_pads[s_npads++];
            d->id = ids[i];
            const char *nm = SDL_GetGamepadNameForID(ids[i]);
            Ascii(nm && nm[0] ? nm : "CONTROLLER", d->name, sizeof d->name);
            SDL_GUIDToString(SDL_GetGamepadGUIDForID(ids[i]), d->guid, sizeof d->guid);
        }
        SDL_free(ids);
    }
    for (int i = 0; i < s_npads; ++i) {
        char sec[64], nm[48];          /* a name the player gave it (classic launcher: Rename) */
        snprintf(sec, sizeof sec, "Controller.%s", s_pads[i].guid);
        IniGet(&s_cfg, sec, "Name", nm, sizeof nm);
        if (nm[0]) Ascii(nm, s_pads[i].name, sizeof s_pads[i].name);
        for (char *c = s_pads[i].name; *c; ++c) *c = (char)SDL_toupper(*c);
        int same = 0;                       /* two of the same model: "NAME 2" */
        for (int j = 0; j < i; ++j) same += !strcmp(s_pads[j].guid, s_pads[i].guid);
        if (same) { char t[48]; snprintf(t, sizeof t, "%.36s %d", s_pads[i].name, same + 1); strcpy(s_pads[i].name, t); }
    }
    /* a seat set to one controller follows it while it is plugged in */
    for (int p = 0; p < 2; ++p) {
        Seat *s = &s_seat[p];
        if (s->src != kSrcPad) continue;
        bool live = false;
        for (int i = 0; i < s_npads; ++i) live |= s_pads[i].id == s->inst;
        if (live) continue;
        s->inst = 0;
        for (int i = 0; i < s_npads && !s->inst; ++i)
            if (!strcmp(s_pads[i].guid, s->guid) && (p == 0 || s_seat[0].inst != s_pads[i].id)) s->inst = s_pads[i].id;
    }
}

static const Pad *PadById(SDL_JoystickID id)
{
    for (int i = 0; i < s_npads; ++i) if (s_pads[i].id == id) return &s_pads[i];
    return NULL;
}

static void SeatSave(int p)
{
    Seat *s = &s_seat[p];
    char k[16];
    snprintf(k, sizeof k, "SourceP%d", p + 1);
    IniSet(&s_cfg, "Controller", k, s->src == kSrcNone || s->src == kSrcAnyPad ? "0" : s->src == kSrcPad ? "2" : "1");
    snprintf(k, sizeof k, "GuidP%d", p + 1);
    IniSet(&s_cfg, "Controller", k, s->src == kSrcPad ? s->guid : "");
    snprintf(k, sizeof k, "EnableGamepad%d", p + 1);
    IniSet(&s_cfg, "GamepadMap", k, SrcPads(s->src) ? "true" : "false");
}

static void SetDeadzone(int pct);

static void SeatSetPad(int p, const Pad *d)
{
    s_seat[p].src = kSrcPad;
    s_seat[p].inst = d->id;
    snprintf(s_seat[p].guid, sizeof s_seat[p].guid, "%s", d->guid);
    SeatSave(p);
    /* a profile saved for this controller brings its buttons back, as in the
     * classic launcher: [Controller.<guid>] Controls / Deadzone */
    char sec[64], v[600];
    snprintf(sec, sizeof sec, "Controller.%s", d->guid);
    IniGet(&s_cfg, sec, "Controls", v, sizeof v);
    if (v[0]) IniSet(&s_cfg, "GamepadMap", p ? "ControlsP2" : "Controls", v);
    IniGet(&s_cfg, sec, "Deadzone", v, sizeof v);
    if (v[0]) SetDeadzone(SDL_clamp(atoi(v), 0, 100));
}

/* The input choices for a seat, in the order LEFT/RIGHT walks them: the four
 * kinds, then each plugged-in controller the other player is not using. */
static int SeatChoices(int p, int *kind, SDL_JoystickID *id, int cap)
{
    int n = 0;
    static const int kinds[4] = {kSrcNone, kSrcKeys, kSrcAnyPad, kSrcKeysPad};
    for (int i = 0; i < 4 && n < cap; ++i) { kind[n] = kinds[i]; id[n++] = 0; }
    for (int i = 0; i < s_npads && n < cap; ++i) {
        const Seat *o = &s_seat[p ^ 1];
        if (Players() == 2 && o->src == kSrcPad && o->inst == s_pads[i].id) continue;
        kind[n] = kSrcPad; id[n++] = s_pads[i].id;
    }
    return n;
}

static void SeatCycle(int p, int d)
{
    int kind[16]; SDL_JoystickID id[16];
    int n = SeatChoices(p, kind, id, 16), cur = -1;
    Seat *s = &s_seat[p];
    for (int i = 0; i < n; ++i)
        if (kind[i] == s->src && (s->src != kSrcPad || id[i] == s->inst)) cur = i;
    if (cur < 0) cur = d > 0 ? n - 1 : 0;   /* an unplugged controller: step off it */
    cur = (cur + d + n) % n;
    if (kind[cur] == kSrcPad) SeatSetPad(p, PadById(id[cur]));
    else { s->src = kind[cur]; s->inst = 0; s->guid[0] = 0; SeatSave(p); }
}

static void SeatLabel(int p, char *out, size_t cap)
{
    const Seat *s = &s_seat[p];
    const Pad *d = s->src == kSrcPad ? PadById(s->inst) : NULL;
    snprintf(out, cap, "%s", s->src == kSrcNone ? "NONE" : s->src == kSrcKeys ? "KEYBOARD" :
                             s->src == kSrcAnyPad ? "ANY CONTROLLER" : s->src == kSrcKeysPad ? "KEYS + PAD" :
                             d ? d->name : "UNPLUGGED PAD");
}

/* keyboard: keybinds.ini, written whole the first time like the game does */
static void KeysEnsure(void)
{
    if (SDL_strcasestr(s_keys.text, "[player1]")) return;
    char t[2200];
    int k = snprintf(t, sizeof t,
        "# Controller Keybinds\r\n# Edit values to customize. Restart the game to apply.\r\n"
        "# Use SDL key names. Use \"None\" to leave a button unbound.\r\n"
        "# Only a player whose Input source is Keyboard reads them.\r\n\r\n");
    static const char *extra[4][2] = {{"l2", "Q"}, {"r2", "E"}, {"l3", "None"}, {"r3", "None"}};
    for (int p = 1; p <= 2; ++p) {
        k += snprintf(t + k, sizeof t - k, "[player%d]\r\n", p);
        static const int order[12] = {4, 5, 6, 7, 8, 9, 10, 11, 0, 1, 2, 3};   /* the game's own order */
        for (int i = 0; i < 12; ++i) k += snprintf(t + k, sizeof t - k, "%-7s = %s\r\n", kPadKeys[order[i]], kKeyDefault[order[i]]);
        for (int i = 0; i < 4; ++i) k += snprintf(t + k, sizeof t - k, "%-7s = %s\r\n", extra[i][0], extra[i][1]);
        k += snprintf(t + k, sizeof t - k, "\r\n");
    }
    SDL_free(s_keys.text);
    s_keys.text = SDL_strdup(t);
    if (!s_test || SDL_getenv("SNESMENU_SAVE")) SDL_SaveFile(s_keys.path, s_keys.text, strlen(s_keys.text));
}

static void KeyGet(int p, int b, char *out, size_t cap)
{
    char sec[16];
    snprintf(sec, sizeof sec, "player%d", p + 1);
    IniGet(&s_keys, sec, kPadKeys[b], out, cap);
    if (!out[0]) snprintf(out, cap, "None");
}

static void KeySet(int p, int b, const char *v)
{
    char sec[16];
    snprintf(sec, sizeof sec, "player%d", p + 1);
    IniSet(&s_keys, sec, kPadKeys[b], v);
}

/* controller: one comma list per player in config.ini */
static void PadList(int p, char out[12][24])
{
    char v[600];
    IniGet(&s_cfg, "GamepadMap", p ? "ControlsP2" : "Controls", v, sizeof v);
    for (int i = 0; i < 12; ++i) snprintf(out[i], 24, "%s", v[0] ? "" : kPadDefault[i]);
    if (!v[0]) return;
    char *q = v;
    for (int i = 0; i < 12 && q; ++i) {
        char *c = strchr(q, ',');
        if (c) *c = 0;
        while (*q == ' ' || *q == '\t') ++q;
        size_t n = strlen(q);
        while (n && (q[n - 1] == ' ' || q[n - 1] == '\t')) q[--n] = 0;
        snprintf(out[i], 24, "%s", q);
        q = c ? c + 1 : NULL;
    }
}

static void PadListSave(int p, char l[12][24])
{
    char v[400] = "";
    for (int i = 0; i < 12; ++i) { if (i) strcat(v, ", "); strcat(v, l[i]); }
    IniSet(&s_cfg, "GamepadMap", p ? "ControlsP2" : "Controls", v);
}

static void PadGet(int p, int b, char *out, size_t cap)
{
    char l[12][24];
    PadList(p, l);
    snprintf(out, cap, "%s", l[kPadSlot[b]][0] ? l[kPadSlot[b]] : "None");
}

/* Binding a key or button another button of the same player already has
 * swaps the two, so no button is left on a key twice by accident. */
static void Bind(int p, int b, bool pad, const char *v)
{
    char old[32], other[32];
    if (pad) PadGet(p, b, old, sizeof old); else KeyGet(p, b, old, sizeof old);
    bool none = !SDL_strcasecmp(v, "None");
    if (pad) {
        char l[12][24];
        PadList(p, l);
        for (int j = 0; j < 12 && !none; ++j)
            if (j != b && !SDL_strcasecmp(l[kPadSlot[j]], v)) snprintf(l[kPadSlot[j]], 24, "%s", SDL_strcasecmp(old, "None") ? old : "");
        snprintf(l[kPadSlot[b]], 24, "%s", none ? "" : v);
        PadListSave(p, l);
        return;
    }
    for (int j = 0; j < 12 && !none; ++j) {
        KeyGet(p, j, other, sizeof other);
        if (j != b && !SDL_strcasecmp(other, v)) KeySet(p, j, old);
    }
    KeySet(p, b, v);
}

static void ControlsReset(int p)
{
    for (int b = 0; b < 12; ++b) KeySet(p, b, kKeyDefault[b]);
    char l[12][24];
    for (int i = 0; i < 12; ++i) snprintf(l[i], 24, "%s", kPadDefault[i]);
    PadListSave(p, l);
}

static int DeadzonePct(void)
{
    char v[32];
    IniGet(&s_cfg, "GamepadMap", "GamepadDeadzone", v, sizeof v);
    return v[0] ? (atoi(v) * 100 + 16383) / 32767 : 10;
}

static void SetDeadzone(int pct)
{
    char v[16];
    snprintf(v, sizeof v, "%d", (pct * 32767 + 50) / 100);
    IniSet(&s_cfg, "GamepadMap", "GamepadDeadzone", v);
}

static void ControlsLoad(void)
{
    KeysEnsure();
    char v[64];
    for (int p = 0; p < 2; ++p) {
        char k[16];
        if (!IniFind(&s_cfg, "GamepadMap", p ? "ControlsP2" : "Controls", &(size_t){0})) {
            char l[12][24];
            for (int i = 0; i < 12; ++i) snprintf(l[i], 24, "%s", kPadDefault[i]);
            PadListSave(p, l);
        }
        Seat *s = &s_seat[p];
        snprintf(k, sizeof k, "SourceP%d", p + 1);
        IniGet(&s_cfg, "Controller", k, v, sizeof v);
        int src = v[0] ? atoi(v) : (p == 0 ? 1 : 0);
        snprintf(k, sizeof k, "EnableGamepad%d", p + 1);
        IniGet(&s_cfg, "GamepadMap", k, v, sizeof v);
        bool en = !v[0] || !SDL_strcasecmp(v, "true") || !strcmp(v, "1");
        snprintf(k, sizeof k, "GuidP%d", p + 1);
        IniGet(&s_cfg, "Controller", k, s->guid, sizeof s->guid);
        s->inst = 0;
        s->src = src == 2 ? (s->guid[0] ? kSrcPad : kSrcAnyPad) : src == 1 ? (en ? kSrcKeysPad : kSrcKeys) : (en ? kSrcAnyPad : kSrcNone);
    }
    RefreshPads();
}

static const char *PadShow(const char *v)
{
    static const char *map[][2] = {{"DpadUp", "D-UP"}, {"DpadDown", "D-DOWN"}, {"DpadLeft", "D-LEFT"}, {"DpadRight", "D-RIGHT"},
                                   {"Lb", "LB"}, {"Rb", "RB"}, {"L1", "LB"}, {"R1", "RB"}, {"L2", "LT"}, {"R2", "RT"},
                                   {"L3", "L STICK"}, {"R3", "R STICK"}, {"Back", "BACK"}, {"Start", "START"}, {"Guide", "GUIDE"}};
    for (size_t i = 0; i < SDL_arraysize(map); ++i) if (!SDL_strcasecmp(v, map[i][0])) return map[i][1];
    static char b[24];
    snprintf(b, sizeof b, "%.7s", v);
    for (char *c = b; *c; ++c) *c = (char)SDL_toupper(*c);
    return !SDL_strcasecmp(b, "NONE") || !b[0] ? "-" : b;
}

static const char *KeyShow(const char *v)
{
    static const char *map[][2] = {{"Right Shift", "RSHIFT"}, {"Left Shift", "LSHIFT"}, {"Return", "ENTER"},
                                   {"Right Ctrl", "RCTRL"}, {"Left Ctrl", "LCTRL"}, {"Right Alt", "RALT"}, {"Left Alt", "LALT"},
                                   {"Backspace", "BKSP"}, {"Keypad Enter", "KPENTER"}, {"Space", "SPACE"}};
    for (size_t i = 0; i < SDL_arraysize(map); ++i) if (!SDL_strcasecmp(v, map[i][0])) return map[i][1];
    static char b[24];
    if (!SDL_strncasecmp(v, "Keypad ", 7)) snprintf(b, sizeof b, "KP%.5s", v + 7);
    else snprintf(b, sizeof b, "%.7s", v);
    for (char *c = b; *c; ++c) *c = (char)SDL_toupper(*c);
    return !SDL_strcasecmp(b, "NONE") || !b[0] ? "-" : b;
}

static const char *SdlPadName(int button)
{
    switch (button) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return "A";
    case SDL_GAMEPAD_BUTTON_EAST: return "B";
    case SDL_GAMEPAD_BUTTON_WEST: return "X";
    case SDL_GAMEPAD_BUTTON_NORTH: return "Y";
    case SDL_GAMEPAD_BUTTON_BACK: return "Back";
    case SDL_GAMEPAD_BUTTON_GUIDE: return "Guide";
    case SDL_GAMEPAD_BUTTON_START: return "Start";
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return "L3";
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return "R3";
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return "Lb";
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "Rb";
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return "DpadUp";
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "DpadDown";
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "DpadLeft";
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "DpadRight";
    default: return NULL;
    }
}

/* ---- a controller's saved profile, in the classic launcher's format ---- */
enum { kProfSave, kProfRename, kProfDelete };
static int s_prof_act;                 /* which of SAVE / RENAME / DELETE the row shows */
static int s_renaming;                 /* typing a controller name */
static char s_rename[32];

static const Pad *SeatPad(int p)
{
    return s_seat[p].src == kSrcPad ? PadById(s_seat[p].inst) : NULL;
}

static void ProfileSave(int p)
{
    const Pad *d = SeatPad(p);
    if (!d) return;
    char sec[64], v[600], nm[48];
    snprintf(sec, sizeof sec, "Controller.%s", d->guid);
    IniGet(&s_cfg, "GamepadMap", p ? "ControlsP2" : "Controls", v, sizeof v);
    IniSet(&s_cfg, sec, "Controls", v);
    snprintf(v, sizeof v, "%d", DeadzonePct());
    IniSet(&s_cfg, sec, "Deadzone", v);
    IniGet(&s_cfg, sec, "Name", nm, sizeof nm);
    if (!nm[0]) IniSet(&s_cfg, sec, "Name", d->name);
}

static void ProfileRename(int p, const char *name)
{
    const Pad *d = SeatPad(p);
    if (!d || !name[0]) return;
    char sec[64];
    snprintf(sec, sizeof sec, "Controller.%s", d->guid);
    IniSet(&s_cfg, sec, "Name", name);
    IniSet(&s_cfg, sec, "NameCustom", "1");
    RefreshPads();
}

static void ProfileDelete(int p)
{
    const Pad *d = SeatPad(p);
    if (!d) return;
    char sec[64];
    snprintf(sec, sizeof sec, "Controller.%s", d->guid);
    if (!IniFind(&s_cfg, sec, "Controls", &(size_t){0})) return;   /* nothing saved */
    IniSet(&s_cfg, sec, "Controls", "");
    IniSet(&s_cfg, sec, "Name", "");
    IniSet(&s_cfg, sec, "NameCustom", "0");
    IniSet(&s_cfg, sec, "Deadzone", "");
    RefreshPads();
}

static bool ProfileExists(int p)
{
    const Pad *d = SeatPad(p);
    if (!d) return false;
    char sec[64], v[64];
    snprintf(sec, sizeof sec, "Controller.%s", d->guid);
    IniGet(&s_cfg, sec, "Controls", v, sizeof v);
    return v[0] != 0;
}

/* ---- hotkeys: config.ini [KeyMap], the game's own keyboard shortcuts ---- */
static const struct { const char *key, *label, *def; } kHot[14] = {
    {"Fullscreen", "FULLSCREEN", "Alt+Return"}, {"Reset", "RESET", "Ctrl+r"},
    {"Pause", "PAUSE", "Shift+p"}, {"PauseDimmed", "PAUSE DIM", "p"},
    {"Turbo", "FAST-FWD", "Tab"}, {"WindowBigger", "BIGGER", "Ctrl+Up"},
    {"WindowSmaller", "SMALLER", "Ctrl+Down"}, {"VolumeUp", "VOLUME UP", "Keypad +"},
    {"VolumeDown", "VOLUME DN", "Keypad -"}, {"DisplayPerf", "FPS", "f"},
    {"ToggleRenderer", "RENDERER", "r"}, {"Rewind", "REWIND", "F12"},
    {"SaveStateMenu", "SAVE STATES", "F11"}, {"OpenLauncher", "LAUNCHER", "Ctrl+L"},
};
static int s_hot_row, s_hot_col, s_hcap = -1;

static void HotGet(int i, char *out, size_t cap)
{
    size_t n = 0;
    if (IniFind(&s_cfg, "KeyMap", kHot[i].key, &n)) IniGet(&s_cfg, "KeyMap", kHot[i].key, out, cap);
    else snprintf(out, cap, "%s", kHot[i].def);
}

static void HotSet(int i, const char *v)
{
    char old[64], other[64];
    HotGet(i, old, sizeof old);
    for (int j = 0; j < 14 && v[0]; ++j) {   /* a taken shortcut swaps */
        HotGet(j, other, sizeof other);
        if (j != i && !SDL_strcasecmp(other, v)) IniSet(&s_cfg, "KeyMap", kHot[j].key, old);
    }
    IniSet(&s_cfg, "KeyMap", kHot[i].key, v);
}

static const char *HotShow(const char *v)
{
    static char b[32];
    char t[64] = "";
    const char *p = v;
    while (*p) {                                  /* Ctrl+Keypad + -> CTRL+KP + */
        if (!SDL_strncasecmp(p, "Keypad ", 7)) { strcat(t, "KP "); p += 7; continue; }
        if (!SDL_strncasecmp(p, "Return", 6)) { strcat(t, "ENTER"); p += 6; continue; }
        size_t k = strlen(t);
        if (k + 1 < sizeof t) { t[k] = (char)SDL_toupper(*p); t[k + 1] = 0; }
        ++p;
    }
    snprintf(b, sizeof b, "%.10s", t[0] ? t : "-");
    return b;
}

/* ---- extras: the game's own hack rows (sciv_patches.c) ---- */
static RecompLauncherCGameInfo s_gi;
static const RecompLauncherHostExtra *s_x;
static int s_nx;
static int s_xpage = -1;   /* the extra whose page is open, or -1 for the list */
static int s_mpage = -1;   /* MODS: the mod whose page is open, or -1 for the list */
static int s_mtop;         /* MODS: the first row shown when there are more than fit */

static int XSubs(const RecompLauncherHostExtra *x) { return x->sub_count ? x->sub_count() : 0; }
static int XRows(const RecompLauncherHostExtra *x) { return 2 + XSubs(x) + (x->link_url ? 1 : 0); }

/* ---- "check now": the same GitHub query the game makes on start ---- */
static SDL_AtomicInt s_chk_state;   /* 0 idle, 1 checking, 2 done */
static int s_chk_ok;
static char s_latest[32];

static int VerVal(const char *v)
{
    if (*v == 'v' || *v == 'V') ++v;
    int a = 0, b = 0, c = 0;
    if (sscanf(v, "%d.%d.%d", &a, &b, &c) < 2) return 0;
    return a * 10000 + b * 100 + c;
}

static int SDLCALL CheckThread(void *ud)
{
    (void)ud;
    char tmp[MAX_PATH], out[MAX_PATH + 32], cmd[1024];
    GetTempPathA(MAX_PATH, tmp);
    snprintf(out, sizeof out, "%ssnesmenu_latest_%lu.json", tmp, GetCurrentProcessId());
    DeleteFileA(out);
    snprintf(cmd, sizeof cmd, "curl.exe -s -L -m 15 -H \"User-Agent: SNESRecomp-menu\" -o \"%s\" "
             "https://api.github.com/repos/%s/releases/latest", out, g_game.repo);
    STARTUPINFOA si = {sizeof si};
    PROCESS_INFORMATION pi;
    int ok = 0;
    if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 20000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        size_t n = 0;
        char *j = (char *)SDL_LoadFile(out, &n);
        const char *t = j ? strstr(j, "\"tag_name\"") : NULL;
        if (t && (t = strchr(t + 10, ':')) && (t = strchr(t, '"'))) {
            int k = 0;
            for (++t; *t && *t != '"' && k < (int)sizeof s_latest - 1; ++t) s_latest[k++] = *t;
            s_latest[k] = 0;
            ok = VerVal(s_latest) != 0;
        }
        SDL_free(j);
        DeleteFileA(out);
    }
    s_chk_ok = ok;
    SDL_SetAtomicInt(&s_chk_state, 2);
    return 0;
}

/* ---- file and folder dialogs (answered on another thread) ---- */
enum { kPickRom = 100, kPickGameRom, kPickShader, kPickSave, kPickMod };
static SDL_Mutex *s_pick_mx;
static char s_pick_path[1200];
static int s_pick_for = -1;

static void SDLCALL PickDone(void *ud, const char *const *list, int filter)
{
    (void)filter;
    if (!list || !list[0]) return;
    SDL_LockMutex(s_pick_mx);
    snprintf(s_pick_path, sizeof s_pick_path, "%s", list[0]);
    s_pick_for = (int)(intptr_t)ud;
    SDL_UnlockMutex(s_pick_mx);
}

static void OpenPicker(int who, bool folder, const char *const *patterns, int npat, const char *desc)
{
    if (s_test) {
        const char *p = SDL_getenv("SNESMENU_PICK");
        if (p) { const char *l[2] = {p, NULL}; PickDone((void *)(intptr_t)who, l, 0); }
        return;
    }
    if (folder) { SDL_ShowOpenFolderDialog(PickDone, (void *)(intptr_t)who, s_win, NULL, false); return; }
    static char pat[128];
    static SDL_DialogFileFilter f[1];
    pat[0] = 0;
    for (int i = 0; i < npat; ++i) {
        const char *e = strrchr(patterns[i], '.');
        if (pat[0]) strcat(pat, ";");
        strcat(pat, e ? e + 1 : patterns[i]);
    }
    f[0].name = desc ? desc : "Files";
    f[0].pattern = pat;
    SDL_ShowOpenFileDialog(PickDone, (void *)(intptr_t)who, s_win, f, 1, NULL, false);
}

/* ---- first-time setup: the ROM, then the pack's own --prepare ---- */
static char s_rom[1200], s_rom_msg[160];
static char s_game_id[96], s_rom_sha[96];
static char s_rom_arg[1200];   /* --rom from RecompLauncher: the ROM it keeps for this game */
static int s_rom_ok;
static uint32_t s_rom_expect;
static SDL_Mutex *s_prep_mx;
static float s_prep_frac;
static char s_prep_step[128];
static char s_prep_log[4][128];
static int s_prep_code;
static SDL_AtomicInt s_prep_state;   /* 0 idle, 1 running, 2 ready, 3 failed */

static void LoadRomIdentity(void)
{
    /* the pack ships rom_identity.txt; a plain game folder does not, so the
     * USA ROM's CRC32 is the default (a wrong file must never reach rom.cfg) */
    s_rom_expect = g_game.crc;
    char p[1200];
    snprintf(p, sizeof p, "%srom_identity.txt", s_base);
    size_t n = 0;
    char *t = (char *)SDL_LoadFile(p, &n);
    if (!t) return;
    const char *k = strstr(t, "expected_crc32");
    if (k && (k = strchr(k, '='))) s_rom_expect = (uint32_t)strtoul(k + 1, NULL, 16);
    /* what a mod's [[target]] names, for the MODS section */
    static const char *const keys[2] = {"expected_sha256", "game_id"};
    char *outs[2] = {s_rom_sha, s_game_id};
    for (int i = 0; i < 2; ++i) {
        const char *v = strstr(t, keys[i]);
        if (!v || !(v = strchr(v, '='))) continue;
        for (++v; *v == ' ' || *v == '"'; ++v) {}
        int n = 0;
        while (v[n] && v[n] != '"' && v[n] != '\r' && v[n] != '\n' && v[n] != ' ' && n < 79) { outs[i][n] = v[n]; ++n; }
        outs[i][n] = 0;
    }
    SDL_free(t);
}

static void RomPicked(const char *path)
{
    snprintf(s_rom, sizeof s_rom, "%s", path);
    size_t n = 0;
    uint8_t *d = (uint8_t *)SDL_LoadFile(path, &n);
    if (!d) { s_rom_ok = 0; snprintf(s_rom_msg, sizeof s_rom_msg, "THIS FILE CANNOT BE READ."); return; }
    size_t off = (n % 1024 == 512) ? 512 : 0;   /* copier header */
    uint32_t crc = crc32_compute(d + off, n - off);
    SDL_free(d);
    s_rom_ok = !s_rom_expect || crc == s_rom_expect;
    if (s_rom_ok) snprintf(s_rom_msg, sizeof s_rom_msg, "RECOGNIZED: %s (USA)", g_game.name);
    else snprintf(s_rom_msg, sizeof s_rom_msg, "NOT THE USA ROM (CRC32 %08X, NEEDS %08X)", crc, s_rom_expect);
}

static void PrepLine(char *line)
{
    char clean[256];
    Ascii(line, clean, sizeof clean);
    SDL_LockMutex(s_prep_mx);
    if (!strncmp(clean, "progress ", 9)) {
        char *end = NULL;
        float f = strtof(clean + 9, &end);
        while (end && *end == ' ') ++end;
        s_prep_frac = f;
        snprintf(s_prep_step, sizeof s_prep_step, "%s", end ? end : "");
    } else if (clean[0]) {
        memmove(s_prep_log[0], s_prep_log[1], sizeof s_prep_log[0] * 3);
        snprintf(s_prep_log[3], sizeof s_prep_log[3], "%s", clean);
    }
    SDL_UnlockMutex(s_prep_mx);
}

static int SDLCALL PrepThread(void *ud)
{
    (void)ud;
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    HANDLE rd, wr;
    int code = -1;
    if (CreatePipe(&rd, &wr, &sa, 0)) {
        SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
        STARTUPINFOA si = {sizeof si};
        si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        si.hStdOutput = wr;
        si.hStdError = wr;
        PROCESS_INFORMATION pi;
        char cmd[2600];
        snprintf(cmd, sizeof cmd, "\"%s\" --prepare --rom \"%s\"", s_setup_exe, s_rom);
        if (CreateProcessA(s_setup_exe, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, s_base, &si, &pi)) {
            CloseHandle(wr);
            wr = NULL;
            char buf[4096], line[512];
            int ll = 0;
            DWORD got;
            while (ReadFile(rd, buf, sizeof buf, &got, NULL) && got) {
                for (DWORD i = 0; i < got; ++i) {
                    char c = buf[i];
                    if (c == '\n' || c == '\r') { if (ll) { line[ll] = 0; PrepLine(line); ll = 0; } }
                    else if (ll < (int)sizeof line - 1) line[ll++] = c;
                }
            }
            if (ll) { line[ll] = 0; PrepLine(line); }
            WaitForSingleObject(pi.hProcess, INFINITE);
            DWORD ec = 1;
            GetExitCodeProcess(pi.hProcess, &ec);
            code = (int)ec;
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
        if (wr) CloseHandle(wr);
        CloseHandle(rd);
    }
    char exe[1300];
    snprintf(exe, sizeof exe, "%sbuild\\%s", s_base, g_game.exe);
    s_prep_code = code;
    if (code == 0) {     /* newer than the setup program = built from this pack, even if nothing had to compile */
        HANDLE h = CreateFileA(exe, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (h != INVALID_HANDLE_VALUE) {
            FILETIME now;
            GetSystemTimeAsFileTime(&now);
            SetFileTime(h, NULL, NULL, &now);
            CloseHandle(h);
        }
    }
    SDL_SetAtomicInt(&s_prep_state, code == 0 && Exists(exe) ? 2 : 3);
    return 0;
}

/* -------------------------------------------------------------- sound ---- */
static void Blip(float f0, float f1, int ms)
{
    if (!s_audio) return;
    int n = 32000 * ms / 1000;
    float *buf = (float *)SDL_malloc(sizeof(float) * n);
    float ph = 0;
    for (int i = 0; i < n; ++i) {
        float t = (float)i / n, f = t < 0.5f ? f0 : f1;
        ph += f / 32000.0f;
        float env = (1.0f - t) * 0.12f;
        buf[i] = (fmodf(ph, 1.0f) < 0.5f ? env : -env);
    }
    SDL_PutAudioStreamData(s_audio, buf, n * (int)sizeof(float));
    SDL_free(buf);
}
#define SND_MOVE() Blip(1320, 1320, 25)
#define SND_OK() Blip(990, 1480, 90)
#define SND_BACK() Blip(660, 440, 80)
#define SND_CHANGE() Blip(1100, 1650, 45)

/* ------------------------------------------------------------ drawing ---- */
static void Fill(float x, float y, float w, float h, Col c, Uint8 a)
{
    SDL_SetRenderDrawColor(s_ren, c.r, c.g, c.b, a);
    SDL_FRect r = {x, y, w, h};
    SDL_RenderFillRect(s_ren, &r);
}

static void Text(const char *s, float x, float y, int sc, Col c)
{
    SDL_SetTextureColorMod(s_font, c.r, c.g, c.b);
    for (; *s; ++s, x += 8 * sc) {
        unsigned char ch = (unsigned char)*s;
        if (ch < 32 || ch > 126) ch = '?';
        SDL_FRect src = {(float)(ch - 32) * 8, 0, 8, 8}, dst = {x, y, 8.0f * sc, 8.0f * sc};
        SDL_RenderTexture(s_ren, s_font, &src, &dst);
    }
}

static void TextS(const char *s, float x, float y, int sc, Col c)
{
    Text(s, x + sc, y + sc, sc, kShadow);
    Text(s, x, y, sc, c);
}

static float TextW(const char *s, int sc) { return (float)strlen(s) * 8 * sc; }

/* Text cut to `cols` characters with "..." */
static void TextFit(const char *s, float x, float y, int sc, Col c, int cols)
{
    char b[128];
    if ((int)strlen(s) <= cols) { Text(s, x, y, sc, c); return; }
    snprintf(b, sizeof b, "%.*s...", cols - 3, s);
    Text(b, x, y, sc, c);
}

/* Word-wraps s to `cols` characters a line, at most max_lines; returns lines drawn. */
static int Wrap(const char *in, float x, float y, int cols, int sc, Col c, float lh, int max_lines)
{
    char buf[1200], line[128];
    Ascii(in, buf, sizeof buf);
    const char *s = buf;
    int lines = 0;
    while (*s && lines < max_lines) {
        while (*s == ' ') ++s;
        int len = (int)strlen(s), cut = len;
        if (len > cols) {
            cut = cols;
            while (cut > 0 && s[cut] != ' ') --cut;
            if (cut == 0) cut = cols;
        }
        memcpy(line, s, cut);
        line[cut] = 0;
        if (lines == max_lines - 1 && s[cut] && cut + 3 <= cols) strcat(line, "...");
        Text(line, x, y + lines * lh, sc, c);
        ++lines;
        s += cut;
    }
    return lines;
}

static void Cursor(float x, float y, Col c)
{
    for (int i = 0; i < 4; ++i) Fill(x + i * 4, y + i * 4, 4, 32 - i * 8, c, 255);
}

static void Window(float x, float y, float w, float h)
{
    Fill(x, y, w, h, (Col){232, 232, 240}, 255);
    Fill(x + 4, y + 4, w - 8, h - 8, (Col){40, 48, 112}, 255);
    Fill(x + 8, y + 8, w - 16, h - 16, (Col){12, 24, 80}, 235);
    Fill(x + 12, y + 12, w - 24, 4, (Col){22, 36, 106}, 255);
    Col s = {120, 136, 200};
    Fill(x, y, 8, 8, s, 255); Fill(x + w - 8, y, 8, 8, s, 255);
    Fill(x, y + h - 8, 8, 8, s, 255); Fill(x + w - 8, y + h - 8, 8, 8, s, 255);
}

/* A check mark in a green block. */
static void Check(float x, float y)
{
    Fill(x, y, 24, 24, kGreen, 255);
    Col d = {12, 24, 80};
    static const int pts[7][2] = {{3, 11}, {6, 14}, {9, 17}, {12, 14}, {15, 11}, {18, 8}, {18, 5}};
    for (int i = 0; i < 7; ++i) Fill(x + pts[i][0], y + pts[i][1] - 2, 4, 4, d, 255);
}

/* ------------------------------------------------------------- mouse --- */
/* Each frame the drawing code lists what can be clicked; the mouse is then
 * matched against the last frame's list (the newest entry wins, so arrows
 * drawn over a row take the click). */
enum { kUp, kDown, kLeft, kRight, kOk, kBack, kPrev, kNext, kPlay, kSelect };
enum { kHitTitle, kHitSetup, kHitSection, kHitRow, kHitArrow, kHitCRow, kHitCArrow, kHitCell, kHitHot, kHitKey, kHitWho };
typedef struct { float x, y, w, h; int kind, a, b; } HitR;
static HitR s_hits[160], s_hits_prev[160];
static int s_nhit, s_nhit_prev;
static void Hit(float x, float y, float w, float h, int kind, int a, int b)
{
    if (s_nhit < (int)SDL_arraysize(s_hits)) s_hits[s_nhit++] = (HitR){x, y, w, h, kind, a, b};
}

/* ----------------------------------------------------- Mode 7 backdrop --- */
static Uint32 s_pix[BGW * BGH];
static float s_angle, s_angle_target, s_drive;

static void DrawBackdrop(Uint64 frame)
{
    static const Uint32 sky[9] = {0x06061a, 0x0c0c2c, 0x141440, 0x1c1c54, 0x282468, 0x38307c, 0x4c3a8e, 0x6444a0, 0x7c50ac};
    const int horizon = 72;
    for (int y = 0; y < horizon; ++y)
        for (int x = 0; x < BGW; ++x) s_pix[y * BGW + x] = 0xff000000u | sky[y / 8];
    for (int i = 0; i < 48; ++i) {
        int x = (i * 73 + 11) % BGW, y = (i * 37 + 5) % (horizon - 10);
        if (((frame / 8) + i * 7) % 23 == 0) continue;
        s_pix[y * BGW + x] = (i % 3) ? 0xff8890c8u : 0xfff8f0c0u;
    }
    float cs = cosf(s_angle), sn = sinf(s_angle);
    for (int y = horizon; y < BGH; ++y) {
        float z = 2600.0f / (y - horizon + 3), f = SDL_min(1.0f, (y - horizon) / 70.0f);
        const Col fl = g_game.floor;   /* each game's own floor color, lit toward the viewer */
        float lit = (48 + 56 * f) / 104.0f;
        Uint8 ar = (Uint8)(fl.r * lit), ag = (Uint8)(fl.g * lit), ab = (Uint8)(fl.b * lit);
        Uint8 br = (Uint8)(ar * 0.42f), bg = (Uint8)(ag * 0.42f), bb = (Uint8)(ab * 0.42f);
        float fog = SDL_max(0.0f, 1.0f - (y - horizon) / 28.0f);
        fog = fog * fog;
        for (int x = 0; x < BGW; ++x) {
            float u = (x - BGW / 2) * z / BGW;
            float wx = u * cs - z * sn, wz = u * sn + z * cs + s_drive;
            int c = ((int)floorf(wx / 14) + (int)floorf(wz / 14)) & 1;
            Uint32 r = c ? ar : br, g = c ? ag : bg, b = c ? ab : bb;
            if (fog > 0) {          /* haze at the horizon, like SNES color math */
                r = (Uint32)(r + (0x7c - (int)r) * fog); g = (Uint32)(g + (0x50 - (int)g) * fog); b = (Uint32)(b + (0xac - (int)b) * fog);
            }
            s_pix[y * BGW + x] = 0xff000000u | (r << 16 | g << 8 | b);
        }
    }
    SDL_UpdateTexture(s_bg, NULL, s_pix, BGW * 4);
    SDL_RenderTexture(s_ren, s_bg, NULL, NULL);
}

/* ------------------------------------------------------------- state ---- */
enum { kScrTitle, kScrMenu, kScrSetup, kScrWho };
static int s_screen, s_who_step, s_who_from, s_defaults_armed;
static int s_title_row;     /* 0 start game, 1 options */
static int s_setup_row;     /* 0 choose ROM, 1 build */
static int s_row, s_focus_right;
static int s_ctrl_player;
static float s_fade = 1.0f;
static int s_quit, s_direct;
/* Ctrl+L in the game: it keeps that moment in saves/menu_resume.sav, exits with
 * 42 and we open OPTIONS; START GAME then continues from there. */
enum { kExitToMenu = 42, kExitUpdating = 43 };   /* 43: the game handed over to its updater, which replaces this menu too */
static int s_paused;
static char s_status[160];
static int s_status_timer;

static void Toast(const char *msg) { snprintf(s_status, sizeof s_status, "%s", msg); s_status_timer = 240; }

static void SetSection(int s)
{
    s_section = (s + s_nsec) % s_nsec;
    s_row = 0;
    s_xpage = -1;
    s_mpage = -1;
    s_mtop = 0;
    s_angle_target = s_section * 0.35f;
}

static void RunGame(bool classic);
static void LaunchGame(void) { RunGame(false); }

static void RunGame(bool classic)
{
    char rom[1024] = "", cmd[2400], exe[1300], path[1300];
    snprintf(exe, sizeof exe, "%s%s", s_gamedir, g_game.exe);
    snprintf(path, sizeof path, "%srom.cfg", s_gamedir);
    size_t n = 0;
    char *t = (char *)SDL_LoadFile(path, &n);
    if (t) {
        size_t i = 0;
        while (i < n && t[i] != '\r' && t[i] != '\n' && i < sizeof rom - 1) { rom[i] = t[i]; ++i; }
        rom[i] = 0;
        SDL_free(t);
    }
    if (s_rom_arg[0] && Exists(s_rom_arg)) snprintf(rom, sizeof rom, "%s", s_rom_arg);
    if ((!rom[0] || !Exists(rom)) && s_rom_ok && s_rom[0]) {   /* the first start: only the setup knows the ROM so far */
        char line[1300];
        snprintf(rom, sizeof rom, "%s", s_rom);
        snprintf(line, sizeof line, "%s\r\n", s_rom);
        if (!s_test) SDL_SaveFile(path, line, strlen(line));
    }
    char resume[1300] = "";
    snprintf(path, sizeof path, "%ssaves/menu_resume.sav", s_gamedir);
    if (!classic && s_paused && Exists(path)) snprintf(resume, sizeof resume, " --resume-state \"%s\"", path);
    s_paused = 0;
    if (classic) snprintf(cmd, sizeof cmd, "\"%s\" --launcher", exe);
    else snprintf(cmd, sizeof cmd, "\"%s\" --no-launcher%s%s%s%s", exe, resume, rom[0] ? " --rom \"" : "", rom, rom[0] ? "\"" : "");
    if (s_test) {
        char out[1100];
        snprintf(out, sizeof out, "%s\\launch.txt", SDL_getenv("SNESMENU_SHOTDIR"));
        SDL_SaveFile(out, cmd, strlen(cmd));
        return;
    }
    STARTUPINFOA si = {sizeof si};
    PROCESS_INFORMATION pi;
    /* The game looked for an update before it opened this menu; asking again on
     * every START GAME would nag. A newer version found by CHECK NOW is the
     * exception: then the game offers it. */
    bool offer = SDL_GetAtomicInt(&s_chk_state) == 2 && s_chk_ok && VerVal(s_latest) > VerVal(s_version);
    if (offer) _putenv_s("SNESRECOMP_UPDATE_CHECKED", "");
    _putenv_s("SNESRECOMP_SETUP_HANDOFF", "");
    _putenv_s("SNESRECOMP_MENU", classic ? "" : "1");   /* Ctrl+L comes back here; the classic keeps its own */
    if (!CreateProcessA(exe, cmd, NULL, NULL, FALSE, 0, NULL, s_gamedir, &si, &pi)) {
        char m[96];
        snprintf(m, sizeof m, "COULD NOT START THE GAME (ERROR %lu)", GetLastError());
        Toast(m);
        return;
    }
    SDL_HideWindow(s_win);
    while (WaitForSingleObject(pi.hProcess, 50) == WAIT_TIMEOUT) SDL_PumpEvents();
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    if (code == kExitUpdating) { s_quit = 1; return; }
    if (code == kExitToMenu) {
        s_paused = 1;
        s_screen = kScrMenu;
        s_focus_right = 0;
        SetSection(s_section);
        Toast("GAME PAUSED. START GAME GOES BACK TO IT.");
    }
    if (s_direct && !s_paused) return;
    SDL_ShowWindow(s_win);
    SDL_RaiseWindow(s_win);
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    s_fade = 1.0f;
    LoadAllSettings();     /* the game or the classic launcher may have changed them */
}

/* START GAME with a controller plugged in asks who plays with what, the way a
 * console asks for a button press: each player presses A or START on the
 * controller they will hold, or ENTER on the keyboard. */
static void RequestPlay(void)
{
    RefreshPads();
    if (s_npads > 0 && kSystem[2].cur) {
        s_who_from = s_screen;
        s_screen = kScrWho;
        s_who_step = 0;
        s_cap = -1;
        return;
    }
    LaunchGame();
}

static void WhoBack(void)
{
    SND_BACK();
    if (s_who_step > 0) { s_who_step = 0; return; }
    s_screen = s_who_from;
}

/* pad: the controller pressed, or NULL for the keyboard */
static void WhoPick(const Pad *pad)
{
    if (s_who_step == 1) {
        const Seat *o = &s_seat[0];
        bool same = pad ? (o->src == kSrcPad && o->inst == pad->id) : SrcKeys(o->src);
        if (same) { Toast(pad ? "PLAYER 1 HAS THAT CONTROLLER." : "PLAYER 1 IS ON THE KEYBOARD."); SND_BACK(); return; }
    }
    int p = s_who_step;
    if (pad) SeatSetPad(p, pad);
    else { s_seat[p].src = kSrcKeys; s_seat[p].inst = 0; s_seat[p].guid[0] = 0; SeatSave(p); }
    SND_OK();
    if (s_who_step == 0 && Players() == 2) { s_who_step = 1; return; }
    s_screen = s_who_from;
    LaunchGame();
}

/* ---- SAVES: the battery save, as the classic launcher's Saves panel ---- */
static void SavePath(char *out, size_t cap, const char *ext)
{
    snprintf(out, cap, "%s%s%s", s_gamedir, g_game.sram ? g_game.sram : "", ext);
    for (char *c = out; *c; ++c) if (*c == '/') *c = '\\';
}

static bool SaveExists(void) { char p[1300]; SavePath(p, sizeof p, ""); return Exists(p); }

static void SaveDelete(void)
{
    char p[1300], b[1300];
    SavePath(p, sizeof p, "");
    SavePath(b, sizeof b, ".bak");
    if (!s_test || SDL_getenv("SNESMENU_SAVE")) { CopyFileA(p, b, FALSE); DeleteFileA(p); }
    Toast("THE SAVE IS GONE. A COPY IS IN THE SAVES FOLDER AS .BAK.");
}

static void SaveImport(const char *src)
{
    char p[1300], b[1300], dir[1300];
    SavePath(p, sizeof p, "");
    SavePath(b, sizeof b, ".bak");
    snprintf(dir, sizeof dir, "%ssaves", s_gamedir);
    size_t n = 0;
    void *d = SDL_LoadFile(src, &n);
    if (!d || n == 0 || n > 0x40000) { SDL_free(d); Toast("THAT FILE IS NOT A SAVE THIS GAME CAN USE."); return; }
    if (!s_test || SDL_getenv("SNESMENU_SAVE")) {
        CreateDirectoryA(dir, NULL);
        if (Exists(p)) CopyFileA(p, b, FALSE);
        SDL_SaveFile(p, d, n);
    }
    SDL_free(d);
    Toast("SAVE IMPORTED. THE OLD ONE IS KEPT AS .BAK.");
}

static void SaveLabel(char *out, size_t cap)
{
    char p[1300];
    SavePath(p, sizeof p, "");
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!GetFileAttributesExA(p, GetFileExInfoStandard, &fa)) { snprintf(out, cap, "NO SAVE YET"); return; }
    FILETIME lt;
    SYSTEMTIME st;
    FileTimeToLocalFileTime(&fa.ftLastWriteTime, &lt);
    FileTimeToSystemTime(&lt, &st);
    snprintf(out, cap, "SAVED %04d-%02d-%02d %02d:%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);
}

static void RestoreDefaults(void)
{
    for (int s = 0; s < kSections; ++s) {
        int n;
        Opt *o = SectionOpts(s, &n);
        /* cheats are not settings, and the update check is the player's own
         * choice: an OFF stays OFF (the game's updater keeps update.ini too) */
        if (s == kAssistS || s == kUpdatesS) continue;
        for (int i = 0; i < n; ++i) if (o[i].kind != kAction && o[i].kind != kLocked && o[i].cur != o[i].def) { o[i].cur = o[i].def; SaveOpt(&o[i]); }
    }
    for (int p = 0; p < 2; ++p) {
        ControlsReset(p);
        s_seat[p].src = p ? kSrcNone : kSrcKeysPad;
        s_seat[p].inst = 0;
        s_seat[p].guid[0] = 0;
        SeatSave(p);
    }
    SetDeadzone(10);
    Toast("SETTINGS ARE BACK TO THE DEFAULTS.");
}


static void ActSetup(int a)
{
    int st = SDL_GetAtomicInt(&s_prep_state);
    if (st == 1) return;                               /* building: wait */
    if (st == 2) { if (a == kOk || a == kPlay) { s_screen = kScrTitle; SND_OK(); } return; }
    if (st == 3 && a == kPlay) {                       /* the classic wizard can take the build tools from a zip */
        char cmd[1300];
        STARTUPINFOA si = {sizeof si};
        PROCESS_INFORMATION pi;
        snprintf(cmd, sizeof cmd, "\"%s\" --launcher", s_setup_exe);
        _putenv_s("SNESRECOMP_CLASSIC", "1");    /* this one time the old wizard, not this menu */
        if (!s_test && CreateProcessA(s_setup_exe, cmd, NULL, NULL, FALSE, 0, NULL, s_base, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            s_quit = 1;
        }
        return;
    }
    if (a == kUp || a == kDown) { s_setup_row ^= 1; SND_MOVE(); return; }
    if (a == kBack) { s_quit = 1; return; }
    if (a != kOk) return;
    if (s_setup_row == 0) {
        static const char *const pats[] = {"*.sfc", "*.smc"};
        OpenPicker(kPickRom, false, pats, 2, "SNES ROM (.sfc, .smc)");
        SND_OK();
    } else if (s_rom_ok && s_rom[0]) {
        s_prep_frac = 0;
        snprintf(s_prep_step, sizeof s_prep_step, "STARTING");
        memset(s_prep_log, 0, sizeof s_prep_log);
        SDL_SetAtomicInt(&s_prep_state, 1);
        SDL_DetachThread(SDL_CreateThread(PrepThread, "prepare", NULL));
        SND_OK();
    } else {
        SND_BACK();
    }
}

static void ActExtras(int a)
{
    if (s_xpage < 0) {
        if (a == kBack) { s_focus_right = 0; SND_BACK(); return; }
        if (a == kUp || a == kDown) { s_row = (s_row + (a == kDown ? 1 : s_nx - 1)) % s_nx; SND_MOVE(); return; }
        if (a == kLeft || a == kRight) { s_x[s_row].set_enabled(!s_x[s_row].get_enabled()); SND_CHANGE(); return; }
        if (a == kOk) { s_xpage = s_row; s_row = 0; SND_OK(); }
        return;
    }
    const RecompLauncherHostExtra *x = &s_x[s_xpage];
    int rows = XRows(x), subs = XSubs(x);
    if (a == kBack) { s_row = s_xpage; s_xpage = -1; SND_BACK(); return; }
    if (a == kUp || a == kDown) { s_row = (s_row + (a == kDown ? 1 : rows - 1)) % rows; SND_MOVE(); return; }
    bool toggle = a == kLeft || a == kRight || a == kOk;
    if (s_row == 0 && toggle) { x->set_enabled(!x->get_enabled()); SND_CHANGE(); }
    else if (s_row == 1 && a == kOk) { OpenPicker(s_xpage, x->pick_folder != 0, x->pick_patterns, x->pick_pattern_count, x->pick_description); SND_OK(); }
    else if (s_row >= 2 && s_row < 2 + subs && toggle) { int i = s_row - 2; x->sub_set(i, !x->sub_get(i)); SND_CHANGE(); }
    else if (s_row == 2 + subs && a == kOk && x->link_url) {
        if (!s_test) SDL_OpenURL(x->link_url);
        Toast("THE PAGE OPENED IN YOUR BROWSER.");
        SND_OK();
    }
}

/* ---- MODS: the framework's mod catalog (mods\preloaded beside the game), the
 * same code and files the classic launcher's Mods page used. The game reads
 * mods\preloaded\state.toml when it starts and turns on what is there, so a
 * change is written at once (commit) and applies the next time the game starts. */
#define MODS_VIS 9
static char s_mroot[1300];
static int s_mfeat[256], s_nmf;      /* the catalog's index of each mod shown */
static int s_mremove;                /* REMOVE pressed once: press again to be sure */

static void Upper(const char *in, char *out, size_t cap)
{
    Ascii(in, out, cap);
    for (char *c = out; *c; ++c) *c = (char)SDL_toupper(*c);
}

static void ModsInit(void)
{
#if SNESRECOMP_ENABLE_MODS
    char gx[1300];
    snprintf(gx, sizeof gx, "%s%s", s_gamedir, g_game.exe);
    if (s_mp || !s_game_id[0] || !Exists(gx)) return;   /* the catalog arrives with the build */
    snprintf(s_mroot, sizeof s_mroot, "%smods\\preloaded", s_gamedir);
    if (snes_mod_runtime_initialize_c(s_mroot, s_game_id, s_rom_sha)) s_mp = snes_mod_runtime_launcher_provider_c();
#endif
}

static void ModsList(void)
{
    s_nmf = 0;
    if (!s_mp) return;
    int n = s_mp->feature_count(s_mp->ctx);
    RecompLauncherCModFeature f;
    for (int i = 0; i < n && s_nmf < 256; ++i) {
        if (!s_mp->feature_get(s_mp->ctx, i, &f)) continue;
        if (f.hidden && (!f.enabled || s_mp->hide_hidden_features)) continue;   /* as the classic list */
        s_mfeat[s_nmf++] = i;
    }
}

static bool ModsFeature(int k, RecompLauncherCModFeature *f)
{
    return s_mp && k >= 0 && k < s_nmf && s_mp->feature_get(s_mp->ctx, s_mfeat[k], f);
}

static void ModsError(void)
{
    char m[160];
    const char *e = s_mp->last_error ? s_mp->last_error(s_mp->ctx) : "";
    Upper(e && e[0] ? e : "THAT DID NOT WORK.", m, sizeof m);
    Toast(m);
    SND_BACK();
}

/* Write the choices where the game reads them. A conflict between two mods is
 * not written: the toast says what to fix. */
static bool ModsSave(void)
{
    if (s_test && !SDL_getenv("SNESMENU_SAVE")) return true;
    if (s_mp->commit(s_mp->ctx, NULL)) return true;
    ModsError();
    return false;
}

static bool ModsRemovable(const RecompLauncherCModFeature *f)
{
    RecompLauncherCModPackage pk;
    for (int i = 0, n = s_mp->package_count(s_mp->ctx); i < n; ++i)
        if (s_mp->package_get(s_mp->ctx, i, &pk) && !strcmp(pk.id, f->package_id)) return pk.removable != 0;
    return false;
}

static void ModsEnable(const RecompLauncherCModFeature *f, int on)
{
    if (!s_mp->feature_enable(s_mp->ctx, f->package_id, f->id, on)) { ModsError(); return; }
    if (ModsSave()) SND_CHANGE();
}

/* An option's value as the menu shows it. */
static void ModsOptValue(const RecompLauncherCModFeature *f, const RecompLauncherCModOption *o, char *out, size_t cap)
{
    if (o->type == RECOMP_MOD_OPTION_BOOLEAN) { snprintf(out, cap, "%s", !strcmp(o->value, "true") ? "ON" : "OFF"); return; }
    if (o->type == RECOMP_MOD_OPTION_CHOICE) {
        RecompLauncherCModChoice c;
        for (int i = 0; s_mp->feature_choice_get(s_mp->ctx, f->package_id, f->id, o->id, i, &c); ++i)
            if (!strcmp(c.value, o->value)) { Upper(c.label, out, cap); return; }
    }
    if (o->type == RECOMP_MOD_OPTION_INTEGER && o->display_divisor > 1) {
        long long v = atoll(o->value);
        snprintf(out, cap, "%lld.%02lld", v / o->display_divisor, (v % o->display_divisor) * 100 / o->display_divisor);
        return;
    }
    Upper(o->value, out, cap);
}

static void ModsOptStep(const RecompLauncherCModFeature *f, const RecompLauncherCModOption *o, int d)
{
    char v[RECOMP_LAUNCHER_MOD_VALUE_MAX];
    if (o->disabled) { Toast("ANOTHER OPTION OF THIS MOD DECIDES THIS ONE NOW."); SND_BACK(); return; }
    if (o->type == RECOMP_MOD_OPTION_BOOLEAN) {
        snprintf(v, sizeof v, "%s", strcmp(o->value, "true") ? "true" : "false");
    } else if (o->type == RECOMP_MOD_OPTION_CHOICE) {
        RecompLauncherCModChoice c;
        int n = 0, cur = 0;
        while (s_mp->feature_choice_get(s_mp->ctx, f->package_id, f->id, o->id, n, &c)) { if (!strcmp(c.value, o->value)) cur = n; ++n; }
        if (n < 2) return;
        s_mp->feature_choice_get(s_mp->ctx, f->package_id, f->id, o->id, (cur + d + n) % n, &c);
        snprintf(v, sizeof v, "%s", c.value);
    } else if (o->type == RECOMP_MOD_OPTION_INTEGER) {
        long long x = atoll(o->value) + d * (o->step > 0 ? o->step : 1);
        if (x < o->min_value || x > o->max_value) return;
        snprintf(v, sizeof v, "%lld", x);
    } else {
        Toast("THIS ONE IS SET IN THE MOD'S OWN FILES.");
        SND_BACK();
        return;
    }
    if (!s_mp->feature_set_option(s_mp->ctx, f->package_id, f->id, o->id, v)) { ModsError(); return; }
    if (ModsSave()) SND_CHANGE();
}

static void ModsInstall(const char *path)
{
    if (!s_mp) { Toast("BUILD THE GAME FIRST: MODS ARE ADDED TO IT."); SND_BACK(); return; }
    int before = s_mp->feature_count(s_mp->ctx);
    if (!s_mp->install_archive(s_mp->ctx, path)) { ModsError(); return; }
    ModsSave();
    ModsList();
    Toast(s_mp->feature_count(s_mp->ctx) > before ? "MOD ADDED. TURN IT ON IN THE LIST." : "MOD UPDATED.");
    SND_OK();
}

static void ActMods(int a)
{
    ModsList();
    if (a != kOk) s_mremove = 0;
    if (s_mpage < 0) {
        int rows = 2 + s_nmf;
        if (a == kBack) { s_focus_right = 0; SND_BACK(); return; }
        if (a == kUp || a == kDown) { s_row = (s_row + (a == kDown ? 1 : rows - 1)) % rows; SND_MOVE(); return; }
        if (s_row == 0 && a == kOk) {
            static const char *const pats[] = {"*.snesmod"};
            OpenPicker(kPickMod, false, pats, 1, "SNES Recomp mod (.snesmod)");
            SND_OK();
            return;
        }
        if (s_row == 1 && a == kOk) {
            SHCreateDirectoryExA(NULL, s_mroot, NULL);
            if (!s_test) ShellExecuteA(NULL, "open", s_mroot, NULL, NULL, SW_SHOWNORMAL);
            Toast("THE MODS FOLDER OPENED.");
            SND_OK();
            return;
        }
        RecompLauncherCModFeature f;
        if (!ModsFeature(s_row - 2, &f)) return;
        if (a == kLeft || a == kRight) ModsEnable(&f, !f.enabled);
        else if (a == kOk) { s_mpage = s_row - 2; s_row = 0; s_mtop = 0; SND_OK(); }
        return;
    }
    RecompLauncherCModFeature f;
    if (!ModsFeature(s_mpage, &f)) { s_mpage = -1; s_row = 0; return; }
    int oc = f.option_count, rows = 1 + oc + (ModsRemovable(&f) ? 1 : 0);
    if (a == kBack) { s_row = s_mpage + 2; s_mpage = -1; s_mtop = 0; SND_BACK(); return; }
    if (a == kUp || a == kDown) { s_row = (s_row + (a == kDown ? 1 : rows - 1)) % rows; SND_MOVE(); return; }
    int d = a == kLeft ? -1 : (a == kRight || a == kOk) ? 1 : 0;
    if (!d) return;
    if (s_row == 0) { ModsEnable(&f, !f.enabled); return; }
    if (s_row <= oc) {
        RecompLauncherCModOption o;
        if (s_mp->feature_option_get(s_mp->ctx, f.package_id, f.id, s_row - 1, &o)) ModsOptStep(&f, &o, d);
        return;
    }
    if (a != kOk) return;
    if (!s_mremove) { s_mremove = 1; SND_MOVE(); return; }
    s_mremove = 0;
    /* the catalog keeps a mod that is still on: turn all of it off first */
    RecompLauncherCModFeature g;
    for (int i = 0, n = s_mp->feature_count(s_mp->ctx); i < n; ++i)
        if (s_mp->feature_get(s_mp->ctx, i, &g) && g.enabled && !strcmp(g.package_id, f.package_id))
            s_mp->feature_enable(s_mp->ctx, g.package_id, g.id, 0);
    if (!s_mp->remove_package(s_mp->ctx, f.package_id, f.package_version)) { ModsError(); return; }
    ModsSave();
    s_mpage = -1;
    s_row = 0;
    Toast("THE MOD IS GONE.");
    SND_OK();
}

static void Act(int a)
{
    if (s_screen == kScrSetup) { ActSetup(a); return; }
    if (s_screen == kScrWho) { if (a == kBack) WhoBack(); return; }
    if (s_screen == kScrTitle) {
        if (a == kUp || a == kDown) { s_title_row ^= 1; SND_MOVE(); }
        else if (a == kPlay || (a == kOk && s_title_row == 0)) { SND_OK(); RequestPlay(); }
        else if (a == kOk) { s_screen = kScrMenu; s_focus_right = 0; SND_OK(); SetSection(0); }
        else if (a == kBack) s_quit = 1;
        return;
    }
    if (a == kPlay) { SND_OK(); RequestPlay(); return; }
    if (a == kPrev || a == kNext) { SetSection(s_section + (a == kNext ? 1 : -1)); s_focus_right = 0; SND_MOVE(); return; }
    if (a != kOk) s_defaults_armed = 0;
    int n = 0;
    Opt *opts = SectionOpts(SEC(), &n);
    if (!s_focus_right) {
        if (a == kUp || a == kDown) { SetSection(s_section + (a == kDown ? 1 : -1)); SND_MOVE(); }
        else if (a == kOk || a == kRight) {
            if (n || SEC() == kControls || SEC() == kHotkeysS || SEC() == kAbout || (SEC() == kExtrasS && s_nx) || SEC() == kModsS) {
                s_focus_right = 1; s_row = 0; s_xpage = -1; s_ctrl_row = 1; s_ctrl_col = 0; s_hot_row = 0; s_hot_col = 0; SND_OK();
            }
        } else if (a == kBack) { s_screen = kScrTitle; SND_BACK(); }
        return;
    }
    if (SEC() == kExtrasS) { ActExtras(a); return; }
    if (SEC() == kModsS) { ActMods(a); return; }
    if (a == kBack) { s_focus_right = 0; SND_BACK(); return; }
    if (SEC() == kControls) {
        int r = s_ctrl_row, p = s_ctrl_player;
        if (a == kSelect && Players() == 2) { s_ctrl_player ^= 1; SND_CHANGE(); return; }
        if (a == kUp || a == kDown) {
            r += a == kDown ? 1 : -1;
            s_ctrl_row = (r + 11) % 11;
            SND_MOVE();
            return;
        }
        int d = a == kLeft ? -1 : a == kRight ? 1 : 0;
        if (r == 0) {
            if ((d || a == kOk) && Players() == 2) { s_ctrl_player ^= 1; SND_CHANGE(); }
            else if (d || a == kOk) { Toast(g_game.p2_hint ? g_game.p2_hint : "ONE PLAYER GAME."); SND_BACK(); }
        } else if (r == 1) {
            if (d || a == kOk) { SeatCycle(p, d ? d : 1); SND_CHANGE(); }
        } else if (r <= 7) {
            if (d) { s_ctrl_col = (s_ctrl_col + d + 4) % 4; SND_MOVE(); }
            else if (a == kOk) { s_cap = (s_ctrl_col / 2) * 6 + (r - 2); s_cap_pad = s_ctrl_col & 1; SND_OK(); }
        } else if (r == 8) {
            if (d) {
                int z = SDL_clamp(DeadzonePct() + d * 5, 0, 50);
                if (z != DeadzonePct()) { SetDeadzone(z); SND_CHANGE(); }
            }
        } else if (r == 9) {
            if (!SeatPad(p)) {
                if (d || a == kOk) { Toast("PICK ONE CONTROLLER BY NAME IN INPUT FIRST."); SND_BACK(); }
            } else if (d) {
                s_prof_act = (s_prof_act + d + 3) % 3;
                SND_MOVE();
            } else if (a == kOk) {
                if (s_prof_act == kProfSave) { ProfileSave(p); Toast("SAVED: THIS CONTROLLER GETS THESE BUTTONS BACK WHEN PICKED."); }
                else if (s_prof_act == kProfDelete) {
                    if (ProfileExists(p)) { ProfileDelete(p); Toast("THIS CONTROLLER'S PROFILE IS GONE."); }
                    else Toast("NO PROFILE SAVED FOR THIS CONTROLLER.");
                } else {
                    s_renaming = 1;
                    snprintf(s_rename, sizeof s_rename, "%s", SeatPad(p)->name);
                    if (!s_test) SDL_StartTextInput(s_win);
                }
                SND_OK();
            }
        } else if (a == kOk) {
            ControlsReset(p);
            char m[64];
            snprintf(m, sizeof m, "PLAYER %d CONTROLS ARE BACK TO THE DEFAULTS.", p + 1);
            Toast(m);
            SND_OK();
        }
        return;
    }
    if (SEC() == kHotkeysS) {          /* 7 rows x 2 columns, then RESET */
        if (a == kUp || a == kDown) { s_hot_row = (s_hot_row + (a == kDown ? 1 : 7)) % 8; SND_MOVE(); }
        else if ((a == kLeft || a == kRight) && s_hot_row < 7) { s_hot_col ^= 1; SND_MOVE(); }
        else if (a == kOk && s_hot_row < 7) { s_hcap = s_hot_col * 7 + s_hot_row; SND_OK(); }
        else if (a == kOk) {
            for (int i = 0; i < 14; ++i) IniSet(&s_cfg, "KeyMap", kHot[i].key, kHot[i].def);
            Toast("HOTKEYS ARE BACK TO THE DEFAULTS.");
            SND_OK();
        }
        return;
    }
    if (SEC() == kAbout) {                 /* two links */
        if (a == kUp || a == kDown) { s_row ^= 1; SND_MOVE(); }
        else if (a == kOk) {
            char url[160];
            if (s_row == 0) snprintf(url, sizeof url, "https://github.com/%s", g_game.repo);
            else snprintf(url, sizeof url, "https://buymeacoffee.com/mpolizel");
            if (s_test) {
                char out[1100];
                snprintf(out, sizeof out, "%s\\url.txt", SDL_getenv("SNESMENU_SHOTDIR"));
                SDL_SaveFile(out, url, strlen(url));
            } else SDL_OpenURL(url);
            Toast("THE PAGE OPENED IN YOUR BROWSER.");
            SND_OK();
        }
        return;
    }
    if (!n) return;
    if (a == kUp || a == kDown) { s_row = (s_row + (a == kDown ? 1 : n - 1)) % n; SND_MOVE(); return; }
    Opt *o = &opts[s_row];
    if (o->kind == kLocked) {
        if (a == kOk || a == kLeft || a == kRight) { SND_BACK(); }
        return;
    }
    if (o->kind == kAction) {
        if (a != kOk) return;
        if (o->cur == kActCheck && SDL_GetAtomicInt(&s_chk_state) != 1) {
            SDL_SetAtomicInt(&s_chk_state, 1);
            SDL_DetachThread(SDL_CreateThread(CheckThread, "check", NULL));
        } else if (o->cur == kActSkipped) {
            IniSet(&s_upd, "Update", "SkipVersion", "");
        } else if (o->cur == kActDefaults) {
            if (!s_defaults_armed) { s_defaults_armed = 1; SND_MOVE(); return; }
            s_defaults_armed = 0;
            RestoreDefaults();
        } else if (o->cur == kActShaderFile) {
            static const char *const pats[] = {"*.glsl", "*.glslp"};
            OpenPicker(kPickShader, false, pats, 2, "GLSL shader (.glsl, .glslp)");
        } else if (o->cur == kActShaderFolder) {
            char dir[1300];
            snprintf(dir, sizeof dir, "%sassets", s_gamedir);
            CreateDirectoryA(dir, NULL);
            strcat(dir, "/shaders");
            CreateDirectoryA(dir, NULL);
            if (!s_test) ShellExecuteA(NULL, "open", dir, NULL, NULL, SW_SHOWNORMAL);
            Toast("THE SHADERS FOLDER OPENED.");
        } else if (o->cur == kActRom) {
            static const char *const pats[] = {"*.sfc", "*.smc"};
            OpenPicker(kPickGameRom, false, pats, 2, "SNES ROM (.sfc, .smc)");
        } else if (o->cur == kActSaveImport) {
            static const char *const pats[] = {"*.srm", "*.sav"};
            OpenPicker(kPickSave, false, pats, 2, "SNES save (.srm, .sav)");
        } else if (o->cur == kActSaveDelete) {
            if (!SaveExists()) { Toast("THERE IS NO SAVE YET."); SND_BACK(); return; }
            if (!s_defaults_armed) { s_defaults_armed = 1; SND_MOVE(); return; }
            s_defaults_armed = 0;
            SaveDelete();
        } else if (o->cur == kActSaveFolder) {
            char dir[1300];
            snprintf(dir, sizeof dir, "%ssaves", s_gamedir);
            CreateDirectoryA(dir, NULL);
            if (!s_test) ShellExecuteA(NULL, "open", dir, NULL, NULL, SW_SHOWNORMAL);
            Toast("THE SAVES FOLDER OPENED.");
        }
        SND_OK();
        return;
    }
    int d = (a == kLeft) ? -1 : (a == kRight || a == kOk) ? 1 : 0;
    if (!d) return;
    if (o->kind == kBar) { int c = SDL_clamp(o->cur + d, 0, 20); if (c == o->cur) return; o->cur = c; }
    else o->cur = (o->cur + d + o->n) % o->n;
    SaveOpt(o);
    ShaderNeedsOpenGL(o);
    SND_CHANGE();
}

/* ------------------------------------------------------------ screens --- */
static void BigTitle(void)
{
    const char *t = g_game.title1, *t2 = g_game.title2;
    if (!t2) {
        int sc = TextW(t, 6) <= 1180 ? 6 : 5;
        TextS(t, (W - TextW(t, sc)) / 2, 112, sc, kGold);
    } else {
        int sc = TextW(t, 5) <= 1180 && TextW(t2, 5) <= 1180 ? 5 : 4;
        TextS(t, (W - TextW(t, sc)) / 2, 64, sc, kGold);
        TextS(t2, (W - TextW(t2, sc)) / 2, 120, sc, kGold);
    }
    Fill(160, 176, 960, 8, g_game.bar, 255);
    Fill(160, 184, 960, 4, g_game.bar_dark, 255);
    TextS("R E C O M P", (W - TextW("R E C O M P", 4)) / 2, 208, 4, kLilac);
}

static void DrawTitle(Uint64 frame)
{
    BigTitle();
    static const char *items[2] = {"START GAME", "OPTIONS"};
    float bob = (frame / 10) % 2 ? 2.0f : 0.0f;
    for (int i = 0; i < 2; ++i) {
        float x = (W - TextW("START GAME", 3)) / 2, y = 420 + i * 60;
        TextS(items[i], x, y, 3, i == s_title_row ? kWhite : kDim);
        Hit(x - 56, y - 12, TextW("START GAME", 3) + 112, 48, kHitTitle, i, 0);
        if (i == s_title_row) Cursor(x - 44 + bob, y - 4, kGold);
    }
    char v[48];
    snprintf(v, sizeof v, "V%s", s_version);
    Text(v, W - 48 - TextW(v, 2), 664, 2, (Col){128, 112, 176});
    char ex[96] = "";
    for (int i = 0; i < s_nx && i < 3 && g_game.extras_tag; ++i) if (s_x[i].get_enabled()) {
        if (ex[0]) strcat(ex, "  ");
        strcat(ex, g_game.extras_tag[i]);
    }
    if (ex[0]) Text(ex, 48, 664, 2, kGreen);
}

static void HintBar(const char *const (*k)[2], int n)
{
    Fill(0, 640, W, 80, (Col){6, 6, 26}, 255);
    float x = 48;
    for (int i = 0; i < n; ++i) {
        float w = TextW(k[i][0], 2) + 16;
        Fill(x, 664, w, 28, (Col){58, 68, 112}, 255);
        Fill(x, 688, w, 4, (Col){28, 34, 64}, 255);
        Text(k[i][0], x + 8, 670, 2, kWhite);
        const char *key = k[i][0];
        int act = !strcmp(key, "A") ? kOk : !strcmp(key, "B") ? kBack : !strcmp(key, "START") ? kPlay :
                  !strcmp(key, "L R") ? kNext : -1;
        if (act >= 0) Hit(x - 4, 656, w + 12 + TextW(k[i][1], 2) + 16, 44, kHitKey, act, 0);
        x += w + 12;
        Text(k[i][1], x, 670, 2, kDim);
        x += TextW(k[i][1], 2) + 40;
    }
}

/* Rows sit closer the more a section has, so ten still leave room for help. */
static float RowY(int i, int n) { return 216.0f + i * (n > 8 ? 30 : n > 5 ? 36 : 50); }

/* One option row: label on the left, value on the right. */
static void Row(int i, int n, const char *label, const char *value, bool arrows, bool on, Col vc, Uint64 frame)
{
    float y = RowY(i, n);
    float bob = (frame / 10) % 2 ? 2.0f : 0.0f;
    float rh = n > 8 ? 30 : 36;
    Hit(468, y - (rh - 16) / 2 - 2, 736, rh, kHitRow, i, 0);
    if (arrows) { Hit(924, y - 8, 44, 32, kHitArrow, i, -1); Hit(1160, y - 8, 44, 32, kHitArrow, i, 1); }
    if (on) { float h = rh; Fill(468, y - (h - 16) / 2 - 2, 736, h, kSel, 255); Cursor(476 + bob, y - 8, kGold); }
    TextFit(label, 512, y, 2, on ? kWhite : kDim, arrows ? 26 : 22);
    if (arrows) {
        char b[20];
        if (strlen(value) > 14) snprintf(b, sizeof b, "%.12s..", value); else snprintf(b, sizeof b, "%s", value);
        value = b;
        Text("<", 940, y, 2, on ? kGold : kMuted);
        Text(value, 940 + (244 - TextW(value, 2)) / 2 + 8, y, 2, on ? kWhite : vc);
        Text(">", 1176, y, 2, on ? kGold : kMuted);
    } else {
        char b[64];
        snprintf(b, sizeof b, "%.20s", value);
        Text(b, 1184 - TextW(b, 2), y, 2, vc);
    }
}

static void DrawOptions(Opt *opts, int n, Uint64 frame)
{
    for (int i = 0; i < n; ++i) {
        Opt *o = &opts[i];
        bool on = s_focus_right && i == s_row;
        if (o->kind == kBar) {
            Row(i, n, o->label, "", false, on, kSoft, frame);
            float y = RowY(i, n);
            for (int j = 0; j < 10; ++j)
                Fill(880 + j * 22, y - 2, 16, 20, j < (o->cur + 1) / 2 ? kGreen : (Col){38, 48, 96}, 255);
            char pc[8];
            snprintf(pc, sizeof pc, "%d%%", o->cur * 5);
            Text(pc, 1184 - TextW(pc, 2), y, 2, kSoft);
        } else if (o->kind == kAction) {
            char v[48];
            Col c = on ? kWhite : kSoft;
            if (o->cur == kActCheck) {
                int st = SDL_GetAtomicInt(&s_chk_state);
                if (st == 0) snprintf(v, sizeof v, "PRESS A");
                else if (st == 1) snprintf(v, sizeof v, "CHECKING%.*s", (int)(frame / 15 % 4), "...");
                else if (!s_chk_ok) { snprintf(v, sizeof v, "NO CONNECTION"); c = kRed; }
                else if (VerVal(s_latest) > VerVal(s_version)) { snprintf(v, sizeof v, "%s IS OUT", s_latest); c = kGold; }
                else { snprintf(v, sizeof v, "UP TO DATE"); c = kGreen; }
            } else if (o->cur == kActSkipped) {
                IniGet(&s_upd, "Update", "SkipVersion", v, sizeof v);
                if (!v[0]) snprintf(v, sizeof v, "NONE");
            } else if ((o->cur == kActDefaults || o->cur == kActSaveDelete) && s_defaults_armed) {
                snprintf(v, sizeof v, "A AGAIN: SURE?");
                c = kGold;
            } else if (o->cur == kActSaveDelete) {
                snprintf(v, sizeof v, SaveExists() ? "PRESS A" : "NO SAVE YET");
                c = SaveExists() ? c : kMuted;
            } else if (o->cur == kActRom) {
                char f[64];
                Ascii(s_rom[0] ? BaseName(s_rom) : "NOT SET", f, sizeof f);
                if (strlen(f) > 18) snprintf(v, sizeof v, "%.15s...", f); else snprintf(v, sizeof v, "%s", f);
                c = !s_rom[0] ? kGold : s_rom_ok ? kGreen : kRed;
            } else if (o->cur == kActShaderFile && !strcmp(kVideo[kVidShader].show[kVideo[kVidShader].cur], "OWN FILE")) {
                snprintf(v, sizeof v, "%s", BaseName(kVideo[kVidShader].store[kVideo[kVidShader].cur]));
                if (strlen(v) > 18) strcpy(v + 15, "...");
            } else {
                snprintf(v, sizeof v, "PRESS A");
            }
            for (char *q = v; *q; ++q) *q = (char)SDL_toupper(*q);
            Row(i, n, o->label, v, false, on, c, frame);
        } else if (o->kind == kLocked) {
            Row(i, n, o->label, o->show[0], false, on, kMuted, frame);
        } else {
            Row(i, n, o->label, o->show[o->cur], true, on, kSoft, frame);
        }
    }
}

static Col LevelCol(int level) { return level == 1 ? kGreen : level == 2 ? kRed : kSoft; }

/* EXTRAS: the list of hacks, or one hack's page. Returns the help text. */
static const char *DrawExtras(Uint64 frame)
{
    char lab[96];
    if (s_xpage < 0) {
        for (int i = 0; i < s_nx; ++i) {
            const RecompLauncherHostExtra *x = &s_x[i];
            bool on = s_focus_right && i == s_row;
            Ascii(x->label, lab, sizeof lab);
            Row(i, s_nx, lab, x->get_enabled() ? "ON" : "OFF", true, on, kSoft, frame);
            int lv = 0;
            const char *p = x->get_path ? x->get_path() : NULL;
            if (p && p[0] && x->status) x->status(&lv);
            float y = 216 + i * 50;     /* a small light: set up and recognized, a problem, or not set up */
            Fill(880, y + 2, 12, 12, !(p && p[0]) ? kMuted : LevelCol(lv), 255);
        }
        int sel = s_focus_right ? s_row : 0;
        int lv = 0;
        const char *st = s_x[sel].status ? s_x[sel].status(&lv) : "";
        if (s_focus_right && st && st[0]) {
            Fill(480, 420, 712, 4, kSel, 255);
            Wrap(st, 480, 436, 44, 2, LevelCol(lv), 24, 3);
            Text("A: SET UP   LEFT/RIGHT: ON/OFF", 480, 524, 2, kDim);
            return NULL;
        }
        return s_focus_right ? "A: CHOOSE THE FILE AND SEE IF IT IS RECOGNIZED."
                             : "HACKS AND MUSIC PACKS. YOUR ROM IS NEVER CHANGED.";
    }
    const RecompLauncherHostExtra *x = &s_x[s_xpage];
    int rows = XRows(x), subs = XSubs(x);
    const char *p = x->get_path ? x->get_path() : "";
    char file[96];
    Ascii(p && p[0] ? BaseName(p) : (x->pick_folder ? "CHOOSE FOLDER" : "CHOOSE FILE"), file, sizeof file);
    for (int i = 0; i < rows; ++i) {
        bool on = s_focus_right && i == s_row;
        if (i == 0) Row(i, rows, "USE IT", x->get_enabled() ? "ON" : "OFF", true, on, kSoft, frame);
        else if (i == 1) Row(i, rows, x->pick_folder ? "FOLDER" : "FILE", file, false, on, p && p[0] ? kWhite : kGold, frame);
        else if (i < 2 + subs) {
            Ascii(x->sub_label(i - 2), lab, sizeof lab);
            char sub[100];
            snprintf(sub, sizeof sub, "  %s", lab);
            Row(i, rows, sub, x->sub_get(i - 2) ? "ON" : "OFF", true, on, kSoft, frame);
        } else {
            char host[64] = "", *h = host;
            const char *u = strstr(x->link_url, "://");
            snprintf(host, sizeof host, "%s", u ? u + 3 : x->link_url);
            host[strcspn(host, "/")] = 0;
            if (!SDL_strncasecmp(h, "www.", 4)) h += 4;
            for (char *c = h; *c; ++c) *c = (char)SDL_toupper(*c);
            Row(i, rows, "GET IT", h, false, on, kLilac, frame);
        }
    }
    int lv = 0;
    const char *st = x->status ? x->status(&lv) : "";
    float sy = 216 + rows * (rows > 5 ? 36 : 50) + 8;
    Fill(480, sy, 712, 4, kSel, 255);
    int used = 0;
    if (st && st[0]) used = Wrap(st, 480, sy + 16, 44, 2, LevelCol(lv), 24, 3);
    static char help[200];
    const char *h = s_row == 0 ? "PRESS A TO TURN IT ON OR OFF. IT APPLIES THE NEXT TIME THE GAME STARTS." :
                    s_row == 1 ? (x->pick_folder ? "PRESS A TO CHOOSE THE FOLDER WITH THE PACK." :
                                                   "PRESS A TO CHOOSE THE DOWNLOADED .ZIP. NO NEED TO UNZIP IT.") :
                    s_row < 2 + subs ? "AN OPTIONAL PART OF THE HACK, FOUND NEXT TO IT." :
                                       "PRESS A TO OPEN ITS PAGE IN YOUR BROWSER.";
    snprintf(help, sizeof help, "%s", h);
    Wrap(help, 480, sy + 16 + used * 24 + 12, 44, 2, kDim, 24, 2);
    return NULL;
}

/* MODS: the list (add, folder, then each mod), or one mod's page. Draws its own help. */
static void ModsTitle(char *out, size_t cap)
{
    RecompLauncherCModFeature f;
    if (ModsFeature(s_mpage, &f)) Ascii(f.name, out, cap); else snprintf(out, cap, "MODS");
}

static void ModsHelp(const char *text, float y, Col c)
{
    Fill(480, y, 712, 4, kSel, 255);
    Wrap(text, 480, y + 16, 44, 2, c, 24, SDL_clamp((int)((604 - (y + 16)) / 24), 1, 5));
}

static void DrawMods(Uint64 frame)
{
    ModsList();
    char lab[160], val[96], help[900];
    RecompLauncherCModFeature f;
    int rows = s_mpage < 0 ? 2 + s_nmf : 0;
    if (s_mpage >= 0) {
        if (!ModsFeature(s_mpage, &f)) { s_mpage = -1; return; }
        rows = 1 + f.option_count + (ModsRemovable(&f) ? 1 : 0);
    }
    if (s_row >= rows) s_row = rows - 1;
    if (s_row < s_mtop) s_mtop = s_row;
    if (s_row >= s_mtop + MODS_VIS) s_mtop = s_row - MODS_VIS + 1;
    int vis = SDL_min(rows, MODS_VIS), sp = rows > 5 ? MODS_VIS : rows;
    for (int i = s_mtop; i < s_mtop + vis; ++i) {
        bool on = s_focus_right && i == s_row;
        int k = i - s_mtop;
        if (s_mpage < 0) {
            RecompLauncherCModFeature g;
            if (i == 0) Row(k, sp, "ADD A MOD", "PRESS A", false, on, kSoft, frame);
            else if (i == 1) Row(k, sp, "OPEN MODS FOLDER", "PRESS A", false, on, kSoft, frame);
            else if (ModsFeature(i - 2, &g)) {
                Upper(g.name, lab, sizeof lab);
                Row(k, sp, lab, g.enabled ? "ON" : "OFF", true, on, g.has_error ? kRed : g.enabled ? kGreen : kSoft, frame);
            }
        } else if (i == 0) {
            Row(k, sp, "USE IT", f.enabled ? "ON" : "OFF", true, on, f.has_error ? kRed : kSoft, frame);
        } else if (i <= f.option_count) {
            RecompLauncherCModOption o;
            if (!s_mp->feature_option_get(s_mp->ctx, f.package_id, f.id, i - 1, &o)) continue;
            Upper(o.label, lab, sizeof lab);
            ModsOptValue(&f, &o, val, sizeof val);
            bool cycles = !o.disabled && o.type <= RECOMP_MOD_OPTION_INTEGER;
            Row(k, sp, lab, val, cycles, on, cycles ? kSoft : kMuted, frame);
        } else {
            Row(k, sp, "REMOVE THE MOD", s_mremove ? "A AGAIN: SURE?" : "PRESS A", false, on, s_mremove ? kGold : kSoft, frame);
        }
    }
    float hy = RowY(vis - 1, sp) + 40;
    if (s_mtop > 0) Text("MORE ABOVE", 1192 - TextW("MORE ABOVE", 2), 192, 2, kMuted);
    if (s_mtop + vis < rows) Text("MORE BELOW", 1192 - TextW("MORE BELOW", 2), hy - 28, 2, kMuted);
    if (!s_focus_right && s_mpage < 0) {
        ModsHelp(s_nmf ? "MODS MADE FOR THIS PORT (.SNESMOD FILES). THE GAME TURNS ON THE ONES SET ON WHEN IT STARTS."
                       : "NO MODS YET. A MOD MADE FOR THIS PORT IS A .SNESMOD FILE: ADD IT HERE.", hy, kSoft);
        return;
    }
    if (s_mpage < 0 && s_row < 2) {
        ModsHelp(s_row == 0 ? "PRESS A TO CHOOSE A .SNESMOD FILE. IT IS CHECKED, THEN COPIED INTO THE GAME'S MODS FOLDER."
                            : "PRESS A TO OPEN THE FOLDER WHERE THE GAME KEEPS ITS MODS.", hy, kSoft);
        return;
    }
    RecompLauncherCModFeature g = f;
    if (s_mpage < 0 && !ModsFeature(s_row - 2, &g)) return;
    /* a problem first, in red; else what the row is */
    char why[600] = "";
    if (g.has_error || (s_mp->diagnostic_count && s_mp->diagnostic_count(s_mp->ctx, g.package_id, g.id) > 0)) {
        RecompLauncherCModDiagnostic dg;
        if (s_mp->diagnostic_count && s_mp->diagnostic_get(s_mp->ctx, g.package_id, g.id, 0, &dg)) snprintf(why, sizeof why, "%s", dg.message);
        else snprintf(why, sizeof why, "%s", g.status);
    }
    if (why[0]) { Upper(why, help, sizeof help); ModsHelp(help, hy, kRed); return; }
    if (s_mpage >= 0 && s_row >= 1 && s_row <= g.option_count) {
        RecompLauncherCModOption o;
        if (s_mp->feature_option_get(s_mp->ctx, g.package_id, g.id, s_row - 1, &o)) {
            Upper(o.description[0] ? o.description : o.label, help, sizeof help);
            ModsHelp(help, hy, kSoft);
        }
        return;
    }
    if (s_mpage >= 0 && s_row > g.option_count) {
        ModsHelp("TAKES THE MOD OUT OF THIS GAME. THE .SNESMOD FILE YOU ADDED IT FROM IS NOT TOUCHED.", hy, kSoft);
        return;
    }
    char by[200] = "";
    if (g.author[0]) snprintf(by, sizeof by, " BY %s", g.author);
    snprintf(val, sizeof val, "%s", g.package_version);
    char raw[900];
    snprintf(raw, sizeof raw, "%s%s%s%s. %s", g.package_name, by, val[0] ? ", V" : "", val,
             s_mpage < 0 ? (g.description[0] ? g.description : "A: ITS OPTIONS. LEFT/RIGHT: ON/OFF.") : g.description);
    Upper(raw, help, sizeof help);
    ModsHelp(help, hy, kSoft);
}

/* A row of the controls page: label left, value right (with arrows if it cycles). */
static void CRow(int id, float y, const char *label, const char *value, bool arrows, bool on, Col vc, Uint64 frame)
{
    float bob = (frame / 10) % 2 ? 2.0f : 0.0f;
    Hit(468, y - 8, 736, 32, kHitCRow, id, 0);
    if (arrows) { Hit(884, y - 8, 44, 32, kHitCArrow, id, -1); Hit(1160, y - 8, 44, 32, kHitCArrow, id, 1); }
    if (on) { Fill(468, y - 8, 736, 32, kSel, 255); Cursor(476 + bob, y - 6, kGold); }
    Text(label, 512, y, 2, on ? kWhite : kDim);
    if (arrows) {
        char b[20];
        snprintf(b, sizeof b, "%.15s", value);
        Text("<", 900, y, 2, on ? kGold : kMuted);
        Text(b, 900 + (284 - TextW(b, 2)) / 2 + 8, y, 2, on ? kWhite : vc);
        Text(">", 1176, y, 2, on ? kGold : kMuted);
    } else {
        Text(value, 1184 - TextW(value, 2), y, 2, vc);
    }
}

static const char *DrawControls(Uint64 frame)
{
    if (Players() < 2) s_ctrl_player = 0;
    int p = s_ctrl_player, r = s_focus_right ? s_ctrl_row : -1;
    const Seat *s = &s_seat[p];
    char v[64];
    snprintf(v, sizeof v, "PLAYER %d", p + 1);
    CRow(0, 204, "PLAYER", Players() == 2 ? v : g_game.player_count ? "1 (CO-OP OFF)" : "1", Players() == 2, r == 0, kSoft, frame);
    SeatLabel(p, v, sizeof v);
    CRow(1, 238, "INPUT", v, true, r == 1, s->src == kSrcNone ? kRed : kGreen, frame);
    bool keys = SrcKeys(s->src), pads = SrcPads(s->src);
    for (int c = 0; c < 2; ++c) {
        float x = c ? 836 : 480;
        Text("KEY", x + 104, 270, 2, keys ? kLilac : kMuted);
        Text("PAD", x + 228, 270, 2, pads ? kLilac : kMuted);
    }
    for (int b = 0; b < 12; ++b) {
        int c = b / 6, row = b % 6;
        float x = c ? 836 : 480, y = 294 + row * 28;
        bool on_row = r == 2 + row;
        Text(kPadNames[b], x, y, 2, on_row && s_ctrl_col / 2 == c ? kWhite : kDim);
        for (int k = 0; k < 2; ++k) {
            float vx = x + 104 + k * 124;
            bool on = on_row && s_ctrl_col == c * 2 + k;
            bool listening = s_cap == b && s_cap_pad == k;
            Hit(vx - 6, y - 6, 124, 28, kHitCell, row, c * 2 + k);
            if (on || listening) Fill(vx - 6, y - 6, 124, 28, listening ? (Col){120, 40, 40} : kSel, 255);
            char raw[32];
            if (k) PadGet(p, b, raw, sizeof raw); else KeyGet(p, b, raw, sizeof raw);
            const char *show = listening ? ((frame / 15) % 2 ? "?" : "") : k ? PadShow(raw) : KeyShow(raw);
            bool live = k ? pads : keys;
            Text(show, vx, y, 2, listening ? kGold : on ? kWhite : live ? kSoft : kMuted);
        }
    }
    snprintf(v, sizeof v, "%d%%", DeadzonePct());
    CRow(8, 468, "STICK DEADZONE", v, true, r == 8, pads ? kSoft : kMuted, frame);
    const Pad *sp = SeatPad(p);
    static const char *acts[3] = {"SAVE", "RENAME", "DELETE"};
    if (s_renaming) snprintf(v, sizeof v, "%s%s", s_rename, (frame / 15) % 2 ? "_" : " ");
    else snprintf(v, sizeof v, "%s", sp ? acts[s_prof_act] : "-");
    CRow(9, 498, ProfileExists(p) ? "PAD PROFILE (SAVED)" : "PAD PROFILE", v, sp && !s_renaming, r == 9,
         s_renaming ? kGold : sp ? kSoft : kMuted, frame);
    CRow(10, 528, "RESET TO DEFAULTS", "PRESS A", false, r == 10, kSoft, frame);
    if (s_renaming) return "TYPE THE CONTROLLER'S NAME. ENTER: SAVE. ESC: CANCEL.";
    if (s_cap >= 0)
        return s_cap_pad ? "PRESS THE CONTROLLER BUTTON FOR IT. ESC: CANCEL. BACKSPACE: NONE."
                         : "PRESS THE KEY FOR IT. ESC: CANCEL. BACKSPACE: NONE.";
    if (!s_focus_right) return "WHO PLAYS WITH WHAT, AND WHICH KEY OR BUTTON IS EACH SNES BUTTON.";
    switch (r) {
    case 0: return Players() == 2 ? "WHICH PLAYER TO SET UP." : g_game.p2_hint ? g_game.p2_hint : "ONE PLAYER GAME.";
    case 1: return s->src == kSrcPad && !PadById(s->inst) ? "THAT CONTROLLER IS NOT PLUGGED IN. PLUG IT IN, OR PICK ANOTHER." :
                   "KEYS + PAD: THE KEYBOARD AND ANY CONTROLLER. OR PICK ONE CONTROLLER BY NAME.";
    case 8: return "HOW FAR THE STICK MOVES BEFORE IT COUNTS. RAISE IT IF YOUR CHARACTER DRIFTS.";
    case 9: return sp ? "SAVE: THIS PAD GETS THESE BUTTONS BACK WHEN PICKED. ALSO RENAME OR DELETE."
                      : "PROFILES BELONG TO ONE CONTROLLER: PICK IT BY NAME IN INPUT.";
    case 10: return "PUTS THIS PLAYER'S KEYS AND BUTTONS BACK AS THEY CAME.";
    default: return "A: CHANGE IT. LEFT/RIGHT: KEYBOARD OR CONTROLLER COLUMN. A TAKEN KEY SWAPS.";
    }
}

static const char *DrawHotkeys(Uint64 frame)
{
    int r = s_focus_right ? s_hot_row : -1;
    for (int i = 0; i < 14; ++i) {
        int c = i / 7, row = i % 7;
        float x = c ? 836 : 480, y = 216 + row * 36;
        bool on = r == row && s_hot_col == c, listening = s_hcap == i;
        Hit(x - 8, y - 6, 360, 28, kHitHot, i, 0);
        Text(kHot[i].label, x, y, 2, on ? kWhite : kDim);
        if (on || listening) Fill(x + 180, y - 6, 172, 28, listening ? (Col){120, 40, 40} : kSel, 255);
        char v[64];
        HotGet(i, v, sizeof v);
        Text(listening ? ((frame / 15) % 2 ? "?" : "") : HotShow(v), x + 186, y, 2, listening ? kGold : on ? kWhite : kSoft);
    }
    CRow(7, 484, "RESET HOTKEYS", "PRESS A", false, r == 7, kSoft, frame);
    if (s_hcap >= 0) return "PRESS THE NEW KEY, WITH CTRL, SHIFT OR ALT IF YOU WANT. ESC: CANCEL. BACKSPACE: NONE.";
    if (r < 0) return "THE GAME'S KEYBOARD SHORTCUTS: PAUSE, FAST-FORWARD, SAVE STATES AND MORE.";
    if (r == 7) return "PUTS EVERY SHORTCUT BACK AS IT CAME.";
    return "A: CHANGE IT. A TAKEN SHORTCUT SWAPS WITH THIS ONE.";
}

static void DrawWho(Uint64 frame)
{
    BigTitle();
    Window(208, 264, 864, 360);
    char t[48];
    snprintf(t, sizeof t, "WHO IS PLAYER %d?", s_who_step + 1);
    TextS(t, 248, 296, 3, kGold);
    Text("PRESS A OR START ON YOUR CONTROLLER,", 248, 344, 2, kSoft);
    Text("OR ENTER ON THE KEYBOARD, OR CLICK A NAME.", 248, 368, 2, kSoft);
    int k = 0;
    for (int i = -1; i < s_npads && k < 5; ++i, ++k) {
        float y = 416 + k * 32;
        const char *name = i < 0 ? "KEYBOARD" : s_pads[i].name;
        Hit(240, y - 8, 800, 30, kHitWho, i, 0);
        bool p1 = s_who_step == 1 && (i < 0 ? SrcKeys(s_seat[0].src) : s_seat[0].src == kSrcPad && s_seat[0].inst == s_pads[i].id);
        bool last = i < 0 ? SrcKeys(s_seat[s_who_step].src) : s_seat[s_who_step].src == kSrcPad && s_seat[s_who_step].inst == s_pads[i].id;
        Fill(252, y + 2, 12, 12, p1 ? kMuted : (frame / 20) % 2 ? kGreen : (Col){52, 120, 64}, 255);
        TextFit(name, 288, y, 2, p1 ? kMuted : kWhite, 30);
        if (p1) Text("PLAYER 1", 1032 - TextW("PLAYER 1", 2), y, 2, kMuted);
        else if (last) Text("LAST TIME", 1032 - TextW("LAST TIME", 2), y, 2, kDim);
    }
    static const char *const h[][2] = {{"A", "I PLAY WITH THIS"}, {"B", "BACK"}};
    HintBar(h, 2);
}

static void DrawMenu(Uint64 frame)
{
    TextS("OPTIONS", 48, 40, 3, kGold);
    char gname[96];
    snprintf(gname, sizeof gname, "%s RECOMP", g_game.name);
    Text(gname, 48, 76, 2, kLilac);
    Window(48, 120, 360, 496);
    float bob = (frame / 10) % 2 ? 2.0f : 0.0f;
    for (int i = 0; i < s_nsec; ++i) {
        float y = 152 + i * (s_nsec > 8 ? 46 : 56);
        bool on = i == s_section;
        if (on) {
            Fill(68, y - 12, 320, 40, s_focus_right ? (Col){34, 44, 104} : kSel, 255);
            if (!s_focus_right) Cursor(76 + bob, y - 8, kGold);
        }
        Text(kSectionName[s_secs[i]], 112, y, 2, on ? kWhite : kDim);
        Hit(68, y - 12, 320, 40, kHitSection, i, 0);
    }
    Window(440, 120, 792, 496);
    char title[96];
    if (SEC() == kExtrasS && s_xpage >= 0) Ascii(s_x[s_xpage].label, title, sizeof title);
    else if (SEC() == kModsS && s_mpage >= 0) ModsTitle(title, sizeof title);
    else snprintf(title, sizeof title, "%s", kSectionName[SEC()]);
    for (char *c = title; *c; ++c) *c = (char)SDL_toupper(*c);
    TextS(title, 480, 152, 3, kGold);
    Fill(480, 188, 712, 4, kSel, 255);
    int n = 0;
    Opt *opts = SectionOpts(SEC(), &n);
    const char *help = NULL;
    switch (SEC()) {
    case kControls:
    {   /* the page is full: its help sits lower than the other sections' */
        const char *h = DrawControls(frame);
        Fill(480, 558, 712, 4, kSel, 255);
        Wrap(h, 480, 570, 44, 2, s_cap >= 0 || s_renaming ? kGold : kSoft, 22, 2);
        break;
    }
    case kHotkeysS:
    {
        const char *h = DrawHotkeys(frame);
        Fill(480, 554, 712, 4, kSel, 255);
        Wrap(h, 480, 566, 44, 2, s_hcap >= 0 ? kGold : kSoft, 22, 2);
        break;
    }
    case kExtrasS:
        help = DrawExtras(frame);
        break;
    case kModsS:
        DrawMods(frame);
        break;
    case kAbout:
    {
        char v[40];
        snprintf(v, sizeof v, "V%s", s_version);
        TextFit(gname, 480, 212, 2, kWhite, 36);
        Text(v, 1192 - TextW(v, 2), 212, 2, kGold);
        Wrap("A NATIVE PC PORT OF THE SNES GAME, BY MPOLIZEL. THE GAME'S OWN CODE WAS TURNED INTO C "
             "AND IS BUILT FOR WINDOWS FROM YOUR ROM, WITH NEW OPTIONS, EXTRAS AND THIS MENU. "
             "NO GAME DATA COMES WITH IT.", 480, 248, 44, 2, kSoft, 24, 5);
        Text("FRAMEWORK: SNESRECOMP BY MSTAN", 480, 376, 2, kDim);
        int r = s_focus_right ? s_row : -1;
        CRow(0, 416, "SOURCE ON GITHUB", "OPEN", false, r == 0, kLilac, frame);
        CRow(1, 452, "BUY ME A COFFEE", "OPEN", false, r == 1, kGold, frame);
        static char ah[220];
        if (r == 0) snprintf(ah, sizeof ah, "GITHUB.COM/%s: THE CODE, EVERY CHANGE, AND WHERE TO REPORT A PROBLEM.", g_game.repo);
        else if (r == 1) snprintf(ah, sizeof ah, "BUYMEACOFFEE.COM/MPOLIZEL. LIKE THESE PORTS? A COFFEE HELPS BRING THE NEXT SNES GAME TO NATIVE PC. THE GAME STAYS FREE.");
        else snprintf(ah, sizeof ah, "A ON A LINK OPENS IT IN YOUR BROWSER.");
        for (char *c = ah; *c; ++c) *c = (char)SDL_toupper(*c);
        Fill(480, 496, 712, 4, kSel, 255);
        Wrap(ah, 480, 512, 44, 2, kSoft, 24, 3);
        break;
    }
    default:
        DrawOptions(opts, n, frame);
        if (s_focus_right && n) help = opts[s_row].help;
        if (s_focus_right && opts == kVideo && s_row == kVidShader && kVideo[kVidShader].cur) {
            static char sh[300];     /* which file the filter is */
            snprintf(sh, sizeof sh, "FILE: %s", kVideo[kVidShader].store[kVideo[kVidShader].cur]);
            for (char *c = sh; *c; ++c) *c = (char)SDL_toupper(*c);
            help = sh;
        }
        if (s_focus_right && opts == kSystem && kSystem[s_row].kind == kAction && kSystem[s_row].cur == kActRom && s_rom[0])
            help = s_rom_msg;
        else if (!s_focus_right) {
            static char sl[200];
            if (SEC() == kSavesS) { SaveLabel(sl, sizeof sl); strcat(sl, ". THE GAME'S OWN BATTERY SAVE: IMPORT, DELETE OR FIND IT."); }
            help = SEC() == kVideoS ? "HOW THE GAME LOOKS. PRESS A TO CHANGE." :
                   SEC() == kSoundS ? "HOW THE GAME SOUNDS. PRESS A TO CHANGE." :
                   SEC() == kSystemS ? "HOW THE GAME STARTS AND SAVES." :
                   SEC() == kSavesS ? sl :
                   SEC() == kAssistS ? g_game.assist_note :
                   "NEW VERSIONS OF THE GAME. YOUR SAVES ARE ALWAYS KEPT.";
        } else if (opts == kVideo && kVideo[s_row].kind == kLocked) help = g_game.widescreen_note;
        if (SEC() == kUpdatesS && s_focus_right && s_row == 1 && SDL_GetAtomicInt(&s_chk_state) == 2 && s_chk_ok
            && VerVal(s_latest) > VerVal(s_version)) {
            char sk[48];
            IniGet(&s_upd, "Update", "SkipVersion", sk, sizeof sk);
            help = !SDL_strcasecmp(sk, s_latest) ? "YOU SKIPPED THIS VERSION. CLEAR SKIPPED VERSION BELOW TO GET IT." :
                   !kUpdates[0].cur ? "TURN ON CHECK ON START, THEN START THE GAME: IT OFFERS THE UPDATE." :
                                      "START THE GAME: IT OFFERS THE UPDATE RIGHT AWAY.";
        }
    }
    if (help) {
        float hy = n ? SDL_max(468.0f, RowY(n - 1, n) + 40) : 468.0f;
        int lines = (int)((604 - (hy + 20)) / 24);
        Fill(480, hy, 712, 4, kSel, 255);
        Wrap(help, 480, hy + 20, 44, 2, kSoft, 24, SDL_clamp(lines, 1, 4));
    }
    static const char *const k[][2] = {{"+", "CHOOSE"}, {"A", "OK"}, {"B", "BACK"}, {"L R", "SECTION"}, {"START", "PLAY"}};
    HintBar(k, 5);
}

static void DrawSetup(Uint64 frame)
{
    BigTitle();
    Window(208, 264, 864, 360);
    int st = SDL_GetAtomicInt(&s_prep_state);
    float bob = (frame / 10) % 2 ? 2.0f : 0.0f;
    if (st == 0) {
        TextS(s_update ? "NEW VERSION INSTALLED" : "FIRST-TIME SETUP", 248, 296, 3, kGold);
        Text(s_update ? "BUILD THE GAME ONCE MORE TO FINISH." : "THIS PORT IS BUILT FROM YOUR OWN CARTRIDGE.", 248, 340, 2, kSoft);
        char cy[96];
        if (s_update) snprintf(cy, sizeof cy, "YOUR SAVES AND SETTINGS ARE KEPT.");
        else snprintf(cy, sizeof cy, "CHOOSE YOUR %s (USA) ROM.", g_game.name);
        TextFit(cy, 248, 364, 2, kSoft, 48);
        static const char *rows[2] = {"CHOOSE ROM FILE", "BUILD THE GAME"};
        for (int i = 0; i < 2; ++i) {
            float y = 412 + i * 44;
            bool on = i == s_setup_row;
            Hit(228, y - 10, 824, 36, kHitSetup, i, 0);
            if (on) { Fill(228, y - 10, 824, 36, kSel, 255); Cursor(236 + bob, y - 8, kGold); }
            Col c = (i == 1 && !s_rom_ok) ? kMuted : on ? kWhite : kDim;
            Text(rows[i], 272, y, 2, c);
            if (i == 0) {
                char f[64];
                Ascii(s_rom[0] ? BaseName(s_rom) : "PRESS A", f, sizeof f);
                char b[40];
                if (strlen(f) > 24) snprintf(b, sizeof b, "%.21s...", f); else snprintf(b, sizeof b, "%s", f);
                Text(b, 1032 - TextW(b, 2), y, 2, s_rom[0] ? kWhite : kGold);
            }
        }
        if (s_rom[0]) {
            if (s_rom_ok) Check(248, 508);
            Text(s_rom_msg, s_rom_ok ? 284 : 248, 512, 2, s_rom_ok ? kGreen : kRed);
        }
        Text("NO GAME DATA COMES WITH THIS PACK.", 248, 556, 2, kDim);
        Text("BUILDING TAKES A FEW MINUTES, ONLY ONCE.", 248, 580, 2, kDim);
        static const char *const k[][2] = {{"+", "CHOOSE"}, {"A", "OK"}, {"B", "QUIT"}};
        HintBar(k, 3);
        return;
    }
    float frac;
    char step[128], log[4][128];
    SDL_LockMutex(s_prep_mx);
    frac = s_prep_frac;
    snprintf(step, sizeof step, "%s", s_prep_step);
    memcpy(log, s_prep_log, sizeof log);
    SDL_UnlockMutex(s_prep_mx);
    for (char *c = step; *c; ++c) *c = (char)SDL_toupper(*c);
    if (st == 1) {
        TextS("BUILDING THE GAME", 248, 296, 3, kGold);
        static const char *stages[5] = {"CHECK THE SETUP PACK", "READ YOUR ROM", "TURN THE GAME INTO C CODE", "COMPILE THE GAME", "READY TO PLAY"};
        static const float at[5] = {0.0f, 0.30f, 0.34f, 0.60f, 1.0f};
        for (int i = 0; i < 4; ++i) {
            float y = 340 + i * 30;
            bool done = frac >= at[i + 1], cur = !done && frac >= at[i];
            if (done) Check(248, y - 4);
            else if (cur && (frame / 15) % 2) Fill(252, y, 16, 16, kGold, 255);
            Text(stages[i], 288, y, 2, done ? kGreen : cur ? kWhite : kMuted);
        }
        int blocks = 32, lit = (int)(frac * blocks + 0.5f);
        for (int i = 0; i < blocks; ++i) Fill(248 + i * 24, 476, 18, 28, i < lit ? kGreen : (Col){38, 48, 96}, 255);
        char pc[16];
        snprintf(pc, sizeof pc, "%d%%", (int)(frac * 100 + 0.5f));
        Text(pc, 1032 - TextW(pc, 2), 520, 2, kWhite);
        char sb[48];
        snprintf(sb, sizeof sb, "%.34s%.*s", step, (int)(frame / 20 % 4), "...");
        Text(sb, 248, 520, 2, kSoft);
        Text("PLEASE WAIT. THIS HAPPENS ONLY ONCE.", 248, 572, 2, kDim);
        Fill(0, 640, W, 80, (Col){6, 6, 26}, 255);
        return;
    }
    if (st == 2) {
        TextS("READY TO PLAY!", 248, 296, 3, kGreen);
        Text("THE GAME WAS BUILT FROM YOUR ROM.", 248, 352, 2, kSoft);
        Text(s_update ? "THE UPDATE IS DONE." : "YOU WILL NOT SEE THIS SCREEN AGAIN.", 248, 376, 2, kSoft);
        if ((frame / 30) % 2 == 0) TextS("PRESS A", 248, 440, 3, kWhite);
        static const char *const k[][2] = {{"A", "CONTINUE"}};
        HintBar(k, 1);
        return;
    }
    TextS("THE BUILD STOPPED", 248, 296, 3, kRed);
    const char *why = s_prep_code == 2 ? "NO ROM WAS GIVEN." : s_prep_code == 3 ? "THE ROM IS NOT THE ONE THIS PORT NEEDS." :
                      s_prep_code == 4 ? "THE BUILD TOOLS COULD NOT BE SET UP (OFFLINE?)." :
                      s_prep_code == 5 ? "COMPILING THE GAME FAILED." : "THE SETUP COULD NOT RUN.";
    Text(why, 248, 344, 2, kSoft);
    int k2 = 0;
    for (int i = 0; i < 4; ++i) if (log[i][0]) { TextFit(log[i], 248, 384 + k2 * 26, 2, kDim, 50); ++k2; }
    Text("PRESS A TO TRY AGAIN.", 248, 572, 2, kWhite);
    static const char *const k[][2] = {{"A", "TRY AGAIN"}, {"B", "QUIT"}, {"START", "CLASSIC SETUP"}};
    HintBar(k, 3);
}

/* What the mouse does: moving over something selects it, a left click
 * presses A on it (or LEFT/RIGHT on a row's arrows), a right click is B and
 * the wheel moves up and down. kind: 0 move, 1 left click, 2 right click,
 * 3 wheel up, 4 wheel down. x, y are in the menu's 1280x720 space. */
static void Mouse(int kind, float x, float y)
{
    if (s_cap >= 0 || s_hcap >= 0 || s_renaming) {      /* waiting for a key or button */
        return;
    }
    if (kind == 2) { if (s_screen == kScrWho) WhoBack(); else Act(kBack); return; }
    if (kind == 3 || kind == 4) { if (s_screen != kScrWho) Act(kind == 3 ? kUp : kDown); return; }
    const HitR *h = NULL;
    for (int i = s_nhit_prev - 1; i >= 0; --i) {
        const HitR *t = &s_hits_prev[i];
        if (x >= t->x && x < t->x + t->w && y >= t->y && y < t->y + t->h) { h = t; break; }
    }
    if (!h) return;
    bool click = kind == 1;
    switch (h->kind) {
    case kHitKey: if (click) Act(h->a); break;
    case kHitTitle:
        if (s_title_row != h->a) { s_title_row = h->a; if (!click) SND_MOVE(); }
        if (click) Act(kOk);
        break;
    case kHitSetup:
        if (SDL_GetAtomicInt(&s_prep_state) != 0) { if (click) Act(kOk); break; }
        if (s_setup_row != h->a) { s_setup_row = h->a; if (!click) SND_MOVE(); }
        if (click) Act(kOk);
        break;
    case kHitSection:
        if (!click) break;
        if (h->a == s_section && !s_focus_right) { Act(kOk); break; }
        SetSection(h->a);
        s_focus_right = 0;
        SND_MOVE();
        break;
    case kHitRow: case kHitArrow:
    {
        int want = h->a + (SEC() == kModsS ? s_mtop : 0);
        if (!s_focus_right || s_row != want) {
            if (!s_focus_right) { s_ctrl_row = 1; s_hot_row = 0; }
            s_focus_right = 1;
            s_row = want;
            s_defaults_armed = 0;
            if (!click) SND_MOVE();
        }
        if (click) Act(h->kind == kHitArrow ? (h->b < 0 ? kLeft : kRight) : kOk);
        break;
    }
    case kHitCRow: case kHitCArrow:
    {
        int *row = SEC() == kControls ? &s_ctrl_row : SEC() == kHotkeysS ? &s_hot_row : &s_row;
        if (!s_focus_right || *row != h->a) { s_focus_right = 1; *row = h->a; if (!click) SND_MOVE(); }
        if (click) Act(h->kind == kHitCArrow ? (h->b < 0 ? kLeft : kRight) : kOk);
        break;
    }
    case kHitCell:
        if (!s_focus_right || s_ctrl_row != 2 + h->a || s_ctrl_col != h->b) {
            s_focus_right = 1; s_ctrl_row = 2 + h->a; s_ctrl_col = h->b;
            if (!click) SND_MOVE();
        }
        if (click) Act(kOk);
        break;
    case kHitHot:
        if (!s_focus_right || s_hot_row != h->a % 7 || s_hot_col != h->a / 7) {
            s_focus_right = 1; s_hot_row = h->a % 7; s_hot_col = h->a / 7;
            if (!click) SND_MOVE();
        }
        if (click) Act(kOk);
        break;
    case kHitWho:
        if (click) WhoPick(h->a < 0 ? NULL : &s_pads[h->a]);
        break;
    }
}

/* -------------------------------------------------------------- main ---- */
static void Shot(int k)
{
    SDL_Surface *s = SDL_RenderReadPixels(s_ren, NULL);
    if (!s) return;
    char p[1100];
    snprintf(p, sizeof p, "%s\\shot_%02d.bmp", SDL_getenv("SNESMENU_SHOTDIR"), k);
    SDL_SaveBMP(s, p);
    SDL_DestroySurface(s);
}

/* A newer setup pack unpacked over the game (the updater touches the setup
 * program for this): the game in build\ is still the old version. */
static bool Newer(const char *a, const char *b)
{
    WIN32_FILE_ATTRIBUTE_DATA fa, fb;
    return GetFileAttributesExA(a, GetFileExInfoStandard, &fa) && GetFileAttributesExA(b, GetFileExInfoStandard, &fb) &&
           CompareFileTime(&fa.ftLastWriteTime, &fb.ftLastWriteTime) > 0;
}

/* Where the game is: see the layouts at the top. */
static bool ResolveLayout(void)
{
    char p[1300], d[1300];
    snprintf(p, sizeof p, "%sbuild\\%s", s_base, g_game.exe);
    snprintf(d, sizeof d, "%ssnesrecomp", s_base);
    snprintf(s_setup_exe, sizeof s_setup_exe, "%s%s", s_base, g_game.exe);
    bool pack = Exists(d) && Exists(s_setup_exe);
    if (!pack) s_setup_exe[0] = 0;
    if (Exists(p) || pack) { snprintf(s_gamedir, sizeof s_gamedir, "%sbuild\\", s_base); s_update = pack && Exists(p) && Newer(s_setup_exe, p); return pack && (!Exists(p) || s_update); }
    snprintf(s_gamedir, sizeof s_gamedir, "%s", s_base);
    return false;
}

static void AfterSetup(void)
{
    LoadAllSettings();
    ModsInit();          /* the catalog comes with the build */
    BuildSections();
}

int main(int argc, char **argv)
{
    const char *script = SDL_getenv("SNESMENU_SCRIPT");
    s_test = script && SDL_getenv("SNESMENU_SHOTDIR");
    if (s_test) SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON, "1");        /* menu.rc: the icon on the title bar */
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON_SMALL, "1");  /* and on the taskbar */
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | (s_test ? 0 : SDL_INIT_AUDIO))) return 1;
    snprintf(s_base, sizeof s_base, "%s", SDL_GetBasePath());
    {
        static const char sub[] = "snesmenu\\";      /* a release keeps the menu in its own folder */
        size_t bl = strlen(s_base), sl = sizeof sub - 1;
        if (bl > sl && !SDL_strcasecmp(s_base + bl - sl, sub)) s_base[bl - sl] = 0;
    }
    s_pick_mx = SDL_CreateMutex();
    s_prep_mx = SDL_CreateMutex();

    snprintf(s_version, sizeof s_version, "%s", g_game.version);
    BuildSections();
    for (int s = 0; s < kSections; ++s) { int n; Opt *o = SectionOpts(s, &n); for (int i = 0; i < n; ++i) o[i].def = o[i].cur; }
    bool need_setup = ResolveLayout();
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--setup") && s_setup_exe[0]) need_setup = true;
        if (!strcmp(argv[i], "--rom") && i + 1 < argc) snprintf(s_rom_arg, sizeof s_rom_arg, "%s", argv[++i]);
    }
    const char *rl = SDL_getenv("RECOMPLAUNCHER");
    s_from_rl = rl && !strcmp(rl, "1");
    LoadAllSettings();
    LoadRomIdentity();
    /* SYSTEM > GAME ROM shows the ROM in use and if it is right; the setup
     * after an update starts from the ROM the player already gave */
    for (int i = 0; i < 2 && !s_rom_ok; ++i) {
        char rc[1300], line[1200] = "";
        snprintf(rc, sizeof rc, "%srom.cfg", i ? s_base : s_gamedir);
        size_t rn = 0;
        char *rt = (char *)SDL_LoadFile(rc, &rn);
        if (rt) { snprintf(line, sizeof line, "%.*s", (int)strcspn(rt, "\r\n"), rt); SDL_free(rt); }
        if (line[0] && Exists(line)) RomPicked(line);
    }
    if (s_rom_arg[0] && Exists(s_rom_arg)) RomPicked(s_rom_arg);   /* RecompLauncher's ROM */
    if (need_setup && s_rom_ok) s_setup_row = 1;
    char xp[1300];
    snprintf(xp, sizeof xp, "%sextras.ini", s_gamedir);
    if (g_game.extras) {
        _putenv_s(g_game.extras_env, xp);    /* the hack code keeps its choices beside the game */
        g_game.extras(&s_gi);
        s_x = s_gi.host_extras;
        s_nx = s_gi.num_host_extras;
    }
    ModsInit();
    BuildSections();
    size_t vn = 0;
    char vp[1100];
    snprintf(vp, sizeof vp, "%sVERSION", s_base);
    char *vt = (char *)SDL_LoadFile(vp, &vn);
    if (vt) { snprintf(s_version, sizeof s_version, "%.*s", (int)strcspn(vt, "\r\n"), vt); SDL_free(vt); }
    if (need_setup) s_screen = kScrSetup;

    const bool direct = !s_test && !need_setup && kSystem[0].cur && !(GetAsyncKeyState(VK_SHIFT) & 0x8000);
    s_win = SDL_CreateWindow(g_game.window, W, H, SDL_WINDOW_RESIZABLE | (s_test || direct ? SDL_WINDOW_HIDDEN : 0));
    s_ren = SDL_CreateRenderer(s_win, NULL);
    SDL_SetRenderVSync(s_ren, 1);
    SDL_SetRenderLogicalPresentation(s_ren, W, H, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    SDL_SetRenderDrawBlendMode(s_ren, SDL_BLENDMODE_BLEND);

    static Uint32 atlas[95 * 8 * 8];
    for (int c = 0; c < 95; ++c)
        for (int y = 0; y < 7; ++y)
            for (int x = 0; x < 7; ++x)
                if (kFont[c][y] & (0x40 >> x)) atlas[y * 95 * 8 + c * 8 + x] = 0xffffffffu;
    s_font = SDL_CreateTexture(s_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 95 * 8, 8);
    SDL_UpdateTexture(s_font, NULL, atlas, 95 * 8 * 4);
    SDL_SetTextureBlendMode(s_font, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(s_font, SDL_SCALEMODE_NEAREST);
    s_bg = SDL_CreateTexture(s_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, BGW, BGH);
    SDL_SetTextureScaleMode(s_bg, SDL_SCALEMODE_NEAREST);

    if (!s_test) {
        SDL_AudioSpec spec = {SDL_AUDIO_F32, 1, 32000};
        s_audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
        if (s_audio) SDL_ResumeAudioStreamDevice(s_audio);
    }

    if (direct) {               /* if the game cannot start, show the menu and why */
        s_direct = 1;
        LaunchGame();
        if (!s_status_timer && !s_paused) { SDL_Quit(); return 0; }
        s_direct = 0;
        SDL_ShowWindow(s_win);
    }

    const char *sp = script;
    int shot = 0, rep_btn = -1, prev_prep = 0;
    Uint64 rep_at = 0;
    for (Uint64 frame = 0; !s_quit; ++frame) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) {
                if (SDL_GetAtomicInt(&s_prep_state) == 1) Toast("PLEASE WAIT: THE GAME IS STILL BUILDING.");
                else s_quit = 1;
            }
            else if (e.type == SDL_EVENT_GAMEPAD_ADDED) { SDL_OpenGamepad(e.gdevice.which); RefreshPads(); }
            else if (e.type == SDL_EVENT_GAMEPAD_REMOVED) RefreshPads();
            else if (e.type == SDL_EVENT_MOUSE_MOTION || e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_WHEEL) {
                SDL_ConvertEventToRenderCoordinates(s_ren, &e);
                if (e.type == SDL_EVENT_MOUSE_MOTION) Mouse(0, e.motion.x, e.motion.y);
                else if (e.type == SDL_EVENT_MOUSE_WHEEL) { if (e.wheel.y) Mouse(e.wheel.y > 0 ? 3 : 4, e.wheel.mouse_x, e.wheel.mouse_y); }
                else if (e.button.button == SDL_BUTTON_LEFT) Mouse(1, e.button.x, e.button.y);
                else if (e.button.button == SDL_BUTTON_RIGHT) Mouse(2, e.button.x, e.button.y);
            }
            else if (s_renaming && (e.type == SDL_EVENT_TEXT_INPUT || e.type == SDL_EVENT_KEY_DOWN)) {
                /* naming a controller: letters, digits and a few signs, like the font */
                if (e.type == SDL_EVENT_TEXT_INPUT) {
                    for (const char *t = e.text.text; *t; ++t) {
                        size_t k = strlen(s_rename);
                        if (*t >= 32 && *t < 127 && k < 20) { s_rename[k] = (char)SDL_toupper(*t); s_rename[k + 1] = 0; }
                    }
                } else if (e.key.key == SDLK_BACKSPACE) {
                    size_t k = strlen(s_rename);
                    if (k) s_rename[k - 1] = 0;
                } else if (e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER || e.key.key == SDLK_ESCAPE) {
                    if (e.key.key != SDLK_ESCAPE && s_rename[0]) { ProfileRename(s_ctrl_player, s_rename); SND_OK(); }
                    else SND_BACK();
                    s_renaming = 0;
                    if (!s_test) SDL_StopTextInput(s_win);
                }
            } else if (s_hcap >= 0 && e.type == SDL_EVENT_KEY_DOWN) {
                /* a hotkey: the next key, with the modifiers held */
                SDL_Keycode kc = e.key.key;
                if (e.key.repeat || kc == SDLK_LCTRL || kc == SDLK_RCTRL || kc == SDLK_LSHIFT || kc == SDLK_RSHIFT ||
                    kc == SDLK_LALT || kc == SDLK_RALT || kc == SDLK_LGUI || kc == SDLK_RGUI) continue;
                if (kc == SDLK_ESCAPE) { s_hcap = -1; SND_BACK(); continue; }
                char v[64] = "";
                if (kc != SDLK_BACKSPACE) {
                    if (e.key.mod & SDL_KMOD_CTRL) strcat(v, "Ctrl+");
                    if (e.key.mod & SDL_KMOD_SHIFT) strcat(v, "Shift+");
                    if (e.key.mod & SDL_KMOD_ALT) strcat(v, "Alt+");
                    strncat(v, SDL_GetKeyName(kc), sizeof v - strlen(v) - 1);
                }
                HotSet(s_hcap, v);
                s_hcap = -1;
                SND_OK();
                rep_btn = -1;
            } else if (s_hcap >= 0 || s_renaming) {
                /* waiting for a key: nothing else moves */
            } else if (s_cap >= 0 && (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ||
                                    e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION)) {
                /* binding a button: the next key or controller button is it */
                const char *name = NULL;
                bool cancel = false;
                if (e.type == SDL_EVENT_KEY_DOWN) {
                    if (e.key.repeat) continue;
                    if (e.key.key == SDLK_ESCAPE) cancel = true;
                    else if (e.key.key == SDLK_BACKSPACE || e.key.key == SDLK_DELETE) name = "None";
                    else if (!s_cap_pad) name = SDL_GetScancodeName(e.key.scancode);
                } else if (s_cap_pad && e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
                    name = SdlPadName(e.gbutton.button);
                } else if (s_cap_pad && e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && e.gaxis.value > 24000) {
                    if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) name = "L2";
                    if (e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) name = "R2";
                }
                if (cancel) { s_cap = -1; SND_BACK(); }
                else if (name && name[0]) { Bind(s_ctrl_player, s_cap, s_cap_pad, name); s_cap = -1; SND_OK(); }
                rep_btn = -1;
            } else if (s_screen == kScrWho && e.type == SDL_EVENT_KEY_DOWN) {
                if (e.key.repeat) continue;
                SDL_Keycode kc = e.key.key;
                if (kc == SDLK_RETURN || kc == SDLK_KP_ENTER || kc == SDLK_SPACE || kc == SDLK_Z) WhoPick(NULL);
                else if (kc == SDLK_ESCAPE || kc == SDLK_BACKSPACE || kc == SDLK_X) WhoBack();
            } else if (s_screen == kScrWho && e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
                int b = e.gbutton.button;
                const Pad *d = PadById(e.gbutton.which);
                if ((b == SDL_GAMEPAD_BUTTON_SOUTH || b == SDL_GAMEPAD_BUTTON_START) && d) WhoPick(d);
                else if (b == SDL_GAMEPAD_BUTTON_EAST || b == SDL_GAMEPAD_BUTTON_BACK) WhoBack();
            } else if (e.type == SDL_EVENT_KEY_DOWN) {
                switch (e.key.key) {
                case SDLK_UP: Act(kUp); break;
                case SDLK_DOWN: Act(kDown); break;
                case SDLK_LEFT: Act(kLeft); break;
                case SDLK_RIGHT: Act(kRight); break;
                case SDLK_RETURN: case SDLK_Z: Act(kOk); break;
                case SDLK_ESCAPE: case SDLK_X: case SDLK_BACKSPACE: if (!e.key.repeat) Act(kBack); break;
                case SDLK_Q: case SDLK_PAGEUP: Act(kPrev); break;
                case SDLK_W: case SDLK_PAGEDOWN: Act(kNext); break;
                case SDLK_SPACE: if (!e.key.repeat) Act(kPlay); break;
                }
            } else if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
                int a = -1;
                switch (e.gbutton.button) {
                case SDL_GAMEPAD_BUTTON_DPAD_UP: a = kUp; break;
                case SDL_GAMEPAD_BUTTON_DPAD_DOWN: a = kDown; break;
                case SDL_GAMEPAD_BUTTON_DPAD_LEFT: a = kLeft; break;
                case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: a = kRight; break;
                case SDL_GAMEPAD_BUTTON_SOUTH: a = kOk; break;
                case SDL_GAMEPAD_BUTTON_EAST: a = kBack; break;
                case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: a = kPrev; break;
                case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: a = kNext; break;
                case SDL_GAMEPAD_BUTTON_START: a = kPlay; break;
                case SDL_GAMEPAD_BUTTON_BACK: a = kSelect; break;
                }
                if (a >= 0) { Act(a); if (a <= kRight) { rep_btn = a; rep_at = frame + 24; } }
            } else if (e.type == SDL_EVENT_GAMEPAD_BUTTON_UP) {
                rep_btn = -1;
            } else if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX || e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY)) {
                static int held[2];
                int ax = e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY, v = e.gaxis.value;
                int dir = v > 20000 ? 1 : v < -20000 ? -1 : 0;
                if (dir && !held[ax]) Act(ax ? (dir > 0 ? kDown : kUp) : (dir > 0 ? kRight : kLeft));
                held[ax] = dir;
            }
        }
        if (rep_btn >= 0 && frame >= rep_at) { Act(rep_btn); rep_at = frame + 6; }

        /* a dialog answered: hand the path to its owner on this thread */
        SDL_LockMutex(s_pick_mx);
        int who = s_pick_for;
        char picked[1200];
        snprintf(picked, sizeof picked, "%s", s_pick_path);
        s_pick_for = -1;
        SDL_UnlockMutex(s_pick_mx);
        if (who == kPickRom) { RomPicked(picked); s_setup_row = s_rom_ok ? 1 : 0; SND_OK(); }
        else if (who == kPickGameRom) {
            /* the game reads its ROM path from rom.cfg; only the right ROM goes there */
            char before[1200];
            snprintf(before, sizeof before, "%s", s_rom);
            RomPicked(picked);
            if (s_rom_ok) {
                char cfg[1300], line[1300];
                snprintf(cfg, sizeof cfg, "%srom.cfg", s_gamedir);
                snprintf(line, sizeof line, "%s\r\n", picked);
                if (!s_test || SDL_getenv("SNESMENU_SAVE")) SDL_SaveFile(cfg, line, strlen(line));
                Toast("THE GAME WILL USE THIS ROM.");
                SND_OK();
            } else {
                char m[200];
                snprintf(m, sizeof m, "%s", s_rom_msg);
                RomPicked(before);         /* keep showing the ROM in use */
                Toast(m);
                SND_BACK();
            }
        } else if (who == kPickSave) {
            SaveImport(picked);
            SND_OK();
        } else if (who == kPickShader) {
            Opt *sh = &kVideo[kVidShader];
            IniSet(&s_cfg, "Graphics", "Shader", picked);
            LoadOpt(sh);
            ShaderNeedsOpenGL(sh);
            SND_OK();
        }
        else if (who == kPickMod) ModsInstall(picked);
        else if (who >= 0 && who < s_nx) { s_x[who].set_path(picked); SND_OK(); }

        int prep = SDL_GetAtomicInt(&s_prep_state);
        if (prep == 2 && prev_prep != 2) { ResolveLayout(); AfterSetup(); }
        prev_prep = prep;

        while (sp && *sp) {          /* test script: "frame:action,..." */
            const char *tok = sp;
            int f = atoi(sp);
            if ((Uint64)f > frame) break;
            const char *c = strchr(sp, ':');
            if (!c) { sp = NULL; break; }
            char act[40] = "";
            int k = 0;
            for (++c; *c && *c != ',' && k < 39; ++c) act[k++] = *c;
            act[k] = 0;
            sp = *c ? c + 1 : c;
            static const char *names[] = {"up", "down", "left", "right", "a", "b", "l", "r", "start", "select"};
            for (int i = 0; i < 10; ++i) if (!strcmp(act, names[i])) Act(i);
            if (!strcmp(act, "quit")) s_quit = 1;
            /* the who-plays screen and binding: "kbd" is ENTER on the keyboard,
             * "padN" A on fake controller N, "key=NAME" / "btn=NAME" a key or button */
            if (!strcmp(act, "kbd") && s_screen == kScrWho) WhoPick(NULL);
            if (!strncmp(act, "pad", 3) && s_screen == kScrWho && atoi(act + 3) < s_npads) WhoPick(&s_pads[atoi(act + 3)]);
            if (!strncmp(act, "hot=", 4) && s_hcap >= 0) { HotSet(s_hcap, act + 4); s_hcap = -1; }
            if (!strncmp(act, "name=", 5) && s_renaming) { ProfileRename(s_ctrl_player, act + 5); s_renaming = 0; }
            if (!strncmp(act, "pick=", 5)) SDL_setenv_unsafe("SNESMENU_PICK", act + 5, 1);   /* what the next file dialog returns */
            if ((!strncmp(act, "key=", 4) || !strncmp(act, "btn=", 4)) && s_cap >= 0) {
                Bind(s_ctrl_player, s_cap, s_cap_pad, act + 4);
                s_cap = -1;
            }
            if (!strncmp(act, "click=", 6) || !strncmp(act, "move=", 5)) {
                const char *q = strchr(act, '=') + 1;
                float mx = (float)atof(q), my = strchr(q, 'x') ? (float)atof(strchr(q, 'x') + 1) : 0;
                Mouse(act[0] == 'c' ? 1 : 0, mx, my);
            }
            if (!strcmp(act, "rclick")) Mouse(2, 0, 0);
            if (!strcmp(act, "wheelup")) Mouse(3, 0, 0);
            if (!strcmp(act, "wheeldown")) Mouse(4, 0, 0);
            if (!strcmp(act, "prepdone")) SDL_SetAtomicInt(&s_prep_state, 2);
            if (!strcmp(act, "shot")) shot = (shot + 1) | 0x100;
            if (!strcmp(act, "waitbuild") && SDL_GetAtomicInt(&s_prep_state) == 1) { sp = tok; break; }
        }

        s_angle += (s_angle_target - s_angle) * 0.06f;
        s_drive += 0.25f;
        if (s_fade > 0) s_fade = SDL_max(0.0f, s_fade - 0.05f);

        SDL_SetRenderDrawColor(s_ren, 0, 0, 0, 255);
        SDL_RenderClear(s_ren);
        DrawBackdrop(frame);
        s_nhit = 0;
        if (s_screen == kScrWho) DrawWho(frame);
        else if (s_screen == kScrSetup) DrawSetup(frame);
        else if (s_screen == kScrTitle) DrawTitle(frame);
        else DrawMenu(frame);
        if (s_status_timer > 0) {
            --s_status_timer;
            Fill(0, 604, W, 36, (Col){40, 56, 140}, 255);
            Text(s_status, 48, 614, 2, kWhite);
        }
        memcpy(s_hits_prev, s_hits, sizeof(HitR) * s_nhit);
        s_nhit_prev = s_nhit;
        if (s_fade > 0) Fill(0, 0, W, H, (Col){0, 0, 0}, (Uint8)(s_fade * 255));
        if (shot & 0x100) { shot &= 0xff; Shot(shot); }
        SDL_RenderPresent(s_ren);
        if (s_test) SDL_Delay(1);
    }
    SDL_Quit();
    return 0;
}
