/* Attack of the Sharpea: a dash at the hero. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/lakipea.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/sound.h"

enum SharpeaAction
{
    SHARPEA_STANDS = 0,
    SHARPEA_RUNS = 2,
    SHARPEA_HOPS = 3, /* one picture */
    SHARPEA_CHARGES = 4,
    SHARPEA_BACKS_OFF = 5,
    SHARPEA_UNCURLS = 6 /* out of the egg */
};

static void sharpea_dash_run(struct Actor *obj);
static void sharpea_dash_back_off(struct Actor *obj);
static void sharpea_dash_approach(struct Actor *obj);
static void sharpea_dash_hop(struct Actor *obj);
static s32 sharpea_dash_touch(struct Actor *obj, struct Actor *partner, s32 face);
static s32 sharpea_dash_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
static void sharpea_dash_stop(struct Actor *obj);

static void sharpea_dash_hopping(struct Actor *obj)
{
    obj->dx = obj->dx * 260 / 256;
    obj->dy = obj->dy * 260 / 256;
    obj->dh += obj->dhStep;

    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->pos.z <= obj->part->homeZ)
    {
        obj->pos.z = obj->part->homeZ;

        obj->timer = obj->work[ARG_DELAY];
        actor_play_timed(obj, SHARPEA_HOPS, 0);
        obj->savedState = sharpea_dash_run;
    }
}

static void sharpea_dash_run(struct Actor *obj)
{
    play_sound(SE_ENEMY_RUN, -1);
    obj->targetX = obj->target->part->homeX;
    obj->targetY = obj->target->part->homeY;
    obj->targetZ = obj->target->part->homeZ;
    obj->targetZ = obj->baseZ;

    obj->arrived = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion(obj);

    sprite_set_action(obj, SHARPEA_CHARGES, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;

    obj->timer = 16;

    obj->state = sharpea_dash_back_off;
}

static void sharpea_dash_back_off(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer <= 0)
    {
        contact_list_remove(obj);
        play_sound(SE_ENEMY_RUN, -1);

        obj->targetX = obj->baseX + 40 * ONE_PIXEL;
        obj->targetY = obj->baseY;
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = 0x400;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, SHARPEA_BACKS_OFF, SAME_SPRITE, 0);

        obj->state = sharpea_dash_stop;
    }
}

/* The argument: how long it takes aim after its hop, in frames. */
u32 sharpea_dash(struct Actor *obj)
{
    obj->state = sharpea_dash_approach;
    return 1;
}

static void sharpea_dash_approach(struct Actor *obj)
{
    play_sound(SE_ENEMY_RUN, -1);

    obj->targetX = obj->target->part->homeX + 40 * ONE_PIXEL;
    obj->targetY = obj->target->part->homeY;
    obj->targetZ = obj->target->part->homeZ;

    obj->arrived = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion(obj);

    sprite_set_action(obj, SHARPEA_RUNS, SAME_SPRITE, 0);
    obj->state = sharpea_dash_hop;
}

static void sharpea_dash_hop(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        play_sound(SE_HOP, -1);
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, 0, 20 * ONE_PIXEL, 0x4CC, 260, NULL);
        sprite_set_action(obj, SHARPEA_HOPS, SAME_SPRITE, 0);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = sharpea_dash_touch;
        obj->handlers[CONTACT_HAMMER] = sharpea_dash_hit_by_hammer;

        obj->state = sharpea_dash_hopping;
    }
}

static s32 sharpea_dash_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    return enemy_attack_hit(obj, partner, face);
}

static s32 sharpea_dash_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    return enemy_hit_by_hammer(obj, partner, face);
}

static void sharpea_dash_stop(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        sprite_set_action(obj, SHARPEA_RUNS, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}
