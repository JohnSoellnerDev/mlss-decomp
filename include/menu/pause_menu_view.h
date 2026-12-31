#ifndef GUARD_MENU_PAUSE_MENU_VIEW_H
#define GUARD_MENU_PAUSE_MENU_VIEW_H

#include "global.h"

#include "struct/task.h"
struct PauseMenu;
struct Task;

void tilemap_fill_block(void *unused, u16 *map, s32 x, s32 y, s32 w, s32 h, u16 start, u8 mode);
u32 vram_addr_to_tile_num(u32 unused, u32 addr);

bool unpack_queue_empty(void);

void window_v_follow(void *unused, s16 value, u8 index);

/* Draws the sprites of the pause menu */
class PauseMenuView : public Task
{
public:
    PauseMenuView(u8 prio, const char *tag);
    virtual void run();
};

#endif /* GUARD_MENU_PAUSE_MENU_VIEW_H */
