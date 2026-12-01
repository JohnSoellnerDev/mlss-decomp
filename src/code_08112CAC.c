#include "global.h"
#include "ram_routines.h"

struct SceneSprite
{
    u8 filler0[0x04];
    u16 unk4;
    u16 unk6;
    u8 filler8[0x11 - 0x08];
    u8 unk11;
    u8 flags12;
    u8 filler13[0x20 - 0x13];
    u8 unk20;
};

struct SceneFlag79Bits
{
    u8 unk0 : 5;
    u8 bit5 : 1;
    u8 unk6 : 2;
};

struct SceneData
{
    u8 filler0[0x40];
    u8 filler40[0xB0 - 0x40];
    u32 unkB0;
    s16 unkB4;
    u8 filler0B6[0xD8 - 0xB6];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler0E4[0xEC - 0xE4];
    s16 slot;
    u8 filler0EE[0xF6 - 0xEE];
    s16 unkF6;
    u8 filler0F8[0x113 - 0xF8];
    u8 modeByte;
    u8 filler114[0x124 - 0x114];
    u16 unk124;
};

struct SceneObj
{
    u8 filler0[0x08];
    struct SceneSprite *sprite;
    u8 filler0C[0x10 - 0x0C];
    s32 dispX;
    s32 dispY;
    s32 dispZ;
    u8 filler1C[0x28 - 0x1C];
    struct SceneData *data;
    struct SceneObj *owner;
    struct SceneObj *hold;
    u8 filler34[0x38 - 0x34];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct SceneObj *obj);
    u8 filler50[0x54 - 0x50];
    void (*link54)(struct SceneObj *obj);
    u8 filler58[0x5C - 0x58];
    void *callback5C;
    void *callback60;
    u8 filler64[0x75 - 0x64];
    u8 unk75;
    u8 unk76;
    u8 filler77[0x78 - 0x77];
    u8 unk78;
    u8 flags79;
    s16 stepX;      /* motion: start rate (motionStart in step_motion) */
    s16 stepY;      /* motion: speed, 0x4000 / frames (motionSpeed) */
    u8 unk7E;       /* with unk7F: motion progress as an s16, 0 to 0x4000 */
    u8 unk7F;
    u8 filler80[0x84 - 0x80];
    s32 unk84;      /* motion x: start in the low half, end in the high half (pixels) */
    s32 unk88;      /* motion y, the same way */
    s32 unk8C;      /* motion z, the same way */
    u8 filler90[0x92 - 0x90];
    s16 unk92;      /* arc: start height (pixels) */
    s32 unk94;      /* arc: parabola_height's v */
    s32 orbitAngle; /* arc: parabola_height's s (heightLimit); 0 moves in a straight line */
    s32 unk9C;
    s32 unkA0;
    u8 filler0A4[0xA8 - 0xA4];
    s32 phase;
    s16 timer;
    s16 unkAE;      /* x (pixels) obj_set_scene_state's move heads to; obj_track_scene_part's trail effect switches there */
    s16 unkB0;
    u8 filler0B2[0xB8 - 0xB2];
    u16 unkB8;
};

struct SceneWorld
{
    u8 filler0[0x40];
    u32 unk40;
    u8 filler44[0x58 - 0x44];
    u8 *unk58;
    u8 filler5C[0x80 - 0x5C];
    struct SceneObj *unk80;
    struct SceneObj *unk84;
};

struct SceneSpriteBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
};

extern struct SceneWorld *gWorld;

void sprite_set_action(struct SceneObj *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void place_targets(struct SceneObj *obj, s32 x, s32 y, s32 z, s32 w);
void set_motion_start(struct SceneObj *obj, u32 speed);
u8 step_motion(struct SceneObj *obj);
void sound_stop_song(u32 song);
void effect_spawn_at(u32 part, s32 x, s32 y, s32 z, struct SceneObj *obj);
void obj_release(struct SceneObj *obj);
u32 lookup_link_slot(struct SceneObj *obj);
void partner_link_update(void *a, struct SceneObj *b, u32 flags);
void obj_list_push_default(struct SceneObj *obj);
void obj_list_remove(struct SceneObj *obj);
void effect_from_table_obj(struct SceneObj *obj, s32 index);
void obj_link_flag_set(struct SceneObj *obj);
void obj_phase_wait_idle(struct SceneObj *obj);
void obj_anim_mode5_timer3(struct SceneObj *obj);
u32 lookup_slot(struct SceneObj *obj, struct SceneObj *other);
void set_step_and_offsets(struct SceneObj *obj, u32 step, u32 count);
extern u32 gNodeChainStepTable[];
extern u32 gNodeChainSceneScale[];
extern u16 gNodeChainSpriteScale[];
struct SceneObj *obj_spawn_linked(struct SceneObj *parent, u32 kind, u32 value);
u32 mt19937_next(void);
u32 rand_below(u32 range, u32 seed);
extern u16 gPhaseLevelTable[];
extern const u16 gPhaseChanceTable[];
extern u16 gWaveSlotTable[];
s32 parabola_height(s32 t, s32 v, s32 s, s32 h);
void obj_place_at_slot_offset(struct SceneObj *obj);
void resolve_contact_action(struct SceneObj *a, struct SceneObj *b, s32 c, s32 d, u32 e);

void obj_wave_step_b(struct SceneObj *obj);
void obj_update_orbit_pos(struct SceneObj *obj);
void obj_countdown_then_place(struct SceneObj *obj);
void obj_anim6_spawn_child(struct SceneObj *obj);
void obj_random_chance_or_wait(struct SceneObj *obj);
void obj_spawn_and_place_part(struct SceneObj *obj);
void obj_place_by_owner_kind(struct SceneObj *obj);
u32 obj_lookup_slot_or_place(struct SceneObj *obj, struct SceneObj *other);
void obj_anim_c_link_pair(struct SceneObj *obj);
void obj_wait_blend_then_detach(struct SceneObj *obj);
void obj_wait_scene_b4_then_anim4(struct SceneObj *obj);
void obj_spawn_two_linked(struct SceneObj *obj, void *other, s32 x, s32 y, s32 a, s32 b, void *cb);
void obj_set_motion_from_keys(struct SceneObj *obj, u32 speed, u32 b);
u32 clamp_reflect_offsets(s32 *outA, s32 *outB, s32 lo, s32 hi, s32 v);
u32 obj_blend_position(struct SceneObj *obj);
void obj_start_anim4_if_active(struct SceneObj *obj);
void obj_wait_scene_mode(struct SceneObj *obj);
void obj_place_owner_target_a(struct SceneObj *obj);
void obj_place_owner_target_b(struct SceneObj *obj);
void obj_anim_d_if_timer(struct SceneObj *obj);
void obj_phase_countdown(struct SceneObj *obj);
void obj_place_scene_target(struct SceneObj *obj);
void obj_link_owner_part(struct SceneObj *obj);
void obj_anim_d_if_active(struct SceneObj *obj);
void obj_anim1_for_slot(struct SceneObj *obj);
void world_set_link_callback(void (*cb)(struct SceneObj *obj));
u32 obj_link_or_cancel(struct SceneObj *obj);
u32 callback_return_0(struct SceneObj *obj);
void obj_start_scene_move(struct SceneObj *obj);
u32 sprite_state_pair_c(struct SceneObj *obj);
u32 obj_start_stored_xy(struct SceneObj *obj);
u32 obj_start_anim9(struct SceneObj *obj);
void obj_timer_anim5(struct SceneObj *obj);
void obj_anim_stop_timer_up(struct SceneObj *obj);
void obj_place_fixed_a(struct SceneObj *obj);
void obj_release_when_idle_a(struct SceneObj *obj);
void obj_anim_e_if_active(struct SceneObj *obj);
void obj_place_stored_xy(struct SceneObj *obj);
void callback_noop(struct SceneObj *obj);
void obj_place_scene_anim_c(struct SceneObj *obj);
void obj_idle_anim_b_part(struct SceneObj *obj);
void obj_anim9_slot_value(struct SceneObj *obj);
void obj_anim6_owner_flag(struct SceneObj *obj);
void obj_place_scene_hold(struct SceneObj *obj);
void obj_idle_anim_b(struct SceneObj *obj);
void obj_idle_anim_3(struct SceneObj *obj);
void obj_detach_from_scene(struct SceneObj *obj);
void obj_release_when_idle_c(struct SceneObj *obj);
void obj_wait_world_then_flags(struct SceneObj *obj);
void obj_move_toward_owner(struct SceneObj *obj);
void obj_release_when_idle_b(struct SceneObj *obj);
void obj_place_part_timer(struct SceneObj *obj);
void obj_set_scene_state(struct SceneObj *obj);
void obj_track_scene_part(struct SceneObj *obj);
void obj_timer_anim_6(struct SceneObj *obj);
void obj_place_part_mode_anim7(struct SceneObj *obj);
void obj_scene_move_or_stop(struct SceneObj *obj);

/* One step of obj's motion: progress (unk7E, 0 to 0x4000) grows by stepX * stepY / 0x100 and the
   position moves from the start point (low halves of unk84/88/8C, pixels) to the end point (high
   halves), y on a parabola (parabola_height) when orbitAngle is set. Past 0x3FFF obj snaps to the
   end point, gets flag 0x79 bit 5 (motion done) and 0 is returned; 1 while it is still moving. */
u32 obj_blend_position(struct SceneObj *obj)
{
    s32 prev;
    s32 progress;

    prev = *(s16 *)&obj->unk7E;
    progress = prev + (obj->stepX * obj->stepY) / 0x100;
    obj->timer = *(u16 *)&obj->unk7E;
    *(s16 *)&obj->unk7E = progress;
    if (progress <= 0x3FFF)
    {
        /* end * t + start * (1 - t), to 1/0x100 pixels */
        obj->dispX = ((obj->unk84 >> 16) * progress + (s16)obj->unk84 * (0x4000 - progress)) / 0x40;
        obj->dispZ = ((obj->unk8C >> 16) * progress + (s16)obj->unk8C * (0x4000 - progress)) / 0x40;
        if (obj->orbitAngle == 0)
        {
            obj->dispY = ((obj->unk88 >> 16) * progress + (s16)obj->unk88 * (0x4000 - progress)) / 0x40;
        }
        else
        {
            obj->dispY = parabola_height(progress, obj->unk94, obj->orbitAngle, (s16)obj->unk92 << 8);
        }
        return 1;
    }
    obj->dispX = (s16)(obj->unk84 >> 16) << 8;
    obj->dispY = (s16)(obj->unk88 >> 16) << 8;
    obj->dispZ = (s16)(obj->unk8C >> 16) << 8;
    ((struct SceneFlag79Bits *)&obj->flags79)->bit5 = 1;
    return 0;
}


/* If the object's sprite is active (flags12 bit 3), play action 4 and arm a
 * 32-frame timer; obj_timer_anim5 then plays action 5 when it runs out. */
void obj_start_anim4_if_active(struct SceneObj *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = 0x20;
        obj->state = obj_timer_anim5;
    }
}


/* Waits while the scene's mode byte is nonzero; once it is 0, waits 16 frames and then runs obj_wait_scene_b4_then_anim4. */
void obj_wait_scene_mode(struct SceneObj *obj)
{
    if (obj->data->modeByte == 0)
    {
        obj->timer = 0x10;
        obj->state = obj_wait_scene_b4_then_anim4;
    }
}


/* Places obj at its owner's target point (x and y in whole pixels, z from obj's own position), starts
   the motion from keys 0x380 / 0xA4 and waits in obj_wait_blend_then_detach. The _b variant uses
   motion keys 0x280 / 0x3C. */
void obj_place_owner_target_a(struct SceneObj *obj)
{
    place_targets(obj, obj->owner->data->targetX / 0x100, obj->owner->data->targetY / 0x100, obj->posZ / 0x100, 0x100);
    obj_set_motion_from_keys(obj, 0x380, 0xA4);
    obj->state = obj_wait_blend_then_detach;
}


/* Places the object at its owner's target point (targets are 8.8 fixed point, so /0x100 gives
 * pixels; the object keeps its own Z), starts a 0x280-speed move of 0x3C frames, and then waits
 * for the blend to finish and detaches. The _a variant moves at 0x380 for 0xA4 frames. */
void obj_place_owner_target_b(struct SceneObj *obj)
{
    place_targets(obj, obj->owner->data->targetX / 0x100, obj->owner->data->targetY / 0x100, obj->posZ / 0x100, 0x100);
    obj_set_motion_from_keys(obj, 0x280, 0x3C);
    obj->state = obj_wait_blend_then_detach;
}


/* While the object's timer is running, switches it to action 0xD, holds the sprite's last frame
 * (mode 1) and moves on to obj_anim_stop_timer_up. Does nothing when the timer is zero. */
void obj_anim_d_if_timer(struct SceneObj *obj)
{
    if (obj->timer != 0)
    {
        sprite_set_action(obj, 0xD, 0, 0);
        ((struct SceneSpriteBits *)&obj->sprite->flags12)->mode = 1;
        obj->state = obj_anim_stop_timer_up;
    }
}


/* Counts the scene object's phase down each frame. Phase 0 spawns effect 0x264C at the object's position (in 0x100 units,
   one unit less in y and z) and restarts the count at 4. Once the object's motion is done (flags79 bit 5), it is
   released and its state cleared. */
void obj_phase_countdown(struct SceneObj *obj)
{
    if (obj->phase == 0)
    {
        effect_spawn_at(0x264C, obj->posX / 0x100, obj->posY / 0x100 - 1, obj->posZ / 0x100 - 1, obj);
        obj->phase = 4;
    }
    obj->phase--;
    step_motion(obj);
    if (obj->flags79 & 0x20)
    {
        obj_release(obj);
        obj->state = 0;
    }
}


/* Once the world's unk40 flag is clear, places the object on the scene's target point (the data's
 * target in pixels), starts its motion and action 2, and hands it on to obj_release_when_idle_a.
 * It also clears slot 0x11B. */
void obj_place_scene_target(struct SceneObj *obj)
{
    if (gWorld->unk40 == 0)
    {
        place_targets(obj, obj->data->targetX / 0x100, obj->data->targetY / 0x100, obj->data->targetZ / 0x100, 0x100);
        set_motion_start(obj, 0x400);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = obj_release_when_idle_a;
        set_slot_value(0x11B, -1);
    }
}


/* Once the object is no longer held, resolves its contact with its owner (code 0x13 when the
 * owner's slot is set, else 0x12), sets its unkB8 timer to 0x1B45 and moves it on to
 * obj_place_scene_target. Plays song 0xAD at its last volume. */
void obj_link_owner_part(struct SceneObj *obj)
{
    if (obj->hold == 0)
    {
        resolve_contact_action(obj->owner, obj, obj->dispX / 0x100, obj->dispZ / 0x100, obj->owner->data->slot != -1 ? 0x13 : 0x12);
        obj->unkB8 = 0x1B45;
        obj->state = obj_place_scene_target;
        set_slot_value(0xAD, -1);
    }
}


/* Once the object's sprite is active (flags12 bit 3), plays action 0xD, sets the sprite's mode to 1 and moves
   on to obj_anim_e_if_active. */
void obj_anim_d_if_active(struct SceneObj *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action(obj, 0xD, 0, 0);
        ((struct SceneSpriteBits *)&obj->sprite->flags12)->mode = 1;
        obj->state = obj_anim_e_if_active;
    }
}


/* Plays action 1 on the scene object with the image that matches its slot (0x2057 unless the slot
 * is -1, which uses 0x2028), then makes the state a no-op. */
void obj_anim1_for_slot(struct SceneObj *obj)
{
    if (-obj->data->slot != 1)
    {
        sprite_set_action(obj, 1, 0x2057, 0);
    }
    else
    {
        sprite_set_action(obj, 1, 0x2028, 0);
    }
    obj->state = callback_noop;
}


/* Sets link54 to callback on the world's two linked objects (unk80 and unk84, if any) that are in motion state 2
 * (bits 1-2 of unk7E); the others keep their callback. */
void world_set_link_callback(void (*callback)(struct SceneObj *obj))
{
    struct SceneObj *linked = gWorld->unk80;
    if ((linked->unk7E & 6) == 2)
    {
        linked->link54 = callback;
    }
    linked = gWorld->unk84;
    if (linked != 0 && (linked->unk7E & 6) == 2)
    {
        linked->link54 = callback;
    }
}


/* Returns the link slot that obj can use. When there is none, obj's state becomes obj_place_scene_anim_c
 * (it is placed in the scene instead) and 0 is returned. */
u32 obj_link_or_cancel(struct SceneObj *obj)
{
    u32 slot = lookup_link_slot(obj);
    if (slot != 0)
    {
        return slot;
    }
    obj->state = obj_place_scene_anim_c;
    return 0;
}


/* Empty callback for a scene object's handler slot: does nothing and returns 0. */
u32 callback_return_0(struct SceneObj *obj)
{
    return 0;
}

/* Starts the scene move: sets the target to the data's target position (16.16 fixed point, so
 * divided by 0x100 to whole pixels), starts the motion at rate 0x300, resets the phase and hands
 * over to obj_idle_anim_b_part. */
void obj_start_scene_move(struct SceneObj *obj)
{
    place_targets(obj, obj->data->targetX / 0x100, obj->data->targetY / 0x100, obj->data->targetZ / 0x100, 0x100);
    set_motion_start(obj, 0x300);
    obj->phase = 0;
    obj->state = obj_idle_anim_b_part;
}


/* State entry: switches the object to obj_place_fixed_a and clears the scene's mode byte
 * (data->modeByte), then returns 1 to go on. */
u32 sprite_state_pair_c(struct SceneObj *obj)
{
    obj->state = obj_place_fixed_a;
    obj->data->modeByte = 0;
    return 1;
}


u32 obj_start_stored_xy(struct SceneObj *obj)
{
    /* Step handler: hands the object over to obj_place_stored_xy at normal speed (0x100). */
    obj->state = obj_place_stored_xy;
    obj->stepY = 0x100;
    return 1;
}


/* Entry step: moves the actor into obj_anim9_slot_value, which plays sprite action 9 and clears slot 0x86. */
u32 obj_start_anim9(struct SceneObj *obj)
{
    obj->state = obj_anim9_slot_value;
    return 1;
}


/* Counts the object's timer down. When it reaches zero, starts animation 5, sets the sprite's mode
 * bits to 1, moves on to obj_anim6_owner_flag and sets slot 0xA3 to -1. */
void obj_timer_anim5(struct SceneObj *obj)
{
    obj->timer--;
    if (obj->timer == 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        ((struct SceneSpriteBits *)&obj->sprite->flags12)->mode = 1;
        obj->state = obj_anim6_owner_flag;
        set_slot_value(0xA3, -1);
    }
}


/* Once the sprite's flag 8 is set (its animation has finished), counts the timer up, stops the
 * sprite's action (-1) and moves the object to obj_place_scene_hold. */
void obj_anim_stop_timer_up(struct SceneObj *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        obj->timer++;
        sprite_set_action(obj, -1, -1, 0);
        obj->state = obj_place_scene_hold;
    }
}


/* Sends obj to the fixed spot (138, 108) at height 0, starts its motion at speed 0x380 and plays
   action 0xA. Then it waits in obj_idle_anim_b and clears slot 0x11B. */
void obj_place_fixed_a(struct SceneObj *obj)
{
    place_targets(obj, 0x8A, 0x6C, 0, 0x100);
    set_motion_start(obj, 0x380);
    sprite_set_action(obj, 0xA, 0, 0);
    obj->state = obj_idle_anim_b;
    set_slot_value(0x11B, -1);
}


/* Steps the object's motion (step_motion returns 1 while it is still moving). Once the motion is done,
   clears the sprite action, drops the state handler and stops song 0x11B. */
void obj_release_when_idle_a(struct SceneObj *obj)
{
    u8 moving = step_motion(obj);
    if (moving == 0)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->state = 0;
        sound_stop_song(0x11B);
    }
}


/* Once the object's sprite is active (flags12 bit 3), plays action 0xE with its default image and moves
 * on to obj_random_chance_or_wait. */
void obj_anim_e_if_active(struct SceneObj *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action(obj, 0xE, 0, 0);
        obj->state = obj_random_chance_or_wait;
    }
}


/* Scene state: places the object at the position stored in its unk9C/unkA0 words, starts its motion
 * at 0x300, plays action 2, sets slot 0x11B to -1, and moves on to obj_idle_anim_3. */
void obj_place_stored_xy(struct SceneObj *obj)
{
    place_targets(obj, obj->unk9C, obj->unkA0, 0, 0x100);
    set_motion_start(obj, 0x300);
    sprite_set_action(obj, 2, 0, 0);
    obj->state = obj_idle_anim_3;
    set_slot_value(0x11B, -1);
}


/* Idle state: does nothing each frame. obj_anim1_for_slot parks the object here after it starts its animation. */
void callback_noop(struct SceneObj *obj)
{
}

/* Scene state: places the object at its data's target point (each coordinate divided by 0x100),
   sets its motion start to 0x300, plays action 0xC, and moves on to obj_release_when_idle_c. */
void obj_place_scene_anim_c(struct SceneObj *obj)
{
    place_targets(obj, obj->data->targetX / 0x100, obj->data->targetY / 0x100, obj->data->targetZ / 0x100, 0x100);
    set_motion_start(obj, 0x300);
    sprite_set_action(obj, 0xC, 0, 0);
    obj->state = obj_release_when_idle_c;
}


/* Once the object's step motion has finished, it switches to action 0xB and spawns effect 0x2689 at its
 * position. The first time it gets here (while the world is not busy) it registers obj_detach_from_scene as
 * the world's link callback, then waits in obj_wait_world_then_flags. */
void obj_idle_anim_b_part(struct SceneObj *obj)
{
    if (step_motion(obj) == 0)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        ((struct SceneSpriteBits *)&obj->sprite->flags12)->mode = 1;
        if (gWorld->unk40 == 0)
        {
            if (obj->phase == 0)
            {
                world_set_link_callback(obj_detach_from_scene);
                obj->phase = 1;
            }
        }
        effect_spawn_at(0x2689, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
        obj->state = obj_wait_world_then_flags;
    }
}


/* Plays sprite animation 9 on obj, switches it to obj_place_at_slot_offset, and plays sound 0x86. */
void obj_anim9_slot_value(struct SceneObj *obj)
{
    sprite_set_action(obj, 9, 0, 0);
    obj->state = obj_place_at_slot_offset;
    set_slot_value(0x86, -1);
}


/* Once the sprite's flags12 bit 3 is set, starts action 6 and sets the sprite's mode to 1. Then sets
 * bit 7 of the owner's unk76 to whether the owner's data key (unkF6) is zero, and moves the object on
 * to obj_move_toward_owner. */
void obj_anim6_owner_flag(struct SceneObj *obj)
{
    struct SceneObj *owner;
    u8 *ownerFlags;
    s32 flag;

    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action(obj, 6, 0, 0);
        ((struct SceneSpriteBits *)&obj->sprite->flags12)->mode = 1;
        owner = obj->owner;
        flag = 0;
        if (owner->data->unkF6 == 0)
        {
            flag = 1;
        }
        ownerFlags = &owner->unk76;
        flag = flag << 7;
        *ownerFlags = (*ownerFlags & 0x7F) | flag;
        obj->state = obj_move_toward_owner;
    }
}


/* If nothing holds this object, place it at its target (the data's targets are 8.8 fixed point,
 * so divide by 0x100 for pixels), start its move, play its action 0xA, and hand it over to
 * obj_release_when_idle_b. */
void obj_place_scene_hold(struct SceneObj *obj)
{
    if (obj->hold == 0)
    {
        place_targets(obj, obj->data->targetX / 0x100, obj->data->targetY / 0x100, obj->data->targetZ / 0x100, 0x100);
        set_motion_start(obj, 0x400);
        sprite_set_action(obj, 0xA, 0, 0);
        obj->state = obj_release_when_idle_b;
        set_slot_value(0x11B, -1);
    }
}


/* Waits for the object's step motion to finish. Then it plays action 0xB, sets the sprite's mode
 * to 1, hands over to obj_anim_c_link_pair and stops song 0x11B (the one obj_place_fixed_a started). */
void obj_idle_anim_b(struct SceneObj *obj)
{
    if (step_motion(obj) == 0)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        ((struct SceneSpriteBits *)&obj->sprite->flags12)->mode = 1;
        obj->state = obj_anim_c_link_pair;
        sound_stop_song(0x11B);
    }
}


/* Idle step 3 of a scene object: while its motion runs it does nothing; once step_motion is done it plays
   sprite action 3, sets the sprite's mode to 1, hands over to obj_place_part_timer and stops song 0x11B. */
void obj_idle_anim_3(struct SceneObj *obj)
{
    if (step_motion(obj) == 0)
    {
        sprite_set_action(obj, 3, 0, 0);
        ((struct SceneSpriteBits *)&obj->sprite->flags12)->mode = 1;
        obj->state = obj_place_part_timer;
        sound_stop_song(0x11B);
    }
}


/* Detaches the object from the scene: stops its sprite action, clears its state and unlinks it from
 * the world's link list (partner_link_update with 0xFF). Also the world's link callback once the
 * world is free (see obj_wait_world_then_flags). */
void obj_detach_from_scene(struct SceneObj *obj)
{
    sprite_set_action(obj, -1, -1, 0);
    obj->state = 0;
    partner_link_update(gWorld->unk58 + 8, obj, 0xFF);
}


/* Steps the object's motion; once the motion has finished, drops its sprite action and state. */
void obj_release_when_idle_c(struct SceneObj *obj)
{
    u8 moving = step_motion(obj);
    if (moving == 0)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->state = 0;
    }
}


/* Waits in the idle-after-motion state. obj->phase bit 0 means obj_detach_from_scene is registered as the
   world's link callback (done once the world is free); bit 1 means the sprite's finished flag (8) was
   seen and action -1 was set. With both set (phase 3), the object clears its state. */
void obj_wait_world_then_flags(struct SceneObj *obj)
{
    if (gWorld->unk40 == 0)
    {
        if (((u8)(obj->phase ^ 1) & 1) != 0)
        {
            world_set_link_callback(obj_detach_from_scene);
            obj->phase |= 1;
        }
    }
    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->phase |= 2;
    }
    if (obj->phase > 2)
    {
        obj->state = 0;
    }
}


/* Follows the owner: while the owner is not flagged 0x80 and is at or above this object, links it to the owner
   (partner_link_update, value 0xFF). When this object's sprite has finished, spawns effect 0x2764 where it is,
   releases it and plays sounds 0x88 and 0xA3. */
void obj_move_toward_owner(struct SceneObj *obj)
{
    struct SceneObj *owner = obj->owner;

    if ((owner->unk76 & 0x80) == 0)
    {
        if (owner->posZ <= obj->posZ)
        {
            partner_link_update(obj, owner, 0xFF);
        }
    }
    if (obj->sprite->flags12 & 8)
    {
        effect_spawn_at(0x2764, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
        obj_release(obj);
        set_slot_value(0x88, -1);
        set_slot_value(0xA3, -1);
    }
}


/* Steps the object's motion (step_motion returns 1 while it is still moving). Once the motion is done,
   clears the sprite action, drops the state handler and stops song 0x11B. */
void obj_release_when_idle_b(struct SceneObj *obj)
{
    u8 moving = step_motion(obj);
    if (moving == 0)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->state = 0;
        sound_stop_song(0x11B);
    }
}


/* Once the part's sprite has its flag 8 set (its animation has reached the end), the part plays
 * action 4 and spawns effect 0x2700 at its own tile position (positions are 8.8 fixed point, so
 * they divide by 0x100). Then it starts counting down in obj_countdown_then_place and sets slot
 * 0x116 to -1. */
void obj_place_part_timer(struct SceneObj *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action(obj, 4, 0, 0);
        effect_spawn_at(0x2700, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
        obj->timer = 0;
        obj->phase = 4;
        obj->state = obj_countdown_then_place;
        set_slot_value(0x116, -1);
    }
}


/* Starts obj's move (speed 0x100, action 0x19) to a spot beside its owner's target position:
 * 0x2E pixels right and 2 up when obj's data modeByte is set, 0x40 pixels right otherwise.
 * The spot's x is kept in unkAE, and obj_track_scene_part runs the move. */
void obj_set_scene_state(struct SceneObj *obj)
{
    struct SceneData *ownerData;

    ownerData = obj->owner->data;
    if (obj->data->modeByte != 0)
    {
        obj->unkAE = ownerData->targetX / 0x100 + 0x2E;
        place_targets(obj, ownerData->targetX / 0x100 + 0x2E, ownerData->targetY / 0x100 - 2, ownerData->targetZ / 0x100, 0x100);
    }
    else
    {
        obj->unkAE = ownerData->targetX / 0x100 + 0x40;
        place_targets(obj, ownerData->targetX / 0x100 + 0x40, ownerData->targetY / 0x100, ownerData->targetZ / 0x100, 0x100);
    }
    set_motion_start(obj, 0x100);
    sprite_set_action(obj, 0x19, 0, 0);
    obj->phase = 0;
    obj->state = obj_track_scene_part;
}


/* Runs the move obj_set_scene_state started: while obj's x still differs from its move's packed x
 * (unk84, compared above the low byte), it leaves a trail effect every 10 frames, 0x297A left of
 * the destination x (unkAE) and 0x2971 from there on. When step_motion finishes the move, obj
 * starts action modeByte + 4 and waits in obj_anim_mode5_timer3. */
void obj_track_scene_part(struct SceneObj *obj)
{
    s32 trailEffect;

    if ((obj->unk84 & 0xFFFFFF00) != (obj->posX & 0xFFFFFF00))
    {
        if (obj->phase == 0)
        {
            if (obj->posX / 0x100 < obj->unkAE)
            {
                trailEffect = 0x297A;
            }
            else
            {
                trailEffect = 0x2971;
            }
            effect_spawn_at(trailEffect, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
            obj->phase = 10;
        }
        obj->phase--;
    }
    if (step_motion(obj) == 0)
    {
        sprite_set_action(obj, obj->data->modeByte + 4, 0, 0);
        ((struct SceneSpriteBits *)&obj->sprite->flags12)->mode = 1;
        obj->state = obj_anim_mode5_timer3;
    }
}


/* Once the sprite's animation has finished, counts the timer down. At zero it starts animation 6 for the object's mode, spawns the matching effect (0x18A6, or 0x18BA when mode is not 0), stops song 0x8A, sets slot 0x119 and moves on to obj_place_part_mode_anim7. */
void obj_timer_anim_6(struct SceneObj *obj)
{
    s32 modeByte;
    s32 effectId;

    if (obj->sprite->flags12 & 8)
    {
        obj->timer--;
        if (obj->timer == 0)
        {
            sprite_set_action(obj, obj->data->modeByte + 6, 0, 0);
            ((struct SceneSpriteBits *)&obj->sprite->flags12)->mode = 1;
            obj->sprite->unk20 = 6;
            modeByte = obj->data->modeByte;
            effectId = 0x18A6;
            if (modeByte != 0)
            {
                effectId += 0x14;
            }
            effect_from_table_obj(obj, effectId);
            obj->callback60 = obj_link_flag_set;
            obj->state = obj_place_part_mode_anim7;
            sound_stop_song(0x8A);
            set_slot_value(0x119, -1);
        }
    }
}


/* Scene object after obj_timer_anim_6, once its sprite is shown (flags12 bit 3): plays action
 * modeByte + 7, spawns effect 0x27F5 at its position (0x2803 when modeByte is set), clears slot 0x55
 * and goes on to obj_scene_move_or_stop. */
void obj_place_part_mode_anim7(struct SceneObj *obj)
{
    s32 mode;
    s32 effect;

    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action(obj, obj->data->modeByte + 7, 0, 0);
        ((struct SceneSpriteBits *)&obj->sprite->flags12)->mode = 1;
        obj->sprite->unk20 = 0x10;
        mode = obj->data->modeByte;
        effect = 0x27F5;
        if (mode != 0)
        {
            effect += 0xE;
        }
        effect_spawn_at(effect, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
        obj->state = obj_scene_move_or_stop;
        set_slot_value(0x55, -1);
    }
}


/*
 * When the sprite's flags12 has 0x08 set: if unk9C is set, the object moves to its data's
 * target (rounded to whole pixels, scale 0x100) at speed 0x200 with action 0x19 and waits in
 * obj_phase_wait_idle. Otherwise it stops (action -1) and clears its state.
 */
void obj_scene_move_or_stop(struct SceneObj *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        if (obj->unk9C != 0)
        {
            place_targets(obj, obj->data->targetX / 0x100, obj->data->targetY / 0x100, obj->data->targetZ / 0x100, 0x100);
            set_motion_start(obj, 0x200);
            sprite_set_action(obj, 0x19, 0, 0);
            obj->phase = 0;
            obj->state = obj_phase_wait_idle;
        }
        else
        {
            sprite_set_action(obj, -1, -1, 0);
            obj->state = 0;
        }
    }
}
