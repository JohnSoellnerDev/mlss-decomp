/* Drop, fall and spawn-child states of actors, including the aimed child trail and the recoil
 * from a slot. */

#include "global.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/actor_part.h"
#include "struct/trail_node.h"
#include "struct/sprite_node.h"
#include "structs.h"
#include "actor/actor_candidates.h"
#include "actor/fall_states.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"
#include "system/ram_routines.h"
#include "actor/actor_motion.h"
#include "effect/particle_points.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "system/agb_main.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"

/* Drops the object towards its base point: the x/y offsets lose 3/256 each frame, the height
   offset moves by dhStep. Once it is down to the base height it fires its aimed shot pair
   (obj_spawn_aimed_child_pair), takes action 0xC and keeps falling to the ground in
   obj_drop_clamp_to_limit. */
void obj_drop_land_stop(struct Actor *obj)
{
    obj->dx = obj->dx * 0xFD / 0x100;
    obj->dy = obj->dy * 0xFD / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->dh <= 0)
    {
        obj_spawn_aimed_child_pair(obj);
        obj->anim = 0;
        sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = (void (*)(struct Actor *))obj_drop_clamp_to_limit;
    }
}

/* One frame of a falling object: damps its x and y speed by 0xFD/256, adds the gravity step to
 * its drop speed, moves it, and when it reaches the ground height, stops it there and plays
 * its arrival action. */
void obj_drop_clamp_to_limit(struct Actor *obj)
{
    obj->dx = obj->dx * 0xFD / 0x100;
    obj->dy = obj->dy * 0xFD / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        on_arrive(obj);
    }
}

/*
 * When the pose's event flag (8) is set: spawn object 0x4138 at (-37, -1, +38) pixels from the base,
 * put it at the head of this object's child list and hand it the owner, childValue, the state
 * parameters and spawn count (its target is the spawn point, in pixels). This object then plays
 * action 15 once and waits in obj_pose_active_idle_arrive.
 */
void move_states_obj_pose_active_spawn_child(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.byte & 8)
    {
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4138, obj->baseX / 0x100 - 37, obj->baseY / 0x100 - 1,
                          obj->baseZ / 0x100 + 38, ((u32)obj->sprite->mirror.byte << 25) >> 31, 1);
        child->child = obj->child;
        obj->child = child;
        ((struct Flags78Bits *)&child->flags78)->kind = 1;
        child->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
        child->flags77.bits.unk77_5 = obj->flags77.bits.unk77_5;
        child->state = (void (*)(struct Actor *))obj_begin_fall_to_owner_alt;
        child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        child->anim = (const u8 *)(s32)obj->anim;
        child->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)child);
        child->handler60 = (void (*)(struct Actor *))obj_slot_found_recoil_kids;
        child->param9C = obj->param9C;
        child->paramA0 = obj->paramA0;
        child->paramA4 = obj->paramA4;
        child->paramA8 = obj->paramA8;
        child->targetX = obj->baseX / 0x100 - 37;
        child->targetY = obj->baseY / 0x100 - 1;
        child->targetZ = obj->baseZ / 0x100 + 38;
        child->drawGroup = 0xFF;
        sprite_set_action((struct SpriteObj *)child, 0, 0, 0);
        child->timer = 2;
        obj->anim = 0;
        sprite_set_action((struct SpriteObj *)obj, 15, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = (void (*)(struct Actor *))obj_pose_active_idle_arrive;
    }
}

// TrailNode.flags1B
struct TrailFlagBits
{
    u8 low4 : 4;
    u8 mode : 2;
    u8 high : 2;
};

static inline void pose_set_mode_one(struct Actor *obj)
{
    obj->sprite->flags.bits.mode = 1;
}


/* Each frame: moves the object by its dx/dy offsets and height step. While its timer runs it counts
   the timer down. When the timer runs out and spawnLeft is above 0, it spawns one child (0x417E) at
   the target, gives it state obj_begin_fall_to_owner_alt and timer 2, then sets the state to
   obj_timed_bounce_or_finish. */
void obj_timed_spawn_child(struct Actor *obj)
{
    struct Actor *child;
    u16 timer;

    register s16 *dxp asm("r3") = &obj->dx;
    s16 *dyp = &obj->dy;
    u16 *dhp = (u16 *)&obj->dh;

    *dhp = *dhp + obj->dhStep;
    obj->posX = obj->baseX + *dxp;
    obj->posY = obj->baseY + *dyp;
    obj->posZ = obj->baseZ + (s16)*dhp;
    timer = obj->timer;
    if ((s16)obj->timer > 0)
    {
        obj->timer = timer - 1;
        return;
    }
    if (obj->paramA8 > 0)
    {
        obj->paramA8 = obj->paramA8 - 1;
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x417E, obj->targetX, obj->targetY, obj->targetZ,
                          ((u32)obj->sprite->mirror.byte << 25) >> 31, 1);
        child->child = obj->child;
        obj->child = child;
        ((struct ObjFlags79Bit0 *)child)->bit0 = 1;
        child->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
        child->flags77.bits.unk77_5 = obj->flags77.bits.unk77_5;
        child->state = (void (*)(struct Actor *))obj_begin_fall_to_owner_alt;
        child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        child->anim = (const u8 *)(s32)obj->anim;
        child->owner = obj->owner;
        child->param9C = obj->param9C;
        child->paramA0 = obj->paramA0;
        child->paramA4 = obj->paramA4;
        child->paramA8 = obj->paramA8;
        child->drawGroup = 0xFF;
        sprite_set_action((struct SpriteObj *)child, 0, 0, 0);
        child->timer = 2;
        child->targetX = obj->targetX;
        child->targetY = obj->targetY;
        child->targetZ = obj->targetZ;
    }
    obj->state = (void (*)(struct Actor *))obj_timed_bounce_or_finish;
}

/* One frame of the fall: adds dhStep to the height offset and places obj at its base point plus the
 * offsets. While the timer runs it counts down; when it runs out and lookup_slot finds nothing, obj
 * bounces back (X offset halved and reversed, Y and height offsets cleared), gives its child a timer of
 * 8 and floats off in obj_float_offscreen_finish with action 0. Otherwise, once it falls to the ground
 * it stops sound 0x117 and is released. */
void obj_timed_bounce_or_finish(struct Actor *obj)
{
    s16 *dx = &obj->dx;
    s16 *dy = &obj->dy;
    register s16 *dh asm("r6") = &obj->dh;

    *dh += obj->dhStep;
    obj->posX = obj->baseX + *dx;
    obj->posY = obj->baseY + *dy;
    obj->posZ = obj->baseZ + *dh;
    if ((s16)obj->timer > 0)
    {
        obj->timer = obj->timer - 1;
        if (obj->timer == 0)
        {
            if (lookup_slot(obj, 0, 0) != 0)
            {
                return;
            }
            *dx = -*dx / 2;
            *dy = 0;
            *dh = 0;
            if (obj->child != NULL)
            {
                (obj->child)->timer = 8;
            }
            obj->state = (void (*)(struct Actor *))obj_float_offscreen_finish;
            sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
            return;
        }
    }
    if ((s16)obj->dh > 0)
    {
        return;
    }
    if (obj->posZ > obj->ground)
    {
        return;
    }
    obj->posZ = obj->ground;
    sound_stop_song(0x117);
    obj_release((struct PoolObj *)obj);
}

/* One frame of the drop: slows the X/Y offsets to 253/256, adds dhStep to the height offset and
 * places obj at its base point plus the offsets. Once the height offset is no longer positive it
 * spawns a child (0x4138) beside the base point, facing like obj, that falls to obj's owner (with
 * obj's childValue, owner, params and spawn count), and obj plays action 0xF and settles in
 * obj_settle_step_land_slot69. */
void obj_drop_land_spawn_child(struct Actor *obj)
{
    struct Actor *child;
    s32 scaled;

    scaled = obj->dx * 253;
    if (scaled < 0)
    {
        scaled += 0xFF;
    }
    obj->dx = scaled >> 8;
    scaled = obj->dy * 253;
    if (scaled < 0)
    {
        scaled += 0xFF;
    }
    obj->dy = scaled >> 8;
    obj->dh = obj->dh + obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;
    if ((s16)obj->dh > 0)
    {
        return;
    }
    // the last argument but one is the pose's mirror bit (PoseMirrorBits.mirror)
    child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4138, obj->baseX / 0x100 - 0x25, obj->baseY / 0x100 - 1,
                      obj->baseZ / 0x100 + 0x26, ((u32)obj->sprite->mirror.byte << 25) >> 31, 1);
    child->child = obj->child;
    obj->child = child;
    ((struct Flags78Bits *)&child->flags78)->kind = 1;
    child->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
    child->flags77.bits.unk77_5 = obj->flags77.bits.unk77_5;
    child->state = (void (*)(struct Actor *))obj_begin_fall_to_owner;
    child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
    child->anim = (const u8 *)(s32)obj->anim;
    child->owner = obj->owner;
    obj_list_push_default((struct SpriteObj *)child);
    child->handler60 = (void (*)(struct Actor *))obj_slot_found_recoil;
    child->param9C = obj->param9C;
    child->paramA0 = obj->paramA0;
    child->paramA4 = obj->paramA4;
    child->paramA8 = obj->paramA8;
    child->drawGroup = 0xFF;
    sprite_set_action((struct SpriteObj *)child, 0, 0, 0);
    child->timer = 2;
    obj->anim = 0;
    sprite_set_action((struct SpriteObj *)obj, 0xF, 0, 0);
    pose_set_mode_one(obj);
    obj->state = (void (*)(struct Actor *))obj_settle_step_land_slot69;
}

/* One frame of the settle after obj_drop_land_spawn_child: slows the X/Y offsets to 253/256, adds
 * dhStep to the height offset and places obj at its base point plus the offsets. Once it is no longer
 * rising and has come down to its part's target height, it lands there, sets slot 0x69 to -1, plays
 * action 0 and arrives (on_arrive). */
void obj_settle_step_land_slot69(struct Actor *obj)
{
    s32 scaledX = obj->dx * 253;
    s32 scaledY;
    s32 height;

    if (scaledX < 0)
    {
        scaledX += 0xFF;
    }
    obj->dx = scaledX >> 8;
    scaledY = obj->dy * 253;
    if (scaledY < 0)
    {
        scaledY += 0xFF;
    }
    obj->dy = scaledY >> 8;
    obj->dh = obj->dh + obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    height = obj->baseZ + obj->dh;
    obj->posZ = height;
    if (obj->dh > 0)
    {
        return;
    }
    if (height > obj->part->targetH)
    {
        return;
    }
    obj->posZ = obj->part->targetH;
    set_slot_value(0x69, -1);
    sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
    on_arrive(obj);
}

/* Falling state set by obj_begin_fall_to_owner: adds dhStep to the height offset and places obj at
   its base point plus the offsets, leaving an afterimage every third frame (a copy of its sprite,
   effect 0x417E, that fx_task_tick_release frees after 10 frames). Once it is no longer rising and
   has come down to the ground height, it lands there, stops sound 0x117 and releases itself. */
void obj_fall_spawn_fx_then_finish(struct Actor *obj)
{
    s16 *dx = &obj->dx;
    s32 zero = 0;
    s16 *dy = &obj->dy;
    register s16 *dh asm("r4") = &obj->dh;
    void *ghost;
    struct FxTask *task;

    *dh += obj->dhStep;
    obj->posX = obj->baseX + *dx;
    obj->posY = obj->baseY + *dy;
    obj->posZ = obj->baseZ + *dh;
    if ((s16)obj->timer > 0)
    {
        obj->timer = obj->timer - 1;
    }
    else
    {
        obj->timer = 2;
        // Afterimage: a sprite showing the object's current frame where the object is.
        ghost = create_obj_de4(0, 0x417E, 1, -1, -1, -1, -1);
        obj_load_record(ghost, 0, -1, 0, zero);
        sprite_update_cd0(ghost);
        obj_load_record(ghost, 0, obj->sprite->frame, 0, zero);
        ((struct FxRec *)ghost)->unk0 = ((struct FxRec *)obj->sprite)->unk0;
        ((struct FxRec *)ghost)->unk2 = ((struct FxRec *)obj->sprite)->unk2;
        ((struct FxRec *)ghost)->unkE = ((struct FxRec *)obj->sprite)->unkE;
        ((struct FxBit12 *)ghost)->bit4 = 1;
        ((struct FxBits1F *)ghost)->a = ((struct FxBits1F *)obj->sprite)->a;
        ((struct FxBits1F *)ghost)->b = ((struct FxBits1F *)obj->sprite)->b;
        ((struct FxBits1F *)ghost)->c = ((struct FxBits1F *)obj->sprite)->c;
        ((struct FxBits1F *)ghost)->d = ((struct FxBits1F *)obj->sprite)->d;
        task = (struct FxTask *)task_create_list_4c(fx_task_tick_release, ghost);
        task->counter = zero;
        task->unk18 = zero;
    }
    if ((s16)obj->dh > 0)
    {
        return;
    }
    if (obj->posZ > obj->ground)
    {
        return;
    }
    obj->posZ = obj->ground;
    sound_stop_song(0x117);
    obj_release((struct PoolObj *)obj);
}

/* Knocked-away state (set by obj_slot_found_recoil): the object flies on in x and falls (gravity
   0x5E a frame), leaving an afterimage every third frame: a copy of its sprite (same screen
   position, attributes and frame, effect 0x417E) that a task frees after 10 frames. Once it has
   left the screen on the left or at the bottom, it stops sound 0x117 and releases itself. */
void obj_fall_spawn_fx_offscreen(struct Actor *obj)
{
    s32 screenX;
    s32 screenY;
    s32 screenH;
    void *ghost;
    struct FxTask *task;

    obj->posX = obj->baseX + obj->dx;
    obj->posZ = obj->baseZ + obj->dh;
    obj->dh = obj->dh - 0x5E;
    screenX = obj->posX / 0x100;
    screenY = obj->posY / 0x100;
    screenH = obj->posZ / 0x100;
    offset_three_words_camera(&screenX, &screenY, &screenH, 0);
    if ((s16)obj->timer > 0)
    {
        obj->timer = obj->timer - 1;
    }
    else
    {
        obj->timer = 2;
        // Afterimage: a sprite showing the object's current frame where the object is.
        ghost = create_obj_de4(0, 0x417E, 1, -1, -1, -1, -1);
        obj_load_record(ghost, 0, -1, 0, 0);
        sprite_update_cd0(ghost);
        obj_load_record(ghost, 0, obj->sprite->frame, 0, 0);
        ((struct FxRec *)ghost)->unk0 = ((struct FxRec *)obj->sprite)->unk0;
        ((struct FxRec *)ghost)->unk2 = ((struct FxRec *)obj->sprite)->unk2;
        ((struct FxRec *)ghost)->unkE = ((struct FxRec *)obj->sprite)->unkE;
        ((struct FxBit12 *)ghost)->bit4 = 1;
        ((struct FxBits1F *)ghost)->a = ((struct FxBits1F *)obj->sprite)->a;
        ((struct FxBits1F *)ghost)->b = ((struct FxBits1F *)obj->sprite)->b;
        ((struct FxBits1F *)ghost)->c = ((struct FxBits1F *)obj->sprite)->c;
        ((struct FxBits1F *)ghost)->d = ((struct FxBits1F *)obj->sprite)->d;
        // fx_task_tick_release frees it after 10 frames.
        task = (struct FxTask *)task_create_list_4c(fx_task_tick_release, ghost);
        task->counter = 0;
        task->unk18 = 0;
    }
    if (screenX < -0x10 || screenY > 0x110)
    {
        sound_stop_song(0x117);
        obj_release((struct PoolObj *)obj);
    }
}

// Spawns an aimed child at the actor's position, with a trail object behind it: the trail gets a
// sprite node and lives for 20 frames. The child is aimed at its owner's part target, its direction
// scaled to 0x4000 (x, y are reused for the offset to the target), then runs obj_child_trail_update.
void obj_spawn_aimed_child_pair(struct Actor *obj)
{
    s32 x = obj->posX / 0x100 - 0x14;
    s32 y = obj->posY / 0x100 + 1;
    s32 h = obj->posZ / 0x100 + 0x10;
    struct Actor *owner = obj->owner;
    struct Actor *child;
    struct Actor *trail;
    struct SpriteNode *node;
    struct ActorPart *ownerPart;
    s32 dist;

    child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4152, x, y, h, 1, 1);
    child->child = obj->child;
    obj->child = child;
    effect_spawn_at(0xCC1, x, y, h, obj);
    trail = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x417F, x, y, h, 1, 1);
    trail->child = child->child;
    child->child = trail;
    ((struct ObjFlags79Bit0 *)trail)->bit0 = 1;
    node = sprite_node_take();
    trail->node = node;
    node->callback = (void (*))(u32)trail->sprite;
    node->unk8 = (struct SpriteNode **)(u32)&trail->nodes;
    trail->fxLife = 20;
    trail->timer = 1;
    trail->paramA8 = 5;
    ownerPart = owner->part;
    x = (ownerPart->targetX - obj->posX) / 4;
    y = (ownerPart->targetY - obj->posY) / 4;
    dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(x * x + y * y);
    child->targetX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(x << 14, dist);
    child->targetY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(y << 14, dist);
    child->dx = 0x200;
    child->drawGroup = 0xFF;
    child->owner = owner;
    ((struct Flags78Bits *)&child->flags78)->kind = 2;
    child->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
    child->flags77.bits.unk77_5 = obj->flags77.bits.unk77_5;
    child->anim = (const u8 *)(s32)obj->anim;
    obj_list_push_arg((struct SpriteObj *)child, 0);
    child->state = (void (*)(struct Actor *))obj_child_trail_update;
}

/*
 * Per-frame update of a trailing object: speeds it up along its target direction and lowers its height,
 * ages the trail nodes of its child (the node list's life counts down, and the last node is linked to a new
 * one, spawned every few frames while the object is on screen to the right of the camera and the trail is
 * short), frees trail nodes once the child's effect has ended, and releases both objects when it is over.
 */
void obj_child_trail_update(struct Actor *obj)
{
    s16 *dx = &obj->dx;
    struct Actor *child;
    struct TrailNode *node;
    struct TrailNode *tail;
    struct TrailNode *head;
    s32 *left;
    s32 screenX;
    s32 screenY;
    s32 screenH;

    *dx += 4;
    obj->posX += (*dx * obj->targetX) / 0x4000;
    obj->posY += (*dx * obj->targetY) / 0x4000;
    obj->posZ = obj->posZ * 240 / 256;
    child = obj->child;
    for (node = (struct TrailNode *)child->node->unk8; node != NULL; node = node->next)
    {
        if (node->life > 0)
        {
            node->life--;
        }
        if (node->life == 4)
        {
            ((struct TrailFlagBits *)&node->flags1B)->mode = 1;
        }
        tail = node;
    }
    screenX = obj->posX / 0x100;
    screenY = obj->posY / 0x100;
    screenH = obj->posZ / 0x100;
    offset_three_words_camera(&screenX, &screenY, &screenH, 0);
    if ((s16)child->timer <= 15 && screenX > 0)
    {
        left = &child->paramA8;
        if (*left != 0)
        {
            (*left)--;
        }
        else
        {
            child->timer++;
            *left = 5;
            node = (struct TrailNode *)sprite_node_alloc(obj->posX, obj->posY, obj->posZ);
            node->life = 20;
            tail->next = node;
        }
    }
    while (child->fxLife == 0 && child->nodes != NULL)
    {
        child->timer--;
        head = (struct TrailNode *)child->nodes;
        *(struct TrailNode *)&child->nodes = *head;
        sprite_node_release((struct SpriteNode *)head);
    }
    if (child->fxLife == 0)
    {
        obj_release((struct PoolObj *)child);
        obj_release((struct PoolObj *)obj);
    }
}

/* Counts the effect task's frame counter up; after 10 frames it releases the task's object (unk8) and clears unk4. */
void fx_task_tick_release(struct FxTask *task)
{
    s32 count = task->counter + 1;

    task->counter = count;
    if ((s16)count > 9)
    {
        release_obj_131c(task->unk8);
        task->unk4 = 0;
    }
}

/* Checks the object against a slot. When the lookup finds nothing, the object bounces back: its
 * horizontal speed is reversed and halved, its vertical speed and height offset are cleared, it
 * falls with the offscreen-FX state and plays action 0. Returns what lookup_slot returned. */
u32 obj_slot_found_recoil(struct Actor *obj, u32 slot)
{
    u32 found = lookup_slot(obj, slot);

    if (found == 0)
    {
        obj->dx = -obj->dx / 2;
        obj->dy = found;
        obj->dh = found;
        obj->state = (void (*)(struct Actor *))obj_fall_spawn_fx_offscreen;
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
    }
    return found;
}

/* Start the fall that brings this object down onto its owner's target: a jump
   from its base to the owner's target height, then the spawn-effects-then-finish
   state. */
void obj_begin_fall_to_owner(struct Actor *obj)
{
    s32 *ground = &obj->ground;
    struct ActorPart *ownerPart = (obj->owner)->part;
    s32 targetH = ownerPart->targetH;
    s32 offY = -1;
    s32 offH = -8;

    *ground = targetH;
    obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh,
                                ownerPart->targetX - obj->baseX,
                                ownerPart->targetY - (obj->baseY + offY),
                                targetH - (obj->baseZ + offH), 0x4800, obj->param9C, 0x100, 0);
    obj->state = (void (*)(struct Actor *))obj_fall_spawn_fx_then_finish;
}

/* Starts the fall onto the owner's part: the part's target height becomes the object's ground
 * level, jump_velocity works out the arc from its base to the target (dx, dy, dh, damping 0x100)
 * and the object moves on to obj_timed_spawn_child. */
void obj_begin_fall_to_owner_alt(struct Actor *obj)
{
    s32 *ground = &obj->ground;
    struct ActorPart *data = (obj->owner)->part;
    s32 targetH = data->targetH;
    s32 offY = 3;
    s32 offH = -8;

    *ground = targetH;
    /* ground + 0x18 is obj->dy: the arc's Y velocity is reached through the ground pointer */
    obj->dhStep = jump_velocity(&obj->dx, (s16 *)((u8 *)ground + 0x18), &obj->dh,
                                data->targetX - obj->baseX,
                                data->targetY - (obj->baseY + offY),
                                targetH - (obj->baseZ + offH), 0x4800, obj->param9C, 0x100, 0);
    obj->state = (void (*)(struct Actor *))obj_timed_spawn_child;
}

#define POSE_ANIM_DONE 0x08 // ActorPose.flags: the current animation has finished


static inline void obj_base_effect(struct Actor *obj)
{
    effect_spawn_at(0xCAC, obj->baseX / 0x100 - 0x14, obj->baseY / 0x100 + 1, obj->baseZ / 0x100 + 0x10, obj->owner);
}


/* Idle wait of an object that has just been sent to action 15 (see move_states_obj_pose_active_spawn_child):
 * once the pose's animation has finished (POSE_ANIM_DONE), plays standing action 0 and hands the object
 * to on_arrive. */
void obj_pose_active_idle_arrive(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        on_arrive(obj);
    }
}

/* One frame of a floating object: moves X and height by their speeds (height speed drops by 0x5E
 * each frame), converts the 1/256-pixel position to screen pixels, and releases the object once it
 * has left the left edge (x < -16) or the bottom (y > 272). */
void obj_float_offscreen_finish(struct Actor *obj)
{
    s32 pos[3];
    s32 coord;

    obj->posX = obj->baseX + obj->dx;
    obj->posZ = obj->baseZ + obj->dh;
    obj->dh -= 0x5E;
    coord = obj->posX;
    if (coord < 0)
    {
        coord += 0xFF;
    }
    pos[0] = coord >> 8;
    coord = obj->posY;
    if (coord < 0)
    {
        coord += 0xFF;
    }
    pos[1] = coord >> 8;
    coord = obj->posZ;
    if (coord < 0)
    {
        coord += 0xFF;
    }
    pos[2] = coord >> 8;
    offset_three_words_camera(&pos[0], &pos[1], &pos[2], 0);
    if (pos[0] < -16 || pos[1] > 272)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* Looks for a free slot for obj. If none is found (result 0), the object recoils: its horizontal
 * speed reverses at half strength, its vertical speed and height speed stop, its child gets an
 * 8-frame timer, and it switches to obj_float_offscreen_finish. Returns the lookup result. */
u32 obj_slot_found_recoil_kids(struct Actor *obj, struct Actor *slot)
{
    u32 found = lookup_slot(obj, slot);

    if (found == 0)
    {
        obj->dx = -obj->dx / 2;
        obj->dy = found;
        obj->dh = found;
        if (obj->child != 0)
        {
            (obj->child)->timer = 8;
        }
        obj->state = (void (*)(struct Actor *))obj_float_offscreen_finish;
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
    }
    return found;
}

/* Entry step: moves the actor into obj_wait_free_then_df7c, which waits until the state is free and then runs the action-d pose. */
u32 sprite_state_chain_d(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_free_then_df7c;
    return 1;
}

/* Step: switches the object to obj_wait_free_then_dfa8, which waits for the object to be free before its next move; returns 1 (step done). */
u32 step_goto_wait_free_dfa8(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_free_then_dfa8;
    return 1;
}

/* Step handler: switch the object to obj_wait_free_then_dfd4, which waits until
 * the world is no longer busy and then runs obj_action_9_pose_mode1_then_e104.
 * Returns 1 so the step runs once. */
u32 step_goto_wait_free_dfd4(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_free_then_dfd4;
    return 1;
}

/* Step: switches the object to obj_wait_free_then_e000, which waits for the object to be free before its next move; returns 1 (step done). */
u32 step_goto_wait_free_e000(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_free_then_e000;
    return 1;
}

/* Picks one of the four wait-until-free states at random (0-3) and makes it the object's next state;
 * each of them then plays its own pose chain once the state is free. */
u32 obj_random_wait_free_pick(struct Actor *obj)
{
    void (*nextState)(struct Actor *);
    u32 choice = rand_below(4, mt19937_next());

    switch (choice)
    {
    case 0:
        nextState = obj_wait_free_then_e000;
        break;
    case 1:
        nextState = obj_wait_free_then_dfd4;
        break;
    case 2:
        nextState = obj_wait_free_then_dfa8;
        break;
    case 3:
        nextState = obj_wait_free_then_df7c;
        break;
    default:
        return 1;
    }
    obj->state = (void (*)(struct Actor *))nextState;
    return 1;
}

/* While the state is not busy (is_state_busy() is 0), moves obj on to obj_action_d_pose_mode1_then_e02c. */
void obj_wait_free_then_df7c(struct Actor *obj)
{
    if (!is_state_busy())
    {
        obj->state = (void (*)(struct Actor *))obj_action_d_pose_mode1_then_e02c;
    }
}

/* Waits while the state is busy (is_state_busy); once it is free, moves obj on to obj_action_d_pose_mode1_then_e0b4. */
void obj_wait_free_then_dfa8(struct Actor *obj)
{
    if (!is_state_busy())
    {
        obj->state = (void (*)(struct Actor *))obj_action_d_pose_mode1_then_e0b4;
    }
}

void obj_wait_free_then_dfd4(struct Actor *obj)
{
    /* Waits while the world is busy; once it is free, the object moves on to its next state. */
    if (!is_state_busy())
    {
        obj->state = (void (*)(struct Actor *))obj_action_9_pose_mode1_then_e104;
    }
}

/* Waits until no state is busy, then moves the object on to obj_action_9_pose_mode1_then_e180. */
void obj_wait_free_then_e000(struct Actor *obj)
{
    if (!is_state_busy())
    {
        obj->state = (void (*)(struct Actor *))obj_action_9_pose_mode1_then_e180;
    }
}

/* Starts action 0xD with its default image, sets the pose to hold its last frame (mode 1), and waits
 * in obj_active_part_action_e_then_d43c until the pose has finished. */
void obj_action_d_pose_mode1_then_e02c(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
    pose_set_mode_one(obj);
    obj->state = (void (*)(struct Actor *))obj_active_part_action_e_then_d43c;
}

/* Starts action 0xD with the pose in mode 1 (hold the last frame), then hands over to
 * obj_active_action_e_then_d090. */
void obj_action_d_pose_mode1_then_e0b4(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
    pose_set_mode_one(obj);
    obj->state = (void (*)(struct Actor *))obj_active_action_e_then_d090;
}

/* Plays action 9, sets the pose to mode 1, and moves on to obj_active_spawn_then_e1fc to wait for
 * the spawn step. */
void obj_action_9_pose_mode1_then_e104(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
    pose_set_mode_one(obj);
    obj->state = (void (*)(struct Actor *))obj_active_spawn_then_e1fc;
}

/* Starts action 9 with the pose in mode one, then waits in obj_active_spawn_then_e278 until the
 * pose's animation is done. */
void obj_action_9_pose_mode1_then_e180(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
    pose_set_mode_one(obj);
    obj->state = (void (*)(struct Actor *))obj_active_spawn_then_e278;
}

/* Landing step for an active part whose pose has flag 8 set: starts a jump (velocity table
 * args 0x1400, 0x4CC, 0xFD) with the object's dx/dy/dh, plays slot 0x69 and slot 0x117 with
 * value -1, switches the sprite to action 0xE in mode one, and hands over to
 * obj_drop_land_spawn_child. */
void obj_active_part_action_e_then_d43c(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, 0, 0x1400, 0x4CC, 0xFD, 0);
        set_slot_value(0x69, -1);
        sprite_set_action((struct SpriteObj *)obj, 0xE, 0, 0);
        pose_set_mode_one(obj);
        set_slot_value(0x117, -1);
        obj->state = (void (*)(struct Actor *))obj_drop_land_spawn_child;
    }
}

/* Once the pose has flag 8 set, plays action 0xE, sets the pose mode to 1, clears slot 0x117 and
 * leaves two children to spawn (spawnLeft), then hands over to move_states_obj_pose_active_spawn_child. */
void obj_active_action_e_then_d090(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xE, 0, 0);
        pose_set_mode_one(obj);
        set_slot_value(0x117, -1);
        obj->paramA8 = 2;
        obj->state = (void (*)(struct Actor *))move_states_obj_pose_active_spawn_child;
    }
}

/* Once the pose's animation has finished (pose flag 8): spawns the base effect (0xCAC) at the
 * object's base position, plays sound 0x9D, switches the sprite to action 0xA in pose mode one,
 * and hands over to obj_active_drop_to_ground_then_cf58. */
void obj_active_spawn_then_e1fc(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        obj_base_effect(obj);
        set_slot_value(0x9D, -1);
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        pose_set_mode_one(obj);
        obj->state = (void (*)(struct Actor *))obj_active_drop_to_ground_then_cf58;
    }
}

/* Once the actor's pose has flag 8 set, runs the spawn step: the base effect, sprite action 0xA, slot 0x9D
 * cleared, the pose switched to mode one, and then the state moves on to obj_active_action_b_then_e2b4. */
void obj_active_spawn_then_e278(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        obj_base_effect(obj);
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        set_slot_value(0x9D, -1);
        pose_set_mode_one(obj);
        obj->state = (void (*)(struct Actor *))obj_active_action_b_then_e2b4;
    }
}

/* Starts the actor's drop toward the ground (only when its pose has flag 8): the ground height
 * is the owner's target height, the drop is a jump with the table's gravity/velocity constants,
 * then the actor plays sprite action 0xB and waits in obj_drop_land_stop until it lands. */
void obj_active_drop_to_ground_then_cf58(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        obj->ground = obj->part->targetH;
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, 0, 0x1400, 0x4CC, 0xFD, 0);
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
        pose_set_mode_one(obj);
        obj->state = (void (*)(struct Actor *))obj_drop_land_stop;
    }
}

/* Once the actor's pose animation has finished (POSE_ANIM_DONE), plays sprite action 0xB, switches the
 * pose to mode one and moves on to obj_active_pair_action_c_then_e2f8. */
void obj_active_action_b_then_e2b4(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
        pose_set_mode_one(obj);
        obj->state = (void (*)(struct Actor *))obj_active_pair_action_c_then_e2f8;
    }
}

/* Runs when the current pose finishes: spawns the aimed child pair, plays action 0xC,
 * then hands the actor over to the idle-arrive state. */
void obj_active_pair_action_c_then_e2f8(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        obj_spawn_aimed_child_pair(obj);
        obj->anim = 0;
        sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
        pose_set_mode_one(obj);
        obj->state = (void (*)(struct Actor *))obj_pose_active_idle_arrive_b;
    }
}

/* Once the pose is done (POSE_ANIM_DONE), sets sprite action 0 back to idle and calls on_arrive.
 * Ends the state set by obj_active_pair_action_c_then_e2f8. */
void obj_pose_active_idle_arrive_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        on_arrive(obj);
    }
}
