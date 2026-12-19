/* MODS for the SNES-style menu: the framework's mod catalog (mod_runtime.cpp,
 * compiled into the menu as into the game). The menu only edits the catalog:
 * the game reads mods/preloaded/state.toml when it starts and activates what
 * is on there. What the catalog asks of the running game is not here. */
#include <stddef.h>
extern "C" {
#include "content_variant.h"
}

/* No coverage capture in the menu. */
extern "C" void tier2_capture_set_selection(int) {}
extern "C" int tier2_capture_exposed(void) { return 0; }
extern "C" int tier2_capture_enabled(void) { return 0; }
extern "C" const char *tier2_capture_setting_source(void) { return ""; }
/* Content variants are programs the game swaps in; the menu has none. */
extern "C" const SnesContentVariant *snes_variant_register_declared(const SnesVariantDecl *) { return NULL; }
extern "C" void snes_variant_clear_declared(void) {}
