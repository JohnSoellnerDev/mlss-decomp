/* The credits: pictures and sprites run by a script, and the names that scroll over them. */

#include "global.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "math/mt19937.h"
#include "math/spline_path.h"
#include "menu/credits.h"
#include "script/script_vars.h"
#include "struct/anim_set.h"
#include "struct/area_entry.h"
#include "struct/credits.h"
#include "struct/io_shadow.h"
#include "struct/map_units.h"
#include "struct/menu_map.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/songs.h"
#include "struct/spline_path.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/text_obj.h"
#include "struct/text_printer.h"
#include "struct/unpack_job.h"
#include "system/dma_queue.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/interwork_glue.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/unpack.h"
#include "text/text_printer.h"

/* A command of the credits' script: at tick CUE_TIME, run CUE_CMD with as many of the arguments as it takes. */
enum CreditsCuePart
{
    CUE_TIME, /* CREDITS_END: no more commands */
    CUE_CMD,  /* enum CreditsCommand */
    CUE_A,
    CUE_B,
    CUE_C
};

#define CREDITS_END        0xFFFF
#define PALETTE_ANIM_TRAIL 0xA012 /* of the sparks */

enum CreditsCommand
{
    CREDITS_SHOW_SPRITE, /* a: sprite */
    CREDITS_HIDE_SPRITE, /* a: sprite */

    CREDITS_START_MUSIC,
    CREDITS_STOP_MUSIC,
    CREDITS_FADE_MUSIC,    /* a: frames */
    CREDITS_FADE_IN,       /* a: frames */
    CREDITS_FADE_OUT,      /* a: frames */
    CREDITS_NEXT_PICTURE,  /* a: frames of the cross-fade between BG1 and BG2 */
    CREDITS_FADE_PALETTES, /* a: frames, b: OBJ rows, c: BG rows */

    CREDITS_START_TEXT,
    CREDITS_STOP_TEXT,
    CREDITS_START_BANDS,
    CREDITS_SWITCH_BANDS, /* between slow and fast */
    CREDITS_STOP_BANDS,
    CREDITS_START_SCROLL,
    CREDITS_STOP_SCROLL,

    CREDITS_LOAD_PICTURE,
    CREDITS_COPY_TILES,
    CREDITS_COPY_BANK, /* a: bank */
    CREDITS_SHOW_BG,   /* a: row of gCreditsBgSetups */
    CREDITS_HIDE_BG,   /* a: the same */
    CREDITS_WINDOWS_ON,
    CREDITS_WINDOWS_OFF,

    CREDITS_SPRITE_ACTION, /* a: sprite, b: what it does from now on */
    CREDITS_FADE_SPRITE,   /* a: sprite, b: bank + 1 and number of the palette it fades to, c: frames */
    CREDITS_FADE_ROW,      /* a: palette row, b: palette it fades to, c: frames */
    CREDITS_WAIT_FOR_KEY,
    CREDITS_WINDOW_FOLLOWS_X,
    CREDITS_WINDOWS_FOLLOW_Y,
    CREDITS_BG_PRIORITY, /* a: background, b: priority */

    CREDITS_SPRITE_ANIM, /* a: sprite, b: animation */
    CREDITS_HOLD_SPRITE, /* a: sprite */
    CREDITS_MOVE_SPRITE, /* a: sprite */
    CREDITS_PLAY_SOUND,  /* a: sound */
    CREDITS_STOP_SOUND   /* a: sound */
};

#define CREDITS_BANK_SIZE (256 * TILE_SIZE_4BPP)

static CreditsBands *gCreditsBands;

static u16 gCreditsTextScroll;
static u16 gCreditsTextStopped;

/* the step of each animation in which it bursts */
u8 gCreditsFireworkBursts[] = {
#include "data/menu/credits/gCreditsFireworkBursts.inc"
};

#include "data/menu/credits/gCreditsNames_refs.inc"

u8 *gCreditsNames[] = {
#include "data/menu/credits/gCreditsNames.inc"
};

u16 gCreditsTileSprites[] = {
#include "data/menu/credits/gCreditsTileSprites.inc"
};

u16 gCreditsPaletteSprites[] = {
#include "data/menu/credits/gCreditsPaletteSprites.inc"
};

/* CREDITS_SPRITES times CREDITS_DEF_SIZE */
u16 gCreditsSprites[] = {
#include "data/menu/credits/gCreditsSprites.inc"
};

u16 gCreditsTitleSprites[] = {
#include "data/menu/credits/gCreditsTitleSprites.inc"
};

/* x and y of each */
s16 gCreditsSpriteStarts[] = {
#include "data/menu/credits/gCreditsSpriteStarts.inc"
};

s16 gCreditsFlight1[][2] = {
#include "data/menu/credits/gCreditsFlight1.inc"
};

s16 gCreditsFlight2[][2] = {
#include "data/menu/credits/gCreditsFlight2.inc"
};

/* nothing uses them */
s16 gUnusedCreditsPoints[][2] = {
#include "data/menu/credits/gUnusedCreditsPoints.inc"
};

u16 gCreditsBgSetups[] = {
#include "data/menu/credits/gCreditsBgSetups.inc"
};

u16 gCreditsScript[] = {
#include "data/menu/credits/gCreditsScript.inc"
};

u8 gCreditsBank2Gfx[] = {
#include "data/menu/credits/gCreditsBank2Gfx.inc"
};

u8 gCreditsBank1Gfx[] = {
#include "data/menu/credits/gCreditsBank1Gfx.inc"
};

u8 gCreditsBank0Gfx[] = {
#include "data/menu/credits/gCreditsBank0Gfx.inc"
};

u8 gEndingTextEnThankYouForPlaying[] = {
#include "data/menu/credits/gEndingTextEnThankYouForPlaying.inc"
};

u8 gEndingTextFrMerciDavoirJoue[] = {
#include "data/menu/credits/gEndingTextFrMerciDavoirJoue.inc"
};

u8 gEndingTextDeEnde[] = {
#include "data/menu/credits/gEndingTextDeEnde.inc"
};

u8 gEndingTextItGraziePerAverGiocato[] = {
#include "data/menu/credits/gEndingTextItGraziePerAverGiocato.inc"
};

u8 gEndingTextEsGraciasPorJugar[] = {
#include "data/menu/credits/gEndingTextEsGraciasPorJugar.inc"
};

u8 gStatusLangTiles[] = {
#include "data/menu/credits/gStatusLangTiles.inc"
};

u16 gCreditsEndPalette[] = {
#include "data/menu/credits/gCreditsEndPalette.inc"
};

u16 gCreditsEndPaletteBright[] = {
#include "data/menu/credits/gCreditsEndPaletteBright.inc"
};

u16 *gCreditsFadePalettes[] = {
#include "data/menu/credits/gCreditsFadePalettes.inc"
};

u16 *gCreditsFadePalettesBright[] = {
#include "data/menu/credits/gCreditsFadePalettesBright.inc"
};

u8 *gCreditsEndTiles[] = {
#include "data/menu/credits/gCreditsEndTiles.inc"
};

u8 *gCreditsEndMaps[] = {
#include "data/menu/credits/gCreditsEndMaps.inc"
};

u16 gCreditsEndMapSizes[] = {
#include "data/menu/credits/gCreditsEndMapSizes.inc"
};

u16 gCreditsBankTargets[] = {
#include "data/menu/credits/gCreditsBankTargets.inc"
};

u8 gCreditsCueSizes[] = {
#include "data/menu/credits/gCreditsCueSizes.inc"
};

#define SE_FIREWORK_RISE  0xC6
#define SE_FIREWORK_BURST 0xC7

u8 gCreditsBandEnds[] = {
#include "data/menu/credits/gCreditsBandEnds.inc"
};

static void credits_vblank_irq(void);

CreditsDrawTask::CreditsDrawTask(u8 prio, const char *tag) : Task(prio, tag) {}

/* Starts the credits: loads their graphics, makes all the sprites and loads the first picture. */
Credits::Credits(u8 prio, const char *tag) : Task(prio, tag)
{
    s32 row;
    u32 t;
    u32 g;

    REG_BUF_DISPCNT = 0;
    BG_PALETTE(0)[0] = 0;
    gSys.bgPalDirty |= 1;
    gSys.maySleep = 1;
    music_stop(0);
    frame_update();
    gMemFill(0, sparks, sizeof(sparks));

    gCreditsBands = new (HEAP_IWRAM, "ERST", true) CreditsBands;
    gCreditsBands->on = 1;
    textDriver = new (HEAP_IWRAM, "BBWF", true) u8[glyph_routines_end - glyph_routines];
    text_printer_init(textDriver, gFonts);

    printer = new (HEAP_IWRAM, "BBWI", true) TextPrinter;
    textBuf = new (HEAP_IWRAM, "BWCW", true) u8[4 * CREDITS_TEXT_ROW + 31];
    textTiles = (u8 *)(((u32)textBuf + 31) & ~31);
    u16 *tilemap = new (HEAP_EWRAM, "BWSW", true) u16[BG_MAP_SIZE / sizeof(u16)];
    u16 *p = tilemap;
    u16 tile = TILEMAP_PALETTE(15);

    for (row = 32; row != 0; row--)
    {
        s32 col;

        for (col = 30; col != 0; col--)
            *p++ = tile++;

        p += 2;
    }

    MEM_COPY(tilemap, BG_MAP(31), BG_MAP_SIZE);
    delete[] tilemap;
    gMemFill(0, BG_TILES(2, 0), 960 * TILE_SIZE_4BPP);
    sprites_init(0, 0, 0, 128);
    gUnpackTask = NULL;

    tilesSize = read_packed_length(gCreditsEndTiles[gSys.lang]);
    tiles = new (HEAP_EWRAM, "CGDW", true) u8[tilesSize];
    gRamDecompressRoutine(gCreditsEndTiles[gSys.lang], tiles);

    banks[0] = new (HEAP_EWRAM, "SCDW", true) u8[5 * CREDITS_BANK_SIZE];
    banks[1] = banks[0] + CREDITS_BANK_SIZE;
    banks[2] = banks[1] + CREDITS_BANK_SIZE;
    banks[3] = banks[2] + CREDITS_BANK_SIZE;
    langMap = (u16 *)(banks[3] + CREDITS_BANK_SIZE);

    MEM_COPY(gCreditsBank0Gfx, banks[0], 32 * TILE_SIZE_4BPP);
    MEM_COPY(gCreditsBank1Gfx, banks[1], 128 * TILE_SIZE_4BPP);
    MEM_COPY(gCreditsBank2Gfx, banks[2], 108 * TILE_SIZE_4BPP);
    gMemFill(TWICE(1), banks[3], BG_MAP_SIZE);
    MEM_COPY(gCreditsEndMaps[gSys.lang], langMap, gCreditsEndMapSizes[gSys.lang]);

    for (t = 0; t < (gCreditsEndMapSizes[gSys.lang] >> 1); t++)
    {
        langMap[t] &= 0xFFF; /* palette row 1 */
        langMap[t] |= TILEMAP_PALETTE(1);
    }

    sprite_load_tiles(9, gCreditsTitleSprites[gSys.lang], -1, 1);
    for (g = 1; g < 19; g++)
        sprite_load_tiles(9, gCreditsTileSprites[g], -1, 1);

    u16 loadedRows = 0;
    for (u32 k = 0; k < 2; k++)
        obj_palettes_load(9, gCreditsPaletteSprites[k], 0, 0, 0, &loadedRows, -1);

    for (u32 i = 0; i < CREDITS_SPRITES; i++)
    {
        if (i == 0)
        {
            sprites[0] = sprite_new(9, gCreditsTitleSprites[gSys.lang],
                                    gCreditsSprites[CREDITS_DEF_WITH_SIZE], -1, -1, -1, -1);
        }
        else
        {
            sprites[i] =
                sprite_new(9, gCreditsSprites[i * CREDITS_DEF_SIZE + CREDITS_DEF_ID],
                           gCreditsSprites[i * CREDITS_DEF_SIZE + CREDITS_DEF_WITH_SIZE], -1, -1, -1, -1);
        }

        sprite_set_anim(sprites[i], gCreditsSprites[i * CREDITS_DEF_SIZE + CREDITS_DEF_ANIM], -1, NULL, 0);
        sprites[i]->prio0 = gCreditsSprites[i * CREDITS_DEF_SIZE + CREDITS_DEF_PRIO];
        sprites[i]->depth = gCreditsSprites[i * CREDITS_DEF_SIZE + CREDITS_DEF_DEPTH];
        sprites[i]->x = gCreditsSpriteStarts[i * 2];
        sprites[i]->y = gCreditsSpriteStarts[i * 2 + 1];

        spriteX[i] = gCreditsSpriteStarts[i * 2] * ONE_PIXEL;
        spriteY[i] = gCreditsSpriteStarts[i * 2 + 1] * ONE_PIXEL;
        spriteAction[i] = 0;
    }

    gUnpackTask = unpack_queue_run;
    drawTask = new (HEAP_IWRAM, "EDDR", false) CreditsDrawTask(8, "EDDR");
    drawTask->parent = this;

    fader = new (HEAP_IWRAM, "PANM", false) PaletteFader(8, "PANM", 8);
    fader->parent = this;
    fader->pause();

    map = new (HEAP_IWRAM, "EDMP", false) MenuMap(8, "EDMP", MAP_OF_THE_CREDITS, 0, 0, fader);
    MEM_COPY(gSys.gbPlayer ? gTextPalettes + 32 : gTextPalettes, BG_PALETTE(15), PALETTE_SIZE);
    gSys.bgPalDirty |= 1 << 15;

    scrolls = 0;
    printsText = 0;
    windowFollowsX = 0;
    windowsFollowY = 0;
    secondFlight = 0;
    trailPaletteLoaded = 0;
    nextSpark = 0;

    picture = MAP_OF_THE_CREDITS;
    pictureCount = 0;
    blend = CREDITS_NO_BLEND;
    blendLeft = 0;
    gCreditsTextScroll = 0;
    textLine = 0;
    textWait = 0;

    tick = 0;
    cue = gCreditsScript;
    scrollY = 0;
    fadeLeft[1] = 0;
    fadeLeft[0] = 0;
    fadeFrames[1] = 0;
    fadeFrames[0] = 0;
    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(31);
}

/* ==========================================================================
 * The credits: one frame of the script
 * ========================================================================== */

/* Frame step of the credits: the blend, the two palette fades, the script, the names, the scrolling and
 * the movement of every sprite. */
void Credits::run()
{
    s32 k;

    /* the blend: a fade, or two layers cross-fading, one step per frame */
    if (blend != CREDITS_NO_BLEND)
    {
        blendLeft--;

        /* the blend's progress, from 0 to 16, from the frames left */
        u32 frac = (u8)DIV(blendLeft << 4, blendFrames);

        /* the blend sets its registers; which ones depends on the kind */
        switch (blend)
        {
        case CREDITS_BLEND_FADE_IN:
            gBgRequestPtr->evy = frac;
            break;

        case CREDITS_BLEND_BG1_OUT:
            gBgRequestPtr->eva = frac;
            gBgRequestPtr->evb = 16 - frac;
            break;

        case CREDITS_BLEND_BG2_OUT:
        case CREDITS_BLEND_SPRITE_IN:
            gBgRequestPtr->eva = 16 - frac;
            gBgRequestPtr->evb = frac;
            break;

        case CREDITS_BLEND_FADE_OUT:
            gBgRequestPtr->evy = 16 - frac;
            break;

        case CREDITS_BLEND_END:
            gBgRequestPtr->evy = 16 - frac;
            break;

        case CREDITS_BLEND_BG0_OUT:
            gBgRequestPtr->eva = frac;
            gBgRequestPtr->evb = 16 - frac;

        case CREDITS_BLEND_SPRITE_OUT:
            gBgRequestPtr->eva = frac;
            gBgRequestPtr->evb = 16 - frac;
            break;
        }

        /* the blend is over: some layers go off, the end restarts the game */
        if (blendLeft == 0)
        {
            switch (blend)
            {
            case CREDITS_BLEND_FADE_IN:
                break;
            case CREDITS_BLEND_BG1_OUT:
                REG_BUF_DISPCNT &= ~DISPCNT_BG1_ON;
                break;
            case CREDITS_BLEND_BG2_OUT:
                REG_BUF_DISPCNT &= ~DISPCNT_BG2_ON;
                break;
            case CREDITS_BLEND_FADE_OUT:
                REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON;
                break;
            case CREDITS_BLEND_END:
                restart_game();
                break;
            case CREDITS_BLEND_BG0_OUT:
                REG_BUF_DISPCNT &= ~DISPCNT_BG0_ON;
                break;
            case CREDITS_BLEND_SPRITE_IN:
                sprites[0]->objMode = OBJ_MODE_NORMAL;
                break;
            }

            blend = CREDITS_NO_BLEND;
            gBgRequestPtr->effect = BLEND_NONE;
        }
    }

    /* the two palette fades: each step mixes the start colours towards the target colours */
    for (s32 j = 0; j < 2; j++)
    {
        /* a palette fade is running: one step of it */
        if (fadeLeft[j] != 0)
        {
            u32 slot;
            u16 *src;
            u16 *cur;
            u32 steps;
            s32 k;

            fadeLeft[j]--;
            slot = fadeRow[j];
            src = fadeTo[j];
            cur = fadeFrom[j];
            steps = fadeLeft[j];
            u32 len = fadeFrames[j];

            /* each colour moves toward its target by one step */
            for (k = 0; k < 16; k++, src++, cur++)
            {
                u32 fromR = RED(*cur);
                u32 fromG = GREEN(*cur);
                u32 fromB = BLUE(*cur);
                u32 toR = RED(*src);
                u32 toG = GREEN(*src);

                u32 toB = BLUE(*src);
                u32 r = toR - DIV((toR - fromR) * steps, len);
                u32 g = toG - DIV((toG - fromG) * steps, len);
                u32 b = toB - DIV((toB - fromB) * steps, len);
                BG_PALETTE(slot)[k] = RGB(r, g, b);
            }

            /* the faded colours go to the screen: background or sprite palette */
            if (slot < 16)
            {
                gSys.bgPalDirty |= 1 << slot;
            }
            else
            {
                gSys.objPalDirty |= 1 << (slot - 16);
            }
        }
    }

    /* the states of the credits: loading, running, waiting */
    switch (state)
    {
    case CREDITS_LOADING:
        /* the picture has loaded: the windows are set up */
        if (map->phase == 0)
        {
            gSys.palMask = -1;
            picture++;
            map->change(picture);
            pictureCount++;

            gBgRequestPtr->effect = BLEND_NONE;
            gBgRequestPtr->win0On = 1;
            gBgRequestPtr->win0Right = SCREEN_WIDTH;
            gBgRequestPtr->win0Left = 0;
            gBgRequestPtr->win0Bottom = 80;
            gBgRequestPtr->win0Top = 0;

            /* What can be seen in the windows and outside of them, 1 or 0 each */
            gBgRequestPtr->in0Bg0 = 0;
            gBgRequestPtr->in0Bg1 = 0;
            gBgRequestPtr->in0Bg2 = 0;
            gBgRequestPtr->in0Bg3 = 0;
            gBgRequestPtr->in0Obj = 1;
            gBgRequestPtr->in0Eff = 0;

            gBgRequestPtr->win1On = 1;
            gBgRequestPtr->win1Right = SCREEN_WIDTH;
            gBgRequestPtr->win1Left = 0;
            gBgRequestPtr->win1Bottom = SCREEN_HEIGHT;
            gBgRequestPtr->win1Top = 80;

            gBgRequestPtr->in1Bg0 = 0;
            gBgRequestPtr->in1Bg1 = 0;
            gBgRequestPtr->in1Bg2 = 0;
            gBgRequestPtr->in1Bg3 = 0;
            gBgRequestPtr->in1Obj = 1;
            gBgRequestPtr->in1Eff = 0;

            gBgRequestPtr->outBg0 = 1;
            gBgRequestPtr->outBg1 = 1;
            gBgRequestPtr->outBg2 = 1;
            gBgRequestPtr->outBg3 = 1;
            gBgRequestPtr->outObj = 1;
            gBgRequestPtr->outEff = 1;

            /* the screen is shown now, and the credits run */
            fader->resume();
            REG_BUF_DISPCNT |=
                DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_OBJ_ON;
            state = CREDITS_RUNNING;
        }

        break;

    case CREDITS_RUNNING:
        /* the cues of the script: each is run when its time has come */
        if (cue[CUE_TIME] != CREDITS_END)
        {
            /* all cues for this tick are run */
            while (tick == cue[CUE_TIME])
            {
                u32 cmd = cue[CUE_CMD];

                switch (cmd)
                {
                /* a sprite is shown, with its animation and palette */
                case CREDITS_SHOW_SPRITE:
                {
                    u32 idx = cue[CUE_A];

                    /* Hermie's picture depends on the star flag */
                    if (idx == CREDITS_HERMIE)
                    {
                        sprite_set_anim(sprites[CREDITS_HERMIE],
                                        (1 - test_flag(gGameVars->roomFlags, NULL, FLAG_HERMIE_STAR)) * 3, 0,
                                        NULL, 0);
                    }

                    sprite_turn_on(sprites[idx]);
                    sprites[idx]->palMask <<=
                        gCreditsSprites[idx * CREDITS_DEF_SIZE + CREDITS_DEF_PALETTE_SHIFT];

                    /* what the sprite does as it comes in */
                    switch (idx)
                    {
                    case CREDITS_STAR:
                        /* the star flies the first path; the second one starts when the first ends */
                        if (!secondFlight)
                        {
                            path.start(gCreditsFlight1, 18, 0x100);
                            sprites[idx]->y = gCreditsFlight1[0][1];
                            spriteY[idx] = gCreditsFlight1[0][1] * ONE_PIXEL;
                            trailPalette = fader->anim_find(PALETTE_ANIM_TRAIL);
                        }
                        else
                        {
                            path.start(gCreditsFlight2, 15, 0x100);
                            sprites[idx]->y = gCreditsFlight2[0][1];
                            spriteY[idx] = gCreditsFlight2[0][1] * ONE_PIXEL;
                            fader->anim_resume(0);
                        }

                        break;

                    /* the sun in the sea: its sprite blends with the background */
                    case CREDITS_SUN_IN_SEA:
                        gBgRequestPtr->bBg1 = 1;
                        gBgRequestPtr->bBg2 = 1;
                        gBgRequestPtr->effect = BLEND_ALPHA;
                        gBgRequestPtr->eva = 6;
                        gBgRequestPtr->evb = 11;

                        sprites[idx]->objMode = OBJ_MODE_BLEND;
                        break;

                    /* The End: the layers change, and the text fades in */
                    case CREDITS_THE_END:
                        gBgRequestPtr->aBg0 = 0;
                        gBgRequestPtr->aBg1 = 0;
                        gBgRequestPtr->aBg2 = 0;
                        gBgRequestPtr->aBg3 = 0;
                        gBgRequestPtr->aObj = 0;
                        gBgRequestPtr->aBd = 0;
                        gBgRequestPtr->effect = BLEND_ALPHA;

                        gBgRequestPtr->bBg0 = 1;
                        gBgRequestPtr->bBg1 = 1;
                        gBgRequestPtr->bBg2 = 1;
                        gBgRequestPtr->bBg3 = 1;
                        gBgRequestPtr->bObj = 0;
                        gBgRequestPtr->bBd = 0;
                        gBgRequestPtr->eva = 0;
                        gBgRequestPtr->evb = 16;

                        sprites[idx]->objMode = OBJ_MODE_BLEND;
                        blend = CREDITS_BLEND_SPRITE_IN;
                        blendLeft = blendFrames = 60;
                        break;

                    /* the beams: they blend with the background */
                    case CREDITS_BEAM1:
                    case CREDITS_BEAM2:
                    case CREDITS_BEAM3:
                        gBgRequestPtr->bBg1 = 1;
                        gBgRequestPtr->bBg2 = 1;
                        gBgRequestPtr->effect = BLEND_ALPHA;
                        gBgRequestPtr->eva = 12;
                        gBgRequestPtr->evb = 10;

                        sprites[idx]->objMode = OBJ_MODE_BLEND;
                        break;
                    }

                    break;
                }

                case CREDITS_HIDE_SPRITE:
                    sprite_turn_off(sprites[cue[CUE_A]]);
                    break;

                /* music: start, stop, or change its volume */
                case CREDITS_START_MUSIC:
                    music_play(0, SONG_CREDITS, -1);
                    break;

                case CREDITS_STOP_MUSIC:
                    music_stop(0);
                    break;

                case CREDITS_FADE_MUSIC:
                    music_set_volume(0, 0, cue[CUE_A]);
                    break;

                /* fade in from black over the frames of the cue */
                case CREDITS_FADE_IN:
                    blend = CREDITS_BLEND_FADE_IN;
                    blendLeft = blendFrames = cue[CUE_A];
                    break;

                /* fade out to black: every layer is darkened */
                case CREDITS_FADE_OUT:
                    blend = CREDITS_BLEND_FADE_OUT;
                    blendLeft = blendFrames = cue[CUE_A];

                    gBgRequestPtr->aBg0 = 1;
                    gBgRequestPtr->aBg1 = 1;
                    gBgRequestPtr->aBg2 = 1;
                    gBgRequestPtr->aBg3 = 1;
                    gBgRequestPtr->aObj = 1;
                    gBgRequestPtr->aBd = 1;
                    gBgRequestPtr->effect = BLEND_DARKEN;
                    gBgRequestPtr->evy = 0;
                    break;

                /* the next picture: it cross-fades with the old one, from BG1 or BG2 by turns */
                case CREDITS_NEXT_PICTURE:
                    gBgRequestPtr->aBg0 = 0;
                    gBgRequestPtr->aBg1 = 1;
                    gBgRequestPtr->aBg2 = 0;
                    gBgRequestPtr->aBg3 = 0;
                    gBgRequestPtr->aObj = 0;
                    gBgRequestPtr->aBd = 0;
                    gBgRequestPtr->effect = BLEND_ALPHA;

                    gBgRequestPtr->bBg0 = 0;
                    gBgRequestPtr->bBg1 = 0;
                    gBgRequestPtr->bBg2 = 1;
                    gBgRequestPtr->bBg3 = 0;
                    gBgRequestPtr->bObj = 0;
                    gBgRequestPtr->bBd = 0;

                    if (pictureCount & 1)
                    {
                        gBgRequestPtr->eva = 16;
                        gBgRequestPtr->evb = 0;
                        REG_BUF_DISPCNT |= DISPCNT_BG2_ON;
                        blend = CREDITS_BLEND_BG1_OUT;
                    }
                    else
                    {
                        gBgRequestPtr->eva = 0;
                        gBgRequestPtr->evb = 16;
                        REG_BUF_DISPCNT |= DISPCNT_BG1_ON;
                        blend = CREDITS_BLEND_BG2_OUT;
                    }

                    blendLeft = blendFrames = cue[CUE_A];
                    pictureCount++;
                    break;

                /* a palette fade: the colours go to black over the frames of the cue */
                case CREDITS_FADE_PALETTES:
                    fader->fade_start(PALETTE_FADE_OUT, RGB_BLACK, cue[CUE_A], cue[CUE_C], cue[CUE_B], NULL,
                                      NULL);
                    break;

                /* the names start to be printed, scrolling up */
                case CREDITS_START_TEXT:
                    printsText = 1;
                    gCreditsTextStopped = 0;
                    break;

                case CREDITS_STOP_TEXT:
                    printsText = 0;
                    break;

                /* the wavy bands start: the interrupt moves them on each frame */
                case CREDITS_START_BANDS:
                    gCreditsBands->on = 1;
                    gCreditsBands->fast = 0;
                    gCreditsBands->onBg1 = 1;
                    gCreditsBands->onBg2 = 1;
                    set_irq_callback(IRQ_SLOT_VBLANK, credits_vblank_irq);
                    break;

                case CREDITS_SWITCH_BANDS:
                    gCreditsBands->fast ^= 1;
                    break;

                case CREDITS_STOP_BANDS:
                    gCreditsBands->on = 0;
                    break;

                /* the picture starts to scroll up */
                case CREDITS_START_SCROLL:
                    scrolls = 1;
                    break;

                case CREDITS_STOP_SCROLL:
                    scrolls = 0;
                    break;

                /* the next picture is loaded */
                case CREDITS_LOAD_PICTURE:
                    picture++;
                    map->change(picture);
                    break;

                /* the tiles are copied to video memory at the next frame */
                case CREDITS_COPY_TILES:
                    dma_copy_or_queue(tiles, BG_TILES(2, 0), 256 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
                    break;

                /* a bank of map data goes to video memory, at the next frame */
                case CREDITS_COPY_BANK:
                {
                    u32 bank = cue[CUE_A];

                    dma_copy_or_queue(banks[bank], BG_VRAM + gCreditsBankTargets[bank], 2 * BG_MAP_SIZE, 32,
                                      DMA_NEXT_VBLANK);
                    break;
                }

                /* a background layer is shown, with its scroll and its screen block */
                case CREDITS_SHOW_BG:
                {
                    u32 bg = gCreditsBgSetups[cue[CUE_A] * 4];

                    (&REG_BUF_BG0HOFS)[bg * 2] = gCreditsBgSetups[cue[CUE_A] * 4 + 1];
                    (&REG_BUF_BG0VOFS)[bg * 2] = gCreditsBgSetups[cue[CUE_A] * 4 + 2];

                    switch (cue[CUE_A])
                    {
                    /* the sky: its scroll position goes on from here */
                    case CREDITS_BG_SKY:
                        skyX = gCreditsBgSetups[CREDITS_BG_SKY * 4 + 1] * ONE_PIXEL;
                        break;

                    case CREDITS_BG_END:
                        gBgRequestPtr->in0Bg3 = 1;
                        gBgRequestPtr->in1Bg3 = 1;
                        gBgRequestPtr->outBg3 = 0;
                        break;

                    /* the last text: its palette is loaded, and a window shows it */
                    case CREDITS_BG_LAST_TEXT:
                        MEM_COPY(gSys.gbPlayer == 0 ? gCreditsEndPalette : gCreditsEndPaletteBright,
                                 BG_PALETTE(1), PALETTE_SIZE);
                        gSys.bgPalDirty |= 2;

                        gBgRequestPtr->win0On = 1;
                        gBgRequestPtr->win0Right = SCREEN_WIDTH;
                        gBgRequestPtr->win0Left = 0;
                        gBgRequestPtr->win0Bottom = SCREEN_HEIGHT;
                        gBgRequestPtr->win0Top = 104;

                        /* What can be seen in the windows and outside of them, 1 or 0 each */
                        gBgRequestPtr->in0Bg0 = 0;
                        gBgRequestPtr->in0Bg1 = 0;
                        gBgRequestPtr->in0Bg2 = 0;
                        gBgRequestPtr->in0Bg3 = 0;
                        gBgRequestPtr->in0Obj = 1;
                        gBgRequestPtr->in0Eff = 0;

                        gBgRequestPtr->outBg0 = 1;
                        gBgRequestPtr->outBg1 = 1;
                        gBgRequestPtr->outBg2 = 1;
                        gBgRequestPtr->outBg3 = 1;
                        gBgRequestPtr->outObj = 1;
                        gBgRequestPtr->outEff = 0;
                        break;
                    }

                    /* a layer with a picture is taken out of the bands */
                    if (bg == 1)
                        gCreditsBands->onBg1 = 0;
                    else if (bg == 2)
                        gCreditsBands->onBg2 = 0;

                    (&REG_BUF_BG0CNT)[bg] = gCreditsBgSetups[cue[CUE_A] * 4 + 3];
                    REG_BUF_DISPCNT |= DISPCNT_BG0_ON << bg;
                    break;
                }

                case CREDITS_HIDE_BG:
                    REG_BUF_DISPCNT &= ~(DISPCNT_BG0_ON << gCreditsBgSetups[cue[CUE_A] * 4]);
                    break;

                case CREDITS_WINDOWS_ON:
                    gBgRequestPtr->win0On = 1;
                    gBgRequestPtr->win1On = 1;
                    break;

                case CREDITS_WINDOWS_OFF:
                    gBgRequestPtr->win0On = 0;
                    gBgRequestPtr->win1On = 0;
                    gBgRequestPtr->win0Bottom = 0;
                    gBgRequestPtr->win1Top = SCREEN_HEIGHT;
                    break;

                /* a sprite gets its action: how it moves from now on */
                case CREDITS_SPRITE_ACTION:
                    spriteAction[cue[CUE_A]] = cue[CUE_B];
                    break;

                /* the first free fade slot takes the sprite's palette */
                case CREDITS_FADE_SPRITE:
                    for (k = 0; k < 2; k++)
                    {
                        if (fadeLeft[k] == 0)
                        {
                            u16 a = cue[CUE_A];
                            s32 bit;

                            for (bit = 0; bit < 16; bit++)
                            {
                                if ((sprites[a]->palMask >> bit) & 1)
                                {
                                    fadeRow[k] = bit + 16;
                                    break;
                                }
                            }

                            u8 bank = (cue[CUE_B] >> 12) - 1;
                            u32 n = cue[CUE_B] & 0xFFF;
                            fadeTo[k] = (gSys.gbPlayer == 1 && gSpritePalettes[bank] != NULL)
                                            ? gSpritePalettesBright[bank][n]
                                            : gSpritePalettes[bank][n];

                            fadeLeft[k] = fadeFrames[k] = cue[CUE_C];
                            MEM_COPY(OBJ_PALETTE(bit), fadeFrom[k], PALETTE_SIZE);
                            break;
                        }
                    }

                    break;

                /* a row of the background palette fades to a new colour set, in a free fade slot */
                case CREDITS_FADE_ROW:
                    for (s32 j = 0; j < 2; j++)
                    {
                        if (fadeLeft[j] == 0)
                        {
                            fadeRow[j] = cue[CUE_A];
                            fadeTo[j] = gSys.gbPlayer == 1 ? gCreditsFadePalettesBright[cue[CUE_B]]
                                                           : gCreditsFadePalettes[cue[CUE_B]];
                            fadeLeft[j] = fadeFrames[j] = cue[CUE_C];
                            MEM_COPY(BG_PALETTE(cue[CUE_A]), fadeFrom[j], PALETTE_SIZE);
                            break;
                        }
                    }

                    break;

                /* the script waits for a button press */
                case CREDITS_WAIT_FOR_KEY:
                    state = CREDITS_WAITING;
                    break;

                /* the window follows the star sideways from now on */
                case CREDITS_WINDOW_FOLLOWS_X:
                    windowFollowsX = 1;
                    break;

                /* the window follows the star up and down */
                case CREDITS_WINDOWS_FOLLOW_Y:
                    windowsFollowY = 1;
                    break;

                /* a background layer gets a new priority */
                case CREDITS_BG_PRIORITY:
                    switch (cue[CUE_A])
                    {
                    case 0:
                        gBgRequestPtr->bg0Prio = cue[CUE_B];
                        break;
                    case 1:
                        gBgRequestPtr->bg1Prio = cue[CUE_B];
                        break;
                    case 2:
                        gBgRequestPtr->bg2Prio = cue[CUE_B];
                        break;
                    case 3:
                        gBgRequestPtr->bg3Prio = cue[CUE_B];
                        break;
                    }

                    break;

                /* a sprite changes its animation */
                case CREDITS_SPRITE_ANIM:
                    sprite_set_anim(sprites[cue[CUE_A]], cue[CUE_B], 0, NULL, 0);
                    break;

                case CREDITS_HOLD_SPRITE:
                    sprites[cue[CUE_A]]->hold = 1;
                    break;

                case CREDITS_MOVE_SPRITE:
                    sprites[cue[CUE_A]]->hold = 0;
                    break;

                case CREDITS_PLAY_SOUND:
                    play_sound(cue[CUE_A], -1);
                    break;

                case CREDITS_STOP_SOUND:
                    sound_stop_song(cue[CUE_A]);
                    break;
                }

                /* the next cue */
                cue += gCreditsCueSizes[cmd];
            }

            /* one tick of the script is done */
            tick++;
        }

        break;

    case CREDITS_WAITING:
        /* A, B or Start: the credits fade out and end */
        if (gSys.keys[KEY_SLOT_PAD].pressed & (A_BUTTON | B_BUTTON | START_BUTTON))
        {
            blend = CREDITS_BLEND_END;
            blendLeft = blendFrames = 120;

            gBgRequestPtr->aBg0 = 1;
            gBgRequestPtr->aBg1 = 1;
            gBgRequestPtr->aBg2 = 1;
            gBgRequestPtr->aBg3 = 1;
            gBgRequestPtr->aObj = 1;
            gBgRequestPtr->aBd = 1;
            gBgRequestPtr->effect = BLEND_LIGHTEN;
            gBgRequestPtr->evy = 0;

            state = CREDITS_LEAVING;
        }

        break;
    }

    /* the sprites animate */
    sprites_step_anims();

    /* the names have moved up by a row of tiles */
    u32 rowDone = (gCreditsTextScroll & 0x7FF) == 0;
    if (rowDone)
    {
        MEM_COPY(textTiles + CREDITS_TEXT_ROW, textTiles, CREDITS_TEXT_ROW);
        MEM_COPY(textTiles + 2 * CREDITS_TEXT_ROW, textTiles + CREDITS_TEXT_ROW, CREDITS_TEXT_ROW);
        MEM_COPY(textTiles + 3 * CREDITS_TEXT_ROW, textTiles + 2 * CREDITS_TEXT_ROW, CREDITS_TEXT_ROW);

        gMemFill(0, textTiles + 3 * CREDITS_TEXT_ROW, CREDITS_TEXT_ROW);
        MEM_COPY(textTiles, ((gCreditsTextScroll >> 11) * CREDITS_TEXT_ROW + BG_TILES(2, 0)),
                 CREDITS_TEXT_ROW);
    }

    /* the names are printed line by line, while the text is on */
    if (printsText && textLine < CREDITS_TEXT_LINES)
    {
        /* the wait is over: the next name or command is read */
        if (textWait == 0)
        {
            /* FF 01: stop for so many frames, FF 02: fade out in so many frames */
            if (gCreditsNames[textLine][0] == TEXT_COMMAND && gCreditsNames[textLine][1] != 0)
            {
                switch (gCreditsNames[textLine][1])
                {
                /* command 1: the printing stops for a number of frames */
                case 1:
                    gCreditsTextStopped = 1;
                    textWait = gCreditsNames[textLine][2] | (gCreditsNames[textLine][3] << 8);
                    break;

                /* command 2: the names fade out over some frames */
                case 2:
                    blend = CREDITS_BLEND_BG0_OUT;
                    blendLeft = blendFrames = gCreditsNames[textLine][2] | (gCreditsNames[textLine][3] << 8);

                    gBgRequestPtr->aBg0 = 1;
                    gBgRequestPtr->aBg1 = 0;
                    gBgRequestPtr->aBg2 = 0;
                    gBgRequestPtr->aBg3 = 0;
                    gBgRequestPtr->aObj = 0;
                    gBgRequestPtr->aBd = 0;
                    gBgRequestPtr->effect = BLEND_ALPHA;

                    gBgRequestPtr->bBg0 = 0;
                    gBgRequestPtr->bBg1 = 1;
                    gBgRequestPtr->bBg2 = 1;
                    gBgRequestPtr->bBg3 = 1;
                    gBgRequestPtr->bObj = 1;
                    gBgRequestPtr->bBd = 0;

                    gBgRequestPtr->eva = 16;
                    gBgRequestPtr->evb = 0;
                    break;
                }

                textLine++;
            }
            else
            {
                u8 line = (gCreditsTextScroll >> 8) & 7;
                u8 rows = 0;

                /* the name is printed into the text tiles */
                do
                {
                    text_printer_setup(printer, textTiles, 30, 8, 0, 0, 1, 4, 6, 5);
                    text_set_string(printer, 0, line + 7, gCreditsNames[textLine]);

                    do
                    {
                        /* a place command is skipped, the text goes on */
                        if (printer->text[0] == TEXT_COMMAND && printer->text[1] == TEXT_CODE_PLACE &&
                            printer->text[2] == 1)
                        {
                            printer->text += 3;
                        }
                    } while (text_print_char(printer) != 0);

                    textLine++;
                    rows++;
                    line += 7;
                } while ((line & 7) + 7 <= 7);

                /* the rows of the name give the time to wait */
                textWait = rows * CREDITS_LINE_HEIGHT;
            }
        }

        /* the wait counts down */
        textWait--;
    }

    /* the sky moves to the left while the bands run */
    if (gCreditsBands->on && (REG_BUF_DISPCNT & DISPCNT_BG3_ON))
    {
        REG_BUF_BG3HOFS = skyX / 256;
        skyX -= 0x80;
    }

    /* the picture scrolls up when the cue says so */
    if (scrolls)
    {
        /* The picture and all that belongs to it move up a pixel a frame, for one screen. */
        scrollY += ONE_PIXEL;
        REG_BUF_BG0VOFS = scrollY / ONE_PIXEL;
        REG_BUF_BG1VOFS = scrollY / ONE_PIXEL;
        REG_BUF_BG2VOFS = scrollY / ONE_PIXEL;
        REG_BUF_BG3VOFS = scrollY / ONE_PIXEL;
        gCreditsBands->top = scrollY / ONE_PIXEL;

        /* the scroll reached the end of the screen: the interrupt is stopped */
        if (scrollY == SCREEN_HEIGHT * ONE_PIXEL)
        {
            REG_DMA0CNT_H = 0;
            set_irq_callback(IRQ_SLOT_VBLANK, NULL);
        }
    }

    /* every sprite moves by its own rule, below */
    for (s32 i = 0; i < CREDITS_SPRITES; i++)
    {
        /* a hidden sprite does not move */
        if (sprites[i]->hidden)
            continue;

        s32 dx = 0;
        s32 dy = 0;

        switch (i)
        {
        case CREDITS_THE_END:
            break;

        /* the star: its path, the window that follows it, and the sparks */
        case CREDITS_STAR:
        {
            s32 k;

            /* the trail's palette animation starts once */
            if (!trailPaletteLoaded && sprites[i]->palReady == 0)
            {
                fader->anim_start(0, trailPalette, 17, ALL_PALETTES, ALL_PALETTES);
                trailPaletteLoaded = 1;
            }

            /* the path is done: the star goes out of sight, the second flight comes */
            if (!path.step(&spriteX[CREDITS_STAR], &spriteY[CREDITS_STAR]))
            {
                fader->anim_pause(0);
                sprite_turn_off(sprites[CREDITS_STAR]);
                secondFlight = 1;
            }

            /* the window follows the star in x */
            if (windowFollowsX && spriteX[CREDITS_STAR] >= 0)
            {
                gBgRequestPtr->win0Left = spriteX[CREDITS_STAR] >> 8;

                if (gBgRequestPtr->win0Left > 229)
                {
                    gBgRequestPtr->win0Left = SCREEN_WIDTH;
                    windowFollowsX = 0;
                }
            }

            /* the window follows the star up or down */
            if (windowsFollowY)
            {
                if (!secondFlight)
                {
                    if (spriteY[CREDITS_STAR] <= 92 * ONE_PIXEL)
                    {
                        gBgRequestPtr->win0Bottom = spriteY[CREDITS_STAR] / ONE_PIXEL - 12;

                        if (gBgRequestPtr->win0Bottom <= 16)
                        {
                            gBgRequestPtr->win0Bottom = 16;
                            windowsFollowY = 0;
                        }

                        gBgRequestPtr->win1Top = SCREEN_HEIGHT - gBgRequestPtr->win0Bottom;
                    }
                }
                else if (spriteY[CREDITS_STAR] >= 12 * ONE_PIXEL)
                {
                    gBgRequestPtr->win0Bottom = spriteY[CREDITS_STAR] / ONE_PIXEL - 12;

                    if (gBgRequestPtr->win0Bottom >= 80)
                    {
                        gBgRequestPtr->win0Bottom = 80;
                        windowsFollowY = 0;
                    }

                    gBgRequestPtr->win1Top = SCREEN_HEIGHT - gBgRequestPtr->win0Bottom;
                }
            }

            /* a star that has gone leaves no sparks */
            if (sprites[i]->hidden)
                break;

            /* two sparks per frame, at random places around the star */
            for (k = 1; k >= 0; k--)
            {
                s16 gx = spriteX[CREDITS_STAR] / ONE_PIXEL - 12 + rand_below(16, mt19937_next());
                s16 gy = spriteY[CREDITS_STAR] / ONE_PIXEL - 28 + rand_below(16, mt19937_next());

                /* only sparks inside the screen are kept */
                if (gx >= -7 && gx < SCREEN_WIDTH && gy > -8 && gy < SCREEN_HEIGHT)
                {
                    sparks[nextSpark].x = gx;
                    sparks[nextSpark].y = gy;
                    sparks[nextSpark].frames = CREDITS_SPARK_FRAMES;
                    if (++nextSpark >= CREDITS_SPARKS)
                        nextSpark = 0;
                }
            }

            break;
        }

        /* the airplane: its action says how it flies, and how it falls */
        case CREDITS_AIRPLANE:
            switch (spriteAction[i])
            {
            case FLYER_LEFT:
                spriteX[i] -= 0x40;
                break;

            case FLYER_STOPS_ACTING:
                /* the animation goes back to the first picture when the act is done */
                if (sprites[i]->anim == 3 && sprites[i]->animDone)
                    sprite_set_anim(sprites[i], 0, 0, NULL, 0);

                break;

            case FLYER_ACTS:
                if (sprites[i]->anim == 0)
                    sprite_set_anim(sprites[i], 3, 0, NULL, 0);

                break;

            case FLYER_LEFT_DOWN:
                spriteX[i] -= 0x40;
                spriteY[i] += 0x19;
                break;

            case FLYER_RIGHT_UP:
                spriteX[i] += 0x80;
                spriteY[i] -= 0x33;
                break;

            case AIRPLANE_STAYS:
                break;

            /* the airplane falls: it goes into its crash picture, then sinks out of sight */
            case AIRPLANE_FALLS:
                switch (sprites[i]->anim)
                {
                case 0:
                case 1:
                case 2:
                case 3:
                    sprite_set_anim(sprites[i], 4, 0, NULL, 0);
                    sprites[i]->endMode = ANIM_HOLD_LAST;
                    break;

                /* in the crash picture: it moves down until it leaves the screen */
                case 4:
                    if (!gCreditsBands->on)
                        spriteX[i] -= 0x80;

                    spriteY[i] += 0x40;
                    if (spriteY[i] >= 120 * ONE_PIXEL)
                        sprite_turn_off(sprites[i]);

                    break;
                }

                break;
            }

            break;

        /* Bowser: the same flight; when he falls he drops, then flies off to the right */
        case CREDITS_BOWSER:
            switch (spriteAction[i])
            {
            case FLYER_LEFT:
                spriteX[i] -= 0x40;
                break;

            case FLYER_STOPS_ACTING:
                if (sprites[i]->anim == 3 && sprites[i]->animDone)
                    sprite_set_anim(sprites[i], 0, 0, NULL, 0);

                break;

            case FLYER_ACTS:
                if (sprites[i]->anim == 0)
                    sprite_set_anim(sprites[i], 3, 0, NULL, 0);

                break;

            case FLYER_LEFT_DOWN:
                spriteX[i] -= 0x40;
                spriteY[i] += 0x19;
                break;

            case FLYER_RIGHT_UP:
                spriteX[i] += 0x80;
                spriteY[i] -= 0x33;
                break;

            case BOWSER_FALLS:
                switch (sprites[i]->anim)
                {
                case 0:
                case 1:
                case 2:
                case 3:
                    sprite_set_anim(sprites[i], 4, 0, NULL, 0);
                    spriteX[i] += 47 * ONE_PIXEL;
                    break;

                case 4:
                    if (sprites[i]->animDone)
                        sprite_set_anim(sprites[i], 5, 0, NULL, 0);

                    break;

                case 5:
                    spriteY[i] += ONE_PIXEL;

                    if (spriteY[i] >= 120 * ONE_PIXEL)
                    {
                        sprite_set_anim(sprites[i], 6, 0, NULL, 0);
                        sprites[i]->endMode = ANIM_VANISH;
                    }

                    break;

                case 6:
                    spriteX[i] += 0x80;
                    if (spriteX[i] >= 248 * ONE_PIXEL)
                        sprite_turn_off(sprites[i]);

                    break;
                }

                break;
            }

            break;

        /* the castle, the sun, the moon and others drift to the right, one step a frame */
        case CREDITS_CASTLE:
            spriteX[i] += 0x80;
            break;

        case CREDITS_SUN:
            spriteX[i] += 0x80;
            break;

        case CREDITS_SUN_IN_SEA:
            spriteX[i] += 0x80;
            break;

        case CREDITS_MOON:
            spriteX[i] += 0x80;
            break;

        /* the clouds come down to their place; they stay still on the screen while the picture scrolls */
        case CREDITS_CLOUDS_TOP:
            if (spriteY[i] < 24 * ONE_PIXEL)
                spriteY[i] += 0x40;

            dy = -scrollY;
            break;

        /* the clouds from the left drift in to their place */
        case CREDITS_CLOUDS_LEFT1:
        case CREDITS_CLOUDS_LEFT2:
            if (spriteX[i] < 8 * ONE_PIXEL)
                spriteX[i] += 0x40;

            dy = -scrollY;
            break;

        /* the clouds from the right drift in to their place */
        case CREDITS_CLOUDS_RIGHT1:
        case CREDITS_CLOUDS_RIGHT2:
            if (spriteX[i] > 232 * ONE_PIXEL)
                spriteX[i] -= 0x40;

            dy = -scrollY;
            break;

        /* the toad walks to the right, a little faster if his action says so */
        case CREDITS_TOAD:
            spriteX[i] += 0x80;
            if (spriteAction[i] == TOAD_FASTER)
                spriteX[i] += ONE_PIXEL;

            break;

        case CREDITS_TOADS:
            spriteX[i] += 0x80;
            break;

        /* the fish move to the right */
        case CREDITS_FISH_FIRST ... CREDITS_FISH_LAST:
            spriteX[i] += 0x80;
            break;

        case CREDITS_WALKERS1:
        case CREDITS_WALKERS2:
            spriteX[i] += 0x80;
            break;

        /* Boo flies in, turns, and vanishes in a fade */
        case CREDITS_BOO:
            switch (spriteAction[i])
            {
            case BOO_FLIES:
                spriteX[i] += 0x80;
                break;

            /* Boo turns round in three pictures, and keeps moving */
            case BOO_TURNS:
                spriteX[i] += 0x80;

                if (sprites[i]->anim == 0)
                {
                    sprite_set_anim(sprites[i], 1, 0, NULL, 0);
                }
                else if (sprites[i]->anim == 1)
                {
                    if (sprites[i]->animDone)
                        sprite_set_anim(sprites[i], 2, 0, NULL, 0);
                }
                else if (sprites[i]->anim == 2)
                {
                    spriteX[i] += 0x80;
                }

                break;

            /* Boo vanishes, and the layers blend back to the picture */
            case BOO_VANISHES:
                if (sprites[i]->anim == 2)
                {
                    sprite_set_anim(sprites[i], 3, 0, NULL, 0);
                }
                else if (sprites[i]->anim == 3 && sprites[i]->animDone)
                {
                    sprite_set_anim(sprites[i], 4, 0, NULL, 0);
                    sprites[i]->objMode = OBJ_MODE_BLEND;

                    gBgRequestPtr->aBg0 = 0;
                    gBgRequestPtr->aBg1 = 0;
                    gBgRequestPtr->aBg2 = 0;
                    gBgRequestPtr->aBg3 = 0;
                    gBgRequestPtr->aObj = 0;
                    gBgRequestPtr->aBd = 0;
                    gBgRequestPtr->effect = BLEND_ALPHA;

                    gBgRequestPtr->bBg0 = 1;
                    gBgRequestPtr->bBg1 = 1;
                    gBgRequestPtr->bBg2 = 1;
                    gBgRequestPtr->bBg3 = 1;
                    gBgRequestPtr->bObj = 0;
                    gBgRequestPtr->bBd = 0;

                    gBgRequestPtr->eva = 16;
                    gBgRequestPtr->evb = 0;
                    blend = CREDITS_BLEND_SPRITE_OUT;
                    blendLeft = blendFrames = 60;
                }

                break;
            }

            break;

        /* the Yoshis stay still on the screen while the picture scrolls */
        case CREDITS_YOSHI_FIRST ... CREDITS_YOSHI_LAST:
            dy = -scrollY;
            break;

        case CREDITS_THE_END2:
            break;

        /* the lamps and beams move to the right by one pixel a frame */
        case CREDITS_LAMP1:
        case CREDITS_LAMP2:
        case CREDITS_LAMP3:
            spriteX[i] += ONE_PIXEL;
            break;

        case CREDITS_BEAM1:
        case CREDITS_BEAM2:
        case CREDITS_BEAM3:
            spriteX[i] += ONE_PIXEL;
            break;

        /* a firework: it plays its rise and burst sounds, then goes back to the start */
        case CREDITS_FIREWORK_FIRST ... CREDITS_FIREWORK_LAST:
            if (sprites[i]->anim != 0)
            {
                if (sprites[i]->animTime / 16 == 1)
                {
                    play_sound(SE_FIREWORK_RISE, -1);
                }
                else if (sprites[i]->animTime / 16 == gCreditsFireworkBursts[sprites[i]->anim - 1])
                {
                    play_sound(SE_FIREWORK_BURST, -1);
                }

                if (sprites[i]->animDone)
                    sprite_set_anim(sprites[i], 0, 0, NULL, 0);
            }

            dy = -scrollY;
            break;

        /* Hermie walks right; while he acts he changes pictures */
        case CREDITS_HERMIE:
            spriteX[i] += 0x80;

            if (spriteAction[i] == HERMIE_ACTS)
            {
                Sprite *s = sprites[i];

                if (s->anim == 0 || s->anim == 3)
                    sprite_set_anim(s, s->anim + 1, 0, NULL, 0);
                else if ((s->anim == 1 || s->anim == 4) && s->animDone)
                    sprite_set_anim(s, s->anim + 1, 0, NULL, 0);
            }

            break;

        /* the surfers ride to the right; when they fall, they go down in three steps */
        case CREDITS_SURFER1:
        case CREDITS_SURFER2:
        case CREDITS_SURFER3:
            spriteX[i] += 0x80;

            switch (spriteAction[i])
            {
            case SURFER_AHEAD:
                spriteX[i] -= ONE_PIXEL;
                break;

            /* a surfer falls: a picture change, then he drops, then he drifts on */
            case SURFER_FALLS:
            {
                Sprite *s = sprites[i];
                u8 phase = s->anim % 3;

                if (phase == 0)
                {
                    sprite_set_anim(s, s->anim + 1, 0, NULL, 0);
                }
                else if (phase == 1)
                {
                    spriteY[i] += 0x40;

                    if (s->animDone)
                    {
                        sprite_set_anim(s, s->anim + 1, 0, NULL, 0);
                        sprites[i]->depth = 0;
                    }
                }
                else if (phase == 2)
                {
                    spriteX[i] += ONE_PIXEL;
                }

                break;
            }
            }

            break;

        /* the bird: it stays, flies left, or turns back */
        case CREDITS_BIRD:
            switch (spriteAction[i])
            {
            case BIRD_STAYS:
                break;

            case BIRD_LEFT:
                spriteX[i] -= 0x40;
                break;

            case BIRD_TURNS_BACK:
                spriteX[i] += 0x80;

                if (sprites[i]->anim == 0)
                    sprite_set_anim(sprites[i], 1, 0, NULL, 0);
                else if (sprites[i]->anim == 1 && sprites[i]->animDone)
                    sprite_set_anim(sprites[i], 2, 0, NULL, 0);

                break;
            }

            break;

        /* Peasley: flies to the right, poses, and leaves */
        case CREDITS_PEASLEY:
            switch (spriteAction[i])
            {
            case PEASLEY_FLIES:
                spriteX[i] += 0xC0;
                break;

            /* the pose goes through two pictures in turn */
            case PEASLEY_POSES:
                if (sprites[i]->anim == 0)
                    sprite_set_anim(sprites[i], 1, 0, NULL, 0);
                if (sprites[i]->anim == 1 && sprites[i]->animDone)
                    sprite_set_anim(sprites[i], 2, 0, NULL, 0);

                break;

            /* the pose ends: back to the first picture after the last one */
            case PEASLEY_POSE_ENDS:
                if (sprites[i]->anim == 2)
                    sprite_set_anim(sprites[i], 3, 0, NULL, 0);
                if (sprites[i]->anim == 3 && sprites[i]->animDone)
                    sprite_set_anim(sprites[i], 0, 0, NULL, 0);

                break;

            /* Peasley leaves to the right */
            case PEASLEY_LEAVES:
                spriteX[i] += 0x80;
                if (sprites[i]->anim == 0)
                    sprite_set_anim(sprites[i], 4, 0, NULL, 0);

                break;
            }

            break;
        }

        /* the sprite is placed, with the offset of the picture */
        sprites[i]->x = (spriteX[i] + dx) / 256;
        sprites[i]->y = (spriteY[i] + dy) / 256;
    }
}

/* ==========================================================================
 * Drawing the sprites and the sparks of the credits
 * ========================================================================== */

/* Draws the credits' sprites, and one for each spark that has frames left. */
void CreditsDrawTask::run()
{
    Credits *credits = (Credits *)parent;
    ObjListHead *list;
    CreditsSpark *spark;
    OamNode *sprite;
    s32 i;

    /* the sprites of the task are drawn first, then the sparks */
    sprites_draw();
    u16 *oamPos = gSys.oamCur;
    spark = credits->sparks;
    list = &gObjLists;
    sprite = list->oamCur;

    for (i = 0; i < CREDITS_SPARKS; i++, spark++)
    {
        if (spark->frames != 0)
        {
            /* each frame counts down; every six frames the spark's picture changes */
            spark->frames--;
            sprite->attr0 = spark->y;
            sprite->attr1 = spark->x;
            sprite->attr2 = (CREDITS_SPARK_LAST_TILE - spark->frames / 6) | OAM_PALETTE(1);
            sprite->attr3 = 0;
            sprite->key = 1;
            sprite = sprite->next;
        }
    }

    /* the list is updated, then the sprites are sorted and written to the screen */
    list->oamCur = sprite;
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
    oamPos = gWriteOamNodes(gObjLists.oamNodes, oamPos);
    gSys.oamCur = oamPos;
}

/* ==========================================================================
 * The interrupt: the names and the bands
 * ========================================================================== */

/* Interrupt of the credits: moves the names and the bands, and starts the HBlank DMA that gives BG1 and
 * BG2 their offsets on each scanline. */
static void credits_vblank_irq(void)
{
    u16 *row;

    /* the names move up by half a pixel a frame */
    if (gCreditsTextStopped == 0)
    {
        gCreditsTextScroll += 128;
        REG_BUF_BG0VOFS = gCreditsTextScroll / 256 - 0x90;
    }

    /* the copy for each line is stopped first, then set up again at the end */
    REG_DMA0CNT_H = 0;

    /* the bands move, faster in the fast mode */
    if (gCreditsBands->on)
    {
        if (!gCreditsBands->fast)
        {
            gCreditsBands->scroll[0] -= 64;
            gCreditsBands->scroll[1] -= 32;
        }
        else
        {
            gCreditsBands->scroll[0] -= 128;
            gCreditsBands->scroll[1] -= 64;
            gCreditsBands->scroll[2] -= 128;
            gCreditsBands->scroll[3] -= 256;
        }
    }

    /* for each scanline: the offsets of the bands, or of the layers when no band applies */
    u8 scanline = 0;
    row = gCreditsBands->lines[0];

    /* each band covers some lines, up to its end */
    for (s32 band = 0; band < 4; band++)
    {
        u16 bandScroll = gCreditsBands->scroll[band] / 256;

        /* a layer in the bands scrolls with the band */
        u16 bg1Hofs = !gCreditsBands->onBg1 ? REG_BUF_BG1HOFS : bandScroll;
        u16 bg2Hofs = !gCreditsBands->onBg2 ? REG_BUF_BG2HOFS : bandScroll;
        s16 bandEnd = gCreditsBandEnds[band] - gCreditsBands->top;

        for (; scanline <= bandEnd; scanline++, row += 4)
        {
            row[0] = bg1Hofs;
            row[1] = REG_BUF_BG1VOFS;
            row[2] = bg2Hofs;
            row[3] = REG_BUF_BG2VOFS;
        }
    }

    /* the lines below the last band keep the layers' offsets */
    for (; scanline < SCREEN_HEIGHT; scanline++, row += 4)
    {
        row[0] = REG_BUF_BG1HOFS;
        row[1] = REG_BUF_BG1VOFS;
        row[2] = REG_BUF_BG2HOFS;
        row[3] = REG_BUF_BG2VOFS;
    }

    /* the first line's values go to the registers now */
    REG_BG1HOFS = gCreditsBands->lines[0][0];
    REG_BG1VOFS = gCreditsBands->lines[0][1];
    REG_BG2HOFS = gCreditsBands->lines[0][2];
    REG_BG2VOFS = gCreditsBands->lines[0][3];

    /* from now on the table is copied to the layers on each line */
    vu32 *dma = &REG_DMA0SAD;
    dma[0] = (u32)gCreditsBands->lines[1];
    dma[1] = (u32)&REG_BG1HOFS;
    dma[2] = DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, 2);
}

/* ==========================================================================
 * Leaving the credits
 * ========================================================================== */

Credits::~Credits()
{
    sprites_free();
    delete textDriver;
    delete printer;
    delete[] textBuf;

    delete gCreditsBands;
    delete fader;
    delete map;
    delete drawTask;
}
