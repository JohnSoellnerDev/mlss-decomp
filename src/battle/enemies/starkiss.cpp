/* Attack of the Starkiss: it blows a kiss along a curved path. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/starkiss.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "effect/point_model.h"
#include "math/mt19937.h"
#include "math/spline_path.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/spline_path.h"
#include "struct/sprite.h"
#include "system/heap.h"
#include "system/sound.h"

enum StarkissAction
{
    STARKISS_HOPS = 2, /* twice */
    STARKISS_WALKS = 3,
    STARKISS_MEANS_MARIO = 4, /* it sways */
    STARKISS_MEANS_LUIGI = 5, /* it bows and stands up again */
    STARKISS_PUCKERS_UP = 6,
    STARKISS_BLOWS_KISS = 7,
    STARKISS_WALKS_HOME = 8
};

enum StarkissEffect
{
    EFFECT_STARKISS_HOPS = 0x12A3,       /* small white rings */
    EFFECT_STARKISS_BLOWS_KISS = 0x12AB, /* specks fly apart */
    EFFECT_KISS_BURST = 0x12CD
};

enum StarkissSound
{
    SE_STARKISS_HAS_KISSED = 0xD8
};

extern s16 gKissPathPoints[][2];
extern const s16 gKissPathOffsets[][4][2];
extern const s16 gKissPathSpeeds[];
extern s32 gKissPathX;
extern s32 gKissPathY;

static void kiss_start(struct Actor *obj);
static void starkiss_kiss_start(struct Actor *obj);
static void starkiss_kiss_walk(struct Actor *obj);
static void starkiss_kiss_show_hero(struct Actor *obj);
static void starkiss_kiss_pucker(struct Actor *obj);
static void starkiss_kiss_end(struct Actor *obj);
static s32 kiss_touch(struct Actor *obj, struct Actor *partner, s32 face);
static void kiss_burst_on_hero(struct Actor *obj);
static s32 kiss_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);
static void kiss_burst(struct Actor *obj);
static void kiss_fly(struct Actor *obj);

static void starkiss_kiss_blow(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, STARKISS_BLOWS_KISS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_STARKISS_BLOWS_KISS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        child = actor_spawn(obj->part, FX_SPRITE_HEART, obj->baseX / ONE_PIXEL - 12,
                            obj->baseY / ONE_PIXEL + 2, obj->baseZ / ONE_PIXEL + 16, obj->sprite->flipX, 1);
        obj->child = child;
        child->shadow = 1;

        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;
        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        child->target = obj->target;

        contact_list_add_enemy(child);

        child->handlers[CONTACT_BODY] = kiss_touch;
        child->handlers[CONTACT_JUMP] = kiss_hit_by_jump;
        child->drawGroup = obj->drawGroup;
        child->timer = 0;
        child->work[CURVE_PATH] = obj->work[CURVE_PATH];
        child->state = kiss_start;
        play_sound(SE_ENEMY_SCURRY, -1);

        obj->state = starkiss_kiss_end;
    }
}

/* From the Starkiss through four points around the hero. */
static void kiss_start(struct Actor *obj)
{
    s32 i;

    gActorSplinePath = new (0, "BTSL", 0) SplinePath();
    gKissPathPoints[0][0] = obj->baseX / ONE_PIXEL;
    gKissPathPoints[0][1] = obj->baseY / ONE_PIXEL;
    for (i = 1; i <= 4; i++)
    {
        gKissPathPoints[i][0] =
            obj->target->part->homeX / ONE_PIXEL + gKissPathOffsets[obj->work[CURVE_PATH]][i - 1][0];
        gKissPathPoints[i][1] =
            obj->target->part->homeY / ONE_PIXEL + gKissPathOffsets[obj->work[CURVE_PATH]][i - 1][1];
    }

    gActorSplinePath->start(gKissPathPoints, 5, gKissPathSpeeds[obj->work[CURVE_PATH]]);

    obj->state = kiss_fly;
}

u32 starkiss_kiss(struct Actor *obj)
{
    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[CURVE_HERO] = PARTY_MARIO;
    else
        obj->work[CURVE_HERO] = PARTY_LUIGI;

    obj->work[CURVE_PATH] = mt19937_next() % 3;
    obj->state = starkiss_kiss_start;

    return 1;
}

static void starkiss_kiss_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, STARKISS_HOPS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_STARKISS_HOPS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = starkiss_kiss_walk;
    }
}

static void starkiss_kiss_walk(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, STARKISS_WALKS, SAME_SPRITE, 0);

        obj->targetX = 96 * ONE_PIXEL;
        obj->targetY = 104 * ONE_PIXEL;
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);

        obj->state = starkiss_kiss_show_hero;
    }
}

static void starkiss_kiss_show_hero(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work[CURVE_HERO] == PARTY_MARIO)
            sprite_set_action(obj, STARKISS_MEANS_MARIO, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, STARKISS_MEANS_LUIGI, SAME_SPRITE, 0);

        obj->timer = 1;
        obj->state = starkiss_kiss_pucker;
    }
}

static void starkiss_kiss_pucker(struct Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, STARKISS_PUCKERS_UP, SAME_SPRITE, 0);
        play_sound(SE_TAKE_HOLD, -1);
        obj->state = starkiss_kiss_blow;
    }
}

static void starkiss_kiss_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        play_sound(SE_STARKISS_HAS_KISSED, -1);
        sprite_set_action(obj, STARKISS_WALKS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static s32 kiss_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    obj->state = kiss_burst_on_hero;
    sound_stop_song(SE_ENEMY_SCURRY);

    return 0;
}

static void kiss_burst_on_hero(struct Actor *obj)
{
    effect_spawn_at(EFFECT_KISS_BURST, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL,
                    obj);
    obj->state = NULL;
    delete gActorSplinePath;
    actor_release(obj);
}

static s32 kiss_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 contact = jump_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    obj->state = kiss_burst;
    sound_stop_song(SE_ENEMY_SCURRY);
    return CONTACT_PARRIED;
}

static void kiss_burst(struct Actor *obj)
{
    effect_spawn_at(EFFECT_KISS_BURST, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL,
                    obj);
    delete gActorSplinePath;
    actor_release(obj);
}

static void kiss_fly(struct Actor *obj)
{
    s32 screen[3];

    if (gActorSplinePath->step(&gKissPathX, &gKissPathY) == true)
    {
        obj->pos.x = gKissPathX;
        obj->pos.y = gKissPathY;

        screen[0] = gKissPathX / ONE_PIXEL;
        screen[1] = gKissPathY / ONE_PIXEL;
        screen[2] = obj->pos.z / ONE_PIXEL;
        world_to_screen(&screen[0], &screen[1], &screen[2], 0);
    }
    else
    {
        delete gActorSplinePath;
        actor_release(obj);
    }
}
