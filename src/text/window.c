/* Window tasks (the map screen window, scroll clamp, window frames) and the text box task:
 * open, step, draw, place and free. */

#include "global.h"
#include "struct/obj_lists.h"
#include "struct/sprite_flags.h"
#include "struct/sys.h"
#include "struct/sprite_pos.h"
#include "struct/bg_req_bits.h"
#include "struct/save_opts.h"
#include "struct/lang_text.h"
#include "struct/sys_flags888.h"
#include "field/map_loader.h"
#include "menu/menu_objects.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/scene_obj.h"
#include "scene/sprite_nodes.h"
#include "system/agb_main.h"
#include "text/window.h"
#include "structs.h"
#include "scene/scene_overlay.h"
#include "system/save_game.h"
#include "ram_routines.h"

extern struct Sys gSys;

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
struct MapObj;
void obj_release_parts(struct MapObj *obj, u32 mode);

extern u32 (*gUnk_03000D48)();
extern u32 (*gUnk_03000D4C)();
extern struct ObjLists gUnk_0203FFB8;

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
    map = (u8 *)map_obj_start(heap_alloc2(0x59C, 0, gWindowCreateSpriteTag, 0), 8, (u8 *)gWindowCreateSpriteTag,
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
        if ((u8)sub_obj_running((struct MenuTable *)window->fader) == 0) /* faded in */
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
        if ((u8)sub_obj_running((struct MenuTable *)window->fader) != 0) /* still fading out */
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
    u32 oam;

    base = &gSys;
    oamPtr = (u32 *)&base->oamCur;
    oam = *oamPtr;
    obj_list_pass_0a8c();
    gUnk_03000D48(gUnk_0203FFB8.root, gUnk_0203FFB8.root + 0xA14);
    oam = gUnk_03000D4C(gUnk_0203FFB8.root, oam);
    *oamPtr = oam;
}

/* End of the text printer code that gets copied to IWRAM (the next routine starts there). */
void thunk_set_r0_91_jump(void);

void voice_setup_params(void *track, void *src, u32 pitch, u32 a3, u32 a4, u32 a5, u32 a6,
                        u32 a7, u32 a8, u32 a9);
void *voice_set_data_ptr(void *printer, u8 x, u8 y, void *text);
u32 track_run(void *printer);
void cpu_fast_set(const void *src, void *dst, u32 ctl);
extern u8 **gVoiceListTable[];
extern u8 *gBgRequestPtr;
struct WinObj;
struct TextBox;
void driver_tables_init(void *block, const void *params);
extern u8 **gRowPtrTable[];
extern u16 gBoxTileTable[];
extern const u8 gTagSceneObj[];
extern u16 gBoxWidthTable[];
extern u8 iwram_overlay[];
extern u8 *gUnk_03000FFC;
extern void (*gUnk_03000C84)(const void *src, void *dst);
extern const u8 gDescTextbox[];
extern const u8 gDescChild[];
extern const u8 gTagOtdr[];
extern const u8 gTagWinMap[];
extern const u8 gTagDecomp[];
extern const u8 gTagDriver081e37c4[];
extern const u8 gTagVoice[];
extern const u8 gTagTextBuf[];
extern const u8 gTagBwsw[];
extern const u8 gDriverParams[];
extern const u8 gSharedBg083a26d4[];
extern const u8 gOptionsMenuSheet[];
extern const u8 gTextboxFrameTilemap[];
extern const u8 gTextboxObjPaletteA[];
extern const u8 gTextboxObjPaletteB[];
extern const u8 gPaletteRomA[];
extern const u8 gPaletteRomB[];
extern u8 gUnk_02000280[];
extern u16 gUnk_02000008;
extern u16 gUnk_02000010;
extern u16 gUnk_02000050;
extern u16 gUnk_02000054;
extern u16 gUnk_02000080;

struct BoxFlags
{
    u8 mode : 1;
    u8 lang : 3;
    u8 bitA : 1;
    u8 bitB : 1;
    u8 bitC : 1;
    u8 hi : 1;
} __attribute__((packed));

/* TextBox.unk3C with bits 4-6 taken as one field (apply_display_flags). */
struct BoxOpts
{
    u8 mode : 1;
    u8 lang : 3;
    u8 opts : 3;
    u8 hi : 1;
} __attribute__((packed));

struct TextBox
{
    u8 state;
    u8 filler1[0x14 - 1];
    void *unk14;
    const void *unk18;
    s8 unk1C;
    s8 unk1D;
    u8 filler1E[0x20 - 0x1E];
    struct TextChild *unk20;
    void *unk24;
    void *unk28;
    void *unk2C;
    void *unk30;
    void *unk34;
    void *unk38;
    u8 unk3C;                 /* BoxOpts / BoxFlags: language, option bits */
    u8 unk3D;
    u8 unk3E;
    u8 filler3F;
    void *unk40;
    u8 unk44;
    u8 unk45;
    u8 filler46[0x48 - 0x46];
    u8 unk48[8];
    void *unk50;
};

struct TextChild
{
    u8 filler0[0x14];
    struct TextBox *owner;
    const void *desc;
};

/* A box's open/close animation, drawn as window 0 (window_anim_step). */
struct AnimWin
{
    u8 flags; /* bit 0: closing */
    s8 step;  /* 0: idle, else the step (1-8) of the animation */
    u8 x;     /* the box's rectangle in pixels */
    u8 y;
    u8 width;
    u8 height;
};

/* AnimWin.flags as bits */
struct AnimWinFlags
{
    u8 closing : 1;
    u8 rest : 7;
};

/* The text printer (struct TextPrinter in text/text_printer.c; voice_setup_params sets it up,
   voice_set_data_ptr starts a string, track_run draws its next glyph). */
struct TextPrinter
{
    u8 filler0[8];
    u8 *text; /* the next byte to read */
};

struct WinObj
{
    u8 filler0[0x18];
    u32 klass18;
    s16 unk1C;
    s16 unk1E;
    u16 unk20;
    u16 unk22;
    u16 unk24;
    u16 unk26;
    u8 *unk28;                  /* menu screen: 32-byte aligned tile buffer the item text is drawn into */
    u8 filler2C[0xC];
    struct TextPrinter *unk38;  /* menu screen: its text printer */
    u8 unk3C;                   /* menu screen: bits 1-3 language (struct BoxFlags) */
    u8 filler3D[3];
    u8 *unk40;
    u8 *unk44;
    u8 *unk48;
};

/* Keeps the window's scroll (unk1C = X, unk1E = Y) inside the map: below 0 it goes to 0, and above
   map size (unk20 / unk22) minus the 240 x 160 screen it is cut back to that edge. Then the camera is
   clamped to the new scroll in unk44's map. */
void scroll_clamp(struct WinObj *w)
{
    s32 clamped;
    s32 cur;

    if (w->unk1C < 0)
    {
        clamped = 0;
    }
    else
    {
        cur = w->unk1C;
        clamped = w->unk20 - 0xF0;
        if (cur <= clamped)
        {
            goto keep_x;
        }
    }
    w->unk1C = clamped;
keep_x:
    if (w->unk1E < 0)
    {
        clamped = 0;
    }
    else
    {
        cur = w->unk1E;
        clamped = w->unk22 - 0xA0;
        if (cur <= clamped)
        {
            goto keep_y;
        }
    }
    w->unk1E = clamped;
keep_y:
    clamp_camera_to_map((struct TrackObj *)w->unk44, w->unk1C, w->unk1E);
}

/* Frees a window: marks it as a window-state object, releases its parts, sub-block and menu object
 * (each one only if set), then removes the window's task of the given kind. */
void window_free(struct WinObj *w, u32 kind)
{
    w->klass18 = (u32)gWindowStateClass;
    run_pending_obj_callbacks();
    if (w->unk44 != 0)
    {
        obj_release_parts((struct MapObj *)w->unk44, 3);
    }
    if (w->unk40 != 0)
    {
        *(u32 *)(w->unk40 + 0x18) = (u32)gWindowSubBlockClass;
        task_remove((struct ListNode *)w->unk40, 3);
    }
    if (w->unk48 != 0)
    {
        menu_obj_free((struct MenuTable *)w->unk48, 3);
    }
    task_remove((struct ListNode *)w, kind);
}

/* Sets a window sub-block's class (+0x18) to gWindowSubBlockClass, then removes it from its task list with the given kind. */
void window_sub_block_remove(void *block, u32 kind)
{
    *(u32 *)((u8 *)block + 0x18) = (u32)gWindowSubBlockClass;
    task_remove(block, kind);
}

/* Inserts obj as a task of the given kind, then sets its class at +0x18 to the window sub-block class. */
void *window_sub_block_init(void *obj, u8 kind, u8 *data)
{
    task_insert(obj, kind, data);
    *(u32 *)((u8 *)obj + 0x18) = (u32)gWindowSubBlockClass;
    return obj;
}

/* Sets up a message window at tile (x, y), w by h tiles: draws its frame into the tile map (corner, edge
 * and fill tiles, the flipped ones on the right), copies the map to VRAM and starts the window's
 * open animation with its window-layer registers. */
void window_place(window, map, x, y, w, h, vram)
    void *window;
    u16 *map;
    u8 x;
    u8 y;
    u8 w;
    u8 h;
    u16 vram;
{
    s32 i;
    s32 j;
    s32 k;
    s32 l;
    u16 *top;
    u16 *bottom;
    u16 *left;
    u16 *right;
    u16 *row;

    ((void (*)(u32, u16 *, u32))gMemRoutines)(0, map, 0x800);
    map[y * 32 + x] = 0x68;
    map[y * 32 + x + w - 1] = 0x468;
    map[(y + h - 1) * 32 + x] = 0x868;
    map[(y + h - 1) * 32 + x + w - 1] = 0xC68;
    top = &map[y * 32 + x + 1];
    bottom = &map[(y + h - 1) * 32 + x + 1];
    for (i = 0; i < w - 2; i++)
    {
        *top++ = 0x69;
        *bottom++ = 0x869;
    }
    left = &map[(y + 1) * 32 + x];
    right = &map[(y + 1) * 32 + x + w - 1];
    for (j = 0; j < h - 2; j++)
    {
        *left = 0x6A;
        *right = 0x46A;
        left += 32;
        right += 32;
    }
    for (k = 0; k < h - 2; k++)
    {
        row = &map[(y + k + 1) * 32 + x + 1];
        for (l = 0; l < w - 2; l++)
            *row++ = 0x6B;
    }
    dma_copy_or_queue(map, (void *)(vram + 0x06000000), 0x800, 0x20, 0);
    ((struct AnimWinFlags *)window)->closing = 0;
    ((struct AnimWin *)window)->step = 1;
    ((struct AnimWin *)window)->x = x * 8;
    ((struct AnimWin *)window)->y = y * 8;
    ((struct AnimWin *)window)->width = w * 8;
    ((struct AnimWin *)window)->height = h * 8;
    gBgRequestPtr[1] |= 0x20;
    ((struct BgReqWin *)gBgRequestPtr)->win0Right = (w >> 1) + x;
    ((struct BgReqWin *)gBgRequestPtr)->win0Left = (w >> 1) + x;
    ((struct BgReqWin *)gBgRequestPtr)->win0Bottom = y + (h >> 1);
    ((struct BgReqWin *)gBgRequestPtr)->win0Top = y + (h >> 1);
    ((struct WinLayerBits *)&gBgRequestPtr[0x48])->bg0 = 1;
    ((struct WinLayerBits *)&gBgRequestPtr[0x48])->bg1 = 1;
    ((struct WinLayerBits *)&gBgRequestPtr[0x48])->bg2 = 1;
    ((struct WinLayerBits *)&gBgRequestPtr[0x48])->bg3 = 1;
    ((struct WinLayerBits *)&gBgRequestPtr[0x48])->obj = 1;
    ((struct WinLayerBits *)&gBgRequestPtr[0x48])->effects = 0;
    ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg0 = 0;
    ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg1 = 0;
    ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg2 = 1;
    ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg3 = 1;
    ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->obj = 1;
    ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->effects = 0;
    REG_BUF_DISPCNT |= DISPCNT_BG1_ON;
}

/* One frame of a box opening or closing: sets window 0 to the box's rectangle scaled about its
 * centre by step/8 (step 1-8). Opening counts up and turns window 0 off once the box is fully
 * open; closing counts down and turns off window 0 and BG1 once it reaches 0. */
void window_anim_step(struct AnimWin *win)
{
    s32 step;
    s32 next;
    u32 width;
    u8 halfWidth;
    u8 halfHeight;
    u8 closing;
    u8 oldStep;

    if (win->step == 0)
    {
        return;
    }
    width = win->width;
    step = win->step;
    halfWidth = (s32)(width * step) / 16;
    halfHeight = (win->height * step) / 16;

    ((struct BgReqWin *)gBgRequestPtr)->win0Right = halfWidth + ((width >> 1) + win->x);
    ((struct BgReqWin *)gBgRequestPtr)->win0Left = ((win->width >> 1) + win->x) - halfWidth;
    ((struct BgReqWin *)gBgRequestPtr)->win0Bottom = halfHeight + ((win->height >> 1) + win->y);
    ((struct BgReqWin *)gBgRequestPtr)->win0Top = ((win->height >> 1) + win->y) - halfHeight;

    closing = win->flags & 1;
    if (closing == 0)
    {
        oldStep = win->step;
        if (win->step == 8)
        {
            ((struct BgReqBits *)gBgRequestPtr)->win0On = 0;
            win->step = closing;
        }
        else
        {
            win->step = oldStep + 1;
        }
    }
    else
    {
        next = (u8)win->step - 1;
        win->step = next;
        if ((next << 24) == 0)
        {
            ((struct BgReqBits *)gBgRequestPtr)->win0On = 0;
            REG_BUF_DISPCNT &= ~DISPCNT_BG1_ON;
        }
    }
}

struct TextBox *textbox_open(struct TextBox *tb, u8 prio, u8 *tag, u32 mode)
{
  struct TextChild *child;
  u8 *buf;
  u16 *map;
  vu16 *bg;
  vu16 *ofs;
  u32 aligned;
  u32 zeroWord;
  task_insert((struct ListNode *)tb, prio, tag);
  tb->unk18 = gDescTextbox;
  gUnk_02000050 = 0xBF;
  gUnk_02000054 = 0x10;
  *((u16 *) (((u8 *) (&gUnk_02000054)) - 0x54)) = 0;
  frame_update();
  gSys.keys[0].interval = 8;
  ((struct BoxOpts *) (&tb->unk3C))->mode = mode;
  serial_link_enable();
  child = heap_alloc2(0x1C, 0, gTagOtdr, 0);
  task_insert((struct ListNode *)child, 8, (u8 *) gTagOtdr);
  child->desc = gDescChild;
  tb->unk20 = child;
  child->owner = tb;
  tb->unk3D = 0;
  tb->unk1C = 0x10;
  tb->unk40 = heap_alloc(0x800, 1, gTagWinMap, 0);
  ((struct BoxOpts *) (&tb->unk3C))->lang = gSys.lang;
  ((struct BoxOpts *) (&tb->unk3C))->opts = (gSys.optA | (gSys.optB << 1)) | (((((u32) gUnk_03000FFC[8]) << 26) >> 31) << 2);
  tb->unk1D = 0;
  ((void (*)(u32, u8 *, u32)) gMemRoutines)(0, tb->unk48, 8);
  buf = heap_alloc(0x8000, 1, gTagDecomp, 0);
  gUnk_03000C84(gSharedBg083a26d4, buf);
  cpu_fast_set(buf, (void *) 0x06000000, (read_varlen_plus1((u8 *)gSharedBg083a26d4) >> 2) & 0x1FFFFF);
  gUnk_03000C84(gOptionsMenuSheet, buf);
  cpu_fast_set(buf, (void *) 0x06010000, (read_varlen_plus1((u8 *)gOptionsMenuSheet) >> 2) & 0x1FFFFF);
  if (mode == 0)
  {
    u16 *row;
    s32 count;
    cpu_fast_set(gTextboxFrameTilemap, buf, 0x200);
    for (row = ((u16 *) buf) + 0xA0, count = 4; count != 0; count--, row += 0x60)
    {
      u16 *a;
      u16 *b;
      s32 k;
      row[4] = 1;
      row[0x24] = 3;
      row[0x19] = 0x401;
      row[0x39] = 0x403;
      b = row + 0x25;
      a = row + 5;
      for (k = 0; k < 20; k++)
      {
        a[k] = 2;
        b[k] = 0x11;
      }

    }

    cpu_fast_set(buf, (void *) 0x0600D800, 0x200);
  }
  if (buf != NULL)
  {
    heap_free_a(buf);
  }
  init_obj_09a8(0x3000, 8, 0, 0x80);
  tb->unk50 = create_obj_de4(5, 0x6005, 1, -1, -1, -1, -1);
  obj_load_record(tb->unk50, 0, -1, 0, 0);
  if (mode == 0)
  {
    sprite_update_cd0(tb->unk50);
    ((struct SpritePos *) tb->unk50)->x = 0x28;
    ((struct SpritePos *) tb->unk50)->y = 0x2F;
  }
  if (gSys.linkMode == 0)
  {
    cpu_fast_set(gTextboxObjPaletteA, gUnk_02000280, 0x10);
    cpu_fast_set(gPaletteRomA, &gUnk_02000080, 0x78);
  }
  else
  {
    cpu_fast_set(gTextboxObjPaletteB, gUnk_02000280, 0x10);
    cpu_fast_set(gPaletteRomB, &gUnk_02000080, 0x78);
  }
  if (mode == 1)
  {
    gUnk_02000080 = 0x7FFF;
  }
  {
    u16 *sys16 = (u16 *)&gSys;
    register u32 v asm("r0") = 0xFFFF;
    sys16[0] = v;
    v = -1;
    ((s16 *) sys16)[1] = v;
  }
  tb->unk34 = heap_alloc(((u32) thunk_set_r0_91_jump) - ((u32) iwram_overlay), 0, gTagDriver081e37c4, 1);
  driver_tables_init(tb->unk34, gDriverParams);
  tb->unk38 = heap_alloc2(0x14, 0, gTagVoice, 1);
  tb->unk24 = heap_alloc(0x0001C21F, 1, gTagTextBuf, 1);
  aligned = (((u32) tb->unk24) + 0x1F) & (~0x1F);
  tb->unk28 = (void *) aligned;
  tb->unk2C = (void *) (aligned + 0xE100);
  tb->unk30 = heap_alloc(0xF00, 1, gTagBwsw, 1);
  {
    u16 *row;
    s32 i;
    for (row = ((u16 *) tb->unk30) + 0xA0, i = 0, map = tb->unk30; i <= 3; i++, bg = (row += 0x60))
    {
      u16 tile = ((i << 6) + 0x80) | 0xE000;
      u16 *a;
      u16 *b;
      s32 k;
      b = row + 0x24;
      a = row + 4;
      for (k = 0; k < 22; k++, tile++)
      {
        a[k] = tile;
        b[k] = tile + 0x20;
      }

    }

  }
  cpu_fast_set(map, (void *) 0x0600D000, 0x200);
  zeroWord = 0;
  cpu_fast_set(&zeroWord, (void *) 0x06004000, 0x01000008);
  load_tiles_and_voice((struct WinObj *) tb, 0);
  ((void (*)(u32, u8 *, u32)) gMemRoutines)(0, tb->unk2C, 0xE100);
  textbox_draw_rows(tb, 1);
  frame_update();
  textbox_draw_rows(tb, 2);
  frame_update();
  textbox_draw_rows(tb, 3);
  frame_update();
  textbox_draw_rows(tb, 4);
  frame_update();
  textbox_draw_rows(tb, 5);
  frame_update();
  textbox_draw_rows(tb, 6);
  frame_update();
  textbox_draw_rows(tb, 7);
  frame_update();
  if (mode == 0)
  {
    serial_link_enable();
  }
  else
  {
    window_place(tb->unk48, tb->unk40, 9, 4, 0xC, 0xD, 0xC800);
    tb->unk3E = (((u32) tb->unk3C) << 28) >> 29;
    tb->state = 2;
  }
  bg = &gUnk_02000008;
  *(bg++) = 0x1805;
  *(bg++) = 0x1901;
  *(bg++) = 0x1A03;
  *(bg++) = 0x1B03;
  ofs = &gUnk_02000010;
  *(ofs++) = 0;
  *(ofs++) = 0;
  *(ofs++) = 0;
  *(ofs++) = 0;
  *(ofs++) = 0;
  *(ofs++) = 0;
  *(ofs++) = 0;
  *(ofs++) = 0;
  if (mode == 0)
  {
    *((u16 *) 0x02000000) = 0x1C40;
    set_slot_target(0, 0x1E, -1);
    set_slot_fields(0, 0xFF, 0x10);
  }
  else
  {
    *((u16 *) 0x02000000) = 0x3240;
    *((u16 *) 0x02000054) = 0;
  }
  return tb;
}

void textbox_task_step(struct TextBox *tb)
{
    s8 anim;

    switch (tb->state)
    {
    case 0:
    {
        s32 t;

        tb->unk1C--;
        gUnk_02000054 = tb->unk1C;
        t = tb->unk1C;
        if (t != 0)
            break;
        tb->state = 1;
        break;
    }

    case 1:
        if (tb->unk1D > 0)
            tb->unk1D--;
        if ((s8)tb->unk48[1] > 0)
        {
            if ((u8)(tb->unk48[1] - 1) <= 6)
                textbox_draw_rows(tb, 8 - (s8)tb->unk48[1]);
            window_anim_step((struct AnimWin *)&tb->unk48);
            break;
        }
        if (tb->unk1D != 0)
            break;
        if (gSys.keys[0].pressed & 1)
        {
            if ((s8)tb->unk3D != 0)
                break;
            window_place(&tb->unk48, tb->unk40, 9, 4, 0xC, 0xD, 0xC800);
            tb->unk3E = ((struct BoxOpts *)&tb->unk3C)->lang;
            set_slot_value(0x60, -1);
            tb->state = 2;
            break;
        }
        if (gSys.keys[0].pressed & 2)
        {
            if ((u8)apply_display_flags(tb))
            {
                tb->unk1C = 0x10;
                set_slot_fields(0, 0, 0x10);
                tb->state = 8;
                break;
            }
            tb->state = 6;
            break;
        }
        if (gSys.keys[0].fired & 0x40)
        {
            tb->unk3D--;
            if ((s8)tb->unk3D < 0)
                tb->unk3D = 3;
            set_slot_value(0x5F, -1);
        }
        else if (gSys.keys[0].fired & 0x80)
        {
            tb->unk3D++;
            if ((s8)tb->unk3D > 3)
                tb->unk3D = 0;
            set_slot_value(0x5F, -1);
        }
        ((struct SpritePos *)tb->unk50)->y = (s8)tb->unk3D * 24 + 0x2F;
        switch ((s8)tb->unk3D)
        {
        case 0:
            break;
        case 1:
            if ((((struct BoxOpts *)&tb->unk3C)->opts ^ 1) & 1)
            {
                if ((gSys.keys[0].pressed & 0x20) == 0)
                    break;
                ((struct BoxOpts *)&tb->unk3C)->opts |= 1;
                textbox_place_anchor((struct TextboxObj *)tb, gBoxWidthTable[((struct BoxOpts *)&tb->unk3C)->lang * 6],
                    gBoxWidthTable[((struct BoxOpts *)&tb->unk3C)->lang * 6 + 1]);
                set_slot_value(0x5F, -1);
                tb->state = 3;
                break;
            }
            if ((gSys.keys[0].pressed & 0x10) == 0)
                break;
            ((struct BoxOpts *)&tb->unk3C)->opts &= 0xFE;
            set_slot_value(0x5F, -1);
            break;
        case 2:
            if (gSys.linkMode != 1)
                break;
            if (!(2 & ((struct BoxOpts *)&tb->unk3C)->opts))
            {
                if ((gSys.keys[0].pressed & 0x20) == 0)
                    break;
                ((struct BoxOpts *)&tb->unk3C)->opts |= 2;
                textbox_place_anchor((struct TextboxObj *)tb, gBoxWidthTable[((struct BoxOpts *)&tb->unk3C)->lang * 6 + 2],
                    gBoxWidthTable[((struct BoxOpts *)&tb->unk3C)->lang * 6 + 3]);
                set_slot_value(0x5F, -1);
                tb->state = 4;
                break;
            }
            if ((gSys.keys[0].pressed & 0x10) == 0)
                break;
            ((struct BoxOpts *)&tb->unk3C)->opts &= 0xFD;
            gSys.optB = 0;
            set_slot_value(0x5F, -1);
            break;
        case 3:
            if (!(((struct BoxOpts *)&tb->unk3C)->opts & 4))
            {
                if ((gSys.keys[0].pressed & 0x20) == 0)
                    break;
                ((struct BoxOpts *)&tb->unk3C)->opts |= 4;
                textbox_place_anchor((struct TextboxObj *)tb, gBoxWidthTable[((struct BoxOpts *)&tb->unk3C)->lang * 6 + 4],
                    gBoxWidthTable[((struct BoxOpts *)&tb->unk3C)->lang * 6 + 5]);
                set_slot_value(0x5F, -1);
                tb->state = 5;
                break;
            }
            if ((gSys.keys[0].pressed & 0x10) == 0)
                break;
            ((struct BoxOpts *)&tb->unk3C)->opts &= 0xFB;
            set_slot_value(0x5F, -1);
            break;
        }
        break;

    case 2:
        if ((s8)tb->unk48[1] == 0)
        {
            if (gSys.keys[0].pressed & 3)
            {
                if ((tb->unk3C & 1) == 0)
                {
                    ((struct SpritePos *)tb->unk50)->x = 0x28;
                    ((struct SpritePos *)tb->unk50)->y = (s8)tb->unk3D * 24 + 0x2F;
                    if (gSys.keys[0].pressed & 1)
                    {
                        ((struct BoxOpts *)&tb->unk3C)->lang = tb->unk3E;
                        load_tiles_and_voice((struct WinObj *)tb, 1);
                    }
                    gBgRequestPtr[1] |= 0x20;
                    tb->unk48[0] |= 1;
                    tb->unk48[1] = 7;
                    set_slot_value(0x60, -1);
                    tb->state = 1;
                    break;
                }
                ((struct BoxOpts *)&tb->unk3C)->lang = tb->unk3E;
                if ((u8)apply_display_flags(tb))
                {
                    gBgRequestPtr[1] |= 0x20;
                    tb->unk48[0] |= 1;
                    tb->unk48[1] = 7;
                    tb->state = 8;
                }
                else
                {
                    tb->state = 6;
                }
                set_slot_value(0x60, -1);
                obj_release_slots(tb->unk50);
                break;
            }
            if (gSys.keys[0].fired & 0x40)
            {
                if ((s8)tb->unk3E == 0)
                    tb->unk3E = 4;
                else
                    tb->unk3E--;
                set_slot_value(0x5F, -1);
            }
            else if (gSys.keys[0].fired & 0x80)
            {
                if ((s8)tb->unk3E == 4)
                    tb->unk3E = 0;
                else
                    tb->unk3E++;
                set_slot_value(0x5F, -1);
            }
            ((struct SpritePos *)tb->unk50)->y = (s8)tb->unk3E * 18 + 0x2F;
            break;
        }
        window_anim_step((struct AnimWin *)&tb->unk48);
        if ((s8)tb->unk48[1] != 0)
            break;
        ((struct SpritePos *)tb->unk50)->x = 0x58;
        ((struct SpritePos *)tb->unk50)->y = ((struct BoxOpts *)&tb->unk3C)->lang * 18 + 0x2F;
        if (tb->unk3C & 1)
            sprite_update_cd0(tb->unk50);
        break;

    case 3:
        if ((s8)tb->unk48[1] == 0)
        {
            if ((gSys.keys[0].pressed & 1) == 0)
                break;
            ((struct SpritePos *)tb->unk50)->x = 0x28;
            ((struct SpritePos *)tb->unk50)->y = (s8)tb->unk3D * 24 + 0x2F;
            gBgRequestPtr[1] |= 0x20;
            ((struct AnimWinFlags *)&tb->unk48[0])->closing = 1;
            tb->unk48[1] = 7;
            *(u16 *)0x02000000 &= 0xFEFF;
            set_slot_value(0x60, -1);
            tb->state = 1;
            break;
        }
        window_anim_step((struct AnimWin *)&tb->unk48);
        anim = tb->unk48[1];
        if (anim == 6)
            dma_copy_or_queue(tb->unk2C, (void *)0x06004020, 0x4B00, 0x20, 0);
        else if (anim == 7)
            dma_copy_or_queue(tb->unk30, (void *)0x0600C000, 0x500, 0x20, 0);
        else if (anim == 0)
        {
            ((struct SpritePos *)tb->unk50)->x = tb->unk44 + 6;
            ((struct SpritePos *)tb->unk50)->y = tb->unk45 + 7;
            *(u16 *)0x02000000 |= 0x100;
        }
        break;

    case 4:
        if ((s8)tb->unk48[1] == 0)
        {
            if ((gSys.keys[0].pressed & 1) == 0)
                break;
            ((struct SpritePos *)tb->unk50)->x = 0x28;
            ((struct SpritePos *)tb->unk50)->y = (s8)tb->unk3D * 24 + 0x2F;
            gBgRequestPtr[1] |= 0x20;
            tb->unk48[0] |= 1;
            tb->unk48[1] = 7;
            *(u16 *)0x02000000 &= 0xFEFF;
            gSys.optB = 1;
            tb->unk1D = 0x10;
            serial_schedule(0, 0x10, 0);
            set_slot_value(0x60, -1);
            tb->state = 1;
            break;
        }
        window_anim_step((struct AnimWin *)&tb->unk48);
        anim = tb->unk48[1];
        if (anim == 6)
            dma_copy_or_queue((u8 *)tb->unk2C + 0x4B00, (void *)0x06004020, 0x4B00, 0x20, 0);
        else if (anim == 7)
            dma_copy_or_queue((u8 *)tb->unk30 + 0x500, (void *)0x0600C000, 0x500, 0x20, 0);
        else if (anim == 0)
        {
            ((struct SpritePos *)tb->unk50)->x = tb->unk44 + 6;
            ((struct SpritePos *)tb->unk50)->y = tb->unk45 + 7;
            *(u16 *)0x02000000 |= 0x100;
        }
        break;

    case 5:
        if ((s8)tb->unk48[1] == 0)
        {
            if ((gSys.keys[0].pressed & 1) == 0)
                break;
            ((struct SpritePos *)tb->unk50)->x = 0x28;
            ((struct SpritePos *)tb->unk50)->y = (s8)tb->unk3D * 24 + 0x2F;
            gBgRequestPtr[1] |= 0x20;
            ((struct AnimWinFlags *)&tb->unk48[0])->closing = 1;
            tb->unk48[1] = 7;
            *(u16 *)0x02000000 &= 0xFEFF;
            set_slot_value(0x60, -1);
            tb->state = 1;
            break;
        }
        window_anim_step((struct AnimWin *)&tb->unk48);
        anim = tb->unk48[1];
        if (anim == 6)
            dma_copy_or_queue((u8 *)tb->unk2C + 0x9600, (void *)0x06004020, 0x4B00, 0x20, 0);
        else if (anim == 7)
            dma_copy_or_queue((u8 *)tb->unk30 + 0xA00, (void *)0x0600C000, 0x500, 0x20, 0);
        else if (anim == 0)
        {
            ((struct SpritePos *)tb->unk50)->x = tb->unk44 + 6;
            ((struct SpritePos *)tb->unk50)->y = tb->unk45 + 7;
            *(u16 *)0x02000000 |= 0x100;
        }
        break;

    case 6:
        textbox_setup_tiles((struct TextboxObj *)tb);
        textbox_place((struct TextboxObj *)tb);
        tb->unk1C = 0xF0;
        tb->state = 7;
        break;

    case 7:
        if ((s8)tb->unk48[1] == 0)
        {
            if (--tb->unk1C != 0 && (gSys.keys[0].pressed & 0xB) == 0)
                break;
            if ((tb->unk3C & 1) == 0)
            {
                tb->unk1C = 0x10;
                set_slot_fields(0, 0, 0x10);
            }
            else
            {
                gBgRequestPtr[1] |= 0x20;
                tb->unk48[0] |= 1;
                tb->unk48[1] = 7;
            }
            tb->state = 8;
            break;
        }
        window_anim_step((struct AnimWin *)&tb->unk48);
        anim = tb->unk48[1];
        if (anim == 6)
            dma_copy_or_queue(tb->unk2C, (void *)0x06004020, 0x4B00, 0x20, 0);
        else if (anim == 7)
            dma_copy_or_queue(tb->unk30, (void *)0x0600C000, 0x500, 0x20, 0);
        else if (anim == 0)
            *(u16 *)0x02000000 |= 0x100;
        break;

    case 8:
        if ((tb->unk3C & 1) == 0)
        {
            s32 t;

            tb->unk1C--;
            gUnk_02000054 = 0x10 - tb->unk1C;
            t = tb->unk1C;
            if (t != 0)
                break;
            if (tb != 0)
            {
                tb->unk18 = gDescTextbox;
                run_pending_obj_callbacks();
                if (tb->unk20 != 0)
                    task_remove((struct ListNode *)tb->unk20, 3);
                if (tb->unk40 != 0)
                    heap_free_a(tb->unk40);
                if (tb->unk24 != 0)
                    heap_free_a(tb->unk24);
                if (tb->unk30 != 0)
                    heap_free_a(tb->unk30);
                if (tb->unk34 != 0)
                    heap_free_a(tb->unk34);
                heap_free_b(tb->unk38);
                if ((tb->unk3C & 1) == 0)
                    serial_link_disable();
                gSys.keys[0].interval = 2;
                *(u16 *)0x02000000 = 0;
                *(u16 *)0x02000050 = 0x10;
                task_remove((struct ListNode *)tb, 3);
            }
            scene_start_task(heap_alloc2(0xE4, 0, gTagSceneObj, 0), 8, (u8 *)gTagSceneObj, 3);
            return;
        }
        window_anim_step((struct AnimWin *)&tb->unk48);
        if ((s8)tb->unk48[1] != 0)
            break;
        if (tb != 0)
        {
            tb->unk18 = gDescTextbox;
            run_pending_obj_callbacks();
            if (tb->unk20 != 0)
                task_remove((struct ListNode *)tb->unk20, 3);
            if (tb->unk40 != 0)
                heap_free_a(tb->unk40);
            if (tb->unk24 != 0)
                heap_free_a(tb->unk24);
            if (tb->unk30 != 0)
                heap_free_a(tb->unk30);
            if (tb->unk34 != 0)
                heap_free_a(tb->unk34);
            heap_free_b(tb->unk38);
            if ((tb->unk3C & 1) == 0)
                serial_link_disable();
            gSys.keys[0].interval = 2;
            *(u16 *)0x02000000 = 0;
            gUnk_02000050 = 0x10;
            task_remove((struct ListNode *)tb, 3);
        }
        scene_start_task(heap_alloc2(0xE4, 0, gTagSceneObj, 0), 8, (u8 *)gTagSceneObj, 0);
        return;
    }
    update_obj_list();
}

/* Copies the option bits of a text box (its BoxOpts at unk3C) into the system settings
   (gSys: language at 0x8C0, opt0/opt1 at 0x88A/0x88B) and the EEPROM save image's byte 8
   (gUnk_03000FFC + 8: language, opt0..opt2), then writes the save image to EEPROM. */
u32 apply_display_flags(struct TextBox *tb)
{
    u32 bit;

    gSys.lang = ((struct BoxOpts *)&tb->unk3C)->lang;
    gSys.optA = ((struct BoxOpts *)&tb->unk3C)->opts & 1;
    bit = (((struct BoxOpts *)&tb->unk3C)->opts >> 1) & 1;
    gSys.optB = bit;
    ((struct SaveOpts *)(gUnk_03000FFC + 8))->lang = ((struct BoxOpts *)&tb->unk3C)->lang;
    ((struct SaveOpts *)(gUnk_03000FFC + 8))->opt0 = ((struct BoxOpts *)&tb->unk3C)->opts & 1;
    ((struct SaveOpts *)(gUnk_03000FFC + 8))->opt1 = (((struct BoxOpts *)&tb->unk3C)->opts >> 1) & 1;
    ((struct SaveOpts *)(gUnk_03000FFC + 8))->opt2 = (((struct BoxOpts *)&tb->unk3C)->opts >> 2) & 1;
    return save_to_eeprom();
}

/* Draws the text of the menu's 4 items in the current language (obj->unk3C bits 1-3) into the tile
   buffer obj->unk28 (0x2000 bytes: one 16-pixel row of 32 tiles per item) and copies it to VRAM
   tile 0x80 (0x06001000): through the DMA queue when `queue` is set, at once otherwise. Item 2 is
   drawn in colour 7 instead of 5 unless the link mode is 1. A FF 0B 01 control code at the cursor
   is skipped. (voice_setup_params = text printer init, voice_set_data_ptr = start a string,
   track_run = draw the next glyph, 0 at the end; gVoiceListTable = each item's string per language.) */
void load_tiles_and_voice(struct WinObj *obj, u32 queue)
{
    s32 item;
    u32 ch;

    ((void (*)(u32, u8 *, u32))gMemRoutines)(0, obj->unk28, 0x2000);
    item = 0;
    do
    {
        /* printer, tiles, line width 32 tiles, margins 4/0, spacing 0/1, space width 2, colour, font 0 */
        if (gSys.linkMode != 1 && item == 2)
        {
            voice_setup_params(obj->unk38, obj->unk28, 0x20, 4, 0, 0, 1, item, 7, 0);
        }
        else
        {
            voice_setup_params(obj->unk38, obj->unk28, 0x20, 4, 0, 0, 1, 2, 5, 0);
        }
        /* x 0, y = item * 16 + 2; the string's 2-byte header is skipped */
        voice_set_data_ptr(obj->unk38, 0, (u8)((item << 4) + 2),
                           gVoiceListTable[item][((u32)obj->unk3C << 28) >> 29] + 2);
        item++;
        do
        {
            struct TextPrinter *printer = obj->unk38;
            u8 *text = printer->text;

            if (text[0] == 0xFF && text[1] == 0xB && text[2] == 1)
            {
                printer->text = text + 3;
            }
            ch = (u16)track_run(obj->unk38);
        } while (ch != 0);
    } while (item <= 3);

    if (queue != 0)
    {
        dma_copy_or_queue(obj->unk28, (void *)0x06001000, 0x2000, 0x20, ch);
    }
    else
    {
        cpu_fast_set(obj->unk28, (void *)0x06001000, 0x800);
    }
}

/* Draws the box's text lines into its tile buffer (unk2C) and tilemap (unk30). stage 0 draws all six
   lines, 1 only clears the buffers, 2-7 draws line stage-2. Lines come in pairs per page: the even line
   is the top half (also writes the frame tilemap), the odd line the bottom half. */
void textbox_draw_rows(struct TextBox *tb, s32 stage)
{
    s32 line;
    s32 page;
    u32 lang;
    u8 *top_text;
    u8 *bottom_text;
    u16 width;
    s16 height;
    u16 top_tile;
    u16 bottom_tile;
    u16 y_off;
    u32 margin;
    u32 is_top;
    u16 *map_dst;
    u16 tile_num;
    s32 y;
    s32 x;

    if (stage <= 1)
    {
        ((void (*)(u32, void *, u32))gMemRoutines)(0, tb->unk2C, 0xE100);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, tb->unk30, 0xF00);
        if (stage == 1)
            return;
    }
    for (line = (stage != 0) ? stage - 2 : 0; line <= ((stage != 0) ? stage - 2 : 5); line++)
    {
        page = line / 2;
        lang = ((struct BoxFlags *)&tb->unk3C)->lang;
        top_text = gRowPtrTable[page * 2][lang];
        bottom_text = gRowPtrTable[page * 2 + 1][lang];
        width = gBoxWidthTable[lang * 6 + page * 2] - 4;
        height = gBoxWidthTable[lang * 6 + page * 2 + 1];
        top_tile = gBoxTileTable[lang * 6 + page * 2];
        bottom_tile = gBoxTileTable[lang * 6 + page * 2 + 1];
        y_off = 0x50 - height * 4;
        margin = ((u8)width & 1) ? 4 : 0;
        is_top = (u8)(line ^ 1) & 1;
        if (is_top)
        {
            voice_setup_params(tb->unk38, (u8 *)tb->unk2C + page * 0x4B00, (s16)width, (u8)margin, 0, 0, 1, 2, 5, 0);
            voice_set_data_ptr(tb->unk38, 0, (u8)(top_tile + y_off), top_text + 2);
            do
            {
                struct TextPrinter *printer = tb->unk38;
                u8 *text = printer->text;

                if (text[0] == 0xFF && text[1] == 0xB && text[2] == 1)
                    printer->text = text + 3;
            } while ((u16)track_run(tb->unk38) != 0);
            map_dst = (u16 *)((u8 *)tb->unk30 + page * 0x500);
            tile_num = 0xE001;
            for (y = 0; y < 16; y++)
            {
                map_dst += (30 - (s16)width) / 2;
                for (x = 0; x < (s16)width; x++)
                    *map_dst++ = tile_num++;
                map_dst += (30 - (s16)width) / 2 + 2;
            }
        }
        else
        {
            voice_setup_params(tb->unk38, (u8 *)tb->unk2C + page * 0x4B00, (s16)width, (u8)margin, 0, 0, 1, 2, 5, 0);
            voice_set_data_ptr(tb->unk38, 0, (u8)(y_off + bottom_tile), bottom_text + 2);
            do
            {
                struct TextPrinter *printer = tb->unk38;
                u8 *text = printer->text;

                if (text[0] == 0xFF && text[1] == 0xB && text[2] == 1)
                    printer->text = text + 3;
            } while ((u16)track_run(tb->unk38) != 0);
        }
    }
}

/* TextboxObj.unk3C */
struct TextboxFlags
{
    u8 noArrows : 1;
    u8 style : 3;
    u8 marks : 3;
    u8 hi : 1;
} __attribute__((packed));

struct TaskDescObj
{
    u8 filler0[0x18];
    const void *desc;
};

struct TextboxObj
{
    u8 state;
    u8 filler1[0x14 - 1];
    void *unk14;
    const void *unk18;
    u8 unk1C;
    u8 filler1D[0x20 - 0x1D];
    void *unk20;
    void *unk24;
    void *unk28;
    void *unk2C;
    void *unk30;
    void *unk34;
    void *unk38;
    u8 unk3C;
    u8 filler3D[0x40 - 0x3D];
    void *unk40;
    u8 unk44;
    u8 unk45;
    u8 filler46[0x48 - 0x46];
    u8 unk48[0x10];
};

extern const u8 gTaskDescrBox[];
extern const u8 gTextboxTaskClass[];
extern const u8 gTaskDescrTextbox[];
extern const u8 gBoxStyleSizes[];
struct AnimWin;
void window_anim_step(struct AnimWin *win);
extern const u8 gLangBoxSizes[];
extern const u8 gText[];
void voice_setup_params(void *voice, void *block, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g, u32 h);
void textbox_place_style(struct TextboxObj *obj);
void textbox_place_rect(struct TextboxObj *obj, s32 w, s32 h);
extern const u8 gTagBoxTask[];
extern const u8 gTagMapTmp[];
extern const u8 gTagTrack[];
extern u16 gLangSpriteAttr[];
extern u16 gLangVoiceId[];
extern u16 gLangBoxSize[];
extern u32 gLangTrackPtrs[];
void cpu_set(const void *src, void *dst, u32 ctl);

struct VoiceTrack
{
    u8 filler0[8];
    u8 *data;
};

extern u8 *gMemRoutines;
extern const u8 gBoxStyleVoice[];
/*
 * Prepares a textbox's tiles and map: clears its tile buffer and map, lays out the text of
 * the box style chosen by unk3C for the box's width, then writes the map entries of a
 * centred 16-row block of consecutive tiles, from 0xE001 on, in 32-entry rows.
 */
void textbox_setup_tiles(struct TextboxObj *obj)
{
    u32 styleIdx;
    const u8 *sizeTab;
    u16 boxWidth;
    u16 voiceOff;
    const u8 *margin;
    u16 voiceId;
    u8 *text;
    u16 *map;
    u16 tile;
    s32 row;
    s32 col;

    ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk2C, 0x4B00);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk30, 0x500);
    styleIdx = ((u32)obj->unk3C << 28) >> 29;
    sizeTab = gBoxStyleSizes;
    boxWidth = *(u16 *)(sizeTab + styleIdx * 4);
    voiceOff = (styleIdx * 2 + 1) * 2;
    margin = &gBoxStyleVoice[styleIdx * 4];
    voiceId = *(u16 *)(gBoxStyleVoice + voiceOff);
    text = ((u8 **)(gText + 0x110EC0))[styleIdx];
    voice_setup_params(obj->unk38, obj->unk2C, (s16)boxWidth, *margin, 0, 0, 1, 2, 5, 3);
    voice_set_data_ptr(obj->unk38, 0, (u8)(voiceId + 1), text + 2);
    do
    {
        struct VoiceTrack *track = obj->unk38;
        u8 *data = track->data;

        /* skip a leading FF 0B 01 command */
        if (data[0] == 0xFF && data[1] == 0x0B && data[2] == 1)
            track->data = data + 3;
    } while ((track_run(obj->unk38) << 16) != 0);
    map = obj->unk30;
    tile = 0xE001;
    for (row = 0; row < 16; row++)
    {
        map += (0x1E - (s16)boxWidth) / 2;
        for (col = 0; col < (s16)boxWidth; col++)
            *map++ = tile++;
        map += (0x1E - (s16)boxWidth) / 2 + 2;
    }
}

/* Places the box window for obj's style (lang, bits 1-3 of unk3C): the size comes from gBoxStyleSizes
   (width at lang * 4, height at lang * 2 + 1), and the window is centred on the 30x20 tile screen. */
void textbox_place(struct TextboxObj *obj)
{
    u32 bits = (u32)obj->unk3C << 28;
    u32 widthBits = (u32)gBoxStyleSizes[(bits >> 29) * 4] << 24;
    u32 w = widthBits >> 24;
    u32 heightBits = (u32)gBoxStyleSizes[(u16)(((u8)(bits >> 28) >> 1) * 2 + 1) * 2] << 24;
    u32 h = heightBits >> 24;
    u8 x = 15 - (widthBits >> 25), y = 10 - (heightBits >> 25);

    window_place(&obj->unk48, obj->unk40, x, y, w, h, 0xC800);
}

extern const u8 gOamStyleBytes[];
extern const u16 gOamTextHalves[];
extern const u16 gOamArrowHalves[];
/*
 * Appends the textbox's sprites at the shadow OAM pointer (gSys + 0x880). While unk48[1] is 0 it
 * adds one sprite at (unk44, unk45) in box states 3-5, or five rows of two in state 2. Then the
 * object lists add theirs, and unless bit 0 of unk3C is set it adds the style label, three mark
 * pairs (from bits 4-6 of unk3C; outside link mode 2, bits 1-2 of gSys[0x888], the middle pair
 * uses 1 for both halves), four fixed sprites and the two arrow halves.
 */
void textbox_emit_oam(struct TextboxObj *task)
{
  struct TextboxObj *box;
  u16 *oam;
  u8 x;
  s32 i;
  u16 bit;
  box = task->unk14;
  oam = gSys.oamCur;
  x = 0x40;
  if (((s8) box->unk48[1]) == 0)
  {
    switch (box->state)
    {
      case 3:
      case 4:
      case 5:
        oam[0] = box->unk45 | 0x4000;
        oam[1] = box->unk44 | 0x8000;
        oam[2] = 0x78;
        oam += 4;
        break;

      case 2:
        for (i = 0; i < 5; i++)
        {
          oam[0] = (0x28 + (i * 0x12)) | 0x4000;
          oam[1] = 0x8058;
          oam[2] = 0x28 + (i * 0x10);
          oam += 4;
          oam[0] = (0x28 + (i * 0x12)) | 0x4000;
          oam[1] = 0x8078;
          oam[2] = 0x30 + (i * 0x10);
          oam += 4;
        }
        break;
    }
  }
  obj_list_pass_0a8c();
  gUnk_03000D48(gUnk_0203FFB8.root, gUnk_0203FFB8.root + 0xA14);
  oam = (u16 *) gUnk_03000D4C(gUnk_0203FFB8.root, oam);
  if ((box->unk3C & 1) == 0)
  {
    oam[0] = 0x4028;
    oam[1] = gOamStyleBytes[(((u32) box->unk3C) << 28) >> 29] | 0x8000;
    oam[2] = ((((((u32) box->unk3C) << 28) >> 29) * 16) + 0x28) | 0xC00;
    oam += 4;
    oam[0] = 0x4028;
    oam[1] = ((u16) (gOamStyleBytes[(((u32) box->unk3C) << 28) >> 29] + 0x20)) | 0x8000;
    oam[2] = ((((((u32) box->unk3C) << 28) >> 29) * 16) + 0x30) | 0xC00;
    oam += 4;
    for (i = 0; i < 3; i++, x += 0x18)
    {
      if ((gSys.linkMode != 1) && (i == 1))
      {
        bit = 1;
      }
      else
      {
        bit = ((u8) ((((struct TextboxFlags *) &box->unk3C)->marks >> i) ^ 1)) & 1;
      }
      oam[0] = x | 0x4000;
      oam[1] = 0x8098;
      oam[2] = (u16) ((bit << 12) | 0xC00) | gOamTextHalves[((struct TextboxFlags *) &box->unk3C)->style];
      oam += 4;
      if ((gSys.linkMode == 1) || (i != 1))
      {
        bit ^= 1;
      }
      oam[0] = x | 0x4000;
      oam[1] = 0x80B0;
      oam[2] = (u16) ((bit << 12) | 0xC00) | (gOamTextHalves[((struct TextboxFlags *) &box->unk3C)->style] + 8);
      oam += 4;
    }

    oam[0] = 0x4052;
    oam[1] = 0x4020;
    oam[2] = 0xC20;
    oam += 4;
    oam[0] = 0x4052;
    oam[1] = 0x4040;
    oam[2] = 0xC24;
    oam += 4;
    oam[0] = 0x406A;
    oam[1] = 0x4020;
    oam[2] = 0xCC0;
    oam += 4;
    oam[0] = 0x406A;
    oam[1] = 0x4040;
    oam[2] = 0xCC4;
    oam += 4;
    oam[0] = 0x4000;
    oam[1] = 0x8010;
    oam[2] = gOamArrowHalves[((struct TextboxFlags *) &box->unk3C)->style] | 0x1C00;
    oam += 4;
    oam[0] = 0x4000;
    oam[1] = 0x8030;
    oam[2] = (gOamArrowHalves[((struct TextboxFlags *) &box->unk3C)->style] + 8) | 0x1C00;
    oam += 4;
  }
  gSys.oamCur = oam;
}

struct TextboxObj *textbox_open_scene(struct TextboxObj *obj, u8 prio, u8 *data)
{
  u32 zero;
  u8 *track;
  s32 rowAdd;
  s32 next;
  u8 *base;
  struct SysFlags888 *flags;
  struct TextboxObj *child;
  void *gfx;
  void *sprite;
  u16 *map;
  u8 *row8;
  vu16 *p;
  u16 *q;
  s32 i;
  s32 channel;
  u32 lang;
  u32 trackSrc;
  u32 offset;
  u16 voiceId;
  u16 boxW;
  u16 tile;
  s32 row;
  s32 x;
  task_insert((struct ListNode *)obj, prio, data);
  obj->unk18 = gTaskDescrTextbox;
  p = &gUnk_02000050;
  *p = 0xBF;
  gUnk_02000054 = 0x10;
  p -= 0x28;
  *p = 0;
  frame_update();
  base = (u8 *)&gSys;
  gSys.keys[0].interval = 2;
  flags = (struct SysFlags888 *) (base + 0x888);
  flags->bit5 = 1;
  flags->bit6 = 1;
  if (gSys.lang == 7)
  {
    base[0x8C0] = 1;
  }
  child = heap_alloc2(0x1C, 0, gTagBoxTask, 0);
  task_insert((struct ListNode *)child, 8, (u8 *)gTagBoxTask);
  child->unk18 = gTaskDescrBox;
  obj->unk34 = child;
  child->unk14 = obj;
  obj->unk1C |= 1;
  *((u16 *) (&obj->unk3C)) = 0;
  obj->filler1D[0] = 0x10;
  obj->unk38 = heap_alloc(0x800, 1, gTagWinMap, 0);
  gfx = heap_alloc(0x8000, 1, gTagDecomp, 0);
  gUnk_03000C84(gSharedBg083a26d4, gfx);
  cpu_fast_set(gfx, (void *) 0x06000000, (read_varlen_plus1((u8 *)gSharedBg083a26d4) << 9) >> 11);
  if (gfx != NULL)
  {
    heap_free_a(gfx);
  }
  map = heap_alloc(0x800, 1, gTagMapTmp, 1);
  for (i = 0; i < 16; i++)
  {
    map[0x167 + i] = 0x106C + i;
  }

  cpu_fast_set(map, (void *) 0x0600E800, 0x200);
  if (map != NULL)
  {
    heap_free_a(map);
  }
  init_obj_09a8(0x2000, 8, 0, 0);
  sprite = create_obj_de4(5, 0x6005, 1, -1, -1, -1, -1);
  *((void **) obj->unk48) = sprite;
  obj_load_record(sprite, 0, -1, 0, 0);
  sprite_update_cd0(*((void **) obj->unk48));
  ((union 
  {
    u16 raw;
  } *) (*((void **) obj->unk48)))->raw = gLangSpriteAttr[(gSys.lang * 2) + 1];
  ((u16 *) (*((void **) obj->unk48)))[1] = 0x5A;
  if (gSys.linkMode == 0)
  {
    cpu_fast_set(gPaletteRomA, &gUnk_02000080, 0x78);
  }
  else
  {
    cpu_fast_set(gPaletteRomB, &gUnk_02000080, 0x78);
  }
  gUnk_02000080 = 0x7FFF;
  gSys.bgPalDirty = 0xFFFF;
  obj->unk2C = heap_alloc(((u32) thunk_set_r0_91_jump) - ((u32) iwram_overlay), 0, gTagDriver081e37c4, 1);
  driver_tables_init(obj->unk2C, gDriverParams);
  obj->unk30 = heap_alloc2(0x14, 0, gTagVoice, 1);
  obj->unk20 = heap_alloc(0x12C1F, 1, gTagTextBuf, 1);
  obj->unk24 = (void *) ((((u32) obj->unk20) + 0x1F) & 0xFFFFFFE0);
  obj->unk28 = heap_alloc(0x2800, 1, gTagBwsw, 1);
  zero = 0;
  cpu_fast_set(&zero, (void *) 0x06004000, 0x01000008);
  track = heap_alloc(0x100, 0, gTagTrack, 0);
  for (channel = 0; channel < 5; channel = next)
  {
    lang = gSys.lang;
    voiceId = gLangVoiceId[(lang * 5) + channel];
    boxW = gLangBoxSize[(lang * 10) + (channel * 2)];
    trackSrc = ((u32 *) gLangTrackPtrs[channel])[lang];
    track[0] = 0xFF;
    track[1] = 0x35;
    cpu_set(((u8 *) trackSrc) + 2, track + 2, 0x7F);
    voice_setup_params(obj->unk30, ((u8 *) obj->unk24) + (channel * 0x3C00), (s16) boxW, 0, 0, 0, 1, 2, 5, 3);
    voice_set_data_ptr(obj->unk30, 0, (u8) voiceId, track);
    offset = channel * 0x800;
    next = channel + 1;
    do
    {
      struct VoiceTrack *tr = obj->unk30;
      u8 *d = tr->data;
      if (((d[0] == 0xFF) && (d[1] == 0x0B)) && (d[2] == 1))
      {
        tr->data = d + 3;
      }
    }
    while ((track_run(obj->unk30) << 16) != 0);
    row8 = ((u8 *) obj->unk28) + offset;
    tile = 0xE001;
    for (row = 0; row < 16; row++)
    {
      row8 += ((0x1E - (s16) boxW) / 2) * 2;
      for (x = 0; x < (s16) boxW; x++)
      {
        *((u16 *) row8) = tile++;
        row8 += 2;
      }
      rowAdd = ((0x1E - (s16) boxW) / 2) * 2 + 4;
      row8 += rowAdd;
    }
  }

  heap_free_a(track);
  cpu_fast_set(obj->unk24, (void *) 0x06004020, 0xF00);
  cpu_fast_set(obj->unk28, (void *) 0x06002000, 0x200);
  p = &gUnk_02000008;
  *p = 0x406;
  p++;
  *p = 0x1C02;
  p++;
  *p = 0x1D01;
  q = &gUnk_02000010;
  *q = 0;
  q++;
  *q = 0;
  q++;
  *q = 0;
  q++;
  *q = 0;
  q++;
  *q = 0;
  q++;
  *q = 0;
  textbox_place_rect(obj, gLangBoxSize[gSys.lang * 10], gLangBoxSize[(gSys.lang * 10) + 1]);
  p = &gUnk_02000050;
  *p = 0xBF;
  gUnk_02000054 = 0;
  p -= 0x28;
  *p = 0x3340;
  return obj;
}

/* Frees a textbox: its voice and buffers, the sound and display state it set up
 * (sys flags, the sys state byte and the DISPCNT shadow), then its task node. */
void textbox_free(struct TextboxObj *obj, u32 taskKind)
{
    u8 *sys;
    struct SysFlags888 *sysFlags;

    obj->unk18 = gTaskDescrTextbox;
    if (obj->unk34)
        task_remove(obj->unk34, 3);
    if (obj->unk38)
        heap_free_a(obj->unk38);
    if (obj->unk20)
        heap_free_a(obj->unk20);
    if (obj->unk28)
        heap_free_a(obj->unk28);
    if (obj->unk2C)
        heap_free_a(obj->unk2C);
    heap_free_b(obj->unk30);
    run_pending_obj_callbacks();
    sys = (u8 *)&gSys;
    sysFlags = (struct SysFlags888 *)(sys + 0x888);
    sysFlags->bit5 = 0;
    sysFlags->bit6 = 0;
    sysFlags->bit3 = 0;
    {
        u8 *state = sys + 0x31;
        u16 zero = 0;
        u16 *dispcntShadow;

        *state = 2;
        dispcntShadow = (u16 *)0x02000000;
        *dispcntShadow = zero;
        dispcntShadow[0x28] = zero;
    }
    task_remove((struct ListNode *)obj, taskKind);
}

#define CHANNEL_SLICE 0x3C00
#define MAP_BYTES 0x800
#define KEY_A 1
#define KEY_B 2
#define KEY_START 8
#define KEY_LEFT_RIGHT 0x30
#define NO_SAVE_BLOCK 0xFFFF
#define SAVE_INDEX_END 0x400
#define LANG_RESET 7


/* TextboxObj of the save screen (textbox_step): unk3C is the next save block to write */
struct SaveTextbox
{
    u8 filler0[0x3C];
    u32 saveIndex : 16;
    u32 rest3E : 16;
};

/* DISPCNT's high byte in the buffered I/O copy (gBgRequestPtr + 1) */
struct DispCntHi
{
    u8 lo5 : 5;
    u8 win0On : 1;
    u8 win1On : 1;
    u8 objWinOn : 1;
} __attribute__((packed));

/* One flag byte, bit by bit (gSys 0x88A-0x88C, TextboxObj.unk1C, the window byte at unk40) */
struct FlagBits
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
} __attribute__((packed));

static inline void bg_req_or(u32 off, u32 bits)
{
    gBgRequestPtr[off] |= bits;
}

extern const u8 gTagSceneKind[];
/* One frame of a text box: state 0 is the open box (A or left/right answers the prompt), 1 is the answer box, 2 writes the save block and moves the window, 3-4 wait and close, 5 frees the box and starts the next scene. */
void textbox_step(struct TextboxObj *obj)
{
    u32 nextIndex;
    u16 *spriteAttr;

    switch (obj->state)
    {
    case 0:
        if (((s8 *)&obj->unk40)[1] > 0)
        {
            window_anim_step((struct AnimWin *)(&obj->unk40));
            if (((s8 *)&obj->unk40)[1] == 0 && (((u8 *)&obj->unk40)[0] & 1))
            {
                dma_copy_or_queue((u8 *)obj->unk24 + CHANNEL_SLICE, (void *)0x06004020, CHANNEL_SLICE, 0, 0x20);
                dma_copy_or_queue((u8 *)obj->unk28 + MAP_BYTES, (void *)0x06002000, MAP_BYTES, 0, 0x20);
                ((struct FlagBits *)&obj->unk1C)->b0 = 1;
                textbox_place_rect(obj, gLangBoxSize[gSys.lang * 10 + 2], gLangBoxSize[gSys.lang * 10 + 3]);
                ((u16 *)*(void **)obj->unk48)[1] = 0x62;
                obj->state = 1;
            }
        }
        else if (gSys.keys[0].pressed & KEY_A)
        {
            ((struct DispCntHi *)&gBgRequestPtr[1])->win0On = 1;
            ((struct FlagBits *)&obj->unk40)->b0 = 1;
            ((s8 *)&obj->unk40)[1] = 7;
            set_slot_value(0x60, 0xFFFFFFFF);
            if (obj->unk1C & 1)
                obj->state = 5;
        }
        else if (gSys.keys[0].pressed & KEY_LEFT_RIGHT)
        {
            ((struct FlagBits *)&obj->unk1C)->b0 ^= 1;
            set_slot_value(0x5F, 0xFFFFFFFF);
        }
        spriteAttr = *(u16 **)obj->unk48;
        *spriteAttr = (obj->unk1C & 1) == 0 ? gLangSpriteAttr[gSys.lang * 2] : gLangSpriteAttr[gSys.lang * 2 + 1];
        break;
    case 1:
        if (((s8 *)&obj->unk40)[1] > 0)
        {
            s32 now;

            window_anim_step((struct AnimWin *)(&obj->unk40));
            now = ((s8 *)&obj->unk40)[1];
            if (now == 1 && (now &= ((u8 *)&obj->unk40)[0]))
            {
                dma_copy_or_queue((u8 *)obj->unk24 + 0x7800, (void *)0x06004020, CHANNEL_SLICE, 0, 0x20);
                dma_copy_or_queue((u8 *)obj->unk28 + 0x1000, (void *)0x06002000, MAP_BYTES, 0, 0x20);
            }
            if (((s8 *)&obj->unk40)[1] == 0 && (((u8 *)&obj->unk40)[0] & 1))
            {
                textbox_place_rect(obj, gLangBoxSize[gSys.lang * 10 + 4], gLangBoxSize[gSys.lang * 10 + 5]);
                ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->obj = 1;
                obj_release_slots(*(void **)obj->unk48);
                obj->state = 2;
            }
        }
        else if (gSys.keys[0].pressed & KEY_A)
        {
            ((struct DispCntHi *)&gBgRequestPtr[1])->win0On = 1;
            ((struct FlagBits *)&obj->unk40)->b0 = 1;
            ((s8 *)&obj->unk40)[1] = 7;
            set_slot_value(0x60, 0xFFFFFFFF);
            if (obj->unk1C & 1)
                obj->state = 5;
        }
        else if (gSys.keys[0].pressed & KEY_LEFT_RIGHT)
        {
            ((struct FlagBits *)&obj->unk1C)->b0 ^= 1;
            set_slot_value(0x5F, 0xFFFFFFFF);
        }
        spriteAttr = *(u16 **)obj->unk48;
        *spriteAttr = (obj->unk1C & 1) == 0 ? gLangSpriteAttr[gSys.lang * 2] : gLangSpriteAttr[gSys.lang * 2 + 1];
        break;
    case 2:
        if (((s8 *)&obj->unk40)[1] > 0)
        {
            s32 frames;
            struct Sys *sys;

            window_anim_step((struct AnimWin *)(&obj->unk40));
            frames = ((s8 *)&obj->unk40)[1];
            if (frames != 0)
                break;
            init_save_buffer();
            ((struct DispCntHi *)&gBgRequestPtr[1])->win1On = 1;
            gBgRequestPtr[0x42] = 0x38;
            gBgRequestPtr[0x43] = 0x38;
            gBgRequestPtr[0x46] = 0xA0;
            gBgRequestPtr[0x47] = frames;
            ((struct WinLayerBits *)&gBgRequestPtr[0x49])->bg0 = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x49])->bg1 = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x49])->bg2 = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x49])->bg3 = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x49])->obj = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x49])->effects = 0;
            ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg0 = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg1 = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg2 = 0;
            ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg3 = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->obj = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->effects = 0;
            *(u16 *)0x02000000 |= 0x400;
            sys = &gSys;
            sys->resetCombo = 0;
            sys->unk88C_0 = 0;
            break;
        }
        nextIndex = save_blocks_write(((struct SaveTextbox *)obj)->saveIndex, 8);
        if (nextIndex == NO_SAVE_BLOCK)
        {
            struct Sys *sys = &gSys;

            sys->unk88C_0 = 1;
            sys->lang = LANG_RESET;
            sys->optA = 0;
            sys->optB = 0;
            sys->resetCombo = 1;
            dma_copy_or_queue((u8 *)obj->unk24 + 0xF000, (void *)0x06004020, CHANNEL_SLICE, 0, 0x20);
            dma_copy_or_queue((u8 *)obj->unk28 + 0x2000, (void *)0x06002000, MAP_BYTES, 0, 0x20);
            obj->filler1D[0] = 0xF0;
            *(u16 *)0x02000000 &= 0xFBFF;
            obj->state = 4;
            break;
        }
        ((struct SaveTextbox *)obj)->saveIndex = nextIndex;
        ((struct BgReqWin *)gBgRequestPtr)->win1Right = (*(volatile u16 *)&obj->unk3C >> 3) + 0x38;
        if (*(volatile u16 *)&obj->unk3C != SAVE_INDEX_END)
            break;
        {
            struct Sys *sys = &gSys;

            sys->unk88C_0 = 1;
            sys->lang = LANG_RESET;
            sys->optA = 0;
            sys->optB = 0;
            sys->resetCombo = 1;
        }
        ((struct DispCntHi *)&gBgRequestPtr[1])->win1On = 0;
        dma_copy_or_queue((u8 *)obj->unk24 + 0xB400, (void *)0x06004020, CHANNEL_SLICE, 0, 0x20);
        dma_copy_or_queue((u8 *)obj->unk28 + 0x1800, (void *)0x06002000, MAP_BYTES, 0, 0x20);
        obj->filler1D[0] = 0xF0;
        obj->state = 3;
        break;
    case 3:
    case 4:
        if (--obj->filler1D[0] == 0 || (gSys.keys[0].pressed & 0xB))
        {
            ((struct DispCntHi *)&gBgRequestPtr[1])->win0On = 1;
            ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg0 = 0;
            ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg1 = 0;
            ((struct WinLayerBits *)&gBgRequestPtr[0x4A])->bg2 = 0;
            ((struct FlagBits *)&obj->unk40)->b0 = 1;
            ((s8 *)&obj->unk40)[1] = 7;
            obj->state = 5;
        }
        break;
    case 5:
        window_anim_step((struct AnimWin *)(&obj->unk40));
        if (((s8 *)&obj->unk40)[1] != 0)
            break;
        if (obj != NULL)
            textbox_free(obj, 3);
        scene_create(heap_alloc2(0x4C, 0, gTagSceneObj, 0), 8, gTagSceneKind);
        return;
    }
    update_obj_list();
}

/* Set up a textbox task: its font tiles and palette, the voice/text player for the box's language, and the box's tilemap (a 16-row window centred in the 30-column screen). */
struct TextboxObj *textbox_create(struct TextboxObj *obj, u32 kind, const u8 *tag)
{
    u32 zero_word;
    void *tiles;
    struct Sys *sys;
    u32 lang_idx;
    u32 text_ptr;
    const u8 *box_sizes;
    s32 margin;
    u16 box_w;
    u16 *tilemap;
    vu16 *p;
    u16 *q;
    void *aligned_gfx;
    u16 tile_num;
    s32 x;
    s32 y;

    task_insert((struct ListNode *)obj, kind & 0xFF, (u8 *)tag);
    obj->unk18 = gTextboxTaskClass;
    p = &gUnk_02000050;
    *p = 0xBF;
    p += 2;
    *p = 0x10;
    p -= 0x2A;
    *p = 0;
    frame_update();
    obj->unk1C = 0xF0;
    obj->unk34 = heap_alloc(0x800, 1, gTagWinMap, 0);
    tiles = heap_alloc(0x8000, 1, gTagDecomp, 0);
    gUnk_03000C84(gSharedBg083a26d4, tiles);
    cpu_fast_set(tiles, (void *)0x06000000, (read_varlen_plus1((u8 *)gSharedBg083a26d4) << 9) >> 11);
    if (tiles != NULL)
        heap_free_a(tiles);
    if (gSys.linkMode == 0)
    {
        cpu_fast_set(gPaletteRomA, &gUnk_02000080, 0x78);
    }
    else
    {
        cpu_fast_set(gPaletteRomB, &gUnk_02000080, 0x78);
    }
    gUnk_02000080 = 0x7FFF;
    sys = &gSys;
    sys->bgPalDirty = 0xFFFF;
    obj->unk2C = heap_alloc((u32)thunk_set_r0_91_jump - (u32)iwram_overlay, 0, gTagDriver081e37c4, 1);
    driver_tables_init(obj->unk2C, gDriverParams);
    obj->unk30 = heap_alloc2(0x14, 0, gTagVoice, 1);
    obj->unk20 = heap_alloc(0x1001F, 1, gTagTextBuf, 1);
    obj->unk24 = (void *)(((u32)obj->unk20 + 0x1F) & 0xFFFFFFE0);
    obj->unk28 = heap_alloc(0x2000, 1, gTagBwsw, 1);
    zero_word = 0;
    cpu_fast_set(&zero_word, (void *)0x06004000, 0x01000008);
    lang_idx = sys->lang == 7 ? 0 : sys->lang;
    text_ptr = ((const struct LangText *)(gText + 0x110DD0))->text[lang_idx];
    box_sizes = gLangBoxSizes;
    box_w = *(const u16 *)(box_sizes + (sys->lang << 2));
    voice_setup_params(obj->unk30, obj->unk24, box_w, 0, 0, 0, 1, 2, 5, 0);
    voice_set_data_ptr(obj->unk30, 0, 0x48, (void *)(text_ptr + 2));
    do
    {
        struct VoiceTrack *track = obj->unk30;
        u8 *data = track->data;

        if (data[0] == 0xFF && data[1] == 0x0B && data[2] == 1)
            track->data = data + 3;
    } while ((track_run(obj->unk30) << 16) != 0);
    tilemap = obj->unk28;
    tile_num = 0xE001;
    y = 0;
    aligned_gfx = obj->unk24;
    margin = (0x1E - box_w) / 2;
    for (; y < 16; y++)
    {
        tilemap += margin;
        for (x = 0; x < box_w; x++)
        {
            *tilemap++ = tile_num++;
        }
        tilemap += margin + 2;
    }
    cpu_fast_set(aligned_gfx, (void *)0x06004020, 0x1000);
    cpu_fast_set(obj->unk28, (void *)0x06002000, 0x200);
    p = &gUnk_02000008;
    *p = 0x406;
    p++;
    *p = 0x1C02;
    q = &gUnk_02000010;
    *q = 0;
    q++;
    *q = 0;
    q++;
    *q = 0;
    q++;
    *q = 0;
    textbox_place_style(obj);
    p = &gUnk_02000050;
    *p = 0xBF;
    gUnk_02000054 = 0;
    p -= 0x28;
    *p = 0x3340;
    return obj;
}

/* Frame update of a notice textbox (textbox_create). State 0: lets the window's open animation
   (window at unk38: byte 0 bit 0 = closing, byte 1 = frames left) run, then waits until unk1C
   frames have passed or A, B or START is pressed and starts closing the window. State 1: once it
   has closed, frees the textbox (as textbox_task_free does) and starts the next scene task. */
void textbox_update(struct TextboxObj *obj)
{
    switch (obj->state)
    {
    case 0:
    {
        s32 frames;
        s32 timeLeft;

        frames = ((s8 *)&obj->unk38)[1];
        if (frames > 0)
        {
            window_anim_step((struct AnimWin *)(&obj->unk38));
            break;
        }
        timeLeft = obj->unk1C - 1;
        obj->unk1C = timeLeft;
        /* still counting down (low byte) and no key pressed */
        if ((timeLeft << 24) != 0 && (gSys.keys[0].pressed & (KEY_A | KEY_B | KEY_START)) == 0)
            break;
        bg_req_or(1, 0x20);
        ((u8 *)&obj->unk38)[0] |= 1;
        ((u8 *)&obj->unk38)[1] = 7;
        obj->state = 1;
        break;
    }
    case 1:
    {
        s32 frames;

        window_anim_step((struct AnimWin *)(&obj->unk38));
        frames = ((s8 *)&obj->unk38)[1];
        if (frames != 0)
            break;
        if (obj != NULL)
        {
            obj->unk18 = gTextboxTaskClass;
            if (obj->unk34 != NULL)
                heap_free_a(obj->unk34);
            if (obj->unk20 != NULL)
                heap_free_a(obj->unk20);
            if (obj->unk28 != NULL)
                heap_free_a(obj->unk28);
            if (obj->unk2C != NULL)
                heap_free_a(obj->unk2C);
            heap_free_b(obj->unk30);
            *(u16 *)0x02000000 = 0;
            *(u16 *)0x02000050 = 0;
            task_remove((struct ListNode *)obj, 3);
        }
        scene_start_task(heap_alloc2(0xE4, 0, gTagSceneObj, 0), 8, (u8 *)gTagSceneObj, 2);
        break;
    }
    }
}

/* Places the textbox window centred on the screen, sized for the box of the current language
   (gLangBoxSizes: a 4-byte entry per language, width at +0 and height at +2, in tiles). */
void textbox_place_style(struct TextboxObj *obj)
{
    const u8 *sizes = gLangBoxSizes;
    u32 lang = gSys.lang;
    u32 wt = (u32)sizes[lang * 4] << 24;
    u32 w = wt >> 24;
    u32 ht = (u32)sizes[(u16)(lang * 2 + 1) * 2] << 24;
    u32 h = ht >> 24;
    u8 x = 15 - (wt >> 25), y = 10 - (ht >> 25);

    window_place(&obj->unk38, obj->unk34, x, y, w, h, 0xE000);
    gBgRequestPtr[0x4A] |= 0x10;
}

/* Frees a textbox's buffers (unk20, unk28, unk2C, unk34 when set; unk30 always), resets the 0x02000000
 * and BLDCNT (0x02000050) shadow registers, points its task class back at gTextboxTaskClass and
 * removes the object from the task list under kind. Used when a notice textbox closes. */
void textbox_task_free(struct TextboxObj *obj, u32 kind)
{
    obj->unk18 = gTextboxTaskClass;
    if (obj->unk34 != NULL)
        heap_free_a(obj->unk34);
    if (obj->unk20 != NULL)
        heap_free_a(obj->unk20);
    if (obj->unk28 != NULL)
        heap_free_a(obj->unk28);
    if (obj->unk2C != NULL)
        heap_free_a(obj->unk2C);
    heap_free_b(obj->unk30);
    *(u16 *)0x02000000 = 0;
    *(u16 *)0x02000050 = 0;
    task_remove((struct ListNode *)obj, kind);
}

/* Draws the object list into OAM: sorts it with the copied routine gUnk_03000D48, writes its objects
   with gUnk_03000D4C from the next free OAM entry, and keeps that entry in gSys + 0x880. */
void oam_emit_objects(void)
{
    struct Sys *sys;
    u32 *oamNext;
    u32 oam;

    sys = &gSys;
    oamNext = (u32 *)&sys->oamCur;
    oam = *oamNext;
    obj_list_pass_0a8c();
    gUnk_03000D48(gUnk_0203FFB8.root, gUnk_0203FFB8.root + 0xA14);
    oam = gUnk_03000D4C(gUnk_0203FFB8.root, oam);
    *oamNext = oam;
}

/* Centres a width x height box of tiles on the screen (tile 15, 10 is the centre) and places the
 * textbox's window there, then flags the window layer in the buffered I/O copy for upload. */
void textbox_place_rect(struct TextboxObj *obj, s32 width, s32 height)
{
    u32 left;
    u32 top;
    void *window;
    void *data;

    left = 0xF - width / 2;
    top = 0xA - height / 2;
    window = &obj->unk40;
    data = obj->unk38;
    window_place(window, data, (u8)left, (u8)top, (u8)width, (u8)height, 0xE000);
    *(gBgRequestPtr + 0x4A) |= 0x10;
}

/* Centres a w x h box of tiles on the screen (tile 15, 10 is the centre), places its window there, and
 * stores where a pointer for the box sits: unk44 is the box's centre x and unk45 its bottom edge, in
 * pixels, less the sprite offsets 0x10 and 0x16. */
void textbox_place_anchor(struct TextboxObj *obj, s32 w, s32 h)
{
    u32 left;
    u32 top;

    left = (u8)(0xF - w / 2);
    top = (u8)(0xA - h / 2);
    window_place(&obj->unk48, obj->unk40, left, top, (u8)w, (u8)h, 0xC800);
    obj->unk44 = (u8)((left << 3) + (w << 2) - 0x10);
    obj->unk45 = (u8)(((top + h) << 3) - 0x16);
}

/* Frees a textbox: clears its description, runs its pending callbacks, removes its task, and frees its
 * buffers. The serial link is turned off unless the box's flag bit 0 says it was never using it, and the
 * BLDCNT shadow (gUnk_02000050) is reset to its normal value. */
void textbox_free_disable_link(struct TextboxObj *obj, u32 taskKind)
{
    obj->unk18 = gDescTextbox;
    run_pending_obj_callbacks();
    if (obj->unk20 != NULL)
        task_remove(obj->unk20, 3);
    if (obj->unk40 != NULL)
        heap_free_a(obj->unk40);
    if (obj->unk24 != NULL)
        heap_free_a(obj->unk24);
    if (obj->unk30 != NULL)
        heap_free_a(obj->unk30);
    if (obj->unk34 != NULL)
        heap_free_a(obj->unk34);
    heap_free_b(obj->unk38);
    if ((obj->unk3C & 1) == 0)
        serial_link_disable();
    gSys.keys[0].interval = 2;
    *(u16 *)0x02000000 = 0;
    gUnk_02000050 = 0x10;
    task_remove((struct ListNode *)obj, taskKind);
}

/* Inserts a description-box task at the given priority and points it at the box's description data. */
struct TaskDescObj *task_descr_box_init(struct TaskDescObj *obj, u8 prio, u8 *data)
{
    task_insert((struct ListNode *)obj, prio, data);
    obj->desc = gTaskDescrBox;
    return obj;
}

/* Inserts a child task at the given priority and points it at the child description data (gDescChild). */
struct TaskDescObj *desc_child_init(struct TaskDescObj *obj, u8 prio, u8 *data)
{
    task_insert((struct ListNode *)obj, prio, data);
    obj->desc = gDescChild;
    return obj;
}
