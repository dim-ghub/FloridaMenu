/* Pad state for features that steer the player (input.c). */
#pragma once
#include <stdint.h>

/* The first connected pad plus the keyboard, as the game would see them
 * while the menu is closed. Sticks -1..1 (up positive). */
typedef struct game_pad {
    float lx, ly, rx, ry;
    uint32_t buttons; /* the VIctory bits: LB 0x400, RB 0x800, L3 0x1000, X 0x10, ... */
    float lt, rt;     /* triggers, 0..1 */
} game_pad;

enum { GP_X = 0x10, GP_LB = 0x400, GP_RB = 0x800, GP_L3 = 0x1000 };

void input_game_pad(game_pad *out);
/* While on, the left stick, LB, RB and L3 don't reach the game (No clip
 * steers with them). */
void input_hold_move(int on);
/* Whether input_hold_move is on. */
int input_holding_move(void);
/* Self-test: act as if the stick and buttons were held for `ms`. */
void input_test_pad(float lx, float ly, uint32_t buttons, int ms);
/* Self-test: press these buttons on pad slot 0 for the game itself for `ms`. */
void input_press_game(uint32_t buttons, int ms);
/* Holds LT / RT fully for the given milliseconds (0: release). */
void input_press_triggers(int lt_ms, int rt_ms);
/* Hotkeys pressed since the last call (R3 held, menu closed): bit i is
 * option i of the Hotkeys rows (Up, Down, Left, Right, X, Y, B, A, LB, RB). */
uint32_t input_take_hotkeys(void);
/* Settings > Open menu: left button (D-pad Right, Left, Up, Down, LB, LT, L3)
 * and right button (R3, RB, RT, X, Y), by option index. Default 0 / 1. */
void input_set_open_buttons(int left, int right);
uint32_t input_open_buttons(void); /* the pad bits that open it */
