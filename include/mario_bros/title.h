#ifndef GUARD_MARIO_BROS_TITLE_H
#define GUARD_MARIO_BROS_TITLE_H

#include "global.h"
#include "mario_bros/link.h"
#include "mario_bros/sprite.h"

#define TITLE_LETTER_COUNT 6
#define TITLE_BRO_COUNT    4

/* The title screen: index into gTitlePhaseTable (gMb.phase) */
enum MbTitlePhase
{
    TITLE_PHASE_INIT,
    TITLE_PHASE_SCROLL_IN,
    TITLE_PHASE_BROS,
    TITLE_PHASE_FADE_IN,
    TITLE_PHASE_MENU,
    TITLE_PHASE_LEAVE,
    TITLE_PHASE_PRESS_START
};

/* gMb.titleChoice: an entry of the menu */
enum MbTitleChoice
{
    TITLE_CHOICE_SINGLE,
    TITLE_CHOICE_MULTI
};

/* gTitleSigns: a sign below the logo */
enum MbTitleSign
{
    TITLE_SIGN_CLASSIC,
    TITLE_SIGN_BATTLE
};

/* A piece of the logo: M, AR, IO, B, RO and S. */
struct MbTitleLetter
{
    /* 0 */ u16 x;
    /* 2 */ u16 y;
    /* 4 */ u8 frame; /* of its turn after it was hit: 0 to TITLE_LETTER_LAST_FRAME */
    /* 5 */ u8 frameTimer;
};

/* Mario or Luigi, who jump against the logo from below; before a linked game: the brother of every player */
struct MbTitleBro
{
    /* 0 */ u16 x; /* 8.8 */
    /* 2 */ u16 y;
    /* 4 */ u16 vx;
    /* 6 */ u16 vy;
    /* 8 */ u8 airborne;
    /* 9 */ u8 frame;
    /* A */ u8 frameTimer;
    /* B */ u8 facesRight;
    /* C */ u8 palette;
};

/* The memory of the title screen and of the screens before a game over the link cable */
struct MbTitle
{
    /* 00 */ u16 timer; /* frames */
    /* 04 */ struct MbTitleLetter letters[TITLE_LETTER_COUNT];
    /* 34 */ struct MbTitleBro bros[TITLE_BRO_COUNT];
    /* 74 */ u8 paletteFrame; /* of the logo's cycling colours */

    /* the link menu: */
    /* 75 */ u8 chosenPalette; /* flashing colours of the chosen kind of game: 0 to 4 */
    /* 76 */ u8 chosenPaletteTimer;
    /* 77 */ u8 badgeDimmed; /* the badge of the own player blinks */
    /* 78 */ u8 badgeTimer;

    /* 79 */ u8 handicaps[LINK_PLAYERS_MAX]; /* 0 to 4 */
    /* 7D */ u8 level;                       /* easy, normal, hard */
    /* 7E */ u8 fireballs;
    /* 7F */ u8 optionRow;      /* enum MbLinkRow */
    /* 80 */ u8 handicapPlayer; /* the player whose handicap is chosen */
    /* 81 */ u8 unused81[3];
};

typedef void MbTitlePhaseFn(void);

extern MbTitlePhaseFn *const gTitlePhaseTable[]; /* gMb.phase */

/* the texts, then the frames of the cursor for every choice */
extern const struct MbOam *const gTitleMenuSprites[];
extern const struct MbOam *const gTitleSigns[]; /* enum MbTitleSign */
extern const u16 gTitleCursorDurations[];
extern const u16 gTitleLetterTiles[];
extern const u8 gTitleLetterDurations[];
extern const u8 gTitlePaletteOffsets[];
extern const u16 gPressStartLetters[][2]; /* x and tile */

extern const u16 gTitleBgPalette[0x100];
extern const u16 gTitleObjPalette[0x100];
extern const u8 gTitleBgTiles[];
extern const u8 gTitleObjTiles[];
extern const u8 gTitleFrameMap[]; /* the frame around the logo */
extern const u8 gTitleWallMap[];
extern const u8 gTitleCopyrightMap[];

void mb_title_init_letters(void);
void mb_title_draw_letters(void);
void mb_title_cycle_palette(void);
void mb_draw_press_start(u8 y);

void mb_title_init_bros(void);
void mb_title_move_bro(u8 bro);
void mb_title_draw_bro(u8 bro);

void mb_title_init(void);
void mb_title_scroll_in(void);
void mb_title_bros(void);
void mb_title_fade_in(void);
void mb_title_menu(void);
void mb_title_press_start(void);

void mb_title_leave(void);
void mb_title_step(void);
void mb_title_free_memory(void);
void mb_title_quit(void);

#endif /* GUARD_MARIO_BROS_TITLE_H */
