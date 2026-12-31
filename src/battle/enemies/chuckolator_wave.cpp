/* Attack of the Chuckolator: a wave along the ground. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/chuckolator.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/sound.h"

#define SE_CHUCKOLATOR_RAISES_SWORD 0x125

static void chuckolator_wave_end(struct Actor *obj);

/* No attack starts with this: the Chuckolator walks up to the hero before it sends the wave, and back
 * afterwards. */
void chuckolator_wave_walk(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, CHUCKOLATOR_WALKS, SAME_SPRITE, 0);

        obj->targetX = obj->target->part->homeX + 80 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = 0x100;
        obj->motionStart = 0;
        start_motion(obj);

        obj->timer = 10;
        obj->state = chuckolator_wave_walk_on;
    }
}

void chuckolator_wave_release(struct Actor *obj)
{
    struct Actor *child;

    if ((++obj->timer) == 30)
        play_sound(SE_CHUCKOLATOR_RAISES_SWORD, -1);
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, CHUCKOLATOR_STRIKES, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_CHUCKOLATOR_STRIKES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        child = actor_spawn(obj->part, SPRITE_CHUCKOLATOR_WAVE, obj->baseX / ONE_PIXEL - 17,
                            obj->baseY / ONE_PIXEL + 2, obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
        obj->child = child;
        child->shadow = 4;
        child->work[VELOCITY_X] = obj->work[VELOCITY_X];
        child->hitOnce = obj->hitOnce;
        child->skipHurt = 0;

        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        child->target = obj->target;

        contact_list_add_enemy(child);

        child->handlers[CONTACT_BODY] = chuckolator_wave_touch;
        child->handlers[CONTACT_HAMMER] = chuckolator_wave_hit_by_hammer;
        child->drawGroup = obj->drawGroup;
        child->state = chuckolator_wave_roll;
        play_sound(SE_GROUND_WAVE, -1);

        obj->state = chuckolator_wave_end;
    }
}

static void chuckolator_wave_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, CHUCKOLATOR_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}
