#ifndef GUARD_FIELD_ROOM_STATE_H
#define GUARD_FIELD_ROOM_STATE_H

#include "global.h"
#include "struct/field_obj.h"
#include "struct/room.h"
#include "struct/stack_arg.h"
#include "struct/unpack_job.h"
#include "struct/vtable.h"
#include "system/heap.h"
#include "system/ram_routines.h"

extern const u8 gHeapTagBattle[];

void room_block_keys(struct Room *room, u16 blocked);
void room_replace_palette(s32 unused, u32 bank, u32 index, s32 slot);
void room_stop_scroll(struct Room *room);
bool room_is_scrolling(struct Room *room);
void room_entry_screen_pos(struct Room *room, u32 index, s32 *screenX, s32 *screenY);
void camera_stop_following(struct Room *room);
void camera_start_following(struct Room *room);
void room_start_ending(struct Room *scene);
void room_request_ending(struct Room *room);
void room_request_game_over(struct Room *room);
void room_start_next_battle(struct Room *room);

void room_start_minigame(struct Room *room);
void room_request_minigame(struct Room *room, s32 slot);
void room_request_shop(struct Room *room, u32 buying, u32 shop);
void room_request_map(struct Room *room);
void room_request_save_menu(struct Room *room);
void room_open_menu_after_battle(struct Room *room);
void room_request_menu(struct Room *room, u32 menuId);

void room_restore_palettes(struct Room *room);
void room_keep_palettes(struct Room *room, u32 maskHi, u16 maskLo);
void room_resume_fade(struct Room *room, s32 reverse);
void room_hold_fade(struct Room *room);
void room_fade_palettes(struct Room *room, u32 closes, u32 frames, u16 colour, u16 bgMask, u16 objMask);
void room_circle_wipe_done(void *shape);
void room_destroy_entries(struct Room *room);
void room_revive_enemies(struct Room *room);

void room_load_tile_maps(struct Room *room);
void room_load_tiles(struct Room *room, u16 bank);
void room_copy_shared_tiles(struct Room *room);
void room_load_shared_tile_maps(struct Room *room);
void room_load_shared_tiles(struct Room *room);

void room_place_popups(struct Room *room);
void room_hide_popups(struct Room *room);
void room_show_popup_above(struct Room *room, struct FieldObj *entry, u32 count, BoolArg unused, s32 offset,
                           BoolArg sound);

void room_stop_waves(struct Room *room);
void room_restart_waves(struct Room *room);
void room_start_waves(struct Room *room, s32 flag);

void room_take_control(struct Room *room);
void room_give_control(struct Room *room);
void play_buzzer(struct Room *room);

void set_vblank_handler(void (*handler)(void), u32 slot);
void reset_vblank_handlers(void);
void run_vblank_handlers(void);
void room_init_buttons(struct Room *room);

/* Another screen takes over. When the room comes back, it loads its picture again. */
#define ROOM_GIVE_WAY(obj, screen)       \
    (obj)->task.state = ROOM_LOAD_FADER; \
    gRunningScreen = (screen);           \
    QUEUE_UNPACKING();

/* Destroys all objects of the room and the water shots. */
static inline void room_free_objs(struct Room *room)
{
    s32 i;
    s32 j;

    for (i = 0; i < room->entryCount; i++)
    {
        struct FieldObj *e = room->entries[i];

        if (e != NULL)
            OBJ_CALL(e, destroy, 3);
    }

    for (j = 0; j < ROOM_SHOTS; j++)
        heap_delete(room->shots[j]);
}

#endif /* GUARD_FIELD_ROOM_STATE_H */
