#include "global.h"
#include "ram_routines.h"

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

struct MenuSub
{
    u8 filler0[0xD8];
    s32 unkD8;
    s32 unkDC;
    s32 unkE0;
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

struct MenuEntry
{
    u8 filler0[0x28];
    struct MenuScene *scene;
};

struct MenuLink
{
    u8 filler0[0x8];
    struct MenuCursor cursor;
    u8 filler3C[0x54 - 0x3C];
    s32 unk54;
};

struct MenuWorld
{
    u8 filler0[0x60];
    struct MenuLink *link60;
    struct MenuLink *link64;
    u8 filler68[0x80 - 0x68];
    struct MenuCell *cells80[0x20];
};

struct MenuObj;

struct MenuOwner
{
    u8 filler0[0x30];
    struct MenuObj *target;
};

struct MenuObj
{
    u8 filler0[0x8];
    struct MenuTask *task;
    u8 filler0C[0x14 - 0x0C];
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
    u8 fillerA8[0x4];
    u16 timerAC;
    u16 stepAE;
};

struct MenuTable
{
    u8 filler0[0x18];
    const void *vtable;
    void *buf1C;     /* 0x400 bytes: copy of both palette shadows (BG, then OBJ) */
    void *buf20;     /* 0x258 bytes: RAM copy of the code at menu_obj_routine */
    u8 count24;      /* number of struct TableEntry in entries2C */
    u8 filler25[0x28 - 0x25];
    u32 flags28;
    void *entries2C; /* count24 struct TableEntry */
    /* Palette fade (started by sub_08115F54, drawn with obj_draw_tile_rows): */
    u16 unk30;  /* fade colour (BGR555) */
    u8 unk32;   /* PALETTE_FADE_* flags */
    u8 filler33;
    u16 unk34;  /* fade length in frames, nonzero while a fade runs */
    u16 unk36;  /* BG palette rows to fade (bit n = row n) */
    u16 unk38;  /* OBJ palette rows to fade (bit n = row n) */
    u8 filler3A[0x3C - 0x3A];
    s32 unk3C;  /* extra 0xA0 colours to fade: source */
    s32 unk40;  /* extra 0xA0 colours to fade: destination */
    u16 unk44;
    u16 unk46;  /* fade length / 16 */
    u8 unk48;   /* level step per update: 1 (towards the colour) or 0xFF (away from it) */
    u8 filler49;
    u16 unk4A;  /* fade level: 0 = original colours, unk34 = all fade colour */
    u16 u4C;
    u8 filler4E[0x50 - 0x4E];
    void *unk50; /* the three entry points of the routines in buf20: buf20 + 0, + 0x88, + 0x13C */
    void *unk54;
    void *unk58;
};

/* MenuTable.unk32: palette fade flags. */
#define PALETTE_FADE_NO_OBJ 1 /* no OBJ rows to fade */
#define PALETTE_FADE_NO_BG  2 /* no BG rows to fade */
#define PALETTE_FADE_OUT    4 /* fade from the colours to the fade colour (else from the colour back) */

extern struct MenuWorld *gWorld;
extern u16 gSys[];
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

/* One sprite slot of a MenuTable (obj->entries2C[count24]); filled by sprite_alloc,
 * cleared by menu_entry_refresh. */
struct TableEntry
{
    u8 byte0;     /* struct TableBits0 */
    u8 byte1;     /* struct TableNib: lo4 = palette row, hi4 = second palette row */
    u8 byte2;     /* struct TableNib: lo4 = alternate palette row */
    u8 used3;     /* nonzero while the slot holds a sprite */
    u8 byte4;
    u8 byte5;
    u16 unk6;
    u16 unk8;
    u8 filler0A[0xC - 0xA];
    void *tiles0C; /* the 16 colours (0x20 bytes) the palette row held before the sprite took it */
    void *buf10;   /* alternate palette (0x20 bytes) when mid3 & 6 */
    void *buf14;   /* second alternate palette (0x20 bytes), may be NULL */
    u8 byte18;
    u8 byte19;
    u8 filler1A[0x1C - 0x1A];
};

/* TableEntry.byte0 */
struct TableBits0
{
    u8 lo2 : 2;  /* slot state, 0 = free */
    u8 bit2 : 1; /* 1: OBJ palette, 0: BG palette */
    u8 mid3 : 3; /* palette mode; bits 1-2 set: the slot has alternate palettes */
    u8 hi2 : 2;
};

struct TableNib
{
    u8 lo4 : 4;
    u8 hi4 : 4;
};

struct TableBits0Packed
{
    u8 lo2 : 2;
    u8 bit2 : 1;
    u8 mid3 : 3;
    u8 hi2 : 2;
} __attribute__((packed));

struct TableNibPacked
{
    u8 lo4 : 4;
    u8 hi4 : 4;
} __attribute__((packed));

/* Bit views of the bytes of a struct TableEntry *e */
#define ENTRY_BITS0(e) ((struct TableBits0 *)&(e)->byte0)
#define ENTRY_BITS0_R(e) ((struct TableBits0Packed *)&(e)->byte0)
#define ENTRY_NIB(e, field) ((struct TableNib *)&(e)->field)
#define ENTRY_NIB_R(e, field) ((struct TableNibPacked *)&(e)->field)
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

u8 step_motion(void *obj);
void sound_stop_song(u32 song);
void sprite_set_action(void *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void task_insert(void *node, u8 kind, const void *tag);
void task_remove(void *node, u32 kind);
void menu_obj_free(void *obj, u32 kind);
void obj_release(void *obj);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
u32 sub_obj_running(void *menu);
void screen_obj_setup(void *obj, u8 prio, const void *arg);
void open_screen(void *obj, u8 kind, const void *arg, u16 flags);
void create_menu_object(s32 a, u32 b);
void sub_08115F54(struct MenuTable *obj, u8 mode, u16 pos, u32 speed, u32 arg5, u32 arg6, s32 arg7, s32 arg8);
void *heap_alloc(u32 size, u32 mode, const u8 *tag, u32 flags);
void cpu_set(const void *src, void *dst, u32 ctl);
void heap_free_a(void *p);
void obj_draw_tile_rows(void *obj, u32 a, const void *tiles, u32 b, u32 c, u32 d, u32 e);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, void *obj);
u32 partner_link_update(struct MenuObj *obj, u32 arg, u32 flags);
void place_targets(struct MenuObj *obj, s32 x, s32 y, s32 z, s32 w);
void set_motion_start(struct MenuObj *obj, u32 arg);
void obj_timer_release_hold(struct MenuObj *obj);
void callback_noop_idle(struct MenuObj *obj);
void obj_setup_world_links(struct MenuObj *obj);

void obj_begin_wait(struct MenuObj *obj);
void obj_end_wait(struct MenuObj *obj);
void obj_place_from_entry(struct MenuObj *obj);
void obj_unlink_if_flagged(struct MenuObj *obj);
void obj_start_if_free(struct MenuObj *obj);
void screen_helpers_obj_release_when_idle(struct MenuObj *obj);
struct MenuTable *menu_obj_init(struct MenuTable *obj, u8 kind, const u8 *tag, u8 flag);

/* Starts the hold: the owner's target plays action 4, the hold timer runs 0x20 frames (see
 * obj_timer_release_hold), and the hold sound 0x120 starts. */
void obj_begin_wait(struct MenuObj *obj)
{
    sprite_set_action(obj->owner->target, 4, 0, 0);
    obj->timerAC = 0x20;
    obj->cb50 = obj_timer_release_hold;
    obj->callback = callback_noop_idle;
    set_slot_value(0x120, -1);
}

/* Runs while the owner's target moves. When the motion is done, the callback becomes
 * obj_place_from_entry if unk9C is set, else obj_end_wait. */
void obj_select_callback(struct MenuObj *obj)
{
    if (step_motion(obj->owner->target) == 0) {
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

    sprite_set_action(obj, 0x1D, 0, 0);
    ((struct MenuTaskBits *)obj->task)->mode = 1;
    cursor = &gWorld->link60->cursor;
    while (cursor->entry30 != NULL) {
        obj_release(cursor->entry30);
    }
    ((struct MenuTaskBits *)cursor->task)->mode = 1;
    cursor = &gWorld->link64->cursor;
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
    sprite_set_action(obj, 0x1B, 0, 0);
    ((struct MenuTaskBits *)obj->task)->mode = 1;
    effect_spawn_at(0x2AAF, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
    obj->callback = obj_setup_world_links;
}

// One step of obj's path to partner: links it through partner_link_update (non-zero while that is
// busy, and returned as is). Each step counts stepAE; once it reaches unk9C the object plays
// action 3 and its task goes to mode 1, and it releases when idle. Spawns effect 0x2B03 at obj.
u32 obj_step_path(struct MenuObj *obj, u32 partner)
{
    u32 result = partner_link_update(obj, partner, 0xFF);

    if (result != 0) {
        return result;
    }
    obj->stepAE++;
    if ((s16)obj->stepAE >= obj->unk9C) {
        sprite_set_action(obj, 3, 0, 0);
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
    if (step_motion(obj) == 0 || (obj->task->flags12 & MENU_TASK_ANIM_DONE) != 0) {
        sound_stop_song(0x10C);
        obj_release(obj);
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
    cursor = &gWorld->cells80[((struct MenuIndex *)obj->entry->scene)->index + 2]->cursor;
    obj->entry = (struct MenuEntry *)cursor;
    sub = cursor->sub;
    place_targets(obj, sub->unkD8 / 0x100 + 0x1C, sub->unkDC / 0x100 + 1, sub->unkE0 / 0x100 + 0x18, 0x100);
    set_motion_start(obj, 0x200);
}

/* Callback set by world_links_release: once the menu object's task has flags12 bit 3 set (the flag
 * screen_helpers_obj_release_when_idle also waits for), clears unk54 on both world links (gWorld->link60,
 * link64), stops the object's sprite action and drops the callback, so this runs only once. */
void obj_unlink_if_flagged(struct MenuObj *obj)
{
    if ((obj->task->flags12 & 8) != 0) {
        gWorld->link60->unk54 = 0;
        gWorld->link64->unk54 = 0;
        sprite_set_action(obj, -1, -1, 0);
        obj->callback = NULL;
    }
}

/* Callback set by obj_place_from_entry: waits while the owner's target is still moving. Once it has
 * stopped, stops song 0xD5 and moves on to obj_end_wait, running it at once. */
void obj_start_if_free(struct MenuObj *obj)
{
    if (step_motion(obj->owner->target) == 0)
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
            task_remove(obj->child20, 3);
        }
        if (obj->child24 != 0) {
            menu_obj_free(obj->child24, 3);
        }
        task_remove(obj, 3);
    }
}

/*
 * Per-frame update of a three-entry menu. state1D: 0 = choosing, 1 = waiting for the fade-out
 * started by entry 0, 2 = closing and opening the menu object. In state 0, A picks the entry under
 * cursor1C (0: fade out first, 1: open the small screen, 2: open the large screen), SELECT closes the
 * menu, and up/down move the cursor with wrap-around. sub_08115F54 starts a palette fade (mode 4 =
 * fade out) on the fader in child24; sub_obj_running returns 0 once it has finished.
 */
void menu_obj_step(struct MenuObj *obj)
{
    u16 pressed;
    s32 choice;
    s32 moved;
    void *screen;
    s32 select;

    switch (obj->state1D) {
    case 0:
        pressed = ((struct SysPad *)gSys)->keys;
        if ((pressed & A_BUTTON) != 0) {
            choice = *(s8 *)&obj->cursor1C;
            switch (choice) {
            case 0:
                obj->state1D = 1;
                sub_08115F54((struct MenuTable *)obj->child24, 4, 0, 0x10, 0x7FFF, 0xFFFF, choice, choice);
                break;
            case 1:
                menu_obj_release(obj);
                screen = heap_alloc2(0x54, 0, gMenuDescSmall, 0);
                screen_obj_setup(screen, 8, gMenuDescSmall);
                break;
            case 2:
                menu_obj_release(obj);
                screen = heap_alloc2(0x164, 0, gMenuDescLarge, 0);
                open_screen(screen, 8, gMenuDescLarge, 0xFFFF);
                break;
            }
            break;
        }
        select = SELECT_BUTTON;
        select &= pressed;
        if (select != 0) {
            menu_obj_release(obj);
            break;
        }
        if ((((struct SysPad *)gSys)->repeat & DPAD_UP) != 0) {
            moved = obj->cursor1C - 1;
            obj->cursor1C = moved;
            if ((moved << 24) < 0) {
                obj->cursor1C = 2;
            }
        }
        if ((((struct SysPad *)gSys)->repeat & DPAD_DOWN) != 0) {
            moved = obj->cursor1C + 1;
            obj->cursor1C = moved;
            if ((s8)moved > 2) {
                obj->cursor1C = 0;
            }
        }
        break;
    case 1:
        if ((u8)sub_obj_running(obj->child24) == 0) {
            obj->state1D = 2;
        }
        break;
    case 2:
        menu_obj_release(obj);
        create_menu_object(-1, 0);
        break;
    }
}

/* Empty menu object method: a placeholder that does nothing. */
void owner_method_noop(void)
{
}

/* Releases a menu object: points its vtable at gMenuVtable, frees the child task at +0x20 and the
 * child at +0x24 if they exist, then removes the object's own task with the given kind. */
void sub_081157F4(struct MenuObj *obj, u32 kind)
{
    obj->vtable = gMenuVtable;
    if (obj->child20 != NULL) {
        task_remove(obj->child20, 3);
    }
    if (obj->child24 != NULL) {
        menu_obj_free(obj->child24, 3);
    }
    task_remove(obj, kind);
}

/* Sets up a menu object as task `kind` with the menu vtable and cursor at 0, then creates its
   sprite child (task kind 8, vtable gClassDd28, parent = obj) and its fade child (menu_obj_init). */
struct MenuObj *sub_08115828(struct MenuObj *obj, u8 kind, const void *tag)
{
    struct MenuObj *sprite;

    task_insert(obj, kind, tag);
    obj->vtable = gMenuVtable;
    obj->cursor1C = 0;
    obj->state1D = 0;
    sprite = heap_alloc2(0x1C, 0, gTagSdrw, 0);
    task_insert(sprite, 8, gTagSdrw);
    sprite->vtable = gClassDd28;
    obj->child20 = sprite;
    obj->child24 = menu_obj_init(heap_alloc2(0x5C, 0, gTagFade, 0), 8, gTagFade, 1);
    obj->child20->parent14 = obj;
    *(vu16 *)0x02000000 = 0x1140;
    return obj;
}

/* Inserts obj as task `kind` with the sprite class vtable (gClassDd28) and returns it. Unlike
 * sub_08115828, it creates no sprite or fade children. */
struct MenuObj *sub_081158A0(struct MenuObj *obj, u8 kind, const void *tag)
{
    task_insert(obj, kind, tag);
    obj->vtable = gClassDd28;
    return obj;
}

/* Sets up a palette manager task: inserts it as task `kind`, allocates the palette backup (buf1C) and a
   RAM copy of the routines at menu_obj_routine (buf20, entry points in unk50/54/58), and
   `entryCount` zeroed struct TableEntry slots; no fade is running afterwards. */
struct MenuTable *menu_obj_init(struct MenuTable *obj, u8 kind, const u8 *tag, u8 entryCount)
{
    u32 entryWords;
    u16 zero;
    u16 *src = &zero;
    u8 count;

    count = entryCount;
    task_insert(obj, kind, tag);
    obj->vtable = gMenuTableVtable;
    obj->buf1C = heap_alloc(0x400, 0, gMenuObjBufTag, 0);
    obj->buf20 = heap_alloc(0x258, 0, gMenuObjBuf2Tag, 0);
    cpu_set(menu_obj_routine, obj->buf20, 0x04000096); /* 0x96 words */
    obj->unk50 = obj->buf20;
    obj->unk54 = (u8 *)obj->buf20 + 0x88;
    obj->unk58 = (u8 *)obj->buf20 + 0x13C;
    obj->count24 = count;
    obj->flags28 = 0;
    entryWords = (count << 3) - count; /* sizeof(struct TableEntry) / 4 per entry */
    obj->entries2C = heap_alloc(entryWords << 2, 0, gMenuObjTableTag, 0);
    zero = 0;
    cpu_set(src, obj->entries2C, ((entryWords << 1) & 0x001FFFFF) | 0x01000000); /* fill halfwords with 0 */
    obj->unk32 = 0;
    obj->unk30 = 0;
    obj->unk34 = 0;
    obj->unk46 = 0;
    obj->unk48 = 0;
    obj->unk4A = 0;
    obj->unk36 = 0;
    obj->unk38 = 0;
    obj->unk44 = 0;
    return obj;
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

/* gSys[0x888]: bits 1-2 select the language set (see code_080554E4.c) */
struct SysFlags888View
{
    u8 filler0[0x888];
    u8 flags888;
};

u8 sprite_alloc(struct MenuTable *obj, u8 mode, u16 key, u8 attr)
{
  struct TableEntry *walk = obj->entries2C;
  int new_var;
  struct RecordTables tables = *((const struct RecordTables *) gRecordTableRom);
  u8 slot;
  s32 i;
  u32 tbl;
  u32 idx;
  u8 **recTable;
  if (mode == 0xFF)
  {
    for (i = 0; i < obj->count24; i++, walk++)
    {
      if ((walk->byte0 & 3) == 0)
      {
        slot = i;
        break;
      }
    }

    if (i == obj->count24)
    {
      return 0xFF;
    }
  }
  else
  {
    slot = mode;
  }
  tbl = key >> 12;
  idx = key & 0xFFF;
  if (tbl > 10)
  {
    return 0xFF;
  }
  recTable = tables.table[tbl];
  ((struct TableBits0 *) (&SLOT_AT(obj, slot).byte0))->lo2 = 1;
  ((struct TableBits0 *) (&SLOT_AT(obj, slot).byte0))->mid3 = ((*((u16 *) recTable[idx])) & 0x70) >> 4;
  if (attr == 0xFF)
  {
    ((struct TableBits0 *) (&SLOT_AT(obj, slot).byte0))->bit2 = ((*((u16 *) recTable[idx])) & 0x80) >> 7;
    ((struct TableNib *) (&SLOT_AT(obj, slot).byte1))->lo4 = recTable[idx][0] & 0xF;
  }
  else
  {
    ((struct TableBits0 *) (&SLOT_AT(obj, slot).byte0))->bit2 = (attr & 0x10) >> 4;
    ((struct TableNib *) (&SLOT_AT(obj, slot).byte1))->lo4 = attr & 0xF;
  }
  ((struct TableNib *) (&SLOT_AT(obj, slot).byte1))->hi4 = ((*((u16 *) (recTable[idx] + 2))) & 0xF0) >> 4;
  ((struct TableNib *) (&SLOT_AT(obj, slot).byte2))->lo4 = recTable[idx][2] & 0xF;
  SLOT_AT(obj, slot).used3 = *((u16 *) (recTable[idx] + 4));
  ((struct TableNib *) (&SLOT_AT(obj, slot).byte4))->lo4 = ((*((u16 *) (recTable[idx] + 6))) & 0xF0) >> 4;
  ((struct TableNib *) (&SLOT_AT(obj, slot).byte4))->hi4 = recTable[idx][6] & 0xF;
  if ((*((u16 *) (recTable[idx] + 6))) != 0)
  {
    SLOT_AT(obj, slot).byte5 = *((u16 *) (recTable[idx] + 8));
  }
  SLOT_AT(obj, slot).unk6 = 0;
  SLOT_AT(obj, slot).unk8 = 0;
  SLOT_AT(obj, slot).byte18 = 1;
  ((struct TableNib *) (&SLOT_AT(obj, slot).byte19))->lo4 = 0;
  ((struct TableNib *) (&SLOT_AT(obj, slot).byte19))->hi4 = 0;
  {
    struct TableEntry *e = SLOT_PTR(obj, slot);
    e->tiles0C = heap_alloc(0x20, 0, gSpriteBufTagFirst, 0);
  }
  obj->u4C = (((struct TableBits0Packed *) (&SLOT_AT(obj, slot).byte0))->bit2 << 8) + (((struct TableNibPacked *) (&SLOT_AT(obj, slot).byte1))->lo4 << 4);
  cpu_set(gUnk_02000080 + (obj->u4C << 1), ((u8 *) obj->buf1C) + (obj->u4C << 1), 0x04000008);
  cpu_set(gUnk_02000080 + (obj->u4C << 1), SLOT_AT(obj, slot).tiles0C, 0x04000008);
  {
    struct TableEntry *e = SLOT_PTR(obj, slot);
    u32 mid = ((struct TableBits0Packed *) (&e->byte0))->mid3;
    register u32 test asm("r0") = 6;
    test &= mid;
    if (test != 0)
    {
      struct TableEntry *e2;
      u32 bits;
      e->buf10 = heap_alloc(0x20, 0, gSpriteBufTagSecond, 0);
      e2 = SLOT_PTR(obj, slot);
      new_var = 0x20;
      if ((((u32) (e2->byte2 << 28)) == ((u32) (e2->byte1 << 28))) || (((bits = SLOT_AT(obj, slot).byte0) & 4) != 0))
      {
        if ((((struct SysFlags888View *) gSys)->flags888 & 6) == 0)
        {
          cpu_set(recTable[idx] + 0xC, e2->buf10, 0x04000008);
        }
        else
        {
          cpu_set(recTable[idx] + 0x2C, e2->buf10, 0x04000008);
        }
        if (((struct TableNibPacked *) (&SLOT_AT(obj, slot).byte1))->hi4 == ((struct TableNibPacked *) (&SLOT_AT(obj, slot).byte2))->lo4)
        {
          struct TableEntry *e3 = &SLOT_AT(obj, slot);
          e3->buf14 = heap_alloc(new_var, 0, gSpriteBufTagThird, 0);
          if ((((struct SysFlags888View *) gSys)->flags888 & 6) == 0)
          {
            cpu_set(recTable[idx] + 0x4C, SLOT_AT(obj, slot).buf14, 0x04000008);
          }
          else
          {
            cpu_set(recTable[idx] + 0x6C, SLOT_AT(obj, slot).buf14, 0x04000008);
          }
        }
        else
        {
          SLOT_AT(obj, slot).buf14 = 0;
        }
      }
      else
      {
        struct TableEntry *e3;
        obj->u4C = ((((u32) (bits << 29)) >> 31) << 8) + (((struct TableNibPacked *) (&e2->byte2))->lo4 << 4);
        cpu_set(gUnk_02000080 + (obj->u4C << 1), SLOT_AT(obj, slot).buf10, 0x04000008);
        e3 = SLOT_PTR(obj, slot);
        if (((e3->byte1 & 0xF0) != 0xF0) && (((struct TableNibPacked *) (&e3->byte1))->hi4 != ((struct TableNibPacked *) (&e3->byte1))->lo4))
        {
          e3->buf14 = heap_alloc(new_var, 0, gSpriteBufTagThird, 0);
          obj->u4C = (((struct TableBits0Packed *) (&SLOT_AT(obj, slot).byte0))->bit2 << 8) + (((struct TableNibPacked *) (&SLOT_AT(obj, slot).byte1))->hi4 << 4);
          cpu_set(gUnk_02000080 + (obj->u4C << 1), SLOT_AT(obj, slot).buf14, 0x04000008);
        }
        else
        {
          SLOT_AT(obj, slot).buf14 = 0;
        }
      }
    }
  }
  obj->flags28 |= (1 << ((struct TableNibPacked *) (&SLOT_AT(obj, slot).byte1))->lo4) << (((struct TableBits0Packed *) (&SLOT_AT(obj, slot).byte0))->bit2 << 4);
  if (((SLOT_AT(obj, slot).byte0 & 0x38) == 0) && (SLOT_AT(obj, slot).byte5 != 0))
  {
    SLOT_AT(obj, slot).unk8 = 0xFFFF;
  }
  return slot;
}

static inline struct TableEntry *menu_entry_at(struct MenuTable *obj, u32 offset)
{
    return (struct TableEntry *)(offset + (u32)obj->entries2C);
}

/* Frees sprite slot `slotIndex` of `obj` (the counterpart of sprite_alloc): releases its palette
 * row bit in flags28, optionally copies the row's saved colours back into the palette buffer and
 * marks the row dirty (gSys[0]: OBJ rows, gSys[1]: BG rows), frees its palette copies and clears
 * the slot. Returns 0 if the slot was already empty, 1 otherwise. */
u32 menu_entry_refresh(struct MenuTable *obj, u8 slotIndex, u8 restorePalette)
{
    u32 paletteBit;
    u32 palMode;
    u32 hasAltPalettes;
    struct TableEntry *entries;
    u32 slotOffset;
    u32 clearOffset;
    struct TableEntry *slot;
    struct TableEntry *clearEntries;

    entries = obj->entries2C;
    slotOffset = ((slotIndex << 3) - slotIndex) << 2; /* slotIndex * sizeof(struct TableEntry) */
    slot = (struct TableEntry *)(slotOffset + (u32)entries);
    if (slot->used3 == 0) {
        return 0;
    }
    paletteBit = (1 << ((struct TableNibPacked *)&slot->byte1)->lo4) << (((struct TableBits0Packed *)&slot->byte0)->bit2 << 4);
    obj->flags28 ^= paletteBit;
    /* first colour of the palette row: BG rows 0-15, OBJ rows 16-31 */
    obj->u4C = (((struct TableBits0Packed *)&slot->byte0)->bit2 << 8) + (((struct TableNibPacked *)&slot->byte1)->lo4 << 4);
    if (restorePalette != 0) {
        cpu_set(menu_entry_at(obj, slotOffset)->tiles0C, gUnk_02000080 + (obj->u4C << 1), 0x04000008);
        slot = menu_entry_at(obj, slotOffset);
        if (((struct TableBits0Packed *)&slot->byte0)->bit2) {
            gSys[0] |= 1 << ((struct TableNibPacked *)&slot->byte1)->lo4;
        } else {
            gSys[1] |= 1 << ((struct TableNibPacked *)&slot->byte1)->lo4;
        }
    }
    entries = obj->entries2C;
    slotOffset = ((slotIndex << 3) - slotIndex) << 2;
    slot = (struct TableEntry *)(slotOffset + (u32)entries);
    palMode = ((struct TableBits0Packed *)&slot->byte0)->mid3;
    hasAltPalettes = 6;
    hasAltPalettes &= palMode;
    if (hasAltPalettes != 0) {
        if (slot->buf14 != 0) {
            heap_free_a(slot->buf14);
        }
        if (menu_entry_at(obj, slotOffset)->buf10 != 0) {
            heap_free_a(menu_entry_at(obj, slotOffset)->buf10);
        }
    }
    clearEntries = obj->entries2C;
    clearOffset = ((slotIndex << 3) - slotIndex) << 2;
    if (((struct TableEntry *)(clearOffset + (u32)clearEntries))->tiles0C != 0) {
        heap_free_a(((struct TableEntry *)(clearOffset + (u32)clearEntries))->tiles0C);
    }
    ((struct TableBits0 *)&menu_entry_at(obj, clearOffset)->byte0)->lo2 = 0;
    ((struct TableBits0 *)&menu_entry_at(obj, clearOffset)->byte0)->bit2 = 0;
    ((struct TableBits0 *)&menu_entry_at(obj, clearOffset)->byte0)->mid3 = 0;
    ((struct TableNib *)&menu_entry_at(obj, clearOffset)->byte1)->lo4 = 0;
    ((struct TableNib *)&menu_entry_at(obj, clearOffset)->byte1)->hi4 = 0;
    ((struct TableNib *)&menu_entry_at(obj, clearOffset)->byte2)->lo4 = 0;
    menu_entry_at(obj, clearOffset)->used3 = 0;
    ((struct TableNib *)&menu_entry_at(obj, clearOffset)->byte4)->lo4 = 0;
    ((struct TableNib *)&menu_entry_at(obj, clearOffset)->byte4)->hi4 = 0;
    menu_entry_at(obj, clearOffset)->byte5 = 0;
    menu_entry_at(obj, clearOffset)->unk6 = 0;
    menu_entry_at(obj, clearOffset)->unk8 = 0;
    menu_entry_at(obj, clearOffset)->byte18 = 0;
    ((struct TableNib *)&menu_entry_at(obj, clearOffset)->byte19)->lo4 = 0;
    ((struct TableNib *)&menu_entry_at(obj, clearOffset)->byte19)->hi4 = 0;
    return 1;
}

/* Starts a palette fade on `obj` unless one is running: the BG rows in bgRows and the OBJ rows in
 * objRows (plus 0xA0 colours from extraSrc to extraDst, when both are set) blend towards `colour`
 * over `frames` frames (flags & PALETTE_FADE_OUT), or start as `colour` and blend back. Both
 * palette shadows (gUnk_02000080: BG rows, gUnk_02000280: OBJ rows) are saved in buf1C first. */
void sub_08115F54(struct MenuTable *obj, u8 mode, u16 colour, u32 frames, u32 bgRows, u32 objRows, s32 extraSrc, s32 extraDst)
{
    u8 *flags;
    u16 bgMask;
    u16 objMask;
    u16 length;
    u32 framesHi;

    framesHi = frames << 16;
    length = framesHi >> 16;
    bgMask = bgRows;
    objMask = objRows;
    if (obj->unk34 != 0) {
        return;
    }
    obj->unk32 = mode;
    flags = &obj->unk32;
    if (objMask == 0) {
        *flags = mode | PALETTE_FADE_NO_OBJ;
    }
    if (bgMask == 0) {
        *flags |= PALETTE_FADE_NO_BG;
    }
    obj->unk44 = 0;
    obj->unk30 = colour;
    obj->unk34 = length;
    obj->unk46 = framesHi >> 20;
    if ((*flags & PALETTE_FADE_OUT) != 0) {
        obj->unk48 = 1;
        obj->unk4A = 0;
    } else {
        obj->unk48 = 0xFF;
        obj->unk4A = length;
    }
    obj->unk36 = bgMask;
    obj->unk38 = objMask;
    obj->unk3C = extraSrc;
    obj->unk40 = extraDst;
    cpu_set(gUnk_02000080, obj->buf1C, 0x04000100);
    if ((*flags & PALETTE_FADE_OUT) != 0) {
        return;
    }
    /* fading back in: fill the rows with the fade colour now, and mark them for upload */
    obj_draw_tile_rows(obj, 0, gUnk_02000080, 0, obj->unk36, colour, 1);
    obj_draw_tile_rows(obj, 0, gUnk_02000280, 0, obj->unk38, colour, 1);
    gSys[1] |= obj->unk36;
    gSys[0] |= obj->unk38;
}

/* Looks up a graphic key (bits 12-15: bank + 1, bits 0-11: id) in the lookup table of its bank and
   returns its code, (table number << 12) | index in that table, or 0xFFFF when no entry of the
   table has that id. The first argument (gWorld->table248 at the call) is not used. */
u32 find_entry_code(u32 unused, u32 key)
{
    const struct EntryRef *const *entries;
    u32 shifted = key << 16;
    u16 id = shifted >> 16;
    u16 bank = (shifted >> 28) - 1;
    s32 count;
    u32 table;
    s32 i;

    switch (bank) {
    case 3:
        entries = gEntryLookup0;
        count = 0x30;
        table = 0;
        break;
    case 1:
        entries = gEntryLookup1;
        count = 0x1A;
        table = 1;
        break;
    case 10:
        entries = gEntryLookup9;
        count = 1;
        table = 9;
        break;
    case 2:
        entries = gEntryLookup2;
        count = 9;
        table = 2;
        break;
    case 7:
        entries = gEntryLookup7;
        count = 0xB;
        table = 7;
        break;
    case 8:
        entries = gEntryLookup8;
        count = 1;
        table = 8;
        break;
    case 0:
        entries = gEntryLookup3;
        count = 1;
        table = 3;
        break;
    case 9:
        entries = gEntryLookupA;
        count = 2;
        table = 0xA;
        break;
    case 4:
        entries = gEntryLookup6;
        count = 1;
        table = 6;
        break;
    default:
        entries = NULL;
        count = 0;
        table = 0;
        break;
    }
    for (i = 0; i < count; i++) {
        if (entries[i]->id == id) {
            return (u16)((table << 12) | i);
        }
    }
    return 0xFFFF;
}

void heap_free_b(void *p);
void menu_table_update(struct MenuTable *obj)
{
    struct TableEntry *e;
    s32 i;
    s32 release;
    u16 colors[2];

    release = 0;
    e = obj->entries2C;
    if (obj->unk34 == 0 && obj->flags28 == 0)
        return;
    for (i = 0; i < obj->count24; i++, e++) {
        if (*(s8 *)&e->byte18 == 0)
            continue;
        if ((e->byte0 & 3) != 1)
            continue;
        obj->u4C = (ENTRY_BITS0_R(e)->bit2 << 8) + (ENTRY_NIB_R(e, byte1)->lo4 << 4);
        switch (ENTRY_BITS0_R(e)->mid3) {
        case 0:
        {
            s32 rem;

            if (e->unk8 == 0xFFFF) {
                e->unk8 = ENTRY_NIB_R(e, byte1)->hi4 + 1;
                break;
            }
            if (e->byte5 != 0 && (e->unk8 == ENTRY_NIB_R(e, byte4)->lo4 || e->unk8 == ENTRY_NIB_R(e, byte4)->hi4 - 1))
                colors[0] = e->byte5;
            else
                colors[0] = e->used3;
            rem = MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(e->unk6, colors[0]);
            if (rem != 0)
                break;
            ((void (*)(void *, void *, u32, u32, u32, u32))obj->unk58)(PAL_ROW(obj, obj->buf1C), e->tiles0C,
                ENTRY_NIB_R(e, byte1)->hi4, ENTRY_NIB_R(e, byte2)->lo4, 0x10, e->unk8);
            e->unk8++;
            if (ENTRY_NIB_R(e, byte2)->lo4 < e->unk8)
                e->unk8 = ENTRY_NIB_R(e, byte1)->hi4;
            e->unk6 = rem;
            cpu_set(PAL_ROW(obj, obj->buf1C), PAL_ROW(obj, PAL_SHADOW), 0x04000008);
            if (ENTRY_BITS0_R(e)->bit2)
                gSys[0] |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
            else
                gSys[1] |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
            break;
        }
        case 1:
            if (e->unk8 == 0xFFFF) {
                e->unk8 = ENTRY_NIB_R(e, byte1)->hi4 + 1;
                break;
            }
            if (e->byte5 != 0 && (e->unk8 == ENTRY_NIB_R(e, byte4)->lo4 || e->unk8 == ENTRY_NIB_R(e, byte4)->hi4 - 1))
                colors[0] = e->byte5;
            else
                colors[0] = e->used3;
            if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(e->unk6, colors[0]) != 0)
                break;
            ((void (*)(void *, void *, u32, u32, u32, u32))obj->unk58)(PAL_ROW(obj, obj->buf1C), e->tiles0C,
                ENTRY_NIB_R(e, byte1)->hi4, ENTRY_NIB_R(e, byte2)->lo4, 0x10, e->unk8);
            if (*(s8 *)&e->byte18 == -1 && e->unk8 == 0)
                e->byte18 = 1;
            else if (*(s8 *)&e->byte18 == 1 && e->unk8 == ENTRY_NIB_R(e, byte2)->lo4 - ENTRY_NIB_R(e, byte1)->hi4)
                e->byte18 = 0xFF;
            e->unk8 += *(s8 *)&e->byte18;
            e->unk6 = 0;
            cpu_set(PAL_ROW(obj, obj->buf1C), PAL_ROW(obj, PAL_SHADOW), 0x04000008);
            if (ENTRY_BITS0_R(e)->bit2)
                gSys[0] |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
            else
                gSys[1] |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
            break;
        case 2:
        case 3:
            if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(e->unk6, e->used3) == 0) {
                if (e->byte5 != 0) {
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        colors[0] = PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->lo4];
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        colors[1] = PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->hi4];
                }
                switch (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk6, e->used3)) {
                case 1:
                    cpu_set(e->buf10, PAL_ROW(obj, obj->buf1C), 0x04000008);
                    break;
                case 2:
                    if (e->buf14 == NULL)
                        cpu_set(e->tiles0C, PAL_ROW(obj, obj->buf1C), 0x04000008);
                    else
                        cpu_set(e->buf14, PAL_ROW(obj, obj->buf1C), 0x04000008);
                    break;
                case 0:
                case 3:
                    cpu_set(e->tiles0C, PAL_ROW(obj, obj->buf1C), 0x04000008);
                    e->unk6 = 0;
                    break;
                }
                if (e->byte5 != 0) {
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->lo4] = colors[0];
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->hi4] = colors[1];
                }
                cpu_set(PAL_ROW(obj, obj->buf1C), PAL_ROW(obj, PAL_SHADOW), 0x04000008);
                if (ENTRY_BITS0_R(e)->bit2)
                    gSys[0] |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
                else
                    gSys[1] |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
                if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk6, e->used3) == 1) {
                    if (ENTRY_BITS0_R(e)->mid3 == 3 && e->buf14 == NULL) {
                        if (e->byte5 != 0) {
                            if (e->unk8 != 0xFFFF)
                                e->unk6 = 0xFFF;
                        } else {
                            release = 1;
                        }
                    }
                } else if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk6, e->used3) == 2) {
                    if (e->buf14 == NULL) {
                        e->unk6 = 0;
                    } else if (ENTRY_BITS0_R(e)->mid3 == 3) {
                        if (e->byte5 != 0 && e->unk8 != 0xFFFF)
                            e->unk6 |= 0xFFFF;
                        else
                            release = 1;
                    }
                }
            }
            if (e->byte5 == 0)
                break;
            if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(e->unk8, e->byte5) != 0)
                break;
            switch (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8, e->byte5)) {
            case 1:
                if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                    PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->lo4] = ((u16 *)e->buf10)[ENTRY_NIB_R(e, byte4)->lo4];
                if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                    PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->hi4] = ((u16 *)e->buf10)[ENTRY_NIB_R(e, byte4)->hi4];
                break;
            case 2:
                if (e->buf14 == NULL) {
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->lo4] = ((u16 *)e->tiles0C)[ENTRY_NIB_R(e, byte4)->lo4];
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->hi4] = ((u16 *)e->tiles0C)[ENTRY_NIB_R(e, byte4)->hi4];
                } else {
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->lo4] = ((u16 *)e->buf14)[ENTRY_NIB_R(e, byte4)->lo4];
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->hi4] = ((u16 *)e->buf14)[ENTRY_NIB_R(e, byte4)->hi4];
                }
                break;
            case 0:
            case 3:
                if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                    PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->lo4] = ((u16 *)e->tiles0C)[ENTRY_NIB_R(e, byte4)->lo4];
                if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                    PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->hi4] = ((u16 *)e->tiles0C)[ENTRY_NIB_R(e, byte4)->hi4];
                e->unk8 = 0;
                break;
            }
            if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                PAL_ROW(obj, PAL_SHADOW)[ENTRY_NIB_R(e, byte4)->lo4] = PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->lo4];
            if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                PAL_ROW(obj, PAL_SHADOW)[ENTRY_NIB_R(e, byte4)->hi4] = PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->hi4];
            if (ENTRY_BITS0_R(e)->bit2)
                gSys[0] |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
            else
                gSys[1] |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
            if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8, e->byte5) == 1) {
                if (ENTRY_BITS0_R(e)->mid3 == 3 && e->buf14 == NULL) {
                    if (e->unk6 != 0xFFFF)
                        e->unk8 = 0xFFF;
                    else
                        release = 1;
                }
            } else if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8, e->byte5) == 2) {
                if (e->buf14 == NULL) {
                    e->unk8 = 0;
                } else if (ENTRY_BITS0_R(e)->mid3 == 3) {
                    if (e->unk6 != 0xFFFF)
                        e->unk8 |= 0xFFFF;
                    else
                        release = 1;
                }
            }
            break;
        case 4:
        case 5:
            if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(e->unk6 << 5, e->used3) == 0) {
                if (e->byte5 != 0) {
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        colors[0] = PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->lo4];
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        colors[1] = PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->hi4];
                }
                switch (ENTRY_NIB_R(e, byte19)->lo4) {
                case 0:
                    ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(PAL_ROW(obj, obj->buf1C), e->tiles0C, e->buf10, 0x10,
                        MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk6 << 5, e->used3));
                    break;
                case 1:
                    ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(PAL_ROW(obj, obj->buf1C), e->buf10, e->buf14, 0x10,
                        MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk6 << 5, e->used3));
                    break;
                case 2:
                    ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(PAL_ROW(obj, obj->buf1C), e->buf14, e->tiles0C, 0x10,
                        MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk6 << 5, e->used3));
                    break;
                case 3:
                    ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(PAL_ROW(obj, obj->buf1C), e->buf10, e->tiles0C, 0x10,
                        MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk6 << 5, e->used3));
                    break;
                }
                if (e->byte5 != 0) {
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->lo4] = colors[0];
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->hi4] = colors[1];
                }
                cpu_set(PAL_ROW(obj, obj->buf1C), PAL_ROW(obj, PAL_SHADOW), 0x04000008);
                if (ENTRY_BITS0_R(e)->bit2)
                    gSys[0] |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
                else
                    gSys[1] |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
                if (e->used3 <= e->unk6) {
                    e->unk6 = 0;
                    if (ENTRY_BITS0_R(e)->mid3 == 5) {
                        if (e->buf14 == NULL || ++ENTRY_NIB_R(e, byte19)->lo4 > 1) {
                            if (e->unk8 == 0xFFFF || e->byte5 == 0)
                                release = 1;
                            else
                                e->unk6 |= 0xFFFF;
                        }
                    } else if (e->buf14 == NULL) {
                        ENTRY_NIB_R(e, byte19)->lo4 ^= 3;
                    } else if (++ENTRY_NIB_R(e, byte19)->lo4 > 2) {
                        ENTRY_NIB_R(e, byte19)->lo4 = 0;
                    }
                }
            }
            if (e->byte5 == 0)
                break;
            if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(e->unk8 << 5, e->byte5) == 0) {
                switch (ENTRY_NIB_R(e, byte19)->hi4) {
                case 0:
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(PAL_ROW(obj, obj->buf1C) + ENTRY_NIB_R(e, byte4)->lo4,
                            (u16 *)e->tiles0C + ENTRY_NIB_R(e, byte4)->lo4, (u16 *)e->buf10 + ENTRY_NIB_R(e, byte4)->lo4, 1,
                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8 << 5, e->byte5));
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(PAL_ROW(obj, obj->buf1C) + ENTRY_NIB_R(e, byte4)->hi4,
                            (u16 *)e->tiles0C + ENTRY_NIB_R(e, byte4)->hi4, (u16 *)e->buf10 + ENTRY_NIB_R(e, byte4)->hi4, 1,
                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8 << 5, e->byte5));
                    break;
                case 1:
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(PAL_ROW(obj, obj->buf1C) + ENTRY_NIB_R(e, byte4)->lo4,
                            (u16 *)e->buf10 + ENTRY_NIB_R(e, byte4)->lo4, (u16 *)e->buf14 + ENTRY_NIB_R(e, byte4)->lo4, 1,
                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8 << 5, e->byte5));
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(PAL_ROW(obj, obj->buf1C) + ENTRY_NIB_R(e, byte4)->hi4,
                            (u16 *)e->buf10 + ENTRY_NIB_R(e, byte4)->hi4, (u16 *)e->buf14 + ENTRY_NIB_R(e, byte4)->hi4, 1,
                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8 << 5, e->byte5));
                    break;
                case 2:
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(PAL_ROW(obj, obj->buf1C) + ENTRY_NIB_R(e, byte4)->lo4,
                            (u16 *)e->buf14 + ENTRY_NIB_R(e, byte4)->lo4, (u16 *)e->tiles0C + ENTRY_NIB_R(e, byte4)->lo4, 1,
                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8 << 5, e->byte5));
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(PAL_ROW(obj, obj->buf1C) + ENTRY_NIB_R(e, byte4)->hi4,
                            (u16 *)e->buf14 + ENTRY_NIB_R(e, byte4)->hi4, (u16 *)e->tiles0C + ENTRY_NIB_R(e, byte4)->hi4, 1,
                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8 << 5, e->byte5));
                    break;
                case 3:
                    if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                        ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(PAL_ROW(obj, obj->buf1C) + ENTRY_NIB_R(e, byte4)->lo4,
                            (u16 *)e->buf10 + ENTRY_NIB_R(e, byte4)->lo4, (u16 *)e->tiles0C + ENTRY_NIB_R(e, byte4)->lo4, 1,
                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8 << 5, e->byte5));
                    if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                        ((void (*)(void *, void *, void *, u32, u32))obj->unk50)(PAL_ROW(obj, obj->buf1C) + ENTRY_NIB_R(e, byte4)->hi4,
                            (u16 *)e->buf10 + ENTRY_NIB_R(e, byte4)->hi4, (u16 *)e->tiles0C + ENTRY_NIB_R(e, byte4)->hi4, 1,
                            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e->unk8 << 5, e->byte5));
                    break;
                }
                if (ENTRY_NIB_R(e, byte4)->lo4 != 0)
                    PAL_ROW(obj, PAL_SHADOW)[ENTRY_NIB_R(e, byte4)->lo4] = PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->lo4];
                if (ENTRY_NIB_R(e, byte4)->hi4 != 0)
                    PAL_ROW(obj, PAL_SHADOW)[ENTRY_NIB_R(e, byte4)->hi4] = PAL_ROW(obj, obj->buf1C)[ENTRY_NIB_R(e, byte4)->hi4];
                if (ENTRY_BITS0_R(e)->bit2)
                    gSys[0] |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
                else
                    gSys[1] |= 1 << ENTRY_NIB_R(e, byte1)->lo4;
            }
            if (e->byte5 <= e->unk8) {
                e->unk8 = 0;
                if (ENTRY_BITS0_R(e)->mid3 == 5) {
                    if (e->buf14 == NULL || ++ENTRY_NIB_R(e, byte19)->lo4 > 1) {
                        if (e->unk6 == 0xFFFF)
                            release = 1;
                        else
                            e->unk8 |= 0xFFFF;
                    }
                } else if (e->buf14 == NULL) {
                    ENTRY_NIB_R(e, byte19)->hi4 ^= 3;
                } else if (++ENTRY_NIB_R(e, byte19)->hi4 > 2) {
                    ENTRY_NIB_R(e, byte19)->hi4 = 0;
                }
            }
            break;
        }
        if (ENTRY_BITS0_R(e)->mid3 != 0 && e->byte5 != 0 && e->unk8 != 0xFFFF)
            e->unk8++;
        if (e->unk6 != 0xFFFF)
            e->unk6++;
        if (release) {
            menu_entry_refresh(obj, i, 0);
            release = 0;
        }
    }
    if (obj->unk34 == 0)
        return;
    obj->unk4A += *(s8 *)&obj->unk48;
    if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->unk4A << 5, obj->unk34) == 0) {
        obj_draw_tile_rows(obj, (u32)obj->buf1C, gUnk_02000080,
            (u16)MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->unk4A << 5, obj->unk34), obj->unk36, obj->unk30, 0);
        obj_draw_tile_rows(obj, (u32)obj->buf1C + 0x200, gUnk_02000280,
            (u16)MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->unk4A << 5, obj->unk34), obj->unk38, obj->unk30, 0);
        gSys[1] |= obj->unk36;
        gSys[0] |= obj->unk38;
    }
    if (obj->unk32 & 8) {
        if (*(s8 *)&obj->unk48 == 1 && obj->unk34 <= obj->unk4A) {
            obj->unk48 = 0xFF;
            obj->unk4A = obj->unk34;
            return;
        }
        if (obj->unk48 != 0xFF || obj->unk4A != 0)
            return;
        if (obj->unk32 & 0x10) {
            if (obj != NULL) {
                struct TableEntry *entry;
                s32 n;

                obj->vtable = gMenuTableVtable;
                entry = obj->entries2C;
                for (n = 0; n < obj->count24; n++, entry++) {
                    if ((entry->byte0 & 3) != 0) {
                        if (ENTRY_BITS0_R(entry)->mid3 & 6) {
                            if (entry->buf14 != NULL)
                                heap_free_b(entry->buf14);
                            heap_free_b(entry->buf10);
                        }
                        heap_free_b(entry->tiles0C);
                    }
                }
                if (obj->entries2C != NULL)
                    heap_free_a(obj->entries2C);
                if (obj->buf20 != NULL)
                    heap_free_a(obj->buf20);
                if (obj->buf1C != NULL)
                    heap_free_a(obj->buf1C);
                task_remove(obj, 3);
            }
        } else {
            obj->unk32 = 0;
            obj->unk30 = 0;
            obj->unk34 = 0;
            obj->unk46 = 0;
            obj->unk48 = 0;
        }
    } else if ((obj->unk32 & 4) ? obj->unk34 <= obj->unk4A : obj->unk4A == 0) {
        if (obj->unk32 & 0x10) {
            if (obj != NULL) {
                struct TableEntry *entry;
                s32 n;

                obj->vtable = gMenuTableVtable;
                entry = obj->entries2C;
                for (n = 0; n < obj->count24; n++, entry++) {
                    if ((entry->byte0 & 3) != 0) {
                        if (ENTRY_BITS0_R(entry)->mid3 & 6) {
                            if (entry->buf14 != NULL)
                                heap_free_b(entry->buf14);
                            heap_free_b(entry->buf10);
                        }
                        heap_free_b(entry->tiles0C);
                    }
                }
                if (obj->entries2C != NULL)
                    heap_free_a(obj->entries2C);
                if (obj->buf20 != NULL)
                    heap_free_a(obj->buf20);
                if (obj->buf1C != NULL)
                    heap_free_a(obj->buf1C);
                task_remove(obj, 3);
            }
        } else {
            obj->unk32 = 0;
            obj->unk30 = 0;
            obj->unk34 = 0;
            obj->unk46 = 0;
            obj->unk48 = 0;
        }
    }
}
