#include "global.h"
#include "ram_routines.h"
#include "struct/sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/actor_part.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_cc_bits.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/hero.h"
#include "actor/actor_candidates.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_anim_start.h"
#include "hero/pair_arrive.h"
#include "hero/place_actions.h"
#include "hero/sprite_fx.h"
#include "system/agb_main.h"

extern struct World *gWorld;
extern u8 *gParty;

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroSprite.flags bit set once the sprite's current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8

/* Actor.flags bit the motion steppers set once the body has reached its target. */
#define HERO_FLAG_MOTION_DONE 0x20

/* sprite_set_action ids for a hero standing still, without and with a pose. */
#define HERO_ACTION_STAND 0x2002
#define HERO_ACTION_STAND_POSED 0x204F

u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);

/* Starts the pose for both heroes of the pair: reads the pose value from the party record, gives the
   partner and both heroes the same animation, partner and frame, and resets their counters. Then it
   hands over to hero_pair_place_mirror and schedules the partner's pose task. Returns 1. */
s32 hero_pair_start_c(struct Actor *body)
{
    struct ActorPart *data;
    struct Actor *heroA;
    struct Actor *heroB;
    struct Actor *partner;
    const u8 *anim;
    s32 pose;
    u8 *poseRecord;
    struct World *world;
    u8 **party = &gParty;

    data = body->part;
    pose = data->slot;
    poseRecord = *party - (pose * 60 + 0x3C);
    data->damageScale = *(u16 *)(poseRecord + 0x2A);
    world = gWorld;
    heroA = &world->slots[HERO_SLOT_A]->body;
    heroB = &world->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    heroB->owner = partner;
    heroA->owner = partner;
    anim = body->anim;
    heroB->anim = (const u8 *)(void *)anim;
    heroA->anim = (const u8 *)(void *)anim;
    partner->savedState = 0;
    heroB->savedState = 0;
    heroA->savedState = 0;
    partner->motionSpeed = 0x100;
    heroB->motionSpeed = 0x100;
    heroA->motionSpeed = 0x100;
    body->state = (void (*)(struct Actor *))hero_pair_place_mirror;
    heroB->count = 0;
    heroA->count = 0;
    schedule_pose_task(partner);
    return 1;
}
