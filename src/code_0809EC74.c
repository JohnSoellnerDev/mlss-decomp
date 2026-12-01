#include "global.h"
#include "ram_routines.h"

struct Sprite
{
    u8 filler0[0x11];
    u8 b11;
    u8 flags;
    u8 filler13[0x16 - 0x13];
    u16 key16;
    u8 filler18[0x1E - 0x18];
    u8 b1E;
    u8 filler1F[0x21 - 0x1F];
    u8 state;
};

struct BodyData
{
    u8 filler0[0x10];
    struct Sprite *group;
    u8 filler14[0x34 - 0x14];
    struct Body *member;
    u8 filler38[0x40 - 0x38];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler4C[0xD8 - 0x4C];
    /* limitX, height, targetH: the home spot (x, y, height), 24.8 fixed point */
    s32 limitX;
    s32 height;
    s32 targetH;
    u8 fillerE4[0xEC - 0xE4];
    /* -1 / -2: first / second of a pair of BodyData 0x130 bytes apart; 0: empty */
    s16 pose;
    u8 fillerEE[0xF6 - 0xEE];
    s16 unkF6;
    u8 fillerF8[0x102 - 0xF8];
    s16 unk102;
    s16 unk104;
    u8 filler106[0x10A - 0x106];
    u16 unk10A;
    u16 unk10C;
    u8 unk10E[0x113 - 0x10E];
    u8 unk113;
    u32 unk114;
};

struct Body
{
    u8 filler0[0x4];
    void *unk4;
    struct Sprite *sprite;
    void *unkC;
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler1C[0x28 - 0x1C];
    struct BodyData *data;
    struct Body *partner;
    struct Body *child;
    u8 filler34[0x38 - 0x34];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x4C - 0x44];
    void *state;
    void *unk50;
    void *unk54;
    void *unk58;
    void *unk5C;
    void *unk60;
    u8 filler64[0x68 - 0x64];
    void *unk68;
    u32 unk6C;
    u8 filler70[0x78 - 0x70];
    u8 flags78;
    u8 flags;
    u16 unk7A;
    u16 unk7C;
    u16 unk7E;
    u32 unk80;
    s32 landX;
    s32 landY;
    s32 landZ;
    u8 filler90[0x92 - 0x90];
    u16 unk92;
    u8 filler94[0x9C - 0x94];
    s32 unk9C;
    u32 unkA0;
    u32 unkA4;
    s32 unkA8;
    u16 counter;
    s16 jumpDX;
    s16 jumpDY;
    u16 unkB2;
    u8 fillerB4[0xB8 - 0xB4];
    u16 unkB8;
};

struct Flags78Bits
{
    u8 low5 : 5;
    u8 kind : 3;
};

struct ObjFlags77
{
    u8 filler0[0x77];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

extern struct Body *obj_spawn(struct BodyData *data, s32 kind, s32 x, s32 y, s32 h, s32 a, s32 b);
extern void contact_effect(void);
extern void slot_contact_effect(void);
extern void spawn_hero_children(void);
extern void stop_anim_when_shown(struct Body *body);
extern void companion_jump_land_step_toward_partner(struct Body *body);
extern void obj_list_push_default(struct Body *body);
extern void set_state_when_shown(struct Body *body);
extern void on_arrive(void);
extern s32 step_motion(struct Body *body);
extern void obj_release(struct Body *body);
extern void start_motion(struct Body *body);
extern void sprite_set_action(struct Body *body, s32 action, s32 a, s32 b);
extern void set_slot_value(s32 slot, s32 value);
extern void reset_to_counter_state(struct Body *body);
extern void move_step(s16 *x, s16 *y, s16 *z, s32 dx, s32 dy, s32 dz, s32 speed);
extern void start_timed_motion_if_free(struct Body *body);

/* Advances the body's motion one step; once step_motion reports it has finished (returns 0), the body is released. */
void step_motion_or_remove(struct Body *body)
{
    if ((u8)step_motion(body) == 0)
    {
        obj_release(body);
    }
}

/* Plays action 0xB on the body when its data's unk113 is 0, clears the sprite's mode bits (1-2) and
   leaves the body waiting in stop_anim_when_shown. */
void anim_b_then_wait(struct Body *body)
{
    if (body->data->unk113 == 0)
    {
        s32 bits;
        s32 flags;
        struct Sprite *spr;

        sprite_set_action(body, 0xB, 0, 0);
        spr = body->sprite;
        flags = spr->flags;
        bits = -7;
        bits &= flags;
        spr->flags = bits;
        body->state = (void *)stop_anim_when_shown;
    }
}

/* Part step: hands the body to spawn_hero_children, which spawns the hero's child objects. Returns 1 (step done). */
s32 part_step_spawn_hero_children(struct Body *body)
{
    body->state = (void *)spawn_hero_children;
    return 1;
}

/* Waits until the body's sprite is shown (flag 8), then starts idle action 0 (sprite arg -1) and clears
   the state. */
void stop_anim_when_shown(struct Body *body)
{
    if ((body->sprite->flags & 8) != 0)
    {
        sprite_set_action(body, 0, -1, 0);
        body->state = 0;
    }
}

/* The partner's data is one of a pair (0x130 bytes apart). Sends the body (speed 0x600) to 2 below
   and unkA4 pixels beside the middle of the pair's home spots when both are filled, or to the one
   filled entry's position, at the partner's home height; then starts action 0xF and goes on with
   start_timed_motion_if_free. */
void move_between_poses(struct Body *body)
{
    struct Body *partner = body->partner;
    struct BodyData *data = partner->data;
    struct BodyData *second;
    struct BodyData *first;

    if (data->pose == -1)
    {
        first = data;
        second = (struct BodyData *)((u8 *)data + 0x130);
    }
    else if (data->pose == -2)
    {
        first = (struct BodyData *)((u8 *)data - 0x130);
        second = data;
    }
    if (first->pose != 0)
    {
        if (second->pose != 0)
        {
            body->landX = (first->limitX + second->limitX) / 2 + body->unkA4 * 0x100;
            body->landY = (first->height + second->height) / 2 + 0x200;
        }
        else
        {
            body->landX = first->posX + body->unkA4 * 0x100;
            body->landY = first->posY + 0x200;
        }
    }
    else
    {
        body->landX = second->posX + body->unkA4 * 0x100;
        body->landY = second->posY + 0x200;
    }
    body->landZ = partner->data->targetH;
    *((u8 *)body + 0x79) |= 0x20;
    body->unk7C = 0x600;
    body->unk7A = 0;
    start_motion(body);
    sprite_set_action(body, 0xF, 0, 0);
    body->state = (void *)start_timed_motion_if_free;
}

/* If the body's sprite has flag 8, spawns a child part that jumps toward the partner: the child
 * copies the body's callbacks and flags, its jump speed comes from the distance to the partner, and
 * the body is reset to idle with the child linked to it. */
void spawn_child_part(struct Body *body)
{
    struct Sprite *spr = body->sprite;
    struct Body *child;
    struct Body *partner;
    struct BodyData *partnerData;
    s32 pose;
    s32 minusOne;
    s32 art;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 distance;
    s32 jumpDX;
    s32 span;
    s32 (*divide)(s32, s32);

    if ((spr->flags & 8) != 0)
    {
        pose = body->partner->data->pose;
        minusOne = -1;
        art = 0x4063;
        if (pose == minusOne)
        {
            art--;
        }
        child = obj_spawn(body->data, art,
                          body->targetX / 0x100 - 0xA,
                          body->targetY / 0x100,
                          body->targetZ / 0x100 + 0xD,
                          ((u32)spr->b11 << 25) >> 31, 1);
        body->child = child;
        ((struct Flags78Bits *)&child->flags78)->kind = 1;
        ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)body)->bit6;
        ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)body)->bit5;
        child->state = (void *)companion_jump_land_step_toward_partner;
        child->unk68 = (void *)on_arrive;
        child->unk54 = (void *)reset_to_counter_state;
        child->unk6C = body->unk6C;
        obj_list_push_default(child);
        child->unk5C = (void *)contact_effect;
        child->unk60 = (void *)slot_contact_effect;
        child->unk9C = body->unk9C;
        child->unkA0 = body->unkA0;
        child->unkA4 = body->unkA4;
        child->unkA8 = body->unkA8;
        partner = body->partner;
        child->partner = partner;
        partnerData = partner->data;
        dx = (partnerData->limitX - child->targetX) / 4;
        dy = (partnerData->height - child->targetY) / 4;
        dz = (partnerData->targetH - child->targetZ + 0x800) / 4;
        distance = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy + dz * dz);
        child->jumpDX = body->unk9C;
        jumpDX = child->jumpDX;
        span = jumpDX + (distance << 3);
        divide = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
        child->jumpDY = divide(-jumpDX * jumpDX + span / 2, span);
        set_slot_value(0x89, minusOne);
        sprite_set_action(body, 0x12, 0, 0);
        body->unk6C = 0;
        body->state = 0;
        body->unk68 = 0;
    }
}

/* One frame of a part's jump toward the partner's home spot: adds the acceleration jumpDY to the
   speed jumpDX and places the body that far (move_step) from its target position, in the direction
   of the partner's home spot seen from 0x500 above the data's position. Once the speed has come down
   to -unk9C (the launch speed, negated) it lands: the body inside the data (at +8) takes over unk6C,
   plays action 0x13 and waits in set_state_when_shown, and this part is released. */
void companion_jump_land_step_toward_partner(struct Body *body)
{
    struct BodyData *data = body->data;
    struct Body *partner = body->partner;
    s16 *speed = &body->jumpDX;
    s16 offsetX;
    s16 offsetY;
    s16 offsetZ;
    s32 aimHeight = 0x500;

    *speed += body->jumpDY;
    move_step(&offsetX, &offsetY, &offsetZ,
              partner->data->limitX - data->posX,
              partner->data->height - data->posY,
              partner->data->targetH - (data->posZ + aimHeight),
              *speed);
    body->posX = body->targetX + offsetX;
    body->posY = body->targetY + offsetY;
    body->posZ = body->targetZ + offsetZ;
    if (*speed <= -body->unk9C)
    {
        struct Body *owner = (struct Body *)((u8 *)data + 8);

        owner->state = (void *)set_state_when_shown;
        owner->unk68 = (void *)on_arrive;
        owner->unk6C = body->unk6C;
        sprite_set_action(owner, 0x13, 0, 0);
        body->unk6C = 0;
        obj_release(body);
    }
}
