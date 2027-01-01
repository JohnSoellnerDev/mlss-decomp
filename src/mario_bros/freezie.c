/* The Freezie: it stops in the middle of a floor and turns it into ice. */

#include "mario_bros/freezie.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/bumped_floor.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/enemy.h"
#include "mario_bros/game.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/pipe.h"
#include "mario_bros/scene.h"
#include "mario_bros/song.h"
#include "mario_bros/sprite.h"
#include "mario_bros/sprite_list.h"

#define FIELD_MAP ((u16 *)(VRAM + FIELD_MAP_OFFSET))
#define TILE_ICE  5 /* and the next one, in turn like CELL_ICE */

/* ==========================================================================
 * Hits, landing and speed
 * ========================================================================== */

const struct MbFreezieSpeed gFreezieSpeed = {
#include "data/mario_bros/freezie/gFreezieSpeed.inc"
};

/* for every picture from the third one on */
const u8 gFreezieBurstFrames[6] = {
#include "data/mario_bros/freezie/gFreezieBurstFrames.inc"
};

#include "data/mario_bros/freezie/gFreeziePartLists_refs.inc"

/* by MbActor.frame */
const struct MbFreeziePart *const gFreeziePartLists[9] = {
#include "data/mario_bros/freezie/gFreeziePartLists.inc"
};

MbActorFn *const gFreezieStateTable[10] = {
#include "data/mario_bros/freezie/gFreezieStateTable.inc"
};

MbActorFn *const gFreezieAnimateTable[10] = {
#include "data/mario_bros/freezie/gFreezieAnimateTable.inc"
};

void mb_freezie_set_speed(struct MbActor *actor)
{
    u8 goesRight = actor->goesRight;
    struct MbFreezieSpeed speed = gFreezieSpeed;

    goesRight &= 1;
    actor->vx = speed.vx[goesRight];
}

void mb_freezie_shatter(struct MbActor *actor)
{
    actor->untouchable = true;
    actor->frame = 4;
    actor->frameTimer = 0;
    actor->vx = 0;
    actor->vy = 0;
    actor->state = FREEZIE_BURST;

    m4a_song_start(SONG_FREEZIE_BURST);
    actor->work.freezie->player =
        mb_bumped_floor_player((actor->x >> 8) + actor->boxX, (actor->y >> 8) + actor->boxY + actor->boxH);
}

/* A hit from below shatters it, but not any more when it has begun to freeze the floor. */
void mb_freezie_on_bump(struct MbActor *actor)
{
    if (actor->state == FREEZIE_MELT)
        return;

    mb_freezie_shatter(actor);
    actor->vy = -0x180;
    mb_show_points(actor->x, actor->y, POINTS_500, actor->work.freezie->player);
    mb_add_score(actor->work.freezie->player, POINTS_500);
}

void mb_freezie_on_pow(struct MbActor *actor)
{
    if (actor->state == FREEZIE_MELT)
        return;

    mb_freezie_shatter(actor);
    actor->vy = -0x180;
}

/* Lands it on the floor under its feet or lets it fall on. */
void mb_freezie_land(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    u8 cell;

    /* the floor is looked at 15 pixels lower, at the middle of the freezie */
    y += 15 << 8;

    x = (x >> 8) + 8;
    cell = gMb.game->tileKindAt(x, y >> 8);
    if (cell >= CELL_BACKGROUND && cell <= CELL_BACKGROUND_LAST)
    {
        actor->inAir = true;
        return;
    }

    if (cell == CELL_AIR)
    {
        actor->inAir = true;
        return;
    }

    /* a bump block: the freezie is bumped instead of landing */
    if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_RIGHT + 1)
    {
        mb_freezie_on_bump(actor);
        return;
    }

    /* in a solid cell it is lifted out; the free part above a POW block makes it fall */
    if (mb_actor_lift_out(actor, x, y, cell) == 1)
    {
        actor->inAir = true;
        return;
    }

    actor->inAir = false;
    actor->vy = 0;
}

/* ==========================================================================
 * Pipes, walking and freezing
 * ========================================================================== */

/* It is in the middle of a floor: returns true when it stops there because the floor is not frozen yet. */
bool mb_freezie_find_floor(s16 x, s16 y, struct MbActor *actor, u8 floor)
{
    struct MbField *field = &gMb.scene->field;

    if (!(field->frozenFloors & floor))
    {
        u8 cell;

        cell = mb_cell_get(x, y + 16);
        if (cell < CELL_ICE || cell > CELL_ICE + 1)
        {
            actor->timer = 60;
            actor->frame = 3;
            actor->state = FREEZIE_STOP;
            m4a_song_start(SONG_FREEZIE_STOP);
            return true;
        }

        field->frozenFloors |= floor;
    }

    return false;
}

/* FREEZIE_SETUP. When all floors are frozen it is removed, but set up nevertheless. */
void mb_freezie_setup(struct MbActor *actor)
{
    struct MbField *field = &gMb.scene->field;

    /* in a classic stage with no coins left, it is removed at once */
    if (gMbGameKind == GAME_CLASSIC && gMb.game->targetsLeft == 0)
    {
        mb_actor_remove(actor);
        return;
    }

    if ((field->frozenFloors & ALL_FLOORS_FROZEN) == ALL_FLOORS_FROZEN)
        mb_actor_remove(actor);

    /* it faces the way it goes */
    actor->hFlip = actor->goesRight;
    mb_freezie_set_speed(actor);
    actor->vy = 0;
    mb_enemy_set_spawn_pos(actor);
    actor->boxX = 8;
    actor->boxY = 8;
    actor->boxW = 8;
    actor->boxH = 6;

    actor->untouchable = true;
    actor->onBack = false;
    actor->tile = 0x238;
    actor->frame = 1;
    actor->palette = 13;
    actor->priority = 3;

    if (!actor->work.freezie)
        actor->work.freezie = mb_heap_alloc(&gMb.heap, sizeof(struct MbFreezieWork));

    actor->work.freezie->player = NO_PLAYER;
    actor->tauntState = FREEZIE_TAUNT;
    actor->kickedState = FREEZIE_GONE;
    actor->onBump = mb_freezie_on_bump;
    actor->onPow = mb_freezie_on_pow;
    actor->onLastOne = mb_actor_no_step;
    actor->state++;
}

/* FREEZIE_LEAVE_PIPE */
void mb_freezie_leave_pipe(struct MbActor *actor)
{
    if (gMbGameKind == GAME_CLASSIC && gMb.game->targetsLeft == 0)
    {
        mb_freezie_shatter(actor);
        return;
    }

    if (mb_enemy_leave_pipe(actor))
    {
        actor->priority = 2;
        actor->untouchable = false;
        actor->state = FREEZIE_WALK;
        m4a_song_start(SONG_ROLLS_OUT);
    }

    if (gMb.frameCounter & 3)
        mb_freezie_animate_walk(actor);
}

/* FREEZIE_WALK */
void mb_freezie_walk(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    s32 vx = actor->vx;
    s32 vy = actor->vy;

    /* the stage is cleared: the freezie shatters */
    if (gMbGameKind == GAME_CLASSIC && gMb.game->targetsLeft == 0)
    {
        mb_freezie_shatter(actor);
        return;
    }

    /* gravity pulls it down */
    actor->priority = 2;
    vy += ENEMY_GRAVITY;

    /* at the edge it waits, then comes round */
    if (x + vx < -(FIELD_MARGIN << 8) || x + vx > (FIELD_WIDTH - FIELD_MARGIN) << 8)
    {
        if (actor->edgeTimer == 0)
        {
            actor->edgeTimer = 8;
            actor->untouchable = true;
        }
        else
        {
            actor->edgeTimer--;

            if (actor->edgeTimer == 0)
            {
                actor->untouchable = false;
                x = mb_wrap_x(x, vx);
            }
        }
    }
    else
    {
        actor->untouchable = false;
        x = mb_wrap_x(x, vx);
    }

    y += vy;
    actor->x = x;
    actor->y = y;
    actor->vx = vx;
    actor->vy = vy;

    /* another actor in the way: it turns round */
    if (!actor->inAir && gMb.game->findOverlap(actor) != NO_ACTOR)
    {
        actor->vx = -actor->vx;
        actor->hFlip ^= 1;
        actor->goesRight ^= 1;
    }

    mb_freezie_land(actor);

    /* a burst while landing: nothing more happens */
    if (actor->state == FREEZIE_BURST)
        return;

    /* at a lower pipe it goes in */
    if (mb_enemy_at_lower_pipe(actor))
    {
        actor->vy = -0x1B0;
        actor->priority = 3;
        actor->untouchable = true;
        actor->state = FREEZIE_ENTER_PIPE;
        mb_pipe_open_lower(actor);
    }

    /* at five fixed places it freezes one floor each */
    x = actor->x >> 8;
    y = actor->y >> 8;

    if (x == 128 && y == 376)
    {
        if (mb_freezie_find_floor(x, y, actor, 1 << 0))
            actor->anger = 1;
    }
    else if (x == 48 && y == 424)
    {
        if (mb_freezie_find_floor(x, y, actor, 1 << 1))
            actor->anger = 2;
    }
    else if (x == 208 && y == 424)
    {
        if (mb_freezie_find_floor(x, y, actor, 1 << 2))
            actor->anger = 3;
    }
    else if (x == 56 && y == 328)
    {
        if (mb_freezie_find_floor(x, y, actor, 1 << 3))
            actor->anger = 4;
    }
    else if (x == 200 && y == 328)
    {
        if (mb_freezie_find_floor(x, y, actor, 1 << 4))
            actor->anger = 5;
    }
}

/* FREEZIE_ENTER_PIPE: it comes back as long as there are floors to freeze. */
void mb_freezie_enter_pipe(struct MbActor *actor)
{
    if (gMbGameKind == GAME_CLASSIC && gMb.game->targetsLeft == 0)
    {
        mb_freezie_shatter(actor);
        return;
    }

    if (mb_enemy_enter_pipe(actor) == 1)
    {
        if ((gMb.scene->field.frozenFloors & ALL_FLOORS_FROZEN) != ALL_FLOORS_FROZEN)
        {
            actor->hFlip ^= 1;
            actor->goesRight = actor->hFlip;
            mb_enemy_set_spawn_pos(actor);
            mb_freezie_set_speed(actor);
            actor->vy = 0;
            actor->state = FREEZIE_WAIT_PIPE;
        }
        else
        {
            mb_actor_remove(actor);
        }
    }
}

/* FREEZIE_BURST: thrown up by the hit it falls to pieces. */
void mb_freezie_burst(struct MbActor *actor)
{
    s32 y = actor->y;
    s32 vy = actor->vy;
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;

    /* the pieces fly up first, and gravity slows them down */
    if (vy < 0)
    {
        vy += ENEMY_GRAVITY;
        if (vy > 0)
            vy = 0;

        y += vy;
        actor->y = y;
        actor->vy = vy;
    }

    /* each picture of the burst lasts its own number of steps */
    frameTimer++;
    if (frameTimer >= gFreezieBurstFrames[frame - 3])
    {
        frameTimer = 0;

        frame++;
        if (frame > 8)
        {
            /* at the end, with not all floors frozen, it stays gone for a while; else it is removed */
            if ((gMb.scene->field.frozenFloors & ALL_FLOORS_FROZEN) != ALL_FLOORS_FROZEN)
            {
                actor->untouchable = true;
                actor->frame = 0;
                actor->timer = 255;
                actor->state = FREEZIE_GONE;
            }
            else
            {
                mb_actor_remove(actor);
            }

            return;
        }
    }

    actor->frame = frame;
    actor->frameTimer = frameTimer;
}

/* FREEZIE_STOP: for a second it can still be hit. */
void mb_freezie_stop(struct MbActor *actor)
{
    s32 y = actor->y;
    s32 vy = actor->vy;

    if (gMbGameKind == GAME_CLASSIC && gMb.game->targetsLeft == 0)
    {
        mb_freezie_shatter(actor);
        return;
    }

    vy += ENEMY_GRAVITY;
    y += vy;
    actor->y = y;
    actor->vy = vy;
    mb_freezie_land(actor);

    if (actor->state == FREEZIE_BURST)
        return;

    actor->timer--;

    if (actor->timer == 0)
    {
        actor->frame = 4;
        actor->frameTimer = 0;
        actor->state = FREEZIE_MELT;
    }
}

/* FREEZIE_MELT: from the middle on two more cells of the floor become ice in every other frame. A cell that a
 * player pushes up just now becomes one of a bumped floor of ice. The floors below and above go on at the
 * other side of the field; that last cell is frozen at the end. */
void mb_freezie_freeze_floor(struct MbActor *actor)
{
    u16 timer = actor->timer;
    u16 x = actor->x >> 8;
    u16 y = (actor->y >> 8) + 16;
    u16 leftX, rightX;
    u8 left, right;
    u8 index;
    u32 fieldMap = VRAM + FIELD_MAP_OFFSET;
    struct MbActor *bump;

    /* only every other frame changes anything */
    if (timer & 1)
    {
        actor->timer = timer + 1;
        return;
    }

    /* the freezing spreads from the middle, to the left and to the right */
    leftX = x - timer * 4;
    rightX = x + (timer / 2 + 1) * 8;

    left = mb_cell_get(leftX, y);
    right = mb_cell_get(rightX, y);

    /* both cells hold something: they become ice */
    if (left != CELL_AIR && right != CELL_AIR)
    {
        u16 *map;
        u32 column;
        u32 block;

        /* the map address of the left cell */
        column = (leftX >> 3) & 0x1F;
        block = (((leftX >> 8) & 1) + ((y >> 7) & 2)) * 0x800;
        map = (u16 *)(block + (fieldMap + column * 2)) + ((y >> 3) & 0x1F) * 32;

        /* a bumped floor: its bump turns to ice too */
        if (left >= CELL_BUMP_LEFT && left <= CELL_BUMP_RIGHT + 1)
        {
            index = mb_bumped_floor_find(leftX + 4, y);
            if (index != NO_ACTOR)
            {
                bump = gMb.actors[index];

                left = ((left - CELL_BUMP_LEFT) & ~1) + CELL_BUMP_LEFT + 1;
                if (left == CELL_BUMP_MIDDLE + 1)
                    bump->work.bump->cell = CELL_ICE + (timer / 2 & 1);
                else
                    bump->work.bump->cell = CELL_ICE + 1 - (timer / 2 & 1);

                mb_cell_set(left, leftX, y);
                *map = gBumpedFloorTiles[1][bump->frame][((left - (CELL_BUMP_LEFT + 1)) >> 1) + 3];
                map -= 32;
                *map = gBumpedFloorTiles[1][bump->frame][(left - (CELL_BUMP_LEFT + 1)) >> 1];
            }
            else
            {
                mb_cell_set(CELL_ICE + (timer / 2 & 1), leftX, y);
                *map = TILE_ICE + (timer / 2 & 1);
            }
        }
        else
        {
            mb_cell_set(CELL_ICE + (timer / 2 & 1), leftX, y);
            *map = TILE_ICE + (timer / 2 & 1);
        }

        /* the same for the right cell */
        column = (rightX >> 3) & 0x1F;
        block = (((rightX >> 8) & 1) + ((y >> 7) & 2)) * 0x800;
        map = (u16 *)(block + VRAM + FIELD_MAP_OFFSET + column * 2) + ((y >> 3) & 0x1F) * 32;

        if (right >= CELL_BUMP_LEFT && right <= CELL_BUMP_RIGHT + 1)
        {
            index = mb_bumped_floor_find(rightX + 4, y);
            if (index != NO_ACTOR)
            {
                bump = gMb.actors[index];

                right = ((right - CELL_BUMP_LEFT) & ~1) + CELL_BUMP_LEFT + 1;
                if (right == CELL_BUMP_MIDDLE + 1)
                    bump->work.bump->cell = CELL_ICE + 1 - (timer / 2 & 1);
                else
                    bump->work.bump->cell = CELL_ICE + (timer / 2 & 1);

                mb_cell_set(right, rightX, y);
                *map = gBumpedFloorTiles[1][bump->frame][((right - (CELL_BUMP_LEFT + 1)) >> 1) + 3];
                map -= 32;
                *map = gBumpedFloorTiles[1][bump->frame][(right - (CELL_BUMP_LEFT + 1)) >> 1];
            }
            else
            {
                mb_cell_set(CELL_ICE + 1 - (timer / 2 & 1), rightX, y);
                *map = TILE_ICE + 1 - (timer / 2 & 1);
            }
        }
        else
        {
            mb_cell_set(CELL_ICE + 1 - (timer / 2 & 1), rightX, y);
            *map = TILE_ICE + 1 - (timer / 2 & 1);
        }

        /* the next step is due two frames later */
        actor->timer = timer + 1;
    }
    else
    {
        u8 *cells;
        u8 frozen;
        u8 bit;
        u8 floor;
        struct MbField *field = &gMb.scene->field;

        /* the last cell of this floor is frozen, and its bump turns to ice */
        if (actor->anger == 2)
        {
            index = mb_bumped_floor_find(4, 441);
            if (index != NO_ACTOR)
            {
                bump = gMb.actors[index];
                bump->work.bump->cell = CELL_ICE;
            }

            cells = field->cells;
            cells[55 * CELL_COLUMNS] = CELL_ICE;
            FIELD_MAP[2 * 0x400 + 23 * 32] = TILE_ICE;
        }
        else if (actor->anger == 3)
        {
            index = mb_bumped_floor_find(268, 441);
            if (index != NO_ACTOR)
            {
                bump = gMb.actors[index];
                bump->work.bump->cell = CELL_ICE + 1;
            }

            cells = field->cells;
            cells[55 * CELL_COLUMNS + 33] = CELL_ICE + 1;
            FIELD_MAP[3 * 0x400 + 23 * 32 + 1] = TILE_ICE + 1;
        }
        else if (actor->anger == 4)
        {
            index = mb_bumped_floor_find(4, 345);
            if (index != NO_ACTOR)
            {
                bump = gMb.actors[index];
                bump->work.bump->cell = CELL_ICE + 1;
            }

            cells = field->cells;
            cells[43 * CELL_COLUMNS] = CELL_ICE + 1;
            FIELD_MAP[2 * 0x400 + 11 * 32] = TILE_ICE + 1;
        }
        else if (actor->anger == 5)
        {
            index = mb_bumped_floor_find(268, 345);
            if (index != NO_ACTOR)
            {
                bump = gMb.actors[index];
                bump->work.bump->cell = CELL_ICE;
            }

            cells = field->cells;
            cells[43 * CELL_COLUMNS + 33] = CELL_ICE;
            FIELD_MAP[3 * 0x400 + 11 * 32 + 1] = TILE_ICE;
        }

        /* this floor is marked as frozen */
        floor = actor->anger - 1;
        bit = 1 << floor;
        frozen = field->frozenFloors;
        frozen |= bit;
        field->frozenFloors = frozen;

        /* not every floor is frozen yet: this freezie leaves for now */
        if ((field->frozenFloors & ALL_FLOORS_FROZEN) != ALL_FLOORS_FROZEN)
        {
            actor->untouchable = true;
            actor->frame = 0;
            actor->timer = 255;
            actor->state = FREEZIE_GONE;
        }
        else
        {
            /* all floors are ice: the freezie is removed */
            mb_actor_remove(actor);
        }
    }
}

/* FREEZIE_TAUNT: stops at the player it has caught, then goes the other way. */
void mb_freezie_taunt(struct MbActor *actor)
{
    actor->timer--;

    if (actor->timer == 0)
    {
        actor->goesRight = actor->hFlip ^= 1;
        mb_freezie_set_speed(actor);
        actor->state = FREEZIE_WALK;
    }
}

/* ==========================================================================
 * Animations and drawing
 * ========================================================================== */

/* While it walks */
void mb_freezie_animate_walk(struct MbActor *actor)
{
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;

    frameTimer++;
    if (frameTimer > 2)
    {
        frameTimer = 0;
        frame++;
        if (frame > 3)
            frame = 1;
    }

    actor->frame = frame;
    actor->frameTimer = frameTimer;
}

/* FREEZIE_BURST: mb_freezie_burst does it. */
void mb_freezie_animate_burst(struct MbActor *actor) {}

/* FREEZIE_MELT */
void mb_freezie_animate_melt(struct MbActor *actor)
{
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;

    if (frame <= 5)
    {
        frameTimer++;
        if (frameTimer > 3)
        {
            frameTimer = 0;
            frame++;
        }

        actor->frame = frame;
        actor->frameTimer = frameTimer;
    }
}

/* What is in a pipe goes to the end of the list of sprites, behind the others. */
void mb_freezie_draw(struct MbActor *actor)
{
    s32 y = (actor->y >> 8) - gMb.scroll[1].y;
    const struct MbFreeziePart *part;

    /* above or below the screen nothing is drawn */
    if (y < -32 || y > 160)
        return;

    for (part = gFreeziePartLists[actor->frame]; part->size != FREEZIE_PARTS_END; part++)
    {
        s32 x;
        struct MbOam *oam;

        /* priority 3 takes its entries from the end of the list */
        if (actor->priority == 3)
            oam = &gMb.oam[gMb.oamTail--];
        else
            oam = &gMb.oam[gMb.oamCount++];

        x = actor->x + (part->x << 8);
        x = mb_screen_x(x);
        if (x >= -32 && x <= 240)
        {
            oam->y = part->y + y;
            oam->shape = OAM_SHAPE_SQUARE;
            oam->bpp = 0;
            oam->mosaic = 0;
            oam->objMode = actor->objMode;
            oam->affineMode = 0;

            oam->x = x;
            oam->size = part->size;
            oam->vFlip = actor->vFlip;
            oam->hFlip = actor->hFlip;
            oam->matrixNum = 0;
            oam->tile = part->tile;
            oam->palette = actor->palette;
            oam->priority = actor->priority;
        }
    }
}

void mb_freezie_update(struct MbActor *actor)
{
    if (!gMb.game->frozen)
    {
        gFreezieStateTable[actor->state](actor);
        gFreezieAnimateTable[actor->state](actor);
    }

    if (actor->tile != 0 && actor->frame != 0)
        mb_freezie_draw(actor);
}
