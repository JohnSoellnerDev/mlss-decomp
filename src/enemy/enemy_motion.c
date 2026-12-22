/* What the enemies on the map have in common: moves, hops, wandering, looking for the bros and the
 * parameters from the ROM; also the states of the simpler enemies. */

#include "global.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "struct/script.h"
#include "math/matrix.h"
#include "struct/sensor.h"
#include "struct/vtable.h"
#include "math/motion.h"
#include "system/ram_routines.h"
#include "text/text_window.h"
#include "enemy/enemy_hover.h"
#include "enemy/enemy_motion.h"
#include "enemy/enemy_state.h"
#include "field/obj_flags.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "scene/zone_hits.h"
#include "struct/stack_arg.h"
#include "enemy/enemy_ai_states.h"
#include "field/obj_settle_on_tiles.h"
#include "gfx/sprite_parts.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "field/obj_entry_update.h"
#include "struct/room.h"
#include "struct/map_tile.h"

/* Starts a throw to (targetX, targetY), relative to the enemy if mode is 1: it slows down so that it stops
 * at the target and then comes back the same way (enemy_boomerang_step). */
void enemy_start_boomerang(struct FieldObj *enemy, u8 mode, s32 targetX, s32 targetY)
{
    s32 dist;

    enemy->ai.moveFromX = TO_PIXELS(enemy->posX);
    enemy->ai.moveFromY = TO_PIXELS(enemy->posY);
    enemy->ai.moveFromZ = TO_PIXELS(enemy->posZ + enemy->zOffset);

    if (mode == 1)
    {
        targetX += enemy->posX;
        targetY += enemy->posY;
    }
    enemy->moveDestX = enemy->posX;
    enemy->moveDestY = enemy->posY;
    enemy->moveStartX = targetX;
    enemy->moveStartY = targetY;

    dist = SQRT((targetX - enemy->posX) * ((targetX - enemy->posX) / 4) / 4 +
                (targetY - enemy->posY) * ((targetY - enemy->posY) / 4) / 4);

    enemy->moveStepX = enemy->moveSpeed;
    enemy->speedX = enemy->moveSpeed;
    enemy->gravity = -stop_accel(enemy->moveSpeed, dist * 4);
    if (enemy->gravity == 0)
    {
        enemy->gravity = 1;
    }
    enemy->moveTime = 0;
    enemy->ai.thread.flags |= FIELD_SCRIPT_ENEMY_MOVES;
}

/* Starts a move towards (targetX, targetY) that gets faster on the way (enemy_accel_move_step); moveStartX/Y
 * hold the speed reached so far. */
void enemy_start_accel_move(struct FieldObj *enemy, u8 mode, s32 targetX, s32 targetY)
{
    struct FieldObjAi *ai = &enemy->ai;
    s32 vx;
    s32 vy;

    enemy->ai.moveFromX = TO_PIXELS(enemy->posX);
    enemy->ai.moveFromY = TO_PIXELS(enemy->posY);
    enemy->ai.moveFromZ = TO_PIXELS(enemy->posZ + enemy->zOffset);

    if (mode == 1)
    {
        targetX += enemy->posX;
        targetY += enemy->posY;
    }
    enemy->moveStartX = 0;
    enemy->moveStartY = 0;
    enemy->moveDestX = targetX;
    enemy->moveDestY = targetY;

    if (targetX > enemy->posX)
    {
        vx = (u16)enemy->moveSpeed;
    }
    else if (targetX < enemy->posX)
    {
        vx = -((u16)enemy->moveSpeed);
    }
    else
    {
        enemy->moveStartX = 0;
        vx = 0;
    }
    enemy->speedX = vx;
    enemy->moveStepX = vx;

    if (targetY > enemy->posY)
    {
        vy = (u16)enemy->moveSpeed;
    }
    else if (targetY < enemy->posY)
    {
        vy = -((u16)enemy->moveSpeed);
    }
    else
    {
        enemy->moveStartY = 0;
        vy = 0;
    }
    enemy->speedY = vy;
    enemy->moveStepY = vy;
    enemy->moveTime = 0;

    enemy->heading = speed_heading(&enemy->moveStepX, &enemy->moveStepY);

    ai->moveFrames = SQRT((enemy->moveDestX - enemy->posX) * (enemy->moveDestX - enemy->posX) +
                          (enemy->moveDestY - enemy->posY) * (enemy->moveDestY - enemy->posY));
    ai->thread.flags |= FIELD_SCRIPT_ENEMY_MOVES;
}

/* Starts a walk with moveSpeed in the direction the enemy faces. */
void enemy_start_move_forward(struct FieldObj *enemy)
{
    switch (enemy->dir)
    {
    case DIR8_UP:
        enemy->moveStepX = 0;
        enemy->moveStepY = -enemy->moveSpeed;
        break;
    case DIR8_UP_RIGHT:
        enemy->moveStepX = enemy->moveSpeed;
        enemy->moveStepY = -enemy->moveSpeed;
        break;
    case DIR8_RIGHT:
        enemy->moveStepX = enemy->moveSpeed;
        enemy->moveStepY = 0;
        break;
    case DIR8_DOWN_RIGHT:
        enemy->moveStepX = enemy->moveSpeed;
        enemy->moveStepY = enemy->moveSpeed;
        break;
    case DIR8_DOWN:
        enemy->moveStepX = 0;
        enemy->moveStepY = enemy->moveSpeed;
        break;
    case DIR8_DOWN_LEFT:
        enemy->moveStepX = -enemy->moveSpeed;
        enemy->moveStepY = enemy->moveSpeed;
        break;
    case DIR8_LEFT:
        enemy->moveStepX = -enemy->moveSpeed;
        enemy->moveStepY = 0;
        break;
    case DIR8_UP_LEFT:
        enemy->moveStepX = -enemy->moveSpeed;
        enemy->moveStepY = -enemy->moveSpeed;
        break;
    }
    enemy->speedX = enemy->moveStepX;
    enemy->speedY = enemy->moveStepY;
    enemy->moveTime = 0;
    enemy->ai.thread.flags |= FIELD_SCRIPT_ENEMY_MOVES;
}

/* Makes the enemy hop along with its move if its speed has a hop height and it is on the ground. */
void enemy_try_start_hop(struct FieldObj *enemy)
{
    u16 hopHeight = enemy->ai.params.wander.hopHeight[enemy->ai.index];

    if (enemy->jumpFrame == -1)
    {
        if (hopHeight != 0)
        {
            enemy->moveStopsAtTiles = 0;
            enemy->moveStopsAtObjs = 0;
            enemy->ai.hopHeight = hopHeight;
            enemy->ai.zSpan = enemy->ai.moveFrames;
            enemy->jumpStartZ = enemy->posZ + enemy->zOffset;
            enemy->jumpStartOffset = enemy->zOffset;
            enemy->jumpSpeed = enemy->moveSpeed;
            enemy->jumpFrame = 0;
            enemy->moveHeld = 1;
        }
        else
        {
            enemy->moveStopsAtTiles = 1;
            enemy->moveStopsAtObjs = 1;
        }
    }
}

/* Makes the enemy jump with the jump speed and gravity of its walking speed, unless it is in the air
 * already. */
void enemy_try_start_jump(struct FieldObj *enemy)
{
    s16 jumpSpeed = enemy->ai.params.wander.jumpSpeed[enemy->ai.index];
    s16 gravity = enemy->ai.params.wander.jumpGravity[enemy->ai.index];

    if (enemy->jumpFrame == -1)
    {
        if ((jumpSpeed | gravity) != 0)
        {
            enemy->moveStopsAtTiles = 0;
            enemy->moveStopsAtObjs = 0;
            enemy->jumpStartZ = enemy->posZ + enemy->zOffset;
            enemy->jumpStartOffset = enemy->zOffset;
            enemy->jumpSpeed = enemy->speedZ = jumpSpeed;
            enemy->gravity = gravity;
            enemy->jumpFrame = 0;
            enemy->moveHeld = 1;
        }
        else
        {
            enemy->moveStopsAtTiles = 1;
            enemy->moveStopsAtObjs = 1;
        }
    }
}

/* Unused: as enemy_try_start_hop, for an arc from floorHeight that lasts as long as the move. */
void enemy_try_start_swoop(struct FieldObj *enemy)
{
    if (enemy->jumpFrame == -1)
    {
        if (enemy->ai.moveFrames != 0)
        {
            enemy->moveStopsAtTiles = 0;
            enemy->moveStopsAtObjs = 0;
            enemy->ai.hopHeight = TO_PIXELS(enemy->posZ + enemy->zOffset) - enemy->ai.floorHeight;
            enemy->ai.zSpan = enemy->ai.moveFrames * 2;
            enemy->jumpStartZ = PIXELS(enemy->ai.floorHeight);
            enemy->jumpStartOffset = 0;
            enemy->jumpSpeed = enemy->moveSpeed / 2;
            enemy->jumpFrame = enemy->ai.zSpan / (enemy->jumpSpeed * 8);
            enemy->moveHeld = 1;
        }
        else
        {
            enemy->moveStopsAtTiles = 1;
            enemy->moveStopsAtObjs = 1;
        }
    }
}

/* One frame of a walk. An axis that has reached its target stops there. */
void enemy_walk_step(struct FieldObj *enemy)
{
    s32 stepX;
    s32 stepY;

    if (!enemy->disabled)
    {
        enemy->posX += enemy->moveStepX;
        enemy->posY += enemy->moveStepY;
        enemy->moveTime++;
        stepX = enemy->moveStepX;
        if ((stepX > 0 && enemy->posX + 0x100 > enemy->moveDestX) ||
            (stepX < 0 && enemy->posX - 0x100 < enemy->moveDestX) || stepX == 0)
        {
            enemy->posX = enemy->moveDestX;
        }
        stepY = enemy->moveStepY;
        if ((stepY > 0 && enemy->posY + 0x100 > enemy->moveDestY) ||
            (stepY < 0 && enemy->posY - 0x100 < enemy->moveDestY) || stepY == 0)
        {
            enemy->posY = enemy->moveDestY;
        }
    }
}

/* One frame of a straight move: the enemy stands at the elapsed part of the way, so it ends exactly at the
 * target. */
void enemy_straight_move_step(struct FieldObj *enemy)
{
    if (!enemy->disabled)
    {
        if (++enemy->moveTime >= enemy->moveDuration)
        {
            /* arrived */
            enemy->posX = enemy->moveDestX;
            enemy->posY = enemy->moveDestY;
        }
        else
        {
            enemy->posX =
                (DIV(enemy->moveTime * enemy->moveStepX, enemy->moveDuration) << 2) + enemy->moveStartX;
            enemy->posY =
                (DIV(enemy->moveTime * enemy->moveStepY, enemy->moveDuration) << 2) + enemy->moveStartY;
        }
    }
}

/* One frame of a throw (enemy_start_boomerang): out until the speed is used up, then back faster and faster
 * until it has the speed of the start again. */
void enemy_boomerang_step(struct FieldObj *enemy)
{
    s32 dx;
    s32 dy;

    if (!enemy->disabled)
    {
        enemy->moveTime++;
        /* one step along the line from the start (moveDest) to the target (moveStart) */
        dx = (enemy->moveStartX - enemy->moveDestX) / 4;
        dy = (enemy->moveStartY - enemy->moveDestY) / 4;
        if ((dx | dy) != 0)
        {
            s32 len = SQRT(dx * dx + dy * dy);

            enemy->posX += DIV(dx * enemy->moveStepX, len);
            enemy->posY += DIV(dy * enemy->moveStepX, len);
        }
        enemy->moveStepX -= enemy->gravity;
        if (enemy->moveStepX <= 0)
        {
            enemy->stoppedByTiles = 0;
            if (-enemy->moveStepX >= enemy->moveSpeed)
            {
                enemy->posX = enemy->moveDestX;
                enemy->posY = enemy->moveDestY;
            }
        }
    }
}

/* The fastest an accelerating move gets, to the right or down (not checked for the other two sides) */
#define ACCEL_MOVE_MAX_SPEED PIXELS(6)

/* One frame of an accelerating move; an axis that has reached its target stops there. */
void enemy_accel_move_step(struct FieldObj *enemy)
{
    s32 speedX;
    s32 speedY;

    if (!enemy->disabled)
    {
        enemy->posX += enemy->moveStartX;
        enemy->posY += enemy->moveStartY;
        enemy->speedX = enemy->moveStartX;
        enemy->speedY = enemy->moveStartY;
        enemy->moveStartX += enemy->moveStepX;
        enemy->moveStartY += enemy->moveStepY;
        if (enemy->moveStartX > ACCEL_MOVE_MAX_SPEED)
        {
            enemy->moveStartX = ACCEL_MOVE_MAX_SPEED;
        }
        if (enemy->moveStartY > ACCEL_MOVE_MAX_SPEED)
        {
            enemy->moveStartY = ACCEL_MOVE_MAX_SPEED;
        }
        enemy->moveTime++;
        speedX = enemy->moveStartX;
        if ((speedX > 0 && enemy->posX + 0x100 > enemy->moveDestX) ||
            (speedX < 0 && enemy->posX - 0x100 < enemy->moveDestX) || speedX == 0)
        {
            enemy->posX = enemy->moveDestX;
        }
        speedY = enemy->moveStartY;
        if ((speedY > 0 && enemy->posY + 0x100 > enemy->moveDestY) ||
            (speedY < 0 && enemy->posY - 0x100 < enemy->moveDestY) || speedY == 0)
        {
            enemy->posY = enemy->moveDestY;
        }
    }
}

/* Flags at the start of a hit box record */
#define HIT_BOX_IN_TILES 1
#define HIT_BOX_RELATIVE 2 /* to the object's position */

/* An edge of a hit box record in pixels */
static inline s32 hit_box_edge(s32 value, s16 *record)
{
    s32 inTiles = (u8)*record & HIT_BOX_IN_TILES;
    s32 edge;

    if (inTiles)
        value <<= 4;
    edge = value;
    if (inTiles)
        edge += 8;
    return edge;
}

static inline void count_wait_timer(struct FieldObj *body)
{
    body->ai.waitTimer--;
}

/* One frame of a hop: the height above the ground follows the parabola until the enemy is down again. */
void enemy_hop_step(struct FieldObj *enemy)
{
    if (enemy->jumpFrame != -1)
    {
        enemy->jumpFrame++;
        enemy->zOffset =
            hop_height(enemy->jumpFrame, enemy->ai.zSpan, enemy->ai.hopHeight, enemy->jumpSpeed) +
            enemy->jumpStartZ - enemy->posZ;
        if (enemy->zOffset <= 0)
        {
            enemy->zOffset = 0;
            enemy->jumpFrame = -1;
            enemy->moveHeld = 0;
        }
    }
}

/* One frame of circling round pivotX/pivotY on an ellipse, at the height pivotZ. */
void enemy_circle_step(struct FieldObj *enemy)
{
    enemy->posX = (enemy->moveDestX * gCosineTable[enemy->arcPos & 0xFF]) / 0x40 + PIXELS(enemy->moveStartX);

    enemy->posY = (enemy->moveDestY * gSineTable[enemy->arcPos & 0xFF]) / 0x40 + PIXELS(enemy->moveStartY);

    enemy->zOffset = PIXELS(enemy->moveStartOffset) - enemy->posZ;
    enemy->arcPos = (enemy->arcPos + enemy->arcStep) & 0xFF;

    enemy->speedX = enemy->posX - enemy->prev.posX;
    enemy->speedY = enemy->posY - enemy->prev.posY;
}

/* Picks the side (enum Side) for the next move: with stepXChance percent towards the bro sideways, with
 * stepYChance percent up or down; SIDE_ANY if neither comes up or the area ends there. */
u32 enemy_pick_dir_to_bro(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    struct FieldObj *bro;
    s32 x;
    s32 y;
    u8 keepsClear;
    s16 margin;
    s16 roll;

    if ((wander->stepXChance | wander->stepYChance) == 0)
    {
        return SIDE_ANY;
    }
    bro = room_entry_or_bro(room, ROOM_ACTIVE_BRO);
    x = TO_PIXELS(enemy->posX);
    y = TO_PIXELS(enemy->posY);
    keepsClear = wander->edgeMargin & 1;
    margin = wander->length[0] * keepsClear;
    if (bro == NULL)
    {
        return SIDE_ANY;
    }
    roll = RANDOM(100);
    if (wander->stepXChance > roll)
    {
        if (enemy->posX >= bro->posX)
        {
            if (x - margin <= wander->areaLeft)
            {
                return SIDE_ANY;
            }
            return SIDE_LEFT;
        }
        if (x + margin >= wander->areaRight)
        {
            return SIDE_ANY;
        }
        return SIDE_RIGHT;
    }
    roll -= wander->stepXChance;
    if (wander->stepYChance <= roll)
    {
        return SIDE_ANY;
    }
    if (enemy->posY >= bro->posY)
    {
        if (y - margin <= wander->areaTop)
        {
            return SIDE_ANY;
        }
        return SIDE_UP;
    }
    if (margin + y >= wander->areaBottom)
    {
        return SIDE_ANY;
    }
    return SIDE_DOWN;
}

/* Loads the wandering parameters at `index` of the enemy's record into ai.params. The first word says which
 * of the groups follow (enum WanderGroup). */
void enemy_load_wander(struct FieldObj *enemy, s16 index)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s8 *cursor;
    s16 i;
    u16 *src = (u16 *)enemy->ai.rec + index;
    s16 groups = *src++;

    if (groups & WANDER_WAIT)
    {
        for (i = 0; i <= 3; i++)
        {
            wander->wait[i] = *src++;
        }
    }
    if (groups & WANDER_SPEED)
    {
        for (i = 0; i <= 3; i++)
        {
            wander->speed[i] = *src++;
        }
    }
    if (groups & WANDER_ANIM_SPEED)
    {
        cursor = (u8 *)src;
        for (i = 0; i <= 3; i++, cursor++)
        {
            wander->animSpeed[i] = (*cursor & 0x40) ? (*cursor & 0xF) : *cursor << 4;
        }
        src = (u16 *)cursor;
    }
    if (groups & WANDER_JUMP_SPEED)
    {
        for (i = 0; i <= 3; i++)
        {
            wander->jumpSpeed[i] = *src++;
        }
    }
    if (groups & WANDER_JUMP_GRAVITY)
    {
        for (i = 0; i <= 3; i++)
        {
            wander->jumpGravity[i] = *src++;
        }
    }
    cursor = (u8 *)src;
    if (groups & WANDER_LENGTH)
    {
        wander->length[0] = *cursor << 4;
        cursor++;
        wander->length[1] = *cursor << 4;
        cursor++;
    }
    if (groups & WANDER_CHANCE)
    {
        wander->stepXChance = cursor[0];
        wander->stepYChance = cursor[1];
    }
    if (groups & WANDER_SPIKED)
    {
        enemy->u.enemy.spiked = (u16)groups >> 12;
    }
}

/* The same for PackedWanderParams, whose speeds are one byte each: whole pixels, or 1/16 of them with bit 6. */
void enemy_load_packed_wander(struct FieldObj *enemy, s16 index)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s16 i;
    s8 *cursor = (u8 *)((u16 *)enemy->ai.rec + index);
    s16 groups = *(u16 *)cursor;

    cursor += 2;
    if (groups & WANDER_WAIT)
    {
        for (i = 0; i <= 3; i++)
        {
            wander->wait[i] = *(u16 *)cursor;
            cursor += 2;
        }
    }
    if (groups & WANDER_SPEED)
    {
        for (i = 0; i <= 3; i++, cursor++)
        {
            wander->speed[i] = (*cursor & 0x40) ? (*cursor & 0xF) << 4 : *cursor << 8;
        }
    }
    if (groups & WANDER_ANIM_SPEED)
    {
        for (i = 0; i <= 3; i++, cursor++)
        {
            wander->animSpeed[i] = (*cursor & 0x40) ? (*cursor & 0xF) : *cursor << 4;
        }
    }
    if (groups & WANDER_LENGTH)
    {
        wander->length[0] = *cursor << 4;
        cursor++;
        wander->length[1] = *cursor << 4;
        cursor++;
    }
    if (groups & WANDER_CHANCE)
    {
        wander->stepXChance = cursor[0];
        wander->stepYChance = cursor[1];
    }
    if (groups & WANDER_SPIKED)
    {
        enemy->u.enemy.spiked = (u16)groups >> 12;
    }
}

/* Loads the enemy's home from its sensor. The first word says whether it is in tiles (bit 0) and relative to
 * where the enemy stands (bit 1). */
void enemy_load_area(struct FieldObj *enemy, s16 index)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s16 *box = ((s16 *)enemy->ai.sensor) + index;
    s16 *record = box;
    s16 *edge = box + 2;
    s32 edgePos;
    s32 bottom;
    s32 right;

    box = NULL;
    wander->areaLeft = hit_box_edge(record[1], record);
    bottom = *edge++;
    wander->areaTop = hit_box_edge(bottom, record);
    right = *edge++;
    wander->areaRight = hit_box_edge(right, record);
    wander->areaBottom = hit_box_edge(*edge, record);

    edgePos = wander->areaLeft;
    if ((u8)*record & HIT_BOX_RELATIVE)
        edgePos += TO_PIXELS(enemy->posX);
    wander->areaLeft = edgePos;
    edgePos = wander->areaTop;
    if ((u8)*record & HIT_BOX_RELATIVE)
        edgePos += TO_PIXELS(enemy->posY);
    wander->areaTop = edgePos;
    edgePos = wander->areaRight;
    if ((u8)*record & HIT_BOX_RELATIVE)
        edgePos += TO_PIXELS(enemy->posX);
    wander->areaRight = edgePos;
    edgePos = wander->areaBottom;
    if ((u8)*record & HIT_BOX_RELATIVE)
        edgePos += TO_PIXELS(enemy->posY);
    wander->areaBottom = edgePos;
    box = NULL;
}

/* Takes one off a counter and returns it. */
static inline u16 count_down(u16 c)
{
    return ((c << 16) + 0xFFFF0000u) >> 16;
}

/* Loads the enemy's path from its sensor: mode, flag, number of points and the points. */
void enemy_load_path(struct FieldObj *enemy, s16 index)
{
    u8 *rec = (u8 *)(((s16 *)enemy->ai.sensor) + index);
    register u16 *point asm("r5") = (u16 *)(rec + 2);
    s16 *x;
    s16 *y;
    s16 count;
    s8 *pointCount;
    s32 zero;

    enemy->ai.params.path.mode = rec[0];
    enemy->ai.params.path.random = rec[1];
    x = enemy->ai.params.path.x;
    y = enemy->ai.params.path.y;
    count = *point;
    pointCount = &enemy->ai.params.path.count;
    zero = 0;
    *pointCount = count;
    point++;
    enemy->ai.params.path.next = zero;
    enemy->ai.params.path.cur = zero;
    enemy->ai.params.path.backward = 0;
    do
    {
        *x = *point;
        point++;
        x++;
        *y = *point;
        point++;
        y++;
        count = count_down(count);
    } while (count > 0);
}

/* Loads where the Sworm may come up: hold times, radii and the chances of the eight sectors. */
void sworm_load_orbit(struct FieldObj *enemy, s16 index)
{
    struct FieldObjParts *parts = &enemy->ai.params.parts;
    u16 *ids = enemy->ai.rec + index * 2;
    s8 *bytes = (s8 *)(ids + 4);
    s16 i;

    for (i = 0; i < 4; i++, bytes++)
    {
        parts->ids[i] = *ids++;
        parts->offsZ[i] = bytes[0];
        parts->offsXY[i] = bytes[4];
        parts->offsXY[i + 4] = bytes[8];
    }
}

/* Whether the enemy's move still goes on (1) or has ended (0): it has arrived, or something blocked it. */
u8 enemy_check_move(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    s32 blocked = 0;

    if (!(enemy->ai.thread.flags & FIELD_SCRIPT_ENEMY_MOVES))
        return 0;
    if (enemy->posX == enemy->moveDestX && enemy->posY == enemy->moveDestY)
    {
        obj_end_move(enemy);
        enemy->ai.thread.flags ^= FIELD_SCRIPT_ENEMY_MOVES;
        return 0;
    }
    ai->bit2 = 0;
    ai->bit3 = 0;
    ai->bit4 = 0;
    ai->bit5 = 0;
    if (enemy->objSides)
    {
        /* Something is in the way. Meant is probably to go on into an enemy with some bit set, but this takes the
         * room for an array of objects, so the byte is some other one of the room. */
        if (enemy->type != FIELD_OBJ_ENEMY || (enemy->touchedIndex & 0xFE) != 0 ||
            !(((struct FieldObj *)room)[enemy->touchedIndex].u.bro.attachedSave.filler2 & 8))
        {
            if (!(enemy->moved & OBJ_MOVED_XY) && !(enemy->moved & OBJ_MOVED_UP_DOWN))
            {
                enemy->speedY = 0;
                enemy->speedX = 0;
                if (enemy->moveStopsAtObjs)
                {
                    if (enemy->moveTime != 0)
                        enemy->moveTime--;
                    enemy->jumpFrame = -1;
                    enemy->moveHeld = 0;
                    return 0;
                }
            }
            blocked |= 1;
        }
    }
    if (HIT_TILE(enemy))
    {
        if (!(enemy->moved & OBJ_MOVED_UP_DOWN))
        {
            enemy->speedY = 0;
            enemy->speedX = 0;
            if (enemy->moveStopsAtTiles)
            {
                if (enemy->moveTime != 0)
                    enemy->moveTime--;
                enemy->jumpFrame = -1;
                enemy->moveHeld = 0;
                return 0;
            }
        }
        blocked |= 1;
    }
    if (blocked && enemy->moveTime != 0)
    {
        enemy->moveTime--;
    }
    else
    {
        enemy->speedX = enemy->moveStepX;
        enemy->speedY = enemy->moveStepY;
    }
    return 1;
}

/* Whether an enemy at (x, y, z) would stand on Luigi while he is buried in the ground. (The last test mixes
 * pixels with the 24.8 depth of the enemy, so it never fails.) */
u8 enemy_on_buried_luigi(struct Room *room, struct FieldObj *enemy, u32 x, u32 y, u32 z)
{
    s32 luigiX, luigiY, luigiZ;
    s32 pixelX = x, pixelY = y, pixelZ = z;
    s32 luigiWidth, luigiDepth, halfWidth, left;
    u16 luigiHalfWidth;

    luigiX = TO_PIXELS(room->entries[1]->posX);
    luigiY = TO_PIXELS(room->entries[1]->posY);
    luigiZ = TO_PIXELS(room->entries[1]->posZ);
    luigiWidth = room->entries[1]->tileBoxWidth >> 8;
    luigiDepth = room->entries[1]->tileBoxDepth >> 8;
    pixelX /= 0x100;
    pixelY /= 0x100;
    pixelZ /= 0x100;

    if (room->pairMove != PAIR_MOVE_UNDERGROUND)
    {
        return 0;
    }
    if (!room->entries[1]->active)
    {
        return 0;
    }
    if (luigiZ != pixelZ)
    {
        return 0;
    }
    luigiHalfWidth = luigiWidth >> 1;
    left = luigiX - luigiHalfWidth - 2;
    halfWidth = enemy->tileBoxWidth >> 9;
    if (left > pixelX + halfWidth)
    {
        return 0;
    }
    if (luigiX + luigiHalfWidth + 2 < pixelX - halfWidth)
    {
        return 0;
    }
    if (luigiY - luigiDepth - 2 > pixelY)
    {
        return 0;
    }
    if (luigiY + 2 < pixelY - enemy->tileBoxDepth)
    {
        return 0;
    }
    return 1;
}

/* Height of a hop after `frames` frames: a parabola as wide as the hop's length and `height` high. */
u32 hop_height(u32 frames, u32 dist, u32 height, u32 speed)
{
    dist = (s32)dist / 8;
    frames *= speed;
    frames -= dist;
    return (DIV(-height * frames * frames, dist * dist) + height) << 8;
}

/* The room entry at index; for an index behind the last one (ROOM_ACTIVE_BRO) the active bro, NULL if there is
 * none. */
struct FieldObj *room_entry_or_bro(struct Room *room, u16 index)
{
    u8 active;

    if (index < room->entryCount)
        return room_entry(room, index);
    if (find_active_entry(room, &active) == 0)
        return NULL;
    return room_entry(room, active);
}

/* Loads the start and the speed of the bobbing. */
void enemy_load_bob(struct FieldObj *enemy, s16 index)
{
    s16 *bob = (s16 *)enemy->ai.rec + index;

    enemy->arcPos = bob[0];
    enemy->arcStep = bob[1];
}

/* Loads the time between two looks for a bro. */
void enemy_load_timer(struct FieldObj *enemy, s16 index)
{
    enemy->ai.timer = ((u16 *)enemy->ai.rec)[index];
}

/* Loads the enemy's home from four bytes of its record: the tiles at its corners. */
void enemy_load_area_bytes(struct FieldObj *enemy, s16 index)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s8 *edge = enemy->ai.rec + index * 2;

    wander->areaLeft = CELL_MIDDLE(edge[0]);
    edge++;
    wander->areaTop = CELL_MIDDLE(edge[0]);
    edge++;
    wander->areaRight = CELL_MIDDLE(edge[0]);
    wander->areaBottom = CELL_MIDDLE(edge[1]);
}

/* Loads the enemy's home from its sensor: the tiles at its corners. The edges go through the middle of these
 * tiles. */
void enemy_load_area_tiles(struct FieldObj *enemy, s16 index)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s16 *edge = (s16 *)enemy->ai.sensor + index;

    wander->areaLeft = CELL_MIDDLE(edge[0]);
    edge++;
    wander->areaTop = CELL_MIDDLE(edge[0]);
    edge++;
    wander->areaRight = CELL_MIDDLE(edge[0]);
    wander->areaBottom = CELL_MIDDLE(edge[1]);
}

/* Loads only the four wait times. */
void enemy_load_waits(struct FieldObj *enemy, s16 index)
{
    u16 *wait = (u16 *)enemy->ai.rec + index;
    s16 i;

    for (i = 0; i < 4; i++, wait++)
    {
        enemy->ai.params.wander.wait[i] = *wait;
    }
}

/* Picks one of the four walking speeds with its animation speed. */
void enemy_pick_speed(struct FieldObj *enemy)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s32 pick = RANDOM(4);

    enemy->sprite->animSpeed = enemy->animSpeed = wander->animSpeed[(u16)pick];
    enemy->moveSpeed = wander->speed[(u16)pick];
}

void enemy_noop_1(void)
{
}

void enemy_noop_2(void)
{
}

/* Unused: as dry_bones_wait_throw, but the next step runs at once. */
void dry_bones_wait_then_run(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *body = enemy->u.enemy.body;

    count_wait_timer(body);
    if (enemy->ai.waitTimer == 0)
    {
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;
        steps->now = body->ai.steps.afterWait;
        steps->now(room, enemy, steps);
    }
}

/* Counts down the wait before the bone flies; then the bone's next step comes up. */
void dry_bones_wait_throw(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *body = enemy->u.enemy.body;

    if (--body->ai.waitTimer == 0)
    {
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;
        steps->now = body->ai.steps.afterWait;
    }
}

/* One frame of bobbing up and down on a sine. */
void enemy_bob_step(struct FieldObj *enemy)
{
    enemy->zOffset += gSineTable[enemy->arcPos & 0xFF] / 0x80;
    enemy->arcPos = (((enemy->arcStep * (s8)enemy->animSpeed) + 8) / 0x10 + enemy->arcPos) & 0xFF;
}

/* One frame of a jump, until the enemy is on the ground again. */
void enemy_jump_step(struct FieldObj *enemy)
{
    if (enemy->jumpFrame != -1)
    {
        enemy->zOffset += enemy->speedZ;
        enemy->speedZ -= enemy->gravity;
        enemy->jumpFrame++;
        if (enemy->zOffset <= 0)
        {
            enemy->zOffset = 0;
            enemy->jumpFrame = -1;
            enemy->moveHeld = 0;
        }
    }
}

void enemy_noop_3(void)
{
}

/* Opens the spawner (enemy_spawner_spawn). */
void enemy_spawner_open(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    room_entry_or_bro(room, wander->linkIndex);
    obj_set_state(enemy, OBJ_STATE_PLAY);
    obj_save_anim(enemy, 0);
    obj_set_dir_anim(enemy, (enemy->dir >> 1) + 4, 0);
    obj_set_anim_speed(enemy, 0x10);
    enemy->ai.state = enemy_spawner_spawn;
}

/* Goes on with steps->next. */
void enemy_next_handler(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->ai.ready = 1;
    enemy->ai.busy = 0;
    steps->now = steps->next;
}

/* Puts the state from before the rest back and goes on with steps->next. */
void beanie_get_up(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->stateChanged)
    {
        obj_undo_override_0(enemy);
    }
    steps->now = steps->next;
}

/* Starts a dash at the active bro, or at the leader if none is active. */
void enemy_start_dash(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 broIndex;
    struct FieldObj *bro;

    if (find_active_entry(room, &broIndex) == 0)
    {
        broIndex = room->leader;
    }
    bro = room_entry(room, broIndex);
    enemy_start_straight_move(enemy, MOVE_ABSOLUTE, bro->posX, bro->posY);
    enemy_straight_move_step(enemy);
    enemy->ai.busy = 1;
    enemy->ai.ready = 0;
    enemy->ai.bit3 = 0;
    enemy->ai.bit2 = 0;
    steps->now = enemy_dash;
}

/* Dashes until the move is over, then goes on with steps->next. */
void enemy_dash(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_check_move(room, enemy) == 1)
    {
        enemy_straight_move_step(enemy);
    }
    else
    {
        enemy->ai.busy = 0;
        enemy->ai.ready = 1;
        steps->now = steps->next;
    }
}

/* Runs the current step until it is done, then changes to ai.nextState. */
void enemy_run_until_ready(struct Room *room, struct FieldObj *enemy)
{
    struct EnemySteps *steps = &enemy->ai.steps;

    steps->now(room, enemy, steps);
    if (!enemy->ai.busy && (enemy->ai.ready & 1))
    {
        enemy->ai.state = enemy->ai.nextState;
    }
}

/* Loads the path and starts walking it. */
void spiny_walker_enter(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_wander(enemy, 0);
    enemy_load_path(enemy, 0);
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = enemy_path_start_move;
    enemy->ai.steps.next = enemy_path_start_move;
    enemy->ai.state(room, enemy);
}

/* Starts the next move of a wandering enemy, more often towards the bro (enemy_pick_dir_to_bro). */
void enemy_start_wander_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_pick_wander_move(enemy, enemy_pick_dir_to_bro(room, enemy));
    enemy_start_walk(enemy, MOVE_RELATIVE, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
    enemy_walk_step(enemy);
    steps->now = enemy_wander_move;
}

/* Loads the wandering parameters and starts to wander. */
void spiny_wanderer_enter(struct Room *room, struct FieldObj *enemy)
{
    struct EnemySteps *steps;

    enemy_load_wander(enemy, 0);
    enemy_load_area(enemy, 0);
    enemy->ai.state = enemy_run_bobbing;
    steps = &enemy->ai.steps;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    steps->now(room, enemy, steps);
    if (enemy->arcStep != 0)
    {
        enemy_bob_step(enemy);
    }
}

/* Behaviour 9: a Spiny that walks along a path. */
void spiny_walker_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->moveStopsAtObjs = 0;
    spiny_walker_enter(room, enemy);
}

/* Behaviour 8: a Spiny that only wanders. */
void spiny_wanderer_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->moveStopsAtObjs = 1;
    spiny_wanderer_enter(room, enemy);
}

/* Starts a hop within the home that moves along with the room entry linkIndex. */
void enemy_start_hop_around(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    enemy_pick_move_around(enemy, room_entry_or_bro(room, wander->linkIndex));
    enemy_start_walk(enemy, MOVE_RELATIVE, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
    enemy_try_start_hop(enemy);
    enemy_walk_step(enemy);
    steps->now = enemy_wander_hop;
}

/* Starts a move within the home that moves along with the room entry linkIndex. */
void enemy_start_move_around(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    enemy_pick_move_around(enemy, room_entry_or_bro(room, wander->linkIndex));
    enemy_start_walk(enemy, MOVE_RELATIVE, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
    enemy_walk_step(enemy);
    steps->now = enemy_wander_move;
}

/* Circles, facing the way it goes. */
void enemy_circle(struct Room *room, struct FieldObj *enemy)
{
    u32 dir;

    enemy_circle_step(enemy);
    dir = vector_dir8_u16(enemy->posX - enemy->prev.posX, enemy->posY - enemy->prev.posY);
    if (dir != enemy->dir)
    {
        obj_set_dir(enemy, dir);
    }
    enemy->speedX = 1; /* so that it counts as moving */
}

/* Hopping with a turn after each move. Once the move is over the enemy waits one of its four times and goes
 * on with steps->next. */
void enemy_turn_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_check_move(room, enemy) == 1)
    {
        enemy_walk_step(enemy);
        if (!enemy->moveHeld)
        {
            enemy_try_start_hop(enemy);
        }
    }
    else
    {
        enemy->ai.waitTimer = enemy->ai.params.wander.wait[RANDOM(4)];
        steps->now = enemy->ai.waitTimer == 0 ? steps->next : enemy_wait;
    }
}

/* Starts a hop at right angles to the last one. */
void enemy_start_turn_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_pick_turn_move(enemy);
    enemy_start_move_forward(enemy);
    enemy_try_start_hop(enemy);
    enemy_walk_step(enemy);
    steps->now = enemy_turn_hop;
}

/* Runs the current step of an enemy that hops. */
void enemy_run_hopping(struct Room *room, struct FieldObj *enemy)
{
    struct EnemySteps *steps = &enemy->ai.steps;

    steps->now(room, enemy, steps);
    if (enemy->moveHeld)
    {
        enemy_hop_step(enemy);
    }
}

/* Follows on a wait: puts the state from before it back and runs steps->next at once. */
void enemy_end_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->stateChanged)
    {
        obj_undo_override_0(enemy);
    }
    steps->next(room, enemy, steps);
}

/* Starts a hop to a random side of its home. */
void enemy_start_wander_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_pick_wander_move(enemy, SIDE_ANY);
    enemy_start_walk(enemy, MOVE_RELATIVE, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
    enemy_try_start_hop(enemy);
    enemy_walk_step(enemy);
    enemy_hop_step(enemy);
    steps->now = enemy_wander_hop;
}

/* Waits one of the four times and goes on with steps->next after it. */
static inline void enemy_rest_after_move(struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->ai.waitTimer = enemy->ai.params.wander.wait[RANDOM(4)];
    if (enemy->ai.waitTimer != 0)
    {
        steps->now = enemy_wait;
        enemy->ai.steps.afterWait = steps->next;
    }
    else
    {
        steps->now = steps->next;
        enemy->ai.busy = 0;
        enemy->ai.ready = 1;
    }
}

/* Walks to the next point of the path, then waits one of the four times and goes on with ai.steps.afterWait. */
void enemy_path_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_check_move(room, enemy) == 1)
    {
        enemy_straight_move_step(enemy);
    }
    else
    {
        enemy_rest_after_move(enemy, steps);
    }
}

/* Starts the way to the next point of the path. */
void enemy_path_start_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_pick_path_point(enemy);
    enemy_start_straight_move(enemy, MOVE_ABSOLUTE, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
    enemy_straight_move_step(enemy);
    steps->now = enemy_path_move;
}

/* Wandering. Once the move is over the enemy waits one of its four times, then starts the next one. */
void enemy_wander_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_check_move(room, enemy) == 1)
    {
        enemy_walk_step(enemy);
    }
    else
    {
        enemy_rest_after_move(enemy, steps);
    }
}

/* Starts a move to a random side of its home. */
void enemy_start_random_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_pick_wander_move(enemy, SIDE_ANY);
    enemy_start_walk(enemy, MOVE_RELATIVE, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
    enemy_walk_step(enemy);
    steps->now = enemy_wander_move;
}

/* Runs the current step of an enemy that bobs up and down, if arcStep is set. */
void enemy_run_bobbing(struct Room *room, struct FieldObj *enemy)
{
    struct EnemySteps *steps = &enemy->ai.steps;

    steps->now(room, enemy, steps);
    if (enemy->arcStep != 0)
    {
        enemy_bob_step(enemy);
    }
}

void enemy_mode_spawner(struct Room *room, struct FieldObj *enemy)
{
    enemy_spawner_open(room, enemy);
}

/* Behaviour 7, unused: hops around a room entry. */
void enemy_mode_hop_around(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = enemy_start_hop_around;
    enemy->ai.steps.next = enemy_start_hop_around;
    enemy->ai.steps.afterWait = enemy_end_wait;
    enemy->ai.state(room, enemy);
}

/* Behaviour 6, unused: wanders around a room entry. */
void enemy_mode_wander_around(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.state = enemy_run_bobbing;
    enemy->ai.steps.now = enemy_start_move_around;
    enemy->ai.steps.next = enemy_start_move_around;
    enemy->ai.state(room, enemy);
}

/* Behaviour 5, unused: circles round a point. */
void enemy_mode_circle(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.state = enemy_circle;
    enemy->ai.state(room, enemy);
}

/* Behaviour 4, unused: hops and turns by 90 degrees after each hop. */
void enemy_mode_turn_hop(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.state = enemy_run_hopping;
    enemy->ai.steps.now = enemy_start_turn_hop;
    enemy->ai.steps.next = enemy_start_turn_hop;
    enemy->ai.steps.afterWait = enemy_start_turn_hop;
    enemy->ai.state(room, enemy);
}

/* Behaviour 3, unused: wanders in hops. */
void enemy_mode_wander_hop(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = enemy_start_wander_hop;
    enemy->ai.steps.next = enemy_start_wander_hop;
    enemy->ai.steps.afterWait = enemy_end_wait;
    enemy->ai.state(room, enemy);
}

/* Behaviour 2, unused: walks along a path and turns round with every move. */
void enemy_mode_path_reversing(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = enemy_path_start_move_reversing;
    enemy->ai.steps.next = enemy_path_start_move_reversing;
    enemy->ai.state(room, enemy);
}

/* Behaviour 1, unused: walks along a path. */
void enemy_mode_path(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = enemy_path_start_move;
    enemy->ai.steps.next = enemy_path_start_move;
    enemy->ai.state(room, enemy);
}

/* Behaviour 0, unused: wanders. */
void enemy_mode_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.state = enemy_run_bobbing;
    enemy->ai.steps.now = enemy_start_random_move;
    enemy->ai.steps.next = enemy_start_random_move;
    enemy->ai.state(room, enemy);
}

/* As enemy_load_wander, for the enemies whose moves are counted in frames: their groups 1, 4, 5 and 6 have
 * another layout. */
void enemy_load_wander_raw(struct FieldObj *enemy)
{
    s32 highBits;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s8 *cursor;
    u32 groups;
    u8 *src = enemy->ai.rec;
    u32 groupsWord = *(u16 *)src;

    src += 2;
    groupsWord <<= 16;
    groups = (s32)groupsWord >> 16;
    if ((groups & WANDER_WAIT) != 0)
    {
        CpuCopy16(src, enemy->ai.params.wander.wait, 8);
        src += 8;
    }
    if ((groups & WANDER_SPEED) != 0)
    {
        CpuCopy16(src, wander->speed, 8);
        src += 8;
    }
    if ((groups & WANDER_ANIM_SPEED) != 0)
    {
        cursor = src;
        wander->animSpeed[0] = *cursor;
        cursor++;
        wander->animSpeed[1] = *cursor;
        cursor++;
        wander->animSpeed[2] = *cursor;
        cursor++;
        wander->animSpeed[3] = *cursor;
        cursor++;
        src = cursor;
    }
    if ((groups & WANDER_JUMP_SPEED) != 0)
    {
        CpuCopy16(src, enemy->ai.params.wander.jumpSpeed, 8);
        src += 8;
    }
    if ((groups & WANDER_JUMP_GRAVITY) != 0)
    {
        CpuCopy16(src, enemy->ai.params.wander.jumpGravity, 8);
        src += 8;
    }
    if ((groups & WANDER_LENGTH) != 0)
    {
        cursor = src;
        wander->length[0] = *cursor;
        cursor++;
        wander->length[1] = *cursor;
        cursor++;
    }
    if ((groups & WANDER_CHANCE) != 0)
    {
        *&enemy->ai.params.wander.stepXChance = cursor[0];
        *&enemy->ai.params.wander.stepYChance = cursor[1];
    }
    highBits = 0xF000;
    highBits &= groups;
    if (highBits != 0)
    {
        enemy->u.enemy.spiked = groupsWord >> 28;
    }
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

/* Loads four edges, in tiles of the map, as a pixel box for point_in_box. flags (BOX_*) say where they are and
 * their type, `index` is their offset there. */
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

/* Loads an EnemyBox as pixels for boxes_overlap_oriented. flags (BOX_*) say where it is and the type of its
 * edges, `index` is their offset there. */
void enemy_load_box_oriented(s16 *box, struct FieldObj *enemy, u32 flagsArg, u32 indexArg)
{
    u16 flags = flagsArg;
    u16 index = indexArg;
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
static inline u32 objs_overlap_x(struct FieldObj *a, struct FieldObj *b)
{
    u16 halfA = DIV(a->boxWidth, 2);
    u16 halfB = DIV(b->boxWidth, 2);
    u32 hit = 0;

    if (a->posX + halfA >= b->posX - halfB && a->posX - halfA <= b->posX + halfB)
        hit = 1;
    return hit;
}

static inline u32 objs_overlap_y(struct FieldObj *a, struct FieldObj *b)
{
    u32 hit = 0;

    if (a->posY >= b->posY - b->boxDepth && a->posY - a->boxDepth <= b->posY)
        hit = 1;
    return hit;
}

static inline u32 objs_overlap_z(struct FieldObj *a, struct FieldObj *b)
{
    s32 za = a->posZ + a->zOffset;
    s32 zb = b->posZ + b->zOffset;
    u16 ha = a->boxHeight;
    u16 hb = b->boxHeight;
    u32 hit = 0;

    if (za + ha >= zb && za <= zb + hb)
        hit = 1;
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

    if (point_in_box(box, room->entries[0], BOX_ANY_HEIGHT, 0))
        found = ZONE_HIT_MARIO;
    if (point_in_box(box, room->entries[1], BOX_ANY_HEIGHT, 0))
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
    if ((u8)boxes_overlap(box, enemy, room->entries[0], 0, 0))
        found = ZONE_HIT_MARIO;
    if ((u8)boxes_overlap(box, enemy, room->entries[1], 0, 0))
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
u8 enemy_box_hits_bros(struct Room *room, struct FieldObj *enemy, u16 boxFlags, u16 boxIndex, u16 kind)
{
    s16 box[BOX_SIZE];

    if (kind == BOX_HIT_NONE)
        return 0;
    enemy_load_box_oriented(box, enemy, boxFlags, boxIndex);
    switch (kind)
    {
    case BOX_HIT_FRONT:
        if (TOUCHES_BOX(box, enemy, room->front))
            return 1;
        return 0;
    case BOX_HIT_BACK:
        if (TOUCHES_BOX(box, enemy, room->back))
            return 1;
        return 0;
    case BOX_HIT_EITHER:
        if (TOUCHES_BOX(box, enemy, room->front))
            return 1;
        if (TOUCHES_BOX(box, enemy, room->back))
            return 1;
        return 0;
    case BOX_HIT_BOTH:
        if (!TOUCHES_BOX(box, enemy, room->front))
            return 0;
        if (TOUCHES_BOX(box, enemy, room->back))
            return 1;
        return 0;
    }
    return 1;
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
u32 objs_overlap(struct FieldObj *a, struct FieldObj *b)
{
    u32 result = 0;

    if (objs_overlap_x(a, b) && objs_overlap_y(a, b) && objs_overlap_z(a, b))
        result = 1;
    return result;
}

static inline void set_target_xy(struct FieldObj *enemy, s32 x, s32 y)
{
    enemy->moveDestX = x;
    enemy->moveDestY = y;
}

/* Starts a move to (x, y), relative to the enemy if `relative`, with `speed` along the way; enemy_move_step_1
 * and its copies run it. */
void enemy_start_move(struct FieldObj *enemy, s32 x, s32 y, s32 speed, SlotFlagArg relative)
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
    x = DIV(x, 0x10);
    y = DIV(y, 0x10);
    enemy->ai.zSpan = USQRT(x * x + y * y) << 4;
    frames = DIV(enemy->ai.zSpan, speed);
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
void enemy_start_move_z(struct FieldObj *enemy, s32 z, s32 speed, ByteArg relative)
{
    s32 frames;

    if (relative.value != 0)
        z += enemy->posZ + enemy->zOffset;
    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    enemy->moveDestZ = z;
    /* distance to go, in 1/16 pixel */
    z -= enemy->moveStartZ;
    z = DIV(z, 0x10);
    enemy->ai.zSpan = USQRT(z * z) << 4;
    frames = DIV(enemy->ai.zSpan, speed);
    enemy->ai.moveFrames = frames;
    enemy->moveTime = frames;
    if ((u16)frames != 0)
        enemy->moveStepZ = DIV(z << 4, enemy->moveTime);
    else
        enemy->moveStepZ = 0;
}

/* Starts a straight move through the air to (x, y, z), relative to the enemy if `relative`. */
void enemy_start_move_xyz(struct FieldObj *enemy, s32 x, s32 y, s32 z, s32 speed, ByteArg relative)
{
    s32 frames;

    if (relative.value != 0)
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
    x = DIV(x, 0x10);
    y = DIV(y, 0x10);
    z = DIV(z, 0x10);
    enemy->ai.zSpan = USQRT(x * x + y * y + z * z) << 4;
    frames = DIV(enemy->ai.zSpan, speed);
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

/* Starts a move of `dist` pixels to one of the sides where it stays inside the enemy's home. Returns the side
 * (0 left, 1 up, 2 right, 3 down), -1 if there is none. */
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
        dirs[dir++] = 0;
    up = y - step;
    if (up > CELLS(*edge++))
        dirs[dir++] = 1;
    right = x + step;
    if (right < CELLS(*edge++))
        dirs[dir++] = 2;
    down = y + step;
    if (down < CELLS(*edge))
        dirs[dir++] = 3;
    if (dir == 0)
        return -1;
    /* dir is reused for the chosen direction */
    dir = dirs[RANDOM(dir)];
    enemy->moveStartX = enemy->posX;
    enemy->moveStartY = enemy->posY;
    switch (dir)
    {
    case 0:
        enemy->moveDestX = left;
        enemy->moveDestY = 0;
        enemy->speedX = enemy->moveDestX - enemy->moveStartX;
        enemy->speedX /= DIV(step, speed);
        enemy->speedY = 0;
        break;
    case 1:
        enemy->moveDestX = 0;
        enemy->moveDestY = up;
        enemy->speedX = 0;
        enemy->speedY = enemy->moveDestY - enemy->moveStartY;
        enemy->speedY /= DIV(step, speed);
        break;
    case 2:
        enemy->moveDestX = right;
        enemy->moveDestY = 0;
        enemy->speedX = enemy->moveDestX - enemy->moveStartX;
        enemy->speedX /= DIV(step, speed);
        enemy->speedY = 0;
        break;
    case 3:
        enemy->moveDestX = 0;
        enemy->moveDestY = down;
        enemy->speedX = 0;
        enemy->speedY = enemy->moveDestY - enemy->moveStartY;
        enemy->speedY /= DIV(step, speed);
        break;
    }
    enemy->heading = speed_heading(&enemy->speedX, &enemy->speedY);
    divide = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    do
    {
        enemy->moveTime = divide(step, speed);
    } while (0);
    return dir;
}

/* The same for the four diagonals (0 up left, 1 down left, 2 up right, 3 down right). */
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
            dirs[dir++] = 0;
        if (y + reach < bottom)
            dirs[dir++] = 1;
    }
    if (x + reach < right)
    {
        if (y - reach > top)
            dirs[dir++] = 2;
        if (y + reach < bottom)
            dirs[dir++] = 3;
    }
    if (dir == 0)
        return -1;

    dir = dirs[RANDOM(dir)];
    enemy->moveStartX = enemy->posX;
    enemy->moveStartY = enemy->posY;
    switch (dir)
    {
    case 0:
        enemy->moveDestX = x - reach;
        enemy->moveDestY = y - reach;
        break;
    case 1:
        enemy->moveDestX = x - reach;
        enemy->moveDestY = y + reach;
        break;
    case 2:
        enemy->moveDestX = x + reach;
        enemy->moveDestY = y - reach;
        break;
    case 3:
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
 * none comes up the enemy goes to a random side. Returns the side (0 left, 1 down, 2 right, 3 up), -1 if there is
 * no room. */
s8 enemy_wander_to(struct Room *room, struct FieldObj *enemy, struct FieldObj *other, s32 distArg,
                   s32 speedArg, s8 chanceX, s8 chanceY, s32 boxFlagsArg, s32 boxIndexArg)
{
    u16 dist = distArg;
    u16 speed = speedArg;
    u16 boxFlags = boxFlagsArg;
    u16 boxIndex = boxIndexArg;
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
        dir = enemy_wander_diagonal(enemy, dist, speed);
    enemy->heading = speed_heading(&enemy->speedX, &enemy->speedY);
    enemy->dir = speed_dir8(&enemy->speedX, &enemy->speedY);
    return dir;
}

/* One frame of a leap (enemy_start_leap_z): up while the speed lasts, then down again to moveStartOffset.
 * Returns 0 when it is over. */
u8 enemy_leap_z_step(struct FieldObj *enemy)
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
        {
            return 1;
        }
        if (enemy->zOffset > enemy->moveStartOffset)
            return 1;
        enemy->zOffset = enemy->moveStartOffset;
        return 0;
    }
    else
    {
        if ((s16)speed > 0)
        {
            return 1;
        }
        if (enemy->zOffset < enemy->moveStartOffset)
        {
            return 1;
        }
        enemy->zOffset = enemy->moveStartOffset;
        return 0;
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
    u8 roll;

    step = PIXELS(margin);
    roll = RANDOM(100);
    enemy_load_box(box, enemy, boxFlags, boxIndex);
    left = PIXELS(box[BOX_LEFT]);
    right = PIXELS(box[BOX_RIGHT]);
    top = PIXELS(box[BOX_TOP]);
    bottom = PIXELS(box[BOX_BOTTOM]);
    dirs = 0;
    if ((s8)roll < chanceX)
    {
        if (enemy->posX >= other->posX)
        {
            if (enemy->posX - step >= left)
                dirs = WANDER_LEFT;
        }
        else if (enemy->posX + step <= right)
            dirs = WANDER_RIGHT;
    }
    if ((s8)roll < chanceY)
    {
        if (enemy->posY >= other->posY)
        {
            if (enemy->posY - step >= top)
                dirs |= WANDER_UP;
        }
        else if (enemy->posY + step <= bottom)
            dirs |= WANDER_DOWN;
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
u32 box_around_contains(struct Box6 *box, struct FieldObj *center, struct FieldObj *point)
{
    s32 x = DIV(center->posX, 0x100);
    s32 y = DIV(center->posY, 0x100);
    s32 z = DIV(center->posZ, 0x100);
    s32 pointX = DIV(point->posX, 0x100);
    s32 pointY = DIV(point->posY, 0x100);
    s32 pointZ = DIV(point->posZ, 0x100);

    if (x - box->left > pointX)
        return 0;
    if (box->right + x < pointX)
        return 0;
    if (y - box->bottom > pointY)
        return 0;
    if (y + box->top < pointY)
        return 0;
    if (z - box->zBottom > pointZ)
        return 0;
    if (box->zTop + z < pointZ)
        return 0;
    return 1;
}

/* Straight-line distance between two objects in 3D. Height is z plus dz for both. */
u32 enemy_distance_xyz(struct FieldObj *from, struct FieldObj *to)
{
    s32 dx = from->posX - to->posX;
    s32 dy = from->posY - to->posY;
    s32 dz = (from->posZ + from->zOffset) - (to->posZ + to->zOffset);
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
        target += enemy->posZ + enemy->zOffset;
    enemy->moveDestZ = target;
    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    enemy->moveStartOffset = endOffset;
    enemy->ai.zSpan = enemy->moveDestZ - enemy->moveStartZ;
    enemy->moveStepZ = speed;
    enemy->gravity = -stop_accel(speed, enemy->ai.zSpan);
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
        moving = 0;
    return moving;
}

void enemy_set_fall(struct FieldObj *enemy, s32 speed, s32 gravity)
{
    enemy->speedZ = speed;
    enemy->gravity = gravity;
}

/* One frame of a move that is counted in frames (chuck_guy_start_wander). Returns 0 once it is over. */
u32 enemy_move_step_1(struct FieldObj *enemy)
{
    u32 moving;
    if (enemy->moveTime == 0)
        moving = 0;
    else
    {
        u32 framesLeft;
        enemy->posX += enemy->speedX;
        enemy->posY += enemy->speedY;
        framesLeft = enemy->moveTime - 1;
        enemy->moveTime = framesLeft;
        moving = (0u - (u16)framesLeft) >> 31;
    }
    return moving;
}

u8 enemy_move_step_2(struct FieldObj *enemy)
{
    u32 moving;
    if (enemy->moveTime == 0)
        moving = 0;
    else
    {
        u32 framesLeft;
        enemy->posX += enemy->speedX;
        enemy->posY += enemy->speedY;
        framesLeft = enemy->moveTime - 1;
        enemy->moveTime = framesLeft;
        moving = (0u - (u16)framesLeft) >> 31;
    }
    return moving;
}

u8 enemy_move_step_3(struct FieldObj *enemy)
{
    u32 moving;
    if (enemy->moveTime == 0)
        moving = 0;
    else
    {
        u32 framesLeft;
        enemy->posX += enemy->speedX;
        enemy->posY += enemy->speedY;
        framesLeft = enemy->moveTime - 1;
        enemy->moveTime = framesLeft;
        moving = (0u - (u16)framesLeft) >> 31;
    }
    return moving;
}

u8 enemy_move_step_4(struct FieldObj *enemy)
{
    u32 moving;
    if (enemy->moveTime == 0)
        moving = 0;
    else
    {
        u32 framesLeft;
        enemy->posX += enemy->speedX;
        enemy->posY += enemy->speedY;
        framesLeft = enemy->moveTime - 1;
        enemy->moveTime = framesLeft;
        moving = (0u - (u16)framesLeft) >> 31;
    }
    return moving;
}

/* The same for a move through the air (enemy_start_move_xyz). */
u8 enemy_move_step_xyz(struct FieldObj *enemy)
{
    if (enemy->moveTime == 0)
        return 0;
    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;
    enemy->zOffset += enemy->moveStepZ;
    enemy->moveTime--;
    return enemy->moveTime != 0;
}

/* The same for a vertical move (enemy_start_move_z). */
u32 enemy_move_step_z_1(struct FieldObj *enemy)
{
    if (enemy->moveTime == 0)
        return 0;
    enemy->zOffset += enemy->moveStepZ;
    enemy->moveTime--;
    return enemy->moveTime != 0;
}

u8 enemy_move_step_5(struct FieldObj *enemy)
{
    if (enemy->moveTime == 0)
        return 0;
    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;
    enemy->moveTime--;
    return enemy->moveTime != 0;
}

u32 enemy_move_step_z_2(struct FieldObj *enemy)
{
    if (enemy->moveTime == 0)
        return 0;
    enemy->zOffset += enemy->moveStepZ;
    enemy->moveTime--;
    return enemy->moveTime != 0;
}

/* Starts a vertical move to `target` that takes `frames` frames. */
void enemy_start_timed_move_z(struct FieldObj *enemy, s32 target, u16 frames, u8 relative)
{
    if (relative != 0)
        target += enemy->posZ + enemy->zOffset;

    enemy->moveTime = frames;
    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    enemy->moveDestZ = target;
    target -= enemy->moveStartZ;
    enemy->moveStepZ = DIV(target, frames);
}

u32 enemy_move_step_6(struct FieldObj *enemy)
{
    if (enemy->moveTime == 0)
        return 0;
    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;
    enemy->moveTime--;
    return enemy->moveTime != 0;
}

/* Starts a move to (x, y), relative to the enemy if `relative`, that takes `frames` frames. */
void enemy_start_timed_move(struct FieldObj *enemy, s32 x, s32 y, u16 frames, ByteArg relative)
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

/* Whether two hitboxes overlap in height; as objs_overlap_z. */
s32 objs_overlap_z_1(struct FieldObj *a, struct FieldObj *b)
{
    s32 aStart = a->posZ + a->zOffset;
    s32 bStart = b->posZ + b->zOffset;
    s32 aSpan = a->boxHeight;
    s32 bSpan = b->boxHeight;

    return aStart + aSpan >= bStart && aStart <= bStart + bSpan;
}

u8 objs_overlap_y_1(struct FieldObj *enemy, struct FieldObj *other)
{
    return enemy->posY >= other->posY - other->boxDepth && enemy->posY - enemy->boxDepth <= other->posY;
}

u8 objs_overlap_x_1(struct FieldObj *a, struct FieldObj *b)
{
    u16 halfA = DIV(a->boxWidth, 2);
    u16 halfB = DIV(b->boxWidth, 2);

    return a->posX + halfA >= b->posX - halfB && a->posX - halfA <= b->posX + halfB;
}

/* Whether the tile at (x, y) stops an enemy that is `span` high and stands at height z. Sets bit 0 of
 * *hitFlags for a tile that is open at the top. */
u32 enemy_cell_blocks(struct Room *obj, s32 x, s32 y, s32 z, s32 span, u8 dir, u16 *hitFlags)
{
    s32 floorZ;
    s32 stepZ;
    s32 ceilZ;
    struct MapTile *tile;

    tile = ((struct MapTile * (*)(struct FieldMap *, s32, s32, s32 *, s32 *, s32 *, SlotFlagArg, ByteArg))
                map_tile_heights)(obj->map, x, y, &floorZ, &stepZ, &ceilZ, (u8)1, (u8)(dir != 0));
    if (hitFlags != NULL && (tile->kind == 1 || tile->kind == 6))
        *hitFlags |= 1;
    if (!tile->openTop)
    {
        if (z <= stepZ)
        {
            if (z >= floorZ && z + span < stepZ)
                return 0;
        }
        else
        {
            if (z >= ceilZ && stepZ >= 0)
                return 0;
            if (z >= floorZ && stepZ == -1)
                return 0;
        }
    }
    return 1;
}

static inline u8 enemy_advance_move(struct FieldObj *enemy)
{
    if (enemy->moveTime == 0)
        return 0;
    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;
    enemy->moveTime--;
    return enemy->moveTime != 0;
}

/* Moves to the place the bro was at, then goes on with steps->extra. */
void enemy_rush(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_advance_move(enemy) == 0)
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

    if (enemy_advance_move(enemy) == 0)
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

    if (enemy_advance_move(enemy) == 0)
        steps->now = steps->next;
}

/* Wanders; goes on with steps->extra once a bro is in the enemy's home, with steps->next when the move is over. */
void enemy_watch_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_bros_in_home(room, enemy, 0) != ZONE_HIT_NONE)
    {
        steps->now = steps->extra;
        return;
    }

    if (enemy_advance_move(enemy) == 0)
        steps->now = steps->next;
}

/* Wanders to the end of the move, then goes on with steps->next. */
void enemy_stroll(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_advance_move(enemy) == 0)
        steps->now = steps->next;
}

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
    out[0] = DIV(v[0], 0x100);
    out[1] = DIV(v[1], 0x100);
    out[2] = DIV(v[2], 0x100);
}

void vec2_from_fx8(s32 *v, s32 *out)
{
    out[0] = DIV(v[0], 0x100);
    out[1] = DIV(v[1], 0x100);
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

/* Unused enemy that walks to a bro in sight, one axis at a time: goes on with axis_chaser_start_step if the
 * active bro is in its sight, else it wanders. */
void axis_chaser_look(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 broIndex;

    if (!find_active_entry(room, &broIndex))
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

    if (!find_active_entry(room, &broIndex))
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
        pixelX = DIV(enemy->posX, 0x100);
        pixelY = DIV(enemy->posY, 0x100);
        box[BOX_LEFT] = (step[0] > 0 ? 0 : step[0]) + pixelX - 16;
        box[BOX_TOP] = (step[1] > 0 ? 0 : step[1]) + pixelY - 16;
        box[BOX_RIGHT] = (step[0] < 0 ? 0 : step[0]) + pixelX + 16;
        box[BOX_BOTTOM] = (step[1] < 0 ? 0 : step[1]) + pixelY + 16;
        if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0))
        {
            u8 roll = RANDOM(100);

            if (roll > 90 && (roll & 1))
            {
                vec2_to_fx8(step, step);
            }
            else if (step[0] != 0)
            {
                aside = step[0] << 8;
                if ((((u8)RANDOM(2) ^ 1) & 1) != 0)
                    aside = -aside;
                step[1] = aside;
                step[0] = 0;
            }
            else
            {
                aside = step[1];
                aside <<= 8;
                if ((((u8)RANDOM(2) ^ 1) & 1) != 0)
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

/* Behaviour 50, unused: makes the sprite's OAM entry a wide one. */
void enemy_mode_50(struct Room *room, struct FieldObj *enemy)
{
    u8 *flags = &enemy->sprite->oam.bytes[1];

    *flags |= 0x40;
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

static inline s32 jump_is_over(struct FieldObj *enemy)
{
    s32 over = 0;

    if (enemy->jumpFrame + 1 == 0)
        over = 1;
    return over;
}

/* Hops until both the move and the jump are over, then waits one of the four times and goes on with
 * steps->next. A bro is only noticed while it waits (ai.ready). */
void fly_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 done = 0;

    if (enemy_check_move(room, enemy) == 1)
    {
        enemy_walk_step(enemy);
    }
    else
    {
        done = jump_is_over(enemy);
    }
    if (enemy->moveHeld)
    {
        enemy_jump_step(enemy);
    }
    else
    {
        done = jump_is_over(enemy);
    }
    if (done != 0)
    {
        enemy->ai.waitTimer = enemy->ai.params.wander.wait[RANDOM(4)];
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;
        if (enemy->ai.waitTimer != 0)
        {
            enemy->state = OBJ_STATE_STILL;
            steps->now = enemy_wait;
            enemy->ai.steps.afterWait = steps->next;
        }
        else
        {
            steps->now = steps->next;
        }
    }
}

/* Wanders in hops. Goes for the bro once the active one is in its reach. */
void super_fly_wander(struct Room *room, struct FieldObj *enemy)
{
    s16 box[BOX_SIZE];
    u8 broIndex;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    if (enemy->ai.ready)
    {
        struct FieldObjWander *wander = &enemy->ai.params.wander;

        if (find_active_entry(room, &broIndex))
        {
            struct FieldObj *bro = room_entry(room, broIndex);

            box[BOX_LEFT] = wander->areaLeft;
            box[BOX_RIGHT] = wander->areaRight;
            box[BOX_BOTTOM] = wander->areaBottom;
            box[BOX_TOP] = wander->areaTop;
            if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0))
                enemy->ai.state = super_fly_enter_chase;
        }
    }
}

/* Hops after the active bro until they have left its reach. */
void super_fly_chase(struct Room *room, struct FieldObj *enemy)
{
    s16 box[BOX_SIZE];
    u8 broIndex;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    if (enemy->ai.ready && find_active_entry(room, &broIndex))
    {
        s16 *edge = enemy->ai.sensor;
        struct FieldObj *bro = room_entry(room, broIndex);

        TILE_EDGES_TO_PIXELS(box, edge);
        if (!point_in_box(box, bro, BOX_ANY_HEIGHT, 0))
            enemy->ai.state = super_fly_enter_wander;
    }
}

void super_fly_enter_chase(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_wander(enemy, 0x15);
    enemy_load_area_bytes(enemy, 0x28);
    enemy->ai.state = super_fly_chase;
    enemy->ai.steps.now = super_fly_start_chase_hop;
    enemy->ai.steps.next = super_fly_start_chase_hop;
    enemy->ai.state(room, enemy);
}

void super_fly_enter_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy->ai.state = super_fly_wander;
    enemy->ai.steps.now = fly_start_hop;
    enemy->ai.steps.next = fly_start_hop;
    enemy->ai.state(room, enemy);
}

/* Behaviour 11: a Super Fly. */
void super_fly_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;

    enemy->moveStopsAtObjs = 1;
    super_fly_enter_wander(room, enemy);
}

/* Starts a hop, more often towards the bro (enemy_pick_dir_to_bro). */
void fly_start_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy_pick_wander_move(enemy, enemy_pick_dir_to_bro(room, enemy));
    enemy_start_walk(enemy, MOVE_RELATIVE, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
    enemy_try_start_jump(enemy);
    enemy_walk_step(enemy);
    enemy_jump_step(enemy);
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = fly_hop;
}

/* Behaviour 10: a Fighter Fly. It hops around and never looks for a bro. */
void fighter_fly_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->ai.params.wander.edgeMargin = 1;

    enemy->moveStopsAtObjs = 1;
    fighter_fly_enter_wander(room, enemy);
}

void super_fly_start_chase_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy_pick_move_around(enemy, room_entry_or_bro(room, ROOM_ACTIVE_BRO));
    enemy_start_walk(enemy, MOVE_RELATIVE, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
    enemy_try_start_jump(enemy);
    enemy_walk_step(enemy);
    enemy_jump_step(enemy);
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = fly_hop;
}

void fighter_fly_enter_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = fly_start_hop;
    enemy->ai.steps.next = fly_start_hop;
    enemy->ai.state(room, enemy);
}

/* Wanders and looks for the active bro every lookInterval frames; one in sight is chased. */
void beanie_wander(struct Room *room, struct FieldObj *enemy)
{
    u8 broIndex;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    if (enemy->ai.timer == 0)
    {
        if (find_active_entry(room, &broIndex))
        {
            s16 box[BOX_SIZE];
            const struct BeanieParams *params = enemy->ai.rec;
            struct FieldObj *bro = room_entry(room, broIndex);

            ENEMY_BOX_TO_PIXELS(box, params->sight);
            if (TOUCHES_BOX(box, enemy, bro))
            {
                enemy->ai.state = beanie_enter_chase;
                enemy->ai.nextState = beanie_chase;
            }
        }
    }
    else
    {
        enemy->ai.timer--;
    }
}

/* Faces the active bro and waits. Once ready it dashes if they are close enough (attack), else it goes back
 * to wandering. */
void beanie_chase(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct EnemySteps *steps;
    struct FieldObj *bro;
    u8 broIndex;
    s32 dir;

    if (find_active_entry(room, &broIndex) == 0)
        broIndex = room->leader;
    bro = room_entry(room, broIndex);
    dir = vector_dir8_u16(bro->posX - enemy->posX, bro->posY - enemy->posY);
    if (dir != enemy->dir)
        obj_set_dir(enemy, dir);

    steps = &ai->steps;
    steps->now(room, enemy, steps);
    if (ai->ready)
    {
        s16 box[BOX_SIZE];
        const s8 *edge = &((const struct BeanieParams *)ai->rec)->attack.left;

        enemy->state = OBJ_STATE_TURN_WALK;
        ENEMY_EDGES_TO_PIXELS(box, edge);
        if (TOUCHES_BOX(box, enemy, bro))
        {
            ai->state = beanie_dash;
            ai->nextState = beanie_enter_wander;
            steps->now = enemy_start_dash;
            ai->steps.next = enemy_start_dash;
        }
        else
        {
            ai->state = beanie_enter_wander;
        }
    }
}

/* As beanie_wander, for a Beanie that only goes for a bro in its zone. */
void beanie_zone_wander(struct Room *room, struct FieldObj *enemy)
{
    u8 broIndex;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    if (enemy->ai.timer == 0)
    {
        if (find_active_entry(room, &broIndex))
        {
            s16 box[BOX_SIZE];
            const struct HuntSensor *sensor = enemy->ai.sensor;
            struct FieldObj *bro = room_entry(room, broIndex);

            TILE_BOX_TO_PIXELS(box, sensor->zone);
            if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0))
            {
                const struct BeanieParams *params = enemy->ai.rec;

                ENEMY_BOX_TO_PIXELS(box, params->sight);
                if (TOUCHES_BOX(box, enemy, bro))
                {
                    enemy->ai.state = beanie_enter_chase;
                    enemy->ai.nextState = beanie_zone_chase;
                }
            }
        }
    }
    else
    {
        enemy->ai.timer--;
    }
}

/* Runs after the bro it has seen. When a move is over it dashes if he is in front of it, or gives up if he
 * has left its area. */
void beanie_zone_chase(struct Room *room, struct FieldObj *enemy)
{
    u8 broIndex;

    struct FieldObj *bro;
    s32 heading;

    struct EnemySteps *steps;
    struct FieldObjAi *ai = &enemy->ai;

    if (find_active_entry(room, &broIndex) == 0)
    {
        broIndex = room->leader;
    }
    bro = room_entry(room, broIndex);
    heading = vector_dir8_u16(bro->posX - enemy->posX, bro->posY - enemy->posY);
    if (heading != enemy->dir)
        obj_set_dir(enemy, heading);

    steps = &ai->steps;
    steps->now(room, enemy, steps);
    if (ai->ready)
    {
        const struct HuntSensor *sensor = ai->sensor;
        s16 box[BOX_SIZE];

        bro = room_entry(room, broIndex);

        TILE_BOX_TO_PIXELS(box, sensor->zone);
        enemy->state = OBJ_STATE_TURN_WALK;
        if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0) != 0)
        {
            const s8 *edge = &((const struct BeanieParams *)ai->rec)->attack.left;
            ENEMY_EDGES_TO_PIXELS(box, edge);
            if (TOUCHES_BOX(box, enemy, bro))
            {
                ai->state = beanie_dash;
                ai->nextState = beanie_zone_enter_wander;
                steps->now = enemy_start_dash;
                ai->steps.next = enemy_start_dash;
                return;
            }
        }
        ai->state = beanie_zone_enter_wander;
    }
}

/* Wanders and looks for the active bro every lookInterval frames; it throws its bone at one in sight. */
void dry_bones_wander(struct Room *room, struct FieldObj *enemy)
{
    struct EnemySteps *steps = &enemy->ai.steps;
    u8 broIndex;

    steps->now(room, enemy, steps);
    if (enemy->ai.timer == 0)
    {
        if (find_active_entry(room, &broIndex))
        {
            s16 box[BOX_SIZE];
            struct FieldObj *bro = room_entry(room, broIndex);
            const struct HuntParams *params = enemy->ai.rec;

            ENEMY_BOX_TO_PIXELS(box, params->sight);
            if (TOUCHES_BOX(box, enemy, bro))
            {
                enemy->ai.ready = 0;
                enemy->ai.busy = 1;
                enemy->ai.state = enemy_run_until_ready;
                enemy->ai.nextState = dry_bones_throw;
                steps->now = dry_bones_ready_bone;
                return;
            }
        }
    }
    else
    {
        enemy->ai.timer--;
    }
}

/* Puts the bone into its hand, on the side it faces, and picks one of the four throws; the bone flies after
 * that throw's wait. */
void dry_bones_ready_bone(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *bone = enemy->u.enemy.body;
    struct FieldObjAi *boneAi = &bone->ai;
    struct FieldObjWander *throws = &bone->ai.params.wander;
    s32 spawnX;
    s32 spawnY;
    s32 spawnZ;
    u16 throwIndex = RANDOM(4);

    enemy->allowsActions = 0;
    obj_set_dir_anim(bone, 8, enemy->dir >> 1);
    obj_set_anim_speed(bone, bone->ai.params.wander.animSpeed[throwIndex]);
    obj_set_move_speed(bone, throws->speed[throwIndex]);
    obj_set_active(bone, 1);
    obj_set_visible(bone, 1);
    bone->state = OBJ_STATE_PLAY;
    bone->blockedByOpenTop = 0;
    bone->stoppedByTiles = 0;
    bone->airborne = 0;
    bone->followsFloor = 0;
    spawnX = enemy->posX;
    spawnY = enemy->posY;
    spawnZ = enemy->posZ + enemy->zOffset + PIXELS(6);
    switch ((u32)enemy->dir)
    {
    case DIR8_UP:
        spawnY -= PIXELS(1);
        break;
    case DIR8_RIGHT:
        spawnX += PIXELS(8);
        spawnY += PIXELS(1);
        break;
    case DIR8_DOWN:
        spawnY += PIXELS(1);
        break;
    default:
        spawnX -= PIXELS(8);
        spawnY += PIXELS(1);
        break;
    }
    obj_place(bone, spawnX, spawnY, spawnZ, 1, 0);
    obj_set_dir_anim(enemy, (enemy->dir >> 1) + 4, 0);
    enemy->state = OBJ_STATE_PLAY;
    boneAi->waitTimer = throws->wait[throwIndex];
    if (boneAi->waitTimer != 0)
    {
        steps->now = dry_bones_wait_throw;
        enemy->u.enemy.body->ai.steps.afterWait = dry_bones_throw_bone;
    }
    else
    {
        boneAi->state = boneAi->nextState;
        boneAi->state(room, enemy);
    }
}

/* Runs the throw. If the bone would start inside a wall it is put away and the Dry Bones wanders on. */
void dry_bones_throw(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *bone = enemy->u.enemy.body;

    room_entry_or_bro(room, ROOM_ACTIVE_BRO);
    if (enemy_body_blocked(room, bone, bone->posX, bone->posY, bone->posZ + bone->zOffset, 1, NULL) != 0)
    {
        obj_set_visible(bone, 0);
        obj_set_active(bone, 0);
        enemy->state = OBJ_STATE_TURN_WALK;
        obj_set_dir_anim(enemy, enemy->dir >> 1, 0);
        enemy->ai.state = dry_bones_enter_wander;
    }
    else
    {
        dry_bones_throw_bone(room, enemy, &enemy->ai.steps);
        enemy->ai.state = enemy_run_until_ready;
        enemy->ai.nextState = dry_bones_enter_wander;
    }
}

/* Throws the bone in the direction it faces; the throw has a random length. */
void dry_bones_throw_bone(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *bone = enemy->u.enemy.body;
    struct FieldObj *bro = room_entry_or_bro(room, ROOM_ACTIVE_BRO);
    s32 dist;
    s32 x;
    s32 y;

    dist = SQRT((bro->posX - bone->posX) / 4 * (bro->posX - bone->posX) / 4 +
                (bro->posY - bone->posY) / 4 * (bro->posY - bone->posY) / 4);
    y = bone->ai.params.wander.length[RANDOM(2)];
    x = ((bro->posX - bone->posX) << 6) / dist * y + bone->posX;
    y = ((bro->posY - bone->posY) << 6) / dist * y + bone->posY;
    enemy_start_boomerang(bone, MOVE_ABSOLUTE, x, y);
    enemy_boomerang_step(bone);

    bone->stoppedByTiles = 1;

    bone->shadowKind = 1;
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = dry_bones_fly_bone;
}

/* Flies the bone out and back. A wall turns it round. */
void dry_bones_fly_bone(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *bone = enemy->u.enemy.body;
    s16 speed;

    if (HIT_TILE(bone))
    {
        bone->moveStepX += bone->gravity;
        speed = bone->moveStepX;
        bone->moveStepX = -speed;
        bone->stoppedByTiles = 0;
    }
    if (enemy_check_move(room, bone) == 1)
    {
        enemy_boomerang_step(bone);
    }
    else
    {
        steps->now = dry_bones_catch_bone;
        bone->activeOffscreen = 0;
    }
}

/* As dry_bones_wander, for a Dry Bones that only goes for a bro in its zone. */
void dry_bones_zone_wander(struct Room *room, struct FieldObj *enemy)
{
    struct EnemySteps *steps = &enemy->ai.steps;
    u8 broIndex;

    steps->now(room, enemy, steps);
    if (enemy->ai.timer == 0)
    {
        if (find_active_entry(room, &broIndex))
        {
            s16 box[BOX_SIZE];
            struct FieldObj *bro = room_entry(room, broIndex);
            const struct HuntSensor *sensor = enemy->ai.sensor;

            TILE_BOX_TO_PIXELS(box, sensor->zone);
            if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0))
            {
                const struct HuntParams *params = enemy->ai.rec;

                ENEMY_BOX_TO_PIXELS(box, params->sight);
                if (TOUCHES_BOX(box, enemy, bro))
                {
                    enemy->ai.ready = 0;
                    enemy->ai.busy = 1;
                    enemy->ai.state = enemy_run_until_ready;
                    enemy->ai.nextState = dry_bones_zone_throw;
                    steps->now = dry_bones_ready_bone;
                    return;
                }
            }
        }
    }
    else
    {
        enemy->ai.timer--;
    }
}

/* As dry_bones_throw, and stops when the bro has left the zone or its sight. */
void dry_bones_zone_throw(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *bone = enemy->u.enemy.body;
    u8 broIndex;

    room_entry_or_bro(room, ROOM_ACTIVE_BRO);
    if (!enemy_body_blocked(room, bone, bone->posX, bone->posY, bone->posZ + bone->zOffset, 1, NULL) &&
        find_active_entry(room, &broIndex))
    {
        s16 box[BOX_SIZE];
        struct FieldObj *bro = room_entry(room, broIndex);
        const struct HuntSensor *sensor = enemy->ai.sensor;

        TILE_BOX_TO_PIXELS(box, sensor->zone);
        if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0))
        {
            const struct HuntParams *params = enemy->ai.rec;

            ENEMY_BOX_TO_PIXELS(box, params->sight);
            if (TOUCHES_BOX(box, enemy, bro))
            {
                dry_bones_throw_bone(room, enemy, &enemy->ai.steps);
                enemy->ai.state = enemy_run_until_ready;
                enemy->ai.nextState = dry_bones_zone_enter_wander;
                return;
            }
        }
    }
    obj_set_visible(bone, 0);
    obj_set_active(bone, 0);
    enemy->state = OBJ_STATE_TURN_WALK;
    obj_set_dir_anim(enemy, enemy->dir >> 1, 0);
    ai->state = dry_bones_zone_enter_wander;
}

void dry_bones_zone_enter_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, PARAM_INDEX(struct HuntParams, lookInterval));
    enemy_load_packed_wander(enemy->u.enemy.body, PARAM_INDEX(struct HuntParams, chase));
    enemy->ai.state = dry_bones_zone_wander;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    dry_bones_zone_wander(room, enemy);
}

/* Behaviour 15: a Dry Bones that only goes for a bro in its zone. */
void dry_bones_zone_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->u.enemy.body->allowsActions = 0;
    enemy->moveStopsAtObjs = 1;
    dry_bones_zone_enter_wander(room, enemy);
}

/* Takes the bone back once the animation shows the hand closing: the bone disappears. */
void dry_bones_catch_bone(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *bone = enemy->u.enemy.body;
    u8 frame = bone->sprite->frame;

    if (frame == (enemy->dir >> 1))
    {
        enemy->allowsActions = 1;
        obj_set_visible(bone, 0);
        obj_set_active(bone, 0);
        bone->shadowKind = 0;
        enemy->state = OBJ_STATE_TURN_WALK;
        obj_set_dir_anim(enemy, enemy->dir >> 1, 0);
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;
    }
}

void dry_bones_enter_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, PARAM_INDEX(struct HuntParams, lookInterval));
    enemy_load_packed_wander(enemy->u.enemy.body, PARAM_INDEX(struct HuntParams, chase));
    enemy->ai.state = dry_bones_wander;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    dry_bones_wander(room, enemy);
}

/* Behaviour 14: a Dry Bones. */
void dry_bones_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->u.enemy.body->allowsActions = 0;
    enemy->u.enemy.body->stoppedByTiles = 1;
    enemy->moveStopsAtObjs = 1;
    dry_bones_enter_wander(room, enemy);
}

void beanie_zone_enter_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, PARAM_INDEX(struct HuntParams, lookInterval));
    enemy->ai.state = beanie_zone_wander;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    beanie_zone_wander(room, enemy);
}

/* Behaviour 13: a Beanie that only goes for a bro in its zone. */
void beanie_zone_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->moveStopsAtObjs = 1;
    beanie_zone_enter_wander(room, enemy);
}

/* Dashes at the bro. After that it either lies down for a while (glideChance percent) or wanders on. */
void beanie_dash(struct Room *room, struct FieldObj *enemy)
{
    struct EnemySteps *steps = &enemy->ai.steps;

    steps->now(room, enemy, steps);
    if (enemy->ai.ready)
    {
        if (RANDOM(100) < (u32)((const struct BeanieParams *)enemy->ai.rec)->glideChance)
        {
            enemy_load_waits(enemy, PARAM_INDEX(struct BeanieParams, glideWait));
            steps->now = beanie_start_rest;
            enemy->ai.steps.next = beanie_start_rest;
            enemy->ai.state = beanie_rest;
        }
        else
        {
            enemy->ai.state = enemy->ai.nextState;
        }
    }
}

/* Loads the parameters of the chase and changes to ai.nextState. */
void beanie_enter_chase(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_packed_wander(enemy, PARAM_INDEX(struct HuntParams, chase));
    enemy->ai.state = enemy->ai.nextState;
    enemy->ai.steps.now = enemy_start_notice;
    enemy->ai.steps.next = enemy_start_notice;
    enemy->state = OBJ_STATE_PLAY;
    enemy->ai.state(room, enemy);
}

void beanie_enter_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, PARAM_INDEX(struct HuntParams, lookInterval));
    enemy->ai.state = beanie_wander;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    beanie_wander(room, enemy);
}

/* Behaviour 12: a Beanie. */
void beanie_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->moveStopsAtObjs = 1;
    beanie_enter_wander(room, enemy);
}

/* Lies on the ground, then walks back to where the dash started. */
void beanie_rest(struct Room *room, struct FieldObj *enemy)
{
    struct EnemySteps *steps = &enemy->ai.steps;

    steps->now(room, enemy, steps);
    if (enemy->ai.ready)
    {
        enemy_load_packed_wander(enemy, PARAM_INDEX(struct BeanieParams, glide));
        steps->now = beanie_start_return;
        enemy->ai.steps.next = beanie_start_return;
        enemy->ai.state = enemy_run_until_ready;
    }
}

/* Unused enemy that hovers, looks for a bro around it and drifts away upwards. The box is built in 24.8
 * fixed point but compared in pixels, so it can not work. */
void hoverer_look(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    u8 broIndex;

    if (!find_active_entry(room, &broIndex))
    {
        steps->now = enemy_start_wander_move;
    }
    else
    {
        struct FieldObj *bro = room_entry(room, broIndex);

        CpuFill16(0, box, sizeof(box));
        box[BOX_LEFT] = enemy->posX - CELLS(2);
        box[BOX_TOP] = enemy->posY - CELLS(2);
        box[BOX_RIGHT] = enemy->posX + CELLS(2);
        box[BOX_BOTTOM] = enemy->posY + CELLS(2);
        if (!point_in_box(box, bro, BOX_ANY_HEIGHT, 0))
        {
            steps->now = enemy_start_wander_move;
        }
        else
        {
            steps->now = hoverer_wait;
            enemy->animSpeed = 0x7F;
            enemy->ai.timer = 120;
            enemy->ai.ready = 0;
            enemy->ai.busy = 1;
        }
    }
}

/* Waits in the ground until the active bro is in its zone. */
void sworm_wait_hidden(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 *edge = enemy->ai.sensor;
    u8 broIndex;

    if (find_active_entry(room, &broIndex))
    {
        struct FieldObj *bro = room_entry(room, broIndex);
        s16 box[BOX_SIZE];

        TILE_EDGES_TO_PIXELS(box, edge);
        if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0))
        {
            steps->now = sworm_try_appear;
            enemy->ai.ready = 0;
            enemy->ai.busy = 1;
        }
    }
}

/* Picks a spot near the bro. If nothing is in the way there the Sworm turns to the bro and starts to rise,
 * else it tries again. */
void sworm_try_appear(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    u16 hitFlags;
    s32 floor;
    s32 underside;
    s32 top;
    s32 quarterX;
    s32 quarterY;
    s32 x;
    s32 y;

    sworm_pick_spot(enemy, room_entry_or_bro(room, ROOM_ACTIVE_BRO));
    hitFlags = 0;

    quarterX = (PIXELS(enemy->ai.vecX) - enemy->posX) / 4;
    quarterY = (PIXELS(enemy->ai.vecY) - enemy->posY) / 4;
    enemy->ai.moveFrames = SQRT(quarterX * quarterX + quarterY * quarterY) << 2;
    enemy->ai.waitTimer = enemy->ai.params.wander.wait[enemy->ai.index];

    enemy->posX = x = PIXELS(enemy->ai.vecX);
    enemy->posY = y = PIXELS(enemy->ai.vecY);
    enemy->posZ = -1;
    enemy->zOffset = 0;

    TILE_QUERY_CONST(room->map, x, y, &floor, &underside, &top, (u8)0, (u8)1);
    enemy->posZ = floor;
    if (enemy_body_blocked(room, enemy, enemy->posX, enemy->posY, floor + enemy->zOffset, 1, &hitFlags) == 0)
    {
        if ((u8)OBJ_CALL(enemy, stopAtTiles) == 0 && (((u8)hitFlags ^ 1) & 1) != 0 &&
            enemy_on_buried_luigi(room, enemy, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset) == 0)
        {
            obj_set_dir_anim(enemy, 0xC, 0);
            enemy->state = OBJ_STATE_PLAY;
            enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            obj_set_visible(enemy, 1);
            obj_settle_on_tiles(enemy, 1);
            enemy->updateLevels = 1;
            enemy->activeOffscreen = 1;
            steps->now = sworm_rise;
            return;
        }
    }
    if (ai->waitTimer != 0)
    {
        steps->now = enemy_wait;
    }
    else
    {
        steps->now = steps->next;
        ai->ready = 1;
        ai->busy = 0;
    }
}

/* Rises from the ground facing the bro. */
void sworm_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct Sprite *sprite = enemy->sprite;

    if (sprite->flags.bits.animDone)
    {
        struct FieldObjAi *ai = &enemy->ai;
        struct FieldObj *bro = room_entry_or_bro(room, ROOM_ACTIVE_BRO);

        enemy->dir = vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY);
        obj_set_dir_anim(enemy, enemy->dir / 2, 0);
        enemy->solidToBros = 1;
        enemy->stoppedByBros = 1;
        enemy->touchable = 1;
        enemy->savedSolidToBros = 1;
        sprite->flags.bits.mode = ANIM_HOLD_LAST;
        sprite->flags.bits.animDone = 0;
        ai->timer = 0;
        steps->now = sworm_stand;
        sworm_stand(room, enemy, steps);
    }
}

/* Stands for one of the four hold times with its hitbox at full height, then sinks. */
void sworm_stand(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct Sprite *sprite = enemy->sprite;

    if (enemy->ai.timer == 0)
    {
        if (sprite->flags.bits.animDone)
        {
            obj_set_dir_anim(enemy, (enemy->dir >> 1) + 4, 0);
            enemy->ai.timer = enemy->ai.params.orbit.holdTimes[RANDOM(4)];
            sprite->flags.bits.animDone = 0;
            if (enemy->ai.timer != 0)
            {
                sprite->flags.bits.mode = ANIM_LOOP;
                return;
            }
        }
        else
        {
            if (sprite->animTime > 0x7F)
            {
                enemy->boxHeight = 0x14;
            }
            else if (sprite->animTime > 0x3F)
            {
                enemy->boxHeight = 0xC;
            }
            return;
        }
    }
    else if (--enemy->ai.timer != 0)
    {
        return;
    }
    obj_set_dir_anim(enemy, (enemy->dir >> 1) + 8, 0);
    sprite->flags.bits.mode = ANIM_HOLD_LAST;
    sprite->flags.bits.animDone = 0;
    steps->now = sworm_sink;
    sworm_sink(room, enemy, steps);
}

/* Sinks into the ground; its hitbox shrinks along. */
void sworm_sink(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->flags.bits.animDone)
    {
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        enemy->activeOffscreen = 0;
        obj_set_visible(enemy, 0);
        if (enemy->ai.waitTimer != 0)
        {
            steps->now = enemy_wait;
        }
        else
        {
            steps->now = steps->next;
            enemy->ai.thread.flags &= 0xFFFF ^ FIELD_SCRIPT_BEHAVE;
            enemy->ai.ready = 1;
            enemy->ai.busy = 0;
        }
    }
    else if (enemy->sprite->animTime > 0x7F)
    {
        enemy->solidToBros = 0;
        enemy->stoppedByBros = 0;
        enemy->touchable = 0;
        enemy->savedSolidToBros = 0;
        enemy->boxHeight = 4;
    }
    else if (enemy->sprite->animTime > 0x3F)
    {
        enemy->boxHeight = 0xC;
    }
}

/* Behaviour 16: a Sworm. */
void sworm_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 0;
    enemy->allowsActions = 0;
    enemy->stopsBuried = 1;
    enemy->solidToBros = 0;
    enemy->stoppedByBros = 0;
    enemy->touchable = 0;
    enemy->boxHeight = 4;
    obj_set_visible(enemy, 0);
    sworm_enter_hidden(room, enemy);
}

/* Waits, then drifts away. */
void hoverer_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (--enemy->ai.timer == 0)
    {
        enemy->animSpeed = 0x7F;
        steps->now = hoverer_leave;
    }
}

void hoverer_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->moveStopsAtObjs = 1;
    hoverer_enter_wander(room, enemy);
}

void sworm_enter_hidden(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    sworm_load_orbit(enemy, 9);
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = sworm_wait_hidden;
    enemy->ai.steps.next = sworm_wait_hidden;
    enemy->ai.steps.afterWait = sworm_wait_hidden;
    enemy_run(room, enemy);
}

void hoverer_leave(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->posY -= 0x40;
}

void hoverer_enter_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    enemy_load_bob(enemy, 0xB);
    enemy_load_area_tiles(enemy, 0);
    enemy->ai.state = enemy_run_bobbing;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy_run_bobbing(room, enemy);
}

/* Starts a wandering move near the bro. */
void troopea_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u16 speed;
    u16 dist;

    enemy->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    speed = RANDOM_OF(wander->speed, 4);
    dist = RANDOM_OF(wander->length, 2);
    enemy_wander_to(room, enemy, enemy_target_bro(room), dist, speed, wander->stepXChance,
                    wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    steps->now = troopea_wander;
}

/* Wanders and looks for the active bro every lookInterval frames, in its sight and, if it has one, in its
 * zone. */
void troopea_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &ai->params.wander;
    const struct TroopeaParams *rec = enemy->ai.rec;
    struct FieldObj *bro;

    if (enemy->ai.timer == 0)
    {
        if (troopea_sees_bro(room, enemy, &bro))
        {
            s16 box[BOX_SIZE];
            if (((const struct GuardSensor *)enemy->ai.sensor)->hasZone == 0)
            {
                steps->now = troopea_notice;
                return;
            }
            enemy_load_box(box, enemy, BOX_IN_PARAMS | BOX_U16, OFFSET_OF(struct GuardSensor, zone));
            if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0))
            {
                steps->now = troopea_notice;
                return;
            }
        }
        ai->timer = rec->lookInterval;
    }
    else
    {
        enemy->ai.timer--;
    }
    if (enemy_move_step_2(enemy) == 0)
    {
        ai->waitTimer = RANDOM_OF(wander->wait, 4);
        steps->now = enemy_wait;
        steps->afterWait = troopea_start_wander;
    }
}

/* Has seen a bro: picks one of the four moods and starts to go into its shell. */
void troopea_notice(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct TroopeaParams *rec = enemy->ai.rec;

    enemy->ai.index = RANDOM(4);
    enemy->sprite->animSpeed = OF_MOOD(rec->noticeAnimSpeed, &enemy->ai);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    sprite_set_anim(enemy->sprite, 3, 0, NULL, 0);
    sprite_step_anim(enemy->sprite);
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    steps->now = troopea_notice_wait;
}

/* In its shell: waits noticeTime frames, then dashes. */
void troopea_ready_dash(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct TroopeaParams *rec = enemy->ai.rec;

    enemy->sprite->animSpeed = OF_MOOD(rec->noticeAnimSpeed, &enemy->ai);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    sprite_set_anim(enemy->sprite, 4, 0, NULL, 0);
    sprite_step_anim(enemy->sprite);
    enemy->ai.waitTimer = OF_MOOD(rec->noticeTime, &enemy->ai);
    steps->now = enemy_wait;
    steps->afterWait = troopea_start_dash;
}

/* Walks back to its home. */
void troopea_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct TroopeaParams *rec = enemy->ai.rec;
    u32 speed;

    enemy->heading = vector_heading(enemy->ai.homeX - enemy->posX, enemy->ai.homeY - enemy->posY);
    enemy->sprite->animSpeed = OF_MOOD(rec->homeAnimSpeed, ai);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    obj_set_dir_anim(enemy, DIV(vector_dir8(ai->homeX - enemy->posX, ai->homeY - enemy->posY), 2), 0);
    speed = OF_MOOD(rec->homeSpeed, ai);
    enemy_start_move(enemy, ai->homeX, ai->homeY, speed, MOVE_ABSOLUTE);
    steps->now = troopea_return;
}

/* Behaviour 24: a Paratroopea or Scaratroopea. One with onGround starts sitting on the ground. */
void paratroopea_start(struct Room *room, struct FieldObj *enemy)
{
    const struct ParatroopeaParams *rec = enemy->ai.rec;
    const struct ParatroopeaSensor *sensor = enemy->ai.sensor;

    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    /* hover base: ground z plus the current height above it */
    enemy->pivotZ = enemy->posZ + enemy->zOffset;
    enemy->arcPos = 0;
    enemy->arcStep = rec->hover.bobSpeed;
    enemy->ai.timer = 0;
    if (sensor->onGround == 1)
    {
        enemy->ai.state = enemy_run;
        enemy->ai.steps.now = paratroopea_sit;
    }
    else
    {
        enemy->ai.state = paratroopea_run;
        enemy->ai.steps.now = paratroopea_start_wander;
    }
}

/* Runs the current step and lets the Paratroopea hover and bob, except while it strikes, falls or climbs. */
void paratroopea_run(struct Room *room, struct FieldObj *enemy)
{
    const struct ParatroopeaParams *params = enemy->ai.rec;
    EnemyStep current;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    current = enemy->ai.steps.now;
    if (current != paratroopea_start_fall && current != paratroopea_fall &&
        current != paratroopea_start_rise && current != paratroopea_rise &&
        current != paratroopea_start_strike && current != paratroopea_strike &&
        current != paratroopea_start_climb && current != paratroopea_climb)
    {
        ENEMY_BOB(enemy, params->hover);
        ENEMY_KEEP_HEIGHT(enemy, params->hover);
    }
}

/* Starts a wandering move near the bro. */
void paratroopea_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u16 speed;
    u16 dist;
    struct FieldObj *bro;

    enemy->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    enemy->state = OBJ_STATE_TURN_PLAY;
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy), 0);
    bro = enemy_target_bro(room);
    speed = RANDOM_OF(wander->speed, 4);
    dist = RANDOM_OF(wander->length, 2);
    enemy_wander_to(room, enemy, bro, dist, speed, wander->stepXChance, wander->stepYChance,
                    BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    steps->now = paratroopea_wander;
}

/* Wanders and looks for a bro every lookInterval frames; one in sight is attacked. */
void paratroopea_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct ParatroopeaParams *params = enemy->ai.rec;

    if (enemy->ai.timer == 0)
    {
        if (enemy_bro_in_sight(room, enemy))
        {
            steps->now = paratroopea_start_rise;
            return;
        }
        enemy->ai.timer = params->lookInterval;
    }
    else
    {
        enemy->ai.timer--;
    }
    if (enemy_move_step_4(enemy))
        return;
    ai->waitTimer = RANDOM_OF(wander->wait, 4);
    steps->now = enemy_wait;
    steps->afterWait = paratroopea_start_wander;
}

/* How far apart two places are along one axis */
static inline s32 axis_length(s32 delta)
{
    if (delta < 0)
        delta = -delta;
    return delta;
}

/* Rises for its attack, to one of four heights above the bro and turned to them. Where it began is kept for the
 * way back. */
void paratroopea_start_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 relative = TRUE;
    struct FieldObjAi *ai = &enemy->ai;
    const struct ParatroopeaParams *params = enemy->ai.rec;
    s32 broZ;
    s32 enemyZ;
    s32 cells;
    s32 rise;
    s32 dx;
    s32 dy;
    s32 lengthX;
    s32 lengthY;
    struct FieldObj *bro = enemy_target_bro(room);

    ai->index = RANDOM(4);
    cells = OF_MOOD(((const struct ParatroopeaParams *)ai->rec)->riseHeight, ai);

    broZ = bro->posZ + bro->zOffset;
    enemyZ = enemy->posZ + enemy->zOffset;
    if (enemyZ > broZ)
    {
        rise = CELLS(cells);
    }
    else
    {
        rise = broZ + CELLS(cells) - enemyZ;
    }

    enemy_start_move_xyz(enemy, 0, 0, rise,
                         OF_MOOD(((const struct ParatroopeaParams *)ai->rec)->riseSpeed, ai), relative);

    dx = bro->posX - enemy->posX;
    lengthX = axis_length(dx);
    dy = bro->posY - enemy->posY;
    lengthY = axis_length(dy);

    if (lengthX > lengthY)
    {
        if (dx >= 0)
            enemy->dir = DIR8_RIGHT;
        else
            enemy->dir = DIR8_LEFT;
    }
    else if (dy >= 0)
        enemy->dir = DIR8_DOWN;
    else
        enemy->dir = DIR8_UP;

    enemy->state = OBJ_STATE_PLAY;
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy), 0);

    enemy->sprite->animSpeed = OF_MOOD(params->riseAnimSpeed, ai);

    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    ai->homeZ = enemy->posZ;
    ai->homeZOffset = enemy->zOffset;
    steps->now = paratroopea_rise;
}

/* Aims at where the bro will be in 16 frames and drops on them. If it is not above the bro it rises again. */
void paratroopea_start_strike(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct ParatroopeaParams *params = enemy->ai.rec;
    u16 speed;

    struct FieldObj *bro = enemy_target_bro(room);

    ai->homeZ = enemy->posZ;
    ai->homeZOffset = enemy->zOffset;
    if (enemy->posZ + enemy->zOffset <= bro->posZ + bro->zOffset)
    {
        steps->now = paratroopea_start_climb;
        return;
    }
    switch (DIV(enemy->dir, 2))
    {
    case 0:
        if (enemy->posY <= bro->posY)
        {
            steps->now = paratroopea_start_climb;
            return;
        }
        break;
    case 1:
        if (enemy->posX >= bro->posX)
        {
            steps->now = paratroopea_start_climb;
            return;
        }
        break;
    case 2:
        if (enemy->posY >= bro->posY)
        {
            steps->now = paratroopea_start_climb;
            return;
        }
        break;
    case 3:
        if (enemy->posX <= bro->posX)
        {
            steps->now = paratroopea_start_climb;
            return;
        }
        break;
    }
    speed = OF_MOOD(((const struct ParatroopeaParams *)ai->rec)->strikeSpeed, ai);
    {
        s32 targetX = bro->posX + bro->speedX * 16;
        s32 targetY = bro->posY + bro->speedY * 16;
        s32 dx;
        s32 dy;
        s32 lengthX;

        enemy_start_move(enemy, targetX, targetY, speed, MOVE_ABSOLUTE);
        enemy->speedX /= 2;
        enemy->speedY /= 2;
        enemy_start_leap_z(enemy, bro->posZ + bro->zOffset, speed, 0, ai->homeZ + ai->homeZOffset);
        dx = targetX - enemy->posX;
        lengthX = axis_length(dx);
        dy = targetY - enemy->posY;
        if (lengthX > axis_length(dy))
        {
            if (dx >= 0)
                enemy->dir = DIR8_RIGHT;
            else
                enemy->dir = DIR8_LEFT;
        }
        else if (dy >= 0)
            enemy->dir = DIR8_DOWN;
        else
            enemy->dir = DIR8_UP;
    }
    obj_set_dir_anim(enemy, obj_dir(enemy) >> 1, 0);
    enemy->sprite->animSpeed = OF_MOOD(params->strikeAnimSpeed, ai);
    steps->now = paratroopea_strike;
}

/* What obj_tile_heights finds in the way: `floor` is the height of the ground there, `underside` and `top` those of
 * a block above it (NO_HEIGHT: there is none). */
#define IS_ENDLESS_WALL(floor, underside, top) \
    ((floor) == ENDLESS_HEIGHT && (underside) == NO_HEIGHT && (top) == NO_HEIGHT)
#define IS_FILLED_FROM(height, floor, underside, top) \
    ((floor) == (height) && (underside) == (height) && (top) == ENDLESS_HEIGHT)

/* Flies down at the bro; at the height of their feet it climbs again. If it bumps into something on the way it may
 * fall to the ground: in the cases below `break` lets it fall and `return` lets it fly on. Which tiles stop it depends
 * on the room. */
void paratroopea_strike(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 floor;
    s32 underside;
    s32 top;
    struct MapTile *tile;

    if (enemy_leap_z_step(enemy) == 0)
    {
        enemy->arcPos = 0;
        enemy->pivotZ = enemy->posZ + enemy->zOffset;
        steps->now = paratroopea_start_climb;
        return;
    }
    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;
    switch (obj_dir(enemy))
    {
    case DIR8_UP:
        if (!(OBJ_CALL(enemy, stopAtTiles) & OBJ_SIDE_UP))
            return;
        {
            s32 x = DIV(enemy->posX, 0x1000);
            s32 y = DIV(enemy->posY, 0x1000);

            y--;
            tile = obj_tile_heights(enemy, x, y, &floor, &underside, &top);
        }
        if (room->room == 0x81)
        {
            if (IS_ENDLESS_WALL(floor, underside, top))
            {
                if (enemy->posY >= PIXELS(629))
                    return;
                if (enemy->posX <= PIXELS(10))
                    return;
            }
            if (tile->openTop)
                break;
        }
        if (room->room == 0x83)
        {
            if (!paratroopea_can_land(room, enemy, floor, underside, top))
                return;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top) && enemy->posX <= CELLS(8))
                break;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top) && enemy->posZ + enemy->zOffset <= CELLS(2))
                break;
            if (enemy->posY >= PIXELS(620) && enemy->posZ + enemy->zOffset <= CELLS(2))
                break;
            if (enemy->posX >= PIXELS(412) && enemy->posZ + enemy->zOffset <= CELLS(3))
                break;
        }
        else if (room->room == 0x157 || room->room == 0x16D)
        {
            if (IS_ENDLESS_WALL(floor, underside, top))
                return;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top) && enemy->zOffset <= PIXELS(8))
                break;
            if (room->room == 0x16D && floor >= 0 && underside == NO_HEIGHT && top == NO_HEIGHT)
            {
                if (enemy->zOffset <= PIXELS(12))
                    break;
                return;
            }
        }
        else if (room->room == 0x165 || room->room == 0x170 || room->room == 0x171)
        {
            if (IS_ENDLESS_WALL(floor, underside, top))
                return;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top))
                break;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top))
            {
                /* never reached, the test is the same as the one before */
                if (enemy->zOffset <= CELLS(3))
                    break;
            }
            else if (IS_FILLED_FROM(CELLS(4), floor, underside, top))
                break;
        }
        else if (room->room == 0x16B)
        {
            if (IS_ENDLESS_WALL(floor, underside, top))
                return;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top))
                break;
        }
        if (!(((floor != 0 && underside != 0) || (floor == 0 && underside == 0)) && top == ENDLESS_HEIGHT))
            break;
        return;
    case DIR8_RIGHT:
        if (!(OBJ_CALL(enemy, stopAtTiles) & OBJ_SIDE_RIGHT))
            return;
        {
            s32 x = DIV(enemy->posX, 0x1000);
            s32 y;

            x++;
            y = DIV(enemy->posY, 0x1000);
            tile = obj_tile_heights(enemy, x, y, &floor, &underside, &top);
        }
        if (room->room == 0x7A && enemy->posX >= PIXELS(708))
            return;
        if (room->room == 0x81)
        {
            if (IS_ENDLESS_WALL(floor, underside, top))
            {
                if (enemy->posY >= PIXELS(629))
                    return;
                if (enemy->posX <= PIXELS(10))
                    return;
            }
            if (tile->openTop)
                break;
        }
        if (room->room == 0x83)
        {
            if (enemy->posX >= PIXELS(412) && enemy->posZ + enemy->zOffset <= CELLS(3))
                break;
        }
        else if (room->room == 0x157 || room->room == 0x16D)
        {
            if (IS_ENDLESS_WALL(floor, underside, top))
                return;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top) && enemy->zOffset <= PIXELS(8))
                break;
            if (room->room == 0x16D && floor >= 0 && underside == NO_HEIGHT && top == NO_HEIGHT)
            {
                if (enemy->zOffset <= PIXELS(12))
                    break;
                return;
            }
        }
        else if (room->room == 0x165 || room->room == 0x170 || room->room == 0x171)
        {
            if (IS_ENDLESS_WALL(floor, underside, top))
                return;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top))
                break;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top))
            {
                /* never reached, the test is the same as the one before */
                if (enemy->zOffset <= CELLS(3))
                    break;
            }
            else if (IS_FILLED_FROM(CELLS(4), floor, underside, top))
                break;
        }
        else if (room->room == 0x16B)
        {
            if (IS_ENDLESS_WALL(floor, underside, top))
                return;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top))
                break;
        }
        if (!(((floor != 0 && underside != 0) || (floor == 0 && underside == 0)) && top == ENDLESS_HEIGHT))
            break;
        return;
    case DIR8_DOWN:
        if (!(OBJ_CALL(enemy, stopAtTiles) & OBJ_SIDE_DOWN))
            return;
        {
            s32 x = DIV(enemy->posX, 0x1000);
            s32 y = DIV(enemy->posY, 0x1000);

            y++;
            tile = obj_tile_heights(enemy, x, y, &floor, &underside, &top);
        }
        if (room->room == 0x81)
        {
            if (IS_ENDLESS_WALL(floor, underside, top))
            {
                if (enemy->posY >= PIXELS(629))
                    return;
                if (enemy->posX <= PIXELS(10))
                    return;
            }
            if (tile->openTop)
                break;
        }
        if (room->room == 0x83)
        {
            if (!paratroopea_can_land(room, enemy, floor, underside, top))
                return;
            if (enemy->posY >= PIXELS(620) && enemy->posZ + enemy->zOffset <= CELLS(2))
                break;
            if (enemy->posX >= PIXELS(412) && enemy->posZ + enemy->zOffset <= CELLS(3))
                break;
        }
        else if (room->room == 0x157 || room->room == 0x16D)
        {
            if (IS_ENDLESS_WALL(floor, underside, top))
                return;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top) && enemy->zOffset <= PIXELS(8))
                break;
            if (room->room == 0x16D && floor >= 0 && underside == NO_HEIGHT && top == NO_HEIGHT)
            {
                if (enemy->zOffset <= PIXELS(12))
                    break;
                return;
            }
        }
        else if (room->room == 0x165 || room->room == 0x170 || room->room == 0x171)
        {
            if (IS_ENDLESS_WALL(floor, underside, top))
                return;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top))
                break;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top))
            {
                /* never reached, the test is the same as the one before */
                if (enemy->zOffset <= CELLS(3))
                    break;
            }
            else if (IS_FILLED_FROM(CELLS(4), floor, underside, top))
                break;
        }
        else if (room->room == 0x16B)
        {
            if (IS_ENDLESS_WALL(floor, underside, top))
                return;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top))
                break;
        }
        if (((floor != 0 && underside != 0) || (floor == 0 && underside == 0)) && top == ENDLESS_HEIGHT)
            return;
        {
            s32 x = DIV(enemy->posX, 0x1000);
            s32 y;

            x--;
            y = DIV(enemy->posY, 0x1000);
            y++;
            obj_tile_heights(enemy, x, y, &floor, &underside, &top);
        }
        if (IS_FILLED_FROM(CELLS(14), floor, underside, top))
            return;
        {
            s32 x = DIV(enemy->posX, 0x1000);
            s32 y;

            x++;
            y = DIV(enemy->posY, 0x1000);
            y++;
            obj_tile_heights(enemy, x, y, &floor, &underside, &top);
        }
        if (IS_FILLED_FROM(CELLS(14), floor, underside, top))
            return;
        break;
    case DIR8_LEFT:
        if (!(OBJ_CALL(enemy, stopAtTiles) & OBJ_SIDE_LEFT))
            return;
        {
            s32 x = DIV(enemy->posX, 0x1000);

            x--;
            tile = obj_tile_heights(enemy, x, DIV(enemy->posY, 0x1000), &floor, &underside, &top);
        }
        if (room->room == 0x81)
        {
            if (IS_ENDLESS_WALL(floor, underside, top))
            {
                if (enemy->posY >= PIXELS(629))
                    return;
                if (enemy->posX <= PIXELS(10))
                    return;
            }
            if (tile->openTop)
                break;
        }
        if (room->room == 0x83)
        {
            if (!paratroopea_can_land(room, enemy, floor, underside, top))
                return;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top))
            {
                if (enemy->posX <= CELLS(5))
                    break;
                if (enemy->posY >= PIXELS(620) && enemy->posZ + enemy->zOffset <= CELLS(2))
                    break;
                if (enemy->posX >= PIXELS(412) && enemy->posZ + enemy->zOffset <= CELLS(3))
                    break;
            }
        }
        else if (room->room == 0x157 || room->room == 0x16D)
        {
            if (IS_ENDLESS_WALL(floor, underside, top))
                return;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top) && enemy->zOffset <= PIXELS(8))
                break;
            if (room->room == 0x16D && floor >= 0 && underside == NO_HEIGHT && top == NO_HEIGHT)
            {
                if (enemy->zOffset <= PIXELS(12))
                    break;
                return;
            }
        }
        else if (room->room == 0x165 || room->room == 0x170 || room->room == 0x171)
        {
            if (IS_ENDLESS_WALL(floor, underside, top))
                return;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top))
                break;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top))
            {
                /* never reached, the test is the same as the one before */
                if (enemy->zOffset <= CELLS(3))
                    break;
            }
            else if (IS_FILLED_FROM(CELLS(4), floor, underside, top))
                break;
        }
        else if (room->room == 0x16B)
        {
            if (IS_ENDLESS_WALL(floor, underside, top))
                return;
            if (IS_FILLED_FROM(CELLS(14), floor, underside, top))
                break;
        }
        if (!(((floor != 0 && underside != 0) || (floor == 0 && underside == 0)) && top == ENDLESS_HEIGHT))
            break;
        return;
    default:
        return;
    }
    steps->now = paratroopea_start_fall;
    steps->next = paratroopea_start_climb;
}

/* Drops onto the bro; it stays on the ground for one of the four waits. */
void paratroopea_start_fall(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct ParatroopeaParams *params = enemy->ai.rec;

    enemy->state = OBJ_STATE_PLAY;
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy) + 4, 0);
    enemy->u.enemy.unk33E_3 = 1;
    enemy->sprite->animSpeed = OF_MOOD(params->fallAnimSpeed, &enemy->ai);
    enemy->ai.waitTimer = *(((const struct ParatroopeaParams *)enemy->ai.rec)->fallWait + RANDOM(4));
    enemy->moveStepZ = ((const struct ParatroopeaParams *)enemy->ai.rec)->fallSpeed[0];
    enemy->gravity = ((const struct ParatroopeaParams *)enemy->ai.rec)->fallGravity[0];
    steps->now = paratroopea_fall;
}

/* Climbs to three cells above the floor. */
void paratroopea_start_climb(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 relative = FALSE;
    s32 floor;
    s32 underside;
    s32 top;

    u16 speed;

    obj_tile_heights(enemy, TO_CELL(enemy->posX), TO_CELL(enemy->posY), &floor, &underside, &top);
    if (top != NO_HEIGHT)
    {
        floor = top;
    }
    speed = RANDOM_OF(((const struct ParatroopeaParams *)enemy->ai.rec)->climbSpeed, 4);
    enemy_start_move_xyz(enemy, enemy->posX, enemy->posY, floor + CELLS(3), speed, relative);
    enemy->state = OBJ_STATE_TURN_PLAY;
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy), 0);
    steps->now = paratroopea_climb;
}

/* Flies back to its home. */
void paratroopea_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct ParatroopeaParams *params = enemy->ai.rec;
    enemy->heading = vector_heading(enemy->ai.homeX - enemy->posX, enemy->ai.homeY - enemy->posY);
    enemy_start_move(enemy, ai->homeX, ai->homeY,
                     *(((const struct ParatroopeaParams *)ai->rec)->homeSpeed + RANDOM(4)), MOVE_ABSOLUTE);
    enemy->state = OBJ_STATE_TURN_PLAY;
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy), 0);
    enemy->sprite->animSpeed = OF_MOOD(params->homeAnimSpeed, ai);
    steps->now = paratroopea_return;
}

/* Whether the active bro is in the enemy's sight. If it has a zone, a bro in there is not seen. */
u8 enemy_bro_in_sight(struct Room *room, struct FieldObj *enemy)
{
    u8 broIndex;
    s16 box[BOX_SIZE];
    struct FieldObj *bro;

    if (!find_active_entry(room, &broIndex))
        return FALSE;

    bro = room_entry(room, broIndex);
    if (((const struct ParatroopeaSensor *)enemy->ai.sensor)->hasZone)
    {
        enemy_load_box(box, enemy, BOX_IN_PARAMS | BOX_U16, 0);
        if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0))
            return FALSE;
    }

    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SightParams, sight));
    if (TOUCHES_BOX(box, enemy, bro))
        return TRUE;
    return FALSE;
}

/* Whether it may come down on the floor that was found: not at a ledge and not left of the room's edge. */
u8 paratroopea_can_land(struct Room *room, struct FieldObj *enemy, s32 floor, s32 underside, s32 top)
{
    switch ((u32)enemy->dir)
    {
    case DIR8_RIGHT:
        if (IS_FILLED_FROM(0, floor, underside, top))
            return 0;
        break;
    case DIR8_LEFT:
        if (IS_ENDLESS_WALL(floor, underside, top))
            return 0;
    case DIR8_UP:
    case DIR8_DOWN:
        if (IS_FILLED_FROM(0, floor, underside, top))
            return 0;
        if (floor == CELLS(2) && underside == NO_HEIGHT && top == underside && enemy->posX <= CELLS(5))
            return 0;
        break;
    }
    return 1;
}

/* Turns to the bro and takes off from the ground, up to the height at which it hovers. */
void paratroopea_take_off(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct ParatroopeaParams *params = enemy->ai.rec;
    struct FieldObj *bro = enemy_target_bro(room);

    obj_set_dir_anim(enemy, (u8)DIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2), 0);
    enemy->moveDestZ = enemy->posZ + enemy->zOffset + CELLS(params->hover.height);
    enemy->sprite->animSpeed = 0x10;
    enemy->state = OBJ_STATE_PLAY;
    steps->now = paratroopea_take_off_rise;
}

/* Behaviour 20: a Sharpea that its Lakipea holds until it throws it. Without a Lakipea it is switched off. */
void sharpea_held_start(struct Room *room, struct FieldObj *enemy)
{
    const struct SharpeaSensor *sensor;
    s8 siblingOffset;

    enemy->u.enemy.startsWithBody = 0;
    sensor = enemy->ai.sensor;
    siblingOffset = sensor->sibling;
    if (!(&room->entries[enemy->index])[siblingOffset]->active)
    {
        obj_set_visible(enemy, 0);
        obj_set_active(enemy, 0);
    }
    else
    {
        enemy->hasShadow = 1;
        obj_set_visible(enemy, 0);
        enemy->allowsActions = 0;
        enemy->ai.state = sharpea_held;
        enemy->ai.steps.next = sharpea_fly;
    }
}

/* Flies where the Lakipea threw it, but not behind a barrier or into a wall, and falls to the ground; then
 * it walks on by itself. */
void sharpea_fly(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    u8 i;
    const struct SharpeaSensor *sensor;
    s32 floor;
    s32 underside;
    s32 top;
    s32 nextX;
    s32 nextY;
    s32 halfWidth;
    s32 cornerDx;
    s32 cornerDy;
    s32 cornerX;
    s32 cornerY;
    u16 vxBits;

    sensor = enemy->ai.sensor;
    nextX = enemy->posX + enemy->speedX;
    nextY = enemy->posY + enemy->speedY;
    if (enemy->moveTime != 0)
    {
        /* it does not cross into a barrier */
        for (i = 0; i < sensor->barrierCount; i++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct SharpeaSensor, barriers[i]));
            if (!IN_BOX(box, enemy->posX, enemy->posY) && IN_BOX(box, nextX, nextY))
            {
                enemy->posX -= enemy->speedX;
                enemy->posY -= enemy->speedY;
                enemy->moveTime = 0;
            }
        }
    }
    /* the corner of its box that goes ahead */
    halfWidth = DIV(enemy->boxWidth, 2);
    cornerDx = enemy->speedX > 0 ? halfWidth : enemy->speedX < 0 ? -halfWidth : 0;
    cornerDy = enemy->speedY > 0 ? 0 : -enemy->boxDepth;
    cornerX = enemy->posX + enemy->speedX + cornerDx;
    cornerY = enemy->posY + enemy->speedY + cornerDy;
    vxBits = enemy->speedX;
    if ((vxBits | (u16)enemy->speedY) != 0 &&
        TILE_QUERY_CONST(enemy->map, cornerX, cornerY, &floor, &underside, &top, (u8)0, (u8)1)->openTop)
    {
        enemy->speedX = 0;
        enemy->speedY = 0;
    }
    enemy_move_step_5(enemy);
    if (enemy_leap_z_step(enemy) == 0)
    {
        enemy->followsFloor = 1;
        enemy->activeOffscreen = 0;
        obj_set_dir_anim(enemy, 0, 0);
        sharpea_start_wander(room, enemy, steps);
    }
}

/* Starts a wandering move near the bro once it is on the ground. */
void sharpea_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s32 floor;
    s32 underside;
    s32 top;
    struct FieldObj *bro;
    u16 speed;
    u16 distance;

    if (obj_tile_heights(enemy, TO_CELL(enemy->posX), TO_CELL(enemy->posY), &floor, &underside, &top)
            ->openTop != 0)
    {
        enemy->ai.bit5 = 1;
        return;
    }
    enemy->state = OBJ_STATE_TURN_PLAY;
    bro = enemy_target_bro(room);
    speed = RANDOM_OF(wander->speed, 4);
    distance = RANDOM_OF(wander->length, 2);
    enemy_wander_to(room, enemy, bro, distance, speed, wander->stepXChance, wander->stepYChance,
                    BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    steps->now = sharpea_wander;
}

/* Wanders, turns round at a barrier and rushes at a bro in sight. */
void sharpea_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct SharpeaParams *params = enemy->ai.rec;
    const struct SharpeaSensor *sensor = enemy->ai.sensor;
    s16 box[BOX_SIZE];
    u8 i;
    struct FieldObj *bro;

    if (sensor->hasBarriers != 0)
    {
        s32 nextX = enemy->posX + enemy->speedX;
        s32 nextY = enemy->posY + enemy->speedY;
        s32 halfWidth = DIV(enemy->boxWidth, 2);

        for (i = 0; i < sensor->barrierCount; i++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct SharpeaSensor, barriers[i]));
            if (IN_BOX(box, nextX, nextY))
            {
                enemy->posX -= enemy->speedX;
                enemy->posY -= enemy->speedY;
                enemy->speedX = -enemy->speedX;
                enemy->speedY = -enemy->speedY;
                steps->now = sharpea_start_wander;
                return;
            }
        }
    }
    bro = enemy_target_bro(room);
    if (ai->timer == 0)
    {
        enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SharpeaParams, sight));
        if (TOUCHES_BOX(box, enemy, bro))
        {
            if (sensor->hasBarriers != 0 && sharpea_behind_barrier(enemy, bro) != 0)
            {
                ai->waitTimer = RANDOM_OF(wander->wait, 4);
                steps->now = enemy_wait;
                steps->afterWait = sharpea_start_wander;
                return;
            }
            steps->now = sharpea_start_rush;
            return;
        }
        ai->timer = params->lookInterval;
    }
    else
    {
        ai->timer--;
    }
    if (enemy_move_step_2(enemy) == 0)
    {
        ai->waitTimer = RANDOM_OF(wander->wait, 4);
        steps->now = enemy_wait;
        steps->afterWait = sharpea_start_wander;
    }
}

/* Picks the height and the speed of its rush and turns to the bro. */
void sharpea_start_rush(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u16 mood;
    const struct SharpeaParams *params;
    u16 speed;
    struct FieldObj *bro;

    enemy->ai.bit4 = 0;
    enemy->followsFloor = 0;
    enemy->hasShadow = 1;
    enemy->ai.index = RANDOM(4);
    mood = enemy->ai.index;
    params = enemy->ai.rec;
    speed = *(params->riseSpeed + mood);
    enemy_start_leap_z(enemy, enemy->posZ + enemy->zOffset + *(params->riseHeight + mood), speed, 0, 0);
    bro = enemy_target_bro(room);
    obj_set_dir_anim(enemy, vector_dir4(bro->posX - enemy->posX, bro->posY - enemy->posY), 7);
    enemy->state = OBJ_STATE_STILL;
    steps->now = sharpea_rush;
}

/* Rushes at the active bro until it has arrived or a barrier is between them. */
void sharpea_rush(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct SharpeaParams *params = enemy->ai.rec;
    const struct SharpeaSensor *sensor = enemy->ai.sensor;
    struct FieldObj *bro;
    u16 behindBarrier;
    u16 speed;

    if (!enemy->ai.bit4)
    {
        if (enemy_leap_z_step(enemy) != 0)
        {
            return;
        }
        bro = enemy_target_bro(room);
        enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
        enemy->state = OBJ_STATE_TURN_WALK;
        behindBarrier = sensor->hasBarriers;
        if (behindBarrier != 0)
        {
            enemy->followsFloor = 1;
            behindBarrier = sharpea_behind_barrier(enemy, bro);
            if (behindBarrier != 0)
            {
                ai->waitTimer = RANDOM_OF(wander->wait, 4);
                steps->now = enemy_wait;
                steps->afterWait = sharpea_start_wander;
                return;
            }
            enemy->sprite->animSpeed = OF_MOOD(params->rushAnimSpeed, ai);
            speed = OF_MOOD(params->rushSpeed, ai);
            enemy_start_move(enemy, bro->posX, bro->posY, speed, (u8)behindBarrier);
        }
        else
        {
            enemy->sprite->animSpeed = OF_MOOD(params->rushAnimSpeed, ai);
            speed = OF_MOOD(params->rushSpeed, ai);
            enemy_start_move(enemy, bro->posX, bro->posY, speed, (u8)behindBarrier);
        }

        ai->bit4 = 1;
    }
    else if (enemy_move_step_5(enemy) == 0)
    {
        enemy->ai.waitTimer = OF_MOOD(params->wait, &enemy->ai);
        steps->now = enemy_wait;
        steps->afterWait = sharpea_start_wander;
    }
}

/* Behaviour 18: a Lakipea. It holds the first of its Sharpeas, the others are switched off. */
void lakipea_start(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct LakipeaParams *params = enemy->ai.rec;
    const struct LakipeaSensor *sensor = enemy->ai.sensor;
    u8 i;

    enemy->u.enemy.startsWithBody = 1;
    for (i = 1; i < sensor->others + 1; i++)
    {
        struct FieldObj *sharpea = (&room->entries[enemy->index])[i];
        sharpea->u.enemy.startsWithBody = 0;
        obj_set_visible(sharpea, 0);
        obj_set_active(sharpea, 0);
    }
    ai->index = RANDOM(4);
    ai->waitTimer = OF_MOOD(params->wait, ai);
    enemy->moveStepX = enemy->moveSpeed = OF_MOOD(params->followSpeed, ai);
    enemy->pivotZ = enemy->posZ + enemy->zOffset;
    enemy->arcPos = 0;
    enemy->arcStep = params->hover.bobSpeed;
    enemy->activeOffscreen = 1;
    enemy->airborne = 1;
    ai->state = lakipea_run;
    ai->steps.now = lakipea_wait_throw;
    ai->steps.extra = lakipea_follow_bro;
}

/* Runs the current step and lets the Lakipea hover and bob; the Sharpea it holds moves along. */
void lakipea_run(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct LakipeaParams *params = enemy->ai.rec;
    u8 broIndex;
    s32 floor;
    s32 underside;
    s32 top;
    u8 i;

    find_active_entry(room, &broIndex);
    ai->steps.extra(room, enemy, &ai->steps);
    ENEMY_BOB(enemy, params->hover);
    if (!TILE_QUERY_CONST(enemy->map, enemy->posX, enemy->posY, &floor, &underside, &top, (u8)0, (u8)1)
             ->openTop)
        ENEMY_KEEP_HEIGHT(enemy, params->hover);

    for (i = 1; i < ((const struct LakipeaSensor *)enemy->ai.sensor)->others + 1; i++)
    {
        struct FieldObj *sharpea = (&room->entries[enemy->index])[i];

        if (sharpea->ai.bit5)
        {
            /* it has landed in a hole: the Lakipea has it again */
            sharpea->ai.state = sharpea_held;
            sharpea->blinkMode = 0;
            obj_set_visible(sharpea, 0);
            obj_place(sharpea, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset, 1, 0);
            sharpea->solidToBros = 0;
            sharpea->touchable = 0;
            sharpea->stoppedByBros = 0;
            sharpea->u.enemy.behaves = 0;
            sharpea->ai.bit5 = 0;
        }
        else if (sharpea->active && sharpea->visible && (sharpea->disabled || sharpea->blinkMode == 2))
        {
            /* it has been beaten */
            sharpea->ai.state = sharpea_held;
            sharpea->blinkMode = 0;
            obj_set_visible(sharpea, 0);
            obj_set_active(sharpea, 0);
            obj_place(sharpea, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset, 1, 0);
            sharpea->solidToBros = 0;
            sharpea->touchable = 0;
            sharpea->stoppedByBros = 0;
            sharpea->u.enemy.behaves = 0;
        }
    }
    ai->steps.now(room, enemy, &ai->steps);
}

/* Waits, then plays the throw. */
void lakipea_wait_throw(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct LakipeaParams *params = enemy->ai.rec;
    if (--enemy->ai.waitTimer == 0)
    {
        enemy->state = OBJ_STATE_TURN_PLAY;
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST; /* play the animation once */
        enemy->sprite->animSpeed = OF_MOOD(params->sendAnimSpeed, &enemy->ai);
        obj_set_dir_anim(enemy, DIV(enemy->dir, 2) + 4, 0);
        steps->now = lakipea_throw_sharpea;
    }
}

/* The way of stepX and stepY in the direction the enemy looks in; returns that direction. */
static inline u8 facing_offset(struct FieldObj *enemy, s32 *dx, s32 *dy, s32 stepX, s32 stepY)
{
    switch (enemy->dir)
    {
    case DIR8_UP:
        *dx = 0;
        *dy = -stepY;
        return 0;
    case DIR8_UP_RIGHT:
        *dx = stepX;
        *dy = -stepY;
        return 1;
    case DIR8_RIGHT:
        *dx = stepX;
        *dy = 0;
        return 2;
    case DIR8_DOWN_RIGHT:
        *dx = stepX;
        *dy = stepY;
        return 3;
    case DIR8_DOWN:
        *dx = 0;
        *dy = stepY;
        return 4;
    case DIR8_DOWN_LEFT:
        *dx = -stepX;
        *dy = stepY;
        return 5;
    case DIR8_LEFT:
        *dx = -stepX;
        *dy = 0;
        return 6;
    case DIR8_UP_LEFT:
        *dx = -stepX;
        *dy = -stepY;
        return 7;
    }
    return 0xFF;
}

static inline u8 active_bro(struct Room *room, u8 *idx)
{
    return find_active_entry(room, idx);
}

void lakipea_throw_sharpea(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct LakipeaParams *params = enemy->ai.rec;
    const struct LakipeaSensor *sensor = enemy->ai.sensor;
    struct FieldObj *bro;
    s16 box[BOX_SIZE];
    u8 broIndex;
    u8 i;
    u8 barrier;
    u8 limit;
    s32 dx;
    s32 dy;
    s8 cellsX;
    s8 cellsY;
    s32 x;
    s32 y;
    s32 floor;
    s32 underside;
    s32 top;
    struct MapTile *tile;
    s32 rise = PIXELS(3) / 2;
    s32 speed;

    if (enemy->sprite->animTime <= 0x5F)
        return;
    if (active_bro(room, &broIndex) != 0)
        bro = room_entry(room, broIndex);
    else
        bro = room_entry(room, room->playerSteers);
    enemy_load_box(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct LakipeaParams, sendBox) + ai->index);
    if ((u8)boxes_overlap(box, enemy, bro, BOX_ANY_HEIGHT, BOX_ANY_HEIGHT) == 0)
        return;
    for (i = 0; i < sensor->barrierCount; i++)
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct LakipeaSensor, barriers[i]));
        if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0))
            return;
        if (point_in_box(box, enemy, BOX_ANY_HEIGHT, 0))
            return;
    }
    ai->timer = 0;
    limit = ((s16 *)enemy->ai.sensor)[0] + 1;
    for (i = 1; i < limit; i++)
    {
        struct FieldObj *sharpea = (&room->entries[enemy->index])[i];

        if (sharpea->active || sharpea->visible)
            continue;
        if (sharpea->blinkMode == 1)
            continue;
        if (sharpea->blinkMode == 2)
            continue;

        switch (facing_offset(bro, &dx, &dy, CELLS(2), CELLS(2)))
        {
        case DIR8_UP:
            cellsX = 0;
            cellsY = -1;
            break;
        case DIR8_UP_RIGHT:
            cellsX = 1;
            cellsY = -1;
            break;
        case DIR8_RIGHT:
            cellsX = 1;
            cellsY = 0;
            break;
        case DIR8_DOWN_RIGHT:
            cellsX = 1;
            cellsY = 1;
            break;
        case DIR8_DOWN:
            cellsX = 0;
            cellsY = 1;
            break;
        case DIR8_DOWN_LEFT:
            cellsX = -1;
            cellsY = 1;
            break;
        case DIR8_LEFT:
            cellsX = -1;
            cellsY = 0;
            break;
        case DIR8_UP_LEFT:
            cellsX = -1;
            cellsY = -1;
            break;
        default:
            cellsX = 0;
            cellsY = 0;
            break;
        }
        if (bro->speedX != 0)
            dx *= 4;
        if (bro->speedY != 0)
            dy *= 4;

        tile = TILE_QUERY_CONST(enemy->map, bro->posX + dx, bro->posY + dy, &floor, &underside, &top, (u8)0,
                                (u8)1);
        if (enemy_body_blocked(room, sharpea, bro->posX + dx, bro->posY + dy, 0, 1, NULL) != 0)
            return;
        if (tile->openTop)
            return;
        tile = obj_tile_heights(enemy, TO_CELL(bro->posX) + cellsX, TO_CELL(enemy->posY) + cellsY, &floor,
                                &underside, &top);
        if (tile->openTop)
            return;

        x = bro->posX + dx;
        y = bro->posY + dy;
        for (barrier = 0; barrier < sensor->barrierCount; barrier++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16,
                           OFFSET_OF(struct LakipeaSensor, barriers[barrier]));
            if (IN_BOX(box, x, y))
                return;
        }
        x = bro->posX + DIV(dx, 2);
        y = bro->posY + DIV(dy, 2);
        for (barrier = 0; barrier < sensor->barrierCount; barrier++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16,
                           OFFSET_OF(struct LakipeaSensor, barriers[barrier]));
            if (IN_BOX(box, x, y))
                return;
        }

        sharpea->ai.state = sharpea_thrown_start;
        obj_set_active(sharpea, 1);
        obj_set_visible(sharpea, 1);
        sharpea->ai.state = sharpea_thrown_start;
        sharpea->followsFloor = 0;
        sharpea->activeOffscreen = 1;
        sharpea->airborne = 0;
        obj_place(sharpea, enemy->posX, enemy->posY + PIXELS(2), enemy->posZ + enemy->zOffset + CELLS(1), 1,
                  0);
        enemy_start_leap_z(sharpea, sharpea->posZ + sharpea->zOffset + rise, 0xA0, 0, 0);
        ai->timer = i;
        speed = PIXELS(3) / 2;

        enemy_start_move(sharpea, bro->posX + dx, bro->posY + dy, speed, MOVE_ABSOLUTE);
        sharpea->solidToBros = 1;
        sharpea->touchable = 1;
        sharpea->stoppedByBros = 1;
        sharpea->u.enemy.behaves = 1;
        sharpea->u.enemy.afterBattle = 0;
        sharpea->sprite->flags.bits.hold = 0;
        sharpea->state = OBJ_STATE_TURN_WALK;
        sprite_set_anim(sharpea->sprite, 3, 0, NULL, 0);
        sprite_step_anim(sharpea->sprite);
        break;
    }
    if (ai->timer == 0)
        return;

    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    obj_set_dir_anim(enemy, DIV(enemy->dir, 2), 0);
    ai->waitTimer = OF_MOOD(params->wait, ai);
    steps->now = lakipea_wait_throw;
}

/* Unused, an older form of sharpea_fly: moves the Sharpea it has thrown, but not behind a barrier. */
void lakipea_push_bro(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *sharpea = (&room->entries[enemy->index])[enemy->ai.timer];
    const struct LakipeaSensor *sensor = enemy->ai.sensor;
    s16 box[BOX_SIZE];
    s32 nextX = sharpea->posX + sharpea->speedX;
    s32 nextY = sharpea->posY + sharpea->speedY;
    u8 i;

    if (sharpea->moveTime != 0)
    {
        for (i = 0; i < sensor->barrierCount; i++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct LakipeaSensor, barriers[i]));
            if (!IN_BOX(box, sharpea->posX, sharpea->posY) && IN_BOX(box, nextX, nextY))
            {
                sharpea->posX -= sharpea->speedX;
                sharpea->posY -= sharpea->speedY;
                sharpea->moveTime = 0;
            }
        }
    }
    enemy_move_step_5(sharpea);
    if (enemy_leap_z_step(sharpea) == 0)
    {
        sharpea->followsFloor = 1;
        sharpea->activeOffscreen = 0;
        obj_set_dir_anim(sharpea, 0, 0);
        lakipea_pick_mood(enemy);
    }
}

/* Flies one step after the active bro, unless they stand behind a barrier. */
void lakipea_follow_bro(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct LakipeaParams *params = enemy->ai.rec;
    const struct LakipeaSensor *sensor = enemy->ai.sensor;
    u8 idx;
    struct FieldObj *bro;
    s16 box[BOX_SIZE];

    if (find_active_entry(room, &idx) != 0)
    {
        bro = room_entry(room, idx);
    }
    else
    {
        bro = room_entry(room, room->playerSteers);
    }
    for (idx = 0; idx < sensor->barrierCount; idx++)
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct LakipeaSensor, barriers[idx]));
        if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0))
        {
            return;
        }
    }
    if (steps->now == lakipea_throw_sharpea)
    {
        enemy->moveStepX = OF_MOOD(params->sendSpeed, ai);
    }
    else
    {
        enemy->moveStepX = OF_MOOD(params->followSpeed, ai);
    }
    enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
    enemy_start_move(enemy, bro->posX, bro->posY, enemy->moveStepX, MOVE_ABSOLUTE);
    enemy_move_step_5(enemy);
}
