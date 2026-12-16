#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_mirror_bits.h"
#include "struct/key_state.h"
#include "struct/sprite_node.h"
#include "struct/hero_node.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"

extern struct World *gWorld;

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroBody.flags bit set by state_stack_advance_progress once progress passes 0x3FFF. */
#define HERO_FLAG_PROGRESS_DONE 0x20
extern u8 *gParty;

/* Party record: five 6-bit flag sets from bit 12 of the word at +8; the fourth one straddles
   the two words. */
struct PartyFlags
{
    u8 filler0[0x08];
    u32 unk8 : 12;
    u32 set0 : 6;
    u32 set1 : 6;
    u32 set2 : 6;
    u32 set3 : 6 __attribute__((packed));
    u32 set4 : 6;
};

extern struct KeyState gSys;

void step_motion(struct HeroBody *body);
void set_cur_flags_both(u32 value);
void set_body_part(struct HeroBody *body, u32 art, s32 x, s32 y, u32 extra);
void body_set_pose(u32 art, struct HeroBody *body, s32 x, s32 y);
void obj_free_parts(struct HeroBody *body);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 a, u32 b);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct HeroBody *owner);
void hero_b_sprite_grow_a_place(struct HeroBody *body);

static inline void world_mode_or1(void)
{
    ((struct HeroWorldModeBits *)&gWorld->modeByte)->mode |= 1;
}

/* Step length within x and progress at least x (x clamped to 0..0x7FFF). */
static inline u32 step_reached(struct HeroBody *a, s32 x)
{
    u32 r;
    s32 t;

    if (x < 0)
        x = 0;
    if (x > 0x7FFF)
        x = 0x7FFF;
    if (a->step <= x)
    {
        t = a->progress;
        r = 1;
        if (t >= x)
            goto done;
    }
    r = 0;
done:
    return r;
}

/* Progress at least lo and step length within hi (both clamped, lo at most hi). */
static inline u32 step_in_window(struct HeroBody *a, s32 lo, s32 hi)
{
    u32 r;
    s32 t;

    if (lo < 0)
        lo = 0;
    if (hi < 0)
        hi = 0;
    if (lo > 0x4000)
        lo = 0x4000;
    if (hi > 0x7FFF)
        hi = 0x7FFF;
    if (hi < lo)
        lo = hi;
    if (a->progress >= lo)
    {
        t = a->step;
        r = 1;
        if (t <= hi)
            goto done;
    }
    r = 0;
done:
    return r;
}

/* Window frame values for the three body chains, frame 3 for every listed sprite. */
static inline void frames_win(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x33;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x33;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x33;
        p = p->child;
    }
    p = (struct HeroBody *)gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 3;
        p = p->next;
    }
}

/* Full frame values for the three body chains, frame 0x10 for every listed sprite. */
static inline void frames_full(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->child;
    }
    p = (struct HeroBody *)gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 0x10;
        p = p->next;
    }
}

void state_stack_advance_progress(struct HeroBody *body);
void hero_a_active_anims_pair(struct HeroBody *body);
void hero_a_sprite_place_at_b(struct HeroBody *body);
void hero_a_step_wait_press(struct HeroBody *body);
void hero_a_active_clear_anim(struct HeroBody *body);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_offsets(struct HeroBody *body, u32 offsets);
void set_motion_start(struct HeroBody *body, u32 speed);
void enter_finish_rebuild(struct HeroBody *body);

/* Cutscene step: copies bit 0 of party flag sets 0 and 3 into world mode bits 6-7, then sends
   hero B to 20 px right and 16 px up of its target and hero A to 34 px left and 16 px down of its
   own, each with its pose action (0x2002 with no pose, else 0x204F) and facing along its span.
   Hero B's state ends; the body goes on to hero_a_active_clear_anim. */
void hero_pair_place_then_a_clear(struct HeroBody *body)
{
    struct World *world;
    struct Hero *hero_b;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroData *data;
    s16 *span;
    s32 x;
    s32 y;
    s32 z;
    u8 set0_bit;
    u32 set3_bit;
    u32 mode_bits;

    gWorld->unk0E = 0;
    world = gWorld;
    set0_bit = ((struct PartyFlags *)gParty)->set0 & 1;
    set3_bit = ((struct PartyFlags *)gParty)->set3 & 1;
    mode_bits = (set0_bit + (set3_bit << 1)) << 6;
    world->modeByte = (world->modeByte & 0x3F) | mode_bits;

    body_a = &gWorld->heroA->body;
    hero_b = gWorld->heroB;
    body_b = &hero_b->body;
    set_slot_value(0x53, -1);

    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        data = body_b->data;
        x = data->targetX / 0x100 + 20;
        y = data->targetY / 0x100 - 16;
        z = data->targetH / 0x100;
        place_targets(body_b, x, y, z, -1);
        set_motion_start(body_b, 0x300);
    }

    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        if (body_b->data->poseIndex == -1)
        {
            sprite_set_action(body_b, 0, 0x2002, 0);
        }
        else
        {
            sprite_set_action(body_b, 0, 0x204F, 0);
        }
        ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = (span = &body_b->span.a)[0] >= span[1];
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
        x = data->targetX / 0x100 - 34;
        y = data->targetY / 0x100 + 16;
        z = data->targetH / 0x100;
        place_targets(body_a, x, y, z, -1);
        set_motion_start(body_a, 0x400);
    }

    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        if (body_a->data->poseIndex == -1)
        {
            sprite_set_action(body_a, 0, 0x2002, 0);
        }
        else
        {
            sprite_set_action(body_a, 0, 0x204F, 0);
        }
        ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = (span = &body_a->span.a)[0] >= span[1];
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }

    body->state = hero_a_active_clear_anim;
}

/* Idle step: once hero B is idle, hero A (if on the field) restarts its rate and progress and loses its active flag, then hands the body to hero_a_active_anims_pair. */
void hero_a_step_16_b_idle_alt(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;

    if (gWorld->heroB->body.state == 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = hero_a_active_anims_pair;
    }
}

/* Cutscene step: advances hero A's progress; once it is done, plays sound 0x88 (set_slot_value),
   starts action 0 on both heroes that are active (hero A art 0x202F, hero B art 0x205F, sprite
   mode 1) and goes on to hero_a_sprite_place_at_b. */
void hero_a_active_anims_pair(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *body_b = &gWorld->heroB->body;

    state_stack_advance_progress(body_a);
    if ((body_a->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0x88, -1);
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action(body_a, 0, 0x202F, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action(body_b, 0, 0x205F, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body->state = hero_a_sprite_place_at_b;
    }
}

/* Cutscene step: waits for hero A's sprite flag 8, then plays slot 0x2B, puts hero A 12 px above
   hero B's target (plus B's offsets) at height 0x2F with motion 0x466, gives it sprite action
   0x2030, clears its effect flag and press result, and goes on to hero_a_step_wait_press. */
void hero_a_sprite_place_at_b(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct Hero *hero_b;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    s32 x;
    s32 y;
    s32 z;

    hero_a = gWorld->heroA;
    body_a = &hero_a->body;
    hero_b = gWorld->heroB;
    body_b = &hero_b->body;
    if ((body_a->sprite->flags & 8) != 0)
    {
        set_slot_value(0x2B, -1);
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            x = body_b->targetX / 0x100 + body_b->ofsX;
            y = body_b->targetY / 0x100 + body_b->ofsY;
            z = body_b->targetZ / 0x100 + body_b->ofsZ - 12;
            place_targets(body_a, x, y, z, -1);
            {
                u16 height = 0x2F;
                hero_a->body.height = height;
            }
            set_motion_offsets(body_a, 0x466);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action(body_a, 0xE, 0x2030, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        body_a->place = 0;
        body_a->unkAE = body_a->unkAE & 0xFFF;
        body->state = hero_a_step_wait_press;
    }
}

/* Hero A waits for the A button while stepping: frame values at the marks before the end of the
   step, pose 3 on a press inside the window, an effect at the end mark, flags and the sprite
   action at the full step, then the B sprite scale from the height difference. */
void hero_a_step_wait_press(struct HeroBody *body)
{
    struct HeroBody *heroA;
    struct HeroBody *heroB;
    struct HeroBody *partner;
    s32 lead8;
    s32 near;
    s32 full;
    s32 rate;
    s32 end;
    s32 tmode;
    s32 ofs;

    heroA = &gWorld->heroA->body;
    heroB = &gWorld->heroB->body;
    partner = body->partner;
    near = 0x4000;
    full = 0x4000;
    step_motion(heroA);
    rate = (s16)heroA->handle;
    lead8 = near - (rate << 3);
    near -= rate << 2;
    end = (((rate << 1) + rate) << 1) + 0x4000;

    if (heroA->progress < end)
    {
        ((struct HeroFlagBits *)&heroA->flags)->active = 0;
    }

    if ((heroA->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, lead8))
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_win(heroA, heroB, partner);
        else
            frames_full(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroA, near, end))
    {
        set_body_part(heroA, 1, 0x18, 0, 0);
        if ((gSys.unk3E & 1) != 0)
        {
            body_set_pose(3, heroA, 0x2E, 0);
            obj_free_parts(heroA);
            world_mode_or1();
            if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~1) == 0)
            {
                if ((gWorld->flagsC & 8) != 0)
                    frames_full(heroA, heroB, partner);
                else
                    frames_full(heroA, heroB, partner);
                display_flush();
            }
            heroA->unkAE = (heroA->unkAE & 0xFFF) | 0x2000;
        }
    }

    if ((heroA->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, end))
    {
        world_mode_or1();
        heroA->unkAE = (heroA->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(heroA, heroB, partner);
        else
            frames_full(heroA, heroB, partner);
        display_flush();
        obj_free_parts(heroA);
        goto after_zero;
    }

    if (heroA->progress > end)
        goto after_zero;

    if ((gSys.unk3E & 1) == 0)
    {
        if ((gSys.unk3E & 3) == 0)
            goto after_zero;
    }

    world_mode_or1();
    if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~1) != 0)
        goto after_zero;

    heroA->unkAE = (heroA->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(heroA, heroB, partner);
    else
        frames_full(heroA, heroB, partner);
    display_flush();
    obj_free_parts(heroA);
    body_set_pose(6, heroA, 0x2E, 0);

after_zero:
    tmode = heroA->unkAE >> 12;
    if (tmode != 0 && step_in_window(heroA, full, end) && tmode == 2)
    {
        if (heroA->place == 0)
            effect_spawn_at(0x2F7D, heroA->posX / 0x100, heroA->posY / 0x100, heroA->posZ / 0x100, heroA);
        heroA->place = 1;
    }

    if (step_reached(heroA, lead8))
        set_cur_flags_both(0x40000000);
    if (step_reached(heroA, near))
        set_cur_flags_both(0x40000000);
    if (step_reached(heroA, 0x4000))
    {
        set_slot_value(0x7C, -1);
        sprite_set_action(heroA, 1, 0x2030, 0);
        {
            u8 sprFlags = heroA->sprite->flags;
            heroA->sprite->flags = sprFlags | 0x10;
        }
    }

    ofs = heroB->ofsZ - 9;
    if (heroA->posZ < heroA->targetZ && heroA->posZ < heroB->posZ + (ofs << 8))
        heroB->sprite->scale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(heroA->posZ, ofs);

    if ((heroA->flags & 0x20) != 0)
        body->state = hero_b_sprite_grow_a_place;
}
