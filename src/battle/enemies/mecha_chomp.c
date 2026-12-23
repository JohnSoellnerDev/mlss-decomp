/* Attack of the Mecha-Chomp: it shoots its head out on a chain. The lamp on the head shows at whom, red for
 * Mario and green for Luigi; that of the broken one always shows the wrong bro. */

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
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "system/sound.h"

/* RED and GREEN: the colour of the lamp */
enum MechaChompAction
{
    MECHA_CHOMP_STANDS = 0,
    MECHA_CHOMP_SETS_OFF = 2,
    MECHA_CHOMP_RUNS_FOR_RED = 3,
    MECHA_CHOMP_RUNS_FOR_GREEN = 4, /* looks the same */
    MECHA_CHOMP_LAMP_TURNS_RED = 5, /* it flashes red and green before */
    MECHA_CHOMP_AIMS_RED = 6,
    MECHA_CHOMP_HEADLESS_RED = 7,
    MECHA_CHOMP_HEAD_BACK_RED = 8,
    MECHA_CHOMP_LAMP_TURNS_GREEN = 9,
    MECHA_CHOMP_AIMS_GREEN = 10,
    MECHA_CHOMP_HEADLESS_GREEN = 11,
    MECHA_CHOMP_HEAD_BACK_GREEN = 12,
    MECHA_CHOMP_RUNS_HOME = 13
};

#define CHOMP_HEAD_IS_HIT 1 /* action */

enum MechaChompSprite
{
    SPRITE_CHOMP_HEAD_RED = 0x4092,
    SPRITE_CHOMP_HEAD_GREEN = 0x4093,
    SPRITE_CHOMP_CHAIN_LINK = 0x4094,
    SPRITE_MECHA_CHOMP_SPARKS = 0x4095
};

enum MechaChompSound
{
    SE_MECHA_CHOMP_LAMP = 0x123,
    SE_MECHA_CHOMP_BROKEN_LAMP = 0x124,
    SE_MECHA_CHOMP_RUNS = 0x129,
    SE_MECHA_CHOMP_BROKEN_RUNS = 0x12A
};

/* ActorWork.aim.variant */
enum MechaChompKind
{
    MECHA_CHOMP_INTACT = 0,
    MECHA_CHOMP_BROKEN = 1 /* its first child are the sparks */
};

void mecha_chomp_launch_approach(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (obj->work.aim.hero == PARTY_MARIO)
            sprite_set_action(obj, MECHA_CHOMP_RUNS_FOR_RED, 0, 0);
        else
            sprite_set_action(obj, MECHA_CHOMP_RUNS_FOR_GREEN, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(64), PIXELS(104), obj->baseZ, 0x14C);
        obj->state = mecha_chomp_launch_arrive;
        if (obj->work.aim.variant == MECHA_CHOMP_INTACT)
            play_sound(SE_MECHA_CHOMP_RUNS, -1);
        else
            play_sound(SE_MECHA_CHOMP_BROKEN_RUNS, -1);
    }
}

/* The head, and behind it a chain of 6 links that hangs between it and the body. */
void mecha_chomp_launch_shoot(struct Actor *obj)
{
    struct Actor *head;
    struct Actor *chain;
    struct SpriteNode *chainLink;
    s32 i;

    if (!obj->sprite->flags.animDone)
        return;
    if (obj->work.aim.hero == PARTY_MARIO)
        sprite_set_action(obj, MECHA_CHOMP_HEADLESS_RED, 0, 0);
    else
        sprite_set_action(obj, MECHA_CHOMP_HEADLESS_GREEN, 0, 0);
    if (obj->work.aim.hero == PARTY_MARIO)
        head =
            actor_spawn(obj->part, SPRITE_CHOMP_HEAD_RED, TO_PIXELS(obj->baseX) - 0xF,
                        TO_PIXELS(obj->baseY) + 2, TO_PIXELS(obj->baseZ) + 0x13, obj->sprite->oam.flipX, 1);
    else
        head =
            actor_spawn(obj->part, SPRITE_CHOMP_HEAD_GREEN, TO_PIXELS(obj->baseX) - 0xF,
                        TO_PIXELS(obj->baseY) + 2, TO_PIXELS(obj->baseZ) + 0x13, obj->sprite->oam.flipX, 1);
    if (obj->work.aim.variant == MECHA_CHOMP_BROKEN)
        obj->child->child = head; /* behind the sparks */
    else
        obj->child = head;
    obj_child_flags(obj, head, 1);
    SEND_SHOT(head, obj);
    head->handlers[CONTACT_JUMP] = chomp_head_hit_by_jump;
    head->drawGroup = obj->drawGroup;
    head->state = chomp_head_fly;

    chain = actor_spawn(obj->part, SPRITE_CHOMP_CHAIN_LINK, TO_PIXELS(obj->baseX) - 9,
                        TO_PIXELS(obj->baseY) + 2, TO_PIXELS(obj->baseZ) + 0x10, obj->sprite->oam.flipX, 1);
    head->child = chain;
    obj_child_flags(obj, chain, 0);
    chain->onEnd = actor_end_attack;
    chain->attack = obj->attack;
    chain->target = head;
    chain->drawGroup = obj->drawGroup;
    chain->state = chomp_chain_follow;
    chainLink = ACTOR_NODE(chain);
    chain->node = draw_node_take();
    chain->node->sprite = chain->sprite;
    chain->node->chain = chainLink;
    for (i = 0; i < 5; i++)
    {
        chainLink->next = sprite_node_alloc(chain->posX, chain->posY, chain->posZ);
        chainLink = chainLink->next;
    }
    chainLink->next = NULL;
    ARC_FROM_BASE(chain);
    chain->targetX = head->baseX;
    chain->targetY = head->baseY;
    chain->targetZ = head->baseZ;
    obj->state = mecha_chomp_launch_wait;
    if (obj->work.aim.variant == MECHA_CHOMP_INTACT)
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
        struct Actor *chomp = &obj->part->body;

        chomp->onEnd = actor_end_attack;
        chomp->attack = obj->attack;
        obj->attack = NULL;
        if (chomp->part->hp == 0)
        {
            enemy_defeat(chomp);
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

s32 chomp_head_hit_by_jump(struct Actor *obj, struct Actor *owner, s32 face)
{
    s32 result = jump_contact_check(obj, owner, face);

    if (result != CONTACT_PARRIED)
        return result;
    bro_attack_hit(owner, obj, TO_PIXELS(obj->posX), TO_PIXELS(obj->posZ),
                   HIT_BY(owner) | HIT_HAMMER | HIT_COUNTER);
    sprite_set_action(obj, CHOMP_HEAD_IS_HIT, 0, 0);
    obj->timer = 8;
    obj->state = chomp_head_wait;
    return CONTACT_PARRIED;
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
    struct Actor *head;

    if (obj->work.aim.variant == MECHA_CHOMP_BROKEN)
        head = obj->child->child;
    else
        head = obj->child;
    if (head == NULL)
    {
        play_sound(SE_LAUNCH, -1);
        if (obj->work.aim.hero == PARTY_MARIO)
            sprite_set_action(obj, MECHA_CHOMP_HEAD_BACK_RED, 0, 0);
        else
            sprite_set_action(obj, MECHA_CHOMP_HEAD_BACK_GREEN, 0, 0);
        obj->state = mecha_chomp_launch_go_home;
    }
}

void mecha_chomp_launch_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work.aim.variant == MECHA_CHOMP_INTACT)
            sound_stop_song(SE_MECHA_CHOMP_RUNS);
        else
            sound_stop_song(SE_MECHA_CHOMP_BROKEN_RUNS);
        if (obj->work.aim.hero == PARTY_MARIO)
            sprite_set_action(obj, MECHA_CHOMP_LAMP_TURNS_RED, 0, 0);
        else
            sprite_set_action(obj, MECHA_CHOMP_LAMP_TURNS_GREEN, 0, 0);
        obj->state = mecha_chomp_launch_open;
        if (obj->work.aim.variant == MECHA_CHOMP_INTACT)
            play_sound(SE_MECHA_CHOMP_LAMP, -1);
        else
            play_sound(SE_MECHA_CHOMP_BROKEN_LAMP, -1);
    }
}

/* The broken one: its lamp shows the other hero than the one it attacks. */
s32 mecha_chomp_launch_feint(struct Actor *obj)
{
    obj->work.aim.variant = MECHA_CHOMP_BROKEN;
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = mecha_chomp_launch_start;
    return 1;
}

s32 mecha_chomp_launch(struct Actor *obj)
{
    obj->work.aim.variant = MECHA_CHOMP_INTACT;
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
        sprite_set_action(obj, MECHA_CHOMP_RUNS_HOME, 0, 0);
        MOVE_TO(obj, PIXELS(obj->u.dx), PIXELS(obj->dy), obj->baseZ, 0x14C);
        obj->state = mecha_chomp_launch_end;
    }
}

void mecha_chomp_launch_open(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (obj->work.aim.hero == PARTY_MARIO)
            sprite_set_action(obj, MECHA_CHOMP_AIMS_RED, 0, 0);
        else
            sprite_set_action(obj, MECHA_CHOMP_AIMS_GREEN, 0, 0);
        obj->state = mecha_chomp_launch_shoot;
    }
}

void mecha_chomp_launch_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, MECHA_CHOMP_SETS_OFF, 0, 0);
        obj->u.dx = TO_PIXELS(obj->baseX);
        obj->dy = TO_PIXELS(obj->baseY);
        if (obj->work.aim.variant != MECHA_CHOMP_INTACT)
            obj->work.aim.hero = (obj->work.aim.hero + 1) & 1; /* what the lamp shows */
        obj->state = mecha_chomp_launch_approach;
    }
}

/* Only the broken one has the sparks. */
void mecha_chomp_add_part(struct Actor *obj)
{
    struct Actor *sparks = actor_spawn_child(obj, SPRITE_MECHA_CHOMP_SPARKS, NULL);

    sparks->flags.noShadow = 1;
    sparks->flags.attached = 1;
    sparks->drawDepth = obj->drawDepth - 2;
    sprite_set_action(obj, MECHA_CHOMP_STANDS, 0, 0);
    obj->state = NULL;
}

void mecha_chomp_launch_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, MECHA_CHOMP_STANDS, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}
