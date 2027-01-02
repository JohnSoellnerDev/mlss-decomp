#ifndef GUARD_EFFECT_BATTLE_EFFECTS_H
#define GUARD_EFFECT_BATTLE_EFFECTS_H

#include "global.h"

struct Actor;
struct ActorPart;
struct ChainLink;
struct EffectTask;
struct PointModel;
struct Sprite;
struct SpriteNode;
struct TaskNode;
struct TileStrip;

/* All effects. An entry starts with the number of sprites that it uses and their ids; an entry that only holds
 * numbers for others, like keyframes, points and hitboxes, uses none. */
extern s16 gEffectScriptTable[];

/* The effects of the bros and some that several enemies share (effect_spawn_at), named after the moments they
 * appear at */
enum BroEffect
{
    EFFECT_NONE = 0,
    EFFECT_JUMP_PUFF = 1,      /* takes off */
    EFFECT_LANDING = 0x1E,     /* lands on his feet */
    EFFECT_KNOCKED_OUT = 0x24, /* no HP left */
    EFFECT_FALL_FLAT = 0x33,   /* falls down, SE_FALL_FLAT */
    EFFECT_PEPPER = 0xCB,      /* a wisp of flame over who has eaten one */

    EFFECT_MARIO_TRIPS = 0x15A, /* as the battle starts, the one in front */
    EFFECT_LUIGI_TRIPS = 0x166,
    EFFECT_OPENING_HIT_STARS = 0x172,
    EFFECT_OPENING_HIT = 0x17B, /* an enemy that was hit on the map loses HP as the battle starts */
    EFFECT_SHAKE = 0x1E0,       /* the map */

    EFFECT_FIRE_HIT = 0x6A,
    EFFECT_FIRE_HIT_BIG = 0x7D,
    EFFECT_BURNING_BRO_HIT = 0x2EAC, /* Fire Bros. Advanced: each stronger, the later the press */
    EFFECT_BURNING_BRO_HIT_2 = 0x2EC5,
    EFFECT_BURNING_BRO_HIT_3 = 0x2EE3,
    EFFECT_BURNING_BRO_HIT_4 = 0x2F01,
    EFFECT_BURNING_BRO_HIT_5 = 0x2F1F,

    EFFECT_LIGHTNING_DOWN = 0x69F,
    EFFECT_LIGHTNING_UP = 0x6AF, /* out of the ground, below the enemy */
    EFFECT_THUNDER_HIT = 0x6C4,
    EFFECT_THUNDER_HITS_ALL = 0x6D4, /* flashes on the ground below the enemy */

    /* the first to third hit of a Bros. Attack, each stronger: without a good press, and with one */
    EFFECT_WEAK_HIT = 0x6E3,
    EFFECT_WEAK_HIT_2 = 0x6F7,
    EFFECT_WEAK_HIT_3 = 0x70B,

    EFFECT_GOOD_HIT = 0x2E10,
    EFFECT_GOOD_HIT_2 = 0x2E29,
    EFFECT_GOOD_HIT_3 = 0x2E47,
    EFFECT_GREAT_HIT = 0x2E65, /* of the advanced attacks */
    EFFECT_GREAT_HIT_2 = 0x2E7A,
    EFFECT_GREAT_HIT_3 = 0x2E93,
    EFFECT_GREAT_HIT_LAST = 0x2F6F, /* the enemy is thrown down */

    EFFECT_PUFF_RING_HIT = 0x71F,
    EFFECT_WHIRL_HIT = 0x733,  /* Mario's hammer, again and again */
    EFFECT_ITEM_HEALS = 0xF93, /* a thrown mushroom */

    EFFECT_SHELL_HURT = 0x1AA8, /* an Actor.hitEffect */
    EFFECT_SHELL_DUST_LEFT = 0x1CE7,
    EFFECT_SHELL_DUST_RIGHT = 0x1CF0,
    EFFECT_SHELL_HITS_BRO = 0x1CF9,
    EFFECT_SHELL_HITS_ENEMY = 0x1D00,
    EFFECT_ITEM_POISONS = 0x2396,

    EFFECT_JOJORA_INHALES = 0x1E8A, /* the screen gets dark and snow is drawn in */
    EFFECT_SHOT_RETURNED = 0x2661,  /* the hammer hits the ball of a Koopaling */
    EFFECT_SOUL_QUAKE = 0x2AAF,     /* Cackletta's soul gathers its strength: the map shakes */

    EFFECT_ON_BRO = 0x2F7D,     /* lands on the other one, or is caught by him */
    EFFECT_PAIR_WHEEL = 0x2F90, /* the two roll up into the air */
    EFFECT_TOSS = 0x2F9E,       /* one is tossed up */
    EFFECT_LEAP = 0x2FAC,
    EFFECT_HIT_BRO = 0x2FE6, /* the hammer hits the other one */
    EFFECT_BOUNCE = 0x2FF9   /* bounces off, or is turned faster */
};

void point_model_spawn(u32 x, u32 y, u32 z, u32 frames, void (*step)(PointModel *), u32 spriteId, u32 anim,
                       u32 noPoints, u32 count, u32 mirrored, u32 flipX, const s32 *state, u32 stateWords);

void *effect_spawn_at(s32 type, s32 x, s32 y, s32 h, Actor *owner);

s32 particle_starfield_init(SpriteNode *node, s16 *src, EffectTask *task);
s32 particle_fountain_init(SpriteNode *node, s16 *src, EffectTask *task);
void particle_spiral_step(SpriteNode *node, s16 *params, EffectTask *task);
void particle_orbit_step(SpriteNode *node, s16 *params, EffectTask *task);

void chain_step_and_draw(ChainLink *links, s32 count);

void build_corner_affine_inverse(void);

ChainLink *chain_create(s32 count, s32 x, s32 y, s32 z);
s32 particle_orbit_init(SpriteNode *node, s16 *params, EffectTask *task);
s32 particle_spiral_init(SpriteNode *node, s16 *params, EffectTask *task);
void particle_fountain_step(SpriteNode *node, s16 *params, EffectTask *task);
void particle_starfield_step(SpriteNode *node, s16 *params, EffectTask *task);

const u16 *fx_script_sprites(s32 *count, u32 index);

extern u8 gObjWidths[];
extern u8 gObjHeights[];

#endif /* GUARD_EFFECT_BATTLE_EFFECTS_H */
