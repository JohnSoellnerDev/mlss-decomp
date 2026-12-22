#ifndef GUARD_SCENE_SCENE_OBJ_STATE_H
#define GUARD_SCENE_SCENE_OBJ_STATE_H

#include "global.h"
#include "struct/stack_arg.h"

struct FieldObj;
struct Room;

/* Scene object state helpers: unload, state and flag setters, palette and table loads, tile DMA, entry
 * sprites and frame handler slots. */

void room_start_minigame(struct Room *obj);
void room_request_minigame(struct Room *obj, s32 slot);
void room_request_shop(struct Room *obj, u32 buying, u32 shop);
void room_request_map(struct Room *obj);
void room_request_save_menu(struct Room *obj);
void room_open_menu_after_battle(struct Room *obj);
void room_request_menu(struct Room *obj, u32 menuId);
void room_restore_palettes(struct Room *obj);
void room_keep_palettes(struct Room *obj, u32 maskHi, u16 maskLo);
void room_resume_fade(struct Room *obj, s32 value);
void room_hold_fade(struct Room *obj);
void room_fade_palettes(struct Room *obj, u32 loadBlocks, u32 p2, u16 p3, u16 p5, u16 p6);
void room_circle_wipe_done(void *shape);
void room_destroy_entries(struct Room *obj);
void room_revive_enemies(struct Room *obj);
void room_load_tile_maps(struct Room *obj);
void room_load_tiles(struct Room *obj, u16 bank);
void room_copy_shared_tiles(struct Room *obj);
void room_load_shared_tile_maps(struct Room *obj);
void room_load_shared_tiles(struct Room *obj);
void room_place_popups(struct Room *obj);
void room_hide_popups(struct Room *obj);
void room_show_popup_above(struct Room *obj, struct FieldObj *desc, u32 count, ByteArg flag, s32 offset,
                           ByteArg flagB);
void room_stop_waves(struct Room *obj);
void room_restart_waves(struct Room *obj);
void room_start_waves(struct Room *obj, s32 flag);
void room_take_control(struct Room *obj);
void room_give_control(struct Room *obj);
void play_buzzer(struct Room *obj);
void set_vblank_handler(void (*handler)(void), u32 slot);
void reset_vblank_handlers(void);
void run_vblank_handlers(void);
void room_init_buttons(struct Room *obj);

#endif /* GUARD_SCENE_SCENE_OBJ_STATE_H */
