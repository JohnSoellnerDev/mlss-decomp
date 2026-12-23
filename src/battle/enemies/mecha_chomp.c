/* Attack of the Mecha-Chomp: it shoots its head out on a chain. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/mecha_chomp.h"
#include "battle/enemies/shot.h"
#include "struct/actor.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "system/sound.h"

#define SE_MECHA_CHOMP_ROLL 0x129
#define SE_MECHA_CHOMP_RATTLE 0x12A

void mecha_chomp_launch_approach(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (obj->work.aim.hero == 0)
            sprite_set_action(obj, 3, 0, 0);
        else
            sprite_set_action(obj, 4, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(64), PIXELS(104), obj->baseZ, 0x14C);
        obj->state = mecha_chomp_launch_arrive;
        if (obj->work.aim.variant == 0)
            play_sound(SE_MECHA_CHOMP_ROLL, -1);
        else
            play_sound(SE_MECHA_CHOMP_RATTLE, -1);
    }
}

/* The head, and behind it a chain of 6 links that hangs between it and the body. */
void mecha_chomp_launch_shoot(struct Actor *obj)
{
    struct Actor *child;
    struct Actor *tail;
    struct DrawNode *node;
    struct SpriteNode *chainLink;
    s32 i;

    if (!obj->sprite->flags.animDone)
        return;
    if (obj->work.aim.hero == 0)
        sprite_set_action(obj, 7, 0, 0);
    else
        sprite_set_action(obj, 0xB, 0, 0);
    if (obj->work.aim.hero == 0)
        child = actor_spawn(obj->part, 0x4092, TO_PIXELS(obj->baseX) - 0xF, TO_PIXELS(obj->baseY) + 2,
                            TO_PIXELS(obj->baseZ) + 0x13, obj->sprite->oam.flipX, 1);
    else
        child = actor_spawn(obj->part, 0x4093, TO_PIXELS(obj->baseX) - 0xF, TO_PIXELS(obj->baseY) + 2,
                            TO_PIXELS(obj->baseZ) + 0x13, obj->sprite->oam.flipX, 1);
    if (obj->work.aim.variant == 1)
        obj->child->child = child;
    else
        obj->child = child;
    obj_child_flags(obj, child, 1);
    SEND_SHOT(child, obj);
    child->handlers[CONTACT_JUMP] = chomp_head_hit_by_jump;
    child->drawGroup = obj->drawGroup;
    child->state = chomp_head_fly;

    tail = actor_spawn(obj->part, 0x4094, TO_PIXELS(obj->baseX) - 9, TO_PIXELS(obj->baseY) + 2,
                       TO_PIXELS(obj->baseZ) + 0x10, obj->sprite->oam.flipX, 1);
    child->child = tail;
    obj_child_flags(obj, tail, 0);
    tail->onEnd = actor_end_attack;
    tail->attack = obj->attack;
    tail->target = child;
    tail->drawGroup = obj->drawGroup;
    tail->state = chomp_chain_follow;
    chainLink = ACTOR_NODE(tail);
    tail->node = draw_node_take();
    tail->node->sprite = tail->sprite;
    tail->node->chain = chainLink;
    for (i = 0; i < 5; i++)
    {
        chainLink->next = sprite_node_alloc(tail->posX, tail->posY, tail->posZ);
        chainLink = chainLink->next;
    }
    chainLink->next = NULL;
    ARC_FROM_BASE(tail);
    tail->targetX = child->baseX;
    tail->targetY = child->baseY;
    tail->targetZ = child->baseZ;
    obj->state = mecha_chomp_launch_wait;
    if (obj->work.aim.variant == 0)
        play_sound(SE_HEAVY_BLOW, -1);
    else
        play_sound(SE_HEAVY_BLOW, -1);
}

void chomp_head_fly(struct Actor *obj)
{
    ARC_FROM_BASE(obj);
    MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY + 2,
            obj->target->part->homeZ + PIXELS(16), 0x600);
    chomp_chain_set_end(obj->child, obj->posX, obj->posY, obj->posZ);
    obj->state = chomp_head_arrive;
}

void chomp_head_wait(struct Actor *obj)
{
    chomp_chain_set_end(obj->child, obj->posX, obj->posY, obj->posZ);
    if (--obj->timer <= 0)
    {
        struct Actor *partObj = &obj->part->body;

        partObj->onEnd = actor_end_attack;
        partObj->attack = obj->attack;
        obj->attack = NULL;
        if (partObj->part->hp == 0)
        {
            enemy_defeat(partObj);
            actor_release(obj->child);
            actor_release(obj);
        }
        else
        {
            MOVE_TO(obj, PIXELS(obj->u.dx), PIXELS(obj->dy), PIXELS(obj->dh), 0x600);
            obj->state = chomp_head_return;
        }
    }
}

/* Spreads the links evenly between the body and the head. */
void chomp_chain_follow(struct Actor *obj)
{
    s32 endX = obj->targetX + PIXELS(16);
    s32 endY = obj->targetY;
    s32 endZ = obj->targetZ;
    s32 screenX = TO_PIXELS(endX);
    s32 screenY = TO_PIXELS(endY);
    s32 screenZ = TO_PIXELS(endZ);
    s32 startX;
    s32 startY;
    s32 startZ;
    s32 spanX;
    s32 spanY;
    s32 spanZ;
    struct SpriteNode *node;
    s32 i;

    world_to_screen(&screenX, &screenY, &screenZ, 0);
    startX = PIXELS(obj->u.dx);
    startY = PIXELS(obj->dy);
    startZ = PIXELS(obj->dh);
    spanX = endX - startX;
    spanY = endY - startY;
    spanZ = endZ - startZ;
    for (node = ACTOR_NODE(obj), i = 1; node != NULL; node = node->next, i++)
    {
        s32 x = spanX * i / 6 + startX;
        s32 y = spanY * i / 6 + startY;
        s32 z = spanZ * i / 6 + startZ;

        node->x = x;
        node->y = y;
        node->z = z;
    }
}

s32 chomp_head_hit_by_jump(struct Actor *obj, struct Actor *owner, s32 kind)
{
    s32 result = jump_contact_check(obj, owner, kind);

    if (result != 0)
        return result;
    bro_attack_hit(owner, obj, TO_PIXELS(obj->posX), TO_PIXELS(obj->posZ),
                   HIT_BY(owner) | HIT_HAMMER | HIT_COUNTER);
    sprite_set_action(obj, 1, 0, 0);
    obj->timer = 8;
    obj->state = chomp_head_wait;
    return 0;
}

void chomp_chain_set_end(struct Actor *obj, s32 x, s32 y, s32 h)
{
    obj->targetX = x;
    obj->targetY = y;
    obj->targetZ = h;
}

void chomp_head_return(struct Actor *obj)
{
    chomp_chain_set_end(obj->child, obj->posX, obj->posY, obj->posZ);
    if (obj->motionLeft == 0)
    {
        actor_release(obj->child);
        actor_release(obj);
    }
}

void chomp_head_arrive(struct Actor *obj)
{
    chomp_chain_set_end(obj->child, obj->posX, obj->posY, obj->posZ);
    if (obj->motionLeft == 0)
    {
        obj->timer = 0x1E;
        obj->state = chomp_head_wait;
    }
}

void mecha_chomp_launch_wait(struct Actor *obj)
{
    struct Actor *target;

    if (obj->work.aim.variant == 1)
        target = obj->child->child;
    else
        target = obj->child;
    if (target == NULL)
    {
        play_sound(SE_LAUNCH, -1);
        if (obj->work.aim.hero == 0)
            sprite_set_action(obj, 8, 0, 0);
        else
            sprite_set_action(obj, 0xC, 0, 0);
        obj->state = mecha_chomp_launch_go_home;
    }
}

void mecha_chomp_launch_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work.aim.variant == 0)
            sound_stop_song(SE_MECHA_CHOMP_ROLL);
        else
            sound_stop_song(SE_MECHA_CHOMP_RATTLE);
        if (obj->work.aim.hero == 0)
            sprite_set_action(obj, 5, 0, 0);
        else
            sprite_set_action(obj, 9, 0, 0);
        obj->state = mecha_chomp_launch_open;
        if (obj->work.aim.variant == 0)
            play_sound(0x123, -1);
        else
            play_sound(0x124, -1);
    }
}

/* Points at the other hero than the one it attacks. */
s32 mecha_chomp_launch_feint(struct Actor *obj)
{
    obj->work.aim.variant = 1;
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = mecha_chomp_launch_start;
    return 1;
}

s32 mecha_chomp_launch(struct Actor *obj)
{
    obj->work.aim.variant = 0;
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = mecha_chomp_launch_start;
    return 1;
}

void mecha_chomp_init(struct Actor *obj)
{
    obj->onHit = mecha_chomp_add_part;
}

void mecha_chomp_launch_go_home(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0xD, 0, 0);
        MOVE_TO(obj, PIXELS(obj->u.dx), PIXELS(obj->dy), obj->baseZ, 0x14C);
        obj->state = mecha_chomp_launch_end;
    }
}

void mecha_chomp_launch_open(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (obj->work.aim.hero == 0)
            sprite_set_action(obj, 6, 0, 0);
        else
            sprite_set_action(obj, 0xA, 0, 0);
        obj->state = mecha_chomp_launch_shoot;
    }
}

void mecha_chomp_launch_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->u.dx = TO_PIXELS(obj->baseX);
        obj->dy = TO_PIXELS(obj->baseY);
        if (obj->work.aim.variant != 0)
            obj->work.aim.hero = (obj->work.aim.hero + 1) & 1;
        obj->state = mecha_chomp_launch_approach;
    }
}

void mecha_chomp_add_part(struct Actor *obj)
{
    struct Actor *child = actor_spawn_child(obj, 0x4095, NULL);

    child->flags.noShadow = 1;
    child->flags.attached = 1;
    child->drawDepth = obj->drawDepth - 2;
    sprite_set_action(obj, 0, 0, 0);
    obj->state = NULL;
}

void mecha_chomp_launch_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}
