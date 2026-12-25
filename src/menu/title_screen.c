/* The title screen: its intro, the menu with the two games, and the record of Mario Bros.; at the end the
 * short functions of the logos. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "menu/file_select.h"
#include "menu/logos.h"
#include "menu/options_menu.h"
#include "menu/title_screen.h"
#include "minigame/tile_ring.h"
#include "struct/file_select.h"
#include "struct/io_shadow.h"
#include "struct/menu_sound.h"
#include "struct/obj_list_head.h"
#include "struct/reset_info.h"
#include "struct/save_file.h"
#include "struct/songs.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/title_screen.h"
#include "struct/unpack_job.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/mario_bros_link.h"
#include "system/ram_routines.h"
#include "system/save.h"
#include "system/session.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/unpack.h"

extern const u8 gTitleScrollGroupEnds[]; /* last scanline of each scroll group */

/* The clouds behind the title: groups of scanlines, each with its own speed. An HBlank DMA writes lineHofs to
 * the scroll register of BG1. */
struct TitleScroll
{
    s32 groupPos[5]; /* 24.8 */
    u16 lineHofs[160];
};

extern struct TitleScroll *gTitleScroll;

extern u8 gTitleClass[];
extern u8 gHeapTagTitleScroll[];
extern u8 gTitleSkyCopyright[];
extern u8 gTitleLogoTiles[];
extern u8 gTitleCopyrightMap[];
extern u8 gTitleSkyMap[];
extern u8 gTitleLogoMap[];
extern u8 gTitlePromptSprites[];
extern u8 gTitleSprites[];
extern u8 gTitlePaletteGbPlayer[];
extern u8 gTitlePalette[];

#define TITLE_X       121
#define TITLE_Y       80
#define ENTRY_X       180
#define ENTRY_Y(row)  (100 + (row) * 20)
#define CURSOR_Y(row) (92 + (row) * 20)
#define HERO_FLOOR_Y  140
#define HERO_MENU_X   64

/* ==========================================================================
 * Intro and menu
 * ========================================================================== */

/* title_destroy, inlined where the title screen ends. */
static inline void title_tear_down(struct TitleScreen *title, u32 flags)
{
    title->task.vtable = gTitleClass;
    DmaStop(0);
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);

    if (title->record != NULL)
        task_remove(&title->record->task, 3);

    heap_delete(gTitleScroll);
    sprites_free();
    BG_PALETTE(0)[0] = RGB_WHITE;
    gSys.bgPalDirty |= 1;
    REG_BUF_DISPCNT = 0;
    gSys.keys[0].interval = 2;
    frame_update();
    task_remove(&title->task, flags);
}

static inline void bg2_reset(void)
{
    REG_BUF_BG2HOFS = 0;
    REG_BUF_BG2VOFS = 0;
    REG_BUF_BG2PA = FIXED(1);
    REG_BUF_BG2PB = 0;
    REG_BUF_BG2PC = 0;
    REG_BUF_BG2PD = FIXED(1);
    REG_BUF_BG2X = 0;
    REG_BUF_BG2Y = 0;
}

static inline void title_show_whole(struct TitleScreen *title)
{
    sprite_set_anim(title->sprites[TITLE_ZOOM1], 0, 0, NULL, 0);
    title->sprites[TITLE_ZOOM1]->x = TITLE_X;
    title->sprites[TITLE_ZOOM1]->y = TITLE_Y;
    title->sprites[TITLE_ZOOM1]->scaleX = FIXED(1);
    title->sprites[TITLE_ZOOM1]->scaleY = FIXED(1);
    title->sprites[TITLE_ZOOM1]->priority.prio0 = 0;
    title->sprites[TITLE_ZOOM1]->priority.prio1 = 0;
    title->sprites[TITLE_ZOOM1]->depth = 2;
    sprite_turn_on(title->sprites[TITLE_ZOOM1]);
}

static inline void title_window_open(void)
{
    gBgRequestPtr->win0On = 1;
    gBgRequestPtr->win0Right = SCREEN_WIDTH;
    gBgRequestPtr->win0Left = 0;
    gBgRequestPtr->win0Bottom = SCREEN_HEIGHT;
    gBgRequestPtr->win0Top = 144;

    gBgRequestPtr->in0Bg0 = 1;
    gBgRequestPtr->in0Bg1 = 1;
    gBgRequestPtr->in0Bg2 = 1;
    gBgRequestPtr->in0Bg3 = 1;
    gBgRequestPtr->in0Obj = 0;
    gBgRequestPtr->in0Eff = 1;

    gBgRequestPtr->outBg0 = 1;
    gBgRequestPtr->outBg1 = 1;
    gBgRequestPtr->outBg2 = 1;
    gBgRequestPtr->outBg3 = 1;
    gBgRequestPtr->outObj = 1;
    gBgRequestPtr->outEff = 1;
}

#define WOBBLE_STEPS 17
#define ZOOM_SMALL   0x33

#define TITLE_ZOOM_STEP(zoom) \
    (zoom).t -= 98;           \
    (zoom).y -= (zoom).t;     \
    (zoom).scaleX += 5;       \
    (zoom).scaleY = (zoom).scaleX

#define TITLE_WOBBLE_STEP(zoom, table)       \
    (zoom).scaleX = table[(zoom).t * 2];     \
    (zoom).scaleY = table[(zoom).t * 2 + 1]; \
    if ((u16)++(zoom).t == WOBBLE_STEPS)

/* Starts the title screen (mode: TITLE_WITH_INTRO or TITLE_AT_ENTRY). */
struct TitleScreen *title_init(struct TitleScreen *title, u32 prio, const u8 *tag, u32 mode)
{
    struct ScoreRecord *record;
    void *block;
    u16 *first;
    u16 *tbl;
    u32 code;
    u32 i;
    u8 *palette;

    task_insert(&title->task, prio, tag);
    title->task.vtable = gTitleClass;
    BG_PALETTE(0)[0] = RGB_WHITE;
    gSys.bgPalDirty = 1;
    REG_BUF_DISPCNT = 0;
    frame_update();
    gSys.keys[0].interval = 8;

    record = save_record_get();
    gResetInfo.score = record->score;
    gResetInfo.phase = record->phase;
    gResetInfo.bootMode = BOOT_NORMAL;
    gResetInfo.easySleep = gSaveFile->opts.easySleep;
    gResetInfo.autoSleep = gSaveFile->opts.autoSleep;
    gResetInfo.lang = gSaveFile->opts.lang;
    gResetInfo.gbPlayer = gSys.gbPlayer;

    gTitleScroll = NEW(heap_new(sizeof(struct TitleScroll), 0, gHeapTagTitleScroll, 1));
    title->record = NEW(title_record_init(heap_new(sizeof(struct TitleRecord), 0, gHeapTagTitleRecord, 0), 8,
                                          gHeapTagTitleRecord, gResetInfo.score, gResetInfo.phase));
    title->record->task.parent = &title->task;

    title->cursor = mode != TITLE_WITH_INTRO ? mode - 1 : TITLE_MENU_PLAY;
    title->iconAnim = TITLE_ICON_COMES;
    title->timer = FADE_FRAMES;
    title->skipping = 0;
    title->canSkip = 1;
    title->parts[TITLE_PART_HERO] = TITLE_HERO_FALLS;

    for (i = 1; i < TITLE_PARTS; i++)
        title->parts[i] = TITLE_PART_RESTS;

    gUnpackTask = NULL;
    block = heap_new_array(2 * BG_CHAR_SIZE, 1, gHeapTagTitleUnpack, 0);
    gRamDecompressRoutine(gTitleSkyCopyright, block);
    CpuFastCopy(block, BG_TILES(0, 0), read_packed_length(gTitleSkyCopyright));
    gRamDecompressRoutine(gTitleLogoTiles, block);
    CpuFastCopy(block, BG_TILES(1, 0), read_packed_length(gTitleLogoTiles));
    CpuFastCopy(gTitleCopyrightMap, BG_MAP(24), SCREEN_MAP_SIZE);
    CpuFastCopy(gTitleSkyMap, BG_MAP(26), 2 * BG_MAP_SIZE);
    CpuFastCopy(gTitleLogoMap, BG_MAP(25), 39 * 32);
    heap_delete(block);

    sprites_init(0, 0, 0, 0);
    first = (u16 *)gTitlePromptSprites;
    code = first[gSys.lang];
    tbl = (u16 *)gTitleSprites;

    title->sprites[TITLE_PROMPT] = sprite_new(0, code, tbl[1], -1, -1, -1, -1);
    sprite_set_anim(title->sprites[TITLE_PROMPT], 0, -1, NULL, 0);

    for (i = TITLE_CURSOR; i <= TITLE_ZOOM1; i++)
    {
        *(title->sprites + i) = sprite_new(0, tbl[i * 2], tbl[i * 2 + 1], -1, -1, -1, -1);
        sprite_set_anim(*(title->sprites + i), 0, -1, NULL, 0);
    }

    if (mode == TITLE_WITH_INTRO)
    {
        title->heroX = PIXELS(SCREEN_WIDTH / 2);
        title->heroY = 0;
        title->heroSpeedY = FIXED(2);

        sprite_set_anim(title->sprites[TITLE_HERO], TITLE_ANIM_HERO_FALL, 0, NULL, 0);
        title->sprites[TITLE_HERO]->x = SCREEN_WIDTH / 2;
        title->sprites[TITLE_HERO]->y = 0;
        title->sprites[TITLE_HERO]->priority.prio0 = 0;
        title->sprites[TITLE_HERO]->priority.prio1 = 1;
        title->sprites[TITLE_HERO]->depth = 2;
        sprite_turn_on(title->sprites[TITLE_HERO]);
    }
    else
    {
        title_show_menu(title, mode);
    }

    gUnpackTask = unpack_queue_run;
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BUF_BLDY = FADE_FRAMES;

    REG_BUF_BG0CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(24);
    REG_BUF_BG1CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(26) | BGCNT_TXT512x256;
    REG_BUF_BG2CNT =
        BGCNT_PRIORITY(0) | BGCNT_CHARBASE(1) | BGCNT_256COLOR | BGCNT_SCREENBASE(25) | BGCNT_TXT512x256;
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 0;
    REG_BUF_BG1HOFS = 0;
    REG_BUF_BG1VOFS = 0;

    if (gSys.gbPlayer == 0)
        palette = gTitlePalette;
    else
        palette = gTitlePaletteGbPlayer;

    CpuFastCopy(palette, BG_PALETTE(0), 14 * PALETTE_SIZE);
    BG_PALETTE(0)[0] = RGB_WHITE;
    gSys.bgPalDirty = ALL_PALETTES;
    gSys.objPalDirty = ALL_PALETTES;
    set_irq_callback(IRQ_SLOT_VBLANK, title_irq_vblank);
    music_play(0, SONG_TITLE, -1);

    if (mode == TITLE_WITH_INTRO)
    {
        title->fadeNext = 0;
        REG_BUF_DISPCNT |= DISPCNT_MODE_1 | DISPCNT_OBJ_1D_MAP | DISPCNT_BG1_ON | DISPCNT_OBJ_ON;
    }
    else
    {
        title->fadeNext = 2;
        REG_BUF_DISPCNT |= DISPCNT_MODE_1 | DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON |
                           DISPCNT_BG2_ON | DISPCNT_OBJ_ON;
    }

    return title;
}

/* Puts everything where the intro would have left it, for one who skips it. */
void title_end_intro(struct TitleScreen *title)
{
    sprite_turn_off(title->sprites[TITLE_ZOOM2]);
    title_show_whole(title);

    sprite_set_anim(title->sprites[TITLE_HERO], TITLE_ANIM_HERO_STAND, 0, NULL, 0);
    title->sprites[TITLE_HERO]->x = SCREEN_WIDTH / 2;
    title->sprites[TITLE_HERO]->y = HERO_FLOOR_Y;
    title->sprites[TITLE_HERO]->priority.prio0 = 0;
    title->sprites[TITLE_HERO]->priority.prio1 = 1;
    title->sprites[TITLE_HERO]->depth = 2;
    title->sprites[TITLE_HERO]->flags.hold = 1;
    sprite_turn_on(title->sprites[TITLE_HERO]);
    title->heroX = PIXELS(SCREEN_WIDTH / 2);
    title->heroY = PIXELS(HERO_FLOOR_Y);
    title->canSkip = 0;

    bg2_reset();
    REG_BUF_BG0CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(24);
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 0;
    REG_BUF_DISPCNT |= DISPCNT_BG0_ON;
    title->zooms[0].y = 0;
    title->zooms[0].scaleX = FIXED(1);
    title->zooms[0].scaleY = FIXED(1);
    title->parts[TITLE_PART_HERO] = TITLE_PART_RESTS;
}

extern const u8 gTitleEntryAnims[];

/* Shows the menu at once, with the cursor on `entry` (TITLE_AT_ENTRY), when one comes back to the title. */
void title_show_menu(struct TitleScreen *title, u32 entry)
{
    u8 i;
    s32 j;
    s32 y;
    const u8 *table;
    u8 *lang;

    sprite_turn_off(title->sprites[TITLE_ZOOM2]);
    sprite_turn_off(title->sprites[TITLE_PROMPT]);
    i = 2;

    j = 0;
    table = gTitleEntryAnims;
    lang = &gSysLang;
    for (y = ENTRY_Y(0); y < SCREEN_HEIGHT; i++, j++, y += 20)
    {
        sprite_set_anim(title->sprites[i], table[(*lang * 3) + j], 0, NULL, 0);
        title->sprites[i]->x = ENTRY_X;
        title->sprites[i]->y = y;
        sprite_turn_on(title->sprites[i]);
    }

    sprite_set_anim(title->sprites[TITLE_CURSOR], TITLE_ANIM_CURSOR_RESTS, 0, NULL, 0);
    title->sprites[TITLE_CURSOR]->x = 112;
    title->sprites[TITLE_CURSOR]->y = CURSOR_Y(title->cursor);
    sprite_turn_on(title->sprites[TITLE_CURSOR]);
    title_show_whole(title);

    sprite_set_anim(title->sprites[TITLE_HERO], TITLE_ANIM_HERO_HOLD, 0, NULL, 0);
    title->sprites[TITLE_HERO]->x = HERO_MENU_X;
    title->sprites[TITLE_HERO]->y = HERO_FLOOR_Y;
    title->sprites[TITLE_HERO]->priority.prio0 = 0;
    title->sprites[TITLE_HERO]->priority.prio1 = 1;
    title->sprites[TITLE_HERO]->depth = 2;
    sprite_turn_on(title->sprites[TITLE_HERO]);

    sprite_set_anim(title->sprites[TITLE_ICON], TITLE_ICON_ANIM(entry - 1, TITLE_ICON_STAYS), 0, NULL, 0);
    title->sprites[TITLE_ICON]->x = HERO_MENU_X;
    title->sprites[TITLE_ICON]->y = HERO_FLOOR_Y;
    title->sprites[TITLE_ICON]->priority.prio0 = 1;
    title->sprites[TITLE_ICON]->depth = 1;
    sprite_turn_on(title->sprites[TITLE_ICON]);
    title->iconAnim = TITLE_ICON_STAYS;

    title_window_open();
    bg2_reset();
    title->zooms[0].y = 0;
    title->zooms[0].scaleX = FIXED(1);
    title->zooms[0].scaleY = FIXED(1);
    sio_start_multi();
}

/* VBlank callback: moves the clouds, fills in the scroll position of every scanline, and starts the DMA. */
void title_irq_vblank(void)
{
    struct TitleScroll *scroll = gTitleScroll;
    u16 *line;
    s32 group;
    u8 lineNo;
    vu32 *dma;

    scroll->groupPos[0] -= 64;
    scroll->groupPos[1] -= 128;
    scroll->groupPos[2] -= 64;
    scroll->groupPos[3] -= 32;

    lineNo = 0;
    line = scroll->lineHofs;
    for (group = 0; group < 5; group++)
    {
        u16 hofs = gTitleScroll->groupPos[group] / 256;
        u32 lastLine = gTitleScrollGroupEnds[group];

        while (lineNo <= lastLine)
        {
            *line = hofs;
            lineNo++;
            line++;
        }
    }

    REG_BG1HOFS = gTitleScroll->lineHofs[0];
    dma = (vu32 *)REG_ADDR_DMA0SAD;
    REG_DMA0CNT_H = 0;
    dma[0] = (u32)&gTitleScroll->lineHofs[1];
    dma[1] = (u32)&REG_BG1HOFS;
    dma[2] = DMA_EACH_HBLANK(DMA_DEST_FIXED, 1);
}

/* Not const: with it the state would be compared before it is stored. */
extern u8 gTitleFadeInNext[];
extern const s16 gTitleLogoWobble[];
extern const s16 gTitleZoom1Wobble[];
extern const s16 gTitleZoom2Wobble[];
extern const u8 gHeapTagFileSelect[];

/* Runs the title screen: the intro where the parts of the title fly in, "press start", the menu, and what
 * was chosen. */
void title_update(struct TitleScreen *title)
{
    sprites_step_anims();

    switch (title->task.state)
    {
    case TITLE_FADE_IN:

        title->timer--;
        REG_BUF_BLDY = title->timer;

        if (title->timer == 0)
        {
            title->task.state = gTitleFadeInNext[title->fadeNext];
            if (title->task.state == TITLE_WAIT)
                title->timer = 60;
        }
        break;

    case TITLE_INTRO:
    {
        s32 i;

        for (i = 0; i < TITLE_PARTS; i++)
        {
            if (title->parts[i] < 0)
                continue;

            switch (i)
            {
            case TITLE_PART_HERO:
                switch (title->parts[TITLE_PART_HERO])
                {
                case TITLE_HERO_FALLS:
                    title->heroY += title->heroSpeedY;
                    title->heroSpeedY += 32;

                    if (title->heroY >= PIXELS(HERO_FLOOR_Y))
                    {
                        title->heroY = PIXELS(HERO_FLOOR_Y);
                        sprite_set_anim(title->sprites[TITLE_HERO], TITLE_ANIM_HERO_LAND, 0, NULL, 0);
                        title->sprites[TITLE_HERO]->flags.mode = ANIM_HOLD_LAST;
                        title->parts[TITLE_PART_HERO] = TITLE_HERO_LANDS;
                    }
                    break;

                case TITLE_HERO_LANDS:
                    if (title->sprites[TITLE_HERO]->flags.animDone)
                    {
                        sprite_set_anim(title->sprites[TITLE_HERO], TITLE_ANIM_HERO_STAND, 0, NULL, 0);
                        title->sprites[TITLE_HERO]->flags.mode = ANIM_HOLD_LAST;
                        title->parts[TITLE_PART_HERO] = TITLE_HERO_LANDS_2;
                    }
                    break;

                case TITLE_HERO_LANDS_2:
                    if (title->sprites[TITLE_HERO]->flags.animDone)
                    {
                        sprite_set_anim(title->sprites[TITLE_HERO], TITLE_ANIM_HERO_SWING, 0, NULL, 0);
                        title->sprites[TITLE_HERO]->flags.mode = ANIM_HOLD_LAST;
                        title->parts[TITLE_PART_HERO] = TITLE_HERO_LANDS_3;
                    }
                    break;

                case TITLE_HERO_LANDS_3:
                    if (title->sprites[TITLE_HERO]->flags.animDone)
                    {
                        sprite_set_anim(title->sprites[TITLE_HERO], TITLE_ANIM_HERO_HOLD, 0, NULL, 0);

                        REG_BUF_DISPCNT |= DISPCNT_BG2_ON;
                        title->zooms[0].t = FIXED(10);
                        title->zooms[0].y = PIXELS(145);
                        title->zooms[0].scaleX = ZOOM_SMALL;
                        title->zooms[0].scaleY = ZOOM_SMALL;

                        title->affSrc.texX = PIXELS(120);
                        title->affSrc.texY = PIXELS(64);
                        title->affSrc.scrX = 120;
                        title->affSrc.scrY = 64;
                        title->affSrc.sx = FIXED(1);
                        title->affSrc.sy = FIXED(1);
                        title->affSrc.alpha = 0;
                        title->parts[TITLE_PART_HERO] = TITLE_HERO_THROWS;
                        title->parts[TITLE_PART_LOGO] = 0;
                        title->frame = 0;
                    }
                    break;

                case TITLE_HERO_THROWS:
                    if (title->frame < U16_MAX)
                    {
                        switch (title->frame)
                        {
                        case 32:
                            title->zooms[1].t = 2470;
                            title->zooms[1].y = PIXELS(146);
                            title->zooms[1].scaleX = ZOOM_SMALL;
                            title->zooms[1].scaleY = ZOOM_SMALL;

                            sprite_set_anim(title->sprites[TITLE_ZOOM1], 0, 0, NULL, 0);
                            title->sprites[TITLE_ZOOM1]->x = TITLE_X;
                            title->sprites[TITLE_ZOOM1]->y = 146;
                            title->sprites[TITLE_ZOOM1]->scaleX = ZOOM_SMALL;
                            title->sprites[TITLE_ZOOM1]->scaleY = ZOOM_SMALL;
                            title->sprites[TITLE_ZOOM1]->priority.prio0 = 1;
                            title->sprites[TITLE_ZOOM1]->priority.prio1 = 1;
                            title->sprites[TITLE_ZOOM1]->depth = 0;
                            sprite_turn_on(title->sprites[TITLE_ZOOM1]);
                            title->parts[TITLE_PART_ZOOM1] = 0;
                            break;

                        case 64:
                            title->zooms[2].t = 1945;
                            title->zooms[2].y = PIXELS(143);
                            title->zooms[2].scaleX = ZOOM_SMALL;
                            title->zooms[2].scaleY = ZOOM_SMALL;

                            sprite_set_anim(title->sprites[TITLE_ZOOM2], 0, 0, NULL, 0);
                            title->sprites[TITLE_ZOOM2]->x = 118;
                            title->sprites[TITLE_ZOOM2]->y = 143;
                            title->sprites[TITLE_ZOOM2]->scaleX = ZOOM_SMALL;
                            title->sprites[TITLE_ZOOM2]->scaleY = ZOOM_SMALL;
                            title->sprites[TITLE_ZOOM2]->priority.prio0 = 1;
                            title->sprites[TITLE_ZOOM2]->priority.prio1 = 1;
                            title->sprites[TITLE_ZOOM2]->depth = 0;
                            sprite_turn_on(title->sprites[TITLE_ZOOM2]);
                            title->parts[TITLE_PART_ZOOM2] = 0;
                            break;
                        }

                        title->frame++;
                    }
                    break;

                case TITLE_HERO_ENDS:
                    if (title->sprites[TITLE_HERO]->flags.animDone)
                    {
                        sprite_set_anim(title->sprites[TITLE_HERO], TITLE_ANIM_HERO_STAND, 0, NULL, 0);
                        title->sprites[TITLE_HERO]->flags.hold = 1;
                        sprite_turn_off(title->sprites[TITLE_ZOOM2]);
                        title->parts[TITLE_PART_HERO] = TITLE_PART_RESTS;

                        REG_BUF_BG0CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(24);
                        REG_BUF_BG0HOFS = 0;
                        REG_BUF_BG0VOFS = 0;
                        REG_BUF_DISPCNT |= DISPCNT_BG0_ON;

                        if (!title->skipping)
                        {
                            title->timer = 60;
                            title->task.state = TITLE_WAIT;
                        }
                    }
                    break;
                }

                title->sprites[TITLE_HERO]->x = title->heroX / 256;
                title->sprites[TITLE_HERO]->y = title->heroY / 256;
                break;

            case TITLE_PART_LOGO:
                switch (title->parts[TITLE_PART_LOGO])
                {
                case 0:
                    TITLE_ZOOM_STEP(title->zooms[0]);
                    if (title->zooms[0].scaleX >= FIXED(1))
                    {
                        REG_BUF_BG2CNT = BGCNT_PRIORITY(1) | BGCNT_CHARBASE(1) | BGCNT_256COLOR |
                                         BGCNT_SCREENBASE(25) | BGCNT_TXT512x256;
                        title->zooms[0].scaleX = FIXED(1);
                        title->parts[TITLE_PART_LOGO] = 1;
                        title->zooms[0].t = 0;
                    }
                    break;

                case 1:
                    TITLE_WOBBLE_STEP(title->zooms[0], gTitleLogoWobble)
                    title->parts[TITLE_PART_LOGO] = TITLE_PART_RESTS;
                    break;
                }

                title->affSrc.sx = DIV(FIXED(1) * 256, title->zooms[0].scaleX);
                title->affSrc.sy = DIV(FIXED(1) * 256, title->zooms[0].scaleY);
                title->affSrc.scrY = TO_PIXELS(title->zooms[0].y);
                bg_affine_set(&title->affSrc, &title->affDst, 1);

                REG_BUF_BG2PA = title->affDst.pa;
                REG_BUF_BG2PB = title->affDst.pb;
                REG_BUF_BG2PC = title->affDst.pc;
                REG_BUF_BG2PD = title->affDst.pd;
                REG_BUF_BG2X = title->affDst.dx;
                REG_BUF_BG2Y = title->affDst.dy;
                break;

            case TITLE_PART_ZOOM1:
                switch (title->parts[TITLE_PART_ZOOM1])
                {
                case 0:
                    TITLE_ZOOM_STEP(title->zooms[1]);
                    if (title->zooms[1].scaleX >= FIXED(1))
                    {
                        title->zooms[1].scaleX = FIXED(1);
                        title->parts[TITLE_PART_ZOOM1] = 1;
                        title->zooms[1].t = 0;
                    }
                    break;

                case 1:
                    TITLE_WOBBLE_STEP(title->zooms[1], gTitleZoom1Wobble)
                    title->parts[TITLE_PART_ZOOM1] = TITLE_PART_RESTS;
                    break;
                }

                title->sprites[TITLE_ZOOM1]->y = TO_PIXELS(title->zooms[1].y);
                title->sprites[TITLE_ZOOM1]->scaleX = title->zooms[1].scaleX;
                title->sprites[TITLE_ZOOM1]->scaleY = title->zooms[1].scaleY;
                break;

            case TITLE_PART_ZOOM2:
                switch (title->parts[TITLE_PART_ZOOM2])
                {
                case 0:
                    title->zooms[2].t -= 98;
                    if (title->zooms[2].t < 0)
                    {
                        struct Sprite *sprite = title->sprites[TITLE_ZOOM2];

                        sprite->priority.prio1 = 0;
                        sprite->priority.prio0 = 0;
                    }

                    title->zooms[2].y -= title->zooms[2].t;
                    title->zooms[2].scaleX += 5;
                    title->zooms[2].scaleY = title->zooms[2].scaleX;

                    if (title->zooms[2].scaleX >= FIXED(1))
                    {
                        title->zooms[2].scaleX = FIXED(1);
                        title->parts[TITLE_PART_ZOOM2] = 1;
                        title->zooms[2].t = 0;
                    }
                    break;

                case 1:
                    TITLE_WOBBLE_STEP(title->zooms[2], gTitleZoom2Wobble)
                    {
                        sprite_set_anim(title->sprites[TITLE_HERO], TITLE_ANIM_HERO_BACK, 0, NULL, 0);
                        title->parts[TITLE_PART_HERO] = TITLE_HERO_ENDS;
                        title->canSkip = 0;
                        title->parts[TITLE_PART_ZOOM2] = TITLE_PART_RESTS;
                    }
                    break;
                }

                title->sprites[TITLE_ZOOM2]->y = TO_PIXELS(title->zooms[2].y);
                title->sprites[TITLE_ZOOM2]->scaleX = title->zooms[2].scaleX;
                title->sprites[TITLE_ZOOM2]->scaleY = title->zooms[2].scaleY;
                break;
            }
        }

        if (!title->skipping)
        {
            if (title->canSkip &&
                (gSys.keys[0].pressed & (A_BUTTON | B_BUTTON | SELECT_BUTTON | START_BUTTON)))
            {
                title->skipping = 1;
                title->timer = FADE_FRAMES;
            }
        }
        else
        {
            s32 t;

            title->timer--;
            REG_BUF_BLDY = FADE_FRAMES - title->timer;

            if (title->timer == 0)
            {
                title->task.state = TITLE_FADE_IN;
                title->fadeNext = 1;
                title->timer = FADE_FRAMES;
                title_end_intro(title);
                REG_BUF_DISPCNT |= DISPCNT_MODE_1 | DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON |
                                   DISPCNT_BG2_ON | DISPCNT_OBJ_ON;
            }
        }
        break;
    }

    case TITLE_WAIT:
        if (--title->timer == 0)
        {
            title->promptY = PIXELS(120);

            sprite_set_anim(title->sprites[TITLE_PROMPT], 0, 0, NULL, 0);
            title->sprites[TITLE_PROMPT]->x = SCREEN_WIDTH / 2;
            title->sprites[TITLE_PROMPT]->y = 120;
            title->sprites[TITLE_PROMPT]->priority.prio0 = 0;
            title->sprites[TITLE_PROMPT]->priority.prio1 = 0;
            title->sprites[TITLE_PROMPT]->depth = 0;
            sprite_turn_on(title->sprites[TITLE_PROMPT]);

            title->task.state = TITLE_PRESS_START;
        }
        break;

    case TITLE_PRESS_START:
        if (gSys.keys[0].pressed & (A_BUTTON | START_BUTTON))
        {
            title->promptSpeed = 0;
            title->parts[TITLE_PART_PROMPT] = TITLE_PROMPT_FALLS;
            title->heroSpeedX = 0;
            title->parts[TITLE_PART_HERO] = TITLE_HERO_LEAVES;
            play_sound(SE_MENU_CONFIRM, -1);

            title->task.state = TITLE_OPEN_MENU;
        }
        break;

    case TITLE_OPEN_MENU:
    {
        s32 i;

        for (i = 0; i < TITLE_PARTS; i++)
        {
            if (title->parts[i] < 0)
                continue;

            switch (i)
            {
            case TITLE_PART_HERO:
                switch (title->parts[TITLE_PART_HERO])
                {
                case TITLE_HERO_LEAVES:
                    title->heroSpeedX -= 102;
                    title->heroX += title->heroSpeedX;
                    if (title->heroX <= PIXELS(32))
                    {
                        title->heroX = PIXELS(HERO_MENU_X);

                        sprite_set_anim(title->sprites[TITLE_HERO], TITLE_ANIM_HERO_THROW_CURSOR, 0, NULL, 0);
                        title->frame = 0;
                        title->parts[TITLE_PART_HERO] = TITLE_HERO_THROWS_CURSOR;
                    }
                    break;

                case TITLE_HERO_THROWS_CURSOR:
                    if (title->sprites[TITLE_HERO]->flags.animDone)
                    {
                        sprite_set_anim(title->sprites[TITLE_HERO], TITLE_ANIM_HERO_HOLD, 0, NULL, 0);
                        title->parts[TITLE_PART_HERO] = TITLE_PART_RESTS;
                    }

                    if (title->frame < U16_MAX)
                    {
                        if (title->frame == 15)
                        {
                            title->cursorX = PIXELS(HERO_MENU_X);

                            title->cursorY = PIXELS(130);
                            title->cursorSpeedX = FIXED(1.5);
                            title->cursorSpeedY = FIXED(6);
                            sprite_set_anim(title->sprites[TITLE_CURSOR], TITLE_ANIM_CURSOR_THROWN, 0, NULL,
                                            0);

                            title->sprites[TITLE_CURSOR]->x = HERO_MENU_X;
                            title->sprites[TITLE_CURSOR]->y = 130;
                            title->sprites[TITLE_CURSOR]->priority.prio0 = 0;
                            title->sprites[TITLE_CURSOR]->priority.prio1 = 0;
                            title->sprites[TITLE_CURSOR]->depth = 0;
                            sprite_turn_on(title->sprites[TITLE_CURSOR]);
                            title->parts[TITLE_PART_CURSOR] = 0;
                        }

                        title->frame++;
                    }
                    break;
                }

                title->sprites[TITLE_HERO]->x = title->heroX / 256;
                title->sprites[TITLE_HERO]->y = title->heroY / 256;
                break;

            case TITLE_PART_PROMPT:
                if (title->parts[TITLE_PART_PROMPT] == TITLE_PROMPT_FALLS)
                {
                    title->promptSpeed -= 98;
                    title->promptY -= title->promptSpeed;
                    if (title->promptY >= PIXELS(176))
                    {
                        sprite_turn_off(title->sprites[TITLE_PROMPT]);
                        title->parts[TITLE_PART_PROMPT] = TITLE_PART_RESTS;
                    }
                }

                title->sprites[TITLE_PROMPT]->y = title->promptY / 256;
                break;

            case TITLE_PART_CURSOR:
                switch (title->parts[TITLE_PART_CURSOR])
                {
                case TITLE_CURSOR_FLIES:
                    title->cursorSpeedY -= 98;
                    title->cursorY -= title->cursorSpeedY;
                    title->cursorX += title->cursorSpeedX;

                    if (title->cursorSpeedY < 0 && title->cursorY >= PIXELS(HERO_FLOOR_Y))
                    {
                        title->cursorY = PIXELS(HERO_FLOOR_Y);
                        title->row = 2;
                        title->parts[TITLE_PART_CURSOR] = TITLE_CURSOR_CLIMBS;
                    }
                    break;

                case TITLE_CURSOR_CLIMBS:
                    if (TO_PIXELS(title->cursorY) <= CURSOR_Y(title->row))
                    {
                        sprite_set_anim(title->sprites[TITLE_ENTRIES + title->row],
                                        gTitleEntryAnims[gSys.lang * 3 + title->row], 0, NULL, 0);
                        title->sprites[TITLE_ENTRIES + title->row]->x = ENTRY_X;
                        title->sprites[TITLE_ENTRIES + title->row]->y = ENTRY_Y(title->row);

                        sprite_turn_on(title->sprites[TITLE_ENTRIES + title->row]);
                        if (title->row == 0)
                        {
                            sprite_set_anim(title->sprites[TITLE_CURSOR], TITLE_ANIM_CURSOR_ARRIVES, 0, NULL,
                                            0);
                            title->parts[TITLE_PART_CURSOR] = TITLE_CURSOR_AT_ENTRY;
                        }
                        else
                        {
                            title->row--;
                        }
                    }

                    if (title->parts[TITLE_PART_CURSOR] == TITLE_CURSOR_CLIMBS)
                        title->cursorY -= FIXED(6);
                    break;

                case 2:
                    if (title->sprites[TITLE_CURSOR]->flags.animDone)
                    {
                        sprite_set_anim(title->sprites[TITLE_CURSOR], TITLE_ANIM_CURSOR_RESTS, 0, NULL, 0);

                        sprite_set_anim(title->sprites[TITLE_ICON], 0, 0, NULL, 0);
                        title->sprites[TITLE_ICON]->x = HERO_MENU_X;
                        title->sprites[TITLE_ICON]->y = HERO_FLOOR_Y;
                        title->sprites[TITLE_ICON]->priority.prio0 = 1;
                        title->sprites[TITLE_ICON]->depth = 1;
                        sprite_turn_on(title->sprites[TITLE_ICON]);
                        title->iconAnim = TITLE_ICON_COMES;

                        title_window_open();
                        sio_start_multi();

                        title->task.state = TITLE_MENU;
                    }
                    break;
                }

                title->sprites[TITLE_CURSOR]->x = TO_PIXELS(title->cursorX);
                title->sprites[TITLE_CURSOR]->y = TO_PIXELS(title->cursorY);
                break;
            }
        }
        break;
    }

    case TITLE_MENU:
        if (gSys.keys[0].pressed & (A_BUTTON | START_BUTTON))
        {
            REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
            REG_BUF_BLDY = 0;
            title->timer = FADE_FRAMES;
            play_sound(SE_MENU_CONFIRM, -1);
            music_set_volume(0, 0, 16);

            title->task.state = TITLE_LEAVE;
        }
        else
        {
            s8 prev = title->cursor;

            if (gSys.keys[0].fired & DPAD_UP)
            {
                if (--title->cursor < 0)
                    title->cursor = TITLE_MENU_OPTIONS;
                play_sound(SE_MENU_MOVE, -1);
            }
            else if (gSys.keys[0].fired & DPAD_DOWN)
            {
                if (++title->cursor > TITLE_MENU_OPTIONS)
                    title->cursor = TITLE_MENU_PLAY;
                play_sound(SE_MENU_MOVE, -1);
            }

            if (title->cursor != prev)
            {
                if (title->iconAnim != TITLE_ICON_GOES)
                {
                    sprite_set_anim(title->sprites[TITLE_ICON], TITLE_ICON_ANIM(prev, TITLE_ICON_GOES), 0,
                                    NULL, 0);
                }

                title->iconAnim = TITLE_ICON_GOES;
                title->sprites[TITLE_CURSOR]->y = CURSOR_Y(title->cursor);
            }
        }
        break;

    case TITLE_LEAVE:

        title->timer--;
        REG_BUF_BLDY = FADE_FRAMES - title->timer;
        if (title->timer != 0)
            break;

        if (title != NULL)
            title_tear_down(title, 3);

        /* BUG: read after the screen was freed */
        switch (title->cursor)
        {
        case TITLE_MENU_PLAY:
            sio_stop();
            session_alloc(0);
            REG_BUF_BLDCNT = 0;
            file_select_create(heap_new(sizeof(struct FileSelect), 0, gHeapTagFileSelect, 0), 8,
                               gHeapTagFileSelect, FADE_WHITE);
            break;

        case TITLE_MENU_MARIO_BROS:
            gResetInfo.bootMode = BOOT_MARIO_BROS;
            REG_BUF_BLDCNT = 0;
            soft_reset(RESET_SOUND_REGS);
            break;

        case TITLE_MENU_OPTIONS:
            sio_stop();
            options_menu_create(heap_new(sizeof(struct OptionsMenu), 0, gHeapTagOptionsMenu, 0), 8,
                                gHeapTagOptionsMenu, 0);
            break;
        }

        return;
    }

    switch (title->iconAnim)
    {
    case TITLE_ICON_COMES:
        if (title->sprites[TITLE_ICON]->flags.animDone)
        {
            sprite_set_anim(title->sprites[TITLE_ICON], TITLE_ICON_ANIM(title->cursor, TITLE_ICON_STAYS), 0,
                            NULL, 0);
            title->iconAnim = TITLE_ICON_STAYS;
        }
        break;

    case TITLE_ICON_GOES:
        if (title->sprites[TITLE_ICON]->flags.animDone)
        {
            sprite_set_anim(title->sprites[TITLE_ICON], TITLE_ICON_ANIM(title->cursor, TITLE_ICON_COMES), 0,
                            NULL, 0);
            title->iconAnim = TITLE_ICON_COMES;
        }
        break;
    }
}

/* ==========================================================================
 * The record of Mario Bros.
 * ========================================================================== */

extern const s16 gTitleScoreY[];
extern const s16 gTitlePhaseY[];
extern u8 gTitleRecordClass[];

/* Draws the title's sprites, and the record on the picture of Mario Bros. while the cursor is on it. */
void title_record_update(struct TitleRecord *record)
{
    struct TitleScreen *title = (struct TitleScreen *)record->task.parent;
    u16 *oam;
    struct ObjListHead *lists;
    struct OamNode *node;
    s32 i;
    s32 j;
    s16 top;
    s16 bottom;

    sprites_draw();
    oam = gSys.oamCur;
    lists = &gObjLists;

    if (title->sprites[TITLE_ICON]->anim >= 3 && title->sprites[TITLE_ICON]->anim <= 5)
    {
        node = lists->oamCur;
        top = gTitleScoreY[title->sprites[TITLE_ICON]->cell - 10];
        for (i = 0; i < 6; i++)
        {
            node->attr0 = top - 34;
            node->attr1 = 43 + i * 7;
            node->attr2 = (record->score[i] + 44) | OAM_PALETTE(2) | OAM_PRIORITY(1);
            node->attr3 = 0;
            node->key = OAM_KEY_PRIORITY(1);
            node = node->next;
        }

        bottom = gTitlePhaseY[title->sprites[TITLE_ICON]->cell - 10];
        for (j = 0; j < 2; j++)
        {
            node->attr0 = bottom - 21;
            node->attr1 = 64 + j * 7;
            node->attr2 = (record->phase[j] + 44) | OAM_PALETTE(2) | OAM_PRIORITY(1);
            node->attr3 = 0;
            node->key = OAM_KEY_PRIORITY(1);
            node = node->next;
        }

        lists->oamCur = node;
    }

    WRITE_OAM_NODES(oam);
    gSys.oamCur = oam;
}

/* Makes record the task that draws the title's sprites and the record of Mario Bros. */
struct TitleRecord *title_record_init(struct TitleRecord *record, u8 prio, const u8 *tag, u32 score, u8 phase)
{
    s32 i;

    task_insert(&record->task, prio, tag);
    record->task.vtable = gTitleRecordClass;

    for (i = 5; i >= 0; i--)
    {
        record->score[i] = score % 10;
        score /= 10;
    }

    for (i = 0; i < 2; i++)
    {
        record->phase[1 - i] = phase % 10;
        phase /= 10;
    }

    return record;
}

/* ==========================================================================
 * The end of the title screen, and the logos
 * ========================================================================== */

/* Destructor of the title screen (flags & 1: frees it too) */
void title_destroy(struct TitleScreen *title, u32 flags)
{
    title_tear_down(title, flags);
}

/* Draws the sprites of the logos. */
void logos_draw_task_update(void)
{
    u16 *oam = gSys.oamCur;

    sprites_draw();
    WRITE_OAM_NODES(oam);
    gSys.oamCur = oam;
}

/* Destructor of the logos (flags & 1: frees them too) */
void logos_destroy(struct Logos *logos, u32 flags)
{
    logos_tear_down(logos, flags);
}

/* Makes obj the task that draws the sprites of the logos. */
struct Task *logos_draw_task_init(struct Task *obj, u8 prio, const u8 *tag)
{
    task_insert(obj, prio, tag);
    obj->vtable = gLogosDrawTaskClass;
    return obj;
}
