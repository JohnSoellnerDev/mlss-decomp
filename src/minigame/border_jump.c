/* agbcc: -fno-builtin */
/* "Border Jump": the bros jump over the rope that the two turners swing. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "math/vec3_lerp.h"
#include "minigame/border_jump.h"
#include "minigame/common.h"
#include "minigame/dialog_window.h"
#include "minigame/minigame_start.h"
#include "minigame/tile_canvas.h"
#include "script/script_vars.h"
#include "struct/dialog_window.h"
#include "struct/lang_text.h"
#include "struct/mini_obj.h"
#include "struct/rope_jump.h"
#include "struct/songs.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/text_obj.h"
#include "struct/vec.h"
#include "system/fade_task.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"

/* The colors of the canvas the rope is drawn on */
#define ROPE_COLOR_SHADOW 1
#define ROPE_COLOR_DARK 2
#define ROPE_COLOR_LIGHT 3

struct MiniObj;

extern const struct TaskClass gClassBorderJump[];

struct Scroller;

extern const struct MiniObjClass gClassBorderFlagpole[];
extern const u8 gHeapTagBorderFlag[];
extern const u8 gHeapTagBorderPole[];
extern const u8 gHeapTagBorderFireworks[];
extern const u8 gHeapTagBorderScore[];
extern const u8 gBorderFlagPlaceScript[];
extern const u8 gBorderPolePlaceScript[];
extern const u8 gBorderFireworksHideScript[];
extern const u8 gBorderScoreHideScript[];

extern const u8 gBorderBroRecords[];
extern const u8 gBorderDirectionAnims[]; /* the first animation of each way to face */
extern const u8 gBorderTurnerAnims[]; /* those of the turners' states, for the first way to face */

/* Shows a brother (he flickers after a hit), behind the rope or in front of it, by the height of its
 * middle. */
void border_bro_draw(struct BorderBro *bro, s32 ropeY)
{
    if (bro->hitTime != 0)
    {
        if ((bro->hitTime >> 1) & 1)
            mini_obj_hide(&bro->base);
        else
            mini_obj_show(&bro->base);
    }
    else
    {
        mini_obj_show(&bro->base);
    }
    mini_obj_update_frame(&bro->base);
    if (ropeY < bro->base.jumpY - 0x800)
        bro->base.sprite->priority.bits.prio0 = bro->base.sprite->priority.bits.prio1 =
            bro->base.sprite->priority.bits.prio2 = bro->base.sprite->priority.bits.prio3 = 3;
    else
        bro->base.sprite->priority.bits.prio0 = bro->base.sprite->priority.bits.prio1 =
            bro->base.sprite->priority.bits.prio2 = bro->base.sprite->priority.bits.prio3 = 2;
}

/* Shows a turner: the animation for what he does and where he faces, behind the rope or in front of it. */
void border_turner_draw(struct MiniObj *turner)
{
    struct Sprite *sprite;
    const u8 *directionAnims;

    if (turner->anim != turner->prevAnim || turner->frame != turner->prevFrame)
    {
        switch (turner->anim)
        {
        case BORDER_TURNER_STAND:
        case BORDER_TURNER_WALK:
        case BORDER_TURNER_TALK:
        case BORDER_TURNER_SWING:
            sprite = turner->sprite;
            directionAnims = gBorderDirectionAnims;
            sprite_set_anim(sprite, directionAnims[turner->frame] + gBorderTurnerAnims[turner->anim], 0, NULL,
                            0);
            if (turner->anim == BORDER_TURNER_STAND)
                turner->sprite->flags.bits.hold = 1;
            break;
        }
    }
    if (turner->pos.z < 0x8800)
        turner->sprite->priority.bits.prio0 = 3;
    else
        turner->sprite->priority.bits.prio0 = 2;
    mini_obj_update_shadow(turner);
}

/* Makes the flagpole with its flag, the fireworks and the score. */
struct BorderFlagpole *border_flagpole_init(struct BorderFlagpole *flagpole, struct MiniObjList *list)
{
    flagpole->vtable = gClassBorderFlagpole;
    flagpole->flag =
        mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderFlag, 0), BORDER_OBJ_FLAG);
    mini_obj_list_append(list, flagpole->flag);
    flagpole->pole =
        mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderPole, 0), BORDER_OBJ_POLE);
    mini_obj_list_append(list, flagpole->pole);
    flagpole->fireworks =
        mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderFireworks, 0), BORDER_OBJ_FIREWORKS);
    mini_obj_list_append(list, flagpole->fireworks);
    flagpole->score =
        mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderScore, 0), BORDER_OBJ_SCORE);
    mini_obj_list_append(list, flagpole->score);
    mini_obj_create_sprite(flagpole->flag, 4, SPRITE_BORDER_JUMP, 0, BORDER_ANIM_FLAG, 3);
    mini_obj_create_sprite(flagpole->pole, 4, SPRITE_BORDER_JUMP, 0, BORDER_ANIM_POLE, 3);
    mini_obj_create_sprite(flagpole->fireworks, 4, SPRITE_BORDER_JUMP, 0, BORDER_ANIM_FIREWORKS, 1);
    mini_obj_create_sprite(flagpole->score, 4, SPRITE_BORDER_JUMP, 0, BORDER_ANIM_FIREWORKS, 1);
    mini_obj_run_new_script(flagpole->flag, gBorderFlagPlaceScript);
    mini_obj_run_new_script(flagpole->pole, gBorderPolePlaceScript);
    mini_obj_run_new_script(flagpole->fireworks, gBorderFireworksHideScript);
    mini_obj_run_new_script(flagpole->score, gBorderScoreHideScript);
    return flagpole;
}

extern const struct TaskClass gClassBorderDrawTask[];
extern const struct MiniObjClass gClassBorderTurner[];
extern const struct MiniObjClass gClassBorderBro[];
extern const u8 gHeapTagBorderFade[];
extern const u8 gHeapTagRopeCode[];

/* A routine in the rope's RAM copy of the code */
#define ROPE_ROUTINE(type, rope, routine) ((type)((rope)->code + ((u8 *)(routine) - (u8 *)rope_routines)))

/* border_turner_init, inline */
static inline struct MiniObj *turner_init(struct MiniObj *turner, const void *script)
{
    mini_obj_init(turner, BORDER_OBJ_TURNER);
    turner->vtable = gClassBorderTurner;
    mini_obj_create_sprite(turner, 4, SPRITE_BORDER_BRO, 0, 0, 3);
    mini_obj_create_shadow(turner, 0, SPRITE_MINI_SHADOW, 0, 0, 3);
    mini_obj_run_new_script(turner, script);
    border_turner_draw(turner);
    return turner;
}

/* border_bro_init, inline */
static inline struct BorderBro *bro_init(struct BorderBro *bro, u32 sprite, const void *script)
{
    mini_obj_init(&bro->base, BORDER_OBJ_BRO);
    bro->base.vtable = gClassBorderBro;
    border_bro_reset(bro);
    mini_obj_create_sprite(&bro->base, 0, sprite, 1, 0, 2);
    mini_obj_create_shadow(&bro->base, 0, SPRITE_MINI_SHADOW, 0, 0, 3);
    mini_obj_run_new_script(&bro->base, script);
    mini_obj_set_records(&bro->base, gBorderBroRecords);
    border_bro_draw(bro, 0);
    return bro;
}

/* rope_init, inline */
static inline struct Rope *rope_make(struct Rope *rope, u32 gravity, u32 damping, u32 segmentLength)
{
    u32 size = (u32)rope_routines_end - (u32)rope_routines;
    void *block;
    u8 *code;
    s32 i;

    block = heap_alloc_block(0, size + 3, gHeapTagRopeCode);
    rope->codeBlock = block;
    code = (u8 *)ALIGN_UP(block, 4);
    CpuCopy32(rope_routines, code, size);
    rope->code = code;
    for (i = 0; i < ROPE_POINTS; i++)
    {
        vec3_set(&rope->points[i], 0, 0, 0);
        vec3_set(&rope->velocities[i], 0, 0, 0);
        vec3_set(&rope->prevPoints[i], 0, 0, 0);
    }
    rope->gravity = gravity;
    rope->damping = damping;
    rope->segmentLength = segmentLength;
    return rope;
}

/* border_draw_task_init, inline */
static inline struct MiniDrawTask *draw_task_init(struct MiniDrawTask *drawTask, u8 prio, const u8 *tag)
{
    task_insert(&drawTask->task, prio, tag);
    drawTask->task.vtable = gClassBorderDrawTask;
    drawTask->scrollY = 0;
    drawTask->scrollX = 0;
    return drawTask;
}

static inline s32 clamp_level(s32 level)
{
    if (level > 1)
    {
        if (level > BORDER_JUMP_LEVELS)
            level = BORDER_JUMP_LEVELS;
    }
    else
    {
        level = 1;
    }
    return level;
}

static inline void rope_delete(struct Rope *rope)
{
    heap_free(rope->codeBlock);
    heap_delete(rope);
}

#define ADD_OBJ(game, obj)                       \
    {                                            \
        struct MiniObjList *list = (game)->objs; \
                                                 \
        mini_obj_list_append(list, obj);         \
    }

/* Puts an end of the rope into the hands of a turner. */
#define PUT_ROPE_END(game, point, turner)          \
    {                                              \
        s32 x = (turner)->pos.x;                   \
        s32 y = (turner)->pos.y + (turner)->jumpY; \
        s32 z = (turner)->pos.z;                   \
        struct Rope *rope = (game)->rope;          \
                                                   \
        y -= ROPE_HAND_HEIGHT;                     \
        rope->points[point].x = x;                 \
        rope->points[point].y = y;                 \
        rope->points[point].z = z;                 \
    }

extern const u8 gBorderTiles[];
extern const u8 gBorderMap[];
extern const u8 gBorderPalettesBright[];
extern const u8 gBorderPalettes[];
extern const u8 gHeapTagBorderObjs[];
extern const u8 gHeapTagBorderWindow[];
extern const u8 gHeapTagBorderCanvas[];
extern const u8 gHeapTagBorderDrawTask[];
extern const u8 gHeapTagBorderBanner[];
extern const u8 gHeapTagBorderScroller[];
extern const u8 gHeapTagBorderFlagpole[];
extern const u8 gHeapTagBorderMissMarks[];
extern const u8 gHeapTagBorderTurner0[];
extern const u8 gHeapTagBorderTurner1[];
extern const u8 gHeapTagBorderMario[];
extern const u8 gHeapTagBorderLuigi[];
extern const u8 gHeapTagRope[];
extern const u8 gBorderTurner0PlaceLeftScript[];
extern const u8 gBorderTurner1PlaceLeftScript[];
extern const u8 gBorderMarioPlaceRightScript[];
extern const u8 gBorderLuigiPlaceRightScript[];
extern const u8 gBorderMarioEnterRightScript[];
extern const u8 gBorderLuigiEnterRightScript[];
extern const u8 gBorderTurner0PlaceRightScript[];
extern const u8 gBorderTurner1PlaceRightScript[];
extern const u8 gBorderMarioPlaceLeftScript[];
extern const u8 gBorderLuigiPlaceLeftScript[];
extern const u8 gBorderMarioEnterLeftScript[];
extern const u8 gBorderLuigiEnterLeftScript[];

/* Makes the game. The first time the brothers stand at the right of the turners, once they have passed at the
 * left. */
struct BorderJump *border_jump_init(struct BorderJump *game, u8 prio, const u8 *tag)
{
    s32 i;
    s32 *coords;
    struct Rope *rope;
    s32 x1;
    s32 z1;
    u16 slots;
    struct MiniDrawTask *drawTask;
    s32 x0;
    s32 z0;
    s32 level;

    task_insert(&game->task, prio, tag);
    game->task.vtable = gClassBorderJump;
    timer_init_default(&game->wait);
    MINIGAME_FADE(&game->wait, FADE_FROM_BLACK, gHeapTagBorderFade);
    game->phase = BORDER_JUMP_START;
    game->step = 0;
    write_var(VAR_BORDER_JUMP_LEVEL, 0);
    game_var_write(GAME_VAR_BORDER_JUMP_SCORE, 0);
    game->openLevels = read_var(VAR_BORDER_JUMP_OPEN_LEVELS);
    game->openLevels = level = clamp_level(game->openLevels);
    game->level = level;
    game->score = 0;
    game->flags = 0;
    if (!game_flag_get(FLAG_BORDER_JUMP_CLEARED))
        game->flags |= BORDER_JUMP_NOT_PASSED;
    if (!game_flag_get(FLAG_BORDER_JUMP_VISITED))
    {
        game_flag_set(FLAG_BORDER_JUMP_VISITED, 1);
        game->flags |= BORDER_JUMP_GREETING | BORDER_JUMP_OFFER_PRACTICE;
    }
    game->flags |= BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_NO_HITS;
    script_gates_open_all();
    vram_load_packed(gBorderTiles, (void *)VRAM);
    vram_load_packed(gBorderMap, (void *)(VRAM + 0x7000));
    if (gSys.gbPlayer == 1)
        vram_load_packed(gBorderPalettesBright, BG_PALETTE(0));
    else
        vram_load_packed(gBorderPalettes, BG_PALETTE(0));
    game->objs = mini_obj_list_init(heap_new(sizeof(struct MiniObjList), 0, gHeapTagBorderObjs, 0));
    game->window =
        dialog_init(heap_new(sizeof(struct DialogWindow), 0, gHeapTagBorderWindow, 0), 1, 2, 0x17, 0xD);
    dialog_set_sound(game->window, SE_BORDER_TALK);
    game->canvas = tile_canvas_init(heap_new(sizeof(struct TileCanvas), 0, gHeapTagBorderCanvas, 0), 2, 3,
                                    0x1D, 0xE, 0, (u8)0);
    tile_canvas_set_color(game->canvas, ROPE_COLOR_SHADOW, 4, 4, 4);
    tile_canvas_set_color(game->canvas, ROPE_COLOR_DARK, 16, 6, 0);
    tile_canvas_set_color(game->canvas, ROPE_COLOR_LIGHT, 31, 26, 0);
    tile_canvas_set_color(game->canvas, 4, 0, 0, 31);
    drawTask = draw_task_init(heap_new(sizeof(struct MiniDrawTask), 0, gHeapTagBorderDrawTask, 0), 8,
                              gHeapTagBorderDrawTask);
    game->drawTask = drawTask;
    drawTask->task.parent = &game->task;
    game->banner = banner_init(heap_new(sizeof(struct Banner), 0, gHeapTagBorderBanner, 0));
    game->view = scroller_init(heap_new(sizeof(struct Scroller), 0, gHeapTagBorderScroller, 0), 8);
    scroller_set_pos(game->view, BORDER_VIEW_X, BORDER_VIEW_MENU);
    scroller_step(game->view);
    REG_BUF_BG3CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(14);
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
    LOAD_SPRITE(0, SPRITE_MINI_MARIO);
    obj_palettes_load(0, SPRITE_MINI_MARIO, 0, 0, 0, &slots, -1);
    LOAD_SPRITE(0, SPRITE_MINI_LUIGI);
    obj_palettes_load(0, SPRITE_MINI_LUIGI, 0, 0, 0, &slots, -1);
    LOAD_SPRITE(0, SPRITE_MINI_MARIO_YES);
    LOAD_SPRITE(0, SPRITE_MINI_LUIGI_YES);
    LOAD_SPRITE(0, SPRITE_MINI_MARIO_NOD);
    LOAD_SPRITE(0, SPRITE_MINI_LUIGI_NOD);
    LOAD_SPRITE(0, SPRITE_MINI_SHADOW);
    obj_palettes_load(0, SPRITE_MINI_SHADOW, 0, 0, 0, &slots, -1);
    LOAD_SPRITE(4, SPRITE_BORDER_JUMP);
    obj_palettes_load(4, SPRITE_BORDER_JUMP, 0, 0, 0, &slots, -1);
    LOAD_SPRITE(4, SPRITE_BORDER_BRO);
    obj_palettes_load(4, SPRITE_BORDER_BRO, 0, 0, 0, &slots, -1);
    game->flagpole = border_flagpole_init(
        heap_new(sizeof(struct BorderFlagpole), 0, gHeapTagBorderFlagpole, 0), game->objs);
    game->missMarks = miss_marks_init(heap_new(sizeof(struct MissMarks), 0, gHeapTagBorderMissMarks, 0));
    if (game->flags & BORDER_JUMP_NOT_PASSED)
    {
        ADD_OBJ(game,
                game->turners[0] = turner_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderTurner0, 0),
                                               gBorderTurner0PlaceLeftScript));
        ADD_OBJ(game,
                game->turners[1] = turner_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderTurner1, 0),
                                               gBorderTurner1PlaceLeftScript));
        ADD_OBJ(game,
                &(game->bros[0] = bro_init(heap_new(sizeof(struct BorderBro), 0, gHeapTagBorderMario, 0),
                                           SPRITE_MINI_MARIO, gBorderMarioPlaceRightScript))
                     ->base);
        ADD_OBJ(game,
                &(game->bros[1] = bro_init(heap_new(sizeof(struct BorderBro), 0, gHeapTagBorderLuigi, 0),
                                           SPRITE_MINI_LUIGI, gBorderLuigiPlaceRightScript))
                     ->base);
        border_jump_start_bros(game, gBorderMarioEnterRightScript, gBorderLuigiEnterRightScript);
    }
    else
    {
        ADD_OBJ(game,
                game->turners[0] = turner_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderTurner0, 0),
                                               gBorderTurner0PlaceRightScript));
        ADD_OBJ(game,
                game->turners[1] = turner_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBorderTurner1, 0),
                                               gBorderTurner1PlaceRightScript));
        ADD_OBJ(game,
                &(game->bros[0] = bro_init(heap_new(sizeof(struct BorderBro), 0, gHeapTagBorderMario, 0),
                                           SPRITE_MINI_MARIO, gBorderMarioPlaceLeftScript))
                     ->base);
        ADD_OBJ(game,
                &(game->bros[1] = bro_init(heap_new(sizeof(struct BorderBro), 0, gHeapTagBorderLuigi, 0),
                                           SPRITE_MINI_LUIGI, gBorderLuigiPlaceLeftScript))
                     ->base);
        border_jump_start_bros(game, gBorderMarioEnterLeftScript, gBorderLuigiEnterLeftScript);
    }
    rope = rope_make(heap_new(sizeof(struct Rope), 0, gHeapTagRope, 0), 0x20, 0xE8, 0x600);
    game->rope = rope;
    coords = &rope->points[0].x;
    x0 = game->turners[0]->pos.x;
    z0 = game->turners[0]->pos.z;
    x1 = game->turners[1]->pos.x;
    z1 = game->turners[1]->pos.z;
    i = 0;
    {
        s32 *points;
        s32 *pointY;
        u32 y;
        s32 offset;
        struct MiniObjList *objs;
        struct Scroller *view;
        struct MiniObj *turner;

        view = game->view;
        objs = game->objs;
        points = &rope->points[0].x;
        turner = game->turners[0];
        for (; i < ROPE_POINTS; i++)
        {
            coords[i * 3] = (x1 - x0) * i / (ROPE_POINTS - 1) + x0;
            y = turner->pos.y + turner->jumpY;
            /* the y of point i */
            pointY = points + 1;
            offset = i * sizeof(struct Vec3);
            *(s32 *)((u8 *)pointY + offset) = y - ROPE_HAND_HEIGHT;
            coords[i * 3 + 2] = (z1 - z0) * i / (ROPE_POINTS - 1) + z0;
        }
        mini_obj_list_place_sprites(objs, 0, view->pixelY);
    }
    BG_PALETTE(0)[0] = 0;
    gSys.bgPalDirty = 0xFFFF;
    return game;
}

/* Destroys the game and saves how many levels are open. */
void border_jump_destroy(struct BorderJump *game, u32 flags)
{
    game->task.vtable = gClassBorderJump;
    write_var(VAR_BORDER_JUMP_OPEN_LEVELS, game->openLevels);
    if (game->openLevels > 1)
        game_flag_set(FLAG_BORDER_JUMP_CLEARED, 1);
    if (game->rope != NULL)
        rope_delete(game->rope);
    if (game->missMarks != NULL)
        miss_marks_destroy(game->missMarks, 3);
    if (game->flagpole != NULL)
        MINI_OBJ_DELETE(game->flagpole);
    if (game->view != NULL)
        scroller_destroy(game->view, 3);
    if (game->banner != NULL)
        banner_destroy(game->banner, 3);
    if (game->drawTask != NULL)
        task_delete(&game->drawTask->task);
    if (game->canvas != NULL)
        tile_canvas_destroy(game->canvas, 3);
    if (game->window != NULL)
        dialog_destroy(game->window, 3);
    if (game->objs != NULL)
        MINI_OBJ_DELETE(game->objs);
    minigame_free_sprites();
    task_resume(game->task.parent);
    timer_destroy(&game->wait, 2);
    task_remove(&game->task, flags);
}

void border_jump_step(struct BorderJump *game)
{
    switch (game->phase)
    {
    case BORDER_JUMP_START:
        gSys.palMask = -1;
        music_play(0, SONG_BORDER_JUMP, -1);
        game->phase = BORDER_JUMP_FADE_IN;
        break;
    case BORDER_JUMP_FADE_IN:
        if (timer_tick(&game->wait))
            game->phase = BORDER_JUMP_MENU;
        else
            border_jump_move_rope(game);
        break;
    case BORDER_JUMP_MENU:
        border_jump_menu(game);
        break;
    case BORDER_JUMP_TUTORIAL:
        border_jump_tutorial(game);
        break;
    case BORDER_JUMP_PLAY:
        border_jump_play(game);
        break;
    case BORDER_JUMP_PAUSED:
        border_jump_paused(game);
        break;
    case BORDER_JUMP_FADE_OUT:
        if (timer_tick(&game->wait))
            game->phase = BORDER_JUMP_EXIT;
        break;
    case BORDER_JUMP_EXIT:
        palette_fill(0);
        music_stop(0);
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;
        if (game != NULL)
            task_delete(&game->task);
        return;
    default:
        break;
    }
    game->turners[1]->sprite->palMask = game->turners[0]->sprite->palMask << 1;
    scroller_apply(game->view);
}

extern const u8 gBorderJumpScript[];

extern const struct MiniObjClass gClassBorderEmote[];

/* border_emote_init, inline */
static inline struct MiniObj *emote_init(struct MiniObj *emote, u32 anim, u32 x, s32 y, u32 z)
{
    mini_obj_init(emote, BORDER_OBJ_EMOTE);
    emote->vtable = gClassBorderEmote;
    mini_obj_create_sprite(emote, 2, SPRITE_EMOTE, 0, anim, 1);
    emote->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    mini_obj_set_pos(emote, x, y, z);
    mini_obj_wait(emote, 30);
    return emote;
}

/* border_jump_start_bros and border_jump_start_turners, inline */
static inline void start_bros(struct BorderJump *game, const void *marioScript, const void *luigiScript)
{
    mini_obj_start_script(&game->bros[0]->base, marioScript);
    mini_obj_start_script(&game->bros[1]->base, luigiScript);
}

static inline void start_turners(struct BorderJump *game, const void *script0, const void *script1)
{
    mini_obj_start_script(game->turners[0], script0);
    mini_obj_start_script(game->turners[1], script1);
}

/* rope_middle_x and rope_middle_z, inline */
static inline s32 rope_center_x(struct Rope *rope)
{
    s32 sum = 0;
    s32 i;

    for (i = 0; i < ROPE_POINTS; i++)
        sum += rope->points[i].x;
    return sum / ROPE_POINTS;
}

static inline s32 rope_center_z(struct Rope *rope)
{
    s32 sum = 0;
    s32 i;

    for (i = 0; i < ROPE_POINTS; i++)
        sum += rope->points[i].z;
    return sum / ROPE_POINTS;
}

/* rope_touches, inline */
static inline u32 rope_near(struct BorderJump *game, u32 x, u32 y, u32 z, u32 dist)
{
    struct Rope *rope = game->rope;
    u32 point[3];
    u8 hit;

    point[0] = x;
    point[1] = y;
    point[2] = z;
    hit = ROPE_ROUTINE(u32 (*)(struct Rope *, u32 *, u32), rope, rope_stop_points_near)(rope, point,
                                                                                        dist * dist) != 0;
    return hit;
}

/* border_emote_step, inline */
static inline void emote_step(struct MiniObj *emote, struct MiniObjList *list)
{
    mini_obj_run_script(emote);
    if (emote->sprite->flags.bits.hold)
    {
        if (mini_obj_is_done(emote))
            mini_obj_list_delete(list, emote);
    }
}

/* One frame of everything but the talking: the turners, the rope, the brothers (with BORDER_JUMP_JUMP_INPUT
 * Mario jumps with A, Luigi with B), whether the rope hits them, and the other objects. */
void border_jump_step_objs(struct BorderJump *game)
{
    s32 ropeX;
    s32 ropeZ;
    s32 i;
    struct MiniObj *node;
    struct MiniObj *next;

    ropeX = rope_center_x(game->rope);
    ropeZ = rope_center_z(game->rope);
    scroller_step(game->view);

    for (i = 0; i < 2; i++)
    {
        struct MiniObj *turner = game->turners[i];

        mini_obj_keep_frame(turner);
        if (game->flags & BORDER_JUMP_FACE_ROPE)
            border_jump_face(game, turner, ropeX, ropeZ);
        mini_obj_run_script(turner);
        border_turner_draw(turner);
    }

    border_jump_move_rope(game);

    for (i = 0; i < 2; i++)
    {
        struct BorderBro *bro = game->bros[i];

        mini_obj_keep_frame(&bro->base);
        if (game->flags & BORDER_JUMP_FACE_ROPE)
            border_jump_face(game, &bro->base, ropeX, ropeZ);
        if (!(game->flags & BORDER_JUMP_NO_HITS) &&
            rope_near(game, bro->base.pos.x, bro->base.pos.y + bro->base.jumpY, bro->base.pos.z, 0x800) &&
            bro->hitTime == 0)
        {
            play_sound(SE_BORDER_HIT, -1);
            bro->hitTime = BORDER_HIT_TIME;
            bro->misses++;
            if (!(game->flags & BORDER_JUMP_NO_MISS_MARKS))
                miss_marks_take(game->missMarks, i, bro->misses);
        }
        if (bro->hitTime != 0)
            bro->hitTime--;
        if (game->flags & BORDER_JUMP_JUMP_INPUT)
        {
            struct KeyRecord *keys = &gSys.keys[0];

            if ((((keys->pressed & A_BUTTON) && i == 0) || ((keys->pressed & B_BUTTON) && i == 1)) &&
                mini_obj_is_done(&bro->base))
                mini_obj_start_script(&bro->base, gBorderJumpScript);
        }
        mini_obj_run_script(&bro->base);
        border_bro_draw(bro, game->rope->points[ROPE_POINTS / 2].y);
    }

    for (node = game->objs->head; node != NULL; node = next)
    {
        next = node->next;
        switch (node->kind)
        {
        case BORDER_OBJ_FLAG:
        case BORDER_OBJ_POLE:
        case BORDER_OBJ_FIREWORKS:
        case BORDER_OBJ_SCORE:
            mini_obj_run_script(node);
            break;
        case BORDER_OBJ_EMOTE:
            emote_step(node, game->objs);
            break;
        }
    }
    miss_marks_update(game->missMarks);
    banner_update(game->banner);
    mini_obj_list_place_sprites(game->objs, 0, game->view->pixelY);
}

extern const u8 gHeapTagBorderEmote[];
extern const u8 gBorderTurnerTalkScript[];
extern const u8 gBorderMarioYesScript[];
extern const u8 gBorderLuigiYesScript[];
extern const u8 gBorderMarioNoScript[];
extern const u8 gBorderLuigiNoScript[];
extern const u8 gBorderMarioPracticeScript[];
extern const u8 gBorderLuigiPracticeScript[];
extern const u8 gBorderMarioToRopeFromRightScript[];
extern const u8 gBorderLuigiToRopeFromRightScript[];
extern const u8 gBorderMarioToRopeFromLeftScript[];
extern const u8 gBorderLuigiToRopeFromLeftScript[];
extern const u8 gBorderTurner0ToRopeScript[];
extern const u8 gBorderTurner1ToRopeScript[];
extern const u8 gBorderMarioLeaveRightScript[];
extern const u8 gBorderLuigiLeaveRightScript[];
extern const u8 gBorderMarioLeaveLeftScript[];
extern const u8 gBorderLuigiLeaveLeftScript[];

/* One of the turners says a text. */
#define TURNER_SAYS(game, turner, text, spot, flags)                        \
    dialog_say((game)->window, LANG_TEXT(text), (spot).x, (spot).y, flags); \
    mini_obj_start_script((game)->turners[turner], gBorderTurnerTalkScript)

/* A brother is surprised. */
#define ADD_EMOTE(game, bro, anim)                                                                     \
    mini_obj_list_append((game)->objs,                                                                 \
                         emote_init(heap_new(sizeof(struct MiniObj), 1, gHeapTagBorderEmote, 0), anim, \
                                    (bro)->base.pos.x, (bro)->base.pos.y - 0x2000, (bro)->base.pos.z))

/* The turners greet the brothers and ask whether they want to jump, and which level; then everyone goes to
 * the rope, or the brothers leave. */
void border_jump_menu(struct BorderJump *game)
{
    s32 i;
    struct DialogSpot spot0;
    u32 flags0;
    struct DialogSpot spot1;
    u32 flags1;

    border_jump_step_objs(game);
    if (game->flags & BORDER_JUMP_NOT_PASSED)
    {
        spot0.x = game->turners[0]->sprite->x + 0x10;
        flags0 = DIALOG_SIDE_TAIL;
    }
    else
    {
        spot0.x = game->turners[0]->sprite->x - 0x10;
        flags0 = DIALOG_SIDE_TAIL | DIALOG_MIRROR_TAIL;
    }
    spot0.y = game->turners[0]->sprite->y - 0x18;
    spot1.x = game->turners[1]->sprite->x;
    spot1.y = game->turners[1]->sprite->y - 0x20;
    flags1 = 0;

    switch (game->step)
    {
    case MENU_ASK:
    {
        s32 busy = dialog_update(game->window);

        if (busy != 0)
            break;
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        game->flags &= ~BORDER_JUMP_ROPE_FOLLOWS;
        if (game->flags & BORDER_JUMP_GREETING)
        {
            ADD_EMOTE(game, game->bros[0], busy);
            ADD_EMOTE(game, game->bros[1], busy);
            mini_obj_wait(&game->bros[0]->base, 60);
            game->step = MENU_GREETING;
            break;
        }
        switch (game->openLevels)
        {
        case 1:
            dialog_say(game->window, LANG_TEXT(TEXT_BORDER_ASK_LEVEL1), spot1.x, spot1.y, flags1);
            if (game->flags & BORDER_JUMP_OFFER_PRACTICE)
            {
                game->flags &= ~BORDER_JUMP_OFFER_PRACTICE;
                game->window->choice = game->window->startChoice = BORDER_ANSWER_PRACTICE - 1;
            }
            mini_obj_start_script(game->turners[1], gBorderTurnerTalkScript);
            game->step = MENU_ANSWER;
            break;
        case 2:
            TURNER_SAYS(game, 1, TEXT_BORDER_ASK_LEVEL2, spot1, flags1);
            game->step = MENU_ANSWER;
            break;
        case 3:
            TURNER_SAYS(game, 1, TEXT_BORDER_ASK_LEVEL3, spot1, flags1);
            game->step = MENU_ANSWER;
            break;
        case 4:
            TURNER_SAYS(game, 1, TEXT_BORDER_ASK_LEVEL4, spot1, flags1);
            game->step = MENU_ANSWER;
            break;
        case 5:
            TURNER_SAYS(game, 1, TEXT_BORDER_ASK_WHICH, spot1, flags1);
            game->step = MENU_WHICH_LEVEL;
            break;
        default:
            game->step = MENU_SAY_LATER;
            break;
        }
        break;
    }
    case MENU_GREETING:
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        TURNER_SAYS(game, 1, TEXT_BORDER_SURPRISE, spot1, flags1);
        game->step = MENU_GREETING_2;
        break;
    case MENU_GREETING_2:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_MEMORIES, spot0, flags0);
        game->step = MENU_GREETING_3;
        break;
    case MENU_GREETING_3:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 1, TEXT_BORDER_LET_YOU_PASS, spot1, flags1);
        for (i = 0; i < 2; i++)
            mini_obj_wait(&game->bros[i]->base, 60);
        mini_obj_set_script(&game->bros[0]->base, gBorderMarioYesScript);
        mini_obj_set_script(&game->bros[1]->base, gBorderLuigiYesScript);
        game->step = MENU_GREETING_4;
        break;
    case MENU_GREETING_4:
    {
        s32 busy = dialog_update(game->window);

        if (busy != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_CANT_LET_YOU_IN, spot0, flags0);
        game->flags &= ~BORDER_JUMP_GREETING;
        game->step = busy;
        break;
    }
    case MENU_ANSWER:
    {
        s32 answer = dialog_update(game->window);

        switch (answer)
        {
        case DIALOG_YES:
            dialog_close(game->window, 0);
            start_bros(game, gBorderMarioYesScript, gBorderLuigiYesScript);
            game->step = answer;
            break;
        case DIALOG_NO:
        case DIALOG_CANCEL:
            dialog_close(game->window, 0);
            start_bros(game, gBorderMarioNoScript, gBorderLuigiNoScript);
            game->step = MENU_SAY_LATER;
            break;
        case BORDER_ANSWER_PRACTICE:
            dialog_close(game->window, 0);
            start_bros(game, gBorderMarioPracticeScript, gBorderLuigiPracticeScript);
            game->flags |= BORDER_JUMP_NO_MISS_MARKS;
            game->step = MENU_RULES;
            break;
        }
        break;
    }
    case MENU_RULES:
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_RULES, spot0, flags0);
        game->step = MENU_RULES_FLAG;
        break;
    case MENU_RULES_FLAG:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 1, TEXT_BORDER_RULES_FLAG, spot1, flags1);
        game->step = MENU_RULES_PRACTICE;
        break;
    case MENU_RULES_PRACTICE:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_PRACTICE_FIRST, spot0, flags0);
        game->step = MENU_GO_TO_ROPE;
        break;
    case MENU_GO_TO_ROPE:
        if (dialog_update(game->window) != 0)
            break;
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        if (game->flags & BORDER_JUMP_NOT_PASSED)
        {
            start_bros(game, gBorderMarioToRopeFromRightScript, gBorderLuigiToRopeFromRightScript);
            start_turners(game, gBorderTurner0ToRopeScript, gBorderTurner1ToRopeScript);
        }
        else
        {
            start_bros(game, gBorderMarioToRopeFromLeftScript, gBorderLuigiToRopeFromLeftScript);
            start_turners(game, gBorderTurner0ToRopeScript, gBorderTurner1ToRopeScript);
        }
        scroller_glide_to(game->view, BORDER_VIEW_X, BORDER_VIEW_ROPE);
        game->flags |= BORDER_JUMP_ROPE_FOLLOWS;
        dialog_close(game->window, 0);
        if (game->flags & BORDER_JUMP_NO_MISS_MARKS)
            game->phase = BORDER_JUMP_TUTORIAL;
        else
            game->phase = BORDER_JUMP_PLAY;
        game->step = MENU_ASK;
        break;
    case MENU_SAY_LATER:
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_LATER, spot0, flags0);
        game->step = MENU_LEAVE;
        break;
    case MENU_LEAVE:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        if (game->flags & BORDER_JUMP_NOT_PASSED)
            start_bros(game, gBorderMarioLeaveRightScript, gBorderLuigiLeaveRightScript);
        else
            start_bros(game, gBorderMarioLeaveLeftScript, gBorderLuigiLeaveLeftScript);
        game->step = MENU_LEAVING;
        break;
    case MENU_LEAVING:
        if (mini_obj_is_done(&game->bros[0]->base))
        {
            MINIGAME_FADE(&game->wait, FADE_TO_BLACK, gHeapTagBorderFade);
            game->phase = BORDER_JUMP_FADE_OUT;
        }
        break;
    case MENU_WHICH_LEVEL:
        switch (game->level = dialog_update(game->window))
        {
        case 1:
        case 2:
        case 3:
        case 4:
            dialog_close(game->window, 0);
            start_bros(game, gBorderMarioYesScript, gBorderLuigiYesScript);
            game->step = MENU_GO_TO_ROPE;
            break;
        case BORDER_JUMP_LEVELS:
        case DIALOG_CANCEL:
            game->level = BORDER_JUMP_LEVELS;
            dialog_close(game->window, 0);
            start_bros(game, gBorderMarioNoScript, gBorderLuigiNoScript);
            game->step = MENU_ASK_LEVEL5;
            break;
        }
        break;
    case MENU_ASK_LEVEL5:
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        TURNER_SAYS(game, 1, TEXT_BORDER_ASK_LEVEL5, spot1, flags0);
        game->step = MENU_ANSWER;
        break;
    }
    sprites_step_anims();
}

extern const s8 gBorderSectorFrames[];
extern const u8 gBorderScoreRecords[];
extern const u8 gBorderScoreRiseScript[];
extern const void *const gBorderFireworksScripts[];

extern const void *const gBorderTurner0Patterns[];
extern const void *const gBorderTurner1Patterns[];

/* border_bro_reset, inline */
static inline void bro_reset(struct BorderBro *bro)
{
    bro->hitTime = 0;
    bro->misses = 0;
}

/* border_flagpole_show_score, inline */
static inline void flagpole_show_score(struct BorderFlagpole *flagpole, u32 score)
{
    mini_obj_start_script(flagpole->fireworks, gBorderFireworksScripts[score - 2]);
    sprite_set_anim(flagpole->score->sprite, gBorderScoreRecords[score - 2], -1, NULL, 0);
    mini_obj_show(flagpole->score);
    mini_obj_start_script(flagpole->score, gBorderScoreRiseScript);
}

extern const u8 gBorderTurner0ReadyScript[];
extern const u8 gBorderTurner1ReadyScript[];
extern const u8 gBorderFlagLowerScript[];
extern const u8 gBorderTurner0Pattern1[];
extern const u8 gBorderTurner1Pattern1[];
extern const u8 gBorderFlagRiseSlowScript[];
extern const u8 gBorderFlagRiseScript[];
extern const u8 gBorderMarioBackRightScript[];
extern const u8 gBorderLuigiBackRightScript[];
extern const u8 gBorderTurner0BackLeftScript[];
extern const u8 gBorderTurner1BackLeftScript[];
extern const u8 gBorderMarioBackLeftScript[];
extern const u8 gBorderLuigiBackLeftScript[];
extern const u8 gBorderTurner0BackRightScript[];
extern const u8 gBorderTurner1BackRightScript[];
extern const u8 gBorderLookUpScript[];
extern const u8 gBorderPracticeRightScript[];
extern const u8 gBorderPracticeLeftScript[];
extern const u8 gBorderPracticeBothScript[];

/* The practice: Mario jumps, Luigi jumps, then each over the rope and both together, again and again until
 * they make it. */
void border_jump_tutorial(struct BorderJump *game)
{
    struct KeyRecord *keys = &gSys.keys[0];
    struct DialogSpot spot0;
    struct DialogSpot spot1;

    border_jump_step_objs(game);
    spot0.x = game->turners[0]->sprite->x;
    spot0.y = game->turners[0]->sprite->y - 0x20;
    spot1.x = game->turners[1]->sprite->x;
    spot1.y = game->turners[1]->sprite->y - 0x10;
    switch (game->step)
    {
    case PRACTICE_GET_READY:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        game->step = PRACTICE_MARIO;
        game->flags &= ~(BORDER_JUMP_NO_MISS_MARKS | BORDER_JUMP_NO_HITS);
        break;
    case PRACTICE_MARIO:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_MARIO_JUMP, spot0, DIALOG_AT_LEFT);
        game->flags &= ~BORDER_JUMP_ROPE_FOLLOWS;
        game->step = PRACTICE_MARIO_SLIDE;
        break;
    case PRACTICE_MARIO_SLIDE:
        if (dialog_update(game->window) != 0)
            break;
        dialog_slide_to(game->window, 0, 0, 10);
        game->step = PRACTICE_MARIO_KEY;
        break;
    case PRACTICE_MARIO_KEY:
        if (!dialog_slide_step(game->window))
            break;
        if (keys->pressed & A_BUTTON)
        {
            mini_obj_start_script(&game->bros[0]->base, gBorderJumpScript);
            game->step = PRACTICE_MARIO_RIGHT;
        }
        else if (keys->pressed & B_BUTTON)
        {
            mini_obj_start_script(&game->bros[1]->base, gBorderJumpScript);
            game->step = PRACTICE_MARIO_WRONG;
        }
        break;
    case PRACTICE_MARIO_RIGHT:
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        TURNER_SAYS(game, 1, TEXT_BORDER_OK, spot1, DIALOG_AT_LEFT);
        game->step = PRACTICE_LUIGI;
        break;
    case PRACTICE_MARIO_WRONG:
        if (!mini_obj_is_done(&game->bros[1]->base))
            break;
        TURNER_SAYS(game, 1, TEXT_BORDER_NOT_YOUR_TURN, spot1, DIALOG_AT_RIGHT);
        game->step = PRACTICE_MARIO;
        break;
    case PRACTICE_LUIGI:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_LUIGI_JUMP, spot0, DIALOG_AT_RIGHT);
        game->step = PRACTICE_LUIGI_SLIDE;
        break;
    case PRACTICE_LUIGI_SLIDE:
        if (dialog_update(game->window) != 0)
            break;
        dialog_slide_to(game->window, 240, 0, 10);
        game->step = PRACTICE_LUIGI_KEY;
        break;
    case PRACTICE_LUIGI_KEY:
        if (!dialog_slide_step(game->window))
            break;
        if (keys->pressed & B_BUTTON)
        {
            mini_obj_start_script(&game->bros[1]->base, gBorderJumpScript);
            game->step = PRACTICE_LUIGI_RIGHT;
        }
        else if (keys->pressed & A_BUTTON)
        {
            mini_obj_start_script(&game->bros[0]->base, gBorderJumpScript);
            game->step = PRACTICE_LUIGI_WRONG;
        }
        break;
    case PRACTICE_LUIGI_RIGHT:
        if (!mini_obj_is_done(&game->bros[1]->base))
            break;
        TURNER_SAYS(game, 1, TEXT_BORDER_OK, spot1, DIALOG_AT_RIGHT);
        game->step = PRACTICE_MARIO_ROPE;
        break;
    case PRACTICE_LUIGI_WRONG:
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        TURNER_SAYS(game, 1, TEXT_BORDER_TAKE_A_BREAK, spot1, DIALOG_AT_LEFT);
        game->step = PRACTICE_LUIGI;
        break;
    case PRACTICE_MARIO_ROPE:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_MARIO_ROPE, spot0, DIALOG_AT_LEFT);
        game->step = PRACTICE_MARIO_SWING;
        break;
    case PRACTICE_MARIO_SWING:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        start_turners(game, gBorderPracticeRightScript, gBorderPracticeRightScript);
        game->flags |= BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_JUMP_INPUT | BORDER_JUMP_FACE_ROPE;
        game->step = PRACTICE_MARIO_RESULT;
        break;
    case PRACTICE_MARIO_RESULT:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        game->flags &= ~(BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_JUMP_INPUT);
        if (game->bros[0]->misses != 0)
        {
            TURNER_SAYS(game, 1, TEXT_BORDER_FAILURE, spot1, DIALOG_AT_LEFT);
            game->step = PRACTICE_MARIO_SWING;
        }
        else
        {
            TURNER_SAYS(game, 1, TEXT_BORDER_INCREDIBLE, spot1, DIALOG_AT_LEFT);
            game->step = PRACTICE_LUIGI_ROPE;
        }
        bro_reset(game->bros[0]);
        break;
    case PRACTICE_LUIGI_ROPE:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_LUIGI_ROPE, spot0, DIALOG_AT_RIGHT);
        game->step = PRACTICE_LUIGI_SWING;
        break;
    case PRACTICE_LUIGI_SWING:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        start_turners(game, gBorderPracticeLeftScript, gBorderPracticeLeftScript);
        game->flags |= BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_JUMP_INPUT;
        game->step = PRACTICE_LUIGI_RESULT;
        break;
    case PRACTICE_LUIGI_RESULT:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        game->flags &= ~(BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_JUMP_INPUT);
        if (game->bros[1]->misses != 0)
        {
            TURNER_SAYS(game, 1, TEXT_BORDER_FAILURE, spot1, DIALOG_AT_RIGHT);
            game->step = PRACTICE_LUIGI_SWING;
        }
        else
        {
            TURNER_SAYS(game, 1, TEXT_BORDER_INCREDIBLE, spot1, DIALOG_AT_RIGHT);
            game->step = PRACTICE_BOTH_ROPE;
        }
        bro_reset(game->bros[1]);
        break;
    case PRACTICE_BOTH_ROPE:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_BOTH_ROPE, spot0, 0);
        game->step = PRACTICE_BOTH_SWING;
        break;
    case PRACTICE_BOTH_SWING:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        start_turners(game, gBorderPracticeBothScript, gBorderPracticeBothScript);
        game->flags |= BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_JUMP_INPUT;
        game->step = PRACTICE_BOTH_RESULT;
        break;
    case PRACTICE_BOTH_RESULT:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        game->flags &= ~(BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_JUMP_INPUT | BORDER_JUMP_FACE_ROPE);
        if (game->bros[0]->misses != 0 || game->bros[1]->misses != 0)
        {
            TURNER_SAYS(game, 1, TEXT_BORDER_FAILURE, spot1, 0);
            game->step = PRACTICE_BOTH_SWING;
        }
        else
        {
            TURNER_SAYS(game, 1, TEXT_BORDER_INCREDIBLE, spot1, 0);
            game->step = PRACTICE_OVER;
        }
        bro_reset(game->bros[0]);
        bro_reset(game->bros[1]);
        break;
    case PRACTICE_OVER:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_PRACTICE_OVER, spot0, 0);
        game->step = PRACTICE_WALK_BACK;
        break;
    case PRACTICE_WALK_BACK:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        scroller_glide_to(game->view, BORDER_VIEW_X, BORDER_VIEW_MENU);
        game->flags =
            (game->flags | BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_NO_HITS) & ~BORDER_JUMP_NO_MISS_MARKS;
        start_bros(game, gBorderMarioBackRightScript, gBorderLuigiBackRightScript);
        start_turners(game, gBorderTurner0BackLeftScript, gBorderTurner1BackLeftScript);
        game->step = PRACTICE_DONE;
        break;
    case PRACTICE_DONE:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        game->phase = BORDER_JUMP_MENU;
        game->step = MENU_ASK;
        break;
    }
    sprites_step_anims();
}

/* Plays the chosen level until its pattern is over or a brother has missed three times; then the score or the
 * question whether to try again, and back to the menu. */
void border_jump_play(struct BorderJump *game)
{
    struct DialogSpot spot0;
    struct DialogSpot spot1;

    spot0.x = game->turners[0]->sprite->x;
    spot0.y = game->turners[0]->sprite->y - 0x18;
    spot1.x = game->turners[1]->sprite->x;
    spot1.y = game->turners[1]->sprite->y - 0x10;
    border_jump_step_objs(game);

    if (!(game->flags & BORDER_JUMP_NO_HITS) &&
        (game->bros[0]->misses > BORDER_JUMP_MAX_MISSES || game->bros[1]->misses > BORDER_JUMP_MAX_MISSES))
    {
        play_sound(SE_BORDER_GAME_OVER, -1);
        start_turners(game, gBorderTurner0ReadyScript, gBorderTurner1ReadyScript);
        mini_obj_start_script(game->flagpole->flag, gBorderFlagLowerScript);
        game->flags = (game->flags & ~BORDER_JUMP_JUMP_INPUT) | BORDER_JUMP_NO_HITS;
        game->step = PLAY_GAME_OVER;
    }

    switch (game->step)
    {
    case PLAY_GET_READY:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        game->flags &= ~BORDER_JUMP_NO_HITS;
        banner_show_level(game->banner, game->level);
        miss_marks_show(game->missMarks);
        game->step = PLAY_START;
        break;
    case PLAY_START:
        if (!miss_marks_are_done(game->missMarks))
            break;
        if (game->level == BORDER_JUMP_LEVELS)
        {
            start_turners(game, gBorderTurner0Pattern1, gBorderTurner1Pattern1);
            mini_obj_start_script(game->flagpole->flag, gBorderFlagRiseSlowScript);
            game->pattern = 0;
        }
        else
        {
            start_turners(game, gBorderTurner0Patterns[game->level - 1],
                          gBorderTurner1Patterns[game->level - 1]);
            mini_obj_start_script(game->flagpole->flag, gBorderFlagRiseScript);
        }
        game->flags |= BORDER_JUMP_JUMP_INPUT | BORDER_JUMP_FACE_ROPE;
        game->step = PLAY_SWING;
        break;
    case PLAY_SWING:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        if (game->level == BORDER_JUMP_LEVELS)
        {
            if (++game->pattern >= BORDER_JUMP_FINAL_PATTERNS)
            {
                TURNER_SAYS(game, 0, TEXT_BORDER_COOL, spot0, 0);
                game->flags &= ~(BORDER_JUMP_JUMP_INPUT | BORDER_JUMP_FACE_ROPE);
                game->step = PLAY_CLEARED;
            }
            else
            {
                start_turners(game, gBorderTurner0Patterns[game->pattern],
                              gBorderTurner1Patterns[game->pattern]);
                game->step = PLAY_SWING;
            }
        }
        else
        {
            TURNER_SAYS(game, 0, TEXT_BORDER_COOL, spot0, 0);
            game->openLevels = clamp_level(game->openLevels + 1);
            game->flags &= ~(BORDER_JUMP_JUMP_INPUT | BORDER_JUMP_FACE_ROPE);
            game->step = PLAY_CLEARED;
        }
        break;
    case PLAY_GAME_OVER:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        TURNER_SAYS(game, 1, TEXT_GAME_OVER, spot1, 0);
        bro_reset(game->bros[0]);
        bro_reset(game->bros[1]);
        game->step = PLAY_ASK_AGAIN;
        break;
    case PLAY_ASK_AGAIN:
        if (dialog_update(game->window) != 0)
            break;
        TURNER_SAYS(game, 0, TEXT_BORDER_ASK_AGAIN, spot0, 0);
        game->step = PLAY_ANSWER;
        break;
    case PLAY_ANSWER:
        switch (dialog_update(game->window))
        {
        case DIALOG_YES:
            dialog_close(game->window, 0);
            miss_marks_hide(game->missMarks);
            start_bros(game, gBorderMarioYesScript, gBorderLuigiYesScript);
            game->step = PLAY_AGAIN;
            break;
        case DIALOG_NO:
        case DIALOG_CANCEL:
            dialog_close(game->window, 0);
            miss_marks_hide(game->missMarks);
            start_bros(game, gBorderMarioNoScript, gBorderLuigiNoScript);
            game->step = PLAY_GIVE_UP;
            break;
        }
        break;
    case PLAY_AGAIN:
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        game->step = PLAY_GET_READY;
        break;
    case PLAY_GIVE_UP:
        if (!mini_obj_is_done(&game->bros[0]->base))
            break;
        if (game->flags & BORDER_JUMP_NOT_PASSED)
        {
            start_bros(game, gBorderMarioBackRightScript, gBorderLuigiBackRightScript);
            start_turners(game, gBorderTurner0BackLeftScript, gBorderTurner1BackLeftScript);
        }
        else
        {
            start_bros(game, gBorderMarioBackLeftScript, gBorderLuigiBackLeftScript);
            start_turners(game, gBorderTurner0BackRightScript, gBorderTurner1BackRightScript);
        }
        scroller_glide_to(game->view, BORDER_VIEW_X, BORDER_VIEW_MENU);
        game->flags &= ~BORDER_JUMP_FACE_ROPE;
        game->step = PLAY_GAVE_UP;
        break;
    case PLAY_GAVE_UP:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        TURNER_SAYS(game, 1, TEXT_BORDER_TRY_AGAIN, spot1, 0);
        game->flags &= ~BORDER_JUMP_ROPE_FOLLOWS;
        game->phase = BORDER_JUMP_MENU;
        game->step = MENU_LEAVE;
        break;
    case PLAY_CLEARED:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        banner_show_clear(game->banner);
        scroller_glide_to(game->view, BORDER_VIEW_X, BORDER_VIEW_FLAG);
        game->step = PLAY_SCORE;
        break;
    case PLAY_SCORE:
    {
        if (!banner_is_done(game->banner))
            break;
        start_bros(game, gBorderLookUpScript, gBorderLookUpScript);
        game->score = 2 * (BORDER_JUMP_MAX_MISSES + 1) - game->bros[0]->misses - game->bros[1]->misses;
        flagpole_show_score(game->flagpole, game->score);
        write_var(VAR_BORDER_JUMP_LEVEL, game->level);
        game_var_write(GAME_VAR_BORDER_JUMP_SCORE, game->score);
        game->step = PLAY_WALK_BACK;
        break;
    }
    case PLAY_WALK_BACK:
        if (!mini_obj_is_done(game->flagpole->fireworks))
            break;
        scroller_glide_to(game->view, BORDER_VIEW_X, BORDER_VIEW_MENU);
        game->flags |= BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_NO_HITS;
        start_bros(game, gBorderMarioBackLeftScript, gBorderLuigiBackLeftScript);
        start_turners(game, gBorderTurner0BackRightScript, gBorderTurner1BackRightScript);
        game->step = PLAY_LAST_WORDS;
        break;
    case PLAY_LAST_WORDS:
        if (!mini_obj_is_done(game->turners[0]))
            break;
        if (game->flags & BORDER_JUMP_NOT_PASSED)
        {
            TURNER_SAYS(game, 1, TEXT_BORDER_BE_CAREFUL, spot1, 0);
            game->step = PLAY_DONE;
        }
        else
        {
            game->phase = BORDER_JUMP_MENU;
            game->step = MENU_LEAVE;
        }
        game->flags &= ~BORDER_JUMP_NOT_PASSED;
        break;
    case PLAY_DONE:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        game->phase = BORDER_JUMP_MENU;
        game->step = MENU_LEAVE;
        break;
    }
    sprites_step_anims();
}

/* Draws the rope and its shadow on the canvas, with the middle of the rope in the middle of the canvas. */
void border_jump_draw_rope(struct BorderJump *game)
{
    struct Rope *rope;
    s32 camY;
    s32 x;
    s32 y;
    s32 i;
    struct Vec2 line[2];

    camY = game->view->y;
    if (game->flags & BORDER_JUMP_ROPE_FOLLOWS)
    {
        tile_canvas_clear(game->canvas);
        y = 0;
        x = 0;
        rope = game->rope;
        for (i = 0; i < ROPE_POINTS; i++)
        {
            x += rope->points[i].x;
            y += rope->points[i].y + rope->points[i].z;
        }
        x = (-DIV(x, ROPE_POINTS) >> 8) + 64;
        y = ((camY - DIV(y, ROPE_POINTS)) >> 8) + 64;
        tile_canvas_scroll(game->canvas, x, y);
        for (i = 0; i < ROPE_POINTS - 1; i++)
        {
            struct Rope *rope = game->rope;

            line[0].x = x + (rope->points[i].x >> 8);
            line[0].y = ((rope->points[i].z - camY) >> 8) + y;
            line[1].x = x + (rope->points[i + 1].x >> 8);
            line[1].y = ((rope->points[i + 1].z - camY) >> 8) + y;
            tile_canvas_draw_thick_line(game->canvas, line, ROPE_COLOR_SHADOW);
        }
        for (i = 0; i < ROPE_POINTS - 1; i++)
        {
            struct Rope *rope = game->rope;

            line[0].x = x + (rope->points[i].x >> 8);
            line[0].y = ((rope->points[i].y + rope->points[i].z - camY) >> 8) + y;
            line[1].x = x + (rope->points[i + 1].x >> 8);
            line[1].y = ((rope->points[i + 1].y + rope->points[i + 1].z - camY) >> 8) + y;
            tile_canvas_draw_thick_line(game->canvas, line, (i & 2) ? ROPE_COLOR_DARK : ROPE_COLOR_LIGHT);
        }
        tile_canvas_upload(game->canvas);
    }
}

/* Draws the sprites of the frame, then the rope. */
void border_draw_task_step(struct MiniDrawTask *drawTask)
{
    struct BorderJump *game = (struct BorderJump *)drawTask->task.parent;

    sprites_draw();
    WRITE_OAM_NODES(gSys.oamCur);
    border_jump_draw_rope(game);
}

/* Turns somebody towards a point. */
void border_jump_face(struct BorderJump *game, struct MiniObj *obj, s32 x, s32 z)
{
    u32 angle = arc_tan2((obj->pos.x - x) >> 8, (obj->pos.z - z) >> 8);
    u32 sector = (angle + 0x1000) >> 13;

    obj->frame = gBorderSectorFrames[sector];
}

/* Puts the rope's two ends into the hands of the turners and moves the rope by a frame. */
void border_jump_move_rope(struct BorderJump *game)
{
    if (game->flags & BORDER_JUMP_ROPE_FOLLOWS)
    {
        PUT_ROPE_END(game, 0, game->turners[0]);
        PUT_ROPE_END(game, ROPE_POINTS - 1, game->turners[1]);
        ROPE_ROUTINE(void (*)(struct Rope *), game->rope, rope_move)(game->rope);
    }
}

void border_jump_paused(struct BorderJump *game)
{
    if (gSys.keys[0].pressed & START_BUTTON)
        game->phase = BORDER_JUMP_PLAY;
}

void border_jump_start_turners(struct BorderJump *game, const void *script0, const void *script1)
{
    mini_obj_start_script(game->turners[0], script0);
    mini_obj_start_script(game->turners[1], script1);
}

void border_jump_start_bros(struct BorderJump *game, const void *marioScript, const void *luigiScript)
{
    mini_obj_start_script(&game->bros[0]->base, marioScript);
    mini_obj_start_script(&game->bros[1]->base, luigiScript);
}

/* Shows the score of a level (2 to 6) on its way up, with the fireworks for it. */
void border_flagpole_show_score(struct BorderFlagpole *flagpole, u32 score)
{
    mini_obj_start_script(flagpole->fireworks, gBorderFireworksScripts[score - 2]);
    sprite_set_anim(flagpole->score->sprite, gBorderScoreRecords[score - 2], -1, NULL, 0);
    mini_obj_show(flagpole->score);
    mini_obj_start_script(flagpole->score, gBorderScoreRiseScript);
}

void border_flagpole_destroy(struct BorderFlagpole *flagpole, u32 flags)
{
    flagpole->vtable = gClassBorderFlagpole;
    if (flags & 1)
        heap_delete(flagpole);
}

void border_turner_destroy(struct MiniObj *turner, u32 flags)
{
    turner->vtable = gClassBorderTurner;
    mini_obj_destroy(turner, flags);
}

struct MiniObj *border_turner_init(struct MiniObj *turner, const void *script)
{
    mini_obj_init(turner, BORDER_OBJ_TURNER);
    turner->vtable = gClassBorderTurner;
    mini_obj_create_sprite(turner, 4, SPRITE_BORDER_BRO, 0, 0, 3);
    mini_obj_create_shadow(turner, 0, SPRITE_MINI_SHADOW, 0, 0, 3);
    mini_obj_run_new_script(turner, script);
    border_turner_draw(turner);
    return turner;
}

void border_bro_reset(struct BorderBro *bro)
{
    bro->hitTime = 0;
    bro->misses = 0;
}

void border_bro_destroy(struct BorderBro *bro, u32 flags)
{
    bro->base.vtable = gClassBorderBro;
    mini_obj_destroy(&bro->base, flags);
}

struct BorderBro *border_bro_init(struct BorderBro *bro, u32 sprite, const void *script)
{
    mini_obj_init(&bro->base, BORDER_OBJ_BRO);
    bro->base.vtable = gClassBorderBro;
    border_bro_reset(bro);
    mini_obj_create_sprite(&bro->base, 0, sprite, 1, 0, 2);
    mini_obj_create_shadow(&bro->base, 0, SPRITE_MINI_SHADOW, 0, 0, 3);
    mini_obj_run_new_script(&bro->base, script);
    mini_obj_set_records(&bro->base, gBorderBroRecords);
    border_bro_draw(bro, 0);
    return bro;
}

/* One frame of an emote: it goes once its animation is over and its time is up. */
void border_emote_step(struct MiniObj *emote, struct MiniObjList *list)
{
    mini_obj_run_script(emote);
    if (emote->sprite->flags.bits.hold && mini_obj_is_done(emote))
        mini_obj_list_delete(list, emote);
}

void border_emote_destroy(struct MiniObj *emote, u32 flags)
{
    emote->vtable = gClassBorderEmote;
    mini_obj_destroy(emote, flags);
}

struct MiniObj *border_emote_init(struct MiniObj *emote, u32 anim, u32 x, u32 y, u32 z)
{
    mini_obj_init(emote, BORDER_OBJ_EMOTE);
    emote->vtable = gClassBorderEmote;
    mini_obj_create_sprite(emote, 2, SPRITE_EMOTE, 0, anim, 1);
    emote->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    mini_obj_set_pos(emote, x, y, z);
    mini_obj_wait(emote, 30);
    return emote;
}

/* The mean z of the points */
s32 rope_middle_z(struct Rope *rope)
{
    s32 sum = 0;
    s32 i;

    for (i = 0; i < ROPE_POINTS; i++)
        sum += rope->points[i].z;
    return sum / ROPE_POINTS;
}

/* The mean x of the points */
s32 rope_middle_x(struct Rope *rope)
{
    s32 sum = 0;
    s32 i;

    for (i = 0; i < ROPE_POINTS; i++)
        sum += rope->points[i].x;
    return sum / ROPE_POINTS;
}

/* Whether the rope comes within dist of the point (x, y, z) */
u32 rope_touches(struct Rope *rope, u32 x, u32 y, u32 z, u32 dist)
{
    u32 point[3];
    u8 hit;

    point[0] = x;
    point[1] = y;
    point[2] = z;
    hit = ROPE_ROUTINE(u32 (*)(struct Rope *, u32 *, u32), rope, rope_stop_points_near)(rope, point,
                                                                                        dist * dist) != 0;
    return hit;
}

/* Moves the rope by a frame. */
void rope_step(struct Rope *rope)
{
    ROPE_ROUTINE(void (*)(struct Rope *), rope, rope_move)(rope);
}

void rope_destroy(struct Rope *rope, u32 flags)
{
    heap_free(rope->codeBlock);
    if (flags & 1)
        heap_delete(rope);
}

struct Rope *rope_init(struct Rope *rope, u32 gravity, u32 damping, u32 segmentLength)
{
    u32 size = (u32)rope_routines_end - (u32)rope_routines;
    void *block;
    u8 *code;
    s32 i;

    block = heap_alloc_block(0, size + 3, gHeapTagRopeCode);
    rope->codeBlock = block;
    code = (u8 *)ALIGN_UP(block, 4);
    CpuCopy32(rope_routines, code, size);
    rope->code = code;
    for (i = 0; i < ROPE_POINTS; i++)
    {
        vec3_set(&rope->points[i], 0, 0, 0);
        vec3_set(&rope->velocities[i], 0, 0, 0);
        vec3_set(&rope->prevPoints[i], 0, 0, 0);
    }
    rope->gravity = gravity;
    rope->damping = damping;
    rope->segmentLength = segmentLength;
    return rope;
}

void border_draw_task_destroy(struct MiniDrawTask *drawTask, u32 flags)
{
    drawTask->task.vtable = gClassBorderDrawTask;
    task_remove(&drawTask->task, flags);
}

struct MiniDrawTask *border_draw_task_init(struct MiniDrawTask *drawTask, u8 prio, const u8 *tag)
{
    task_insert(&drawTask->task, prio, tag);
    drawTask->task.vtable = gClassBorderDrawTask;
    drawTask->scrollY = 0;
    drawTask->scrollX = 0;
    return drawTask;
}
