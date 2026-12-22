/* Enemy motion steps, hops and jumps, record and hit-box loading, and enemy helper routines. */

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

/* The 8-way facing in the low 3 bits of unk24, clockwise from up (screen y grows downwards). */
enum Dir8
{
    DIR8_UP,
    DIR8_UP_RIGHT,
    DIR8_RIGHT,
    DIR8_DOWN_RIGHT,
    DIR8_DOWN,
    DIR8_DOWN_LEFT,
    DIR8_LEFT,
    DIR8_UP_LEFT
};

/* Starts a throw to (targetX, targetY), relative to the enemy if mode is 1: it slows down so that it stops
 * at the target and then comes back the same way (enemy_boomerang_step). */
void enemy_start_boomerang(struct FieldObj *enemy, u8 mode, s32 targetX, s32 targetY)
{
    s32 dist;

    enemy->ai.moveFromX = enemy->posX / 0x100;
    enemy->ai.moveFromY = enemy->posY / 0x100;
    enemy->ai.moveFromZ = (enemy->posZ + enemy->zOffset) / 0x100;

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
    struct FieldObjAi *base;
    s32 vx;
    s32 vy;

    base = &enemy->ai;
    enemy->ai.moveFromX = enemy->posX / 0x100;
    enemy->ai.moveFromY = enemy->posY / 0x100;
    enemy->ai.moveFromZ = (enemy->posZ + enemy->zOffset) / 0x100;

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

    /* moveFrames = iwram_sqrt(dx * dx + dy * dy) from the current position; ai.thread.flags |= 0x800 */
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
    u16 hopHeight;

    hopHeight = enemy->ai.params.wander.hopHeight[enemy->ai.index];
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
    s16 speedRaw;
    s16 gravityRaw;

    speedRaw = enemy->ai.params.wander.jumpSpeed[enemy->ai.index];
    gravityRaw = enemy->ai.params.wander.jumpGravity[enemy->ai.index];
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
    s32 height;
    s32 halfSpeed;

    if (enemy->jumpFrame == -1)
    {
        if (enemy->ai.moveFrames != 0)
        {
            enemy->moveStopsAtTiles = 0;
            enemy->moveStopsAtObjs = 0;
            height = (enemy->posZ + enemy->zOffset) / 0x100 - ((u16)enemy->ai.floorHeight);
            enemy->ai.hopHeight = height;
            enemy->ai.zSpan = enemy->ai.moveFrames * 2;
            enemy->jumpStartZ = enemy->ai.floorHeight << 8;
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
    u32 elapsed;

    if (!enemy->disabled)
    {
        elapsed = enemy->moveTime + 1;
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
    s32 len;

    if (!enemy->disabled)
    {
        enemy->moveTime++;
        dx = (enemy->moveStartX - enemy->moveDestX) / 4;
        dy = (enemy->moveStartY - enemy->moveDestY) / 4;
        if ((dx | dy) != 0)
        {
            len = SQRT(dx * dx + dy * dy);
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
    enemy->posX = (enemy->moveDestX * gCosineTable[enemy->arcPos & 0xFF]) / 0x40 + (enemy->moveStartX << 8);

    enemy->posY = (enemy->moveDestY * gSineTable[enemy->arcPos & 0xFF]) / 0x40 + (enemy->moveStartY << 8);

    enemy->zOffset = (enemy->moveStartOffset << 8) - enemy->posZ;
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
    wholeX = enemy->posX / 0x100;
    wholeY = enemy->posY / 0x100;
    tiles = enemy->ai.params.wander.edgeMargin & 1;
    margin = hitBox->length[0] * tiles;
    if (ownerEntry == NULL)
    {
        return 0xFF;
    }
    roll = rand_below(0x64, mt19937_next());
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
    roll = roll - enemy->ai.params.wander.stepXChance;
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
    u16 *src;
    s8 *cursor;
    s16 mask;
    s16 i;

    src = (u16 *)enemy->ai.rec + index;
    mask = *src++;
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
    s8 *cursor;
    s16 flags;
    s16 i;

    cursor = (u8 *)((u16 *)enemy->ai.rec + index);
    flags = *(u16 *)cursor;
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
        v += enemy->posX / 0x100;
    hit->areaLeft = v;
    v = hit->areaTop;
    if ((u8)*entry & HIT_BOX_RELATIVE)
        v += enemy->posY / 0x100;
    hit->areaTop = v;
    v = hit->areaRight;
    if ((u8)*entry & HIT_BOX_RELATIVE)
        v += enemy->posX / 0x100;
    hit->areaRight = v;
    v = hit->areaBottom;
    if ((u8)*entry & HIT_BOX_RELATIVE)
        v += enemy->posY / 0x100;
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
        obj_finish_move_step(enemy);
        enemy->ai.thread.flags ^= 0x800;
        return 0;
    }
    // clear ai.bit2 to ai.bit5
    state->bit2 = 0;
    state->bit3 = 0;
    state->bit4 = 0;
    state->bit5 = 0;
    if (enemy->objSides)
    {
        // this reads the room as if it were the array of the bros, so the byte is some other one of the room's
        if (enemy->type != 3 || (enemy->touchedIndex & 0xFE) != 0 ||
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
        // bits 3-4 of unk213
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
    struct FieldObj *bro;
    s32 partnerX, partnerY, partnerZ;
    s32 px = x, py = y, pz = z;
    s32 partnerW, partnerH, myHalfW, left;
    u16 halfW;

    bro = room->entries[1];
    partnerX = bro->posX / 0x100;
    partnerY = bro->posY / 0x100;
    partnerZ = bro->posZ / 0x100;
    partnerW = bro->tileBoxWidth >> 8;
    partnerH = bro->tileBoxDepth >> 8;
    px = px / 0x100;
    py = py / 0x100;
    pz = pz / 0x100;

    if (room->pairMove != PAIR_MOVE_UNDERGROUND)
    {
        return 0;
    }
    if (!bro->active)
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

    hit->areaLeft = (edges[0] << 4) + 8;
    edges++;
    hit->areaTop = (edges[0] << 4) + 8;
    edges++;
    hit->areaRight = (edges[0] << 4) + 8;
    hit->areaBottom = (edges[1] << 4) + 8;
}

/* Loads the enemy's home from its sensor: the tiles at its corners. The edges go through the middle of these
 * tiles. */
void enemy_load_area_tiles(struct FieldObj *enemy, s16 index)
{
    struct FieldObjWander *hit = &enemy->ai.params.wander;
    s16 *entry = ((s16 *)enemy->ai.sensor) + index;
    s32 tile = entry[0];

    hit->areaLeft = (tile << 4) + 8;
    entry++;
    tile = entry[0];
    hit->areaTop = (tile << 4) + 8;
    entry++;
    tile = entry[0];
    hit->areaRight = (tile << 4) + 8;
    tile = entry[1];
    hit->areaBottom = (tile << 4) + 8;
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
    struct Sprite *sprite;
    s32 pick;
    u16 level;

    pick = rand_below(4, mt19937_next());
    sprite = enemy->sprite;
    level = enemy->ai.params.wander.animSpeed[(u16)pick];
    enemy->animSpeed = level;
    sprite->animSpeed = level;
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
void dry_bones_wait_then_run(void *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObj *body = enemy->u.enemy.body;

    count_wait_timer(body);
    if (enemy->ai.waitTimer == 0)
    {
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;
        *handler = body->ai.nextHandler;
        (*handler)(room, enemy, handler);
    }
}

/* Counts down the wait before the bone flies; then the bone's next step comes up. */
void dry_bones_wait_throw(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObj *body = enemy->u.enemy.body;
    s32 wait = body->ai.waitTimer - 1;

    body->ai.waitTimer = wait;
    if ((u16)wait == 0)
    {
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;
        *handler = body->ai.nextHandler;
    }
}

/* One frame of bobbing up and down on a sine. */
void enemy_bob_step(struct FieldObj *enemy)
{
    s32 step;

    enemy->zOffset += gSineTable[enemy->arcPos & 0xFF] / 0x80;
    step = enemy->arcStep * (s8)enemy->animSpeed;
    enemy->arcPos = ((step + 8) / 0x10 + enemy->arcPos) & 0xFF;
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

    /* Starts the linked state: the partner at the enemy's link index is looked up, the object goes to
       state 1 with its sprite slot 0 synced, its cell is set from the facing's low two bits (plus 4),
       and its mode is 0x10. The next step is enemy_spawner_spawn. */
    room_entry_or_bro(room, wander->linkIndex);
    obj_set_state(enemy, 1);
    obj_sync_sub_slot(enemy, 0);
    obj_set_cell_coord(enemy, (enemy->dir >> 1) + 4, 0);
    flags_obj_set_mode(enemy, 0x10);
    enemy->ai.state = enemy_spawner_spawn;
}

/* Goes on with handler[1]. */
void enemy_next_handler(void *room, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy->ai.ready = 1;
    enemy->ai.busy = 0;
    handler[0] = handler[1];
}

/* Puts the state from before the rest back and goes on with handler[1]. */
void beanie_get_up(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy->stateChanged)
    {
        obj_apply_state_a(enemy);
    }
    handler[0] = handler[1];
}

/* Starts a dash at the active bro, or at the leader if none is active. */
void enemy_start_dash(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u8 idx;
    struct FieldObj *bro;

    if (find_active_entry(room, &idx) == 0)
    {
        idx = room->leader;
    }
    bro = *(room->entries + idx);
    enemy_start_straight_move(enemy, 0, bro->posX, bro->posY);
    enemy_straight_move_step(enemy);
    enemy->ai.busy = 1;
    enemy->ai.ready = 0;
    enemy->ai.bit3 = 0;
    enemy->ai.bit2 = 0;
    *handler = enemy_dash;
}

/* Dashes until the move is over, then goes on with handler[1]. */
void enemy_dash(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy_check_move(room, enemy) == 1)
    {
        enemy_straight_move_step(enemy);
    }
    else
    {
        enemy->ai.busy = 0;
        enemy->ai.ready = 1;
        handler[0] = handler[1];
    }
}

/* Runs the current step until it is done, then changes to ai.nextState. */
void enemy_run_until_ready(struct Room *room, struct FieldObj *enemy)
{
    EnemyFn *slot = &enemy->ai.handler[0];

    slot[0](room, enemy, slot);
    if (!enemy->ai.busy && (enemy->ai.ready & 1))
    {
        enemy->ai.state = enemy->ai.nextState;
    }
}

/* Loads the path and starts walking it. */
void spiny_enter_path(void *room, struct FieldObj *enemy)
{
    EnemyFn handler;

    enemy_load_wander(enemy, 0);
    enemy_load_path(enemy, 0);
    enemy->ai.state = enemy_run;
    handler = enemy->ai.state;
    enemy->ai.handler[0] = enemy_path_start_move;
    enemy->ai.handler[1] = enemy_path_start_move;
    handler(room, enemy);
}

/* Starts the next move of a wandering enemy, more often towards the bro (enemy_pick_dir_to_bro). */
void enemy_start_wander_move(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u32 dir = enemy_pick_dir_to_bro(room, enemy);

    enemy_pick_wander_move(enemy, dir);
    enemy_start_walk(enemy, 1, enemy->ai.vecX << 8, enemy->ai.vecY << 8);
    enemy_walk_step(enemy);
    *handler = enemy_wander_move;
}

/* Loads the wandering parameters and starts to wander. */
void spiny_enter_wander(void *room, struct FieldObj *enemy)
{
    EnemyFn *nextState;

    enemy_load_wander(enemy, 0);
    enemy_load_area(enemy, 0);
    enemy->ai.state = enemy_run_bobbing;
    nextState = &enemy->ai.handler[0];
    enemy->ai.handler[0] = enemy_start_wander_move;
    enemy->ai.handler[1] = enemy_start_wander_move;
    nextState[0](room, enemy, nextState);
    if (enemy->arcStep != 0)
    {
        enemy_bob_step(enemy);
    }
}

/* Behaviour 9: a Spiny that walks along a path. */
void spiny_walker_start(void *room, struct FieldObj *enemy)
{
    enemy->moveStopsAtObjs = 0;
    spiny_enter_path(room, enemy);
}

/* Behaviour 8: a Spiny that only wanders. */
void spiny_wanderer_start(void *room, struct FieldObj *enemy)
{
    enemy->moveStopsAtObjs = 1;
    spiny_enter_wander(room, enemy);
}

/* Starts a hop within the home that moves along with the room entry linkIndex. */
void enemy_start_hop_around(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    struct FieldObj *bro = room_entry_or_bro(room, wander->linkIndex);

    enemy_pick_move_around(enemy, bro);
    enemy_start_walk(enemy, 1, enemy->ai.vecX << 8, enemy->ai.vecY << 8);
    enemy_try_start_hop(enemy);
    enemy_walk_step(enemy);
    *handler = enemy_wander_hop;
}

/* Starts a move within the home that moves along with the room entry linkIndex. */
void enemy_start_move_around(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    struct FieldObj *bro = room_entry_or_bro(room, wander->linkIndex);

    enemy_pick_move_around(enemy, bro);
    enemy_start_walk(enemy, 1, enemy->ai.vecX << 8, enemy->ai.vecY << 8);
    enemy_walk_step(enemy);
    *handler = enemy_wander_move;
}

/* Circles, facing the way it goes. */
void enemy_circle(struct Room *room, struct FieldObj *enemy)
{
    u32 stage;

    enemy_circle_step(enemy);
    stage = vector_dir8_u16(enemy->posX - enemy->prev.posX, enemy->posY - enemy->prev.posY);
    if (stage != enemy->dir)
    {
        obj_set_stage(enemy, stage);
    }
    enemy->speedX = 1;
}

/* Hopping with a turn after each move. Once the move is over the enemy waits one of its four times and goes
 * on with handler[1]. */
void enemy_turn_hop(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
        enemy->ai.waitTimer = enemy->ai.params.wander.wait[rand_below(4, mt19937_next())];
        handler[0] = enemy->ai.waitTimer == 0 ? handler[1] : enemy_wait;
    }
}

/* Starts a hop at right angles to the last one. */
void enemy_start_turn_hop(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy_pick_turn_move(enemy);
    enemy_start_move_forward(enemy);
    enemy_try_start_hop(enemy);
    enemy_walk_step(enemy);
    *handler = enemy_turn_hop;
}

/* Runs the current step of an enemy that hops. */
void enemy_run_hopping(struct Room *room, struct FieldObj *enemy)
{
    EnemyFn *slot = &enemy->ai.handler[0];

    slot[0](room, enemy, slot);
    if (enemy->moveHeld)
    {
        enemy_hop_step(enemy);
    }
}

/* Follows on a wait: puts the state from before it back and runs handler[1] at once. */
void enemy_end_wait(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy->stateChanged)
    {
        obj_apply_state_a(enemy);
    }
    handler[1](room, enemy, handler);
}

/* Starts a hop to a random side of its home. */
void enemy_start_wander_hop(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy_pick_wander_move(enemy, 0xFF);
    enemy_start_walk(enemy, 1, enemy->ai.vecX << 8, enemy->ai.vecY << 8);
    enemy_try_start_hop(enemy);
    enemy_walk_step(enemy);
    enemy_hop_step(enemy);
    *handler = enemy_wander_hop;
}

/* Walks to the next point of the path, then waits one of the four times and goes on with ai.nextHandler. */
void enemy_path_move(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy_check_move(room, enemy) == 1)
    {
        enemy_straight_move_step(enemy);
    }
    else
    {
        enemy->ai.waitTimer = enemy->ai.params.wander.wait[rand_below(4, mt19937_next())];
        if (enemy->ai.waitTimer != 0)
        {
            handler[0] = enemy_wait;
            enemy->ai.nextHandler = handler[1];
        }
        else
        {
            handler[0] = handler[1];
            enemy->ai.busy = 0;
            enemy->ai.ready = 1;
        }
    }
}

/* Starts the way to the next point of the path. */
void enemy_path_start_move(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy_pick_path_point(enemy);
    enemy_start_straight_move(enemy, 0, enemy->ai.vecX << 8, enemy->ai.vecY << 8);
    enemy_straight_move_step(enemy);
    *handler = enemy_path_move;
}

/* Wandering. Once the move is over the enemy waits one of its four times, then starts the next one. */
void enemy_wander_move(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy_check_move(room, enemy) == 1)
    {
        enemy_walk_step(enemy);
    }
    else
    {
        enemy->ai.waitTimer = enemy->ai.params.wander.wait[rand_below(4, mt19937_next())];
        if (enemy->ai.waitTimer != 0)
        {
            handler[0] = enemy_wait;
            enemy->ai.nextHandler = handler[1];
        }
        else
        {
            handler[0] = handler[1];
            enemy->ai.busy = 0;
            enemy->ai.ready = 1;
        }
    }
}

/* Starts a move to a random side of its home. */
void enemy_start_random_move(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy_pick_wander_move(enemy, 0xFF);
    enemy_start_walk(enemy, 1, enemy->ai.vecX << 8, enemy->ai.vecY << 8);
    enemy_walk_step(enemy);
    *handler = enemy_wander_move;
}

/* Runs the current step of an enemy that bobs up and down, if arcStep is set. */
void enemy_run_bobbing(struct Room *room, struct FieldObj *enemy)
{
    EnemyFn *handlerSlot = &enemy->ai.handler[0];

    handlerSlot[0](room, enemy, handlerSlot);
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
void enemy_mode_hop_around(void *room, struct FieldObj *enemy)
{
    EnemyFn handler;

    enemy->ai.state = enemy_run;
    handler = enemy->ai.state;
    enemy->ai.handler[0] = enemy_start_hop_around;
    enemy->ai.handler[1] = enemy_start_hop_around;
    enemy->ai.nextHandler = enemy_end_wait;
    handler(room, enemy);
}

/* Behaviour 6, unused: wanders around a room entry. */
void enemy_mode_wander_around(void *room, struct FieldObj *enemy)
{
    EnemyFn fn;

    enemy->ai.state = enemy_run_bobbing;
    fn = enemy->ai.state;
    enemy->ai.handler[0] = enemy_start_move_around;
    enemy->ai.handler[1] = enemy_start_move_around;
    fn(room, enemy);
}

/* Behaviour 5, unused: circles round a point. */
void enemy_mode_circle(void *room, struct FieldObj *enemy)
{
    enemy->ai.state = enemy_circle;
    enemy->ai.state(room, enemy);
}

/* Behaviour 4, unused: hops and turns by 90 degrees after each hop. */
void enemy_mode_turn_hop(void *room, struct FieldObj *enemy)
{
    EnemyFn handler;

    enemy->ai.state = enemy_run_hopping;
    handler = enemy->ai.state;
    enemy->ai.handler[0] = enemy_start_turn_hop;
    enemy->ai.handler[1] = enemy_start_turn_hop;
    enemy->ai.nextHandler = enemy_start_turn_hop;
    handler(room, enemy);
}

/* Behaviour 3, unused: wanders in hops. */
void enemy_mode_wander_hop(void *room, struct FieldObj *enemy)
{
    EnemyFn fn;

    enemy->ai.state = enemy_run;
    fn = enemy->ai.state;
    enemy->ai.handler[0] = enemy_start_wander_hop;
    enemy->ai.handler[1] = enemy_start_wander_hop;
    enemy->ai.nextHandler = enemy_end_wait;
    fn(room, enemy);
}

/* Behaviour 2, unused: walks along a path and turns round with every move. */
void enemy_mode_path_reversing(void *room, struct FieldObj *enemy)
{
    EnemyFn handler;

    enemy->ai.state = enemy_run;
    handler = enemy->ai.state;
    enemy->ai.handler[0] = enemy_path_start_move_reversing;
    enemy->ai.handler[1] = enemy_path_start_move_reversing;
    handler(room, enemy);
}

/* Behaviour 1, unused: walks along a path. */
void enemy_mode_path(void *room, struct FieldObj *enemy)
{
    EnemyFn fn;

    enemy->ai.state = enemy_run;
    fn = enemy->ai.state;
    enemy->ai.handler[0] = enemy_path_start_move;
    enemy->ai.handler[1] = enemy_path_start_move;
    fn(room, enemy);
}

/* Behaviour 0, unused: wanders. */
void enemy_mode_wander(void *room, struct FieldObj *enemy)
{
    EnemyFn fn;

    enemy->ai.state = enemy_run_bobbing;
    fn = enemy->ai.state;
    enemy->ai.handler[0] = enemy_start_random_move;
    enemy->ai.handler[1] = enemy_start_random_move;
    fn(room, enemy);
}

/* As enemy_load_wander, for the enemies whose moves are counted in frames: their groups 1, 4, 5 and 6 have
 * another layout. */
void enemy_load_wander_raw(struct FieldObj *enemy)
{
    s32 highBits;
    struct FieldObjWander *fields = &enemy->ai.params.wander;
    u8 *src;
    s8 *cursor;
    u32 maskWord;
    u32 mask;

    src = enemy->ai.rec;
    maskWord = *(u16 *)src;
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
        fields->length[0] = *cursor; /* wanderSteps[0..1] */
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

/* Which of the owner's two targets (tgtA, tgtB) enemy_box_hits_bros tests a hit box against. */
enum BoxHitKind
{
    BOX_HIT_NONE = 0,   /* never hits */
    BOX_HIT_A = 1,      /* tgtA */
    BOX_HIT_B = 2,      /* tgtB */
    BOX_HIT_EITHER = 3, /* tgtA or tgtB */
    BOX_HIT_BOTH = 4    /* tgtA and tgtB */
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

/* What enemy_bros_in_home and enemy_bros_in_reach return: which of obj's two entities (entA, entB)
 * are inside the zone. */
enum ZoneHit
{
    ZONE_HIT_NONE = -1,
    ZONE_HIT_A = 0,
    ZONE_HIT_B = 1,
    ZONE_HIT_BOTH = 2
};

/* Which of the bros stand in the enemy's home, grown by margin pixels (enum ZoneHit). */
s8 enemy_bros_in_home(struct Room *obj, struct FieldObj *zone, s32 margin)
{
    s16 *p = zone->ai.sensor;
    s16 box[8];
    s8 code = -1;

    box[0] = *p++ * 0x10 - margin;
    box[3] = *p++ * 0x10 - margin;
    box[1] = *p++ * 0x10 + margin;
    box[2] = *p * 0x10 + margin;

    if (point_in_box(box, obj->entries[0], 0x7FFF, 0))
        code = 0;
    if (point_in_box(box, obj->entries[1], 0x7FFF, 0))
    {
        if (code == 0)
            code = 2;
        else
            code = 1;
    }
    return code;
}

/* Which of the bros are in the enemy's home, grown by margin pixels, and also touch the given box (enum
 * ZoneHit). */
s8 enemy_bros_in_reach(struct Room *obj, struct FieldObj *zone, u32 margin)
{
    s16 box[8];
    s8 inRect = enemy_bros_in_home(obj, zone, margin);
    s8 result;

    if (inRect == ZONE_HIT_NONE)
        return ZONE_HIT_NONE;
    if (inRect == ZONE_HIT_A)
    {
        if (zone->posZ != obj->entries[0]->posZ)
            return ZONE_HIT_NONE;
    }
    else if (inRect == ZONE_HIT_B)
    {
        if (zone->posZ != obj->entries[1]->posZ)
            return ZONE_HIT_NONE;
    }
    else if (inRect == ZONE_HIT_BOTH)
    {
        if (zone->posZ != obj->entries[0]->posZ && zone->posZ != obj->entries[1]->posZ)
            return ZONE_HIT_NONE;
    }

    result = ZONE_HIT_NONE;
    enemy_load_box(box, zone, BOX_IN_SENSOR | BOX_S16, OFFSET_OF(struct BooSensor, reach));
    box[0] = -box[0];
    box[3] = -box[3];
    if ((u8)boxes_overlap(box, zone, obj->entries[0], 0, 0))
        result = ZONE_HIT_A;
    if ((u8)boxes_overlap(box, zone, obj->entries[1], 0, 0))
    {
        if (result == ZONE_HIT_A)
            result = ZONE_HIT_BOTH;
        else
            result = ZONE_HIT_B;
    }
    return result;
}

/* Whether the enemy's box (see enemy_load_box_oriented) touches the bros that `kind` asks for (enum
 * BoxHitKind). */
u8 enemy_box_hits_bros(struct Room *room, struct FieldObj *other, u16 boxFmt, u16 boxOffset, u16 kind)
{
    s16 box[8];

    if (kind == BOX_HIT_NONE)
        return 0;
    enemy_load_box_oriented(box, other, boxFmt, boxOffset);
    switch (kind)
    {
    case BOX_HIT_A:
        if ((u8)boxes_overlap_oriented(box, other, room->subA, box[4], box[5]))
            return 1;
        return 0;
    case BOX_HIT_B:
        if ((u8)boxes_overlap_oriented(box, other, room->subB, box[4], box[5]))
            return 1;
        return 0;
    case BOX_HIT_EITHER:
        if ((u8)boxes_overlap_oriented(box, other, room->subA, box[4], box[5]))
            return 1;
        if ((u8)boxes_overlap_oriented(box, other, room->subB, box[4], box[5]))
            return 1;
        return 0;
    case BOX_HIT_BOTH:
        if (!(u8)boxes_overlap_oriented(box, other, room->subA, box[4], box[5]))
            return 0;
        if ((u8)boxes_overlap_oriented(box, other, room->subB, box[4], box[5]))
            return 1;
        return 0;
    }
    return 1;
}

/* Whether the enemy's hitbox at (x, y, z) runs into a blocking tile: looks at the point itself, then at the
 * four corners. */
u8 enemy_body_blocked(struct Room *room, struct FieldObj *enemy, s32 x, s32 y, s32 z, u8 dir, u16 *flags)
{
    s32 cornerX;
    u8 hit;

    hit = enemy_cell_blocks(room, x, y, z, enemy->tileBoxHeight, dir, flags);
    if (hit != 0)
        return 1;
    cornerX = DIV(enemy->tileBoxWidth, 2);
    cornerX = x - cornerX;
    hit = enemy_cell_blocks(room, cornerX, y - enemy->tileBoxDepth, z, enemy->tileBoxHeight, dir, flags);
    if (hit != 0)
        return 1;
    cornerX = DIV(enemy->tileBoxWidth, 2);
    cornerX = cornerX + x;
    hit = enemy_cell_blocks(room, cornerX, y - enemy->tileBoxDepth, z, enemy->tileBoxHeight, dir, flags);
    if (hit != 0)
        return 1;
    cornerX = DIV(enemy->tileBoxWidth, 2);
    cornerX = x - cornerX;
    hit = enemy_cell_blocks(room, cornerX, y, z, enemy->tileBoxHeight, dir, flags);
    if (hit != 0)
        return 1;
    cornerX = DIV(enemy->tileBoxWidth, 2);
    cornerX = cornerX + x;
    return enemy_cell_blocks(room, cornerX, y, z, enemy->tileBoxHeight, dir, flags);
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

/* Starts a move to (x, y), relative to the enemy if `relative`, with `speed` along the way; the
 * enemy_move_step functions run it. */
void enemy_start_move(struct FieldObj *enemy, s32 x, s32 y, s32 speed, SlotFlagArg zero)
{
    s32 frames;

    if (zero.value != 0)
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
    u32 facing;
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
    if (yp < *p << 12)
        dirs[n++] = 3;
    if (n == 0)
        return -1;
    /* n is reused for the chosen direction */
    n = dirs[rand_below(n, mt19937_next())];
    enemy->moveStartX = enemy->posX;
    enemy->moveStartY = enemy->posY;
    switch (n)
    {
    case 0:
        enemy->moveDestX = xm;
        enemy->moveDestY = 0;
        enemy->speedX = enemy->moveDestX - enemy->moveStartX;
        enemy->speedX = enemy->speedX / DIV(step, speed);
        enemy->speedY = 0;
        break;
    case 1:
        enemy->moveDestX = 0;
        enemy->moveDestY = ym;
        enemy->speedX = 0;
        enemy->speedY = enemy->moveDestY - enemy->moveStartY;
        enemy->speedY = enemy->speedY / DIV(step, speed);
        break;
    case 2:
        enemy->moveDestX = xp;
        enemy->moveDestY = 0;
        enemy->speedX = enemy->moveDestX - enemy->moveStartX;
        enemy->speedX = enemy->speedX / DIV(step, speed);
        enemy->speedY = 0;
        break;
    case 3:
        enemy->moveDestX = 0;
        enemy->moveDestY = yp;
        enemy->speedX = 0;
        enemy->speedY = enemy->moveDestY - enemy->moveStartY;
        enemy->speedY = enemy->speedY / DIV(step, speed);
        break;
    }
    facing = speed_heading(&enemy->speedX, &enemy->speedY);
    enemy->heading = facing;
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
    s32 top = *box << 12;
    s8 count = 0;
    s8 dirs[4];
    u32 facing;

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
    count = dirs[rand_below(count, mt19937_next())];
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
    enemy->speedX = enemy->speedX / DIV(reach, speed);
    enemy->speedY = enemy->moveDestY - enemy->posY;
    enemy->speedY = enemy->speedY / DIV(reach, speed);
    facing = speed_heading(&enemy->speedX, &enemy->speedY);
    enemy->heading = facing;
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
    u8 code;

    code = enemy_dirs_to(enemy, other, dist, chanceX, chanceY, boxFlags, boxIndex);
    if (code != COLLIDE_DIR_NONE)
    {
        dist = dist << 8;
        if (code & (COLLIDE_DIR_POS_X | COLLIDE_DIR_NEG_X))
        {
            if (code & (COLLIDE_DIR_NEG_Y | COLLIDE_DIR_POS_Y))
            {
                if (rand_below(100, mt19937_next()) & 1)
                {
                    if (code & COLLIDE_DIR_POS_X)
                    {
                        enemy_start_move(enemy, dist, 0, speed, (u8)1);
                        code = 2;
                    }
                    else
                    {
                        enemy_start_move(enemy, -dist, 0, speed, (u8)1);
                        code = 0;
                    }
                }
                else if (code & COLLIDE_DIR_POS_Y)
                {
                    enemy_start_move(enemy, 0, dist, speed, (u8)1);
                    code = 1;
                }
                else
                {
                    enemy_start_move(enemy, 0, -dist, speed, (u8)1);
                    code = 3;
                }
            }
            else if (code & COLLIDE_DIR_POS_X)
            {
                enemy_start_move(enemy, dist, 0, speed, (u8)1);
                code = 2;
            }
            else
            {
                enemy_start_move(enemy, -dist, 0, speed, (u8)1);
                code = 0;
            }
        }
        else if (code & (COLLIDE_DIR_NEG_Y | COLLIDE_DIR_POS_Y))
        {
            if (code & COLLIDE_DIR_POS_Y)
            {
                enemy_start_move(enemy, 0, dist, speed, (u8)1);
                code = 1;
            }
            else
            {
                enemy_start_move(enemy, 0, -dist, speed, (u8)1);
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
    u8 code;
    s32 hasY;
    u32 facing;
    s32 sector;

    hasY = 1;
    code = enemy_dirs_to(enemy, other, dist, chanceX, chanceY, boxFlags, boxIndex);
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
                enemy_start_move(enemy, dist, -dist, speed, (u8)1);
                code = 0;
            }
            else if (code & COLLIDE_DIR_POS_Y)
            {
                enemy_start_move(enemy, dist, dist, speed, (u8)1);
                code = 1;
            }
        }
        else if (code & COLLIDE_DIR_NEG_X)
        {
            if (code & COLLIDE_DIR_NEG_Y)
            {
                enemy_start_move(enemy, -dist, -dist, speed, (u8)1);
                code = 3;
            }
            else if (code & COLLIDE_DIR_POS_Y)
            {
                enemy_start_move(enemy, -dist, dist, speed, (u8)1);
                code = 2;
            }
        }
    }
    else
        code = enemy_wander_diagonal(enemy, dist, speed);
    facing = speed_heading(&enemy->speedX, &enemy->speedY);
    enemy->heading = facing;
    sector = speed_dir8(&enemy->speedX, &enemy->speedY);
    enemy->dir = sector;
    return code;
}

/* One frame of a leap (enemy_start_leap_z): up while the speed lasts, then down again to moveStartOffset.
 * Returns 0 when it is over. */
u8 enemy_leap_z_step(struct FieldObj *enemy)
{
    s32 *limitp;
    s32 dir;
    s32 dist;
    s32 speed;
    u16 *speedp;
    s32 dz;
    s32 limit;

    dir = DIV(enemy->moveDestZ - enemy->moveStartZ, 4);
    if (dir != 0)
    {
        dist = USQRT(dir * dir);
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
    roll = rand_below(100, mt19937_next());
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
    struct FieldObjWander *wander;
    u8 cell;
    s16 dist;
    s16 speed;
    s32 idx;

    wander = &enemy->ai.params.wander;
    dist = *(wander->length + rand_below(2, mt19937_next()));
    speed = *(wander->speed + rand_below(4, mt19937_next()));
    callback(enemy, dist, speed);
    idx = rand_below(4, mt19937_next());

    enemy->sprite->animSpeed = *(wander->animSpeed + idx);
    cell = gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8];
    obj_set_cell_coord(enemy, cell, 0);
    enemy->state = 3;
}

// Returns 1 when point's position lies inside box placed around center (both in 24.8 fixed
// point, compared in whole units): box gives how far it reaches left/right in x, down/up in y
// and below/above in z, edges included.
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

/* Waits ai.waitTimer frames, then runs ai.nextHandler at once. */
void enemy_wait_then_run(void *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (--enemy->ai.waitTimer == 0)
    {
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;
        *handler = enemy->ai.nextHandler;
        (*handler)(room, enemy, handler);
    }
}

/* Waits ai.waitTimer frames, then goes on with ai.nextHandler. */
void enemy_wait(void *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    if (--ai->waitTimer == 0)
    {
        ai->ready = 1;
        ai->busy = 0;
        *handler = ai->nextHandler;
    }
}

/* Turns to the active bro and starts a move to them; its place is kept as the home to come back to. */
void enemy_start_rush(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *behavior = &enemy->ai;
    struct FieldObj *bro = room->subA;

    enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
    enemy_start_move(enemy, bro->posX, bro->posY, enemy->moveSpeed, (u8)0);
    behavior->homeX = enemy->posX;
    behavior->homeY = enemy->posY;
    enemy->state = 3;
    *handler = enemy_rush;
}

/* Unused: starts a wandering move that turns into a rush at a bro in reach. */
void enemy_start_wander_rush(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy_start_random_wander(enemy, enemy_wander_straight);
    *handler = enemy_wander_rush;
}

/* Unused: starts a wandering move that watches the enemy's reach. */
void enemy_start_watch_reach(u32 unused, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy_start_random_wander(enemy, enemy_wander_straight);
    *handler = enemy_watch_reach;
}

/* Unused: the same as enemy_start_watch_home for diagonal moves. */
void enemy_start_watch_home_diagonal(u32 unused, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy_start_random_wander(enemy, enemy_wander_diagonal);
    *handler = enemy_watch_home;
}

/* Unused: starts a wandering move that watches the enemy's home. */
void enemy_start_watch_home(u32 unused, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy_start_random_wander(enemy, enemy_wander_straight);
    *handler = enemy_watch_home;
}

/* Unused: the same as enemy_start_stroll for a diagonal move. */
void enemy_start_stroll_diagonal(u32 unused, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy_start_random_wander(enemy, enemy_wander_diagonal);
    *handler = enemy_stroll;
}

/* Starts a wandering move without looking for a bro, e.g. after the way home. */
void enemy_start_stroll(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy_start_random_wander(enemy, enemy_wander_straight);
    *handler = enemy_stroll;
}

/* Runs the current step. */
void enemy_run(struct Room *room, struct FieldObj *enemy)
{
    EnemyFn *slot = enemy->ai.handler;

    (*slot)(room, enemy, slot);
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
/* The tile_query calls below build its byte arguments in their stack slots (see stack_arg.h). */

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
    s32 result;
    u16 halfA = DIV(a->boxWidth, 2);
    u16 halfB = DIV(b->boxWidth, 2);

    result = 0;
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
                tile_query)(obj->map, x, y, &floorZ, &stepZ, &ceilZ, (u8)1, (u8)(dir != 0));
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

/* Moves to the place the bro was at, then goes on with handler[2]. */
void enemy_rush(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy_advance_move(enemy) == 0)
        handler[0] = handler[2];
}

/* Wanders; a bro in reach starts the rush. */
void enemy_wander_rush(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy_bros_in_reach(room, enemy, 0) != -1)
    {
        handler[0] = enemy_start_rush;
        return;
    }

    if (enemy_advance_move(enemy) == 0)
        handler[0] = handler[1];
}

/* Wanders; goes on with handler[2] once a bro is in reach, with handler[1] when the move is over. */
void enemy_watch_reach(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy_bros_in_reach(room, enemy, 0) != -1)
    {
        handler[0] = handler[2];
        return;
    }

    if (enemy_advance_move(enemy) == 0)
        handler[0] = handler[1];
}

/* Wanders; goes on with handler[2] once a bro is in the enemy's home, with handler[1] when the move is over. */
void enemy_watch_home(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy_bros_in_home(room, enemy, 0) != -1)
    {
        handler[0] = handler[2];
        return;
    }

    if (enemy_advance_move(enemy) == 0)
        handler[0] = handler[1];
}

/* Wanders to the end of the move, then goes on with handler[1]. */
void enemy_stroll(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy_advance_move(enemy) == 0)
        handler[0] = handler[1];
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
void axis_chaser_look(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u8 activeIdx[4];
    s16 box[8];
    struct FieldObj *bro;
    const struct SpinyParams *rec;

    if (find_active_entry(room, activeIdx) == 0)
    {
        *handler = enemy_start_wander_move;
    }
    else
    {
        /* owner->entries[activeIdx[0]] */
        bro = *(room->entries + activeIdx[0]);
        rec = enemy->ai.rec;
        ENEMY_BOX_TO_PIXELS(box, rec->sight);
        if ((u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]) == 0)
        {
            *handler = enemy_start_wander_move;
        }
        else
        {
            *handler = axis_chaser_start_step;
            enemy->ai.ready = 0;
            enemy->ai.busy = 1;
        }
    }
}

/* Starts a step along the longer axis to the bro. A bro who is right behind the step is only run into on a
 * rare roll; mostly the enemy steps aside. */
void axis_chaser_start_step(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u8 activeIdx[4];
    s16 box[8];
    s32 step[2];
    struct FieldObj *bro;
    struct FieldObjAi *sub;
    s32 pixX;
    s32 pixY;
    s32 side;
    s32 stepX;
    u8 roll;

    if (find_active_entry(room, activeIdx) == 0)
    {
        *handler = enemy_start_wander_move;
        return;
    }
    sub = &enemy->ai;
    bro = *(room->entries + activeIdx[0]);
    axis_chaser_pick_step(enemy, bro, 0, step);
    vec2_from_fx8(step, step);
    pixX = DIV(enemy->posX, 0x100);
    pixY = DIV(enemy->posY, 0x100);
    box[0] = (step[0] > 0 ? 0 : step[0]) + pixX - 16; // left
    box[3] = (step[1] > 0 ? 0 : step[1]) + pixY - 16; // top
    box[1] = (step[0] < 0 ? 0 : step[0]) + pixX + 16; // right
    box[2] = (step[1] < 0 ? 0 : step[1]) + pixY + 16; // bottom
    if (point_in_box(box, bro, 0x7FFF, 0) != 0)
    {
        roll = rand_below(100, mt19937_next());
        if (roll > 90 && (roll & 1) != 0)
        {
            vec2_to_fx8(step, step);
        }
        else
        {
            stepX = step[0];
            if (stepX != 0)
            {
                side = stepX << 8;
                if ((((u8)rand_below(2, mt19937_next()) ^ 1) & 1) != 0)
                    side = -side;
                step[1] = side;
                step[0] = 0;
            }
            else
            {
                side = step[1];
                side <<= 8;
                if ((((u8)rand_below(2, mt19937_next()) ^ 1) & 1) != 0)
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
    *handler = enemy_wander_move;
    sub->handler[1] = axis_chaser_look;
}

/* The step towards target along the axis with the larger gap (a random one if both are equal). */
void axis_chaser_pick_step(struct FieldObj *enemy, struct FieldObj *target, u8 snap, s32 *step)
{
    s32 dx = target->posX - enemy->posX;
    s32 dy = target->posY - enemy->posY;
    s32 ax;
    s32 ay;
    s32 sign;
    u8 roll;

    if (dx != 0)
    {
        if (dy != 0)
        {
            ax = dx;
            if (ax < 0)
                ax = -ax;
            ay = dy;
            if (ay < 0)
                ay = -ay;
            if (ax > ay)
            {
                dx = dx > 0 ? 1 : -1;
                step[0] = (dx << 8) * enemy->ai.params.wander.length[rand_below(2, mt19937_next())];
                step[1] = 0;
            }
            else if (ax < ay)
            {
                dy = dy > 0 ? 1 : -1;
                step[0] = 0;
                step[1] = (dy << 8) * enemy->ai.params.wander.length[rand_below(2, mt19937_next())];
            }
            else
            {
                roll = rand_below(2, mt19937_next());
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
        step[0] = (dx << 8) * enemy->ai.params.wander.length[rand_below(2, mt19937_next())];
        step[1] = 0;
    }
    else if (dy != 0)
    {
        dy = dy > 0 ? 1 : -1;
        step[0] = 0;
        step[1] = (dy << 8) * enemy->ai.params.wander.length[rand_below(2, mt19937_next())];
    }
    if (snap)
    {
        step[0] += target->posX;
        step[1] += target->posY;
    }
}

/* Behaviour 50, unused: makes the sprite's OAM entry a wide one. */
void enemy_mode_50(s32 room, struct FieldObj *enemy)
{
    u8 *flags = &enemy->sprite->oam.bytes[1];

    *flags = *flags | 0x40;
    enemy->state = 4;
}

void enemy_noop_4(void)
{
}

/* Behaviour 49, unused: does nothing. */
void enemy_mode_idle(s32 room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->ai.state = enemy_idle;
    enemy->state = 4;
}

/* Behaviour 48, unused: see axis_chaser_look. */
void enemy_mode_axis_chaser(s32 room, struct FieldObj *enemy)
{
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy->ai.state = enemy_run_1;
    enemy->ai.handler[0] = enemy_start_wander_move;
    enemy->ai.handler[1] = axis_chaser_look;
    enemy->state = 3;
}

/* Behaviour 47, unused: wanders. */
void enemy_mode_plain_wander(s32 room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy->ai.state = enemy_run_2;
    enemy->ai.handler[0] = enemy_start_wander_move;
    enemy->ai.handler[1] = enemy_start_wander_move;
    enemy->state = 3;
}

void enemy_idle(void)
{
}

void enemy_run_1(s32 arg, u8 *obj)
{
    u8 *handlerSlot = obj + 0x1A0;
    void (*handler)(s32, u8 *, u8 *) = *(void (**)(s32, u8 *, u8 *))handlerSlot;

    handler(arg, obj, handlerSlot);
}

void enemy_run_2(s32 arg, u8 *actor)
{
    u8 *handlerSlot = actor + 0x1A0;
    void (*handler)(s32, u8 *, u8 *) = *(void (**)(s32, u8 *, u8 *))handlerSlot;

    handler(arg, actor, handlerSlot);
}

/* Hops until both the move and the jump are over, then waits one of the four times and goes on with
 * handler[1]. A bro is only noticed while it waits (ai.ready). */
void fly_hop(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
        u32 pick = rand_below(4, mt19937_next());
        u16 wait = enemy->ai.params.wander.wait[pick];

        enemy->ai.waitTimer = wait;
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;
        if (enemy->ai.waitTimer != 0)
        {
            enemy->state = 0;
            handler[0] = enemy_wait;
            enemy->ai.nextHandler = handler[1];
        }
        else
        {
            handler[0] = handler[1];
        }
    }
}

/* Wanders in hops. Goes for the bro once the active one is in its reach. */
void super_fly_wander(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *entry;
    s16 bounds[8];
    u8 activeIdx;
    struct FieldObjWander *wander;
    EnemyFn *handler;

    handler = enemy->ai.handler;
    (*handler)(room, enemy, handler);
    if (enemy->ai.ready)
    {
        wander = &enemy->ai.params.wander;
        if (find_active_entry(room, &activeIdx) != 0)
        {
            entry = *(room->entries + activeIdx);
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
    struct FieldObj *bro;
    s16 bounds[8];
    u8 broIdx;
    s16 *tile;
    s32 coord;
    EnemyFn *handler;
    s16 *out;

    handler = enemy->ai.handler;
    (*handler)(room, enemy, handler);
    if (enemy->ai.ready && find_active_entry(room, &broIdx) != 0)
    {
        tile = enemy->ai.sensor;
        bro = *(room->entries + broIdx);
        out = bounds;
        coord = tile[0];
        out[0] = (coord << 4) + 8; /* min x */
        tile++;
        coord = tile[0];
        out[3] = (coord << 4) + 8; /* min y */
        tile++;
        coord = tile[0];
        out[1] = (coord << 4) + 8; /* max x */
        coord = tile[1];
        out[2] = (coord << 4) + 8; /* max y */
        if (point_in_box(bounds, bro, 0x7FFF, 0) == 0)
            enemy->ai.state = super_fly_enter_wander;
    }
}

void super_fly_enter_chase(struct Room *room, struct FieldObj *enemy)
{
    /* Start state: loads the record and hit box fields, installs super_fly_chase as the update and
       super_fly_start_chase_hop as the handler and collide hooks, then runs the update once with the owner. */
    void (*fn)(s32, struct FieldObj *);
    enemy_load_wander(enemy, 0x15);
    enemy_load_area_bytes(enemy, 0x28);
    enemy->ai.state = super_fly_chase;
    fn = (void (*)(s32, struct FieldObj *))super_fly_chase;
    enemy->ai.handler[0] = super_fly_start_chase_hop;
    enemy->ai.handler[1] = super_fly_start_chase_hop;
    fn((int)room, enemy);
}

void super_fly_enter_wander(struct Room *arg, struct FieldObj *enemy)
{
    void (*fn)(s32, struct FieldObj *);

    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy->ai.state = super_fly_wander;
    fn = (void (*)(s32, struct FieldObj *))super_fly_wander;
    enemy->ai.handler[0] = fly_start_hop;
    enemy->ai.handler[1] = fly_start_hop;
    fn((int)arg, enemy);
}

/* Behaviour 11: a Super Fly. */
void super_fly_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;

    enemy->moveStopsAtObjs = 1;
    super_fly_enter_wander(room, enemy);
}

/* Starts a hop, more often towards the bro (enemy_pick_dir_to_bro). */
void fly_start_hop(struct Room *arg, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy->state = 4;
    enemy_pick_wander_move(enemy, enemy_pick_dir_to_bro(arg, enemy));
    enemy_start_walk(enemy, 1, enemy->ai.vecX << 8, enemy->ai.vecY << 8);
    enemy_try_start_jump(enemy);
    enemy_walk_step(enemy);
    enemy_jump_step(enemy);
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    *handler = fly_hop;
}

/* Behaviour 10: a Fighter Fly. It hops around and never looks for a bro. */
void fighter_fly_start(s32 arg, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->ai.params.wander.edgeMargin = 1;

    enemy->moveStopsAtObjs = 1;
    fighter_fly_enter_wander(arg, enemy);
}

void super_fly_start_chase_hop(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    /* Puts the actor in mode 4: picks its move vector toward the owner's entry 0xFF, starts a move and a
       jump along it, clears the ai.ready and sets bit 1, and stores fly_hop in *handlerSlot. */
    enemy->state = 4;
    enemy_pick_move_around(enemy, room_entry_or_bro(room, 0xFF));
    enemy_start_walk(enemy, 1, enemy->ai.vecX << 8, enemy->ai.vecY << 8);
    enemy_try_start_jump(enemy);
    enemy_walk_step(enemy);
    enemy_jump_step(enemy);
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    *handler = fly_hop;
}

void fighter_fly_enter_wander(s32 arg, struct FieldObj *enemy)
{
    void (*fn)(s32, struct FieldObj *);

    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy->ai.state = enemy_run;
    fn = (void (*)(s32, struct FieldObj *))enemy_run;
    enemy->ai.handler[0] = fly_start_hop;
    enemy->ai.handler[1] = fly_start_hop;
    fn(arg, enemy);
}

/* Wanders and looks for the active bro every lookInterval frames; one in sight is chased. */
void beanie_wander(struct Room *room, struct FieldObj *enemy)
{
    u8 activeIdx[4];
    s16 box[8];
    s32 timer;
    struct FieldObj *bro;
    EnemyFn *handler;

    handler = enemy->ai.handler;
    (*handler)(room, enemy, handler);
    timer = enemy->ai.timer;
    if (timer == 0)
    {
        if (find_active_entry(room, activeIdx) != 0)
        {
            const struct BeanieParams *rec = enemy->ai.rec;

            /* owner->entries[activeIdx[0]] */
            bro = *(room->entries + activeIdx[0]);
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
    EnemyFn *handler;

    sub = &enemy->ai;
    if (find_active_entry(room, activeIdx) == 0)
    {
        activeIdx[0] = room->leader;
    }
    bro = *(room->entries + activeIdx[0]);
    heading = vector_dir8_u16(bro->posX - enemy->posX, bro->posY - enemy->posY);
    if (heading != enemy->dir)
        obj_set_stage(enemy, heading);

    handler = sub->handler;
    (*handler)(room, enemy, handler);
    if (sub->ready)
    {
        /* Hit box bytes in 1/16 units: x0, y0, z above, x1, y1, z below. */
        hitRect = sub->rec + 0x30;
        enemy->state = 3;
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
            *handler = enemy_start_dash;
            sub->handler[1] = enemy_start_dash;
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
    const struct HuntSensor *sensor;
    struct FieldObj *bro;
    s32 timer;
    s32 v;
    EnemyFn *handler;
    const struct BeanieParams *rec;

    handler = enemy->ai.handler;
    (*handler)(room, enemy, handler);
    timer = enemy->ai.timer;
    if (timer == 0)
    {
        if (find_active_entry(room, activeIdx) != 0)
        {
            sensor = enemy->ai.sensor;
            bro = *(room->entries + activeIdx[0]);
            /* zone tiles to tile centres in pixels: left, right, bottom, top */
            bp = box;
            v = sensor->zone.left;
            bp[0] = (v << 4) + 8;
            v = sensor->zone.top;
            bp[3] = (v << 4) + 8;
            v = sensor->zone.right;
            bp[1] = (v << 4) + 8;
            v = sensor->zone.bottom;
            bp[2] = (v << 4) + 8;
            if (point_in_box(bp, bro, 0x7FFF, 0) != 0)
            {
                rec = enemy->ai.rec;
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

// Aims an enemy at its target, the owner's entry from find_active_entry (else the owner's byte 0x208
// bit 2), and runs its handler. Once the enemy has noticed the player (ai.ready), it checks the
// sensor box for the target and then the hit box for an overlap; on an overlap it links to the owner's
// entry, otherwise it goes on to beanie_zone_enter_wander.
void beanie_zone_chase(struct Room *room, struct FieldObj *enemy)
{
    u8 entryIdx[4];
    s16 box[8];
    struct FieldObj *bro;
    s32 heading;
    const struct HuntSensor *sensor;
    s32 v;
    s16 *boxPtr;
    EnemyFn *handler;
    struct FieldObjAi *sub = &enemy->ai;
    const struct BeanieParams *rec;

    if (find_active_entry(room, entryIdx) == 0)
    {
        entryIdx[0] = room->leader;
    }
    bro = *(room->entries + entryIdx[0]);
    heading = vector_dir8_u16(bro->posX - enemy->posX, bro->posY - enemy->posY);
    if (heading != enemy->dir)
        obj_set_stage(enemy, heading);

    handler = sub->handler;
    (*handler)(room, enemy, handler);
    if (sub->ready)
    {
        sensor = sub->sensor;
        bro = *(room->entries + entryIdx[0]);
        boxPtr = box;
        v = sensor->zone.left;
        boxPtr[0] = (v << 4) + 8;
        v = sensor->zone.top;
        boxPtr[3] = (v << 4) + 8;
        v = sensor->zone.right;
        boxPtr[1] = (v << 4) + 8;
        v = sensor->zone.bottom;
        boxPtr[2] = (v << 4) + 8;
        enemy->state = 3;
        if (point_in_box(box, bro, 0x7FFF, 0) != 0)
        {
            rec = sub->rec;
            ENEMY_BOX_TO_PIXELS(box, rec->attack);
            if ((u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]) != 0)
            {
                sub->state = beanie_dash;
                sub->nextState = beanie_zone_enter_wander;
                *handler = enemy_start_dash;
                sub->handler[1] = enemy_start_dash;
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
    struct FieldObj *bro;
    EnemyFn *handler;
    s32 timer;
    const struct HuntParams *rec;

    handler = enemy->ai.handler;
    (*handler)(room, enemy, handler);
    timer = enemy->ai.timer;
    if (timer == 0)
    {
        if (find_active_entry(room, activeIdx) != 0)
        {
            /* owner->entries[activeIdx[0]] */
            bro = *(room->entries + activeIdx[0]);
            rec = enemy->ai.rec;
            ENEMY_BOX_TO_PIXELS(box, rec->sight);
            if ((u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]) != 0)
            {
                enemy->ai.ready = 0;
                enemy->ai.busy = 1;
                enemy->ai.state = enemy_run_until_ready;
                enemy->ai.nextState = dry_bones_throw;
                *handler = dry_bones_ready_bone;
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
void dry_bones_ready_bone(struct Room *arg, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObj *child = enemy->u.enemy.body;
    struct FieldObjAi *sub = &child->ai;
    struct FieldObjWander *params = &child->ai.params.wander;
    u16 pick;
    s32 spawnX;
    s32 spawnY;
    s32 spawnZ;

    pick = rand_below(4, mt19937_next());
    enemy->allowsActions = 0;
    obj_set_cell_coord(child, 8, enemy->dir >> 1);
    flags_obj_set_mode(child, child->ai.params.wander.animSpeed[pick]);
    set_half_23e(child, params->speed[pick]);
    obj_set_active(child, 1);
    obj_set_sprite_link(child, 1);
    child->state = 1;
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
    obj_set_or_add_pos(child, spawnX, spawnY, spawnZ, 1, 0);
    obj_set_cell_coord(enemy, (enemy->dir >> 1) + 4, 0);
    enemy->state = 1;
    sub->waitTimer = params->wait[pick];
    if (sub->waitTimer != 0)
    {
        *handler = dry_bones_wait_throw;
        enemy->u.enemy.body->ai.nextHandler = dry_bones_throw_bone;
    }
    else
    {
        sub->state = sub->nextState;
        sub->state(arg, enemy);
    }
}

/* Runs the throw. If the bone would start inside a wall it is put away and the Dry Bones wanders on. */
void dry_bones_throw(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *body = enemy->u.enemy.body;
    u8 blocked;

    room_entry_or_bro(room, 0xFF);
    blocked = enemy_body_blocked(room, body, body->posX, body->posY, body->posZ + body->zOffset, 1, NULL);
    if (blocked != 0)
    {
        obj_set_sprite_link(body, 0);
        obj_set_active(body, 0);
        enemy->state = 3;
        obj_set_cell_coord(enemy, enemy->dir >> 1, 0);
        enemy->ai.state = dry_bones_enter_wander; /* state */
    }
    else
    {
        dry_bones_throw_bone(room, enemy, enemy->ai.handler);
        enemy->ai.state = enemy_run_until_ready; /* state */
        enemy->ai.nextState = dry_bones_enter_wander;      /* state once the move is done */
    }
}

/* Throws the bone in the direction it faces; the throw has a random length. */
void dry_bones_throw_bone(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObj *sprite = enemy->u.enemy.body;
    struct FieldObj *bro = room_entry_or_bro(room, 0xFF);
    s32 dist;
    s32 x;
    s32 y;

    dist = SQRT((bro->posX - sprite->posX) / 4 * (bro->posX - sprite->posX) / 4 +
                (bro->posY - sprite->posY) / 4 * (bro->posY - sprite->posY) / 4);
    y = sprite->ai.params.wander.length[rand_below(2, mt19937_next())];
    x = ((bro->posX - sprite->posX) << 6) / dist * y + sprite->posX;
    y = ((bro->posY - sprite->posY) << 6) / dist * y + sprite->posY;
    enemy_start_boomerang(sprite, 0, x, y);
    enemy_boomerang_step(sprite);

    sprite->stoppedByTiles = 1;
    sprite->shadowKind = 0;
    sprite->shadowKind = 1;
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    *handler = dry_bones_fly_bone;
}

/* Flies the bone out and back. A wall turns it round. */
void dry_bones_fly_bone(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
        *handler = dry_bones_catch_bone;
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
    EnemyFn *subState = enemy->ai.handler;
    struct ZoneLocals loc;
    struct FieldObj *bro;
    const struct HuntSensor *sensor;
    s16 *bounds;
    const struct HuntParams *rec;

    subState[0](room, enemy, subState);
    if (enemy->ai.timer == 0)
    {
        if (find_active_entry(room, &loc.idx) == 0)
        {
            return;
        }
        bro = *(room->entries + loc.idx); /* ctx->party[loc.idx] */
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
        *subState = dry_bones_ready_bone;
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
    struct FieldObj *bro;
    const struct HuntSensor *sensor;
    s16 *bounds;
    const struct HuntParams *rec;

    room_entry_or_bro(room, 0xFF);
    if (enemy_body_blocked(room, body, body->posX, body->posY, body->posZ + body->zOffset, 1, NULL) == 0 &&
        find_active_entry(room, &loc.idx) != 0)
    {
        bro = *(room->entries + loc.idx);
        /* the zone: tile coordinates to pixel centres */
        sensor = enemy->ai.sensor;
        bounds = loc.box;
        bounds[0] = sensor->zone.left * 0x10 + 8;
        bounds[3] = sensor->zone.top * 0x10 + 8;
        bounds[1] = sensor->zone.right * 0x10 + 8;
        bounds[2] = sensor->zone.bottom * 0x10 + 8;
        if (point_in_box(bounds, bro, 0x7FFF, 0) != 0)
        {
            rec = enemy->ai.rec;
            ENEMY_BOX_TO_PIXELS(bounds, rec->sight);
            if ((u8)boxes_overlap_oriented(bounds, enemy, bro, bounds[4], bounds[5]) != 0)
            {
                dry_bones_throw_bone(room, enemy, enemy->ai.handler);
                enemy->ai.state = enemy_run_until_ready;
                enemy->ai.nextState = dry_bones_zone_enter_wander;
                return;
            }
        }
    }
    obj_set_sprite_link(body, 0);
    obj_set_active(body, 0);
    enemy->state = 3;
    obj_set_cell_coord(enemy, enemy->dir >> 1, 0);
    behavior->state = dry_bones_zone_enter_wander;
}

void dry_bones_zone_enter_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, PARAM_INDEX(struct HuntParams, lookInterval));
    enemy_load_packed_wander(enemy->u.enemy.body, PARAM_INDEX(struct HuntParams, chase));
    enemy->ai.state = dry_bones_zone_wander;
    enemy->ai.handler[0] = enemy_start_wander_move;
    enemy->ai.handler[1] = enemy_start_wander_move;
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
void dry_bones_catch_bone(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *body = enemy->u.enemy.body;
    u8 spriteCell = body->sprite->frame;

    if (spriteCell == (enemy->dir >> 1))
    {
        enemy->allowsActions = 1;
        obj_set_sprite_link(body, 0);
        obj_set_active(body, 0);
        body->shadowKind = 0;
        enemy->state = 3;
        obj_set_cell_coord(enemy, enemy->dir >> 1, 0);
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
    enemy->ai.handler[0] = enemy_start_wander_move;
    enemy->ai.handler[1] = enemy_start_wander_move;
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
    enemy->ai.handler[0] = enemy_start_wander_move;
    enemy->ai.handler[1] = enemy_start_wander_move;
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
    EnemyFn *stateSlot = enemy->ai.handler;

    stateSlot[0](room, enemy, stateSlot);
    if (enemy->ai.ready)
    {
        s32 roll = rand_below(0x64, mt19937_next());

        if (roll < (u32)(s16)((const struct BeanieParams *)enemy->ai.rec)->glideChance)
        {
            enemy_load_waits(enemy, PARAM_INDEX(struct BeanieParams, glideWait));
            stateSlot[0] = beanie_start_rest;
            enemy->ai.handler[1] = beanie_start_rest;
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
    enemy->ai.handler[0] = enemy_start_notice;
    enemy->ai.handler[1] = enemy_start_notice;
    enemy->state = 1;
    enemy->ai.state(room, enemy);
}

void beanie_enter_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, PARAM_INDEX(struct HuntParams, lookInterval));
    enemy->ai.state = beanie_wander;
    enemy->ai.handler[0] = enemy_start_wander_move;
    enemy->ai.handler[1] = enemy_start_wander_move;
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
    EnemyFn *slot = enemy->ai.handler;

    slot[0](room, enemy, slot);
    if (enemy->ai.ready)
    {
        enemy_load_packed_wander(enemy, PARAM_INDEX(struct BeanieParams, glide));
        slot[0] = beanie_start_return;
        enemy->ai.handler[1] = beanie_start_return;
        enemy->ai.state = enemy_run_until_ready;
    }
}

/* Unused enemy that hovers, looks for a bro around it and drifts away upwards. The box is built in 24.8
 * fixed point but compared in pixels, so it can not work. */
void hoverer_look(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    s16 box[8];
    u8 slot;
    struct FieldObj *bro;

    if (find_active_entry(room, &slot) == 0)
    {
        *handler = enemy_start_wander_move;
        return;
    }
    bro = *(room->entries + slot); /* ctx->party[slot] */
    CpuFill16(0, box, 0x10); /* fill 8 halfwords with 0 */
    box[0] = enemy->posX - 0x2000; /* left */
    box[3] = enemy->posY - 0x2000; /* top */
    box[1] = enemy->posX + 0x2000; /* right */
    box[2] = enemy->posY + 0x2000; /* bottom */
    if (point_in_box(box, bro, 0x7FFF, 0) == 0)
    {
        *handler = enemy_start_wander_move;
        return;
    }
    *handler = hoverer_wait;
    enemy->animSpeed = 0x7F;
    enemy->ai.timer = 120;
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
}

/* Waits in the ground until the active bro is in its zone. */
void sworm_wait_hidden(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    s16 *cells = enemy->ai.sensor;
    struct ZoneLocals loc;
    struct FieldObj *bro;
    s16 *bounds;

    if (find_active_entry(room, &loc.idx) != 0)
    {
        bro = *(room->entries + loc.idx);
        bounds = loc.box;
        bounds[0] = *cells * 0x10 + 8;
        cells++;
        bounds[3] = *cells * 0x10 + 8;
        cells++;
        bounds[1] = *cells * 0x10 + 8;
        bounds[2] = cells[1] * 0x10 + 8;
        if (point_in_box(bounds, bro, 0x7FFF, 0) != 0)
        {
            *handler = sworm_try_appear;
            enemy->ai.ready = 0;
            enemy->ai.busy = 1;
        }
    }
}

/* Picks a spot near the bro. If nothing is in the way there the Sworm turns to the bro and starts to rise,
 * else it tries again. */
void sworm_try_appear(struct Room *room, struct FieldObj *body, EnemyFn *handler)
{
    struct FieldObj *bro;
    struct FieldObjAi *aiBlock;
    u16 blocked16;
    s32 height;
    s32 outB;
    s32 outC;
    s32 qx;
    s32 qy;
    s32 dist;
    s32 x;
    s32 y;
    u8 hit;
    u8 subHit;

    aiBlock = &body->ai;
    bro = room_entry_or_bro(room, 0xFF);
    sworm_pick_spot(body, bro);
    blocked16 = 0;

    qx = ((body->ai.vecX << 8) - body->posX) / 4;
    qy = ((body->ai.vecY << 8) - body->posY) / 4;
    dist = SQRT(qx * qx + qy * qy);
    body->ai.moveFrames = dist << 2;
    body->ai.waitTimer = body->ai.params.wander.wait[body->ai.index];

    x = body->ai.vecX << 8;
    body->posX = x;
    y = body->ai.vecY << 8;
    body->posY = y;
    body->posZ = -1;
    body->zOffset = 0;

    TILE_QUERY_CONST(room->map, x, y, &height, &outB, &outC, (u8)0, (u8)1);
    body->posZ = height;
    hit = enemy_body_blocked(room, body, body->posX, body->posY, height + body->zOffset, 1, &blocked16);
    if (hit == 0)
    {
        subHit = OBJ_CALL(body, stepTowardGoal);
        if (subHit == 0 && (((u8)blocked16 ^ 1) & 1) != 0 &&
            enemy_on_buried_luigi(room, body, body->posX, body->posY, body->posZ + body->zOffset) == 0)
        {
            obj_set_cell_coord(body, 0xC, 0);
            body->state = 1;
            body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            obj_set_sprite_link(body, 1);
            obj_settle_on_tiles(body, 1);
            body->updateLevels = 1;
            body->activeOffscreen = 1;
            *handler = sworm_rise;
            return;
        }
    }
    if (aiBlock->waitTimer != 0)
    {
        *handler = enemy_wait;
    }
    else
    {
        handler[0] = handler[1];
        aiBlock->ready = 1;
        aiBlock->busy = 0;
    }
}

/* Rises from the ground facing the bro. */
void sworm_rise(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct Sprite *sprite = enemy->sprite;

    if (sprite->flags.bits.animDone)
    {
        struct FieldObjAi *ai = &enemy->ai;
        struct FieldObj *bro = room_entry_or_bro(room, 0xFF);

        enemy->dir = vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY);
        obj_set_cell_coord(enemy, enemy->dir / 2, 0);
        enemy->solidToBros = 1;
        enemy->stoppedByBros = 1;
        enemy->touchable = 1;
        enemy->savedSolidToBros = 1;
        sprite->flags.bits.mode = ANIM_HOLD_LAST;
        sprite->flags.bits.animDone = 0;
        ai->timer = 0;
        *handler = sworm_stand;
        sworm_stand(room, enemy, handler);
    }
}

/* Stands for one of the four hold times with its hitbox at full height, then sinks. */
void sworm_stand(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct Sprite *sprite = enemy->sprite;
    u16 *holdTimer = &enemy->ai.timer;
    s32 pick;
    s32 timeLeft;

    timeLeft = *holdTimer;
    if (timeLeft == 0)
    {
        if (sprite->flags.bits.animDone)
        {
            obj_set_cell_coord(enemy, (enemy->dir >> 1) + 4, 0);
            pick = rand_below(4, mt19937_next());
            *holdTimer = enemy->ai.params.orbit.holdTimes[pick];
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
    obj_set_cell_coord(enemy, (enemy->dir >> 1) + 8, 0);
    sprite->flags.bits.mode = ANIM_HOLD_LAST;
    sprite->flags.bits.animDone = 0;
    *handler = sworm_sink;
    sworm_sink(room, enemy, handler);
}

/* Sinks into the ground; its hitbox shrinks along. */
void sworm_sink(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct Sprite *sprite = enemy->sprite;

    if (sprite->flags.bits.animDone)
    {
        sprite->flags.bits.mode = ANIM_HOLD_LAST;
        enemy->activeOffscreen = 0;
        obj_set_sprite_link(enemy, 0);
        if (enemy->ai.waitTimer != 0)
        {
            *handler = enemy_wait;
        }
        else
        {
            handler[0] = handler[1];
            enemy->ai.thread.flags &= 0xFBFF;
            enemy->ai.ready = 1;
            enemy->ai.busy = 0;
        }
    }
    else if (sprite->animTime > 0x7F)
    {
        enemy->solidToBros = 0;
        enemy->stoppedByBros = 0;
        enemy->touchable = 0;
        enemy->savedSolidToBros = 0;
        enemy->boxHeight = 4;
    }
    else if (sprite->animTime > 0x3F)
    {
        enemy->boxHeight = 0xC;
    }
}

/* Behaviour 16: a Sworm. */
void sworm_start(void *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 0;
    enemy->allowsActions = 0;
    enemy->unk210_5 = 1;
    enemy->solidToBros = 0;
    enemy->stoppedByBros = 0;
    enemy->touchable = 0;
    enemy->boxHeight = 4;
    obj_set_sprite_link(enemy, 0);
    sworm_enter_hidden(room, enemy);
}

/* Waits, then drifts away. */
void hoverer_wait(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    s32 timer = enemy->ai.timer - 1;

    enemy->ai.timer = timer;
    if ((timer << 16) == 0)
    {
        enemy->animSpeed = 0x7F;
        *handler = hoverer_leave;
    }
}

void hoverer_start(void *room, struct FieldObj *enemy)
{
    enemy->moveStopsAtObjs = 1;
    hoverer_enter_wander(room, enemy);
}

void sworm_enter_hidden(void *room, struct FieldObj *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    sworm_load_orbit(enemy, 9);
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = sworm_wait_hidden;
    enemy->ai.handler[1] = sworm_wait_hidden;
    enemy->ai.nextHandler = sworm_wait_hidden;
    enemy_run(room, enemy);
}

void hoverer_leave(struct Room *room, struct FieldObj *enemy)
{
    enemy->posY -= 0x40;
}

void hoverer_enter_wander(void *room, struct FieldObj *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    enemy_load_bob(enemy, 0xB);
    enemy_load_area_tiles(enemy, 0);
    enemy->ai.state = enemy_run_bobbing;
    enemy->ai.handler[0] = enemy_start_wander_move;
    enemy->ai.handler[1] = enemy_start_wander_move;
    enemy->state = 4;
    enemy_run_bobbing(room, enemy);
}

/* Starts a wandering move near the bro. */
void troopea_start_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjWander *wander;
    s32 pick;
    s32 distPick;
    u16 speed;
    u16 dist;

    wander = &enemy->ai.params.wander;
    pick = rand_below(4, mt19937_next());
    enemy->sprite->animSpeed = *(wander->animSpeed + pick);
    enemy->state = 4;
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    pick = rand_below(4, mt19937_next());
    speed = *(wander->speed + pick);
    distPick = rand_below(2, mt19937_next());
    dist = *(wander->length + distPick);
    enemy_wander_to(room, enemy, enemy_target_partner(room), dist, speed, wander->stepXChance,
                    wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    *handler = troopea_wander;
}

/* Wanders and looks for the active bro every lookInterval frames, in its sight and, if it has one, in its
 * zone. */
void troopea_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &ai->params.wander;
    const struct TroopeaParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    s16 box[8];
    u16 waitTime;

    if (enemy->ai.timer == 0)
    {
        if (find_partner_in_box(room, enemy, &bro))
        {
            if (((const struct GuardSensor *)enemy->ai.sensor)->hasZone == 0)
            {
                handler[0] = troopea_notice;
                return;
            }
            enemy_load_box(box, enemy, BOX_IN_PARAMS | BOX_U16, OFFSET_OF(struct GuardSensor, zone));
            if (point_in_box(box, bro, 0x7FFF, 0))
            {
                handler[0] = troopea_notice;
                return;
            }
        }
        ai->timer = rec->lookInterval;
    }
    else
    {
        enemy->ai.timer = enemy->ai.timer - 1;
    }
    if (enemy_move_step_2(enemy) == 0)
    {
        s32 pick = rand_below(4, mt19937_next());
        waitTime = *(wander->wait + pick);
        ai->waitTimer = waitTime;
        handler[0] = enemy_wait;
        handler[3] = troopea_start_wander;
    }
}

/* Has seen a bro: picks one of the four moods and starts to go into its shell. */
void troopea_notice(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct TroopeaParams *rec = enemy->ai.rec;

    enemy->ai.index = rand_below(4, mt19937_next());
    enemy->sprite->animSpeed = *(rec->noticeAnimSpeed + enemy->ai.index);
    enemy->state = 1;
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj_load_record(enemy->sprite, 3, 0, NULL, 0);
    sprite_step_e6a0(enemy->sprite);
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    handler[0] = enemy_wait_sprite_flag_then_load;
}

/* In its shell: waits noticeTime frames, then dashes. */
void troopea_ready_dash(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct TroopeaParams *rec = enemy->ai.rec;

    enemy->sprite->animSpeed = *(rec->noticeAnimSpeed + enemy->ai.index);
    enemy->state = 1;
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    obj_load_record(enemy->sprite, 4, 0, NULL, 0);
    sprite_step_e6a0(enemy->sprite);
    enemy->ai.waitTimer = *(rec->noticeTime + enemy->ai.index);
    handler[0] = enemy_wait;
    handler[3] = enemy_dash_to_owner_target;
}

// Heads back to where the current move started (ai->homeX/homeY): sets the 256-step heading
// and the 4-way facing cell toward it, the animation speed (record byte table at +0x36) and
// the move speed (record u16 table at +0x3A) of the move's variant, and starts the move.
// Next step: enemy_box_point_then_collide.
void troopea_start_return(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct TroopeaParams *rec = enemy->ai.rec;
    s32 dx = enemy->ai.homeX - enemy->posX;
    s32 dy = enemy->ai.homeY - enemy->posY;
    u32 heading;
    s32 cell;
    u32 speed;
    u8 zero = 0;

    heading = vector_heading(dx, dy);
    enemy->heading = heading;
    enemy->sprite->animSpeed = *(rec->homeAnimSpeed + ai->index);
    enemy->state = 4;
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    cell = DIV(vector_dir8(ai->homeX - enemy->posX, ai->homeY - enemy->posY), 2);
    obj_set_cell_coord(enemy, cell, 0);
    speed = *(rec->homeSpeed + ai->index);
    enemy_start_move(enemy, ai->homeX, ai->homeY, speed, zero);
    *handler = enemy_box_point_then_collide;
}

/* Behaviour 24: a Paratroopea or Scaratroopea. One with onGround starts sitting on the ground. */
void paratroopea_start(void *room, struct FieldObj *enemy)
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
        enemy->ai.handler[0] = enemy_land_reload_sprite;
    }
    else
    {
        enemy->ai.state = paratroopea_run;
        enemy->ai.handler[0] = paratroopea_start_wander;
    }
}

/* Runs the current step and lets the Paratroopea hover and bob, except while it strikes, falls or climbs. */
void paratroopea_run(struct Room *room, struct FieldObj *enemy)
{
    const struct ParatroopeaParams *rec = enemy->ai.rec;
    EnemyFn *subState = enemy->ai.handler;
    EnemyFn current;
    u8 amplitude;
    s32 baseHeight;
    s32 bob;
    s32 phaseStep;
    s32 bobSpeed;
    u16 height;
    u16 rate;
    s32 targetHeight;

    (*subState)(room, enemy, subState);
    current = *subState;
    if (current == paratroopea_start_fall || current == enemy_hop_fall_then_next ||
        current == paratroopea_start_rise || current == enemy_xyz_step_done ||
        current == paratroopea_start_strike || current == paratroopea_strike ||
        current == paratroopea_start_climb || current == enemy_after_fall_check_box)
        return;
    amplitude = rec->hover.bobAmp;
    baseHeight = enemy->pivotZ - enemy->posZ;
    bob = gSineTable[enemy->arcPos & 0xFF] / 0x40;
    enemy->zOffset = baseHeight + amplitude * bob;
    bobSpeed = enemy->arcStep;
    phaseStep = enemy->sprite->animSpeed * bobSpeed + 8;
    enemy->arcPos = ((phaseStep / 0x10) + enemy->arcPos) & 0xFF;
    height = rec->hover.height;
    rate = rec->hover.speed;
    targetHeight = height << 12;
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
void paratroopea_start_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjWander *wander;
    s32 pick;
    u16 speed;
    u16 dist;
    struct FieldObj *bro;

    wander = &enemy->ai.params.wander;
    pick = rand_below(4, mt19937_next());
    enemy->sprite->animSpeed = *(wander->animSpeed + pick);
    enemy->state = 4;
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    enemy->state = 4;
    obj_set_cell_coord(enemy, gFrameAttrTable[enemy->dirMode * 0x10 + enemy->dir + 8], 0);
    bro = enemy_target_partner(room);
    pick = rand_below(4, mt19937_next());
    speed = *(wander->speed + pick);
    pick = rand_below(2, mt19937_next());
    dist = *(wander->length + pick);
    enemy_wander_to(room, enemy, bro, dist, speed, wander->stepXChance, wander->stepYChance,
                    BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    *handler = paratroopea_wander;
}

/* Wanders and looks for a bro every lookInterval frames; one in sight is attacked. */
void paratroopea_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct ParatroopeaParams *rec = enemy->ai.rec;
    u16 *waitLeft = &enemy->ai.timer;
    s32 left = *waitLeft;
    s32 next;
    u32 rnd;
    s32 pick;

    if (left == 0)
    {
        if (enemy_bro_in_sight(room, enemy))
        {
            handler[0] = paratroopea_start_rise;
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
    rnd = mt19937_next();
    pick = rand_below(4, rnd);
    ai->waitTimer = *(wander->wait + pick);
    handler[0] = enemy_wait;
    handler[3] = paratroopea_start_wander;
}

// Hop state: jump at the active partner (or the default one). Picks a random variant 0-3
// for the jump height and speed, starts the jump, faces the partner along the longer
// axis, sets the jump cell and animation speed, and remembers where the jump started.
void paratroopea_start_rise(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u8 one = 1;
    struct FieldObjAi *ai = &enemy->ai;
    const struct ParatroopeaParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    s32 partnerTop;
    s32 entTop;
    s32 jumpHeight;
    s32 jumpDz;
    s32 dx;
    s32 dy;
    s32 absDx;
    s32 absDy;
    u8 cell;
    u16 speed;

    bro = enemy_target_partner(room);

    ai->index = rand_below(4, mt19937_next());
    jumpHeight = *(((const struct ParatroopeaParams *)ai->rec)->riseHeight + ai->index);

    // Jump high enough to clear the partner's top (posZ + zOffset is the height above ground).
    partnerTop = bro->posZ + bro->zOffset;
    entTop = enemy->posZ + enemy->zOffset;
    if (entTop > partnerTop)
    {
        jumpDz = jumpHeight << 12;
    }
    else
    {
        jumpDz = partnerTop + (jumpHeight << 12) - entTop;
    }

    speed = *(((const struct ParatroopeaParams *)ai->rec)->riseSpeed + ai->index);
    enemy_start_move_xyz(enemy, 0, 0, jumpDz, speed, one);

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

    // Facing (low 3 bits of unk24): 0 = -y, 2 = +x, 4 = +y, 6 = -x.
    if (absDx > absDy)
    {
        if (dx >= 0)
        {
            enemy->dir = 2;
        }
        else
        {
            enemy->dir = 6;
        }
    }
    else if (dy >= 0)
    {
        enemy->dir = 4;
    }
    else
    {
        enemy->dir = 0;
    }

    enemy->state = 1;
    cell = gFrameAttrTable[enemy->dirMode * 0x10 + enemy->dir + 8];
    obj_set_cell_coord(enemy, cell, 0);

    enemy->sprite->animSpeed = *(rec->riseAnimSpeed + ai->index);

    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    ai->homeZ = enemy->posZ;
    ai->homeZOffset = enemy->zOffset;
    *handler = enemy_xyz_step_done;
}

/* Aims at where the bro will be in 16 frames and drops on them. If it is not above the bro it rises again. */
void paratroopea_start_strike(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *hop = &enemy->ai;
    const struct ParatroopeaParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    u16 speed;
    u8 flag;

    flag = 0;
    bro = enemy_target_partner(room);
    hop->homeZ = enemy->posZ;
    hop->homeZOffset = enemy->zOffset;
    if (enemy->posZ + enemy->zOffset <= bro->posZ + bro->zOffset)
    {
        *handler = paratroopea_start_climb;
        return;
    }
    switch (DIV(enemy->dir, 2))
    {
    case 0:
        if (enemy->posY <= bro->posY)
        {
            *handler = paratroopea_start_climb;
            return;
        }
        break;
    case 1:
        if (enemy->posX >= bro->posX)
        {
            *handler = paratroopea_start_climb;
            return;
        }
        break;
    case 2:
        if (enemy->posY >= bro->posY)
        {
            *handler = paratroopea_start_climb;
            return;
        }
        break;
    case 3:
        if (enemy->posX <= bro->posX)
        {
            *handler = paratroopea_start_climb;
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
        s32 ady;

        enemy_start_move(enemy, tx, ty, speed, flag);
        enemy->speedX /= 2;
        enemy->speedY /= 2;
        enemy_start_leap_z(enemy, bro->posZ + bro->zOffset, speed, 0, hop->homeZ + hop->homeZOffset);
        dx = tx - enemy->posX;
        adx = dx < 0 ? -dx : dx;
        dy = ty - enemy->posY;
        ady = dy < 0 ? -dy : dy;
        if (adx > ady)
        {
            if (dx >= 0)
                enemy->dir = 2;
            else
                enemy->dir = 6;
        }
        else if (dy >= 0)
            enemy->dir = 4;
        else
            enemy->dir = 0;
    }
    obj_set_cell_coord(enemy, obj_dir(enemy) >> 1, 0);
    enemy->sprite->animSpeed = *(rec->strikeAnimSpeed + hop->index);
    *handler = paratroopea_strike;
}

void paratroopea_strike(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
        *handler = paratroopea_start_climb;
        return;
    }
    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;
    dir = enemy->dir;
    switch (dir)
    {
    case 0:
        if ((OBJ_CALL(enemy, stepTowardGoal) & 1) == 0)
            return;
        {
            s32 x = DIV(enemy->posX, 0x1000);
            s32 y = DIV(enemy->posY, 0x1000);

            y--;
            tile = obj_probe_tile_heights(enemy, x, y, &h0, &h1, &h2);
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
        if ((OBJ_CALL(enemy, stepTowardGoal) & 2) == 0)
            return;
        {
            s32 x = DIV(enemy->posX, 0x1000);
            s32 y;

            x++;
            y = DIV(enemy->posY, 0x1000);
            tile = obj_probe_tile_heights(enemy, x, y, &h0, &h1, &h2);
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
        if ((OBJ_CALL(enemy, stepTowardGoal) & 4) == 0)
            return;
        {
            s32 x = DIV(enemy->posX, 0x1000);
            s32 y = DIV(enemy->posY, 0x1000);

            y++;
            tile = obj_probe_tile_heights(enemy, x, y, &h0, &h1, &h2);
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
            obj_probe_tile_heights(enemy, x, y, &h0, &h1, &h2);
        }
        if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            return;
        {
            s32 x = DIV(enemy->posX, 0x1000);
            s32 y;

            x++;
            y = DIV(enemy->posY, 0x1000);
            y++;
            obj_probe_tile_heights(enemy, x, y, &h0, &h1, &h2);
        }
        if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            return;
        break;
    case 6:
        if ((OBJ_CALL(enemy, stepTowardGoal) & 8) == 0)
            return;
        {
            s32 x = DIV(enemy->posX, 0x1000);
            s32 y;

            x--;
            y = DIV(enemy->posY, 0x1000);
            tile = obj_probe_tile_heights(enemy, x, y, &h0, &h1, &h2);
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
    handler[0] = paratroopea_start_fall;
    handler[1] = paratroopea_start_climb;
}

// Starts the enemy's fall after a hop: movement mode 1 with its falling cell (the movement cell
// + 4), the falling flag (0x33E bit 3), the record's sprite value for its index (fallAnimSpeed), a
// fall time picked at random from the record's 4 (fallWait), the record's starting fall speed
// (fallSpeed) and acceleration (fallGravity); then falls in enemy_hop_fall_then_next.
void paratroopea_start_fall(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct ParatroopeaParams *rec;
    u32 cell;
    s32 pick;

    rec = enemy->ai.rec;
    enemy->state = 1;
    cell = gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8] + 4;
    obj_set_cell_coord(enemy, cell, 0);
    enemy->u.enemy.unk33E_3 = 1;
    enemy->sprite->animSpeed = *(rec->fallAnimSpeed + enemy->ai.index);
    pick = rand_below(4, mt19937_next());
    enemy->ai.waitTimer = *(((const struct ParatroopeaParams *)enemy->ai.rec)->fallWait + pick);
    enemy->moveStepZ = ((const struct ParatroopeaParams *)enemy->ai.rec)->fallSpeed[0];
    enemy->gravity = ((const struct ParatroopeaParams *)enemy->ai.rec)->fallGravity[0];
    *handler = enemy_hop_fall_then_next;
}

// Starts the enemy moving straight up or down to 0x3000 above the floor of the tile it is on (the
// tile's upper floor when it has one), at one of the record's 4 speeds (climbSpeed, picked at
// random), with movement mode 4 and its movement cell; then goes on to enemy_after_fall_check_box.
void paratroopea_start_climb(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u8 zero = 0;
    s32 floorH;
    s32 layerTop;
    s32 upperFloorH;
    s32 pick;
    u16 speed;
    const struct ParatroopeaParams *rec;
    u32 cell;

    obj_probe_tile_heights(enemy, enemy->posX / 0x1000, enemy->posY / 0x1000, &floorH, &layerTop,
                           &upperFloorH);
    if (upperFloorH != -1)
    {
        floorH = upperFloorH;
    }
    pick = rand_below(4, mt19937_next());
    rec = enemy->ai.rec;
    speed = *(rec->climbSpeed + pick);
    enemy_start_move_xyz(enemy, enemy->posX, enemy->posY, floorH + 0x3000, speed, zero);
    enemy->state = 4;
    cell = gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8];
    obj_set_cell_coord(enemy, cell, 0);
    *handler = enemy_after_fall_check_box;
}

// Turns the enemy toward its home (0xFF when it is already there) and starts moving it home at
// one of the record's 4 speeds (homeSpeed, picked at random), with movement mode 4, its
// movement cell and the record's sprite value for its index; then waits in enemy_wait_after_step_c.
void paratroopea_start_return(struct Room *r0, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *base58 = &enemy->ai;
    const struct ParatroopeaParams *rec;
    u32 facing;
    s32 pick;
    u16 speed;
    u8 zero;
    u32 cell;

    rec = enemy->ai.rec;
    facing = vector_heading(enemy->ai.homeX - enemy->posX, enemy->ai.homeY - enemy->posY);
    zero = 0;
    enemy->heading = facing;
    pick = rand_below(4, mt19937_next());
    speed = *(((const struct ParatroopeaParams *)base58->rec)->homeSpeed + pick);
    enemy_start_move(enemy, base58->homeX, base58->homeY, speed, zero);
    enemy->state = 4;
    cell = gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8];
    obj_set_cell_coord(enemy, cell, 0);
    enemy->sprite->animSpeed = *(rec->homeAnimSpeed + base58->index);
    *handler = enemy_wait_after_step_c;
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
    bro = *(room->entries + partnerIndex);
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

// Starts a hop toward the partner: picks the active party member (or, if none is active, the one
// playerSteers selects), turns the enemy's cell to the quarter of the 8-way direction toward it,
// sets the rise target to the record's hop height (hover.height, whole units) above the current
// height, and hands over to enemy_fall_step with movement mode 1.
void paratroopea_take_off(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct ParatroopeaParams *rec = enemy->ai.rec;
    struct FieldObj *bro;

    // The party slots are indexed by byte offset, as the original does.
    bro = enemy_target_partner(room);
    obj_set_cell_coord(enemy, (u8)DIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2), 0);
    enemy->moveDestZ = enemy->posZ + enemy->zOffset + (rec->hover.height << 12);
    enemy->sprite->animSpeed = 0x10;
    enemy->state = 1;
    *handler = enemy_fall_step;
}

/* Behaviour 20: a Sharpea that its Lakipea holds until it throws it. Without a Lakipea it is switched off. */
void sharpea_held_start(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *sibling;
    const struct SharpeaSensor *sensor;
    s8 siblingOffset;

    enemy->u.enemy.startsWithBody = 0;
    sensor = enemy->ai.sensor;
    siblingOffset = sensor->sibling;
    // owner->party[selfIdx + siblingOffset]
    sibling = (&room->entries[enemy->index])[siblingOffset];
    if (!sibling->active)
    {
        obj_set_sprite_link(enemy, 0);
        obj_set_active(enemy, 0);
    }
    else
    {
        enemy->hasShadow = 1;
        obj_set_sprite_link(enemy, 0);
        enemy->allowsActions = 0;
        enemy->ai.state = enemy_sibling_noop_state;
        enemy->ai.handler[1] = sharpea_fly;
    }
}

/* Flies where the Lakipea threw it, but not behind a barrier or into a wall, and falls to the ground; then
 * it walks on by itself. */
void sharpea_fly(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
    struct MapTile *tile;
    u8 stillMoving;
    u16 vxBits;

    sensor = enemy->ai.sensor;
    nextX = enemy->posX + enemy->speedX;
    nextY = enemy->posY + enemy->speedY;
    if (enemy->moveTime != 0)
    {
        // Box k: [0] left, [1] right, [2] bottom, [3] top, in whole units.
        for (k = 0; k < sensor->barrierCount; k++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct SharpeaSensor, barriers[k]));
            if (!(enemy->posX >= (box[0] << 8) && enemy->posX <= (box[1] << 8) &&
                  enemy->posY >= (box[3] << 8) && enemy->posY <= (box[2] << 8)) &&
                nextX >= (box[0] << 8) && nextX <= (box[1] << 8) && nextY >= (box[3] << 8) &&
                nextY <= (box[2] << 8))
            {
                enemy->posX -= enemy->speedX;
                enemy->posY -= enemy->speedY;
                enemy->moveTime = 0;
            }
        }
    }
    // The corner of the collision box that leads in the direction of motion.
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
    if ((vxBits | (u16)enemy->speedY) != 0)
    {
        tile = tile_query(enemy->map, cornerX, cornerY, &tileA, &tileB, &tileC, zero, one);
        if (tile->openTop)
        {
            enemy->speedX = 0;
            enemy->speedY = 0;
        }
    }
    enemy_move_step_5(enemy);
    stillMoving = enemy_leap_z_step(enemy);
    if (stillMoving == 0)
    {
        enemy->followsFloor = 1;
        enemy->activeOffscreen = 0;
        obj_set_cell_coord(enemy, 0, 0);
        sharpea_start_wander(room, enemy, handler);
    }
}

/* Starts a wandering move near the bro once it is on the ground. */
void sharpea_start_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    s32 h0;
    s32 h1;
    s32 h2;
    struct MapTile *tile;
    struct FieldObjWander *wander;
    struct FieldObj *bro;
    s32 pick;
    u16 strength;
    u16 offset;

    wander = &enemy->ai.params.wander;
    tile = obj_probe_tile_heights(enemy, enemy->posX / 0x1000, enemy->posY / 0x1000, &h0, &h1, &h2);
    if (tile->openTop != 0)
    {
        enemy->ai.bit5 = 1;
        return;
    }
    enemy->state = 4;
    bro = enemy_target_partner(room);
    pick = rand_below(4, mt19937_next());
    strength = *(wander->speed + pick);
    pick = rand_below(2, mt19937_next());
    offset = *(wander->length + pick);
    enemy_wander_to(room, enemy, bro, offset, strength, wander->stepXChance, wander->stepYChance,
                    BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    *handler = sharpea_wander;
}

/* Wanders, turns round at a barrier and rushes at a bro in sight. */
void sharpea_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *wait = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct SharpeaParams *rec = enemy->ai.rec;
    const struct SharpeaSensor *sensor = enemy->ai.sensor;
    s16 box[8];
    u8 probe;
    s32 nextX;
    s32 nextY;
    s32 halfWidth;
    struct FieldObj *bro;
    s32 pick;

    if (sensor->hasBarriers != 0)
    {
        nextX = enemy->posX + enemy->speedX;
        nextY = enemy->posY + enemy->speedY;
        halfWidth = DIV(enemy->boxWidth, 2);
        for (probe = 0; probe < sensor->barrierCount; probe++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16,
                           OFFSET_OF(struct SharpeaSensor, barriers[probe]));
            if (nextX >= (box[0] << 8) && nextX <= (box[1] << 8) && nextY >= (box[3] << 8) &&
                nextY <= (box[2] << 8))
            {
                enemy->posX -= enemy->speedX;
                enemy->posY -= enemy->speedY;
                enemy->speedX = -enemy->speedX;
                enemy->speedY = -enemy->speedY;
                *handler = sharpea_start_wander;
                return;
            }
        }
    }
    bro = enemy_target_partner(room);
    if (wait->timer == 0)
    {
        enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SharpeaParams, sight));
        if ((u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]) != 0)
        {
            if (sensor->hasBarriers != 0 && enemy_sensor_hit(enemy, bro) != 0)
            {
                pick = rand_below(4, mt19937_next());
                wait->waitTimer = *(wander->wait + pick);
                handler[0] = enemy_wait;
                handler[3] = sharpea_start_wander;
                return;
            }
            *handler = sharpea_start_rush;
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
        pick = rand_below(4, mt19937_next());
        wait->waitTimer = *(wander->wait + pick);
        handler[0] = enemy_wait;
        handler[3] = sharpea_start_wander;
    }
}

// Starts an enemy's approach on its partner: picks one of the record's four rise heights and
// speeds at random and starts the Z move, turns to face the active party member (or the leader
// when none is active), and hands over to sharpea_rush.
void sharpea_start_rush(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u16 choice;
    const struct SharpeaParams *rec;
    u16 speed;
    s32 z;
    struct FieldObj *bro;

    enemy->ai.bit4 = 0;
    enemy->followsFloor = 0;
    enemy->hasShadow = 1;
    enemy->ai.index = rand_below(4, mt19937_next());
    choice = enemy->ai.index;
    rec = enemy->ai.rec;
    speed = *(rec->riseSpeed + choice);
    z = enemy->posZ + enemy->zOffset + *(rec->riseHeight + choice);
    enemy_start_leap_z(enemy, z, speed, 0, 0);
    bro = enemy_target_partner(room);
    obj_set_cell_coord(enemy, vector_dir4(bro->posX - enemy->posX, bro->posY - enemy->posY), 7);
    enemy->state = 0;
    *handler = sharpea_rush;
}

/* The record of a hovering enemy that leads a group (lakipea_run); bobSpeed goes to
 * Actor.hopStep. */

/* Rushes at the active bro until it has arrived or a barrier is between them. */
void sharpea_rush(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct SharpeaParams *rec = enemy->ai.rec;
    const struct SharpeaSensor *sensor = enemy->ai.sensor;
    struct FieldObj *bro;
    u16 hit;
    s32 pick;
    u16 wait;
    u16 speed;

    if (!enemy->ai.bit4)
    {
        if (enemy_leap_z_step(enemy) != 0)
        {
            return;
        }
        bro = enemy_target_partner(room);
        enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
        enemy->state = 3;
        hit = sensor->hasBarriers;
        if (hit != 0)
        {
            enemy->followsFloor = 1;
            hit = enemy_sensor_hit(enemy, bro);
            if (hit != 0)
            {
                pick = rand_below(4, mt19937_next());
                wait = *(wander->wait + pick);
                ai->waitTimer = wait;
                handler[0] = enemy_wait;
                handler[3] = sharpea_start_wander;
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
        wait = *(rec->wait + enemy->ai.index);
        enemy->ai.waitTimer = wait;
        handler[0] = enemy_wait;
        handler[3] = sharpea_start_wander;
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
    u16 waitTime;
    u16 *speeds;
    u16 *indexPtr;
    u32 zero;

    enemy->u.enemy.startsWithBody = 1;
    for (n = 1; n < sensor->others + 1; n++)
    {
        struct FieldObj *sibling = (&room->entries[enemy->index])[n];
        sibling->u.enemy.startsWithBody = 0;
        obj_set_sprite_link(sibling, 0);
        obj_set_active(sibling, 0);
    }
    pick = rand_below(4, mt19937_next());
    indexPtr = &ai->index;
    zero = 0;
    *indexPtr = pick;
    waitTime = *(rec->wait + *indexPtr);
    ai->waitTimer = waitTime;
    speeds = (u16 *)((u8 *)rec + *indexPtr * 2);
    enemy->moveSpeed = speeds[3];
    enemy->moveStepX = speeds[3];
    enemy->pivotZ = enemy->posZ + enemy->zOffset;
    enemy->arcPos = zero;
    enemy->arcStep = rec->hover.bobSpeed;
    enemy->activeOffscreen = 1;
    enemy->airborne = 1;
    ai->state = lakipea_run;
    ai->handler[0] = lakipea_wait_throw;
    ai->prep = lakipea_follow_bro;
}

/* Runs the current step and lets the Lakipea hover and bob; the Sharpea it holds moves along. */
void lakipea_run(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct LakipeaParams *rec = enemy->ai.rec;
    u8 idx;
    u8 bobAmp;
    s32 height;
    s32 bob;
    s32 phaseStep;
    s32 bobSpeed;
    u16 hoverHeight;
    u16 hoverSpeed;
    s32 targetHeight;
    s32 tileA;
    s32 tileB;
    s32 tileC;
    u8 i;
    struct FieldObj *sibling;

    find_active_entry(room, &idx);
    ai->prep(room, enemy, ai->handler);
    bobAmp = rec->hover.bobAmp;
    height = enemy->pivotZ - enemy->posZ;
    bob = gSineTable[enemy->arcPos & 0xFF] / 0x40;
    enemy->zOffset = height + bobAmp * bob;
    bobSpeed = enemy->arcStep;
    phaseStep = enemy->sprite->animSpeed * bobSpeed + 8;
    enemy->arcPos = ((phaseStep / 0x10) + enemy->arcPos) & 0xFF;
    if (!TILE_QUERY_CONST(enemy->map, enemy->posX, enemy->posY, &tileA, &tileB, &tileC, (u8)0, (u8)1)
             ->openTop)
    {
        hoverHeight = rec->hover.height;
        hoverSpeed = rec->hover.speed;
        targetHeight = hoverHeight << 12;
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
        sibling = (&room->entries[enemy->index])[i];
        if (sibling->ai.bit5 != 0)
        {
            sibling->ai.state = enemy_sibling_noop_state;
            sibling->blinkMode = 0;
            obj_set_sprite_link(sibling, 0);
            obj_set_or_add_pos(sibling, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset, 1, 0);
            sibling->solidToBros = 0;
            sibling->touchable = 0;
            sibling->stoppedByBros = 0;
            sibling->u.enemy.behaves = 0;
            sibling->ai.bit5 = 0;
        }
        else if (sibling->active && sibling->visible && (sibling->disabled || sibling->blinkMode == 2))
        {
            sibling->ai.state = enemy_sibling_noop_state;
            sibling->blinkMode = 0;
            obj_set_sprite_link(sibling, 0);
            obj_set_active(sibling, 0);
            obj_set_or_add_pos(sibling, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset, 1, 0);
            sibling->solidToBros = 0;
            sibling->touchable = 0;
            sibling->stoppedByBros = 0;
            sibling->u.enemy.behaves = 0;
        }
    }
    ai->handler[0](room, enemy, ai->handler);
}

/* Waits, then plays the throw. */
void lakipea_wait_throw(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct LakipeaParams *rec = enemy->ai.rec;
    u16 *timer = &enemy->ai.waitTimer;
    s32 left = *timer - 1;
    s32 dir4;

    *timer = left;
    if ((left << 16) == 0)
    {
        enemy->state = 4;
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST; /* play the animation once */
        enemy->sprite->animSpeed = *(rec->sendAnimSpeed + enemy->ai.index);
        dir4 = DIV(enemy->dir, 2);
        obj_set_cell_coord(enemy, dir4 + 4, 0);
        handler[0] = lakipea_throw_sharpea;
    }
}

/* The step of size stepX / stepY towards the facing of obj (Actor.dir bits 0-2, clockwise from up)
 * in *dx / *dy; returns the facing, 0xFF if out of range. */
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

/* Looks up the owner's active entry (find_active_entry); its index goes to *idx. */
static inline u8 active_bro(struct Room *owner, u8 *idx)
{
    return find_active_entry(owner, idx);
}

void lakipea_throw_sharpea(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct LakipeaParams *rec = enemy->ai.rec;
    const struct LakipeaSensor *sensor = enemy->ai.sensor;
    struct FieldObj *bro;
    struct FieldObj *cand;
    s16 box[8];
    u8 idx;
    u8 k;
    u8 j;
    u8 limit;
    s32 dx;
    s32 dy;
    u8 dirAfter;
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
        bro = *(room->entries + idx);
    else
        bro = *(room->entries + room->playerSteers);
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
        cand = (&room->entries[enemy->index])[k];
        if (cand->active || cand->visible)
            continue;
        if (cand->blinkMode == 1)
            continue;
        if (cand->blinkMode == 2)
            continue;

        dirAfter = facing_offset(bro, &dx, &dy, 0x2000, 0x2000);
        switch (dirAfter)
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
        tile = obj_probe_tile_heights(enemy, bro->posX / 0x1000 + tdx, enemy->posY / 0x1000 + tdy, &hA, &hB,
                                      &hC);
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

        cand->ai.state = enemy_activate;
        obj_set_active(cand, 1);
        obj_set_sprite_link(cand, 1);
        cand->ai.state = enemy_activate;
        cand->followsFloor = 0;
        cand->activeOffscreen = 1;
        cand->airborne = 0;
        obj_set_or_add_pos(cand, enemy->posX, enemy->posY + 0x200, enemy->posZ + enemy->zOffset + 0x1000, 1,
                           0);
        enemy_start_leap_z(cand, cand->posZ + cand->zOffset + rise, 0xA0, 0, 0);
        ai->timer = k;
        speed = 0x180;

        enemy_start_move(cand, bro->posX + dx, bro->posY + dy, speed, (u8)0);
        cand->solidToBros = 1;
        cand->touchable = 1;
        cand->stoppedByBros = 1;
        cand->u.enemy.behaves = 1;
        cand->u.enemy.linkMode = 0;
        cand->sprite->flags.bits.hold = 0;
        cand->state = 3;
        obj_load_record(cand->sprite, 3, 0, NULL, 0);
        sprite_step_e6a0(cand->sprite);
        break;
    }
    if (ai->timer == 0)
        return;

    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    obj_set_cell_coord(enemy, DIV(enemy->dir, 2), 0);
    ai->waitTimer = *(rec->wait + ai->index);
    *handler = lakipea_wait_throw;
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
        obj_set_cell_coord(bro, 0, 0);
        enemy_rand_setup(enemy);
    }
}

/* Flies one step after the active bro, unless they stand behind a barrier. */
void lakipea_follow_bro(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *aiState = &enemy->ai;
    const struct LakipeaParams *rec = enemy->ai.rec;
    const struct LakipeaSensor *sensor = enemy->ai.sensor;
    u8 idx;
    struct FieldObj *bro;
    s16 box[8];
    u32 facing;
    u8 zero;

    if (find_active_entry(room, &idx) != 0)
    {
        bro = *(room->entries + idx);
    }
    else
    {
        bro = *(room->entries + room->playerSteers);
    }
    for (idx = 0; idx < sensor->barrierCount; idx++)
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct LakipeaSensor, barriers[idx]));
        if (point_in_box(box, bro, 0x7FFF, 0))
        {
            return;
        }
    }
    if (*handler == lakipea_throw_sharpea)
    {
        enemy->moveStepX = *(rec->sendSpeed + aiState->index);
    }
    else
    {
        enemy->moveStepX = *(rec->followSpeed + aiState->index);
    }
    facing = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
    zero = 0;
    enemy->heading = facing;
    enemy_start_move(enemy, bro->posX, bro->posY, enemy->moveStepX, zero);
    enemy_move_step_5(enemy);
}
