#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite_mode_bits.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "actor/actor_motion.h"
#include "actor/companion_jump_land.h"
#include "actor/ellipse_group.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "battle/partner_contact.h"
#include "struct/actor.h"

/* Sprite.flags: the current animation has finished */
#define SPRITE_FLAG_ANIM_DONE 0x08

struct FlagBit1
{
    u8 lo : 1;
    u8 bit1 : 1;
    u8 hi : 6;
};

struct MemberData
{
    u8 filler0[0x1C];
    u8 flags;
};

struct ChainMember
{
    struct ChainMember *next;
    u8 filler4[0x10 - 0x4];
    u8 *anim;
    u8 fillerR14[0xF0 - 0x14];
    struct MemberData *mdata;
};

extern void wait_for_index(void);
extern void on_arrive(void);
struct Actor;
u8 step_motion(struct Actor *obj);
extern void obj_stop(struct Actor *body);
extern void motion_timed(struct Actor *body, s32 frames, s32 zero);
u32 lookup_slot();
s32 query_contact();
struct Actor;
void place_targets(struct Actor *obj, s32 toX, s32 toY, s32 toH, s32 speed);
void set_motion_offsets(struct Actor *obj, u32 value);
extern void move_step(s16 *x, s16 *y, s16 *z, s32 dx, s32 dy, s32 dz, s32 speed);
u32 state_stack_advance_progress(struct Actor *obj);
extern s32 candidates_advance_progress(struct Actor *body);
extern void set_motion_start(struct Actor *body, u32 speed);

/* Actor.flags: step_motion has reached the end of its motion */
#define BODY_FLAG_MOTION_DONE 0x20

/* Ellipse radii in 1/256 pixel units, and the table index of each orbit slot. */
#define ELLIPSE_RADIUS_X 0xA0
#define ELLIPSE_RADIUS_Y 0x8C
#define ELLIPSE_SLOT_A 216
#define ELLIPSE_SLOT_B 40
/* Offset of an ellipse point from the centre, scaled by the table's 0x4000 unit. */
#define ELLIPSE_OFFSET_X(slot) (((gCosineTable[slot] / 0x40) * ELLIPSE_RADIUS_X) / 0x100)
#define ELLIPSE_OFFSET_Y(slot) ((((gSineTable[slot] / 0x40) * ELLIPSE_RADIUS_X) / 0x100) * ELLIPSE_RADIUS_Y / 0x100)
extern s8 gScriptA[];

/* Once the sprite's flag 8 is set, stops the slot-0x116 effect, plays action 4 and clears the sprite's mode.
   If the part has a timed effect (unkF6), it starts a 0x4000 / 60 step rate and clears the flag bit 5.
   Then it clears the counter and hands over to advance_and_fx_when_ready. */
void anim4_with_effect_rate(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        set_slot_value(0x116, -1);
        sprite_set_action((struct SpriteObj *)body, 4, 0, 0);
        body->sprite->flags.bits.mode = 0;
        if (body->part->hp != 0)
        {
            body->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x3C);
            body->progress = 0;
            ((struct FlagBit5 *)&body->flags)->bit5 = 0;
        }
        body->paramA8 = 0;
        body->state = advance_and_fx_when_ready;
    }
}

/* State after anim4_with_effect_rate: steps the body's motion (state_stack_advance_progress) and
 * every 13 frames (unkA8 counts them) spawns effect 0x2622 at its position plus its
 * (landX, landY, landZ) pixel offset. Once the motion is done (flags bit 5) it plays sound 0x85,
 * starts action 5 in sprite mode 1 and goes on to spawn_effect_child. */
void advance_and_fx_when_ready(struct Actor *body)
{
    state_stack_advance_progress(body);
    body->paramA8 += 1;
    if (body->paramA8 > 12)
    {
        body->paramA8 = 0;
        effect_spawn_at(0x2622, body->posX / 0x100 + body->targetX, body->posY / 0x100 + body->targetY,
                        body->posZ / 0x100 + body->targetZ, body);
    }
    if ((body->flags & 0x20) != 0)
    {
        s32 bits;
        s32 flags;
        struct Sprite *sprite;

        set_slot_value(0x85, -1);
        sprite_set_action((struct SpriteObj *)body, 5, 0, 0);
        /* sprite mode (flags bits 1-2) = 1 */
        sprite = body->sprite;
        flags = sprite->flags.byte;
        bits = ~6;
        bits &= flags;
        bits |= 2;
        sprite->flags.byte = bits;
        body->state = (void *)spawn_effect_child;
    }
}

/* State: once the animation ends, fires the shot: effect 0x263A at the body's position plus its
 * (landX, landY, landZ) pixel offset, and a linked object 0x4040 moved to the same point, with
 * flags78 bits 5-7 = 2, that runs setup_group_motion (it flies to the partner). The body then plays
 * action 6 in sprite mode 1 and waits in anim7_when_shown. */
void spawn_effect_child(struct Actor *body)
{
    if ((body->sprite->flags.byte & 8) != 0)
    {
        struct Actor *shot;
        s32 bits;
        s32 flags;
        struct Sprite *sprite;

        effect_spawn_at(0x263A, body->posX / 0x100 + body->targetX, body->posY / 0x100 + body->targetY,
                        body->posZ / 0x100 + body->targetZ, body);
        shot = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x4040, (struct PoolObj *)0);
        shot->posX += body->targetX << 8;
        shot->posY += body->targetY << 8;
        shot->posZ += body->targetZ << 8;
        shot->flags78 = (shot->flags78 & 0x1F) | 0x40;
        shot->state = (void *)setup_group_motion;
        sprite_set_action((struct SpriteObj *)body, 6, 0, 0);
        /* sprite mode (flags bits 1-2) = 1 */
        sprite = body->sprite;
        flags = sprite->flags.byte;
        bits = -7;
        bits &= flags;
        bits |= 2;
        sprite->flags.byte = bits;
        body->state = (void *)anim7_when_shown;
    }
}

/* Sets a body up as a member of a moving group: its removal and detach callbacks, then, when the
   member has targets, places them on the partner's position and starts the group's motion. */
void setup_group_motion(struct Actor *body)
{
    struct Actor *partner = body->owner;

    obj_list_push_default((struct SpriteObj *)body);
    body->handler58 = (void *)link_partner_effect_remove;
    body->handler60 = (void *)slot_effect_then_detach;
    if (body->part->hp != 0)
    {
        s32 height = body->param9C;

        place_targets(body, partner->baseX / 0x100, partner->baseY / 0x100, height, -1);
        body->arcHeight = body->paramA4;
        set_motion_offsets(body, body->paramA0 << 8);
    }
    body->state = (void *)step_then_remove_if_flagged;
}

/* Last leg of the shot (after group_targets_then_step): steps its motion toward the partner, and once
 * it arrives (flags bit 5) plays sound 0xAD, makes the data's member resolve the hit on the partner
 * (contact code 0x13 if the member's pose is set, else 0x12), sets the partner's unkB8 to 0x193,
 * spawns effect 0x2659 at the partner, hides its own sprite and waits in remove_when_group_idle. */
void step_and_detach_child(struct Actor *body)
{
    struct Actor *partner = body->owner;

    step_motion(body);
    if ((body->flags & 0x20) != 0)
    {
        struct Actor *member = body->part->body.owner;
        s32 minusOne = -1;

        set_slot_value(0xAD, minusOne);
        resolve_contact_action((struct PartnerObj *)member, (struct PartnerObj *)partner, 0, 0, (member->part->slot != minusOne) ? 0x13 : 0x12);
        partner->jumpInit = 0x193;
        effect_spawn_at(0x2659, partner->posX / 0x100, partner->posY / 0x100, partner->posZ / 0x100, partner);
        obj_detach_active(body->sprite);
        body->state = (void *)remove_when_group_idle;
    }
}

/* Releases the body once its data group has gone idle (group state 0). */
void remove_when_group_idle(struct Actor *body)
{
    if (((struct Sprite *)body->part->body.sprite)->anim == 0)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* Steps the body's motion one frame. Once the motion is done (BODY_FLAG_MOTION_DONE), the body is released. */
void step_then_remove_if_flagged(struct Actor *body)
{
    step_motion(body);
    if ((body->flags & BODY_FLAG_MOTION_DONE) != 0)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* Looks up body's slot against other. When the slot is 0 the body is done with its slot: it plays
   effect 0x2661 at its position (in whole pixels), leaves the object list and moves on to
   group_targets_then_step. Returns the slot. */
s32 slot_effect_then_detach(struct Actor *body, struct Actor *other)
{
    s32 slot = lookup_slot(body, other);

    if (slot == 0)
    {
        effect_spawn_at(0x2661, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
        obj_list_remove((struct SpriteObj *)body);
        body->owner = (struct Actor *)((u8 *)body->part + 8);
        body->state = (void *)group_targets_then_step;
    }
    return slot;
}

/* Links the body to its partner, spawns effect 0x2651 at the body's position (in whole pixels),
   then releases the body. Returns the partner link's result. */
s32 link_partner_effect_remove(struct Actor *body, struct PartnerObj *partner, u32 mode)
{
    s32 result = partner_link_update((struct PartnerObj *)body, partner, mode);
    effect_spawn_at(0x2651, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
    obj_release((struct PoolObj *)body);
    return result;
}

/* Once the body's sprite has finished its animation, starts action 7 (the
 * follow-on animation), switches the sprite back to mode 0 and returns the
 * body to state 0. */
void anim7_when_shown(struct Actor *body)
{
    if (body->sprite->flags.byte & SPRITE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)body, 7, 0, 0);
        body->sprite->flags.bits.mode = 0;
        body->state = 0;
    }
}

/* Hands the body over to anim_by_sprite_key: clears its counter (unk50), sets unk7C to 0x100 and
   returns 1 for the caller. */
s32 enter_anim_by_sprite_key(struct Actor *body)
{
    body->savedState = 0;
    body->state = (void *)anim_by_sprite_key;
    body->motionSpeed = 0x100;
    return 1;
}

/* If the body's data flag unkF6 is set, places the body's targets at the partner's target point
   (16 px up, then sets the motion offsets). Then the body goes on to step_and_detach_child. */
void group_targets_then_step(struct Actor *body)
{
    struct Actor *partner = body->owner;

    if (body->part->hp != 0)
    {
        u16 offset;

        place_targets(body, partner->baseX / 0x100, partner->baseY / 0x100, 0x10, -1);
        offset = 0x10;
        body->arcHeight = offset;
        set_motion_offsets(body, 0x600);
    }
    body->state = (void *)step_and_detach_child;
}

static inline struct Actor *sway_group(struct Actor *body)
{
    return (struct Actor *)((u8 *)body->part + 8);
}
