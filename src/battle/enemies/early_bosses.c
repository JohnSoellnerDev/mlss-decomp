/* Attacks of the early bosses: Bowser's fire in the first battle, Fawful, Tolstar, Hoohooros and the pillars
 * that copy it, Dragohoho and the Hoho Stones. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/beam.h"
#include "battle/enemies/early_bosses.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

#define SPRITE_BEAM 0x4066

/* How Tolstar throws; the actor's field ground keeps it. */
enum TolstarThrow
{
    THROW_LOW_MARIO,
    THROW_LOW_LUIGI,
    THROW_HIGH_MARIO,
    THROW_HIGH_LUIGI,
};

/* Lets the ball hop: factor / 4 of the way to the hero, overshoot included. */
#define SPIKE_BALL_AIM(obj, factor)                                                                  \
    (obj)->targetX = (obj)->baseX + DIV(dx * (dist + (throw_overshoot(obj) << 6)), dist) * (factor); \
    (obj)->targetY = (obj)->baseY + DIV(dy * (dist + (throw_overshoot(obj) << 6)), dist) * (factor);

/* Creates the beam of a Hoohooros or a Pillar at its eyes. */
static inline struct Actor *beam_create(struct Actor *obj)
{
    struct Actor *beam;

    beam = actor_spawn(obj->part, SPRITE_BEAM, TO_PIXELS(obj->posX) - 0xA, TO_PIXELS(obj->posY),
                       TO_PIXELS(obj->posZ) + 0x18, obj->sprite->oam.flipX, 1);
    BEAM_START(obj, beam);
    draw_node_take_for_actor(beam);
    beam->node->layer = gWorld->affine.affineNext--;
    beam_add_nodes(beam);
    return beam;
}

/* Dragohoho spits: the picture, the place of its mouth, and where the shot goes (8.8, from the hero). */
#define SPIT_AT(obj, action, endState, mouthX, mouthZ, effect, ofsX, ofsY, ofsZ, speed)                     \
    sprite_set_action(obj, action, 0, 0);                                                                   \
    (obj)->state = endState;                                                                                \
    play_sound(SE_ENEMY_SHOOT, -1);                                                                         \
                                                                                                            \
    x = TO_PIXELS((obj)->posX);                                                                             \
    y = TO_PIXELS((obj)->posY);                                                                             \
    z = TO_PIXELS((obj)->posZ);                                                                             \
    target = (obj)->target;                                                                                 \
    shot = actor_spawn((obj)->part, 0x4068, x + (mouthX), y, z + (mouthZ), 1, 1);                           \
    effect_spawn_at(effect, x, y, z, obj);                                                                  \
    (obj)->child = shot;                                                                                    \
    shot->drawGroup = 0xFF;                                                                                 \
    shot->showFlags.shadow = 1;                                                                             \
    pass_work(shot, obj);                                                                                   \
    shot->timer = 0;                                                                                        \
    MOVE_TO(shot, target->part->homeX + (ofsX), target->part->homeY + (ofsY), target->part->homeZ + (ofsZ), \
            speed);                                                                                         \
    shot->attack = (obj)->attack;                                                                           \
    contact_list_add(shot, NULL);

void bowser_fire_start(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        battle_raise_events(BATTLE_EVENT_CUE);
        sprite_set_action(obj, 6, 0, 0);
        play_sound(SE_FLARE, -1);
        obj->sprite->flags.mode = ANIM_LOOP;
        obj->child = actor_spawn(obj->part, 0x405A, POS_PX(obj), obj->sprite->oam.flipX, 1);
        sprite_set_action(obj->child, 0, 0, 0);
        obj->child->sprite->flags.mode = ANIM_HOLD_LAST;
        obj->child->drawGroup = 0xFF;
        obj->state = bowser_fire_grow;
    }
}

void bowser_fire_go_home(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        actor_release(obj->child);
        play_sound(SE_ENEMY_CHARGE, -1);
        MOVE_HOME(obj, 0x200);
        PLAY_LOOP(obj, 2);
        obj->sprite->oam.flipX = 0;
        obj->state = bowser_fire_end;
    }
}

/* The shot leaves the headgear for the place of the hero. */
#define FAWFUL_FIRE(obj)                                                                                    \
    {                                                                                                       \
        struct Actor *target;                                                                               \
        struct Actor *shot;                                                                                 \
                                                                                                            \
        target = obj->target;                                                                               \
        shot = actor_spawn(obj->part, SPRITE_ENERGY_BALL, TO_PIXELS(obj->posX) - 0xC, TO_PIXELS(obj->posY), \
                           TO_PIXELS(obj->posZ) + 0x32, 1, 1);                                              \
        obj->child = shot;                                                                                  \
        shot->drawGroup = 0xFF;                                                                             \
        shot->showFlags.shadow = 1;                                                                         \
        pass_work(shot, obj);                                                                               \
        MOVE_TO(shot, target->part->homeX, target->part->homeY, target->part->homeZ, 0x300);                \
        shot->attack = obj->attack;                                                                         \
        contact_list_add(shot, NULL);                                                                       \
        shot->state = fawful_shot_land;                                                                     \
    }

void fawful_shoot_mario_fire(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 6, 0, 0);
        play_sound(SE_ENEMY_SHOOT, -1);
        obj->state = fawful_shoot_mario_end;
        FAWFUL_FIRE(obj);
    }
}

void fawful_shoot_luigi_fire(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        obj->state = fawful_shoot_luigi_end;
        play_sound(SE_ENEMY_SHOOT, -1);
        FAWFUL_FIRE(obj);
    }
}

void fawful_ram_back_off(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer <= 0)
    {
        contact_list_remove(obj);
        MOVE_TO(obj, obj->baseX + PIXELS(48), obj->baseY, obj->baseZ, 0x600);
        PLAY_LOOP(obj, 2);
        obj->state = enemy_go_home_when_there;
    }
}

/* x = a value for each kind of throw */
#define BY_THROW(obj, x, lowMario, lowLuigi, highMario, highLuigi) \
    switch ((obj)->throwKind)                                      \
    {                                                              \
    case THROW_LOW_MARIO:                                          \
        x = lowMario;                                              \
        break;                                                     \
    case THROW_LOW_LUIGI:                                          \
        x = lowLuigi;                                              \
        break;                                                     \
    case THROW_HIGH_MARIO:                                         \
        x = highMario;                                             \
        break;                                                     \
    case THROW_HIGH_LUIGI:                                         \
        x = highLuigi;                                             \
        break;                                                     \
    }

/* How far behind the hero a ball would land without its first hop, in pixels. */
static inline s32 throw_overshoot(struct Actor *obj)
{
    s32 off;

    BY_THROW(obj, off, 0, 0, 0x1A, 0x1E);
    return off;
}

void dragohoho_spit_mario_fire(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *target;
    s32 x;
    s32 y;
    s32 z;

    if (obj->sprite->flags.animDone)
    {
        SPIT_AT(obj, 5, dragohoho_spit_mario_end, -12, 50, 0xC52, -PIXELS(32), -PIXELS(4), PIXELS(16), 0x400);
        shot->state = dragohoho_shot_land;
    }
}

void dragohoho_spit_luigi_fire(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *target;
    s32 x;
    s32 y;
    s32 z;

    if (obj->sprite->flags.animDone)
    {
        SPIT_AT(obj, 9, dragohoho_spit_luigi_end, -10, 40, 0xC52, -PIXELS(32), PIXELS(4), PIXELS(18), 0x400);
        shot->state = dragohoho_shot_land;
    }
}

void dragohoho_stone_mario_fire(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *target;
    s32 x;
    s32 y;
    s32 z;

    if (obj->sprite->flags.animDone)
    {
        SPIT_AT(obj, 5, dragohoho_stone_mario_end, -12, 50, 0xC59, PIXELS(obj->work.place.x),
                PIXELS(obj->work.place.y), PIXELS(obj->work.place.z), 0x300);
        shot->state = dragohoho_shot_land;
    }
}

void dragohoho_stone_luigi_fire(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *target;
    s32 x;
    s32 y;
    s32 z;

    if (obj->sprite->flags.animDone)
    {
        SPIT_AT(obj, 9, dragohoho_stone_luigi_end, -10, 22, 0xC59, PIXELS(obj->work.place.x),
                PIXELS(obj->work.place.y), PIXELS(obj->work.place.z), 0x300);
        pass_hit_flags(shot, obj);
        shot->state = dragohoho_shot_land;
    }
}

/* Lays the chain between the eyes and the beam's end and turns its sprite that way. Returns the whole length
 * while the beam still grows. */
s32 beam_stretch(struct Actor *obj)
{
    s32 length;

    BEAM_PLACE(obj, length);
    return length;
}

void pillar_beam_shoot(struct Actor *obj)
{
    struct ActorPart *ownerData;

    if (obj->timer-- <= 0)
    {
        beam_create(obj)->state = pillar_beam_reach;

        ownerData = obj->target->part;
        obj->targetX = ownerData->homeX;
        obj->targetY = ownerData->homeY;
        obj->targetZ = ownerData->homeZ;
        sprite_set_action(obj, 6, 0, 0);
        obj->state = pillar_beam_end;
        obj->timer = 6;
        play_sound(0x5C, -1);
        play_sound(SE_ENEMY_BEAM, -1);
    }
}

void pillar_beam_reach(struct Actor *obj)
{
    s32 length;

    obj->u.dx += obj->work.beamShot.speed << 7;
    length = beam_stretch(obj);
    if ((obj->u.dx << 1) >= length)
    {
        BEAM_ARRIVE(obj, SPRITE_BEAM, pillar_beam_burn);
        obj->state = pillar_beam_fade;
    }
}

/* In the last 18 frames the beam gets thinner. */
void pillar_beam_fade(struct Actor *obj)
{
    beam_stretch(obj);
    obj->timer--;
    if (obj->timer <= 0x12)
    {
        s32 cosScaled = DIV(obj->part->body.u.dx * 18, obj->timer);
        s32 sinScaled = DIV(obj->part->body.dy * 18, obj->timer);

        beam_set_affine(obj, cosScaled, sinScaled);
        if (obj->timer == 1)
        {
            obj->part->body.timer = 0;
            sound_stop_song(SE_ENEMY_BEAM);
            actor_release(obj);
        }
    }
}

/* The beam is a chain of 13 points. It starts 32 pixels outside the attacked hero and sweeps to the other
 * one. */
void hoohooros_beam_shoot(struct Actor *obj)
{
    struct Actor *walker;
    struct SpriteNode *node;
    struct SpriteNode *link;
    struct ActorPart *firstData;
    struct ActorPart *secondData;
    struct ActorPart *ownerData;
    s16 offsetX;
    s16 offsetY;
    s16 offsetH;
    s32 dy;
    s32 i;

    if (obj->timer-- <= 0)
    {
        walker = actor_spawn(obj->part, SPRITE_BEAM, TO_PIXELS(obj->posX) - 0xA, TO_PIXELS(obj->posY),
                             TO_PIXELS(obj->posZ) + 0x18, SPRITE_FLIP(obj->sprite)->x, 1);
        BEAM_START(obj, walker);
        link = ACTOR_NODE(walker);
        walker->node = draw_node_take();
        walker->node->sprite = walker->sprite;
        walker->node->chain = link;
        walker->node->layer = gWorld->affine.affineNext--;

        link = ACTOR_NODE(walker);
        for (i = 0; i < 11; i++)
        {
            link->next = sprite_node_alloc(walker->posX, walker->posY, walker->posZ);
            link = link->next;
        }
        link->next = NULL;
        walker->state = sweep_beam_reach;

        firstData = obj->target->part;
        if (firstData->id == PART_ID_LUIGI)
            firstData--;
        secondData = firstData + 1;
        dy = -0x20;
        set_velocity_3d(&offsetX, &offsetY, &offsetH, 0xE, dy, 0, 0x2000);
        if (obj->target->part == secondData)
        {
            offsetX = -offsetX;
            offsetY = -offsetY;
            offsetH = -offsetH;
        }
        ownerData = obj->target->part;
        obj->targetX = ownerData->homeX + offsetX;
        obj->targetY = ownerData->homeY + offsetY;
        obj->targetZ = ownerData->homeZ + offsetH;
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = 1;
        obj->state = hoohooros_beam_close_eyes;
        play_sound(0x5C, -1);
        play_sound(SE_ENEMY_BEAM, -1);
    }
}

void sweep_beam_reach(struct Actor *obj)
{
    struct ActorPart *part;
    struct Actor *template;
    struct Actor *spawned;
    s32 pathLength;

    obj->u.dx += 0x300;
    pathLength = beam_stretch(obj);
    if ((obj->u.dx << 1) < pathLength)
        return;
    part = obj->part;
    template = &part->body;
    spawned = actor_spawn(part, SPRITE_BEAM, TO_PIXELS(part->body.targetX), TO_PIXELS(part->body.targetY),
                          TO_PIXELS(part->body.targetZ), 0, 1);
    PLAY_LOOP(spawned, 1);
    spawned->drawGroup = 0xFF;
    spawned->target = template->target;
    spawned->flags.noShadow = 1;
    spawned->attack = template->attack;
    contact_list_add(spawned, NULL);
    pass_part_hit_flags(spawned, part);
    spawned->timer = 60;
    spawned->state = sweep_beam_wait;
    obj->child = spawned;
    obj->timer = 0;
    obj->state = sweep_beam_fade;
}

void sweep_beam_fade(struct Actor *obj)
{
    s32 cosScaled;
    s32 sinScaled;

    beam_stretch(obj);
    if (obj->timer != 0)
    {
        obj->timer--;
        cosScaled = DIV(obj->part->body.u.dx << 4, obj->timer);
        sinScaled = DIV(obj->part->body.dy << 4, obj->timer);
        beam_set_affine(obj, cosScaled, sinScaled);
        if (obj->timer <= 1)
        {
            sound_stop_song(SE_ENEMY_BEAM);
            obj->part->body.timer = 0;
            actor_release(obj->child);
            actor_release(obj);
        }
    }
}

void sweep_beam_wait(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        struct ActorPart *part;

        if (obj->target->part->id == PART_ID_LUIGI)
            part = obj->target->part - 1;
        else
            part = obj->target->part + 1;
        MOVE_TO(obj, part->homeX, part->homeY, part->homeZ, 0x100);
        obj->state = sweep_beam_sweep;
    }
}

/* The same with one value for both throws at Mario */
#define BY_THROW_AT(obj, x, lowLuigi, mario, highLuigi) \
    switch ((obj)->throwKind)                           \
    {                                                   \
    case THROW_LOW_LUIGI:                               \
        x = lowLuigi;                                   \
        break;                                          \
    case THROW_LOW_MARIO:                               \
    case THROW_HIGH_MARIO:                              \
        x = mario;                                      \
        break;                                          \
    case THROW_HIGH_LUIGI:                              \
        x = highLuigi;                                  \
        break;                                          \
    }

#define THROW_ACTION(obj, marioAction, luigiAction) \
    switch ((obj)->throwKind)                       \
    {                                               \
    case THROW_LOW_LUIGI:                           \
        sprite_set_action(obj, luigiAction, 0, 0);  \
        break;                                      \
    case THROW_LOW_MARIO:                           \
    case THROW_HIGH_MARIO:                          \
        sprite_set_action(obj, marioAction, 0, 0);  \
        break;                                      \
    case THROW_HIGH_LUIGI:                          \
        sprite_set_action(obj, luigiAction, 0, 0);  \
        break;                                      \
    }

void tolstar_throw_swing(struct Actor *obj)
{
    u16 wait;

    play_sound(SE_SWING, -1);
    THROW_ACTION(obj, 3, 7);
    obj->sprite->flags.mode = ANIM_LOOP;
    BY_THROW_AT(obj, wait, 0x18, 0x18, 0x18);
    obj->timer = wait;
    obj->state = tolstar_throw_lean;
}

void tolstar_throw_release(struct Actor *obj)
{
    s32 nearXOff = 0x1B;
    s32 xOff;
    s32 yOff;
    s32 x;
    s32 y;
    struct Actor *part;
    struct Actor *target;

    if (obj->sprite->flags.animDone)
    {
        THROW_ACTION(obj, 5, 9);
        obj->state = tolstar_throw_end;
        play_sound(SE_ENEMY_ROLL, -1);
        target = obj->target;
        BY_THROW_AT(obj, xOff, nearXOff, 0x35, 0x1B);
        x = TO_PIXELS(obj->posX) - xOff;
        BY_THROW_AT(obj, yOff, -5, -9, -5);
        y = TO_PIXELS(obj->posY) + yOff;
        part = actor_spawn(obj->part, 0x405D, x, y, TO_PIXELS(obj->posZ), 1, 1);
        obj->child = part;
        part->drawGroup = 0xFF;
        part->showFlags.shadow = 1;
        pass_work(part, obj);
        part->attack = obj->attack;
        part->throwKind = obj->throwKind;
        part->target = target;
        spike_ball_start(part);
    }
}

void spike_ball_start(struct Actor *obj)
{
    struct Actor *target = obj->target;
    struct ActorPart *part = target->part;
    s32 dx = (part->homeX - obj->baseX) / 4;
    s32 dy = (part->homeY - obj->baseY) / 4;
    s32 dist = SQRT(dx * dx + dy * dy);
    s32 apexH;
    s32 riseH;
    s32 baseGravity;
    s32 gravityScale;
    s32 gravity;

    SPIKE_BALL_AIM(obj, 2);
    obj->targetZ = target->part->homeZ;
    BY_THROW(obj, apexH, 0x14, 0x14, 0x37, 0x37);
    riseH = PIXELS(apexH) - obj->baseZ;
    if (riseH <= 0)
        riseH = 1;
    BY_THROW(obj, baseGravity, 0x400, 0x400, 0x600, 0x600);
    BY_THROW(obj, gravityScale, 0x100, 0x100, 0x100, 0x100);
    gravity = baseGravity * gravityScale / 0x100;
    obj->dhStep =
        jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY,
                      obj->targetZ - obj->baseZ, riseH, gravity, 0x100, NULL);
    contact_list_add(obj, NULL);
    obj->state = spike_ball_first_hop;
}

void spike_ball_first_hop(struct Actor *obj)
{
    struct Actor *target;
    s32 dx;
    s32 dy;
    s32 dist;

    obj->dh += obj->dhStep;
    add_velocity(obj);
    if (obj->targetZ >= obj->posZ)
    {
        obj->posX = obj->targetX;
        obj->posY = obj->targetY;
        obj->posZ = obj->targetZ;
        target = obj->target;
        dx = (target->part->homeX - obj->baseX) / 4;
        dy = (target->part->homeY - obj->baseY) / 4;
        dist = SQRT(dx * dx + dy * dy);
        SPIKE_BALL_AIM(obj, 4);
        obj->targetZ = target->part->homeZ;
        {
            s32 apexPx;
            s32 apexH;
            s32 gravityAccel;
            s32 gravityScale;
            s32 gravity;

            BY_THROW(obj, apexPx, 0x14, 0x14, 0x37, 0x37);
            apexH = PIXELS(apexPx);
            BY_THROW(obj, gravityAccel, 0x400, 0x400, 0x600, 0x600);
            BY_THROW(obj, gravityScale, 0x100, 0x100, 0x100, 0x100);
            gravity = gravityAccel * gravityScale / 0x100;
            obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX,
                                        obj->targetY - obj->baseY, obj->targetZ - obj->baseZ, apexH, gravity,
                                        0x100, NULL);
        }
        obj->state = spike_ball_second_hop;
    }
}

void spike_ball_second_hop(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->posX += obj->u.dx;
    obj->posY += obj->dy;
    obj->posZ += obj->dh;
    if (obj->targetZ >= obj->posZ)
    {
        effect_spawn_at(0xC67, obj->posX / 256, obj->posY / 256, obj->posZ / 256, obj);
        sound_stop_song(SE_ENEMY_ROLL);
        play_sound(SE_SHOT_BURST, -1);
        actor_release(obj);
    }
}

void tolstar_throw_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_end_attack(obj);
}

void tolstar_throw_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        play_sound(SE_ITEM_THROWN, -1);
        THROW_ACTION(obj, 4, 8);
        obj->state = tolstar_throw_release;
    }
}

s32 tolstar_throw_high_luigi(struct Actor *obj)
{
    obj->state = tolstar_throw_turn;
    obj->throwKind = THROW_HIGH_LUIGI;
    return 1;
}

s32 tolstar_throw_high_mario(struct Actor *obj)
{
    obj->state = tolstar_throw_turn;
    obj->throwKind = THROW_HIGH_MARIO;
    return 1;
}

s32 tolstar_throw_low_luigi(struct Actor *obj)
{
    s32 mode;

    obj->state = tolstar_throw_turn;
    mode = 1;
    obj->throwKind = mode;
    return mode;
}

s32 tolstar_throw_low_mario(struct Actor *obj)
{
    obj->state = tolstar_throw_turn;
    obj->throwKind = THROW_LOW_MARIO;
    return 1;
}

/* Keeps the whole way as its velocity. */
void sweep_beam_sweep(struct Actor *obj)
{
    obj->u.dx = obj->posX - obj->baseX;
    obj->dy = obj->posY - obj->baseY;
    obj->dh = obj->posZ - obj->baseZ;
    obj->state = sweep_beam_past;
}

void hoohooros_beam_close_eyes(struct Actor *obj)
{
    if (obj->timer == 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->child->timer = 0x10;
        obj->state = hoohooros_beam_end;
    }
}

s32 hoohooros_beam(struct Actor *obj)
{
    obj->state = hoohooros_beam_charge;
    return 1;
}

void pillar_beam_burn(struct Actor *obj)
{
    struct Actor *target = obj->target;

    if (!target->mode.hurt && target->posZ == 0)
        enemy_attack_hit(obj, target, 0xFF);
    if (obj->timer-- <= 0)
    {
        if (obj->part->body.child == NULL)
            obj->part->body.timer = 0;
        sound_stop_song(SE_ENEMY_BEAM);
        actor_release(obj);
    }
}

void pillar_beam_end(struct Actor *obj)
{
    if (obj->timer == 0)
        actor_end_attack(obj);
}

s32 pillar_beam(struct Actor *obj)
{
    obj->state = pillar_beam_charge;
    return 1;
}

void dragohoho_stone_luigi_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_end_attack(obj);
}

s32 dragohoho_stone_luigi(struct Actor *obj)
{
    obj->state = dragohoho_stone_luigi_turn;
    return 1;
}

void dragohoho_stone_mario_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_end_attack(obj);
}

/* The arguments: where the stone lands, in pixels from the hero. The Hoho Stones use this too. */
s32 dragohoho_stone_mario(struct Actor *obj)
{
    obj->state = dragohoho_stone_mario_turn;
    return 1;
}

void dragohoho_spit_luigi_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_end_attack(obj);
}

s32 dragohoho_spit_luigi(struct Actor *obj)
{
    obj->state = dragohoho_spit_luigi_turn;
    return 1;
}

void dragohoho_spit_mario_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_end_attack(obj);
}

s32 dragohoho_spit_mario(struct Actor *obj)
{
    obj->state = dragohoho_spit_mario_turn;
    return 1;
}

void dragohoho_shot_land(struct Actor *shot)
{
    if (shot->motionLeft == 0)
    {
        play_sound(SE_SHOT_BURST, -1);
        effect_spawn_at(0xC4B, POS_PX(shot), shot);
        actor_release(shot);
    }
}

s32 fawful_ram(struct Actor *obj)
{
    obj->state = fawful_ram_approach;
    obj->onHit = fawful_ram_stop;
    return 1;
}

void fawful_shoot_luigi_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_end_attack(obj);
}

s32 fawful_shoot_luigi(struct Actor *obj)
{
    obj->state = fawful_shoot_luigi_turn;
    return 1;
}

void fawful_shoot_mario_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_end_attack(obj);
}

s32 fawful_shoot_mario(struct Actor *obj)
{
    obj->state = fawful_shoot_mario_turn;
    return 1;
}

void fawful_shot_land(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        play_sound(SE_SHOT_BURST, -1);
        sprite_set_action(obj, 1, 0, 0);
        contact_list_remove(obj);
        obj->state = fawful_shot_burst;
    }
}

void bowser_fire_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_CHARGE);
        obj->sprite->oam.flipX = 1;
        actor_end_attack(obj);
    }
}

void bowser_fire_grow(struct Actor *obj)
{
    struct Actor *child = obj->child;

    if (child->sprite->flags.animDone)
    {
        sprite_set_action(child, 1, 0, 0);
        obj->child->sprite->flags.mode = ANIM_LOOP;
        obj->timer = 8;
        obj->state = bowser_fire_burn;
    }
}

s32 bowser_fire(struct Actor *obj)
{
    obj->state = bowser_fire_approach;
    return 1;
}

void tolstar_throw_turn(struct Actor *obj)
{
    struct Actor *target = obj->target;
    u32 frames;

    BY_THROW(obj, frames, 8, 8, 8, 8);
    obj->timer = frames;
    if (target->part->id == PART_ID_MARIO)
        actor_play_timed(obj, 2, 8);
    if (target->part->id == PART_ID_LUIGI)
        actor_play_timed(obj, 6, 8);
    obj->savedState = tolstar_throw_swing;
}

void sweep_beam_past(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_BEAM);
        obj->part->body.timer = 0;
        obj->state = sweep_beam_move_on;
    }
}

void hoohooros_beam_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_end_attack(obj);
}

void hoohooros_beam_charge(struct Actor *obj)
{
    obj->timer = 12;
    actor_play_timed(obj, 2, 12);
    obj->savedState = hoohooros_beam_shoot;
}

void pillar_beam_charge(struct Actor *obj)
{
    obj->timer = 0x18;
    if (obj->target->part->id == PART_ID_MARIO)
        actor_play_timed(obj, 4, 0);
    if (obj->target->part->id == PART_ID_LUIGI)
        actor_play_timed(obj, 6, 0);
    obj->savedState = pillar_beam_shoot;
}

void dragohoho_stone_luigi_turn(struct Actor *obj)
{
    obj->timer = 5;
    actor_play_timed(obj, 6, 5);
    obj->savedState = dragohoho_stone_luigi_inhale;
}

void dragohoho_stone_mario_turn(struct Actor *obj)
{
    obj->timer = 5;
    actor_play_timed(obj, 2, 5);
    obj->savedState = dragohoho_stone_mario_inhale;
}

void dragohoho_spit_luigi_turn(struct Actor *obj)
{
    obj->timer = 5;
    actor_play_timed(obj, 6, 5);
    obj->savedState = dragohoho_spit_luigi_inhale;
}

void dragohoho_spit_mario_turn(struct Actor *obj)
{
    obj->timer = 5;
    actor_play_timed(obj, 2, 5);
    obj->savedState = dragohoho_spit_mario_inhale;
}

/* The hit ends the run. */
void fawful_ram_stop(struct Actor *obj)
{
    obj->motionLeft = 0;
    obj->timer = 0;
    sprite_set_action(obj, 2, 0, 0);
    obj->state = fawful_ram_back_off;
}

void fawful_ram_approach(struct Actor *obj)
{
    struct Actor *target = obj->target;

    MOVE_TO(obj, target->baseX + PIXELS(48), target->baseY, target->baseZ, 0x200);
    sprite_set_action(obj, 2, 0, 0);
    play_sound(SE_ENEMY_RUN, -1);
    obj->sprite->flags.mode = ANIM_LOOP;
    obj->state = fawful_ram_charge;
}

void fawful_shoot_luigi_turn(struct Actor *obj)
{
    obj->timer = 3;
    actor_play_timed(obj, 7, 3);
    obj->savedState = fawful_shoot_luigi_charge;
}

void fawful_shoot_mario_turn(struct Actor *obj)
{
    obj->timer = 3;
    actor_play_timed(obj, 2, 3);
    obj->savedState = fawful_shoot_mario_charge;
}

void fawful_shot_burst(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_release(obj);
}

/* Hurts the hero in every one of 8 frames, unless they are up in the air or hurt already. */
void bowser_fire_burn(struct Actor *obj)
{
    struct Actor *target = obj->target;

    if (!target->mode.hurt && target->posZ == 0)
        enemy_attack_hit(obj, target, 0xFF);
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, 7, 0, 0);
        sprite_set_action(obj->child, 2, 0, 0);
        obj->child->sprite->flags.mode = ANIM_HOLD_LAST;
        obj->state = bowser_fire_go_home;
    }
}

void bowser_fire_approach(struct Actor *obj)
{
    struct Actor *target = obj->target;

    play_sound(SE_ENEMY_CHARGE, -1);
    obj->targetX = target->baseX + PIXELS(72);
    obj->targetY = target->baseY;
    obj->targetZ = target->baseZ;
    obj->flags.absTarget = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion(obj);
    sprite_set_action(obj, 2, 0, 0);
    obj->state = bowser_fire_arrive;
}

void sweep_beam_move_on(struct Actor *obj)
{
    add_velocity(obj);
}

void dragohoho_stone_luigi_inhale(struct Actor *obj)
{
    PLAY_LOOP(obj, 7);
    obj->timer = 0x2d;
    obj->state = dragohoho_stone_luigi_lean;
}

void dragohoho_stone_mario_inhale(struct Actor *obj)
{
    PLAY_LOOP(obj, 3);
    obj->timer = 0x2d;
    obj->state = dragohoho_stone_mario_lean;
}

void dragohoho_spit_luigi_inhale(struct Actor *obj)
{
    PLAY_LOOP(obj, 7);
    obj->timer = 0x2d;
    obj->state = dragohoho_spit_luigi_lean;
}

void dragohoho_spit_mario_inhale(struct Actor *obj)
{
    PLAY_LOOP(obj, 3);
    obj->timer = 0x2d;
    obj->state = dragohoho_spit_mario_lean;
}

void fawful_ram_charge(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        contact_list_add_enemy(obj);
        PLAY_THEN(obj, 3, 0x18, fawful_ram_run);
    }
}

void fawful_shoot_luigi_charge(struct Actor *obj)
{
    PLAY_LOOP(obj, 8);
    obj->timer = 0xc;
    obj->state = fawful_shoot_luigi_lean;
}

void fawful_shoot_mario_charge(struct Actor *obj)
{
    PLAY_LOOP(obj, 3);
    obj->timer = 0xc;
    obj->state = fawful_shoot_mario_lean;
}

void bowser_fire_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_CHARGE);
        obj->timer = 0x18;
        actor_play_timed(obj, 3, 0x20);
        obj->savedState = bowser_fire_inhale;
    }
}

void dragohoho_stone_luigi_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, 8, 0, 0);
        obj->state = dragohoho_stone_luigi_fire;
    }
}

void dragohoho_stone_mario_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->state = dragohoho_stone_mario_fire;
    }
}

void dragohoho_spit_luigi_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, 8, 0, 0);
        obj->state = dragohoho_spit_luigi_fire;
    }
}

void dragohoho_spit_mario_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->state = dragohoho_spit_mario_fire;
    }
}

void fawful_ram_run(struct Actor *obj)
{
    struct Actor *target = obj->target;

    MOVE_TO(obj, target->baseX, target->baseY, obj->baseZ, 0x200);
    obj->timer = 0xA;
    PLAY_LOOP(obj, 4);
    play_sound(SE_APPARITION, -1);
    obj->state = fawful_ram_back_off;
}

void fawful_shoot_luigi_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, 9, 0, 0);
        obj->state = fawful_shoot_luigi_fire;
    }
}

void fawful_shoot_mario_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->state = fawful_shoot_mario_fire;
    }
}

void bowser_fire_inhale(struct Actor *obj)
{
    PLAY_LOOP(obj, 4);
    obj->state = bowser_fire_open_mouth;
    obj->timer = 0x1E;
}

void bowser_fire_open_mouth(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->state = bowser_fire_start;
    }
}
