#pragma once
#include <stdint.h>

/* Sticks are -1..1 (up positive); triggers are 0..1. */
typedef struct game_pad {
    float lx, ly, rx, ry;
    uint32_t buttons;
    float lt, rt;
} game_pad;

enum { GP_X = 0x10, GP_LB = 0x400, GP_RB = 0x800, GP_L3 = 0x1000 };

void input_game_pad(game_pad *out);
/* Suppresses left stick, LB, RB, and L3 from reaching the game. */
void input_hold_move(int on);
int input_holding_move(void);
void input_test_pad(float lx, float ly, uint32_t buttons, int ms);
void input_press_game(uint32_t buttons, int ms);
/* Hold LT/RT for ms (0 releases, <0 leaves unchanged). */
void input_press_triggers(int lt_ms, int rt_ms);
/* Bitmask of R3+button hotkeys pressed since last call (Up/Down/Left/Right/X/Y/B/A/LB/RB). */
uint32_t input_take_hotkeys(void);
/* Open-menu combo by option index: left (R/L/U/D/LB/LT/L3), right (R3/RB/RT/X/Y). */
void input_set_open_buttons(int left, int right);
uint32_t input_open_buttons(void);
