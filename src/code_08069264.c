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
    u8 filler0E4[0xF6 - 0xE4];
    s16 unkF6;
    u8 filler0F8[0x111 - 0xF8];
    u8 flags111;
};

struct PoseModeBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct ActorFlags79Bits
{
    u8 bit0 : 1;
    u8 low : 2;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 high : 2;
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
    void (*callback)(struct ActorObj *);
    s32 link;
    u8 filler70[0x74 - 0x70];
    u8 byte74;
    u8 filler75[0x77 - 0x75];
    u8 flags77;
    u8 flags78;
    u8 flags79;
    s16 motionStart;
    s16 motionSpeed;
    u8 filler7E[0x80 - 0x7E];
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
void set_slot_value(u32 id, s32 value);
void sound_stop_song(u32 song);
void obj_release(struct ActorObj *obj);
void obj_list_remove(struct ActorObj *obj);
void obj_list_push_default(struct ActorObj *obj);
void start_motion(struct ActorObj *obj);
void wait_for_index(struct ActorObj *obj);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActorObj *owner);
u32 effect_from_table_obj(struct ActorObj *obj, u32 id);
u32 partner_link_update(struct ActorObj *obj, struct ActorObj *partner, u32 mode);
u32 lookup_part(struct ActorObj *obj);
u32 is_state_busy(struct ActorObj *obj);
u32 mt19937_next(void);
extern u32 gUnk_03000E3C;
void obj_timer_wave_state(struct ActorObj *obj);
void actor_start_countdown(struct ActorObj *obj);
void actor_countdown_then_act(struct ActorObj *obj);
void actor_wait_ready_then_jump(struct ActorObj *obj);
void actor_start_entry(struct ActorObj *obj);
u32 actor_link_owner_scroll(struct ActorObj *obj);
u32 actor_lookup_part_then_idle(struct ActorObj *obj);
void actor_slide_left_to_part_x(struct ActorObj *obj);
void actor_fire_event_idle(struct ActorObj *obj);
void actor_action_b_idle(struct ActorObj *obj);
void actor_idle_reset(struct ActorObj *obj);
void actor_move_to_part_x(struct ActorObj *obj);

/* Drifts the actor 2 pixels right (posX is 8.8 fixed point) and releases it once its pixel x goes past 0xFF. */
void part_drift_right(struct ActorObj *obj)
{
    s32 newX = obj->posX + 0x200;

    obj->posX = newX;
    if (newX / 0x100 > 0xFF)
        obj_release(obj);
}

/* While the pose's flag 8 is set, counts the actor's timer down. When it runs out, plays action 0xD (or 0x10 if paramA8 is set) and moves to obj_timer_wave_state. */
void actor_wait_then_action_d(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        s32 timerLeft = --obj->timer << 16;

        if (timerLeft <= 0)
        {
            if (obj->paramA8 == 0)
                sprite_set_action(obj, 0xD, 0, 0);
            else
                sprite_set_action(obj, 0x10, 0, 0);
            obj->state = obj_timer_wave_state;
            obj->timer = 0;
        }
    }
}

/* Variant 0 (paramA8 == 0) hops: targetH is its vertical speed here (0x300 from
   actor_wait_ready_then_jump, less 0x80 a frame) until it lands at height 0; variant 1 just waits
   for its animation to end. Then it plays action 3, starts a move (speed 0x199) to 0x40 px right of
   its owner's part target, plays sound slot 0x81 and goes on in actor_start_countdown. */
void actor_drop_to_ground(struct ActorObj *obj)
{
    s32 variant = obj->paramA8;

    if (variant != 0)
    {
        if (!(obj->pose->flags & 8))
            return;
    }
    else
    {
        obj->posH += obj->targetH;
        obj->targetH -= 0x80;
        if (obj->posH > 0)
            return;
        obj->posH = variant;
    }
    sprite_set_action(obj, 3, 0, 0);
    obj->targetX = obj->owner->part->targetX + 0x4000;
    obj->targetY = obj->owner->part->targetY;
    obj->targetH = obj->posH;
    ((struct ActorFlags79Bits *)&obj->flags79)->bit5 = 1;
    obj->motionSpeed = 0x199;
    obj->motionStart = 0;
    start_motion(obj);
    obj->timer = 0;
    obj->state = actor_start_countdown;
    if (obj->paramA8 == 0)
        set_slot_value(0x81, -1);
    else
        set_slot_value(0x81, -1);
}

/* Scrolls obj left by paramA0 a frame. Every 16 frames it puts up a dust effect (0x1C81). Once obj is
   48 pixels past the left edge, it leaves the object list and is reset to x = 0x10000 (256 px),
   at its part's target height, moving to actor_move_to_part_x. */
void actor_scroll_out_left(struct ActorObj *obj)
{
    s16 ticks = ++obj->timer;

    if (ticks > 0x10)
    {
        effect_spawn_at(0x1C81, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj->timer = 0;
    }
    obj->posX -= obj->paramA0;
    if (obj->posX / 0x100 <= -0x30)
    {
        obj_list_remove(obj);
        obj->posX = 0x10000;
        obj->posY = obj->part->targetY;
        obj->state = actor_move_to_part_x;
    }
}

/* Moves the actor left by paramA0 each frame while it is still right of its part's target X. Every 16
   frames it spawns a puff effect at its base and resets the timer. When it reaches the target X it stops
   the song, plays action 0xC and switches to actor_idle_reset. */
void actor_move_to_part_x(struct ActorObj *obj)
{
    s16 frames = ++obj->timer;

    if (frames > 0x10)
    {
        effect_spawn_at(0x1C81, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj->timer = 0;
    }
    obj->posX -= obj->paramA0;
    if (obj->posX <= obj->part->targetX)
    {
        sound_stop_song(0x11A);
        sprite_set_action(obj, 0xC, 0, 0);
        obj->state = actor_idle_reset;
    }
}

/* Idle state: once the current pose's animation is over (pose flag 0x08, POSE_FLAG_ANIM_DONE), resets the
 * sprite action and goes back to state 0. */
void actor_idle_reset(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Starts the countdown on the first actor (index 0): stops song 0x81, plays
 * sprite action 4 (or 7 when paramA8 is set), loads the countdown from param9C,
 * plays sound 0x88 and moves to actor_countdown_then_act. */
void actor_start_countdown(struct ActorObj *obj)
{
    if (obj->index == 0)
    {
        if (obj->paramA8 == 0)
        {
            sound_stop_song(0x81);
            sprite_set_action(obj, 4, 0, 0);
            obj->timer = obj->param9C;
            set_slot_value(0x88, -1);
        }
        else
        {
            sound_stop_song(0x81);
            sprite_set_action(obj, 7, 0, 0);
            obj->timer = obj->param9C;
            set_slot_value(0x88, -1);
        }
        obj->state = actor_countdown_then_act;
    }
}

/* Init for jump mode 1: sets paramA8 to 1, picks a random wait of 48-77 frames in param9C if none is set yet,
   then waits for the actor to be ready before it jumps (actor_wait_ready_then_jump). Returns 1 (done). */
u32 actor_init_random_wait_mode1(struct ActorObj *obj)
{
    obj->paramA8 = 1;
    if (obj->param9C == 0)
        obj->param9C = mt19937_next() % 30 + 0x30;
    obj->state = actor_wait_ready_then_jump;
    return 1;
}

/* Starts a random wait: clears paramA8 and, if no wait is set yet (param9C), picks one of 48-77
 * frames. The object then waits in actor_wait_ready_then_jump. Returns 1. */
u32 actor_init_random_wait_mode0(struct ActorObj *obj)
{
    obj->paramA8 = 0;
    if (obj->param9C == 0)
        obj->param9C = mt19937_next() % 30 + 0x30;
    obj->state = actor_wait_ready_then_jump;
    return 1;
}

/* Counts the object's timer down one frame; when it runs out, plays action 5 (or 8 when paramA8
   is set) and moves the object to actor_start_entry. */
void actor_countdown_then_act(struct ActorObj *obj)
{
    s32 left = --obj->timer << 16;

    if (left <= 0)
    {
        if (obj->paramA8 == 0)
            sprite_set_action(obj, 5, 0, 0);
        else
            sprite_set_action(obj, 8, 0, 0);
        obj->state = actor_start_entry;
    }
}

/* Waits while the world is busy (is_state_busy). Once it is free, starts the ready action (2), sets the
   jump's target height to 0x300 and moves the actor on to actor_drop_to_ground. */
void actor_wait_ready_then_jump(struct ActorObj *obj)
{
    if (is_state_busy(obj) == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->targetH = 0x300;
        obj->state = actor_drop_to_ground;
    }
}

/* Starts an actor's entry once its pose's animation has played out. paramA8 0 scrolls the actor out to the
 * left after linking it to its owner and looking up the part; any other value slides it left to the part's X. */
void actor_start_entry(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        s32 mode = obj->paramA8;

        if (mode == 0)
        {
            obj->timer = mode;
            sprite_set_action(obj, 6, 0, 0);
            obj->state = actor_scroll_out_left;
            obj_list_push_default(obj);
            obj->handler58 = (void (*)(struct ActorObj *))actor_link_owner_scroll;
            obj->handler5C = (void (*)(struct ActorObj *))actor_lookup_part_then_idle;
            set_slot_value(0x11A, -1);
        }
        else
        {
            sprite_set_action(obj, 9, 0, 0);
            obj->state = actor_slide_left_to_part_x;
        }
    }
}

// Unlinks the actor from its owner (partner link 0xFF), then sets its state to scroll out to the
// left. Returns 0.
u32 actor_link_owner_scroll(struct ActorObj *obj)
{
    partner_link_update(obj, obj->owner, 0xFF);
    obj->state = actor_scroll_out_left;
    return 0;
}

/* Looks up obj's part. If there is none, obj goes to actor_fire_event_idle and 0 is returned. */
u32 actor_lookup_part_then_idle(struct ActorObj *obj)
{
    u32 part = lookup_part(obj);

    if (part == 0)
    {
        obj->state = actor_fire_event_idle;
        return 0;
    }
    return part;
}

/* Slides the actor left by its speed (paramA0) each frame until it reaches the stop point, 0x1600
   right of its owner part's target X. There it snaps to the stop point, plays action 0xA, starts
   effect 0x1608 (kept in gUnk_03000E3C), clears slot 0xAF and goes to actor_action_b_idle. */
void actor_slide_left_to_part_x(struct ActorObj *obj)
{
    s32 stopX;

    obj->posX -= obj->paramA0;
    stopX = obj->owner->part->targetX + 0x1600;
    if (stopX >= obj->posX)
    {
        obj->posX = stopX;
        sprite_set_action(obj, 0xA, 0, 0);
        gUnk_03000E3C = effect_from_table_obj(obj, 0x1608);
        set_slot_value(0xAF, -1);
        obj->state = actor_action_b_idle;
    }
}

/* Stops song 0x11A, then waits for the object's index (wait_for_index). */
void actor_fire_event_idle(struct ActorObj *obj)
{
    sound_stop_song(0x11A);
    obj->state = wait_for_index;
}

/* Once the pose's animation has played out (pose flag 8), plays action 0xB and goes back to
 * wait_for_index. The idle step after actor_slide_left_to_part_x. */
void actor_action_b_idle(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        obj->state = wait_for_index;
    }
}
