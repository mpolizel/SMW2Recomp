/* The hack code (sciv_patches.c) also builds the patched ROM and drives the
 * MSU-1 player inside the game. The menu only uses its settings and checks,
 * so the emulator pieces those other paths name are stubs here. */
#include <stdbool.h>
#include <stdint.h>
uint8_t g_ram[0x20000];
bool msu1_enabled(void) { return false; }
void msu1_write(uint16_t reg, uint8_t val) { (void)reg; (void)val; }
