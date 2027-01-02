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
#include "script/script_vars.h"
#include "struct/dialog_window.h"
#include "struct/emote.h"
#include "struct/mini_obj.h"
#include "struct/party.h"
#include "struct/rope_jump.h"
#include "struct/songs.h"
#include "struct/sound_ids.h"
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

/* The routines that move the rope run from its copy of them in the heap (Rope.code). */
typedef void (*RopeMoveRoutine)(Rope *rope);
typedef u32 (*RopeTouchRoutine)(Rope *rope, u32 *point, u32 distSq);

/* A routine in the copy, in a method of Rope */
#define ROPE_ROUTINE(type, routine) ((type)(code + (routine - rope_routines)))

/* The colors of the canvas the rope is drawn on */
#define ROPE_COLOR_SHADOW 1

#define ROPE_COLOR_DARK  2
#define ROPE_COLOR_LIGHT 3

const u8 gBorderMap[] = {
#include "data/minigame/border_jump/gBorderMap.inc"
};

const u8 gBorderTiles[] = {
#include "data/minigame/border_jump/gBorderTiles.inc"
};

const u8 gBorderPalettes[] = {
#include "data/minigame/border_jump/gBorderPalettes.inc"
};

const u8 gBorderPalettesBright[] = {
#include "data/minigame/border_jump/gBorderPalettesBright.inc"
};

const u8 gBorderBroRecords[] = {
#include "data/minigame/border_jump/gBorderBroRecords.inc"
};

/* the first animation of each way to face */
const u8 gBorderDirectionAnims[] = {
#include "data/minigame/border_jump/gBorderDirectionAnims.inc"
};

/* those of the turners' states, for the first way to face */
const u8 gBorderTurnerAnims[] = {
#include "data/minigame/border_jump/gBorderTurnerAnims.inc"
};

const s8 gBorderSectorFrames[] = {
#include "data/minigame/border_jump/gBorderSectorFrames.inc"
};

const s16 gBorderMarioPlaceLeftScript[] = {
#include "data/minigame/border_jump/gBorderMarioPlaceLeftScript.inc"
};

const s16 gBorderLuigiPlaceLeftScript[] = {
#include "data/minigame/border_jump/gBorderLuigiPlaceLeftScript.inc"
};

const s16 gBorderMarioPlaceRightScript[] = {
#include "data/minigame/border_jump/gBorderMarioPlaceRightScript.inc"
};

const s16 gBorderLuigiPlaceRightScript[] = {
#include "data/minigame/border_jump/gBorderLuigiPlaceRightScript.inc"
};

const s16 gBorderMarioEnterLeftScript[] = {
#include "data/minigame/border_jump/gBorderMarioEnterLeftScript.inc"
};

const s16 gBorderLuigiEnterLeftScript[] = {
#include "data/minigame/border_jump/gBorderLuigiEnterLeftScript.inc"
};

const s16 gBorderMarioEnterRightScript[] = {
#include "data/minigame/border_jump/gBorderMarioEnterRightScript.inc"
};

const s16 gBorderLuigiEnterRightScript[] = {
#include "data/minigame/border_jump/gBorderLuigiEnterRightScript.inc"
};

const s16 gBorderMarioToRopeFromLeftScript[] = {
#include "data/minigame/border_jump/gBorderMarioToRopeFromLeftScript.inc"
};

const s16 gBorderLuigiToRopeFromLeftScript[] = {
#include "data/minigame/border_jump/gBorderLuigiToRopeFromLeftScript.inc"
};

const s16 gBorderMarioToRopeFromRightScript[] = {
#include "data/minigame/border_jump/gBorderMarioToRopeFromRightScript.inc"
};

const s16 gBorderLuigiToRopeFromRightScript[] = {
#include "data/minigame/border_jump/gBorderLuigiToRopeFromRightScript.inc"
};

const s16 gBorderMarioBackLeftScript[] = {
#include "data/minigame/border_jump/gBorderMarioBackLeftScript.inc"
};

const s16 gBorderLuigiBackLeftScript[] = {
#include "data/minigame/border_jump/gBorderLuigiBackLeftScript.inc"
};

const s16 gBorderMarioBackRightScript[] = {
#include "data/minigame/border_jump/gBorderMarioBackRightScript.inc"
};

const s16 gBorderLuigiBackRightScript[] = {
#include "data/minigame/border_jump/gBorderLuigiBackRightScript.inc"
};

const s16 gBorderMarioLeaveLeftScript[] = {
#include "data/minigame/border_jump/gBorderMarioLeaveLeftScript.inc"
};

const s16 gBorderLuigiLeaveLeftScript[] = {
#include "data/minigame/border_jump/gBorderLuigiLeaveLeftScript.inc"
};

const s16 gBorderMarioLeaveRightScript[] = {
#include "data/minigame/border_jump/gBorderMarioLeaveRightScript.inc"
};

const s16 gBorderLuigiLeaveRightScript[] = {
#include "data/minigame/border_jump/gBorderLuigiLeaveRightScript.inc"
};

const s16 gBorderJumpScript[] = {
#include "data/minigame/border_jump/gBorderJumpScript.inc"
};

const s16 gBorderMarioYesScript[] = {
#include "data/minigame/border_jump/gBorderMarioYesScript.inc"
};

const s16 gBorderLuigiYesScript[] = {
#include "data/minigame/border_jump/gBorderLuigiYesScript.inc"
};

const s16 gBorderMarioNoScript[] = {
#include "data/minigame/border_jump/gBorderMarioNoScript.inc"
};

const s16 gBorderLuigiNoScript[] = {
#include "data/minigame/border_jump/gBorderLuigiNoScript.inc"
};

const s16 gBorderMarioPracticeScript[] = {
#include "data/minigame/border_jump/gBorderMarioPracticeScript.inc"
};

const s16 gBorderLuigiPracticeScript[] = {
#include "data/minigame/border_jump/gBorderLuigiPracticeScript.inc"
};

const s16 gBorderLookUpScript[] = {
#include "data/minigame/border_jump/gBorderLookUpScript.inc"
};

const s16 gBorderTurner0PlaceLeftScript[] = {
#include "data/minigame/border_jump/gBorderTurner0PlaceLeftScript.inc"
};

const s16 gBorderTurner1PlaceLeftScript[] = {
#include "data/minigame/border_jump/gBorderTurner1PlaceLeftScript.inc"
};

const s16 gBorderTurner0PlaceRightScript[] = {
#include "data/minigame/border_jump/gBorderTurner0PlaceRightScript.inc"
};

const s16 gBorderTurner1PlaceRightScript[] = {
#include "data/minigame/border_jump/gBorderTurner1PlaceRightScript.inc"
};

const s16 gBorderTurnerTalkScript[] = {
#include "data/minigame/border_jump/gBorderTurnerTalkScript.inc"
};

const s16 gBorderTurner0ToRopeScript[] = {
#include "data/minigame/border_jump/gBorderTurner0ToRopeScript.inc"
};

const s16 gBorderTurner1ToRopeScript[] = {
#include "data/minigame/border_jump/gBorderTurner1ToRopeScript.inc"
};

const s16 gBorderTurner0BackRightScript[] = {
#include "data/minigame/border_jump/gBorderTurner0BackRightScript.inc"
};

const s16 gBorderTurner1BackRightScript[] = {
#include "data/minigame/border_jump/gBorderTurner1BackRightScript.inc"
};

const s16 gBorderTurner0BackLeftScript[] = {
#include "data/minigame/border_jump/gBorderTurner0BackLeftScript.inc"
};

const s16 gBorderTurner1BackLeftScript[] = {
#include "data/minigame/border_jump/gBorderTurner1BackLeftScript.inc"
};

const s16 gBorderTurner0ReadyScript[] = {
#include "data/minigame/border_jump/gBorderTurner0ReadyScript.inc"
};

const s16 gBorderTurner1ReadyScript[] = {
#include "data/minigame/border_jump/gBorderTurner1ReadyScript.inc"
};

const s16 gBorderPracticeRightScript[] = {
#include "data/minigame/border_jump/gBorderPracticeRightScript.inc"
};

const s16 gBorderPracticeLeftScript[] = {
#include "data/minigame/border_jump/gBorderPracticeLeftScript.inc"
};

const s16 gBorderPracticeBothScript[] = {
#include "data/minigame/border_jump/gBorderPracticeBothScript.inc"
};

const s16 gBorderTurner0Pattern1[] = {
#include "data/minigame/border_jump/gBorderTurner0Pattern1.inc"
};

const s16 gBorderTurner1Pattern1[] = {
#include "data/minigame/border_jump/gBorderTurner1Pattern1.inc"
};

const s16 gBorderTurnerPatterns2To4[] = {
#include "data/minigame/border_jump/gBorderTurnerPatterns2To4.inc"
};

const s16 gBorderPolePlaceScript[] = {
#include "data/minigame/border_jump/gBorderPolePlaceScript.inc"
};

const s16 gBorderFlagPlaceScript[] = {
#include "data/minigame/border_jump/gBorderFlagPlaceScript.inc"
};

const s16 gBorderFireworksHideScript[] = {
#include "data/minigame/border_jump/gBorderFireworksHideScript.inc"
};

const s16 gBorderScoreHideScript[] = {
#include "data/minigame/border_jump/gBorderScoreHideScript.inc"
};

const s16 gBorderFlagRiseScript[] = {
#include "data/minigame/border_jump/gBorderFlagRiseScript.inc"
};

const s16 gBorderFlagRiseSlowScript[] = {
#include "data/minigame/border_jump/gBorderFlagRiseSlowScript.inc"
};

const s16 gBorderFlagLowerScript[] = {
#include "data/minigame/border_jump/gBorderFlagLowerScript.inc"
};

const s16 gBorderScoreRiseScript[] = {
#include "data/minigame/border_jump/gBorderScoreRiseScript.inc"
};

const u8 gBorderScoreRecords[] = {
#include "data/minigame/border_jump/gBorderScoreRecords.inc"
};

const s16 *gBorderTurner0Patterns[] = {
#include "data/minigame/border_jump/gBorderTurner0Patterns.inc"
};

const s16 *gBorderTurner1Patterns[] = {
#include "data/minigame/border_jump/gBorderTurner1Patterns.inc"
};

const s16 *gBorderFireworksScripts[] = {
#include "data/minigame/border_jump/gBorderFireworksScripts.inc"
};

/* ==========================================================================
 * The brothers and the turners on the screen
 * ========================================================================== */

/* Shows a brother (he flickers after a hit), behind the rope or in front of it, by the height of its
 * middle. */
void BorderBro::draw(s32 ropeY)
{
    if (hitTime != 0)
    {
        if ((hitTime >> 1) & 1)
            hide();
        else
            show();
    }
    else
    {
        show();
    }

    update_frame();

    if (ropeY < jumpY - 8 * ONE_PIXEL)
    {
        sprite->prio0 = sprite->prio1 = sprite->prio2 = sprite->prio3 = 3;
    }
    else
    {
        sprite->prio0 = sprite->prio1 = sprite->prio2 = sprite->prio3 = 2;
    }
}

/* Shows a turner: the animation for what he does and where he faces, behind the rope or in front of it. */
static void border_turner_draw(MiniObj *turner)
{
    if (turner->anim != turner->prevAnim || turner->frame != turner->prevFrame)
    {
        Sprite *sprite;

        switch (turner->anim)
        {
        case BORDER_TURNER_STAND:
        case BORDER_TURNER_WALK:
        case BORDER_TURNER_TALK:
        case BORDER_TURNER_SWING:
            sprite = turner->sprite;
            const u8 *directionAnims = gBorderDirectionAnims;
            sprite_set_anim(sprite, directionAnims[turner->frame] + gBorderTurnerAnims[turner->anim], 0, NULL,
                            0);

            if (turner->anim == BORDER_TURNER_STAND)
                turner->sprite->hold = 1;

            break;
        }
    }

    if (turner->pos.z < 136 * ONE_PIXEL)
        turner->sprite->prio0 = 3;
    else
        turner->sprite->prio0 = 2;

    turner->update_shadow();
}

BorderDrawTask::BorderDrawTask(u8 prio, const char *tag) : Task(prio, tag)
{
    scrollY = 0;
    scrollX = 0;
}

BorderDrawTask::~BorderDrawTask() {}

/* ==========================================================================
 * The rope: its points and where it touches
 * ========================================================================== */

Rope::Rope(u32 gravity, u32 damping, u32 segmentLength)
{
    u32 size = rope_routines_end - rope_routines;

    codeBlock = heap_alloc_block(HEAP_IWRAM, size + 3, "CARM");
    u8 *code = (u8 *)(((u32)codeBlock + 3) & ~3);
    CpuCopy32(rope_routines, code, size);
    this->code = code;

    for (s32 i = 0; i < ROPE_POINTS; i++)
    {
        vec3_set(&points[i], 0, 0, 0);
        vec3_set(&velocities[i], 0, 0, 0);
        vec3_set(&prevPoints[i], 0, 0, 0);
    }

    this->gravity = gravity;
    this->damping = damping;
    this->segmentLength = segmentLength;
}

Rope::~Rope()
{
    heap_free(codeBlock);
}

/* Moves the rope by a frame. */
void Rope::step()
{
    ROPE_ROUTINE(RopeMoveRoutine, rope_move)(this);
}

/* Whether the rope comes within dist of the point (x, y, z) */
bool Rope::touches(u32 x, u32 y, u32 z, u32 dist)
{
    u32 point[3];
    bool hit;

    point[0] = x;
    point[1] = y;
    point[2] = z;
    hit = ROPE_ROUTINE(RopeTouchRoutine, rope_stop_points_near)(this, point, dist * dist) != 0;
    return hit;
}

/* The mean x of the points */
s32 Rope::middle_x()
{
    s32 sum = 0;

    for (s32 i = 0; i < ROPE_POINTS; i++)
        sum += points[i].x;
    return sum / ROPE_POINTS;
}

/* The mean z of the points */
s32 Rope::middle_z()
{
    s32 sum = 0;

    for (s32 i = 0; i < ROPE_POINTS; i++)
        sum += points[i].z;
    return sum / ROPE_POINTS;
}

/* ==========================================================================
 * The flagpole, the emotes and the brothers' start
 * ========================================================================== */

/* Makes the flagpole with its flag, the fireworks and the score. */
BorderFlagpole::BorderFlagpole(MiniObjList *list)
{
    flag = new (HEAP_IWRAM, "F_FL", false) MiniObj(BORDER_OBJ_FLAG);
    list->append(flag);
    pole = new (HEAP_IWRAM, "F_PO", false) MiniObj(BORDER_OBJ_POLE);
    list->append(pole);

    fireworks = new (HEAP_IWRAM, "F_FI", false) MiniObj(BORDER_OBJ_FIREWORKS);
    list->append(fireworks);
    score = new (HEAP_IWRAM, "F_SC", false) MiniObj(BORDER_OBJ_SCORE);
    list->append(score);

    flag->create_sprite(4, SPRITE_BORDER_JUMP, 0, BORDER_ANIM_FLAG, 3);
    pole->create_sprite(4, SPRITE_BORDER_JUMP, 0, BORDER_ANIM_POLE, 3);
    fireworks->create_sprite(4, SPRITE_BORDER_JUMP, 0, BORDER_ANIM_FIREWORKS, 1);
    score->create_sprite(4, SPRITE_BORDER_JUMP, 0, BORDER_ANIM_FIREWORKS, 1);

    flag->run_new_script(gBorderFlagPlaceScript);
    pole->run_new_script(gBorderPolePlaceScript);
    fireworks->run_new_script(gBorderFireworksHideScript);
    score->run_new_script(gBorderScoreHideScript);
}

BorderEmote::BorderEmote(u32 anim, u32 x, u32 y, u32 z) : MiniObj(BORDER_OBJ_EMOTE)
{
    create_sprite(2, SPRITE_EMOTES, 0, anim, 1);
    sprite->endMode = ANIM_HOLD_LAST;
    set_pos(x, y, z);
    wait(30);
}

BorderEmote::~BorderEmote() {}

/* One frame of an emote: it goes once its animation is over and its time is up. */
void border_emote_step(MiniObj *emote, MiniObjList *list)
{
    emote->run_script();

    if (emote->sprite->hold)
    {
        if (emote->is_done())
            list->remove(emote);
    }
}

BorderBro::BorderBro(u32 sprite, const s16 *script) : MiniObj(BORDER_OBJ_BRO)
{
    reset();
    create_sprite(0, sprite, 1, 0, 2);
    create_shadow(0, SPRITE_MINI_SHADOW, 0, 0, 3);
    run_new_script(script);
    set_records(gBorderBroRecords);
    draw(0);
}

BorderBro::~BorderBro() {}

void BorderBro::reset()
{
    hitTime = 0;
    misses = 0;
}

BorderTurner::BorderTurner(const s16 *script) : MiniObj(BORDER_OBJ_TURNER)
{
    create_sprite(4, SPRITE_BORDER_BRO, 0, 0, 3);
    create_shadow(0, SPRITE_MINI_SHADOW, 0, 0, 3);
    run_new_script(script);
    border_turner_draw(this);
}

BorderTurner::~BorderTurner() {}

/* ==========================================================================
 * Making the game: setup and the first visit
 * ========================================================================== */

/* Makes the game. The first time the brothers stand at the right of the turners, once they have passed at the
 * left. */
BorderJump::BorderJump(u8 prio, const char *tag) : Task(prio, tag)
{
    s32 i;
    s32 endX;
    s32 endZ;
    u16 slots;
    s32 startX;
    s32 startZ;
    s32 level;

    /* the game starts with a fade from black */
    wait.set(MINIGAME_FADE_FRAMES);
    new (HEAP_IWRAM, "K_FA", false) FadeTask(8, "K_FA", FADE_FROM_BLACK, MINIGAME_FADE_FRAMES);
    phase = BORDER_JUMP_START;
    step = 0;
    write_var(VAR_BORDER_JUMP_LEVEL, 0);
    game_var_write(GAME_VAR_BORDER_JUMP_SCORE, 0);

    /* the levels that are open: at least one, at most the last level */
    openLevels = read_var(VAR_BORDER_JUMP_OPEN_LEVELS);
    level = openLevels;
    if (level > 1)
    {
        if (level > BORDER_JUMP_LEVELS)
            level = BORDER_JUMP_LEVELS;
    }
    else
        level = 1;

    openLevels = level = level;
    this->level = level;
    score = 0;
    flags = 0;

    /* the brothers have not passed the rope yet: they start on the right */
    if (!game_flag_get(FLAG_BORDER_JUMP_CLEARED))
        flags |= BORDER_JUMP_NOT_PASSED;

    /* the first visit: the greeting, and the practice is offered */
    if (!game_flag_get(FLAG_BORDER_JUMP_VISITED))
    {
        game_flag_set(FLAG_BORDER_JUMP_VISITED, 1);
        flags |= BORDER_JUMP_GREETING | BORDER_JUMP_OFFER_PRACTICE;
    }

    /* the rope follows the brothers; no hit counts before the game */
    flags |= BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_NO_HITS;
    script_gates_open_all();
    vram_load_packed(gBorderTiles, BG_TILES(0, 0));
    vram_load_packed(gBorderMap, BG_MAP(14));

    if (gSys.gbPlayer == 1)
        vram_load_packed(gBorderPalettesBright, BG_PALETTE(0));
    else
        vram_load_packed(gBorderPalettes, BG_PALETTE(0));

    /* the objects, the window and the canvas for the rope */
    objs = new (HEAP_IWRAM, "K_LS", false) MiniObjList();
    window = new (HEAP_IWRAM, "K_MS", false) DialogWindow(1, 2, 23, 13);
    window->set_sound(SE_BORDER_TALK);
    canvas = new (HEAP_IWRAM, "K_CB", false) TileCanvas(2, 3, 29, 14, 0, false);
    canvas->set_color(ROPE_COLOR_SHADOW, 4, 4, 4);
    canvas->set_color(ROPE_COLOR_DARK, 16, 6, 0);
    canvas->set_color(ROPE_COLOR_LIGHT, 31, 26, 0);
    canvas->set_color(4, 0, 0, 31); /* not used */

    /* the draw task, the banner and the view */
    drawTask = new (HEAP_IWRAM, "K_DR", false) BorderDrawTask(8, "K_DR");
    drawTask->parent = this;
    banner = new (HEAP_IWRAM, "K_ST", false) Banner();
    view = new (HEAP_IWRAM, "K_SC", false) Scroller(8);
    view->set_pos(BORDER_VIEW_X, BORDER_VIEW_MENU);
    view->step();

    /* the background and the sprites are switched on */
    REG_BUF_BG3CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(14);
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;

    /* the sprites of the brothers and their yes and nod poses */
    sprite_load_tiles(0, SPRITE_MINI_MARIO, -1, 1);
    sprite_load_tile_map(0, SPRITE_MINI_MARIO, -1, 1);
    obj_palettes_load(0, SPRITE_MINI_MARIO, 0, 0, 0, &slots, -1);
    sprite_load_tiles(0, SPRITE_MINI_LUIGI, -1, 1);
    sprite_load_tile_map(0, SPRITE_MINI_LUIGI, -1, 1);

    obj_palettes_load(0, SPRITE_MINI_LUIGI, 0, 0, 0, &slots, -1);
    sprite_load_tiles(0, SPRITE_MINI_MARIO_YES, -1, 1);
    sprite_load_tile_map(0, SPRITE_MINI_MARIO_YES, -1, 1);
    sprite_load_tiles(0, SPRITE_MINI_LUIGI_YES, -1, 1);
    sprite_load_tile_map(0, SPRITE_MINI_LUIGI_YES, -1, 1);
    sprite_load_tiles(0, SPRITE_MINI_MARIO_NOD, -1, 1);

    sprite_load_tile_map(0, SPRITE_MINI_MARIO_NOD, -1, 1);
    sprite_load_tiles(0, SPRITE_MINI_LUIGI_NOD, -1, 1);
    sprite_load_tile_map(0, SPRITE_MINI_LUIGI_NOD, -1, 1);
    sprite_load_tiles(0, SPRITE_MINI_SHADOW, -1, 1);
    sprite_load_tile_map(0, SPRITE_MINI_SHADOW, -1, 1);
    obj_palettes_load(0, SPRITE_MINI_SHADOW, 0, 0, 0, &slots, -1);

    /* the rope and the flagpole sprites */
    sprite_load_tiles(4, SPRITE_BORDER_JUMP, -1, 1);
    sprite_load_tile_map(4, SPRITE_BORDER_JUMP, -1, 1);
    obj_palettes_load(4, SPRITE_BORDER_JUMP, 0, 0, 0, &slots, -1);
    sprite_load_tiles(4, SPRITE_BORDER_BRO, -1, 1);
    sprite_load_tile_map(4, SPRITE_BORDER_BRO, -1, 1);
    obj_palettes_load(4, SPRITE_BORDER_BRO, 0, 0, 0, &slots, -1);

    /* the flagpole with its flag, and the miss marks */
    flagpole = new (HEAP_IWRAM, "K_FO", false) BorderFlagpole(objs);
    missMarks = new (HEAP_IWRAM, "K_LI", false) MissMarks();

    /* not passed yet: the turners stand left and the brothers right; otherwise the other way round */
    if (flags & BORDER_JUMP_NOT_PASSED)
    {
        objs->append(turners[0] =
                         new (HEAP_IWRAM, "K_E0", false) BorderTurner(gBorderTurner0PlaceLeftScript));
        objs->append(turners[1] =
                         new (HEAP_IWRAM, "K_E1", false) BorderTurner(gBorderTurner1PlaceLeftScript));
        objs->append(bros[PARTY_MARIO] = new (HEAP_IWRAM, "K_MA", false)
                         BorderBro(SPRITE_MINI_MARIO, gBorderMarioPlaceRightScript));
        objs->append(bros[PARTY_LUIGI] = new (HEAP_IWRAM, "K_LU", false)
                         BorderBro(SPRITE_MINI_LUIGI, gBorderLuigiPlaceRightScript));
        start_bros(gBorderMarioEnterRightScript, gBorderLuigiEnterRightScript);
    }
    else
    {
        objs->append(turners[0] =
                         new (HEAP_IWRAM, "K_E0", false) BorderTurner(gBorderTurner0PlaceRightScript));
        objs->append(turners[1] =
                         new (HEAP_IWRAM, "K_E1", false) BorderTurner(gBorderTurner1PlaceRightScript));
        objs->append(bros[PARTY_MARIO] = new (HEAP_IWRAM, "K_MA", false)
                         BorderBro(SPRITE_MINI_MARIO, gBorderMarioPlaceLeftScript));
        objs->append(bros[PARTY_LUIGI] = new (HEAP_IWRAM, "K_LU", false)
                         BorderBro(SPRITE_MINI_LUIGI, gBorderLuigiPlaceLeftScript));
        start_bros(gBorderMarioEnterLeftScript, gBorderLuigiEnterLeftScript);
    }

    /* the rope between the two turners */
    rope = new (HEAP_IWRAM, "K_CH", false) Rope(32, 232, 0x600);
    startX = turners[0]->pos.x;
    startZ = turners[0]->pos.z;
    endX = turners[1]->pos.x;
    endZ = turners[1]->pos.z;

    /* the rope's points lie on the line between the turners, at hand height */
    for (i = 0; i < ROPE_POINTS; i++)
    {
        Rope *rope = this->rope;
        MiniObj *turner = turners[0];
        s32 y;

        rope->points[i].x = (endX - startX) * i / (ROPE_POINTS - 1) + startX;
        y = turner->pos.y + turner->jumpY;
        rope->points[i].y = y - ROPE_HAND_HEIGHT;
        rope->points[i].z = (endZ - startZ) * i / (ROPE_POINTS - 1) + startZ;
    }

    objs->place_sprites(0, view->pixelY);
    BG_PALETTE(0)[0] = 0;
    gSys.bgPalDirty = ALL_PALETTES;
}

/* Destroys the game and saves how many levels are open. */
BorderJump::~BorderJump()
{
    write_var(VAR_BORDER_JUMP_OPEN_LEVELS, openLevels);
    if (openLevels > 1)
        game_flag_set(FLAG_BORDER_JUMP_CLEARED, 1);

    delete rope;
    delete missMarks;
    delete flagpole;
    delete view;
    delete banner;
    delete drawTask;

    delete canvas;
    delete window;
    delete objs;
    minigame_free_sprites();
    parent->resume();
}

/* ==========================================================================
 * One frame of the game
 * ========================================================================== */

/* One frame of the minigame: it starts the music, fades in and out, and runs the current phase. */
void BorderJump::run()
{
    switch (phase)
    {
    case BORDER_JUMP_START:
        gSys.palMask = -1;
        music_play(0, SONG_BORDER_JUMP, -1);
        phase = BORDER_JUMP_FADE_IN;
        break;

    case BORDER_JUMP_FADE_IN:
        /* the rope moves during the fade in; when the fade is over the menu starts */
        if (wait.tick())
            phase = BORDER_JUMP_MENU;
        else
            move_rope();

        break;

    case BORDER_JUMP_MENU:
        menu();
        break;

    case BORDER_JUMP_TUTORIAL:
        tutorial();
        break;

    case BORDER_JUMP_PLAY:
        play();
        break;

    case BORDER_JUMP_PAUSED:
        paused();
        break;

    case BORDER_JUMP_FADE_OUT:
        if (wait.tick())
            phase = BORDER_JUMP_EXIT;

        break;

    case BORDER_JUMP_EXIT:
        palette_fill(0);
        music_stop(0);
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;
        delete this;
        return;

    default:
        break;
    }

    turners[1]->sprite->palMask = turners[0]->sprite->palMask << 1;
    view->apply();
}

/* One frame of everything but the talking: the turners, the rope, the brothers (with BORDER_JUMP_JUMP_INPUT
 * Mario jumps with A, Luigi with B), whether the rope hits them, and the other objects. */
void BorderJump::step_objs()
{
    MiniObj *next;
    s32 ropeX = rope->middle_x();
    s32 ropeZ = rope->middle_z();

    view->step();

    for (s32 i = 0; i < 2; i++)
    {
        MiniObj *turner = turners[i];

        /* the turners turn to the rope when the flag says so, then run their scripts */
        turner->keep_frame();
        if (flags & BORDER_JUMP_FACE_ROPE)
            face(turner, ropeX, ropeZ);

        turner->run_script();
        border_turner_draw(turner);
    }

    /* the rope is moved between the turners' hands */
    move_rope();

    for (s32 i = 0; i < 2; i++)
    {
        BorderBro *bro = bros[i];

        bro->keep_frame();
        if (flags & BORDER_JUMP_FACE_ROPE)
            face(bro, ropeX, ropeZ);

        /* the rope touches a brother: a miss, and the flicker */
        if (!(flags & BORDER_JUMP_NO_HITS) &&
            rope->touches(bro->get_x(), bro->get_height(), bro->get_z(), 8 * ONE_PIXEL) && bro->hitTime == 0)
        {
            play_sound(SE_BUZZER, -1);
            bro->hitTime = BORDER_HIT_TIME;
            bro->misses++;
            if (!(flags & BORDER_JUMP_NO_MISS_MARKS))
                missMarks->take(i, bro->misses);
        }

        /* the flicker after a hit counts down */
        if (bro->hitTime != 0)
            bro->hitTime--;

        /* A makes Mario jump, B makes Luigi jump */
        if (flags & BORDER_JUMP_JUMP_INPUT)
        {
            KeyRecord *keys = &gSys.keys[KEY_SLOT_PAD];

            if ((((keys->pressed & A_BUTTON) && i == 0) || ((keys->pressed & B_BUTTON) && i == 1)) &&
                bro->is_done())
            {
                bro->start_script(gBorderJumpScript);
            }
        }

        bro->run_script();
        bro->draw(rope->points[ROPE_POINTS / 2].y);
    }

    /* the flag, the pole, the fireworks and the score run their scripts */
    for (MiniObj *node = objs->head; node != NULL; node = next)
    {
        next = node->next;

        switch (node->kind)
        {
        case BORDER_OBJ_FLAG:
        case BORDER_OBJ_POLE:
        case BORDER_OBJ_FIREWORKS:
        case BORDER_OBJ_SCORE:
            node->run_script();
            break;

        case BORDER_OBJ_EMOTE:
            MiniObj *emote = node;
            MiniObjList *list = objs;

            border_emote_step(emote, list);
            break;
        }
    }

    /* the miss marks and the banner are updated */
    missMarks->update();
    banner->update();
    objs->place_sprites(0, view->pixelY);
}

BorderFlagpole::~BorderFlagpole() {}

/* Shows the score of a level (2 to 6) on its way up, with the fireworks for it. */
void BorderFlagpole::show_score(u32 score)
{
    fireworks->start_script(gBorderFireworksScripts[score - 2]);
    sprite_set_anim(this->score->sprite, gBorderScoreRecords[score - 2], -1, NULL, 0);
    this->score->show();
    this->score->start_script(gBorderScoreRiseScript);
}

void BorderJump::start_bros(const s16 *marioScript, const s16 *luigiScript)
{
    bros[PARTY_MARIO]->start_script(marioScript);
    bros[PARTY_LUIGI]->start_script(luigiScript);
}

void BorderJump::start_turners(const s16 *script0, const s16 *script1)
{
    turners[0]->start_script(script0);
    turners[1]->start_script(script1);
}

/* ==========================================================================
 * The menu: greetings, the question and the levels
 * ========================================================================== */

/* The turners greet the brothers and ask whether they want to jump, and which level; then everyone goes to
 * the rope, or the brothers leave. */
void BorderJump::menu()
{
    DialogSpot spot0;
    u32 flags0;
    DialogSpot spot1;

    /* the objects move first, then the step of the menu */
    step_objs();

    if (flags & BORDER_JUMP_NOT_PASSED)
    {
        spot0.x = turners[0]->sprite->x + 16;
        flags0 = DIALOG_SIDE_TAIL;
    }
    else
    {
        spot0.x = turners[0]->sprite->x - 16;
        flags0 = DIALOG_SIDE_TAIL | DIALOG_MIRROR_TAIL;
    }

    spot0.y = turners[0]->sprite->y - 24;
    spot1.x = turners[1]->sprite->x;
    spot1.y = turners[1]->sprite->y - 32;
    u32 flags1 = 0;

    switch (step)
    {
    case MENU_ASK:
        if (window->update() != 0)
            break;
        if (!bros[PARTY_MARIO]->is_done())
            break;

        flags &= ~BORDER_JUMP_ROPE_FOLLOWS;

        /* the first visit: both brothers show an emote, then the greeting */
        if (flags & BORDER_JUMP_GREETING)
        {
            objs->append(new (HEAP_EWRAM, "K_BA", false) BorderEmote(
                0, bros[PARTY_MARIO]->pos.x, bros[PARTY_MARIO]->pos.y - 32 * ONE_PIXEL,
                bros[PARTY_MARIO]->pos.z));
            objs->append(new (HEAP_EWRAM, "K_BA", false) BorderEmote(
                0, bros[PARTY_LUIGI]->pos.x, bros[PARTY_LUIGI]->pos.y - 32 * ONE_PIXEL,
                bros[PARTY_LUIGI]->pos.z));

            bros[PARTY_MARIO]->wait(60);
            step = MENU_GREETING;
            break;
        }

        /* the question depends on how many levels are open */
        switch (openLevels)
        {
        case 1:
            window->say(gTextBorderAskLevel1[gSys.lang], spot1.x, spot1.y, flags1);

            /* the first time the practice is the preselected answer */
            if (flags & BORDER_JUMP_OFFER_PRACTICE)
            {
                flags &= ~BORDER_JUMP_OFFER_PRACTICE;
                window->choice = window->startChoice = BORDER_ANSWER_PRACTICE - 1;
            }

            turners[1]->start_script(gBorderTurnerTalkScript);
            step = MENU_ANSWER;
            break;

        case 2:
            window->say(gTextBorderAskLevel2[gSys.lang], spot1.x, spot1.y, flags1);
            turners[1]->start_script(gBorderTurnerTalkScript);
            step = MENU_ANSWER;
            break;

        case 3:
            window->say(gTextBorderAskLevel3[gSys.lang], spot1.x, spot1.y, flags1);
            turners[1]->start_script(gBorderTurnerTalkScript);
            step = MENU_ANSWER;
            break;

        case 4:
            window->say(gTextBorderAskLevel4[gSys.lang], spot1.x, spot1.y, flags1);
            turners[1]->start_script(gBorderTurnerTalkScript);
            step = MENU_ANSWER;
            break;

        case 5:
            window->say(gTextBorderAskWhich[gSys.lang], spot1.x, spot1.y, flags1);
            turners[1]->start_script(gBorderTurnerTalkScript);
            step = MENU_WHICH_LEVEL;
            break;

        default:
            step = MENU_SAY_LATER;
            break;
        }

        break;

    case MENU_GREETING:
        if (!bros[PARTY_MARIO]->is_done())
            break;

        window->say(gTextBorderSurprise[gSys.lang], spot1.x, spot1.y, flags1);
        turners[1]->start_script(gBorderTurnerTalkScript);
        step = MENU_GREETING_2;
        break;

    case MENU_GREETING_2:
        if (window->update() != 0)
            break;

        window->say(gTextBorderMemories[gSys.lang], spot0.x, spot0.y, flags0);
        turners[0]->start_script(gBorderTurnerTalkScript);
        step = MENU_GREETING_3;
        break;

    case MENU_GREETING_3:
        if (window->update() != 0)
            break;

        window->say(gTextBorderLetYouPass[gSys.lang], spot1.x, spot1.y, flags1);
        turners[1]->start_script(gBorderTurnerTalkScript);
        for (s32 i = 0; i < 2; i++)
            bros[i]->wait(60);

        bros[PARTY_MARIO]->set_script(gBorderMarioYesScript);
        bros[PARTY_LUIGI]->set_script(gBorderLuigiYesScript);
        step = MENU_GREETING_4;
        break;

    case MENU_GREETING_4:
        if (window->update() != 0)
            break;

        window->say(gTextBorderCantLetYouIn[gSys.lang], spot0.x, spot0.y, flags0);
        turners[0]->start_script(gBorderTurnerTalkScript);
        flags &= ~BORDER_JUMP_GREETING;
        step = MENU_ASK;
        break;

    /* the answer the player picks */
    case MENU_ANSWER:
        switch (window->update())
        {
        /* yes: the brothers go to the rope */
        case DIALOG_YES:
            window->close(0);
            start_bros(gBorderMarioYesScript, gBorderLuigiYesScript);
            step = MENU_GO_TO_ROPE;
            break;

        /* no: the turner says they may come later */
        case DIALOG_NO:
        case DIALOG_CANCEL:
            window->close(0);
            start_bros(gBorderMarioNoScript, gBorderLuigiNoScript);
            step = MENU_SAY_LATER;
            break;

        /* practice: the misses are not marked; the rules come first */
        case BORDER_ANSWER_PRACTICE:
            window->close(0);
            const s16 *marioScript = gBorderMarioPracticeScript;
            const s16 *luigiScript = gBorderLuigiPracticeScript;
            start_bros(marioScript, luigiScript);

            flags |= BORDER_JUMP_NO_MISS_MARKS;
            step = MENU_RULES;
            break;
        }

        break;

    case MENU_RULES:
        if (!bros[PARTY_MARIO]->is_done())
            break;

        window->say(gTextBorderRules[gSys.lang], spot0.x, spot0.y, flags0);
        turners[0]->start_script(gBorderTurnerTalkScript);
        step = MENU_RULES_FLAG;
        break;

    case MENU_RULES_FLAG:
        if (window->update() != 0)
            break;

        window->say(gTextBorderRulesFlag[gSys.lang], spot1.x, spot1.y, flags1);
        turners[1]->start_script(gBorderTurnerTalkScript);
        step = MENU_RULES_PRACTICE;
        break;

    case MENU_RULES_PRACTICE:
        if (window->update() != 0)
            break;

        window->say(gTextBorderPracticeFirst[gSys.lang], spot0.x, spot0.y, flags0);
        turners[0]->start_script(gBorderTurnerTalkScript);
        step = MENU_GO_TO_ROPE;
        break;

    case MENU_GO_TO_ROPE:
        if (window->update() != 0)
            break;
        if (!bros[PARTY_MARIO]->is_done())
            break;

        /* the brothers walk to the rope from the side they stand on */
        if (flags & BORDER_JUMP_NOT_PASSED)
        {
            const s16 *marioScript = gBorderMarioToRopeFromRightScript;
            const s16 *luigiScript = gBorderLuigiToRopeFromRightScript;

            start_bros(marioScript, luigiScript);
            start_turners(gBorderTurner0ToRopeScript, gBorderTurner1ToRopeScript);
        }
        else
        {
            const s16 *marioScript = gBorderMarioToRopeFromLeftScript;
            const s16 *luigiScript = gBorderLuigiToRopeFromLeftScript;

            start_bros(marioScript, luigiScript);
            start_turners(gBorderTurner0ToRopeScript, gBorderTurner1ToRopeScript);
        }

        /* the view glides down to the rope */
        view->glide_to(BORDER_VIEW_X, BORDER_VIEW_ROPE);
        flags |= BORDER_JUMP_ROPE_FOLLOWS;
        window->close(0);

        /* the practice goes to the tutorial, the game to the play phase */
        if (flags & BORDER_JUMP_NO_MISS_MARKS)
            phase = BORDER_JUMP_TUTORIAL;
        else
            phase = BORDER_JUMP_PLAY;

        step = 0; /* PRACTICE_GET_READY or PLAY_GET_READY */
        break;

    case MENU_SAY_LATER:
        if (!bros[PARTY_MARIO]->is_done())
            break;

        window->say(gTextBorderLater[gSys.lang], spot0.x, spot0.y, flags0);
        turners[0]->start_script(gBorderTurnerTalkScript);
        step = MENU_LEAVE;
        break;

    case MENU_LEAVE:
        if (window->update() != 0)
            break;

        window->close(0);

        /* the brothers walk off on the side they came from */
        if (flags & BORDER_JUMP_NOT_PASSED)
        {
            const s16 *marioScript = gBorderMarioLeaveRightScript;
            const s16 *luigiScript = gBorderLuigiLeaveRightScript;

            start_bros(marioScript, luigiScript);
        }

        else
        {
            const s16 *marioScript = gBorderMarioLeaveLeftScript;
            const s16 *luigiScript = gBorderLuigiLeaveLeftScript;

            start_bros(marioScript, luigiScript);
        }

        step = MENU_LEAVING;
        break;

    case MENU_LEAVING:
        if (bros[PARTY_MARIO]->is_done())
        {
            /* they have left: the screen fades to black */
            wait.set(MINIGAME_FADE_FRAMES);
            new (HEAP_IWRAM, "K_FA", false) FadeTask(8, "K_FA", FADE_TO_BLACK, MINIGAME_FADE_FRAMES);
            phase = BORDER_JUMP_FADE_OUT;
        }

        break;

    case MENU_WHICH_LEVEL:
        switch (level = window->update())
        {
        /* levels 1 to 4: the brothers go to the rope */
        case 1:
        case 2:
        case 3:
        case 4:
            window->close(0);
            start_bros(gBorderMarioYesScript, gBorderLuigiYesScript);
            step = MENU_GO_TO_ROPE;
            break;

        /* the last entry or cancel: no game; the level 5 question comes next */
        case BORDER_JUMP_LEVELS:
        case DIALOG_CANCEL:
            level = BORDER_JUMP_LEVELS;
            window->close(0);
            const s16 *marioScript = gBorderMarioNoScript;
            const s16 *luigiScript = gBorderLuigiNoScript;
            start_bros(marioScript, luigiScript);

            step = MENU_ASK_LEVEL5;
            break;
        }

        break;

    case MENU_ASK_LEVEL5:
        if (!bros[PARTY_MARIO]->is_done())
            break;

        window->say(gTextBorderAskLevel5[gSys.lang], spot1.x, spot1.y, flags0);
        turners[1]->start_script(gBorderTurnerTalkScript);
        step = MENU_ANSWER;
        break;
    }

    sprites_step_anims();
}

/* ==========================================================================
 * The practice: the rules, then the jumps with the rope
 * ========================================================================== */

/* The practice: Mario jumps, Luigi jumps, then each over the rope and both together, again and again until
 * they make it. */
void BorderJump::tutorial()
{
    KeyRecord *keys = &gSys.keys[KEY_SLOT_PAD];
    DialogSpot spot0;
    DialogSpot spot1;

    /* the objects move first, then the steps of the practice */
    step_objs();
    spot0.x = turners[0]->sprite->x;
    spot0.y = turners[0]->sprite->y - 32;
    spot1.x = turners[1]->sprite->x;
    spot1.y = turners[1]->sprite->y - 16;

    switch (step)
    {
    case PRACTICE_GET_READY:
        /* wait until the turner has arrived */
        if (!turners[0]->is_done())
            break;

        step = PRACTICE_MARIO;
        flags &= ~(BORDER_JUMP_NO_MISS_MARKS | BORDER_JUMP_NO_HITS);
        break;

    case PRACTICE_MARIO:
        if (window->update() != 0)
            break;

        /* the turner explains the jump to Mario */
        window->say(gTextBorderMarioJump[gSys.lang], spot0.x, spot0.y, DIALOG_AT_LEFT);
        turners[0]->start_script(gBorderTurnerTalkScript);
        flags &= ~BORDER_JUMP_ROPE_FOLLOWS;
        step = PRACTICE_MARIO_SLIDE;
        break;

    case PRACTICE_MARIO_SLIDE:
        if (window->update() != 0)
            break;

        window->slide_to(0, 0, 10);
        step = PRACTICE_MARIO_KEY;
        break;

    case PRACTICE_MARIO_KEY:
        if (!window->slide_step())
            break;

        /* A starts Mario's jump; B is wrong, so Luigi jumps and the turner says so */
        if (keys->pressed & A_BUTTON)
        {
            bros[PARTY_MARIO]->start_script(gBorderJumpScript);
            step = PRACTICE_MARIO_RIGHT;
        }
        else if (keys->pressed & B_BUTTON)
        {
            bros[PARTY_LUIGI]->start_script(gBorderJumpScript);
            step = PRACTICE_MARIO_WRONG;
        }

        break;

    case PRACTICE_MARIO_RIGHT:
        if (!bros[PARTY_MARIO]->is_done())
            break;

        window->say(gTextBorderOk[gSys.lang], spot1.x, spot1.y, DIALOG_AT_LEFT);
        turners[1]->start_script(gBorderTurnerTalkScript);
        step = PRACTICE_LUIGI;
        break;

    case PRACTICE_MARIO_WRONG:
        if (!bros[PARTY_LUIGI]->is_done())
            break;

        window->say(gTextBorderNotYourTurn[gSys.lang], spot1.x, spot1.y, DIALOG_AT_RIGHT);
        turners[1]->start_script(gBorderTurnerTalkScript);
        step = PRACTICE_MARIO;
        break;

    case PRACTICE_LUIGI:
        if (window->update() != 0)
            break;

        window->say(gTextBorderLuigiJump[gSys.lang], spot0.x, spot0.y, DIALOG_AT_RIGHT);
        turners[0]->start_script(gBorderTurnerTalkScript);
        step = PRACTICE_LUIGI_SLIDE;
        break;

    case PRACTICE_LUIGI_SLIDE:
        if (window->update() != 0)
            break;

        window->slide_to(240, 0, 10);
        step = PRACTICE_LUIGI_KEY;
        break;

    case PRACTICE_LUIGI_KEY:
        if (!window->slide_step())
            break;

        /* B starts Luigi's jump; A is wrong */
        if (keys->pressed & B_BUTTON)
        {
            bros[PARTY_LUIGI]->start_script(gBorderJumpScript);
            step = PRACTICE_LUIGI_RIGHT;
        }
        else if (keys->pressed & A_BUTTON)
        {
            bros[PARTY_MARIO]->start_script(gBorderJumpScript);
            step = PRACTICE_LUIGI_WRONG;
        }

        break;

    case PRACTICE_LUIGI_RIGHT:
        if (!bros[PARTY_LUIGI]->is_done())
            break;

        window->say(gTextBorderOk[gSys.lang], spot1.x, spot1.y, DIALOG_AT_RIGHT);
        turners[1]->start_script(gBorderTurnerTalkScript);
        step = PRACTICE_MARIO_ROPE;
        break;

    case PRACTICE_LUIGI_WRONG:
        if (!bros[PARTY_MARIO]->is_done())
            break;

        window->say(gTextBorderTakeABreak[gSys.lang], spot1.x, spot1.y, DIALOG_AT_LEFT);
        turners[1]->start_script(gBorderTurnerTalkScript);
        step = PRACTICE_LUIGI;
        break;

    case PRACTICE_MARIO_ROPE:
        if (window->update() != 0)
            break;

        window->say(gTextBorderMarioRope[gSys.lang], spot0.x, spot0.y, DIALOG_AT_LEFT);
        turners[0]->start_script(gBorderTurnerTalkScript);
        step = PRACTICE_MARIO_SWING;
        break;

    case PRACTICE_MARIO_SWING:
        if (window->update() != 0)
            break;

        /* the turners swing the rope, and Mario's jump counts now */
        window->close(0);
        start_turners(gBorderPracticeRightScript, gBorderPracticeRightScript);
        flags |= BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_JUMP_INPUT | BORDER_JUMP_FACE_ROPE;
        step = PRACTICE_MARIO_RESULT;
        break;

    case PRACTICE_MARIO_RESULT:
        if (!turners[0]->is_done())
            break;

        /* the swing is over: the jump input is off */
        flags &= ~(BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_JUMP_INPUT);

        /* a miss: the swing is done again; else it is Luigi's turn */
        if (bros[PARTY_MARIO]->misses != 0)
        {
            window->say(gTextBorderFailure[gSys.lang], spot1.x, spot1.y, DIALOG_AT_LEFT);
            turners[1]->start_script(gBorderTurnerTalkScript);
            step = PRACTICE_MARIO_SWING;
        }
        else
        {
            window->say(gTextBorderIncredible[gSys.lang], spot1.x, spot1.y, DIALOG_AT_LEFT);
            turners[1]->start_script(gBorderTurnerTalkScript);
            step = PRACTICE_LUIGI_ROPE;
        }

        bros[PARTY_MARIO]->reset();
        break;

    case PRACTICE_LUIGI_ROPE:
        if (window->update() != 0)
            break;

        window->say(gTextBorderLuigiRope[gSys.lang], spot0.x, spot0.y, DIALOG_AT_RIGHT);
        turners[0]->start_script(gBorderTurnerTalkScript);
        step = PRACTICE_LUIGI_SWING;
        break;

    case PRACTICE_LUIGI_SWING:
        if (window->update() != 0)
            break;

        /* the turners swing the rope for Luigi's jump */
        window->close(0);
        start_turners(gBorderPracticeLeftScript, gBorderPracticeLeftScript);
        flags |= BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_JUMP_INPUT;
        step = PRACTICE_LUIGI_RESULT;
        break;

    case PRACTICE_LUIGI_RESULT:
        if (!turners[0]->is_done())
            break;

        flags &= ~(BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_JUMP_INPUT);

        if (bros[PARTY_LUIGI]->misses != 0)
        {
            window->say(gTextBorderFailure[gSys.lang], spot1.x, spot1.y, DIALOG_AT_RIGHT);
            turners[1]->start_script(gBorderTurnerTalkScript);
            step = PRACTICE_LUIGI_SWING;
        }
        else
        {
            window->say(gTextBorderIncredible[gSys.lang], spot1.x, spot1.y, DIALOG_AT_RIGHT);
            turners[1]->start_script(gBorderTurnerTalkScript);
            step = PRACTICE_BOTH_ROPE;
        }

        bros[PARTY_LUIGI]->reset();
        break;

    case PRACTICE_BOTH_ROPE:
        if (window->update() != 0)
            break;

        window->say(gTextBorderBothRope[gSys.lang], spot0.x, spot0.y, 0);
        turners[0]->start_script(gBorderTurnerTalkScript);
        step = PRACTICE_BOTH_SWING;
        break;

    case PRACTICE_BOTH_SWING:
        if (window->update() != 0)
            break;

        /* the turners swing the rope for both brothers */
        window->close(0);
        start_turners(gBorderPracticeBothScript, gBorderPracticeBothScript);
        flags |= BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_JUMP_INPUT;
        step = PRACTICE_BOTH_RESULT;
        break;

    case PRACTICE_BOTH_RESULT:
        if (!turners[0]->is_done())
            break;

        flags &= ~(BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_JUMP_INPUT | BORDER_JUMP_FACE_ROPE);

        /* a miss by either brother: the swing is done again */
        if (bros[PARTY_MARIO]->misses != 0 || bros[PARTY_LUIGI]->misses != 0)
        {
            window->say(gTextBorderFailure[gSys.lang], spot1.x, spot1.y, 0);
            turners[1]->start_script(gBorderTurnerTalkScript);
            step = PRACTICE_BOTH_SWING;
        }
        else
        {
            window->say(gTextBorderIncredible[gSys.lang], spot1.x, spot1.y, 0);
            turners[1]->start_script(gBorderTurnerTalkScript);
            step = PRACTICE_OVER;
        }

        bros[PARTY_MARIO]->reset();
        bros[PARTY_LUIGI]->reset();
        break;

    case PRACTICE_OVER:
        if (window->update() != 0)
            break;

        window->say(gTextBorderPracticeOver[gSys.lang], spot0.x, spot0.y, 0);
        turners[0]->start_script(gBorderTurnerTalkScript);
        step = PRACTICE_WALK_BACK;
        break;

    case PRACTICE_WALK_BACK:
        if (window->update() != 0)
            break;

        /* the practice is over: the brothers walk home, the view glides up, the menu follows */
        window->close(0);
        view->glide_to(BORDER_VIEW_X, BORDER_VIEW_MENU);
        flags = (flags | BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_NO_HITS) & ~BORDER_JUMP_NO_MISS_MARKS;
        start_bros(gBorderMarioBackRightScript, gBorderLuigiBackRightScript);
        start_turners(gBorderTurner0BackLeftScript, gBorderTurner1BackLeftScript);

        step = PRACTICE_DONE;
        break;

    case PRACTICE_DONE:
        if (!turners[0]->is_done())
            break;

        phase = BORDER_JUMP_MENU;
        step = MENU_ASK;
        break;
    }

    sprites_step_anims();
}

/* ==========================================================================
 * A game: the levels, the misses and the score
 * ========================================================================== */

/* Plays the chosen level until its pattern is over or a brother has missed three times; then the score or the
 * question whether to try again, and back to the menu. */
void BorderJump::play()
{
    DialogSpot spot0;
    DialogSpot spot1;

    spot0.x = turners[0]->sprite->x;
    spot0.y = turners[0]->sprite->y - 24;
    spot1.x = turners[1]->sprite->x;
    spot1.y = turners[1]->sprite->y - 16;
    step_objs();

    /* a brother has missed too often: the game is over, the flag comes down */
    if (!(flags & BORDER_JUMP_NO_HITS) && (bros[PARTY_MARIO]->misses > BORDER_JUMP_MAX_MISSES ||
                                           bros[PARTY_LUIGI]->misses > BORDER_JUMP_MAX_MISSES))
    {
        play_sound(SE_CRASH, -1);
        start_turners(gBorderTurner0ReadyScript, gBorderTurner1ReadyScript);
        flagpole->flag->start_script(gBorderFlagLowerScript);
        flags = (flags & ~BORDER_JUMP_JUMP_INPUT) | BORDER_JUMP_NO_HITS;
        step = PLAY_GAME_OVER;
    }

    switch (step)
    {
    case PLAY_GET_READY:
        if (!turners[0]->is_done())
            break;

        flags &= ~BORDER_JUMP_NO_HITS;
        banner->show_level(this->level);
        missMarks->show();
        step = PLAY_START;
        break;

    case PLAY_START:
        if (!missMarks->are_done())
            break;

        /* the last level: its patterns are counted one by one, the flag rises slowly */
        if (this->level == BORDER_JUMP_LEVELS)
        {
            start_turners(gBorderTurner0Pattern1, gBorderTurner1Pattern1);
            flagpole->flag->start_script(gBorderFlagRiseSlowScript);
            pattern = 0;
        }
        else
        {
            start_turners(gBorderTurner0Patterns[this->level - 1], gBorderTurner1Patterns[this->level - 1]);
            flagpole->flag->start_script(gBorderFlagRiseScript);
        }

        /* the brothers may jump now, and face the rope */
        flags |= BORDER_JUMP_JUMP_INPUT | BORDER_JUMP_FACE_ROPE;
        step = PLAY_SWING;
        break;

    case PLAY_SWING:
        if (!turners[0]->is_done())
            break;

        /* the last level: pattern after pattern, until the final count is reached */
        if (this->level == BORDER_JUMP_LEVELS)
        {
            /* when the patterns are done the level is cleared */
            if (++pattern >= BORDER_JUMP_FINAL_PATTERNS)
            {
                window->say(gTextBorderCool[gSys.lang], spot0.x, spot0.y, 0);
                turners[0]->start_script(gBorderTurnerTalkScript);
                flags &= ~(BORDER_JUMP_JUMP_INPUT | BORDER_JUMP_FACE_ROPE);
                step = PLAY_CLEARED;
            }
            else
            {
                /* the next pattern of the last level */
                start_turners(gBorderTurner0Patterns[pattern], gBorderTurner1Patterns[pattern]);
                step = PLAY_SWING;
            }
        }
        else
        {
            /* a level below the last is cleared: the next level opens */
            window->say(gTextBorderCool[gSys.lang], spot0.x, spot0.y, 0);
            turners[0]->start_script(gBorderTurnerTalkScript);

            s32 level = openLevels + 1;
            if (level > 1)
            {
                if (level > BORDER_JUMP_LEVELS)
                    level = BORDER_JUMP_LEVELS;
            }
            else
                level = 1;

            openLevels = level;
            flags &= ~(BORDER_JUMP_JUMP_INPUT | BORDER_JUMP_FACE_ROPE);
            step = PLAY_CLEARED;
        }

        break;

    case PLAY_GAME_OVER:
        if (!turners[0]->is_done())
            break;

        /* the game is over: the turners say so, then the brothers are reset */
        window->say(gTextGameOver[gSys.lang], spot1.x, spot1.y, 0);
        turners[1]->start_script(gBorderTurnerTalkScript);
        bros[PARTY_MARIO]->reset();
        bros[PARTY_LUIGI]->reset();
        step = PLAY_ASK_AGAIN;
        break;

    case PLAY_ASK_AGAIN:
        if (window->update() != 0)
            break;

        window->say(gTextBorderAskAgain[gSys.lang], spot0.x, spot0.y, 0);
        turners[0]->start_script(gBorderTurnerTalkScript);
        step = PLAY_ANSWER;
        break;

    case PLAY_ANSWER:
        switch (window->update())
        {
        /* yes: the brothers try the level again */
        case DIALOG_YES:
            window->close(0);
            missMarks->hide();
            start_bros(gBorderMarioYesScript, gBorderLuigiYesScript);
            step = PLAY_AGAIN;
            break;

        /* no, or cancel: the brothers give up */
        case DIALOG_NO:
        case DIALOG_CANCEL:
            window->close(0);
            missMarks->hide();
            const s16 *marioScript = gBorderMarioNoScript;
            const s16 *luigiScript = gBorderLuigiNoScript;
            start_bros(marioScript, luigiScript);

            step = PLAY_GIVE_UP;
            break;
        }

        break;

    case PLAY_AGAIN:
        if (!bros[PARTY_MARIO]->is_done())
            break;

        step = PLAY_GET_READY;
        break;

    case PLAY_GIVE_UP:
        if (!bros[PARTY_MARIO]->is_done())
            break;

        /* the brothers walk back on the side they came from */
        if (flags & BORDER_JUMP_NOT_PASSED)
        {
            const s16 *marioScript = gBorderMarioBackRightScript;
            const s16 *luigiScript = gBorderLuigiBackRightScript;

            start_bros(marioScript, luigiScript);
            start_turners(gBorderTurner0BackLeftScript, gBorderTurner1BackLeftScript);
        }
        else
        {
            const s16 *marioScript = gBorderMarioBackLeftScript;
            const s16 *luigiScript = gBorderLuigiBackLeftScript;

            start_bros(marioScript, luigiScript);
            start_turners(gBorderTurner0BackRightScript, gBorderTurner1BackRightScript);
        }

        /* the view glides back to the menu's place */
        view->glide_to(BORDER_VIEW_X, BORDER_VIEW_MENU);
        flags &= ~BORDER_JUMP_FACE_ROPE;
        step = PLAY_GAVE_UP;
        break;

    case PLAY_GAVE_UP:
        if (!turners[0]->is_done())
            break;

        window->say(gTextBorderTryAgain[gSys.lang], spot1.x, spot1.y, 0);
        turners[1]->start_script(gBorderTurnerTalkScript);
        flags &= ~BORDER_JUMP_ROPE_FOLLOWS;
        phase = BORDER_JUMP_MENU;
        step = MENU_LEAVE;
        break;

    case PLAY_CLEARED:
        if (window->update() != 0)
            break;

        /* the text closes: the banner shows the clear, and the view glides to the flag */
        window->close(0);
        banner->show_clear();
        view->glide_to(BORDER_VIEW_X, BORDER_VIEW_FLAG);
        step = PLAY_SCORE;
        break;

    case PLAY_SCORE:
        if (!banner->is_done())
            break;

        /* the brothers look up at the flag; the score is counted */
        start_bros(gBorderLookUpScript, gBorderLookUpScript);
        score = 2 * (BORDER_JUMP_MAX_MISSES + 1) - bros[PARTY_MARIO]->misses - bros[PARTY_LUIGI]->misses;
        flagpole->show_score(score);
        write_var(VAR_BORDER_JUMP_LEVEL, this->level);
        game_var_write(GAME_VAR_BORDER_JUMP_SCORE, score);

        step = PLAY_WALK_BACK;
        break;

    case PLAY_WALK_BACK:
        if (!flagpole->fireworks->is_done())
            break;

        /* after the fireworks the view and the brothers go back to the menu */
        view->glide_to(BORDER_VIEW_X, BORDER_VIEW_MENU);
        flags |= BORDER_JUMP_ROPE_FOLLOWS | BORDER_JUMP_NO_HITS;
        start_bros(gBorderMarioBackLeftScript, gBorderLuigiBackLeftScript);
        start_turners(gBorderTurner0BackRightScript, gBorderTurner1BackRightScript);
        step = PLAY_LAST_WORDS;
        break;

    case PLAY_LAST_WORDS:
        if (!turners[0]->is_done())
            break;

        /* the first clear: the turner says to be careful; then the menu */
        if (flags & BORDER_JUMP_NOT_PASSED)
        {
            window->say(gTextBorderBeCareful[gSys.lang], spot1.x, spot1.y, 0);
            turners[1]->start_script(gBorderTurnerTalkScript);
            step = PLAY_DONE;
        }
        else
        {
            phase = BORDER_JUMP_MENU;
            step = MENU_LEAVE;
        }

        flags &= ~BORDER_JUMP_NOT_PASSED;
        break;

    case PLAY_DONE:
        if (window->update() != 0)
            break;

        window->close(0);
        phase = BORDER_JUMP_MENU;
        step = MENU_LEAVE;
        break;
    }

    sprites_step_anims();
}

void BorderJump::paused()
{
    if (gSys.keys[KEY_SLOT_PAD].pressed & START_BUTTON)
        phase = BORDER_JUMP_PLAY;
}

/* ==========================================================================
 * The rope in the turners' hands, and how it is drawn
 * ========================================================================== */

/* Puts the rope's two ends into the hands of the turners and moves the rope by a frame. */
void BorderJump::move_rope()
{
    if (flags & BORDER_JUMP_ROPE_FOLLOWS)
    {
        s32 x1 = turners[0]->pos.x;
        s32 y1 = turners[0]->pos.y + turners[0]->jumpY;
        s32 z1 = turners[0]->pos.z;
        Rope *rope = this->rope;

        y1 -= ROPE_HAND_HEIGHT;
        rope->points[0].x = x1;
        rope->points[0].y = y1;
        rope->points[0].z = z1;

        s32 x2 = turners[1]->pos.x;
        s32 y2 = turners[1]->pos.y + turners[1]->jumpY;
        s32 z2 = turners[1]->pos.z;
        y2 -= ROPE_HAND_HEIGHT;

        rope->points[ROPE_POINTS - 1].x = x2;
        rope->points[ROPE_POINTS - 1].y = y2;
        rope->points[ROPE_POINTS - 1].z = z2;
        rope->step();
    }
}

/* Turns somebody toward a point. */
void BorderJump::face(MiniObj *obj, s32 x, s32 z)
{
    u32 angle = arc_tan2((obj->pos.x - x) >> 8, (obj->pos.z - z) >> 8);
    u32 sector = (angle + FULL_TURN / 16) >> 13;

    obj->frame = gBorderSectorFrames[sector];
}

/* Draws the rope and its shadow on the canvas, with the middle of the rope in the middle of the canvas. */
void BorderJump::draw_rope()
{
    Rope *rope;
    s32 camY;
    s32 x, y;
    s32 i;
    Vec2 line[2];

    camY = view->y;

    if (flags & BORDER_JUMP_ROPE_FOLLOWS)
    {
        /* the rope is drawn only when the flag says so */
        canvas->clear();
        y = 0;
        x = 0;
        rope = this->rope;

        for (i = 0; i < ROPE_POINTS; i++)
        {
            x += rope->points[i].x;
            y += rope->points[i].y + rope->points[i].z;
        }

        /* the canvas scrolls so that the middle of the rope is in its middle */
        x = (-DIV(x, ROPE_POINTS) >> 8) + 64;
        y = ((camY - DIV(y, ROPE_POINTS)) >> 8) + 64;
        canvas->scroll(x, y);

        /* the shadow of the rope */
        for (i = 0; i < ROPE_POINTS - 1; i++)
        {
            Rope *rope = this->rope;

            line[0].x = x + (rope->points[i].x >> 8);
            line[0].y = ((rope->points[i].z - camY) >> 8) + y;
            line[1].x = x + (rope->points[i + 1].x >> 8);
            line[1].y = ((rope->points[i + 1].z - camY) >> 8) + y;
            canvas->draw_thick_line(line, ROPE_COLOR_SHADOW);
        }

        /* the rope itself, in light and dark bands */
        for (i = 0; i < ROPE_POINTS - 1; i++)
        {
            Rope *rope = this->rope;

            line[0].x = x + (rope->points[i].x >> 8);
            line[0].y = ((rope->points[i].y + rope->points[i].z - camY) >> 8) + y;
            line[1].x = x + (rope->points[i + 1].x >> 8);
            line[1].y = ((rope->points[i + 1].y + rope->points[i + 1].z - camY) >> 8) + y;
            canvas->draw_thick_line(line, (i & 2) ? ROPE_COLOR_DARK : ROPE_COLOR_LIGHT);
        }

        canvas->upload();
    }
}

/* Draws the sprites of the frame, then the rope. */
void BorderDrawTask::run()
{
    BorderJump *game = (BorderJump *)parent;

    sprites_draw();
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
    gSys.oamCur = gWriteOamNodes(gObjLists.oamNodes, gSys.oamCur);
    game->draw_rope();
}
