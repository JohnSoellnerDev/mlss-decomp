#include "global.h"

struct PartSprite
{
    u8 filler0[0xC];
    u16 anim;
    u8 filler0E[0x11 - 0x0E];
    u8 flags11;
    u8 flags12;
    u8 filler13[0x20 - 0x13];
    u8 frame20;
    u8 filler21[0x2C - 0x21];
    s16 unk2C;
};

struct Part
{
    u32 unk4;
    u8 filler8[0x8 - 0x4];
    struct PartSprite *sprite;
    struct SpriteNode *spriteNodes;
    s32 posA;
    s32 posB;
    s32 height;
    u8 filler1C[0x28 - 0x1C];
    struct Part *owner;
    struct Part *link;
    struct Part *next;
    u8 filler34[0x38 - 0x34];
    s32 baseA;
    s32 baseB;
    s32 baseH;
    s32 unk44;
    s32 unk48;
    void (*state)(struct Part *);
    u8 filler50[0x54 - 0x50];
    void (*ownerState)(struct Part *);
    u8 filler58[0x5C - 0x58];
    void *handler5C;
    void *handler60;
    void *handler64;
    void (*callback68)(struct Part *);
    u32 link6C;
    u8 filler70[0x74 - 0x70];
    u8 kind74;
    u8 filler75[0x76 - 0x75];
    u8 flags76;
    u8 flags77;
    u8 flags78;
    u8 flags79;
    u16 step7A;
    u16 size7C;
    struct Part *cand80;
    s32 targetA;
    s32 targetB;
    s32 targetH;
    u8 filler90[0x94 - 0x90];
    s32 stepH;
    u8 filler98[0x9C - 0x98];
    s32 flag9C;
    s32 limA0;
    s32 startA; /* a shot's line start (part_track flies from here to targetA/targetB) */
    s32 startB;
    u16 timer;
    s16 velA;
    s16 velB;
    u16 velH;
    u8 filler0B4[0xD8 - 0xB4];
    s32 unkD8;
    s32 unkDC;
    s32 unkE0;
    u8 filler0E4[0xEC - 0xE4];
    s16 unkEC;
    u8 filler0EE[0x113 - 0xEE];
    u8 flag113;
};

struct SpriteNode
{
    struct SpriteNode *next;
};

struct ObjFlags77
{
    u8 filler0[0x77];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct Flags78Bits
{
    u8 low5 : 5;
    u8 kind : 3;
};

// The spawned child takes over two flag bits of its parent.
static inline void part_child_flags(struct Part *obj, struct Part *child)
{
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
}

void sprite_set_action(void *obj, u32 action, u32 arg, u32 extra);
s32 is_state_busy(void);
void wait_for_index(struct Part *obj);
void sound_stop_song(u32 id);
void set_slot_value(u32 id, s32 value);
void obj_list_push_default(struct Part *obj);
void obj_release(struct Part *obj);
struct Part *obj_spawn(struct Part *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void on_arrive(struct Part *obj);

void part_launch_a(struct Part *obj);
void part_launch_b(struct Part *obj);
void part_wait_ready_8(struct Part *obj);
void part_wait_ready_4(struct Part *obj);
void part_hold_start(struct Part *obj);
void part_hold_from_9c(struct Part *obj);
void part_countdown_b(struct Part *obj);
void part_countdown_a(struct Part *obj);
void part_launch_c(struct Part *obj);
void part_track(struct Part *obj);
u32 part_check_contact(struct Part *obj);
void part_owner_idle_b(struct Part *obj);

/* Settling part: steps its sprite animation, adds the gravity step (stepH) to its vertical
   velocity and moves it by its velocities, and releases it once posA has gone below -0x1000. */
void part_settle(struct Part *obj)
{
    obj->sprite->anim += 0x1200;
    obj->velH += obj->stepH;
    obj->posA += obj->velA;
    obj->posB += obj->velB;
    obj->height += (s16)obj->velH;
    if (obj->posA < -4096)
    {
        obj_release(obj);
    }
}

void part_rest_idle(struct Part *obj)
{
    /* Once the part's sprite reports its idle bit (flags12 bit 3), stop the sprite's motion and wait for the next index. */
    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = wait_for_index;
    }
}

/* Stop state: once the sprite's animation has ended (flags12 bit 3), resets the sprite to action 0 and
 * clears the state so the part does nothing more. */
void part_stop(struct Part *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Once the part's sprite is active (flags12 bit 3), plays action 0 with its default image and moves on
 * to wait_for_index, where the part rests until its index is set. */
void part_rest_idle_b(struct Part *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = wait_for_index;
    }
}

/* Step: switches the part to part_wait_ready_8, which waits for the game state to be free and then plays sprite
 * action 8; returns 1 (step done). */
u32 set_state_part_wait_ready_8(struct Part *obj)
{
    obj->state = part_wait_ready_8;
    return 1;
}

/* Step: switches the part to part_wait_ready_4, which waits for the game state to be free and then plays sprite
   action 4; returns 1 (step done). */
u32 set_state_part_wait_ready_4(struct Part *obj)
{
    obj->state = part_wait_ready_4;
    return 1;
}

/* Wait state of a part set by set_state_part_wait_ready_8: holds until is_state_busy() clears, then
 * plays sprite action 8 and moves on to part_hold_start. */
void part_wait_ready_8(struct Part *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 8, 0, 0);
        obj->state = part_hold_start;
    }
}

/* Once the game state is no longer busy, plays action 4 on the part and moves it on to part_hold_from_9c. */
void part_wait_ready_4(struct Part *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->state = part_hold_from_9c;
    }
}

/* If the part's sprite is active (flags12 bit 3), play action 9 and arm a
 * 60-frame timer; part_countdown_a then plays action 10 and moves on to
 * part_launch_b when it runs out. */
void part_hold_start(struct Part *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action(obj, 9, 0, 0);
        obj->timer = 0x3C;
        obj->state = part_countdown_a;
    }
}

/* Once the part's sprite animation has finished (flags12 bit 3), starts action 5, loads the hold timer
 * from flag9C, clears slot 0xA0 and moves on to part_countdown_b. */
void part_hold_from_9c(struct Part *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->timer = obj->flag9C;
        set_slot_value(0xA0, -1);
        obj->state = part_countdown_b;
    }
}

/* Counts the part's hold timer down; when it runs out, plays action 10, clears slot 0x9F and
 * moves on to part_launch_b. */
void part_countdown_a(struct Part *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        set_slot_value(0x9F, -1);
        obj->state = part_launch_b;
    }
}

/* Counts the part's timer down; when it runs out, plays action 6 and moves on to part_launch_a,
 * which fires the shot. */
void part_countdown_b(struct Part *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->state = part_launch_a;
    }
}

/*
 * Waiting part state while its sprite's flag 8 is set: the sprite's frame counter (frame20) ticks up
 * to 0x20 while the timer runs. When the timer runs out it resets the frame to 0x10, stops song 0x117,
 * plays the closing action (8 when flag9C is set, else 5), clears slot value 0x8C and moves on to
 * part_launch_c.
 */
void part_anim_wait(struct Part *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        obj->timer--;
        if ((s16)obj->timer > 0)
        {
            obj->sprite->frame20 += 1;
            if ((s8)obj->sprite->frame20 > 0x20)
            {
                obj->sprite->frame20 = 0x20;
            }
        }
        else
        {
            obj->sprite->frame20 = 0x10;
            sound_stop_song(0x117);
            if (obj->flag9C == 0)
            {
                sprite_set_action(obj, 5, 0, 0);
            }
            else
            {
                sprite_set_action(obj, 8, 0, 0);
            }
            set_slot_value(0x8C, -1);
            obj->state = part_launch_c;
        }
    }
}

/* Once the wind-up animation is done: plays the throw animation, spawns shot object 0x4135
 * in front of the part (facing taken from its sprite), hooks it into the part's link and
 * aims it from just ahead of the part at the linked target's position, then waits. */
void part_launch_c(struct Part *obj)
{
    struct Part *shot;

    if (obj->sprite->flags12 & 8)
    {
        if (obj->flag9C == 0)
            sprite_set_action(obj, 6, 0, 0);
        else
            sprite_set_action(obj, 9, 0, 0);
        shot = obj_spawn(obj->owner, 0x4135, obj->baseA / 256 - 0x20, obj->baseB / 256 + 5,
                         obj->baseH / 256 + 0x14, ((u32)obj->sprite->flags11 << 25) >> 31, 1);
        obj->next = shot;
        ((struct Flags78Bits *)&shot->flags78)->kind = 1;
        part_child_flags(obj, shot);
        shot->callback68 = on_arrive;
        shot->link6C = obj->link6C;
        shot->link = obj->link;
        obj_list_push_default(shot);
        shot->handler5C = (void *)part_check_contact;
        shot->handler60 = (void *)part_check_contact;
        shot->kind74 = obj->kind74;
        shot->timer = 0;
        shot->flag9C = obj->flag9C;
        shot->limA0 = obj->limA0;
        shot->startA = obj->baseA + 0xFFFFE000;
        shot->startB = obj->baseB + 0x500;
        shot->targetA = obj->link->owner->unkD8;
        shot->targetB = obj->link->owner->unkDC;
        shot->state = part_track;
        shot->velA = 0x280;
        obj->state = part_owner_idle_b;
    }
}
