/* Companion item hop: a thrown body's hop toward its target pose, its pose choice and its removal
 * once off screen. */

#include "global.h"
#include "struct/hero_sprite.h"
#include "struct/body_data.h"
#include "ram_routines.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/companion_hop.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"

/* HeroSprite.flags: the current animation has ended */
#define POSE_FLAG_ANIM_END 8

/* HeroBody.style bits, read through the body pointer */
struct StyleBits
{
    u8 filler0[0x77];
    u8 low : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

typedef void (*BodyFunc)(struct HeroBody *);

struct HeroBody
{
    u8 filler0[0x08];
    struct HeroSprite *sprite;
    void **parts;   // list of extra sprite parts (each node starts with its next pointer)
    s32 x;
    s32 y;
    s32 z;
    s16 unk1C;
    s16 unk1E;
    u16 unk20;
    u8 filler22[0x28 - 0x22];
    struct BodyData *data;
    struct HeroBody *partner;
    struct HeroBody *child;
    u8 *unk34;
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x4C - 0x44];
    BodyFunc state;
          BodyFunc subState;  /* the state run_sub_state calls each frame */
    u8 filler54[0x58 - 0x54];
    BodyFunc unk58;
    BodyFunc unk5C;
    BodyFunc unk60;
    u8 filler64[0x68 - 0x64];
    BodyFunc spriteCallback;
    u32 unk6C;
    u8 filler70[0x74 - 0x70];
    u8 unk74;
    u8 filler75;
    u8 unk76;
    u8 style;
    u8 unk78;
    u8 flags;           /* BODY_FLAG_* */
    u16 progressStep;   /* added to progress each frame (scaled by unk7C / 0x100) */
    u16 unk7C;
    u16 progress;       /* state_stack_advance_progress: 0 up to 0x4000 */
    u8 filler80[0x84 - 0x80];
    s32 startX;
    s32 startY;
    s32 unk8C;
    u8 filler90[0x94 - 0x90];
    u32 unk94;
    u32 unk98;
    s32 unk9C;
    s32 unkA0;
    s32 unkA4;
    s32 unkA8;
    u16 counter;
    s16 unkAE;
    s16 unkB0;
    u16 unkB2;
};

/* When the body's sprite has flag 8, plays its launch action and effect at the target, spawns its child
   item (kind 0x40D7 for the special item, where unk9C < 0; otherwise one picked by unk9C's low bits),
   copies the body's settings into the child, and starts the child's hop to the pose. */
void spawn_child_pose(struct HeroBody *body)
{
    struct HeroBody *child;
    s32 spawnX;
    s32 spawnY;
    s32 spawnZ;

    if (body->sprite->flags & 8)
    {
        if ((body->unk98 & 2) == 0)
            sprite_set_action((struct SpriteObj *)body, 6, 0, 0);
        else
            sprite_set_action((struct SpriteObj *)body, 8, 0, 0);
        body->state = update_pose_if_shown_b;
        if (body->unk9C < 0)
            effect_spawn_at(0xF69, body->targetX / 0x100, body->targetY / 0x100,
                            body->targetZ / 0x100, (struct ActorObj *)body);
        else
            effect_spawn_at(0xF75, body->targetX / 0x100, body->targetY / 0x100,
                            body->targetZ / 0x100, (struct ActorObj *)body);
        spawnX = body->targetX / 0x100 - 0x12;
        spawnY = body->targetY / 0x100 + 1;
        spawnZ = body->targetZ / 0x100 + 0x1D;
        if (body->unk9C < 0)
            child = (struct HeroBody *)obj_spawn((struct PoolObj *)body->data, 0x40D7, spawnX, spawnY, spawnZ, 1, 1);
        else
            child = (struct HeroBody *)obj_spawn((struct PoolObj *)body->data, (body->unk9C & 0x7F) + 0x4188, spawnX, spawnY, spawnZ, 1, 1);
        body->child = child;
        child->partner = body->partner;
        child->spriteCallback = (BodyFunc)on_arrive;
        child->unk6C = body->unk6C;
        obj_list_push_default((struct SpriteObj *)child);
        child->unk74 = 0xFF;
        ((struct StyleBits *)child)->bit6 = ((struct StyleBits *)body)->bit6;
        ((struct StyleBits *)child)->bit5 = ((struct StyleBits *)body)->bit5;
        child->unk9C = body->unk9C;
        child->unkA0 = body->unkA0;
        child->unkA4 = body->unkA4;
        child->unkA8 = body->unkA8;
        child->unk98 = body->unk98;
        if (body->unk9C < 0)
        {
            child->unk60 = (BodyFunc)try_lookup_slot;
            child->unk78 = (child->unk78 & 0x1F) | 0x20;
            set_slot_value(0x85, -1);
        }
        else
        {
            child->unk58 = (BodyFunc)finish_and_remove;
            child->unk5C = (BodyFunc)finish_and_remove;
            child->unk60 = (BodyFunc)try_lookup_slot;
            child->unk78 = (child->unk78 & 0x1F) | 0x20;
            set_slot_value(0x85, -1);
        }
        child_jump_to_pose(child);
    }
}

/* Starts a child item's hop toward its target pose. The launch point lies on the line from the target
   toward the partner, pushed out by the variant's arc bias; the peak height depends on the variant
   (unk98 & 3), and jump_velocity works out the launch velocity. apply_velocity_step flies it from there. */
void child_jump_to_pose(struct HeroBody *body)
{
    struct HeroBody *partner = body->partner;
    struct BodyData *partnerData = partner->data;
    s32 dx = (partnerData->targetX - body->targetX) / 4;
    s32 dy = (partnerData->targetY - body->targetY) / 4;
    s32 dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dx * dx + dy * dy);
    s32 arcBias;
    s32 peakZ;
    s32 riseHeight;
    s32 gravity;

    if ((body->unk98 & 4) == 0)
    {
        switch ((s32)body->unk98 & 3)
        {
        case 0:
            arcBias = -0x20;
            break;
        case 1:
            arcBias = -0x20;
            break;
        case 2:
            arcBias = 0;
            break;
        case 3:
            arcBias = 0;
            break;
        }
    }
    else
    {
        switch ((s32)body->unk98 & 3)
        {
        case 0:
            arcBias = 0x28;
            break;
        case 1:
            arcBias = 0x28;
            break;
        case 2:
            arcBias = 0x10;
            break;
        case 3:
            arcBias = 0x10;
            break;
        }
    }
    body->startX = body->targetX + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * ((arcBias << 6) + dist), dist) * 4;
    body->startY = body->targetY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy * ((arcBias << 6) + dist), dist) * 4;
    body->unk8C = partner->data->targetZ + 0x400;
    switch ((s32)body->unk98 & 3)
    {
    case 0:
        peakZ = 0x38;
        break;
    case 1:
        peakZ = 0x38;
        break;
    case 2:
        peakZ = 0x28;
        break;
    case 3:
        peakZ = 0x28;
        break;
    }
    riseHeight = (peakZ << 8) - body->targetZ;
    if (riseHeight <= 0)
        riseHeight = 1;
    switch ((s32)body->unk98 & 3)
    {
    case 0:
        gravity = 0x500;
        break;
    case 1:
        gravity = 0x500;
        break;
    case 2:
        gravity = 0x400;
        break;
    case 3:
        gravity = 0x400;
        break;
    }
    body->unk94 = jump_velocity(&body->unkAE, &body->unkB0, (s16 *)&body->unkB2, body->startX - body->targetX,
                                body->startY - body->targetY, body->unk8C - body->targetZ, riseHeight, gravity, 0x100, 0);
    body->state = apply_velocity_step;
}

/* One frame of a spawned item's hop: adds gravity (unk94) to the z speed (unkB2), moves by the
   x/y/z speed (unkAE/unkB0/unkB2) and spins the sprite for the special kind (unk9C < 0). Landing on
   the ground height (unk8C) plays sound 0x6A; the first landing (bit 2 of unk98) restarts the jump
   from the start position, the second releases the item. */
void apply_velocity_step(struct HeroBody *body)
{
    body->unkB2 += body->unk94;
    body->x += body->unkAE;
    body->y += body->unkB0;
    body->z += (s16)body->unkB2;
    if (body->unk9C < 0)
        body->sprite->rotation += 0xA00;
    if (body->unk8C >= body->z)
    {
        /* the sprite's kind: unk16, plus the low 4 bits of unk1E as bits 12-15, plus 0x1000 */
        u32 spriteKind = body->sprite->unk16 | ((((u32)body->sprite->unk1E << 28) >> 16) + 0x1000);

        if (spriteKind == 0x40D7)
            set_slot_value(0x6A, -1);
        else
            set_slot_value(0x6A, -1);
        if (!(body->unk98 & 4))
        {
            body->unk98 |= 4;
            body->x = body->startX;
            body->y = body->startY;
            body->z = body->unk8C;
            body->state = child_jump_to_pose;
        }
        else
            obj_release((struct PoolObj *)body);
    }
}

/* Looks up the body's slot. When there is none, the body is dropped: it moves off screen and
   removes itself (state move_and_remove_offscreen), its unkAE is halved, its unkB0 and unkB2 are
   cleared, and it leaves the object list. Returns 0 in either case. */
u32 try_lookup_slot(struct HeroBody *body, u32 arg)
{
    u32 found = lookup_slot((struct Actor *)body, (struct Actor *)arg);

    if (found == 0)
    {
        body->state = move_and_remove_offscreen;
        body->unkAE = body->unkAE / 2;
        body->unkB0 = found;
        body->unkB2 = found;
        obj_list_remove((struct SpriteObj *)body);
    }
    return 0;
}

/* Last step of a hero body that has reached its target: gives the player back the item it carries
 * (the low 7 bits of unk9C), plays the effect at the target, sets slot 0x152 and releases the body. */
u32 finish_and_remove(struct HeroBody *body)
{
    change_item_count(body->unk9C & 0x7F, 1);
    effect_spawn_at(0xF93, body->targetX / 0x100, body->targetY / 0x100,
                    body->targetZ / 0x100, (struct ActorObj *)body);
    set_slot_value(0x152, -1);
    obj_release((struct PoolObj *)body);
    return 0;
}

/* Once the sprite's current animation has ended, the body has arrived: calls on_arrive. */
void update_pose_if_shown_b(struct HeroBody *body)
{
    if (body->sprite->flags & POSE_FLAG_ANIM_END)
        on_arrive((struct Actor *)body);
}

/* Sets the body to play its arrival animation (anim2_then_play_flag1) and its arrival handler (on_arrive).
   Its unk98 is 7 unless the partner has no pose offset (-1), in which case it is 6. Always returns 1. */
u32 set_pose_mode_6_or_7(struct HeroBody *body)
{
    body->state = anim2_then_play_flag1;
    body->spriteCallback = (BodyFunc)on_arrive;
    if (body->partner->data->pose == -1)
        body->unk98 = 6;
    else
        body->unk98 = 7;
    return 1;
}

/* Sets the body to play its arrival animation (anim2_then_play_flag1). Its unk98 is 1 unless the
   partner has no pose offset (-1), in which case it is 0. Always returns 1. */
u32 set_pose_mode_0_or_1(struct HeroBody *body)
{
    u32 mode;

    body->state = anim2_then_play_flag1;
    body->spriteCallback = (BodyFunc)on_arrive;
    mode = 1;
    if (body->partner->data->pose == -1)
        body->unk98 = 0;
    else
        body->unk98 = mode;
    return mode;
}

/* Moves a thrown body by its x and z speeds (z loses 0x5E a frame) and releases it once it is
 * below the bottom edge (screen y > 0x110) or left of the screen (screen x < -0x10). */
void move_and_remove_offscreen(struct HeroBody *body)
{
    s32 screen[3];

    body->x = body->targetX + body->unkAE;
    body->z = body->targetZ + (s16)body->unkB2;
    body->unkB2 -= 0x5E;
    screen[0] = body->x / 0x100;
    screen[1] = body->y / 0x100;
    screen[2] = body->z / 0x100;
    offset_three_words_camera((u32)(&screen[0]), (u32)(&screen[1]), (u32)(&screen[2]), 0);
    if (screen[1] > 0x110)
        obj_release((struct PoolObj *)body);
    else if (screen[0] < -0x10)
        obj_release((struct PoolObj *)body);
}

/* Plays sprite action 2 on body, then moves body on to play_anim_by_flag1. */
void anim2_then_play_flag1(struct HeroBody *body)
{
    sprite_set_action((struct SpriteObj *)body, 2, 0, 0);
    body->state = play_anim_by_flag1;
}

/* Waits for the body's sprite flag 8 (set when its animation ends), then starts action 3, or 4 when
   unk98 bit 0 is set, plays sound 0x88 and hands over to play_anim_by_flag2. */
void play_anim_by_flag1(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        if (!(body->unk98 & 1))
            sprite_set_action((struct SpriteObj *)body, 3, 0, 0);
        else
            sprite_set_action((struct SpriteObj *)body, 4, 0, 0);
        set_slot_value(0x88, -1);
        body->state = play_anim_by_flag2;
    }
}

/* Once the body's sprite has reached the end of its animation (flags bit 3), plays action 5, or action 7
 * when unk98 bit 1 is set, then hands over to spawn_child_pose. */
void play_anim_by_flag2(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        if (!(body->unk98 & 2))
            sprite_set_action((struct SpriteObj *)body, 5, 0, 0);
        else
            sprite_set_action((struct SpriteObj *)body, 7, 0, 0);
        body->state = spawn_child_pose;
    }
}
