#include "global.h"
#include "structs.h"
#include "struct/vt_slot.h"
#include "struct/mode3.h"
#include "struct/child_obj.h"
#include "struct/bit1.h"
#include "struct/bit0.h"
#include "struct/flags20_c.h"
#include "struct/sprite_flags.h"
#include "struct/word20_c.h"
#include "struct/sys_keys28.h"
#include "struct/bits33_c.h"
#include "enemy/enemy_motion.h"
#include "field/hit_block.h"
#include "field/obj_child_forward.h"
#include "field/obj_motion.h"
#include "field/obj_script_init.h"
#include "field/obj_settle_on_tiles.h"
#include "gfx/sprite_parts.h"
#include "menu/item_use.h"
#include "scene/obj_blocks.h"
#include "scene/object_defs.h"
#include "scene/scene_obj.h"
#include "scene/sprite_nodes.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "text/window.h"
#include "field/obj_flags.h"
#include "struct/sys.h"
#include "struct/sprite_obj.h"

extern struct Sys gSys;

struct ObjVtable
{
    u8 filler0[8];
    struct VtSlot slot8;
    struct VtSlot slot10;
    struct VtSlot slot18;
    s16 thisOffset;
    u16 filler22;
    void (*update)(void *);
    struct VtSlot slot28;
    struct VtSlot slot30;
    u8 filler38[8];
    struct VtSlot slot40;
    struct VtSlot slot48;
    struct VtSlot slot50;
    struct VtSlot slot58;
    struct VtSlot slot60;
    struct VtSlot slot68;
    struct VtSlot slot70;
    u8 filler78[0x10];
    struct VtSlot slot88;
};

struct MainObj
{
    u8 filler0[0x0C];
    s32 x; /* 8.8 fixed point; the sprite's posX is whole pixels */
    s32 y; /* 8.8 fixed point; the sprite's posY is whole pixels */
    u8 filler14[0x20F - 0x14];
    u8 flags20F; /* bit 1: the sprite follows x and y */
    u8 filler210[0x214 - 0x210];
    u32 unk214_0 : 13;
    u32 unk214_13 : 4;
    u32 unk214_17 : 15;
    u8 filler218[0x23D - 0x218];
    u8 unk23D;
    u8 filler23E[0x294 - 0x23E];
    struct SpriteObj *sprite;
};

struct ObjTimer
{
    u8 filler0[0x23B];
    u8 unk23B;
    u8 filler23C[0x33E - 0x23C];
    u16 unk33E;
    s16 timer340;
};

struct HookObj
{
    u8 filler0[0x198];
    void (*hook198)();
    u8 filler19C[4];
    void (*hook1A0)();
};

struct FramePos
{
    u16 x;
    u16 y;
};

/* The map screen: a map larger than the screen, scrolled with the d-pad, with a marker
   on it and an arrow at each edge there is more map beyond. */
struct MapWindow
{
    u8 filler0[0x1C];
    s16 scrollX;
    s16 scrollY;
    u16 mapWidth;       /* pixels */
    u16 mapHeight;
    u16 mapLayout;      /* given to map_obj_start */
    u16 markerX;        /* on the map */
    u16 markerY;
    u16 id;             /* looked up in gWindowSizeTable */
    u32 arrowUp;        /* edge arrows, in gWindowSpritePoints order */
    u32 arrowRight;
    u32 arrowDown;
    u32 arrowLeft;
    u8 *marker;
    u8 *block;
    u8 *map;
    u8 *fader;          /* fades the screen in and out */
};

struct Mid8Bits
{
    u16 b0 : 1;
    u16 mid : 8;
    u16 rest : 7;
};

struct Mid2At1
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct Mid4At6
{
    u16 lo6 : 6;
    u16 mid4 : 4;
    u16 rest : 6;
};

/* animation step counter in bits 1-8 of the halfword at 0x33E */
struct AnimStepP
{
    u16 b0 : 1;
    s16 step : 8;
    u16 rest : 7;
};

/* a sprite's attributes saved in its object (obj_save_sprite_attrs, obj_copy_sub_fields) so a
 * new sprite can take them over; each field names the SpriteObj field it is saved from */
struct ObjShadow298
{
    u8 filler0[0x298];
    u8 active : 1;   /* the fields below hold a saved sprite */
    u8 mirror : 1;   /* 0x11 bit 6 */
    u8 b23 : 2;      /* 0x1F bits 0-1 */
    u8 b45 : 2;      /* 0x1F bits 2-3 */
    u8 b67 : 2;      /* 0x12 bits 1-2 */
    u8 b0 : 1;       /* 0x12 bit 3 */
    u8 b1 : 1;       /* 0x12 bit 4 */
    u8 rest299 : 6;
    u8 filler29A;
    u8 unk29B;       /* 0x21 */
    u8 unk29C;       /* 0x23 */
    u8 filler29D;
    u16 unk29E;      /* 0x2A */
    u16 unk2A0;      /* 0x2C */
    u16 unk2A2;      /* 0x04 */
    u16 unk2A4;      /* 0x06 */
};

/* object flag bits at 0x33C that obj_replace_sprite tests */
#define OBJ_FLAG_HIDDEN      1 /* no pending sprite takes over the old one's attributes */
#define OBJ_FLAG_REPLACE_NOW 4 /* the sprite is replaced at once, no pending sprite */

/* animation level in bits 10-16 of the word at 0x33C (a hit block: how many of its drop it gave) */
struct ObjAnimWord33C
{
    u8 filler0[0x33C];
    u32 lo10 : 10;
    u32 level : 7;
    u32 rest : 15;
};

/* animation frame in bits 6-9 of the halfword at 0x33C (a hit block: what its drop looks like, drop_roll bits 0-3) */
struct ObjAnimHalf33C
{
    u8 filler0[0x33C];
    u16 lo6 : 6;
    u16 frame : 4;
    u16 rest : 6;
};


/* a hit block's repeat hits (obj_apply_anim_code) */
struct ObjTimers340
{
    u8 filler0[0x340];
    s16 timer340; /* hits left */
    s16 timer342; /* frames left for the next hit, -1 before the first one */
    u16 unk344;
};

/* width field of a sprite, raised to the measured size of its graphics */
struct SpriteW28
{
    u8 filler0[0x28];
    u16 width : 9;
    u16 rest : 7;
};


/* window task header: state, linked block and class pointer */
struct WinHead
{
    u8 state;
    u8 filler1[0x13];
    u8 *block14;
    u32 class18;
};

extern u8 gUnk_03000C80[];
extern struct FramePos gWindowSpritePoints[];
extern s8 gWindowScrollTable[];
void copy_track_limits(u8 *obj, u16 track, u16 *outA, u16 *outB);
struct MenuTable;
void sub_08115F54(struct MenuTable *obj, u8 mode, u16 colour, u32 frames, u32 bgRows, u32 objRows, s32 extraSrc, s32 extraDst);
u8 sub_obj_running(void *menu);
struct MapObj;
void obj_release_parts(struct MapObj *obj, u32 mode);
void menu_obj_free(struct MenuTable *menu, u32 taskKind);


/* state bits of an object and the link flags that update them */
struct ObjLink33C
{
    u8 filler0[0x214];
    u8 state : 3;
    u8 rest214 : 5;
    u8 filler215[0x33C - 0x215];
    u8 b0 : 1;
    u8 b1 : 1;
    u8 childState : 3;
    u8 rest : 2;
    u8 restore : 1;
    u8 saved : 3;
    u8 rest33D : 5;
};

struct ObjInitS
{
    u8 filler0[0x23B];
    u8 unk23B;
    u8 filler23C[0x338 - 0x23C];
    struct ObjVtable *vtable;
    u8 flags;
    u8 filler33D;
    u16 mask;
    s16 timer340;
    u16 timerB342;
    s16 unk344;     /* hit block: its id (BLOCK_HIT_FLAG), -1 for none */
    u32 unk348;     /* hit block: its 6-byte map entry (obj_init_from_entry) */
    u32 unk34C;     /* pending sprite (obj_activate_sprite) */
};

/* the object's pending sprite (ObjInitS.unk34C), built in the background and swapped in later */
#define OBJ_PENDING_SPRITE(obj) (*(struct SpriteObj **)((obj) + 0x34C))

extern u8 *gUnk_03000FC0;
/* the game's flags (test_flag, set_flag) */
#define GAME_FLAGS (gUnk_03000FC0 + 0x38C)
/* game flag set once the map's hit block `id` has been hit */
#define BLOCK_HIT_FLAG(id) ((u16)((id) + 0x1360))
extern const u16 gSpriteSelectAnimTable[];
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);

extern const u8 gObjBaseClass[];
extern const u8 gObjForwardChildClass[];
extern const u8 gObjAttachedChildClass[];
extern const u8 gObjFlagsClass[];
extern const u8 gObjStateClass[];

extern u32 gUnk_03000D48;
extern u32 gUnk_03000D4C;
extern u8 gUnk_0203FFB8[];

static inline void obj_base_teardown(u8 *obj, u32 flags)
{
    ((struct ChildObj *)obj)->unk338 = (struct ObjVtable *)gObjBaseClass;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

extern const u16 gSpriteSelectAnimTable[];
extern const u8 gObjAnimOffsetTable[];
extern u8 gObjAnimWaveTable[]; /* not const: its frames are tested as plain bytes */

struct MenuTable *menu_obj_init(struct MenuTable *obj, u8 kind, const u8 *tag, u8 entryCount);
void *map_obj_start(void *obj, u32 a, u8 *table, u32 c, s32 x, s32 y, void *d);
extern u8 gWindowStateClass[];
extern u8 gWindowSubBlockClass[];
extern u8 gWindowCreateBlockTag[];
extern u8 gWindowCreateBlock2Tag[];
extern u8 gWindowCreateSpriteTag[];
extern u16 gWindowSizeTable[];
/* Sets up the map screen task: blanks the display, looks up the map layout and marker
   position for this id, then creates its sub-task, the screen fader and the map object. */
struct MapWindow *window_create(struct MapWindow *window, u8 kind, u8 *taskData, u16 id)
{
    u16 *entry;
    u8 *block;
    u8 *fader;
    u8 *map;
    struct Sys *sys;

    task_insert((struct ListNode *)window, kind, taskData);
    ((struct WinHead *)window)->class18 = (u32)gWindowStateClass;
    *(u16 *)0x02000000 = 0; /* display control: everything off */
    sys = &gSys;
    sys->palMask = 0; /* no palettes to reload */
    window->id = id;
    window->mapLayout = 0x200;
    window->scrollX = 0;
    window->scrollY = 0;
    window->mapWidth = 0;
    window->mapHeight = 0;
    window->markerX = SCREEN_WIDTH / 2;
    window->markerY = SCREEN_HEIGHT / 2;
    /* gWindowSizeTable: {id, layout, marker x, marker y} records, ended by 0xFFFF */
    for (entry = gWindowSizeTable; entry[0] != 0xFFFF; entry += 4)
    {
        if (entry[0] == id)
        {
            window->mapLayout = entry[1];
            window->markerX = entry[2];
            window->markerY = entry[3];
            break;
        }
    }
    block = heap_alloc2(0x1C, 0, gWindowCreateBlockTag, 1);
    task_insert((struct ListNode *)block, 8, gWindowCreateBlockTag);
    ((struct WinHead *)block)->class18 = (u32)gWindowSubBlockClass;
    window->block = block;
    *(struct MapWindow **)(block + 0x14) = window;
    set_flag_2_2(block);
    fader = (u8 *)menu_obj_init(heap_alloc2(0x5C, 0, gWindowCreateBlock2Tag, 0), 8, gWindowCreateBlock2Tag, 8);
    window->fader = fader;
    *(struct MapWindow **)(fader + 0x14) = window;
    set_flag_2_2(fader);
    map = map_obj_start(heap_alloc2(0x59C, 0, gWindowCreateSpriteTag, 0), 8, (u8 *)gWindowCreateSpriteTag,
                        window->mapLayout, window->scrollX, window->scrollY, window->fader);
    window->map = map;
    *(struct MapWindow **)(map + 0x14) = window;
    init_obj_09a8(0x15C0, 0, 1, 0x80);
    return window;
}

/* Task of the map screen: once the map is loaded, creates the edge arrows and the marker,
   scrolls so the marker is in the middle, fades in, scrolls with the d-pad until B is
   pressed, fades out and frees everything. */
void window_state_step(struct MapWindow *window)
{
    u32 *arrows;
    u16 *width;
    u16 *height;
    s32 i;
    u32 dir;
    struct Sys *sys;
    struct FramePos *points;

    switch (((struct WinHead *)window)->state)
    {
    case 0:
        if (*(s16 *)(window->map + 0x1C) != 0) /* map still loading */
        {
            break;
        }
        i = 0;
        width = &window->mapWidth;
        height = &window->mapHeight;
        arrows = &window->arrowUp;
        points = gWindowSpritePoints;
        for (; i < 4; i++)
        {
            arrows[i] = (u32)create_obj_de4(0, 0x80FE, 1, -1, -1, -1, -1);
            obj_load_record((void *)arrows[i], i, -1, 0, 0);
            ((struct FramePos *)arrows[i])->x = points[i].x;
            ((struct FramePos *)arrows[i])->y = points[i].y;
        }
        window->marker = (u8 *)create_obj_de4(0, 0x80FD, 1, -1, -1, -1, -1);
        obj_load_record((struct RecObj *)window->marker, 0, -1, (void (*)(void *, s32))0, 0);
        ((struct SpriteFlags *)window->marker)->lo2 = 2;
        set_flags_2_3(window->block);
        copy_track_limits(window->map, 2, width, height);
        ((struct WinHead *)window)->state = 1;
        break;
    case 1:
        if (gUnk_03000C80[0] != 0)
        {
            break;
        }
        set_flags_2_3(window->fader);
        sprite_update_cd0((struct ObjNode *)window->marker);
        window->scrollX = window->markerX - 0x78;
        window->scrollY = window->markerY - 0x58;
        scroll_clamp((struct WinObj *)window);
        scene_update_sprites((u8 *)window);
        ((struct WinHead *)window)->state = 2;
        break;
    case 2:
        if (window->marker[0x13] & 3)
        {
            break;
        }
        sys = &gSys;
        sys->palMask = -1; /* reload every palette */
        sub_08115F54((struct MenuTable *)window->fader, 0, 0, 0x10, 0xFFFF, 0xFFFF, 0, 0);
        *(u16 *)0x02000000 = DISPCNT_OBJ_ON | DISPCNT_BG3_ON | DISPCNT_BG2_ON | DISPCNT_BG1_ON
                           | DISPCNT_OBJ_1D_MAP;
        ((struct WinHead *)window)->state = 3;
        break;
    case 3:
        if (sub_obj_running(window->fader) == 0) /* faded in */
        {
            ((struct WinHead *)window)->state = 4;
        }
        break;
    case 4:
        if (gSys.keys[0].pressed & B_BUTTON)
        {
            sub_08115F54((struct MenuTable *)window->fader, 4, 0, 0x10, 0xFFFF, 0xFFFF, 0, 0);
            set_slot_value(0x61, -1);
            ((struct WinHead *)window)->state = 5;
        }
        else
        {
            /* gWindowScrollTable: an (x, y) step for each combination of d-pad keys */
            dir = (gSys.keys[0].held & (DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN)) >> 4;
            window->scrollX += gWindowScrollTable[dir * 2];
            window->scrollY += gWindowScrollTable[dir * 2 + 1];
        }
        scroll_clamp((struct WinObj *)window);
        scene_update_sprites((u8 *)window);
        break;
    case 5:
        if (sub_obj_running(window->fader) != 0) /* still fading out */
        {
            break;
        }
        set_flags_2_3(((struct WinHead *)window)->block14);
        if (window != NULL)
        {
            ((struct WinHead *)window)->class18 = (u32)gWindowStateClass;
            run_pending_obj_callbacks();
            if (window->map != NULL)
            {
                obj_release_parts((struct MapObj *)window->map, 3);
            }
            if (window->block != NULL)
            {
                *(u32 *)(window->block + 0x18) = (u32)gWindowSubBlockClass;
                task_remove((struct ListNode *)window->block, 3);
            }
            if (window->fader != NULL)
            {
                menu_obj_free((struct MenuTable *)window->fader, 3);
            }
            task_remove((struct ListNode *)window, 3);
        }
        break;
    }
    if ((u8)(((struct WinHead *)window)->state - 3) <= 2)
    {
        update_obj_list();
    }
}

/* Moves the map window's marker to its scrolled position, then shows each edge arrow only
   while there is map beyond that edge (released otherwise). */
void scene_update_sprites(u8 *obj)
{
    struct MapWindow *window;

    window = (struct MapWindow *)obj;
    ((struct FramePos *)window->marker)->x = window->markerX - window->scrollX;
    ((struct FramePos *)window->marker)->y = window->markerY - window->scrollY;
    if (window->scrollY == 0)
    {
        obj_release_slots((struct ObjNode *)window->arrowUp);
    }
    else
    {
        sprite_update_cd0((struct ObjNode *)window->arrowUp);
    }
    if (window->scrollX == window->mapWidth - SCREEN_WIDTH)
    {
        obj_release_slots((struct ObjNode *)window->arrowRight);
    }
    else
    {
        sprite_update_cd0((struct ObjNode *)window->arrowRight);
    }
    if (window->scrollY == window->mapHeight - SCREEN_HEIGHT)
    {
        obj_release_slots((struct ObjNode *)window->arrowDown);
    }
    else
    {
        sprite_update_cd0((struct ObjNode *)window->arrowDown);
    }
    if (window->scrollX == 0)
    {
        obj_release_slots((struct ObjNode *)window->arrowLeft);
    }
    else
    {
        sprite_update_cd0((struct ObjNode *)window->arrowLeft);
    }
}

/* Builds this frame's OAM: runs the object list's pass, sorts the list with the sort routine in the
   copied heap block (gUnk_03000D48), then writes its sprites into the OAM shadow with the emit
   routine (gUnk_03000D4C). The OAM write pointer lives in gSys at +0x880. */
void obj_emit_oam(void)
{
    struct Sys *base;
    u32 *oamPtr;
    struct ListHeadX *list;
    u32 oam;

    base = &gSys;
    oamPtr = (u32 *)&base->oamCur;
    oam = *oamPtr;
    obj_list_pass_0a8c();
    ((void (*)(u32, u32))gUnk_03000D48)(((struct ListHeadX *)gUnk_0203FFB8)->head3C,
        ((struct ListHeadX *)gUnk_0203FFB8)->head3C + 0xA14);
    list = (struct ListHeadX *)gUnk_0203FFB8;
    oam = ((u32 (*)(u32, u32))gUnk_03000D4C)(list->head3C, oam);
    *oamPtr = oam;
}
