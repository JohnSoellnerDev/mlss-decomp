#ifndef GUARD_MENU_GAME_OVER_SCREEN_H
#define GUARD_MENU_GAME_OVER_SCREEN_H

#include "global.h"

struct GameOver;
struct Task;

struct GameOver *game_over_init(struct GameOver *screen, u8 prio, const u8 *tag, u8 style);
void game_over_update(struct GameOver *screen);
void game_over_draw_task_update(struct Task *task);
void game_over_destroy(struct GameOver *screen, u32 flags);
struct Task *game_over_draw_task_init(struct Task *obj, u8 prio, const u8 *tag);

#endif /* GUARD_MENU_GAME_OVER_SCREEN_H */
