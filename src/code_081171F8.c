/* agbcc: -fno-builtin */
#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/gear_row.h"
#include "struct/bro_stats.h"
#include "struct/gear8_row.h"
#include "struct/sys_bg_dirty.h"
#include "struct/menu_table.h"
#include "struct/table_entry.h"
#include "gfx/sprite_parts.h"
#include "menu/char_menu.h"
#include "menu/item_use.h"
#include "scene/obj_blocks.h"
#include "scene/scene_obj.h"
#include "scene/sprite_nodes.h"
#include "system/agb_main.h"
#include "script/party_rewards.h"
#include "struct/sys.h"

extern struct Sys gSys;

extern u32 gUnk_03000D48;
extern u32 gUnk_03000D4C;
extern u8 gUnk_0203FFB8[];
extern u8 *gParty;
extern struct GearRow gRowTable[];
extern struct GearRow gRowTableC[];
struct Gear8Row;
extern const struct Gear8Row gRowTable8[];
struct ItemRec
{
    u8 unk0;
    u8 unk1;
    u8 filler2[14];
};

struct DropRoll
{
    u32 chance : 2;
    u32 item1 : 4;
    u32 amount1 : 7;
    u32 item2 : 4;
    u32 amount2 : 7;
    u32 rest : 8;
};

extern const u8 gDropRollTable[];
extern struct ItemRec gItemTable[];
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);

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

extern u8 gScreenObjClass[];
extern const u8 gMenuTableVtable[];
extern u8 gScreenChildClass[];
void menu_obj_free(struct MenuTable *menu, u32 taskKind);

void cpu_set(const void *src, void *dst, u32 ctl);
u8 sprite_alloc(struct MenuTable *obj, u8 mode, u16 key, u8 attr, u16 unused4, u16 unused5);
u32 menu_entry_refresh(struct MenuTable *obj, u8 slotIndex, u8 restorePalette);
void sub_08115F54(struct MenuTable *obj, u8 mode, u16 colour, u32 frames, u32 bgRows, u32 objRows, s32 extraSrc, s32 extraDst);
struct MenuTable *menu_obj_init(struct MenuTable *obj, u8 kind, const u8 *tag, u8 entryCount);
void cpu_fast_set(const void *src, void *dst, u32 ctl);
extern const u8 gScreenChildTag[];
extern const u8 gScreenChildTaskTag[];
extern const u8 gScreenMenuTag[];
extern const u8 gScreenBgTilesBlock0[];
extern const u8 gScreenBgTilesBlock1[];
extern const u8 gScreenBgPalette[];
extern u8 gUnk_02000080[];
extern u8 gUnk_0200000A[];

/* A palette test screen (a task; screen_obj_setup, screen_obj_update). */
struct ScreenObj
{
    u8 filler0[0x18];
    void *unk18;                /* class: gScreenObjClass */
    void *unk1C;                /* its sprite object */
    u16 unk20;                  /* 1 while palette unk47 is loaded into slot 0 */
    u16 unk22;
    u16 unk24;
    u8 filler26[0x46 - 0x26];
    u8 unk46;                   /* cursor: palette 0-7 to load */
    u8 unk47;                   /* the palette that was loaded */
    u8 filler48[0x4C - 0x48];
    struct ScreenChild *unk4C;  /* child task, toggled by B */
    void *unk50;                /* its struct MenuTable (sprite / palette slots) */
};

struct ScreenChild
{
    u8 filler0[0x14];
    struct ScreenObj *unk14;
    void *unk18;
    u8 unk1C;
};

/* One hero's record in gParty (Mario, then Luigi), as in code_080E9020. */
struct PartyHero
{
    u8 filler0[0xE];
    u16 hp;
    u16 hpMaxBase;  /* the bro's own value; hpMax is the one in effect (BroStats.maxHpBase) */
    u16 hpMax;
    u16 bp;
    u16 bpMaxBase;
    u16 bpMax;
    u16 powBase;
    u8 filler1C[2];
    u16 defBase;
    u8 filler20[2];
    u16 speedBase;
    u8 filler24[2];
    u16 stacheBase;
    u8 filler28[0x3C - 0x28];
};

#define PARTY_MARIO 0
#define PARTY_LUIGI 1

void cpu_set(const void *src, void *dst, u32 ctl);

/* A menu object's palette fade, as obj_draw_tile_rows sees it (the MenuTable of code_081152FC.c). */
struct PaletteFadeObj
{
    u8 filler0[0x3C];
    u16 *extraSrc;  /* extra 0xA0 colours to fade: source */
    u16 *extraDst;  /* extra 0xA0 colours to fade: destination */
    u8 filler44[0x54 - 0x44];
    /* blends count colours of src towards colour by level, into dst */
    void (*blend)(void *dst, const void *src, u16 colour, u16 count, u16 level);
};

// Draws a menu object's palette fade into its two tile buffers: each run of consecutive set bits in
// rows (one per 8-pixel tile row, 16 in all) is blended from src to dst towards colour by level, or
// filled with colour when fill is set. Then the extra 0xA0 colours, if both pointers are set.
void obj_draw_tile_rows(struct PaletteFadeObj *obj, u8 *src, u8 *dst, u16 level, u16 rows, u16 colour, u8 fill)
{
    u16 runStart;
    s32 inRun;
    s32 bitIndex;
    s32 row;
    u16 value;

    runStart = 0;
    inRun = FALSE;
    for (row = 0; row < 16; row++)
    {
        if (((!((rows >> row) & 1)) && (runStart != row)) && (inRun == TRUE))
        {
            if (fill)
            {
                ((void (*)(u32, void *, u32)) gMemRoutines)((colour << 16) | colour, dst + (runStart * 32), (row - runStart) * 32);
            }
            else
            {
                obj->blend(dst + (runStart * 32), src + (runStart * 32), colour, (row - runStart) * 16, level);
            }
            inRun = FALSE;
            runStart = row + 1;
            if (row == 15)
            {
                break;
            }
        }
        bitIndex = row;
        if (((rows >> bitIndex) & 1) && (inRun == FALSE))
        {
            runStart = row;
            inRun = TRUE;
        }
    }

    if ((row == 16) && (inRun == TRUE))
    {
        if (fill)
        {
            ((void (*)(u32, void *, u32)) gMemRoutines)((colour << 16) | colour, dst + (runStart * 32), (row - runStart) * 32);
        }
        else
        {
            obj->blend(dst + (runStart * 32), src + (runStart * 32), colour, (row - runStart) * 16, level);
        }
    }
    if ((obj->extraSrc != NULL) && (obj->extraDst != NULL))
    {
        if (fill)
        {
            value = colour;
            cpu_set(&value, obj->extraDst, 0x010000A0);
        }
        else
        {
            obj->blend(obj->extraDst, obj->extraSrc, colour, 0xA0, level);
        }
    }
}

/* Moves the menu's saved value (unk44) to unk34 and clears unk44. When `fade` is set, toggles the
 * fade: if it's running (unk32 bit 2), it ends with unk48 = 0xFF; otherwise it starts with unk48 = 1. */
void sub_0811733C(struct MenuTable *obj, u32 fade)
{
    obj->unk34 = obj->unk44;
    obj->unk44 = 0;
    if (fade != 0)
    {
        if (obj->unk32 & 4)
        {
            obj->unk48 = 0xFF;
            obj->unk32 = 0;
        }
        else
        {
            obj->unk48 = 1;
            obj->unk32 = 4;
        }
    }
}

/* Pauses a menu: saves its running counter (unk34) in unk44 and clears it. display_pause calls this for the display's menu. */
void sub_08117380(struct MenuTable *obj)
{
    u16 running = obj->unk34;

    obj->unk44 = running;
    obj->unk34 = 0;
}

/* Reports what a menu object is doing: 4 while its child (unk44) is still pending, 0 when it is
   inactive (unk34 clear), 2 while its bit-2 flag (unk32) is set, and 1 otherwise. */
u32 sub_obj_running(struct MenuTable *menu)
{
    if (menu->unk44 != 0)
    {
        return 4;
    }
    if (menu->unk34 == 0)
    {
        return 0;
    }
    if (menu->unk32 & 4)
    {
        return 2;
    }
    return 1;
}

/* Moves entry `index` of the menu's entry table from mode 2 to mode 1 (other modes are left alone). Entries are 0x1C bytes. */
void menu_entry_mark_1(struct MenuTable *obj, u8 index)
{
    u8 *entries = obj->entries2C;
    u32 offset = index * 0x1C;
    struct TableBits0 *entry = (struct TableBits0 *)(offset + (u32)entries);

    if (entry->lo2 == 2)
    {
        entry->lo2 = 1;
    }
}

/* Switches menu entry `index` from state 1 to state 2 (the reverse of menu_entry_mark_1). Other states are left alone. */
void menu_entry_mark_2(struct MenuTable *obj, u8 index)
{
    u8 *table = obj->entries2C;
    u32 offset = index * 0x1C;
    struct TableBits0 *bits = (struct TableBits0 *)(offset + (u32)table);

    if (bits->lo2 == 1)
    {
        bits->lo2 = 2;
    }
}

// Frees a menu table: the heap blocks of each entry (the second group only for entries
// whose flags bits 4-5 are set), then the entry array and the table's two other buffers,
// and finally removes it from the task list under the given task kind.
void menu_obj_free(struct MenuTable *menu, u32 taskKind)
{
    struct TableEntry *entry;
    s32 index;
    u8 entryFlags;

    menu->vtable = gMenuTableVtable;
    entry = menu->entries2C;
    for (index = 0; index < menu->count24; index++, entry++)
    {
        entryFlags = entry->byte0;
        if ((entryFlags & 3) != 0)
        {
            if (ENTRY_BITS0_R(entry)->mid3 & 6)
            {
                if (entry->buf14 != 0)
                {
                    heap_free_b(entry->buf14);
                }
                heap_free_b(entry->buf10);
            }
            heap_free_b(entry->tiles0C);
        }
    }
    if (menu->entries2C != 0)
    {
        heap_free_a(menu->entries2C);
    }
    if (menu->buf20 != 0)
    {
        heap_free_a(menu->buf20);
    }
    if (menu->buf1C != 0)
    {
        heap_free_a(menu->buf1C);
    }
    task_remove((struct ListNode *)menu, taskKind);
}

struct SprHead { u16 w0; u16 w2; };
/* Sets up a screen object: links it into the task list at prio, creates its child (with its menu
 * object) and its sprite (record 4, placed at 0x50,0x78, bit 3 cleared and bit 1 set in its attribute
 * byte), copies the screen's background tiles and palette into VRAM and sets the BG control
 * registers. Returns obj. */
struct ScreenObj *screen_obj_setup(struct ScreenObj *obj, u8 prio, u8 *arg)
{
    struct ScreenChild *child;
    void *menu;
    void *sprite;
    s32 spriteAttr;

    task_insert((struct ListNode *)obj, prio, arg);
    obj->unk18 = gScreenObjClass;
    obj->unk20 = 0;
    obj->unk46 = 0;
    obj->unk24 = 0;
    obj->unk22 = 0;
    child = heap_alloc2(0x20, 0, gScreenChildTag, 0);
    task_insert((struct ListNode *)child, 8, (u8 *)gScreenChildTaskTag);
    child->unk18 = gScreenChildClass;
    child->unk1C = 0;
    obj->unk4C = child;
    menu = heap_alloc2(0x5C, 0, gScreenMenuTag, 0);
    obj->unk50 = menu_obj_init(menu, 8, gScreenMenuTag, 0x10);
    obj->unk4C->unk14 = obj;
    init_obj_09a8(0, 0, 0, 0);
    sprite = create_obj_de4(0, 0x1001, 0, -1, -1, -1, -1);
    obj->unk1C = sprite;
    obj_load_record(sprite, 4, -1, 0, 0);
    sprite_update_cd0(obj->unk1C);
    spriteAttr = ((u8 *)obj->unk1C)[0x12];
    spriteAttr = (spriteAttr & -7) | 2;
    ((u8 *)obj->unk1C)[0x12] = spriteAttr;
    ((struct SprHead *)obj->unk1C)->w0 = 0x50;
    ((struct SprHead *)obj->unk1C)->w2 = 0x78;
    cpu_fast_set(gScreenBgTilesBlock0, (void *)0x06000000, 0x1E0);
    cpu_fast_set(gScreenBgTilesBlock1, (void *)0x06001000, 0x160);
    cpu_set(gScreenBgPalette, gUnk_02000080, 0x04000008);
    gSys.bgPalDirty = 0xFF;
    {
        register vu16 *bgCnt asm("r1") = (vu16 *)gUnk_0200000A;

        *bgCnt = 0x201;
        bgCnt -= 5;
        *bgCnt = 0x1340;
    }
    return obj;
}

void obj_toggle_1c(struct MenuObj *obj);
/* Per-frame input of the palette test screen: Up/Down move the cursor over palettes 0-7, A loads the
   selected one into slot 0 of the screen's MenuTable (sprite_alloc) or frees it again
   (menu_entry_refresh), R fades the palettes to black over 8 frames, B toggles the child task and
   Start closes the screen (as screen_obj_release does). */
void screen_obj_update(struct ScreenObj *screen)
{
    u8 *cursor;
    s32 index;

    if (gSys.keys[0].pressed & DPAD_UP)
    {
        cursor = &screen->unk46;
        index = *cursor;
        if (index == 7)
        {
            goto cursor_done;
        }
        index = index + 1;
        goto cursor_store;
    }
    if (gSys.keys[0].pressed & DPAD_DOWN)
    {
        cursor = &screen->unk46;
        index = *cursor;
        if (index == 0)
        {
            goto cursor_done;
        }
        index = index - 1;
    }
    else
    {
        goto cursor_done;
    }
cursor_store:
    *cursor = index;
cursor_done:
    if (gSys.keys[0].pressed & A_BUTTON)
    {
        if (screen->unk20 == 0)
        {
            sprite_alloc(screen->unk50, 0, screen->unk46, 0xFF, 0xFFFF, 0xFFFF);
            screen->unk47 = screen->unk46;
        }
        else
        {
            menu_entry_refresh(screen->unk50, 0, 1);
        }
        screen->unk20 ^= 1;
    }
    if (gSys.keys[0].pressed & R_BUTTON)
    {
        sub_08115F54(screen->unk50, 4, 0, 8, 0x7FFF, 0xFFFF, 0, 0);
    }
    if (gSys.keys[0].pressed & B_BUTTON)
    {
        obj_toggle_1c((struct MenuObj *)screen->unk4C);
    }
    if (gSys.keys[0].pressed & START_BUTTON)
    {
        if (screen != 0)
        {
            screen->unk18 = gScreenObjClass;
            run_pending_obj_callbacks();
            if (screen->unk50 != 0)
            {
                menu_obj_free((struct MenuTable *)screen->unk50, 3);
            }
            if (screen->unk4C != 0)
            {
                task_remove((struct ListNode *)screen->unk4C, 3);
            }
            task_remove((struct ListNode *)screen, 3);
        }
    }
}

// One frame of the object pass: updates the object list, sorts it (the sort routine copied to
// gUnk_03000D48), then writes its sprites into the OAM buffer (gUnk_03000D4C). The OAM write
// pointer lives at gSys + 0x880 and is saved and restored around the pass.
void run_frame_hooks(void)
{
    struct Sys *sys;
    u32 *oam_slot;
    struct ListHeadX *list;
    u32 oam;

    sys = &gSys;
    oam_slot = (u32 *)&sys->oamCur;
    oam = *oam_slot;
    update_obj_list();
    obj_list_pass_0a8c();
    ((void (*)(u32, u32))gUnk_03000D48)(((struct ListHeadX *)gUnk_0203FFB8)->head3C,
        ((struct ListHeadX *)gUnk_0203FFB8)->head3C + 0xA14);
    list = (struct ListHeadX *)gUnk_0203FFB8;
    oam = ((u32 (*)(u32, u32))gUnk_03000D4C)(list->head3C, oam);
    *oam_slot = oam;
}

/* Flips bit 0 of the flag byte at 0x1C; the B-button handler uses it to toggle the child menu object. */
void obj_toggle_1c(struct MenuObj *obj)
{
    obj->cursor1C ^= 1;
}

/* Releases a palette test screen: resets its class, runs the pending object callbacks, then frees its
 * menu table and its child task (if any) and removes the screen's own task. */
void screen_obj_release(struct ScreenObj *obj, u32 kind)
{
    obj->unk18 = gScreenObjClass;
    run_pending_obj_callbacks();
    if (obj->unk50 != 0)
    {
        menu_obj_free(obj->unk50, 3);
    }
    if (obj->unk4C != 0)
    {
        task_remove((struct ListNode *)obj->unk4C, 3);
    }
    task_remove((struct ListNode *)obj, kind);
}

/* Sets up a screen's child object: inserts its task (kind, data), points its class at
 * gScreenChildClass and clears unk1C. Returns obj. */
struct MenuObj *screen_child_init(struct MenuObj *obj, u8 kind, u8 *data)
{
    task_insert((struct ListNode *)obj, kind, data);
    obj->vtable = gScreenChildClass;
    obj->cursor1C = 0;
    return obj;
}

void *memcpy(void *dst, const void *src, unsigned long n);
extern const u16 gMenuListModeCounts[];

// Raise cur toward range: by step, or to a quarter, half or all of range for the special steps.
static inline s32 text_step(s32 cur, s32 range, s32 step)
{
    switch (step)
    {
    case 0xFFFD:
        cur = range >> 2;
        if (range & 3)
            cur++;
        break;
    case 0xFFFE:
        cur = range >> 1;
        if (range & 1)
            cur++;
        break;
    default:
        cur += step;
        if (cur > range)
            cur = range;
        break;
    case 0xFFFF:
        cur = range;
        break;
    }
    return cur;
}

// The same, reading the current value through a pointer.
static inline s32 text_raise(u16 *p, s32 range, s32 step)
{
    s32 cur = *p;

    switch (step)
    {
    case 0xFFFD:
        cur = range >> 2;
        if (range & 3)
            cur++;
        break;
    case 0xFFFE:
        cur = range >> 1;
        if (range & 1)
            cur++;
        break;
    default:
        cur += step;
        if (range >= cur)
            break;
    case 0xFFFF:
        cur = range;
        break;
    }
    return cur;
}

struct BroStatsBlock
{
    struct BroStats bro[3];
};

#define BRO(i) (((struct BroStatsBlock *)gParty)->bro[i])

#define STAT_MAX 999

// An entry of gItemTable (16 bytes per item id).
struct ItemDef
{
    u8 kind; // enum ItemKind
    u8 filler1[7];
    u16 amount; // or ITEM_AMOUNT_QUARTER/HALF/FULL for restoring items
    u8 fillerA[6];
};

#define ITEM_AMOUNT_QUARTER 0xFFFD
#define ITEM_AMOUNT_HALF 0xFFFE
#define ITEM_AMOUNT_FULL 0xFFFF

#define ITEM_TARGET_BOTH 0xFD // text_slot_set target: both bros
#define ITEM_STAT_NONE 0xFF   // text_slot_set stat: none chosen

// What an item does when used (text_slot_set).
enum ItemKind
{
    ITEM_KIND_HEAL_HP = 1,
    ITEM_KIND_REVIVE = 3,          // only on a bro with 0 HP
    ITEM_KIND_RAISE_MAX_HP = 4,
    ITEM_KIND_RAISE_DEF = 5,
    ITEM_KIND_RAISE_STACHE = 6,
    ITEM_KIND_RAISE_MAX_BP = 7,
    ITEM_KIND_RAISE_POW = 8,
    ITEM_KIND_RAISE_SPEED = 9,
    ITEM_KIND_RAISE_CHOSEN = 0xA,  // raises the stat the player picks (kind 4 + stat)
    ITEM_KIND_HEAL_BP = 11,
    ITEM_KIND_HEAL_HP_BP = 12,
};


extern const u8 gCharMenuEntryCounts[];

#define BRO_RECORD_SIZE 0x3C // one bro's record in gParty

// A bro's three gear slots in his gParty record: each holds a row id of its gear table, or
// GEAR_NONE. recalc_char_stats adds the gear's stat bonuses to the bro's stats.
#define BRO_GEAR_SLOT_0 0x32 // a row of gRowTable (GEAR_ROW_SIZE bytes)
#define BRO_GEAR_SLOT_1 0x31 // a row of gRowTableC (GEAR_ROW_SIZE bytes)
#define BRO_GEAR_SLOT_2 0x33 // a row of gRowTable8 (GEAR8_ROW_SIZE bytes)
#define GEAR_NONE 0xFF

// A gRowTable / gRowTableC row has two stat bonuses: a stat kind byte (0x64-0x67 picks the stat,
// see recalc_char_stats) followed by the u16 amount 2 bytes on.
#define GEAR_ROW_SIZE 20
#define GEAR_ROW_BONUS1_STAT 6
#define GEAR_ROW_BONUS2_STAT 10
#define GEAR8_ROW_SIZE 8
#define GEAR8_ROW_BONUS_STAT 4 // a gRowTable8 row's only stat bonus
