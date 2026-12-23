/* Attacks of the Anuboo: a beam from its eyes. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/anuboo.h"
#include "battle/enemies/beam.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/sprite_node.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

#define SPRITE_ANUBOO_BEAM 0x40D9

/* A circle of light that shrinks around it, before each beam */
#define EFFECT_ANUBOO_GATHERS_LIGHT 0x105D

/* Black as a shadow, it can take the shape of the hero it aims at. */
enum AnubooAction
{
    ANUBOO_BOBS = 2,
    ANUBOO_GLIDES = 3,
    ANUBOO_BECOMES_MARIO = 4,
    ANUBOO_IS_MARIO = 5,
    ANUBOO_MARIO_ENDS = 6, /* turns into itself again */
    ANUBOO_BECOMES_LUIGI = 7,
    ANUBOO_IS_LUIGI = 8,
    ANUBOO_LUIGI_ENDS = 9,
    ANUBOO_AIMS = 10,
    ANUBOO_EYES_FLASH = 11,
    ANUBOO_SHOOTS = 12,
    ANUBOO_STOPS_SHOOTING = 13,
    ANUBOO_STANDS_AFTER_BEAM = 14
};

/* The beam: a head and 12 pictures on the line from the Anuboo to the hero. */
void anuboo_beam_shoot(struct Actor *obj)
{
    struct Actor *child;
    struct SpriteNode *node;
    struct SpriteNode *nextLink;
    struct ActorPart *heroPart;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, ANUBOO_SHOOTS, 0, 0);
        child = actor_spawn(obj->part, SPRITE_ANUBOO_BEAM, TO_PIXELS(obj->posX) - 8, TO_PIXELS(obj->posY),
                            TO_PIXELS(obj->posZ) + 0x18, obj->sprite->oam.flipX, 1);
        BEAM_START(obj, child);
        nextLink = ACTOR_NODE(child);
        child->node = draw_node_take();
        child->node->sprite = child->sprite;
        child->node->chain = nextLink;
        child->node->layer = gWorld->affine.affineNext--;
        beam_add_nodes(child);
        child->state = anuboo_beam_grow;
        heroPart = obj->target->part;
        obj->targetX = heroPart->homeX;
        obj->targetY = heroPart->homeY;
        obj->targetZ = heroPart->homeZ;
        play_sound(SE_ENERGY_SHOT, -1);
        obj->state = anuboo_beam_wait;
    }
}

/* Places the pictures between the hero and the front of the beam and turns them into its direction. Returns
 * the length of the whole way; once the beam has arrived (child is the hit actor) the value means nothing. */
s32 anuboo_beam_place(struct Actor *obj)
{
    s32 length;

    BEAM_PLACE(obj, length);
    return length;
}

/* On arrival, a second actor at the hero does the damage. */
void anuboo_beam_grow(struct Actor *obj)
{
    s32 length;

    obj->u.dx += 0x280;
    length = anuboo_beam_place(obj);
    if ((obj->u.dx << 1) >= length)
    {
        BEAM_ARRIVE(obj, SPRITE_ANUBOO_BEAM, anuboo_beam_hit);
        obj->state = anuboo_beam_shrink;
    }
}

void anuboo_beam_shrink(struct Actor *obj)
{
    anuboo_beam_place(obj);
    if (--obj->timer <= 0x12)
    {
        s32 cosScaled = DIV(obj->part->body.u.dx * 18, obj->timer);
        s32 sinScaled = DIV(obj->part->body.dy * 18, obj->timer);

        beam_set_affine(obj, cosScaled, sinScaled);
        if (obj->timer == 1)
        {
            obj->part->body.timer = 0;
            actor_release(obj);
        }
    }
}

/* Jumping keeps the hero out of the beam. */
void anuboo_beam_hit(struct Actor *obj)
{
    if (!obj->target->mode.hurt && obj->target->posZ == 0)
        enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    if (obj->timer-- <= 0)
    {
        if (obj->part->body.child == NULL)
            obj->part->body.timer = 0;
        actor_release(obj);
    }
}

/* Waits for the beam to end, then shoots again or stops. */
void anuboo_beam_wait(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sound_stop_song(SE_ENERGY_SHOT);
        sprite_set_action(obj, ANUBOO_STOPS_SHOOTING, 0, 0);
        if (--obj->work.beam.shots > 0)
        {
            obj->timer = 0xC;
            obj->state = anuboo_beam_again;
        }
        else
        {
            obj->state = anuboo_beam_end;
        }
    }
}

u32 anuboo_beam(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.beam.hero, obj);
    obj->work.beam.shots = 1;
    obj->state = anuboo_beam_start;
    return 1;
}

/* No Anuboo uses this one: glides to the middle, shows which hero it aims at and shoots two or three times. */
u32 anuboo_beam_series(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.beam.hero, obj);
    obj->work.beam.shots = (mt19937_next() & 1) + 2;
    obj->state = anuboo_beam_series_start;
    return 1;
}

void anuboo_beam_end(struct Actor *obj)
{
    sprite_set_action(obj, ANUBOO_STANDS_AFTER_BEAM, 0, 0);
    obj->state = enemy_go_home_when_there;
}

void anuboo_beam_again(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, ANUBOO_AIMS, 0, 0);
        effect_spawn_at(EFFECT_ANUBOO_GATHERS_LIGHT, BASE_PX(obj), obj);
        obj->state = anuboo_beam_charge;
    }
}

void anuboo_beam_charge(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, ANUBOO_EYES_FLASH, 0, 0);
        obj->state = anuboo_beam_shoot;
    }
}

void anuboo_beam_start(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, ANUBOO_AIMS, 0, 0);
        effect_spawn_at(EFFECT_ANUBOO_GATHERS_LIGHT, BASE_PX(obj), obj);
        play_sound(SE_COUNT_DOWN, -1);
        obj->state = anuboo_beam_charge;
    }
}

void anuboo_beam_series_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, ANUBOO_BOBS, 0, 0);
        obj->state = anuboo_beam_series_walk;
    }
}

void anuboo_beam_series_walk(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        MOVE_TO(obj, PIXELS(112), PIXELS(104), obj->baseZ, 0x100);
        sprite_set_action(obj, ANUBOO_GLIDES, 0, 0);
        obj->state = anuboo_beam_series_arrive;
    }
}

void anuboo_beam_series_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work.beam.hero == PARTY_MARIO)
            sprite_set_action(obj, ANUBOO_BECOMES_MARIO, 0, 0);
        else
            sprite_set_action(obj, ANUBOO_BECOMES_LUIGI, 0, 0);
        obj->state = anuboo_beam_series_point;
    }
}

void anuboo_beam_series_point(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (obj->work.beam.hero == PARTY_MARIO)
            sprite_set_action(obj, ANUBOO_IS_MARIO, 0, 0);
        else
            sprite_set_action(obj, ANUBOO_IS_LUIGI, 0, 0);
        obj->timer = 0x1E;
        obj->state = anuboo_beam_series_ready;
    }
}

void anuboo_beam_series_ready(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        if (obj->work.beam.hero == PARTY_MARIO)
            sprite_set_action(obj, ANUBOO_MARIO_ENDS, 0, 0);
        else
            sprite_set_action(obj, ANUBOO_LUIGI_ENDS, 0, 0);
        obj->state = anuboo_beam_start;
    }
}
