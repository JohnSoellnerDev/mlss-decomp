/* Two things that share this file: the shell of a Troopea after a bro has jumped on it (it bounces between the
 * enemies and the two bros until somebody misses it), and the use of an item in battle: drinks and food thrown
 * to one bro or both, and the mushroom that wakes up a bro without HP. */

#include "global.h"
#include "struct/party.h"
#include "struct/actor_part.h"
#include "struct/actor.h"
#include "struct/world.h"
#include "struct/sprite.h"
#include "struct/actor_touch_flags.h"
#include "system/ram_routines.h"
#include "battle/battle_display.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/partner_chase.h"
#include "menu/char_menu.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "hero/timed_press.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/pair_start.h"
#include "hero/body_steps.h"

/* The pictures of the bros with an item; Mario's come LUIGI_PICTURES before Luigi's */
#define MARIO_ITEM_PICTURE 0x2022
#define MARIO_REVIVE_PICTURE 0x2023
#define MARIO_CHEER_PICTURE 0x2039
#define LUIGI_ITEM_PICTURE 0x2051
#define LUIGI_REVIVE_PICTURE 0x2052
#define LUIGI_CHEER_PICTURE 0x2068
#define MARIO_STAND_PICTURE 0x2003
#define LUIGI_STAND_PICTURE 0x2050
#define LUIGI_PICTURES (LUIGI_ITEM_PICTURE - MARIO_ITEM_PICTURE)

#define FOOD_PICTURE 0x4188 /* + ItemEntry.icon */
#define MUSHROOM_PICTURE 0x208C
#define DRINK_PICTURE 0x208D

/* An action of a bro, with the picture as Luigi has it. If the bro is in play, or (BRO_ANSWER) can move, too */
#define BRO_PLAY(bro, action, luigiPicture)    \
    if ((bro)->mode.bits.side == SIDE_HERO)    \
    {                                          \
        s32 picture = luigiPicture;            \
                                               \
        if ((bro) == mario)                    \
            picture -= LUIGI_PICTURES;         \
        ACTOR_PLAY_ONCE(bro, action, picture); \
    }
#define BRO_ANSWER(bro, action, luigiPicture)                                              \
    if (((bro)->part->status & STATUS_NO_TURN) == 0 && (bro)->mode.bits.side == SIDE_HERO) \
    {                                                                                      \
        s32 picture = luigiPicture;                                                        \
                                                                                           \
        if ((bro) == mario)                                                                \
            picture -= LUIGI_PICTURES;                                                     \
        ACTOR_PLAY_ONCE(bro, action, picture);                                             \
    }

/* While the shell bounces: vx is its speed, vy tells which bro is next (enum ShellTarget), vz counts the frames to
 * the next puff of dust and work.vars[3] the jumps so far. */
enum ShellTarget
{
    SHELL_TO_MARIO,
    SHELL_TO_LUIGI
};

#define SHELL_SPEED_STEP 0x4C
#define SHELL_SPEED_MAX 0x380
#define SHELL_DUST_FRAMES 10

/* Off with the speed so far, the next time a bit faster */
#define SHELL_SET_OFF(self)         \
    path_set_speed(self, self->vx); \
    self->vx += SHELL_SPEED_STEP;   \
    if (self->vx > SHELL_SPEED_MAX) \
        self->vx = SHELL_SPEED_MAX;

#define SHELL_MAKE_DUST(self, effect)                \
    if (--self->vz < 0)                              \
    {                                                \
        effect_spawn_at(effect, POS_PX(self), self); \
        self->vz = SHELL_DUST_FRAMES;                \
    }

/* Somebody has missed the shell: it is over. */
#define SHELL_LEFT_SCREEN(self, screenX) \
    (screenX + self->boxMaxX <= 0 || screenX + self->boxMinX >= SCREEN_WIDTH)

/* A bro has jumped on the shell (obj->target). */
u32 shell_start_bouncing(struct Actor *self)
{
    struct Actor *target;
    const struct Attack *attack;

    gWorld->brosFlags.bits.showButtons = 1;
    self->work.vars[3] = 0;
    target = self->target;
    attack = self->attack;
    if (self->onEnd != NULL)
    {
        self->onEnd(self);
    }
    self->target = target;
    self->attack = attack;
    contact_list_add_enemy(self);
    self->touchFlags.bits.skipHurt = 0;
    self->touchFlags.bits.hitOnce = 0;
    self->handlers[0] = shell_contact_hurt;
    self->handlers[1] = shell_contact_jump;
    self->handlers[2] = shell_contact_jump;
    self->handlers[3] = shell_contact_jump;
    self->jumpInit = 0x1AA8;
    self->vx = 0x200;
    self->vy = SHELL_TO_MARIO;
    if (target->part->id == PART_ID_MARIO)
    {
        target->dh = 0x300;
    }
    else
    {
        target->dh = 0x300;
    }
    self->savedState = NULL;
    self->state = shell_wait;
    self->motionSpeed = 0x100;
    return 1;
}

/* Off to any enemy the shell can hit, faster with every bounce */
void shell_kick_at_enemy(struct Actor *self)
{
    struct Actor *partner = NULL;
    struct Actor *candidate;
    s32 count = 0;
    s32 slot;
    for (slot = 0; slot < 6; slot++)
    {
        candidate = &gWorld->slots[slot]->body;
        if (candidate->mode.bits.side == SIDE_ENEMY && candidate != self &&
            candidate->posZ < (self->boxMaxZ << 8))
        {
            count++;
            if (rand_below(count, mt19937_next()) == 0)
            {
                partner = candidate;
            }
        }
    }
    self->target = partner;
    if (partner != NULL)
    {
        path_set_end(self, partner->baseX / 0x100, partner->baseY / 0x100, 0, -1);
    }
    else
    {
        path_set_end(self, self->baseX / 0x100 + 100, self->baseY / 0x100, 0, -1);
    }
    SHELL_SET_OFF(self)
    sprite_set_action(self, 0xA, 0, 0);
    self->sprite->oam.bits.flipX = 0;
    self->vz = SHELL_DUST_FRAMES;
    self->state = shell_fly_to_enemy;
}

/* From an enemy the shell comes back to the other bro, if that one still stands. */
void shell_fly_to_enemy(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 screenX;
    u16 hitStatus;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;

    path_coarse_step(self);
    SHELL_MAKE_DUST(self, 0x1CF0);
    screenX = self->sprite->x;
    if (SHELL_LEFT_SCREEN(self, screenX))
    {
        self->state = NULL;
        gWorld->brosFlags.bits.showButtons = 0;
        return;
    }
    if (actors_touch(self, target) == 0)
    {
        return;
    }
    hitStatus = self->hitStatus;
    enemy_take_damage(self, target, (self->work.vars[3] << 1) + 6);
    self->hitStatus = hitStatus;
    effect_spawn_at(0x1D00, POS_PX(self), self);
    if (self->vy == SHELL_TO_MARIO)
    {
        if (luigi->mode.bits.side == SIDE_HERO)
        {
            self->vy = SHELL_TO_LUIGI;
        }
    }
    else if (mario->mode.bits.side == SIDE_HERO)
    {
        self->vy = SHELL_TO_MARIO;
    }
    target = (self->vy == SHELL_TO_MARIO) ? mario : luigi;
    self->target = target;
    if (target != NULL)
    {
        path_set_end(self, target->baseX / 0x100, target->baseY / 0x100, 0, -1);
    }
    else
    {
        path_set_end(self, self->baseX / 0x100 - 0x64, self->baseY / 0x100, 0, -1);
    }
    SHELL_SET_OFF(self)
    self->sprite->oam.bits.flipX = 1;
    self->vz = SHELL_DUST_FRAMES;
    self->state = shell_fly_to_bro;
}

void shell_fly_to_bro(struct Actor *self)
{
    s32 screenX;

    path_coarse_step(self);
    SHELL_MAKE_DUST(self, 0x1CE7);
    screenX = self->sprite->x;
    if (SHELL_LEFT_SCREEN(self, screenX))
    {
        self->state = NULL;
        gWorld->brosFlags.bits.showButtons = 0;
    }
}

void shell_wait(struct Actor *self)
{
    self->state = shell_withdraw;
}

/* A bro has jumped on the shell again. It counts the bounces for the damage. */
s32 shell_contact_jump(struct Actor *body, struct Actor *other, s32 kind)
{
    s32 result;
    s32 speed;

    result = jump_contact_check(body, other, kind);
    if (result != 0)
    {
        return result;
    }
    if (other->part->id == PART_ID_MARIO)
    {
        body->vy = SHELL_TO_MARIO;
    }
    else
    {
        body->vy = SHELL_TO_LUIGI;
    }
    if (other->baseX < body->baseX)
    {
        body->state = shell_kick_at_enemy;
    }
    else
    {
        /* the limit has no effect here */
        speed = body->vx + SHELL_SPEED_STEP;
        if (speed > SHELL_SPEED_MAX)
            speed = SHELL_SPEED_MAX;
        path_set_speed(body, body->vx + SHELL_SPEED_STEP);
    }
    body->work.vars[3]++;
    body->mode.bits.hold = 0;
    return -2;
}

s32 shell_contact_hurt(struct Actor *body, struct Actor *partner, s32 kind)
{
    enemy_attack_hit(body, partner, kind);
    effect_spawn_at(0x1CF9, POS_PX(body), body);
    return 0;
}

void shell_withdraw(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, 8, 0, 0);
        self->state = shell_spin;
    }
}

void shell_spin(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        ACTOR_PLAY_LOOP(self, 9, 0);
        self->state = shell_spin_wait;
    }
}

void shell_spin_wait(struct Actor *self)
{
}

/* A bro says thanks for something that heals. */
#define BRO_SAY_THANKS(bro)             \
    if (bro->part->id == PART_ID_MARIO) \
        play_sound(0xEB, -1);           \
    if (bro->part->id == PART_ID_LUIGI) \
    {                                   \
        play_sound(0xFD, -1);           \
    }

/* A helping for the target, and one for the other bro, too, if the item is for both. The one who is served first
 * comes last in the chain. */
#define ITEM_SERVE(self, target, mario, luigi, picture) \
    for (served = 0; served < 2; served++)              \
    {                                                   \
        food = actor_spawn_child(self, picture, NULL);  \
        food->showFlags.bits.shadow = 1;                \
        food->posX += 0x1000;                           \
        food->baseX = food->posX;                       \
        food->baseY = food->posY;                       \
        food->posZ += 0x1000;                           \
        food->baseZ = food->posZ;                       \
        if (gWorld->usedItem->forBoth == 0)             \
            break;                                      \
        target = (target == mario) ? luigi : mario;     \
        self->target = target;                          \
        if (target->mode.bits.side != SIDE_HERO)        \
            break;                                      \
    }

/* The effect of an item, over the one who got it */
#define ITEM_SPAWN_EFFECT(effect, target) \
    effect_spawn_at(effect, target->posX / 0x100, target->posY / 0x100 + 2, target->posZ / 0x100 - 2, target)

/* The food flies on to the head of the one who eats it. */
static inline void food_jump_to(struct Actor *food, struct Actor *eater, struct Actor *target)
{
    s32 aimX = AIM_X(eater) + 4;
    s32 aimY = AIM_Y(eater);
    s32 top;

    path_set_end(food, aimX, aimY, AIM_Z(eater) - 8, -1);
    if (eater == &eater->part->body)
        top = eater->ofsZ;
    else
    {
        actor_load_touch_box(eater, 0);
        top = eater->boxMaxZ;
    }
    top += target->baseZ / 0x100;
    top += DIV(0x640, top * top / 64 + 0x28);
    food->arcHeight = top;
    path_set_jump_speed(food, 0x480);
}

/* Food in the air goes on to its eater (Actor.target). */
#define FOOD_FLY_ON(self, food, eater)       \
    if (self == eater)                       \
    {                                        \
        if (ACTOR_ACTIVE(food))              \
            food_jump_to(food, self, eater); \
    }                                        \
    else if (ACTOR_ACTIVE(food))             \
    food_jump_to(food, eater, eater)

/* Where a bro stands next to the one who is down, and where it stands else: `bro` tells whose place it is. */
#define BRO_PLACE_X(isMario) ((isMario) ? 0x36 : 0x28)
#define BRO_PLACE_Y(isMario) ((isMario) ? 0x5C : 0x7C)

u32 item_use_start(struct Actor *self)
{
    START_HERO_ATTACK(self, item_use_bros_go_home);
    return 1;
}

void item_use_bros_go_home(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Actor *luigi;
    u8 *modeA;

    do
    {
        marioPart = gWorld->slots[SLOT_MARIO];
        mario = &marioPart->body;
        luigi = &gWorld->slots[SLOT_LUIGI]->body;
        modeA = &mario->mode.byte;
        if ((*modeA & 6) != 2)
            goto hero_b;
    } while (0);
    HERO_WALK_HOME(mario, 0x200);
    do
    {
        if ((*modeA & 6) == 2 || (*modeA & 6) == 4)
        {
            HERO_REST_POSE(mario);
        }
        if ((*modeA & 6) == 2 || (*modeA & 6) == 4)
        {
            HERO_END_ACTION(mario);
        }
    } while (0);
hero_b:
    if (luigi->mode.bits.side == SIDE_HERO)
    {
        HERO_WALK_HOME(luigi, 0x200);
        HERO_REST_AND_END(luigi);
    }
    self->savedState = item_use_get_ready;
}

void item_use_get_ready(struct Actor *self)
{
    HERO_START_PATH(self, 8);
    self->state = item_use_choose;
}

void item_use_choose(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    const struct ItemEntry *item;

    path_advance_flagged(self);
    if (self->flags.motion.done)
    {
        item = gWorld->usedItem;
        if (item->kind == ITEM_KIND_REVIVE)
        {
            revive_jump_to_bro(self);
        }
        else if (item->icon == 2)
        {
            item_open_drink(self);
        }
        else
        {
            BRO_PLAY(self, 0, LUIGI_ITEM_PICTURE);
            self->state = item_throw_food;
        }
    }
}

/* One helping for the target, or two for both bros, the last one in the chain first */
void item_throw_food(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct Actor *food;
    s32 served;
    s32 modeBits;

    if (self->sprite->flags.bits.animDone)
    {
        ITEM_SERVE(self, target, mario, luigi, FOOD_PICTURE + gWorld->usedItem->icon);

        switch (gWorld->usedItem->icon)
        {
        case 0xD:
        case 0xE:
            play_sound(0x128, -1);
            break;
        default:
            play_sound(0x128, -1);
            break;
        }

        if (gWorld->usedItem->forBoth != 0)
        {
            BRO_PLAY(self, 2, LUIGI_ITEM_PICTURE);
            target = (self == mario) ? luigi : mario;
            BRO_ANSWER(target, 9, LUIGI_ITEM_PICTURE);
        }
        else if (self == target)
        {
            BRO_PLAY(self, 2, LUIGI_ITEM_PICTURE);
        }
        else
        {
            BRO_PLAY(self, 5, LUIGI_ITEM_PICTURE);
            BRO_ANSWER(target, 9, LUIGI_ITEM_PICTURE);
        }
        modeBits = self->mode.byte & MODE_SIDE;
        if (modeBits == 2 || modeBits == 4)
        {
            START_PATH(self, 8);
        }
        self->state = item_throw_food_fly;
    }
}

void item_throw_food_fly(struct Actor *self)
{
    struct Actor *food;
    struct Actor *eater;
    s32 order;

    path_advance_flagged(self);
    if (self->flags.motion.done)
    {
        order = 0;
        for (food = self->child; food != NULL; food = food->child)
        {
            eater = food->target;
            FOOD_FLY_ON(self, food, eater);
            food->motionStart = MATH_ROUTINE(s32 (*)(s32, s32, s32), iwram_div)(
                food->motionStart << 14, 0x4000 - order++ * food->motionStart * 18, 1);
            food->state = item_food_arrive;
        }
        self->state = NULL;
    }
}

void item_food_arrive(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    path_step(self);
    if (self->flags.motion.done)
    {
        switch (gWorld->usedItem->icon)
        {
        case 0xD:
        case 0xE:
            play_sound(0x9F, -1);
            break;
        default:
            play_sound(0x9F, -1);
            break;
        }
        sprite_hide(self->sprite);
        BRO_ANSWER(target, 8, LUIGI_ITEM_PICTURE);
        self->state = item_take_effect;
    }
}

/* The target has eaten: heals it, or whatever else the item does. */
void item_take_effect(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    struct Actor *user;
    s32 points;

    if (target->sprite->flags.bits.animDone)
    {
        user = &self->part->body;
        HERO_PLAY_LOOP(user, -1, -1);

        if ((target->part->status & STATUS_NO_TURN) == 0)
        {
            switch (gWorld->usedItem->kind)
            {
            case ITEM_KIND_HEAL_HP:
            case ITEM_KIND_HEAL_BP:
            case ITEM_KIND_HEAL_HP_BP:
                BRO_SAY_THANKS(target);
                BRO_PLAY(target, 0xB, LUIGI_ITEM_PICTURE);
                break;
            case ITEM_KIND_CURE:
                BRO_SAY_THANKS(target);
                break;
            case ITEM_KIND_BATTLE_POW:
            case ITEM_KIND_BATTLE_DEF:
                play_sound(0x9C, -1);
                BRO_PLAY(target, 0xA, LUIGI_ITEM_PICTURE);
                break;
            default:
                break;
            }
        }

        ITEM_SPAWN_EFFECT(gItemEffects[gWorld->lastPick[LIST_ITEMS][~gWorld->active->id]], target);

        switch (gWorld->usedItem->kind)
        {
        case ITEM_KIND_HEAL_HP:
            points = points_restored(target->part->hp, target->part->maxHp, gWorld->usedItem->amount);
            heal_popup_spawn(points - target->part->hp, target->baseX / 0x100, target->baseY / 0x100,
                             target->ofsZ, 1);
            target->part->hp = points;
            break;
        case ITEM_KIND_CURE:
            status_end_poison(target->part);
            status_end_down(target->part);
            status_end_weight(target->part);
            status_end_pow_down(target->part);
            status_end_def_down(target->part);
            status_end_speed_down(target->part);
            status_end_sealed(target->part);
            break;
        case ITEM_KIND_HEAL_BP:
            points = points_restored(target->part->bp, target->part->maxBp, gWorld->usedItem->amount);
            heal_popup_spawn(points - target->part->bp, target->baseX / 0x100, target->baseY / 0x100,
                             target->ofsZ, 1);
            target->part->bp = points;
            break;
        case ITEM_KIND_HEAL_HP_BP:
            points = points_restored(target->part->bp, target->part->maxBp, gWorld->usedItem->amount);
            heal_popup_spawn(points - target->part->bp, target->baseX / 0x100 - 0xC,
                             target->baseY / 0x100 - 4, target->ofsZ, 1);
            target->part->bp = points;
            points = points_restored(target->part->hp, target->part->maxHp, gWorld->usedItem->amount);
            heal_popup_spawn(points - target->part->hp, target->baseX / 0x100 + 0xC,
                             target->baseY / 0x100 + 4, target->ofsZ, 1);
            target->part->hp = points;
            break;
        case ITEM_KIND_BATTLE_POW:
            ITEM_SPAWN_EFFECT(0xCB, target);
            status_change_pow(target->part, gWorld->usedItem->amount + 0x100, 200);
            status_try_heavy(target->part, 200);
            break;
        case ITEM_KIND_BATTLE_DEF:
            ITEM_SPAWN_EFFECT(0xCB, target);
            status_change_def(target->part, gWorld->usedItem->amount + 0x100, 200);
            status_try_light(target->part, 200);
            break;
        default:
            actor_release(self);
            break;
        }
        self->state = item_end;
    }
}

void revive_jump_to_bro(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    BRO_PLAY(self, 3, LUIGI_CHEER_PICTURE);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    path_set_end(self, BRO_PLACE_X(target == mario), BRO_PLACE_Y(target == mario), 0, 0x100);
    path_set_jump(self, 0x400, 0x28);
    play_sound(0x2B, -1);
    self->state = revive_land;
}

void revive_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    if (path_step(self) == 0)
    {
        BRO_PLAY(self, 4, LUIGI_REVIVE_PICTURE);
        PUT_AT_ACTOR(self, target);
        self->timer = 0x18;
        play_sound(0xAE, -1);
        self->state = revive_show_mushroom;
    }
}

void revive_give_mushroom(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (self->child->sprite->flags.bits.animDone)
    {
        play_sound(0x9F, -1);
        BRO_PLAY(self, 5, LUIGI_REVIVE_PICTURE);
        sprite_set_action(self->target, 1, self == mario ? LUIGI_REVIVE_PICTURE : MARIO_REVIVE_PICTURE, 0);
        self->target->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        sprite_set_action(self->child, 1, MUSHROOM_PICTURE, 0);
        self->child->state = revive_mushroom_eaten;
        self->state = revive_jump_home;
    }
}

void revive_jump_home(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (self->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        BRO_PLAY(self, 6, LUIGI_CHEER_PICTURE);
        self->posX = (self == mario) ? BRO_PLACE_X(0) << 8 : BRO_PLACE_X(1) << 8;
        self->baseX = self->posX;
        self->posY = (self == mario) ? BRO_PLACE_Y(0) << 8 : BRO_PLACE_Y(1) << 8;
        self->baseY = self->posY;
        path_set_end(self, BRO_PLACE_X(self == mario), BRO_PLACE_Y(self == mario), 0, 0x100);
        path_set_jump(self, 0x400, 0x28);
        self->state = revive_jump_home_wait;
    }
}

void revive_mushroom_eaten(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    if (self->sprite->flags.bits.animDone)
    {
        ITEM_SPAWN_EFFECT(gItemEffects[gWorld->lastPick[LIST_ITEMS][~gWorld->active->id]], target);
        ACTOR_PLAY_ONCE(target, 2, target == mario ? MARIO_REVIVE_PICTURE : LUIGI_REVIVE_PICTURE);
        actor_release(self);
        target->timer = 0x18;
        target->state = revive_stand_up;
    }
}

/* The bro takes its slot in the battle again. */
void revive_stand_up(struct Actor *self)
{
    struct Actor *mario;
    struct ActorPart *part;
    s32 hadTurn;
    s32 homeX;
    s32 homeY;
    s32 homeZ;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (self->timer > 0)
    {
        self->timer--;
        return;
    }
    part = self->part;
    if (gWorld->usedItem->amount == ITEM_AMOUNT_FULL)
    {
        part->hp = points_restored(part->hp, part->maxHp, gWorld->usedItem->amount);
        part->bp = points_restored(part->bp, part->maxBp, gWorld->usedItem->amount);
    }
    else
    {
        part->hp = points_restored(part->hp, part->maxHp, gWorld->usedItem->amount);
    }

    /* place_part_in_slot resets these */
    hadTurn = part->attackFlags.bits.hadTurn;
    homeX = part->homeX;
    homeY = part->homeY;
    homeZ = part->homeZ;
    place_part_in_slot(part->slot, part->id, BASE_PX(self), 0, 1);
    part->homeX = homeX;
    part->homeY = homeY;
    part->homeZ = homeZ;
    part->attackFlags.bits.hadTurn = hadTurn;

    gWorld->ko.bits.state = KO_NONE;
    play_sound(0x2B, -1);
    ACTOR_PLAY_ONCE(self, 5, -1);
    path_set_end(self, BRO_PLACE_X(self == mario), BRO_PLACE_Y(self == mario), 0, 0x100);
    path_set_jump(self, 0x300, 0x20);
    self->state = revive_bro_jump;
}

void item_pour_drink(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct Actor *food;
    struct Actor *tail;
    s32 served;

    if (self->sprite->flags.bits.animDone)
    {
        ITEM_SERVE(self, target, mario, luigi, 0);

        tail = self->child;
        while (tail->child != NULL)
        {
            tail = tail->child;
        }
        if (self == target)
        {
            BRO_PLAY(self, 3, LUIGI_ITEM_PICTURE);
            sprite_set_action(tail, 3, 0, 0);
            HERO_START_PATH(self, 0x18);
        }
        else
        {
            BRO_PLAY(self, 4, LUIGI_ITEM_PICTURE);
            BRO_ANSWER(target, 9, LUIGI_ITEM_PICTURE);
            sprite_set_action(tail, 4, 0, 0);
            HERO_START_PATH(self, 8);
        }
        self->state = item_throw_drink;
    }
}

void item_throw_drink(struct Actor *self)
{
    struct Actor *food;

    path_advance_flagged(self);
    if (self->flags.motion.done)
    {
        struct Actor *last = self->child;

        while (last->child != NULL)
        {
            last = last->child;
        }
        actor_release(last);
        play_sound(0xAE, -1);
        for (food = self->child; food != NULL; food = food->child)
        {
            struct Actor *eater = food->target;

            HERO_PLAY_ONCE(food, 1, gWorld->usedItem->icon + FOOD_PICTURE);
            FOOD_FLY_ON(self, food, eater);
            food->state = item_drink_arrive;
        }
        self->state = NULL;
    }
}

void item_drink_arrive(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_step(self);
    if (arc_mark_reached(self) && ACTOR_ACTIVE(self))
    {
        ACTOR_PLAY_ONCE(self, 2, 0);
    }
    if (self->flags.motion.done)
    {
        struct Actor *dataBody;

        play_sound(0x9F, -1);
        sprite_hide(self->sprite);
        dataBody = &self->part->body;
        HERO_PLAY_LOOP(dataBody, -1, -1);
        BRO_ANSWER(target, 8, LUIGI_ITEM_PICTURE);
        self->state = item_take_effect;
    }
}

void item_open_drink(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *marker;

    BRO_PLAY(self, 1, LUIGI_ITEM_PICTURE);
    marker = actor_spawn_child(self, 0, NULL);
    sprite_set_action(marker, 1, DRINK_PICTURE, 0);
    marker->showFlags.bits.shadow = 1;
    self->state = item_pour_drink;
}

void revive_bro_jump(struct Actor *self)
{
    path_step(self);
    if (self->baseZ >= self->posZ)
    {
        ACTOR_PLAY_ONCE(self, 6, -1);
        self->state = revive_bro_land;
    }
}

void revive_jump_home_wait(struct Actor *self)
{
    if (path_step(self) == 0)
    {
        sprite_set_action(self, -1, -1, 0);
        self->state = NULL;
    }
}

void revive_show_mushroom(struct Actor *self)
{
    if (self->timer > 0)
    {
        self->timer--;
    }
    else
    {
        actor_spawn_child(self, MUSHROOM_PICTURE, NULL);
        self->child->drawDepth = self->drawDepth - 1;
        sprite_set_action(self->child, 0, 0, 0);
        self->state = revive_give_mushroom;
    }
}

void item_end(struct Actor *self)
{
    struct Actor *target = self->target;

    if (target->sprite->flags.bits.animDone)
    {
        HERO_PLAY_LOOP(target, -1, -1);
        actor_release(self);
    }
}

void revive_bro_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (path_step(self) == 0)
    {
        ACTOR_PLAY_LOOP(self, 0, self == mario ? MARIO_STAND_PICTURE : LUIGI_STAND_PICTURE);
        self->timer = 0x3C;
        self->state = revive_cheer;
    }
}

void revive_cheer(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (self->timer > 0)
    {
        self->timer--;
    }
    else
    {
        sprite_set_action(mario, 7, MARIO_CHEER_PICTURE, 0);
        sprite_set_action(luigi, 7, LUIGI_CHEER_PICTURE, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        self->state = revive_cheer_mario;
    }
}

void revive_cheer_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (self->sprite->flags.bits.animDone)
    {
        play_sound(6, -1);
        ACTOR_PLAY_ONCE(mario, 8, MARIO_CHEER_PICTURE);
        self->state = revive_cheer_luigi;
    }
}

void revive_cheer_luigi(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(0x18, -1);
    ACTOR_PLAY_ONCE(luigi, 8, LUIGI_CHEER_PICTURE);
    self->state = revive_cheer_end;
}

void revive_cheer_end(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(mario, -1, -1, 0);
        sprite_set_action(luigi, -1, -1, 0);
        self->state = NULL;
    }
}
