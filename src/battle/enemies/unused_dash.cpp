/* An attack that nothing uses: the enemy runs at the hero. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/piranha_bean.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/sound.h"

static void unused_dash_approach(struct Actor *obj);
static void unused_dash_arrive(struct Actor *obj);
static void unused_dash_run(struct Actor *obj);
static void unused_dash_go_home(struct Actor *obj);
static void unused_dash_end(struct Actor *obj);

u32 unused_dash(struct Actor *obj)
{
    obj->state = unused_dash_approach;
    return 1;
}

static void unused_dash_approach(struct Actor *obj)
{
    path_set_end(obj, TO_PIXELS(obj->target->baseX) + 40, TO_PIXELS(obj->target->baseY), 0, FIXED(1));
    path_set_speed(obj, FIXED(2.5));
    obj->state = unused_dash_arrive;
}

static void unused_dash_arrive(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        path_set_frames(obj, 10);
        obj->state = unused_dash_run;
    }
}

static void unused_dash_run(struct Actor *obj)
{
    if (!path_advance(obj))
    {
        path_set_end(obj, TO_PIXELS(obj->target->baseX), TO_PIXELS(obj->target->baseY), 0, FIXED(1));
        path_set_speed(obj, FIXED(3));
        contact_list_add_enemy(obj);
        obj->state = unused_dash_go_home;
    }
}

static void unused_dash_go_home(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        path_set_end(obj, TO_PIXELS(obj->part->homeX), TO_PIXELS(obj->part->homeY),
                     TO_PIXELS(obj->part->homeZ), FIXED(1));
        path_set_speed(obj, FIXED(3.5));
        contact_list_remove(obj);
        obj->state = unused_dash_end;
    }
}

static void unused_dash_end(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        obj->state = NULL;
    }
}
