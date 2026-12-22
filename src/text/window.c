/* Window tasks (the map screen window, scroll clamp, window frames) and the text box task:
 * open, step, draw, place and free. */

#include "global.h"
#include "struct/sys.h"
#include "struct/io_shadow.h"
#include "struct/save_opts.h"
#include "struct/lang_text.h"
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
#include "system/ram_routines.h"
#include "text/text_printer.h"
#include "system/umull_high.h"
#include "agb/libagbsyscall.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/task.h"
#include "struct/sprite.h"
#include "struct/field_map.h"

/* The map screen: a map larger than the screen, scrolled with the d-pad, with a marker
   on it and an arrow at each edge there is more map beyond. */
struct MapWindow
{
    struct Task task;
    s16 scrollX;
    s16 scrollY;
    u16 mapWidth;       /* pixels */
    u16 mapHeight;
    u16 mapLayout;      /* given to map_obj_start */
    u16 markerX;        /* on the map */
    u16 markerY;
    u16 id;             /* looked up in gWindowSizeTable */
    struct Sprite *arrows[4]; /* at the edges: up, right, down, left */
    struct Sprite *marker;
    u8 *block;
    struct FieldMap *map;
    u8 *fader;          /* fades the screen in and out */
};

extern struct Pos16 gWindowSpritePoints[];
extern s8 gWindowScrollTable[];
struct MenuTable;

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
    struct FieldMap *map;
    struct Sys *sys;

    task_insert(&window->task, kind, taskData);
    window->task.vtable = gWindowStateClass;
    REG_BUF_DISPCNT = 0; /* display control: everything off */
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
    task_insert((struct Task *)block, 8, gWindowCreateBlockTag);
    ((struct Task *)block)->vtable = gWindowSubBlockClass;
    window->block = block;
    *(struct MapWindow **)(block + 0x14) = window;
    set_flag_2_2((struct Task *)block);
    fader =
        (u8 *)menu_obj_init(heap_alloc2(0x5C, 0, gWindowCreateBlock2Tag, 0), 8, gWindowCreateBlock2Tag, 8);
    window->fader = fader;
    *(struct MapWindow **)(fader + 0x14) = window;
    set_flag_2_2((struct Task *)fader);
    map = map_obj_start(heap_alloc2(0x59C, 0, gWindowCreateSpriteTag, 0), 8, gWindowCreateSpriteTag,
                        window->mapLayout, window->scrollX, window->scrollY, window->fader);
    window->map = map;
    map->task.parent = &window->task;
    init_obj_09a8(0x15C0, 0, 1, 0x80);
    return window;
}

/* Task of the map screen: once the map is loaded, creates the edge arrows and the marker,
   scrolls so the marker is in the middle, fades in, scrolls with the d-pad until B is
   pressed, fades out and frees everything. */
void window_state_step(struct MapWindow *window)
{
    struct Sprite **arrows;
    u16 *width;
    u16 *height;
    s32 i;
    u32 dir;
    struct Sys *sys;
    struct Pos16 *points;

    switch (window->task.state)
    {
    case 0:
        if (window->map->phase != 0) /* map still loading */
        {
            break;
        }
        i = 0;
        width = &window->mapWidth;
        height = &window->mapHeight;
        arrows = window->arrows;
        points = gWindowSpritePoints;
        for (; i < 4; i++)
        {
            arrows[i] = create_obj_de4(0, 0x80FE, 1, -1, -1, -1, -1);
            obj_load_record(arrows[i], i, -1, NULL, 0);
            arrows[i]->x = points[i].x;
            arrows[i]->y = points[i].y;
        }
        window->marker = create_obj_de4(0, 0x80FD, 1, -1, -1, -1, -1);
        obj_load_record(window->marker, 0, -1, NULL, 0);
        window->marker->priority.bits.prio0 = 2;
        set_flags_2_3((struct Task *)window->block);
        copy_track_limits(window->map, 2, width, height);
        window->task.state = 1;
        break;
    case 1:
        if (gUnpackQueueCount != 0)
        {
            break;
        }
        set_flags_2_3((struct Task *)window->fader);
        sprite_update_cd0(window->marker);
        window->scrollX = window->markerX - 0x78;
        window->scrollY = window->markerY - 0x58;
        scroll_clamp(window);
        scene_update_sprites(window);
        window->task.state = 2;
        break;
    case 2:
        if (window->marker->flags13.bits.palReady)
        {
            break;
        }
        sys = &gSys;
        sys->palMask = -1; /* reload every palette */
        display_start_fade((struct MenuTable *)window->fader, 0, 0, 0x10, 0xFFFF, 0xFFFF, 0, 0);
        REG_BUF_DISPCNT =
            DISPCNT_OBJ_ON | DISPCNT_BG3_ON | DISPCNT_BG2_ON | DISPCNT_BG1_ON | DISPCNT_OBJ_1D_MAP;
        window->task.state = 3;
        break;
    case 3:
        if ((u8)display_fade_running((struct MenuTable *)window->fader) == 0) /* faded in */
        {
            window->task.state = 4;
        }
        break;
    case 4:
        if (gSys.keys[0].pressed & B_BUTTON)
        {
            display_start_fade((struct MenuTable *)window->fader, 4, 0, 0x10, 0xFFFF, 0xFFFF, 0, 0);
            set_slot_value(0x61, -1);
            window->task.state = 5;
        }
        else
        {
            /* gWindowScrollTable: an (x, y) step for each combination of d-pad keys */
            dir = (gSys.keys[0].held & (DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN)) >> 4;
            window->scrollX += gWindowScrollTable[dir * 2];
            window->scrollY += gWindowScrollTable[dir * 2 + 1];
        }
        scroll_clamp(window);
        scene_update_sprites(window);
        break;
    case 5:
        if ((u8)display_fade_running((struct MenuTable *)window->fader) != 0) /* still fading out */
        {
            break;
        }
        set_flags_2_3(window->task.parent);
        if (window != NULL)
        {
            window->task.vtable = gWindowStateClass;
            run_pending_obj_callbacks();
            if (window->map != NULL)
            {
                obj_release_parts(window->map, 3);
            }
            if (window->block != NULL)
            {
                *(u32 *)(window->block + 0x18) = (u32)gWindowSubBlockClass;
                task_remove((struct Task *)window->block, 3);
            }
            if (window->fader != NULL)
            {
                menu_obj_free((struct MenuTable *)window->fader, 3);
            }
            task_remove(&window->task, 3);
        }
        break;
    }
    if ((u8)(window->task.state - 3) <= 2)
    {
        update_obj_list();
    }
}

/* Moves the map window's marker to its scrolled position, then shows each edge arrow only
   while there is map beyond that edge (released otherwise). */
void scene_update_sprites(struct MapWindow *window)
{
    window->marker->x = window->markerX - window->scrollX;
    window->marker->y = window->markerY - window->scrollY;
    if (window->scrollY == 0)
    {
        obj_release_slots(window->arrows[0]);
    }
    else
    {
        sprite_update_cd0(window->arrows[0]);
    }
    if (window->scrollX == window->mapWidth - SCREEN_WIDTH)
    {
        obj_release_slots(window->arrows[1]);
    }
    else
    {
        sprite_update_cd0(window->arrows[1]);
    }
    if (window->scrollY == window->mapHeight - SCREEN_HEIGHT)
    {
        obj_release_slots(window->arrows[2]);
    }
    else
    {
        sprite_update_cd0(window->arrows[2]);
    }
    if (window->scrollX == 0)
    {
        obj_release_slots(window->arrows[3]);
    }
    else
    {
        sprite_update_cd0(window->arrows[3]);
    }
}

/* Task that sorts the object list and writes its sprites into the OAM buffer. */
void obj_emit_oam(void)
{
    struct Sys *base;
    u16 **oamPtr;
    u16 *oam;

    base = &gSys;
    oamPtr = &base->oamCur;
    oam = *oamPtr;
    obj_list_pass_0a8c();
    gSpriteSortRoutine(gObjLists.buf3C, gObjLists.buf3C + 0xA14);
    oam = gSpriteEmitRoutine(gObjLists.buf3C, oam);
    *oamPtr = oam;
}

/* End of the text printer code that gets copied to IWRAM (the next routine starts there). */

extern u8 **gVoiceListTable[];
extern u8 **gRowPtrTable[];
extern u16 gBoxTileTable[];
extern const u8 gTagSceneObj[];
extern u16 gBoxWidthTable[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern const u8 gDescTextbox[];
extern const u8 gDescChild[];
extern const u8 gTagOtdr[];
extern const u8 gTagWinMap[];
extern const u8 gTagDecomp[];
extern const u8 gTagDriver081e37c4[];
extern const u8 gTagVoice[];
extern const u8 gTagTextBuf[];
extern const u8 gTagBwsw[];
extern const u8 gSharedBg083a26d4[];
extern const u8 gOptionsMenuSheet[];
extern const u8 gTextboxFrameTilemap[];
extern const u8 gTextboxObjPaletteA[];
extern const u8 gTextboxObjPaletteB[];
extern const u8 gPaletteRomA[];
extern const u8 gPaletteRomB[];

/* A message window opening or closing, shown through window 0 (window_anim_step). */
struct WindowAnim
{
    u8 closing : 1;
    s8 step; /* 0: idle, else the step (1-8) of the animation */
    u8 x;    /* the window's rectangle in pixels */
    u8 y;
    u8 width;
    u8 height;
};

/* OptionsMenu.options, in the order of the menu's items after the language */
enum OptionBits
{
    OPTION_EASY_SLEEP = 1,
    OPTION_RUMBLE = 2, /* only on a Game Boy Player */
    OPTION_AUTO_SLEEP = 4
};

/* Task.state of the options menu */
enum OptionsState
{
    OPTIONS_FADE_IN,
    OPTIONS_SELECT,
    OPTIONS_LANGUAGE,
    OPTIONS_EASY_SLEEP_INFO, /* the page shown when an option is turned on */
    OPTIONS_RUMBLE_INFO,
    OPTIONS_AUTO_SLEEP_INFO,
    OPTIONS_SAVE_ERROR,
    OPTIONS_SAVE_ERROR_WAIT,
    OPTIONS_CLOSE
};

/* The options menu: language, Easy Sleep, Rumble Feature, Auto Sleep. */
struct OptionsMenu
{
    struct Task task;
    s8 timer;            /* frames left of the fade or the error message */
    s8 inputDelay;       /* frames left without input after the rumble was turned on */
    u8 filler1E[0x20 - 0x1E];
    struct Task *oamTask; /* writes the sprites (textbox_emit_oam) */
    u8 *textBuf;
    u8 *itemTiles;       /* textBuf, aligned: the text of the menu's items */
    u8 *pageTiles;       /* the text of the three info pages, OPTION_PAGE_TILES each */
    u16 *pageMaps;       /* their tilemaps, OPTION_PAGE_MAP entries each */
    void *printerCode;
    struct TextPrinter *printer;
    u8 languageOnly : 1; /* only asks for the language, when the game starts for the first time */
    u8 lang : 3;
    u8 options : 3;      /* enum OptionBits */
    s8 item;             /* item the cursor is on */
    s8 langItem;         /* the same in the language window */
    u16 *windowMap;
    u8 promptX;          /* the A button at the bottom of the info pages */
    u8 promptY;
    u8 filler46[0x48 - 0x46];
    struct WindowAnim window;
    struct Sprite *cursor;
};

#define OPTION_PAGE_TILES 0x4B00
#define OPTION_PAGE_MAP 0x280

/* Task.state of the format screen */
enum FormatState
{
    FORMAT_ASK,       /* "Format save files?" */
    FORMAT_ASK_AGAIN, /* "Erase the save data?" */
    FORMAT_RUN,
    FORMAT_DONE,
    FORMAT_FAILED,
    FORMAT_CLOSE
};

/* The screen that erases all save data, opened with L+R+Select+A+B at the start. */
struct FormatScreen
{
    struct Task task;
    u8 answerNo : 1;
    u8 timer;            /* frames left of the last message */
    u8 filler1E[0x20 - 0x1E];
    u8 *textBuf;
    u8 *pageTiles;       /* textBuf, aligned: the text of the five pages, FORMAT_PAGE_TILES each */
    u16 *pageMaps;       /* their tilemaps, FORMAT_PAGE_MAP entries each */
    void *printerCode;
    struct TextPrinter *printer;
    struct Task *oamTask;
    u16 *windowMap;
    u16 nextBlock;       /* save block to erase next */
    u8 filler3E[0x40 - 0x3E];
    struct WindowAnim window;
    struct Sprite *cursor;
};

#define FORMAT_PAGE_TILES 0x3C00
#define FORMAT_PAGE_MAP 0x400

/* The notice that saving in Mario Bros. failed. */
struct NoticeScreen
{
    struct Task task;    /* state 0: shown, 1: closing */
    u8 timer;            /* frames left until it closes by itself */
    u8 filler1D[0x20 - 0x1D];
    u8 *textBuf;
    u8 *tiles;           /* textBuf, aligned */
    u16 *map;
    void *printerCode;
    struct TextPrinter *printer;
    u16 *windowMap;
    struct WindowAnim window;
};

/* Keeps the map screen's scroll inside the map and scrolls the map there. */
void scroll_clamp(struct MapWindow *window)
{
    s32 clamped;
    s32 cur;

    if (window->scrollX < 0)
    {
        clamped = 0;
    }
    else
    {
        cur = window->scrollX;
        clamped = window->mapWidth - SCREEN_WIDTH;
        if (cur <= clamped)
        {
            goto keep_x;
        }
    }
    window->scrollX = clamped;
keep_x:
    if (window->scrollY < 0)
    {
        clamped = 0;
    }
    else
    {
        cur = window->scrollY;
        clamped = window->mapHeight - SCREEN_HEIGHT;
        if (cur <= clamped)
        {
            goto keep_y;
        }
    }
    window->scrollY = clamped;
keep_y:
    clamp_camera_to_map(window->map, window->scrollX, window->scrollY);
}

/* Frees the map screen: its map, its sub-task and its fader. */
void window_free(struct MapWindow *window, u32 kind)
{
    window->task.vtable = gWindowStateClass;
    run_pending_obj_callbacks();
    if (window->map != NULL)
    {
        obj_release_parts(window->map, 3);
    }
    if (window->block != NULL)
    {
        *(u32 *)(window->block + 0x18) = (u32)gWindowSubBlockClass;
        task_remove((struct Task *)window->block, 3);
    }
    if (window->fader != NULL)
    {
        menu_obj_free((struct MenuTable *)window->fader, 3);
    }
    task_remove(&window->task, kind);
}

/* Destroys the map screen's sub-task. */
void window_sub_block_remove(void *block, u32 kind)
{
    *(u32 *)(block + 0x18) = (u32)gWindowSubBlockClass;
    task_remove(block, kind);
}

/* Makes the map screen's sub-task. */
void *window_sub_block_init(void *obj, u8 kind, u8 *data)
{
    task_insert(obj, kind, data);
    *(u32 *)(obj + 0x18) = (u32)gWindowSubBlockClass;
    return obj;
}

/* Draws a message window's frame, w by h tiles at tile (x, y), into the tilemap, copies it to VRAM and
 * starts the window's opening animation. */
void window_place(window, map, x, y, w, h, vram) struct WindowAnim *window;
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
    window->closing = 0;
    window->step = 1;
    window->x = x * 8;
    window->y = y * 8;
    window->width = w * 8;
    window->height = h * 8;
    gBgRequestPtr->win0On = 1;
    gBgRequestPtr->win0Right = (w >> 1) + x;
    gBgRequestPtr->win0Left = (w >> 1) + x;
    gBgRequestPtr->win0Bottom = y + (h >> 1);
    gBgRequestPtr->win0Top = y + (h >> 1);
    gBgRequestPtr->in0Bg0 = 1;
    gBgRequestPtr->in0Bg1 = 1;
    gBgRequestPtr->in0Bg2 = 1;
    gBgRequestPtr->in0Bg3 = 1;
    gBgRequestPtr->in0Obj = 1;
    gBgRequestPtr->in0Eff = 0;
    gBgRequestPtr->outBg0 = 0;
    gBgRequestPtr->outBg1 = 0;
    gBgRequestPtr->outBg2 = 1;
    gBgRequestPtr->outBg3 = 1;
    gBgRequestPtr->outObj = 1;
    gBgRequestPtr->outEff = 0;
    REG_BUF_DISPCNT |= DISPCNT_BG1_ON;
}

/* One frame of a box opening or closing: sets window 0 to the box's rectangle scaled about its
 * centre by step/8 (step 1-8). Opening counts up and turns window 0 off once the box is fully
 * open; closing counts down and turns off window 0 and BG1 once it reaches 0. */
void window_anim_step(struct WindowAnim *win)
{
    s32 step;
    s32 next;
    u32 width;
    u8 halfWidth;
    u8 halfHeight;
    u8 oldStep;

    if (win->step == 0)
    {
        return;
    }
    width = win->width;
    step = win->step;
    halfWidth = (s32)(width * step) / 16;
    halfHeight = (win->height * step) / 16;

    gBgRequestPtr->win0Right = halfWidth + ((width >> 1) + win->x);
    gBgRequestPtr->win0Left = ((win->width >> 1) + win->x) - halfWidth;
    gBgRequestPtr->win0Bottom = halfHeight + ((win->height >> 1) + win->y);
    gBgRequestPtr->win0Top = ((win->height >> 1) + win->y) - halfHeight;

    if (!win->closing)
    {
        oldStep = win->step;
        if (win->step == 8)
        {
            gBgRequestPtr->win0On = 0;
            win->step = 0;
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
            gBgRequestPtr->win0On = 0;
            REG_BUF_DISPCNT &= ~DISPCNT_BG1_ON;
        }
    }
}

/* Opens the options menu, or only its language window (mode 1: the game starts for the first time). */
struct OptionsMenu *textbox_open(struct OptionsMenu *menu, u8 prio, u8 *tag, u32 mode)
{
    struct Task *child;
    u8 *buf;
    u16 *map;
    vu16 *bg;
    vu16 *ofs;
    u32 aligned;
    u32 zeroWord;
    task_insert(&menu->task, prio, tag);
    menu->task.vtable = gDescTextbox;
    gBldCntShadow = 0xBF;
    gBldYShadow = 0x10;
    *((u16 *)(((u8 *)(&gBldYShadow)) - 0x54)) = 0;
    frame_update();
    gSys.keys[0].interval = 8;
    menu->languageOnly = mode;
    serial_link_enable();
    child = heap_alloc2(0x1C, 0, gTagOtdr, 0);
    task_insert(child, 8, gTagOtdr);
    child->vtable = gDescChild;
    menu->oamTask = child;
    child->parent = &menu->task;
    menu->item = 0;
    menu->timer = 0x10;
    menu->windowMap = heap_alloc(0x800, 1, gTagWinMap, 0);
    menu->lang = gSys.lang;
    menu->options = (gSys.easySleep | (gSys.rumble << 1)) | (((((u32)gSaveImageBuf[8]) << 26) >> 31) << 2);
    menu->inputDelay = 0;
    ((void (*)(u32, void *, u32))gMemRoutines)(0, &menu->window, 8);
    buf = heap_alloc(0x8000, 1, gTagDecomp, 0);
    gRamDecompressRoutine(gSharedBg083a26d4, buf);
    cpu_fast_set(buf, (void *)0x06000000, (read_varlen_plus1(gSharedBg083a26d4) >> 2) & 0x1FFFFF);
    gRamDecompressRoutine(gOptionsMenuSheet, buf);
    cpu_fast_set(buf, (void *)0x06010000, (read_varlen_plus1(gOptionsMenuSheet) >> 2) & 0x1FFFFF);
    if (mode == 0)
    {
        u16 *row;
        s32 count;
        cpu_fast_set(gTextboxFrameTilemap, buf, 0x200);
        for (row = ((u16 *)buf) + 0xA0, count = 4; count != 0; count--, row += 0x60)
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

        cpu_fast_set(buf, (void *)0x0600D800, 0x200);
    }
    if (buf != NULL)
    {
        heap_free_a(buf);
    }
    init_obj_09a8(0x3000, 8, 0, 0x80);
    menu->cursor = create_obj_de4(5, 0x6005, 1, -1, -1, -1, -1);
    obj_load_record(menu->cursor, 0, -1, NULL, 0);
    if (mode == 0)
    {
        sprite_update_cd0(menu->cursor);
        menu->cursor->x = 0x28;
        menu->cursor->y = 0x2F;
    }
    if (gSys.gbPlayer == 0)
    {
        cpu_fast_set(gTextboxObjPaletteA, gObjPaletteShadow, 0x10);
        cpu_fast_set(gPaletteRomA, gBgPaletteShadow, 0x78);
    }
    else
    {
        cpu_fast_set(gTextboxObjPaletteB, gObjPaletteShadow, 0x10);
        cpu_fast_set(gPaletteRomB, gBgPaletteShadow, 0x78);
    }
    if (mode == 1)
    {
        *(u16 *)gBgPaletteShadow = 0x7FFF;
    }
    gSys.objPalDirty = 0xFFFF;
    gSys.bgPalDirty = 0xFFFF;
    menu->printerCode = heap_alloc(((u32)umull_high) - ((u32)iwram_overlay), 0, gTagDriver081e37c4, 1);
    text_printer_init(menu->printerCode, gDriverParams);
    menu->printer = heap_alloc2(0x14, 0, gTagVoice, 1);
    menu->textBuf = heap_alloc(0x0001C21F, 1, gTagTextBuf, 1);
    aligned = (((u32)menu->textBuf) + 0x1F) & (~0x1F);
    menu->itemTiles = (void *)aligned;
    menu->pageTiles = (void *)(aligned + 0xE100);
    menu->pageMaps = heap_alloc(0xF00, 1, gTagBwsw, 1);
    {
        u16 *row;
        s32 i;
        for (row = menu->pageMaps + 0xA0, i = 0, map = menu->pageMaps; i <= 3; i++, bg = (row += 0x60))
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
    cpu_fast_set(map, (void *)0x0600D000, 0x200);
    zeroWord = 0;
    cpu_fast_set(&zeroWord, (void *)0x06004000, 0x01000008);
    load_tiles_and_voice(menu, 0);
    ((void (*)(u32, u8 *, u32))gMemRoutines)(0, menu->pageTiles, 0xE100);
    textbox_draw_rows(menu, 1);
    frame_update();
    textbox_draw_rows(menu, 2);
    frame_update();
    textbox_draw_rows(menu, 3);
    frame_update();
    textbox_draw_rows(menu, 4);
    frame_update();
    textbox_draw_rows(menu, 5);
    frame_update();
    textbox_draw_rows(menu, 6);
    frame_update();
    textbox_draw_rows(menu, 7);
    frame_update();
    if (mode == 0)
    {
        serial_link_enable();
    }
    else
    {
        window_place(&menu->window, menu->windowMap, 9, 4, 0xC, 0xD, 0xC800);
        menu->langItem = menu->lang;
        menu->task.state = OPTIONS_LANGUAGE;
    }
    bg = &gBg0CntShadow;
    *(bg++) = 0x1805;
    *(bg++) = 0x1901;
    *(bg++) = 0x1A03;
    *(bg++) = 0x1B03;
    ofs = &gBg0HOfsShadow;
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
        REG_BUF_DISPCNT = 0x1C40;
        set_slot_target(0, 0x1E, -1);
        set_slot_fields(0, 0xFF, 0x10);
    }
    else
    {
        REG_BUF_DISPCNT = 0x3240;
        REG_BUF_BLDY = 0;
    }
    return menu;
}

/* One frame of the options menu. */
void textbox_task_step(struct OptionsMenu *menu)
{
    s8 anim;

    switch (menu->task.state)
    {
    case OPTIONS_FADE_IN:
    {
        s32 t;

        menu->timer--;
        gBldYShadow = menu->timer;
        t = menu->timer;
        if (t != 0)
            break;
        menu->task.state = OPTIONS_SELECT;
        break;
    }

    case OPTIONS_SELECT:
        if (menu->inputDelay > 0)
            menu->inputDelay--;
        if (menu->window.step > 0)
        {
            if ((u8)(menu->window.step - 1) <= 6)
                textbox_draw_rows(menu, 8 - menu->window.step);
            window_anim_step(&menu->window);
            break;
        }
        if (menu->inputDelay != 0)
            break;
        if (gSys.keys[0].pressed & 1)
        {
            if (menu->item != 0)
                break;
            window_place(&menu->window, menu->windowMap, 9, 4, 0xC, 0xD, 0xC800);
            menu->langItem = menu->lang;
            set_slot_value(0x60, -1);
            menu->task.state = OPTIONS_LANGUAGE;
            break;
        }
        if (gSys.keys[0].pressed & 2)
        {
            if ((u8)apply_display_flags(menu))
            {
                menu->timer = 0x10;
                set_slot_fields(0, 0, 0x10);
                menu->task.state = OPTIONS_CLOSE;
                break;
            }
            menu->task.state = OPTIONS_SAVE_ERROR;
            break;
        }
        if (gSys.keys[0].fired & 0x40)
        {
            menu->item--;
            if (menu->item < 0)
                menu->item = 3;
            set_slot_value(0x5F, -1);
        }
        else if (gSys.keys[0].fired & 0x80)
        {
            menu->item++;
            if (menu->item > 3)
                menu->item = 0;
            set_slot_value(0x5F, -1);
        }
        menu->cursor->y = menu->item * 24 + 0x2F;
        switch (menu->item)
        {
        case 0:
            break;
        case 1:
            if ((menu->options ^ 1) & 1)
            {
                if ((gSys.keys[0].pressed & 0x20) == 0)
                    break;
                menu->options |= OPTION_EASY_SLEEP;
                textbox_place_anchor(menu, gBoxWidthTable[menu->lang * 6],
                                     gBoxWidthTable[menu->lang * 6 + 1]);
                set_slot_value(0x5F, -1);
                menu->task.state = OPTIONS_EASY_SLEEP_INFO;
                break;
            }
            if ((gSys.keys[0].pressed & 0x10) == 0)
                break;
            menu->options &= (u8)~OPTION_EASY_SLEEP;
            set_slot_value(0x5F, -1);
            break;
        case 2:
            if (gSys.gbPlayer != 1)
                break;
            if (!(OPTION_RUMBLE & menu->options))
            {
                if ((gSys.keys[0].pressed & 0x20) == 0)
                    break;
                menu->options |= OPTION_RUMBLE;
                textbox_place_anchor(menu, gBoxWidthTable[menu->lang * 6 + 2],
                                     gBoxWidthTable[menu->lang * 6 + 3]);
                set_slot_value(0x5F, -1);
                menu->task.state = OPTIONS_RUMBLE_INFO;
                break;
            }
            if ((gSys.keys[0].pressed & 0x10) == 0)
                break;
            menu->options &= (u8)~OPTION_RUMBLE;
            gSys.rumble = 0;
            set_slot_value(0x5F, -1);
            break;
        case 3:
            if (!(menu->options & OPTION_AUTO_SLEEP))
            {
                if ((gSys.keys[0].pressed & 0x20) == 0)
                    break;
                menu->options |= OPTION_AUTO_SLEEP;
                textbox_place_anchor(menu, gBoxWidthTable[menu->lang * 6 + 4],
                                     gBoxWidthTable[menu->lang * 6 + 5]);
                set_slot_value(0x5F, -1);
                menu->task.state = OPTIONS_AUTO_SLEEP_INFO;
                break;
            }
            if ((gSys.keys[0].pressed & 0x10) == 0)
                break;
            menu->options &= (u8)~OPTION_AUTO_SLEEP;
            set_slot_value(0x5F, -1);
            break;
        }
        break;

    case OPTIONS_LANGUAGE:
        if (menu->window.step == 0)
        {
            if (gSys.keys[0].pressed & 3)
            {
                if (!menu->languageOnly)
                {
                    menu->cursor->x = 0x28;
                    menu->cursor->y = menu->item * 24 + 0x2F;
                    if (gSys.keys[0].pressed & 1)
                    {
                        menu->lang = menu->langItem;
                        load_tiles_and_voice(menu, 1);
                    }
                    gBgRequestPtr->win0On = 1;
                    menu->window.closing = 1;
                    menu->window.step = 7;
                    set_slot_value(0x60, -1);
                    menu->task.state = OPTIONS_SELECT;
                    break;
                }
                menu->lang = menu->langItem;
                if ((u8)apply_display_flags(menu))
                {
                    gBgRequestPtr->win0On = 1;
                    menu->window.closing = 1;
                    menu->window.step = 7;
                    menu->task.state = OPTIONS_CLOSE;
                }
                else
                {
                    menu->task.state = OPTIONS_SAVE_ERROR;
                }
                set_slot_value(0x60, -1);
                obj_release_slots(menu->cursor);
                break;
            }
            if (gSys.keys[0].fired & 0x40)
            {
                if (menu->langItem == 0)
                    menu->langItem = 4;
                else
                    menu->langItem--;
                set_slot_value(0x5F, -1);
            }
            else if (gSys.keys[0].fired & 0x80)
            {
                if (menu->langItem == 4)
                    menu->langItem = 0;
                else
                    menu->langItem++;
                set_slot_value(0x5F, -1);
            }
            menu->cursor->y = menu->langItem * 18 + 0x2F;
            break;
        }
        window_anim_step(&menu->window);
        if (menu->window.step != 0)
            break;
        menu->cursor->x = 0x58;
        menu->cursor->y = menu->lang * 18 + 0x2F;
        if (menu->languageOnly)
            sprite_update_cd0(menu->cursor);
        break;

    case OPTIONS_EASY_SLEEP_INFO:
        if (menu->window.step == 0)
        {
            if ((gSys.keys[0].pressed & 1) == 0)
                break;
            menu->cursor->x = 0x28;
            menu->cursor->y = menu->item * 24 + 0x2F;
            gBgRequestPtr->win0On = 1;
            menu->window.closing = 1;
            menu->window.step = 7;
            REG_BUF_DISPCNT &= 0xFEFF;
            set_slot_value(0x60, -1);
            menu->task.state = OPTIONS_SELECT;
            break;
        }
        window_anim_step(&menu->window);
        anim = menu->window.step;
        if (anim == 6)
            dma_copy_or_queue(menu->pageTiles, (void *)0x06004020, OPTION_PAGE_TILES, 0x20, 0);
        else if (anim == 7)
            dma_copy_or_queue(menu->pageMaps, (void *)0x0600C000, OPTION_PAGE_MAP * 2, 0x20, 0);
        else if (anim == 0)
        {
            menu->cursor->x = menu->promptX + 6;
            menu->cursor->y = menu->promptY + 7;
            REG_BUF_DISPCNT |= 0x100;
        }
        break;

    case OPTIONS_RUMBLE_INFO:
        if (menu->window.step == 0)
        {
            if ((gSys.keys[0].pressed & 1) == 0)
                break;
            menu->cursor->x = 0x28;
            menu->cursor->y = menu->item * 24 + 0x2F;
            gBgRequestPtr->win0On = 1;
            menu->window.closing = 1;
            menu->window.step = 7;
            REG_BUF_DISPCNT &= 0xFEFF;
            gSys.rumble = 1;
            menu->inputDelay = 0x10;
            serial_schedule(0, 0x10, 0);
            set_slot_value(0x60, -1);
            menu->task.state = OPTIONS_SELECT;
            break;
        }
        window_anim_step(&menu->window);
        anim = menu->window.step;
        if (anim == 6)
            dma_copy_or_queue(menu->pageTiles + OPTION_PAGE_TILES, (void *)0x06004020, OPTION_PAGE_TILES,
                              0x20, 0);
        else if (anim == 7)
            dma_copy_or_queue(menu->pageMaps + OPTION_PAGE_MAP, (void *)0x0600C000, OPTION_PAGE_MAP * 2, 0x20,
                              0);
        else if (anim == 0)
        {
            menu->cursor->x = menu->promptX + 6;
            menu->cursor->y = menu->promptY + 7;
            REG_BUF_DISPCNT |= 0x100;
        }
        break;

    case OPTIONS_AUTO_SLEEP_INFO:
        if (menu->window.step == 0)
        {
            if ((gSys.keys[0].pressed & 1) == 0)
                break;
            menu->cursor->x = 0x28;
            menu->cursor->y = menu->item * 24 + 0x2F;
            gBgRequestPtr->win0On = 1;
            menu->window.closing = 1;
            menu->window.step = 7;
            REG_BUF_DISPCNT &= 0xFEFF;
            set_slot_value(0x60, -1);
            menu->task.state = OPTIONS_SELECT;
            break;
        }
        window_anim_step(&menu->window);
        anim = menu->window.step;
        if (anim == 6)
            dma_copy_or_queue(menu->pageTiles + 2 * OPTION_PAGE_TILES, (void *)0x06004020, OPTION_PAGE_TILES,
                              0x20, 0);
        else if (anim == 7)
            dma_copy_or_queue(menu->pageMaps + 2 * OPTION_PAGE_MAP, (void *)0x0600C000, OPTION_PAGE_MAP * 2,
                              0x20, 0);
        else if (anim == 0)
        {
            menu->cursor->x = menu->promptX + 6;
            menu->cursor->y = menu->promptY + 7;
            REG_BUF_DISPCNT |= 0x100;
        }
        break;

    case OPTIONS_SAVE_ERROR:
        textbox_setup_tiles(menu);
        textbox_place(menu);
        menu->timer = 0xF0;
        menu->task.state = OPTIONS_SAVE_ERROR_WAIT;
        break;

    case OPTIONS_SAVE_ERROR_WAIT:
        if (menu->window.step == 0)
        {
            if (--menu->timer != 0 && (gSys.keys[0].pressed & (A_BUTTON | B_BUTTON | START_BUTTON)) == 0)
                break;
            if (!menu->languageOnly)
            {
                menu->timer = 0x10;
                set_slot_fields(0, 0, 0x10);
            }
            else
            {
                gBgRequestPtr->win0On = 1;
                menu->window.closing = 1;
                menu->window.step = 7;
            }
            menu->task.state = OPTIONS_CLOSE;
            break;
        }
        window_anim_step(&menu->window);
        anim = menu->window.step;
        if (anim == 6)
            dma_copy_or_queue(menu->pageTiles, (void *)0x06004020, OPTION_PAGE_TILES, 0x20, 0);
        else if (anim == 7)
            dma_copy_or_queue(menu->pageMaps, (void *)0x0600C000, OPTION_PAGE_MAP * 2, 0x20, 0);
        else if (anim == 0)
            REG_BUF_DISPCNT |= 0x100;
        break;

    case OPTIONS_CLOSE:
        if (!menu->languageOnly)
        {
            s32 t;

            menu->timer--;
            gBldYShadow = 0x10 - menu->timer;
            t = menu->timer;
            if (t != 0)
                break;
            if (menu != NULL)
            {
                menu->task.vtable = gDescTextbox;
                run_pending_obj_callbacks();
                if (menu->oamTask != NULL)
                    task_remove(menu->oamTask, 3);
                if (menu->windowMap != NULL)
                    heap_free_a(menu->windowMap);
                if (menu->textBuf != NULL)
                    heap_free_a(menu->textBuf);
                if (menu->pageMaps != NULL)
                    heap_free_a(menu->pageMaps);
                if (menu->printerCode != NULL)
                    heap_free_a(menu->printerCode);
                heap_free_b(menu->printer);
                if (!menu->languageOnly)
                    serial_link_disable();
                gSys.keys[0].interval = 2;
                REG_BUF_DISPCNT = 0;
                REG_BUF_BLDCNT = 0x10;
                task_remove(&menu->task, 3);
            }
            scene_start_task(heap_alloc2(0xE4, 0, gTagSceneObj, 0), 8, (u8 *)gTagSceneObj, 3);
            return;
        }
        window_anim_step(&menu->window);
        if (menu->window.step != 0)
            break;
        if (menu != NULL)
        {
            menu->task.vtable = gDescTextbox;
            run_pending_obj_callbacks();
            if (menu->oamTask != NULL)
                task_remove(menu->oamTask, 3);
            if (menu->windowMap != NULL)
                heap_free_a(menu->windowMap);
            if (menu->textBuf != NULL)
                heap_free_a(menu->textBuf);
            if (menu->pageMaps != NULL)
                heap_free_a(menu->pageMaps);
            if (menu->printerCode != NULL)
                heap_free_a(menu->printerCode);
            heap_free_b(menu->printer);
            if (!menu->languageOnly)
                serial_link_disable();
            gSys.keys[0].interval = 2;
            REG_BUF_DISPCNT = 0;
            gBldCntShadow = 0x10;
            task_remove(&menu->task, 3);
        }
        scene_start_task(heap_alloc2(0xE4, 0, gTagSceneObj, 0), 8, (u8 *)gTagSceneObj, 0);
        return;
    }
    update_obj_list();
}

/* Takes over the menu's settings into the system block and the save image and writes the image to the
 * EEPROM. */
u32 apply_display_flags(struct OptionsMenu *menu)
{
    u32 bit;

    gSys.lang = menu->lang;
    gSys.easySleep = menu->options & 1;
    bit = (menu->options >> 1) & 1;
    gSys.rumble = bit;
    ((struct SaveOpts *)(gSaveImageBuf + 8))->lang = menu->lang;
    ((struct SaveOpts *)(gSaveImageBuf + 8))->easySleep = menu->options & 1;
    ((struct SaveOpts *)(gSaveImageBuf + 8))->rumble = (menu->options >> 1) & 1;
    ((struct SaveOpts *)(gSaveImageBuf + 8))->autoSleep = (menu->options >> 2) & 1;
    return save_to_eeprom();
}

/* Draws the menu's four items in the current language and copies them to VRAM: through the DMA queue
 * when `queue` is set, at once otherwise. The rumble's item is grey unless the game runs on a Game Boy
 * Player. */
void load_tiles_and_voice(struct OptionsMenu *menu, u32 queue)
{
    s32 item;
    u32 ch;

    ((void (*)(u32, u8 *, u32))gMemRoutines)(0, menu->itemTiles, 0x2000);
    item = 0;
    do
    {
        /* printer, tiles, line width 32 tiles, margins 4/0, spacing 0/1, space width 2, colour, font 0 */
        if (gSys.gbPlayer != 1 && item == 2)
        {
            text_printer_setup(menu->printer, menu->itemTiles, 0x20, 4, 0, 0, 1, item, 7, 0);
        }
        else
        {
            text_printer_setup(menu->printer, menu->itemTiles, 0x20, 4, 0, 0, 1, 2, 5, 0);
        }
        /* x 0, y = item * 16 + 2; the string's 2-byte header is skipped */
        text_set_string(menu->printer, 0, ((item << 4) + 2), gVoiceListTable[item][menu->lang] + 2);
        item++;
        do
        {
            struct TextPrinter *printer = menu->printer;
            u8 *text = printer->text;

            if (text[0] == 0xFF && text[1] == 0xB && text[2] == 1)
            {
                printer->text = text + 3;
            }
            ch = (u16)text_print_char(menu->printer);
        } while (ch != 0);
    } while (item <= 3);

    if (queue != 0)
    {
        dma_copy_or_queue(menu->itemTiles, (void *)0x06001000, 0x2000, 0x20, ch);
    }
    else
    {
        cpu_fast_set(menu->itemTiles, (void *)0x06001000, 0x800);
    }
}

/* Draws the text of the three info pages, a heading and a body each, with the pages' tilemaps: 0 does
 * all of it, 1 only clears the buffers, 2-7 draws one of the six texts, so that the work can be spread
 * over frames. */
void textbox_draw_rows(struct OptionsMenu *menu, s32 stage)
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
        ((void (*)(u32, void *, u32))gMemRoutines)(0, menu->pageTiles, 0xE100);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, menu->pageMaps, 0xF00);
        if (stage == 1)
            return;
    }
    for (line = (stage != 0) ? stage - 2 : 0; line <= ((stage != 0) ? stage - 2 : 5); line++)
    {
        page = line / 2;
        lang = menu->lang;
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
            text_printer_setup(menu->printer, menu->pageTiles + page * OPTION_PAGE_TILES, (s16)width, margin,
                               0, 0, 1, 2, 5, 0);
            text_set_string(menu->printer, 0, (top_tile + y_off), top_text + 2);
            do
            {
                struct TextPrinter *printer = menu->printer;
                u8 *text = printer->text;

                if (text[0] == 0xFF && text[1] == 0xB && text[2] == 1)
                    printer->text = text + 3;
            } while ((u16)text_print_char(menu->printer) != 0);
            map_dst = menu->pageMaps + page * OPTION_PAGE_MAP;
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
            text_printer_setup(menu->printer, menu->pageTiles + page * OPTION_PAGE_TILES, (s16)width, margin,
                               0, 0, 1, 2, 5, 0);
            text_set_string(menu->printer, 0, (y_off + bottom_tile), bottom_text + 2);
            do
            {
                struct TextPrinter *printer = menu->printer;
                u8 *text = printer->text;

                if (text[0] == 0xFF && text[1] == 0xB && text[2] == 1)
                    printer->text = text + 3;
            } while ((u16)text_print_char(menu->printer) != 0);
        }
    }
}

extern const u8 gTaskDescrBox[];
extern const u8 gTextboxTaskClass[];
extern const u8 gTaskDescrTextbox[];
extern const u16 gBoxStyleSizes[];
extern const u16 gLangBoxSizes[];
extern const u8 gTagBoxTask[];
extern const u8 gTagMapTmp[];
extern const u8 gTagTrack[];
extern u16 gLangSpriteAttr[];
extern u16 gLangVoiceId[];
extern u16 gLangBoxSize[];
extern u32 gLangTrackPtrs[];

extern const u8 gBoxStyleVoice[];

/* Draws the page "Settings Save Error" over the first info page. */
void textbox_setup_tiles(struct OptionsMenu *menu)
{
    u32 lang;
    u16 yOffset;
    u16 boxWidth;
    const u8 *margin;
    u16 y;
    u8 *text;
    u16 *map;
    u16 tile;
    s32 row;
    s32 col;

    ((void (*)(u32, void *, u32))gMemRoutines)(0, menu->pageTiles, OPTION_PAGE_TILES);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, menu->pageMaps, OPTION_PAGE_MAP * 2);
    lang = menu->lang;
    boxWidth = gBoxStyleSizes[lang * 2];
    yOffset = (lang * 2 + 1) * 2;
    margin = &gBoxStyleVoice[lang * 4];
    y = *(u16 *)(gBoxStyleVoice + yOffset);
    text = ((u8 **)(gText + 0x110EC0))[lang];
    text_printer_setup(menu->printer, menu->pageTiles, (s16)boxWidth, *margin, 0, 0, 1, 2, 5, 3);
    text_set_string(menu->printer, 0, (y + 1), text + 2);
    do
    {
        struct TextPrinter *printer = menu->printer;
        u8 *data = printer->text;

        /* skip a leading FF 0B 01 command */
        if (data[0] == 0xFF && data[1] == 0x0B && data[2] == 1)
            printer->text = data + 3;
    } while ((text_print_char(menu->printer) << 16) != 0);
    map = menu->pageMaps;
    tile = 0xE001;
    for (row = 0; row < 16; row++)
    {
        map += (0x1E - (s16)boxWidth) / 2;
        for (col = 0; col < (s16)boxWidth; col++)
            *map++ = tile++;
        map += (0x1E - (s16)boxWidth) / 2 + 2;
    }
}

/* Opens the window for the save error, centred on the screen. */
void textbox_place(struct OptionsMenu *menu)
{
    /* the byte with the menu's language in bits 1-3 */
    u32 bits = ((u8 *)&menu->item)[-1] << 28;
    u32 widthBits = (u8)gBoxStyleSizes[(bits >> 29) * 2] << 24;
    u32 w = widthBits >> 24;
    u32 heightBits = (u8)gBoxStyleSizes[((u8)(bits >> 28) >> 1) * 2 + 1] << 24;
    u32 h = heightBits >> 24;
    u8 x = 15 - (widthBits >> 25), y = 10 - (heightBits >> 25);

    window_place(&menu->window, menu->windowMap, x, y, w, h, 0xC800);
}

extern const u8 gOamStyleBytes[];
extern const u16 gOamTextHalves[];
extern const u16 gOamArrowHalves[];

/* Task that writes the sprites of the options menu: the A button of an info page or the names in the
 * language window, the object list, then the chosen language and "on"/"off" for each option. */
void textbox_emit_oam(struct Task *task)
{
    struct OptionsMenu *menu;
    u16 *oam;
    u8 x;
    s32 i;
    u16 bit;
    menu = (struct OptionsMenu *)task->parent;
    oam = gSys.oamCur;
    x = 0x40;
    if (menu->window.step == 0)
    {
        switch (menu->task.state)
        {
        case OPTIONS_EASY_SLEEP_INFO:
        case OPTIONS_RUMBLE_INFO:
        case OPTIONS_AUTO_SLEEP_INFO:
            oam[0] = menu->promptY | 0x4000;
            oam[1] = menu->promptX | 0x8000;
            oam[2] = 0x78;
            oam += 4;
            break;

        case OPTIONS_LANGUAGE:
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
    gSpriteSortRoutine(gObjLists.buf3C, gObjLists.buf3C + 0xA14);
    oam = gSpriteEmitRoutine(gObjLists.buf3C, oam);
    if (!menu->languageOnly)
    {
        oam[0] = 0x4028;
        oam[1] = gOamStyleBytes[menu->lang] | 0x8000;
        oam[2] = (((menu->lang) * 16) + 0x28) | 0xC00;
        oam += 4;
        oam[0] = 0x4028;
        oam[1] = ((u16)(gOamStyleBytes[menu->lang] + 0x20)) | 0x8000;
        oam[2] = (((menu->lang) * 16) + 0x30) | 0xC00;
        oam += 4;
        for (i = 0; i < 3; i++, x += 0x18)
        {
            if ((gSys.gbPlayer != 1) && (i == 1))
            {
                bit = 1;
            }
            else
            {
                bit = ((u8)((menu->options >> i) ^ 1)) & 1;
            }
            oam[0] = x | 0x4000;
            oam[1] = 0x8098;
            oam[2] = ((bit << 12) | 0xC00) | gOamTextHalves[menu->lang];
            oam += 4;
            if ((gSys.gbPlayer == 1) || (i != 1))
            {
                bit ^= 1;
            }
            oam[0] = x | 0x4000;
            oam[1] = 0x80B0;
            oam[2] = ((bit << 12) | 0xC00) | (gOamTextHalves[menu->lang] + 8);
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
        oam[2] = gOamArrowHalves[menu->lang] | 0x1C00;
        oam += 4;
        oam[0] = 0x4000;
        oam[1] = 0x8030;
        oam[2] = (gOamArrowHalves[menu->lang] + 8) | 0x1C00;
        oam += 4;
    }
    gSys.oamCur = oam;
}

/* Opens the format screen and draws its five pages. */
struct FormatScreen *textbox_open_scene(struct FormatScreen *screen, u8 prio, u8 *data)
{
    u32 zero;
    u8 *track;
    s32 rowAdd;
    s32 next;
    struct Task *child;
    void *gfx;
    void *sprite;
    u16 *map;
    u8 *row8;
    vu16 *p;
    vu16 *q;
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
    task_insert(&screen->task, prio, data);
    screen->task.vtable = gTaskDescrTextbox;
    p = &gBldCntShadow;
    *p = 0xBF;
    gBldYShadow = 0x10;
    p -= 0x28;
    *p = 0;
    frame_update();
    gSys.keys[0].interval = 2;
    gSys.oamSwap = 1;
    gSys.cpuCopy = 1;
    if (gSys.lang == LANG_NONE)
    {
        gSys.lang = 1;
    }
    child = heap_alloc2(0x1C, 0, gTagBoxTask, 0);
    task_insert(child, 8, gTagBoxTask);
    child->vtable = gTaskDescrBox;
    screen->oamTask = child;
    child->parent = &screen->task;
    screen->answerNo = 1;
    screen->nextBlock = 0;
    screen->timer = 0x10;
    screen->windowMap = heap_alloc(0x800, 1, gTagWinMap, 0);
    gfx = heap_alloc(0x8000, 1, gTagDecomp, 0);
    gRamDecompressRoutine(gSharedBg083a26d4, gfx);
    cpu_fast_set(gfx, (void *)0x06000000, (read_varlen_plus1(gSharedBg083a26d4) << 9) >> 11);
    if (gfx != NULL)
    {
        heap_free_a(gfx);
    }
    map = heap_alloc(0x800, 1, gTagMapTmp, 1);
    for (i = 0; i < 16; i++)
    {
        map[0x167 + i] = 0x106C + i;
    }

    cpu_fast_set(map, (void *)0x0600E800, 0x200);
    if (map != NULL)
    {
        heap_free_a(map);
    }
    init_obj_09a8(0x2000, 8, 0, 0);
    sprite = create_obj_de4(5, 0x6005, 1, -1, -1, -1, -1);
    screen->cursor = sprite;
    obj_load_record(sprite, 0, -1, NULL, 0);
    sprite_update_cd0(screen->cursor);
    screen->cursor->x = gLangSpriteAttr[(gSys.lang * 2) + 1];
    screen->cursor->y = 0x5A;
    if (gSys.gbPlayer == 0)
    {
        cpu_fast_set(gPaletteRomA, gBgPaletteShadow, 0x78);
    }
    else
    {
        cpu_fast_set(gPaletteRomB, gBgPaletteShadow, 0x78);
    }
    *(u16 *)gBgPaletteShadow = 0x7FFF;
    gSys.bgPalDirty = 0xFFFF;
    screen->printerCode = heap_alloc(((u32)umull_high) - ((u32)iwram_overlay), 0, gTagDriver081e37c4, 1);
    text_printer_init(screen->printerCode, gDriverParams);
    screen->printer = heap_alloc2(0x14, 0, gTagVoice, 1);
    screen->textBuf = heap_alloc(0x12C1F, 1, gTagTextBuf, 1);
    screen->pageTiles = (void *)((((u32)screen->textBuf) + 0x1F) & 0xFFFFFFE0);
    screen->pageMaps = heap_alloc(0x2800, 1, gTagBwsw, 1);
    zero = 0;
    cpu_fast_set(&zero, (void *)0x06004000, 0x01000008);
    track = heap_alloc(0x100, 0, gTagTrack, 0);
    for (channel = 0; channel < 5; channel = next)
    {
        lang = gSys.lang;
        voiceId = gLangVoiceId[(lang * 5) + channel];
        boxW = gLangBoxSize[(lang * 10) + (channel * 2)];
        trackSrc = ((u32 *)gLangTrackPtrs[channel])[lang];
        track[0] = 0xFF;
        track[1] = 0x35;
        cpu_set(((u8 *)trackSrc) + 2, track + 2, 0x7F);
        text_printer_setup(screen->printer, screen->pageTiles + (channel * FORMAT_PAGE_TILES), (s16)boxW, 0,
                           0, 0, 1, 2, 5, 3);
        text_set_string(screen->printer, 0, voiceId, track);
        offset = channel * 0x800;
        next = channel + 1;
        do
        {
            struct TextPrinter *printer = screen->printer;
            u8 *d = printer->text;
            if (((d[0] == 0xFF) && (d[1] == 0x0B)) && (d[2] == 1))
            {
                printer->text = d + 3;
            }
        } while ((text_print_char(screen->printer) << 16) != 0);
        row8 = (u8 *)screen->pageMaps + offset;
        tile = 0xE001;
        for (row = 0; row < 16; row++)
        {
            row8 += ((0x1E - (s16)boxW) / 2) * 2;
            for (x = 0; x < (s16)boxW; x++)
            {
                *((u16 *)row8) = tile++;
                row8 += 2;
            }
            rowAdd = ((0x1E - (s16)boxW) / 2) * 2 + 4;
            row8 += rowAdd;
        }
    }

    heap_free_a(track);
    cpu_fast_set(screen->pageTiles, (void *)0x06004020, 0xF00);
    cpu_fast_set(screen->pageMaps, (void *)0x06002000, 0x200);
    p = &gBg0CntShadow;
    *p = 0x406;
    p++;
    *p = 0x1C02;
    p++;
    *p = 0x1D01;
    q = &gBg0HOfsShadow;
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
    textbox_place_rect(screen, gLangBoxSize[gSys.lang * 10], gLangBoxSize[(gSys.lang * 10) + 1]);
    p = &gBldCntShadow;
    *p = 0xBF;
    gBldYShadow = 0;
    p -= 0x28;
    *p = 0x3340;
    return screen;
}

/* Frees the format screen and puts the soft reset, the repeat of the keys and the display back. */
void textbox_free(struct FormatScreen *screen, u32 taskKind)
{
    screen->task.vtable = gTaskDescrTextbox;
    if (screen->oamTask)
        task_remove(screen->oamTask, 3);
    if (screen->windowMap)
        heap_free_a(screen->windowMap);
    if (screen->textBuf)
        heap_free_a(screen->textBuf);
    if (screen->pageMaps)
        heap_free_a(screen->pageMaps);
    if (screen->printerCode)
        heap_free_a(screen->printerCode);
    heap_free_b(screen->printer);
    run_pending_obj_callbacks();
    gSys.oamSwap = 0;
    gSys.cpuCopy = 0;
    gSys.oamBank = 0;
    gSys.keys[0].interval = 2;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    task_remove(&screen->task, taskKind);
}

#define KEY_LEFT_RIGHT 0x30
#define NO_SAVE_BLOCK 0xFFFF
#define SAVE_INDEX_END 0x400

extern const u8 gTagSceneKind[];

/* One frame of the format screen: asks twice, then erases 8 bytes of the EEPROM a frame with a bar that
 * shows how far it is. */
void textbox_step(struct FormatScreen *screen)
{
    u32 nextIndex;
    struct Sprite *cursor;

    switch (screen->task.state)
    {
    case FORMAT_ASK:
        if (screen->window.step > 0)
        {
            window_anim_step(&screen->window);
            if (screen->window.step == 0)
            {
                if (screen->window.closing)
                {
                    dma_copy_or_queue(screen->pageTiles + FORMAT_PAGE_TILES, (void *)0x06004020,
                                      FORMAT_PAGE_TILES, 0, 0x20);
                    dma_copy_or_queue(screen->pageMaps + FORMAT_PAGE_MAP, (void *)0x06002000,
                                      FORMAT_PAGE_MAP * 2, 0, 0x20);
                    screen->answerNo = 1;
                    textbox_place_rect(screen, gLangBoxSize[gSys.lang * 10 + 2],
                                       gLangBoxSize[gSys.lang * 10 + 3]);
                    screen->cursor->y = 0x62;
                    screen->task.state = FORMAT_ASK_AGAIN;
                }
            }
        }
        else if (gSys.keys[0].pressed & A_BUTTON)
        {
            gBgRequestPtr->win0On = 1;
            screen->window.closing = 1;
            screen->window.step = 7;
            set_slot_value(0x60, 0xFFFFFFFF);
            if (screen->answerNo)
                screen->task.state = FORMAT_CLOSE;
        }
        else if (gSys.keys[0].pressed & KEY_LEFT_RIGHT)
        {
            screen->answerNo ^= 1;
            set_slot_value(0x5F, 0xFFFFFFFF);
        }
        cursor = screen->cursor;
        cursor->x = !screen->answerNo ? gLangSpriteAttr[gSys.lang * 2] : gLangSpriteAttr[gSys.lang * 2 + 1];
        break;
    case FORMAT_ASK_AGAIN:
        if (screen->window.step > 0)
        {
            window_anim_step(&screen->window);
            if (screen->window.step == 1)
            {
                if (screen->window.closing)
                {
                    dma_copy_or_queue(screen->pageTiles + 2 * FORMAT_PAGE_TILES, (void *)0x06004020,
                                      FORMAT_PAGE_TILES, 0, 0x20);
                    dma_copy_or_queue(screen->pageMaps + 2 * FORMAT_PAGE_MAP, (void *)0x06002000,
                                      FORMAT_PAGE_MAP * 2, 0, 0x20);
                }
            }
            if (screen->window.step == 0)
            {
                if (screen->window.closing)
                {
                    textbox_place_rect(screen, gLangBoxSize[gSys.lang * 10 + 4],
                                       gLangBoxSize[gSys.lang * 10 + 5]);
                    gBgRequestPtr->outObj = 1;
                    obj_release_slots(screen->cursor);
                    screen->task.state = FORMAT_RUN;
                }
            }
        }
        else if (gSys.keys[0].pressed & A_BUTTON)
        {
            gBgRequestPtr->win0On = 1;
            screen->window.closing = 1;
            screen->window.step = 7;
            set_slot_value(0x60, 0xFFFFFFFF);
            if (screen->answerNo)
                screen->task.state = FORMAT_CLOSE;
        }
        else if (gSys.keys[0].pressed & KEY_LEFT_RIGHT)
        {
            screen->answerNo ^= 1;
            set_slot_value(0x5F, 0xFFFFFFFF);
        }
        cursor = screen->cursor;
        cursor->x = !screen->answerNo ? gLangSpriteAttr[gSys.lang * 2] : gLangSpriteAttr[gSys.lang * 2 + 1];
        break;
    case FORMAT_RUN:
        if (screen->window.step > 0)
        {
            s32 frames;
            struct Sys *sys;

            window_anim_step(&screen->window);
            frames = screen->window.step;
            if (frames != 0)
                break;
            init_save_buffer();
            gBgRequestPtr->win1On = 1;
            gBgRequestPtr->win1Right = 0x38;
            gBgRequestPtr->win1Left = 0x38;
            gBgRequestPtr->win1Bottom = 0xA0;
            gBgRequestPtr->win1Top = frames;
            gBgRequestPtr->in1Bg0 = 1;
            gBgRequestPtr->in1Bg1 = 1;
            gBgRequestPtr->in1Bg2 = 1;
            gBgRequestPtr->in1Bg3 = 1;
            gBgRequestPtr->in1Obj = 1;
            gBgRequestPtr->in1Eff = 0;
            gBgRequestPtr->outBg0 = 1;
            gBgRequestPtr->outBg1 = 1;
            gBgRequestPtr->outBg2 = 0;
            gBgRequestPtr->outBg3 = 1;
            gBgRequestPtr->outObj = 1;
            gBgRequestPtr->outEff = 0;
            REG_BUF_DISPCNT |= 0x400;
            sys = &gSys;
            sys->resetCombo = 0;
            sys->unk88C_0 = 0;
            break;
        }
        nextIndex = save_blocks_write(screen->nextBlock, 8);
        if (nextIndex == NO_SAVE_BLOCK)
        {
            struct Sys *sys = &gSys;

            sys->unk88C_0 = 1;
            sys->lang = LANG_NONE;
            sys->easySleep = 0;
            sys->rumble = 0;
            sys->resetCombo = 1;
            dma_copy_or_queue(screen->pageTiles + 4 * FORMAT_PAGE_TILES, (void *)0x06004020,
                              FORMAT_PAGE_TILES, 0, 0x20);
            dma_copy_or_queue(screen->pageMaps + 4 * FORMAT_PAGE_MAP, (void *)0x06002000, FORMAT_PAGE_MAP * 2,
                              0, 0x20);
            screen->timer = 0xF0;
            REG_BUF_DISPCNT &= 0xFBFF;
            screen->task.state = FORMAT_FAILED;
            break;
        }
        screen->nextBlock = nextIndex;
        gBgRequestPtr->win1Right = screen->nextBlock / 8 + 0x38;
        if (screen->nextBlock != SAVE_INDEX_END)
            break;
        {
            struct Sys *sys = &gSys;

            sys->unk88C_0 = 1;
            sys->lang = LANG_NONE;
            sys->easySleep = 0;
            sys->rumble = 0;
            sys->resetCombo = 1;
        }
        gBgRequestPtr->win1On = 0;
        dma_copy_or_queue(screen->pageTiles + 3 * FORMAT_PAGE_TILES, (void *)0x06004020, FORMAT_PAGE_TILES, 0,
                          0x20);
        dma_copy_or_queue(screen->pageMaps + 3 * FORMAT_PAGE_MAP, (void *)0x06002000, FORMAT_PAGE_MAP * 2, 0,
                          0x20);
        screen->timer = 0xF0;
        screen->task.state = FORMAT_DONE;
        break;
    case FORMAT_DONE:
    case FORMAT_FAILED:
        if (--screen->timer == 0 || (gSys.keys[0].pressed & (A_BUTTON | B_BUTTON | START_BUTTON)))
        {
            gBgRequestPtr->win0On = 1;
            gBgRequestPtr->outBg0 = 0;
            gBgRequestPtr->outBg1 = 0;
            gBgRequestPtr->outBg2 = 0;
            screen->window.closing = 1;
            screen->window.step = 7;
            screen->task.state = FORMAT_CLOSE;
        }
        break;
    case FORMAT_CLOSE:
        window_anim_step(&screen->window);
        if (screen->window.step != 0)
            break;
        if (screen != NULL)
            textbox_free(screen, 3);
        scene_create(heap_alloc2(0x4C, 0, gTagSceneObj, 0), 8, gTagSceneKind);
        return;
    }
    update_obj_list();
}

/* Opens the notice that saving in Mario Bros. failed. */
struct NoticeScreen *textbox_create(struct NoticeScreen *screen, u32 kind, const u8 *tag)
{
    u32 zero_word;
    void *tiles;
    struct Sys *sys;
    u32 lang_idx;
    u8 *text_ptr;
    s32 margin;
    u16 box_w;
    u16 *tilemap;
    vu16 *p;
    vu16 *q;
    void *aligned_gfx;
    u16 tile_num;
    s32 x;
    s32 y;

    task_insert(&screen->task, kind & 0xFF, tag);
    screen->task.vtable = gTextboxTaskClass;
    p = &gBldCntShadow;
    *p = 0xBF;
    p += 2;
    *p = 0x10;
    p -= 0x2A;
    *p = 0;
    frame_update();
    screen->timer = 0xF0;
    screen->windowMap = heap_alloc(0x800, 1, gTagWinMap, 0);
    tiles = heap_alloc(0x8000, 1, gTagDecomp, 0);
    gRamDecompressRoutine(gSharedBg083a26d4, tiles);
    cpu_fast_set(tiles, (void *)0x06000000, (read_varlen_plus1(gSharedBg083a26d4) << 9) >> 11);
    if (tiles != NULL)
        heap_free_a(tiles);
    if (gSys.gbPlayer == 0)
    {
        cpu_fast_set(gPaletteRomA, gBgPaletteShadow, 0x78);
    }
    else
    {
        cpu_fast_set(gPaletteRomB, gBgPaletteShadow, 0x78);
    }
    *(u16 *)gBgPaletteShadow = 0x7FFF;
    sys = &gSys;
    sys->bgPalDirty = 0xFFFF;
    screen->printerCode = heap_alloc((u32)umull_high - (u32)iwram_overlay, 0, gTagDriver081e37c4, 1);
    text_printer_init(screen->printerCode, gDriverParams);
    screen->printer = heap_alloc2(0x14, 0, gTagVoice, 1);
    screen->textBuf = heap_alloc(0x1001F, 1, gTagTextBuf, 1);
    screen->tiles = (void *)(((u32)screen->textBuf + 0x1F) & 0xFFFFFFE0);
    screen->map = heap_alloc(0x2000, 1, gTagBwsw, 1);
    zero_word = 0;
    cpu_fast_set(&zero_word, (void *)0x06004000, 0x01000008);
    lang_idx = sys->lang == LANG_NONE ? 0 : sys->lang;
    text_ptr = ((const struct LangText *)(gText + 0x110DD0))->text[lang_idx];
    box_w = gLangBoxSizes[sys->lang * 2];
    text_printer_setup(screen->printer, screen->tiles, box_w, 0, 0, 0, 1, 2, 5, 0);
    text_set_string(screen->printer, 0, 0x48, text_ptr + 2);
    do
    {
        struct TextPrinter *printer = screen->printer;
        u8 *data = printer->text;

        if (data[0] == 0xFF && data[1] == 0x0B && data[2] == 1)
            printer->text = data + 3;
    } while ((text_print_char(screen->printer) << 16) != 0);
    tilemap = screen->map;
    tile_num = 0xE001;
    y = 0;
    aligned_gfx = screen->tiles;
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
    cpu_fast_set(screen->map, (void *)0x06002000, 0x200);
    p = &gBg0CntShadow;
    *p = 0x406;
    p++;
    *p = 0x1C02;
    q = &gBg0HOfsShadow;
    *q = 0;
    q++;
    *q = 0;
    q++;
    *q = 0;
    q++;
    *q = 0;
    textbox_place_style(screen);
    p = &gBldCntShadow;
    *p = 0xBF;
    gBldYShadow = 0;
    p -= 0x28;
    *p = 0x3340;
    return screen;
}

/* One frame of the notice: it closes after 240 frames or with A, B or START, then the title starts. */
void textbox_update(struct NoticeScreen *screen)
{
    switch (screen->task.state)
    {
    case 0:
    {
        s32 frames;
        s32 timeLeft;

        frames = screen->window.step;
        if (frames > 0)
        {
            window_anim_step(&screen->window);
            break;
        }
        timeLeft = screen->timer - 1;
        screen->timer = timeLeft;
        /* still counting down (low byte) and no key pressed */
        if ((timeLeft << 24) != 0 && (gSys.keys[0].pressed & (A_BUTTON | B_BUTTON | START_BUTTON)) == 0)
            break;
        gBgRequestPtr->win0On = 1;
        screen->window.closing = 1;
        screen->window.step = 7;
        screen->task.state = 1;
        break;
    }
    case 1:
    {
        s32 frames;

        window_anim_step(&screen->window);
        frames = screen->window.step;
        if (frames != 0)
            break;
        if (screen != NULL)
        {
            screen->task.vtable = gTextboxTaskClass;
            if (screen->windowMap != NULL)
                heap_free_a(screen->windowMap);
            if (screen->textBuf != NULL)
                heap_free_a(screen->textBuf);
            if (screen->map != NULL)
                heap_free_a(screen->map);
            if (screen->printerCode != NULL)
                heap_free_a(screen->printerCode);
            heap_free_b(screen->printer);
            REG_BUF_DISPCNT = 0;
            REG_BUF_BLDCNT = 0;
            task_remove(&screen->task, 3);
        }
        scene_start_task(heap_alloc2(0xE4, 0, gTagSceneObj, 0), 8, (u8 *)gTagSceneObj, 2);
        break;
    }
    }
}

/* Opens the notice's window, centred on the screen. */
void textbox_place_style(struct NoticeScreen *screen)
{
    u8 w = gLangBoxSizes[gSys.lang * 2];
    u8 h = gLangBoxSizes[gSys.lang * 2 + 1];
    u8 x = 15 - w / 2, y = 10 - h / 2;

    window_place(&screen->window, screen->windowMap, x, y, w, h, 0xE000);
    gBgRequestPtr->outObj = 1;
}

/* Frees the notice and turns the display off. */
void textbox_task_free(struct NoticeScreen *screen, u32 kind)
{
    screen->task.vtable = gTextboxTaskClass;
    if (screen->windowMap != NULL)
        heap_free_a(screen->windowMap);
    if (screen->textBuf != NULL)
        heap_free_a(screen->textBuf);
    if (screen->map != NULL)
        heap_free_a(screen->map);
    if (screen->printerCode != NULL)
        heap_free_a(screen->printerCode);
    heap_free_b(screen->printer);
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    task_remove(&screen->task, kind);
}

/* Task that sorts the object list and writes its sprites into the OAM buffer. */
void oam_emit_objects(void)
{
    struct Sys *sys;
    u16 **oamNext;
    u16 *oam;

    sys = &gSys;
    oamNext = &sys->oamCur;
    oam = *oamNext;
    obj_list_pass_0a8c();
    gSpriteSortRoutine(gObjLists.buf3C, gObjLists.buf3C + 0xA14);
    oam = gSpriteEmitRoutine(gObjLists.buf3C, oam);
    *oamNext = oam;
}

/* Opens the format screen's window, width by height tiles, centred on the screen. */
void textbox_place_rect(struct FormatScreen *screen, s32 width, s32 height)
{
    u32 left;
    u32 top;
    void *window;
    void *data;

    left = 0xF - width / 2;
    top = 0xA - height / 2;
    window = &screen->window;
    data = screen->windowMap;
    window_place(window, data, (u8)left, (u8)top, (u8)width, (u8)height, 0xE000);
    gBgRequestPtr->outObj = 1;
}

/* Opens the window of an info page, w by h tiles, centred on the screen, with the A button at its
 * bottom edge. */
void textbox_place_anchor(struct OptionsMenu *menu, s32 w, s32 h)
{
    u32 left;
    u32 top;

    left = (u8)(0xF - w / 2);
    top = (u8)(0xA - h / 2);
    window_place(&menu->window, menu->windowMap, left, top, (u8)w, (u8)h, 0xC800);
    menu->promptX = ((left << 3) + (w << 2) - 0x10);
    menu->promptY = (((top + h) << 3) - 0x16);
}

/* Frees the options menu. */
void textbox_free_disable_link(struct OptionsMenu *menu, u32 taskKind)
{
    menu->task.vtable = gDescTextbox;
    run_pending_obj_callbacks();
    if (menu->oamTask != NULL)
        task_remove(menu->oamTask, 3);
    if (menu->windowMap != NULL)
        heap_free_a(menu->windowMap);
    if (menu->textBuf != NULL)
        heap_free_a(menu->textBuf);
    if (menu->pageMaps != NULL)
        heap_free_a(menu->pageMaps);
    if (menu->printerCode != NULL)
        heap_free_a(menu->printerCode);
    heap_free_b(menu->printer);
    if (!menu->languageOnly)
        serial_link_disable();
    gSys.keys[0].interval = 2;
    REG_BUF_DISPCNT = 0;
    gBldCntShadow = 0x10;
    task_remove(&menu->task, taskKind);
}

/* Makes the format screen's task that writes the sprites. */
struct Task *task_descr_box_init(struct Task *obj, u8 prio, u8 *data)
{
    task_insert(obj, prio, data);
    obj->vtable = gTaskDescrBox;
    return obj;
}

/* Makes the options menu's task that writes the sprites. */
struct Task *desc_child_init(struct Task *obj, u8 prio, u8 *data)
{
    task_insert(obj, prio, data);
    obj->vtable = gDescChild;
    return obj;
}
