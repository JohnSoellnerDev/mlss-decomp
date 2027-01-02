/* Attack of the Koopalings Ludwig and Roy: the spin in their shells. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_screen.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/koopaling_shell.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_work.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* Ludwig and Roy spinning in their shells */
enum ShellSpinWork
{
    SHELL_SPIN_SPEED,
    SHELL_SPIN_PATH,
    SHELL_SPIN_X, /* where he starts; as an argument: 1 for the other way round */
    SHELL_SPIN_Y
};

/* work[SHELL_SPIN_PATH] */
enum ShellPath
{
    SHELL_TO_MARIO = 0, /* and back */
    SHELL_TO_LUIGI = 1,
    SHELL_ROUND_HEROES = 2,
    SHELL_ROUND_FIELD = 3
};

static void koopaling_spin_there_and_back(Actor *obj);
static void koopaling_spin_round_heroes(Actor *obj);
static void koopaling_spin_round_field(Actor *obj);

/* The arguments: the speed (0: everything at random), the path (SHELL_*) and whether it goes the other way
 * round. */
bool koopaling_spin(Actor *obj)
{
    if (obj->work[SHELL_SPIN_SPEED] == 0)
    {
        /* pixels per frame on the straight paths; the two round paths add it to the angle instead */
        obj->work[SHELL_SPIN_SPEED] = Q8(2.0);
        obj->work[SHELL_SPIN_PATH] = mt19937_next() & 3;
        obj->work[SHELL_SPIN_X] = mt19937_next() & 1;
    }

    obj->timer = 0;
    if (obj->work[SHELL_SPIN_X] != 0)
        obj->work[SHELL_SPIN_SPEED] = -obj->work[SHELL_SPIN_SPEED];

    switch (obj->work[SHELL_SPIN_PATH])
    {
    case SHELL_TO_MARIO:
    case SHELL_TO_LUIGI:
        obj->target = &gWorld->slots[obj->work[SHELL_SPIN_PATH] + SLOT_MARIO]->body;
        obj->hitOnce = 0;
        obj->skipHurt = 0;
        contact_list_add_enemy(obj);
        obj->timer = 8;

        obj->work[SHELL_SPIN_X] = obj->baseX;
        obj->work[SHELL_SPIN_Y] = obj->baseY;
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->dx = obj->work[SHELL_SPIN_SPEED];
        obj->state = koopaling_spin_there_and_back;
        play_sound(SE_WHIRL_LOOP, -1);
        break;

    case SHELL_ROUND_HEROES:
        obj->hitOnce = 0;
        obj->skipHurt = 0;
        contact_list_add_enemy(obj);
        obj->targetX = (gWorld->slots[SLOT_MARIO]->body.baseX + gWorld->slots[SLOT_LUIGI]->body.baseX) / 2;
        obj->targetY = (gWorld->slots[SLOT_MARIO]->body.baseY + gWorld->slots[SLOT_LUIGI]->body.baseY) / 2;
        obj->targetZ = (obj->baseX - obj->targetX) / ONE_PIXEL;

        obj->timer = 8;
        obj->ground = 0;
        obj->state = koopaling_spin_round_heroes;
        play_sound(SE_WHIRL_LOOP, -1);
        break;

    case SHELL_ROUND_FIELD:
        obj->hitOnce = 0;
        obj->skipHurt = 0;
        contact_list_add_enemy(obj);

        obj->targetX = obj->baseX / ONE_PIXEL - 84;
        obj->timer = 8;
        obj->ground = 0;
        obj->state = koopaling_spin_round_field;
        play_sound(SE_WHIRL_LOOP, -1);
        break;
    }

    return true;
}

/* Dust on the side he spins to */
static void spin_dust(Actor *obj)
{
    if (obj->ground > FULL_SPIN / 2)
        effect_spawn_at(EFFECT_SPIN_DUST_LEFT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
    else
        effect_spawn_at(EFFECT_SPIN_DUST_RIGHT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

    obj->timer = 8;
}

/* The spinning shell goes to and fro along its line; it turns back at the left edge and stops at its
 * start. */
static void koopaling_spin_there_and_back(Actor *obj)
{
    s32 lineDx = obj->work[SHELL_SPIN_X] - obj->targetX;
    s32 lineDy = obj->work[SHELL_SPIN_Y] - obj->targetY;

    /* A puff of dust every 8 frames, on the other side for the way back */
    if (--obj->timer <= 0)
    {
        spin_dust(obj);
    }

    /* the shell moves one step along the line */
    obj->pos.x -= obj->work[SHELL_SPIN_SPEED];
    obj->pos.y = lineDy * (obj->pos.x - obj->work[SHELL_SPIN_X]) / lineDx + obj->work[SHELL_SPIN_Y];

    /* the shell is off the left edge: it turns back */
    if (obj->pos.x / ONE_PIXEL < -32)
    {
        contact_list_remove(obj);
        obj->work[SHELL_SPIN_SPEED] = -obj->work[SHELL_SPIN_SPEED];
        contact_list_add_enemy(obj);
    }
    else if (obj->pos.x > obj->work[SHELL_SPIN_X])
    {
        contact_list_remove(obj);
        obj->state = NULL;
        sound_stop_song(SE_WHIRL_LOOP);
    }
}

static void koopaling_spin_round_heroes(Actor *obj)
{
    s32 angle = (obj->ground / 256) & 0xFF;

    /* A puff of dust every 8 frames, on the other side for the way back */
    if (--obj->timer <= 0)
    {
        spin_dust(obj);
    }

    obj->pos.x = gCosineTable[angle & 0xFF] / 64 * obj->targetZ + obj->targetX;
    obj->pos.y = gSineTable[angle & 0xFF] / 64 * 16 + obj->targetY;
    obj->ground += obj->work[SHELL_SPIN_SPEED];

    /* the angle left -0x10000 .. 0x10000: a full turn is done */
    if (obj->ground < -FULL_SPIN || obj->ground > FULL_SPIN)
    {
        contact_list_remove(obj);
        obj->state = NULL;
        sound_stop_song(SE_WHIRL_LOOP);
    }
}

static void koopaling_spin_round_field(Actor *obj)
{
    s32 angle = (obj->ground / 256) & 0xFF;

    /* A puff of dust every 8 frames, on the other side for the way back */
    if (--obj->timer <= 0)
    {
        spin_dust(obj);
    }

    obj->pos.x = gCosineTable[angle & 0xFF] / 64 * obj->targetX + 84 * ONE_PIXEL;
    obj->pos.y = gSineTable[angle & 0xFF] / 64 * 32 + 108 * ONE_PIXEL;
    obj->ground += obj->work[SHELL_SPIN_SPEED];

    /* the angle left -0x10000 .. 0x10000: a full turn is done */
    if (obj->ground < -FULL_SPIN || obj->ground > FULL_SPIN)
    {
        contact_list_remove(obj);
        obj->state = NULL;
        sound_stop_song(SE_WHIRL_LOOP);
    }
}
