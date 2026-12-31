#ifndef GUARD_STRUCT_TITLE_SCREEN_H
#define GUARD_STRUCT_TITLE_SCREEN_H

#include "global.h"
#include "agb/libagbsyscall.h"
#include "struct/task.h"

struct Sprite;

/* Task that draws the title screen's sprites and the record of Mario Bros. */
class TitleRecord : public Task
{
public:
    u8 score[6]; /* decimal digits, the first is the highest */
    u8 phase[2];

    TitleRecord(u8 prio, const char *tag, u32 score, u8 phase);
    virtual void run();
};

/* A part of the title that flies in and grows; then a table makes it wobble. */
struct TitleZoom
{
    s16 t; /* speed, then the row of the table */
    u8 filler2[2];
    s32 y;
    s32 scaleX; /* 0x100: normal */
    s32 scaleY;
};

/* TitleScreen.parts: what moves in the intro and when the menu opens. The value is the step it is at. */
enum TitlePart
{
    TITLE_PART_HERO, /* enum TitleHeroStep */
    TITLE_PART_LOGO,
    TITLE_PART_ZOOM1,
    TITLE_PART_ZOOM2,
    TITLE_PART_PROMPT, /* TITLE_PROMPT_FALLS */
    TITLE_PART_CURSOR, /* enum TitleCursorStep */
    TITLE_PARTS,

    TITLE_PART_RESTS = -1 /* the value of one that does not move */
};

#define TITLE_PROMPT_FALLS 2 /* out of the screen, for the menu */

enum TitleCursorStep
{
    TITLE_CURSOR_FLIES,  /* thrown by the hero */
    TITLE_CURSOR_CLIMBS, /* past the entries, which appear */
    TITLE_CURSOR_AT_ENTRY
};

enum TitleHeroStep
{
    TITLE_HERO_FALLS,
    TITLE_HERO_LANDS, /* three animations one after the other */
    TITLE_HERO_LANDS_2,
    TITLE_HERO_LANDS_3,
    TITLE_HERO_THROWS, /* the parts of the title, one by one */
    TITLE_HERO_ENDS,
    TITLE_HERO_LEAVES, /* to the left, for the menu */
    TITLE_HERO_THROWS_CURSOR
};

/* Animations of the hero and the cursor */
enum TitleAnim
{
    TITLE_ANIM_HERO_FALL,
    TITLE_ANIM_HERO_LAND,
    TITLE_ANIM_HERO_STAND,
    TITLE_ANIM_HERO_SWING, /* then the title flies up */
    TITLE_ANIM_HERO_HOLD,  /* after a throw */
    TITLE_ANIM_HERO_BACK,  /* from there to TITLE_ANIM_HERO_STAND */
    TITLE_ANIM_HERO_THROW_CURSOR,

    TITLE_ANIM_CURSOR_THROWN = 11,
    TITLE_ANIM_CURSOR_ARRIVES,
    TITLE_ANIM_CURSOR_RESTS
};

/* TitleScreen.sprites */
enum TitleSprite
{
    TITLE_PROMPT, /* "press start" */
    TITLE_CURSOR,
    TITLE_ENTRIES,  /* three of them */
    TITLE_HERO = 5, /* falls in and throws the title up */
    TITLE_ZOOM2,
    TITLE_ICON, /* of the entry under the cursor */
    TITLE_ZOOM1
};

/* TitleScreen.task.state */
enum TitleState
{
    TITLE_FADE_IN,
    TITLE_INTRO,
    TITLE_WAIT,
    TITLE_PRESS_START,
    TITLE_OPEN_MENU,
    TITLE_MENU,
    TITLE_LEAVE
};

/* TitleScreen.cursor: the entries of the menu */
enum TitleMenu
{
    TITLE_MENU_PLAY,
    TITLE_MENU_MARIO_BROS,
    TITLE_MENU_OPTIONS
};

/* TitleScreen.iconAnim: what the picture of the entry does; it has an animation for each of these. */
enum TitleIconAnim
{
    TITLE_ICON_COMES,
    TITLE_ICON_STAYS,
    TITLE_ICON_GOES /* another entry was chosen, whose picture comes next */
};

/* TitleScreen(): with the intro, or at the menu with the cursor on an entry (enum TitleMenu) */
#define TITLE_WITH_INTRO 0

/* The title screen with the main menu: the game, Mario Bros. and the options (TitleScreen()). */
class TitleScreen : public Task
{
public:
    s8 timer;
    u8 iconAnim : 2; /* 0: comes, 1: rests, 2: goes */
    u8 fadeNext : 2; /* index of the state after TITLE_FADE_IN */
    u8 skipping : 1; /* fades out of the intro */
    u8 canSkip  : 1;
    u8 row      : 2; /* the cursor jumps up to it */
    u8 filler1E[2];

    s32 heroX; /* 24.8, like the others */
    s32 heroY;
    s16 heroSpeedX;
    s16 heroSpeedY;
    struct TitleZoom zooms[3]; /* BG2, TITLE_ZOOM1 and TITLE_ZOOM2 */

    s16 promptSpeed;
    u8 filler5E[2];
    s32 promptY;
    s32 cursorX;
    s32 cursorY;
    s16 cursorSpeedX;
    s16 cursorSpeedY;
    u8 filler70[0x80 - 0x70];

    s8 parts[TITLE_PARTS]; /* enum TitlePart */
    u16 frame;             /* since the hero's last step began */
    u8 filler88[0x94 - 0x88];

    struct BgAffineSrc affSrc; /* BG2 */
    struct BgAffineDst affDst;
    struct TitleRecord *record;
    s8 cursor;
    u8 fillerBD[3];
    struct Sprite *sprites[9]; /* enum TitleSprite */

    TitleScreen(u32 prio, const char *tag, u32 mode);
    ~TitleScreen();
    virtual void run();
    void end_intro();
    void show_menu(u32 entry);
};

#endif /* GUARD_STRUCT_TITLE_SCREEN_H */
