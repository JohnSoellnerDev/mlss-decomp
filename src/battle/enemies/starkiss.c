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
#include "effect/battle_effects.h"
#include "effect/point_model.h"
#include "math/mt19937.h"
#include "math/spline_path.h"
#include "struct/actor.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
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
    EFFECT_STARKISS_HOPS = 0x12A3, /* small white rings */
    EFFECT_STARKISS_BLOWS_KISS = 0x12AB, /* specks fly apart */
    EFFECT_KISS_BURST = 0x12CD
};

enum StarkissSound
{
    SE_STARKISS_HAS_KISSED = 0xD8
};

void starkiss_kiss_blow(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, STARKISS_BLOWS_KISS, 0, 0);
        effect_spawn_at(EFFECT_STARKISS_BLOWS_KISS, BASE_PX(obj), obj);
        child = actor_spawn(obj->part, FX_SPRITE_HEART, TO_PIXELS(obj->baseX) - 12, TO_PIXELS(obj->baseY) + 2,
                            TO_PIXELS(obj->baseZ) + 16, obj->sprite->oam.flipX, 1);
        obj->child = child;
        obj_child_flags(obj, child, 1);
        SEND_SHOT(child, obj);
        child->handlers[CONTACT_BODY] = kiss_touch;
        child->handlers[CONTACT_JUMP] = kiss_hit_by_jump;
        child->drawGroup = obj->drawGroup;
        child->timer = 0;
        child->work.curve.path = obj->work.curve.path;
        child->state = kiss_start;
        play_sound(SE_ENEMY_SCURRY, -1);
        obj->state = starkiss_kiss_end;
    }
}

extern s16 gKissPathPoints[][2];
extern const s16 gKissPathOffsets[][4][2];
extern const s16 gKissPathSpeeds[];
extern const u8 gHeapTagKissPath[];

/* From the Starkiss through four points around the hero. */
void kiss_start(struct Actor *obj)
{
    START_CURVE(obj, gKissPathPoints, gKissPathOffsets, gHeapTagKissPath,
                gKissPathSpeeds[obj->work.curve.path]);
    obj->state = kiss_fly;
}

extern s32 gKissPathX;
extern s32 gKissPathY;

void kiss_fly(struct Actor *obj)
{
    s32 screen[3];

    if (spline_path_step(gActorSplinePath, &gKissPathX, &gKissPathY) == true)
    {
        obj->posX = gKissPathX;
        obj->posY = gKissPathY;
        screen[0] = TO_PIXELS(gKissPathX);
        screen[1] = TO_PIXELS(gKissPathY);
        screen[2] = TO_PIXELS(obj->posZ);
        world_to_screen(&screen[0], &screen[1], &screen[2], 0);
    }
    else
    {
        heap_delete(gActorSplinePath);
        actor_release(obj);
    }
}

s32 kiss_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 contact = jump_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;
    obj->state = kiss_burst;
    sound_stop_song(SE_ENEMY_SCURRY);
    return CONTACT_PARRIED;
}

s32 kiss_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    obj->state = kiss_burst_on_hero;
    sound_stop_song(SE_ENEMY_SCURRY);
    return 0;
}

void starkiss_kiss_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        play_sound(SE_STARKISS_HAS_KISSED, -1);
        sprite_set_action(obj, STARKISS_WALKS_HOME, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

u32 starkiss_kiss(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.curve.hero, obj);
    obj->work.curve.path = mt19937_next() % 3;
    obj->state = starkiss_kiss_start;
    return 1;
}

void kiss_burst(struct Actor *obj)
{
    effect_spawn_at(EFFECT_KISS_BURST, BASE_PX(obj), obj);
    heap_delete(gActorSplinePath);
    actor_release(obj);
}

void kiss_burst_on_hero(struct Actor *obj)
{
    effect_spawn_at(EFFECT_KISS_BURST, BASE_PX(obj), obj);
    obj->state = NULL;
    heap_delete(gActorSplinePath);
    actor_release(obj);
}

void starkiss_kiss_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, STARKISS_HOPS, 0, 0);
        effect_spawn_at(EFFECT_STARKISS_HOPS, BASE_PX(obj), obj);
        obj->state = starkiss_kiss_walk;
    }
}

void starkiss_kiss_walk(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, STARKISS_WALKS, 0, 0);
        MOVE_TO(obj, PIXELS(96), PIXELS(104), obj->baseZ, 0x200);
        obj->state = starkiss_kiss_show_hero;
    }
}

void starkiss_kiss_show_hero(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work.curve.hero == PARTY_MARIO)
            sprite_set_action(obj, STARKISS_MEANS_MARIO, 0, 0);
        else
            sprite_set_action(obj, STARKISS_MEANS_LUIGI, 0, 0);
        obj->timer = 1;
        obj->state = starkiss_kiss_pucker;
    }
}

void starkiss_kiss_pucker(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, STARKISS_PUCKERS_UP, 0, 0);
        play_sound(SE_TAKE_HOLD, -1);
        obj->state = starkiss_kiss_blow;
    }
}
