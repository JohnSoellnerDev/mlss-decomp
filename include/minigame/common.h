#ifndef GUARD_MINIGAME_COMMON_H
#define GUARD_MINIGAME_COMMON_H

#include "global.h"
#include "system/fade_task.h"
#include "system/heap.h"

struct Banner;
struct MiniObj;
struct MiniObjList;
struct MissMarks;
struct NumberLabel;
struct Scroller;
struct Timer;

u32 *game_flag_word(u16 flagId);
bool game_flag_get(u16 flagId);
void game_flag_set(u16 flag, u8 value);

/* How MiniObj::move_to moves: at one speed, or starting and ending slowly */
#define MOVE_STEADY false
#define MOVE_EASED  true

u8 script_gate_is_closed(u16 mask);
void script_gates_open_all(void);
void palette_fill(u16 color);
void vram_load_packed(const u8 *src, void *dst);

#define MINIGAME_FADE_FRAMES 32

#endif /* GUARD_MINIGAME_COMMON_H */
