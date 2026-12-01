#include "global.h"
#include "ram_routines.h"

struct ActorSprite
{
    s16 unk0;
    u8 filler2[0x12 - 0x2];
    u8 flags;
    u8 filler13[0x21 - 0x13];
    u8 kind;
};

struct SpriteFlagBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 bit3 : 1;
    u8 rest : 4;
};

struct ActorBody;

struct SpriteNode
{
    struct SpriteNode *next;
    struct ActorSprite *sprite;
    struct SpriteNode **link;
};

struct ActorFlagBits
{
    u8 low : 5;
    u8 active : 1;
    u8 high : 2;
};

struct ActorData
{
    u8 filler0[0x38];
    struct ActorBody *members;
    u8 filler3C[0xF6 - 0x3C];
    s16 effect;
};

struct ActorBody
{
    u8 filler0[0x04];
    struct SpriteNode *node;
    struct ActorSprite *sprite;
    struct SpriteNode *parts;
    s32 x;
    s32 y;
    s32 z;
    s16 timerA;
    s16 timerB;
    s16 timerC;
    u8 filler22[0x28 - 0x22];
    struct ActorData *data;
    struct ActorBody *partner;
    struct ActorBody *child;
    u8 filler34[0x38 - 0x34];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x45 - 0x44];
    s8 unk45;
    u8 filler46[0x4C - 0x46];
    void (*state)(struct ActorBody *body);
    u32 unk50;
    void (*unk54)(struct ActorBody *body);
    u32 unk58;
    void (*unk5C)(struct ActorBody *body);
    void (*unk60)(struct ActorBody *body);
    u8 filler64[0x6C - 0x64];
    s32 unk6C;
    u8 filler70[0x75 - 0x70];
    u8 index;
    u8 mode;
    u8 filler77;
    u8 unk78;
    u8 flags;
    u16 handle;
    u16 unk7C;
    u16 handleB;
    u8 filler80[0x84 - 0x80];
    s32 baseX;
    s32 baseY;
    u8 filler8C[0x9C - 0x8C];
    u32 timeLink;
    u32 unkA0;
    u32 unkA4;
    s32 link;
    u8 fillerAC[0xAE - 0xAC];
    u16 vspeed;
};

struct Hero
{
    u8 filler0[0x08];
    struct ActorBody body;
};

struct World
{
    u8 filler0[0x70];
    struct Hero *heroA;
    struct Hero *heroB;
    u8 filler78[0x24C - 0x78];
    void *focus;
};

extern struct World *gWorld;

void sprite_set_action(struct ActorBody *body, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void state_stack_advance_progress(struct ActorBody *body);
void rise_anim1(struct ActorBody *body);
void choose_hero_target(struct ActorBody *body);
void start_anim_by_partner(struct ActorBody *body);
struct ActorBody *obj_spawn_linked(struct ActorBody *body, u32 art, struct ActorBody *partner);

/* Once the motion has started (flags bit 5 set), spawns the rising child (art 0x40C2) linked
   to the partner and starts its rise. A body with an effect gives up its handle and active flag,
   then moves on to choose_hero_target. */
void spawn_child_anim(struct ActorBody *body)
{
    struct ActorBody *partner = body->partner;
    struct ActorBody *child;
    void (*riseAnim)(struct ActorBody *body);

    state_stack_advance_progress(body);
    if (body->flags & 0x20)
    {
        child = obj_spawn_linked(body, 0x40C2, partner);
        riseAnim = rise_anim1;
        child->state = riseAnim;
        riseAnim(child);
        if (body->data->effect != 0)
        {
            body->handle = 0x4000;
            body->handleB = 0;
            ((struct ActorFlagBits *)&body->flags)->active = 0;
        }
        body->state = choose_hero_target;
    }
}

/* Once the body's link timer has run out, or its sprite has bit 3 set, clear slot 0x65 and
 * start the follow animation: anim 3 when the partner is hero A, anim 6 otherwise. Either
 * way the sprite's mode is set to 1 and the state becomes start_anim_by_partner. */
void follow_hero_anim(struct ActorBody *body)
{
    struct ActorBody *hero_a = &gWorld->heroA->body;
    struct ActorBody *partner = body->partner;

    if (body->timeLink == 0 || (body->sprite->flags & 0x8))
    {
        set_slot_value(0x65, -1);
        if (partner == hero_a)
        {
            sprite_set_action(body, 3, 0x40BF, 0);
            ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 1;
            body->state = start_anim_by_partner;
        }
        else
        {
            sprite_set_action(body, 6, 0x40BF, 0);
            ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 1;
            body->state = start_anim_by_partner;
        }
    }
}
