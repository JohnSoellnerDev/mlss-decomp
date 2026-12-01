#include "global.h"
#include "ram_routines.h"

struct ActorPose
{
    u8 filler0[0x11];
    u8 unk11;
    u8 flags;
};

struct ActorPart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler0E4[0xEC - 0xE4];
    s16 slot;
};

struct ActorObj
{
    u8 filler0[0x08];
    struct ActorPose *pose;
    u8 filler0C[0x10 - 0x0C];
    s32 posX;
    s32 posY;
    s32 posH;
    u8 filler1C[0x28 - 0x1C];
    struct ActorPart *part;
    struct ActorObj *owner;
    struct ActorObj *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct ActorObj *);
    u8 filler50[0x58 - 0x50];
    void (*handler58)(struct ActorObj *);
    void (*handler5C)(struct ActorObj *);
    void (*handler60)(struct ActorObj *);
    u8 filler64[0x68 - 0x64];
    void (*handler68)(struct ActorObj *);
    u32 unk6C;
    u8 filler70[0x74 - 0x70];
    u8 tag;
    u8 counter;
    u8 filler76[0x77 - 0x76];
    u8 flags77;
    u8 flags78;
    u8 flags79;
    s16 motionStart;
    s16 motionSpeed;
    s32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler90[0x9C - 0x90];
    /* jump arc (obj_jump_setup / obj_jump_arc_fly): targetH = apex height in px */
    s32 param9C; /* arc: -curvature, height = (t - paramA0 / 2)^2 * param9C + apex */
    s32 paramA0; /* arc: duration in frames */
    s32 paramA4; /* arc: x distance to travel (1/256 px) */
    s32 paramA8; /* arc: y distance to travel (1/256 px) */
    u16 timer;
    s16 dx; /* arc: start x in px */
    s16 dy; /* arc: start y in px */
    s16 dh; /* arc: base height in px */
};

struct PoseModeBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

void obj_release(struct ActorObj *obj);
void jump_obj_fall_step(struct ActorObj *obj);
void obj_jump_setup(struct ActorObj *obj);
void sprite_set_action(struct ActorObj *obj, u32 action, u32 arg, u32 extra);
u32 partner_link_update(struct ActorObj *obj, struct ActorObj *partner, u32 mode);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct ActorObj *owner);
void obj_jump_arc_fly(struct ActorObj *obj);
void jump_obj_pose_active_idle(struct ActorObj *obj);

/*
 * One frame of a jump arc. If the child was hit it drops away and the jump falls
 * (jump_obj_fall_step). Otherwise obj and its child move along the arc from the start point
 * to the target. At the apex the pose changes; past it, once obj is near its owner's part, the
 * child is released, obj lands on the part and goes back to obj_jump_setup.
 */
void obj_jump_arc_land(struct ActorObj *obj)
{
    struct ActorObj *child;
    s32 arcX;

    child = obj->child;
    if (child->param9C != 0)
    {
        obj->param9C = 0x300;
        obj->paramA0 = 0x66;
        obj->state = jump_obj_fall_step;
        obj_release(child);
    }
    else
    {
        arcX = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + (obj->dx << 8);
        obj->posX = arcX;
        obj->posY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + (obj->dy << 8);
        obj->posH = ((s16)obj->timer - obj->paramA0 / 2) * ((s16)obj->timer - obj->paramA0 / 2) * obj->param9C
            + (obj->targetH << 8) + (obj->dh << 8);
        child->posX = arcX;
        child->posY = obj->posY;
        child->posH = obj->posH;
        obj->timer++;
        if ((s16)obj->timer == obj->paramA0 / 2)
        {
            register u32 variant asm("r2");

            if (obj->targetY == 1)
                variant = 0x2000;
            else
                variant = 0x204D;
            sprite_set_action(obj, 6, variant, 0);
            ((struct PoseModeBits *)&obj->pose->flags)->mode = 1;
        }
        if ((s16)obj->timer > obj->paramA0 / 2 && obj->posH < obj->owner->part->targetH + 0x1800)
        {
            register u32 variant asm("r2");

            obj_release(obj->child);
            obj->timer = 10;
            obj->posY = obj->owner->part->targetY;
            obj->posX = obj->owner->part->targetX;
            if (obj->targetY == 1)
                variant = 0x2000;
            else
                variant = 0x204D;
            sprite_set_action(obj, 7, variant, 0);
            ((struct PoseModeBits *)&obj->pose->flags)->mode = 1;
            obj->state = obj_jump_setup;
        }
    }
}

/* Waits out obj->timer, then starts a jump from the object's base position to its part's target:
 * links to its owner, takes the jump pose (action 5), and sets up the parabola obj_jump_arc_fly
 * follows: apex 0x40 px high, 4 px of ground covered per frame, curvature chosen so the arc peaks
 * halfway (never 1, which is bumped to 2). */
void obj_jump_setup(struct ActorObj *obj)
{
    s32 timer = obj->timer;
    s32 targetX;
    s32 targetY;
    s32 spanX;
    s32 spanY;
    s32 dist;
    s32 duration;
    s32 half;
    s32 curve;
    s32 apex;
    s32 sign;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        partner_link_update(obj, obj->owner, 0xFF);
        if (obj->targetY == 1)
        {
            sprite_set_action(obj, 5, 0x2000, 0);
        }
        else
        {
            sprite_set_action(obj, 5, 0x204D, 0);
        }
        apex = 0x40;
        obj->targetH = apex;
        targetX = obj->part->targetX;
        targetY = obj->part->targetY;
        obj->dx = obj->baseX / 0x100;
        obj->dy = obj->baseY / 0x100;
        spanX = targetX - (obj->dx << 8);
        spanY = targetY - (obj->dy << 8);
        dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(spanX * spanX + spanY * spanY);
        if (dist < 0)
        {
            dist += 0x3FF;
        }
        /* 1/256 px -> frames at 4 px per frame */
        duration = dist >> 10;
        sign = (u32)dist >> 31;
        half = (duration + sign) >> 1;
        curve = (apex << 8) / (half * half);
        if (curve == 1)
        {
            curve = 2;
        }
        obj->param9C = -curve;
        obj->paramA0 = duration;
        obj->paramA4 = spanX;
        obj->paramA8 = spanY;
        obj->timer = 0;
        obj->state = obj_jump_arc_fly;
    }
}

/* One frame of the jump set up by obj_jump_setup: moves obj (and its child with it) along a
 * parabola over paramA0 frames; at the apex it takes the falling pose (action 6), and when the
 * time is up it lands with action 8 and effect 0x1D82 (targetY == 1) or action 0xA and effect
 * 0x1D90 at its part's target, then waits in jump_obj_pose_active_idle. */
void obj_jump_arc_fly(struct ActorObj *obj)
{
    struct ActorObj *child;
    struct ActorPart *part;

    obj->posX = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + (obj->dx << 8);
    obj->posY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + (obj->dy << 8);
    obj->posH = ((s16)obj->timer - obj->paramA0 / 2) * ((s16)obj->timer - obj->paramA0 / 2) * obj->param9C
        + (obj->targetH << 8) + (obj->dh << 8);
    obj->timer++;
    child = obj->child;
    child->posX = obj->posX;
    child->posY = obj->posY;
    child->posH = obj->posH;
    if ((s16)obj->timer == obj->paramA0 / 2)
    {
        register u32 animId asm("r2");

        if (obj->targetY == 1)
            animId = 0x2000;
        else
            animId = 0x204D;
        sprite_set_action(obj, 6, animId, 0);
        ((struct PoseModeBits *)&obj->pose->flags)->mode = 1;
    }
    if ((s16)obj->timer > obj->paramA0)
    {
        if (obj->targetY == 1)
        {
            sprite_set_action(obj, 8, 0x4071, 0);
            part = obj->part;
            effect_spawn_at(0x1D82, part->targetX / 256, part->targetY / 256, part->targetH / 256, obj);
        }
        else
        {
            sprite_set_action(obj, 0xA, 0x4071, 0);
            part = obj->part;
            effect_spawn_at(0x1D90, part->targetX / 256, part->targetY / 256, part->targetH / 256, obj);
        }
        obj->state = jump_obj_pose_active_idle;
    }
}
