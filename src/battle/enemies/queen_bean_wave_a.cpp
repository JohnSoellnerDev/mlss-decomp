/* Attack of Queen Bean: a quick shock wave of 9 pictures with the far arm.
 *
 * She has three waves. Each is the part of a flat ring that faces the heroes. It starts 50 pixels in front of
 * her, grows faster and faster, and is gone at a radius of 200 pixels:
 *   queen_bean_wave_a      far arm    9 pictures of the ground wave    speeds up by 25, 64 frames
 *   queen_bean_wave_b      near arm   the same
 *   queen_bean_slow_wave   both arms  5 pink spikes, no shadow         speeds up by 12, 92 frames
 * The speeds are in 256ths of a pixel per frame for each frame. The two quick ones share a bug: they check
 * the second hero with the distance of the first. queen_bean_slow_wave measures it again. */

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

static void queen_bean_wave_a_spread(Actor *self);
static void queen_bean_wave_a_raise(Actor *self);
static void queen_bean_wave_a_strike(Actor *self);
static void queen_bean_wave_a_end(Actor *self);

/* Queen Bean's far arm sends a ground wave once its animation is over; the wave spreads as a ring. */
static void queen_bean_wave_a_send(Actor *self)
{
    if (self->sprite->animDone)
    {
        play_sound(SE_THUD, -1);
        play_sound(SE_QUAKE, -1);
        sprite_set_action(self, QUEEN_BEAN_WAVE_HITS_FAR_ARM, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_QUEEN_BEAN_HITS_FAR_ARM, self->baseX / ONE_PIXEL, self->baseY / ONE_PIXEL,
                        self->baseZ / ONE_PIXEL, self);

        /* the ground wave is a new actor */
        Actor *wave = actor_spawn(self->part, SPRITE_GROUND_WAVE, self->baseX / ONE_PIXEL - 50,
                                  self->baseY / ONE_PIXEL, self->baseZ / ONE_PIXEL, 1, 1);
        self->child = wave;

        wave->work[CIRCLE_RADIUS] = 0;
        wave->node = draw_node_take();
        wave->node->sprite = wave->sprite;
        wave->node->chain = &wave->pos;
        wave->attack = self->attack;
        wave->target = self->target;
        wave->targetX = wave->pos.x;
        wave->targetY = wave->pos.y;
        wave->dx = 0;

        /* eight more nodes make the ring */
        for (s32 i = 0; i < 8; i++)
        {
            SpriteNode *node = sprite_node_alloc(wave->baseX, wave->baseY, wave->baseZ);

            node->next = wave->pos.next;
            wave->pos.next = node;
        }

        /* the wave starts to spread */
        wave->state = queen_bean_wave_a_spread;
        self->state = queen_bean_wave_a_end;
    }
}

/* The ground wave spreads as a growing ring and hits the heroes it passes. */
static void queen_bean_wave_a_spread(Actor *self)
{
    /* the ring grows faster each frame */
    self->dx += 25;
    self->work[CIRCLE_RADIUS] += self->dx;
    s32 radius = self->work[CIRCLE_RADIUS] / ONE_PIXEL;
    SpriteNode *node = &self->pos;
    SpriteNode *prev = node;
    s32 i = 0;

    while (node != NULL)
    {
        s32 angle = DIV(i * 96, 9) + 80;

        node->x = self->targetX + radius * (gCosineTable[angle & 0xFF] / 64);
        node->y = self->targetY + (radius * (gSineTable[angle & 0xFF] / 64)) / 2;
        if (node->y > 140 * ONE_PIXEL)
            node->hidden = 1;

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

    ActorPart *other = other_active_hero(bro->part);
    if (other != NULL)
    {
        bro = &other->body;

        /* BUG: `distance` is still that of the first hero, so the wave hits both when it reaches him */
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

bool queen_bean_wave_a_start(Actor *self)
{
    self->state = queen_bean_wave_a_raise;
    return true;
}

static void queen_bean_wave_a_raise(Actor *self)
{
    sprite_set_action(self, QUEEN_BEAN_WAVE_RAISES_FAR_ARM, SAME_SPRITE, 0);
    self->state = queen_bean_wave_a_strike;
}

static void queen_bean_wave_a_strike(Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, QUEEN_BEAN_WAVE_SWINGS_FAR_ARM, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_QUEEN_BEAN_LIGHT_FAR_ARM, self->baseX / ONE_PIXEL, self->baseY / ONE_PIXEL,
                        self->baseZ / ONE_PIXEL, self);
        play_sound(SE_ENERGY_CHARGE, -1);
        self->state = queen_bean_wave_a_send;
    }
}

static void queen_bean_wave_a_end(Actor *self)
{
    if (self->sprite->animDone)
        actor_end_attack(self);
}
