#include "global.h"
#include "ram_routines.h"

struct HeroSprite
{
    u8 filler0[0x06];
    u16 unk6;
    u8 filler08[0x11 - 0x08];
    u8 mirror;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 frame;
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
    u8 filler0EE[0xF6 - 0xEE];
    s16 unkF6;
    u8 filler0F8[0x111 - 0xF8];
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
    struct HeroBody *next;
    u8 filler34[0x38 - 0x34];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct HeroBody *);
    u32 unk50;
    u8 filler54[0x6C - 0x54];
    void *anim;
    u8 filler70[0x75 - 0x70];
    u8 unk75;
    u8 mode;
    u8 filler77[0x79 - 0x77];
    u8 flags;
    s16 rate;
    u16 frame;
    s16 progress;
    u8 filler80[0x84 - 0x80];
    struct HeroSpan span;
    u8 filler88[0x92 - 0x88];
    u16 height;
    s32 motionX;
    s32 motionY;
    u32 unk9C;
    u8 filler0A0[0xA4 - 0xA0];
    u32 unkA4;
    u8 filler0A8[0xAC - 0xA8];
    s16 step;
    u16 timer;
    s16 jitterX;
    s16 jitterY;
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
    u8 filler0[0x70];
    struct Hero *heroA;
    struct Hero *heroB;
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
    motionX = heroA->body.motionX;
    motionY = heroA->body.motionY;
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
