/* Attack of the Mecha-Chomp: it shoots its head out on a chain. The lamp on the head shows at whom, red for
 * Mario and green for Luigi; that of the broken one always shows the wrong bro. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/mecha_chomp.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/unpacking.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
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

/* work[AIM_VARIANT] */
enum MechaChompKind
{
    MECHA_CHOMP_INTACT = 0,
    MECHA_CHOMP_BROKEN = 1 /* its first child are the sparks */
};

static void chomp_head_fly(Actor *obj);
static void chomp_chain_follow(Actor *obj);
static void mecha_chomp_add_part(Actor *obj);
static void mecha_chomp_launch_start(Actor *obj);
static void mecha_chomp_launch_arrive(Actor *obj);
static void mecha_chomp_launch_open(Actor *obj);
static void mecha_chomp_launch_wait(Actor *obj);
static void mecha_chomp_launch_go_home(Actor *obj);
static void mecha_chomp_launch_end(Actor *obj);

static void chomp_head_arrive(Actor *obj);
static void chomp_head_return(Actor *obj);
static void chomp_chain_set_end(Actor *obj, s32 x, s32 y, s32 h);
static s32 chomp_head_hit_by_jump(Actor *obj, Actor *owner, s32 face);

static void mecha_chomp_launch_approach(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->work[AIM_HERO] == PARTY_MARIO)
            sprite_set_action(obj, MECHA_CHOMP_RUNS_FOR_RED, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, MECHA_CHOMP_RUNS_FOR_GREEN, SAME_SPRITE, 0);

        obj->targetX = obj->target->part->homeX + 64 * ONE_PIXEL;
        obj->targetY = 104 * ONE_PIXEL;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionSpeed = 0x14C;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = mecha_chomp_launch_arrive;

        if (obj->work[AIM_VARIANT] == MECHA_CHOMP_INTACT)
            play_sound(SE_MECHA_CHOMP_RUNS, -1);
        else
            play_sound(SE_MECHA_CHOMP_BROKEN_RUNS, -1);
    }
}

/* ==========================================================================
 * Mecha Chomp's head and its chain
 * ========================================================================== */

/* The head, and behind it a chain of 6 links that hangs between it and the body. */
static void mecha_chomp_launch_shoot(Actor *obj)
{
    Actor *head;

    /* the head is made once the launch animation is over */
    if (!obj->sprite->animDone)
        return;

    /* the body turns red for Mario, green for Luigi */
    if (obj->work[AIM_HERO] == PARTY_MARIO)
        sprite_set_action(obj, MECHA_CHOMP_HEADLESS_RED, SAME_SPRITE, 0);
    else
        sprite_set_action(obj, MECHA_CHOMP_HEADLESS_GREEN, SAME_SPRITE, 0);

    /* the head is red for Mario, green for Luigi */
    if (obj->work[AIM_HERO] == PARTY_MARIO)
    {
        head = actor_spawn(obj->part, SPRITE_CHOMP_HEAD_RED, obj->baseX / ONE_PIXEL - 15,
                           obj->baseY / ONE_PIXEL + 2, obj->baseZ / ONE_PIXEL + 19, obj->sprite->flipX, 1);
    }
    else
    {
        head = actor_spawn(obj->part, SPRITE_CHOMP_HEAD_GREEN, obj->baseX / ONE_PIXEL - 15,
                           obj->baseY / ONE_PIXEL + 2, obj->baseZ / ONE_PIXEL + 19, obj->sprite->flipX, 1);
    }

    /* a broken chomp's head goes behind the sparks */
    if (obj->work[AIM_VARIANT] == MECHA_CHOMP_BROKEN)
        obj->child->child = head; /* behind the sparks */
    else
        obj->child = head;

    /* the head hurts like the chomp does */
    head->shadow = 1;
    head->hitOnce = obj->hitOnce;
    head->skipHurt = obj->skipHurt;
    head->onEnd = actor_end_attack;
    head->attack = obj->attack;
    head->target = obj->target;

    contact_list_add_enemy(head);
    head->handlers[CONTACT_JUMP] = chomp_head_hit_by_jump;
    head->drawGroup = obj->drawGroup;
    head->state = chomp_head_fly;

    /* a chain of links hangs between the head and the body */
    Actor *chain =
        actor_spawn(obj->part, SPRITE_CHOMP_CHAIN_LINK, obj->baseX / ONE_PIXEL - 9,
                    obj->baseY / ONE_PIXEL + 2, obj->baseZ / ONE_PIXEL + 16, obj->sprite->flipX, 1);
    head->child = chain;

    chain->shadow = 0;
    chain->hitOnce = obj->hitOnce;
    chain->skipHurt = obj->skipHurt;

    chain->onEnd = actor_end_attack;
    chain->attack = obj->attack;
    chain->target = head;
    chain->drawGroup = obj->drawGroup;
    chain->state = chomp_chain_follow;

    /* the chain gets its five more nodes */
    SpriteNode *chainLink = &chain->pos;
    chain->node = draw_node_take();
    chain->node->sprite = chain->sprite;
    chain->node->chain = chainLink;

    for (s32 i = 0; i < 5; i++)
    {
        chainLink->next = sprite_node_alloc(chain->pos.x, chain->pos.y, chain->pos.z);
        chainLink = chainLink->next;
    }

    chainLink->next = NULL;
    chain->dx = chain->baseX / ONE_PIXEL;
    chain->dy = chain->baseY / ONE_PIXEL;
    chain->dh = chain->baseZ / ONE_PIXEL;
    chain->targetX = head->baseX;
    chain->targetY = head->baseY;
    chain->targetZ = head->baseZ;
    obj->state = mecha_chomp_launch_wait;

    /* the launch sound is the same for an intact and a broken chomp */
    if (obj->work[AIM_VARIANT] == MECHA_CHOMP_INTACT)
        play_sound(SE_HEAVY_BLOW, -1);
    else
        play_sound(SE_HEAVY_BLOW, -1);
}

static void chomp_head_fly(Actor *obj)
{
    obj->dx = obj->baseX / ONE_PIXEL;
    obj->dy = obj->baseY / ONE_PIXEL;
    obj->dh = obj->baseZ / ONE_PIXEL;
    obj->targetX = obj->target->part->homeX;
    obj->targetY = obj->target->part->homeY + 2;
    obj->targetZ = obj->target->part->homeZ + 16 * ONE_PIXEL;

    obj->arrived = 1;
    obj->motionSpeed = 0x600;
    obj->motionStart = 0;
    start_motion(obj);
    chomp_chain_set_end(obj->child, obj->pos.x, obj->pos.y, obj->pos.z);
    obj->state = chomp_head_arrive;
}

/* The head waits, then returns to the body; if the body has no hit points left, it is defeated with its
 * head. */
static void chomp_head_wait(Actor *obj)
{
    /* the chain hangs from the head */
    chomp_chain_set_end(obj->child, obj->pos.x, obj->pos.y, obj->pos.z);

    if (--obj->timer <= 0)
    {
        Actor *chomp = &obj->part->body;

        /* the body takes the attack back from the head */
        chomp->onEnd = actor_end_attack;
        chomp->attack = obj->attack;
        obj->attack = NULL;

        /* the body has no hit points left: it is defeated with the head and the chain */
        if (chomp->part->hp == 0)
        {
            enemy_defeat(chomp);
            actor_release(obj->child);
            actor_release(obj);
        }
        else
        {
            /* the head flies back to the body's spot */
            obj->targetX = obj->dx * ONE_PIXEL;
            obj->targetY = obj->dy * ONE_PIXEL;
            obj->targetZ = obj->dh * ONE_PIXEL;
            obj->arrived = 1;
            obj->motionSpeed = 0x600;
            obj->motionStart = 0;
            start_motion(obj);
            obj->state = chomp_head_return;
        }
    }
}

/* Spreads the links evenly between the body and the head. */
static void chomp_chain_follow(Actor *obj)
{
    s32 endX = obj->targetX + 16 * ONE_PIXEL;
    s32 endY = obj->targetY;
    s32 endZ = obj->targetZ;
    s32 screenX = endX / ONE_PIXEL;
    s32 screenY = endY / ONE_PIXEL;
    s32 screenZ = endZ / ONE_PIXEL;
    SpriteNode *node;
    s32 i;

    world_to_screen(&screenX, &screenY, &screenZ, 0);
    s32 startX = obj->dx * ONE_PIXEL;
    s32 startY = obj->dy * ONE_PIXEL;
    s32 startZ = obj->dh * ONE_PIXEL;

    s32 spanX = endX - startX;
    s32 spanY = endY - startY;
    s32 spanZ = endZ - startZ;

    for (node = &obj->pos, i = 1; node != NULL; node = node->next, i++)
    {
        s32 x = spanX * i / 6 + startX;
        s32 y = spanY * i / 6 + startY;
        s32 z = spanZ * i / 6 + startZ;

        node->x = x;
        node->y = y;
        node->z = z;
    }
}

/* ==========================================================================
 * Setting up the parts and the launch
 * ========================================================================== */

void mecha_chomp_init(ActorPart *part)
{
    part->body.state = mecha_chomp_add_part;
}

/* Only the broken one has the sparks. */
static void mecha_chomp_add_part(Actor *obj)
{
    Actor *sparks = actor_spawn_child(obj, SPRITE_MECHA_CHOMP_SPARKS, NULL);

    sparks->noShadow = 1;
    sparks->attached = 1;
    sparks->drawDepth = obj->drawDepth - 2;
    sprite_set_action(obj, MECHA_CHOMP_STANDS, SAME_SPRITE, 0);
    obj->state = NULL;
}

bool mecha_chomp_launch(Actor *obj)
{
    obj->work[AIM_VARIANT] = MECHA_CHOMP_INTACT;

    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[AIM_HERO] = PARTY_MARIO;
    else
        obj->work[AIM_HERO] = PARTY_LUIGI;

    obj->state = mecha_chomp_launch_start;
    return true;
}

/* The broken one: its lamp shows the other hero than the one it attacks. */
bool mecha_chomp_launch_feint(Actor *obj)
{
    obj->work[AIM_VARIANT] = MECHA_CHOMP_BROKEN;

    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[AIM_HERO] = PARTY_MARIO;
    else
        obj->work[AIM_HERO] = PARTY_LUIGI;

    obj->state = mecha_chomp_launch_start;
    return true;
}

static void mecha_chomp_launch_start(Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, MECHA_CHOMP_SETS_OFF, SAME_SPRITE, 0);
        obj->dx = obj->baseX / ONE_PIXEL;
        obj->dy = obj->baseY / ONE_PIXEL;
        if (obj->work[AIM_VARIANT] != MECHA_CHOMP_INTACT)
            obj->work[AIM_HERO] = (obj->work[AIM_HERO] + 1) & 1; /* what the lamp shows */

        obj->state = mecha_chomp_launch_approach;
    }
}

static void mecha_chomp_launch_arrive(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work[AIM_VARIANT] == MECHA_CHOMP_INTACT)
            sound_stop_song(SE_MECHA_CHOMP_RUNS);
        else
            sound_stop_song(SE_MECHA_CHOMP_BROKEN_RUNS);

        if (obj->work[AIM_HERO] == PARTY_MARIO)
            sprite_set_action(obj, MECHA_CHOMP_LAMP_TURNS_RED, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, MECHA_CHOMP_LAMP_TURNS_GREEN, SAME_SPRITE, 0);

        obj->state = mecha_chomp_launch_open;

        if (obj->work[AIM_VARIANT] == MECHA_CHOMP_INTACT)
            play_sound(SE_MECHA_CHOMP_LAMP, -1);
        else
            play_sound(SE_MECHA_CHOMP_BROKEN_LAMP, -1);
    }
}

static void mecha_chomp_launch_open(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->work[AIM_HERO] == PARTY_MARIO)
            sprite_set_action(obj, MECHA_CHOMP_AIMS_RED, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, MECHA_CHOMP_AIMS_GREEN, SAME_SPRITE, 0);

        obj->state = mecha_chomp_launch_shoot;
    }
}

static void mecha_chomp_launch_wait(Actor *obj)
{
    Actor *head;

    if (obj->work[AIM_VARIANT] == MECHA_CHOMP_BROKEN)
        head = obj->child->child;
    else
        head = obj->child;

    if (head == NULL)
    {
        play_sound(SE_LAUNCH, -1);

        if (obj->work[AIM_HERO] == PARTY_MARIO)
            sprite_set_action(obj, MECHA_CHOMP_HEAD_BACK_RED, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, MECHA_CHOMP_HEAD_BACK_GREEN, SAME_SPRITE, 0);

        obj->state = mecha_chomp_launch_go_home;
    }
}

static void mecha_chomp_launch_go_home(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, MECHA_CHOMP_RUNS_HOME, SAME_SPRITE, 0);
        obj->targetX = obj->dx * ONE_PIXEL;
        obj->targetY = obj->dy * ONE_PIXEL;
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = 0x14C;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = mecha_chomp_launch_end;
    }
}

static void mecha_chomp_launch_end(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, MECHA_CHOMP_STANDS, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

/* ==========================================================================
 * The head arrives, returns and is hit
 * ========================================================================== */

static void chomp_head_arrive(Actor *obj)
{
    chomp_chain_set_end(obj->child, obj->pos.x, obj->pos.y, obj->pos.z);

    if (obj->motionLeft == 0)
    {
        obj->timer = 30;
        obj->state = chomp_head_wait;
    }
}

static void chomp_head_return(Actor *obj)
{
    chomp_chain_set_end(obj->child, obj->pos.x, obj->pos.y, obj->pos.z);

    if (obj->motionLeft == 0)
    {
        actor_release(obj->child);
        actor_release(obj);
    }
}

static void chomp_chain_set_end(Actor *obj, s32 x, s32 y, s32 h)
{
    obj->targetX = x;
    obj->targetY = y;
    obj->targetZ = h;
}

static s32 chomp_head_hit_by_jump(Actor *obj, Actor *owner, s32 face)
{
    s32 result = jump_contact_check(obj, owner, face);

    if (result != CONTACT_PARRIED)
        return result;

    bro_attack_hit(owner, obj, obj->pos.x / ONE_PIXEL, obj->pos.z / ONE_PIXEL,
                   (owner->part->id == PART_ID_MARIO ? HIT_MARIO : HIT_LUIGI) | HIT_HAMMER | HIT_COUNTER);
    sprite_set_action(obj, CHOMP_HEAD_IS_HIT, SAME_SPRITE, 0);
    obj->timer = 8;
    obj->state = chomp_head_wait;
    return CONTACT_PARRIED;
}
