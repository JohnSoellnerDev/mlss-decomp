/* The title screen. The logo scrolls in, Mario and Luigi run below it and turn its letters over from below,
 * the picture behind it fades in, and the menu asks for a single player or a multiplayer game. */

#include "agb/libagbsyscall.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/link.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/score_panel.h"
#include "mario_bros/screen_util.h"
#include "mario_bros/scroll.h"
#include "mario_bros/song.h"
#include "mario_bros/title.h"

#define LETTER_FRAMES     5
#define LETTER_LAST_FRAME (LETTER_FRAMES - 1)
#define LETTER_START_Y    156
#define LETTER_END_Y      (LETTER_START_Y + LOGO_START_SCROLL)
#define LOGO_START_SCROLL 124
#define BRO_FLOOR_Y       0x5800

/* ==========================================================================
 * The logo and "Press Start"
 * ========================================================================== */

#include "data/mario_bros/title/gTitleMenuSprites_refs.inc"

const struct MbOam *const gTitleMenuSprites[] = {
#include "data/mario_bros/title/gTitleMenuSprites.inc"
};

const u16 gTitleCursorDurations[] = {
#include "data/mario_bros/title/gTitleCursorDurations.inc"
};

const u16 gTitleLetterTiles[] = {
#include "data/mario_bros/title/gTitleLetterTiles.inc"
};

/* nothing uses it */
const s16 gUnusedTitleLetterY[] = {
#include "data/mario_bros/title/gUnusedTitleLetterY.inc"
};

#include "data/mario_bros/title/gTitleSigns_refs.inc"

/* enum MbTitleSign */
const struct MbOam *const gTitleSigns[] = {
#include "data/mario_bros/title/gTitleSigns.inc"
};

const u8 gTitlePaletteOffsets[] = {
#include "data/mario_bros/title/gTitlePaletteOffsets.inc"
};

/* x and tile */
const u16 gPressStartLetters[][2] = {
#include "data/mario_bros/title/gPressStartLetters.inc"
};

const u8 gTitleLetterDurations[] = {
#include "data/mario_bros/title/gTitleLetterDurations.inc"
};

/* gMb.phase */
MbTitlePhaseFn *const gTitlePhaseTable[] = {
#include "data/mario_bros/title/gTitlePhaseTable.inc"
};

void mb_title_init_letters(void)
{
    struct MbTitle *title = &gMb.scene->title;
    u8 i;

    for (i = 0; i < TITLE_LETTER_COUNT; i++)
    {
        /* a gap between "MARIO" and "BROS." */
        if (i <= 2)
            title->letters[i].x = i * 32 + 32;
        else
            title->letters[i].x = i * 32 + 16;

        title->letters[i].y = LETTER_START_Y;
        title->letters[i].frame = 0;
        title->letters[i].frameTimer = 0;
    }
}

/* The letters that have reached the upper edge: y is taken modulo 256. */
void mb_title_draw_letters(void)
{
    struct MbTitle *title = &gMb.scene->title;
    u8 i;

    for (i = 0; i < TITLE_LETTER_COUNT; i++)
    {
        u16 y = title->letters[i].y;

        /* y above 224: the letter is just above the top edge, as y wraps around */
        if (y > 224)
        {
            u8 frame = title->letters[i].frame;
            struct MbOam *oam = &gMb.oam[gMb.oamCount++];

            oam->y = y;
            oam->affineMode = 0;
            oam->objMode = 0;
            oam->mosaic = 0;
            oam->bpp = 0;

            oam->shape = OAM_SHAPE_SQUARE;
            oam->x = title->letters[i].x;
            oam->matrixNum = 0;
            oam->vFlip = false;
            oam->hFlip = false;

            oam->size = 2;

            /* the animation frame of the letter picks its tile */
            oam->tile = gTitleLetterTiles[i * LETTER_FRAMES + frame];
            oam->priority = 0;
            oam->palette = 2;
        }
    }
}

/* The colours of the logo run through it. */
void mb_title_cycle_palette(void)
{
    struct MbTitle *title = &gMb.scene->title;

    if (gMb.stage != STAGE_QUIT && !(title->timer & 7))
    {
        u8 frame;

        frame = title->paletteFrame;
        frame++;
        if (frame > 5)
            frame = 0;

        title->paletteFrame = frame;
        CpuCopy16(&gTitleBgPalette[gTitlePaletteOffsets[frame]], &gMb.bgPalette[0x10], 0x20);
        gMb.palRequest |= PAL_REQUEST_BG;
    }
}

/* "PRESS START", blinking */
void mb_draw_press_start(u8 y)
{
    struct MbTitle *title = &gMb.scene->title;

    if (title->timer & 0x10)
    {
        u8 i;

        for (i = 0; i < 10; i++)
        {
            struct MbOam *oam;

            /* 128: all entries are in use */
            if ((s8)gMb.oamCount < 0)
                return;

            oam = &gMb.oam[gMb.oamCount++];
            oam->y = y;
            oam->affineMode = 0;
            oam->objMode = 0;
            oam->mosaic = 0;
            oam->bpp = 0;

            oam->shape = OAM_SHAPE_SQUARE;
            oam->x = gPressStartLetters[i][0] + 76;
            oam->matrixNum = 0;
            oam->vFlip = false;
            oam->hFlip = false;

            oam->size = 0;
            oam->tile = gPressStartLetters[i][1];
            oam->priority = 0;
            oam->palette = 2;
        }
    }
}

/* ==========================================================================
 * Mario and Luigi
 * ========================================================================== */

/* Mario waits on the left, Luigi on the right. */
void mb_title_init_bros(void)
{
    struct MbTitle *title = &gMb.scene->title;

    title->bros[0].x = 0;
    title->bros[0].y = BRO_FLOOR_Y;
    title->bros[0].vx = 0;
    title->bros[0].vy = 0;
    title->bros[0].airborne = false;
    title->bros[0].frame = 2;
    title->bros[0].frameTimer = 0;
    title->bros[0].facesRight = true;
    title->bros[0].palette = 0;

    title->bros[1].x = 224 << 8;
    title->bros[1].y = BRO_FLOOR_Y;
    title->bros[1].vx = 0;
    title->bros[1].vy = 0;
    title->bros[1].airborne = false;
    title->bros[1].frame = 2;
    title->bros[1].frameTimer = 0;
    title->bros[1].facesRight = false;
    title->bros[1].palette = 1;
}

/* One frame of a brother: the timer of the title screen says when he runs, jumps, stops and turns back. */
void mb_title_move_bro(u8 bro)
{
    struct MbTitle *title = &gMb.scene->title;
    u16 x = title->bros[bro].x;
    u16 y = title->bros[bro].y;
    u16 vx = title->bros[bro].vx;
    u16 vy = title->bros[bro].vy;
    u16 timer = title->timer;
    u8 value;

    /* gravity pulls the brother down */
    vy += 0x40;
    x += vx;

    y += vy;

    /* he lands on the floor when he reaches it */
    if (y >= BRO_FLOOR_Y)
    {
        y = BRO_FLOOR_Y;
        vy = 0;
        title->bros[bro].airborne = false;
    }

    /* at this time the two brothers start running in opposite directions */
    if (timer == 140)
    {
        vx = -((bro * 2 - 1) * 0x100);
    }
    else if (timer == 156 || timer == 196)
    {
        vy = -0x500;
        title->bros[bro].airborne = true;
        m4a_song_start(SONG_JUMP);
    }
    else if (timer == 236)
    {
        vy = -0x500;
        title->bros[bro].airborne = true;
        vx = 0;
        m4a_song_start(SONG_JUMP);
    }
    else if (timer == 276)
    {
        vx = 0;
    }
    else if (timer == 308)
    {
        value = title->bros[bro].facesRight ^ 1;
        title->bros[bro].facesRight = value;
        vx = -0x100;
        if (value)
            vx = 0x100;
    }

    /* save the new place and speed */
    title->bros[bro].x = x;
    title->bros[bro].y = y;
    title->bros[bro].vx = vx;
    title->bros[bro].vy = vy;

    /* on the floor: the legs move while he runs, otherwise he stands */
    if (!title->bros[bro].airborne)
    {
        if (vx == 0)
        {
            title->bros[bro].frame = 2;
            title->bros[bro].frameTimer = 3;
        }
        else
        {
            value = title->bros[bro].frameTimer;
            value++;
            title->bros[bro].frameTimer = value;

            /* the picture changes every fourth frame */
            if (!(value & 3))
            {
                value = title->bros[bro].frame;
                value++;
                if (value > 2)
                    value = 0;
                title->bros[bro].frame = value;
            }
        }
    }
    else
    {
        /* in the air: the jumping picture */
        title->bros[bro].frame = 3;
    }
}

/* Draws one brother on the title screen, facing the way he is turned. */
void mb_title_draw_bro(u8 bro)
{
    struct MbTitle *title = &gMb.scene->title;
    s16 x = title->bros[bro].x >> 8;
    u16 y = title->bros[bro].y >> 8;
    struct MbOam *oam;

    /* past the right edge he wraps around to the left side */
    if (x > SCREEN_WIDTH)
        x -= 256;

    /* he is not drawn higher than line 46 */
    if (y < 46)
        y = 46;

    /* a tall sprite for the whole brother */
    oam = &gMb.oam[gMb.oamCount++];
    oam->y = y;
    oam->affineMode = 0;
    oam->objMode = 0;
    oam->mosaic = 0;
    oam->bpp = 0;

    oam->shape = OAM_SHAPE_TALL;
    oam->x = x;
    oam->matrixNum = 0;
    oam->vFlip = false;
    oam->hFlip = title->bros[bro].facesRight;

    oam->size = 2;
    oam->tile = title->bros[bro].frame * 2 + 408;
    oam->priority = 0;
    oam->palette = title->bros[bro].palette;
}

/* ==========================================================================
 * The intro
 * ========================================================================== */

/* Sets up the title screen: the layers, the pictures, the colours and the sound. Then the scene is ready. */
void mb_title_init(void)
{
    struct MbTitle *title;
    u16 i;

    /* all layers are off while the screen is built */
    REG_DISPCNT =
        gMb.dispcnt & ~(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON);
    mb_fill_oam_shadow();
    gMb.oamCount = 0;
    gMb.oamTail = 111;
    gMb.dispcnt = DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_OBJ_ON;

    /* the title screen is set up for the classic game */
    gMbGameKind = GAME_CLASSIC;
    mb_game_init();
    REG_BG0CNT = gMb.bg0cnt = BGCNT_SCREENBASE(12);
    REG_BG1CNT = gMb.bg1cnt = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(8) | BGCNT_TXT256x512;
    REG_BG2CNT = gMb.bg2cnt = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(10);

    /* the tiles and maps of the title are unpacked into video memory */
    lz77_uncomp_vram(gTitleBgTiles, BG_TILES(0, 0));
    lz77_uncomp_vram(gTitleObjTiles, OBJ_TILES(0));
    lz77_uncomp_vram(gTitleFrameMap, BG_MAP(8));
    CpuFill16(0, BG_MAP(9), BG_MAP_SIZE);
    lz77_uncomp_vram(gTitleWallMap, BG_MAP(10));
    lz77_uncomp_vram(gTitleCopyrightMap, BG_MAP(12));

    /* the colours of the background and of the objects */
    CpuCopy16(gTitleBgPalette, gMb.bgPalette, sizeof(gMb.bgPalette));
    CpuCopy16(gTitleObjPalette, gMb.objPalette, sizeof(gMb.objPalette));
    CpuFill16(0, &gMb.bgPalette[0x20], sizeof(gMb.bgPalette) - 0x40);
    gMb.palRequest = PAL_REQUEST_BG | PAL_REQUEST_OBJ;

    /* memory for the title scene */
    gMb.scene = mb_heap_alloc(&gMb.heap, sizeof(struct MbTitle));

    title = &gMb.scene->title;
    title->timer = 0;
    title->paletteFrame = 0;
    mb_title_init_letters();
    mb_title_init_bros();
    mb_reset_scroll();

    /* the scrolling starts at the logo's start position */
    gMb.scroll[2].x = 0;
    gMb.scroll[1].x = 0;
    gMb.scroll[1].y = LOGO_START_SCROLL;
    gMb.scroll[2].y = 0;
    mb_bg_scroll_to_regs();

    /* the title is ready: the main loop goes on to the next phase */
    gMb.phase++;
    gMb.sceneReady = true;
    gMb.pause = PAUSE_OFF;
    gMb.game->playerMax = 0;
    gMb.waitTimer = 0;

    /* no game is chosen yet */
    gMb.game->classicChosen = false;
    gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    gMb.bldy = 0;
    gMb.vblankCallback = 1;
    gMb.dispstat = DISPSTAT_VBLANK_IRQ;

    /* the link cable is set up, and its send word is the idle one */
    REG_RCNT = 0;
    REG_SIOCNT = SIO_MULTI_MODE;
    REG_SIOCNT |= SIO_IRQ_ENABLE | SIO_115200_BPS;
    REG_SIOMLT_SEND = LINK_WORD_IDLE;

    /* clears the words that the partners sent */
    for (i = 0; i < LINK_PLAYERS_MAX; i++)
        gMbPartnerWords[i] = 0;

    /* no link yet */
    gMbLinkState = LINK_STATE_OFF;
    REG_IE = gMb.ie = IRQ_VBLANK | IRQ_SERIAL | IRQ_GAMEPAK;
    REG_DISPSTAT = gMb.dispstat = DISPSTAT_VBLANK_IRQ;
    REG_IME = 1;

    /* the sound is on, synced with the screen */
    m4a_sound_vsync_on();
    m4a_song_start(SONG_TITLE);
    gMb.soundStopped = false;
}

/* The logo comes down from the upper edge. A or Start: straight to the menu. */
void mb_title_scroll_in(void)
{
    struct MbTitle *title = &gMb.scene->title;
    u8 i;

    /* every fourth frame the logo and its letters move one pixel */
    if (!(title->timer & 3))
    {
        gMb.scroll[1].y--;
        for (i = 0; i < TITLE_LETTER_COUNT; i++)
            title->letters[i].y++;
    }

    mb_title_draw_letters();

    /* the logo is in place: the next phase starts */
    if (gMb.scroll[1].y == 0)
    {
        title->timer = 0xFFFF;
        gMb.phase++;
    }
    else if (gMb.pressedKeys & (A_BUTTON | START_BUTTON))
    {
        title->timer = 15;

        /* the letters jump to their last place and frame */
        for (i = 0; i < TITLE_LETTER_COUNT; i++)
        {
            title->letters[i].y = LETTER_END_Y;
            title->letters[i].frame = LETTER_LAST_FRAME;
        }

        gMb.scroll[1].y = 0;
        CpuCopy16(gTitleBgPalette, gMb.bgPalette, sizeof(gMb.bgPalette));
        gMb.palRequest |= PAL_REQUEST_BG;
        gMb.phase += TITLE_PHASE_MENU - TITLE_PHASE_SCROLL_IN;
        m4a_song_start(SONG_START);
    }
}

/* Mario and Luigi jump three times. Each time they push up two letters and turn them over. */
void mb_title_bros(void)
{
    struct MbTitle *title = &gMb.scene->title;
    u16 timer = title->timer;
    u8 i;

    /* from frame 108 on the brothers move and are drawn */
    if (timer >= 108)
    {
        for (i = 0; i < 2; i++)
        {
            mb_title_move_bro(i);
            mb_title_draw_bro(i);
        }
    }

    /* the letter pairs jump up and come down, one pair after the other, from the outside in */
    if (timer >= 173 && timer <= 178)
    {
        title->letters[0].y -= 4;
        title->letters[5].y -= 4;
    }
    else if (timer >= 199 && timer <= 204)
    {
        title->letters[0].y += 4;
        title->letters[5].y += 4;
    }
    else if (timer >= 213 && timer <= 218)
    {
        title->letters[1].y -= 4;
        title->letters[4].y -= 4;
    }
    else if (timer >= 239 && timer <= 244)
    {
        title->letters[1].y += 4;
        title->letters[4].y += 4;
    }
    else if (timer >= 253 && timer <= 258)
    {
        title->letters[2].y -= 4;
        title->letters[3].y -= 4;
    }
    else if (timer >= 279 && timer <= 284)
    {
        title->letters[2].y += 4;
        title->letters[3].y += 4;
    }

    /* the letters turn over when they are up */
    if (timer == 178)
    {
        title->letters[0].frame = 1;
        title->letters[5].frame = 1;
    }
    else if (timer == 218)
    {
        title->letters[1].frame = 1;
        title->letters[4].frame = 1;
    }
    else if (timer == 258)
    {
        title->letters[2].frame = 1;
        title->letters[3].frame = 1;
    }

    /* each letter goes on to its next picture in time */
    for (i = 0; i < TITLE_LETTER_COUNT; i++)
    {
        u8 frame = title->letters[i].frame;

        if (frame >= 1 && frame < LETTER_LAST_FRAME)
        {
            u8 frameTimer;

            frameTimer = title->letters[i].frameTimer;
            frameTimer++;
            if (frameTimer >= gTitleLetterDurations[frame])
            {
                frameTimer = 0;
                title->letters[i].frame = frame + 1;
            }

            title->letters[i].frameTimer = frameTimer;
        }
    }

    mb_title_draw_letters();

    /* from frame 252 the colours of the title cycle */
    if (timer > 252)
        mb_title_cycle_palette();

    /* after frame 420 the title goes on by itself */
    if (timer > 420)
    {
        gMb.phase++;
    }
    else if ((gMb.pressedKeys == START_BUTTON) | (gMb.pressedKeys & A_BUTTON))
    {
        title->timer = 10;

        /* all letters are put in their final place at once */
        for (i = 0; i < TITLE_LETTER_COUNT; i++)
        {
            title->letters[i].y = LETTER_END_Y;
            title->letters[i].frame = LETTER_LAST_FRAME;
        }

        /* the screen scrolls back to its normal place */
        gMb.scroll[1].y = 0;
        CpuCopy16(gTitleBgPalette, gMb.bgPalette, sizeof(gMb.bgPalette));
        gMb.palRequest |= PAL_REQUEST_BG;
        gMb.phase += TITLE_PHASE_MENU - TITLE_PHASE_BROS;
        m4a_song_start(SONG_START);
    }
}

/* The picture behind the logo gets brighter until it has its colours. */
void mb_title_fade_in(void)
{
    struct MbTitle *title = &gMb.scene->title;
    u16 i;

    /* the letters are drawn and the colours cycle while the picture fades in */
    mb_title_draw_letters();
    mb_title_cycle_palette();

    for (i = 32; i < 0x100; i++)
    {
        u16 r = gMb.bgPalette[i] & 0x1F;
        u16 g = gMb.bgPalette[i] & 0x3E0;
        u16 b = gMb.bgPalette[i] & 0x7C00;

        /* each colour part goes up by one step a frame, up to the title's value */
        r += 1;
        if (r >= (gTitleBgPalette[i] & 0x1F))
            r = gTitleBgPalette[i] & 0x1F;

        g += 1 << 5;
        if (g >= (gTitleBgPalette[i] & 0x3E0))
            g = gTitleBgPalette[i] & 0x3E0;

        b += 1 << 10;
        if (b >= (gTitleBgPalette[i] & 0x7C00))
            b = gTitleBgPalette[i] & 0x7C00;
        gMb.bgPalette[i] = r | g | b;
    }

    gMb.palRequest |= PAL_REQUEST_BG;

    /* after 31 frames the fade is over and the next phase starts */
    if (++gMb.titleFadeTimer > 30)
    {
        title->timer = 0;
        gMb.phase++;
    }
}

/* ==========================================================================
 * The menu
 * ========================================================================== */

/* The menu of the title screen: up and down move the cursor between the two choices, A or Start picks one. */
void mb_title_menu(void)
{
    u16 keys = gMb.pressedKeys;
    u16 frame;

    /* the letters stay on the screen and their colours cycle */
    mb_title_draw_letters();
    mb_title_cycle_palette();

    /* the cursor changes its picture after its time, three pictures in turn */
    frame = gMb.titleCursorFrame;
    if (gMb.titleCursorTimer < gTitleCursorDurations[frame])
    {
        gMb.titleCursorTimer++;
    }
    else
    {
        gMb.titleCursorTimer = 0;
        frame++;
        if (frame > 2)
            frame = 0;
        gMb.titleCursorFrame = frame;
    }

    /* the cursor pictures for the chosen line */
    frame += (gMb.titleChoice * 3) & 0xFF;
    frame++;
    mb_sprite_add_list(gTitleMenuSprites[frame], 120, 106);
    mb_sprite_add_list(gTitleMenuSprites[0], 120, 106);

    /* up or down moves the cursor to the other choice, with a sound */
    if ((keys & DPAD_UP) && gMb.titleChoice != TITLE_CHOICE_SINGLE)
    {
        gMb.titleChoice--;
        gMb.titleCursorTimer = 0;
        gMb.titleCursorFrame = 0;
        m4a_song_start(SONG_CURSOR);
    }
    else if ((keys & DPAD_DOWN) && gMb.titleChoice == TITLE_CHOICE_SINGLE)
    {
        gMb.titleChoice++;
        gMb.titleCursorTimer = 0;
        gMb.titleCursorFrame = 0;
        m4a_song_start(SONG_CURSOR);
    }
    else if (keys & (A_BUTTON | START_BUTTON))
    {
        /* the link choice starts only when the link is ready */
        if (gMb.titleChoice != TITLE_CHOICE_SINGLE)
        {
            /* the link is not ready: a refused sound plays */
            if (mb_link_words_valid() != true)
            {
                m4a_song_start(SONG_REFUSED);
            }
            else
            {
                /* the screen effect is off, and the title song stops for the link game */
                gMb.bldy = 0;
                gMb.bldcnt = 0;
                m4a_song_stop(SONG_TITLE);
                m4a_song_start(SONG_CONFIRM);
                gMb.mainPhase = MAIN_PHASE_LINK;
                gMb.phase = 0;
                gMb.stage = STAGE_TITLE;
            }
        }
        else
        {
            /* the single game is chosen; the press start screen follows */
            gMb.game->classicChosen = true;
            gMb.phase = TITLE_PHASE_PRESS_START;
            m4a_song_start(SONG_START);
        }
    }
}

/* The game for a single player is called "Classic". B: back to the menu */
void mb_title_press_start(void)
{
    u16 keys = gMb.pressedKeys;

    mb_title_draw_letters();
    mb_sprite_add_list(gTitleSigns[TITLE_SIGN_CLASSIC], 152, 48);
    mb_draw_press_start(104);
    mb_title_cycle_palette();

    if (keys & B_BUTTON)
    {
        gMb.game->classicChosen = false;
        gMb.phase = TITLE_PHASE_MENU;
    }
    else if (keys & (A_BUTTON | START_BUTTON))
    {
        gMb.bldy = 0;
        gMb.bldcnt = 0;
        gMb.game->sceneNumber = 0;
        mb_reset_players();
        gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;

        gMbPlayerCount = 1;
        gMb.game->localPlayer = 0;
        gMb.phase = TITLE_PHASE_LEAVE;
        m4a_song_start(SONG_START);
    }
}

/* The screen fades to black, then the game starts. */
void mb_title_leave(void)
{
    u16 keys = gMb.pressedKeys; /* not used: no key stops it */

    mb_title_draw_letters();

    if (gMb.game->classicChosen)
    {
        mb_sprite_add_list(gTitleSigns[TITLE_SIGN_CLASSIC], 152, 48);
    }
    else
    {
        mb_sprite_add_list(gTitleMenuSprites[1 + gMb.titleChoice], 120, 106);
        mb_sprite_add_list(gTitleMenuSprites[0], 120, 106);
    }

    mb_title_cycle_palette();
    mb_fade_to_stage(STAGE_GAME);

    if (gMb.phase == 0)
    {
        if (gMb.scene != NULL)
        {
            mb_heap_free(&gMb.heap, gMb.scene);
            gMb.scene = NULL;
        }

        gMb.soundPending = true;
        m4a_mplay_all_stop();
    }
}

/* ==========================================================================
 * The frame, and the end
 * ========================================================================== */

/* One frame of the title screen. B leaves it (mb_title_quit). */
void mb_title_step(void)
{
    if ((gMb.pressedKeys & B_BUTTON) && gMb.phase <= TITLE_PHASE_MENU)
    {
        m4a_mplay_all_stop();
        gMb.titleFadeTimer = 0;
        gMb.stage = STAGE_QUIT;
    }
    else
    {
        gTitlePhaseTable[gMb.phase]();
        if (gMb.scene != NULL)
            gMb.scene->title.timer++;
    }
}

/* Frees everything that lives in the heap. The routines of the game are copies of Thumb code: bit 0 of their
 * addresses is not part of the block. */
void mb_title_free_memory(void)
{
    if (gMb.scene != NULL)
    {
        mb_heap_free(&gMb.heap, gMb.scene);
        gMb.scene = NULL;
    }

    if (gMb.game != NULL)
    {
        /* the routines of the game are freed one by one */
        if (gMb.game->drawPlayer != NULL)
        {
            gMb.game->drawPlayer = (void *)((u32)gMb.game->drawPlayer - 1);
            mb_heap_free(&gMb.heap, gMb.game->drawPlayer);
            gMb.game->drawPlayer = NULL;
        }

        if (gMb.game->drawSprite != NULL)
        {
            gMb.game->drawSprite = (void *)((u32)gMb.game->drawSprite - 1);
            mb_heap_free(&gMb.heap, gMb.game->drawSprite);
            gMb.game->drawSprite = NULL;
        }

        if (gMb.game->findHitActor != NULL)
        {
            gMb.game->findHitActor = (void *)((u32)gMb.game->findHitActor - 1);
            mb_heap_free(&gMb.heap, gMb.game->findHitActor);
            gMb.game->findHitActor = NULL;
        }

        if (gMb.game->tileKindAt != NULL)
        {
            gMb.game->tileKindAt = (void *)((u32)gMb.game->tileKindAt - 1);
            mb_heap_free(&gMb.heap, gMb.game->tileKindAt);
            gMb.game->tileKindAt = NULL;
        }

        if (gMb.game->findOverlap != NULL)
        {
            gMb.game->findOverlap = (void *)((u32)gMb.game->findOverlap - 1);
            mb_heap_free(&gMb.heap, gMb.game->findOverlap);
            gMb.game->findOverlap = NULL;
        }

        /* the stage title and the result, if they were made, are freed too */
        if (gMb.game->stageTitle != NULL)
        {
            mb_heap_free(&gMb.heap, gMb.game->stageTitle);
            gMb.game->stageTitle = NULL;
        }

        if (gMb.game->result != NULL)
        {
            mb_heap_free(&gMb.heap, gMb.game->result);
            gMb.game->result = NULL;
        }
    }

    /* the game itself is freed, then the free parts of the heap are joined */
    mb_heap_free(&gMb.heap, gMb.game);
    gMb.game = NULL;
    mb_heap_coalesce(&gMb.heap);
}

/* The title screen fades out before the console starts again. */
void mb_title_quit(void)
{
    gMb.heldKeys = 0;
    gMb.pressedKeys = 0;
    mb_title_step();
    gMb.bldy++;

    if (++gMb.titleFadeTimer > 15)
    {
        mb_title_free_memory();
        gMb.vblankCallback = 1;
        gMb.stage++;
        gMb.dispcnt &= ~(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON);
        gMb.resetLocked = false;
    }
}
