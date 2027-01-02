/* Rookie's own attacks: fire and a hammer, each from the ground or out of a jump. The two hammers leave their
 * afterimages in two ways: copies that fly behind, or sprites that a task releases. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/rookie.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/spiny.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/task.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* Rookie's hammer and his fire */
enum HammerWork
{
    HAMMER_GRAVITY,
    HAMMER_COPIES = 3 /* how many more fly behind it */
};

enum FireWork
{
    FIRE_PUFF_WAIT = 3 /* frames until the next puff */
};

enum RookieSprite
{
    SPRITE_ROOKIE_FIRE = 0x4152, /* white and yellow */
    SPRITE_HAMMER_AFTERIMAGE = 0x417E,
    SPRITE_ROOKIE_FIRE_PUFF = 0x417F /* orange */
};

enum RookieHammerAction
{
    HAMMER_SPINS = 0
};

enum RookieEffect
{
    EFFECT_ROOKIE_BREATHES_IN = 0xCAC,  /* the picture gets dark, specks fly to his mouth */
    EFFECT_ROOKIE_BREATHES_FIRE = 0xCC1 /* a few specks */
};

/* (targetX, targetY) of the fire is its direction, a vector of this length. */
#define FIRE_DIRECTION 0x4000

/* Throws the hammer in an arc at the hero's place, aimed from yOfs and hOfs beside it. */
static void hammer_launch(Actor *obj, s32 yOfs, s32 hOfs)
{
    obj->ground = obj->target->part->homeZ;
    ActorPart *target = obj->target->part;
    obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, target->homeX - obj->baseX,
                                target->homeY - (obj->baseY + yOfs), obj->ground - (obj->baseZ + hOfs),
                                72 * ONE_PIXEL, obj->work[HAMMER_GRAVITY], Q8(1.0), NULL);
}

static void rookie_jump_fire_fall(Actor *obj);
static void rookie_fire_start(Actor *obj);
static void rookie_fire_open_mouth(Actor *obj);
static void rookie_fire_inhale(Actor *obj);
static void rookie_fire_aim(Actor *obj);
static void rookie_fire_breathe(Actor *obj);
static void rookie_fire_end(Actor *obj);
static void rookie_jump_fire_start(Actor *obj);

static void rookie_jump_fire_open_mouth(Actor *obj);
static void rookie_jump_fire_inhale(Actor *obj);
static void rookie_jump_fire_jump(Actor *obj);
static void rookie_hammer_start(Actor *obj);
static void rookie_hammer_take_out(Actor *obj);
static void rookie_hammer_swing(Actor *obj);
static void rookie_jump_hammer_start(Actor *obj);
static void rookie_jump_hammer_crouch(Actor *obj);
static void rookie_jump_hammer_jump(Actor *obj);

static s32 trail_hammer_hit_by_hammer(Actor *obj, Actor *partner, s32 face);
static void trail_hammer_deflected(Actor *obj);
static void rookie_hammer_end(Actor *obj);
static void trail_hammer_launch(Actor *obj);
static void trail_hammer_spawn_next(Actor *obj);
static void trail_hammer_fly(Actor *obj);
static void rookie_jump_hammer_throw(Actor *obj);
static void rookie_jump_hammer_fall(Actor *obj);

static void ghost_hammer_launch(Actor *obj);
static void ghost_hammer_fly(Actor *obj);
static s32 ghost_hammer_hit_by_hammer(Actor *obj, Actor *partner, s32 face);
static void ghost_hammer_deflected(Actor *obj);
static void afterimage_task(TaskNode *task);
static void rookie_breathe_fire(Actor *obj);
static void rookie_fire_fly(Actor *obj);

/* ==========================================================================
 * The Rookie's unused shot and hammers
 * ========================================================================== */

/* An unused shot that gets faster until it leaves the screen. */
void unused_shot_fly(Actor *obj)
{
    s32 screen[3];

    obj->dx += 4;

    if (obj->sprite->flipX)
        obj->pos.x = obj->baseX - obj->dx;
    else
        obj->pos.x = obj->baseX + obj->dx;

    screen[0] = obj->pos.x / ONE_PIXEL;
    screen[1] = obj->pos.y / ONE_PIXEL;
    screen[2] = obj->pos.z / ONE_PIXEL;
    world_to_screen(&screen[0], &screen[1], &screen[2], 0);

    if (screen[0] <= -16)
        actor_release(obj);
}

/* At the top of the jump. */
static void rookie_jump_fire_breathe(Actor *obj)
{
    obj->dx = obj->dx * Q8(0.99) / 256;
    obj->dy = obj->dy * Q8(0.99) / 256;
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->dh <= 0)
    {
        rookie_breathe_fire(obj);
        obj->attack = NULL;
        sprite_set_action(obj, ROOKIE_BREATHES_FIRE, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = rookie_jump_fire_fall;
    }
}

static void rookie_jump_fire_fall(Actor *obj)
{
    obj->dx = obj->dx * Q8(0.99) / 256;
    obj->dy = obj->dy * Q8(0.99) / 256;
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->pos.z <= obj->ground)
    {
        obj->pos.z = obj->ground;
        sprite_set_action(obj, ROOKIE_STANDS, SAME_SPRITE, 0);
        actor_end_attack(obj);
    }
}

/* The Rookie lets go of its hammer once its throwing animation is over; the hammer flies away from its
 * hand. */
static void rookie_hammer_throw(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        /* The hammer that leaves the Rookie's hand */
        Actor *child =
            actor_spawn(obj->part, SPRITE_HAMMER, obj->baseX / ONE_PIXEL - 37, obj->baseY / ONE_PIXEL - 1,
                        obj->baseZ / ONE_PIXEL + 38, obj->sprite->flipX, 1);

        /* the new hammer is the first of the trail of hammers */
        child->child = obj->child;
        obj->child = child;
        child->shadow = 1;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;

        child->state = trail_hammer_launch;
        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        child->target = obj->target;
        contact_list_add_enemy(child);

        child->handlers[CONTACT_HAMMER] = trail_hammer_hit_by_hammer;

        /* the attack's own values go on with it (Actor.work) */
        child->work[0] = obj->work[0];
        child->work[1] = obj->work[1];
        child->work[2] = obj->work[2];
        child->work[3] = obj->work[3];

        /* the hammer starts where it leaves the hand */
        child->targetX = obj->baseX / ONE_PIXEL - 37;
        child->targetY = obj->baseY / ONE_PIXEL - 1;
        child->targetZ = obj->baseZ / ONE_PIXEL + 38;
        child->drawGroup = -1;
        sprite_set_action(child, HAMMER_SPINS, SAME_SPRITE, 0);
        child->timer = 2;

        /* the Rookie does not hurt while it has thrown */
        obj->attack = NULL;
        sprite_set_action(obj, ROOKIE_HAS_THROWN, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = rookie_hammer_end;
    }
}

/* Not used: one of the four attacks. */
u32 rookie_random(Actor *obj)
{
    u32 choice = rand_below(4, mt19937_next());

    switch (choice)
    {
    case 0:
        obj->state = rookie_fire_start;
        break;
    case 1:
        obj->state = rookie_jump_fire_start;
        break;
    case 2:
        obj->state = rookie_hammer_start;
        break;
    case 3:
        obj->state = rookie_jump_hammer_start;
        break;
    default:
        return 1;
    }

    return 1;
}

bool rookie_fire(Actor *obj)
{
    obj->state = rookie_fire_start;
    return true;
}

static void rookie_fire_start(Actor *obj)
{
    if (!is_unpacking())
        obj->state = rookie_fire_open_mouth;
}

static void rookie_fire_open_mouth(Actor *obj)
{
    sprite_set_action(obj, ROOKIE_FIRE_STARTS, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    obj->state = rookie_fire_inhale;
}

static void rookie_fire_inhale(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        effect_spawn_at(EFFECT_ROOKIE_BREATHES_IN, obj->baseX / ONE_PIXEL - 20, obj->baseY / ONE_PIXEL + 1,
                        obj->baseZ / ONE_PIXEL + 16, obj->target);

        sprite_set_action(obj, ROOKIE_BREATHES_IN, SAME_SPRITE, 0);
        play_sound(SE_FLARE, -1);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = rookie_fire_aim;
    }
}

static void rookie_fire_aim(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, ROOKIE_BENDS_FORWARD, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = rookie_fire_breathe;
    }
}

static void rookie_fire_breathe(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        rookie_breathe_fire(obj);
        obj->attack = NULL;
        sprite_set_action(obj, ROOKIE_BREATHES_FIRE, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = rookie_fire_end;
    }
}

static void rookie_fire_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, ROOKIE_STANDS, SAME_SPRITE, 0);
        actor_end_attack(obj);
    }
}

bool rookie_jump_fire(Actor *obj)
{
    obj->state = rookie_jump_fire_start;
    return true;
}

static void rookie_jump_fire_start(Actor *obj)
{
    if (!is_unpacking())
        obj->state = rookie_jump_fire_open_mouth;
}

static void rookie_jump_fire_open_mouth(Actor *obj)
{
    sprite_set_action(obj, ROOKIE_FIRE_STARTS, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    obj->state = rookie_jump_fire_inhale;
}

static void rookie_jump_fire_inhale(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        effect_spawn_at(EFFECT_ROOKIE_BREATHES_IN, obj->baseX / ONE_PIXEL - 20, obj->baseY / ONE_PIXEL + 1,
                        obj->baseZ / ONE_PIXEL + 16, obj->target);

        play_sound(SE_FLARE, -1);
        sprite_set_action(obj, ROOKIE_BREATHES_IN, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = rookie_jump_fire_jump;
    }
}

static void rookie_jump_fire_jump(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        obj->ground = obj->part->homeZ;
        obj->dhStep =
            jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, 0, 20 * ONE_PIXEL, Q8(4.8), Q8(0.99), NULL);
        sprite_set_action(obj, ROOKIE_BENDS_FORWARD, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = rookie_jump_fire_breathe;
    }
}

/* The argument: the gravity of the hammer. */
bool rookie_hammer(Actor *obj)
{
    obj->state = rookie_hammer_start;
    return true;
}

static void rookie_hammer_start(Actor *obj)
{
    if (!is_unpacking())
        obj->state = rookie_hammer_take_out;
}

static void rookie_hammer_take_out(Actor *obj)
{
    sprite_set_action(obj, ROOKIE_RAISES_HAMMER, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    obj->state = rookie_hammer_swing;
}

static void rookie_hammer_swing(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, ROOKIE_SWINGS_HAMMER, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        play_sound(SE_ENEMY_THROW, -1);
        obj->work[HAMMER_COPIES] = 2;
        obj->state = rookie_hammer_throw;
    }
}

/* The argument: the gravity of the hammer. */
bool rookie_jump_hammer(Actor *obj)
{
    obj->state = rookie_jump_hammer_start;
    return true;
}

static void rookie_jump_hammer_start(Actor *obj)
{
    if (!is_unpacking())
        obj->state = rookie_jump_hammer_crouch;
}

static void rookie_jump_hammer_crouch(Actor *obj)
{
    sprite_set_action(obj, ROOKIE_RAISES_HAMMER, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    obj->state = rookie_jump_hammer_jump;
}

static void rookie_jump_hammer_jump(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        obj->dhStep =
            jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, 0, 20 * ONE_PIXEL, Q8(4.8), Q8(0.99), NULL);
        play_sound(SE_JUMP, -1);
        sprite_set_action(obj, ROOKIE_SWINGS_HAMMER, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        play_sound(SE_ENEMY_THROW, -1);
        obj->state = rookie_jump_hammer_throw;
    }
}

static s32 trail_hammer_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact == CONTACT_PARRIED)
    {
        obj->dx = -obj->dx / 2;
        obj->dy = 0;
        obj->dh = 0;
        if (obj->child != NULL)
            obj->child->timer = 8;

        obj->state = trail_hammer_deflected;
        sprite_set_action(obj, HAMMER_SPINS, SAME_SPRITE, 0);
    }

    return contact;
}

/* A shot that a hammer knocked back falls until it is off the screen. */
static void trail_hammer_deflected(Actor *obj)
{
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.z = obj->baseZ + obj->dh;
    obj->dh -= 0x5E;

    s32 x = obj->pos.x / ONE_PIXEL;
    s32 y = obj->pos.y / ONE_PIXEL;
    s32 z = obj->pos.z / ONE_PIXEL;
    world_to_screen(&x, &y, &z, 0);

    if (x < -16 || y > 272)
        actor_release(obj);
}

static void rookie_hammer_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, ROOKIE_STANDS, SAME_SPRITE, 0);
        actor_end_attack(obj);
    }
}

static void trail_hammer_launch(Actor *obj)
{
    hammer_launch(obj, 3, -8);
    obj->state = trail_hammer_spawn_next;
}

/* ==========================================================================
 * The trail of hammers behind the first one
 * ========================================================================== */

/* Two frames behind each hammer flies the next copy, which cannot hurt. */
static void trail_hammer_spawn_next(Actor *obj)
{
    /* it moves on, and its height changes by dhStep each frame */
    obj->dx = obj->dx * Q8(1.0) / 256;
    obj->dy = obj->dy * Q8(1.0) / 256;
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    /* the next copy waits until its timer has run out */
    if (obj->timer > 0)
    {
        obj->timer--;
        return;
    }

    if (obj->work[HAMMER_COPIES] > 0)
    {
        obj->work[HAMMER_COPIES]--;
        Actor *child = actor_spawn(obj->part, SPRITE_HAMMER_AFTERIMAGE, obj->targetX, obj->targetY,
                                   obj->targetZ, obj->sprite->flipX, 1);
        child->child = obj->child;

        obj->child = child;
        child->noShadow = 1;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;

        child->state = trail_hammer_launch;
        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        child->target = obj->target;

        /* the attack's own values go on with it (Actor.work) */
        child->work[0] = obj->work[0];
        child->work[1] = obj->work[1];
        child->work[2] = obj->work[2];
        child->work[3] = obj->work[3];

        child->drawGroup = -1;

        /* the copy spins, and waits two frames before it launches */
        sprite_set_action(child, HAMMER_SPINS, SAME_SPRITE, 0);
        child->timer = 2;
        child->targetX = obj->targetX;
        child->targetY = obj->targetY;
        child->targetZ = obj->targetZ;
    }

    obj->state = trail_hammer_fly;
}

/* The timer runs only after the hammer in front was hit back; then this one follows. */
static void trail_hammer_fly(Actor *obj)
{
    obj->dx = obj->dx * Q8(1.0) / 256;
    obj->dy = obj->dy * Q8(1.0) / 256;
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->timer > 0)
    {
        obj->timer--;

        /* when the timer runs out, the hammer checks for a hit */
        if (obj->timer == 0)
        {
            if (hammer_contact_check(obj, 0, 0) != 0)
                return;

            /* it is knocked back at half speed, without rise */
            obj->dx = -obj->dx / 2;
            obj->dy = 0;
            obj->dh = 0;
            if (obj->child != NULL)
                obj->child->timer = 8;

            obj->state = trail_hammer_deflected;
            sprite_set_action(obj, HAMMER_SPINS, SAME_SPRITE, 0);
            return;
        }
    }

    if (obj->dh > 0)
        return;
    if (obj->pos.z > obj->ground)
        return;

    /* the hammer lands on the ground and is removed */
    obj->pos.z = obj->ground;
    sound_stop_song(SE_ENEMY_THROW);
    actor_release(obj);
}

/* The hammer of the jump flies on through the air; when its height is back to zero, a new hammer is let go
 * from the hand. */
static void rookie_jump_hammer_throw(Actor *obj)
{
    obj->dx = obj->dx * Q8(0.99) / 256;
    obj->dy = obj->dy * Q8(0.99) / 256;
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    /* the hammer is still rising: it goes on */
    if (obj->dh > 0)
        return;

    /* The hammer that leaves the Rookie's hand */
    Actor *child =
        actor_spawn(obj->part, SPRITE_HAMMER, obj->baseX / ONE_PIXEL - 37, obj->baseY / ONE_PIXEL - 1,
                    obj->baseZ / ONE_PIXEL + 38, obj->sprite->flipX, 1);
    child->child = obj->child;

    obj->child = child;
    child->shadow = 1;
    child->hitOnce = obj->hitOnce;
    child->skipHurt = obj->skipHurt;

    child->state = ghost_hammer_launch;
    child->onEnd = actor_end_attack;
    child->attack = obj->attack;
    child->target = obj->target;
    contact_list_add_enemy(child);

    /* a hammer hit on the ghost hammer has its own effect */
    child->handlers[CONTACT_HAMMER] = ghost_hammer_hit_by_hammer;

    /* the attack's own values go on with it (Actor.work) */
    child->work[0] = obj->work[0];
    child->work[1] = obj->work[1];
    child->work[2] = obj->work[2];
    child->work[3] = obj->work[3];
    child->drawGroup = -1;
    sprite_set_action(child, HAMMER_SPINS, SAME_SPRITE, 0);
    child->timer = 2;

    obj->attack = NULL;
    sprite_set_action(obj, ROOKIE_HAS_THROWN, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    obj->state = rookie_jump_hammer_fall;
}

static void rookie_jump_hammer_fall(Actor *obj)
{
    obj->dx = obj->dx * Q8(0.99) / 256;
    obj->dy = obj->dy * Q8(0.99) / 256;
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->dh > 0)
        return;
    if (obj->pos.z > obj->part->homeZ)
        return;

    obj->pos.z = obj->part->homeZ;
    play_sound(SE_JUMP, -1);
    sprite_set_action(obj, ROOKIE_STANDS, SAME_SPRITE, 0);
    actor_end_attack(obj);
}

static void ghost_hammer_launch(Actor *obj)
{
    hammer_launch(obj, -1, -8);
    obj->state = ghost_hammer_fly;
}

/* ==========================================================================
 * Ghost hammers: flying and deflected
 * ========================================================================== */

/* A ghost hammer flies on its arc, leaving an afterimage behind it; it is gone when it reaches the ground. */
static void ghost_hammer_fly(Actor *obj)
{
    obj->dx = obj->dx * Q8(1.0) / 256;
    obj->dy = obj->dy * Q8(1.0) / 256;
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    /* every few frames an afterimage is left */
    if (obj->timer > 0)
    {
        obj->timer--;
    }
    else
    {
        obj->timer = 2;
        Sprite *ghost = sprite_new(0, SPRITE_HAMMER_AFTERIMAGE, 1, -1, -1, -1, -1);
        TaskNode *task;
        sprite_set_anim(ghost, 0, -1, NULL, 0);
        sprite_turn_on(ghost);
        sprite_set_anim(ghost, 0, obj->sprite->frame, NULL, 0);

        ghost->x = obj->sprite->x;
        ghost->y = obj->sprite->y;
        ghost->depth = obj->sprite->depth;
        ghost->hold = 1;
        ghost->prio0 = obj->sprite->prio0;
        ghost->prio1 = obj->sprite->prio1;
        ghost->prio2 = obj->sprite->prio2;
        ghost->prio3 = obj->sprite->prio3;

        task = late_task_add(afterimage_task, ghost);
        task->timer = 0;
        task->step = 0;
    }

    /* the hammer is still going up: it goes on */
    if (obj->dh > 0)
        return;
    if (obj->pos.z > obj->ground)
        return;

    /* the hammer lands on the ground */
    obj->pos.z = obj->ground;
    sound_stop_song(SE_ENEMY_THROW);
    actor_release(obj);
}

static s32 ghost_hammer_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact == CONTACT_PARRIED)
    {
        obj->dx = -obj->dx / 2;
        obj->dy = 0;
        obj->dh = 0;
        obj->state = ghost_hammer_deflected;
        sprite_set_action(obj, HAMMER_SPINS, SAME_SPRITE, 0);
    }

    return contact;
}

/* A ghost hammer that was hit back flies away and is gone when it leaves the screen. */
static void ghost_hammer_deflected(Actor *obj)
{
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.z = obj->baseZ + obj->dh;
    obj->dh -= 0x5E;

    s32 screenX = obj->pos.x / ONE_PIXEL;
    s32 screenY = obj->pos.y / ONE_PIXEL;
    s32 screenH = obj->pos.z / ONE_PIXEL;
    world_to_screen(&screenX, &screenY, &screenH, 0);

    if (obj->timer > 0)
    {
        obj->timer--;
    }
    else
    {
        obj->timer = 2;
        Sprite *ghost = sprite_new(0, SPRITE_HAMMER_AFTERIMAGE, 1, -1, -1, -1, -1);
        TaskNode *task;
        sprite_set_anim(ghost, 0, -1, NULL, 0);
        sprite_turn_on(ghost);
        sprite_set_anim(ghost, 0, obj->sprite->frame, NULL, 0);

        ghost->x = obj->sprite->x;
        ghost->y = obj->sprite->y;
        ghost->depth = obj->sprite->depth;
        ghost->hold = 1;
        ghost->prio0 = obj->sprite->prio0;
        ghost->prio1 = obj->sprite->prio1;
        ghost->prio2 = obj->sprite->prio2;
        ghost->prio3 = obj->sprite->prio3;

        task = late_task_add(afterimage_task, ghost);
        task->timer = 0;
        task->step = 0;
    }

    /* the hammer is off the screen: it is released */
    if (screenX < -16 || screenY > 272)
    {
        sound_stop_song(SE_ENEMY_THROW);
        actor_release(obj);
    }
}

static void afterimage_task(TaskNode *task)
{
    if (++task->timer > 9)
    {
        sprite_delete(task->obj);
        task->fn = NULL;
    }
}

/* A ball of fire and one more actor for the puffs behind it. */
static void rookie_breathe_fire(Actor *obj)
{
    s32 x = obj->pos.x / ONE_PIXEL - 20;
    s32 y = obj->pos.y / ONE_PIXEL + 1;
    s32 h = obj->pos.z / ONE_PIXEL + 16;
    Actor *target = obj->target;
    Actor *child = actor_spawn(obj->part, SPRITE_ROOKIE_FIRE, x, y, h, 1, 1);
    child->child = obj->child;

    obj->child = child;
    effect_spawn_at(EFFECT_ROOKIE_BREATHES_FIRE, x, y, h, obj);
    Actor *trail = actor_spawn(obj->part, SPRITE_ROOKIE_FIRE_PUFF, x, y, h, 1, 1);
    trail->child = child->child;
    child->child = trail;

    /* the puff has no shadow and lasts 20 frames */
    trail->noShadow = 1;
    trail->node = draw_node_take();
    trail->node->sprite = trail->sprite;
    trail->node->chain = &trail->pos;
    trail->pos.life = 20;
    trail->timer = 1;
    trail->work[FIRE_PUFF_WAIT] = 5;

    /* the fire flies in the direction of the hero's home place */
    ActorPart *targetPart = target->part;
    x = (targetPart->homeX - obj->pos.x) / 4;
    y = (targetPart->homeY - obj->pos.y) / 4;
    s32 dist = gSqrt(x * x + y * y);
    child->targetX = DIV(x * FIRE_DIRECTION, dist);
    child->targetY = DIV(y * FIRE_DIRECTION, dist);

    child->dx = 0x200;
    child->drawGroup = -1;
    child->target = target;
    child->shadow = 2;
    child->hitOnce = obj->hitOnce;
    child->skipHurt = obj->skipHurt;

    /* the fire takes over the attack and joins the contacts */
    child->attack = obj->attack;
    contact_list_add(child, NULL);
    child->state = rookie_fire_fly;
}

/* A fire ball flies on, with a trail of puffs behind it; when the trail has gone, the ball and the trail
 * are released. */
static void rookie_fire_fly(Actor *obj)
{
    SpriteNode *node;
    SpriteNode *tail;

    /* the fire ball speeds up each frame */
    obj->dx += 4;
    obj->pos.x += (obj->dx * obj->targetX) / FIRE_DIRECTION;
    obj->pos.y += (obj->dx * obj->targetY) / FIRE_DIRECTION;
    obj->pos.z = obj->pos.z * 240 / 256;

    /* the puffs of the trail age, and the older ones keep their last picture */
    Actor *child = obj->child;
    for (node = child->node->chain; node != NULL; node = node->next)
    {
        if (node->life > 0)
            node->life--;
        if (node->life == 4)
            node->mode = ANIM_HOLD_LAST;

        tail = node;
    }

    s32 screenX = obj->pos.x / ONE_PIXEL;
    s32 screenY = obj->pos.y / ONE_PIXEL;
    s32 screenH = obj->pos.z / ONE_PIXEL;
    world_to_screen(&screenX, &screenY, &screenH, 0);

    /* a new puff every sixth frame while the fire is on the screen */
    if (child->timer < 16 && screenX > 0)
    {
        if (child->work[FIRE_PUFF_WAIT] != 0)
        {
            child->work[FIRE_PUFF_WAIT]--;
        }
        else
        {
            child->timer++;
            child->work[FIRE_PUFF_WAIT] = 5;
            node = sprite_node_alloc(obj->pos.x, obj->pos.y, obj->pos.z);
            node->life = 20;
            tail->next = node;
        }
    }

    /* the head of the trail is removed once its puff has faded */
    while (child->pos.life == 0 && child->pos.next != NULL)
    {
        child->timer--;
        SpriteNode *head = child->pos.next;
        *&child->pos = *head;
        sprite_node_release(head);
    }

    /* the trail is gone: the fire ball and its trail are released */
    if (child->pos.life == 0)
    {
        actor_release(child);
        actor_release(obj);
    }
}
