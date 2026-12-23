/* The start of the field and of the first scene, what lives as long as a session, and the sound of the
 * keys. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/room.h"
#include "menu/format_screen.h"
#include "menu/logos.h"
#include "script/script_vars.h"
#include "struct/menu_sound.h"
#include "struct/room.h"
#include "struct/save_file.h"
#include "struct/stack_arg.h"
#include "struct/sys.h"
#include "struct/text_obj.h"
#include "system/heap.h"
#include "system/save_slots.h"
#include "system/screen_timer.h"
#include "system/session.h"
#include "system/sound.h"
#include "text/text_system.h"

extern const u8 gHeapTagFieldStart[];
extern const u8 gHeapTagFormatScreen[];
extern const u8 gHeapTagLogoScene[];

/* room_init for a call whose last two arguments are constants (struct/stack_arg.h) */
#define ROOM_INIT(room, prio, tag, id, arg5, arg6)                                       \
    (((struct Room * (*)(struct Room *, u32, const u8 *, u32, BoolSlotArg, BoolSlotArg)) \
          room_init)(room, prio, tag, id, arg5, arg6))

#define FIRST_ROOM 0x73 /* where a new game starts */
#define SAVED_ROOM -1
#define KEYS_FORMAT (A_BUTTON | B_BUTTON | SELECT_BUTTON | R_BUTTON | L_BUTTON)

void save_slot_store(void)
{
    save_slot_store_vars();
}

/* Starts the field: a new game in Mario and Luigi's house, a loaded one where it was saved. */
void field_start(u32 fromSave)
{
    struct Room *room = heap_new(sizeof(struct Room), 0, gHeapTagFieldStart, 0);
    s32 id = SAVED_ROOM;

    if (!fromSave)
        id = FIRST_ROOM;
    ROOM_INIT(room, 8, gHeapTagFieldStart, id, true, false);
}

/* Frees what lasts from the start of a game to its end: the variables and flags of the scripts and the
   on-screen timer. */
void session_free(void)
{
    if (gSaveSlotCtl.bits.sessionOpen)
    {
        script_reader_free();
        game_vars_free();
        screen_timer_close();
        CpuFill32(0, &gSaveSlotCtl, sizeof(gSaveSlotCtl));
        gSaveSlotCtl.bits.sessionOpen = 0;
    }
}

void session_alloc(u32 unused)
{
    if (!gSaveSlotCtl.bits.sessionOpen)
    {
        screen_timer_open(1);
        game_vars_alloc();
        script_reader_alloc();
        gSaveSlotCtl.bits.sessionOpen = 1;
    }
}

void session_restart(void)
{
    session_free();
    if (gTextCursor != NULL)
        text_system_close();
    session_alloc(0);
}

/* The first scene of the game: the logos, or the screen that erases all save data when L, R, A, B and SELECT
   are held. */
void start_logo_or_format(void)
{
    if (gSys.keys[0].held == KEYS_FORMAT)
    {
        struct FormatScreen *screen = heap_new(sizeof(struct FormatScreen), 0, gHeapTagFormatScreen, 0);

        format_screen_create(screen, 8, gHeapTagFormatScreen);
    }
    else
    {
        void *scene = heap_new(0x4C, 0, gHeapTagLogoScene, 0);

        logos_init(scene, 8, gHeapTagLogoScene);
    }
}

/* Plays a sound when a key of the mask is pressed. Scripts set the mask. */
void key_sound_update(void)
{
    if ((gSys.keys[0].pressed & gKeySoundMask) != 0)
        play_sound(SE_MENU_INVALID, -1);
}

void key_sound_set_mask(u32 mask)
{
    gKeySoundMask = mask;
}
