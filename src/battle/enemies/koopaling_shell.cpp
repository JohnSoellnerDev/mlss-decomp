/* Attacks of the Koopalings: Roy's and Morton's shock waves, and the spin of Ludwig and Roy in their
 * shells. */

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
#include "battle/enemies/unpacking.h"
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

/* Morton and Roy */
enum QuakeWork
{
    QUAKE_WAVES,
    QUAKE_INTERVAL, /* frames between two waves */
    QUAKE_X,        /* where he jumps, in pixels; then the frames of one turn in the air */
    QUAKE_COUNT
};

/* one of their shock waves */
enum ShockWaveWork
{
    SHOCK_WAVE_RADIUS, /* 8.8 */
    SHOCK_WAVE_HIT_TARGET,
    SHOCK_WAVE_HIT_OTHER
};

/* What Roy and Morton do for the shock waves */
enum RoyAction
{
    ROY_WALKS_TO_HIS_PLACE = 9,
    ROY_CROUCHES = 10,
    ROY_LEAPS = 11,
    ROY_TURNS_OVER = 12,
    ROY_HANGS_IN_THE_AIR = 13, /* between two turns */
    ROY_FALLS = 14,
    ROY_LANDS = 15,
    ROY_WALKS_HOME = 16
};

/* The task roy_quake_landed starts (draw_task_add) to run shock_wave_tile_task. */
struct ShockWaveTask
{
    u8 filler0[4]; /* unknown */
    u32 active;    /* 0 ends the task */
    Actor *part;
};

static void roy_quake_spin(Actor *obj);
static void roy_quake_landed(Actor *obj);
static void shock_wave_tile_task(ShockWaveTask *task);
static void roy_quake_send_waves(Actor *obj);
static void shock_wave_spread(Actor *obj);

/* A wave with its chain of sprites, at Roy's feet. */
static void shock_wave_start(Actor *wave, Actor *obj)
{
    wave->work[SHOCK_WAVE_HIT_OTHER] = 0;
    wave->attack = obj->attack;
    wave->target = obj->target;
    wave->targetX = wave->pos.x;
    wave->targetY = wave->pos.y;
    wave->dx = 0;

    for (s32 i = 0; i < 19; i++)
    {
        SpriteNode *node = sprite_node_alloc(wave->baseX, wave->baseY, wave->baseZ);

        node->next = wave->pos.next;
        wave->pos.next = node;
    }

    wave->state = shock_wave_spread;
}

/* Roy lands from his jump: a thud, and a shock wave spreads from the landing spot. */
static void roy_quake_fall(Actor *obj)
{
    obj->pos.z += obj->targetZ;
    obj->targetZ -= obj->dhStep;

    if (obj->pos.z <= 0)
    {
        effect_spawn_at(EFFECT_ROY_LANDS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL + 2,
                        obj->baseZ / ONE_PIXEL, obj);
        play_sound(SE_THUD, -1);

        /* a new shock wave is made at Roy's spot */
        Actor *wave = actor_spawn(obj->part, 0, obj->baseX / ONE_PIXEL - 20, obj->baseY / ONE_PIXEL - 8,
                                  obj->baseZ / ONE_PIXEL, 1, 1);
        wave->child = obj->child;
        obj->child = wave;

        shock_wave_start(wave, obj);
        sprite_set_action(obj, ROY_LANDS, SAME_SPRITE, 0);
        obj->timer = 1;
        obj->state = roy_quake_landed;
    }
}

/* He turns over in the air once for each shock wave he is going to send. The arguments: their number (0: 1 to
 * 4), the frames between two, and where he jumps, in pixels. */
bool roy_quake(Actor *obj)
{
    if (obj->work[QUAKE_WAVES] == 0)
    {
        obj->work[QUAKE_WAVES] = (mt19937_next() & 3) + 1;
        obj->work[QUAKE_INTERVAL] = 40;
        obj->work[QUAKE_X] = 140;
    }

    obj->timer = 0;
    obj->state = roy_quake_approach;
    return true;
}

void roy_quake_approach(Actor *obj)
{
    if (is_unpacking() == 0)
    {
        obj->targetX = obj->work[QUAKE_X] * ONE_PIXEL;
        obj->targetY = 106 * ONE_PIXEL;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionSpeed = Q8(2.5);
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, ROY_WALKS_TO_HIS_PLACE, SAME_SPRITE, 0);
        obj->state = roy_quake_crouch;
    }
}

void roy_quake_crouch(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, ROY_CROUCHES, SAME_SPRITE, 0);
        obj->state = roy_quake_jump;
    }
}

void roy_quake_jump(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        effect_spawn_at(EFFECT_ROY_LEAPS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL + 2,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->targetZ = 8 * ONE_PIXEL;
        obj->dhStep = 128;
        sprite_set_action(obj, ROY_LEAPS, SAME_SPRITE, 0);
        play_sound(SE_JUMP, -1);
        obj->state = roy_quake_rise;
    }
}

void roy_quake_rise(Actor *obj)
{
    obj->pos.z += obj->targetZ;
    obj->targetZ -= obj->dhStep;

    if (obj->targetZ <= 0)
    {
        obj->pos.z += 16 * ONE_PIXEL;
        obj->work[QUAKE_X] = 12;
        obj->work[QUAKE_COUNT] = 0;
        sprite_set_action(obj, ROY_TURNS_OVER, SAME_SPRITE, 0);
        play_sound(SE_APPARITION, -1);
        obj->state = roy_quake_spin;
    }
}

static void roy_quake_spin(Actor *obj)
{
    obj->sprite->rotation += 0x1400;

    if (++obj->work[QUAKE_COUNT] >= obj->work[QUAKE_X])
    {
        obj->timer++;
        obj->sprite->rotation = 0;
        obj->work[QUAKE_COUNT] = 0;
        obj->pos.z -= 16 * ONE_PIXEL;
        obj->state = roy_quake_next_spin;
        sprite_set_action(obj, ROY_HANGS_IN_THE_AIR, SAME_SPRITE, 0);
    }
}

void roy_quake_next_spin(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->timer < obj->work[QUAKE_WAVES])
        {
            obj->pos.z += 16 * ONE_PIXEL;
            sprite_set_action(obj, ROY_TURNS_OVER, SAME_SPRITE, 0);
            play_sound(SE_APPARITION, -1);
            obj->state = roy_quake_spin;
        }
        else
        {
            obj->timer = 0;
            sprite_set_action(obj, ROY_FALLS, SAME_SPRITE, 0);
            obj->state = roy_quake_fall;
        }
    }
}

static void roy_quake_landed(Actor *obj)
{
    MEM_COPY(OBJ_PALETTE(15), gWorkBuf->savedPalettes[15], PALETTE_SIZE);
    gActiveObjList->palSlots[14] = gActiveObjList->palSlots[15];
    gActiveObjList->palSlots[15] |= OBJ_SLOT_FREE;
    draw_task_add(shock_wave_tile_task, obj);
    obj->state = roy_quake_send_waves;
}

/* Gives each point of all shock waves its two tiles; when the last wave is gone it puts back the palette and
 * ends. */
static void shock_wave_tile_task(ShockWaveTask *task)
{
    Actor *part = task->part;

    if (part->child != NULL)
    {
        u32 tile = 512;

        layer_tile_find_free_palettes();

        /* each wave is a chain of actors; each of their points gets the next two tiles */
        for (Actor *chain = part->child; chain != NULL; chain = chain->child)
        {
            for (SpriteNode *node = &chain->pos; node != NULL; node = node->next)
            {
                place_layer_tile(node->x / ONE_PIXEL, node->y / ONE_PIXEL, node->z / ONE_PIXEL, 1, tile);
                tile += 2;
            }
        }
    }
    else
    {
        MEM_COPY(gWorkBuf->savedPalettes[15], OBJ_PALETTE(15), PALETTE_SIZE);
        gSys.objPalDirty |= 1 << 15;
        gActiveObjList->palSlots[15] = gActiveObjList->palSlots[14];
        gActiveObjList->palSlots[14] = gActiveObjList->palSlots[13];

        /* the palettes lent to the waves are given back */
        for (s32 i = 0; i < 15; i++)
        {
            if (gActiveObjList->palSlots[i] == PAL_SLOT_LENT)
                gActiveObjList->palSlots[i] = OBJ_SLOT_FREE;
        }

        task->active = 0;
    }
}

/* Roy sends out shock waves one after another; after the last, he walks home. */
static void roy_quake_send_waves(Actor *obj)
{
    /* a wave goes out each interval of frames */
    obj->work[QUAKE_COUNT] += 1;

    if (obj->work[QUAKE_COUNT] >= obj->work[QUAKE_INTERVAL])
    {
        obj->work[QUAKE_COUNT] = 0;
        obj->timer += 1;

        if (obj->timer <= obj->work[QUAKE_WAVES])
        {
            /* each wave is a new actor, linked to Roy */
            Actor *wave = actor_spawn(obj->part, 0, obj->baseX / ONE_PIXEL - 20, obj->baseY / ONE_PIXEL - 8,
                                      obj->baseZ / ONE_PIXEL, 1, 1);

            wave->child = obj->child;
            obj->child = wave;

            wave->work[SHOCK_WAVE_RADIUS] = 0;
            wave->work[SHOCK_WAVE_HIT_TARGET] = 0;

            /* the wave starts to spread */
            shock_wave_start(wave, obj);
        }
        else
        {
            /* the last wave is out: Roy walks home */
            sprite_set_action(obj, ROY_WALKS_HOME, SAME_SPRITE, 0);
            obj->state = enemy_go_home_when_there;
        }
    }
}

/* Half a ring of up to 20 points that grows faster and faster. It hits each hero on the ground once. */
static void shock_wave_spread(Actor *obj)
{
    obj->dx += 0x14;
    obj->work[SHOCK_WAVE_RADIUS] += obj->dx;
    s32 radius = obj->work[SHOCK_WAVE_RADIUS] / ONE_PIXEL;
    SpriteNode *node = &obj->pos;
    SpriteNode *prev = node;

    /* at radius 10 the quake sound plays */
    if (radius == 10)
        play_sound(SE_QUAKE, -1);

    s32 i = 0;

    /* each point of the ring gets its angle */
    while (node != NULL)
    {
        s32 angle = DIV(i * 96, 20) + 80;

        node->x = obj->targetX + radius * (gCosineTable[angle & 0xFF] / 64);
        node->y = obj->targetY + (radius * (gSineTable[angle & 0xFF] / 64)) / 2;

        /* a point that is high enough ends the ring: the rest is freed */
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

    /* the wave hits the hero it passes, once */
    Actor *partner = obj->target;
    s32 dxp = (partner->baseX - obj->targetX) / ONE_PIXEL;

    s32 dyp = (partner->baseY - obj->targetY) / ONE_PIXEL;
    s32 dist = gSqrt(dxp * dxp + (dyp * 2) * (dyp * 2));
    if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 &&
        partner->baseZ < 8 * ONE_PIXEL && obj->work[SHOCK_WAVE_HIT_TARGET] == 0)
    {
        enemy_attack_hit(obj, partner, FACE_UNKNOWN);
        obj->work[SHOCK_WAVE_HIT_TARGET] = 1;
    }

    /* the other hero is checked the same way */
    ActorPart *cand = other_active_hero(partner->part);
    if (cand != NULL)
    {
        partner = &cand->body;
        dxp = (partner->baseX - obj->targetX) / ONE_PIXEL;

        dyp = (partner->baseY - obj->targetY) / ONE_PIXEL;
        dist = gSqrt(dxp * dxp + (dyp * 2) * (dyp * 2));
        if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 &&
            partner->baseZ < 8 * ONE_PIXEL && obj->work[SHOCK_WAVE_HIT_OTHER] == 0)
        {
            enemy_attack_hit(obj, partner, FACE_UNKNOWN);
            obj->work[SHOCK_WAVE_HIT_OTHER] = 1;
        }
    }

    /* the wave is gone when it is 200 pixels wide */
    if (radius >= 200)
        actor_release(obj);
}

void unused_roy_quake_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, ROY_WALKS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}
