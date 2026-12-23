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
#include "battle/enemies/rookie.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/task.h"
#include "system/ram_routines.h"
#include "system/sound.h"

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
    EFFECT_ROOKIE_BREATHES_IN = 0xCAC, /* the picture gets dark, specks fly to his mouth */
    EFFECT_ROOKIE_BREATHES_FIRE = 0xCC1 /* a few specks */
};

/* (targetX, targetY) of the fire is its direction, a vector of this length. */
#define FIRE_DIRECTION 0x4000

/* At the top of the jump. */
void rookie_jump_fire_breathe(struct Actor *obj)
{
    HOP_FRAME(obj, 0xFD);
    if (obj->dh <= 0)
    {
        rookie_breathe_fire(obj);
        obj->attack = NULL;
        PLAY_ONCE(obj, ROOKIE_BREATHES_FIRE);
        obj->state = rookie_jump_fire_fall;
    }
}

void rookie_jump_fire_fall(struct Actor *obj)
{
    HOP_FRAME(obj, 0xFD);
    if (obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        sprite_set_action(obj, ROOKIE_STANDS, 0, 0);
        actor_end_attack(obj);
    }
}

/* The hammer that leaves the Rookie's hand */
#define ROOKIE_HAMMER_CREATE(obj, child, launch, hitByHammer)                          \
    {                                                                                  \
        child = actor_spawn((obj)->part, SPRITE_HAMMER, TO_PIXELS((obj)->baseX) - 37,  \
                            TO_PIXELS((obj)->baseY) - 1, TO_PIXELS((obj)->baseZ) + 38, \
                            (obj)->sprite->oam.flipX, 1);                              \
        (child)->child = (obj)->child;                                                 \
        (obj)->child = child;                                                          \
        obj_child_flags(obj, child, 1);                                                \
        (child)->state = launch;                                                       \
        SEND_SHOT(child, obj);                                                         \
        (child)->handlers[CONTACT_HAMMER] = hitByHammer;                               \
        pass_work(child, obj);                                                         \
    }

void rookie_hammer_throw(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.animDone)
    {
        ROOKIE_HAMMER_CREATE(obj, child, trail_hammer_launch, trail_hammer_hit_by_hammer);
        child->targetX = TO_PIXELS(obj->baseX) - 37;
        child->targetY = TO_PIXELS(obj->baseY) - 1;
        child->targetZ = TO_PIXELS(obj->baseZ) + 38;
        child->drawGroup = 0xFF;
        sprite_set_action(child, HAMMER_SPINS, 0, 0);
        child->timer = 2;
        obj->attack = NULL;
        PLAY_ONCE(obj, ROOKIE_HAS_THROWN);
        obj->state = rookie_hammer_end;
    }
}

/* Two frames behind each hammer flies the next copy, which cannot hurt. */
void trail_hammer_spawn_next(struct Actor *obj)
{
    struct Actor *child;

    HOP_FRAME(obj, 0x100);
    if (obj->timer > 0)
    {
        obj->timer--;
        return;
    }
    if (obj->work.hammer.copies > 0)
    {
        obj->work.hammer.copies--;
        child = actor_spawn(obj->part, SPRITE_HAMMER_AFTERIMAGE, obj->targetX, obj->targetY, obj->targetZ,
                            obj->sprite->oam.flipX, 1);
        child->child = obj->child;
        obj->child = child;
        child->flags.noShadow = 1;
        pass_hit_flags(child, obj);
        child->state = trail_hammer_launch;
        child->onEnd = actor_end_attack;
        share_attack(child, obj);
        pass_work(child, obj);
        child->drawGroup = 0xFF;
        sprite_set_action(child, HAMMER_SPINS, 0, 0);
        child->timer = 2;
        child->targetX = obj->targetX;
        child->targetY = obj->targetY;
        child->targetZ = obj->targetZ;
    }
    obj->state = trail_hammer_fly;
}

/* The timer runs only after the hammer in front was hit back; then this one follows. */
void trail_hammer_fly(struct Actor *obj)
{
    HOP_FRAME(obj, 0x100);
    if (obj->timer > 0)
    {
        obj->timer--;
        if (obj->timer == 0)
        {
            if (hammer_contact_check(obj, 0, 0) != 0)
                return;
            obj->u.dx = -obj->u.dx / 2;
            obj->dy = 0;
            obj->dh = 0;
            if (obj->child != NULL)
                obj->child->timer = 8;
            obj->state = trail_hammer_deflected;
            sprite_set_action(obj, HAMMER_SPINS, 0, 0);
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

void rookie_jump_hammer_throw(struct Actor *obj)
{
    struct Actor *child;

    HOP_FRAME(obj, 0xFD);
    if (obj->dh > 0)
        return;
    ROOKIE_HAMMER_CREATE(obj, child, ghost_hammer_launch, ghost_hammer_hit_by_hammer);
    child->drawGroup = 0xFF;
    sprite_set_action(child, HAMMER_SPINS, 0, 0);
    child->timer = 2;
    obj->attack = NULL;
    PLAY_ONCE(obj, ROOKIE_HAS_THROWN);
    obj->state = rookie_jump_hammer_fall;
}

void rookie_jump_hammer_fall(struct Actor *obj)
{
    HOP_FRAME(obj, 0xFD);
    if (obj->dh > 0)
        return;
    if (obj->posZ > obj->part->homeZ)
        return;
    obj->posZ = obj->part->homeZ;
    play_sound(SE_ENEMY_JUMP, -1);
    sprite_set_action(obj, ROOKIE_STANDS, 0, 0);
    actor_end_attack(obj);
}

/* Lets `ghost` show the object's current frame where the object is; afterimage_task frees it after 10
 * frames. */
static inline void show_afterimage(struct Actor *obj, struct Sprite *ghost)
{
    struct TaskNode *task;

    sprite_set_anim(ghost, 0, -1, NULL, 0);
    sprite_turn_on(ghost);
    sprite_set_anim(ghost, 0, obj->sprite->frame, NULL, 0);
    ghost->x = obj->sprite->x;
    ghost->y = obj->sprite->y;
    ghost->depth = obj->sprite->depth;
    ghost->flags.hold = 1;
    ghost->priority.prio0 = obj->sprite->priority.prio0;
    ghost->priority.prio1 = obj->sprite->priority.prio1;
    ghost->priority.prio2 = obj->sprite->priority.prio2;
    ghost->priority.prio3 = obj->sprite->priority.prio3;
    task = late_task_add(afterimage_task, ghost);
    task->timer = 0;
    task->step = 0;
}

void ghost_hammer_fly(struct Actor *obj)
{
    HOP_FRAME(obj, 0x100);
    if (obj->timer > 0)
    {
        obj->timer--;
    }
    else
    {
        obj->timer = 2;
        show_afterimage(obj, sprite_new(0, SPRITE_HAMMER_AFTERIMAGE, 1, -1, -1, -1, -1));
    }
    if (obj->dh > 0)
        return;
    if (obj->posZ > obj->ground)
        return;
    obj->posZ = obj->ground;
    sound_stop_song(SE_ENEMY_THROW);
    actor_release(obj);
}

void ghost_hammer_deflected(struct Actor *obj)
{
    s32 screenX;
    s32 screenY;
    s32 screenH;

    obj->posX = obj->baseX + obj->u.dx;
    obj->posZ = obj->baseZ + obj->dh;
    obj->dh -= 0x5E;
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
        show_afterimage(obj, sprite_new(0, SPRITE_HAMMER_AFTERIMAGE, 1, -1, -1, -1, -1));
    }
    if (screenX < -16 || screenY > 272)
    {
        sound_stop_song(SE_ENEMY_THROW);
        actor_release(obj);
    }
}

/* A ball of fire and one more actor for the puffs behind it. */
void rookie_breathe_fire(struct Actor *obj)
{
    s32 x = TO_PIXELS(obj->posX) - 0x14;
    s32 y = TO_PIXELS(obj->posY) + 1;
    s32 h = TO_PIXELS(obj->posZ) + 0x10;
    struct Actor *target = obj->target;
    struct Actor *trail;
    struct DrawNode *node;
    struct ActorPart *targetPart;
    s32 dist;
    struct Actor *child = actor_spawn(obj->part, SPRITE_ROOKIE_FIRE, x, y, h, 1, 1);

    child->child = obj->child;
    obj->child = child;
    effect_spawn_at(EFFECT_ROOKIE_BREATHES_FIRE, x, y, h, obj);
    trail = actor_spawn(obj->part, SPRITE_ROOKIE_FIRE_PUFF, x, y, h, 1, 1);
    trail->child = child->child;
    child->child = trail;
    trail->flags.noShadow = 1;
    DRAW_AT_NODES(trail);
    trail->life = 20;
    trail->timer = 1;
    trail->work.fire.puffWait = 5;
    targetPart = target->part;
    x = (targetPart->homeX - obj->posX) / 4;
    y = (targetPart->homeY - obj->posY) / 4;
    dist = SQRT(x * x + y * y);
    child->targetX = DIV(x * FIRE_DIRECTION, dist);
    child->targetY = DIV(y * FIRE_DIRECTION, dist);
    child->u.dx = 0x200;
    child->drawGroup = 0xFF;
    child->target = target;
    obj_child_flags(obj, child, 2);
    child->attack = obj->attack;
    contact_list_add(child, NULL);
    child->state = rookie_fire_fly;
}

void rookie_fire_fly(struct Actor *obj)
{
    struct Actor *child;
    struct SpriteNode *node;
    struct SpriteNode *tail;
    struct SpriteNode *head;
    s32 screenX;
    s32 screenY;
    s32 screenH;

    obj->u.dx += 4;
    obj->posX += (obj->u.dx * obj->targetX) / FIRE_DIRECTION;
    obj->posY += (obj->u.dx * obj->targetY) / FIRE_DIRECTION;
    obj->posZ = obj->posZ * 240 / 256;
    child = obj->child;
    for (node = child->node->chain; node != NULL; node = node->next)
    {
        if (node->life > 0)
            node->life--;
        if (node->life == 4)
            node->flags.mode = ANIM_HOLD_LAST;
        tail = node;
    }
    screenX = TO_PIXELS(obj->posX);
    screenY = TO_PIXELS(obj->posY);
    screenH = TO_PIXELS(obj->posZ);
    world_to_screen(&screenX, &screenY, &screenH, 0);
    if (child->timer <= 15 && screenX > 0)
    {
        if (child->work.fire.puffWait != 0)
        {
            child->work.fire.puffWait--;
        }
        else
        {
            child->timer++;
            child->work.fire.puffWait = 5;
            node = sprite_node_alloc(obj->posX, obj->posY, obj->posZ);
            node->life = 20;
            tail->next = node;
        }
    }
    while (child->life == 0 && child->nodes != NULL)
    {
        child->timer--;
        head = child->nodes;
        *ACTOR_NODE(child) = *head;
        sprite_node_release(head);
    }
    if (child->life == 0)
    {
        actor_release(child);
        actor_release(obj);
    }
}

void afterimage_task(struct TaskNode *task)
{
    if ((s16)++task->timer > 9)
    {
        sprite_delete(task->obj);
        task->fn = NULL;
    }
}

s32 ghost_hammer_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 missed = hammer_contact_check(obj, partner, face);

    if (missed == CONTACT_PARRIED)
    {
        obj->u.dx = -obj->u.dx / 2;
        obj->dy = 0;
        obj->dh = 0;
        obj->state = ghost_hammer_deflected;
        sprite_set_action(obj, HAMMER_SPINS, 0, 0);
    }
    return missed;
}

/* Throws the hammer in an arc at the hero's place, aimed from yOfs and hOfs beside it. */
static inline void hammer_launch(struct Actor *obj, s32 yOfs, s32 hOfs)
{
    struct ActorPart *target;

    obj->ground = obj->target->part->homeZ;
    target = obj->target->part;
    obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, target->homeX - obj->baseX,
                                target->homeY - (obj->baseY + yOfs), obj->ground - (obj->baseZ + hOfs),
                                PIXELS(72), obj->work.hammer.gravity, 0x100, NULL);
}

void ghost_hammer_launch(struct Actor *obj)
{
    hammer_launch(obj, -1, -8);
    obj->state = ghost_hammer_fly;
}

void trail_hammer_launch(struct Actor *obj)
{
    hammer_launch(obj, 3, -8);
    obj->state = trail_hammer_spawn_next;
}

static inline void inhale_effect(struct Actor *obj)
{
    effect_spawn_at(EFFECT_ROOKIE_BREATHES_IN, TO_PIXELS(obj->baseX) - 0x14, TO_PIXELS(obj->baseY) + 1,
                    TO_PIXELS(obj->baseZ) + 0x10, obj->target);
}

void rookie_hammer_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, ROOKIE_STANDS, 0, 0);
        actor_end_attack(obj);
    }
}

void trail_hammer_deflected(struct Actor *obj)
{
    knocked_shot_fall(obj);
}

s32 trail_hammer_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 missed = hammer_contact_check(obj, partner, face);

    if (missed == CONTACT_PARRIED)
    {
        obj->u.dx = -obj->u.dx / 2;
        obj->dy = 0;
        obj->dh = 0;
        if (obj->child != NULL)
            obj->child->timer = 8;
        obj->state = trail_hammer_deflected;
        sprite_set_action(obj, HAMMER_SPINS, 0, 0);
    }
    return missed;
}

/* The argument: the gravity of the hammer. */
u32 rookie_jump_hammer(struct Actor *obj)
{
    obj->state = rookie_jump_hammer_start;
    return 1;
}

/* The argument: the gravity of the hammer. */
u32 rookie_hammer(struct Actor *obj)
{
    obj->state = rookie_hammer_start;
    return 1;
}

u32 rookie_jump_fire(struct Actor *obj)
{
    obj->state = rookie_jump_fire_start;
    return 1;
}

u32 rookie_fire(struct Actor *obj)
{
    obj->state = rookie_fire_start;
    return 1;
}

/* Not used: one of the four attacks. */
u32 rookie_random(struct Actor *obj)
{
    u32 choice = RANDOM(4);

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

void rookie_jump_hammer_start(struct Actor *obj)
{
    if (!is_unpacking())
        obj->state = rookie_jump_hammer_crouch;
}

void rookie_hammer_start(struct Actor *obj)
{
    if (!is_unpacking())
        obj->state = rookie_hammer_take_out;
}

void rookie_jump_fire_start(struct Actor *obj)
{
    if (!is_unpacking())
        obj->state = rookie_jump_fire_open_mouth;
}

void rookie_fire_start(struct Actor *obj)
{
    if (!is_unpacking())
        obj->state = rookie_fire_open_mouth;
}

void rookie_jump_hammer_crouch(struct Actor *obj)
{
    PLAY_ONCE(obj, ROOKIE_RAISES_HAMMER);
    obj->state = rookie_jump_hammer_jump;
}

void rookie_hammer_take_out(struct Actor *obj)
{
    PLAY_ONCE(obj, ROOKIE_RAISES_HAMMER);
    obj->state = rookie_hammer_swing;
}

void rookie_jump_fire_open_mouth(struct Actor *obj)
{
    PLAY_ONCE(obj, ROOKIE_FIRE_STARTS);
    obj->state = rookie_jump_fire_inhale;
}

void rookie_fire_open_mouth(struct Actor *obj)
{
    PLAY_ONCE(obj, ROOKIE_FIRE_STARTS);
    obj->state = rookie_fire_inhale;
}

void rookie_jump_hammer_jump(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, 0, 0, 0, PIXELS(20), 0x4CC, 0xFD, NULL);
        play_sound(SE_ENEMY_JUMP, -1);
        PLAY_ONCE(obj, ROOKIE_SWINGS_HAMMER);
        play_sound(SE_ENEMY_THROW, -1);
        obj->state = rookie_jump_hammer_throw;
    }
}

void rookie_hammer_swing(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY_ONCE(obj, ROOKIE_SWINGS_HAMMER);
        play_sound(SE_ENEMY_THROW, -1);
        obj->work.hammer.copies = 2;
        obj->state = rookie_hammer_throw;
    }
}

void rookie_jump_fire_inhale(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        inhale_effect(obj);
        play_sound(SE_FLARE, -1);
        PLAY_ONCE(obj, ROOKIE_BREATHES_IN);
        obj->state = rookie_jump_fire_jump;
    }
}

void rookie_fire_inhale(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        inhale_effect(obj);
        sprite_set_action(obj, ROOKIE_BREATHES_IN, 0, 0);
        play_sound(SE_FLARE, -1);
        obj->sprite->flags.mode = ANIM_HOLD_LAST;
        obj->state = rookie_fire_aim;
    }
}

void rookie_jump_fire_jump(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        obj->ground = obj->part->homeZ;
        obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, 0, 0, 0, PIXELS(20), 0x4CC, 0xFD, NULL);
        PLAY_ONCE(obj, ROOKIE_BENDS_FORWARD);
        obj->state = rookie_jump_fire_breathe;
    }
}

void rookie_fire_aim(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY_ONCE(obj, ROOKIE_BENDS_FORWARD);
        obj->state = rookie_fire_breathe;
    }
}

void rookie_fire_breathe(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        rookie_breathe_fire(obj);
        obj->attack = NULL;
        PLAY_ONCE(obj, ROOKIE_BREATHES_FIRE);
        obj->state = rookie_fire_end;
    }
}

void rookie_fire_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, ROOKIE_STANDS, 0, 0);
        actor_end_attack(obj);
    }
}
