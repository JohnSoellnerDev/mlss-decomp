#include "global.h"
#include "ram_routines.h"

#define EFFECT_MOTION_TRAIL 0x297A /* effect_spawn_at type left behind every 10 frames of a motion */
#define SPRITE_MODE_ANIM_DONE 0x08 /* Sprite.mode: the current animation has finished */

struct Obj;

struct Sprite
{
    u8 filler0[0x0C];
    u16 unkC;
    u8 filler0E[0x03];
    u8 flags11;
    u8 mode;
    u8 filler13[0x0D];
    u8 unk20;
};

struct Scene
{
    u8 filler0[0x34];
    struct Owner *entry;
    struct Obj *main;
    u8 filler3C[0x40 - 0x3C];
    s32 unk40;
    u8 filler44[0x54 - 0x44];
    void (*cb54)(struct Obj *);
    u8 filler58[0x04];
    void (*cb5C)(struct Obj *);
    u8 filler60[0x1E];
    u8 unk7E;
    u8 unk7F;
    u8 filler80[0x24];
    s32 copyA4;
    s32 copyA8;
    s32 copyAC;
    u8 filler[0x28];
    s32 x;
    s32 y;
    s32 z;
    u8 fillerE4[0x08];
    u16 slot;
    u8 fillerEE[0x08];
    s16 unkF6;
    u8 fillerF8[0x1B];
    u8 mode;
};

struct WorldEntry
{
    u8 filler0[0x54];
    void (*cb54)(struct Obj *);
    u8 filler58[0x25];
    u8 level7D;
};

struct Owner
{
    u8 filler0[0x28];
    struct Scene *target;
    u8 filler2C[0x49];
    u8 level;
    u8 filler76[0x32];
    u32 unkA8;
};

struct KindBits
{
    u8 low : 5;
    u8 kind : 3;
};

struct SpriteBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
};

struct SpriteNode
{
    u8 filler0[0x04];
    struct Sprite *sprite;
    struct SpreadPos *pos;
};

struct World
{
    u8 filler0[0x05];
    u8 unk5;
    u8 filler6[0x06];
    u8 flags;
    u8 filler0D[0x0F];
    u8 *unk1C;
    u8 filler20[0x38];
    struct Scene *scene;
    u8 filler5C[0x04];
    u8 *linkA;
    u8 *linkB;
    u8 filler68[0x18];
    u32 entries[0x20];
};

struct Obj
{
    u8 filler0[0x04];
    void *nodeTake4;
    struct Sprite *sprite;
    u8 filler0C[0x04];
    s32 dispX;
    s32 dispY;
    s32 dispZ;
    s16 pixX;
    s16 pixY;
    s16 pixZ;
    u8 filler22[0x06];
    struct Scene *scene;
    struct Owner *owner;
    struct Obj *chain;
    u8 filler34[0x04];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler44[0x08];
    void (*callback)(struct Obj *);
    void (*cb50)(struct Obj *);
    void (*cb54)(struct Obj *);
    void (*cb58)(struct Obj *);
    void (*cb5C)(struct Obj *);
    void (*cb60)(struct Obj *);
    u8 filler64[0x11];
    u8 level;
    u8 filler76[0x02];
    u8 kind;
    u8 filler79[0x03];
    s16 stepY;
    u8 filler7E[0x06];
    s32 keyX;
    s32 keyY;
    s32 keyZ;
    u8 filler90[0x02];
    u16 speedZ; /* vertical speed of a flight, 1/0x100 px a frame (read as s16) */
    u8 filler94[0x04];
    s32 unk98;
    s32 unk9C;
    s32 unkA0;
    s32 unkA4;
    u32 phase;
    s16 timer;
    s16 slot;  /* also a flight's whole-pixel dx */
    s16 flightDy;     /* a flight's whole-pixel dy */
    s16 flightFrames; /* how many frames a flight takes */
    u8 fillerB4[0x04];
    u16 timerLong;
};

struct ChainNode
{
    struct ChainNode *next;
    s32 x;
    s32 y;
    s32 z;
};

struct SpreadPos
{
    struct ChainNode *head;
    s32 x;
    s32 y;
    s32 z;
    s16 px;
    s16 py;
    s16 pz;
};

struct ListItem
{
    u8 filler0[0x04];
    struct Sprite *sprite;
    u8 filler8[0xD8 - 0x08];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 fillerE4[0x110 - 0xE4];
    u8 flags110;
};

/* the object pointers at world +0x58 (scene, ..., link a, link b) as a table */
struct WorldSlots
{
    u8 filler0[0x58];
    struct ListItem *slots[4];
};

/* bit 6 of a sprite's byte +0x11 (mirrored) and its copy in a list item */
struct SpriteFlags11
{
    u8 filler0[0x11];
    u8 lo6 : 6;
    u8 mirror : 1;
    u8 bit7 : 1;
};

struct ItemFlags110
{
    u8 filler0[0x110];
    u8 lo6 : 6;
    u8 mirror : 1;
    u8 bit7 : 1;
};

/* one entry of the motion table: three signed 10-bit values and a flag */
struct MotionEntry
{
    s32 x : 10;
    s32 y : 10;
    s32 z : 10;
    u32 flag : 1;
    u32 bit31 : 1;
};

extern struct World *gWorld;
extern const u32 gSlotMotion[];
extern const u16 gModeStartX[];
extern const u16 gModeStartY[];
extern const u16 gUnk_08202218[];
extern const u32 gSlotAngle[];
extern const u8 gRomMotionTable[];
extern s16 gCosineTable[];
extern s16 gSineTable[];

void sprite_set_action(struct Obj *obj, u32 action, u32 part, u32 extra);
void set_slot_value(u32 id, s32 value);
void sound_stop_song(u32 song);
u8 step_motion(struct Obj *obj);
void obj_release(struct Obj *obj);
u32 lookup_link_slot(struct Obj *obj, struct Obj *other);
void obj_set_scene_state(struct Obj *obj);
void obj_timer_anim_6(struct Obj *obj);
void obj_begin_wait(struct Obj *obj);
void obj_scene_move_or_stop(struct Obj *obj);
void effect_spawn_at(u32 effect, s32 x, s32 y, s32 h, struct Obj *obj);
void effect_from_table_obj(struct Obj *obj, u32 code);
void place_targets(struct Obj *obj, s32 x, s32 y, s32 z, s32 extra);
void set_motion_start(struct Obj *obj, u32 value);
void set_step_and_offsets(struct Obj *obj, u32 value, u32 step);
void obj_list_remove(struct Obj *obj);
void obj_list_push_default(struct Obj *obj);
struct Obj *obj_spawn_linked(struct Obj *owner, u32 kind, u32 flags);
void obj_stop_anim_clear_cb(struct Obj *obj);
void obj_start_anim1_timer(struct Obj *obj);
void obj_stop_anim(struct Obj *obj);
void world_link_a_setup(struct Obj *obj, u16 flag);
void world_link_b_setup(struct Obj *obj, u16 flag);
void obj_move_to_scene_target(struct Obj *obj);
void obj_setup_motion_from_scene(struct Obj *obj);
void obj_motion_step_a(struct Obj *obj);
u32 obj_query_contact_step(struct Obj *obj);
u32 query_contact(struct Obj *obj);
u32 place_part_in_slot(s32 slot, s32 mode, s32 a2, s32 a3, s32 s0, s32 s4, s32 s8);
void screen_helpers_obj_show_at(struct Obj *obj);
void partner_link_update(struct Owner *owner, struct Obj *obj, u32 flags);
void obj_clear_when_unflagged(struct Obj *obj);
s32 resolve_contact_action(struct Obj *actor, struct Obj *target, u32 a, u32 b, u32 kind);

void callback_noop_idle(struct Obj *obj);
void obj_anim_slot_15_16(struct Obj *obj);
void obj_timer_countdown_anim17(struct Obj *obj);
void obj_timer_show(struct Obj *obj);
void obj_remove_target(struct Obj *obj);
void obj_begin_effect(struct Obj *obj);
void obj_wait_then_callback(struct Obj *obj);
void obj_wait_target_anim6(struct Obj *obj);
void obj_close_if_free(struct Obj *obj);
void obj_begin_when_free(struct Obj *obj);
void obj_reset_when_free(struct Obj *obj);
void obj_spawn_child(struct Obj *obj);
void obj_spawn_effect_part(struct Obj *obj);
void *sprite_node_take(void);
void *sprite_node_alloc(s32 x, s32 y, s32 h);
struct Obj *obj_spawn(struct Scene *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void link_state_clear_idle(struct Obj *obj);
void obj_circle_step(struct Obj *obj);
u32 obj_partner_step(struct Obj *obj, struct Obj *partner);
void obj_select_callback(struct Obj *obj);
void world_links_release(struct Obj *obj);
void obj_step_path(struct Obj *obj);
void obj_place_target_a(struct Obj *obj);
void obj_place_target_b(struct Obj *obj);
u32 obj_claim_partner(struct Obj *obj, struct Obj *partner);
u32 obj_link_to_partner(struct Obj *obj, struct Obj *partner);
void sprite_entry_update(struct Sprite *sprite);
void obj_place_sprite_part(struct Obj *obj);

/* Throw: once the windup animation ends (sprite event flag 8), plays action 0x18 and spawns
 * the thrown object 0x403E 12 px back, 2 px down and 48 px up from the thrower (positions are
 * 24.8 fixed point). It flies to the scene target (obj_setup_motion_from_scene) and checks
 * contact through obj_query_contact_step. Also spawns effect 0x28F8 and plays sound 0xA0. */
void obj_spawn_child(struct Obj *obj)
{
    struct Obj *thrown;

    if (obj->sprite->mode & 8)
    {
        sprite_set_action(obj, 0x18, 0, 0);
        thrown = obj_spawn_linked(obj, 0x403E, 0);
        thrown->posX = thrown->posX - 0xC00;
        thrown->dispX = thrown->posX;
        thrown->posY = thrown->posY + 0x200;
        thrown->dispY = thrown->posY;
        thrown->posZ = thrown->posZ + 0x3000;
        thrown->dispZ = thrown->posZ;
        thrown->stepY = 0x100;
        thrown->callback = obj_setup_motion_from_scene;
        ((struct KindBits *)&thrown->kind)->kind = 2;
        obj_list_push_default(thrown);
        thrown->cb5C = (void (*)(struct Obj *))obj_query_contact_step;
        effect_spawn_at(0x28F8, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
        obj->callback = obj_stop_anim_clear_cb;
        set_slot_value(0xA0, -1);
    }
}

/* Starts a thrown object's flight (spawned by obj_spawn_child) to the target of its scene's
 * owner: lands at the target's x/y at height 8, starting from the object's current spot. The flight
 * takes one frame per 1.8 px of ground distance (frames in flightFrames, the whole-pixel dx/dy
 * in slot/flightDy, the start in pixX/Y/Z), with a vertical speed of 4 px in speedZ; phase gets
 * posZ / frames^2, at least 2 in magnitude. Then obj_motion_step_a flies it frame by frame. */
void obj_setup_motion_from_scene(struct Obj *obj)
{
    struct Scene *target;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 frames;
    s32 fall;
    s32 *phase;

    target = obj->scene->entry->target;
    obj->keyX = target->x;
    obj->keyY = target->y;
    obj->keyZ = 0x800;
    obj->pixX = obj->posX / 0x100;
    obj->pixY = obj->posY / 0x100;
    obj->pixZ = obj->posZ / 0x100;
    dx = obj->keyX - obj->posX;
    dy = obj->keyY - obj->posY;
    dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
    frames = dist / 0x1CC;
    fall = obj->posZ / (frames * frames);
    phase = (s32 *)&obj->phase;
    if (fall <= 1)
    {
        if (fall < -1)
            *phase = -fall;
        else
            *phase = 2;
    }
    else
    {
        *phase = fall;
    }
    obj->slot = dx / 0x100;
    obj->flightDy = dy / 0x100;
    obj->flightFrames = frames;
    obj->timer = 0;
    obj->speedZ = 0x400;
    obj->level = ((struct WorldEntry *)target)->level7D - 10;
    obj->callback = obj_motion_step_a;
}

/* One frame of a thrown object's flight (set up by obj_setup_motion_from_scene): x/y move in a
 * straight line from pixX/pixY by slot/flightDy over flightFrames frames, the height rises by
 * speedZ under gravity 0xCC a frame, and the sprite spins (unkC += 0xB4C). On reaching height 8 px it
 * bounces back up at 2/3 of its speed with sound 0x2F; once it is 32 px past the screen's left edge
 * it is released. */
void obj_motion_step_a(struct Obj *obj)
{
    obj->dispX = (((s32)obj->slot * obj->timer) << 8) / obj->flightFrames + ((s32)obj->pixX << 8);
    obj->dispY = (((s32)obj->flightDy * obj->timer) << 8) / obj->flightFrames + ((s32)obj->pixY << 8);
    obj->dispZ += *(s16 *)&obj->speedZ;
    obj->speedZ = obj->speedZ - 0xCC;
    obj->sprite->unkC += 0xB4C;
    obj->timer += 1;
    if (obj->dispZ <= 0x800)
    {
        obj->dispZ = 0x800;
        *(s16 *)&obj->speedZ = (-((*(s16 *)&obj->speedZ) << 8)) / 0x180;
        set_slot_value(0x2F, -1);
    }
    if (obj->dispX / 0x100 <= -0x20)
    {
        obj_release(obj);
    }
}

/* One frame of a thrown object's flight back:
 * x/y move in a straight line from pixX/pixY by slot/flightDy over flightFrames frames, the sprite
 * spins back (unkC -= 0xB4C) and the timer counts up. On the last frame it lands on keyX/keyY and
 * hands over to obj_place_sprite_part. */
void obj_motion_step_b(struct Obj *obj)
{
    obj->dispX = (((s32)obj->slot * obj->timer) << 8) / obj->flightFrames + ((s32)obj->pixX << 8);
    obj->dispY = (((s32)obj->flightDy * obj->timer) << 8) / obj->flightFrames + ((s32)obj->pixY << 8);
    obj->sprite->unkC -= 0xB4C;
    obj->timer++;
    if (obj->flightFrames <= obj->timer)
    {
        obj->dispX = obj->keyX;
        obj->dispY = obj->keyY;
        obj->callback = obj_place_sprite_part;
    }
}

/* Last step of a thrown object's flight back (obj_motion_step_b): the world slot unk9C names gets
 * its part back. The part's object (embedded at +8 of the slot's item) takes the item's mirror bit
 * and its target spot, stops its animation (action -1) and refreshes its sprite. Then effect 0x2900
 * appears on the thrown object, it is released, and sound 0xAD plays. */
void obj_place_sprite_part(struct Obj *obj)
{
    struct ListItem *item;
    struct Obj *part;
    s32 none;

    item = ((struct WorldSlots *)gWorld)->slots[obj->unk9C];
    part = (struct Obj *)&item->filler8;
    ((struct SpriteFlags11 *)item->sprite)->mirror = ((struct ItemFlags110 *)item)->mirror;
    part->dispX = item->targetX;
    part->dispY = item->targetY;
    part->dispZ = item->targetZ;
    none = -1;
    sprite_set_action(part, none, none, 0);
    sprite_entry_update(part->sprite);
    effect_spawn_at(0x2900, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
    obj_release(obj);
    obj->callback = NULL;
    set_slot_value(0xAD, none);
}

/* Contact callback of a thrown child object: returns query_contact's result while it has one.
   Otherwise the object is put on the ground (height 0x800, no vertical speed) and, for slots
   above 2, a part is placed into its slot from the world's motion table; the object then flies
   from its position to that part's target in a straight line (one step per 0x280 of distance,
   in 24.8 fixed point) through obj_motion_step_b. */
u32 obj_query_contact_step(struct Obj *obj)
{
    struct Obj *part;
    u8 *table;
    struct MotionEntry *motion;
    s32 slot;
    s32 dx;
    s32 dy;
    s32 steps;
    s32 q;
    s32 *phase;
    u32 contact;
    s32 dist;

    contact = query_contact(obj);
    if (contact != 0)
    {
        return contact;
    }
    obj->dispZ = 0x800;
    obj->speedZ = contact;
    slot = obj->unk9C;
    if (slot > 2)
    {
        table = gWorld->unk1C;
        motion = &((struct MotionEntry (*)[6])gRomMotionTable)[table[1]][slot];
        part = (struct Obj *)place_part_in_slot(slot, *(u16 *)(table + (slot << 2) + 8),
            motion->x, motion->y, motion->z, motion->flag, contact);
        ((u8 *)part)[0x7E] |= 6;
        gWorld->unk5 -= 1;
        obj->keyX = ((struct ListItem *)part)->targetX;
        obj->keyY = ((struct ListItem *)part)->targetY;
        obj->keyZ = ((struct ListItem *)part)->targetZ;
        obj->pixX = obj->posX / 0x100;
        obj->pixY = obj->posY / 0x100;
        dx = obj->keyX - obj->posX;
        dy = obj->keyY - obj->posY;
        dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
        steps = dist / 0x280;
        q = obj->posZ / (steps * steps);
        phase = (s32 *)&obj->phase;
        if (q <= 1)
        {
            if (q < -1)
                *phase = -q;
            else
                *phase = 2;
        }
        else
        {
            *phase = q;
        }
        obj->slot = dx / 0x100;
        obj->flightDy = dy / 0x100;
        obj->flightFrames = steps;
        obj->timer = 0;
        obj->scene->mode = 1;
        obj->callback = obj_motion_step_b;
    }
    return 0;
}

/* Callback: when the sprite's mode has bit 3 (0x8) set, stops the object's animation and clears its callback. */
void obj_stop_anim_clear_cb(struct Obj *obj)
{
    if (obj->sprite->mode & 8)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->callback = NULL;
    }
}

/* Looks for a link slot between obj and other. If there is none, marks other's scene as busy (bits 0x80
   and 0x20 of its flag bytes), sends obj to obj_scene_move_or_stop to wait, and returns 0; otherwise
   returns the slot it found. */
u32 obj_link_flag_set(struct Obj *obj, struct Obj *other)
{
    s32 frame = 0x10;
    u32 slot;
    u8 *scene;

    slot = lookup_link_slot(obj, other);
    if (slot == 0)
    {
        scene = (u8 *)other->scene;
        *(scene + 0x7E) |= 0x80;
        *(scene + 0x7F) |= 0x20;
        obj->callback = obj_scene_move_or_stop;
        obj->sprite->unk20 = frame;
        return 0;
    }
    return slot;
}

/* Waits out a motion. While it runs, the object leaves a trail effect every 10 frames; when the
   motion ends it goes back to its default sprite action and drops its callback. */
void obj_phase_wait_idle(struct Obj *obj)
{
    u32 moving;

    if (obj->phase == 0)
    {
        effect_spawn_at(EFFECT_MOTION_TRAIL, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
        obj->phase = 10;
    }
    obj->phase -= 1;
    moving = step_motion(obj);
    if (moving == 0)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->callback = NULL;
    }
}

/* Once the sprite's mode bit 3 is set: starts the action for the scene's mode (+ 5), sets the
 * timer to 3, moves on to obj_timer_anim_6 and sets slot 0x8A to -1. */
void obj_anim_mode5_timer3(struct Obj *obj)
{
    if (obj->sprite->mode & 8)
    {
        sprite_set_action(obj, obj->scene->mode + 5, 0, 0);
        obj->timer = 3;
        obj->callback = obj_timer_anim_6;
        set_slot_value(0x8A, -1);
    }
}

/* Sprite state step: switches the object's callback to obj_anim_slot_15_16, clears the scene's mode
 * to 0, and returns 1 for the caller's state machine. */
u32 sprite_state_chain_f(struct Obj *obj)
{
    obj->callback = obj_anim_slot_15_16;
    obj->scene->mode = 0;
    return 1;
}

/* Sprite state: hands the object over to obj_set_scene_state and puts its scene into mode 4. Returns 1. */
u32 sprite_state_scene_mode4(struct Obj *obj)
{
    obj->callback = obj_set_scene_state;
    obj->scene->mode = 4;
    return 1;
}

/* Scene state 0: hands the object to obj_set_scene_state each frame and sets its scene's mode to 0. Returns 1. */
u32 sprite_state_scene_mode0(struct Obj *obj)
{
    obj->callback = obj_set_scene_state;
    obj->scene->mode = 0;
    return 1;
}

/* Plays animation 0x16 when the owner's target has its slot bit set (the inverted slot is non-zero),
 * otherwise 0x15, holds it for 2 frames and then runs obj_timer_countdown_anim17. */
void obj_anim_slot_15_16(struct Obj *obj)
{
    u32 slot = (u16)~obj->owner->target->slot;
    u32 anim;

    anim = 0x15;
    if (slot != 0)
    {
        anim = 0x16;
    }
    sprite_set_action(obj, anim, 0, 0);
    obj->timer = 2;
    obj->callback = obj_timer_countdown_anim17;
}

/* Once the sprite's mode bit 3 is set (its animation is playing), counts obj->timer down to zero,
   then starts animation 0x17, sets the sprite mode to 1 and hands the object over to obj_spawn_child. */
void obj_timer_countdown_anim17(struct Obj *obj)
{
    u16 timer;

    if (obj->sprite->mode & 8)
    {
        timer = obj->timer;
        if (obj->timer != 0)
        {
            obj->timer = timer - 1;
        }
        else
        {
            sprite_set_action(obj, 0x17, 0, 0);
            ((struct SpriteBits *)&obj->sprite->mode)->mode = 1;
            obj->callback = obj_spawn_child;
        }
    }
}

void world_links_idle_step(struct Obj *obj);

/*
 * On the sprite's event flag (8): plays action 0x1C and hands this object's owner and parameters
 * (unk9C..unkA4) to both world links (A and B, held by gWorld). Link B gets the world entry at the
 * owner's target slot + 2 instead when the scene mode is 3. Each link that is on the field (mode 2)
 * is set up, and moves to the scene's target if its scene-mode bit (A: bit 0, B: bit 1) is set.
 * Then idles in world_links_idle_step.
 */
void obj_setup_world_links(struct Obj *obj)
{
    struct Obj *link;
    struct Owner *owner;
    u32 zero;

    if (obj->sprite->mode & 8)
    {
        sprite_set_action(obj, 0x1C, 0, 0);
        link = (struct Obj *)(gWorld->linkA + 8);
        link->scene->mode = 0;
        zero = 0;
        link->owner = obj->owner;
        link->unk9C = obj->unk9C;
        link->unkA0 = obj->unkA0;
        link->unkA4 = obj->unkA4;
        if (((struct SpriteBits *)&link->filler76)->mode == 2)
        {
            world_link_a_setup(link, obj->scene->mode & 1);
        }
        link = (struct Obj *)(gWorld->linkB + 8);
        link->scene->mode = zero;
        owner = obj->owner;
        link->owner = owner;
        link->unk9C = obj->unk9C;
        link->unkA0 = obj->unkA0;
        link->unkA4 = obj->unkA4;
        if (obj->scene->mode == 3)
        {
            link->owner = (struct Owner *)(gWorld->entries[(s16)owner->target->slot + 2] + 8);
        }
        if (((struct SpriteBits *)&link->filler76)->mode == 2)
        {
            world_link_b_setup(link, (obj->scene->mode >> 1) & 1);
        }
        obj->callback = world_links_idle_step;
    }
}

/* Hold countdown started by obj_begin_wait: keeps the scene in mode 1 while the timer runs. When
 * it runs out, the held object (obj->chain->chain) drops one level below its owner, plays action 5
 * with effects 0x2ABF and 0x18CE, and can now be claimed (obj_claim_partner) or linked to a partner
 * (obj_link_to_partner); the hold sound 0x120 stops and obj waits for the release animation. */
void obj_timer_release_hold(struct Obj *obj)
{
    struct Owner *owner;
    u16 timer;

    obj->scene->mode = 1;
    timer = obj->timer;
    if (obj->timer != 0)
    {
        obj->timer = timer - 1;
    }
    else
    {
        obj->callback = obj_wait_target_anim6;
        obj = obj->chain->chain; /* from here on: the held object */
        owner = obj->owner;
        obj->level = owner->level - 1;
        sprite_set_action(obj, 5, 0, 0);
        ((struct SpriteBits *)&obj->sprite->mode)->mode = 1;
        effect_spawn_at(0x2ABF, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
        effect_from_table_obj(obj, 0x18CE);
        obj->cb58 = (void (*)(struct Obj *))obj_claim_partner;
        obj->cb60 = (void (*)(struct Obj *))obj_link_to_partner;
        sound_stop_song(0x120);
    }
}

/* Spreads the object's node chain evenly from its head (the position block at 0x0C) to the hold
 * object's position plus the head's offset (px, py, pz in 256ths), the nodes 1/4, 2/4, ... apart,
 * and sets the hold object's level to the object's level minus 12. */
void obj_spread_chain_to_hold(struct Obj *obj)
{
    struct SpreadPos *holdPos;
    struct Obj *hold;
    struct ChainNode *node;
    s32 originX, originY, originZ;
    s32 deltaX, deltaY, deltaZ;
    s32 step;

    /* the position block of the object heads its node chain */
    node = (struct ChainNode *)&obj->filler0C;
    hold = obj->chain;
    holdPos = (struct SpreadPos *)&hold->filler0C;
    hold->level = obj->level - 12;
    originX = node->x;
    originY = node->y;
    originZ = node->z;
    deltaX = holdPos->x + (s32)((struct SpreadPos *)node)->px * 0x100 - originX;
    deltaY = holdPos->y + (s32)((struct SpreadPos *)node)->py * 0x100 - originY;
    deltaZ = holdPos->z + (s32)((struct SpreadPos *)node)->pz * 0x100 - originZ;
    node = node->next;
    step = 1;
    while (node != NULL)
    {
        node->x = (deltaX * step) / 4 + originX;
        node->y = (deltaY * step) / 4 + originY;
        node->z = (deltaZ * step) / 4 + originZ;
        node = node->next;
        step++;
    }
}

/* Sets up world link A: spawns its linked sprite (0x4031) offset to the left of obj, and a chain
 * object (0x4033) whose four sprite nodes are spread between it and the object obj held before.
 * With moveToTarget set, obj then moves to the scene's target; otherwise it idles. */
void world_link_a_setup(struct Obj *obj, u16 moveToTarget)
{
    struct Obj *link;
    struct Obj *chainObj;
    struct SpriteNode *spriteNode;
    struct ChainNode *tail;
    struct ChainNode *node;
    s32 anim;
    s32 i;

    link = obj_spawn_linked(obj, 0x4031, 0);
    anim = (obj->unk9C != 0) ? 2 : 3;
    sprite_set_action(link, anim, 0, 0);
    link->pixX = obj->posX / 0x100 - 0x1C;
    link->pixY = obj->posY / 0x100 - 8;
    link->pixZ = obj->posZ / 0x100 + 0x20;
    link->posX = obj->posX - 0x1400;
    link->dispX = link->posX;
    link->posY = obj->posY - 0x800;
    link->dispY = link->posY;
    link->posZ = obj->posZ + 0x2000;
    link->dispZ = link->posZ;
    link->level = obj->level - 1;
    link->callback = NULL;
    ((struct KindBits *)&link->kind)->kind = 3;
    chainObj = obj_spawn(obj->scene, 0x4033, obj->posX / 0x100 - 8, obj->posY / 0x100 - 4, obj->posZ / 0x100 + 0x28, ((struct SpriteFlags11 *)obj->sprite)->mirror, 1);
    sprite_set_action(chainObj, 1, 0, 0);
    chainObj->filler79[0] |= 1;
    chainObj->callback = obj_spread_chain_to_hold;
    chainObj->chain = obj->chain;
    obj->chain = chainObj;
    /* the position block of the chain object heads a list of four sprite nodes */
    tail = (struct ChainNode *)&chainObj->filler0C;
    ((struct SpreadPos *)tail)->px = 8;
    ((struct SpreadPos *)tail)->py = -2;
    ((struct SpreadPos *)tail)->pz = 0;
    spriteNode = sprite_node_take();
    chainObj->nodeTake4 = spriteNode;
    spriteNode->sprite = chainObj->sprite;
    spriteNode->pos = (struct SpreadPos *)tail;
    for (i = 0; i < 4; i++)
    {
        node = sprite_node_alloc(chainObj->dispX, chainObj->dispY, chainObj->dispZ);
        tail->next = node;
        tail = node;
    }
    tail->next = NULL;
    obj->scene->mode = 1;
    if (moveToTarget != 0)
    {
        obj->callback = obj_move_to_scene_target;
    }
    else
    {
        obj->callback = link_state_clear_idle;
    }
}

void obj_spread_chain_to_hold(struct Obj *obj);

/* Sets up world link B, the mirror of world_link_a_setup: spawns its linked sprite (0x4032) offset
 * to the right of obj, and a chain object (0x4033) whose four sprite nodes are spread between it
 * and the object obj held before. With moveToTarget set, obj then moves to the scene's target;
 * otherwise it idles. */
void world_link_b_setup(struct Obj *obj, u16 moveToTarget)
{
    struct Obj *link;
    struct Obj *chainObj;
    struct SpriteNode *spriteNode;
    struct ChainNode *tail;
    struct ChainNode *node;
    s32 anim;
    s32 i;

    link = obj_spawn_linked(obj, 0x4032, 0);
    anim = (obj->unk9C != 0) ? 2 : 3;
    sprite_set_action(link, anim, 0, 0);
    link->pixX = obj->posX / 0x100 + 0x20;
    link->pixY = obj->posY / 0x100 + 8;
    link->pixZ = obj->posZ / 0x100 + 0x20;
    link->posX = obj->posX + 0x1800;
    link->dispX = link->posX;
    link->posY = obj->posY + 0x800;
    link->dispY = link->posY;
    link->posZ = obj->posZ + 0x2000;
    link->dispZ = link->posZ;
    link->level = obj->level - 1;
    link->callback = NULL;
    ((struct KindBits *)&link->kind)->kind = 3;
    chainObj = obj_spawn(obj->scene, 0x4033, obj->posX / 0x100 + 8, obj->posY / 0x100 + 4, obj->posZ / 0x100 + 0x28, ((struct SpriteFlags11 *)obj->sprite)->mirror, 1);
    sprite_set_action(chainObj, 1, 0, 0);
    chainObj->filler79[0] |= 1;
    chainObj->callback = obj_spread_chain_to_hold;
    chainObj->chain = obj->chain;
    obj->chain = chainObj;
    /* the position block of the chain object heads a list of four sprite nodes */
    tail = (struct ChainNode *)&chainObj->filler0C;
    ((struct SpreadPos *)tail)->px = 8;
    ((struct SpreadPos *)tail)->py = -2;
    ((struct SpreadPos *)tail)->pz = 0;
    spriteNode = sprite_node_take();
    chainObj->nodeTake4 = spriteNode;
    spriteNode->sprite = chainObj->sprite;
    spriteNode->pos = (struct SpreadPos *)tail;
    for (i = 0; i < 4; i++)
    {
        node = sprite_node_alloc(chainObj->dispX, chainObj->dispY, chainObj->dispZ);
        tail->next = node;
        tail = node;
    }
    tail->next = NULL;
    obj->scene->mode = 1;
    if (moveToTarget != 0)
    {
        obj->callback = obj_move_to_scene_target;
    }
    else
    {
        obj->callback = link_state_clear_idle;
    }
}

/* Starts the object's effect: sets its sprite to action 0x1E in mode 1, spawns effect 0x2AE3 at its
   position, and points its callback at obj_spawn_effect_part. The scene's mode is 1 when the owner's
   target is below y 0x6C00 (108 px, positions are 24.8 fixed point), otherwise 0. */
void obj_begin_effect(struct Obj *obj)
{
    struct Scene *scene;
    s32 mode;

    sprite_set_action(obj, 0x1E, 0, 0);
    ((struct SpriteBits *)&obj->sprite->mode)->mode = 1;
    obj->slot = 0;
    scene = obj->scene;
    mode = 0;
    if (obj->owner->target->y > 0x6C00)
    {
        mode = 1;
    }
    scene->mode = mode;
    effect_spawn_at(0x2AE3, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
    obj->callback = obj_spawn_effect_part;
    set_slot_value(0xD5, -1);
}

/* Once obj's animation has finished (sprite flag 8): plays action 0x1F and spawns a linked piece
   (0x4036) at the start point for the scene's mode (gModeStartX/gModeStartY, and gUnk_08202218 for
   the height), shown with effect 0x2AED, which goes on in obj_start_anim1_timer. obj then waits in
   obj_stop_anim; sound 0xD5 is stopped and slot 0x118 set to -1. */
void obj_spawn_effect_part(struct Obj *obj)
{
    struct Obj *piece;
    u8 *sceneMode;

    if ((obj->sprite->mode & 8) != 0)
    {
        sprite_set_action(obj, 0x1F, 0, 0);
        ((struct SpriteBits *)&obj->sprite->mode)->mode = 1;
        piece = obj_spawn_linked(obj, 0x4036, 0);
        piece->dispX = piece->posX = gModeStartX[*(sceneMode = &obj->scene->mode)] << 8;
        piece->dispY = piece->posY = gModeStartY[*sceneMode] << 8;
        piece->dispZ = piece->posZ = gUnk_08202218[*sceneMode] << 8;
        piece->callback = obj_start_anim1_timer;
        effect_spawn_at(0x2AED, piece->posX / 0x100, piece->posY / 0x100, piece->posZ / 0x100, piece);
        obj->callback = obj_stop_anim;
        sound_stop_song(0xD5);
        set_slot_value(0x118, -1);
    }
}

void obj_release_when_motion_done(struct Obj *obj);

/* Moves the object round the right half of an ellipse centred on (0x50, 0x6C) px, 0x18 wide and
 * 0x10 high per cosine unit: the angle in unk98 (from 0xC000 or 0x4000, set by obj_finish_motion)
 * turns by gSlotAngle[slot] each frame, down or up by the scene's mode. Once it leaves
 * 0x4000..0xC000 the object runs off the left edge (x -0x20) and is released when it gets there.
 * A finished one-shot animation releases it at once (stopping song 0x10C). */
void obj_circle_step(struct Obj *obj)
{
    s32 *angleIn;
    s32 *angleOut;
    s32 angle;
    s32 index;
    s32 cosv;
    s32 sinv;
    s32 cur;
    s32 next;
    s32 mask;

    if ((obj->sprite->mode & 6) == 2)
    {
        if ((obj->sprite->mode & 8) != 0)
        {
            obj_release(obj);
            sound_stop_song(0x10C);
            return;
        }
    }
    angle = obj->unk98 + 0x8000;
    angleIn = &obj->unk98;
    if (angle < 0)
    {
        angle = obj->unk98 + 0x80FF;
    }
    index = angle >> 8;
    mask = 0xFF;
    cosv = gCosineTable[index & mask];
    obj->dispX = (cosv / 0x40) * 0x18 + 0x5000;
    sinv = gSineTable[index & mask];
    obj->dispY = (sinv / 0x40) * 0x10 + 0x6C00;
    angleOut = &obj->unk98;
    cur = *angleIn;
    if (obj->scene->mode != 0)
    {
        next = cur + gSlotAngle[obj->slot];
    }
    else
    {
        next = cur - gSlotAngle[obj->slot];
    }
    *angleOut = next;
    if ((u32)(*angleIn - 0x4000) > 0x8000)
    {
        place_targets(obj, -0x20, obj->posY / 0x100, obj->posZ / 0x100, 0x100);
        set_motion_start(obj, gSlotMotion[obj->slot]);
        obj->callback = obj_release_when_motion_done;
    }
}

void obj_finish_motion(struct Obj *obj);

/* Contact handler (cb60) of an object running off to the left: only the scene's main object
 * counts (1 for any other). Unless obj is left of scene->unk40, or posX is still left of dispX,
 * the object is knocked back: it moves to x 0x50 at gSlotMotion[slot] speed, flips the scene's
 * direction and then circles (obj_finish_motion). Each knock counts in slot; at unk9C it plays
 * action 3. Spawns effect 0x2AFB, plays sound 0x119. Returns -1 for the main object. */
u32 obj_partner_step(struct Obj *obj, struct Obj *other)
{
    if (other != other->scene->main)
    {
        return 1;
    }
    if (obj->posX < other->scene->unk40)
    {
        return -1;
    }
    if (obj->posX < obj->dispX)
    {
        return -1;
    }
    place_targets(obj, 0x50, obj->posY / 0x100, obj->posZ / 0x100, 0x100);
    set_motion_start(obj, gSlotMotion[obj->slot]);
    obj->scene->mode ^= 1;
    obj->callback = obj_finish_motion;
    ((u16 *)&obj->slot)[0] = ((u16 *)&obj->slot)[0] + 1; // one more knock
    if (obj->slot >= obj->unk9C)
    {
        sprite_set_action(obj, 3, 0, 0);
        ((struct SpriteBits *)&obj->sprite->mode)->mode = 1;
    }
    effect_spawn_at(0x2AFB, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
    set_slot_value(0x119, -1);
    return -1;
}

/* Callback of an object that is knocked off to the left (obj_partner_step): while its motion runs, step it. A
 * finished one-shot animation releases it and stops song 0x10C. When the motion is done, the object's circling
 * angle (unk98) starts at 0xC000, or 0x4000 when the scene runs the other way, and it switches to obj_circle_step. */
void obj_finish_motion(struct Obj *obj)
{
    u32 *angle;
    s32 sceneMode;
    u32 startAngle;

    if ((obj->sprite->mode & 6) == 2)
    {
        if ((obj->sprite->mode & 8) != 0)
        {
            obj_release(obj);
            sound_stop_song(0x10C);
            return;
        }
    }
    if (step_motion(obj) == 0)
    {
        angle = &obj->unk98;
        sceneMode = obj->scene->mode;
        startAngle = 0xC000;
        if (sceneMode != 0)
        {
            startAngle = 0x4000;
        }
        *angle = startAngle;
        obj->callback = obj_circle_step;
    }
}

/* Advances the object's motion. When the motion has finished, releases the object and stops song 0x10C. */
void obj_release_when_motion_done(struct Obj *obj)
{
    if (step_motion(obj) == 0)
    {
        obj_release(obj);
        sound_stop_song(0x10C);
    }
}

/* If the object's sprite has mode flag 8 set, plays action 1 and starts a 0x28-frame timer; when it runs
   out, obj_timer_show places the object. Does nothing otherwise. */
void obj_start_anim1_timer(struct Obj *obj)
{
    if (obj->sprite->mode & 8)
    {
        sprite_set_action(obj, 1, 0, 0);
        obj->timer = 0x28;
        obj->callback = obj_timer_show;
    }
}

/* Last wait of an object whose animation has played out (see obj_spawn_effect_part): once the sprite
 * reports the animation finished (SPRITE_MODE_ANIM_DONE), stops the action and clears the callback. */
void obj_stop_anim(struct Obj *obj)
{
    if (obj->sprite->mode & SPRITE_MODE_ANIM_DONE)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->callback = NULL;
    }
}

/* Links obj to its partner when the partner is its scene's main object: plays the contact action, arms obj's
 * long timer and phase 1, points the scene's cb54 at obj_remove_target and stops two songs. Returns 0 when
 * linked, 1 when the partner is not the main object. */
u32 obj_link_to_partner(struct Obj *obj, struct Obj *partner)
{
    if (partner != partner->scene->main)
    {
        return 1;
    }
    set_slot_value(0x7D, -1);
    resolve_contact_action(partner, obj, 0, 0, (s16)partner->scene->slot == -1 ? 0x8032012 : 0x8032013);
    obj->timerLong = 0x1B58;
    obj->phase = 1;
    obj->callback = NULL;
    obj->cb54 = NULL;
    obj->scene->cb54 = obj_remove_target;
    obj->scene->cb5C = NULL;
    obj->scene->mode = 1;
    sound_stop_song(0xD5);
    sound_stop_song(0x120);
    return 0;
}

/* Lets obj take the partner: if obj is idle, the partner's owner becomes obj and its callback is set. When the
 * world flag 0x80 is set, the partner's world entry gets the next level and its callback, and the flag is
 * cleared. Always returns -1. */
u32 obj_claim_partner(struct Obj *obj, struct Obj *partner)
{
    struct WorldEntry *entry;

    if (obj->phase != 0)
        return -1;
    partner->owner = (struct Owner *)obj;
    partner->callback = obj_place_target_b;
    obj->scene->mode = 1;
    if ((gWorld->flags & 0x80) != 0)
    {
        entry = (struct WorldEntry *)gWorld->entries[(s16)partner->scene->slot + 2];
        entry->level7D = partner->level + 1;
        entry->cb54 = obj_place_target_a;
        gWorld->flags = gWorld->flags & 0x7F;
    }
    set_slot_value(0x85, -1);
    return -1;
}
