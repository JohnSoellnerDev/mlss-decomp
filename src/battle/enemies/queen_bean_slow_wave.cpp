/* Attack of Queen Bean: a slow shock wave of 5 pictures; she strikes with both arms. It grows at half the
 * speed of the quick ones, and the check of the second hero is right here. queen_bean_wave_a.cpp compares the
 * three. */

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
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "system/sound.h"

static void queen_bean_slow_wave_spread(Actor *self);
static void queen_bean_slow_raise(Actor *self);
static void queen_bean_slow_strike(Actor *self);
static void queen_bean_slow_end(Actor *self);

/* Queen Bean's slow wave: once its arm animation is over, a wave of pink spikes is made that spreads out
 * in a ring. */
static void queen_bean_slow_wave(Actor *self)
{
    if (self->sprite->animDone)
    {
        play_sound(SE_THUD, -1);
        play_sound(SE_QUAKE, -1);
        sprite_set_action(self, QUEEN_BEAN_WAVE_HITS_ARMS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_QUEEN_BEAN_HITS_ARMS, self->baseX / ONE_PIXEL, self->baseY / ONE_PIXEL,
                        self->baseZ / ONE_PIXEL, self);

        /* the wave is a new actor of pink spikes */
        Actor *wave = actor_spawn(self->part, SPRITE_PINK_SPIKES, self->baseX / ONE_PIXEL - 50,
                                  self->baseY / ONE_PIXEL, self->baseZ / ONE_PIXEL, 1, 1);
        self->child = wave;

        wave->noShadow = 1;
        wave->work[CIRCLE_RADIUS] = 0;
        wave->node = draw_node_take();
        wave->node->sprite = wave->sprite;
        wave->node->chain = &wave->pos;

        /* the wave hurts like Queen Bean does */
        wave->attack = self->attack;
        wave->target = self->target;
        wave->targetX = wave->pos.x;
        wave->targetY = wave->pos.y;
        wave->dx = 0;

        /* four more nodes make the ring */
        for (s32 i = 0; i < 4; i++)
        {
            SpriteNode *node = sprite_node_alloc(wave->baseX, wave->baseY, wave->baseZ);

            node->next = wave->pos.next;
            wave->pos.next = node;
        }

        /* the wave starts to spread */
        wave->state = queen_bean_slow_wave_spread;
        self->state = queen_bean_slow_end;
    }
}

/* The wave of pink spikes spreads as a half ring that grows; it hits each hero it passes. */
static void queen_bean_slow_wave_spread(Actor *self)
{
    /* the ring grows faster each frame */
    self->dx += 12;
    self->work[CIRCLE_RADIUS] += self->dx;
    s32 radius = self->work[CIRCLE_RADIUS] / ONE_PIXEL;
    SpriteNode *node = &self->pos;
    SpriteNode *prev = node;
    s32 i = 0;

    while (node != NULL)
    {
        s32 angle = DIV(i * 96, 5) + 80;

        node->x = self->targetX + radius * (gCosineTable[angle & 0xFF] / 64);
        node->y = self->targetY + (radius * (gSineTable[angle & 0xFF] / 64)) / 2;
        if (node->y > 140 * ONE_PIXEL)
            node->hidden = 1;

        /* a point that is high enough ends the ring */
        if (node->y <= 64 * ONE_PIXEL)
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

    /* a hero on the ground who is not hurt is hit */
    Actor *bro = self->target;
    s32 dx = (bro->baseX - self->targetX) / ONE_PIXEL;

    s32 dy = (bro->baseY - self->targetY) / ONE_PIXEL;
    s32 distance = gSqrt(dx * dx + (dy * 2) * (dy * 2));
    if (distance - 8 < radius && radius < distance - 8 + 0x10 && bro->baseZ >= 0 &&
        bro->baseZ < 8 * ONE_PIXEL && !bro->hurt)
    {
        enemy_attack_hit(self, bro, FACE_UNKNOWN);
    }

    /* the other hero is checked the same way */
    ActorPart *other = other_active_hero(bro->part);
    if (other != NULL)
    {
        bro = &other->body;
        dx = (bro->baseX - self->targetX) / ONE_PIXEL;

        dy = (bro->baseY - self->targetY) / ONE_PIXEL;
        distance = gSqrt(dx * dx + (dy * 2) * (dy * 2));
        if (distance - 8 < radius && radius < distance - 8 + 0x10 && bro->baseZ >= 0 &&
            bro->baseZ < 8 * ONE_PIXEL && (bro->side == SIDE_HERO && !bro->hurt))
        {
            enemy_attack_hit(self, bro, FACE_UNKNOWN);
        }
    }

    /* the ring is gone at 200 pixels */
    if (radius >= 200)
        actor_release(self);
}

bool queen_bean_slow_start(Actor *self)
{
    self->state = queen_bean_slow_raise;
    return true;
}

static void queen_bean_slow_raise(Actor *self)
{
    sprite_set_action(self, QUEEN_BEAN_WAVE_RAISES_ARMS, SAME_SPRITE, 0);
    self->state = queen_bean_slow_strike;
}

static void queen_bean_slow_strike(Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, QUEEN_BEAN_WAVE_SWINGS_ARMS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_QUEEN_BEAN_LIGHT_ARMS, self->baseX / ONE_PIXEL, self->baseY / ONE_PIXEL,
                        self->baseZ / ONE_PIXEL, self);
        play_sound(SE_ENERGY_CHARGE, -1);
        self->state = queen_bean_slow_wave;
    }
}

static void queen_bean_slow_end(Actor *self)
{
    if (self->sprite->animDone)
        actor_end_attack(self);
}
