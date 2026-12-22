/* The attacks of the Piranha Bean and the Chomp Bro and the shock waves of Morton and Roy; at the top an attack
 * that nothing uses. */

#include "global.h"
#include "struct/battle_work.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/obj_list_head.h"
#include "actor/actor_motion.h"
#include "actor/part_flight.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "system/agb_main.h"
#include "system/ram_routines.h"
#include "battle/partner_contact.h"
#include "system/mt19937.h"
#include "globals.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "actor/actor_inline.h"

u32 unused_dash(struct Actor *obj)
{
    obj->state = unused_dash_approach;
    return 1;
}

void unused_dash_approach(struct Actor *obj)
{
    path_set_end(obj, obj->target->baseX / 0x100 + 0x28, obj->target->baseY / 0x100, 0, 0x100);
    path_set_speed(obj, 0x280);
    obj->state = unused_dash_arrive;
}

void unused_dash_arrive(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        path_set_frames(obj, 0xA);
        obj->state = unused_dash_run;
    }
}

void unused_dash_run(struct Actor *obj)
{
    if (path_advance(obj) == 0)
    {
        path_set_end(obj, obj->target->baseX / 0x100, obj->target->baseY / 0x100, 0, 0x100);
        path_set_speed(obj, 0x300);
        contact_list_add_enemy(obj);
        obj->state = unused_dash_go_home;
    }
}

void unused_dash_go_home(struct Actor *part)
{
    if (path_step(part) == 0)
    {
        path_set_end(part, HOME_PX(part->part), 0x100);
        path_set_speed(part, 0x380);
        contact_list_remove(part);
        part->state = unused_dash_end;
    }
}

void unused_dash_end(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->state = NULL;
    }
}

void piranha_bean_spit_release(struct Actor *obj)
{
    s32 i;
    struct Actor *shot;
    struct Actor *target;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 7, 0, 0);
        play_sound(0x85, -1);
        effect_spawn_at(0x2177, obj->baseX / 256, obj->baseY / 256 + 2, obj->baseZ / 256, obj);
        shot = actor_spawn(obj->part, 0x4103, obj->baseX / 256 - 0x11, obj->baseY / 256 + 5,
                           obj->baseZ / 256 + 0x17, obj->sprite->oam.flip.x, 1);
        obj->child = shot;
        shot->showFlags.bits.shadow = 1;
        pass_hit_flags(shot, obj);
        shot->handler68 = actor_end_attack;
        shot->attack = obj->attack;
        shot->target = obj->target;
        shot->target->mode.bits.hurt = 0;
        contact_list_add_enemy(shot);
        for (i = 1; i < 4; i++)
            shot->handlers[i] = NULL;
        shot->drawGroup = 3;

        shot->u.dx = shot->baseX / 256;
        shot->dy = shot->baseY / 256;
        shot->dh = shot->baseZ / 256;
        shot->targetX = obj->target->part->homeX - ((shot->u.dx - 4) << 8);
        shot->targetY = obj->target->part->homeY - (shot->dy << 8);
        shot->targetZ = 0x600 - (shot->dh << 8);
        shot->state = bean_ball_fly;
        obj->state = piranha_bean_spit_end;
    }
}

void piranha_bean_boomerang_release(struct Actor *obj)
{
    s32 i;
    struct Actor *shot;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        play_sound(0x62, -1);
        effect_spawn_at(0x217F, obj->baseX / 256, obj->baseY / 256 + 2, obj->baseZ / 256, obj);
        shot = actor_spawn(obj->part, 0x4104, obj->baseX / 256 - 0x18, obj->baseY / 256 + 5,
                           obj->baseZ / 256 + 0x1D, obj->sprite->oam.flip.x, 1);
        obj->child = shot;
        shot->showFlags.bits.shadow = 1;
        pass_hit_flags(shot, obj);
        shot->handler68 = actor_end_attack;
        share_attack(shot, obj);
        contact_list_add_enemy(shot);
        for (i = 1; i < 4; i++)
            shot->handlers[i] = NULL;
        shot->drawGroup = 3;

        shot->u.dx = shot->baseX / 256;
        shot->dy = shot->baseY / 256;
        shot->dh = shot->baseZ / 256;
        shot->targetX = obj->target->part->homeX - (shot->u.dx << 8);
        shot->targetY = obj->target->part->homeY - (shot->dy << 8);
        shot->targetZ = 0x600 - (shot->dh << 8);
        shot->state = bean_boomerang_fly;
        obj->state = piranha_bean_boomerang_wait;
    }
}

void bean_ball_fly(struct Actor *shot)
{
    shot->sprite->rotation += 0x1200;
    shot->posX -= 0x400;
    shot->posY = ((shot->posX - (shot->u.dx << 8)) * shot->targetY) / shot->targetX + (shot->dy << 8);
    shot->posZ = ((shot->posX - (shot->u.dx << 8)) * shot->targetZ) / shot->targetX + (shot->dh << 8);
    if (shot->posX < (shot->u.dx << 8) + shot->targetX)
    {
        play_sound(0xAD, -1);
        shot->dhStep =
            jump_velocity(&shot->u.dx, &shot->dy, &shot->dh, -0xC800,
                          -(shot->targetY * 0xC800) / shot->targetX, 0, 0x3000, 0x400, 0x100, NULL);
        shot->state = bean_ball_bounce;
    }
}

void bean_boomerang_fly(struct Actor *shot)
{
    shot->sprite->rotation += 0x1000;
    shot->posX -= 0x280;
    shot->posY = ((shot->posX - (shot->u.dx << 8)) * shot->targetY) / shot->targetX + (shot->dy << 8);
    shot->posZ = ((shot->posX - (shot->u.dx << 8)) * shot->targetZ) / shot->targetX + (shot->dh << 8);
    if (shot->posZ <= 0x5FF)
    {
        shot->dhStep =
            jump_velocity(&shot->u.dx, &shot->dy, &shot->dh, -0xA000,
                          -(shot->targetY * 0xA000) / shot->targetX, 0, 0x3800, 0x280, 0x100, NULL);
        shot->state = bean_boomerang_bounce;
    }
}

/* Once it has left the screen on the left it comes back from the right to the Piranha Bean. */
void bean_boomerang_bounce(struct Actor *shot)
{
    shot->sprite->rotation += 0x1000;
    shot->dh += shot->dhStep;
    add_velocity(shot);
    if (shot->posX < -0x1000)
    {
        play_sound(0x62, -1);
        shot->posX = 0x10000;
        shot->posY = shot->part->body.baseY;
        shot->posZ = shot->part->body.baseZ;
        shot->dhStep = jump_velocity(&shot->u.dx, &shot->dy, &shot->dh, shot->part->body.baseX - 0xE900,
                                     0x500, 0x2300, 0x4000, 0x280, 0x100, NULL);
        contact_list_remove(shot);
        shot->state = bean_boomerang_return;
    }
}

void bean_boomerang_return(struct Actor *part)
{
    part->sprite->rotation += 0x1000;
    part->dh += part->dhStep;
    add_velocity(part);
    if (part->posX <= part->part->body.baseX + 0x1700)
    {
        play_sound(0xAE, -1);
        sprite_set_action(&part->part->body, 0xD, 0, 0);
        part->part->body.sprite->oam.flip.x = 0;
        part->part->body.state = piranha_bean_boomerang_catch;
        actor_release(part);
    }
}

void bean_ball_bounce(struct Actor *obj)
{
    obj->sprite->rotation += 0x1200;
    obj->dh += obj->dhStep;
    add_velocity(obj);
    if (obj->posX < -4096)
    {
        actor_release(obj);
    }
}

void piranha_bean_boomerang_catch(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void piranha_bean_boomerang_wait(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

void piranha_bean_spit_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

/* It spits something that flies all round the screen. */
u32 piranha_bean_boomerang(struct Actor *obj)
{
    obj->state = piranha_bean_boomerang_start;
    return 1;
}

/* The argument: how long it takes aim, in frames. */
u32 piranha_bean_spit(struct Actor *obj)
{
    obj->state = piranha_bean_spit_start;
    return 1;
}

void piranha_bean_boomerang_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, 8, 0, 0);
        obj->state = piranha_bean_boomerang_chew;
    }
}

void piranha_bean_spit_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->state = piranha_bean_spit_aim;
    }
}

void piranha_bean_boomerang_chew(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 9, 0, 0);
        obj->timer = 0x3C;
        obj->state = piranha_bean_boomerang_chewing;
    }
}

void piranha_bean_spit_aim(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->timer = obj->work.args.delay;
        play_sound(0xA0, -1);
        obj->state = piranha_bean_spit_aiming;
    }
}

void piranha_bean_boomerang_chewing(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        play_sound(0x9F, -1);
        obj->state = piranha_bean_boomerang_release;
    }
}

void piranha_bean_spit_aiming(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->state = piranha_bean_spit_release;
    }
}

/* He whirls the Chomp faster and faster. */
void chomp_bro_throw_whirl(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer > 0)
        {
            obj->sprite->animSpeed += 1;
            if (obj->sprite->animSpeed > 0x20)
            {
                obj->sprite->animSpeed = 0x20;
            }
        }
        else
        {
            obj->sprite->animSpeed = 0x10;
            sound_stop_song(0x117);
            if (obj->work.aim.hero == 0)
            {
                sprite_set_action(obj, 5, 0, 0);
            }
            else
            {
                sprite_set_action(obj, 8, 0, 0);
            }
            play_sound(0x8C, -1);
            obj->state = chomp_bro_throw_release;
        }
    }
}

void chomp_bro_throw_release(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.aim.hero == 0)
            sprite_set_action(obj, 6, 0, 0);
        else
            sprite_set_action(obj, 9, 0, 0);
        shot = actor_spawn(obj->part, 0x4135, obj->baseX / 256 - 0x20, obj->baseY / 256 + 5,
                           obj->baseZ / 256 + 0x14, obj->sprite->oam.flip.x, 1);
        obj->child = shot;
        shot->showFlags.bits.shadow = 1;
        pass_hit_flags(shot, obj);
        shot->handler68 = actor_end_attack;
        share_attack(shot, obj);
        contact_list_add_enemy(shot);
        shot->handlers[1] = thrown_chomp_hit;
        shot->handlers[2] = thrown_chomp_hit;
        shot->drawGroup = obj->drawGroup;
        shot->timer = 0;
        shot->work.aim.hero = obj->work.aim.hero;
        shot->work.aim.variant = obj->work.aim.variant;
        shot->work.line.x = obj->baseX + 0xFFFFE000;
        shot->work.line.y = obj->baseY + 0x500;
        shot->targetX = obj->target->part->homeX;
        shot->targetY = obj->target->part->homeY;
        shot->state = thrown_chomp_fly;
        shot->u.dx = 0x280;
        obj->state = chomp_bro_throw_released;
    }
}

/* The task roy_quake_landed starts (draw_task_add) to run shock_wave_tile_task. */
struct ShockWaveTask
{
    u8 filler0[4];
    u32 active; /* 0 ends the task */
    struct Actor *part;
};

/* It leaves the screen on the left and comes back from the right. */
void thrown_chomp_fly(struct Actor *obj)
{
    s32 screen[3];
    s32 spanX = obj->work.line.x - obj->targetX;
    s32 spanY = obj->work.line.y - obj->targetY;

    DAMP(obj->u.dx, 0x100);
    obj->posX -= obj->u.dx;
    obj->posY = (obj->posX - obj->work.line.x) * spanY / spanX + obj->work.line.y;
    get_screen_pos(obj, screen);
    if (screen[0] < -0x20)
    {
        obj->posX = 0xF600;
        obj->posY = obj->part->body.baseY - 0x600;
        obj->posZ = obj->part->body.baseZ + 0x2A00;
        contact_list_remove(obj);
        obj->state = thrown_chomp_return;
    }
}

/* A hit back takes the Chomp from its owner. */
s32 thrown_chomp_hit(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 contact = jump_contact_check(obj);
    u32 ret;

    if (contact == 0)
    {
        obj->u.dx /= 2;
        obj->dy = 0;
        obj->dh = 0;
        sprite_set_action(obj, 1, 0, 0);
        play_sound(0x11F, -1);
        sprite_set_action(&obj->part->body, 0xC, 0, 0);
        obj->part->body.state = chomp_bro_throw_mourn;
        obj->state = thrown_chomp_deflected;
        ret = 0;
    }
    else
    {
        ret = contact;
    }
    return ret;
}

void thrown_chomp_return(struct Actor *part)
{
    part->posX -= part->u.dx;
    if (part->posX <= part->part->body.baseX - 0xA00)
    {
        sprite_set_action(&part->part->body, 0xA, 0, 0);
        play_sound(0x2E, -1);
        part->part->body.state = chomp_bro_throw_catch;
        actor_release(part);
    }
}

void chomp_bro_throw_mourn(struct Actor *obj)
{
    if (!obj->sprite->flags.bits.animDone)
    {
        if (obj->sprite->animTime / 16 == 0x28)
        {
            play_sound(0x7E, -1);
        }
    }
    else
    {
        obj->part->enemyState = 1;
        obj->sprite->flags.bits.hold = 1;
        obj->state = NULL;
    }
}

void chomp_bro_throw_catch(struct Actor *owner)
{
    if (owner->sprite->flags.bits.animDone)
    {
        sprite_set_action(owner, 0xD, 0, 0);
        owner->state = enemy_go_home_when_there;
    }
}

void chomp_bro_throw_released(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xD, 0, 0);
        obj->state = chomp_bro_throw_wait;
    }
}

u32 chomp_bro_throw(struct Actor *obj)
{
    obj->part->enemyState = 0;
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = chomp_bro_throw_start;
    return 1;
}

void thrown_chomp_deflected(struct Actor *obj)
{
    s32 screenX;
    s32 screenY;
    s32 screenZ;

    obj->posX = obj->baseX - obj->u.dx;
    obj->posZ = obj->baseZ - obj->dh;
    obj->dh += 0x20;
    screenX = obj->posX / 0x100;
    screenY = obj->posY / 0x100;
    screenZ = obj->posZ / 0x100;
    world_to_screen(&screenX, &screenY, &screenZ, 0);
    if (screenY > 0x110)
    {
        actor_release(obj);
    }
    else if (screenX < -0x10)
    {
        actor_release(obj);
    }
}

void chomp_bro_throw_wait(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sprite_set_action(obj, 0xD, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void chomp_bro_throw_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = chomp_bro_throw_approach;
    }
}

void chomp_bro_throw_approach(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        MOVE_TO(obj, 0x8800, 0x6800, obj->baseZ, 0x180);
        sprite_set_action(obj, 3, 0, 0);
        play_sound(0x6c, -1);
        obj->state = chomp_bro_throw_take_aim;
    }
}

void chomp_bro_throw_take_aim(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x6C);
        if (obj->work.aim.hero == 0)
        {
            sprite_set_action(obj, 4, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 7, 0, 0);
        }
        obj->timer = 0xA;
        obj->sprite->animSpeed = 0x10;
        play_sound(0x117, -1);
        obj->state = chomp_bro_throw_whirl;
    }
}

/* Starts a shock wave where the actor stands: twenty points at the same place. Only the first one relies on
 * actor_spawn to clear all of it. */
static inline void shock_wave_create(struct Actor *obj, s32 first)
{
    struct Actor *wave;
    struct SpriteNode *node;
    s32 i;

    wave = actor_spawn(obj->part, 0, obj->baseX / 0x100 - 0x14, obj->baseY / 0x100 - 8, obj->baseZ / 0x100, 1,
                       1);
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
#define SHOCK_WAVE_HURT(wave, hero, done)                                                                \
    dxp = ((hero)->baseX - (wave)->targetX) / 0x100;                                                     \
    dyp = ((hero)->baseY - (wave)->targetY) / 0x100;                                                     \
    dist = SQRT(dxp * dxp + dyp * (dyp << 2));                                                           \
    if (dist - 8 < radius && radius < dist - 8 + 0x10 && (hero)->baseZ >= 0 && (hero)->baseZ <= 0x7FF && \
        done == 0)                                                                                       \
    {                                                                                                    \
        enemy_attack_hit(wave, hero, 0xFF);                                                              \
        done = 1;                                                                                        \
    }

void roy_quake_fall(struct Actor *obj)
{
    obj->posZ += obj->targetZ;
    obj->targetZ -= obj->dhStep;
    if (obj->posZ <= 0)
    {
        effect_spawn_at(0x273D, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100, obj);
        play_sound(0x8B, -1);

        shock_wave_create(obj, TRUE);

        sprite_set_action(obj, 0xF, 0, 0);
        obj->timer = 1;
        obj->state = roy_quake_landed;
    }
}

/* Gives each point of all shock waves its two tiles; when the last wave is gone it puts back the palette and
 * ends. */
void shock_wave_tile_task(struct ShockWaveTask *task)
{
    struct Actor *part;
    struct Actor *chain;
    struct SpriteNode *node;
    u32 tile;
    s32 i;

    part = task->part;
    if (part->child != NULL)
    {
        tile = 0x200;
        layer_tile_find_free_palettes();
        for (chain = part->child; chain != NULL; chain = chain->child)
        {
            for (node = ACTOR_NODE(chain); node != NULL; node = node->next)
            {
                place_layer_tile(node->x / 0x100, node->y / 0x100, node->z / 0x100, 1, tile);
                tile += 2;
            }
        }
    }
    else
    {
        MEM_COPY(gWorkBuf->savedPalettes[15], OBJ_PALETTE(15), 0x20);
        gSys.objPalDirty |= 0x8000;
        gModelCtx->palSlots[15] = gModelCtx->palSlots[14];
        gModelCtx->palSlots[14] = gModelCtx->palSlots[13];
        for (i = 0; i < 15; i++)
        {
            if (gModelCtx->palSlots[i] == 0x1FFF)
            {
                gModelCtx->palSlots[i] = 0xFFFF;
            }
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
            shock_wave_create(obj, FALSE);
        }
        else
        {
            sprite_set_action(obj, 0x10, 0, 0);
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
    s32 angle;
    s32 dxp;
    s32 dyp;
    s32 dist;

    obj->u.dx += 0x14;
    obj->work.shockWave.radius += obj->u.dx;
    radius = obj->work.shockWave.radius / 0x100;
    node = ACTOR_NODE(obj);
    prev = node;
    if (radius == 10)
    {
        play_sound(0x8C, -1);
    }
    i = 0;
    while (node != NULL)
    {
        angle = DIV(i * 0x60, 0x14) + 0x50;
        node->x = obj->targetX + radius * (gCosineTable[angle & 0xFF] / 0x40);
        node->y = obj->targetY + (radius * (gSineTable[angle & 0xFF] / 0x40)) / 2;
        if (node->y <= 0x4000)
        {
            prev->next = NULL;
            while (node != NULL)
            {
                node = sprite_node_release(node);
            }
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
    {
        actor_release(obj);
    }
}

void unused_roy_quake_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0x10, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void roy_quake_landed(struct Actor *obj)
{
    MEM_COPY(OBJ_PALETTE(15), gWorkBuf->savedPalettes[15], 0x20);
    gModelCtx->palSlots[14] = gModelCtx->palSlots[15];
    gModelCtx->palSlots[15] |= 0xFFFF;
    draw_task_add(shock_wave_tile_task, obj);
    obj->state = roy_quake_send_waves;
}

void roy_quake_next_spin(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->timer < obj->work.quake.waves)
        {
            obj->posZ += 0x1000;
            sprite_set_action(obj, 0xC, 0, 0);
            play_sound(0xD5, -1);
            obj->state = roy_quake_spin;
        }
        else
        {
            obj->timer = 0;
            sprite_set_action(obj, 0xE, 0, 0);
            obj->state = roy_quake_fall;
        }
    }
}

void roy_quake_spin(struct Actor *obj)
{
    obj->sprite->rotation += 0x1400;
    if (++obj->work.quake.count >= obj->work.quake.x)
    {
        obj->timer++;
        obj->sprite->rotation = 0;
        obj->work.quake.count = 0;
        obj->posZ += 0xFFFFF000;
        obj->state = roy_quake_next_spin;
        sprite_set_action(obj, 0xD, 0, 0);
    }
}

void roy_quake_rise(struct Actor *obj)
{
    obj->posZ += obj->targetZ;
    obj->targetZ -= obj->dhStep;
    if (obj->targetZ <= 0)
    {
        obj->posZ += 0x1000;
        obj->work.quake.x = 0xC;
        obj->work.quake.count = 0;
        sprite_set_action(obj, 0xC, 0, 0);
        play_sound(0xD5, -1);
        obj->state = roy_quake_spin;
    }
}

void roy_quake_jump(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        effect_spawn_at(0x2734, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100, obj);
        obj->targetZ = 0x800;
        obj->dhStep = 0x80;
        sprite_set_action(obj, 0xB, 0, 0);
        play_sound(0x69, -1);
        obj->state = roy_quake_rise;
    }
}

void roy_quake_crouch(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        obj->state = roy_quake_jump;
    }
}

void roy_quake_approach(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        MOVE_TO(obj, obj->work.quake.x << 8, 0x6A00, obj->baseZ, 0x280);
        sprite_set_action(obj, 9, 0, 0);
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
