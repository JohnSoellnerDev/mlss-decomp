#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/menu_owner.h"
#include "struct/menu_sub.h"
#include "struct/menu_entry.h"
#include "struct/menu_table.h"
#include "struct/table_entry.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "menu/party_stats.h"
#include "scene/link_objects.h"
#include "system/save_game.h"
#include "actor/actor_candidates.h"
#include "system/agb_main.h"
#include "menu/menu_objects.h"
#include "struct/sys.h"
#include "struct/world.h"

extern struct World *gWorld;

extern struct Sys gSys;

struct MenuTask
{
    u8 filler0[0x12];
    u8 flags12;
};

#define MENU_TASK_ANIM_DONE 0x08 // MenuTask.flags12: the current animation has finished

struct MenuTaskBits
{
    u8 filler0[0x12];
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct MenuCursor
{
    u8 filler0[0x8];
    struct MenuTask *task;
    u8 filler0C[0x28 - 0x0C];
    struct MenuSub *sub;
    u8 filler2C[0x4];
    void *entry30;
};

struct MenuCell
{
    u8 filler0[0x8];
    struct MenuCursor cursor;
};

struct MenuIndex
{
    u8 filler0[0xEC];
    s16 index;
};

struct MenuScene
{
    u8 filler0[0x113];
    u8 mode113;
};

struct MenuLink
{
    u8 filler0[0x8];
    struct MenuCursor cursor;
    u8 filler3C[0x54 - 0x3C];
    s32 unk54;
};

struct MenuObj;

struct MenuObj
{
    u8 filler0[0x8 - 0x0];
    struct MenuTask *task;
    u8 fillerC[0x14 - 0xC];
    struct MenuObj *parent14;
    const void *vtable;
    u8 cursor1C;
    u8 state1D;
    u8 filler1E[0x20 - 0x1E];
    struct MenuObj *child20;
    void *child24;
    struct MenuScene *scene;
    struct MenuEntry *entry;
    struct MenuOwner *owner;
    u8 filler34[0x38 - 0x34];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler44[0x4C - 0x44];
    void (*callback)(struct MenuObj *);
    void (*cb50)(struct MenuObj *);
    u8 filler54[0x76 - 0x54];
    u8 flags76;
    u8 filler77[0x9C - 0x77];
    s32 unk9C;
    s32 unkA0;
    s32 unkA4;
    u8 fillerA8[0xAC - 0xA8];
    u16 timerAC;
    u16 stepAE;
};

/* MenuTable.unk32: palette fade flags. */
#define PALETTE_FADE_NO_OBJ 1 /* no OBJ rows to fade */
#define PALETTE_FADE_NO_BG  2 /* no BG rows to fade */
#define PALETTE_FADE_OUT    4 /* fade from the colours to the fade colour (else from the colour back) */

extern u8 gUnk_02000080[];
extern u8 gUnk_02000280[];
extern const u8 gMenuVtable[];
extern const u8 gClassDd28[];
extern const u8 gTagSdrw[];
extern const u8 gTagFade[];
extern const u8 gMenuTableVtable[];
extern const u8 gMenuObjBufTag[];
extern const u8 gMenuObjBuf2Tag[];
extern const u8 gMenuObjTableTag[];
extern const u8 menu_obj_routine[];
extern const u8 gMenuDescSmall[];
extern const u8 gMenuDescLarge[];

struct EntryRef
{
    u8 filler0[0xA];
    u16 id;
};

/* palette row obj->u4C of a 0x200-byte palette buffer */
#define PAL_ROW(obj, base) ((u16 *)(base) + (obj)->u4C)
/* the palette shadow (gUnk_02000080: BG rows, then OBJ rows) as a plain address */
#define PAL_SHADOW 0x02000080

extern const struct EntryRef *const gEntryLookup0[];
extern const struct EntryRef *const gEntryLookup1[];
extern const struct EntryRef *const gEntryLookup2[];
extern const struct EntryRef *const gEntryLookup3[];
extern const struct EntryRef *const gEntryLookup6[];
extern const struct EntryRef *const gEntryLookup7[];
extern const struct EntryRef *const gEntryLookup8[];
extern const struct EntryRef *const gEntryLookup9[];
extern const struct EntryRef *const gEntryLookupA[];

void cpu_set(const void *src, void *dst, u32 ctl);


/* Starts the hold: the owner's target plays action 4, the hold timer runs 0x20 frames (see
 * obj_timer_release_hold), and the hold sound 0x120 starts. */
void obj_begin_wait(struct MenuObj *obj)
{
    sprite_set_action((struct SpriteObj *)obj->owner->target, 4, 0, 0);
    obj->timerAC = 0x20;
    obj->cb50 = (void (*)(struct MenuObj *))obj_timer_release_hold;
    obj->callback = (void (*)(struct MenuObj *))callback_noop_idle;
    set_slot_value(0x120, -1);
}

/* Runs while the owner's target moves. When the motion is done, the callback becomes
 * obj_place_from_entry if unk9C is set, else obj_end_wait. */
void obj_select_callback(struct MenuObj *obj)
{
    if (step_motion((struct Actor *)obj->owner->target) == 0) {
        obj->callback = (obj->unk9C != 0) ? obj_place_from_entry : obj_end_wait;
    }
}

/* Releases the menu's two link lists: plays the 0x1D action on the menu object,
 * marks its task as mode 1, releases every object still on each link's cursor
 * list (gWorld->link60, then link64), marks their tasks as mode 1, and sets the
 * menu's callback to obj_unlink_if_flagged. */
void world_links_release(struct MenuObj *obj)
{
    struct MenuCursor *cursor;

    sprite_set_action((struct SpriteObj *)obj, 0x1D, 0, 0);
    ((struct MenuTaskBits *)obj->task)->mode = 1;
    cursor = &((struct MenuLink *)gWorld->slots[2])->cursor;
    while (cursor->entry30 != NULL) {
        obj_release(cursor->entry30);
    }
    ((struct MenuTaskBits *)cursor->task)->mode = 1;
    cursor = &((struct MenuLink *)gWorld->slots[3])->cursor;
    while (cursor->entry30 != NULL) {
        obj_release(cursor->entry30);
    }
    ((struct MenuTaskBits *)cursor->task)->mode = 1;
    obj->callback = obj_unlink_if_flagged;
}

/* Shows a menu object: plays its action 0x1B, sets its task's mode to 1, spawns effect 0x2AAF at
 * the object's position and makes obj_setup_world_links its next callback. */
void screen_helpers_obj_show_at(struct MenuObj *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 0x1B, 0, 0);
    ((struct MenuTaskBits *)obj->task)->mode = 1;
    effect_spawn_at(0x2AAF, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, (struct Actor *)obj);
    obj->callback = (void (*)(struct MenuObj *))obj_setup_world_links;
}

// One step of obj's path to partner: links it through partner_link_update (non-zero while that is
// busy, and returned as is). Each step counts stepAE; once it reaches unk9C the object plays
// action 3 and its task goes to mode 1, and it releases when idle. Spawns effect 0x2B03 at obj.
u32 obj_step_path(struct MenuObj *obj, u32 partner)
{
    u32 result = partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)partner, 0xFF);

    if (result != 0) {
        return result;
    }
    obj->stepAE++;
    if ((s16)obj->stepAE >= obj->unk9C) {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        ((struct MenuTaskBits *)obj->task)->mode = 1;
        obj->callback = screen_helpers_obj_release_when_idle;
    }
    effect_spawn_at(0x2B03, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, (void *)partner);
    return 0;
}

/* Releases this object once its motion is over (step_motion returns 0) or its task's animation has
 * finished (MENU_TASK_ANIM_DONE). Stops song 0x10C first. */
void screen_helpers_obj_release_when_idle(struct MenuObj *obj)
{
    if (step_motion((struct Actor *)obj) == 0 || (obj->task->flags12 & MENU_TASK_ANIM_DONE) != 0) {
        sound_stop_song(0x10C);
        obj_release((struct PoolObj *)obj);
    }
}

/* Callback that waits out the object's action: once none of its action bits (flags76 bits 3-5) are
 * set, it clears the callback and the scene's mode113 flag so the menu can go on. */
void obj_clear_when_unflagged(struct MenuObj *obj)
{
    if ((obj->flags76 & 0x38) == 0) {
        obj->callback = NULL;
        obj->entry->scene->mode113 = 0;
    }
}

/* Ends the object's wait: starts the wait state (obj_begin_wait), then clears the scene's mode113 flag so the menu can go on. */
void obj_end_wait(struct MenuObj *obj)
{
    obj_begin_wait(obj);
    obj->scene->mode113 = 0;
}

/* Menu selection is done: the menu's callback becomes obj_start_if_free, and the owner's target
 * object moves to the cell the scene index picks (cell index + 2). It is placed at that cell's
 * sub-record position, offset by (0x1C, 1, 0x18) in 0x100 units, at motion speed 0x200. */
void obj_place_from_entry(struct MenuObj *obj)
{
    struct MenuCursor *cursor;
    struct MenuSub *sub;

    obj->callback = obj_start_if_free;
    obj = obj->owner->target;
    cursor = &((struct MenuCell *)gWorld->fig[((struct MenuIndex *)obj->entry->scene)->index + 2])->cursor;
    obj->entry = (struct MenuEntry *)cursor;
    sub = cursor->sub;
    place_targets((struct Actor *)obj, sub->unkD8 / 0x100 + 0x1C, sub->unkDC / 0x100 + 1, sub->unkE0 / 0x100 + 0x18, 0x100);
    set_motion_start((struct Actor *)obj, 0x200);
}

/* Callback set by world_links_release: once the menu object's task has flags12 bit 3 set (the flag
 * screen_helpers_obj_release_when_idle also waits for), clears unk54 on both world links (gWorld->link60,
 * link64), stops the object's sprite action and drops the callback, so this runs only once. */
void obj_unlink_if_flagged(struct MenuObj *obj)
{
    if ((obj->task->flags12 & 8) != 0) {
        ((struct MenuLink *)gWorld->slots[2])->unk54 = 0;
        ((struct MenuLink *)gWorld->slots[3])->unk54 = 0;
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        obj->callback = NULL;
    }
}

/* Callback set by obj_place_from_entry: waits while the owner's target is still moving. Once it has
 * stopped, stops song 0xD5 and moves on to obj_end_wait, running it at once. */
void obj_start_if_free(struct MenuObj *obj)
{
    if (step_motion((struct Actor *)obj->owner->target) == 0)
    {
        sound_stop_song(0xD5);
        obj->callback = obj_end_wait;
        obj->callback(obj);
    }
}

struct SysPad
{
    u8 filler0[0x2A];
    u16 keys;
    u8 filler2C[0x2E - 0x2C];
    u16 repeat;
};

static inline void menu_obj_release(struct MenuObj *obj)
{
    if (obj != 0) {
        obj->vtable = gMenuVtable;
        if (obj->child20 != 0) {
            task_remove((struct ListNode *)obj->child20, 3);
        }
        if (obj->child24 != 0) {
            menu_obj_free(obj->child24, 3);
        }
        task_remove((struct ListNode *)obj, 3);
    }
}

struct RecordTables
{
    void *table[11];
};

extern const u8 gRecordTableRom[];
extern const u8 gSpriteBufTagFirst[];
extern const u8 gSpriteBufTagSecond[];
extern const u8 gSpriteBufTagThird[];

static inline struct TableEntry *sprite_entry_at(struct MenuTable *obj, u32 offset)
{
    return (struct TableEntry *)((u8 *)obj->entries2C + offset);
}

static inline void *sprite_record(void *table, u32 keyX4)
{
    return *(void **)((u8 *)table + keyX4);
}

static inline u16 record_h(void *rec, u32 off)
{
    return *(u16 *)((u8 *)rec + off);
}

static inline u8 record_b(void *rec, u32 off)
{
    return *((u8 *)rec + off);
}

/* &obj->entries2C[slot] */
static inline struct TableEntry *sprite_slot(struct MenuTable *obj, u8 slot)
{
    return &((struct TableEntry *)obj->entries2C)[slot];
}

#define SPRITE_SLOT(obj, slot) (*sprite_slot(obj, slot))
/* obj->entries2C[slot] as an lvalue, and its address */
#define SLOT_AT(obj, slot) (((struct TableEntry *)(obj)->entries2C)[slot])
#define SLOT_PTR(obj, slot) ((struct TableEntry *)(((((slot) << 3) - (slot)) << 2) + (u32)(obj)->entries2C))
#define SLOT_PTR2(obj, slot) ((struct TableEntry *)((u32)(obj)->entries2C + ((((slot) << 3) - (slot)) << 2)))
#define SLOT_BITS0(obj, slot) ((struct TableBits0 *)&sprite_slot(obj, slot)->byte0)
#define SLOT_NIB(obj, slot, field) ((struct TableNib *)&sprite_slot(obj, slot)->field)
#define SLOT_BITS0_R(obj, slot) ((struct TableBits0Packed *)&sprite_slot(obj, slot)->byte0)
#define SLOT_NIB_R(obj, slot, field) ((struct TableNibPacked *)&sprite_slot(obj, slot)->field)

static inline struct TableEntry *menu_entry_at(struct MenuTable *obj, u32 offset)
{
    return (struct TableEntry *)(offset + (u32)obj->entries2C);
}
