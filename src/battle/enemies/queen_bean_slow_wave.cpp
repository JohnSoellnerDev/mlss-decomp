/* Attack of Queen Bean: a slow shock wave of 5 pictures; she strikes with both arms. */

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

static void queen_bean_slow_wave_spread(struct Actor *self);
static void queen_bean_slow_raise(struct Actor *self);
static void queen_bean_slow_strike(struct Actor *self);
static void queen_bean_slow_end(struct Actor *self);

static void queen_bean_slow_wave(struct Actor *self)
{
    s32 i;
    struct Actor *wave;

    if (self->sprite->animDone)
    {
        play_sound(SE_THUD, -1);
        play_sound(SE_QUAKE, -1);
        sprite_set_action(self, QUEEN_BEAN_WAVE_HITS_ARMS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_QUEEN_BEAN_HITS_ARMS, TO_PIXELS(self->baseX), TO_PIXELS(self->baseY),
                        TO_PIXELS(self->baseZ), self);

        wave = actor_spawn(self->part, SPRITE_PINK_SPIKES, TO_PIXELS(self->baseX) - 50,
                           TO_PIXELS(self->baseY), TO_PIXELS(self->baseZ), 1, 1);
        self->child = wave;
        wave->noShadow = 1;
        wave->work[CIRCLE_RADIUS] = 0;
        wave->node = draw_node_take();
        wave->node->sprite = wave->sprite;
        wave->node->chain = (struct SpriteNode *)&wave->nodes;

        wave->attack = self->attack;
        wave->target = self->target;
        wave->targetX = wave->posX;
        wave->targetY = wave->posY;
        wave->dx = 0;

        for (i = 0; i < 4; i++)
        {
            struct SpriteNode *node = sprite_node_alloc(wave->baseX, wave->baseY, wave->baseZ);
            node->next = wave->nodes;
            wave->nodes = node;
        }

        wave->state = queen_bean_slow_wave_spread;
        self->state = queen_bean_slow_end;
    }
}

static void queen_bean_slow_wave_spread(struct Actor *self)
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

    self->dx += 12;
    self->work[CIRCLE_RADIUS] += self->dx;
    radius = TO_PIXELS(self->work[CIRCLE_RADIUS]);

    node = (struct SpriteNode *)&self->nodes;
    prev = node;
    i = 0;
    while (node != NULL)
    {
        angle = DIV(i * 96, 5) + 80;
        node->x = self->targetX + radius * COSINE(angle);

        node->y = self->targetY + (radius * SINE(angle)) / 2;
        if (node->y > PIXELS(140))
            node->hidden = 1;

        if (node->y <= PIXELS(64))
        {
            prev->next = NULL;
            while (node != NULL)
                node = sprite_node_release(node);
            break;
        }

        i++;
        prev = node;
        node = node->next;
    }

    bro = self->target;

    dx = TO_PIXELS(bro->baseX - self->targetX);
    dy = TO_PIXELS(bro->baseY - self->targetY);
    distance = SQRT(dx * dx + dy * (dy << 2));

    if (distance - 8 < radius && radius < distance - 8 + 0x10 && bro->baseZ >= 0 && bro->baseZ < PIXELS(8) &&
        !bro->hurt)
    {
        enemy_attack_hit(self, bro, FACE_UNKNOWN);
    }

    other = other_active_hero(bro->part);
    if (other != NULL)
    {
        bro = &other->body;

        dx = TO_PIXELS(bro->baseX - self->targetX);
        dy = TO_PIXELS(bro->baseY - self->targetY);
        distance = SQRT(dx * dx + dy * (dy << 2));

        if (distance - 8 < radius && radius < distance - 8 + 0x10 && bro->baseZ >= 0 &&
            bro->baseZ < PIXELS(8) && (bro->side == SIDE_HERO && !bro->hurt))
        {
            enemy_attack_hit(self, bro, FACE_UNKNOWN);
        }
    }

    if (radius >= 200)
        actor_release(self);
}

u32 queen_bean_slow_start(struct Actor *self)
{
    self->state = queen_bean_slow_raise;
    return 1;
}

static void queen_bean_slow_raise(struct Actor *self)
{
    sprite_set_action(self, QUEEN_BEAN_WAVE_RAISES_ARMS, SAME_SPRITE, 0);
    self->state = queen_bean_slow_strike;
}

static void queen_bean_slow_strike(struct Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, QUEEN_BEAN_WAVE_SWINGS_ARMS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_QUEEN_BEAN_LIGHT_ARMS, TO_PIXELS(self->baseX), TO_PIXELS(self->baseY),
                        TO_PIXELS(self->baseZ), self);
        play_sound(SE_ENERGY_CHARGE, -1);
        self->state = queen_bean_slow_wave;
    }
}

static void queen_bean_slow_end(struct Actor *self)
{
    if (self->sprite->animDone)
        actor_end_attack(self);
}
