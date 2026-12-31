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

static void chomp_head_fly(struct Actor *obj);
static void chomp_chain_follow(struct Actor *obj);
static void mecha_chomp_add_part(struct Actor *obj);
static void mecha_chomp_launch_start(struct Actor *obj);
static void mecha_chomp_launch_arrive(struct Actor *obj);
static void mecha_chomp_launch_open(struct Actor *obj);
static void mecha_chomp_launch_wait(struct Actor *obj);
static void mecha_chomp_launch_go_home(struct Actor *obj);
static void mecha_chomp_launch_end(struct Actor *obj);
static void chomp_head_arrive(struct Actor *obj);
static void chomp_head_return(struct Actor *obj);
static void chomp_chain_set_end(struct Actor *obj, s32 x, s32 y, s32 h);
static s32 chomp_head_hit_by_jump(struct Actor *obj, struct Actor *owner, s32 face);

static void mecha_chomp_launch_approach(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->work[AIM_HERO] == PARTY_MARIO)
            sprite_set_action(obj, MECHA_CHOMP_RUNS_FOR_RED, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, MECHA_CHOMP_RUNS_FOR_GREEN, SAME_SPRITE, 0);

        obj->targetX = obj->target->part->homeX + PIXELS(64);
        obj->targetY = PIXELS(104);
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = FIXED(1.3);
        obj->motionStart = 0;
        start_motion(obj);

        obj->state = mecha_chomp_launch_arrive;

        if (obj->work[AIM_VARIANT] == MECHA_CHOMP_INTACT)
            play_sound(SE_MECHA_CHOMP_RUNS, -1);
        else
            play_sound(SE_MECHA_CHOMP_BROKEN_RUNS, -1);
    }
}

/* The head, and behind it a chain of 6 links that hangs between it and the body. */
static void mecha_chomp_launch_shoot(struct Actor *obj)
{
    struct Actor *head;
    struct Actor *chain;
    struct SpriteNode *chainLink;
    s32 i;

    if (!obj->sprite->animDone)
        return;

    if (obj->work[AIM_HERO] == PARTY_MARIO)
        sprite_set_action(obj, MECHA_CHOMP_HEADLESS_RED, SAME_SPRITE, 0);
    else
        sprite_set_action(obj, MECHA_CHOMP_HEADLESS_GREEN, SAME_SPRITE, 0);

    if (obj->work[AIM_HERO] == PARTY_MARIO)
    {
        head = actor_spawn(obj->part, SPRITE_CHOMP_HEAD_RED, TO_PIXELS(obj->baseX) - 15,
                           TO_PIXELS(obj->baseY) + 2, TO_PIXELS(obj->baseZ) + 19, obj->sprite->flipX, 1);
    }
    else
    {
        head = actor_spawn(obj->part, SPRITE_CHOMP_HEAD_GREEN, TO_PIXELS(obj->baseX) - 15,
                           TO_PIXELS(obj->baseY) + 2, TO_PIXELS(obj->baseZ) + 19, obj->sprite->flipX, 1);
    }

    if (obj->work[AIM_VARIANT] == MECHA_CHOMP_BROKEN)
        obj->child->child = head; /* behind the sparks */
    else
        obj->child = head;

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

    chain = actor_spawn(obj->part, SPRITE_CHOMP_CHAIN_LINK, TO_PIXELS(obj->baseX) - 9,
                        TO_PIXELS(obj->baseY) + 2, TO_PIXELS(obj->baseZ) + 16, obj->sprite->flipX, 1);
    head->child = chain;
    chain->shadow = 0;
    chain->hitOnce = obj->hitOnce;
    chain->skipHurt = obj->skipHurt;

    chain->onEnd = actor_end_attack;
    chain->attack = obj->attack;
    chain->target = head;
    chain->drawGroup = obj->drawGroup;
    chain->state = chomp_chain_follow;

    chainLink = (struct SpriteNode *)&chain->nodes;
    chain->node = draw_node_take();
    chain->node->sprite = chain->sprite;
    chain->node->chain = chainLink;

    for (i = 0; i < 5; i++)
    {
        chainLink->next = sprite_node_alloc(chain->posX, chain->posY, chain->posZ);
        chainLink = chainLink->next;
    }

    chainLink->next = NULL;

    chain->dx = TO_PIXELS(chain->baseX);
    chain->dy = TO_PIXELS(chain->baseY);
    chain->dh = TO_PIXELS(chain->baseZ);

    chain->targetX = head->baseX;
    chain->targetY = head->baseY;
    chain->targetZ = head->baseZ;
    obj->state = mecha_chomp_launch_wait;

    if (obj->work[AIM_VARIANT] == MECHA_CHOMP_INTACT)
        play_sound(SE_HEAVY_BLOW, -1);
    else
        play_sound(SE_HEAVY_BLOW, -1);
}

static void chomp_head_fly(struct Actor *obj)
{
    obj->dx = TO_PIXELS(obj->baseX);
    obj->dy = TO_PIXELS(obj->baseY);
    obj->dh = TO_PIXELS(obj->baseZ);

    obj->targetX = obj->target->part->homeX;
    obj->targetY = obj->target->part->homeY + 2;
    obj->targetZ = obj->target->part->homeZ + PIXELS(16);

    obj->arrived = 1;
    obj->motionSpeed = FIXED(6);
    obj->motionStart = 0;
    start_motion(obj);

    chomp_chain_set_end(obj->child, obj->posX, obj->posY, obj->posZ);
    obj->state = chomp_head_arrive;
}

static void chomp_head_wait(struct Actor *obj)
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
            obj->targetX = PIXELS(obj->dx);
            obj->targetY = PIXELS(obj->dy);
            obj->targetZ = PIXELS(obj->dh);

            obj->arrived = 1;
            obj->motionSpeed = FIXED(6);
            obj->motionStart = 0;
            start_motion(obj);

            obj->state = chomp_head_return;
        }
    }
}

/* Spreads the links evenly between the body and the head. */
static void chomp_chain_follow(struct Actor *obj)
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
    startX = PIXELS(obj->dx);
    startY = PIXELS(obj->dy);
    startZ = PIXELS(obj->dh);

    spanX = endX - startX;
    spanY = endY - startY;
    spanZ = endZ - startZ;
    for (node = (struct SpriteNode *)&obj->nodes, i = 1; node != NULL; node = node->next, i++)
    {
        s32 x = spanX * i / 6 + startX;
        s32 y = spanY * i / 6 + startY;
        s32 z = spanZ * i / 6 + startZ;

        node->x = x;
        node->y = y;
        node->z = z;
    }
}

void mecha_chomp_init(struct Actor *obj)
{
    obj->onHit = mecha_chomp_add_part;
}

/* Only the broken one has the sparks. */
static void mecha_chomp_add_part(struct Actor *obj)
{
    struct Actor *sparks = actor_spawn_child(obj, SPRITE_MECHA_CHOMP_SPARKS, NULL);

    sparks->noShadow = 1;
    sparks->attached = 1;
    sparks->drawDepth = obj->drawDepth - 2;
    sprite_set_action(obj, MECHA_CHOMP_STANDS, SAME_SPRITE, 0);

    obj->state = NULL;
}

s32 mecha_chomp_launch(struct Actor *obj)
{
    obj->work[AIM_VARIANT] = MECHA_CHOMP_INTACT;

    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[AIM_HERO] = PARTY_MARIO;
    else
        obj->work[AIM_HERO] = PARTY_LUIGI;

    obj->state = mecha_chomp_launch_start;

    return 1;
}

/* The broken one: its lamp shows the other hero than the one it attacks. */
s32 mecha_chomp_launch_feint(struct Actor *obj)
{
    obj->work[AIM_VARIANT] = MECHA_CHOMP_BROKEN;

    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[AIM_HERO] = PARTY_MARIO;
    else
        obj->work[AIM_HERO] = PARTY_LUIGI;

    obj->state = mecha_chomp_launch_start;

    return 1;
}

static void mecha_chomp_launch_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, MECHA_CHOMP_SETS_OFF, SAME_SPRITE, 0);
        obj->dx = TO_PIXELS(obj->baseX);
        obj->dy = TO_PIXELS(obj->baseY);

        if (obj->work[AIM_VARIANT] != MECHA_CHOMP_INTACT)
            obj->work[AIM_HERO] = (obj->work[AIM_HERO] + 1) & 1; /* what the lamp shows */
        obj->state = mecha_chomp_launch_approach;
    }
}

static void mecha_chomp_launch_arrive(struct Actor *obj)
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

static void mecha_chomp_launch_open(struct Actor *obj)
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

static void mecha_chomp_launch_wait(struct Actor *obj)
{
    struct Actor *head;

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

static void mecha_chomp_launch_go_home(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, MECHA_CHOMP_RUNS_HOME, SAME_SPRITE, 0);

        obj->targetX = PIXELS(obj->dx);
        obj->targetY = PIXELS(obj->dy);
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = FIXED(1.3);
        obj->motionStart = 0;
        start_motion(obj);

        obj->state = mecha_chomp_launch_end;
    }
}

static void mecha_chomp_launch_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, MECHA_CHOMP_STANDS, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static void chomp_head_arrive(struct Actor *obj)
{
    chomp_chain_set_end(obj->child, obj->posX, obj->posY, obj->posZ);
    if (obj->motionLeft == 0)
    {
        obj->timer = 30;
        obj->state = chomp_head_wait;
    }
}

static void chomp_head_return(struct Actor *obj)
{
    chomp_chain_set_end(obj->child, obj->posX, obj->posY, obj->posZ);
    if (obj->motionLeft == 0)
    {
        actor_release(obj->child);
        actor_release(obj);
    }
}

static void chomp_chain_set_end(struct Actor *obj, s32 x, s32 y, s32 h)
{
    obj->targetX = x;
    obj->targetY = y;
    obj->targetZ = h;
}

static s32 chomp_head_hit_by_jump(struct Actor *obj, struct Actor *owner, s32 face)
{
    s32 result = jump_contact_check(obj, owner, face);

    if (result != CONTACT_PARRIED)
        return result;

    bro_attack_hit(owner, obj, TO_PIXELS(obj->posX), TO_PIXELS(obj->posZ),
                   (owner->part->id == PART_ID_MARIO ? HIT_MARIO : HIT_LUIGI) | HIT_HAMMER | HIT_COUNTER);
    sprite_set_action(obj, CHOMP_HEAD_IS_HIT, SAME_SPRITE, 0);
    obj->timer = 8;
    obj->state = chomp_head_wait;

    return CONTACT_PARRIED;
}
