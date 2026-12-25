/* Attacks of Queen Bean: three shock waves, a slow one of 5 pictures (she strikes with both
 * arms) and two quick ones of 9 (a with the far arm, b with the near one). */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/ground_wave.h"
#include "battle/enemies/queen_bean.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "system/sound.h"

enum QueenBeanWaveEffect
{
    EFFECT_QUEEN_BEAN_LIGHT_FAR_ARM = 0x2811, /* light gathers in the raised fist */
    EFFECT_QUEEN_BEAN_LIGHT_NEAR_ARM = 0x2829,
    EFFECT_QUEEN_BEAN_LIGHT_ARMS = 0x2841,
    EFFECT_QUEEN_BEAN_HITS_FAR_ARM = 0x28AD, /* a flash on the ground, the map shakes */
    EFFECT_QUEEN_BEAN_HITS_NEAR_ARM = 0x28C6,
    EFFECT_QUEEN_BEAN_HITS_ARMS = 0x28DF
};

static inline void wave_add_node(struct Actor *self)
{
    struct SpriteNode *node = sprite_node_alloc(self->baseX, self->baseY, self->baseZ);

    node->next = self->nodes;
    self->nodes = node;
}

/* Queen Bean strikes on the ground: a wave of `count` pictures starts at her left */
#define QUEEN_BEAN_SEND_WAVE(self, action, effect, picture, count, spread)                           \
    {                                                                                                \
        play_sound(SE_THUD, -1);                                                                     \
        play_sound(SE_QUAKE, -1);                                                                    \
        PLAY(self, action);                                                                          \
        effect_spawn_at(effect, BASE_PX(self), self);                                                \
        wave = actor_spawn(self->part, picture, TO_PIXELS(self->baseX) - 50, TO_PIXELS(self->baseY), \
                           TO_PIXELS(self->baseZ), 1, 1);                                            \
        self->child = wave;                                                                          \
        wave->work.circle.radius = 0;                                                                \
        wave->node = draw_node_take();                                                               \
        wave->node->sprite = wave->sprite;                                                           \
        wave->node->chain = ACTOR_NODE(wave);                                                        \
        wave->attack = self->attack;                                                                 \
        wave->target = self->target;                                                                 \
        wave->targetX = wave->posX;                                                                  \
        wave->targetY = wave->posY;                                                                  \
        wave->u.dx = 0;                                                                              \
                                                                                                     \
        for (i = 0; i < (count) - 1; i++)                                                            \
            wave_add_node(wave);                                                                     \
                                                                                                     \
        wave->state = spread;                                                                        \
    }

void queen_bean_slow_wave(struct Actor *self)
{
    s32 i;
    struct Actor *wave;

    if (self->sprite->flags.animDone)
    {
        play_sound(SE_THUD, -1);
        play_sound(SE_QUAKE, -1);
        PLAY(self, QUEEN_BEAN_WAVE_HITS_ARMS);
        effect_spawn_at(EFFECT_QUEEN_BEAN_HITS_ARMS, BASE_PX(self), self);

        wave = actor_spawn(self->part, SPRITE_PINK_SPIKES, TO_PIXELS(self->baseX) - 50,
                           TO_PIXELS(self->baseY), TO_PIXELS(self->baseZ), 1, 1);
        self->child = wave;
        wave->flags.noShadow = 1;
        wave->work.circle.radius = 0;
        wave->node = draw_node_take();
        wave->node->sprite = wave->sprite;
        wave->node->chain = ACTOR_NODE(wave);

        wave->attack = self->attack;
        wave->target = self->target;
        wave->targetX = wave->posX;
        wave->targetY = wave->posY;
        wave->u.dx = 0;

        for (i = 0; i < 4; i++)
            wave_add_node(wave);

        wave->state = queen_bean_slow_wave_spread;
        self->state = queen_bean_slow_end;
    }
}

#define WAVE_HIDE_LOW(node)    \
    if (node->y > PIXELS(140)) \
        node->flags.hidden = 1;

void queen_bean_slow_wave_spread(struct Actor *self)
{
    struct SpriteNode *node;
    struct SpriteNode *prev;
    struct Actor *bro;
    struct ActorPart *other;
    s32 radius;
    s32 i;
    s32 angle;
    s32 dx;
    s32 dy;
    s32 distance;

    WAVE_WIDEN(self, 12, 5, WAVE_HIDE_LOW);

    bro = self->target;
    WAVE_DISTANCE(self, bro);
    WAVE_HITS(self, bro, !bro->mode.hurt);

    other = other_active_hero(bro->part);
    if (other != NULL)
    {
        bro = &other->body;
        WAVE_DISTANCE(self, bro);
        WAVE_HITS(self, bro, bro->mode.side == SIDE_HERO && !bro->mode.hurt);
    }

    if (radius >= 200)
        actor_release(self);
}

void queen_bean_slow_end(struct Actor *self)
{
    if (self->sprite->flags.animDone)
        actor_end_attack(self);
}

u32 queen_bean_slow_start(struct Actor *self)
{
    self->state = queen_bean_slow_raise;
    return 1;
}

void queen_bean_slow_raise(struct Actor *self)
{
    PLAY(self, QUEEN_BEAN_WAVE_RAISES_ARMS);
    self->state = queen_bean_slow_strike;
}

void queen_bean_slow_strike(struct Actor *self)
{
    if (self->sprite->flags.animDone)
    {
        PLAY(self, QUEEN_BEAN_WAVE_SWINGS_ARMS);
        effect_spawn_at(EFFECT_QUEEN_BEAN_LIGHT_ARMS, BASE_PX(self), self);
        play_sound(SE_ENERGY_CHARGE, -1);
        self->state = queen_bean_slow_wave;
    }
}

void queen_bean_wave_b_send(struct Actor *self)
{
    s32 i;
    struct Actor *wave;

    if (self->sprite->flags.animDone)
    {
        QUEEN_BEAN_SEND_WAVE(self, QUEEN_BEAN_WAVE_HITS_NEAR_ARM, EFFECT_QUEEN_BEAN_HITS_NEAR_ARM,
                             SPRITE_GROUND_WAVE, 9, queen_bean_wave_b_spread);
        self->state = queen_bean_wave_b_end;
    }
}

void queen_bean_wave_b_spread(struct Actor *self)
{
    struct SpriteNode *node;
    struct SpriteNode *prev;
    struct Actor *bro;
    struct ActorPart *other;
    s32 radius;
    s32 i;
    s32 angle;
    s32 dx;
    s32 dy;
    s32 distance;

    WAVE_WIDEN(self, 25, 9, WAVE_HIDE_LOW);

    bro = self->target;
    WAVE_DISTANCE(self, bro);
    WAVE_HITS(self, bro, !bro->mode.hurt);

    other = other_active_hero(bro->part);
    if (other != NULL)
    {
        bro = &other->body;
        WAVE_HITS(self, bro, bro->mode.side == SIDE_HERO && !bro->mode.hurt);
    }

    if (radius >= 200)
        actor_release(self);
}

void queen_bean_wave_b_end(struct Actor *self)
{
    if (self->sprite->flags.animDone)
        actor_end_attack(self);
}

u32 queen_bean_wave_b_start(struct Actor *self)
{
    self->state = queen_bean_wave_b_raise;
    return 1;
}

void queen_bean_wave_b_raise(struct Actor *self)
{
    PLAY(self, QUEEN_BEAN_WAVE_RAISES_NEAR_ARM);
    self->state = queen_bean_wave_b_strike;
}

void queen_bean_wave_b_strike(struct Actor *self)
{
    if (self->sprite->flags.animDone)
    {
        PLAY(self, QUEEN_BEAN_WAVE_SWINGS_NEAR_ARM);
        effect_spawn_at(EFFECT_QUEEN_BEAN_LIGHT_NEAR_ARM, BASE_PX(self), self);
        play_sound(SE_ENERGY_CHARGE, -1);
        self->state = queen_bean_wave_b_send;
    }
}

void queen_bean_wave_a_send(struct Actor *self)
{
    s32 i;
    struct Actor *wave;

    if (self->sprite->flags.animDone)
    {
        QUEEN_BEAN_SEND_WAVE(self, QUEEN_BEAN_WAVE_HITS_FAR_ARM, EFFECT_QUEEN_BEAN_HITS_FAR_ARM,
                             SPRITE_GROUND_WAVE, 9, queen_bean_wave_a_spread);
        self->state = queen_bean_wave_a_end;
    }
}

void queen_bean_wave_a_spread(struct Actor *self)
{
    struct SpriteNode *node;
    struct SpriteNode *prev;
    struct Actor *bro;
    struct ActorPart *other;
    s32 radius;
    s32 i;
    s32 angle;
    s32 dx;
    s32 dy;
    s32 distance;

    WAVE_WIDEN(self, 25, 9, WAVE_HIDE_LOW);

    bro = self->target;
    WAVE_DISTANCE(self, bro);
    WAVE_HITS(self, bro, !bro->mode.hurt);

    other = other_active_hero(bro->part);
    if (other != NULL)
    {
        bro = &other->body;
        WAVE_HITS(self, bro, bro->mode.side == SIDE_HERO && !bro->mode.hurt);
    }

    if (radius >= 200)
        actor_release(self);
}

void queen_bean_wave_a_end(struct Actor *self)
{
    if (self->sprite->flags.animDone)
        actor_end_attack(self);
}

u32 queen_bean_wave_a_start(struct Actor *self)
{
    self->state = queen_bean_wave_a_raise;
    return 1;
}

void queen_bean_wave_a_raise(struct Actor *self)
{
    PLAY(self, QUEEN_BEAN_WAVE_RAISES_FAR_ARM);
    self->state = queen_bean_wave_a_strike;
}

void queen_bean_wave_a_strike(struct Actor *self)
{
    if (self->sprite->flags.animDone)
    {
        PLAY(self, QUEEN_BEAN_WAVE_SWINGS_FAR_ARM);
        effect_spawn_at(EFFECT_QUEEN_BEAN_LIGHT_FAR_ARM, BASE_PX(self), self);
        play_sound(SE_ENERGY_CHARGE, -1);
        self->state = queen_bean_wave_a_send;
    }
}
