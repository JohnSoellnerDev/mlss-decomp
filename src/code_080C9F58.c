#include "global.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_span.h"
#include "struct/world.h"
#include "struct/hero_body.h"

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
};

extern struct World *gWorld;

void set_slot_value(u32 id, s32 value);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 z, struct HeroBody *owner);

void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_offsets(struct HeroBody *body, u32 value);
void step_motion(struct HeroBody *body);
void resolve_contact_action(struct HeroBody *a, struct HeroBody *b, u32 c, u32 d, u32 e);
void hero_pair_pose_a_anim(struct HeroBody *body);

/* State step for hero A: moves along its motion. Once the progress passes the turn point
   motionY / motionX (0x4000 = whole step) it switches to action 6, and when the motion ends
   (flags bit 5) it clears slot 0x2E, switches to action 8, spawns effect 0x33 at its position
   and the next state is hero_pair_pose_a_anim. */
void hero_a_step_range_pose_fx(struct HeroBody *body)
{
    struct Hero *heroA;
    struct HeroBody *bodyA;
    s32 reached;
    register s32 turnPoint asm("r2");
    s32 progress;
    s32 motionX;
    s32 motionY;

    heroA = gWorld->heroA;
    bodyA = &heroA->body;
    step_motion(bodyA);
    motionX = (s32)heroA->body.arcSpeed;
    motionY = (s32)heroA->body.unk98;
    turnPoint = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(motionY << 14, motionX);
    if (heroA->body.step <= turnPoint)
    {
        progress = heroA->body.progress;
        reached = 1;
        if (progress >= turnPoint)
            goto done;
    }
    reached = 0;
done:
    if (reached)
    {
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            if (bodyA->data->poseIndex == -1)
            {
                sprite_set_action(bodyA, 6, 0x2000, 0);
            }
            else
            {
                sprite_set_action(bodyA, 6, 0x204D, 0);
            }
            ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 1;
        }
    }
    if (bodyA->flags & 0x20)
    {
        set_slot_value(0x2E, -1);
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            sprite_set_action(bodyA, 8, 0x2000, 0);
            ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 1;
        }
        effect_spawn_at(0x33, bodyA->posX / 0x100, bodyA->posY / 0x100, bodyA->posZ / 0x100, bodyA);
        body->state = hero_pair_pose_a_anim;
    }
}
