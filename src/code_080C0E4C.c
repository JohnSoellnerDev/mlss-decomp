#include "global.h"
#include "ram_routines.h"

/* HeroSprite.flags: the current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8

#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

struct HeroSprite
{
    u8 filler0[0x11];
    u8 mirror;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 frame;
};

struct HeroMirrorBits
{
    u8 unk0 : 6;
    u8 flip : 1;
    u8 unk7 : 1;
};

struct HeroSpriteBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
};

struct HeroSpan
{
    s16 a;
    s16 b;
};

struct HeroData
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler0E4[0xEC - 0xE4];
    s16 poseIndex;
    u8 filler0EE[0x111 - 0xEE];
    u8 flags111;
    u8 filler112[0x114 - 0x112];
    u32 poseValue;
    u8 filler118[0x11E - 0x118];
    u16 flags11E;
};

struct HeroBody
{
    u8 filler0[0x08];
    struct HeroSprite *sprite;
    u8 filler0C[0x10 - 0x0C];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler1C[0x24 - 0x1C];
    u16 count;
    u8 filler26[0x28 - 0x26];
    struct HeroData *data;
    struct HeroBody *partner;
    u8 filler30[0x38 - 0x30];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct HeroBody *);
    u32 unk50;
    u8 filler54[0x6C - 0x54];
    void *anim;
    u8 filler70[0x74 - 0x70];
    u8 unk74;
    u8 unk75;
    u8 mode;
    u8 filler77[0x79 - 0x77];
    u8 flags;
    u16 rate;
    u16 frame;
    s16 progress;
    u8 filler80[0x84 - 0x80];
    struct HeroSpan span;
    u8 filler88[0x92 - 0x88];
    u16 unk92;
    u32 wideLo;
    u32 wideHi;
    u8 filler9C[0xA8 - 0x9C];
    u32 link;
    s16 step;
    u16 timer;
    s16 randX;
    s16 randY;
    u8 filler0B4[0xC3 - 0xB4];
    s8 ofsX;
    s8 ofsY;
    s8 ofsZ;
    u8 filler0C6[0xCA - 0xC6];
    u16 scale;
    u8 cc;
};

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
};

struct World
{
    u8 filler0[0x0A];
    u8 modeByte;
    u8 filler0B[0x70 - 0x0B];
    struct Hero *heroA;
    struct Hero *heroB;
    u8 filler78[0x2BF - 0x78];
    u8 byte2BF;
};

extern struct World *gWorld;

void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void step_motion(struct HeroBody *body);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void enter_finish_rebuild(struct HeroBody *body);
void set_motion_start(struct HeroBody *body, u32 speed);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct HeroBody *owner);
void owner_take_link_state(struct HeroBody *body);
void hero_b_shift_place_pose_next(struct HeroBody *body);
void hero_b_place_last_pose(struct HeroBody *body);
void hero_a_sprite_place_partner(struct HeroBody *body);
void hero_pair_place_finish_a_sprite(struct HeroBody *body);
void hero_b_sprite_place_mirror(struct HeroBody *body);
void hero_pair_place_finish_b_sprite(struct HeroBody *body);

/* Once hero A's sprite is visible, walks hero A back to its home spot (its data's target, in 1/256
   pixels), gives it its idle action facing along its span, and clears its state to enter the finish
   rebuild. */
void hero_a_visible_place_finish(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;
    struct HeroData *data;
    struct HeroSprite *sprite;
    struct HeroSpan *span;
    s32 x;
    s32 y;
    s32 h;

    if ((body_a->sprite->flags & 8) != 0)
    {
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            data = body_a->data;
            x = data->targetX / 0x100;
            y = data->targetY / 0x100;
            h = data->targetH / 0x100;
            place_targets(body_a, x, y, h, -1);
            set_motion_start(body_a, 0x400);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->data->poseIndex == -1)
                sprite_set_action(body_a, 0, 0x2002, 0);
            else
                sprite_set_action(body_a, 0, 0x204F, 0);
            sprite = body_a->sprite;
            {
                s32 flip = 0;
                span = &body_a->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            body_a->state = NULL;
            enter_finish_rebuild(body_a);
        }
    }
}

/* Steps hero B's motion. When it ends, the partner link is released and each hero in turn walks back
   to its home spot (its data's target, in 1/256 pixels), takes its idle action facing along its span,
   and clears its state to enter the finish rebuild. */
void hero_b_active_place_and_finish(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;
    struct HeroData *data;
    struct HeroSprite *sprite;
    struct HeroSpan *span;
    s32 x;
    s32 y;
    s32 h;

    step_motion(body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        set_slot_value(0x2E, -1);
        partner->link = 0;
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            data = body_b->data;
            x = data->targetX / 0x100;
            y = data->targetY / 0x100;
            h = data->targetH / 0x100;
            place_targets(body_b, x, y, h, -1);
            set_motion_start(body_b, 0x400);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->data->poseIndex == -1)
                sprite_set_action(body_b, 0, 0x2002, 0);
            else
                sprite_set_action(body_b, 0, 0x204F, 0);
            sprite = body_b->sprite;
            {
                s32 flip = 0;
                span = &body_b->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->state = NULL;
            enter_finish_rebuild(body_b);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            data = body_a->data;
            x = data->targetX / 0x100;
            y = data->targetY / 0x100;
            h = data->targetH / 0x100;
            place_targets(body_a, x, y, h, -1);
            set_motion_start(body_a, 0x400);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->data->poseIndex == -1)
                sprite_set_action(body_a, 0, 0x2002, 0);
            else
                sprite_set_action(body_a, 0, 0x204F, 0);
            sprite = body_a->sprite;
            {
                s32 flip = 0;
                span = &body_a->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            body_a->state = NULL;
            enter_finish_rebuild(body_a);
        }
    }
}

/* If hero B is active, starts its animation 0xF and holds the last frame; then the body moves on to
 * hero_b_shift_place_pose_next. */
void hero_b_start_anim_f(struct HeroBody *body)
{
    struct HeroBody *hero_b = &gWorld->heroB->body;

    if (HERO_MODE_ACTIVE(hero_b->mode))
    {
        sprite_set_action(hero_b, 0xF, 0x2062, 0);
        ((struct HeroSpriteBits *)&hero_b->sprite->flags)->mode = 1;
    }
    body->state = hero_b_shift_place_pose_next;
}

/* One step of a hero's end-of-action state: steps its motion, and once its flags bit 5 is set the
 * body clears its own state and hands its partner over to owner_take_link_state. */
void step_end_and_partner_next(struct HeroBody *body)
{
    struct HeroBody *partner = body->partner;

    step_motion(body);
    if ((body->flags & 0x20) != 0)
    {
        body->state = 0;
        partner->state = owner_take_link_state;
    }
}

/* Waits for hero B's current animation to finish. Then, if hero B is in mode 2 or 4 (active),
 * it takes sprite action 0xE with image 0x2062 and drops out of its sprite mode, and this
 * hero moves on to hero_b_place_last_pose. */
void hero_b_wait_visible_anim_e(struct HeroBody *body)
{
    struct HeroBody *body_b = &gWorld->heroB->body;

    if ((body_b->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action(body_b, 0xE, 0x2062, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        body->state = hero_b_place_last_pose;
    }
}

/* Hero B's closing effect: sets slot 0x2E to -1, spawns effect 0x1E at hero B's position in whole
 * pixels, and clears its state so the body has no further step. */
void hero_b_fx_and_end(struct HeroBody *body)
{
    struct HeroBody *body_b = &gWorld->heroB->body;
    s32 px;
    s32 py;
    s32 pz;

    set_slot_value(0x2E, -1);
    px = body_b->posX;
    if (px < 0)
        px += 0xFF;
    px = px >> 8;
    py = body_b->posY;
    if (py < 0)
        py += 0xFF;
    py = py >> 8;
    pz = body_b->posZ;
    if (pz < 0)
        pz += 0xFF;
    pz = pz >> 8;
    effect_spawn_at(0x1E, px, py, pz, body_b);
    body_b->state = 0;
}

/* Waits for hero A's sprite to become visible (flag 8). Then, if hero A is in mode 2 or 4,
 * plays action 6 and clears the sprite's mode, and hands the body on to
 * hero_pair_place_finish_a_sprite. */
void hero_a_wait_visible_anim_33(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;

    if ((body_a->sprite->flags & 8) != 0)
    {
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action(body_a, 6, 0x2033, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        body->state = hero_pair_place_finish_a_sprite;
    }
}

/* Sets slot 0x38 to -1 through set_slot_value. While hero B is in an active mode, plays action 0xC
 * (animation 0x2062) with sprite mode 1. Then clears hero B's unk74/unk75 offsets and moves
 * this body on to hero_b_sprite_place_mirror. */
void hero_b_anim_c_then_clear(struct HeroBody *body)
{
    struct HeroBody *body_b = &gWorld->heroB->body;

    set_slot_value(0x38, -1);
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        sprite_set_action(body_b, 0xC, 0x2062, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    body_b->unk74 = 0;
    body_b->unk75 = 0;
    body->state = hero_b_sprite_place_mirror;
}

/* Waits until hero A's sprite is visible (flag 8). If hero A's mode is 2 or 4 (mode & 6), it plays action 4 with
   animation 0x2024 and holds the sprite on its last frame. Then the body moves on to hero_a_sprite_place_partner. */
void hero_a_wait_visible_anim_24(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;

    if ((body_a->sprite->flags & 8) != 0)
    {
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action(body_a, 4, 0x2024, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        body->state = hero_a_sprite_place_partner;
    }
}

/* Hero B's active effect: steps its motion and, once flag 0x20 is set (motion finished), sets slot 0x2E
 * to -1, spawns effect 0x1E at its position in whole pixels, and moves this body on to
 * hero_pair_place_finish_b_sprite. */
void hero_b_active_fx(struct HeroBody *body)
{
    struct HeroBody *body_b = &gWorld->heroB->body;
    s32 px;
    s32 py;
    s32 pz;

    step_motion(body_b);
    if ((body_b->flags & 0x20) != 0)
    {
        set_slot_value(0x2E, -1);
        px = body_b->posX;
        if (px < 0)
            px += 0xFF;
        px = px >> 8;
        py = body_b->posY;
        if (py < 0)
            py += 0xFF;
        py = py >> 8;
        pz = body_b->posZ;
        if (pz < 0)
            pz += 0xFF;
        pz = pz >> 8;
        effect_spawn_at(0x1E, px, py, pz, body_b);
        body->state = hero_pair_place_finish_b_sprite;
    }
}
