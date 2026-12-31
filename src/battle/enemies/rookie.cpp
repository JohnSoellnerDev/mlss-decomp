/* Rookie's own attacks: fire and a hammer, each from the ground or out of a jump. The two hammers leave their
 * afterimages in two ways: copies that fly behind, or sprites that a task releases. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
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
#include "struct/battle_sound.h"
#include "struct/map_units.h"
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
static void hammer_launch(struct Actor *obj, s32 yOfs, s32 hOfs)
{
    struct ActorPart *target;

    obj->ground = obj->target->part->homeZ;
    target = obj->target->part;
    obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, target->homeX - obj->baseX,
                                target->homeY - (obj->baseY + yOfs), obj->ground - (obj->baseZ + hOfs),
                                PIXELS(72), obj->work[HAMMER_GRAVITY], FIXED(1), NULL);
}

static void rookie_jump_fire_fall(struct Actor *obj);
static void rookie_fire_start(struct Actor *obj);
static void rookie_fire_open_mouth(struct Actor *obj);
static void rookie_fire_inhale(struct Actor *obj);
static void rookie_fire_aim(struct Actor *obj);
static void rookie_fire_breathe(struct Actor *obj);
static void rookie_fire_end(struct Actor *obj);
static void rookie_jump_fire_start(struct Actor *obj);
static void rookie_jump_fire_open_mouth(struct Actor *obj);
static void rookie_jump_fire_inhale(struct Actor *obj);
static void rookie_jump_fire_jump(struct Actor *obj);
static void rookie_hammer_start(struct Actor *obj);
static void rookie_hammer_take_out(struct Actor *obj);
static void rookie_hammer_swing(struct Actor *obj);
static void rookie_jump_hammer_start(struct Actor *obj);
static void rookie_jump_hammer_crouch(struct Actor *obj);
static void rookie_jump_hammer_jump(struct Actor *obj);
static s32 trail_hammer_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
static void trail_hammer_deflected(struct Actor *obj);
static void rookie_hammer_end(struct Actor *obj);
static void trail_hammer_launch(struct Actor *obj);
static void trail_hammer_spawn_next(struct Actor *obj);
static void trail_hammer_fly(struct Actor *obj);
static void rookie_jump_hammer_throw(struct Actor *obj);
static void rookie_jump_hammer_fall(struct Actor *obj);
static void ghost_hammer_launch(struct Actor *obj);
static void ghost_hammer_fly(struct Actor *obj);
static s32 ghost_hammer_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
static void ghost_hammer_deflected(struct Actor *obj);
static void afterimage_task(struct TaskNode *task);
static void rookie_breathe_fire(struct Actor *obj);
static void rookie_fire_fly(struct Actor *obj);

/* An unused shot that gets faster until it leaves the screen. */
void unused_shot_fly(struct Actor *obj)
{
    s32 screen[3];

    obj->dx += 4;

    if (obj->sprite->flipX)
        obj->posX = obj->baseX - obj->dx;
    else
        obj->posX = obj->baseX + obj->dx;

    screen[0] = TO_PIXELS(obj->posX);
    screen[1] = TO_PIXELS(obj->posY);
    screen[2] = TO_PIXELS(obj->posZ);
    world_to_screen(&screen[0], &screen[1], &screen[2], 0);

    if (screen[0] <= -16)
        actor_release(obj);
}

/* At the top of the jump. */
static void rookie_jump_fire_breathe(struct Actor *obj)
{
    obj->dx = obj->dx * FIXED(0.99) / 256;
    obj->dy = obj->dy * FIXED(0.99) / 256;
    obj->dh += obj->dhStep;

    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;

    if (obj->dh <= 0)
    {
        rookie_breathe_fire(obj);
        obj->attack = NULL;
        sprite_set_action(obj, ROOKIE_BREATHES_FIRE, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = rookie_jump_fire_fall;
    }
}

static void rookie_jump_fire_fall(struct Actor *obj)
{
    obj->dx = obj->dx * FIXED(0.99) / 256;
    obj->dy = obj->dy * FIXED(0.99) / 256;
    obj->dh += obj->dhStep;

    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;

    if (obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        sprite_set_action(obj, ROOKIE_STANDS, SAME_SPRITE, 0);
        actor_end_attack(obj);
    }
}

static void rookie_hammer_throw(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->animDone)
    {
        /* The hammer that leaves the Rookie's hand */
        child = actor_spawn(obj->part, SPRITE_HAMMER, TO_PIXELS(obj->baseX) - 37, TO_PIXELS(obj->baseY) - 1,
                            TO_PIXELS(obj->baseZ) + 38, obj->sprite->flipX, 1);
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

        child->work[0] = obj->work[0];
        child->work[1] = obj->work[1];
        child->work[2] = obj->work[2];
        child->work[3] = obj->work[3];

        child->targetX = TO_PIXELS(obj->baseX) - 37;
        child->targetY = TO_PIXELS(obj->baseY) - 1;
        child->targetZ = TO_PIXELS(obj->baseZ) + 38;
        child->drawGroup = -1;
        sprite_set_action(child, HAMMER_SPINS, SAME_SPRITE, 0);
        child->timer = 2;

        obj->attack = NULL;
        sprite_set_action(obj, ROOKIE_HAS_THROWN, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = rookie_hammer_end;
    }
}

/* Not used: one of the four attacks. */
u32 rookie_random(struct Actor *obj)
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

u32 rookie_fire(struct Actor *obj)
{
    obj->state = rookie_fire_start;
    return 1;
}

static void rookie_fire_start(struct Actor *obj)
{
    if (!is_unpacking())
        obj->state = rookie_fire_open_mouth;
}

static void rookie_fire_open_mouth(struct Actor *obj)
{
    sprite_set_action(obj, ROOKIE_FIRE_STARTS, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    obj->state = rookie_fire_inhale;
}

static void rookie_fire_inhale(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        effect_spawn_at(EFFECT_ROOKIE_BREATHES_IN, TO_PIXELS(obj->baseX) - 20, TO_PIXELS(obj->baseY) + 1,
                        TO_PIXELS(obj->baseZ) + 16, obj->target);

        sprite_set_action(obj, ROOKIE_BREATHES_IN, SAME_SPRITE, 0);
        play_sound(SE_FLARE, -1);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = rookie_fire_aim;
    }
}

static void rookie_fire_aim(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, ROOKIE_BENDS_FORWARD, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = rookie_fire_breathe;
    }
}

static void rookie_fire_breathe(struct Actor *obj)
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

static void rookie_fire_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, ROOKIE_STANDS, SAME_SPRITE, 0);
        actor_end_attack(obj);
    }
}

u32 rookie_jump_fire(struct Actor *obj)
{
    obj->state = rookie_jump_fire_start;
    return 1;
}

static void rookie_jump_fire_start(struct Actor *obj)
{
    if (!is_unpacking())
        obj->state = rookie_jump_fire_open_mouth;
}

static void rookie_jump_fire_open_mouth(struct Actor *obj)
{
    sprite_set_action(obj, ROOKIE_FIRE_STARTS, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    obj->state = rookie_jump_fire_inhale;
}

static void rookie_jump_fire_inhale(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        effect_spawn_at(EFFECT_ROOKIE_BREATHES_IN, TO_PIXELS(obj->baseX) - 20, TO_PIXELS(obj->baseY) + 1,
                        TO_PIXELS(obj->baseZ) + 16, obj->target);

        play_sound(SE_FLARE, -1);
        sprite_set_action(obj, ROOKIE_BREATHES_IN, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = rookie_jump_fire_jump;
    }
}

static void rookie_jump_fire_jump(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        obj->ground = obj->part->homeZ;
        obj->dhStep =
            jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, 0, PIXELS(20), FIXED(4.8), FIXED(0.99), NULL);
        sprite_set_action(obj, ROOKIE_BENDS_FORWARD, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = rookie_jump_fire_breathe;
    }
}

/* The argument: the gravity of the hammer. */
u32 rookie_hammer(struct Actor *obj)
{
    obj->state = rookie_hammer_start;
    return 1;
}

static void rookie_hammer_start(struct Actor *obj)
{
    if (!is_unpacking())
        obj->state = rookie_hammer_take_out;
}

static void rookie_hammer_take_out(struct Actor *obj)
{
    sprite_set_action(obj, ROOKIE_RAISES_HAMMER, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    obj->state = rookie_hammer_swing;
}

static void rookie_hammer_swing(struct Actor *obj)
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
u32 rookie_jump_hammer(struct Actor *obj)
{
    obj->state = rookie_jump_hammer_start;
    return 1;
}

static void rookie_jump_hammer_start(struct Actor *obj)
{
    if (!is_unpacking())
        obj->state = rookie_jump_hammer_crouch;
}

static void rookie_jump_hammer_crouch(struct Actor *obj)
{
    sprite_set_action(obj, ROOKIE_RAISES_HAMMER, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    obj->state = rookie_jump_hammer_jump;
}

static void rookie_jump_hammer_jump(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        obj->dhStep =
            jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, 0, PIXELS(20), FIXED(4.8), FIXED(0.99), NULL);
        play_sound(SE_ENEMY_JUMP, -1);
        sprite_set_action(obj, ROOKIE_SWINGS_HAMMER, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        play_sound(SE_ENEMY_THROW, -1);

        obj->state = rookie_jump_hammer_throw;
    }
}

static s32 trail_hammer_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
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

static void trail_hammer_deflected(struct Actor *obj)
{
    /* A shot that a hammer knocked back falls until it is off the screen. */
    s32 x;
    s32 y;
    s32 z;
    obj->posX = obj->baseX + obj->dx;
    obj->posZ = obj->baseZ + obj->dh;
    obj->dh -= FIXED(0.37);

    x = TO_PIXELS(obj->posX);
    y = TO_PIXELS(obj->posY);
    z = TO_PIXELS(obj->posZ);
    world_to_screen(&x, &y, &z, 0);

    if (x < -16 || y > 272)
        actor_release(obj);
}

static void rookie_hammer_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, ROOKIE_STANDS, SAME_SPRITE, 0);
        actor_end_attack(obj);
    }
}

static void trail_hammer_launch(struct Actor *obj)
{
    hammer_launch(obj, 3, -8);
    obj->state = trail_hammer_spawn_next;
}

/* Two frames behind each hammer flies the next copy, which cannot hurt. */
static void trail_hammer_spawn_next(struct Actor *obj)
{
    struct Actor *child;

    obj->dx = obj->dx * FIXED(1) / 256;
    obj->dy = obj->dy * FIXED(1) / 256;
    obj->dh += obj->dhStep;

    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;

    if (obj->timer > 0)
    {
        obj->timer--;
        return;
    }

    if (obj->work[HAMMER_COPIES] > 0)
    {
        obj->work[HAMMER_COPIES]--;

        child = actor_spawn(obj->part, SPRITE_HAMMER_AFTERIMAGE, obj->targetX, obj->targetY, obj->targetZ,
                            obj->sprite->flipX, 1);
        child->child = obj->child;
        obj->child = child;
        child->noShadow = 1;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;

        child->state = trail_hammer_launch;
        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        child->target = obj->target;

        child->work[0] = obj->work[0];
        child->work[1] = obj->work[1];
        child->work[2] = obj->work[2];
        child->work[3] = obj->work[3];

        child->drawGroup = -1;
        sprite_set_action(child, HAMMER_SPINS, SAME_SPRITE, 0);
        child->timer = 2;

        child->targetX = obj->targetX;
        child->targetY = obj->targetY;
        child->targetZ = obj->targetZ;
    }

    obj->state = trail_hammer_fly;
}

/* The timer runs only after the hammer in front was hit back; then this one follows. */
static void trail_hammer_fly(struct Actor *obj)
{
    obj->dx = obj->dx * FIXED(1) / 256;
    obj->dy = obj->dy * FIXED(1) / 256;
    obj->dh += obj->dhStep;

    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;

    if (obj->timer > 0)
    {
        obj->timer--;
        if (obj->timer == 0)
        {
            if (hammer_contact_check(obj, 0, 0) != 0)
                return;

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
    if (obj->posZ > obj->ground)
        return;

    obj->posZ = obj->ground;
    sound_stop_song(SE_ENEMY_THROW);
    actor_release(obj);
}

static void rookie_jump_hammer_throw(struct Actor *obj)
{
    struct Actor *child;

    obj->dx = obj->dx * FIXED(0.99) / 256;
    obj->dy = obj->dy * FIXED(0.99) / 256;
    obj->dh += obj->dhStep;

    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;

    if (obj->dh > 0)
        return;

    /* The hammer that leaves the Rookie's hand */
    child = actor_spawn(obj->part, SPRITE_HAMMER, TO_PIXELS(obj->baseX) - 37, TO_PIXELS(obj->baseY) - 1,
                        TO_PIXELS(obj->baseZ) + 38, obj->sprite->flipX, 1);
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

    child->handlers[CONTACT_HAMMER] = ghost_hammer_hit_by_hammer;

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

static void rookie_jump_hammer_fall(struct Actor *obj)
{
    obj->dx = obj->dx * FIXED(0.99) / 256;
    obj->dy = obj->dy * FIXED(0.99) / 256;
    obj->dh += obj->dhStep;

    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;

    if (obj->dh > 0)
        return;
    if (obj->posZ > obj->part->homeZ)
        return;

    obj->posZ = obj->part->homeZ;
    play_sound(SE_ENEMY_JUMP, -1);
    sprite_set_action(obj, ROOKIE_STANDS, SAME_SPRITE, 0);
    actor_end_attack(obj);
}

static void ghost_hammer_launch(struct Actor *obj)
{
    hammer_launch(obj, -1, -8);
    obj->state = ghost_hammer_fly;
}

static void ghost_hammer_fly(struct Actor *obj)
{
    obj->dx = obj->dx * FIXED(1) / 256;
    obj->dy = obj->dy * FIXED(1) / 256;
    obj->dh += obj->dhStep;

    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;

    if (obj->timer > 0)
    {
        obj->timer--;
    }
    else
    {
        obj->timer = 2;

        struct Sprite *ghost = sprite_new(0, SPRITE_HAMMER_AFTERIMAGE, 1, -1, -1, -1, -1);
        struct TaskNode *task;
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

    if (obj->dh > 0)
        return;
    if (obj->posZ > obj->ground)
        return;

    obj->posZ = obj->ground;
    sound_stop_song(SE_ENEMY_THROW);
    actor_release(obj);
}

static s32 ghost_hammer_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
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

static void ghost_hammer_deflected(struct Actor *obj)
{
    s32 screenX;
    s32 screenY;
    s32 screenH;

    obj->posX = obj->baseX + obj->dx;
    obj->posZ = obj->baseZ + obj->dh;
    obj->dh -= FIXED(0.37);
    screenX = TO_PIXELS(obj->posX);
    screenY = TO_PIXELS(obj->posY);
    screenH = TO_PIXELS(obj->posZ);
    world_to_screen(&screenX, &screenY, &screenH, 0);

    if (obj->timer > 0)
    {
        obj->timer--;
    }
    else
    {
        obj->timer = 2;

        struct Sprite *ghost = sprite_new(0, SPRITE_HAMMER_AFTERIMAGE, 1, -1, -1, -1, -1);
        struct TaskNode *task;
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

    if (screenX < -16 || screenY > 272)
    {
        sound_stop_song(SE_ENEMY_THROW);
        actor_release(obj);
    }
}

static void afterimage_task(struct TaskNode *task)
{
    if (++task->timer > 9)
    {
        sprite_delete(task->obj);
        task->fn = NULL;
    }
}

/* A ball of fire and one more actor for the puffs behind it. */
static void rookie_breathe_fire(struct Actor *obj)
{
    s32 x = TO_PIXELS(obj->posX) - 20;
    s32 y = TO_PIXELS(obj->posY) + 1;
    s32 h = TO_PIXELS(obj->posZ) + 16;
    struct Actor *target = obj->target;
    struct Actor *trail;
    struct ActorPart *targetPart;
    s32 dist;
    struct Actor *child = actor_spawn(obj->part, SPRITE_ROOKIE_FIRE, x, y, h, 1, 1);

    child->child = obj->child;
    obj->child = child;
    effect_spawn_at(EFFECT_ROOKIE_BREATHES_FIRE, x, y, h, obj);

    trail = actor_spawn(obj->part, SPRITE_ROOKIE_FIRE_PUFF, x, y, h, 1, 1);
    trail->child = child->child;
    child->child = trail;
    trail->noShadow = 1;

    trail->node = draw_node_take();
    trail->node->sprite = trail->sprite;
    trail->node->chain = (struct SpriteNode *)&trail->nodes;

    trail->life = 20;
    trail->timer = 1;
    trail->work[FIRE_PUFF_WAIT] = 5;

    targetPart = target->part;
    x = (targetPart->homeX - obj->posX) / 4;
    y = (targetPart->homeY - obj->posY) / 4;
    dist = SQRT(x * x + y * y);
    child->targetX = DIV(x * FIRE_DIRECTION, dist);
    child->targetY = DIV(y * FIRE_DIRECTION, dist);

    child->dx = FIXED(2);
    child->drawGroup = -1;
    child->target = target;
    child->shadow = 2;
    child->hitOnce = obj->hitOnce;
    child->skipHurt = obj->skipHurt;

    child->attack = obj->attack;
    contact_list_add(child, NULL);

    child->state = rookie_fire_fly;
}

static void rookie_fire_fly(struct Actor *obj)
{
    struct Actor *child;
    struct SpriteNode *node;
    struct SpriteNode *tail;
    struct SpriteNode *head;
    s32 screenX;
    s32 screenY;
    s32 screenH;

    obj->dx += 4;
    obj->posX += (obj->dx * obj->targetX) / FIRE_DIRECTION;
    obj->posY += (obj->dx * obj->targetY) / FIRE_DIRECTION;
    obj->posZ = obj->posZ * 240 / 256;

    child = obj->child;
    for (node = child->node->chain; node != NULL; node = node->next)
    {
        if (node->life > 0)
            node->life--;
        if (node->life == 4)
            node->mode = ANIM_HOLD_LAST;
        tail = node;
    }

    screenX = TO_PIXELS(obj->posX);
    screenY = TO_PIXELS(obj->posY);
    screenH = TO_PIXELS(obj->posZ);

    world_to_screen(&screenX, &screenY, &screenH, 0);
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

            node = sprite_node_alloc(obj->posX, obj->posY, obj->posZ);
            node->life = 20;
            tail->next = node;
        }
    }

    while (child->life == 0 && child->nodes != NULL)
    {
        child->timer--;
        head = child->nodes;
        *(struct SpriteNode *)&child->nodes = *head;
        sprite_node_release(head);
    }

    if (child->life == 0)
    {
        actor_release(child);
        actor_release(obj);
    }
}
