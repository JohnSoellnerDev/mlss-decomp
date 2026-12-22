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

struct MapTile;

struct FieldMap;

struct FieldObj;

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
    enemy->ai.thread.flags |= 0x800;
}

/* Starts a move towards (targetX, targetY) that gets faster on the way (enemy_accel_move_step); moveStartX/Y
 * hold the speed reached so far. */
void enemy_start_accel_move(struct FieldObj *enemy, u8 mode, s32 targetX, s32 targetY)
{
    struct FieldObjAi *base = &enemy->ai;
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

    base->moveFrames = SQRT((enemy->moveDestX - enemy->posX) * (enemy->moveDestX - enemy->posX) +
                            (enemy->moveDestY - enemy->posY) * (enemy->moveDestY - enemy->posY));
    base->thread.flags |= 0x800;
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
    enemy->ai.thread.flags |= 0x800;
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
    s16 speedRaw = enemy->ai.params.wander.jumpSpeed[enemy->ai.index];
    s16 gravityRaw = enemy->ai.params.wander.jumpGravity[enemy->ai.index];

    if (enemy->jumpFrame == -1)
    {
        if ((speedRaw | gravityRaw) != 0)
        {
            enemy->moveStopsAtTiles = 0;
            enemy->moveStopsAtObjs = 0;
            enemy->jumpStartZ = enemy->posZ + enemy->zOffset;
            enemy->jumpStartOffset = enemy->zOffset;
            enemy->jumpSpeed = enemy->speedZ = speedRaw;
            enemy->gravity = gravityRaw;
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
    s32 halfSpeed;

    if (enemy->jumpFrame == -1)
    {
        if (enemy->ai.moveFrames != 0)
        {
            enemy->moveStopsAtTiles = 0;
            enemy->moveStopsAtObjs = 0;
            enemy->ai.hopHeight = TO_PIXELS(enemy->posZ + enemy->zOffset) - (enemy->ai.floorHeight);
            enemy->ai.zSpan = enemy->ai.moveFrames * 2;
            enemy->jumpStartZ = PIXELS(enemy->ai.floorHeight);
            enemy->jumpStartOffset = 0;
            enemy->jumpSpeed = halfSpeed = enemy->moveSpeed / 2;
            enemy->jumpFrame = enemy->ai.zSpan / (halfSpeed * 8);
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
        u32 elapsed = enemy->moveTime + 1;

        enemy->moveTime = elapsed;
        if ((u16)elapsed >= enemy->moveDuration)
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

void enemy_boomerang_step(struct FieldObj *enemy)
{
    s32 dx;
    s32 dy;

    if (!enemy->disabled)
    {
        enemy->moveTime++;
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

/* One frame of an accelerating move, up to moveSpeed. */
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
        if (enemy->moveStartX > 0x600)
        {
            enemy->moveStartX = 0x600;
        }
        if (enemy->moveStartY > 0x600)
        {
            enemy->moveStartY = 0x600;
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

/* Box edge from a record: in tiles (16 px, centred) when bit 0 of the record's flags is set. */
static inline s32 hit_box_edge(s32 v, s16 *entry)
{
    s32 tiles = (u8)*entry & HIT_BOX_IN_TILES;
    s32 edge;

    if (tiles)
        v <<= 4;
    edge = v;
    if (tiles)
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

/* Picks the side (0-3) for the next move: with stepXChance percent towards the bro sideways, with
 * stepYChance percent up or down; 0xFF if neither comes up. */
u32 enemy_pick_dir_to_bro(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjWander *hitBox = &enemy->ai.params.wander;
    struct FieldObj *ownerEntry;
    s32 wholeX;
    s32 wholeY;
    u8 tiles;
    s16 margin;
    s16 roll;

    if ((enemy->ai.params.wander.stepXChance | enemy->ai.params.wander.stepYChance) == 0)
    {
        return 0xFF;
    }
    ownerEntry = room_entry_or_bro(room, 0xFF);
    wholeX = TO_PIXELS(enemy->posX);
    wholeY = TO_PIXELS(enemy->posY);
    tiles = enemy->ai.params.wander.edgeMargin & 1;
    margin = hitBox->length[0] * tiles;
    if (ownerEntry == NULL)
    {
        return 0xFF;
    }
    roll = RANDOM(0x64);
    if (enemy->ai.params.wander.stepXChance > roll)
    {
        if (enemy->posX >= ownerEntry->posX)
        {
            if (wholeX - margin <= hitBox->areaLeft)
            {
                return 0xFF;
            }
            return 2;
        }
        if (wholeX + margin >= hitBox->areaRight)
        {
            return 0xFF;
        }
        return 3;
    }
    roll -= enemy->ai.params.wander.stepXChance;
    if (enemy->ai.params.wander.stepYChance <= roll)
    {
        return 0xFF;
    }
    if (enemy->posY >= ownerEntry->posY)
    {
        if (wholeY - margin <= hitBox->areaTop)
        {
            return 0xFF;
        }
        return 0;
    }
    if (margin + wholeY >= hitBox->areaBottom)
    {
        return 0xFF;
    }
    return 1;
}

/* Loads the wandering parameters at `index` of the enemy's record into ai.params. The first word says which
 * of the groups follow (WanderParams.groups). */
void enemy_load_wander(struct FieldObj *enemy, s16 index)
{
    struct FieldObjWander *hit = &enemy->ai.params.wander;
    s8 *cursor;
    s16 i;
    u16 *src = (u16 *)enemy->ai.rec + index;
    s16 mask = *src++;

    if (mask & 1)
    {
        for (i = 0; i <= 3; i++)
        {
            enemy->ai.params.wander.wait[i] = *src++;
        }
    }
    if (mask & 2)
    {
        for (i = 0; i <= 3; i++)
        {
            hit->speed[i] = *src++;
        }
    }
    if (mask & 4)
    {
        cursor = (u8 *)src;
        for (i = 0; i <= 3; i++, cursor++)
        {
            hit->animSpeed[i] = (*cursor & 0x40) ? (*cursor & 0xF) : *cursor << 4;
        }
        src = (u16 *)cursor;
    }
    if (mask & 8)
    {
        for (i = 0; i <= 3; i++)
        {
            hit->jumpSpeed[i] = *src++;
        }
    }
    if (mask & 0x10)
    {
        for (i = 0; i <= 3; i++)
        {
            hit->jumpGravity[i] = *src++;
        }
    }
    cursor = (u8 *)src;
    if (mask & 0x20)
    {
        hit->length[0] = *cursor << 4;
        cursor++;
        hit->length[1] = *cursor << 4;
        cursor++;
    }
    if (mask & 0x40)
    {
        hit->stepXChance = cursor[0];
        hit->stepYChance = cursor[1];
    }
    if (mask & 0xF000)
    {
        enemy->u.enemy.spiked = (u16)mask >> 12;
    }
}

/* The same for PackedWanderParams, whose speeds are one byte each. */
void enemy_load_packed_wander(struct FieldObj *enemy, s16 index)
{
    struct FieldObjWander *hit = &enemy->ai.params.wander;
    s16 i;
    s8 *cursor = (u8 *)((u16 *)enemy->ai.rec + index);
    s16 flags = *(u16 *)cursor;

    cursor += 2;
    if (flags & 1)
    {
        for (i = 0; i <= 3; i++)
        {
            enemy->ai.params.wander.wait[i] = *(u16 *)cursor;
            cursor += 2;
        }
    }
    if (flags & 2)
    {
        for (i = 0; i <= 3; i++, cursor++)
        {
            hit->speed[i] = (*cursor & 0x40) ? (*cursor & 0xF) << 4 : *cursor << 8;
        }
    }
    if (flags & 4)
    {
        for (i = 0; i <= 3; i++, cursor++)
        {
            hit->animSpeed[i] = (*cursor & 0x40) ? (*cursor & 0xF) : *cursor << 4;
        }
    }
    if (flags & 0x20)
    {
        hit->length[0] = *cursor << 4;
        cursor++;
        hit->length[1] = *cursor << 4;
        cursor++;
    }
    if (flags & 0x40)
    {
        hit->stepXChance = cursor[0];
        hit->stepYChance = cursor[1];
    }
    if (flags & 0xF000)
    {
        enemy->u.enemy.spiked = (u16)flags >> 12;
    }
}

/* Loads the enemy's home from its sensor. The first word says whether it is in tiles (bit 0) and relative to
 * where the enemy stands (bit 1). */
void enemy_load_area(struct FieldObj *enemy, s16 index)
{
    struct FieldObjWander *hit = &enemy->ai.params.wander;
    s16 *box = ((s16 *)enemy->ai.sensor) + index;
    s16 *entry = box;
    s16 *edge = box + 2;
    s32 v;
    s32 bottom;
    s32 right;

    box = NULL;
    hit->areaLeft = hit_box_edge(entry[1], entry);
    bottom = *edge++;
    hit->areaTop = hit_box_edge(bottom, entry);
    right = *edge++;
    hit->areaRight = hit_box_edge(right, entry);
    hit->areaBottom = hit_box_edge(*edge, entry);

    v = hit->areaLeft;
    if ((u8)*entry & HIT_BOX_RELATIVE)
        v += TO_PIXELS(enemy->posX);
    hit->areaLeft = v;
    v = hit->areaTop;
    if ((u8)*entry & HIT_BOX_RELATIVE)
        v += TO_PIXELS(enemy->posY);
    hit->areaTop = v;
    v = hit->areaRight;
    if ((u8)*entry & HIT_BOX_RELATIVE)
        v += TO_PIXELS(enemy->posX);
    hit->areaRight = v;
    v = hit->areaBottom;
    if ((u8)*entry & HIT_BOX_RELATIVE)
        v += TO_PIXELS(enemy->posY);
    hit->areaBottom = v;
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
    register u16 *src asm("r5") = (u16 *)(rec + 2);
    s16 *xs;
    s16 *ys;
    s16 count;
    s8 *countp;
    s32 zero;

    enemy->ai.params.path.mode = rec[0];
    enemy->ai.params.path.random = rec[1];
    xs = enemy->ai.params.path.x;
    ys = enemy->ai.params.path.y;
    count = *src;
    countp = &enemy->ai.params.path.count;
    zero = 0;
    *countp = count;
    src++;
    enemy->ai.params.path.next = zero;
    enemy->ai.params.path.cur = zero;
    enemy->ai.params.path.backward = 0;
    do
    {
        *xs = *src;
        src++;
        xs++;
        *ys = *src;
        src++;
        ys++;
        count = count_down(count);
    } while (count > 0);
}

/* Loads where the Sworm may come up: hold times, radii and the chances of the eight sectors. */
void sworm_load_orbit(struct FieldObj *enemy, s16 index)
{
    struct FieldObjParts *parts = &enemy->ai.params.parts;
    u16 *src = enemy->ai.rec + index * 2;
    s8 *bytes = (s8 *)(src + 4);
    s16 i;

    for (i = 0; i < 4; i++, bytes++)
    {
        parts->ids[i] = *src++;
        parts->offsZ[i] = bytes[0];
        parts->offsXY[i] = bytes[4];
        parts->offsXY[i + 4] = bytes[8];
    }
}

/* Whether the enemy's move still goes on (1) or has ended (0): it has arrived, or something blocked it. */
u8 enemy_check_move(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *state = &enemy->ai;
    s32 blocked = 0;

    if (!(enemy->ai.thread.flags & 0x800))
        return 0;
    if (enemy->posX == enemy->moveDestX && enemy->posY == enemy->moveDestY)
    {
        obj_end_move(enemy);
        enemy->ai.thread.flags ^= 0x800;
        return 0;
    }
    state->bit2 = 0;
    state->bit3 = 0;
    state->bit4 = 0;
    state->bit5 = 0;
    if (enemy->objSides)
    {
        /* this takes the room for the array of the bros: the byte is some other one of the room */
        if (enemy->type != FIELD_OBJ_ENEMY || (enemy->touchedIndex & 0xFE) != 0 ||
            !(((struct FieldObj *)room)[enemy->touchedIndex].u.bro.attachedSave.filler2 & 8))
        {
            if (!(enemy->changed & 3) && !(enemy->changed & 0xC))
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
        if (!(enemy->changed & 0xC))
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

/* Whether an enemy at (x, y, z) would stand on Luigi while he is buried in the ground. */
u8 enemy_on_buried_luigi(struct Room *room, struct FieldObj *enemy, u32 x, u32 y, u32 z)
{
    s32 partnerX, partnerY, partnerZ;
    s32 px = x, py = y, pz = z;
    s32 partnerW, partnerH, myHalfW, left;
    u16 halfW;

    partnerX = TO_PIXELS(room->entries[1]->posX);
    partnerY = TO_PIXELS(room->entries[1]->posY);
    partnerZ = TO_PIXELS(room->entries[1]->posZ);
    partnerW = room->entries[1]->tileBoxWidth >> 8;
    partnerH = room->entries[1]->tileBoxDepth >> 8;
    px /= 0x100;
    py /= 0x100;
    pz /= 0x100;

    if (room->pairMove != PAIR_MOVE_UNDERGROUND)
    {
        return 0;
    }
    if (!room->entries[1]->active)
    {
        return 0;
    }
    if (partnerZ != pz)
    {
        return 0;
    }
    halfW = partnerW >> 1;
    left = partnerX - halfW - 2;
    myHalfW = enemy->tileBoxWidth >> 9;
    if (left > px + myHalfW)
    {
        return 0;
    }
    if (partnerX + halfW + 2 < px - myHalfW)
    {
        return 0;
    }
    if (partnerY - partnerH - 2 > py)
    {
        return 0;
    }
    if (partnerY + 2 < py - enemy->tileBoxDepth)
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

/* The room entry at index; for an index behind the last one (0xFF) the active bro, NULL if there is none. */
struct FieldObj *room_entry_or_bro(struct Room *owner, u16 index)
{
    u8 active;

    if (index < owner->entryCount)
        return *(owner->entries + index);
    if (find_active_entry(owner, &active) == 0)
        return NULL;
    return *(owner->entries + active);
}

/* Loads the start and the speed of the bobbing. */
void enemy_load_bob(struct FieldObj *enemy, s16 index)
{
    s16 *entry = (s16 *)enemy->ai.rec + index;

    enemy->arcPos = entry[0];
    enemy->arcStep = entry[1];
}

/* Loads the time between two looks for a bro. */
void enemy_load_timer(struct FieldObj *enemy, s16 index)
{
    enemy->ai.timer = ((u16 *)enemy->ai.rec)[index];
}

/* Loads the enemy's home from four bytes of its record: the tiles at its corners. */
void enemy_load_area_bytes(struct FieldObj *enemy, s16 index)
{
    struct FieldObjWander *hit = &enemy->ai.params.wander;
    s8 *edges = enemy->ai.rec + index * 2;

    hit->areaLeft = CELL_MIDDLE(edges[0]);
    edges++;
    hit->areaTop = CELL_MIDDLE(edges[0]);
    edges++;
    hit->areaRight = CELL_MIDDLE(edges[0]);
    hit->areaBottom = CELL_MIDDLE(edges[1]);
}

/* Loads the enemy's home from its sensor: the tiles at its corners. The edges go through the middle of these
 * tiles. */
void enemy_load_area_tiles(struct FieldObj *enemy, s16 index)
{
    struct FieldObjWander *hit = &enemy->ai.params.wander;
    s16 *entry = ((s16 *)enemy->ai.sensor) + index;
    s32 tile = entry[0];

    hit->areaLeft = CELL_MIDDLE(tile);
    entry++;
    tile = entry[0];
    hit->areaTop = CELL_MIDDLE(tile);
    entry++;
    tile = entry[0];
    hit->areaRight = CELL_MIDDLE(tile);
    tile = entry[1];
    hit->areaBottom = CELL_MIDDLE(tile);
}

/* Loads only the four wait times. */
void enemy_load_waits(struct FieldObj *enemy, s16 index)
{
    u16 *src = (u16 *)enemy->ai.rec + index;
    s16 i;

    for (i = 0; i < 4; i++, src++)
    {
        enemy->ai.params.wander.wait[i] = *src;
    }
}

/* Picks one of the four walking speeds with its animation speed. */
void enemy_pick_speed(struct FieldObj *enemy)
{
    u16 *dist = enemy->ai.params.wander.speed;
    s32 pick = RANDOM(4);

    enemy->sprite->animSpeed = enemy->animSpeed = enemy->ai.params.wander.animSpeed[(u16)pick];
    dist += (u16)pick;
    enemy->moveSpeed = *dist;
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
    s32 wait = body->ai.waitTimer - 1;

    body->ai.waitTimer = wait;
    if ((u16)wait == 0)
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
    u8 idx;
    struct FieldObj *bro;

    if (find_active_entry(room, &idx) == 0)
    {
        idx = room->leader;
    }
    bro = room_entry(room, idx);
    enemy_start_straight_move(enemy, 0, bro->posX, bro->posY);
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
    enemy_start_walk(enemy, 1, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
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
    enemy_start_walk(enemy, 1, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
    enemy_try_start_hop(enemy);
    enemy_walk_step(enemy);
    steps->now = enemy_wander_hop;
}

/* Starts a move within the home that moves along with the room entry linkIndex. */
void enemy_start_move_around(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    enemy_pick_move_around(enemy, room_entry_or_bro(room, wander->linkIndex));
    enemy_start_walk(enemy, 1, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
    enemy_walk_step(enemy);
    steps->now = enemy_wander_move;
}

/* Circles, facing the way it goes. */
void enemy_circle(struct Room *room, struct FieldObj *enemy)
{
    u32 stage;

    enemy_circle_step(enemy);
    stage = vector_dir8_u16(enemy->posX - enemy->prev.posX, enemy->posY - enemy->prev.posY);
    if (stage != enemy->dir)
    {
        obj_set_dir(enemy, stage);
    }
    enemy->speedX = 1;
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
    enemy_pick_wander_move(enemy, 0xFF);
    enemy_start_walk(enemy, 1, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
    enemy_try_start_hop(enemy);
    enemy_walk_step(enemy);
    enemy_hop_step(enemy);
    steps->now = enemy_wander_hop;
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
}

/* Starts the way to the next point of the path. */
void enemy_path_start_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_pick_path_point(enemy);
    enemy_start_straight_move(enemy, 0, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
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
}

/* Starts a move to a random side of its home. */
void enemy_start_random_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_pick_wander_move(enemy, 0xFF);
    enemy_start_walk(enemy, 1, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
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
    struct FieldObjWander *fields = &enemy->ai.params.wander;
    s8 *cursor;
    u32 mask;
    u8 *src = enemy->ai.rec;
    u32 maskWord = *(u16 *)src;

    src += 2;
    maskWord <<= 16;
    mask = (s32)maskWord >> 16;
    if ((mask & 1) != 0)
    {
        CpuCopy16(src, enemy->ai.params.wander.wait, 8);
        src += 8;
    }
    if ((mask & 2) != 0)
    {
        CpuCopy16(src, fields, 8); /* wanderDist */
        src += 8;
    }
    if ((mask & 4) != 0)
    {
        cursor = src;
        fields->animSpeed[0] = *cursor; /* wander.animSpeed[0..3] */
        cursor++;
        fields->animSpeed[1] = *cursor;
        cursor++;
        fields->animSpeed[2] = *cursor;
        cursor++;
        fields->animSpeed[3] = *cursor;
        cursor++;
        src = cursor;
    }
    if ((mask & 8) != 0)
    {
        CpuCopy16(src, enemy->ai.params.wander.jumpSpeed, 8);
        src += 8;
    }
    if ((mask & 0x10) != 0)
    {
        CpuCopy16(src, enemy->ai.params.wander.jumpGravity, 8);
        src += 8;
    }
    if ((mask & 0x20) != 0)
    {
        cursor = src;
        fields->length[0] = *cursor;
        cursor++;
        fields->length[1] = *cursor;
        cursor++;
    }
    if ((mask & 0x40) != 0)
    {
        *&enemy->ai.params.wander.stepXChance = cursor[0];
        *&enemy->ai.params.wander.stepYChance = cursor[1];
    }
    highBits = 0xF000;
    highBits &= mask;
    if (highBits != 0)
    {
        enemy->u.enemy.spiked = maskWord >> 28;
    }
}

/* Loads four edges, in tiles of the map, as a pixel box for point_in_box. flags (BOX_*) say where they are,
 * `index` is their offset there. */
void enemy_load_box(s16 *box, struct FieldObj *enemy, u16 flags, u16 index)
{
    u32 flagsHigh = flags >> 4;
    u32 one = 1;
    u32 fromBox = one & ~flagsHigh;
    u32 sel = fromBox;

    if (flags & 1)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)&enemy->ai.rec;
        u8 *entry = *(u8 **)(base + off) + index;
        box[0] = *entry++ << 4;
        box[3] = *entry++ << 4;
        box[1] = entry[0] << 4;
        box[2] = entry[1] << 4;
    }
    else if (flags & 2)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)&enemy->ai.rec;
        u16 *entry = (u16 *)(*(u8 **)(base + off) + index);
        box[0] = *entry++ << 4;
        box[3] = *entry++ << 4;
        box[1] = entry[0] << 4;
        box[2] = entry[1] << 4;
    }
    else if (flags & 4)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)&enemy->ai.rec;
        s8 *entry = *(s8 **)(base + off) + index;
        box[0] = *entry++ << 4;
        box[3] = *entry++ << 4;
        box[1] = entry[0] << 4;
        box[2] = entry[1] << 4;
    }
    else if (flags & 8)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)&enemy->ai.rec;
        s16 *entry = (s16 *)(*(u8 **)(base + off) + index);
        box[0] = *entry++ * 16;
        box[3] = *entry++ * 16;
        box[1] = entry[0] * 16;
        box[2] = entry[1] * 16;
    }
}

/* As enemy_load_box, for a box that is given as the distances to each side. */
void enemy_load_box_mirrored(s16 *out, struct FieldObj *enemy, u16 flags, u16 index)
{
    u32 sel;
    u32 high = flags >> 4;
    u32 set = 1;
    s32 val;
    set &= ~high;
    sel = set;
    if (flags & 4)
    {
        u32 off = set * sizeof(void *);
        u8 *base = (u8 *)&enemy->ai.rec;
        s8 *p = (*((s8 **)(base + off))) + index;
        out[0] = (-(*(p++))) << 4;
        out[3] = (-(*(p++))) << 4;
        out[1] = p[0] << 4;
        out[2] = p[1] << 4;
    }
    else if (flags & 8)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)&enemy->ai.rec;
        s16 *p = (s16 *)((*((u8 **)(base + off))) + index);
        val = *p;
        out[0] = (-val) << 4;
        p++;
        val = *p;
        out[3] = (-val) << 4;
        p++;
        val = p[0];
        out[1] = val << 4;
        val = p[1];
        out[2] = val << 4;
    }
}

/* Loads an EnemyBox as pixels for boxes_overlap_oriented. flags (BOX_*) say where it is and the type of its
 * edges, offset where in there. */
void enemy_load_box_oriented(s16 *out, struct FieldObj *enemy, u32 flagsArg, u32 offsetArg)
{
    u16 flags = flagsArg;
    u16 index = offsetArg;
    u32 high = flags >> 4;
    u32 one = 1;
    u32 mirror = one & ~high;
    u32 sel = mirror;

    if (flags & 1)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)&enemy->ai.rec;
        u8 *p = *(u8 **)(base + off) + index;
        out[0] = *p++ << 4;
        out[3] = *p++ << 4;
        out[5] = *p++ << 4;
        out[1] = *p++ << 4;
        out[2] = p[0] << 4;
        out[4] = p[1] << 4;
    }
    else if (flags & 2)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)&enemy->ai.rec;
        u16 *p = (u16 *)(*(u8 **)(base + off) + index);
        out[0] = *p++ << 4;
        out[3] = *p++ << 4;
        out[5] = *p++ << 4;
        out[1] = *p++ << 4;
        out[2] = p[0] << 4;
        out[4] = p[1] << 4;
    }
    else if (flags & 4)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)&enemy->ai.rec;
        s8 *p = *(s8 **)(base + off) + index;
        out[0] = *p++ << 4;
        out[3] = *p++ << 4;
        out[5] = *p++ << 4;
        out[1] = *p++ << 4;
        out[2] = p[0] << 4;
        out[4] = p[1] << 4;
    }
    else if (flags & 8)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)&enemy->ai.rec;
        s16 *p = (s16 *)(*(u8 **)(base + off) + index);
        out[0] = *p++ * 16;
        out[3] = *p++ * 16;
        out[5] = *p++ * 16;
        out[1] = *p++ * 16;
        out[2] = p[0] * 16;
        out[4] = p[1] * 16;
    }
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

/* Direction bits enemy_dirs_to returns: the axes obj may step along (each rolled against its
 * percent chance, with `margin` room left inside obj's box), or COLLIDE_DIR_NONE. */
enum CollideDir
{
    COLLIDE_DIR_NEG_Y = 1,
    COLLIDE_DIR_POS_X = 2,
    COLLIDE_DIR_POS_Y = 4,
    COLLIDE_DIR_NEG_X = 8,
    COLLIDE_DIR_NONE = 0xFF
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
    s16 *p = enemy->ai.sensor;
    s16 box[8];
    s8 code = ZONE_HIT_NONE;

    box[0] = *p++ * 0x10 - margin;
    box[3] = *p++ * 0x10 - margin;
    box[1] = *p++ * 0x10 + margin;
    box[2] = *p * 0x10 + margin;

    if (point_in_box(box, room->entries[0], 0x7FFF, 0))
        code = ZONE_HIT_MARIO;
    if (point_in_box(box, room->entries[1], 0x7FFF, 0))
    {
        if (code == ZONE_HIT_MARIO)
            code = ZONE_HIT_BOTH;
        else
            code = ZONE_HIT_LUIGI;
    }
    return code;
}

/* Which of the bros are in the enemy's home, grown by margin pixels, and also touch the given box (enum
 * ZoneHit). */
s8 enemy_bros_in_reach(struct Room *room, struct FieldObj *enemy, u32 margin)
{
    s16 box[8];
    s8 inRect = enemy_bros_in_home(room, enemy, margin);
    s8 result;

    if (inRect == ZONE_HIT_NONE)
        return ZONE_HIT_NONE;
    if (inRect == ZONE_HIT_MARIO)
    {
        if (enemy->posZ != room->entries[0]->posZ)
            return ZONE_HIT_NONE;
    }
    else if (inRect == ZONE_HIT_LUIGI)
    {
        if (enemy->posZ != room->entries[1]->posZ)
            return ZONE_HIT_NONE;
    }
    else if (inRect == ZONE_HIT_BOTH)
    {
        if (enemy->posZ != room->entries[0]->posZ && enemy->posZ != room->entries[1]->posZ)
            return ZONE_HIT_NONE;
    }

    result = ZONE_HIT_NONE;
    enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_S16, OFFSET_OF(struct BooSensor, reach));
    box[0] = -box[0];
    box[3] = -box[3];
    if ((u8)boxes_overlap(box, enemy, room->entries[0], 0, 0))
        result = ZONE_HIT_MARIO;
    if ((u8)boxes_overlap(box, enemy, room->entries[1], 0, 0))
    {
        if (result == ZONE_HIT_MARIO)
            result = ZONE_HIT_BOTH;
        else
            result = ZONE_HIT_LUIGI;
    }
    return result;
}

/* Whether the enemy's box (see enemy_load_box_oriented) touches the bros that `kind` asks for (enum
 * BoxHitKind). */
u8 enemy_box_hits_bros(struct Room *room, struct FieldObj *enemy, u16 boxFmt, u16 boxOffset, u16 kind)
{
    s16 box[8];

    if (kind == BOX_HIT_NONE)
        return 0;
    enemy_load_box_oriented(box, enemy, boxFmt, boxOffset);
    switch (kind)
    {
    case BOX_HIT_FRONT:
        if ((u8)boxes_overlap_oriented(box, enemy, room->front, box[4], box[5]))
            return 1;
        return 0;
    case BOX_HIT_BACK:
        if ((u8)boxes_overlap_oriented(box, enemy, room->back, box[4], box[5]))
            return 1;
        return 0;
    case BOX_HIT_EITHER:
        if ((u8)boxes_overlap_oriented(box, enemy, room->front, box[4], box[5]))
            return 1;
        if ((u8)boxes_overlap_oriented(box, enemy, room->back, box[4], box[5]))
            return 1;
        return 0;
    case BOX_HIT_BOTH:
        if (!(u8)boxes_overlap_oriented(box, enemy, room->front, box[4], box[5]))
            return 0;
        if ((u8)boxes_overlap_oriented(box, enemy, room->back, box[4], box[5]))
            return 1;
        return 0;
    }
    return 1;
}

/* Whether the enemy's hitbox at (x, y, z) runs into a blocking tile: looks at the point itself, then at the
 * four corners. */
u8 enemy_body_blocked(struct Room *room, struct FieldObj *enemy, s32 x, s32 y, s32 z, u8 dir, u16 *flags)
{
    u8 hit = enemy_cell_blocks(room, x, y, z, enemy->tileBoxHeight, dir, flags);

    if (hit != 0)
        return 1;
    hit = enemy_cell_blocks(room, x - DIV(enemy->tileBoxWidth, 2), y - enemy->tileBoxDepth, z,
                            enemy->tileBoxHeight, dir, flags);
    if (hit != 0)
        return 1;
    hit = enemy_cell_blocks(room, DIV(enemy->tileBoxWidth, 2) + x, y - enemy->tileBoxDepth, z,
                            enemy->tileBoxHeight, dir, flags);
    if (hit != 0)
        return 1;
    hit = enemy_cell_blocks(room, x - DIV(enemy->tileBoxWidth, 2), y, z, enemy->tileBoxHeight, dir, flags);
    if (hit != 0)
        return 1;
    return enemy_cell_blocks(room, DIV(enemy->tileBoxWidth, 2) + x, y, z, enemy->tileBoxHeight, dir, flags);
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

s8 enemy_wander_straight(struct FieldObj *enemy, u16 dist, s32 speed)
{
    s16 *p = enemy->ai.sensor;
    s32 x = enemy->posX;
    s32 y = enemy->posY;
    s32 step = dist << 8;
    s8 n = 0;
    s8 dirs[4];
    s32 xm;
    s32 ym;
    s32 xp;
    s32 yp;
    s32 (*divide)(s32, s32);

    xm = x - step;
    if (xm > *p++ << 12)
        dirs[n++] = 0;
    ym = y - step;
    if (ym > *p++ << 12)
        dirs[n++] = 1;
    xp = x + step;
    if (xp < *p++ << 12)
        dirs[n++] = 2;
    yp = y + step;
    if (yp < CELLS(*p))
        dirs[n++] = 3;
    if (n == 0)
        return -1;
    /* n is reused for the chosen direction */
    n = dirs[RANDOM(n)];
    enemy->moveStartX = enemy->posX;
    enemy->moveStartY = enemy->posY;
    switch (n)
    {
    case 0:
        enemy->moveDestX = xm;
        enemy->moveDestY = 0;
        enemy->speedX = enemy->moveDestX - enemy->moveStartX;
        enemy->speedX /= DIV(step, speed);
        enemy->speedY = 0;
        break;
    case 1:
        enemy->moveDestX = 0;
        enemy->moveDestY = ym;
        enemy->speedX = 0;
        enemy->speedY = enemy->moveDestY - enemy->moveStartY;
        enemy->speedY /= DIV(step, speed);
        break;
    case 2:
        enemy->moveDestX = xp;
        enemy->moveDestY = 0;
        enemy->speedX = enemy->moveDestX - enemy->moveStartX;
        enemy->speedX /= DIV(step, speed);
        enemy->speedY = 0;
        break;
    case 3:
        enemy->moveDestX = 0;
        enemy->moveDestY = yp;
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
    return n;
}

/* Starts a move of `dist` pixels in one of the four diagonal directions that stay inside the enemy's home;
 * -1 if there is none. */
s8 enemy_wander_diagonal(struct FieldObj *enemy, u16 dist, s32 speed)
{
    s16 *box = enemy->ai.sensor;
    s32 cur_x = enemy->posX;
    s32 cur_y = enemy->posY;
    s32 reach = dist << 8;
    s32 left = *box++ << 12;
    s32 bottom = *box++ << 12;
    s32 right = *box++ << 12;
    s32 top = CELLS(*box);
    s8 count = 0;
    s8 dirs[4];

    if (cur_x - reach > left)
    {
        if (cur_y - reach > bottom)
            dirs[count++] = 0;
        if (cur_y + reach < top)
            dirs[count++] = 1;
    }
    if (cur_x + reach < right)
    {
        if (cur_y - reach > bottom)
            dirs[count++] = 2;
        if (cur_y + reach < top)
            dirs[count++] = 3;
    }
    if (count == 0)
        return -1;
    /* count is reused for the chosen diagonal */
    count = dirs[RANDOM(count)];
    enemy->moveStartX = enemy->posX;
    enemy->moveStartY = enemy->posY;
    switch (count)
    {
    case 0:
        enemy->moveDestX = cur_x - reach;
        enemy->moveDestY = cur_y - reach;
        break;
    case 1:
        enemy->moveDestX = cur_x - reach;
        enemy->moveDestY = cur_y + reach;
        break;
    case 2:
        enemy->moveDestX = cur_x + reach;
        enemy->moveDestY = cur_y - reach;
        break;
    case 3:
        enemy->moveDestX = cur_x + reach;
        enemy->moveDestY = cur_y + reach;
        break;
    }
    enemy->speedX = enemy->moveDestX - enemy->posX;
    enemy->speedX /= DIV(reach, speed);
    enemy->speedY = enemy->moveDestY - enemy->posY;
    enemy->speedY /= DIV(reach, speed);
    enemy->heading = speed_heading(&enemy->speedX, &enemy->speedY);
    enemy->moveTime = DIV(reach, speed);
    return count;
}

/* Starts a move of `dist` pixels along one axis towards `other`, with a chance per axis (enemy_dirs_to); if
 * none comes up the enemy goes to a random side. Returns the direction, -1 if there is no room. */
s8 enemy_wander_to(struct Room *room, struct FieldObj *enemy, struct FieldObj *other, s32 distArg,
                   s32 speedArg, s8 chanceX, s8 chanceY, s32 boxFlagsArg, s32 boxIndexArg)
{
    u16 dist = distArg;
    u16 speed = speedArg;
    u16 boxFlags = boxFlagsArg;
    u16 boxIndex = boxIndexArg;
    u8 code = enemy_dirs_to(enemy, other, dist, chanceX, chanceY, boxFlags, boxIndex);

    if (code != COLLIDE_DIR_NONE)
    {
        dist = dist << 8;
        if (code & (COLLIDE_DIR_POS_X | COLLIDE_DIR_NEG_X))
        {
            if (code & (COLLIDE_DIR_NEG_Y | COLLIDE_DIR_POS_Y))
            {
                if (RANDOM(100) & 1)
                {
                    if (code & COLLIDE_DIR_POS_X)
                    {
                        enemy_start_move(enemy, dist, 0, speed, MOVE_RELATIVE);
                        code = 2;
                    }
                    else
                    {
                        enemy_start_move(enemy, -dist, 0, speed, MOVE_RELATIVE);
                        code = 0;
                    }
                }
                else if (code & COLLIDE_DIR_POS_Y)
                {
                    enemy_start_move(enemy, 0, dist, speed, MOVE_RELATIVE);
                    code = 1;
                }
                else
                {
                    enemy_start_move(enemy, 0, -dist, speed, MOVE_RELATIVE);
                    code = 3;
                }
            }
            else if (code & COLLIDE_DIR_POS_X)
            {
                enemy_start_move(enemy, dist, 0, speed, MOVE_RELATIVE);
                code = 2;
            }
            else
            {
                enemy_start_move(enemy, -dist, 0, speed, MOVE_RELATIVE);
                code = 0;
            }
        }
        else if (code & (COLLIDE_DIR_NEG_Y | COLLIDE_DIR_POS_Y))
        {
            if (code & COLLIDE_DIR_POS_Y)
            {
                enemy_start_move(enemy, 0, dist, speed, MOVE_RELATIVE);
                code = 1;
            }
            else
            {
                enemy_start_move(enemy, 0, -dist, speed, MOVE_RELATIVE);
                code = 3;
            }
        }
        enemy->heading = speed_heading(&enemy->speedX, &enemy->speedY);
        enemy->dir = speed_dir8(&enemy->speedX, &enemy->speedY);
        return code;
    }
    code = enemy_wander_straight(enemy, dist, speed);
    enemy->heading = speed_heading(&enemy->speedX, &enemy->speedY);
    enemy->dir = speed_dir8(&enemy->speedX, &enemy->speedY);
    return code;
}

/* The same for the four diagonals. The diagonal towards `other` is never taken: the test for it can not be
 * true. */
s8 enemy_wander_to_diagonal(struct Room *room, struct FieldObj *enemy, struct FieldObj *other, u16 dist,
                            u16 speed, s8 chanceX, s8 chanceY, u16 boxFlags, u16 boxIndex)
{
    s32 hasY = 1;
    u8 code = enemy_dirs_to(enemy, other, dist, chanceX, chanceY, boxFlags, boxIndex);

    if (code == COLLIDE_DIR_NONE || (code != COLLIDE_DIR_POS_X && code != COLLIDE_DIR_NEG_X))
        hasY = 0;
    else if (code != COLLIDE_DIR_NEG_Y && code != COLLIDE_DIR_POS_Y)
        hasY = 0;
    if (hasY != 0)
    {
        if (code & COLLIDE_DIR_POS_X)
        {
            if (code & COLLIDE_DIR_NEG_Y)
            {
                enemy_start_move(enemy, dist, -dist, speed, MOVE_RELATIVE);
                code = 0;
            }
            else if (code & COLLIDE_DIR_POS_Y)
            {
                enemy_start_move(enemy, dist, dist, speed, MOVE_RELATIVE);
                code = 1;
            }
        }
        else if (code & COLLIDE_DIR_NEG_X)
        {
            if (code & COLLIDE_DIR_NEG_Y)
            {
                enemy_start_move(enemy, -dist, -dist, speed, MOVE_RELATIVE);
                code = 3;
            }
            else if (code & COLLIDE_DIR_POS_Y)
            {
                enemy_start_move(enemy, -dist, dist, speed, MOVE_RELATIVE);
                code = 2;
            }
        }
    }
    else
        code = enemy_wander_diagonal(enemy, dist, speed);
    enemy->heading = speed_heading(&enemy->speedX, &enemy->speedY);
    enemy->dir = speed_dir8(&enemy->speedX, &enemy->speedY);
    return code;
}

/* One frame of a leap (enemy_start_leap_z): up while the speed lasts, then down again to moveStartOffset.
 * Returns 0 when it is over. */
u8 enemy_leap_z_step(struct FieldObj *enemy)
{
    s32 dir = DIV(enemy->moveDestZ - enemy->moveStartZ, 4);
    s32 *limitp;
    s32 speed;
    u16 *speedp;
    s32 dz;
    s32 limit;

    if (dir != 0)
    {
        s32 dist = USQRT(dir * dir);

        enemy->zOffset += DIV(dir * enemy->moveStepZ, dist);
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
        limitp = &enemy->moveStartOffset;
        dz = enemy->zOffset;
        limit = *limitp;
        if (dz > limit)
            return 1;
        enemy->zOffset = limit;
        return 0;
    }
    else
    {
        if ((s16)speed > 0)
        {
            return 1;
        }
        limitp = &enemy->moveStartOffset;
        dz = enemy->zOffset;
        limit = *limitp;
        if (dz < limit)
        {
            return 1;
        }
        enemy->zOffset = limit;
        return 0;
    }
}

/* The directions (enum CollideDir) that lead towards `other` by `margin` pixels and stay inside the box.
 * Each axis comes up only with its chance in percent. */
u8 enemy_dirs_to(struct FieldObj *enemy, struct FieldObj *other, u16 margin, s8 chanceX, s8 chanceY,
                 u16 boxFlags, u16 boxIndex)
{
    s16 box[8];
    s32 xMin;
    s32 xMax;
    s32 yMin;
    s32 yMax;
    s32 step;
    u16 dirs;
    u8 roll;

    step = margin * 0x100;
    roll = RANDOM(100);
    enemy_load_box(box, enemy, boxFlags, boxIndex);
    xMin = box[0] * 0x100;
    xMax = box[1] * 0x100;
    yMin = box[3] * 0x100;
    yMax = box[2] * 0x100;
    dirs = 0;
    if ((roll << 24) < (chanceX << 24))
    {
        if (enemy->posX >= other->posX)
        {
            if (enemy->posX - step >= xMin)
                dirs = COLLIDE_DIR_NEG_X;
        }
        else if (enemy->posX + step <= xMax)
            dirs = COLLIDE_DIR_POS_X;
    }
    if ((roll << 24) < (chanceY << 24))
    {
        if (enemy->posY >= other->posY)
        {
            if (enemy->posY - step >= yMin)
                dirs |= COLLIDE_DIR_NEG_Y;
        }
        else if (enemy->posY + step <= yMax)
            dirs |= COLLIDE_DIR_POS_Y;
    }
    if (dirs == 0)
        return COLLIDE_DIR_NONE;
    return dirs;
}

/* Starts a wandering move with a random speed and length through `wander`, and picks the wait after it. */
void enemy_start_random_wander(struct FieldObj *enemy, s8 (*callback)(struct FieldObj *, u16, s32))
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s16 dist = RANDOM_OF(wander->length, 2);
    s16 speed = RANDOM_OF(wander->speed, 4);

    callback(enemy, dist, speed);

    enemy->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy), 0);
    enemy->state = OBJ_STATE_TURN_WALK;
}

/* Whether `point` lies in the box around `center`, edges included; the box says in pixels how far it reaches
 * to each side. */
u32 box_around_contains(struct Box6 *box, struct FieldObj *center, struct FieldObj *point)
{
    s32 cx = DIV(center->posX, 0x100);
    s32 cy = DIV(center->posY, 0x100);
    s32 cz = DIV(center->posZ, 0x100);
    s32 px = DIV(point->posX, 0x100);
    s32 py = DIV(point->posY, 0x100);
    s32 pz = DIV(point->posZ, 0x100);

    if (cx - box->left > px)
        return 0;
    if (box->right + cx < px)
        return 0;
    if (cy - box->bottom > py)
        return 0;
    if (cy + box->top < py)
        return 0;
    if (cz - box->zBottom > pz)
        return 0;
    if (box->zTop + cz < pz)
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
    struct FieldObjAi *behavior = &enemy->ai;
    struct FieldObj *bro = room->front;

    enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
    enemy_start_move(enemy, bro->posX, bro->posY, enemy->moveSpeed, MOVE_ABSOLUTE);
    behavior->homeX = enemy->posX;
    behavior->homeY = enemy->posY;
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

/* Starts a leap up to zTo, relative to the enemy if `relative`. It falls back to zLimit. */
void enemy_start_leap_z(struct FieldObj *enemy, s32 zTo, u16 speed, u8 relative, s32 zLimit)
{
    if (relative != 0)
        zTo += enemy->posZ + enemy->zOffset;
    enemy->moveDestZ = zTo;
    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    enemy->moveStartOffset = zLimit;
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

void enemy_set_fall(struct FieldObj *enemy, s32 zVel, s32 zRest)
{
    enemy->speedZ = zVel;
    enemy->gravity = zRest;
}

/* One frame of a move that is counted in frames (chuck_guy_start_wander). Returns 0 once it is over. */
u32 enemy_move_step_1(struct FieldObj *enemy)
{
    u32 moving;
    if (enemy->moveTime == 0)
        moving = 0;
    else
    {
        u32 remaining;
        enemy->posX += enemy->speedX;
        enemy->posY += enemy->speedY;
        remaining = enemy->moveTime - 1;
        enemy->moveTime = remaining;
        moving = (0u - (u16)remaining) >> 31;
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
        u32 left;
        enemy->posX += enemy->speedX;
        enemy->posY += enemy->speedY;
        left = enemy->moveTime - 1;
        enemy->moveTime = left;
        moving = (0u - (u16)left) >> 31;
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
        u32 remaining;
        enemy->posX += enemy->speedX;
        enemy->posY += enemy->speedY;
        remaining = enemy->moveTime - 1;
        enemy->moveTime = remaining;
        moving = (0u - (u16)remaining) >> 31;
    }
    return moving;
}

u8 enemy_move_step_4(struct FieldObj *enemy)
{
    /* Takes one step of the move: x and y go by vx and vy while steps is left, and steps counts down.
       Returns 1 while more steps remain after this one, 0 once the move is done (or was never started). */
    u32 moving;
    if (enemy->moveTime == 0)
        moving = 0;
    else
    {
        u32 n;
        enemy->posX += enemy->speedX;
        enemy->posY += enemy->speedY;
        n = enemy->moveTime - 1;
        enemy->moveTime = n;
        moving = (0u - (u16)n) >> 31;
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

struct Room;
/* The map_tile_heights calls below build its byte arguments in their stack slots (see stack_arg.h). */

u32 enemy_move_step_z_2(struct FieldObj *enemy)
{
    if (enemy->moveTime == 0)
        return 0;
    enemy->zOffset += enemy->moveStepZ;
    enemy->moveTime--;
    return enemy->moveTime != 0;
}

/* Starts a vertical move to `target` that takes `frames` frames. */
void enemy_start_timed_move_z(struct FieldObj *enemy, s32 target, u16 frames, u8 rel)
{
    if (rel != 0)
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
    s32 result = 0;

    if (aStart + aSpan >= bStart && aStart <= bStart + bSpan)
    {
        result = 1;
    }
    return result;
}

u8 objs_overlap_y_1(struct FieldObj *enemy, struct FieldObj *other)
{
    s32 overlap = 0;

    if (enemy->posY >= other->posY - other->boxDepth && enemy->posY - enemy->boxDepth <= other->posY)
    {
        overlap = 1;
    }
    return overlap;
}

u8 objs_overlap_x_1(struct FieldObj *a, struct FieldObj *b)
{
    u16 halfA = DIV(a->boxWidth, 2);
    u16 halfB = DIV(b->boxWidth, 2);
    s32 result = 0;

    if (a->posX + halfA >= b->posX - halfB && a->posX - halfA <= b->posX + halfB)
    {
        result = 1;
    }
    return result;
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
            if (!(z < ceilZ) && stepZ >= 0)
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
    u8 activeIdx[4];
    s16 box[8];

    if (find_active_entry(room, activeIdx) == 0)
    {
        steps->now = enemy_start_wander_move;
    }
    else
    {
        struct FieldObj *bro = room_entry(room, activeIdx[0]);
        const struct SpinyParams *rec = enemy->ai.rec;

        ENEMY_BOX_TO_PIXELS(box, rec->sight);
        if ((u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]) == 0)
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
    u8 activeIdx[4];
    s16 box[8];
    s32 step[2];
    struct FieldObj *bro;
    struct FieldObjAi *sub;
    s32 pixX;
    s32 pixY;
    s32 side;

    if (find_active_entry(room, activeIdx) == 0)
    {
        steps->now = enemy_start_wander_move;
        return;
    }
    sub = &enemy->ai;
    bro = room_entry(room, activeIdx[0]);
    axis_chaser_pick_step(enemy, bro, 0, step);
    vec2_from_fx8(step, step);
    pixX = DIV(enemy->posX, 0x100);
    pixY = DIV(enemy->posY, 0x100);
    box[0] = (step[0] > 0 ? 0 : step[0]) + pixX - 16;
    box[3] = (step[1] > 0 ? 0 : step[1]) + pixY - 16;
    box[1] = (step[0] < 0 ? 0 : step[0]) + pixX + 16;
    box[2] = (step[1] < 0 ? 0 : step[1]) + pixY + 16;
    if (point_in_box(box, bro, 0x7FFF, 0) != 0)
    {
        u8 roll = RANDOM(100);

        if (roll > 90 && (roll & 1) != 0)
        {
            vec2_to_fx8(step, step);
        }
        else
        {
            s32 stepX = step[0];

            if (stepX != 0)
            {
                side = stepX << 8;
                if ((((u8)RANDOM(2) ^ 1) & 1) != 0)
                    side = -side;
                step[1] = side;
                step[0] = 0;
            }
            else
            {
                side = step[1];
                side <<= 8;
                if ((((u8)RANDOM(2) ^ 1) & 1) != 0)
                    side = -side;
                step[0] = side;
                step[1] = stepX;
            }
        }
    }
    else
    {
        vec2_to_fx8(step, step);
    }
    enemy_start_walk(enemy, 1, step[0], step[1]);
    steps->now = enemy_wander_move;
    sub->steps.next = axis_chaser_look;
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
        s32 noJump = 0;

        if (enemy->jumpFrame + 1 == 0)
        {
            noJump = 1;
        }
        done = noJump;
    }
    if (enemy->moveHeld)
    {
        enemy_jump_step(enemy);
    }
    else
    {
        s32 noJump = 0;

        if (enemy->jumpFrame + 1 == 0)
        {
            noJump = 1;
        }
        done = noJump;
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
    s16 bounds[8];
    u8 activeIdx;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    if (enemy->ai.ready)
    {
        struct FieldObjWander *wander = &enemy->ai.params.wander;

        if (find_active_entry(room, &activeIdx) != 0)
        {
            struct FieldObj *entry = room_entry(room, activeIdx);

            bounds[0] = wander->areaLeft;
            bounds[1] = wander->areaRight;
            bounds[2] = wander->areaBottom;
            bounds[3] = wander->areaTop;
            if (point_in_box(bounds, entry, 0x7FFF, 0) != 0)
                enemy->ai.state = super_fly_enter_chase;
        }
    }
}

/* Hops after the active bro until they have left its reach. */
void super_fly_chase(struct Room *room, struct FieldObj *enemy)
{
    s16 bounds[8];
    u8 broIdx;
    s32 coord;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    if (enemy->ai.ready && find_active_entry(room, &broIdx) != 0)
    {
        s16 *tile = enemy->ai.sensor;
        struct FieldObj *bro = room_entry(room, broIdx);
        s16 *out = bounds;

        coord = tile[0];
        out[0] = CELL_MIDDLE(coord); /* min x */
        tile++;
        coord = tile[0];
        out[3] = CELL_MIDDLE(coord); /* min y */
        tile++;
        coord = tile[0];
        out[1] = CELL_MIDDLE(coord); /* max x */
        coord = tile[1];
        out[2] = CELL_MIDDLE(coord); /* max y */
        if (point_in_box(bounds, bro, 0x7FFF, 0) == 0)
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
    enemy_start_walk(enemy, 1, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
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
    enemy_pick_move_around(enemy, room_entry_or_bro(room, 0xFF));
    enemy_start_walk(enemy, 1, PIXELS(enemy->ai.vecX), PIXELS(enemy->ai.vecY));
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
    u8 activeIdx[4];
    s16 box[8];
    s32 timer;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    timer = enemy->ai.timer;
    if (timer == 0)
    {
        if (find_active_entry(room, activeIdx) != 0)
        {
            const struct BeanieParams *rec = enemy->ai.rec;
            struct FieldObj *bro = room_entry(room, activeIdx[0]);

            ENEMY_BOX_TO_PIXELS(box, rec->sight);
            if ((u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]) != 0)
            {
                enemy->ai.state = beanie_enter_chase;
                enemy->ai.nextState = beanie_chase;
            }
        }
    }
    else
    {
        enemy->ai.timer = timer - 1;
    }
}

/* Faces the active bro and waits. Once ready it dashes if they are close enough (attack), else it goes back
 * to wandering. */
void beanie_chase(struct Room *room, struct FieldObj *enemy)
{
    u8 activeIdx[4];
    s16 box[8];
    struct FieldObjAi *sub;
    struct FieldObj *bro;
    s32 heading;
    s8 *hitRect;
    struct EnemySteps *steps;

    sub = &enemy->ai;
    if (find_active_entry(room, activeIdx) == 0)
    {
        activeIdx[0] = room->leader;
    }
    bro = room_entry(room, activeIdx[0]);
    heading = vector_dir8_u16(bro->posX - enemy->posX, bro->posY - enemy->posY);
    if (heading != enemy->dir)
        obj_set_dir(enemy, heading);

    steps = &sub->steps;
    steps->now(room, enemy, steps);
    if (sub->ready)
    {
        /* Hit box bytes in 1/16 units: x0, y0, z above, x1, y1, z below. */
        hitRect = sub->rec + 0x30;
        enemy->state = OBJ_STATE_TURN_WALK;
        box[0] = hitRect[0] << 4;
        hitRect++;
        box[2] = hitRect[0] << 4;
        hitRect++;
        box[4] = hitRect[0] << 4;
        hitRect++;
        box[1] = hitRect[0] << 4;
        hitRect++;
        box[3] = hitRect[0] << 4;
        hitRect++;
        box[5] = hitRect[0] << 4;
        if ((u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]) != 0)
        {
            sub->state = beanie_dash;
            sub->nextState = beanie_enter_wander;
            steps->now = enemy_start_dash;
            sub->steps.next = enemy_start_dash;
        }
        else
        {
            sub->state = beanie_enter_wander;
        }
    }
}

/* As beanie_wander, for a Beanie that only goes for a bro in its zone. */
void beanie_zone_wander(struct Room *room, struct FieldObj *enemy)
{
    u8 activeIdx[4];
    s16 box[8];
    s16 *bp;
    s32 timer;
    s32 v;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    timer = enemy->ai.timer;
    if (timer == 0)
    {
        if (find_active_entry(room, activeIdx) != 0)
        {
            const struct HuntSensor *sensor = enemy->ai.sensor;
            struct FieldObj *bro = room_entry(room, activeIdx[0]);

            /* zone tiles to tile centres in pixels: left, right, bottom, top */
            bp = box;
            v = sensor->zone.left;
            bp[0] = CELL_MIDDLE(v);
            v = sensor->zone.top;
            bp[3] = CELL_MIDDLE(v);
            v = sensor->zone.right;
            bp[1] = CELL_MIDDLE(v);
            v = sensor->zone.bottom;
            bp[2] = CELL_MIDDLE(v);
            if (point_in_box(bp, bro, 0x7FFF, 0) != 0)
            {
                const struct BeanieParams *rec = enemy->ai.rec;

                ENEMY_BOX_TO_PIXELS(bp, rec->sight);
                if ((u8)boxes_overlap_oriented(bp, enemy, bro, bp[4], bp[5]) != 0)
                {
                    enemy->ai.state = beanie_enter_chase;
                    enemy->ai.nextState = beanie_zone_chase;
                }
            }
        }
    }
    else
    {
        enemy->ai.timer = timer - 1;
    }
}

/* Runs after the bro it has seen. When a move is over it dashes if he is in front of it, or gives up if he
 * has left its area. */
void beanie_zone_chase(struct Room *room, struct FieldObj *enemy)
{
    u8 entryIdx[4];
    s16 box[8];
    struct FieldObj *bro;
    s32 heading;
    s32 v;
    s16 *boxPtr;
    struct EnemySteps *steps;
    struct FieldObjAi *sub = &enemy->ai;

    if (find_active_entry(room, entryIdx) == 0)
    {
        entryIdx[0] = room->leader;
    }
    bro = room_entry(room, entryIdx[0]);
    heading = vector_dir8_u16(bro->posX - enemy->posX, bro->posY - enemy->posY);
    if (heading != enemy->dir)
        obj_set_dir(enemy, heading);

    steps = &sub->steps;
    steps->now(room, enemy, steps);
    if (sub->ready)
    {
        const struct HuntSensor *sensor = sub->sensor;

        bro = room_entry(room, entryIdx[0]);
        boxPtr = box;
        v = sensor->zone.left;
        boxPtr[0] = CELL_MIDDLE(v);
        v = sensor->zone.top;
        boxPtr[3] = CELL_MIDDLE(v);
        v = sensor->zone.right;
        boxPtr[1] = CELL_MIDDLE(v);
        v = sensor->zone.bottom;
        boxPtr[2] = CELL_MIDDLE(v);
        enemy->state = OBJ_STATE_TURN_WALK;
        if (point_in_box(box, bro, 0x7FFF, 0) != 0)
        {
            const struct BeanieParams *rec = sub->rec;

            ENEMY_BOX_TO_PIXELS(box, rec->attack);
            if ((u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]) != 0)
            {
                sub->state = beanie_dash;
                sub->nextState = beanie_zone_enter_wander;
                steps->now = enemy_start_dash;
                sub->steps.next = enemy_start_dash;
                return;
            }
        }
        sub->state = beanie_zone_enter_wander;
    }
}

/* Wanders and looks for the active bro every lookInterval frames; it throws its bone at one in sight. */
void dry_bones_wander(struct Room *room, struct FieldObj *enemy)
{
    u8 activeIdx[4];
    s16 box[8];
    struct EnemySteps *steps;
    s32 timer;

    steps = &enemy->ai.steps;
    steps->now(room, enemy, steps);
    timer = enemy->ai.timer;
    if (timer == 0)
    {
        if (find_active_entry(room, activeIdx) != 0)
        {
            struct FieldObj *bro = room_entry(room, activeIdx[0]);
            const struct HuntParams *rec = enemy->ai.rec;

            ENEMY_BOX_TO_PIXELS(box, rec->sight);
            if ((u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]) != 0)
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
        enemy->ai.timer = timer - 1;
    }
}

/* Puts the bone into its hand, on the side it faces, and picks one of the four throws; the bone flies after
 * that throw's wait. */
void dry_bones_ready_bone(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *child = enemy->u.enemy.body;
    struct FieldObjAi *sub = &child->ai;
    struct FieldObjWander *params = &child->ai.params.wander;
    s32 spawnX;
    s32 spawnY;
    s32 spawnZ;
    u16 pick = RANDOM(4);

    enemy->allowsActions = 0;
    obj_set_dir_anim(child, 8, enemy->dir >> 1);
    obj_set_anim_speed(child, child->ai.params.wander.animSpeed[pick]);
    obj_set_move_speed(child, params->speed[pick]);
    obj_set_active(child, 1);
    obj_set_visible(child, 1);
    child->state = OBJ_STATE_PLAY;
    child->blockedByOpenTop = 0;
    child->stoppedByTiles = 0;
    child->airborne = 0;
    child->followsFloor = 0;
    spawnX = enemy->posX;
    spawnY = enemy->posY;
    spawnZ = enemy->posZ + enemy->zOffset + 0x600;
    switch ((u32)enemy->dir)
    {
    case DIR8_UP:
        spawnY -= 0x100;
        break;
    case DIR8_RIGHT:
        spawnX += 0x800;
        spawnY += 0x100;
        break;
    case DIR8_DOWN:
        spawnY += 0x100;
        break;
    default:
        spawnX -= 0x800;
        spawnY += 0x100;
        break;
    }
    obj_place(child, spawnX, spawnY, spawnZ, 1, 0);
    obj_set_dir_anim(enemy, (enemy->dir >> 1) + 4, 0);
    enemy->state = OBJ_STATE_PLAY;
    sub->waitTimer = params->wait[pick];
    if (sub->waitTimer != 0)
    {
        steps->now = dry_bones_wait_throw;
        enemy->u.enemy.body->ai.steps.afterWait = dry_bones_throw_bone;
    }
    else
    {
        sub->state = sub->nextState;
        sub->state(room, enemy);
    }
}

/* Runs the throw. If the bone would start inside a wall it is put away and the Dry Bones wanders on. */
void dry_bones_throw(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *body = enemy->u.enemy.body;

    room_entry_or_bro(room, 0xFF);
    if (enemy_body_blocked(room, body, body->posX, body->posY, body->posZ + body->zOffset, 1, NULL) != 0)
    {
        obj_set_visible(body, 0);
        obj_set_active(body, 0);
        enemy->state = OBJ_STATE_TURN_WALK;
        obj_set_dir_anim(enemy, enemy->dir >> 1, 0);
        enemy->ai.state = dry_bones_enter_wander; /* state */
    }
    else
    {
        dry_bones_throw_bone(room, enemy, &enemy->ai.steps);
        enemy->ai.state = enemy_run_until_ready; /* state */
        enemy->ai.nextState = dry_bones_enter_wander;      /* state once the move is done */
    }
}

/* Throws the bone in the direction it faces; the throw has a random length. */
void dry_bones_throw_bone(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *sprite = enemy->u.enemy.body;
    struct FieldObj *bro = room_entry_or_bro(room, 0xFF);
    s32 dist;
    s32 x;
    s32 y;

    dist = SQRT((bro->posX - sprite->posX) / 4 * (bro->posX - sprite->posX) / 4 +
                (bro->posY - sprite->posY) / 4 * (bro->posY - sprite->posY) / 4);
    y = sprite->ai.params.wander.length[RANDOM(2)];
    x = ((bro->posX - sprite->posX) << 6) / dist * y + sprite->posX;
    y = ((bro->posY - sprite->posY) << 6) / dist * y + sprite->posY;
    enemy_start_boomerang(sprite, 0, x, y);
    enemy_boomerang_step(sprite);

    sprite->stoppedByTiles = 1;
    sprite->shadowKind = 0;
    sprite->shadowKind = 1;
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = dry_bones_fly_bone;
}

/* Flies the bone out and back. A wall turns it round. */
void dry_bones_fly_bone(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *body = enemy->u.enemy.body;
    s16 speed;

    if (HIT_TILE(body))
    {
        body->moveStepX += body->gravity;
        speed = body->moveStepX;
        body->moveStepX = -speed;
        body->stoppedByTiles = 0;
    }
    if (enemy_check_move(room, body) == 1)
    {
        enemy_boomerang_step(body);
    }
    else
    {
        steps->now = dry_bones_catch_bone;
        body->activeOffscreen = 0;
    }
}

struct ZoneLocals
{
    u8 idx;
    u8 filler1[3];
    s16 box[8];
};

/* As dry_bones_wander, for a Dry Bones that only goes for a bro in its zone. */
void dry_bones_zone_wander(struct Room *room, struct FieldObj *enemy)
{
    struct EnemySteps *steps = &enemy->ai.steps;
    struct ZoneLocals loc;
    struct FieldObj *bro;
    const struct HuntSensor *sensor;
    s16 *bounds;
    const struct HuntParams *rec;

    steps->now(room, enemy, steps);
    if (enemy->ai.timer == 0)
    {
        if (find_active_entry(room, &loc.idx) == 0)
        {
            return;
        }
        bro = room_entry(room, loc.idx);
        /* the zone: tile coordinates to pixel centres */
        sensor = enemy->ai.sensor;
        bounds = loc.box;
        bounds[0] = sensor->zone.left * 0x10 + 8;
        bounds[3] = sensor->zone.top * 0x10 + 8;
        bounds[1] = sensor->zone.right * 0x10 + 8;
        bounds[2] = sensor->zone.bottom * 0x10 + 8;
        if (point_in_box(bounds, bro, 0x7FFF, 0) == 0)
        {
            return;
        }
        rec = enemy->ai.rec;
        ENEMY_BOX_TO_PIXELS(bounds, rec->sight);
        if ((u8)boxes_overlap_oriented(bounds, enemy, bro, bounds[4], bounds[5]) == 0)
        {
            return;
        }
        enemy->ai.ready = 0;
        enemy->ai.busy = 1;
        enemy->ai.state = enemy_run_until_ready;
        enemy->ai.nextState = dry_bones_zone_throw;
        steps->now = dry_bones_ready_bone;
        return;
    }
    enemy->ai.timer--;
}

/* As dry_bones_throw, and stops when the bro has left the zone or its sight. */
void dry_bones_zone_throw(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *behavior = &enemy->ai;
    struct FieldObj *body = enemy->u.enemy.body;
    struct ZoneLocals loc;
    const struct HuntSensor *sensor;
    s16 *bounds;

    room_entry_or_bro(room, 0xFF);
    if (enemy_body_blocked(room, body, body->posX, body->posY, body->posZ + body->zOffset, 1, NULL) == 0 &&
        find_active_entry(room, &loc.idx) != 0)
    {
        struct FieldObj *bro = room_entry(room, loc.idx);

        /* the zone: tile coordinates to pixel centres */
        sensor = enemy->ai.sensor;
        bounds = loc.box;
        bounds[0] = sensor->zone.left * 0x10 + 8;
        bounds[3] = sensor->zone.top * 0x10 + 8;
        bounds[1] = sensor->zone.right * 0x10 + 8;
        bounds[2] = sensor->zone.bottom * 0x10 + 8;
        if (point_in_box(bounds, bro, 0x7FFF, 0) != 0)
        {
            const struct HuntParams *rec = enemy->ai.rec;

            ENEMY_BOX_TO_PIXELS(bounds, rec->sight);
            if ((u8)boxes_overlap_oriented(bounds, enemy, bro, bounds[4], bounds[5]) != 0)
            {
                dry_bones_throw_bone(room, enemy, &enemy->ai.steps);
                enemy->ai.state = enemy_run_until_ready;
                enemy->ai.nextState = dry_bones_zone_enter_wander;
                return;
            }
        }
    }
    obj_set_visible(body, 0);
    obj_set_active(body, 0);
    enemy->state = OBJ_STATE_TURN_WALK;
    obj_set_dir_anim(enemy, enemy->dir >> 1, 0);
    behavior->state = dry_bones_zone_enter_wander;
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
    struct FieldObj *body = enemy->u.enemy.body;
    u8 spriteCell = body->sprite->frame;

    if (spriteCell == (enemy->dir >> 1))
    {
        enemy->allowsActions = 1;
        obj_set_visible(body, 0);
        obj_set_active(body, 0);
        body->shadowKind = 0;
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
        if (RANDOM(0x64) < (u32)((const struct BeanieParams *)enemy->ai.rec)->glideChance)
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
    s16 box[8];
    u8 slot;
    struct FieldObj *bro;

    if (find_active_entry(room, &slot) == 0)
    {
        steps->now = enemy_start_wander_move;
        return;
    }
    bro = room_entry(room, slot);
    CpuFill16(0, box, 0x10);
    box[0] = enemy->posX - 0x2000; /* left */
    box[3] = enemy->posY - 0x2000; /* top */
    box[1] = enemy->posX + 0x2000; /* right */
    box[2] = enemy->posY + 0x2000; /* bottom */
    if (point_in_box(box, bro, 0x7FFF, 0) == 0)
    {
        steps->now = enemy_start_wander_move;
        return;
    }
    steps->now = hoverer_wait;
    enemy->animSpeed = 0x7F;
    enemy->ai.timer = 120;
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
}

/* Waits in the ground until the active bro is in its zone. */
void sworm_wait_hidden(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 *cells = enemy->ai.sensor;
    struct ZoneLocals loc;

    if (find_active_entry(room, &loc.idx) != 0)
    {
        struct FieldObj *bro = room_entry(room, loc.idx);
        s16 *bounds = loc.box;

        bounds[0] = *cells * 0x10 + 8;
        cells++;
        bounds[3] = *cells * 0x10 + 8;
        cells++;
        bounds[1] = *cells * 0x10 + 8;
        bounds[2] = cells[1] * 0x10 + 8;
        if (point_in_box(bounds, bro, 0x7FFF, 0) != 0)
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
    struct FieldObjAi *aiBlock = &enemy->ai;
    u16 blocked16;
    s32 height;
    s32 outB;
    s32 outC;
    s32 qx;
    s32 qy;
    s32 x;
    s32 y;

    sworm_pick_spot(enemy, room_entry_or_bro(room, 0xFF));
    blocked16 = 0;

    qx = (PIXELS(enemy->ai.vecX) - enemy->posX) / 4;
    qy = (PIXELS(enemy->ai.vecY) - enemy->posY) / 4;
    enemy->ai.moveFrames = SQRT(qx * qx + qy * qy) << 2;
    enemy->ai.waitTimer = enemy->ai.params.wander.wait[enemy->ai.index];

    x = PIXELS(enemy->ai.vecX);
    enemy->posX = x;
    y = PIXELS(enemy->ai.vecY);
    enemy->posY = y;
    enemy->posZ = -1;
    enemy->zOffset = 0;

    TILE_QUERY_CONST(room->map, x, y, &height, &outB, &outC, (u8)0, (u8)1);
    enemy->posZ = height;
    if (enemy_body_blocked(room, enemy, enemy->posX, enemy->posY, height + enemy->zOffset, 1, &blocked16) ==
        0)
    {
        u8 subHit = OBJ_CALL(enemy, stopAtTiles);

        if (subHit == 0 && (((u8)blocked16 ^ 1) & 1) != 0 &&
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
    if (aiBlock->waitTimer != 0)
    {
        steps->now = enemy_wait;
    }
    else
    {
        steps->now = steps->next;
        aiBlock->ready = 1;
        aiBlock->busy = 0;
    }
}

/* Rises from the ground facing the bro. */
void sworm_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct Sprite *sprite = enemy->sprite;

    if (sprite->flags.bits.animDone)
    {
        struct FieldObjAi *ai = &enemy->ai;
        struct FieldObj *bro = room_entry_or_bro(room, 0xFF);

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
    u16 *holdTimer = &enemy->ai.timer;
    s32 timeLeft = *holdTimer;

    if (timeLeft == 0)
    {
        if (sprite->flags.bits.animDone)
        {
            obj_set_dir_anim(enemy, (enemy->dir >> 1) + 4, 0);
            *holdTimer = enemy->ai.params.orbit.holdTimes[RANDOM(4)];
            sprite->flags.bits.animDone = 0;
            if (*holdTimer != 0)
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
    else
    {
        s32 left = timeLeft - 1;

        *holdTimer = left;
        if ((left << 16) != 0)
        {
            return;
        }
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
            enemy->ai.thread.flags &= 0xFBFF;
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
    s32 timer = enemy->ai.timer - 1;

    enemy->ai.timer = timer;
    if ((timer << 16) == 0)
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
    s16 box[8];

    if (enemy->ai.timer == 0)
    {
        if (troopea_sees_bro(room, enemy, &bro))
        {
            if (((const struct GuardSensor *)enemy->ai.sensor)->hasZone == 0)
            {
                steps->now = troopea_notice;
                return;
            }
            enemy_load_box(box, enemy, BOX_IN_PARAMS | BOX_U16, OFFSET_OF(struct GuardSensor, zone));
            if (point_in_box(box, bro, 0x7FFF, 0))
            {
                steps->now = troopea_notice;
                return;
            }
        }
        ai->timer = rec->lookInterval;
    }
    else
    {
        enemy->ai.timer -= 1;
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
    enemy->sprite->animSpeed = *(rec->noticeAnimSpeed + enemy->ai.index);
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

    enemy->sprite->animSpeed = *(rec->noticeAnimSpeed + enemy->ai.index);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    sprite_set_anim(enemy->sprite, 4, 0, NULL, 0);
    sprite_step_anim(enemy->sprite);
    enemy->ai.waitTimer = *(rec->noticeTime + enemy->ai.index);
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
    enemy->sprite->animSpeed = *(rec->homeAnimSpeed + ai->index);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    obj_set_dir_anim(enemy, DIV(vector_dir8(ai->homeX - enemy->posX, ai->homeY - enemy->posY), 2), 0);
    speed = *(rec->homeSpeed + ai->index);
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
    const struct ParatroopeaParams *rec = enemy->ai.rec;
    EnemyStep current;
    u8 amplitude;
    s32 bobSpeed;
    u16 height;
    u16 rate;
    s32 targetHeight;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    current = enemy->ai.steps.now;
    if (current == paratroopea_start_fall || current == paratroopea_fall ||
        current == paratroopea_start_rise || current == paratroopea_rise ||
        current == paratroopea_start_strike || current == paratroopea_strike ||
        current == paratroopea_start_climb || current == paratroopea_climb)
        return;
    amplitude = rec->hover.bobAmp;
    enemy->zOffset = (enemy->pivotZ - enemy->posZ) + amplitude * (gSineTable[enemy->arcPos & 0xFF] / 0x40);
    bobSpeed = enemy->arcStep;
    enemy->arcPos = (((enemy->sprite->animSpeed * bobSpeed + 8) / 0x10) + enemy->arcPos) & 0xFF;
    height = rec->hover.height;
    rate = rec->hover.speed;
    targetHeight = CELLS(height);
    if (enemy->pivotZ - enemy->posZ > targetHeight)
    {
        enemy->pivotZ -= rate;
        if (enemy->pivotZ - enemy->posZ <= targetHeight)
            enemy->pivotZ = enemy->posZ + targetHeight;
    }
    else if (enemy->pivotZ - enemy->posZ < targetHeight)
    {
        enemy->pivotZ += rate;
        if (enemy->pivotZ - enemy->posZ >= targetHeight)
            enemy->pivotZ = enemy->posZ + targetHeight;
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
    const struct ParatroopeaParams *rec = enemy->ai.rec;
    u16 *waitLeft = &enemy->ai.timer;
    s32 left = *waitLeft;
    s32 next;

    if (left == 0)
    {
        if (enemy_bro_in_sight(room, enemy))
        {
            steps->now = paratroopea_start_rise;
            return;
        }
        next = rec->lookInterval;
    }
    else
    {
        next = left - 1;
    }
    *waitLeft = next;
    if (enemy_move_step_4(enemy))
    {
        return;
    }
    ai->waitTimer = RANDOM_OF(wander->wait, 4);
    steps->now = enemy_wait;
    steps->afterWait = paratroopea_start_wander;
}

/* Rises for its attack, to one of four heights above the bro and turned to them. Where it began is kept for the
 * way back. */
void paratroopea_start_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 relative = TRUE;
    struct FieldObjAi *ai = &enemy->ai;
    const struct ParatroopeaParams *rec = enemy->ai.rec;
    s32 partnerTop;
    s32 entTop;
    s32 jumpHeight;
    s32 jumpDz;
    s32 dx;
    s32 dy;
    s32 absDx;
    s32 absDy;
    struct FieldObj *bro = enemy_target_bro(room);

    ai->index = RANDOM(4);
    jumpHeight = *(((const struct ParatroopeaParams *)ai->rec)->riseHeight + ai->index);

    partnerTop = bro->posZ + bro->zOffset;
    entTop = enemy->posZ + enemy->zOffset;
    if (entTop > partnerTop)
    {
        jumpDz = CELLS(jumpHeight);
    }
    else
    {
        jumpDz = partnerTop + CELLS(jumpHeight) - entTop;
    }

    enemy_start_move_xyz(enemy, 0, 0, jumpDz,
                         *(((const struct ParatroopeaParams *)ai->rec)->riseSpeed + ai->index), relative);

    dx = bro->posX - enemy->posX;
    absDx = dx;
    if (dx < 0)
    {
        absDx = -dx;
    }
    dy = bro->posY - enemy->posY;
    absDy = dy;
    if (dy < 0)
    {
        absDy = -dy;
    }

    if (absDx > absDy)
    {
        if (dx >= 0)
        {
            enemy->dir = DIR8_RIGHT;
        }
        else
        {
            enemy->dir = DIR8_LEFT;
        }
    }
    else if (dy >= 0)
    {
        enemy->dir = DIR8_DOWN;
    }
    else
    {
        enemy->dir = DIR8_UP;
    }

    enemy->state = OBJ_STATE_PLAY;
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy), 0);

    enemy->sprite->animSpeed = *(rec->riseAnimSpeed + ai->index);

    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    ai->homeZ = enemy->posZ;
    ai->homeZOffset = enemy->zOffset;
    steps->now = paratroopea_rise;
}

/* Aims at where the bro will be in 16 frames and drops on them. If it is not above the bro it rises again. */
void paratroopea_start_strike(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *hop = &enemy->ai;
    const struct ParatroopeaParams *rec = enemy->ai.rec;
    u16 speed;
    u8 flag = 0;
    struct FieldObj *bro = enemy_target_bro(room);

    hop->homeZ = enemy->posZ;
    hop->homeZOffset = enemy->zOffset;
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
    speed = *(((const struct ParatroopeaParams *)hop->rec)->strikeSpeed + hop->index);
    {
        s32 tx = bro->posX + bro->speedX * 16;
        s32 ty = bro->posY + bro->speedY * 16;
        s32 dx;
        s32 dy;
        s32 adx;

        enemy_start_move(enemy, tx, ty, speed, flag);
        enemy->speedX /= 2;
        enemy->speedY /= 2;
        enemy_start_leap_z(enemy, bro->posZ + bro->zOffset, speed, 0, hop->homeZ + hop->homeZOffset);
        dx = tx - enemy->posX;
        adx = dx < 0 ? -dx : dx;
        dy = ty - enemy->posY;
        if (adx > (dy < 0 ? -dy : dy))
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
    enemy->sprite->animSpeed = *(rec->strikeAnimSpeed + hop->index);
    steps->now = paratroopea_strike;
}

void paratroopea_strike(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 h0;
    s32 h1;
    s32 h2;
    struct MapTile *tile;
    u32 dir;

    if (enemy_leap_z_step(enemy) == 0)
    {
        enemy->arcPos = 0;
        enemy->pivotZ = enemy->posZ + enemy->zOffset;
        steps->now = paratroopea_start_climb;
        return;
    }
    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;
    dir = enemy->dir;
    switch (dir)
    {
    case 0:
        if ((OBJ_CALL(enemy, stopAtTiles) & 1) == 0)
            return;
        {
            s32 x = DIV(enemy->posX, 0x1000);
            s32 y = DIV(enemy->posY, 0x1000);

            y--;
            tile = obj_tile_heights(enemy, x, y, &h0, &h1, &h2);
        }
        if (room->room == 0x81)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
            {
                if (enemy->posY > 0x274FF)
                    return;
                if (enemy->posX <= 0xA00)
                    return;
            }
            if (tile->openTop)
                break;
        }
        if (room->room == 0x83)
        {
            if (paratroopea_can_land(room, enemy, h0, h1, h2) == 0)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF && enemy->posX <= 0x8000)
                break;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF && enemy->posZ + enemy->zOffset <= 0x2000)
                break;
            if (enemy->posY > 0x26BFF && enemy->posZ + enemy->zOffset <= 0x2000)
                break;
            if (enemy->posX > 0x19BFF && enemy->posZ + enemy->zOffset <= 0x3000)
                break;
        }
        else if (room->room == 0x157 || room->room == 0x16D)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF && enemy->zOffset <= 0x800)
                break;
            if (room->room == 0x16D && h0 >= 0 && h1 == -1 && h2 == -1)
            {
                if (enemy->zOffset <= 0xC00)
                    break;
                return;
            }
        }
        else if (room->room == 0x165 || room->room == 0x170 || room->room == 0x171)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            {
                if (enemy->zOffset <= 0x3000)
                    break;
            }
            else if (h0 == 0x4000 && h1 == 0x4000 && h2 == 0x7FFFFFFF)
                break;
        }
        else if (room->room == 0x16B)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
        }
        if (!(((h0 != 0 && h1 != 0) || (h0 == 0 && h1 == 0)) && h2 == 0x7FFFFFFF))
            break;
        return;
    case 2:
        if ((OBJ_CALL(enemy, stopAtTiles) & 2) == 0)
            return;
        {
            s32 x = DIV(enemy->posX, 0x1000);
            s32 y;

            x++;
            y = DIV(enemy->posY, 0x1000);
            tile = obj_tile_heights(enemy, x, y, &h0, &h1, &h2);
        }
        if (room->room == 0x7A && enemy->posX > 0x2C3FF)
            return;
        if (room->room == 0x81)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
            {
                if (enemy->posY > 0x274FF)
                    return;
                if (enemy->posX <= 0xA00)
                    return;
            }
            if (tile->openTop)
                break;
        }
        if (room->room == 0x83)
        {
            if (enemy->posX > 0x19BFF && enemy->posZ + enemy->zOffset <= 0x3000)
                break;
        }
        else if (room->room == 0x157 || room->room == 0x16D)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF && enemy->zOffset <= 0x800)
                break;
            if (room->room == 0x16D && h0 >= 0 && h1 == -1 && h2 == -1)
            {
                if (enemy->zOffset <= 0xC00)
                    break;
                return;
            }
        }
        else if (room->room == 0x165 || room->room == 0x170 || room->room == 0x171)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            {
                if (enemy->zOffset <= 0x3000)
                    break;
            }
            else if (h0 == 0x4000 && h1 == 0x4000 && h2 == 0x7FFFFFFF)
                break;
        }
        else if (room->room == 0x16B)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
        }
        if (!(((h0 != 0 && h1 != 0) || (h0 == 0 && h1 == 0)) && h2 == 0x7FFFFFFF))
            break;
        return;
    case 4:
        if ((OBJ_CALL(enemy, stopAtTiles) & 4) == 0)
            return;
        {
            s32 x = DIV(enemy->posX, 0x1000);
            s32 y = DIV(enemy->posY, 0x1000);

            y++;
            tile = obj_tile_heights(enemy, x, y, &h0, &h1, &h2);
        }
        if (room->room == 0x81)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
            {
                if (enemy->posY > 0x274FF)
                    return;
                if (enemy->posX <= 0xA00)
                    return;
            }
            if (tile->openTop)
                break;
        }
        if (room->room == 0x83)
        {
            if (paratroopea_can_land(room, enemy, h0, h1, h2) == 0)
                return;
            if (enemy->posY > 0x26BFF && enemy->posZ + enemy->zOffset <= 0x2000)
                break;
            if (enemy->posX > 0x19BFF && enemy->posZ + enemy->zOffset <= 0x3000)
                break;
        }
        else if (room->room == 0x157 || room->room == 0x16D)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF && enemy->zOffset <= 0x800)
                break;
            if (room->room == 0x16D && h0 >= 0 && h1 == -1 && h2 == -1)
            {
                if (enemy->zOffset <= 0xC00)
                    break;
                return;
            }
        }
        else if (room->room == 0x165 || room->room == 0x170 || room->room == 0x171)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            {
                if (enemy->zOffset <= 0x3000)
                    break;
            }
            else if (h0 == 0x4000 && h1 == 0x4000 && h2 == 0x7FFFFFFF)
                break;
        }
        else if (room->room == 0x16B)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
        }
        if (((h0 != 0 && h1 != 0) || (h0 == 0 && h1 == 0)) && h2 == 0x7FFFFFFF)
            return;
        {
            s32 x = DIV(enemy->posX, 0x1000);
            s32 y;

            x--;
            y = DIV(enemy->posY, 0x1000);
            y++;
            obj_tile_heights(enemy, x, y, &h0, &h1, &h2);
        }
        if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            return;
        {
            s32 x = DIV(enemy->posX, 0x1000);
            s32 y;

            x++;
            y = DIV(enemy->posY, 0x1000);
            y++;
            obj_tile_heights(enemy, x, y, &h0, &h1, &h2);
        }
        if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            return;
        break;
    case 6:
        if ((OBJ_CALL(enemy, stopAtTiles) & 8) == 0)
            return;
        {
            s32 x = DIV(enemy->posX, 0x1000);

            x--;
            tile = obj_tile_heights(enemy, x, DIV(enemy->posY, 0x1000), &h0, &h1, &h2);
        }
        if (room->room == 0x81)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
            {
                if (enemy->posY > 0x274FF)
                    return;
                if (enemy->posX <= 0xA00)
                    return;
            }
            if (tile->openTop)
                break;
        }
        if (room->room == 0x83)
        {
            if (paratroopea_can_land(room, enemy, h0, h1, h2) == 0)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            {
                if (enemy->posX <= 0x5000)
                    break;
                if (enemy->posY > 0x26BFF && enemy->posZ + enemy->zOffset <= 0x2000)
                    break;
                if (enemy->posX > 0x19BFF && enemy->posZ + enemy->zOffset <= 0x3000)
                    break;
            }
        }
        else if (room->room == 0x157 || room->room == 0x16D)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF && enemy->zOffset <= 0x800)
                break;
            if (room->room == 0x16D && h0 >= 0 && h1 == -1 && h2 == -1)
            {
                if (enemy->zOffset <= 0xC00)
                    break;
                return;
            }
        }
        else if (room->room == 0x165 || room->room == 0x170 || room->room == 0x171)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            {
                if (enemy->zOffset <= 0x3000)
                    break;
            }
            else if (h0 == 0x4000 && h1 == 0x4000 && h2 == 0x7FFFFFFF)
                break;
        }
        else if (room->room == 0x16B)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
        }
        if (!(((h0 != 0 && h1 != 0) || (h0 == 0 && h1 == 0)) && h2 == 0x7FFFFFFF))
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
    const struct ParatroopeaParams *rec = enemy->ai.rec;

    enemy->state = OBJ_STATE_PLAY;
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy) + 4, 0);
    enemy->u.enemy.unk33E_3 = 1;
    enemy->sprite->animSpeed = *(rec->fallAnimSpeed + enemy->ai.index);
    enemy->ai.waitTimer = *(((const struct ParatroopeaParams *)enemy->ai.rec)->fallWait + RANDOM(4));
    enemy->moveStepZ = ((const struct ParatroopeaParams *)enemy->ai.rec)->fallSpeed[0];
    enemy->gravity = ((const struct ParatroopeaParams *)enemy->ai.rec)->fallGravity[0];
    steps->now = paratroopea_fall;
}

/* Climbs to three cells above the floor. */
void paratroopea_start_climb(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 relative = FALSE;
    s32 floorH;
    s32 layerTop;
    s32 upperFloorH;
    s32 pick;
    u16 speed;
    const struct ParatroopeaParams *rec;

    obj_tile_heights(enemy, TO_CELL(enemy->posX), TO_CELL(enemy->posY), &floorH, &layerTop, &upperFloorH);
    if (upperFloorH != -1)
    {
        floorH = upperFloorH;
    }
    pick = RANDOM(4);
    rec = enemy->ai.rec;
    speed = *(rec->climbSpeed + pick);
    enemy_start_move_xyz(enemy, enemy->posX, enemy->posY, floorH + 0x3000, speed, relative);
    enemy->state = OBJ_STATE_TURN_PLAY;
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy), 0);
    steps->now = paratroopea_climb;
}

/* Flies back to its home. */
void paratroopea_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *base58 = &enemy->ai;
    const struct ParatroopeaParams *rec = enemy->ai.rec;
    u32 facing = vector_heading(enemy->ai.homeX - enemy->posX, enemy->ai.homeY - enemy->posY);

    enemy->heading = facing;
    enemy_start_move(enemy, base58->homeX, base58->homeY,
                     *(((const struct ParatroopeaParams *)base58->rec)->homeSpeed + RANDOM(4)),
                     MOVE_ABSOLUTE);
    enemy->state = OBJ_STATE_TURN_PLAY;
    obj_set_dir_anim(enemy, OBJ_ANIM_DIR(enemy), 0);
    enemy->sprite->animSpeed = *(rec->homeAnimSpeed + base58->index);
    steps->now = paratroopea_return;
}

/* Whether the active bro is in the enemy's sight. If it has a zone, a bro in there is not seen. */
u8 enemy_bro_in_sight(struct Room *room, struct FieldObj *enemy)
{
    u8 partnerIndex;
    s16 box[8];
    struct FieldObj *bro;

    if (find_active_entry(room, &partnerIndex) == 0)
    {
        return 0;
    }
    bro = room_entry(room, partnerIndex);
    if (((const struct ParatroopeaSensor *)enemy->ai.sensor)->hasZone != 0)
    {
        enemy_load_box(box, enemy, BOX_IN_PARAMS | BOX_U16, 0);
        if (point_in_box(box, bro, 0x7FFF, 0) != 0)
        {
            return 0;
        }
    }
    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SightParams, sight));
    if ((u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]) != 0)
    {
        return 1;
    }
    return 0;
}

/* Whether it may come down on the floor that was found: not at a ledge and not left of the room's edge. */
u8 paratroopea_can_land(struct Room *room, struct FieldObj *enemy, s32 h0, s32 h1, s32 h2)
{
    u32 dir = enemy->dir;

    switch (dir)
    {
    case 2:
        if (h0 == 0 && h1 == 0 && h2 == 0x7FFFFFFF)
            return 0;
        break;
    case 6:
        if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == h1)
            return 0;
    case 0:
    case 4:
        if (h0 == 0 && h1 == 0 && h2 == 0x7FFFFFFF)
            return 0;
        if (h0 == 0x2000 && h1 == -1 && h2 == h1 && enemy->posX <= 0x5000)
            return 0;
        break;
    }
    return 1;
}

/* Turns to the bro and takes off from the ground, up to the height at which it hovers. */
void paratroopea_take_off(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct ParatroopeaParams *rec = enemy->ai.rec;
    struct FieldObj *bro = enemy_target_bro(room);

    obj_set_dir_anim(enemy, (u8)DIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2), 0);
    enemy->moveDestZ = enemy->posZ + enemy->zOffset + CELLS(rec->hover.height);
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
    ByteArg zero = { 0 };
    ByteArg one = { 1 };
    s16 box[8];
    u8 k;
    const struct SharpeaSensor *sensor;
    s32 tileA;
    s32 tileB;
    s32 tileC;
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
        for (k = 0; k < sensor->barrierCount; k++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct SharpeaSensor, barriers[k]));
            if (!(enemy->posX >= PIXELS(box[0]) && enemy->posX <= PIXELS(box[1]) &&
                  enemy->posY >= PIXELS(box[3]) && enemy->posY <= PIXELS(box[2])) &&
                nextX >= PIXELS(box[0]) && nextX <= PIXELS(box[1]) && nextY >= PIXELS(box[3]) &&
                nextY <= PIXELS(box[2]))
            {
                enemy->posX -= enemy->speedX;
                enemy->posY -= enemy->speedY;
                enemy->moveTime = 0;
            }
        }
    }
    /* the corner of its box that goes ahead */
    halfWidth = DIV(enemy->boxWidth, 2);
    if (enemy->speedX <= 0)
    {
        cornerDx = 0;
        if (enemy->speedX < 0)
        {
            cornerDx = -halfWidth;
        }
    }
    else
    {
        cornerDx = halfWidth;
    }
    if (enemy->speedY <= 0)
    {
        cornerDy = -enemy->boxDepth;
    }
    else
    {
        cornerDy = 0;
    }
    cornerX = enemy->posX + enemy->speedX + cornerDx;
    cornerY = enemy->posY + enemy->speedY + cornerDy;
    vxBits = enemy->speedX;
    if ((vxBits | (u16)enemy->speedY) != 0 &&
        map_tile_heights(enemy->map, cornerX, cornerY, &tileA, &tileB, &tileC, zero, one)->openTop)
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
    s32 h0;
    s32 h1;
    s32 h2;
    struct FieldObj *bro;
    u16 strength;
    u16 offset;

    if (obj_tile_heights(enemy, TO_CELL(enemy->posX), TO_CELL(enemy->posY), &h0, &h1, &h2)->openTop != 0)
    {
        enemy->ai.bit5 = 1;
        return;
    }
    enemy->state = OBJ_STATE_TURN_PLAY;
    bro = enemy_target_bro(room);
    strength = RANDOM_OF(wander->speed, 4);
    offset = RANDOM_OF(wander->length, 2);
    enemy_wander_to(room, enemy, bro, offset, strength, wander->stepXChance, wander->stepYChance,
                    BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    steps->now = sharpea_wander;
}

/* Wanders, turns round at a barrier and rushes at a bro in sight. */
void sharpea_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *wait = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct SharpeaParams *rec = enemy->ai.rec;
    const struct SharpeaSensor *sensor = enemy->ai.sensor;
    s16 box[8];
    u8 probe;
    struct FieldObj *bro;

    if (sensor->hasBarriers != 0)
    {
        s32 nextX = enemy->posX + enemy->speedX;
        s32 nextY = enemy->posY + enemy->speedY;
        s32 halfWidth = DIV(enemy->boxWidth, 2);

        for (probe = 0; probe < sensor->barrierCount; probe++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16,
                           OFFSET_OF(struct SharpeaSensor, barriers[probe]));
            if (nextX >= PIXELS(box[0]) && nextX <= PIXELS(box[1]) && nextY >= PIXELS(box[3]) &&
                nextY <= PIXELS(box[2]))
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
    if (wait->timer == 0)
    {
        enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SharpeaParams, sight));
        if ((u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]) != 0)
        {
            if (sensor->hasBarriers != 0 && sharpea_behind_barrier(enemy, bro) != 0)
            {
                wait->waitTimer = RANDOM_OF(wander->wait, 4);
                steps->now = enemy_wait;
                steps->afterWait = sharpea_start_wander;
                return;
            }
            steps->now = sharpea_start_rush;
            return;
        }
        wait->timer = rec->lookInterval;
    }
    else
    {
        wait->timer--;
    }
    if (enemy_move_step_2(enemy) == 0)
    {
        wait->waitTimer = RANDOM_OF(wander->wait, 4);
        steps->now = enemy_wait;
        steps->afterWait = sharpea_start_wander;
    }
}

/* Picks the height and the speed of its rush and turns to the bro. */
void sharpea_start_rush(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u16 choice;
    const struct SharpeaParams *rec;
    u16 speed;
    struct FieldObj *bro;

    enemy->ai.bit4 = 0;
    enemy->followsFloor = 0;
    enemy->hasShadow = 1;
    enemy->ai.index = RANDOM(4);
    choice = enemy->ai.index;
    rec = enemy->ai.rec;
    speed = *(rec->riseSpeed + choice);
    enemy_start_leap_z(enemy, enemy->posZ + enemy->zOffset + *(rec->riseHeight + choice), speed, 0, 0);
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
    const struct SharpeaParams *rec = enemy->ai.rec;
    const struct SharpeaSensor *sensor = enemy->ai.sensor;
    struct FieldObj *bro;
    u16 hit;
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
        hit = sensor->hasBarriers;
        if (hit != 0)
        {
            enemy->followsFloor = 1;
            hit = sharpea_behind_barrier(enemy, bro);
            if (hit != 0)
            {
                ai->waitTimer = RANDOM_OF(wander->wait, 4);
                steps->now = enemy_wait;
                steps->afterWait = sharpea_start_wander;
                return;
            }
            enemy->sprite->animSpeed = *(rec->rushAnimSpeed + ai->index);
            speed = *(rec->rushSpeed + ai->index);
            enemy_start_move(enemy, bro->posX, bro->posY, speed, (u8)hit);
        }
        else
        {
            enemy->sprite->animSpeed = *(rec->rushAnimSpeed + ai->index);
            speed = *(rec->rushSpeed + ai->index);
            enemy_start_move(enemy, bro->posX, bro->posY, speed, (u8)hit);
        }
        /* ai->flags, written as a plain byte for the match */
        ai->bit4 = 1;
    }
    else if (enemy_move_step_5(enemy) == 0)
    {
        enemy->ai.waitTimer = *(rec->wait + enemy->ai.index);
        steps->now = enemy_wait;
        steps->afterWait = sharpea_start_wander;
    }
}

/* Behaviour 18: a Lakipea. It holds the first of its Sharpeas, the others are switched off. */
void lakipea_start(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct LakipeaParams *rec = enemy->ai.rec;
    const struct LakipeaSensor *sensor = enemy->ai.sensor;
    u8 n;
    s32 pick;
    u16 *speeds;
    u16 *indexPtr;
    u32 zero;

    enemy->u.enemy.startsWithBody = 1;
    for (n = 1; n < sensor->others + 1; n++)
    {
        struct FieldObj *sibling = (&room->entries[enemy->index])[n];
        sibling->u.enemy.startsWithBody = 0;
        obj_set_visible(sibling, 0);
        obj_set_active(sibling, 0);
    }
    pick = RANDOM(4);
    indexPtr = &ai->index;
    zero = 0;
    *indexPtr = pick;
    ai->waitTimer = *(rec->wait + *indexPtr);
    speeds = (u16 *)((u8 *)rec + *indexPtr * 2);
    enemy->moveSpeed = speeds[3];
    enemy->moveStepX = speeds[3];
    enemy->pivotZ = enemy->posZ + enemy->zOffset;
    enemy->arcPos = zero;
    enemy->arcStep = rec->hover.bobSpeed;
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
    const struct LakipeaParams *rec = enemy->ai.rec;
    u8 idx;
    u8 bobAmp;
    s32 bobSpeed;
    s32 tileA;
    s32 tileB;
    s32 tileC;
    u8 i;

    find_active_entry(room, &idx);
    ai->steps.extra(room, enemy, &ai->steps);
    bobAmp = rec->hover.bobAmp;
    enemy->zOffset = (enemy->pivotZ - enemy->posZ) + bobAmp * (gSineTable[enemy->arcPos & 0xFF] / 0x40);
    bobSpeed = enemy->arcStep;
    enemy->arcPos = (((enemy->sprite->animSpeed * bobSpeed + 8) / 0x10) + enemy->arcPos) & 0xFF;
    if (!TILE_QUERY_CONST(enemy->map, enemy->posX, enemy->posY, &tileA, &tileB, &tileC, (u8)0, (u8)1)
             ->openTop)
    {
        u16 hoverHeight = rec->hover.height;
        u16 hoverSpeed = rec->hover.speed;
        s32 targetHeight = CELLS(hoverHeight);

        if (enemy->pivotZ - enemy->posZ > targetHeight)
        {
            enemy->pivotZ -= hoverSpeed;
            if (enemy->pivotZ - enemy->posZ <= targetHeight)
                enemy->pivotZ = enemy->posZ + targetHeight;
        }
        else if (enemy->pivotZ - enemy->posZ < targetHeight)
        {
            enemy->pivotZ += hoverSpeed;
            if (enemy->pivotZ - enemy->posZ >= targetHeight)
                enemy->pivotZ = enemy->posZ + targetHeight;
        }
    }
    for (i = 1; i < ((const struct LakipeaSensor *)enemy->ai.sensor)->others + 1; i++)
    {
        struct FieldObj *sibling = (&room->entries[enemy->index])[i];

        if (sibling->ai.bit5 != 0)
        {
            sibling->ai.state = sharpea_held;
            sibling->blinkMode = 0;
            obj_set_visible(sibling, 0);
            obj_place(sibling, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset, 1, 0);
            sibling->solidToBros = 0;
            sibling->touchable = 0;
            sibling->stoppedByBros = 0;
            sibling->u.enemy.behaves = 0;
            sibling->ai.bit5 = 0;
        }
        else if (sibling->active && sibling->visible && (sibling->disabled || sibling->blinkMode == 2))
        {
            sibling->ai.state = sharpea_held;
            sibling->blinkMode = 0;
            obj_set_visible(sibling, 0);
            obj_set_active(sibling, 0);
            obj_place(sibling, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset, 1, 0);
            sibling->solidToBros = 0;
            sibling->touchable = 0;
            sibling->stoppedByBros = 0;
            sibling->u.enemy.behaves = 0;
        }
    }
    ai->steps.now(room, enemy, &ai->steps);
}

/* Waits, then plays the throw. */
void lakipea_wait_throw(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct LakipeaParams *rec = enemy->ai.rec;
    u16 *timer = &enemy->ai.waitTimer;
    s32 left = *timer - 1;

    *timer = left;
    if ((left << 16) == 0)
    {
        enemy->state = OBJ_STATE_TURN_PLAY;
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST; /* play the animation once */
        enemy->sprite->animSpeed = *(rec->sendAnimSpeed + enemy->ai.index);
        obj_set_dir_anim(enemy, DIV(enemy->dir, 2) + 4, 0);
        steps->now = lakipea_throw_sharpea;
    }
}

/* The way of stepX and stepY in the direction the enemy looks in; returns that direction. */
static inline u8 facing_offset(struct FieldObj *enemy, s32 *dx, s32 *dy, s32 stepX, s32 stepY)
{
    switch (enemy->dir)
    {
    case 0:
        *dx = 0;
        *dy = -stepY;
        return 0;
    case 1:
        *dx = stepX;
        *dy = -stepY;
        return 1;
    case 2:
        *dx = stepX;
        *dy = 0;
        return 2;
    case 3:
        *dx = stepX;
        *dy = stepY;
        return 3;
    case 4:
        *dx = 0;
        *dy = stepY;
        return 4;
    case 5:
        *dx = -stepX;
        *dy = stepY;
        return 5;
    case 6:
        *dx = -stepX;
        *dy = 0;
        return 6;
    case 7:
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
    const struct LakipeaParams *rec = enemy->ai.rec;
    const struct LakipeaSensor *sensor = enemy->ai.sensor;
    struct FieldObj *bro;
    s16 box[8];
    u8 idx;
    u8 k;
    u8 j;
    u8 limit;
    s32 dx;
    s32 dy;
    s8 tdx;
    s8 tdy;
    s32 x;
    s32 y;
    s32 hA;
    s32 hB;
    s32 hC;
    struct MapTile *tile;
    s32 rise = 0x180;
    s32 speed;

    if (enemy->sprite->animTime <= 0x5F)
        return;
    if (active_bro(room, &idx) != 0)
        bro = room_entry(room, idx);
    else
        bro = room_entry(room, room->playerSteers);
    enemy_load_box(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct LakipeaParams, sendBox) + ai->index);
    if ((u8)boxes_overlap(box, enemy, bro, 0x7FFF, 0x7FFF) == 0)
        return;
    for (k = 0; k < sensor->barrierCount; k++)
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct LakipeaSensor, barriers[k]));
        if (point_in_box(box, bro, 0x7FFF, 0))
            return;
        if (point_in_box(box, enemy, 0x7FFF, 0))
            return;
    }
    ai->timer = 0;
    limit = ((s16 *)enemy->ai.sensor)[0] + 1;
    for (k = 1; k < limit; k++)
    {
        struct FieldObj *cand = (&room->entries[enemy->index])[k];

        if (cand->active || cand->visible)
            continue;
        if (cand->blinkMode == 1)
            continue;
        if (cand->blinkMode == 2)
            continue;

        switch (facing_offset(bro, &dx, &dy, 0x2000, 0x2000))
        {
        case 0:
            tdx = 0;
            tdy = -1;
            break;
        case 1:
            tdx = 1;
            tdy = -1;
            break;
        case 2:
            tdx = 1;
            tdy = 0;
            break;
        case 3:
            tdx = 1;
            tdy = 1;
            break;
        case 4:
            tdx = 0;
            tdy = 1;
            break;
        case 5:
            tdx = -1;
            tdy = 1;
            break;
        case 6:
            tdx = -1;
            tdy = 0;
            break;
        case 7:
            tdx = -1;
            tdy = -1;
            break;
        default:
            tdx = 0;
            tdy = 0;
            break;
        }
        if (bro->speedX != 0)
            dx *= 4;
        if (bro->speedY != 0)
            dy *= 4;

        tile = TILE_QUERY_CONST(enemy->map, bro->posX + dx, bro->posY + dy, &hA, &hB, &hC, (u8)0, (u8)1);
        if (enemy_body_blocked(room, cand, bro->posX + dx, bro->posY + dy, 0, 1, NULL) != 0)
            return;
        if (tile->openTop)
            return;
        tile = obj_tile_heights(enemy, TO_CELL(bro->posX) + tdx, TO_CELL(enemy->posY) + tdy, &hA, &hB, &hC);
        if (tile->openTop)
            return;

        x = bro->posX + dx;
        y = bro->posY + dy;
        for (j = 0; j < sensor->barrierCount; j++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct LakipeaSensor, barriers[j]));
            if (x >= box[0] * 0x100 && x <= box[1] * 0x100 && y >= box[3] * 0x100 && y <= box[2] * 0x100)
                return;
        }
        x = bro->posX + DIV(dx, 2);
        y = bro->posY + DIV(dy, 2);
        for (j = 0; j < sensor->barrierCount; j++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct LakipeaSensor, barriers[j]));
            if (x >= box[0] * 0x100 && x <= box[1] * 0x100 && y >= box[3] * 0x100 && y <= box[2] * 0x100)
                return;
        }

        cand->ai.state = sharpea_thrown_start;
        obj_set_active(cand, 1);
        obj_set_visible(cand, 1);
        cand->ai.state = sharpea_thrown_start;
        cand->followsFloor = 0;
        cand->activeOffscreen = 1;
        cand->airborne = 0;
        obj_place(cand, enemy->posX, enemy->posY + 0x200, enemy->posZ + enemy->zOffset + 0x1000, 1, 0);
        enemy_start_leap_z(cand, cand->posZ + cand->zOffset + rise, 0xA0, 0, 0);
        ai->timer = k;
        speed = 0x180;

        enemy_start_move(cand, bro->posX + dx, bro->posY + dy, speed, MOVE_ABSOLUTE);
        cand->solidToBros = 1;
        cand->touchable = 1;
        cand->stoppedByBros = 1;
        cand->u.enemy.behaves = 1;
        cand->u.enemy.afterBattle = 0;
        cand->sprite->flags.bits.hold = 0;
        cand->state = OBJ_STATE_TURN_WALK;
        sprite_set_anim(cand->sprite, 3, 0, NULL, 0);
        sprite_step_anim(cand->sprite);
        break;
    }
    if (ai->timer == 0)
        return;

    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    obj_set_dir_anim(enemy, DIV(enemy->dir, 2), 0);
    ai->waitTimer = *(rec->wait + ai->index);
    steps->now = lakipea_wait_throw;
}

/* Unused: moves the bro it has bumped, but not behind a barrier. */
void lakipea_push_bro(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *bro = (&room->entries[enemy->index])[enemy->ai.timer];
    const struct LakipeaSensor *sensor = enemy->ai.sensor;
    s16 box[8];
    s32 nextX = bro->posX + bro->speedX;
    s32 nextY = bro->posY + bro->speedY;
    u8 i;

    if (bro->moveTime != 0)
    {
        for (i = 0; i < sensor->barrierCount; i++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct LakipeaSensor, barriers[i]));
            if ((bro->posX < box[0] * 0x100 || bro->posX > box[1] * 0x100 || bro->posY < box[3] * 0x100 ||
                 bro->posY > box[2] * 0x100) &&
                (nextX >= box[0] * 0x100 && nextX <= box[1] * 0x100 && nextY >= box[3] * 0x100 &&
                 nextY <= box[2] * 0x100))
            {
                bro->posX -= bro->speedX;
                bro->posY -= bro->speedY;
                bro->moveTime = 0;
            }
        }
    }
    enemy_move_step_5(bro);
    if (enemy_leap_z_step(bro) == 0)
    {
        bro->followsFloor = 1;
        bro->activeOffscreen = 0;
        obj_set_dir_anim(bro, 0, 0);
        lakipea_pick_mood(enemy);
    }
}

/* Flies one step after the active bro, unless they stand behind a barrier. */
void lakipea_follow_bro(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *aiState = &enemy->ai;
    const struct LakipeaParams *rec = enemy->ai.rec;
    const struct LakipeaSensor *sensor = enemy->ai.sensor;
    u8 idx;
    struct FieldObj *bro;
    s16 box[8];
    u32 facing;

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
        if (point_in_box(box, bro, 0x7FFF, 0))
        {
            return;
        }
    }
    if (steps->now == lakipea_throw_sharpea)
    {
        enemy->moveStepX = *(rec->sendSpeed + aiState->index);
    }
    else
    {
        enemy->moveStepX = *(rec->followSpeed + aiState->index);
    }
    facing = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
    enemy->heading = facing;
    enemy_start_move(enemy, bro->posX, bro->posY, enemy->moveStepX, MOVE_ABSOLUTE);
    enemy_move_step_5(enemy);
}
