/*
 * Super Mario World 2 Yoshis Island — per-game runtime glue.
 *
 * THIS FILE IS THE PORT. Everything else the scaffold produced is layout,
 * build wiring, and packaging; this is where the actual work happens.
 *
 * The framework does not, and cannot, drive an arbitrary SNES game on its
 * own. Two responsibilities always land on the game host:
 *
 *   1. Deciding what "one frame" means for THIS title, and returning from
 *      run_frame() at that boundary. A real ROM's reset vector never
 *      returns — it enters a main loop that waits on vblank — so somebody
 *      has to choose the yield point.
 *   2. Delivering NMI/IRQ at the hardware edge (see
 *      snesrecomp/docs/FRAME_MODEL_HOSTS.md).
 *
 * A new port starts on the framework's beam-aligned driver
 * (runner/src/beam_frame_driver.h): one frame is one PPU field, cut at the
 * beam's vblank edge; interrupts -- raster splits and a coprocessor's IRQ
 * line -- are taken where the beam latches them; parked time still runs the
 * beam, APU and coprocessors; and the field is rasterized from the raster
 * journal with real HDMA. It is the framework's, so a fix to it reaches this
 * port on a submodule pull.
 *
 * This file used to hold its own copy of a simpler driver: frames measured
 * from wherever the CPU last stopped, NMI delivered at an arbitrary beam
 * position, the field drawn with end-of-frame register state. A game that
 * uploads in vblank between INIDISP=$80 and $0F flickered black, and one
 * that chains raster splits fell apart. Replace these calls only for what
 * the driver does not do; MetalWarriorsSNESRecomp's src/mw_rtl.c and
 * GundamWingEndlessDuelSNESRecomp's src/game_rtl.c are developed examples of
 * title-specific drivers.
 */

#include "game_rtl.h"

#include "beam_frame_driver.h"
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "cpu_state.h"
#include "snes/interp_bridge.h"
#include "snes/snes.h"
#include "smw2_achievements.h"

/* Save states carry the CPU's place too, not only memory.
 *
 * The guest blob alone says nothing about where the CPU was: a state loaded
 * in a running session resumed at that session's place, so one saved in a
 * level and loaded during a cutscene ran the cutscene's code over the
 * level's memory and went off the rails. The framework's execution chunk
 * (CPU registers, the interpreter's resume point, beam and APU pacing, the
 * same residue rewind uses) is appended after the guest blob; a state
 * without it, from an earlier release, still loads as before. */
static void GameStateSaveExtra(struct SaveLoadInfo *sli)
{
    RtlSaveExecutionState(sli);
}

static bool s_state_has_execution;

static void GameStateLoadExtra(struct SaveLoadInfo *sli, uint32_t version)
{
    (void)version;
    s_state_has_execution = RtlLoadExecutionState(sli);
}

static void GameStateLoaded(uint32_t version)
{
    (void)version;
    if (s_state_has_execution)
        RtlApplyExecutionState();
    s_state_has_execution = false;
    /* Run-Ahead restores the same moment every frame; only a real load counts. */
    if (!RtlIsRollbackLoad())
        Smw2AchStateLoaded();
}

void GameRunOneFrame(void)
{
    snes_beam_frame_driver_run_frame();
}

void GameDrawPpuFrame(void)
{
    snes_beam_frame_driver_draw_ppu_frame();
}

void GameSessionReset(void)
{
    /* Rematch / soft-return: clear anything that must not survive a new
     * session. recomp-ai-rules/NETPLAY.md §3 — sticky state that "has always
     * been fine" is the usual desync culprit, because single-player never
     * re-enters the boot path twice in one process. */
    snes_beam_frame_driver_reset();
}

/* The Reset hotkey (Ctrl+R by default). RtlReset clears the machine but not
 * the CPU's place in the program: the driver and the interpreter both kept the
 * old resume point, so the game went on from there over zeroed memory and the
 * screen stayed black. Put the CPU back at power-on, so the next frame boots
 * from the reset vector. Its clocks restart at 0 with the coprocessors', which
 * cart_reset has just zeroed: left running, an SA-1 or Super FX would first
 * catch up on the whole session. The battery RAM is not touched. */
static void GameHardwareReset(void)
{
    cpu_state_init(&g_cpu, g_ram);
    interp_bridge_set_master_deadline(0);
    interp_bridge_set_lle_resume_pc(0);
    interp_bridge_reset_dynamic_cache();
    (void)interp_bridge_lle_took_wai();         /* reading clears the latch */
    (void)interp_bridge_lle_took_quiescent();
    snes_beam_frame_driver_reset();
    rtl_reset_host_pacing();                    /* anchored to the new clock */
    g_snes->beamMasterLast = g_cpu.master_cycles;
}

const RtlGameInfo kGameInfo = {
    .title = "supermarioworld2yoshisisland",
    .initialize = NULL,
    .run_frame = &GameRunOneFrame,
    .draw_ppu_frame = &GameDrawPpuFrame,
    .save_name_prefix = "save",
    .session_reset = &GameSessionReset,
    .hardware_reset = &GameHardwareReset,
    .state_save_extra = &GameStateSaveExtra,
    .state_load_extra = &GameStateLoadExtra,
    .on_state_loaded = &GameStateLoaded,
};
