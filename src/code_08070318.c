#include "global.h"
#include "ram_routines.h"

struct ActorPose
{
    u8 filler0[0x0C];
    u16 phase;
    u8 filler0E[0x11 - 0x0E];
    u8 unk11;
    u8 flags;
};

struct ActorPart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler1[0xEC - 0xE4];
    s16 slot;
    u8 filler2[0xF6 - 0xEE];
    s16 cursorX;
    s16 cursorY;
    u8 filler3[0x104 - 0xFA];
    s16 unk104;
    u8 filler4[0x10A - 0x106];
    u16 unk10A;
    u16 unk10C;
};

struct PoseBits
{
    u8 low : 6;
    u8 bit6 : 1;
    u8 top : 1;
};

struct PoseBits6
{
    u8 low : 6;
    u8 bit6 : 1;
    u8 high : 1;
} __attribute__((packed));

struct ModeBits
{
    u8 low : 5;
    u8 bit5 : 1;
    u8 rest : 2;
};

struct ActorWorld
{
    u8 filler0[0x58];
    u8 *partners[8];
};

extern struct ActorWorld *gWorld;
extern u32 gUnk_03000E3C;
extern u8 gUnk_03000E7C;
extern u8 gUnk_03000E7D;
extern const u8 gStepSequenceTable[];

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
    u8 filler50[0x54 - 0x50];
    void (*handler54)(struct ActorObj *);
    void (*handler58)(struct ActorObj *);
    void (*handler5C)(struct ActorObj *);
    void (*handler60)(struct ActorObj *);
    u8 filler64[0x68 - 0x64];
    void (*handler68)(struct ActorObj *);
    s32 link;
    u8 filler70[0x74 - 0x70];
    u8 byte74;
    u8 byte75;
    u8 filler76;
    u8 mode;
    u8 dir;
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    s32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler90[0x9C - 0x90];
    s32 param9C;
    s32 paramA0;
    s32 paramA4;
    s32 paramA8;
    u16 timer;
    s16 dx;
    s16 dy;
    s16 dh;
};

void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void wait_for_index(struct ActorObj *obj);
void set_slot_value(u32 id, s32 value);
void obj_list_push_default(struct ActorObj *obj);
void start_motion(struct ActorObj *obj);
void obj_random_pick_start(struct ActorObj *obj);
void obj_count_down_exit(struct ActorObj *obj);
struct ActorObj *obj_spawn(struct ActorPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void obj_index_zero_count(struct ActorObj *obj);
void obj_notify_and_show(struct ActorObj *obj);
void obj_lookup_part_move(struct ActorObj *obj);
u32 effect_from_table_obj(struct ActorObj *obj, u32 id);
u32 mt19937_next(void);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActorObj *owner);

/*
 * One frame of the jump set up by obj_launch_to_target: x and y move in a straight line from the
 * start (dx, dy) by (paramA4, paramA8) over paramA0 frames, and the height follows a parabola
 * (param9C < 0) that peaks 0x3000 above the start half way through. Once past the peak and back on
 * the ground it lands: action 0x1A, sound 0xA3, dust effect 0x2001, param9C gets back the count
 * saved in targetH, and the next state is obj_random_pick_start.
 */
void obj_move_by_path(struct ActorObj *obj)
{
    s32 fromPeak;
    s32 fromPeakSq;
    s32 peakHeight = 0x3000;

    /* timer: frames since the launch; paramA0: frames the whole jump takes */
    obj->posX = (obj->paramA4 * (s16)obj->timer / obj->paramA0) + (obj->dx << 8);
    obj->posY = (obj->paramA8 * (s16)obj->timer / obj->paramA0) + (obj->dy << 8);
    fromPeak = (s16)obj->timer - obj->paramA0 / 2;
    fromPeakSq = fromPeak * fromPeak;
    obj->posH = obj->param9C * fromPeakSq + ((obj->dh << 8) + peakHeight);
    obj->timer++;
    if ((s16)obj->timer >= obj->paramA0 / 2)
    {
        if (obj->posH <= 0)
        {
            obj->posH = 0;
            sprite_set_action(obj, 0x1A, 0, 0);
            set_slot_value(0xA3, -1);
            effect_spawn_at(0x2001, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
            obj->param9C = obj->targetH;
            obj->state = obj_random_pick_start;
        }
    }
}

/* State: at the end of each loop of the pose's animation, counts timer down. When it runs out,
 * plays action 0x1E and sound 0xAF, spawns effect 0x200A at the base position (in pixels), starts
 * table effect 0x17D2 (kept in gUnk_03000E3C), hooks obj_notify_and_show and obj_lookup_part_move
 * and goes on to obj_count_down_exit. */
void wave_obj_timer_spawn_effect(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            sprite_set_action(obj, 0x1E, 0, 0);
            set_slot_value(0xAF, -1);
            effect_spawn_at(0x200A, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
            gUnk_03000E3C = effect_from_table_obj(obj, 0x17D2);
            obj->handler58 = obj_notify_and_show;
            obj->handler60 = obj_lookup_part_move;
            obj->state = obj_count_down_exit;
        }
    }
}

/* Once the object's pose animation is done, counts down its param9C repeats. When none are left it
   plays action 0x20 and waits for its index; otherwise it plays action 0x1F and starts a move to
   (0x70, 0x68) px at its base height, to be counted again by obj_index_zero_count. */
void obj_count_down_exit(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        obj->param9C--;
        if (obj->param9C <= 0)
        {
            sprite_set_action(obj, 0x20, 0, 0);
            obj->state = wait_for_index;
        }
        else
        {
            sprite_set_action(obj, 0x1F, 0, 0);
            obj->targetX = 0x7000;
            obj->targetY = 0x6800;
            obj->targetH = obj->baseH;
            obj->motionSpeed = 0x100;
            *(u8 *)&obj->flags |= 0x20;
            obj->motionStart = 0;
            start_motion(obj);
            obj->state = obj_index_zero_count;
        }
    }
}

void obj_move_by_velocity_b(struct ActorObj *obj);
void on_arrive(struct ActorObj *obj);
void wave_obj_dispatch_by_mode(struct ActorObj *obj);
void obj_pose_action_27(struct ActorObj *obj);
/* One step of a random launch: when the pose has flag 8, plays the launch action, rolls one of six
 * kinds (weighted 10/60/5/10/5/10 percent), spawns the matching child at the actor's position, aims it
 * at a partner on a random side (sides 0-1 for kinds 0-3, 2-3 for kinds 4-5), and sets its arc from
 * the distance. The actor then goes to pose action 0x27. */
void random_launch_step(struct ActorObj *obj)
{
    struct ActorObj *launched;
    struct ActorObj *target;
    u32 kind;
    u8 side;
    s32 slot;
    u8 roll;
    s32 deltaX;
    s32 deltaY;
    s32 dist;
    s32 frames;
    s32 halfFrames;
    s32 arc;

    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0x26, 0, 0);
        set_slot_value(0x128, -1);
        roll = mt19937_next() % 100;
        if (roll < 10)
            kind = 0;
        else if (roll < 70)
            kind = 1;
        else if (roll < 75)
            kind = 2;
        else if (roll < 85)
            kind = 3;
        else if (roll < 90)
            kind = 4;
        else
            kind = 5;

        switch (kind)
        {
        case 0:
            launched = obj_spawn(obj->part, 0x4188, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100,
                              ((struct PoseBits6 *)&obj->pose->unk11)->bit6, 1);
            break;
        case 1:
            launched = obj_spawn(obj->part, 0x2089, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100,
                              ((struct PoseBits6 *)&obj->pose->unk11)->bit6, 1);
            break;
        case 2:
        case 4:
            launched = obj_spawn(obj->part, 0x40B1, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100,
                              ((struct PoseBits6 *)&obj->pose->unk11)->bit6, 1);
            break;
        case 3:
        case 5:
            launched = obj_spawn(obj->part, 0x40B2, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100,
                              ((struct PoseBits6 *)&obj->pose->unk11)->bit6, 1);
            break;
        }
        launched->byte74 = obj->byte74;
        launched->byte75 = obj->byte75;
        launched->dir = (launched->dir & 0x1F) | 0x20;

        if (kind < 4)
            side = mt19937_next() % 2;
        else
            side = mt19937_next() % 2 + 2;

        slot = 6;
        target = (struct ActorObj *)(gWorld->partners[slot | side] + 8);
        launched->targetX = target->part->targetX;
        launched->targetY = target->part->targetY;
        launched->dx = launched->baseX / 0x100;
        launched->dy = launched->baseY / 0x100;
        launched->dh = launched->baseH / 0x100;
        deltaX = launched->targetX - ((s32)launched->dx << 8);
        deltaY = launched->targetY - ((s32)launched->dy << 8);
        dist = ((s32 (*)(s32))gMathRoutines)(deltaX * deltaX + deltaY * deltaY);

        switch (side)
        {
        case 0:
            dist = dist * 2 / 3;
            deltaX = deltaX * 2 / 3;
            deltaY = deltaY * 2 / 3;
            break;
        case 1:
            dist = dist * 2 / 3;
            deltaX = deltaX * 2 / 3;
            deltaY = deltaY * 2 / 3;
            break;
        case 2:
            dist = dist / 3;
            deltaX = deltaX / 3;
            deltaY = deltaY / 3;
            break;
        default:
            dist = dist / 3;
            deltaX = deltaX / 3;
            deltaY = deltaY / 3;
            break;
        }

        frames = dist / 0x233;
        halfFrames = frames / 2;
        switch (side)
        {
        case 0:
            arc = 0x4000 / (halfFrames * halfFrames);
            launched->targetY = 0x4000;
            break;
        case 1:
            arc = 0x4000 / (halfFrames * halfFrames);
            launched->targetY = 0x4000;
            break;
        case 2:
            arc = 0x400 / (halfFrames * halfFrames);
            launched->targetY = 0x400;
            break;
        default:
            arc = 0x400 / (halfFrames * halfFrames);
            launched->targetY = 0x400;
            break;
        }
        if (arc == 1)
            arc = 2;
        launched->param9C = -arc;
        launched->paramA0 = frames;
        launched->paramA4 = deltaX;
        launched->paramA8 = deltaY;
        launched->timer = 0;
        launched->targetX = dist;
        launched->targetH = kind;
        launched->state = obj_move_by_velocity_b;
        launched->link = obj->link;
        launched->handler68 = on_arrive;
        ((struct PoseBits *)&launched->mode)->bit6 = 1;
        ((struct ModeBits *)&launched->mode)->bit5 = 0;
        obj_list_push_default(launched);
        launched->handler5C = launched->handler58 = wave_obj_dispatch_by_mode;
        obj->state = obj_pose_action_27;
    }
}
