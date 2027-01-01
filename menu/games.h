/* games.h: what the menu needs to know about each SNES port. One menu source,
 * one GameDef per game; build.bat picks it with /DGAME_<ID>.
 *
 * Everything here mirrors what the game's classic launcher shows (see each
 * repo's src/main.c, SnesDesktopHostGame): players, the SRAM saves panel,
 * the game's own EXTRAS (hacks, MSU-1) and Assist Tools (cheats.ini). */
#pragma once
#include <stdint.h>
#include "recomp_launcher.h"

typedef struct { Uint8 r, g, b; } Col;

typedef struct AssistRow {      /* one row of ASSIST, kept in cheats.ini */
    const char *key, *label, *help;
    const char *const *choices;  /* NULL: OFF / ON */
    int n;
} AssistRow;

typedef struct GameDef {
    const char *title1, *title2;   /* the big title: one line, or two */
    const char *name;              /* in sentences ("CHOOSE YOUR ... ROM") */
    const char *window;            /* the window's title */
    const char *exe;               /* the game's executable */
    const char *repo;              /* GitHub owner/name, for CHECK NOW */
    const char *version;           /* when no VERSION file sits beside the menu */
    uint32_t crc;                  /* USA ROM CRC32, when no rom_identity.txt */
    int players;                   /* 1 or 2 */
    int (*player_count)(void);     /* players that depend on a hack (SCIV co-op) */
    const char *p2_hint;           /* CONTROLS, when player 2 is off */
    const char *sram;              /* the battery save, or NULL: no SAVES section */
    const char *extras_env;        /* the variable the extras code reads its ini from */
    void (*extras)(RecompLauncherCGameInfo *);
    const char *const *extras_tag; /* short names on the title screen */
    const AssistRow *assist;       /* ASSIST rows, or NULL */
    int nassist;
    const char *assist_note;
    const char *widescreen_note;   /* a WIDESCREEN row shown as unavailable */
    Col bar, bar_dark, floor;      /* the title's underline and the Mode 7 floor */
} GameDef;

#if defined(GAME_SCIV)
#include "sciv_patches.h"
static const char *const kTags[] = {"CO-OP", "UNCENSORED", "MSU-1"};
static int ScivPlayers(void) { return ScivPatchesPlayerCount(); }
static const GameDef g_game = {
    "SUPER CASTLEVANIA IV", NULL, "SUPER CASTLEVANIA IV", "Super Castlevania IV Recomp",
    "SuperCastlevaniaIvSNESRecomp.exe", "mpolizel/SCIVRecomp", "0.2.1", 0xb64ffb12u,
    1, ScivPlayers, "ONE PLAYER GAME. TURN ON CO-OP IN EXTRAS FOR PLAYER 2.", NULL,
    "SCIV_EXTRAS_INI", ScivPatchesConfigureLauncher, kTags, NULL, 0, NULL, NULL,
    {176, 40, 40}, {96, 16, 16}, {104, 52, 144},
};
#elif defined(GAME_BT)
#include "bt_extras.h"
static const char *const kTags[] = {"MSU-1"};
static const GameDef g_game = {
    "BATTLETOADS", "IN BATTLEMANIACS", "BATTLETOADS IN BATTLEMANIACS", "Battletoads in Battlemaniacs Recomp",
    "BattletoadsInBattlemaniacsSNESRecomp.exe", "mpolizel/BTTSNESRecomp", "0.2.3", 0x617ac925u,
    2, NULL, NULL, NULL,
    "BT_EXTRAS_INI", BtExtrasConfigureLauncher, kTags, NULL, 0, NULL, NULL,
    {56, 152, 64}, {24, 80, 32}, {72, 120, 64},
};
#elif defined(GAME_DS)
static const GameDef g_game = {
    "DESERT STRIKE", NULL, "DESERT STRIKE", "Desert Strike Recomp",
    "DesertStrikeSNESRecomp.exe", "mpolizel/DSSNESRecomp", "0.2.0", 0x4ce26787u,
    1, NULL, "ONE PLAYER GAME.", NULL,
    NULL, NULL, NULL, NULL, 0, NULL, NULL,
    {200, 152, 64}, {112, 80, 24}, {136, 104, 56},
};
#elif defined(GAME_DKC)
static const GameDef g_game = {
    "DONKEY KONG COUNTRY", NULL, "DONKEY KONG COUNTRY", "Donkey Kong Country Recomp",
    "DonkeyKongCountrySNESRecomp.exe", "mpolizel/DK1SNESRecomp", "0.2.2", 0xc946dca0u,
    2, NULL, NULL, "saves/save.srm",
    NULL, NULL, NULL, NULL, 0, NULL, NULL,
    {200, 120, 40}, {104, 56, 16}, {96, 80, 40},
};
#elif defined(GAME_DKC2)
static const GameDef g_game = {
    "DONKEY KONG COUNTRY 2", NULL, "DONKEY KONG COUNTRY 2", "Donkey Kong Country 2 Recomp",
    "DonkeyKongCountry2SNESRecomp.exe", "mpolizel/DK2SNSRecomp", "0.2.3", 0x006364dbu,
    2, NULL, NULL, "saves/save.srm",
    NULL, NULL, NULL, NULL, 0, NULL, NULL,
    {176, 48, 56}, {96, 20, 28}, {112, 64, 56},
};
#elif defined(GAME_DKC3)
static const GameDef g_game = {
    "DONKEY KONG COUNTRY 3", NULL, "DONKEY KONG COUNTRY 3", "Donkey Kong Country 3 Recomp",
    "DonkeyKongCountry3SNESRecomp.exe", "mpolizel/DK3SNESRecomp", "0.2.3", 0x448eec19u,
    2, NULL, NULL, "saves/save.srm",
    NULL, NULL, NULL, NULL, 0, NULL, NULL,
    {64, 136, 200}, {24, 64, 112}, {64, 104, 80},
};
#elif defined(GAME_FB)
static const GameDef g_game = {
    "FLASHBACK", "THE QUEST FOR IDENTITY", "FLASHBACK", "Flashback: The Quest for Identity Recomp",
    "FlashbackTheQuestForIdentitySNESRecomp.exe", "mpolizel/FBSNESRecomp", "0.1.8", 0x1e6acebau,
    1, NULL, "ONE PLAYER GAME.", NULL,
    NULL, NULL, NULL, NULL, 0, NULL, NULL,
    {64, 168, 184}, {24, 88, 104}, {56, 88, 120},
};
#elif defined(GAME_KSS)
static const GameDef g_game = {
    "KIRBY SUPER STAR", NULL, "KIRBY SUPER STAR", "Kirby Super Star Recomp",
    "KirbySuperStarSNESRecomp.exe", "mpolizel/KSSSNESRecomp", "0.1.8", 0x89d0f7dcu,
    2, NULL, NULL, "saves/save.srm",
    NULL, NULL, NULL, NULL, 0, NULL, NULL,
    {232, 104, 160}, {136, 40, 88}, {136, 72, 128},
};
#elif defined(GAME_SF2T)
static const GameDef g_game = {
    "STREET FIGHTER II", "TURBO", "STREET FIGHTER II TURBO", "Street Fighter II Turbo Recomp",
    "StreetFighterIiTurboSNESRecomp.exe", "mpolizel/SFIITRecomp", "0.1.9", 0xa45cadd6u,
    2, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, 0, NULL, NULL,
    {224, 120, 32}, {128, 56, 8}, {120, 72, 64},
};
#elif defined(GAME_SMK)
static const GameDef g_game = {
    "SUPER MARIO KART", NULL, "SUPER MARIO KART", "Super Mario Kart Recomp",
    "SuperMarioKartSNESRecomp.exe", "mpolizel/SMKSNESRecomp", "0.2.2", 0xcd80db86u,
    2, NULL, NULL, "saves/save.srm",
    NULL, NULL, NULL, NULL, 0, NULL, NULL,
    {216, 48, 40}, {120, 16, 16}, {96, 96, 112},
};
#elif defined(GAME_SMW2)
#include "smw2_extras.h"
static const char *const kTags[] = {"FAN HACK", "MSU-1"};
/* The Assist Tools page (smw2_cheats.c): same keys, labels and choices. */
static const char *const kYoshiColors[] = {
    "STAGE'S OWN", "GREEN", "PINK", "YELLOW", "LIGHT BLUE", "PURPLE", "BROWN", "RED", "DARK BLUE",
};
static const char *const kStages[] = {
    "OFF",
    "1-1", "1-2", "1-3", "1-4", "1-5", "1-6", "1-7", "1-8", "EXTRA 1",
    "2-1", "2-2", "2-3", "2-4", "2-5", "2-6", "2-7", "2-8", "EXTRA 2",
    "3-1", "3-2", "3-3", "3-4", "3-5", "3-6", "3-7", "3-8", "EXTRA 3",
    "4-1", "4-2", "4-3", "4-4", "4-5", "4-6", "4-7", "4-8", "EXTRA 4",
    "5-1", "5-2", "5-3", "5-4", "5-5", "5-6", "5-7", "5-8", "EXTRA 5",
    "6-1", "6-2", "6-3", "6-4", "6-5", "6-6", "6-7", "6-8", "EXTRA 6",
};
static const AssistRow kAssist[] = {
    {"InfiniteLives", "INFINITE LIVES", "LOSING A LIFE NEVER LOWERS THE LIFE COUNTER.", NULL, 2},
    {"KeepStarsWhenHit", "STARS NEVER GO DOWN",
     "THE STAR COUNTDOWN DOES NOT RUN WHILE BABY MARIO FLOATS AWAY, AND STARS ABOVE 10 STAY.", NULL, 2},
    {"KeepItems", "ITEMS ARE NOT USED UP", "USING AN ITEM FROM THE PAUSE MENU KEEPS IT.", NULL, 2},
    {"FullStars", "ALWAYS 30 STARS", "THE STAR COUNTDOWN STAYS AT 30.", NULL, 2},
    {"YoshiColor", "YOSHI'S COLOR", "PAINT YOSHI IN ANY COLOR, IN EVERY STAGE.", kYoshiColors, 9},
    {"StageSelect", "STAGE SELECT",
     "ANY STAGE YOU ENTER FROM THE WORLD MAP STARTS THIS STAGE INSTEAD. FINISHING IT COUNTS FOR THAT STAGE IN YOUR SAVE.",
     kStages, 49},
};
static const GameDef g_game = {
    "SUPER MARIO WORLD 2", "YOSHI'S ISLAND", "YOSHI'S ISLAND", "Super Mario World 2: Yoshi's Island Recomp",
    "SuperMarioWorld2YoshisIslandSNESRecomp.exe", "mpolizel/SMW2Recomp", "0.2.12", 0xd138f224u,
    1, NULL, "ONE PLAYER GAME.", "saves/save.srm",
    "SMW2_EXTRAS_INI", Smw2ExtrasConfigureLauncher, kTags, kAssist, 6,
    "CHEATS FOR THE USA 1.0 GAME, KEPT IN CHEATS.INI. A SAVE MADE WHILE ONE IS ON KEEPS ITS EFFECT.",
    "TEMPORARILY UNAVAILABLE: IN 16:9 SOME STAGES ARE NOT DRAWN CORRECTLY (THE END OF STAGE 1-1). IT COMES BACK ONCE THAT IS FIXED.",
    {88, 184, 72}, {32, 104, 32}, {72, 128, 80},
};
#elif defined(GAME_TSBN)
static const GameDef g_game = {
    "THE SIMPSONS", "BART'S NIGHTMARE", "BART'S NIGHTMARE", "The Simpsons: Bart's Nightmare Recomp",
    "TheSimpsonsBartsNightmareSNESRecomp.exe", "mpolizel/TSBNSNESRecomp", "0.1.9", 0xed1c03c2u,
    1, NULL, "ONE PLAYER GAME.", NULL,
    NULL, NULL, NULL, NULL, 0, NULL, NULL,
    {240, 200, 48}, {144, 112, 16}, {104, 72, 136},
};
#else
#error "build with /DGAME_<ID>: SCIV BT DS DKC DKC2 DKC3 FB KSS SF2T SMK SMW2 TSBN"
#endif
