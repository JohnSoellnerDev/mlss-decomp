/* "Barrel", Bink's game: set-up, menu, tutorial and play, and the short functions of its objects. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "math/vec3_lerp.h"
#include "minigame/barrel_board.h"
#include "minigame/barrel_game.h"
#include "minigame/common.h"
#include "minigame/dialog_window.h"
#include "minigame/minigame_start.h"
#include "script/script_vars.h"
#include "struct/dialog_window.h"
#include "struct/lang_text.h"
#include "struct/mini_obj.h"
#include "struct/songs.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "system/fade_task.h"
#include "system/heap.h"
#include "system/sound.h"
#include "system/task.h"

extern const u8 gHeapTagBarrelObjs[];
extern const u8 gHeapTagBarrelWindow[];
extern const u8 gHeapTagBarrelDrawTask[];
extern const u8 gHeapTagBarrelMario[];
extern const u8 gHeapTagBarrelLuigi[];
extern const u8 gHeapTagBarrelMarks[];
extern const u8 gHeapTagBarrelClock[];
extern const u8 gHeapTagBarrelBoard[];

extern const u8 gBarrelTiles[];
extern const u8 gBarrelHudMap[];
extern const u8 gBarrelBoardMap[];
extern const u8 gBarrelCellTiles[];
extern const u8 gBarrelPalettesBright[];
extern const u8 gBarrelPalettes[];
extern const u8 gBarrelCellPalette[];
extern const u8 gBarrelCellPaletteBright[];

/* ==========================================================================
 * The game
 * ========================================================================== */

/* barrel_mario_init, barrel_luigi_init, barrel_clock_init and barrel_draw_task_init, inline */
static inline void bro_set_sprite(struct BarrelBro *bro, u32 spriteId)
{
    mini_obj_create_sprite(&bro->base, 0, spriteId, 1, 0, 3);
    mini_obj_set_records(&bro->base, gSpriteFrameBaseByMode);
    bro->base.frame = MINI_BRO_RIGHT;
    mini_obj_update_frame(&bro->base);
}

static inline struct BarrelBro *mario_init(struct BarrelBro *mario)
{
    mini_obj_init(&mario->base, BARREL_OBJ_MARIO);
    mario->base.vtable = gClassBarrelMario;
    bro_set_sprite(mario, SPRITE_MINI_MARIO);
    mario->base.pos.x = BARREL_MARIO_X(0);
    mario->base.pos.z = BARREL_MARIO_Y;
    mario->line = 0;
    mario->moves = 0;
    mario->flags = 0;

    return mario;
}

static inline struct BarrelBro *luigi_init(struct BarrelBro *luigi)
{
    mini_obj_init(&luigi->base, BARREL_OBJ_LUIGI);
    luigi->base.vtable = gClassBarrelLuigi;
    bro_set_sprite(luigi, SPRITE_MINI_LUIGI);
    luigi->base.pos.x = BARREL_LUIGI_X;
    luigi->base.pos.z = BARREL_LUIGI_Y(0);
    luigi->line = 0;
    luigi->moves = 0;
    luigi->flags = 0;

    return luigi;
}

static inline struct BarrelClock *clock_init(struct BarrelClock *clock)
{
    mini_obj_init(&clock->base, BARREL_OBJ_CLOCK);
    clock->base.vtable = gClassBarrelClock;
    barrel_clock_wind_up(clock);
    barrel_clock_hide(clock);

    return clock;
}

static inline struct MiniDrawTask *draw_task_init(struct MiniDrawTask *drawTask, u8 prio, const u8 *tag)
{
    task_insert(&drawTask->task, prio, tag);
    drawTask->task.vtable = gClassBarrelDrawTask;
    drawTask->scrollY = 0;
    drawTask->scrollX = 0;

    return drawTask;
}

extern const u8 gBarrelLuigiTurnScript[];
extern const u8 gBarrelMarioTurnScript[];

/* Walks back to the first line and turns to the board there. */
#define BRO_GO_HOME(bro, homeX, homeY, direction, turnScript)                             \
    mini_obj_keep_frame(&(bro)->base);                                                    \
    mini_obj_move_to(&(bro)->base, homeX, 0, homeY, ((bro)->line + 1) << 3, MOVE_STEADY); \
    (bro)->base.frame = direction;                                                        \
    (bro)->base.anim = MINI_BRO_WALK;                                                     \
    mini_obj_update_frame(&(bro)->base);                                                  \
    mini_obj_set_script(&(bro)->base, turnScript);                                        \
    (bro)->line = 0

/* barrel_mario_go_home and barrel_luigi_go_home, inline */
static inline void mario_go_home(struct BarrelBro *bro)
{
    BRO_GO_HOME(bro, BARREL_MARIO_X(0), BARREL_MARIO_Y, MINI_BRO_LEFT, gBarrelMarioTurnScript);
}

static inline void luigi_go_home(struct BarrelBro *bro)
{
    BRO_GO_HOME(bro, BARREL_LUIGI_X, BARREL_LUIGI_Y(0), MINI_BRO_UP, gBarrelLuigiTurnScript);
}

/* barrel_clock_step, inline */
static inline void clock_step(struct BarrelClock *clock)
{
    if (++clock->frames >= 60)
    {
        clock->frames = 0;
        if (--clock->seconds < 0)
            clock->seconds = 0;
    }

    if (clock->visible)
        barrel_clock_draw(clock);
}

extern const u8 gBarrelTutorialDeal1[];
extern const u8 gBarrelTutorialDeal2[];

/* Makes the game: graphics, backgrounds and palettes, the text window, the two brothers, the bars,
   the clock and the board. On the first visit it greets the player and offers the tutorial first. */
struct BarrelGame *barrel_game_init(struct BarrelGame *game, u8 prio, const u8 *tag)
{
    u16 found;
    u32 zero;
    struct MiniDrawTask *task;

    task_insert(&game->task, prio, tag);
    game->task.vtable = gClassBarrelGame;
    timer_init_default(&game->timer);
    script_gates_open_all();
    MINIGAME_FADE(&game->timer, FADE_FROM_BLACK, gHeapTagBarrelFade);
    game->flags = 0;

    if (!game_flag_get(FLAG_BARREL_VISITED))
    {
        game_flag_set(FLAG_BARREL_VISITED, 1);
        game->flags |= BARREL_GAME_OFFER_TUTORIAL | BARREL_GAME_FIRST_TEXT;
    }

    if (game_flag_get(FLAG_BARREL_WON))
        game->flags |= BARREL_GAME_WON;

    /* the brothers, their cheers and their other poses, then the barrels and Bink */
    LOAD_SPRITE(0, SPRITE_MINI_MARIO);
    obj_palettes_load(0, SPRITE_MINI_MARIO, 0, 0, 0, &found, -1);
    LOAD_SPRITE(0, SPRITE_MINI_LUIGI);
    obj_palettes_load(0, SPRITE_MINI_LUIGI, 0, 0, 0, &found, -1);
    LOAD_SPRITE(0, SPRITE_MINI_MARIO_YES);
    LOAD_SPRITE(0, SPRITE_MINI_LUIGI_YES);
    LOAD_SPRITE(0, SPRITE_MINI_MARIO_NOD);
    LOAD_SPRITE(0, SPRITE_MINI_LUIGI_NOD);

    LOAD_SPRITE(4, SPRITE_BARREL_GAME);
    obj_palettes_load(4, SPRITE_BARREL_GAME, 0, 0, 0, &found, -1);

    game->objs = NEW(mini_obj_list_init(heap_new(sizeof(struct MiniObjList), 0, gHeapTagBarrelObjs, 0)));
    game->window =
        dialog_init(heap_new(sizeof(struct DialogWindow), 0, gHeapTagBarrelWindow, 0), 1, 2, 23, 14);
    dialog_set_sound(game->window, SE_BINK_TALK);

    /* backgrounds: tiles at VRAM + 0 (BG2, BG3) and + 0x4000 (BG0), maps at + 0x7000 (BG2),
     * + 0x6800 (BG3) and + 0x7800 (BG0, cleared) */
    vram_load_packed(gBarrelTiles, BG_TILES(0, 0));
    vram_load_packed(gBarrelHudMap, HUD_MAP);
    vram_load_packed(gBarrelBoardMap, BOARD_MAP);
    vram_load_packed(gBarrelCellTiles, BG_TILES(1, 0));

    if (gSys.gbPlayer == 1)
    {
        vram_load_packed(gBarrelPalettesBright, BG_PALETTE(0));
        vram_load_packed(gBarrelCellPaletteBright + 1, BG_PALETTE(15));
    }
    else
    {
        vram_load_packed(gBarrelPalettes, BG_PALETTE(0));
        vram_load_packed(gBarrelCellPalette, BG_PALETTE(15));
    }

    CpuFillFrom(zero, 0, CELL_MAP, BG_MAP_SIZE);
    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(1) | BGCNT_SCREENBASE(15);
    REG_BUF_BG2CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(14);
    REG_BUF_BG3CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(13);
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON |
                      DISPCNT_OBJ_ON;

    task = draw_task_init(heap_new(sizeof(struct MiniDrawTask), 0, gHeapTagBarrelDrawTask, 0), 8,
                          gHeapTagBarrelDrawTask);
    game->drawTask = task;
    task->task.parent = &game->task;
    game->state = BARREL_GAME_START;
    game->step = BARREL_MENU_ASK;

    {
        struct MiniObjList *list = game->objs;
        struct BarrelBro *mario = mario_init(heap_new(sizeof(struct BarrelBro), 0, gHeapTagBarrelMario, 0));

        game->mario = mario;
        mini_obj_list_append(list, &mario->base);
    }

    {
        struct MiniObjList *list = game->objs;
        struct BarrelBro *luigi = luigi_init(heap_new(sizeof(struct BarrelBro), 0, gHeapTagBarrelLuigi, 0));

        game->luigi = luigi;
        mini_obj_list_append(list, &luigi->base);
    }

    {
        struct MiniObjList *list = game->objs;
        struct BarrelMarks *marks =
            barrel_marks_init(heap_new(sizeof(struct BarrelMarks), 0, gHeapTagBarrelMarks, 0), game->objs);

        game->marks = marks;
        mini_obj_list_append(list, &marks->base);
    }

    {
        struct MiniObjList *list = game->objs;
        struct BarrelClock *clock =
            clock_init(heap_new(sizeof(struct BarrelClock), 0, gHeapTagBarrelClock, 0));

        game->clock = clock;
        mini_obj_list_append(list, &clock->base);
    }

    game->view = NEW(scroller_init(heap_new(sizeof(struct Scroller), 0, gHeapTagBarrelView, 0), 13));
    game->board =
        barrel_board_init(heap_new(sizeof(struct BarrelBoard), 0, gHeapTagBarrelBoard, 0), game->objs);
    game->bestScore = BARREL_GAME_WIN_SCORE - 1;
    game_flag_set(FLAG_BARREL_NEW_BEST, 0);
    write_var(VAR_BARREL_BEST_SCORE, 0);
    game->board->bestScore = read_var(VAR_BARREL_RECORD);
    if (game->board->bestScore < BARREL_GAME_WIN_SCORE - 1)
        game->board->bestScore = BARREL_GAME_WIN_SCORE - 1;

    mini_obj_list_place_sprites(game->objs, 0, 0);
    BG_PALETTE(0)[0] = 0;
    gSys.bgPalDirty = ALL_PALETTES; /* upload every palette */

    return game;
}

/* One frame of the game. */
void barrel_game_step(struct BarrelGame *game)
{
    rand_between(0, 2);

    switch (game->state)
    {
    case BARREL_GAME_START:
        gSys.palMask = -1; /* reload every palette */
        music_play(0, SONG_MINIGAME, -1);
        game->state = BARREL_GAME_FADE_IN;
        /* fall through */

    case BARREL_GAME_FADE_IN:
        if (timer_tick(&game->timer))
            game->state = BARREL_GAME_MENU;
        break;

    case BARREL_GAME_MENU:
        barrel_game_menu(game);
        break;

    case BARREL_GAME_TUTORIAL:
        barrel_game_tutorial(game);
        break;

    case BARREL_GAME_PLAY:
        barrel_game_play(game);
        break;

    case BARREL_GAME_PAUSED:
        barrel_game_paused(game);
        break;

    case BARREL_GAME_FADE_OUT:
        if (timer_tick(&game->timer))
            game->state = BARREL_GAME_EXIT;
        break;

    case BARREL_GAME_EXIT:
        palette_fill(0);
        music_stop(0);
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;

        if (game == NULL)
            return;

        task_delete(&game->task);
        return;

    default:
        break;
    }

    scroller_apply(game->view);
}

extern const u8 gBarrelMarioPracticeScript[];
extern const u8 gBarrelLuigiPracticeScript[];

/* The menu before a game: a timed game, leave, practice or the tutorial. */
void barrel_game_menu(struct BarrelGame *game)
{
    struct Sprite *bink;
    struct DialogSpot spot;
    u32 flags;

    mini_obj_run_script(&game->mario->base);
    mini_obj_run_script(&game->luigi->base);
    bink = game->board->bink->sprite;
    spot.x = bink->x;
    spot.y = bink->y - 24;
    flags = 0;

    switch (game->step)
    {
    case BARREL_MENU_ASK:
        if (dialog_update(game->window) != 0)
            break;
        if (!mini_obj_is_done(&game->mario->base))
            break;

        game->flags &= ~(BARREL_GAME_NO_CLOCK | BARREL_GAME_AFTER_MENU_TUTORIAL);
        if (game->flags & BARREL_GAME_FIRST_TEXT)
        {
            dialog_say(game->window, LANG_TEXT(TEXT_BARREL_GREETING), spot.x, spot.y, flags);
            game->step = BARREL_MENU_GREETING;
            break;
        }

        if (game->flags & BARREL_GAME_WON)
        {
            dialog_say(game->window, LANG_TEXT(TEXT_BARREL_ASK), spot.x, spot.y, flags);
        }
        else
        {
            dialog_say(game->window, LANG_TEXT(TEXT_BARREL_FIRST_ASK), spot.x, spot.y, flags);
            if (game->flags & BARREL_GAME_OFFER_TUTORIAL)
            {
                game->flags &= ~BARREL_GAME_OFFER_TUTORIAL;
                game->window->startChoice = BARREL_ANSWER_TUTORIAL - 1;
                game->window->choice = BARREL_ANSWER_TUTORIAL - 1;
            }
        }

        game->step = BARREL_MENU_ANSWER;
        break;

    case BARREL_MENU_GREETING:

        if (dialog_update(game->window) != 0)
            break;

        game->flags &= ~BARREL_GAME_FIRST_TEXT;
        game->step = BARREL_MENU_ASK;
        break;

    case BARREL_MENU_ANSWER:

        switch (dialog_update(game->window))
        {
        case BARREL_ANSWER_PLAY:
        {
            struct BarrelClock *clock;

            dialog_close(game->window, 0);
            mini_obj_start_script(&game->mario->base, gBarrelMarioToBoardScript);
            mini_obj_start_script(&game->luigi->base, gBarrelLuigiToBoardScript);
            game->step = BARREL_MENU_START;
            board_reset_score(game->board);
            barrel_board_show_scores(game->board);
            clock = game->clock;
            clock->seconds = BARREL_GAME_SECONDS;
            clock->frames = 1;

            if (clock->visible)
                barrel_clock_draw(clock);
            barrel_clock_draw(game->clock);
            break;
        }

        case BARREL_ANSWER_LEAVE:
        case DIALOG_CANCEL:
            dialog_close(game->window, 0);
            mini_obj_start_script(&game->mario->base, gBarrelMarioNoScript);
            mini_obj_start_script(&game->luigi->base, gBarrelLuigiNoScript);
            game->step = BARREL_MENU_LEAVE;
            break;

        case BARREL_ANSWER_PRACTICE:

            dialog_close(game->window, 0);
            mini_obj_start_script(&game->mario->base, gBarrelMarioPracticeScript);
            mini_obj_start_script(&game->luigi->base, gBarrelLuigiPracticeScript);
            game->flags |= BARREL_GAME_NO_CLOCK;
            game->step = BARREL_MENU_PRACTICE;
            board_reset_score(game->board);
            barrel_board_hide_scores(game->board);
            break;

        case BARREL_ANSWER_TUTORIAL:
            dialog_close(game->window, 0);
            mini_obj_start_script(&game->mario->base, gBarrelMarioPracticeScript);
            mini_obj_start_script(&game->luigi->base, gBarrelLuigiPracticeScript);
            game->flags |= BARREL_GAME_AFTER_MENU_TUTORIAL;
            game->step = BARREL_MENU_TUTORIAL;
            barrel_board_hide_scores(game->board);
            break;
        }
        break;

    case BARREL_MENU_PRACTICE:
        if (!mini_obj_is_done(&game->mario->base))
            break;

        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_NO), spot.x, spot.y, flags);
        game->step = BARREL_MENU_START;
        break;

    case BARREL_MENU_TUTORIAL:
        if (!mini_obj_is_done(&game->mario->base))
            break;

        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_RULES), spot.x, spot.y, flags);
        game->step = BARREL_MENU_START;
        break;

    case BARREL_MENU_START:
        if (dialog_update(game->window) != 0)
            break;
        if (!mini_obj_is_done(&game->mario->base))
            break;

        dialog_close(game->window, 0);
        if (game->flags & BARREL_GAME_AFTER_MENU_TUTORIAL)
            game->state = BARREL_GAME_TUTORIAL;
        else
            game->state = BARREL_GAME_PLAY;

        game->step = 0;
        break;

    case BARREL_MENU_LEAVE:
        if (!mini_obj_is_done(&game->mario->base))
            break;

        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_YES), spot.x, spot.y, flags);
        game->step = BARREL_MENU_GOODBYE;
        break;

    case BARREL_MENU_GOODBYE:
        if (dialog_update(game->window) != 0)
            break;

        dialog_close(game->window, 0);
        MINIGAME_FADE(&game->timer, FADE_TO_BLACK, gHeapTagBarrelFade);
        game->state = BARREL_GAME_FADE_OUT;
        break;
    }

    mini_obj_list_place_sprites(game->objs, 0, 0);
    sprites_step_anims();
}

/* The tutorial: walking first, then a row to clear with Mario, then one with Luigi. */
void barrel_game_tutorial(struct BarrelGame *game)
{
    struct Sprite *bink;
    struct DialogSpot spot;
    u32 flags;

    bink = game->board->bink->sprite;
    spot.x = bink->x;
    spot.y = bink->y - 24;
    flags = 0;
    barrel_mario_step(game->mario, game->board);
    barrel_luigi_step(game->luigi, game->board);

    barrel_board_step(game->board, game->objs);
    scroller_step(game->view);
    barrel_marks_step(game->marks, game->board, game->mario->base.pos.x, game->luigi->base.pos.z);
    switch (game->step)
    {
    case BARREL_TUTORIAL_DEAL:
        barrel_board_deal(game->board, gBarrelTutorialDeal1, 0, 1);
        game->board->flags |= BARREL_BOARD_NO_REFILL;
        game->step = BARREL_TUTORIAL_WAIT_DEAL;
        break;

    case BARREL_TUTORIAL_WAIT_DEAL:
        if (dialog_update(game->window) != 0)
            break;
        if (board_is_moving(game->board))
            break;

        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_WALK), spot.x, spot.y, flags);
        game->step = BARREL_TUTORIAL_WALK_TEXT;
        break;

    case BARREL_TUTORIAL_WALK_TEXT:
        if (dialog_update(game->window) != 0)
            break;

        dialog_slide_to(game->window, 240, 160, 10);
        game->step = BARREL_TUTORIAL_WALK_TEXT_AWAY;
        break;

    case BARREL_TUTORIAL_WALK_TEXT_AWAY:
        if (!dialog_slide_step(game->window))
            break;

        dialog_close(game->window, 0);
        marks_show(game->marks);
        game->board->flags &= ~BARREL_BOARD_LOCKED;
        game->mario->moves = game->luigi->moves = 0;

        /* BUG: ~ is missing. No other flag is set here, so it does no harm. */
        game->mario->flags &= BARREL_BRO_NO_MOVE;
        game->luigi->flags &= BARREL_BRO_NO_MOVE;
        game->mario->flags |= BARREL_BRO_NO_SLIDE;
        game->luigi->flags |= BARREL_BRO_NO_SLIDE;

        game->step = BARREL_TUTORIAL_WALK;
        break;

    case BARREL_TUTORIAL_WALK:
        if (game->mario->moves <= 9)
            break;
        if (game->luigi->moves <= 9)
            break;

        game->board->flags |= BARREL_BOARD_LOCKED;
        mario_go_home(game->mario);
        luigi_go_home(game->luigi);
        game->mario->flags |= BARREL_BRO_NO_MOVE;
        game->luigi->flags |= BARREL_BRO_NO_MOVE;

        game->step = BARREL_TUTORIAL_GO_HOME;
        break;

    case BARREL_TUTORIAL_GO_HOME:
        if (!mini_obj_is_done(&game->mario->base))
            break;
        if (!mini_obj_is_done(&game->luigi->base))
            break;

        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_NEXT_BARRELS), spot.x, spot.y, flags);
        game->step = BARREL_TUTORIAL_BARRELS_TEXT;
        break;

    case BARREL_TUTORIAL_BARRELS_TEXT:
        if (dialog_update(game->window) != 0)
            break;

        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_MARIO_MOVES), spot.x, spot.y, flags);
        game->step = BARREL_TUTORIAL_MARIO_TEXT;
        break;

    case BARREL_TUTORIAL_MARIO_TEXT:
        if (dialog_update(game->window) != 0)
            break;

        dialog_slide_to(game->window, 240, 160, 10);
        game->step = BARREL_TUTORIAL_MARIO_TEXT_AWAY;
        break;

    case BARREL_TUTORIAL_MARIO_TEXT_AWAY:
        if (!dialog_slide_step(game->window))
            break;

        barrel_board_deal(game->board, gBarrelTutorialDeal2, 0, 0);
        game->board->flags &= ~BARREL_BOARD_LOCKED;
        game->mario->flags &= ~BARREL_BRO_NO_SLIDE;
        board_reset_score(game->board);

        game->step = BARREL_TUTORIAL_MARIO_PLAYS;
        break;

    case BARREL_TUTORIAL_MARIO_PLAYS:
        if (game->board->linesCleared == 0)
            break;
        if (board_is_moving(game->board))
            break;

        mini_obj_start_script(&game->mario->base, gBarrelMarioTurnScript);
        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_LUIGI_MOVES), spot.x, spot.y, flags);
        game->board->flags |= BARREL_BOARD_LOCKED;
        game->mario->flags |= BARREL_BRO_NO_SLIDE;

        game->step = BARREL_TUTORIAL_LUIGI_TEXT;
        break;

    case BARREL_TUTORIAL_LUIGI_TEXT:
        if (dialog_update(game->window) != 0)
            break;

        dialog_slide_to(game->window, 240, 160, 10);
        game->step = BARREL_TUTORIAL_LUIGI_TEXT_AWAY;
        break;

    case BARREL_TUTORIAL_LUIGI_TEXT_AWAY:
        if (!dialog_slide_step(game->window))
            break;

        game->board->flags &= ~BARREL_BOARD_LOCKED;
        game->luigi->flags &= ~BARREL_BRO_NO_SLIDE;
        board_reset_score(game->board);
        game->step = BARREL_TUTORIAL_LUIGI_PLAYS;
        break;

    case BARREL_TUTORIAL_LUIGI_PLAYS:
        if (game->board->linesCleared == 0)
            break;
        if (board_is_moving(game->board))
            break;

        game->board->flags |= BARREL_BOARD_LOCKED;
        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_GOOD_TEACHER), spot.x, spot.y, flags);
        game->mario->flags |= BARREL_BRO_NO_SLIDE | BARREL_BRO_NO_MOVE;
        game->luigi->flags |= BARREL_BRO_NO_SLIDE | BARREL_BRO_NO_MOVE;
        board_reset_score(game->board);

        game->step = BARREL_TUTORIAL_LAST_TEXT;
        break;

    case BARREL_TUTORIAL_LAST_TEXT:
        if (dialog_update(game->window) != 0)
            break;

        dialog_close(game->window, 0);
        game->board->flags |= BARREL_BOARD_LOCKED;
        game->board->flags &= ~BARREL_BOARD_NO_REFILL;
        game->mario->flags &= ~(BARREL_BRO_NO_SLIDE | BARREL_BRO_NO_MOVE);
        game->luigi->flags &= ~(BARREL_BRO_NO_SLIDE | BARREL_BRO_NO_MOVE);
        game->flags |= BARREL_GAME_NO_CLOCK;

        game->state = BARREL_GAME_PLAY;
        game->step = BARREL_PLAY_DEAL;
        break;
    }

    mini_obj_list_place_sprites(game->objs, 0, 0);
    sprites_step_anims();
}

extern const u8 gBarrelDeal[];
extern const u8 gBarrelBinkRestScript[];

/* A game: deals the board, then plays until the clock runs out, or without a clock until START or 32
   cleared lines. Afterwards the result, the best score, and back to the menu; the first win ends the
   minigame. */
void barrel_game_play(struct BarrelGame *game)
{
    struct Sprite *bink;
    struct DialogSpot spot;
    u32 flags;

    bink = game->board->bink->sprite;
    spot.x = bink->x;
    spot.y = bink->y - 24;
    flags = 0;
    barrel_mario_step(game->mario, game->board);
    barrel_luigi_step(game->luigi, game->board);

    barrel_board_step(game->board, game->objs);

    scroller_step(game->view);
    barrel_marks_step(game->marks, game->board, game->mario->base.pos.x, game->luigi->base.pos.z);
    switch (game->step)
    {
    case BARREL_PLAY_DEAL:
        if (game->flags & BARREL_GAME_NO_CLOCK)
            dialog_open_plain(game->window, LANG_TEXT(TEXT_BARREL_PRACTICING), 64, 136);
        if (game->flags & BARREL_GAME_AFTER_MENU_TUTORIAL)
            game->flags &= ~BARREL_GAME_AFTER_MENU_TUTORIAL;
        else
            barrel_board_deal(game->board, gBarrelDeal, 1, 1);

        game->step = BARREL_PLAY_WAIT_DEAL;
        break;

    case BARREL_PLAY_WAIT_DEAL:
        if (dialog_update(game->window) != 0)
            break;
        if (board_is_moving(game->board))
            break;

        marks_show(game->marks);
        game->board->flags &= ~BARREL_BOARD_LOCKED;
        game->step = BARREL_PLAY_RUN;
        break;

    case BARREL_PLAY_RUN:

        if (game->flags & BARREL_GAME_NO_CLOCK)
        {
            struct BarrelBoard *board = game->board;

            if (board->linesCleared >= BARREL_PRACTICE_LINES)
            {
                board->flags |= BARREL_BOARD_LOCKED;
                marks_hide(game->marks);
                game->step = BARREL_PLAY_PRACTICE_OVER;
                break;
            }

            if (gSys.keys[0].pressed & START_BUTTON)
            {
                board->flags |= BARREL_BOARD_LOCKED;
                marks_hide(game->marks);
                game->step = BARREL_PLAY_PRACTICE_STOPPED;
            }
            break;
        }

        clock_step(game->clock);
        if (game->clock->seconds != 0)
            break;

        marks_hide(game->marks);
        game->board->flags |= BARREL_BOARD_LOCKED;
        game->step = BARREL_PLAY_TIME_UP;
        break;

    case BARREL_PLAY_PRACTICE_OVER:
        if (!mini_obj_is_done(&game->mario->base))
            break;
        if (!mini_obj_is_done(&game->luigi->base))
            break;
        if (board_is_moving(game->board))
            break;

        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_TIRED), spot.x, spot.y, flags);
        game->step = BARREL_PLAY_TIRED_TEXT;
        break;

    case BARREL_PLAY_TIRED_TEXT:
        if (dialog_update(game->window) != 0)
            break;

        dialog_close(game->window, 0);
        mini_obj_start_script(game->board->bink, gBarrelBinkRestScript);
        game->step = BARREL_PLAY_BINK_RESTS;
        break;

    case BARREL_PLAY_BINK_RESTS:
        if (!mini_obj_run_script(game->board->bink))
            break;

        dialog_open_plain(game->window, LANG_TEXT(TEXT_BARREL_PRACTICING), 64, 136);
        board_reset_score(game->board);
        game->step = BARREL_PLAY_RESUME;
        break;

    case BARREL_PLAY_PRACTICE_STOPPED:
        if (!mini_obj_is_done(&game->mario->base))
            break;
        if (!mini_obj_is_done(&game->luigi->base))
            break;
        if (board_is_moving(game->board))
            break;

        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_ASK_QUIT), spot.x, spot.y, flags);
        game->step = BARREL_PLAY_ASK_QUIT;
        break;

    case BARREL_PLAY_ASK_QUIT:
        switch (dialog_update(game->window))
        {
        case DIALOG_YES:
            dialog_close(game->window, 0);
            mini_obj_start_script(&game->mario->base, gBarrelMarioToBoardScript);
            mini_obj_start_script(&game->luigi->base, gBarrelLuigiToBoardScript);
            barrel_board_empty(game->board);

            game->step = BARREL_PLAY_TO_MENU;
            break;

        case DIALOG_NO:
        case DIALOG_CANCEL:
            dialog_open_plain(game->window, LANG_TEXT(TEXT_BARREL_PRACTICING), 64, 136);
            mini_obj_start_script(&game->mario->base, gBarrelMarioNoScript);
            mini_obj_start_script(&game->luigi->base, gBarrelLuigiNoScript);
            game->step = BARREL_PLAY_RESUME;
            break;
        }
        break;

    case BARREL_PLAY_RESUME:
        if (dialog_update(game->window) != 0)
            break;
        if (!mini_obj_is_done(&game->mario->base))
            break;

        game->board->flags &= ~BARREL_BOARD_LOCKED;
        marks_show(game->marks);
        game->step = BARREL_PLAY_RUN;
        break;

    case BARREL_PLAY_TO_MENU:
        if (board_is_moving(game->board))
            break;

        game->step = BARREL_MENU_ASK;
        game->state = BARREL_GAME_MENU;
        break;

    case BARREL_PLAY_TIME_UP:
        if (board_is_moving(game->board))
            break;

        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_TIME_UP), spot.x, spot.y, flags);
        game->step = BARREL_PLAY_RESULT;
        break;

    case BARREL_PLAY_RESULT:
        if (dialog_update(game->window) != 0)
            break;
        if (board_is_moving(game->board))
            break;

        if (game->bestScore < game->board->score)
        {
            game->bestScore = game->board->score;
            write_var(VAR_BARREL_BEST_SCORE, game->bestScore);
            game_flag_set(FLAG_BARREL_NEW_BEST, 1);
        }

        if (game->flags & BARREL_GAME_WON)
        {
            barrel_clock_hide(game->clock);
            dialog_close(game->window, 0);
            barrel_board_empty(game->board);
            game->step = BARREL_PLAY_TO_MENU;
            break;
        }

        if (game->board->score >= BARREL_GAME_WIN_SCORE)
        {
            dialog_say(game->window, LANG_TEXT(TEXT_BARREL_WON), spot.x, spot.y, flags);
            game_flag_set(FLAG_BARREL_WON, 1);
            game->flags |= BARREL_GAME_WON;
            game->step = BARREL_PLAY_WON_TEXT;
        }
        else
        {
            dialog_say(game->window, LANG_TEXT(TEXT_BARREL_LOST), spot.x, spot.y, flags);
            game->step = BARREL_PLAY_LOST_TEXT;
        }
        break;

    case BARREL_PLAY_LOST_TEXT:
        if (dialog_update(game->window) != 0)
            break;

        barrel_clock_hide(game->clock);
        barrel_board_empty(game->board);
        game->step = BARREL_PLAY_TO_MENU;
        break;

    case BARREL_PLAY_WON_TEXT:
        if (dialog_update(game->window) != 0)
            break;

        dialog_close(game->window, 0);
        MINIGAME_FADE(&game->timer, FADE_TO_BLACK, gHeapTagBarrelFade);
        game->state = BARREL_GAME_FADE_OUT;
        break;
    }

    mini_obj_list_place_sprites(game->objs, 0, 0);
    sprites_step_anims();
}

/* Draws the sprites of the frame: sorts them, then writes them to the OAM buffer. */
void barrel_draw_task_step(void)
{
    sprites_draw();
    WRITE_OAM_NODES(gSys.oamCur);
}

/* Paused: START goes back to the game. */
void barrel_game_paused(struct BarrelGame *game)
{
    if (gSys.keys[0].pressed & START_BUTTON)
        game->state = BARREL_GAME_PLAY;
}

/* Destroys the minigame and frees everything it made. The best score goes to the save. */
void barrel_game_destroy(struct BarrelGame *game, u32 flag)
{
    game->task.vtable = gClassBarrelGame;

    write_var(VAR_BARREL_RECORD, game->board->bestScore);
    if (game->board != NULL)
        heap_delete(game->board);
    if (game->view != NULL)
        scroller_destroy(game->view, 3);
    if (game->drawTask != NULL)
        task_delete(&game->drawTask->task);
    if (game->window != NULL)
        dialog_destroy(game->window, 3);
    if (game->objs != NULL)
        MINI_OBJ_DELETE(game->objs);

    minigame_free_sprites();
    task_resume(game->task.parent);
    timer_destroy(&game->timer, 2);
    task_remove(&game->task, flag);
}

/* ==========================================================================
 * The marks of the cursors
 * ========================================================================== */

/* Hides both bars. */
void barrel_marks_hide(struct BarrelMarks *marks)
{
    marks_hide(marks);
}

/* Shows both bars. */
void barrel_marks_show(struct BarrelMarks *marks)
{
    marks_show(marks);
}

/* Destroys the bars. */
void barrel_marks_destroy(struct BarrelMarks *marks, u32 flags)
{
    marks->base.vtable = gClassBarrelMarks;
    mini_obj_destroy(&marks->base, flags);
}

/* ==========================================================================
 * Luigi
 * ========================================================================== */

/* Sends Luigi back to the first row, where he turns around. */
void barrel_luigi_go_home(struct BarrelBro *bro)
{
    BRO_GO_HOME(bro, BARREL_LUIGI_X, BARREL_LUIGI_Y(0), MINI_BRO_UP, gBarrelLuigiTurnScript);
}

/* Destroys Luigi. */
void barrel_luigi_destroy(struct BarrelBro *bro, u32 flags)
{
    bro->base.vtable = gClassBarrelLuigi;
    mini_obj_destroy(&bro->base, flags);
}

/* Makes Luigi, at the first row. */
struct BarrelBro *barrel_luigi_init(struct BarrelBro *bro)
{
    mini_obj_init(&bro->base, BARREL_OBJ_LUIGI);
    bro->base.vtable = gClassBarrelLuigi;
    mini_obj_create_sprite(&bro->base, 0, SPRITE_MINI_LUIGI, 1, 0, 3);
    mini_obj_set_records(&bro->base, gSpriteFrameBaseByMode);
    bro->base.frame = MINI_BRO_RIGHT;
    mini_obj_update_frame(&bro->base);

    bro->base.pos.x = BARREL_LUIGI_X;
    bro->base.pos.z = BARREL_LUIGI_Y(0);
    bro->line = 0;
    bro->moves = 0;
    bro->flags = 0;

    return bro;
}

/* ==========================================================================
 * Mario
 * ========================================================================== */

/* Sends Mario back to the first column, where he turns around. */
void barrel_mario_go_home(struct BarrelBro *bro)
{
    BRO_GO_HOME(bro, BARREL_MARIO_X(0), BARREL_MARIO_Y, MINI_BRO_LEFT, gBarrelMarioTurnScript);
}

/* Destroys Mario. */
void barrel_mario_destroy(struct BarrelBro *bro, u32 flags)
{
    bro->base.vtable = gClassBarrelMario;
    mini_obj_destroy(&bro->base, flags);
}

/* Makes Mario, at the first column. */
struct BarrelBro *barrel_mario_init(struct BarrelBro *bro)
{
    mini_obj_init(&bro->base, BARREL_OBJ_MARIO);
    bro->base.vtable = gClassBarrelMario;
    mini_obj_create_sprite(&bro->base, 0, SPRITE_MINI_MARIO, 1, 0, 3);
    mini_obj_set_records(&bro->base, gSpriteFrameBaseByMode);
    bro->base.frame = MINI_BRO_RIGHT;
    mini_obj_update_frame(&bro->base);

    bro->base.pos.x = BARREL_MARIO_X(0);
    bro->base.pos.z = BARREL_MARIO_Y;
    bro->line = 0;
    bro->moves = 0;
    bro->flags = 0;

    return bro;
}

/* ==========================================================================
 * The board
 * ========================================================================== */

/* Stops the sliding sound if it is playing. */
void barrel_board_stop_sound(struct BarrelBoard *board)
{
    if (board->soundOn != 0)
    {
        board->soundOn = 0;
        sound_stop_song(SE_BARREL_SLIDE);
    }
}

/* Starts the sliding sound unless it is playing. */
void barrel_board_start_sound(struct BarrelBoard *board)
{
    if (board->soundOn == 0)
    {
        board->soundOn++;
        play_sound(SE_BARREL_SLIDE, -1);
    }
}

/* Starts a new score. */
void barrel_board_reset_score(struct BarrelBoard *board)
{
    board_reset_score(board);
}

/* Whether a line is still moving. */
bool barrel_board_is_moving(struct BarrelBoard *board)
{
    s32 i;

    for (i = 0; i < 6; i++)
    {
        if (board->timers[BARREL_ROWS][i] != 0)
            return true;
    }

    for (i = 0; i < 6; i++)
    {
        if (board->timers[BARREL_COLUMNS][i] != 0)
            return true;
    }

    return false;
}

/* The difficulty that goes with the lines cleared so far, 0 to 2. */
s32 barrel_board_level(struct BarrelBoard *board)
{
    if (board->linesCleared <= 7)
        return 0;
    if (board->linesCleared < 16)
        return 1;
    return 2;
}

/* Gives a piece the look and the kind of a board value; 0 changes nothing. */
void barrel_board_set_color(u32 unused, struct MiniObj *piece, u32 value)
{
    if (value != 0)
    {
        value--;
        switch (value)
        {
        case 0:
            piece->kind = BARREL_OBJ_COLOR1;
            break;
        case 1:
            piece->kind = BARREL_OBJ_COLOR2;
            break;
        case 2:
            piece->kind = BARREL_OBJ_COLOR3;
            break;
        case 3:
            piece->kind = BARREL_OBJ_COLOR4;
            break;
        case 4:
            piece->kind = BARREL_OBJ_COLOR5;
            break;
        }

        sprite_set_anim(piece->sprite, value, 0, NULL, 0);
    }
}

/* Destroys the board (its pieces belong to the object list). */
void barrel_board_destroy(void *ptr, u32 flags)
{
    if (flags & 1)
        heap_delete(ptr);
}

/* ==========================================================================
 * The clock
 * ========================================================================== */

/* Winds the clock up. */
void barrel_clock_wind_up(struct BarrelClock *clock)
{
    clock->seconds = BARREL_GAME_SECONDS;
    clock->frames = 0;
}

/* One frame of the clock. */
void barrel_clock_step(struct BarrelClock *clock)
{
    clock_step(clock);
}

/* Destroys the clock. */
void barrel_clock_destroy(struct BarrelClock *clock, u32 flags)
{
    clock->base.vtable = gClassBarrelClock;
    mini_obj_destroy(&clock->base, flags);
}

/* Makes the clock, not visible yet. */
struct BarrelClock *barrel_clock_init(struct BarrelClock *clock)
{
    return clock_init(clock);
}

/* ==========================================================================
 * The draw task
 * ========================================================================== */

/* Destroys the draw task. */
void barrel_draw_task_destroy(struct MiniDrawTask *drawTask, u32 flags)
{
    drawTask->task.vtable = gClassBarrelDrawTask;
    task_remove(&drawTask->task, flags);
}

/* Makes the draw task. */
struct MiniDrawTask *barrel_draw_task_init(struct MiniDrawTask *drawTask, u8 prio, const u8 *tag)
{
    return draw_task_init(drawTask, prio, tag);
}
