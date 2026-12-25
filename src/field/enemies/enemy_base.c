/* What the enemies on the map have in common: their boxes and what is in them, moves, wandering, distances,
 * and small vector helpers. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/enemy_modes.h"
#include "field/obj_state.h"
#include "field/room_sprites.h"
#include "math/motion.h"
#include "math/mt19937.h"
#include "script/conditions.h"
#include "struct/box.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sensor.h"
#include "struct/sprite.h"
#include "struct/stack_arg.h"
#include "struct/vec.h"
#include "system/ram_routines.h"

/* ==========================================================================
 * Boxes and who is in them
 * ========================================================================== */

/* As enemy_load_wander, for the enemies whose moves are counted in frames: their groups 1, 4, 5 and 6 have
 * another layout. */
void enemy_load_wander_raw(struct FieldObj *enemy)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s8 *cursor;
    u16 *src = enemy->ai.rec;
    s16 groups = *src++;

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

    if (groups & WANDER_LENGTH)
    {
        cursor = (s8 *)src;
        wander->length[0] = *cursor++;
        wander->length[1] = *cursor++;
    }

    if (groups & WANDER_CHANCE)
    {
        /* *&: the place is worked out before the value */
        *&wander->stepXChance = cursor[0];
        *&wander->stepYChance = cursor[1];
    }

    if (groups & WANDER_SPIKED)
        enemy->u.enemy.spiked = (u16)groups >> 12;
}

/* The loaders of boxes for one type of their edges. `inSensor` picks the pointer behind ai.rec. */
#define BOX_EDGES(type)                     \
    u32 offset = inSensor * sizeof(void *); \
    u8 *tables = (u8 *)&enemy->ai.rec;      \
    type *edge = (type *)(*(u8 **)(tables + offset) + index)

#define LOAD_BOX(box, type)                       \
    {                                             \
        BOX_EDGES(type);                          \
        (box)[BOX_LEFT] = CELL_PIXELS(*edge++);   \
        (box)[BOX_TOP] = CELL_PIXELS(*edge++);    \
        (box)[BOX_RIGHT] = CELL_PIXELS(edge[0]);  \
        (box)[BOX_BOTTOM] = CELL_PIXELS(edge[1]); \
    }

#define LOAD_BOX_MIRRORED(box, type)              \
    {                                             \
        BOX_EDGES(type);                          \
        (box)[BOX_LEFT] = CELL_PIXELS(-*edge++);  \
        (box)[BOX_TOP] = CELL_PIXELS(-*edge++);   \
        (box)[BOX_RIGHT] = CELL_PIXELS(edge[0]);  \
        (box)[BOX_BOTTOM] = CELL_PIXELS(edge[1]); \
    }

#define LOAD_BOX_ORIENTED(box, type)              \
    {                                             \
        BOX_EDGES(type);                          \
        (box)[BOX_LEFT] = CELL_PIXELS(*edge++);   \
        (box)[BOX_BEHIND] = CELL_PIXELS(*edge++); \
        (box)[BOX_BELOW] = CELL_PIXELS(*edge++);  \
        (box)[BOX_RIGHT] = CELL_PIXELS(*edge++);  \
        (box)[BOX_AHEAD] = CELL_PIXELS(edge[0]);  \
        (box)[BOX_ABOVE] = CELL_PIXELS(edge[1]);  \
    }

/* Loads four edges, in tiles of the map, as a pixel box for obj_is_in_area. flags (BOX_*) say where they are
 * and their type, `index` is their offset there. */
void enemy_load_box(s16 *box, struct FieldObj *enemy, u16 flags, u16 index)
{
    u32 inSensor = !(flags & BOX_IN_PARAMS);

    if (flags & BOX_U8)
        LOAD_BOX(box, u8)
    else if (flags & BOX_U16)
        LOAD_BOX(box, u16)
    else if (flags & BOX_S8)
        LOAD_BOX(box, s8)
    else if (flags & BOX_S16)
        LOAD_BOX(box, s16)
}

/* As enemy_load_box, for a box that is given as the distances to each side. */
void enemy_load_box_mirrored(s16 *box, struct FieldObj *enemy, u16 flags, u16 index)
{
    u32 inSensor = !(flags & BOX_IN_PARAMS);

    if (flags & BOX_S8)
        LOAD_BOX_MIRRORED(box, s8)
    else if (flags & BOX_S16)
        LOAD_BOX_MIRRORED(box, s16)
}

/* Loads an EnemyBox as pixels for obj_sees. flags (BOX_*) say where it is and the type of its
 * edges, `index` is their offset there. */
void enemy_load_box_oriented(s16 *box, struct FieldObj *enemy, u16 flags, u16 index)
{
    u32 inSensor = !(flags & BOX_IN_PARAMS);

    if (flags & BOX_U8)
        LOAD_BOX_ORIENTED(box, u8)
    else if (flags & BOX_U16)
        LOAD_BOX_ORIENTED(box, u16)
    else if (flags & BOX_S8)
        LOAD_BOX_ORIENTED(box, s8)
    else if (flags & BOX_S16)
        LOAD_BOX_ORIENTED(box, s16)
}

struct Box6
{
    s16 left;
    s16 right;
    s16 top;
    s16 bottom;
    s16 zTop;
    s16 zBottom;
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

/* Whether two hitboxes overlap on one axis: x and y are at the middle of the hitbox's front edge. */
static inline bool objs_overlap_x(struct FieldObj *a, struct FieldObj *b)
{
    u16 halfA = DIV(a->boxWidth, 2);
    u16 halfB = DIV(b->boxWidth, 2);
    bool hit = false;

    if (a->posX + halfA >= b->posX - halfB && a->posX - halfA <= b->posX + halfB)
        hit = true;
    return hit;
}

static inline bool objs_overlap_y(struct FieldObj *a, struct FieldObj *b)
{
    bool hit = false;

    if (a->posY >= b->posY - b->boxDepth && a->posY - a->boxDepth <= b->posY)
        hit = true;
    return hit;
}

static inline bool objs_overlap_z(struct FieldObj *a, struct FieldObj *b)
{
    s32 za = OBJ_Z(a);
    s32 zb = OBJ_Z(b);
    u16 ha = a->boxHeight;
    u16 hb = b->boxHeight;
    bool hit = false;

    if (za + ha >= zb && za <= zb + hb)
        hit = true;
    return hit;
}

/* Which of the bros stand in the enemy's home, grown by margin pixels (enum ZoneHit). */
s8 enemy_bros_in_home(struct Room *room, struct FieldObj *enemy, s32 margin)
{
    s16 *edge = enemy->ai.sensor;
    s16 box[BOX_SIZE];
    s8 found = ZONE_HIT_NONE;

    box[BOX_LEFT] = CELL_PIXELS(*edge++) - margin;
    box[BOX_TOP] = CELL_PIXELS(*edge++) - margin;
    box[BOX_RIGHT] = CELL_PIXELS(*edge++) + margin;
    box[BOX_BOTTOM] = CELL_PIXELS(*edge) + margin;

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
s8 enemy_bros_in_reach(struct Room *room, struct FieldObj *enemy, u32 margin)
{
    s16 box[BOX_SIZE];
    s8 inHome = enemy_bros_in_home(room, enemy, margin);
    s8 found;

    if (inHome == ZONE_HIT_NONE)
        return ZONE_HIT_NONE;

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
    enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_S16, OFFSET_OF(struct BooSensor, reach));
    box[BOX_LEFT] = -box[BOX_LEFT];
    box[BOX_TOP] = -box[BOX_TOP];
    if (obj_reaches(box, enemy, room->entries[0], 0, 0))
        found = ZONE_HIT_MARIO;

    if (obj_reaches(box, enemy, room->entries[1], 0, 0))
    {
        if (found == ZONE_HIT_MARIO)
            found = ZONE_HIT_BOTH;
        else
            found = ZONE_HIT_LUIGI;
    }

    return found;
}

/* Whether the enemy's box (see enemy_load_box_oriented) touches the bros that `kind` asks for (enum
 * BoxHitKind). */
bool enemy_box_hits_bros(struct Room *room, struct FieldObj *enemy, u16 boxFlags, u16 boxIndex, u16 kind)
{
    s16 box[BOX_SIZE];

    if (kind == BOX_HIT_NONE)
        return false;

    enemy_load_box_oriented(box, enemy, boxFlags, boxIndex);

    switch (kind)
    {
    case BOX_HIT_FRONT:
        if (TOUCHES_BOX(box, enemy, room->front))
            return true;
        return false;

    case BOX_HIT_BACK:
        if (TOUCHES_BOX(box, enemy, room->back))
            return true;
        return false;

    case BOX_HIT_EITHER:
        if (TOUCHES_BOX(box, enemy, room->front))
            return true;
        if (TOUCHES_BOX(box, enemy, room->back))
            return true;
        return false;

    case BOX_HIT_BOTH:
        if (!TOUCHES_BOX(box, enemy, room->front))
            return false;
        if (TOUCHES_BOX(box, enemy, room->back))
            return true;
        return false;
    }

    return true;
}

/* Whether the enemy's hitbox at (x, y, z) runs into a blocking tile: looks at the point itself, then at the
 * four corners. */
u8 enemy_body_blocked(struct Room *room, struct FieldObj *enemy, s32 x, s32 y, s32 z, u8 dir, u16 *hitFlags)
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

/* Whether two hitboxes overlap. */
bool objs_overlap(struct FieldObj *a, struct FieldObj *b)
{
    bool result = false;

    if (objs_overlap_x(a, b) && objs_overlap_y(a, b) && objs_overlap_z(a, b))
        result = true;
    return result;
}

/* ==========================================================================
 * Moves and wandering
 * ========================================================================== */

static inline void set_target_xy(struct FieldObj *enemy, s32 x, s32 y)
{
    enemy->moveDestX = x;
    enemy->moveDestY = y;
}

/* Starts a move to (x, y), relative to the enemy if `relative`, with `speed` along the way; enemy_move_step_1
 * and its copies run it. */
void enemy_start_move(struct FieldObj *enemy, s32 x, s32 y, s32 speed, BoolSlotArg relative)
{
    s32 frames;

    if (relative.value != 0)
    {
        x += enemy->posX;
        y += enemy->posY;
    }

    enemy->moveStartX = enemy->posX;
    enemy->moveStartY = enemy->posY;

    set_target_xy(enemy, x, y);
    x -= enemy->posX;
    y -= enemy->posY;
    x = DIV(x, 16);
    y = DIV(y, 16);
    enemy->ai.moveLength = USQRT(x * x + y * y) << 4;
    frames = DIV(enemy->ai.moveLength, speed);
    enemy->ai.moveFrames = frames;
    enemy->moveTime = frames;

    if ((u16)frames != 0)
    {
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
void enemy_start_move_z(struct FieldObj *enemy, s32 z, s32 speed, BoolArg relative)
{
    s32 frames;

    if (relative.value != 0)
        z += OBJ_Z(enemy);

    enemy->moveStartZ = OBJ_Z(enemy);
    enemy->moveDestZ = z;

    /* distance to go, in 1/16 pixel */
    z -= enemy->moveStartZ;
    z = DIV(z, 16);
    enemy->ai.moveLength = USQRT(z * z) << 4;
    frames = DIV(enemy->ai.moveLength, speed);
    enemy->ai.moveFrames = frames;
    enemy->moveTime = frames;

    if ((u16)frames != 0)
        enemy->moveStepZ = DIV(z << 4, enemy->moveTime);
    else
        enemy->moveStepZ = 0;
}

/* Starts a straight move through the air to (x, y, z), relative to the enemy if `relative`. */
void enemy_start_move_xyz(struct FieldObj *enemy, s32 x, s32 y, s32 z, s32 speed, BoolArg relative)
{
    s32 frames;

    if (relative.value != 0)
    {
        x += enemy->posX;
        y += enemy->posY;
        z += OBJ_Z(enemy);
    }

    enemy->moveStartX = enemy->posX;
    enemy->moveStartY = enemy->posY;
    enemy->moveStartZ = OBJ_Z(enemy);
    enemy->moveDestX = x;
    enemy->moveDestY = y;
    enemy->moveDestZ = z;

    /* distance to go, in 1/16 pixel */
    x -= enemy->posX;
    y -= enemy->posY;
    z -= OBJ_Z(enemy);
    x = DIV(x, 16);
    y = DIV(y, 16);
    z = DIV(z, 16);
    enemy->ai.moveLength = USQRT(x * x + y * y + z * z) << 4;
    frames = DIV(enemy->ai.moveLength, speed);
    enemy->ai.moveFrames = frames;
    enemy->moveTime = frames;

    if ((u16)frames != 0)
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

/* Starts a move of `dist` pixels to one of the sides where it stays inside the enemy's home. Returns which
 * (enum StraightWay), -1 if there is none. */
s8 enemy_wander_straight(struct FieldObj *enemy, u16 dist, s32 speed)
{
    s16 *edge = enemy->ai.sensor;
    s32 x = enemy->posX;
    s32 y = enemy->posY;
    s32 step = PIXELS(dist);
    s8 dir = 0;
    s8 dirs[4];
    s32 left;
    s32 up;
    s32 right;
    s32 down;
    s32 (*divide)(s32, s32);

    left = x - step;
    if (left > CELLS(*edge++))
        dirs[dir++] = GO_LEFT;

    up = y - step;
    if (up > CELLS(*edge++))
        dirs[dir++] = GO_UP;

    right = x + step;
    if (right < CELLS(*edge++))
        dirs[dir++] = GO_RIGHT;

    down = y + step;
    if (down < CELLS(*edge))
        dirs[dir++] = GO_DOWN;
    if (dir == 0)
        return -1;

    dir = dirs[RANDOM(dir)];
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

    enemy->heading = speed_heading(&enemy->speedX, &enemy->speedY);
    divide = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);

    /* in a DIV, or without the loop, the address of the routine lands in another register */
    do
    {
        enemy->moveTime = divide(step, speed);
    } while (0);

    return dir;
}

/* The same for the four diagonals (enum DiagonalWay). */
s8 enemy_wander_diagonal(struct FieldObj *enemy, u16 dist, s32 speed)
{
    s16 *edge = enemy->ai.sensor;
    s32 x = enemy->posX;
    s32 y = enemy->posY;
    s32 reach = PIXELS(dist);
    s32 left = CELLS(*edge++);
    s32 top = CELLS(*edge++);
    s32 right = CELLS(*edge++);
    s32 bottom = CELLS(*edge);
    s8 dir = 0;
    s8 dirs[4];

    if (x - reach > left)
    {
        if (y - reach > top)
            dirs[dir++] = GO_UP_LEFT;
        if (y + reach < bottom)
            dirs[dir++] = GO_DOWN_LEFT;
    }

    if (x + reach < right)
    {
        if (y - reach > top)
            dirs[dir++] = GO_UP_RIGHT;
        if (y + reach < bottom)
            dirs[dir++] = GO_DOWN_RIGHT;
    }

    if (dir == 0)
        return -1;

    dir = dirs[RANDOM(dir)];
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

    enemy->speedX = enemy->moveDestX - enemy->posX;
    enemy->speedX /= DIV(reach, speed);
    enemy->speedY = enemy->moveDestY - enemy->posY;
    enemy->speedY /= DIV(reach, speed);
    enemy->heading = speed_heading(&enemy->speedX, &enemy->speedY);
    enemy->moveTime = DIV(reach, speed);

    return dir;
}

/* Starts a move of `dist` pixels along one axis towards `other`, with a chance per axis (enemy_dirs_to); if
 * none comes up the enemy goes to a random side. Returns -1 if there is no room. The
 * other results are of no use: the two ways number the sides differently. */
s8 enemy_wander_to(struct Room *room, struct FieldObj *enemy, struct FieldObj *other, u16 dist, u16 speed,
                   s8 chanceX, s8 chanceY, u16 boxFlags, u16 boxIndex)
{
    u8 dir = enemy_dirs_to(enemy, other, dist, chanceX, chanceY, boxFlags, boxIndex);

    if (dir != WANDER_NOWHERE)
    {
        dist = PIXELS(dist);

        if (dir & (WANDER_RIGHT | WANDER_LEFT))
        {
            if (dir & (WANDER_UP | WANDER_DOWN))
            {
                if (RANDOM(100) & 1)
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

        enemy->heading = speed_heading(&enemy->speedX, &enemy->speedY);
        enemy->dir = speed_dir8(&enemy->speedX, &enemy->speedY);
        return dir;
    }

    dir = enemy_wander_straight(enemy, dist, speed);
    enemy->heading = speed_heading(&enemy->speedX, &enemy->speedY);
    enemy->dir = speed_dir8(&enemy->speedX, &enemy->speedY);
    return dir;
}

/* The same for the four diagonals. The diagonal towards `other` is never taken: the test for it can not be
 * true. */
s8 enemy_wander_to_diagonal(struct Room *room, struct FieldObj *enemy, struct FieldObj *other, u16 dist,
                            u16 speed, s8 chanceX, s8 chanceY, u16 boxFlags, u16 boxIndex)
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
        dir = enemy_wander_diagonal(enemy, dist, speed);
    }

    enemy->heading = speed_heading(&enemy->speedX, &enemy->speedY);
    enemy->dir = speed_dir8(&enemy->speedX, &enemy->speedY);
    return dir;
}

/* One frame of a leap (enemy_start_leap_z): up while the speed lasts, then down again to moveStartOffset.
 * Returns 0 when it is over. */
bool enemy_leap_z_step(struct FieldObj *enemy)
{
    s32 rise = DIV(enemy->moveDestZ - enemy->moveStartZ, 4);

    s32 speed;
    u16 *speedp;

    if (rise != 0)
    {
        s32 dist = USQRT(rise * rise);

        enemy->zOffset += DIV(rise * enemy->moveStepZ, dist);
    }

    speedp = &enemy->moveStepZ;
    speed = enemy->gravity;
    if (speed < 0)
        speed = -speed;
    speed = *speedp - speed;
    *speedp = speed;

    if (enemy->gravity > 0)
    {
        if ((s16)speed > 0)
            return true;
        if (enemy->zOffset > enemy->moveStartOffset)
            return true;

        enemy->zOffset = enemy->moveStartOffset;
        return false;
    }
    else
    {
        if ((s16)speed > 0)
            return true;
        if (enemy->zOffset < enemy->moveStartOffset)
            return true;

        enemy->zOffset = enemy->moveStartOffset;
        return false;
    }
}

/* The directions (enum WanderDirs) that lead towards `other` by `margin` pixels and stay inside the box.
 * Each axis comes up only with its chance in percent. */
u8 enemy_dirs_to(struct FieldObj *enemy, struct FieldObj *other, u16 margin, s8 chanceX, s8 chanceY,
                 u16 boxFlags, u16 boxIndex)
{
    s16 box[BOX_SIZE];
    s32 left;
    s32 right;
    s32 top;
    s32 bottom;
    s32 step;
    u16 dirs;
    s8 roll;

    step = PIXELS(margin);
    roll = RANDOM(100);
    enemy_load_box(box, enemy, boxFlags, boxIndex);
    left = PIXELS(box[BOX_LEFT]);
    right = PIXELS(box[BOX_RIGHT]);
    top = PIXELS(box[BOX_TOP]);
    bottom = PIXELS(box[BOX_BOTTOM]);
    dirs = 0;

    if (roll < chanceX)
    {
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

    if (dirs == 0)
        return WANDER_NOWHERE;
    return dirs;
}

/* Starts a wandering move with a random speed and length through `start_move`. */
void enemy_start_random_wander(struct FieldObj *enemy, s8 (*start_move)(struct FieldObj *, u16, s32))
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s16 dist = RANDOM_OF(wander->length, 2);
    s16 speed = RANDOM_OF(wander->speed, 4);

    start_move(enemy, dist, speed);

    enemy->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy), 0);
    enemy->state = OBJ_STATE_TURN_WALK;
}

/* Whether `point` lies in the box around `center`, edges included; the box says in pixels how far it reaches
 * to each side. */
bool box_around_contains(struct Box6 *box, struct FieldObj *center, struct FieldObj *point)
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

/* Straight-line distance between two objects in 3D. Height is z plus dz for both. */
u32 enemy_distance_xyz(struct FieldObj *from, struct FieldObj *to)
{
    s32 dx = from->posX - to->posX;
    s32 dy = from->posY - to->posY;
    s32 dz = (OBJ_Z(from)) - (OBJ_Z(to));

    return USQRT(dx * dx + dy * dy + dz * dz);
}

/* Distance between two objects in the XY plane (ignores height). */
u32 enemy_distance_xy(struct FieldObj *from, struct FieldObj *to)
{
    s32 dx = from->posX - to->posX;
    s32 dy = from->posY - to->posY;

    return USQRT(dx * dx + dy * dy);
}

/* Waits ai.waitTimer frames, then runs ai.steps.afterWait at once. */
void enemy_wait_then_run(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (--enemy->ai.waitTimer == 0)
    {
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;
        steps->now = enemy->ai.steps.afterWait;
        steps->now(room, enemy, steps);
    }
}

/* Waits ai.waitTimer frames, then goes on with ai.steps.afterWait. */
void enemy_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    if (--ai->waitTimer == 0)
    {
        ai->ready = 1;
        ai->busy = 0;
        steps->now = ai->steps.afterWait;
    }
}

/* Turns to the active bro and starts a move to them; its place is kept as the home to come back to. */
void enemy_start_rush(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *bro = room->front;

    enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
    enemy_start_move(enemy, bro->posX, bro->posY, enemy->moveSpeed, MOVE_ABSOLUTE);
    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    enemy->state = OBJ_STATE_TURN_WALK;
    steps->now = enemy_rush;
}

/* Unused: starts a wandering move that turns into a rush at a bro in reach. */
void enemy_start_wander_rush(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_start_random_wander(enemy, enemy_wander_straight);
    steps->now = enemy_wander_rush;
}

/* Unused: starts a wandering move that watches the enemy's reach. */
void enemy_start_watch_reach(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_start_random_wander(enemy, enemy_wander_straight);
    steps->now = enemy_watch_reach;
}

/* Unused: the same as enemy_start_watch_home for diagonal moves. */
void enemy_start_watch_home_diagonal(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_start_random_wander(enemy, enemy_wander_diagonal);
    steps->now = enemy_watch_home;
}

/* Unused: starts a wandering move that watches the enemy's home. */
void enemy_start_watch_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_start_random_wander(enemy, enemy_wander_straight);
    steps->now = enemy_watch_home;
}

/* Unused: the same as enemy_start_stroll for a diagonal move. */
void enemy_start_stroll_diagonal(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_start_random_wander(enemy, enemy_wander_diagonal);
    steps->now = enemy_stroll;
}

/* Starts a wandering move without looking for a bro, e.g. after the way home. */
void enemy_start_stroll(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_start_random_wander(enemy, enemy_wander_straight);
    steps->now = enemy_stroll;
}

/* Runs the current step. */
void enemy_run(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
}

/* Starts a leap up to `target`, relative to the enemy if `relative`. It falls back to endOffset. */
void enemy_start_leap_z(struct FieldObj *enemy, s32 target, u16 speed, u8 relative, s32 endOffset)
{
    if (relative != 0)
        target += OBJ_Z(enemy);

    enemy->moveDestZ = target;
    enemy->moveStartZ = OBJ_Z(enemy);
    enemy->moveStartOffset = endOffset;
    enemy->ai.moveLength = enemy->moveDestZ - enemy->moveStartZ;
    enemy->moveStepZ = speed;
    enemy->gravity = -stop_accel(speed, enemy->ai.moveLength);
    if (enemy->gravity == 0)
        enemy->gravity = 1;
}

/* Unused: one frame of a free fall; returns whether the enemy is still in the air. */
u32 enemy_fall_step_z(struct FieldObj *enemy)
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

void enemy_set_fall(struct FieldObj *enemy, s32 speed, s32 gravity)
{
    enemy->speedZ = speed;
    enemy->gravity = gravity;
}

/* One frame of a move that is counted in frames (chuck_guy_start_wander). Returns 0 once it is over. */
static inline u32 step_timed_move(struct FieldObj *enemy)
{
    u32 framesLeft;

    if (enemy->moveTime == 0)
        return 0;

    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;
    framesLeft = enemy->moveTime - 1;
    enemy->moveTime = framesLeft;

    return (0u - (u16)framesLeft) >> 31; /* 1 while frames are left */
}

u32 enemy_move_step_1(struct FieldObj *enemy)
{
    return step_timed_move(enemy);
}

u8 enemy_move_step_2(struct FieldObj *enemy)
{
    return step_timed_move(enemy);
}

u8 enemy_move_step_3(struct FieldObj *enemy)
{
    return step_timed_move(enemy);
}

u8 enemy_move_step_4(struct FieldObj *enemy)
{
    return step_timed_move(enemy);
}

/* The same for a move through the air (enemy_start_move_xyz). */
bool enemy_move_step_xyz(struct FieldObj *enemy)
{
    if (enemy->moveTime == 0)
        return false;

    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;
    enemy->zOffset += enemy->moveStepZ;
    enemy->moveTime--;
    return enemy->moveTime != 0;
}

/* The same for a vertical move (enemy_start_move_z). */
bool enemy_move_step_z_1(struct FieldObj *enemy)
{
    if (enemy->moveTime == 0)
        return false;

    enemy->zOffset += enemy->moveStepZ;
    enemy->moveTime--;
    return enemy->moveTime != 0;
}

bool enemy_move_step_5(struct FieldObj *enemy)
{
    if (enemy->moveTime == 0)
        return false;

    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;
    enemy->moveTime--;
    return enemy->moveTime != 0;
}

bool enemy_move_step_z_2(struct FieldObj *enemy)
{
    if (enemy->moveTime == 0)
        return false;

    enemy->zOffset += enemy->moveStepZ;
    enemy->moveTime--;
    return enemy->moveTime != 0;
}

/* Starts a vertical move to `target` that takes `frames` frames. */
void enemy_start_timed_move_z(struct FieldObj *enemy, s32 target, u16 frames, u8 relative)
{
    if (relative != 0)
        target += OBJ_Z(enemy);

    enemy->moveTime = frames;
    enemy->moveStartZ = OBJ_Z(enemy);
    enemy->moveDestZ = target;
    target -= enemy->moveStartZ;
    enemy->moveStepZ = DIV(target, frames);
}

bool enemy_move_step_6(struct FieldObj *enemy)
{
    if (enemy->moveTime == 0)
        return false;

    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;
    enemy->moveTime--;
    return enemy->moveTime != 0;
}

/* Starts a move to (x, y), relative to the enemy if `relative`, that takes `frames` frames. */
void enemy_start_timed_move(struct FieldObj *enemy, s32 x, s32 y, u16 frames, BoolArg relative)
{
    if (relative.value != 0)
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
 * Overlaps, rushing and watching
 * ========================================================================== */

/* Whether two hitboxes overlap in height; as objs_overlap_z. */
bool objs_overlap_z_1(struct FieldObj *a, struct FieldObj *b)
{
    s32 aStart = OBJ_Z(a);
    s32 bStart = OBJ_Z(b);
    s32 aSpan = a->boxHeight;
    s32 bSpan = b->boxHeight;

    return aStart + aSpan >= bStart && aStart <= bStart + bSpan;
}

bool objs_overlap_y_1(struct FieldObj *enemy, struct FieldObj *other)
{
    return enemy->posY >= other->posY - other->boxDepth && enemy->posY - enemy->boxDepth <= other->posY;
}

bool objs_overlap_x_1(struct FieldObj *a, struct FieldObj *b)
{
    u16 halfA = DIV(a->boxWidth, 2);
    u16 halfB = DIV(b->boxWidth, 2);

    return a->posX + halfA >= b->posX - halfB && a->posX - halfA <= b->posX + halfB;
}

/* Whether the tile at (x, y) stops an enemy that is `span` high and stands at height z. Sets bit 0 of
 * *hitFlags for a tile that is open at the top. */
bool enemy_cell_blocks(struct Room *room, s32 x, s32 y, s32 z, s32 span, u8 dir, u16 *hitFlags)
{
    s32 floorZ;
    s32 stepZ;
    s32 ceilZ;
    struct MapTile *tile;

    tile = TILE_QUERY(room->map, x, y, &floorZ, &stepZ, &ceilZ, true, (bool)(dir != 0));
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

static inline bool enemy_advance_move(struct FieldObj *enemy)
{
    if (enemy->moveTime == 0)
        return false;

    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;
    enemy->moveTime--;
    return enemy->moveTime != 0;
}

/* Moves to the place the bro was at, then goes on with steps->extra. */
void enemy_rush(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (!enemy_advance_move(enemy))
        steps->now = steps->extra;
}

/* Wanders; a bro in reach starts the rush. */
void enemy_wander_rush(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_bros_in_reach(room, enemy, 0) != ZONE_HIT_NONE)
    {
        steps->now = enemy_start_rush;
        return;
    }

    if (!enemy_advance_move(enemy))
        steps->now = steps->next;
}

/* Wanders; goes on with steps->extra once a bro is in reach, with steps->next when the move is over. */
void enemy_watch_reach(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_bros_in_reach(room, enemy, 0) != ZONE_HIT_NONE)
    {
        steps->now = steps->extra;
        return;
    }

    if (!enemy_advance_move(enemy))
        steps->now = steps->next;
}

/* Wanders; goes on with steps->extra once a bro is in the enemy's home, with steps->next when the move is
 * over. */
void enemy_watch_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_bros_in_home(room, enemy, 0) != ZONE_HIT_NONE)
    {
        steps->now = steps->extra;
        return;
    }

    if (!enemy_advance_move(enemy))
        steps->now = steps->next;
}

/* Wanders to the end of the move, then goes on with steps->next. */
void enemy_stroll(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (!enemy_advance_move(enemy))
        steps->now = steps->next;
}

/* ==========================================================================
 * Vectors
 * ========================================================================== */

/* Scales v to the length 1.0 in 24.8 fixed point. */
void vec3_normalize_fx8(s32 *v, s32 *out)
{
    s32 i;
    s32 length = SQRT(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);

    for (i = 0; i < 3; i++)
        out[i] = (v[i] << 8) / length;
}

void vec2_normalize_fx8(s32 *vec, s32 *unit)
{
    s32 len = SQRT(vec[0] * vec[0] + vec[1] * vec[1]);

    unit[0] = (vec[0] << 8) / len;
    unit[1] = (vec[1] << 8) / len;
}

/* Whole numbers to 24.8 fixed point and back. */
void vec3_to_fx8(s32 *src, s32 *dst)
{
    s32 i;

    for (i = 0; i < 3; i++)
        dst[i] = src[i] << 8;
}

void vec2_to_fx8(s32 *src, s32 *dst)
{
    s32 i;

    for (i = 0; i < 2; i++)
        dst[i] = src[i] << 8;
}

void vec3_from_fx8(s32 *v, s32 *out)
{
    out[0] = DIV(v[0], ONE_PIXEL);
    out[1] = DIV(v[1], ONE_PIXEL);
    out[2] = DIV(v[2], ONE_PIXEL);
}

void vec2_from_fx8(s32 *v, s32 *out)
{
    out[0] = DIV(v[0], ONE_PIXEL);
    out[1] = DIV(v[1], ONE_PIXEL);
}

/* Divides v by its length without a fixed point, so each part of the result is -1, 0 or 1. */
void vec3_normalize_int(s32 *v, s32 *out)
{
    s32 length = SQRT(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);

    out[0] = DIV(v[0], length);
    out[1] = DIV(v[1], length);
    out[2] = DIV(v[2], length);
}

void vec2_normalize_int(s32 *vec, s32 *dir)
{
    s32 len = SQRT(vec[0] * vec[0] + vec[1] * vec[1]);

    dir[0] = DIV(vec[0], len);
    dir[1] = DIV(vec[1], len);
}

s32 vec3_length_int(s32 *v)
{
    return SQRT(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

s32 vec2_length_int(s32 *vec)
{
    return SQRT(vec[0] * vec[0] + vec[1] * vec[1]);
}

/* out = a x b; out must not be a or b. */
void vec3_cross_int(s32 *vecA, s32 *vecB, s32 *out)
{
    out[0] = vecA[1] * vecB[2] - vecA[2] * vecB[1];
    out[1] = vecA[2] * vecB[0] - vecA[0] * vecB[2];
    out[2] = vecA[0] * vecB[1] - vecA[1] * vecB[0];
}

s32 vec3_dot_int(s32 *vecA, s32 *vecB)
{
    return vecA[0] * vecB[0] + vecA[1] * vecB[1] + vecA[2] * vecB[2];
}

s32 vec2_dot_int(s32 *vecA, s32 *vecB)
{
    return vecA[0] * vecB[0] + vecA[1] * vecB[1];
}

void vec3_scale_int(s32 *src, s32 scale, s32 *dst)
{
    s32 i;

    for (i = 0; i < 3; i++)
        dst[i] = src[i] * scale;
}

void vec2_scale_int(s32 *src, s32 scale, s32 *dst)
{
    s32 i;

    for (i = 0; i < 2; i++)
        dst[i] = src[i] * scale;
}

void vec3_sub_int(struct Vec3 *a, struct Vec3 *b, struct Vec3 *out)
{
    out->x = a->x - b->x;
    out->y = a->y - b->y;
    out->z = a->z - b->z;
}

void vec2_sub_int(s32 *a, s32 *b, s32 *out)
{
    s32 i;

    for (i = 0; i < 2; i++)
        out[i] = a[i] - b[i];
}

void vec3_add_int(s32 *a, s32 *b, s32 *out)
{
    s32 i;

    for (i = 0; i < 3; i++)
        out[i] = a[i] + b[i];
}

void vec2_add_int(s32 *a, s32 *b, s32 *out)
{
    s32 i;

    for (i = 0; i < 2; i++)
        out[i] = a[i] + b[i];
}

void vec3_set_int(s32 x, s32 y, s32 z, s32 *out)
{
    out[0] = x;
    out[1] = y;
    out[2] = z;
}

void vec2_set_int(s32 x, s32 y, s32 *out)
{
    out[0] = x;
    out[1] = y;
}

/* ==========================================================================
 * The axis chaser, and the simplest behaviours
 * ========================================================================== */

/* Unused enemy that walks to a bro in sight, one axis at a time: goes on with axis_chaser_start_step if the
 * active bro is in its sight, else it wanders. */
void axis_chaser_look(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 broIndex;

    if (!room_find_able_bro(room, &broIndex))
    {
        steps->now = enemy_start_wander_move;
    }
    else
    {
        s16 box[BOX_SIZE];
        struct FieldObj *bro = room_entry(room, broIndex);
        const struct SpinyParams *params = enemy->ai.rec;

        ENEMY_BOX_TO_PIXELS(box, params->sight);
        if (!TOUCHES_BOX(box, enemy, bro))
        {
            steps->now = enemy_start_wander_move;
        }
        else
        {
            steps->now = axis_chaser_start_step;
            enemy->ai.ready = 0;
            enemy->ai.busy = 1;
        }
    }
}

/* Starts a step along the longer axis to the bro. A bro who is right behind the step is only run into on a
 * rare roll; mostly the enemy steps aside. */
void axis_chaser_start_step(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 broIndex;

    if (!room_find_able_bro(room, &broIndex))
    {
        steps->now = enemy_start_wander_move;
    }
    else
    {
        s16 box[BOX_SIZE];
        s32 step[2];
        struct FieldObjAi *ai = &enemy->ai;
        struct FieldObj *bro = room_entry(room, broIndex);
        s32 pixelX;
        s32 pixelY;
        s32 aside;

        axis_chaser_pick_step(enemy, bro, 0, step);
        vec2_from_fx8(step, step);
        pixelX = DIV(enemy->posX, ONE_PIXEL);
        pixelY = DIV(enemy->posY, ONE_PIXEL);
        box[BOX_LEFT] = (step[0] > 0 ? 0 : step[0]) + pixelX - 16;

        box[BOX_TOP] = (step[1] > 0 ? 0 : step[1]) + pixelY - 16;
        box[BOX_RIGHT] = (step[0] < 0 ? 0 : step[0]) + pixelX + 16;
        box[BOX_BOTTOM] = (step[1] < 0 ? 0 : step[1]) + pixelY + 16;
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
        {
            u8 roll = RANDOM(100);

            if (roll > 90 && (roll & 1))
            {
                vec2_to_fx8(step, step);
            }
            else if (step[0] != 0)
            {
                aside = PIXELS(step[0]);
                if (is_even(RANDOM(2)))
                    aside = -aside;
                step[1] = aside;
                step[0] = 0;
            }
            else
            {
                aside = step[1];
                aside <<= 8;
                if (is_even(RANDOM(2)))
                    aside = -aside;
                step[0] = aside;
                step[1] = 0;
            }
        }
        else
        {
            vec2_to_fx8(step, step);
        }

        enemy_start_walk(enemy, MOVE_RELATIVE, step[0], step[1]);
        steps->now = enemy_wander_move;
        ai->steps.next = axis_chaser_look;
    }
}

/* The step towards target along the axis with the larger gap (a random one if both are equal). */
void axis_chaser_pick_step(struct FieldObj *enemy, struct FieldObj *target, u8 snap, s32 *step)
{
    s32 dx = target->posX - enemy->posX;
    s32 dy = target->posY - enemy->posY;
    s32 ay;
    s32 sign;

    if (dx != 0)
    {
        if (dy != 0)
        {
            s32 ax = dx;

            if (ax < 0)
                ax = -ax;

            ay = dy;
            if (ay < 0)
                ay = -ay;
            if (ax > ay)
            {
                dx = dx > 0 ? 1 : -1;
                step[0] = (dx << 8) * enemy->ai.params.wander.length[RANDOM(2)];
                step[1] = 0;
            }
            else if (ax < ay)
            {
                dy = dy > 0 ? 1 : -1;
                step[0] = 0;
                step[1] = (dy << 8) * enemy->ai.params.wander.length[RANDOM(2)];
            }
            else
            {
                u8 roll = RANDOM(2);

                if (roll & 1)
                {
                    sign = dx > 0 ? 1 : -1;
                    step[0] = (sign << 8) * enemy->ai.params.wander.length[roll];
                    step[1] = 0;
                }
                else
                {
                    sign = dy > 0 ? 1 : -1;
                    step[0] = 0;
                    step[1] = (sign << 8) * enemy->ai.params.wander.length[roll];
                }
            }

            if (snap)
            {
                step[0] = step[0] == 0 ? enemy->posX : target->posX;
                step[1] = step[1] == 0 ? enemy->posY : target->posY;
            }

            return;
        }

        dx = dx > 0 ? 1 : -1;
        step[0] = (dx << 8) * enemy->ai.params.wander.length[RANDOM(2)];
        step[1] = 0;
    }
    else if (dy != 0)
    {
        dy = dy > 0 ? 1 : -1;
        step[0] = 0;
        step[1] = (dy << 8) * enemy->ai.params.wander.length[RANDOM(2)];
    }

    if (snap)
    {
        step[0] += target->posX;
        step[1] += target->posY;
    }
}

/* Behaviour 50, unused: shows the sprite mirrored. */
void enemy_mode_50(struct Room *room, struct FieldObj *enemy)
{
    enemy->sprite->oam.flipX = 1;
    enemy->state = OBJ_STATE_TURN_PLAY;
}

void enemy_noop_4(void)
{
}

/* Behaviour 49, unused: does nothing. */
void enemy_mode_idle(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->ai.state = enemy_idle;
    enemy->state = OBJ_STATE_TURN_PLAY;
}

/* Behaviour 48, unused: see axis_chaser_look. */
void enemy_mode_axis_chaser(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy->ai.state = enemy_run_1;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = axis_chaser_look;

    enemy->state = OBJ_STATE_TURN_WALK;
}

/* Behaviour 47, unused: wanders. */
void enemy_mode_plain_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy->ai.state = enemy_run_2;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;

    enemy->state = OBJ_STATE_TURN_WALK;
}

void enemy_idle(struct Room *room, struct FieldObj *enemy)
{
}

void enemy_run_1(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
}

void enemy_run_2(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
}
