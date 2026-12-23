/* Attacks of the Koopalings: Roy's and Morton's shock waves, and the spin of Ludwig and Roy in their
 * shells. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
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
#include "struct/battle_sound.h"
#include "struct/battle_work.h"
#include "struct/obj_list_head.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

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

/* ActorWork.shellSpin.path */
enum ShellPath
{
    SHELL_TO_MARIO = 0, /* and back */
    SHELL_TO_LUIGI = 1,
    SHELL_ROUND_HEROES = 2,
    SHELL_ROUND_FIELD = 3
};

enum ShellEffect
{
    EFFECT_ROY_LEAPS = 0x2734,
    EFFECT_ROY_LANDS = 0x273D, /* the map shakes, dust all around */
    EFFECT_SPIN_DUST_LEFT = 0x27A9,
    EFFECT_SPIN_DUST_RIGHT = 0x27B2
};

#define SE_SHELL_SPIN 0xDB

/* The task roy_quake_landed starts (draw_task_add) to run shock_wave_tile_task. */
struct ShockWaveTask
{
    u8 filler0[4];
    u32 active; /* 0 ends the task */
    struct Actor *part;
};

/* Starts a shock wave where the actor stands: twenty points at the same place. Only the first one relies on
 * actor_spawn to clear all of it. */
static inline void shock_wave_create(struct Actor *obj, s32 first)
{
    struct Actor *wave;
    struct SpriteNode *node;
    s32 i;

    wave = actor_spawn(obj->part, 0, TO_PIXELS(obj->baseX) - 0x14, TO_PIXELS(obj->baseY) - 8,
                       TO_PIXELS(obj->baseZ), 1, 1);
    wave->child = obj->child;
    obj->child = wave;
    if (!first)
    {
        wave->work.shockWave.radius = 0;
        wave->work.shockWave.hitTarget = 0;
    }
    wave->work.shockWave.hitOther = 0;
    share_attack(wave, obj);
    wave->targetX = wave->posX;
    wave->targetY = wave->posY;
    wave->u.dx = 0;
    for (i = 0; i < 19; i++)
    {
        node = sprite_node_alloc(wave->baseX, wave->baseY, wave->baseZ);
        node->next = wave->nodes;
        wave->nodes = node;
    }
    wave->state = shock_wave_spread;
}

/* Hurts a hero on the ground whom the wave is just passing */
#define SHOCK_WAVE_HURT(wave, hero, done)                                                                   \
    dxp = TO_PIXELS((hero)->baseX - (wave)->targetX);                                                       \
    dyp = TO_PIXELS((hero)->baseY - (wave)->targetY);                                                       \
    dist = SQRT(dxp * dxp + dyp * (dyp << 2));                                                              \
    if (dist - 8 < radius && radius < dist - 8 + 0x10 && (hero)->baseZ >= 0 && (hero)->baseZ < PIXELS(8) && \
        done == 0)                                                                                          \
    {                                                                                                       \
        enemy_attack_hit(wave, hero, 0xFF);                                                                 \
        done = 1;                                                                                           \
    }

/* A puff of dust every 8 frames, on the other side for the way back */
static inline void koopaling_spin_dust(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        if (obj->spinPos > FULL_SPIN / 2)
            effect_spawn_at(EFFECT_SPIN_DUST_LEFT, BASE_PX(obj), obj);
        else
            effect_spawn_at(EFFECT_SPIN_DUST_RIGHT, BASE_PX(obj), obj);
        obj->timer = 8;
    }
}

void roy_quake_fall(struct Actor *obj)
{
    obj->posZ += obj->targetZ;
    obj->targetZ -= obj->dhStep;
    if (obj->posZ <= 0)
    {
        effect_spawn_at(EFFECT_ROY_LANDS, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                        TO_PIXELS(obj->baseZ), obj);
        play_sound(SE_THUD, -1);

        shock_wave_create(obj, true);

        sprite_set_action(obj, ROY_LANDS, 0, 0);
        obj->timer = 1;
        obj->state = roy_quake_landed;
    }
}

/* Gives each point of all shock waves its two tiles; when the last wave is gone it puts back the palette and
 * ends. */
void shock_wave_tile_task(struct ShockWaveTask *task)
{
    struct Actor *part = task->part;
    struct Actor *chain;
    struct SpriteNode *node;
    s32 i;

    if (part->child != NULL)
    {
        u32 tile = 0x200;

        layer_tile_find_free_palettes();
        for (chain = part->child; chain != NULL; chain = chain->child)
        {
            for (node = ACTOR_NODE(chain); node != NULL; node = node->next)
            {
                place_layer_tile(TO_PIXELS(node->x), TO_PIXELS(node->y), TO_PIXELS(node->z), 1, tile);
                tile += 2;
            }
        }
    }
    else
    {
        MEM_COPY(gWorkBuf->savedPalettes[15], OBJ_PALETTE(15), 0x20);
        gSys.objPalDirty |= 1 << 15;
        gModelCtx->palSlots[15] = gModelCtx->palSlots[14];
        gModelCtx->palSlots[14] = gModelCtx->palSlots[13];
        for (i = 0; i < 15; i++)
        {
            if (gModelCtx->palSlots[i] == PAL_SLOT_LENT)
                gModelCtx->palSlots[i] = OBJ_SLOT_FREE;
        }
        task->active = 0;
    }
}

void roy_quake_send_waves(struct Actor *obj)
{
    obj->work.quake.count += 1;
    if (obj->work.quake.count >= obj->work.quake.interval)
    {
        obj->work.quake.count = 0;
        obj->timer += 1;
        if (obj->timer <= obj->work.quake.waves)
        {
            shock_wave_create(obj, false);
        }
        else
        {
            sprite_set_action(obj, ROY_WALKS_HOME, 0, 0);
            obj->state = enemy_go_home_when_there;
        }
    }
}

/* Half a ring of up to 20 points that grows faster and faster. It hits each hero on the ground once. */
void shock_wave_spread(struct Actor *obj)
{
    struct SpriteNode *node;
    struct SpriteNode *prev;
    struct Actor *partner;
    struct ActorPart *cand;
    s32 radius;
    s32 i;
    s32 dxp;
    s32 dyp;
    s32 dist;

    obj->u.dx += 0x14;
    obj->work.shockWave.radius += obj->u.dx;
    radius = TO_PIXELS(obj->work.shockWave.radius);
    node = ACTOR_NODE(obj);
    prev = node;
    if (radius == 10)
        play_sound(SE_QUAKE, -1);
    i = 0;
    while (node != NULL)
    {
        s32 angle = DIV(i * 0x60, 0x14) + 0x50;

        node->x = obj->targetX + radius * (gCosineTable[angle & 0xFF] / 0x40);
        node->y = obj->targetY + (radius * (gSineTable[angle & 0xFF] / 0x40)) / 2;
        if (node->y <= PIXELS(64))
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

    partner = obj->target;
    SHOCK_WAVE_HURT(obj, partner, obj->work.shockWave.hitTarget);
    cand = other_active_hero(partner->part);
    if (cand != NULL)
    {
        partner = &cand->body;
        SHOCK_WAVE_HURT(obj, partner, obj->work.shockWave.hitOther);
    }
    if (radius > 0xC7)
        actor_release(obj);
}

void unused_roy_quake_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, ROY_WALKS_HOME, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void roy_quake_landed(struct Actor *obj)
{
    MEM_COPY(OBJ_PALETTE(15), gWorkBuf->savedPalettes[15], 0x20);
    gModelCtx->palSlots[14] = gModelCtx->palSlots[15];
    gModelCtx->palSlots[15] |= OBJ_SLOT_FREE;
    draw_task_add(shock_wave_tile_task, obj);
    obj->state = roy_quake_send_waves;
}

void roy_quake_next_spin(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (obj->timer < obj->work.quake.waves)
        {
            obj->posZ += PIXELS(16);
            sprite_set_action(obj, ROY_TURNS_OVER, 0, 0);
            play_sound(SE_APPARITION, -1);
            obj->state = roy_quake_spin;
        }
        else
        {
            obj->timer = 0;
            sprite_set_action(obj, ROY_FALLS, 0, 0);
            obj->state = roy_quake_fall;
        }
    }
}

void roy_quake_spin(struct Actor *obj)
{
    obj->sprite->rotation += ANGLE_TO_SPIN(20);
    if (++obj->work.quake.count >= obj->work.quake.x)
    {
        obj->timer++;
        obj->sprite->rotation = 0;
        obj->work.quake.count = 0;
        obj->posZ -= PIXELS(16);
        obj->state = roy_quake_next_spin;
        sprite_set_action(obj, ROY_HANGS_IN_THE_AIR, 0, 0);
    }
}

void roy_quake_rise(struct Actor *obj)
{
    obj->posZ += obj->targetZ;
    obj->targetZ -= obj->dhStep;
    if (obj->targetZ <= 0)
    {
        obj->posZ += PIXELS(16);
        obj->work.quake.x = 0xC;
        obj->work.quake.count = 0;
        sprite_set_action(obj, ROY_TURNS_OVER, 0, 0);
        play_sound(SE_APPARITION, -1);
        obj->state = roy_quake_spin;
    }
}

void roy_quake_jump(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        effect_spawn_at(EFFECT_ROY_LEAPS, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                        TO_PIXELS(obj->baseZ), obj);
        obj->targetZ = PIXELS(8);
        obj->dhStep = 0x80;
        sprite_set_action(obj, ROY_LEAPS, 0, 0);
        play_sound(SE_ENEMY_JUMP, -1);
        obj->state = roy_quake_rise;
    }
}

void roy_quake_crouch(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, ROY_CROUCHES, 0, 0);
        obj->state = roy_quake_jump;
    }
}

void roy_quake_approach(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        MOVE_TO(obj, PIXELS(obj->work.quake.x), PIXELS(106), obj->baseZ, 0x280);
        sprite_set_action(obj, ROY_WALKS_TO_HIS_PLACE, 0, 0);
        obj->state = roy_quake_crouch;
    }
}

/* He turns over in the air once for each shock wave he is going to send. The arguments: their number (0: 1 to
 * 4), the frames between two, and where he jumps, in pixels. */
u32 roy_quake(struct Actor *obj)
{
    if (obj->work.quake.waves == 0)
    {
        obj->work.quake.waves = (mt19937_next() & 3) + 1;
        obj->work.quake.interval = 0x28;
        obj->work.quake.x = 0x8C;
    }
    obj->timer = 0;
    obj->state = roy_quake_approach;
    return 1;
}

/* The arguments: the speed (0: everything at random), the path (SHELL_*) and whether it goes the other way
 * round. */
u32 koopaling_spin(struct Actor *obj)
{
    if (obj->work.shellSpin.speed == 0)
    {
        obj->work.shellSpin.speed = 0x200;
        obj->work.shellSpin.path = mt19937_next() & 3;
        obj->work.shellSpin.x = mt19937_next() & 1;
    }
    obj->timer = 0;
    if (obj->work.shellSpin.x != 0)
        obj->work.shellSpin.speed = -obj->work.shellSpin.speed;
    switch (obj->work.shellSpin.path)
    {
    case SHELL_TO_MARIO:
    case SHELL_TO_LUIGI:
        obj->target = &gWorld->slots[obj->work.shellSpin.path + SLOT_MARIO]->body;
        obj->touchFlags.hitOnce = 0;
        obj->touchFlags.skipHurt = 0;
        contact_list_add_enemy(obj);
        obj->timer = 8;
        obj->work.shellSpin.x = obj->baseX;
        obj->work.shellSpin.y = obj->baseY;
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->u.dx = obj->work.shellSpin.speed;
        obj->state = koopaling_spin_there_and_back;
        play_sound(SE_SHELL_SPIN, -1);
        break;
    case SHELL_ROUND_HEROES:
        obj->touchFlags.hitOnce = 0;
        obj->touchFlags.skipHurt = 0;
        contact_list_add_enemy(obj);
        obj->targetX = (gWorld->slots[SLOT_MARIO]->body.baseX + gWorld->slots[SLOT_LUIGI]->body.baseX) / 2;
        obj->targetY = (gWorld->slots[SLOT_MARIO]->body.baseY + gWorld->slots[SLOT_LUIGI]->body.baseY) / 2;
        obj->targetZ = TO_PIXELS(obj->baseX - obj->targetX);
        obj->timer = 8;
        obj->spinPos = 0;
        obj->state = koopaling_spin_round_heroes;
        play_sound(SE_SHELL_SPIN, -1);
        break;
    case SHELL_ROUND_FIELD:
        obj->touchFlags.hitOnce = 0;
        obj->touchFlags.skipHurt = 0;
        contact_list_add_enemy(obj);
        obj->targetX = TO_PIXELS(obj->baseX) - 0x54;
        obj->timer = 8;
        obj->spinPos = 0;
        obj->state = koopaling_spin_round_field;
        play_sound(SE_SHELL_SPIN, -1);
        break;
    }
    return 1;
}

void koopaling_spin_there_and_back(struct Actor *obj)
{
    s32 lineDx = obj->work.shellSpin.x - obj->targetX;
    s32 lineDy = obj->work.shellSpin.y - obj->targetY;

    koopaling_spin_dust(obj);

    obj->posX -= obj->work.shellSpin.speed;
    obj->posY = lineDy * (obj->posX - obj->work.shellSpin.x) / lineDx + obj->work.shellSpin.y;

    if (TO_PIXELS(obj->posX) < -0x20)
    {
        contact_list_remove(obj);
        obj->work.shellSpin.speed = -obj->work.shellSpin.speed;
        contact_list_add_enemy(obj);
    }
    else if (obj->posX > obj->work.shellSpin.x)
    {
        contact_list_remove(obj);
        obj->state = NULL;
        sound_stop_song(SE_SHELL_SPIN);
    }
}

void koopaling_spin_round_heroes(struct Actor *obj)
{
    s32 angle = SPIN_TO_ANGLE(obj->spinPos) & 0xFF;

    koopaling_spin_dust(obj);
    obj->posX = (gCosineTable[angle] / 0x40) * obj->targetZ + obj->targetX;
    obj->posY = (gSineTable[angle] / 0x40) * 0x10 + obj->targetY;
    obj->spinPos += obj->work.shellSpin.speed;
    /* the angle left -0x10000 .. 0x10000: a full turn is done */
    if ((u32)(obj->spinPos + FULL_SPIN) > 2 * FULL_SPIN)
    {
        contact_list_remove(obj);
        obj->state = NULL;
        sound_stop_song(SE_SHELL_SPIN);
    }
}

void koopaling_spin_round_field(struct Actor *obj)
{
    s32 angle = SPIN_TO_ANGLE(obj->spinPos) & 0xFF;

    koopaling_spin_dust(obj);
    obj->posX = (gCosineTable[angle] / 0x40) * obj->targetX + PIXELS(84);
    obj->posY = (gSineTable[angle] / 0x40) * 0x20 + PIXELS(108);
    obj->spinPos += obj->work.shellSpin.speed;
    /* the angle left -0x10000 .. 0x10000: a full turn is done */
    if ((u32)(obj->spinPos + FULL_SPIN) > 2 * FULL_SPIN)
    {
        contact_list_remove(obj);
        obj->state = NULL;
        sound_stop_song(SE_SHELL_SPIN);
    }
}
