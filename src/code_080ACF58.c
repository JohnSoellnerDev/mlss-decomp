#include "global.h"
#include "ram_routines.h"

struct HeroSprite
{
    u8 filler0[0x06];
    u16 scale;
    u8 filler08[0x11 - 0x08];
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

struct HeroFlagBits
{
    u8 unk0 : 5;
    u8 active : 1;
    u8 unk6 : 2;
};

struct HeroSpriteBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
};

struct HeroSpriteFlag4Bits
{
    u8 unk0 : 4;
    u8 bit4 : 1;
    u8 unk5 : 3;
};

struct HeroCcBits
{
    u8 low : 7;
    u8 high : 1;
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
    s16 flagsF6;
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
    u8 filler30[0x38 - 0x30];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x47 - 0x44];
    s8 unk47;
    u8 filler48[0x4C - 0x48];
    void (*state)(struct HeroBody *);
    u32 unk50;
    u8 filler54[0x6C - 0x54];
    void *anim;
    u8 filler70[0x76 - 0x70];
    u8 mode;
    u8 filler77[0x79 - 0x77];
    u8 flags;
    u16 rate;
    u16 frame;
    s16 progress;
    u8 filler80[0x84 - 0x80];
    struct HeroSpan span;
    u8 filler88[0x92 - 0x88];
    u16 height;
    u8 filler94[0xAC - 0x94];
    s16 step;
    u16 timer;
    u8 filler0B0[0xC3 - 0xB0];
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
    u8 filler0B[0x0E - 0x0B];
    u8 enableByte;
    u8 filler0F[0x70 - 0x0F];
    struct Hero *heroA;
    struct Hero *heroB;
    u8 filler78[0x24C - 0x78];
    void *trackedObj;
};

extern struct World *gWorld;
extern u8 *gParty;

void state_stack_advance_progress(struct HeroBody *body);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void step_motion(struct HeroBody *body);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_start(struct HeroBody *body, u32 speed);
void enter_finish_rebuild(struct HeroBody *body);
void schedule_pose_task(struct HeroBody *obj);
void set_motion_speed_aux(struct HeroBody *body, u32 speed, u32 aux);
void set_motion_offsets(struct HeroBody *body, u32 offsets);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct HeroBody *owner);
u32 find_frame_entry(struct HeroBody *obj, u32 index);
s32 resolve_contact_action(struct HeroBody *body, struct HeroBody *partner, u32 a, u32 b, u32 cb);
void obj_slot_update(struct HeroBody *obj);

void hero_a_active_copy_pos_fx(struct HeroBody *body);
void hero_a_step_16_b_idle_alt(struct HeroBody *body);
void hero_b_active_place_at_a_pose(struct HeroBody *body);

void hero_a_link_to_partner_fx(struct HeroBody *body);
void hero_a_active_set_targets(struct HeroBody *body);
void hero_a_active_fx_mirror(struct HeroBody *body);
void hero_pair_place_finish_sprite(struct HeroBody *body);
void hero_a_on_partner(struct HeroBody *body);
void hero_a_active_step_12(struct HeroBody *body);
void hero_a_active_follow_b_aux(struct HeroBody *body);
void hero_a_step_threshold_c16c(struct HeroBody *body);
void hero_a_sprite_set_targets(struct HeroBody *body);
void hero_a_step_stage_fx(struct HeroBody *body);
void active_targets_hero_pair_place_finish_b(struct HeroBody *body);

void hero_b_pose_anim(struct HeroBody *body);
void noop_state_080acec0(struct HeroBody *body);
void hero_b_on_object(struct HeroBody *body);

s32 obj_last_x(void *obj);
s32 obj_last_y(void *obj);
void hero_a_stop_anim(struct HeroBody *body);

static inline void *tracked_obj(void)
{
    return gWorld->trackedObj;
}

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/*
 * Hero state: the heroes reached the tracked object. Copies two party flags
 * (bit 13 and bit 31 of the party word at +8) into the top two bits of the
 * world's mode byte and clears slot 0x53. Each hero whose mode is 2 or 4 is
 * sent to a spot below the tracked object (hero B at +0x50, hero A at +0x28
 * in X, both +0x6E in Y), plays action 0x2002 (no pose) or 0x204F and faces
 * along its span; hero B then drops its state and rebuilds. This body then
 * waits in hero_a_stop_anim.
 */
void hero_b_on_object(struct HeroBody *body)
{
    struct World *world;
    struct HeroBody *bodyA;
    struct HeroBody *bodyB;
    s16 *span;
    u32 fieldLow;
    u32 fieldHigh;
    u8 flagBit13;
    u32 flagBit31;
    u32 modeBits;

    gWorld->enableByte = 1;
    world = gWorld;
    flagBit13 = ((*(u32 *)(gParty + 8) << 14) >> 27) & 1;
    fieldLow = gParty[0xB] >> 6;
    fieldHigh = gParty[0xC];
    flagBit31 = ((((fieldHigh & 0xF) << 2) | fieldLow) >> 1) & 1;
    modeBits = (flagBit13 + (flagBit31 << 1)) << 6;
    world->modeByte = (world->modeByte & 0x3F) | modeBits;
    bodyA = &gWorld->heroA->body;
    bodyB = &gWorld->heroB->body;
    set_slot_value(0x53, -1);

    /* hero B: walk to the object, play the arrive action and rebuild */
    if (HERO_MODE_ACTIVE(bodyB->mode))
    {
        place_targets(bodyB, (s16)obj_last_x(tracked_obj()) + 0x50, (s16)obj_last_y(tracked_obj()) + 0x6E, 0, -1);
        set_motion_start(bodyB, 0x200);
    }
    if (HERO_MODE_ACTIVE(bodyB->mode))
    {
        if (bodyB->data->poseIndex == -1)
            sprite_set_action(bodyB, 0, 0x2002, 0);
        else
            sprite_set_action(bodyB, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&bodyB->sprite->mirror)->flip = (span = (s16 *)&bodyB->span)[0] >= span[1];
        ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
    }
    if (HERO_MODE_ACTIVE(bodyB->mode))
    {
        bodyB->state = 0;
        enter_finish_rebuild(bodyB);
    }

    /* hero A: walk to the object and play the arrive action */
    if (HERO_MODE_ACTIVE(bodyA->mode))
    {
        place_targets(bodyA, (s16)obj_last_x(tracked_obj()) + 0x28, (s16)obj_last_y(tracked_obj()) + 0x6E, 0, -1);
        set_motion_start(bodyA, 0x200);
    }
    if (HERO_MODE_ACTIVE(bodyA->mode))
    {
        if (bodyA->data->poseIndex == -1)
            sprite_set_action(bodyA, 0, 0x2002, 0);
        else
            sprite_set_action(bodyA, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&bodyA->sprite->mirror)->flip = (span = (s16 *)&bodyA->span)[0] >= span[1];
        ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 0;
    }
    body->state = hero_a_stop_anim;
}
