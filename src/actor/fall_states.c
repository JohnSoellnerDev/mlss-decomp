/* Rookie's own attacks: fire and a hammer, each from the ground or out of a jump. The two hammers leave their
 * afterimages in two ways: copies that fly behind, or sprites that a task releases. */

#include "global.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/sprite_node.h"
#include "actor/actor_candidates.h"
#include "actor/fall_states.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"
#include "system/ram_routines.h"
#include "actor/actor_motion.h"
#include "effect/particle_points.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "system/agb_main.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "struct/task.h"
#include "actor/actor_inline.h"

/* At the top of the jump. */
void rookie_jump_fire_breathe(struct Actor *obj)
{
    HOP_FRAME(obj, 0xFD);
    if (obj->dh <= 0)
    {
        rookie_breathe_fire(obj);
        obj->attack = NULL;
        PLAY_ONCE(obj, 0xC);
        obj->state = rookie_jump_fire_fall;
    }
}

void rookie_jump_fire_fall(struct Actor *obj)
{
    HOP_FRAME(obj, 0xFD);
    if (obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        sprite_set_action(obj, 0, 0, 0);
        actor_end_attack(obj);
    }
}

void rookie_hammer_throw(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.bits.animDone)
    {
        child = actor_spawn(obj->part, 0x4138, obj->baseX / 0x100 - 37, obj->baseY / 0x100 - 1,
                            obj->baseZ / 0x100 + 38, obj->sprite->oam.bits.flipX, 1);
        child->child = obj->child;
        obj->child = child;
        obj_child_flags(obj, child, 1);
        child->state = trail_hammer_launch;
        child->handler68 = actor_end_attack;
        share_attack(child, obj);
        contact_list_add_enemy(child);
        child->handlers[2] = trail_hammer_hit_by_hammer;
        pass_work(child, obj);
        child->targetX = obj->baseX / 0x100 - 37;
        child->targetY = obj->baseY / 0x100 - 1;
        child->targetZ = obj->baseZ / 0x100 + 38;
        child->drawGroup = 0xFF;
        sprite_set_action(child, 0, 0, 0);
        child->timer = 2;
        obj->attack = NULL;
        PLAY_ONCE(obj, 15);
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
        child = actor_spawn(obj->part, 0x417E, obj->targetX, obj->targetY, obj->targetZ,
                            obj->sprite->oam.bits.flipX, 1);
        child->child = obj->child;
        obj->child = child;
        child->flags.bits.noShadow = 1;
        pass_hit_flags(child, obj);
        child->state = trail_hammer_launch;
        child->handler68 = actor_end_attack;
        share_attack(child, obj);
        pass_work(child, obj);
        child->drawGroup = 0xFF;
        sprite_set_action(child, 0, 0, 0);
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
            {
                return;
            }
            obj->u.dx = -obj->u.dx / 2;
            obj->dy = 0;
            obj->dh = 0;
            if (obj->child != NULL)
            {
                obj->child->timer = 8;
            }
            obj->state = trail_hammer_deflected;
            sprite_set_action(obj, 0, 0, 0);
            return;
        }
    }
    if (obj->dh > 0)
    {
        return;
    }
    if (obj->posZ > obj->ground)
    {
        return;
    }
    obj->posZ = obj->ground;
    sound_stop_song(0x117);
    actor_release(obj);
}

void rookie_jump_hammer_throw(struct Actor *obj)
{
    struct Actor *child;

    HOP_FRAME(obj, 0xFD);
    if (obj->dh > 0)
    {
        return;
    }
    child = actor_spawn(obj->part, 0x4138, obj->baseX / 0x100 - 0x25, obj->baseY / 0x100 - 1,
                        obj->baseZ / 0x100 + 0x26, obj->sprite->oam.bits.flipX, 1);
    child->child = obj->child;
    obj->child = child;
    obj_child_flags(obj, child, 1);
    child->state = ghost_hammer_launch;
    child->handler68 = actor_end_attack;
    share_attack(child, obj);
    contact_list_add_enemy(child);
    child->handlers[2] = ghost_hammer_hit_by_hammer;
    pass_work(child, obj);
    child->drawGroup = 0xFF;
    sprite_set_action(child, 0, 0, 0);
    child->timer = 2;
    obj->attack = NULL;
    PLAY_ONCE(obj, 0xF);
    obj->state = rookie_jump_hammer_fall;
}

void rookie_jump_hammer_fall(struct Actor *obj)
{
    HOP_FRAME(obj, 0xFD);
    if (obj->dh > 0)
    {
        return;
    }
    if (obj->posZ > obj->part->homeZ)
    {
        return;
    }
    obj->posZ = obj->part->homeZ;
    play_sound(0x69, -1);
    sprite_set_action(obj, 0, 0, 0);
    actor_end_attack(obj);
}

/* Lets `ghost` show the object's current frame where the object is; afterimage_task frees it after 10
 * frames. */
static inline void show_afterimage(struct Actor *obj, struct Sprite *ghost)
{
    struct TaskNode *task;

    sprite_set_anim(ghost, 0, -1, NULL, 0);
    sprite_update_cd0(ghost);
    sprite_set_anim(ghost, 0, obj->sprite->frame, NULL, 0);
    ghost->x = obj->sprite->x;
    ghost->y = obj->sprite->y;
    ghost->depth = obj->sprite->depth;
    ghost->flags.bits.hold = 1;
    ghost->priority.bits.prio0 = obj->sprite->priority.bits.prio0;
    ghost->priority.bits.prio1 = obj->sprite->priority.bits.prio1;
    ghost->priority.bits.prio2 = obj->sprite->priority.bits.prio2;
    ghost->priority.bits.prio3 = obj->sprite->priority.bits.prio3;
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
        show_afterimage(obj, create_obj_de4(0, 0x417E, 1, -1, -1, -1, -1));
    }
    if (obj->dh > 0)
    {
        return;
    }
    if (obj->posZ > obj->ground)
    {
        return;
    }
    obj->posZ = obj->ground;
    sound_stop_song(0x117);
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
    screenX = obj->posX / 0x100;
    screenY = obj->posY / 0x100;
    screenH = obj->posZ / 0x100;
    world_to_screen(&screenX, &screenY, &screenH, 0);
    if (obj->timer > 0)
    {
        obj->timer--;
    }
    else
    {
        obj->timer = 2;
        show_afterimage(obj, create_obj_de4(0, 0x417E, 1, -1, -1, -1, -1));
    }
    if (screenX < -0x10 || screenY > 0x110)
    {
        sound_stop_song(0x117);
        actor_release(obj);
    }
}

/* A ball of fire and one more actor for the puffs behind it. */
void rookie_breathe_fire(struct Actor *obj)
{
    s32 x = obj->posX / 0x100 - 0x14;
    s32 y = obj->posY / 0x100 + 1;
    s32 h = obj->posZ / 0x100 + 0x10;
    struct Actor *target = obj->target;
    struct Actor *child;
    struct Actor *trail;
    struct DrawNode *node;
    struct ActorPart *targetPart;
    s32 dist;

    child = actor_spawn(obj->part, 0x4152, x, y, h, 1, 1);
    child->child = obj->child;
    obj->child = child;
    effect_spawn_at(0xCC1, x, y, h, obj);
    trail = actor_spawn(obj->part, 0x417F, x, y, h, 1, 1);
    trail->child = child->child;
    child->child = trail;
    trail->flags.bits.noShadow = 1;
    trail->node = draw_node_take();
    trail->node->sprite = trail->sprite;
    trail->node->chain = ACTOR_NODE(trail);
    trail->life = 20;
    trail->timer = 1;
    trail->work.fire.puffWait = 5;
    targetPart = target->part;
    x = (targetPart->homeX - obj->posX) / 4;
    y = (targetPart->homeY - obj->posY) / 4;
    dist = SQRT(x * x + y * y);
    child->targetX = DIV(x << 14, dist);
    child->targetY = DIV(y << 14, dist);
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
    obj->posX += (obj->u.dx * obj->targetX) / 0x4000;
    obj->posY += (obj->u.dx * obj->targetY) / 0x4000;
    obj->posZ = obj->posZ * 240 / 256;
    child = obj->child;
    for (node = child->node->chain; node != NULL; node = node->next)
    {
        if (node->life > 0)
        {
            node->life--;
        }
        if (node->life == 4)
        {
            node->flags.bits.mode = ANIM_HOLD_LAST;
        }
        tail = node;
    }
    screenX = obj->posX / 0x100;
    screenY = obj->posY / 0x100;
    screenH = obj->posZ / 0x100;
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
        release_obj_131c(task->obj);
        task->fn = NULL;
    }
}

s32 ghost_hammer_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 found = hammer_contact_check(obj, partner, kind);

    if (found == 0)
    {
        obj->u.dx = -obj->u.dx / 2;
        obj->dy = 0;
        obj->dh = 0;
        obj->state = ghost_hammer_deflected;
        sprite_set_action(obj, 0, 0, 0);
    }
    return found;
}

void ghost_hammer_launch(struct Actor *obj)
{
    s32 aimYOfs = -1;
    s32 aimHOfs = -8;
    struct ActorPart *target;

    obj->ground = obj->target->part->homeZ;
    target = obj->target->part;
    obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, target->homeX - obj->baseX,
                                target->homeY - (obj->baseY + aimYOfs), obj->ground - (obj->baseZ + aimHOfs),
                                0x4800, obj->work.hammer.gravity, 0x100, NULL);
    obj->state = ghost_hammer_fly;
}

void trail_hammer_launch(struct Actor *obj)
{
    s32 aimYOfs = 3;
    s32 aimHOfs = -8;
    struct ActorPart *target;

    obj->ground = obj->target->part->homeZ;
    target = obj->target->part;
    obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, target->homeX - obj->baseX,
                                target->homeY - (obj->baseY + aimYOfs), obj->ground - (obj->baseZ + aimHOfs),
                                0x4800, obj->work.hammer.gravity, 0x100, NULL);
    obj->state = trail_hammer_spawn_next;
}

static inline void inhale_effect(struct Actor *obj)
{
    effect_spawn_at(0xCAC, obj->baseX / 0x100 - 0x14, obj->baseY / 0x100 + 1, obj->baseZ / 0x100 + 0x10,
                    obj->target);
}

void rookie_hammer_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        actor_end_attack(obj);
    }
}

void trail_hammer_deflected(struct Actor *obj)
{
    s32 pos[3];

    obj->posX = obj->baseX + obj->u.dx;
    obj->posZ = obj->baseZ + obj->dh;
    obj->dh -= 0x5E;
    get_screen_pos(obj, pos);
    if (pos[0] < -16 || pos[1] > 272)
    {
        actor_release(obj);
    }
}

s32 trail_hammer_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 found = hammer_contact_check(obj, partner, kind);

    if (found == 0)
    {
        obj->u.dx = -obj->u.dx / 2;
        obj->dy = 0;
        obj->dh = 0;
        if (obj->child != NULL)
        {
            obj->child->timer = 8;
        }
        obj->state = trail_hammer_deflected;
        sprite_set_action(obj, 0, 0, 0);
    }
    return found;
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

void rookie_jump_hammer_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        obj->state = rookie_jump_hammer_crouch;
    }
}

void rookie_hammer_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        obj->state = rookie_hammer_take_out;
    }
}

void rookie_jump_fire_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        obj->state = rookie_jump_fire_open_mouth;
    }
}

void rookie_fire_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        obj->state = rookie_fire_open_mouth;
    }
}

void rookie_jump_hammer_crouch(struct Actor *obj)
{
    PLAY_ONCE(obj, 0xD);
    obj->state = rookie_jump_hammer_jump;
}

void rookie_hammer_take_out(struct Actor *obj)
{
    PLAY_ONCE(obj, 0xD);
    obj->state = rookie_hammer_swing;
}

void rookie_jump_fire_open_mouth(struct Actor *obj)
{
    PLAY_ONCE(obj, 9);
    obj->state = rookie_jump_fire_inhale;
}

void rookie_fire_open_mouth(struct Actor *obj)
{
    PLAY_ONCE(obj, 9);
    obj->state = rookie_fire_inhale;
}

void rookie_jump_hammer_jump(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, 0, 0, 0, 0x1400, 0x4CC, 0xFD, NULL);
        play_sound(0x69, -1);
        PLAY_ONCE(obj, 0xE);
        play_sound(0x117, -1);
        obj->state = rookie_jump_hammer_throw;
    }
}

void rookie_hammer_swing(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_ONCE(obj, 0xE);
        play_sound(0x117, -1);
        obj->work.hammer.copies = 2;
        obj->state = rookie_hammer_throw;
    }
}

void rookie_jump_fire_inhale(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        inhale_effect(obj);
        play_sound(0x9D, -1);
        PLAY_ONCE(obj, 0xA);
        obj->state = rookie_jump_fire_jump;
    }
}

void rookie_fire_inhale(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        inhale_effect(obj);
        sprite_set_action(obj, 0xA, 0, 0);
        play_sound(0x9D, -1);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = rookie_fire_aim;
    }
}

void rookie_jump_fire_jump(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->ground = obj->part->homeZ;
        obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, 0, 0, 0, 0x1400, 0x4CC, 0xFD, NULL);
        PLAY_ONCE(obj, 0xB);
        obj->state = rookie_jump_fire_breathe;
    }
}

void rookie_fire_aim(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_ONCE(obj, 0xB);
        obj->state = rookie_fire_breathe;
    }
}

void rookie_fire_breathe(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        rookie_breathe_fire(obj);
        obj->attack = NULL;
        PLAY_ONCE(obj, 0xC);
        obj->state = rookie_fire_end;
    }
}

void rookie_fire_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        actor_end_attack(obj);
    }
}
