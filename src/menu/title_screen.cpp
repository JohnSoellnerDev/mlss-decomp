/* The logos at the start of the game, the title screen with the menu of the two games, and the serial port as
 * Mario Bros. needs it. */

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
#include "struct/bro_sprite.h"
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
#include "struct/vec.h"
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

/* The bros have landed on the logo and strike a pose. */
#define BRO_SPRITE_MARIO_POSE 0x100D

#define BRO_SPRITE_LUIGI_POSE 0x100E
#define SPRITE_DEVELOPER_LOGO 0x814F
#define SE_LOGO_LANDS         0x86
#define SE_LOGO               0xDD /* the word is spoken */

/* Logos.task.state */
enum LogoState
{
    LOGO_FALL,
    LOGO_SHAKE,
    LOGO_HOLD,
    LOGO_FADE_OUT,
    DEVELOPER_FADE_IN,
    DEVELOPER_HOLD,
    DEVELOPER_FADE_OUT
};

u8 gNintendoLogo[] = {
#include "data/menu/title_screen/gNintendoLogo.inc"
};

u8 gNintendoLogoMap[] = {
#include "data/menu/title_screen/gNintendoLogoMap.inc"
};

u8 gNintendoLogoPalette[] = {
#include "data/menu/title_screen/gNintendoLogoPalette.inc"
};

u8 gDeveloperLogoTiles[] = {
#include "data/menu/title_screen/gDeveloperLogoTiles.inc"
};

u8 gDeveloperLogoMap[] = {
#include "data/menu/title_screen/gDeveloperLogoMap.inc"
};

u8 gDeveloperLogoPalette[] = {
#include "data/menu/title_screen/gDeveloperLogoPalette.inc"
};

/* The clouds behind the title: groups of scanlines, each with its own speed. An HBlank DMA writes lineHofs to
 * the scroll register of BG1. */
struct TitleScroll
{
    s32 groupPos[5]; /* 24.8 */
    u16 lineHofs[160];
};

static TitleScroll *gTitleScroll;
static u32 sUnused[6]; /* nothing uses them */

u8 gTitleSkyCopyright[] = {
#include "data/menu/title_screen/gTitleSkyCopyright.inc"
};

u8 gTitleLogoTiles[] = {
#include "data/menu/title_screen/gTitleLogoTiles.inc"
};

u8 gTitleCopyrightMap[] = {
#include "data/menu/title_screen/gTitleCopyrightMap.inc"
};

u8 gTitleSkyMap[] = {
#include "data/menu/title_screen/gTitleSkyMap.inc"
};

u8 gTitleLogoMap[] = {
#include "data/menu/title_screen/gTitleLogoMap.inc"
};

u8 gTitlePalette[] = {
#include "data/menu/title_screen/gTitlePalette.inc"
};

u8 gTitlePaletteGbPlayer[] = {
#include "data/menu/title_screen/gTitlePaletteGbPlayer.inc"
};

#define TITLE_X      121
#define TITLE_Y      80
#define ENTRY_X      180
#define HERO_FLOOR_Y 140
#define HERO_MENU_X  64
#define WOBBLE_STEPS 17
#define ZOOM_SMALL   0x33

u8 gTitleEntryAnims[] = {
#include "data/menu/title_screen/gTitleEntryAnims.inc"
};

u16 gTitleSprites[] = {
#include "data/menu/title_screen/gTitleSprites.inc"
};

u16 gTitlePromptSprites[] = {
#include "data/menu/title_screen/gTitlePromptSprites.inc"
};

/* last scanline of each scroll group */
u8 gTitleScrollGroupEnds[] = {
#include "data/menu/title_screen/gTitleScrollGroupEnds.inc"
};

u8 gTitleFadeInNext[] = {
#include "data/menu/title_screen/gTitleFadeInNext.inc"
};

/* scaleX and scaleY of each frame */
s16 gTitleLogoWobble[2 * WOBBLE_STEPS] = {
#include "data/menu/title_screen/gTitleLogoWobble.inc"
};

/* scaleX and scaleY of each frame */
s16 gTitleZoom1Wobble[2 * WOBBLE_STEPS] = {
#include "data/menu/title_screen/gTitleZoom1Wobble.inc"
};

/* scaleX and scaleY of each frame */
s16 gTitleZoom2Wobble[2 * WOBBLE_STEPS] = {
#include "data/menu/title_screen/gTitleZoom2Wobble.inc"
};

s16 gTitleScoreY[] = {
#include "data/menu/title_screen/gTitleScoreY.inc"
};

s16 gTitlePhaseY[] = {
#include "data/menu/title_screen/gTitlePhaseY.inc"
};

static void title_irq_vblank(void);

/* Makes obj the task that draws the sprites of the logos. */
LogosDrawTask::LogosDrawTask(u8 prio, const char *tag) : Task(prio, tag) {}

/* Starts the logos. */
Logos::Logos(u32 prio, const char *tag) : Task(prio, tag)
{
    u8 *block;

    BG_PALETTE(0)[0] = RGB_WHITE;
    gSys.bgPalDirty = 1;
    REG_BUF_DISPCNT = 0;
    frame_update();

    drawTask = new (HEAP_IWRAM, "OPDR", false) LogosDrawTask(8, "OPDR");
    drawTask->parent = this;
    gUnpackTask = NULL;
    sprites_init(0, 0, 0, 128);

    ((struct {
        u8 lo2  : 2;
        u8 b2   : 1;
        u8 rest : 5;
    } *)&gObjLists)
        ->b2 = 1;

    mario = sprite_new(2, BRO_SPRITE_MARIO, 1, -1, -1, -1, -1);
    sprite_set_anim(mario, 12, -1, NULL, 0);
    mario->x = 80;
    mario->y = -35;
    mario->flipX = 1;

    luigi = sprite_new(2, BRO_SPRITE_LUIGI, 1, -1, -1, -1, -1);
    sprite_set_anim(luigi, 12, -1, NULL, 0);
    luigi->x = 160;
    luigi->y = -35;

    developer = sprite_new(7, SPRITE_DEVELOPER_LOGO, 1, -1, -1, -1, -1);
    sprite_set_anim(developer, 0, -1, NULL, 0);
    developer->x = 120;
    developer->y = 74;

    sprite_load_tiles(0, BRO_SPRITE_MARIO_POSE, -1, 1);
    sprite_load_tiles(0, BRO_SPRITE_LUIGI_POSE, -1, 1);
    marioX = 80 * ONE_PIXEL;
    marioY = -35 * ONE_PIXEL;
    luigiX = 160 * ONE_PIXEL;
    luigiY = -35 * ONE_PIXEL;

    block = new (HEAP_EWRAM, "CGDW", false) u8[2 * BG_CHAR_SIZE];
    gRamDecompressRoutine(gNintendoLogo, block);
    CpuFastCopy(block, BG_TILES(2, 0), read_packed_length(gNintendoLogo));
    CpuFastCopy(gNintendoLogoMap, BG_MAP(28), SCREEN_MAP_SIZE);
    CpuFastFill(0, BG_MAP(28) + SCREEN_MAP_SIZE, BG_MAP_SIZE - SCREEN_MAP_SIZE);

    gRamDecompressRoutine(gDeveloperLogoTiles, block);
    CpuFastCopy(block, BG_TILES(3, 0), read_packed_length(gDeveloperLogoTiles));
    CpuFastCopy(gDeveloperLogoMap, BG_MAP(29), SCREEN_MAP_SIZE);
    delete block;
    gUnpackTask = unpack_queue_run;

    /* What the title screen needs after a reset */
    ScoreRecord *record = save_record_get();
    gResetInfo.score = record->score;
    gResetInfo.phase = record->phase.bytes.reached;
    gResetInfo.bootMode = BOOT_NORMAL;
    gResetInfo.easySleep = gSaveFile->opts.easySleep;
    gResetInfo.autoSleep = gSaveFile->opts.autoSleep;
    gResetInfo.lang = gSaveFile->opts.lang;
    gResetInfo.gbPlayer = gSys.gbPlayer;

    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(28);
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 99;
    logoY = 99 * ONE_PIXEL;
    CpuFastCopy(gNintendoLogoPalette, BG_PALETTE(0), PALETTE_SIZE);
    BG_PALETTE(0)[0] = RGB_WHITE;
    gSys.bgPalDirty = ALL_PALETTES;

    sprite_turn_on(mario);
    sprite_turn_on(luigi);
    speedY = 0;
    gravity = 0x75;
    brosMove = 1;
    state = LOGO_FALL;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_OBJ_ON;
}

/* ==========================================================================
 * The logos: Nintendo's logo and the developer's
 * ========================================================================== */

/* Destructor of the logos (flags & 1: frees them too) */
Logos::~Logos()
{
    sprites_free();
    delete drawTask;
}

/* Runs the logos: moves the bros and Nintendo's logo, fades to the developer's, which a key skips, and goes
 * on to the title screen, or to the choice of the language when there is none yet. */
void Logos::run()
{
    switch (state)
    {
    case LOGO_FALL:
        marioY += speedY;
        luigiY += speedY;
        logoY -= speedY;
        speedY += gravity;

        /* the logo lands: it bounces and shakes */
        if (logoY <= 0)
        {
            timer = FADE_FRAMES;
            logoY = 0;
            speedY = -0x52C;
            play_sound(SE_LOGO_LANDS, -1);
            state = LOGO_SHAKE;
        }

        break;

    case LOGO_SHAKE:
        /* the shaking is wide at first, then small */
        if (timer > 10)
            logoY ^= 2 * ONE_PIXEL;
        else
            logoY ^= ONE_PIXEL;

        /* the shaking ends: the logo holds for 100 frames */
        if (--timer == 0)
        {
            timer = 100;
            REG_BUF_BG0VOFS = 0;
            state = LOGO_HOLD;
        }

        break;

    case LOGO_HOLD:
        /* the sound comes 20 frames into the hold */
        if (timer == 80)
            play_sound(SE_LOGO, -1);

        /* the hold is over: the screen fades to white */
        if (--timer == 0)
        {
            timer = FADE_FRAMES;
            REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
            REG_BUF_BLDY = 0;
            state = LOGO_FADE_OUT;
        }

        break;

    case LOGO_FADE_OUT:
        timer--;
        REG_BUF_BLDY = FADE_FRAMES - timer;

        /* the fade is done: the bros go, the developer's logo comes */
        if (timer == 0)
        {
            sprite_turn_off(mario);
            sprite_turn_off(luigi);
            CpuFastCopy(gDeveloperLogoPalette, BG_PALETTE(0), PALETTE_SIZE);
            gSys.bgPalDirty = ALL_PALETTES;

            REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(3) | BGCNT_SCREENBASE(29);
            sprite_turn_on(developer);
            developer->hold = 1;
            timer = FADE_FRAMES;
            state = DEVELOPER_FADE_IN;
        }

        break;

    case DEVELOPER_FADE_IN:
        timer--;
        REG_BUF_BLDY = timer;

        /* a key skips the developer's logo: it fades out */
        if (gSys.keys[KEY_SLOT_PAD].pressed & (A_BUTTON | B_BUTTON | START_BUTTON))
        {
            timer = FADE_FRAMES - timer;
            state = DEVELOPER_FADE_OUT;
            break;
        }

        /* the logo is shown fully: it waits 120 frames */
        if (timer == 0)
        {
            timer = 120;
            developer->hold = 0;
            developer->endMode = ANIM_HOLD_LAST;
            state = DEVELOPER_HOLD;
        }

        break;

    case DEVELOPER_HOLD:
        /* the logo waits for a key, or for the timer */
        if (!(gSys.keys[KEY_SLOT_PAD].pressed & (A_BUTTON | B_BUTTON | START_BUTTON)) && --timer != 0)
            break;

        timer = FADE_FRAMES;
        state = DEVELOPER_FADE_OUT;
        break;

    case DEVELOPER_FADE_OUT:
        timer--;
        REG_BUF_BLDY = FADE_FRAMES - timer;

        if (timer == 0)
        {
            delete this;

            /* no language chosen yet: the options menu asks for it, else the title */
            if (gSys.lang == LANG_NONE)
            {
                gSys.lang = 0;
                new (HEAP_IWRAM, "OPTN", false) OptionsMenu(8, "OPTN", 1);
            }
            else
            {
                new (HEAP_IWRAM, "OPEN", false) TitleScreen(8, "OPEN", TITLE_WITH_INTRO);
            }

            return;
        }

        break;
    }

    if (state <= LOGO_HOLD)
    {
        /* the bros run apart and fall to the floor */
        if (state != LOGO_FALL && brosMove)
        {
            marioX -= 0x180;
            luigiX += 0x180;
            marioY += speedY;
            luigiY += speedY;
            speedY += gravity;

            /* the bros land and take their pose */
            if (marioY >= 94 * ONE_PIXEL)
            {
                marioY = 94 * ONE_PIXEL;
                luigiY = 94 * ONE_PIXEL;

                sprite_change(mario, 2, BRO_SPRITE_MARIO_POSE, 1, -1, -1, -1, -1);
                sprite_set_anim(mario, 0, -1, NULL, 0);
                sprite_turn_on(mario);
                mario->flipX ^= 1;
                mario->endMode = ANIM_HOLD_LAST;

                sprite_change(luigi, 2, BRO_SPRITE_LUIGI_POSE, 1, -1, -1, -1, -1);
                sprite_set_anim(luigi, 0, -1, NULL, 0);
                sprite_turn_on(luigi);
                luigi->endMode = ANIM_HOLD_LAST;
                brosMove = 0;
            }
        }

        /* the logo's scroll follows its height; the bros are placed */
        REG_BUF_BG0VOFS = logoY / ONE_PIXEL;
        mario->x = marioX / ONE_PIXEL;
        mario->y = marioY / ONE_PIXEL;
        luigi->x = luigiX / ONE_PIXEL;
        luigi->y = luigiY / ONE_PIXEL;
    }

    sprites_step_anims();
}

/* Draws the sprites of the logos. */
void LogosDrawTask::run()
{
    u16 *oam = gSys.oamCur;

    sprites_draw();
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
    oam = gWriteOamNodes(gObjLists.oamNodes, oam);
    gSys.oamCur = oam;
}

/* ==========================================================================
 * Starting the title screen and its menu
 * ========================================================================== */

/* Starts the title screen (mode: TITLE_WITH_INTRO, or the entry that the cursor stands on). */
TitleScreen::TitleScreen(u32 prio, const char *tag, u32 mode) : Task(prio, tag)
{
    void *block;
    u8 *palette;

    /* the screen starts white and fades in */
    BG_PALETTE(0)[0] = RGB_WHITE;
    gSys.bgPalDirty = 1;
    REG_BUF_DISPCNT = 0;
    frame_update();
    gSys.keys[KEY_SLOT_PAD].interval = 8;

    /* What the title screen needs after a reset */
    ScoreRecord *record = save_record_get();
    gResetInfo.score = record->score;
    gResetInfo.phase = record->phase.bytes.reached;
    gResetInfo.bootMode = BOOT_NORMAL;
    gResetInfo.easySleep = gSaveFile->opts.easySleep;
    gResetInfo.autoSleep = gSaveFile->opts.autoSleep;
    gResetInfo.lang = gSaveFile->opts.lang;
    gResetInfo.gbPlayer = gSys.gbPlayer;

    /* the scrolling sky and the record */
    gTitleScroll = new (HEAP_IWRAM, "ORST", true) TitleScroll;
    this->record = new (HEAP_IWRAM, "OPDR", false) TitleRecord(8, "OPDR", gResetInfo.score, gResetInfo.phase);
    this->record->parent = this;

    /* with an entry given, the cursor stands on it; else on Play */
    cursor = mode != TITLE_WITH_INTRO ? mode - 1 : TITLE_MENU_PLAY;
    iconAnim = TITLE_ICON_COMES;
    timer = FADE_FRAMES;
    skipping = 0;
    canSkip = 1;
    parts[TITLE_PART_HERO] = TITLE_HERO_FALLS;

    /* the other parts rest until their turn */
    for (u32 i = 1; i < TITLE_PARTS; i++)
        parts[i] = TITLE_PART_RESTS;

    /* the title's tiles are unpacked into VRAM */
    gUnpackTask = NULL;
    block = new (HEAP_EWRAM, "CGDW", false) u8[2 * BG_CHAR_SIZE];
    gRamDecompressRoutine(gTitleSkyCopyright, block);
    CpuFastCopy(block, BG_TILES(0, 0), read_packed_length(gTitleSkyCopyright));
    gRamDecompressRoutine(gTitleLogoTiles, block);

    CpuFastCopy(block, BG_TILES(1, 0), read_packed_length(gTitleLogoTiles));
    CpuFastCopy(gTitleCopyrightMap, BG_MAP(24), SCREEN_MAP_SIZE);
    CpuFastCopy(gTitleSkyMap, BG_MAP(26), 2 * BG_MAP_SIZE);
    CpuFastCopy(gTitleLogoMap, BG_MAP(25), 39 * 32);
    delete block;

    /* the sprites of the title */
    sprites_init(0, 0, 0, 0);
    u16 *first = gTitlePromptSprites;
    u32 code = first[gSys.lang];
    u16 *tbl = gTitleSprites;
    sprites[TITLE_PROMPT] = sprite_new(0, code, tbl[1], -1, -1, -1, -1);
    sprite_set_anim(sprites[TITLE_PROMPT], 0, -1, NULL, 0);

    /* the cursor and the zoom pictures */
    for (u32 i = TITLE_CURSOR; i <= TITLE_ZOOM1; i++)
    {
        *(sprites + i) = sprite_new(0, tbl[i * 2], tbl[i * 2 + 1], -1, -1, -1, -1);
        sprite_set_anim(*(sprites + i), 0, -1, NULL, 0);
    }

    /* with the intro, the hero falls from the top */
    if (mode == TITLE_WITH_INTRO)
    {
        heroX = SCREEN_WIDTH / 2 * ONE_PIXEL;
        heroY = 0;
        heroSpeedY = 0x200;

        sprite_set_anim(sprites[TITLE_HERO], TITLE_ANIM_HERO_FALL, 0, NULL, 0);
        sprites[TITLE_HERO]->x = SCREEN_WIDTH / 2;
        sprites[TITLE_HERO]->y = 0;
        sprites[TITLE_HERO]->prio0 = 0;
        sprites[TITLE_HERO]->prio1 = 1;
        sprites[TITLE_HERO]->depth = 2;
        sprite_turn_on(sprites[TITLE_HERO]);
    }
    else
    {
        show_menu(mode);
    }

    gUnpackTask = unpack_queue_run;
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BUF_BLDY = FADE_FRAMES;

    /* the sky is on BG1, the logo on BG2 (turned by the affine), the copyright on BG0 */
    REG_BUF_BG0CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(24);
    REG_BUF_BG1CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(26) | BGCNT_TXT512x256;
    REG_BUF_BG2CNT =
        BGCNT_PRIORITY(0) | BGCNT_CHARBASE(1) | BGCNT_256COLOR | BGCNT_SCREENBASE(25) | BGCNT_TXT512x256;
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 0;
    REG_BUF_BG1HOFS = 0;
    REG_BUF_BG1VOFS = 0;

    /* the palette depends on the Game Boy Player */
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

    /* the intro shows only the sky; the menu shows all layers */
    if (mode == TITLE_WITH_INTRO)
    {
        fadeNext = 0;
        REG_BUF_DISPCNT |= DISPCNT_MODE_1 | DISPCNT_OBJ_1D_MAP | DISPCNT_BG1_ON | DISPCNT_OBJ_ON;
    }
    else
    {
        fadeNext = 2;
        REG_BUF_DISPCNT |= DISPCNT_MODE_1 | DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON |
                           DISPCNT_BG2_ON | DISPCNT_OBJ_ON;
    }
}

/* Puts everything where the intro would have left it, for one who skips it. */
void TitleScreen::end_intro()
{
    sprite_turn_off(sprites[TITLE_ZOOM2]);
    sprite_set_anim(sprites[TITLE_ZOOM1], 0, 0, NULL, 0);
    sprites[TITLE_ZOOM1]->x = TITLE_X;
    sprites[TITLE_ZOOM1]->y = TITLE_Y;
    sprites[TITLE_ZOOM1]->scaleX = 0x100;
    sprites[TITLE_ZOOM1]->scaleY = 0x100;
    sprites[TITLE_ZOOM1]->prio0 = 0;
    sprites[TITLE_ZOOM1]->prio1 = 0;
    sprites[TITLE_ZOOM1]->depth = 2;
    sprite_turn_on(sprites[TITLE_ZOOM1]);

    /* the hero stands still on the floor, as the intro ends */
    sprite_set_anim(sprites[TITLE_HERO], TITLE_ANIM_HERO_STAND, 0, NULL, 0);
    sprites[TITLE_HERO]->x = SCREEN_WIDTH / 2;
    sprites[TITLE_HERO]->y = HERO_FLOOR_Y;
    sprites[TITLE_HERO]->prio0 = 0;
    sprites[TITLE_HERO]->prio1 = 1;
    sprites[TITLE_HERO]->depth = 2;
    sprites[TITLE_HERO]->hold = 1;
    sprite_turn_on(sprites[TITLE_HERO]);

    /* the hero is placed, and the intro can no longer be skipped */
    heroX = SCREEN_WIDTH / 2 * ONE_PIXEL;
    heroY = HERO_FLOOR_Y * ONE_PIXEL;
    canSkip = 0;

    REG_BUF_BG2HOFS = 0;
    REG_BUF_BG2VOFS = 0;
    REG_BUF_BG2PA = 0x100;
    REG_BUF_BG2PB = 0;
    REG_BUF_BG2PC = 0;
    REG_BUF_BG2PD = 0x100;
    REG_BUF_BG2X = 0;
    REG_BUF_BG2Y = 0;

    /* background 0 is turned on, with the title's picture */
    REG_BUF_BG0CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(24);
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 0;
    REG_BUF_DISPCNT |= DISPCNT_BG0_ON;

    zooms[0].y = 0;
    zooms[0].scaleX = 0x100;
    zooms[0].scaleY = 0x100;
    parts[TITLE_PART_HERO] = TITLE_PART_RESTS;
}

/* Shows the menu at once, with the cursor on `entry`, when one comes back to the title. */
void TitleScreen::show_menu(u32 entry)
{
    /* the zoom and the prompt are hidden */
    sprite_turn_off(sprites[TITLE_ZOOM2]);
    sprite_turn_off(sprites[TITLE_PROMPT]);

    /* the three entries are shown at once */
    for (s32 i = 0; i < 3; i++)
    {
        sprite_set_anim(sprites[TITLE_ENTRIES + i], gTitleEntryAnims[gSys.lang * 3 + i], 0, NULL, 0);
        sprites[TITLE_ENTRIES + i]->x = ENTRY_X;
        sprites[TITLE_ENTRIES + i]->y = 100 + i * 20;
        sprite_turn_on(sprites[TITLE_ENTRIES + i]);
    }

    /* the cursor stands next to the entry */
    sprite_set_anim(sprites[TITLE_CURSOR], TITLE_ANIM_CURSOR_RESTS, 0, NULL, 0);
    sprites[TITLE_CURSOR]->x = 112;
    sprites[TITLE_CURSOR]->y = 92 + cursor * 20;
    sprite_turn_on(sprites[TITLE_CURSOR]);
    sprite_set_anim(sprites[TITLE_ZOOM1], 0, 0, NULL, 0);
    sprites[TITLE_ZOOM1]->x = TITLE_X;
    sprites[TITLE_ZOOM1]->y = TITLE_Y;

    /* the title is shown at full size */
    sprites[TITLE_ZOOM1]->scaleX = 0x100;
    sprites[TITLE_ZOOM1]->scaleY = 0x100;
    sprites[TITLE_ZOOM1]->prio0 = 0;
    sprites[TITLE_ZOOM1]->prio1 = 0;
    sprites[TITLE_ZOOM1]->depth = 2;
    sprite_turn_on(sprites[TITLE_ZOOM1]);

    /* the hero stands at his place for the menu */
    sprite_set_anim(sprites[TITLE_HERO], TITLE_ANIM_HERO_HOLD, 0, NULL, 0);
    sprites[TITLE_HERO]->x = HERO_MENU_X;
    sprites[TITLE_HERO]->y = HERO_FLOOR_Y;
    sprites[TITLE_HERO]->prio0 = 0;
    sprites[TITLE_HERO]->prio1 = 1;
    sprites[TITLE_HERO]->depth = 2;
    sprite_turn_on(sprites[TITLE_HERO]);

    /* the icon shows the entry the cursor is on */
    sprite_set_anim(sprites[TITLE_ICON], (entry - 1) * 3 + TITLE_ICON_STAYS, 0, NULL, 0);
    sprites[TITLE_ICON]->x = HERO_MENU_X;
    sprites[TITLE_ICON]->y = HERO_FLOOR_Y;
    sprites[TITLE_ICON]->prio0 = 1;
    sprites[TITLE_ICON]->depth = 1;
    sprite_turn_on(sprites[TITLE_ICON]);
    iconAnim = TITLE_ICON_STAYS;

    /* a window covers the screen from line 144 down */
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

    /* BG2: no scroll and no turn */
    REG_BUF_BG2HOFS = 0;
    REG_BUF_BG2VOFS = 0;
    REG_BUF_BG2PA = 0x100;
    REG_BUF_BG2PB = 0;
    REG_BUF_BG2PC = 0;
    REG_BUF_BG2PD = 0x100;
    REG_BUF_BG2X = 0;
    REG_BUF_BG2Y = 0;

    /* the logo's zoom state starts at full size */
    zooms[0].y = 0;
    zooms[0].scaleX = 0x100;
    zooms[0].scaleY = 0x100;
    sio_start_multi();
}

/* ==========================================================================
 * The VBlank callback: clouds and scroll
 * ========================================================================== */

/* VBlank callback: moves the clouds, fills in the scroll position of every scanline, and starts the DMA. */
static void title_irq_vblank(void)
{
    TitleScroll *scroll = gTitleScroll;

    scroll->groupPos[0] -= 64;
    scroll->groupPos[1] -= 128;
    scroll->groupPos[2] -= 64;
    scroll->groupPos[3] -= 32;
    u8 lineNo = 0;
    u16 *line = scroll->lineHofs;

    for (s32 group = 0; group < 5; group++)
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
    DMA_START(0, &gTitleScroll->lineHofs[1], REG_ADDR_BG1HOFS, DMA_EACH_HBLANK(DMA_DEST_FIXED, 1));
}

/* Destructor of the title screen (flags & 1: frees it too) */
TitleScreen::~TitleScreen()
{
    DmaStop(0);
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
    delete record;
    delete gTitleScroll;
    sprites_free();
    BG_PALETTE(0)[0] = RGB_WHITE;

    gSys.bgPalDirty |= 1;
    REG_BUF_DISPCNT = 0;
    gSys.keys[KEY_SLOT_PAD].interval = 2;
    frame_update();
}

/* ==========================================================================
 * The title screen, one frame: intro to menu
 * ========================================================================== */

/* Runs the title screen: the intro where the parts of the title fly in, "press start", the menu, and what
 * was chosen. */
void TitleScreen::run()
{
    sprites_step_anims();

    switch (state)
    {
    /* the screen fades in; then the next state is read from the table */
    case TITLE_FADE_IN:
        timer--;
        REG_BUF_BLDY = timer;

        if (timer == 0)
        {
            state = gTitleFadeInNext[fadeNext];
            if (state == TITLE_WAIT)
                timer = 60;
        }

        break;

    case TITLE_INTRO:
    {
        s32 i;

        /* each part of the title flies in on its own track */
        for (i = 0; i < TITLE_PARTS; i++)
        {
            if (parts[i] < 0)
                continue;

            /* each part of the title has its own steps */
            switch (i)
            {
            case TITLE_PART_HERO:
                switch (parts[TITLE_PART_HERO])
                {
                /* the hero falls to the floor */
                case TITLE_HERO_FALLS:
                    heroY += heroSpeedY;
                    heroSpeedY += 32;

                    if (heroY >= HERO_FLOOR_Y * ONE_PIXEL)
                    {
                        heroY = HERO_FLOOR_Y * ONE_PIXEL;
                        sprite_set_anim(sprites[TITLE_HERO], TITLE_ANIM_HERO_LAND, 0, NULL, 0);
                        sprites[TITLE_HERO]->endMode = ANIM_HOLD_LAST;
                        parts[TITLE_PART_HERO] = TITLE_HERO_LANDS;
                    }

                    break;

                case TITLE_HERO_LANDS:
                    if (sprites[TITLE_HERO]->animDone)
                    {
                        sprite_set_anim(sprites[TITLE_HERO], TITLE_ANIM_HERO_STAND, 0, NULL, 0);
                        sprites[TITLE_HERO]->endMode = ANIM_HOLD_LAST;
                        parts[TITLE_PART_HERO] = TITLE_HERO_LANDS_2;
                    }

                    break;

                case TITLE_HERO_LANDS_2:
                    if (sprites[TITLE_HERO]->animDone)
                    {
                        sprite_set_anim(sprites[TITLE_HERO], TITLE_ANIM_HERO_SWING, 0, NULL, 0);
                        sprites[TITLE_HERO]->endMode = ANIM_HOLD_LAST;
                        parts[TITLE_PART_HERO] = TITLE_HERO_LANDS_3;
                    }

                    break;

                case TITLE_HERO_LANDS_3:
                    if (sprites[TITLE_HERO]->animDone)
                    {
                        /* the hero holds; the logo starts as a small picture */
                        sprite_set_anim(sprites[TITLE_HERO], TITLE_ANIM_HERO_HOLD, 0, NULL, 0);
                        REG_BUF_DISPCNT |= DISPCNT_BG2_ON;
                        zooms[0].t = 0xA00;
                        zooms[0].y = 145 * ONE_PIXEL;
                        zooms[0].scaleX = ZOOM_SMALL;
                        zooms[0].scaleY = ZOOM_SMALL;

                        affSrc.texX = 120 * ONE_PIXEL;
                        affSrc.texY = 64 * ONE_PIXEL;
                        affSrc.scrX = 120;
                        affSrc.scrY = 64;
                        affSrc.sx = 0x100;
                        affSrc.sy = 0x100;
                        affSrc.alpha = 0;

                        parts[TITLE_PART_HERO] = TITLE_HERO_THROWS;
                        parts[TITLE_PART_LOGO] = 0;
                        frame = 0;
                    }

                    break;

                case TITLE_HERO_THROWS:
                    if (frame < U16_MAX)
                    {
                        switch (frame)
                        {
                        /* frame 32: the first piece of the title is thrown in */
                        case 32:
                            zooms[1].t = 2470;
                            zooms[1].y = 146 * ONE_PIXEL;
                            zooms[1].scaleX = ZOOM_SMALL;
                            zooms[1].scaleY = ZOOM_SMALL;

                            sprite_set_anim(sprites[TITLE_ZOOM1], 0, 0, NULL, 0);
                            sprites[TITLE_ZOOM1]->x = TITLE_X;
                            sprites[TITLE_ZOOM1]->y = 146;
                            sprites[TITLE_ZOOM1]->scaleX = ZOOM_SMALL;
                            sprites[TITLE_ZOOM1]->scaleY = ZOOM_SMALL;

                            sprites[TITLE_ZOOM1]->prio0 = 1;
                            sprites[TITLE_ZOOM1]->prio1 = 1;
                            sprites[TITLE_ZOOM1]->depth = 0;
                            sprite_turn_on(sprites[TITLE_ZOOM1]);
                            parts[TITLE_PART_ZOOM1] = 0;
                            break;

                        /* frame 64: the second piece follows */
                        case 64:
                            zooms[2].t = 1945;
                            zooms[2].y = 143 * ONE_PIXEL;
                            zooms[2].scaleX = ZOOM_SMALL;
                            zooms[2].scaleY = ZOOM_SMALL;

                            sprite_set_anim(sprites[TITLE_ZOOM2], 0, 0, NULL, 0);
                            sprites[TITLE_ZOOM2]->x = 118;
                            sprites[TITLE_ZOOM2]->y = 143;
                            sprites[TITLE_ZOOM2]->scaleX = ZOOM_SMALL;
                            sprites[TITLE_ZOOM2]->scaleY = ZOOM_SMALL;

                            sprites[TITLE_ZOOM2]->prio0 = 1;
                            sprites[TITLE_ZOOM2]->prio1 = 1;
                            sprites[TITLE_ZOOM2]->depth = 0;
                            sprite_turn_on(sprites[TITLE_ZOOM2]);
                            parts[TITLE_PART_ZOOM2] = 0;
                            break;
                        }

                        frame++;
                    }

                    break;

                case TITLE_HERO_ENDS:
                    if (sprites[TITLE_HERO]->animDone)
                    {
                        /* the hero stands; the second piece goes away */
                        sprite_set_anim(sprites[TITLE_HERO], TITLE_ANIM_HERO_STAND, 0, NULL, 0);
                        sprites[TITLE_HERO]->hold = 1;
                        sprite_turn_off(sprites[TITLE_ZOOM2]);

                        parts[TITLE_PART_HERO] = TITLE_PART_RESTS;
                        REG_BUF_BG0CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(24);
                        REG_BUF_BG0HOFS = 0;
                        REG_BUF_BG0VOFS = 0;
                        REG_BUF_DISPCNT |= DISPCNT_BG0_ON;

                        /* without a skip: the title waits 60 frames, then the prompt comes */
                        if (!skipping)
                        {
                            timer = 60;
                            state = TITLE_WAIT;
                        }
                    }

                    break;
                }

                /* the hero sprite follows his position */
                sprites[TITLE_HERO]->x = heroX / 256;
                sprites[TITLE_HERO]->y = heroY / 256;
                break;

            case TITLE_PART_LOGO:
                switch (parts[TITLE_PART_LOGO])
                {
                /* the logo grows to full size, then wobbles */
                case 0:
                    zooms[0].t -= 98;
                    zooms[0].y -= zooms[0].t;
                    zooms[0].scaleX += 5;
                    zooms[0].scaleY = zooms[0].scaleX;

                    if (zooms[0].scaleX >= 0x100)
                    {
                        REG_BUF_BG2CNT = BGCNT_PRIORITY(1) | BGCNT_CHARBASE(1) | BGCNT_256COLOR |
                                         BGCNT_SCREENBASE(25) | BGCNT_TXT512x256;
                        zooms[0].scaleX = 0x100;
                        parts[TITLE_PART_LOGO] = 1;
                        zooms[0].t = 0;
                    }

                    break;

                /* the logo wobbles, step by step, through a table */
                case 1:
                    zooms[0].scaleX = gTitleLogoWobble[zooms[0].t * 2];
                    zooms[0].scaleY = gTitleLogoWobble[zooms[0].t * 2 + 1];
                    if (++zooms[0].t == sizeof(gTitleLogoWobble) / (2 * sizeof(gTitleLogoWobble[0])))
                        parts[TITLE_PART_LOGO] = TITLE_PART_RESTS;

                    break;
                }

                /* the logo is turned on the screen with the zoom */
                affSrc.sx = DIV(0x100 * 256, zooms[0].scaleX);
                affSrc.sy = DIV(0x100 * 256, zooms[0].scaleY);
                affSrc.scrY = zooms[0].y / ONE_PIXEL;
                bg_affine_set(&affSrc, &affDst, 1);

                /* the affine values go to the screen's buffer */
                REG_BUF_BG2PA = affDst.pa;
                REG_BUF_BG2PB = affDst.pb;
                REG_BUF_BG2PC = affDst.pc;
                REG_BUF_BG2PD = affDst.pd;
                REG_BUF_BG2X = affDst.dx;
                REG_BUF_BG2Y = affDst.dy;
                break;

            case TITLE_PART_ZOOM1:
                switch (parts[TITLE_PART_ZOOM1])
                {
                case 0:
                    zooms[1].t -= 98;
                    zooms[1].y -= zooms[1].t;
                    zooms[1].scaleX += 5;
                    zooms[1].scaleY = zooms[1].scaleX;

                    if (zooms[1].scaleX >= 0x100)
                    {
                        zooms[1].scaleX = 0x100;
                        parts[TITLE_PART_ZOOM1] = 1;
                        zooms[1].t = 0;
                    }

                    break;

                case 1:
                    zooms[1].scaleX = gTitleZoom1Wobble[zooms[1].t * 2];
                    zooms[1].scaleY = gTitleZoom1Wobble[zooms[1].t * 2 + 1];
                    if (++zooms[1].t == sizeof(gTitleZoom1Wobble) / (2 * sizeof(gTitleZoom1Wobble[0])))
                        parts[TITLE_PART_ZOOM1] = TITLE_PART_RESTS;

                    break;
                }

                /* the piece is placed and scaled like the zoom */
                sprites[TITLE_ZOOM1]->y = zooms[1].y / ONE_PIXEL;
                sprites[TITLE_ZOOM1]->scaleX = zooms[1].scaleX;
                sprites[TITLE_ZOOM1]->scaleY = zooms[1].scaleY;
                break;

            case TITLE_PART_ZOOM2:
                switch (parts[TITLE_PART_ZOOM2])
                {
                case 0:
                    zooms[2].t -= 98;

                    /* the second piece changes its layer when its fall ends */
                    if (zooms[2].t < 0)
                    {
                        Sprite *sprite = sprites[TITLE_ZOOM2];

                        sprite->prio1 = 0;
                        sprite->prio0 = 0;
                    }

                    zooms[2].y -= zooms[2].t;
                    zooms[2].scaleX += 5;
                    zooms[2].scaleY = zooms[2].scaleX;

                    if (zooms[2].scaleX >= 0x100)
                    {
                        zooms[2].scaleX = 0x100;
                        parts[TITLE_PART_ZOOM2] = 1;
                        zooms[2].t = 0;
                    }

                    break;

                case 1:
                    zooms[2].scaleX = gTitleZoom2Wobble[zooms[2].t * 2];
                    zooms[2].scaleY = gTitleZoom2Wobble[zooms[2].t * 2 + 1];

                    /* the wobble ends: the hero walks back, and the title can no longer be skipped */
                    if (++zooms[2].t == sizeof(gTitleZoom2Wobble) / (2 * sizeof(gTitleZoom2Wobble[0])))
                    {
                        sprite_set_anim(sprites[TITLE_HERO], TITLE_ANIM_HERO_BACK, 0, NULL, 0);
                        parts[TITLE_PART_HERO] = TITLE_HERO_ENDS;
                        canSkip = 0;
                        parts[TITLE_PART_ZOOM2] = TITLE_PART_RESTS;
                    }

                    break;
                }

                sprites[TITLE_ZOOM2]->y = zooms[2].y / ONE_PIXEL;
                sprites[TITLE_ZOOM2]->scaleX = zooms[2].scaleX;
                sprites[TITLE_ZOOM2]->scaleY = zooms[2].scaleY;
                break;
            }
        }

        if (!skipping)
        {
            /* a press skips the intro, as long as it can be skipped */
            if (canSkip &&
                (gSys.keys[KEY_SLOT_PAD].pressed & (A_BUTTON | B_BUTTON | SELECT_BUTTON | START_BUTTON)))
            {
                skipping = 1;
                timer = FADE_FRAMES;
            }
        }
        else
        {
            /* the skipped intro fades to the next state */
            timer--;
            REG_BUF_BLDY = FADE_FRAMES - timer;

            if (timer == 0)
            {
                state = TITLE_FADE_IN;
                fadeNext = 1;
                timer = FADE_FRAMES;
                end_intro();
                REG_BUF_DISPCNT |= DISPCNT_MODE_1 | DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON |
                                   DISPCNT_BG2_ON | DISPCNT_OBJ_ON;
            }
        }

        break;
    }

    case TITLE_WAIT:
        /* after the wait, the prompt 'press start' appears */
        if (--timer == 0)
        {
            promptY = 120 * ONE_PIXEL;
            sprite_set_anim(sprites[TITLE_PROMPT], 0, 0, NULL, 0);
            sprites[TITLE_PROMPT]->x = SCREEN_WIDTH / 2;
            sprites[TITLE_PROMPT]->y = 120;
            sprites[TITLE_PROMPT]->prio0 = 0;
            sprites[TITLE_PROMPT]->prio1 = 0;
            sprites[TITLE_PROMPT]->depth = 0;
            sprite_turn_on(sprites[TITLE_PROMPT]);

            state = TITLE_PRESS_START;
        }

        break;

    case TITLE_PRESS_START:
        /* A or START: the prompt falls away and the menu opens */
        if (gSys.keys[KEY_SLOT_PAD].pressed & (A_BUTTON | START_BUTTON))
        {
            promptSpeed = 0;
            parts[TITLE_PART_PROMPT] = TITLE_PROMPT_FALLS;
            heroSpeedX = 0;
            parts[TITLE_PART_HERO] = TITLE_HERO_LEAVES;
            play_sound(SE_MENU_CONFIRM, -1);
            state = TITLE_OPEN_MENU;
        }

        break;

    case TITLE_OPEN_MENU:
    {
        s32 i;

        /* the parts of the menu move in: the hero leaves, the cursor is thrown, the prompt falls */
        for (i = 0; i < TITLE_PARTS; i++)
        {
            if (parts[i] < 0)
                continue;

            switch (i)
            {
            case TITLE_PART_HERO:
                switch (parts[TITLE_PART_HERO])
                {
                /* the hero runs off to the side, and throws the cursor */
                case TITLE_HERO_LEAVES:
                    heroSpeedX -= 102;
                    heroX += heroSpeedX;
                    if (heroX <= 32 * ONE_PIXEL)
                    {
                        heroX = HERO_MENU_X * ONE_PIXEL;
                        sprite_set_anim(sprites[TITLE_HERO], TITLE_ANIM_HERO_THROW_CURSOR, 0, NULL, 0);
                        frame = 0;
                        parts[TITLE_PART_HERO] = TITLE_HERO_THROWS_CURSOR;
                    }

                    break;

                case TITLE_HERO_THROWS_CURSOR:
                    /* the hero's throw ends: he holds */
                    if (sprites[TITLE_HERO]->animDone)
                    {
                        sprite_set_anim(sprites[TITLE_HERO], TITLE_ANIM_HERO_HOLD, 0, NULL, 0);
                        parts[TITLE_PART_HERO] = TITLE_PART_RESTS;
                    }

                    if (frame < U16_MAX)
                    {
                        /* frame 15: the cursor is thrown up */
                        if (frame == 15)
                        {
                            cursorX = HERO_MENU_X * ONE_PIXEL;
                            cursorY = 130 * ONE_PIXEL;
                            cursorSpeedX = 0x180;
                            cursorSpeedY = 0x600;

                            sprite_set_anim(sprites[TITLE_CURSOR], TITLE_ANIM_CURSOR_THROWN, 0, NULL, 0);
                            sprites[TITLE_CURSOR]->x = HERO_MENU_X;
                            sprites[TITLE_CURSOR]->y = 130;
                            sprites[TITLE_CURSOR]->prio0 = 0;
                            sprites[TITLE_CURSOR]->prio1 = 0;
                            sprites[TITLE_CURSOR]->depth = 0;
                            sprite_turn_on(sprites[TITLE_CURSOR]);
                            parts[TITLE_PART_CURSOR] = 0;
                        }

                        frame++;
                    }

                    break;
                }

                sprites[TITLE_HERO]->x = heroX / 256;
                sprites[TITLE_HERO]->y = heroY / 256;
                break;

            case TITLE_PART_PROMPT:
                /* the prompt falls away */
                if (parts[TITLE_PART_PROMPT] == TITLE_PROMPT_FALLS)
                {
                    promptSpeed -= 98;
                    promptY -= promptSpeed;
                    if (promptY >= 176 * ONE_PIXEL)
                    {
                        sprite_turn_off(sprites[TITLE_PROMPT]);
                        parts[TITLE_PART_PROMPT] = TITLE_PART_RESTS;
                    }
                }

                sprites[TITLE_PROMPT]->y = promptY / 256;
                break;

            case TITLE_PART_CURSOR:
                switch (parts[TITLE_PART_CURSOR])
                {
                /* the cursor flies, then falls back to the floor and starts to climb */
                case TITLE_CURSOR_FLIES:
                    cursorSpeedY -= 98;
                    cursorY -= cursorSpeedY;
                    cursorX += cursorSpeedX;

                    if (cursorSpeedY < 0 && cursorY >= HERO_FLOOR_Y * ONE_PIXEL)
                    {
                        cursorY = HERO_FLOOR_Y * ONE_PIXEL;
                        row = 2;
                        parts[TITLE_PART_CURSOR] = TITLE_CURSOR_CLIMBS;
                    }

                    break;

                case TITLE_CURSOR_CLIMBS:
                    /* the cursor climbs from row to row; each entry appears as it is passed */
                    if (cursorY / ONE_PIXEL <= 92 + row * 20)
                    {
                        sprite_set_anim(sprites[TITLE_ENTRIES + row], gTitleEntryAnims[gSys.lang * 3 + row],
                                        0, NULL, 0);
                        sprites[TITLE_ENTRIES + row]->x = ENTRY_X;
                        sprites[TITLE_ENTRIES + row]->y = 100 + row * 20;
                        sprite_turn_on(sprites[TITLE_ENTRIES + row]);

                        if (row == 0)
                        {
                            sprite_set_anim(sprites[TITLE_CURSOR], TITLE_ANIM_CURSOR_ARRIVES, 0, NULL, 0);
                            parts[TITLE_PART_CURSOR] = TITLE_CURSOR_AT_ENTRY;
                        }
                        else
                        {
                            row--;
                        }
                    }

                    /* the cursor keeps climbing while it is not yet at the top */
                    if (parts[TITLE_PART_CURSOR] == TITLE_CURSOR_CLIMBS)
                        cursorY -= 0x600;

                    break;

                case 2:
                    /* at the top entry the icon and the window appear, and the menu is on */
                    if (sprites[TITLE_CURSOR]->animDone)
                    {
                        sprite_set_anim(sprites[TITLE_CURSOR], TITLE_ANIM_CURSOR_RESTS, 0, NULL, 0);
                        sprite_set_anim(sprites[TITLE_ICON], 0, 0, NULL, 0);
                        sprites[TITLE_ICON]->x = HERO_MENU_X;
                        sprites[TITLE_ICON]->y = HERO_FLOOR_Y;
                        sprites[TITLE_ICON]->prio0 = 1;
                        sprites[TITLE_ICON]->depth = 1;
                        sprite_turn_on(sprites[TITLE_ICON]);
                        iconAnim = TITLE_ICON_COMES;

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

                        sio_start_multi();
                        state = TITLE_MENU;
                    }

                    break;
                }

                sprites[TITLE_CURSOR]->x = cursorX / ONE_PIXEL;
                sprites[TITLE_CURSOR]->y = cursorY / ONE_PIXEL;
                break;
            }
        }

        break;
    }

    case TITLE_MENU:
        /* A or START chooses the entry under the cursor */
        if (gSys.keys[KEY_SLOT_PAD].pressed & (A_BUTTON | START_BUTTON))
        {
            REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
            REG_BUF_BLDY = 0;
            timer = FADE_FRAMES;
            play_sound(SE_MENU_CONFIRM, -1);
            music_set_volume(0, 0, 16);
            state = TITLE_LEAVE;
        }
        else
        {
            /* up and down move the cursor; it wraps around */
            s8 prev = cursor;

            if (gSys.keys[KEY_SLOT_PAD].fired & DPAD_UP)
            {
                if (--cursor < 0)
                    cursor = TITLE_MENU_OPTIONS;

                play_sound(SE_MENU_MOVE, -1);
            }
            else if (gSys.keys[KEY_SLOT_PAD].fired & DPAD_DOWN)
            {
                if (++cursor > TITLE_MENU_OPTIONS)
                    cursor = TITLE_MENU_PLAY;

                play_sound(SE_MENU_MOVE, -1);
            }

            /* the icon changes to the new entry */
            if (cursor != prev)
            {
                if (iconAnim != TITLE_ICON_GOES)
                {
                    sprite_set_anim(sprites[TITLE_ICON], prev * 3 + TITLE_ICON_GOES, 0, NULL, 0);
                }

                iconAnim = TITLE_ICON_GOES;
                sprites[TITLE_CURSOR]->y = 92 + cursor * 20;
            }
        }

        break;

    /* the screen fades to white, then the chosen screen starts */
    case TITLE_LEAVE:
        timer--;
        REG_BUF_BLDY = FADE_FRAMES - timer;
        if (timer != 0)
            break;

        delete this;

        /* BUG: read after the screen was freed */
        switch (cursor)
        {
        /* Play: the file select opens */
        case TITLE_MENU_PLAY:
            sio_stop();
            session_alloc(0);
            REG_BUF_BLDCNT = 0;
            new (HEAP_IWRAM, "LOAD", false) FileSelect(8, "LOAD", FADE_WHITE);
            break;

        /* Mario Bros: the game boots into it with a reset */
        case TITLE_MENU_MARIO_BROS:
            gResetInfo.bootMode = BOOT_MARIO_BROS;
            REG_BUF_BLDCNT = 0;
            soft_reset(RESET_SOUND_REGS);
            break;

        /* options: the options menu opens */
        case TITLE_MENU_OPTIONS:
            sio_stop();
            new (HEAP_IWRAM, "OPTN", false) OptionsMenu(8, "OPTN", 0);
            break;
        }

        return;
    }

    /* the icon is changed as it comes or goes */
    switch (iconAnim)
    {
    case TITLE_ICON_COMES:
        if (sprites[TITLE_ICON]->animDone)
        {
            sprite_set_anim(sprites[TITLE_ICON], cursor * 3 + TITLE_ICON_STAYS, 0, NULL, 0);
            iconAnim = TITLE_ICON_STAYS;
        }

        break;

    case TITLE_ICON_GOES:
        if (sprites[TITLE_ICON]->animDone)
        {
            sprite_set_anim(sprites[TITLE_ICON], cursor * 3 + TITLE_ICON_COMES, 0, NULL, 0);
            iconAnim = TITLE_ICON_COMES;
        }

        break;
    }
}

/* ==========================================================================
 * The record and the title's sprites
 * ========================================================================== */

/* Draws the title's sprites, and the record on the picture of Mario Bros. while the cursor is on it. */
void TitleRecord::run()
{
    TitleScreen *title = (TitleScreen *)parent;

    sprites_draw();
    u16 *oam = gSys.oamCur;
    ObjListHead *lists = &gObjLists;

    if (title->sprites[TITLE_ICON]->anim >= 3 && title->sprites[TITLE_ICON]->anim <= 5)
    {
        OamNode *node = lists->oamCur;
        s16 top = gTitleScoreY[title->sprites[TITLE_ICON]->cell - 10];

        /* the six digits of the score, one sprite per digit */
        for (s32 i = 0; i < 6; i++)
        {
            node->attr0 = top - 34;
            node->attr1 = 43 + i * 7;
            node->attr2 = (score[i] + 44) | OAM_PALETTE(2) | OAM_PRIORITY(1);
            node->attr3 = 0;
            node->key = 1 << 30;
            node = node->next;
        }

        s16 bottom = gTitlePhaseY[title->sprites[TITLE_ICON]->cell - 10];

        /* two more digits below, from the phase */
        for (s32 j = 0; j < 2; j++)
        {
            node->attr0 = bottom - 21;
            node->attr1 = 64 + j * 7;
            node->attr2 = (phase[j] + 44) | OAM_PALETTE(2) | OAM_PRIORITY(1);
            node->attr3 = 0;
            node->key = 1 << 30;
            node = node->next;
        }

        lists->oamCur = node;
    }

    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
    oam = gWriteOamNodes(gObjLists.oamNodes, oam);
    gSys.oamCur = oam;
}

/* Makes record the task that draws the title's sprites and the record of Mario Bros. */
TitleRecord::TitleRecord(u8 prio, const char *tag, u32 score, u8 phase) : Task(prio, tag)
{
    for (s32 i = 5; i >= 0; i--)
    {
        this->score[i] = score % 10;
        score /= 10;
    }

    for (s32 i = 0; i < 2; i++)
    {
        this->phase[1 - i] = phase % 10;
        phase /= 10;
    }
}
