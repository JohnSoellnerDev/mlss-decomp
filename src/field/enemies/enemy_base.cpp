/* What the enemies on the map have in common: their boxes and what is in them, moves, wandering, distances,
 * and small vector helpers. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/enemy_modes.h"
#include "field/obj_state.h"
#include "field/room_sprites.h"
#include "math/mt19937.h"
#include "script/conditions.h"
#include "script/script_vars.h"
#include "struct/box.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sensor.h"
#include "struct/sprite.h"
#include "struct/vec.h"
#include "system/ram_routines.h"

struct Box6
{
    s16 left, right;
    s16 top, bottom;
    s16 zTop, zBottom;
};

/* What enemy_dirs_to returns: the bits of the sides that lead towards the bro */
enum WanderDirs
{
    WANDER_UP = 1,
    WANDER_RIGHT = 2,
    WANDER_DOWN = 4,
    WANDER_LEFT = 8,
    WANDER_NOWHERE = 0xFF
};

/* The ways enemy_wander_straight chooses from */
enum StraightWay
{
    GO_LEFT,
    GO_UP,
    GO_RIGHT,
    GO_DOWN
};

/* and those of enemy_wander_diagonal */
enum DiagonalWay
{
    GO_UP_LEFT,
    GO_DOWN_LEFT,
    GO_UP_RIGHT,
    GO_DOWN_RIGHT
};

/* One frame of a move that is counted in frames. Returns 0 once it is over. */
static bool enemy_advance_move(FieldObj *enemy)
{
    if (enemy->moveTime == 0)
        return false;

    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;
    enemy->moveTime--;
    return enemy->moveTime != 0;
}

static u8 enemy_dirs_to(FieldObj *enemy, FieldObj *other, u16 margin, s8 chanceX, s8 chanceY, u16 boxFlags,
                        u16 boxIndex);

/* ==========================================================================
 * Loading the wander and box parameters of an enemy
 * ========================================================================== */

/* As enemy_load_wander, for the enemies whose moves are counted in frames: their groups 1, 4, 5 and 6 have
 * another layout. */
void enemy_load_wander_raw(Enemy *enemy)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    s8 *cursor;
    u16 *src = enemy->ai.tables[AI_PARAMS];
    s16 groups = *src++;

    /* the flags in groups say which groups follow, in this order */
    if (groups & WANDER_WAIT)
    {
        CpuCopy16(src, wander->wait, sizeof(wander->wait));
        src += 4;
    }

    if (groups & WANDER_SPEED)
    {
        CpuCopy16(src, wander->speed, sizeof(wander->speed));
        src += 4;
    }

    if (groups & WANDER_ANIM_SPEED)
    {
        /* the animation speeds are one byte each */
        cursor = (s8 *)src;
        wander->animSpeed[0] = *cursor++;
        wander->animSpeed[1] = *cursor++;
        wander->animSpeed[2] = *cursor++;
        wander->animSpeed[3] = *cursor++;
        src = (u16 *)cursor;
    }

    if (groups & WANDER_JUMP_SPEED)
    {
        CpuCopy16(src, wander->jumpSpeed, sizeof(wander->jumpSpeed));
        src += 4;
    }

    if (groups & WANDER_JUMP_GRAVITY)
    {
        CpuCopy16(src, wander->jumpGravity, sizeof(wander->jumpGravity));
        src += 4;
    }

    /* the two lengths come after the animation speeds */
    if (groups & WANDER_LENGTH)
    {
        cursor = (s8 *)src;
        wander->length[0] = *cursor++;
        wander->length[1] = *cursor++;
    }

    /* the chances of the two axes, in percent */
    if (groups & WANDER_CHANCE)
    {
        *(wander->stepChance + 0) = *cursor++;
        *(wander->stepChance + 1) = *cursor++;
    }

    /* the spiked flag is in the upper bits of the groups */
    if (groups & WANDER_SPIKED)
        enemy->spiked = (groups >> 12) & 0xF;
}

/* Loads four edges, in tiles of the map, as a pixel box for obj_is_in_area. flags (BOX_*) say where they are
 * and their type, `index` is their offset there. */
void enemy_load_box(s16 *box, FieldObj *enemy, u16 flags, u16 index)
{
    u32 inSensor = !(flags & BOX_IN_PARAMS);

    /* the edges are stored as 8 or 16 bit numbers, signed or not: the flags say which */
    if (flags & BOX_U8)
    {
        u8 *edge = enemy->ai.tables[inSensor] + index;

        box[BOX_LEFT] = *edge++ * 16;
        box[BOX_TOP] = *edge++ * 16;
        box[BOX_RIGHT] = edge[0] * 16;
        box[BOX_BOTTOM] = edge[1] * 16;
    }

    else if (flags & BOX_U16)
    {
        u16 *edge = (enemy->ai.tables[inSensor] + index);

        box[BOX_LEFT] = *edge++ * 16;
        box[BOX_TOP] = *edge++ * 16;
        box[BOX_RIGHT] = edge[0] * 16;
        box[BOX_BOTTOM] = edge[1] * 16;
    }

    else if (flags & BOX_S8)
    {
        s8 *edge = (enemy->ai.tables[inSensor] + index);

        box[BOX_LEFT] = *edge++ * 16;
        box[BOX_TOP] = *edge++ * 16;
        box[BOX_RIGHT] = edge[0] * 16;
        box[BOX_BOTTOM] = edge[1] * 16;
    }

    else if (flags & BOX_S16)
    {
        s16 *edge = (enemy->ai.tables[inSensor] + index);

        box[BOX_LEFT] = *edge++ * 16;
        box[BOX_TOP] = *edge++ * 16;
        box[BOX_RIGHT] = edge[0] * 16;
        box[BOX_BOTTOM] = edge[1] * 16;
    }
}

/* As enemy_load_box, for a box that is given as the distances to each side. */
void enemy_load_box_mirrored(s16 *box, FieldObj *enemy, u16 flags, u16 index)
{
    s8 inSensor = !(flags & BOX_IN_PARAMS);

    if (flags & BOX_S8)
    {
        s8 *edge = (enemy->ai.tables[inSensor] + index);

        box[BOX_LEFT] = -*edge++ * 16;
        box[BOX_TOP] = -*edge++ * 16;
        box[BOX_RIGHT] = edge[0] * 16;
        box[BOX_BOTTOM] = edge[1] * 16;
    }

    else if (flags & BOX_S16)
    {
        s16 *edge = (enemy->ai.tables[inSensor] + index);

        box[BOX_LEFT] = -*edge++ * 16;
        box[BOX_TOP] = -*edge++ * 16;
        box[BOX_RIGHT] = edge[0] * 16;
        box[BOX_BOTTOM] = edge[1] * 16;
    }
}

/* Loads an EnemyBox as pixels for obj_sees. flags (BOX_*) say where it is and the type of its
 * edges, `index` is their offset there. */
void enemy_load_box_oriented(s16 *box, FieldObj *enemy, u16 flags, u16 index)
{
    u32 inSensor = !(flags & BOX_IN_PARAMS);

    /* the edges are bytes, unsigned or signed words: the flags say which */
    if (flags & BOX_U8)
    {
        u8 *edge = enemy->ai.tables[inSensor] + index;

        /* the edges are in tiles: left, behind, below, right, ahead, above */
        box[BOX_LEFT] = *edge++ * 16;
        box[BOX_BEHIND] = *edge++ * 16;
        box[BOX_BELOW] = *edge++ * 16;
        box[BOX_RIGHT] = *edge++ * 16;
        box[BOX_AHEAD] = edge[0] * 16;
        box[BOX_ABOVE] = edge[1] * 16;
    }

    else if (flags & BOX_U16)
    {
        u16 *edge = (enemy->ai.tables[inSensor] + index);

        box[BOX_LEFT] = *edge++ * 16;
        box[BOX_BEHIND] = *edge++ * 16;
        box[BOX_BELOW] = *edge++ * 16;
        box[BOX_RIGHT] = *edge++ * 16;
        box[BOX_AHEAD] = edge[0] * 16;
        box[BOX_ABOVE] = edge[1] * 16;
    }

    else if (flags & BOX_S8)
    {
        s8 *edge = (enemy->ai.tables[inSensor] + index);

        box[BOX_LEFT] = *edge++ * 16;
        box[BOX_BEHIND] = *edge++ * 16;
        box[BOX_BELOW] = *edge++ * 16;
        box[BOX_RIGHT] = *edge++ * 16;
        box[BOX_AHEAD] = edge[0] * 16;
        box[BOX_ABOVE] = edge[1] * 16;
    }

    else if (flags & BOX_S16)
    {
        s16 *edge = (enemy->ai.tables[inSensor] + index);

        box[BOX_LEFT] = *edge++ * 16;
        box[BOX_BEHIND] = *edge++ * 16;
        box[BOX_BELOW] = *edge++ * 16;
        box[BOX_RIGHT] = *edge++ * 16;
        box[BOX_AHEAD] = edge[0] * 16;
        box[BOX_ABOVE] = edge[1] * 16;
    }
}

/* ==========================================================================
 * Which bros are in the enemy's home or reach
 * ========================================================================== */

/* Which of the bros stand in the enemy's home, grown by margin pixels (enum ZoneHit). */
s8 enemy_bros_in_home(Room *room, FieldObj *enemy, s32 margin)
{
    s16 *edge = enemy->ai.tables[AI_SENSOR];
    s16 box[BOX_SIZE];
    s8 found = ZONE_HIT_NONE;

    box[BOX_LEFT] = *edge++ * 16 - margin;
    box[BOX_TOP] = *edge++ * 16 - margin;
    box[BOX_RIGHT] = *edge++ * 16 + margin;
    box[BOX_BOTTOM] = *edge * 16 + margin;

    if (obj_is_in_area(box, room->entries[0], BOX_ANY_HEIGHT, 0))
        found = ZONE_HIT_MARIO;

    if (obj_is_in_area(box, room->entries[1], BOX_ANY_HEIGHT, 0))
    {
        if (found == ZONE_HIT_MARIO)
            found = ZONE_HIT_BOTH;
        else
            found = ZONE_HIT_LUIGI;
    }

    return found;
}

/* Which of the bros are in the enemy's home, grown by margin pixels, and also touch the given box (enum
 * ZoneHit). */
s8 enemy_bros_in_reach(Room *room, FieldObj *enemy, u32 margin)
{
    s16 box[BOX_SIZE];
    s8 inHome = enemy_bros_in_home(room, enemy, margin);
    s8 found;

    if (inHome == ZONE_HIT_NONE)
        return ZONE_HIT_NONE;

    /* a bro in the home must stand on the enemy's level (the same posZ) */
    if (inHome == ZONE_HIT_MARIO)
    {
        if (enemy->posZ != room->entries[0]->posZ)
            return ZONE_HIT_NONE;
    }
    else if (inHome == ZONE_HIT_LUIGI)
    {
        if (enemy->posZ != room->entries[1]->posZ)
            return ZONE_HIT_NONE;
    }
    else if (inHome == ZONE_HIT_BOTH)
    {
        if (enemy->posZ != room->entries[0]->posZ && enemy->posZ != room->entries[1]->posZ)
            return ZONE_HIT_NONE;
    }

    found = ZONE_HIT_NONE;
    enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_S16, BOO_REACH);

    /* the reach box is turned: its left and top edges point the other way */
    box[BOX_LEFT] = -box[BOX_LEFT];
    box[BOX_TOP] = -box[BOX_TOP];

    if (obj_reaches(box, enemy, room->entries[0], 0, 0))
        found = ZONE_HIT_MARIO;

    if (obj_reaches(box, enemy, room->entries[1], 0, 0))
    {
        /* both bros are in reach */
        if (found == ZONE_HIT_MARIO)
            found = ZONE_HIT_BOTH;
        else
            found = ZONE_HIT_LUIGI;
    }

    return found;
}

/* Whether the enemy's box (see enemy_load_box_oriented) touches the bros that `kind` asks for (enum
 * BoxHitKind). */
bool enemy_box_hits_bros(Room *room, FieldObj *enemy, u16 boxFlags, u16 boxIndex, u16 kind)
{
    s16 box[BOX_SIZE];

    if (kind == BOX_HIT_NONE)
        return false;

    enemy_load_box_oriented(box, enemy, boxFlags, boxIndex);

    /* kind picks the bro in front, the one behind, either of them, or both */
    switch (kind)
    {
    case BOX_HIT_FRONT:
        if (obj_sees(box, enemy, room->front, box[BOX_ABOVE], box[BOX_BELOW]))
            return true;

        return false;

    case BOX_HIT_BACK:
        if (obj_sees(box, enemy, room->back, box[BOX_ABOVE], box[BOX_BELOW]))
            return true;

        return false;

    case BOX_HIT_EITHER:
        if (obj_sees(box, enemy, room->front, box[BOX_ABOVE], box[BOX_BELOW]))
            return true;
        if (obj_sees(box, enemy, room->back, box[BOX_ABOVE], box[BOX_BELOW]))
            return true;

        return false;

    /* both: the bro in front and the bro behind must both be touched */
    case BOX_HIT_BOTH:
        if (!obj_sees(box, enemy, room->front, box[BOX_ABOVE], box[BOX_BELOW]))
            return false;
        if (obj_sees(box, enemy, room->back, box[BOX_ABOVE], box[BOX_BELOW]))
            return true;

        return false;
    }

    return true;
}

/* Whether the enemy's hitbox at (x, y, z) runs into a blocking tile: looks at the point itself, then at the
 * four corners. */
u8 enemy_body_blocked(Room *room, FieldObj *enemy, s32 x, s32 y, s32 z, u8 dir, u16 *hitFlags)
{
    u8 hit = enemy_cell_blocks(room, x, y, z, enemy->tileBoxHeight, dir, hitFlags);

    if (hit != 0)
        return 1;

    hit = enemy_cell_blocks(room, x - DIV(enemy->tileBoxWidth, 2), y - enemy->tileBoxDepth, z,
                            enemy->tileBoxHeight, dir, hitFlags);
    if (hit != 0)
        return 1;

    hit = enemy_cell_blocks(room, DIV(enemy->tileBoxWidth, 2) + x, y - enemy->tileBoxDepth, z,
                            enemy->tileBoxHeight, dir, hitFlags);
    if (hit != 0)
        return 1;

    hit = enemy_cell_blocks(room, x - DIV(enemy->tileBoxWidth, 2), y, z, enemy->tileBoxHeight, dir, hitFlags);
    if (hit != 0)
        return 1;

    return enemy_cell_blocks(room, DIV(enemy->tileBoxWidth, 2) + x, y, z, enemy->tileBoxHeight, dir,
                             hitFlags);
}

/* ==========================================================================
 * Vector helpers: integers and 24.8 fixed point
 * ========================================================================== */

void vec2_set_int(s32 x, s32 y, s32 *out)
{
    out[0] = x;
    out[1] = y;
}

void vec3_set_int(s32 x, s32 y, s32 z, s32 *out)
{
    vec2_set_int(x, y, out);
    out[2] = z;
}

void vec2_add_int(s32 *a, s32 *b, s32 *out)
{
    for (s32 i = 0; i < 2; i++)
        out[i] = a[i] + b[i];
}

void vec3_add_int(s32 *a, s32 *b, s32 *out)
{
    for (s32 i = 0; i < 3; i++)
        out[i] = a[i] + b[i];
}

void vec2_sub_int(s32 *a, s32 *b, s32 *out)
{
    for (s32 i = 0; i < 2; i++)
        out[i] = a[i] - b[i];
}

void vec3_sub_int(Vec3 *a, Vec3 *b, Vec3 *out)
{
    out->x = a->x - b->x;
    out->y = a->y - b->y;
    out->z = a->z - b->z;
}

void vec2_scale_int(s32 *src, s32 scale, s32 *dst)
{
    for (s32 i = 0; i < 2; i++)
        dst[i] = src[i] * scale;
}

void vec3_scale_int(s32 *src, s32 scale, s32 *dst)
{
    for (s32 i = 0; i < 3; i++)
        dst[i] = src[i] * scale;
}

s32 vec2_dot_int(s32 *vecA, s32 *vecB)
{
    return vecA[0] * vecB[0] + vecA[1] * vecB[1];
}

s32 vec3_dot_int(s32 *vecA, s32 *vecB)
{
    return vecA[0] * vecB[0] + vecA[1] * vecB[1] + vecA[2] * vecB[2];
}

/* out = a x b; out must not be a or b. */
void vec3_cross_int(s32 *vecA, s32 *vecB, s32 *out)
{
    out[0] = vecA[1] * vecB[2] - vecA[2] * vecB[1];
    out[1] = vecA[2] * vecB[0] - vecA[0] * vecB[2];
    out[2] = vecA[0] * vecB[1] - vecA[1] * vecB[0];
}

s32 vec2_length_int(s32 *vec)
{
    return gSqrt(vec[0] * vec[0] + vec[1] * vec[1]);
}

s32 vec3_length_int(s32 *v)
{
    return gSqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

void vec2_normalize_int(s32 *vec, s32 *dir)
{
    s32 len = gSqrt(vec[0] * vec[0] + vec[1] * vec[1]);

    dir[0] = DIV(vec[0], len);
    dir[1] = DIV(vec[1], len);
}

/* Divides v by its length without a fixed point, so each part of the result is -1, 0 or 1. */
void vec3_normalize_int(s32 *v, s32 *out)
{
    s32 length = gSqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);

    out[0] = DIV(v[0], length);
    out[1] = DIV(v[1], length);
    out[2] = DIV(v[2], length);
}

void vec2_from_fx8(s32 *v, s32 *out)
{
    out[0] = DIV(v[0], ONE_PIXEL);
    out[1] = DIV(v[1], ONE_PIXEL);
}

void vec3_from_fx8(s32 *v, s32 *out)
{
    out[0] = DIV(v[0], ONE_PIXEL);
    out[1] = DIV(v[1], ONE_PIXEL);
    out[2] = DIV(v[2], ONE_PIXEL);
}

void vec2_to_fx8(s32 *src, s32 *dst)
{
    for (s32 i = 0; i < 2; i++)
        dst[i] = src[i] << 8;
}

/* Whole numbers to 24.8 fixed point and back. */
void vec3_to_fx8(s32 *src, s32 *dst)
{
    for (s32 i = 0; i < 3; i++)
        dst[i] = src[i] << 8;
}

void vec2_normalize_fx8(s32 *vec, s32 *unit)
{
    s32 len = gSqrt(vec[0] * vec[0] + vec[1] * vec[1]);

    unit[0] = (vec[0] << 8) / len;
    unit[1] = (vec[1] << 8) / len;
}

/* Scales v to the length 1.0 in 24.8 fixed point. */
void vec3_normalize_fx8(s32 *v, s32 *out)
{
    s32 length = gSqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);

    for (s32 i = 0; i < 3; i++)
        out[i] = (v[i] << 8) / length;
}

/* ==========================================================================
 * Wandering and rushing at a bro
 * ========================================================================== */

/* Wanders to the end of the move, then goes on with steps->next. */
static void enemy_stroll(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (!enemy_advance_move(enemy))
        steps->now = steps->next;
}

/* Wanders; goes on with steps->extra once a bro is in the enemy's home, with steps->next when the move is
 * over. */
static void enemy_watch_home(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy_bros_in_home(room, enemy, 0) != ZONE_HIT_NONE)
    {
        steps->now = steps->extra;
        return;
    }

    enemy_stroll(room, enemy, steps);
}

/* Wanders; goes on with steps->extra once a bro is in reach, with steps->next when the move is over. */
static void enemy_watch_reach(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy_bros_in_reach(room, enemy, 0) != ZONE_HIT_NONE)
    {
        steps->now = steps->extra;
        return;
    }

    enemy_stroll(room, enemy, steps);
}

/* Wanders; a bro in reach starts the rush. */
static void enemy_wander_rush(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy_bros_in_reach(room, enemy, 0) != ZONE_HIT_NONE)
    {
        steps->now = enemy_start_rush;
        return;
    }

    enemy_stroll(room, enemy, steps);
}

/* Moves to the place the bro was at, then goes on with steps->extra. */
static void enemy_rush(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (!enemy_advance_move(enemy))
        steps->now = steps->extra;
}

/* ==========================================================================
 * Blocking tiles and overlapping boxes
 * ========================================================================== */

/* Whether the tile at (x, y) stops an enemy that is `span` high and stands at height z. Sets bit 0 of
 * *hitFlags for a tile that is open at the top. */
bool enemy_cell_blocks(Room *room, s32 x, s32 y, s32 z, s32 span, u8 dir, u16 *hitFlags)
{
    s32 floorZ;
    s32 stepZ;
    s32 ceilZ;
    MapTile *tile = room->map->map_tile_heights(x, y, &floorZ, &stepZ, &ceilZ, true, dir != 0);

    if (hitFlags != NULL && (tile->kind == TILE_KIND_HARD || tile->kind == TILE_KIND_SHOTS_PASS))
        *hitFlags |= 1;

    if (!tile->openTop)
    {
        if (z <= stepZ)
        {
            if (z >= floorZ && z + span < stepZ)
                return false;
        }
        else
        {
            if (z >= ceilZ && stepZ >= 0)
                return false;
            if (z >= floorZ && stepZ == -1)
                return false;
        }
    }

    return true;
}

bool objs_overlap_x_1(FieldObj *a, FieldObj *b)
{
    u16 halfA = DIV(a->boxWidth, 2);
    u16 halfB = DIV(b->boxWidth, 2);

    return a->posX + halfA >= b->posX - halfB && a->posX - halfA <= b->posX + halfB;
}

bool objs_overlap_y_1(FieldObj *enemy, FieldObj *other)
{
    return enemy->posY >= other->posY - other->boxDepth && enemy->posY - enemy->boxDepth <= other->posY;
}

/* Whether two hitboxes overlap in height */
bool objs_overlap_z_1(FieldObj *a, FieldObj *b)
{
    s32 aStart = a->posZ + a->zOffset;
    s32 bStart = b->posZ + b->zOffset;
    s32 aSpan = a->boxHeight;
    s32 bSpan = b->boxHeight;

    return aStart + aSpan >= bStart && aStart <= bStart + bSpan;
}

/* Whether two hitboxes overlap. */
bool objs_overlap(FieldObj *a, FieldObj *b)
{
    bool result = false;

    if (objs_overlap_x_1(a, b) && objs_overlap_y_1(a, b) && objs_overlap_z_1(a, b))
        result = true;
    return result;
}

/* ==========================================================================
 * Starting moves: walk, straight, throw and accelerate
 * ========================================================================== */

/* Starts a move to (x, y), relative to the enemy if `relative`, with `speed` along the way; enemy_move_step_1
 * and its copies run it. */
void enemy_start_move(FieldObj *enemy, s32 x, s32 y, s32 speed, bool relative)
{
    s32 frames;

    /* a relative target counts from where the enemy stands */
    if (relative != 0)
    {
        x += enemy->posX;
        y += enemy->posY;
    }

    enemy->moveStartX = enemy->posX;
    enemy->moveStartY = enemy->posY;
    enemy->moveDestX = x;
    enemy->moveDestY = y;

    x -= enemy->posX;
    y -= enemy->posY;
    x = DIV(x, 16);
    y = DIV(y, 16);
    enemy->ai.moveLength = gSqrt(x * x + y * y) << 4;

    /* the move takes as many frames as its length divided by its speed */
    frames = enemy->moveTime = enemy->ai.moveFrames = DIV(enemy->ai.moveLength, speed);
    if (frames != 0)
    {
        /* each axis covers its part of the way in those frames */
        enemy->speedX = DIV(x << 4, enemy->moveTime);
        enemy->speedY = DIV(y << 4, enemy->moveTime);
    }
    else
    {
        enemy->speedY = 0;
        enemy->speedX = 0;
    }
}

/* Starts a vertical move to the height z, relative to the current one if `relative`. */
void enemy_start_move_z(FieldObj *enemy, s32 z, s32 speed, bool relative)
{
    s32 frames;

    if (relative != 0)
        z += enemy->posZ + enemy->zOffset;

    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    enemy->moveDestZ = z;

    /* distance to go, in 1/16 pixel */
    z -= enemy->moveStartZ;
    z = DIV(z, 16);
    enemy->ai.moveLength = gSqrt(z * z) << 4;

    frames = enemy->moveTime = enemy->ai.moveFrames = DIV(enemy->ai.moveLength, speed);
    if (frames != 0)
        enemy->moveStepZ = DIV(z << 4, enemy->moveTime);
    else
        enemy->moveStepZ = 0;
}

/* Starts a straight move through the air to (x, y, z), relative to the enemy if `relative`. */
void enemy_start_move_xyz(FieldObj *enemy, s32 x, s32 y, s32 z, s32 speed, bool relative)
{
    s32 frames;

    if (relative != 0)
    {
        x += enemy->posX;
        y += enemy->posY;
        z += enemy->posZ + enemy->zOffset;
    }

    enemy->moveStartX = enemy->posX;
    enemy->moveStartY = enemy->posY;
    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    enemy->moveDestX = x;
    enemy->moveDestY = y;
    enemy->moveDestZ = z;

    /* distance to go, in 1/16 pixel */
    x -= enemy->posX;
    y -= enemy->posY;
    z -= enemy->posZ + enemy->zOffset;
    x = DIV(x, 16);
    y = DIV(y, 16);
    z = DIV(z, 16);
    enemy->ai.moveLength = gSqrt(x * x + y * y + z * z) << 4;

    frames = enemy->moveTime = enemy->ai.moveFrames = DIV(enemy->ai.moveLength, speed);
    if (frames != 0)
    {
        enemy->speedX = DIV(x << 4, enemy->moveTime);
        enemy->speedY = DIV(y << 4, enemy->moveTime);
        enemy->moveStepZ = DIV(z << 4, enemy->moveTime);
    }
    else
    {
        enemy->moveStepZ = 0;
        enemy->speedY = 0;
        enemy->speedX = 0;
    }
}

/* Starts a move to (x, y), relative to the enemy if `relative`, that takes `frames` frames. */
void enemy_start_timed_move(FieldObj *enemy, s32 x, s32 y, u16 frames, bool relative)
{
    if (relative != 0)
    {
        x += enemy->posX;
        y += enemy->posY;
    }

    enemy->moveTime = frames;
    enemy->moveStartX = enemy->posX;
    enemy->moveStartY = enemy->posY;
    enemy->moveDestX = x;
    enemy->moveDestY = y;

    /* distance left to go, split evenly over the frames */
    x -= enemy->posX;
    y -= enemy->posY;
    enemy->speedX = DIV(x, frames);
    enemy->speedY = DIV(y, frames);
}

/* ==========================================================================
 * Wandering within the home: straight and diagonal moves
 * ========================================================================== */

/* Starts a move of `dist` pixels to one of the sides where it stays inside the enemy's home. Returns which
 * (enum StraightWay), -1 if there is none. */
s8 enemy_wander_straight(FieldObj *enemy, u16 dist, s32 speed)
{
    s16 *edge = enemy->ai.tables[AI_SENSOR];
    s32 x = enemy->posX;
    s32 y = enemy->posY;
    s32 step = dist * ONE_PIXEL;
    s8 dir = 0;
    s8 dirs[4];
    s32 left = x - step;

    /* the four sides in turn: a side is open if the move stays in the home */
    if (left > *edge++ * ONE_CELL)
        dirs[dir++] = GO_LEFT;

    s32 up = y - step;
    if (up > *edge++ * ONE_CELL)
        dirs[dir++] = GO_UP;

    s32 right = x + step;
    if (right < *edge++ * ONE_CELL)
        dirs[dir++] = GO_RIGHT;

    s32 down = y + step;
    if (down < *edge * ONE_CELL)
        dirs[dir++] = GO_DOWN;

    /* no side fits: nothing is moved */
    if (dir == 0)
        return -1;

    /* one of the open sides, by chance */
    const s8 way = dirs[rand_below(dir, mt19937_next())];
    dir = way;

    /* the speed per frame: the distance divided by the frames the move takes */
    enemy->moveStartX = enemy->posX;
    enemy->moveStartY = enemy->posY;

    switch (dir)
    {
    case GO_LEFT:
        enemy->moveDestX = left;
        enemy->moveDestY = 0;
        enemy->speedX = enemy->moveDestX - enemy->moveStartX;
        enemy->speedX /= DIV(step, speed);
        enemy->speedY = 0;
        break;

    case GO_UP:
        enemy->moveDestX = 0;
        enemy->moveDestY = up;
        enemy->speedX = 0;
        enemy->speedY = enemy->moveDestY - enemy->moveStartY;
        enemy->speedY /= DIV(step, speed);
        break;

    case GO_RIGHT:
        enemy->moveDestX = right;
        enemy->moveDestY = 0;
        enemy->speedX = enemy->moveDestX - enemy->moveStartX;
        enemy->speedX /= DIV(step, speed);
        enemy->speedY = 0;
        break;

    case GO_DOWN:
        enemy->moveDestX = 0;
        enemy->moveDestY = down;
        enemy->speedX = 0;
        enemy->speedY = enemy->moveDestY - enemy->moveStartY;
        enemy->speedY /= DIV(step, speed);
        break;
    }

    /* the heading the sprite turns to, from the speed */
    enemy->heading = (enemy->speedX | enemy->speedY) != 0
                         ? (vector_angle(enemy->speedX, enemy->speedY) + 16) >> 8
                         : NO_HEADING;
    enemy->moveTime = DIV(step, speed);
    return dir;
}

/* The same for the four diagonals (enum DiagonalWay). */
s8 enemy_wander_diagonal(FieldObj *enemy, u16 dist, s32 speed)
{
    s16 *edge = enemy->ai.tables[AI_SENSOR];
    s32 x = enemy->posX;
    s32 y = enemy->posY;
    s32 reach = dist * ONE_PIXEL;
    s32 left = *edge++ * ONE_CELL;
    s32 top = *edge++ * ONE_CELL;
    s32 right = *edge++ * ONE_CELL;
    s32 bottom = *edge * ONE_CELL;
    s8 dir = 0;
    s8 dirs[4];

    /* the left diagonals, if the move stays in the home */
    if (x - reach > left)
    {
        if (y - reach > top)
            dirs[dir++] = GO_UP_LEFT;
        if (y + reach < bottom)
            dirs[dir++] = GO_DOWN_LEFT;
    }

    /* the right diagonals, the same way */
    if (x + reach < right)
    {
        if (y - reach > top)
            dirs[dir++] = GO_UP_RIGHT;
        if (y + reach < bottom)
            dirs[dir++] = GO_DOWN_RIGHT;
    }

    /* no diagonal fits: nothing moves */
    if (dir == 0)
        return -1;

    /* one of the open diagonals, by chance */
    dir = dirs[rand_below(dir, mt19937_next())];
    enemy->moveStartX = enemy->posX;
    enemy->moveStartY = enemy->posY;

    switch (dir)
    {
    case GO_UP_LEFT:
        enemy->moveDestX = x - reach;
        enemy->moveDestY = y - reach;
        break;

    case GO_DOWN_LEFT:
        enemy->moveDestX = x - reach;
        enemy->moveDestY = y + reach;
        break;

    case GO_UP_RIGHT:
        enemy->moveDestX = x + reach;
        enemy->moveDestY = y - reach;
        break;

    case GO_DOWN_RIGHT:
        enemy->moveDestX = x + reach;
        enemy->moveDestY = y + reach;
        break;
    }

    /* the speed per axis: the distance divided by the frames */
    enemy->speedX = enemy->moveDestX - enemy->posX;
    enemy->speedX /= DIV(reach, speed);
    enemy->speedY = enemy->moveDestY - enemy->posY;
    enemy->speedY /= DIV(reach, speed);
    enemy->heading = (enemy->speedX | enemy->speedY) != 0
                         ? (vector_angle(enemy->speedX, enemy->speedY) + 16) >> 8
                         : NO_HEADING;
    enemy->moveTime = DIV(reach, speed);

    return dir;
}

/* Starts a move of `dist` pixels along one axis towards `other`, with a chance per axis (enemy_dirs_to); if
 * none comes up the enemy goes to a random side. Returns -1 if there is no room. The
 * other results are of no use: the two ways number the sides differently. */
s8 enemy_wander_to(Room *room, FieldObj *enemy, FieldObj *other, u16 dist, u16 speed, s8 chanceX, s8 chanceY,
                   u16 boxFlags, u16 boxIndex)
{
    /* the sides that lead towards the other one, by chance */
    u8 dir = enemy_dirs_to(enemy, other, dist, chanceX, chanceY, boxFlags, boxIndex);

    /* a side leads there: the move goes along it */
    if (dir != WANDER_NOWHERE)
    {
        dist *= ONE_PIXEL;

        if (dir & (WANDER_RIGHT | WANDER_LEFT))
        {
            if (dir & (WANDER_UP | WANDER_DOWN))
            {
                /* both axes are open: a coin toss picks one */
                if (rand_below(100, mt19937_next()) & 1)
                {
                    if (dir & WANDER_RIGHT)
                    {
                        enemy_start_move(enemy, dist, 0, speed, MOVE_RELATIVE);
                        dir = 2;
                    }
                    else
                    {
                        enemy_start_move(enemy, -dist, 0, speed, MOVE_RELATIVE);
                        dir = 0;
                    }
                }
                else if (dir & WANDER_DOWN)
                {
                    enemy_start_move(enemy, 0, dist, speed, MOVE_RELATIVE);
                    dir = 1;
                }
                else
                {
                    enemy_start_move(enemy, 0, -dist, speed, MOVE_RELATIVE);
                    dir = 3;
                }
            }
            else if (dir & WANDER_RIGHT)
            {
                enemy_start_move(enemy, dist, 0, speed, MOVE_RELATIVE);
                dir = 2;
            }
            else
            {
                enemy_start_move(enemy, -dist, 0, speed, MOVE_RELATIVE);
                dir = 0;
            }
        }
        else if (dir & (WANDER_UP | WANDER_DOWN))
        {
            if (dir & WANDER_DOWN)
            {
                enemy_start_move(enemy, 0, dist, speed, MOVE_RELATIVE);
                dir = 1;
            }
            else
            {
                enemy_start_move(enemy, 0, -dist, speed, MOVE_RELATIVE);
                dir = 3;
            }
        }

        /* the heading and the way it faces, from the speed */
        enemy->heading = (enemy->speedX | enemy->speedY) != 0
                             ? (vector_angle(enemy->speedX, enemy->speedY) + 16) >> 8
                             : NO_HEADING;
        enemy->dir = (enemy->speedX | enemy->speedY) != 0
                         ? ((vector_angle(enemy->speedX, enemy->speedY) + 0x1000) >> 13) & 7
                         : -1;
        return dir;
    }

    /* no side leads to the other one: a move to a random side */
    dir = enemy_wander_straight(enemy, dist, speed);
    enemy->heading = (enemy->speedX | enemy->speedY) != 0
                         ? (vector_angle(enemy->speedX, enemy->speedY) + 16) >> 8
                         : NO_HEADING;
    enemy->dir = (enemy->speedX | enemy->speedY) != 0
                     ? ((vector_angle(enemy->speedX, enemy->speedY) + 0x1000) >> 13) & 7
                     : -1;
    return dir;
}

/* The same for the four diagonals. The diagonal towards `other` is never taken: the test for it can not be
 * true. */
s8 enemy_wander_to_diagonal(Room *room, FieldObj *enemy, FieldObj *other, u16 dist, u16 speed, s8 chanceX,
                            s8 chanceY, u16 boxFlags, u16 boxIndex)
{
    s32 isDiagonal = 1;
    u8 dir = enemy_dirs_to(enemy, other, dist, chanceX, chanceY, boxFlags, boxIndex);

    if (dir == WANDER_NOWHERE || (dir != WANDER_RIGHT && dir != WANDER_LEFT))
        isDiagonal = 0;
    else if (dir != WANDER_UP && dir != WANDER_DOWN)
        isDiagonal = 0;

    if (isDiagonal != 0)
    {
        if (dir & WANDER_RIGHT)
        {
            if (dir & WANDER_UP)
            {
                enemy_start_move(enemy, dist, -dist, speed, MOVE_RELATIVE);
                dir = 0;
            }
            else if (dir & WANDER_DOWN)
            {
                enemy_start_move(enemy, dist, dist, speed, MOVE_RELATIVE);
                dir = 1;
            }
        }
        else if (dir & WANDER_LEFT)
        {
            if (dir & WANDER_UP)
            {
                enemy_start_move(enemy, -dist, -dist, speed, MOVE_RELATIVE);
                dir = 3;
            }
            else if (dir & WANDER_DOWN)
            {
                enemy_start_move(enemy, -dist, dist, speed, MOVE_RELATIVE);
                dir = 2;
            }
        }
    }
    else
    {
        /* no diagonal towards the other one: a random diagonal */
        dir = enemy_wander_diagonal(enemy, dist, speed);
    }

    /* the heading and the way it faces */
    enemy->heading = (enemy->speedX | enemy->speedY) != 0
                         ? (vector_angle(enemy->speedX, enemy->speedY) + 16) >> 8
                         : NO_HEADING;
    enemy->dir = (enemy->speedX | enemy->speedY) != 0
                     ? ((vector_angle(enemy->speedX, enemy->speedY) + 0x1000) >> 13) & 7
                     : -1;
    return dir;
}

/* One frame of a leap (enemy_start_leap_z): up while the speed lasts, then down again to moveStartOffset.
 * Returns 0 when it is over. */
bool enemy_leap_z_step(FieldObj *enemy)
{
    s32 rise = DIV(enemy->moveDestZ - enemy->moveStartZ, 4);

    if (rise != 0)
    {
        s32 dist = gSqrt(rise * rise);

        enemy->zOffset += DIV(rise * enemy->moveStepZ, dist);
    }

    /* gravity takes a bit of the speed every frame */
    enemy->moveStepZ -= abs(enemy->gravity);

    /* the leap is over when the speed has run out and the height is back at the start */
    if (enemy->gravity > 0)
    {
        if (enemy->moveStepZ > 0)
            return true;
        if (enemy->zOffset > enemy->moveStartOffset)
            return true;

        enemy->zOffset = enemy->moveStartOffset;
        return false;
    }
    else
    {
        if (enemy->moveStepZ > 0)
            return true;
        if (enemy->zOffset < enemy->moveStartOffset)
            return true;

        enemy->zOffset = enemy->moveStartOffset;
        return false;
    }
}

/* ==========================================================================
 * The sides that lead towards a bro
 * ========================================================================== */

/* The directions (enum WanderDirs) that lead towards `other` by `margin` pixels and stay inside the box.
 * Each axis comes up only with its chance in percent. */
static u8 enemy_dirs_to(FieldObj *enemy, FieldObj *other, u16 margin, s8 chanceX, s8 chanceY, u16 boxFlags,
                        u16 boxIndex)
{
    s16 box[BOX_SIZE];
    u16 dirs;
    const void *params = enemy->ai.tables[AI_PARAMS];
    const void *sensor = enemy->ai.tables[AI_SENSOR];
    s32 x = enemy->posX;
    s32 y = enemy->posY;
    s32 step = margin * ONE_PIXEL;
    s8 roll = rand_below(100, mt19937_next());

    /* the box the enemy may move in, in pixels */
    enemy_load_box(box, enemy, boxFlags, boxIndex);
    s32 left = box[BOX_LEFT] * ONE_PIXEL;
    s32 right = box[BOX_RIGHT] * ONE_PIXEL;
    s32 top = box[BOX_TOP] * ONE_PIXEL;
    s32 bottom = box[BOX_BOTTOM] * ONE_PIXEL;
    dirs = 0;

    /* one roll for each axis: the x axis is taken with chanceX percent */
    if (roll < chanceX)
    {
        /* the bro is to the left: a step left, if there is room */
        if (enemy->posX >= other->posX)
        {
            if (enemy->posX - step >= left)
                dirs = WANDER_LEFT;
        }
        else if (enemy->posX + step <= right)
        {
            dirs = WANDER_RIGHT;
        }
    }

    /* the same for the y axis */
    if (roll < chanceY)
    {
        if (enemy->posY >= other->posY)
        {
            if (enemy->posY - step >= top)
                dirs |= WANDER_UP;
        }
        else if (enemy->posY + step <= bottom)
        {
            dirs |= WANDER_DOWN;
        }
    }

    /* nothing open: no direction */
    if (dirs == 0)
        return WANDER_NOWHERE;

    return dirs;
}

/* ==========================================================================
 * Random wanders, leaps and the waiting steps
 * ========================================================================== */

/* Starts a wandering move with a random speed and length through `start_move`. */
static void enemy_start_random_wander(FieldObj *enemy, s8 (*start_move)(FieldObj *, u16, s32))
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    s16 dist = *(wander->length + rand_below(2, mt19937_next()));
    s16 speed = *(wander->speed + rand_below(4, mt19937_next()));

    start_move(enemy, dist, speed);
    enemy->sprite->animSpeed = *(wander->animSpeed + rand_below(4, mt19937_next()));
    enemy->set_dir_anim(gFrameAttrTable[enemy->dirMode * 16 + enemy->dir + 8], 0);
    enemy->state = OBJ_STATE_TURN_WALK;
}

bool enemy_move_step_6(FieldObj *enemy)
{
    if (enemy->moveTime == 0)
        return false;

    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;
    enemy->moveTime--;
    return enemy->moveTime != 0;
}

/* Starts a vertical move to `target` that takes `frames` frames. */
void enemy_start_timed_move_z(FieldObj *enemy, s32 target, u16 frames, u8 relative)
{
    if (relative != 0)
        target += enemy->posZ + enemy->zOffset;

    enemy->moveTime = frames;
    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    enemy->moveDestZ = target;
    target -= enemy->moveStartZ;
    enemy->moveStepZ = DIV(target, frames);
}

bool enemy_move_step_z_2(FieldObj *enemy)
{
    if (enemy->moveTime == 0)
        return false;

    enemy->zOffset += enemy->moveStepZ;
    enemy->moveTime--;
    return enemy->moveTime != 0;
}

bool enemy_move_step_5(FieldObj *enemy)
{
    if (enemy->moveTime == 0)
        return false;

    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;
    enemy->moveTime--;
    return enemy->moveTime != 0;
}

/* The same for a vertical move (enemy_start_move_z). */
bool enemy_move_step_z_1(FieldObj *enemy)
{
    if (enemy->moveTime == 0)
        return false;

    enemy->zOffset += enemy->moveStepZ;
    enemy->moveTime--;
    return enemy->moveTime != 0;
}

/* The same for a move through the air (enemy_start_move_xyz). */
bool enemy_move_step_xyz(FieldObj *enemy)
{
    if (enemy->moveTime == 0)
        return false;

    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;
    enemy->zOffset += enemy->moveStepZ;
    enemy->moveTime--;
    return enemy->moveTime != 0;
}

u8 enemy_move_step_4(FieldObj *enemy)
{
    return enemy_advance_move(enemy);
}

u8 enemy_move_step_3(FieldObj *enemy)
{
    return enemy_advance_move(enemy);
}

u8 enemy_move_step_2(FieldObj *enemy)
{
    return enemy_advance_move(enemy);
}

u32 enemy_move_step_1(FieldObj *enemy)
{
    return enemy_advance_move(enemy);
}

void enemy_set_fall(FieldObj *enemy, s32 speed, s32 gravity)
{
    enemy->speedZ = speed;
    enemy->gravity = gravity;
}

/* Unused: one frame of a free fall; returns whether the enemy is still in the air. */
u32 enemy_fall_step_z(FieldObj *enemy)
{
    u32 moving;

    enemy->zOffset += enemy->speedZ;

    if (enemy->zOffset > 0)
    {
        enemy->speedZ -= enemy->gravity;
        moving = 1;
    }
    else
    {
        moving = 0;
    }

    return moving;
}

/* Starts a leap up to `target`, relative to the enemy if `relative`. It falls back to endOffset. */
void enemy_start_leap_z(FieldObj *enemy, s32 target, u16 speed, u8 relative, s32 endOffset)
{
    if (relative != 0)
        target += enemy->posZ + enemy->zOffset;

    enemy->moveDestZ = target;
    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    enemy->moveStartOffset = endOffset;
    enemy->ai.moveLength = enemy->moveDestZ - enemy->moveStartZ;
    enemy->moveStepZ = speed;

    s32 divisor = speed + 2 * enemy->ai.moveLength;
    enemy->gravity = -DIV(-speed * speed + divisor / 2, divisor);
    if (enemy->gravity == 0)
        enemy->gravity = 1;
}

/* Runs the current step. */
void enemy_run(Room *room, Enemy *enemy)
{
    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
}

/* Starts a wandering move without looking for a bro, e.g. after the way home. */
void enemy_start_stroll(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy_start_random_wander(enemy, enemy_wander_straight);
    steps->now = enemy_stroll;
}

/* Unused: the same as enemy_start_stroll for a diagonal move. */
void enemy_start_stroll_diagonal(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy_start_random_wander(enemy, enemy_wander_diagonal);
    steps->now = enemy_stroll;
}

/* Unused: starts a wandering move that watches the enemy's home. */
void enemy_start_watch_home(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy_start_random_wander(enemy, enemy_wander_straight);
    steps->now = enemy_watch_home;
}

/* Unused: the same as enemy_start_watch_home for diagonal moves. */
void enemy_start_watch_home_diagonal(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy_start_random_wander(enemy, enemy_wander_diagonal);
    steps->now = enemy_watch_home;
}

/* Unused: starts a wandering move that watches the enemy's reach. */
void enemy_start_watch_reach(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy_start_random_wander(enemy, enemy_wander_straight);
    steps->now = enemy_watch_reach;
}

/* Unused: starts a wandering move that turns into a rush at a bro in reach. */
void enemy_start_wander_rush(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy_start_random_wander(enemy, enemy_wander_straight);
    steps->now = enemy_wander_rush;
}

/* Turns to the active bro and starts a move to them; its place is kept as the home to come back to. */
void enemy_start_rush(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObj *bro = room->front;

    enemy->heading = ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                         ? (vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 16) >> 8
                         : NO_HEADING;
    enemy_start_move(enemy, bro->posX, bro->posY, enemy->moveSpeed, MOVE_ABSOLUTE);

    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    enemy->state = OBJ_STATE_TURN_WALK;
    steps->now = enemy_rush;
}

/* Waits ai.waitTimer frames, then goes on with ai.steps.afterWait. */
void enemy_wait(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;

    if (--ai->waitTimer == 0)
    {
        ai->ready = 1;
        ai->busy = 0;
        steps->now = ai->steps.afterWait;
    }
}

/* Waits ai.waitTimer frames, then runs ai.steps.afterWait at once. */
void enemy_wait_then_run(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (--enemy->ai.waitTimer == 0)
    {
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;
        steps->now = enemy->ai.steps.afterWait;
        steps->now(room, enemy, steps);
    }
}

/* ==========================================================================
 * Distance between objects, and boxes around them
 * ========================================================================== */

/* Distance between two objects in the XY plane (ignores height). */
s32 enemy_distance_xy(FieldObj *from, FieldObj *to)
{
    s32 dx = from->posX - to->posX;
    s32 dy = from->posY - to->posY;

    return gSqrt(dx * dx + dy * dy);
}

/* Straight-line distance between two objects in 3D. Height is z plus dz for both. */
s32 enemy_distance_xyz(FieldObj *from, FieldObj *to)
{
    s32 dx = from->posX - to->posX;
    s32 dy = from->posY - to->posY;
    s32 dz = (from->posZ + from->zOffset) - (to->posZ + to->zOffset);

    return gSqrt(dx * dx + dy * dy + dz * dz);
}

/* Whether `point` lies in the box around `center`, edges included; the box says in pixels how far it reaches
 * to each side. */
bool box_around_contains(Box6 *box, FieldObj *center, FieldObj *point)
{
    s32 x = DIV(center->posX, ONE_PIXEL);
    s32 y = DIV(center->posY, ONE_PIXEL);
    s32 z = DIV(center->posZ, ONE_PIXEL);
    s32 pointX = DIV(point->posX, ONE_PIXEL);
    s32 pointY = DIV(point->posY, ONE_PIXEL);
    s32 pointZ = DIV(point->posZ, ONE_PIXEL);

    if (x - box->left > pointX)
        return false;
    if (box->right + x < pointX)
        return false;

    if (y - box->bottom > pointY)
        return false;
    if (y + box->top < pointY)
        return false;

    if (z - box->zBottom > pointZ)
        return false;
    if (box->zTop + z < pointZ)
        return false;

    return true;
}
