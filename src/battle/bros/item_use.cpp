/* The use of an item in battle: drinks and food thrown to one bro or both, and the mushroom that revives a
 * bro. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/item_use.h"
#include "struct/party.h"
#include "battle/status.h"
#include "effect/battle_effects.h"
#include "menu/gear.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* From a picture of Mario to the same one of Luigi */
#define LUIGI_PICTURES (SPRITE_LUIGI_ITEM - SPRITE_MARIO_ITEM)

static void item_use_bros_go_home(struct Actor *self);
static void item_use_get_ready(struct Actor *self);
static void item_use_choose(struct Actor *self);
static void item_throw_food(struct Actor *self);
static void item_throw_food_fly(struct Actor *self);
static void item_food_arrive(struct Actor *self);
static void item_take_effect(struct Actor *self);
static void item_end(struct Actor *self);
static void revive_jump_to_bro(struct Actor *self);
static void revive_land(struct Actor *self);
static void revive_show_mushroom(struct Actor *self);
static void revive_give_mushroom(struct Actor *self);
static void revive_jump_home(struct Actor *self);
static void revive_jump_home_wait(struct Actor *self);
static void revive_mushroom_eaten(struct Actor *self);
static void revive_stand_up(struct Actor *self);
static void revive_bro_jump(struct Actor *self);
static void revive_bro_land(struct Actor *self);
static void revive_cheer(struct Actor *self);
static void revive_cheer_mario(struct Actor *self);
static void revive_cheer_luigi(struct Actor *self);
static void revive_cheer_end(struct Actor *self);
static void item_open_drink(struct Actor *self);
static void item_pour_drink(struct Actor *self);
static void item_throw_drink(struct Actor *self);
static void item_drink_arrive(struct Actor *self);

u32 item_use_start(struct Actor *self)
{
    struct BroStats *stats = gParty->bros - (self->part->id + 1);
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    self->part->damageScale = stats->jumpScale;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    luigi->target = target;
    mario->target = target;
    mario->attack = luigi->attack = self->attack;
    target->savedState = NULL;
    luigi->savedState = NULL;
    mario->savedState = NULL;
    target->motionSpeed = FIXED(1);
    luigi->motionSpeed = FIXED(1);
    mario->motionSpeed = FIXED(1);
    self->state = item_use_bros_go_home;
    luigi->count = 0;
    mario->count = 0;
    heroes_draw_in_front(target);

    return 1;
}

static void item_use_bros_go_home(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->side == SIDE_HERO)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *home = mario->part;
            path_set_end(mario, TO_PIXELS(home->homeX), TO_PIXELS(home->homeY), TO_PIXELS(home->homeZ), -1);
            path_set_speed(mario, FIXED(2));
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
            else
                sprite_set_action(mario, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

            mario->sprite->flipX =
                ((struct PathEnds *)&mario->targetX)->from >= ((struct PathEnds *)&mario->targetX)->to;
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->walk_to_end();
    }

    if (luigi->side == SIDE_HERO)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            struct ActorPart *home = luigi->part;
            path_set_end(luigi, TO_PIXELS(home->homeX), TO_PIXELS(home->homeY), TO_PIXELS(home->homeZ), -1);
            path_set_speed(luigi, FIXED(2));
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
            else
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

            luigi->sprite->flipX =
                ((struct PathEnds *)&luigi->targetX)->from >= ((struct PathEnds *)&luigi->targetX)->to;
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->walk_to_end();
    }

    self->savedState = item_use_get_ready;
}

static void item_use_get_ready(struct Actor *self)
{
    self->path_start(8);

    self->state = item_use_choose;
}

static void item_use_choose(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    const struct ItemEntry *item;

    path_advance_flagged(self);
    if (self->arrived)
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
            if (self->side == SIDE_HERO)
            {
                s32 picture = SPRITE_LUIGI_ITEM;

                if (self == mario)
                    picture -= LUIGI_PICTURES;
                sprite_set_action(self, ITEM_HOLD_OUT, picture, 0);
                self->sprite->endMode = ANIM_HOLD_LAST;
            }

            self->state = item_throw_food;
        }
    }
}

/* The bro who gets something opens his mouth */
static void item_open_mouth(struct Actor *target, struct Actor *mario)
{
    if ((target->part->status & STATUS_NO_TURN) == 0 && target->side == SIDE_HERO)
    {
        s32 picture = SPRITE_LUIGI_ITEM;

        if (target == mario)
            picture -= LUIGI_PICTURES;
        sprite_set_action(target, ITEM_OPEN_MOUTH, picture, 0);
        target->sprite->endMode = ANIM_HOLD_LAST;
    }
}

/* One helping for the target, or two for both bros, the last one in the chain first */
static void item_throw_food(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct Actor *food;
    s32 served;

    if (self->sprite->animDone)
    {
        /* A helping for the target, and one for the other bro, too, if the item is for both. The one who is served first comes last in the chain. */
        for (served = 0; served < 2; served++)
        {
            food = actor_spawn_child(self, SPRITE_ITEM + gWorld->usedItem->icon, NULL);
            food->shadow = 1;
            food->posX += FIXED(16);
            food->baseX = food->posX;
            food->baseY = food->posY;
            food->posZ += FIXED(16);
            food->baseZ = food->posZ;

            if (gWorld->usedItem->forBoth == 0)
                break;

            target = (target == mario) ? luigi : mario;
            self->target = target;
            if (target->side != SIDE_HERO)
                break;
        }

        switch (gWorld->usedItem->icon)
        {
        case 13:
        case 14:
            play_sound(SE_ITEM_THROWN, -1);
            break;
        default:
            play_sound(SE_ITEM_THROWN, -1);
            break;
        }

        if (gWorld->usedItem->forBoth != 0)
        {
            if (self->side == SIDE_HERO)
            {
                s32 picture = SPRITE_LUIGI_ITEM;

                if (self == mario)
                    picture -= LUIGI_PICTURES;
                sprite_set_action(self, ITEM_THROW_UP, picture, 0);
                self->sprite->endMode = ANIM_HOLD_LAST;
            }

            target = (self == mario) ? luigi : mario;

            item_open_mouth(target, mario);
        }
        else if (self == target)
        {
            if (self->side == SIDE_HERO)
            {
                s32 picture = SPRITE_LUIGI_ITEM;

                if (self == mario)
                    picture -= LUIGI_PICTURES;
                sprite_set_action(self, ITEM_THROW_UP, picture, 0);
                self->sprite->endMode = ANIM_HOLD_LAST;
            }
        }
        else
        {
            if (self->side == SIDE_HERO)
            {
                s32 picture = SPRITE_LUIGI_ITEM;

                if (self == mario)
                    picture -= LUIGI_PICTURES;
                sprite_set_action(self, ITEM_THROW_OVER, picture, 0);
                self->sprite->endMode = ANIM_HOLD_LAST;
            }

            item_open_mouth(target, mario);
        }

        target = self;
        target->path_start(8);

        self->state = item_throw_food_fly;
    }
}

static void item_throw_food_fly(struct Actor *self)
{
    struct Actor *food;
    struct Actor *eater;
    s32 order;

    path_advance_flagged(self);
    if (self->arrived)
    {
        order = 0;
        for (food = self->child; food != NULL; food = food->child)
        {
            eater = food->target;

            /* Food in the air goes on to its eater (Actor.target). */
            if (self == eater)
            {
                if (food->side == SIDE_HERO || food->side == SIDE_ENEMY)
                {
                    s32 aimX = TO_PIXELS(self->baseX) + self->ofsX + 4;
                    s32 aimY = TO_PIXELS(self->baseY) + self->ofsY;
                    path_set_end(food, aimX, aimY, TO_PIXELS(self->baseZ) + self->ofsZ - 8, -1);
                    path_set_height_over(food, eater, 40);
                    path_set_jump_speed(food, FIXED(4.5));
                }
            }
            else if (food->side == SIDE_HERO || food->side == SIDE_ENEMY)
            {
                s32 aimX = TO_PIXELS(eater->baseX) + eater->ofsX + 4;
                s32 aimY = TO_PIXELS(eater->baseY) + eater->ofsY;
                path_set_end(food, aimX, aimY, TO_PIXELS(eater->baseZ) + eater->ofsZ - 8, -1);
                path_set_height_over(food, eater, 40);
                path_set_jump_speed(food, FIXED(4.5));
            }

            food->motionStart = MATH_ROUTINE(s32 (*)(s32, s32, s32), iwram_div)(
                food->motionStart << 14, PATH_END - order++ * food->motionStart * 18, 1);
            food->state = item_food_arrive;
        }

        self->state = NULL;
    }
}

static void item_food_arrive(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;

    path_step(self);
    if (self->arrived)
    {
        switch (gWorld->usedItem->icon)
        {
        case 13:
        case 14:
            play_sound(SE_ITEM_CAUGHT, -1);
            break;
        default:
            play_sound(SE_ITEM_CAUGHT, -1);
            break;
        }

        sprite_hide(self->sprite);

        if ((target->part->status & STATUS_NO_TURN) == 0 && target->side == SIDE_HERO)
        {
            s32 picture = SPRITE_LUIGI_ITEM;

            if (target == mario)
                picture -= LUIGI_PICTURES;
            sprite_set_action(target, ITEM_CHEW, picture, 0);
            target->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = item_take_effect;
    }
}

/* The target has eaten: heals it, or whatever else the item does. */
static void item_take_effect(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    struct Actor *user;
    s32 points;

    if (target->sprite->animDone)
    {
        user = &self->part->body;
        if (user->side == SIDE_HERO || user->side == SIDE_ENEMY)
        {
            sprite_set_action(user, REST_ACTION, OWN_SPRITE, 0);
            user->sprite->endMode = ANIM_LOOP;
        }

        if ((target->part->status & STATUS_NO_TURN) == 0)
        {
            switch (gWorld->usedItem->kind)
            {
            case ITEM_KIND_HEAL_HP:
            case ITEM_KIND_HEAL_BP:
            case ITEM_KIND_HEAL_HP_BP:

                if (target->part->id == PART_ID_MARIO)
                    play_sound(SE_MARIO_THANKS, -1);
                if (target->part->id == PART_ID_LUIGI)
                {
                    play_sound(SE_LUIGI_THANKS, -1);
                }

                if (target->side == SIDE_HERO)
                {
                    s32 picture = SPRITE_LUIGI_ITEM;

                    if (target == mario)
                        picture -= LUIGI_PICTURES;
                    sprite_set_action(target, ITEM_FEEL_BETTER, picture, 0);
                    target->sprite->endMode = ANIM_HOLD_LAST;
                }

                break;

            case ITEM_KIND_CURE:

                if (target->part->id == PART_ID_MARIO)
                    play_sound(SE_MARIO_THANKS, -1);
                if (target->part->id == PART_ID_LUIGI)
                {
                    play_sound(SE_LUIGI_THANKS, -1);
                }

                break;

            case ITEM_KIND_BATTLE_POW:
            case ITEM_KIND_BATTLE_DEF:
                play_sound(SE_FIRE_BALL, -1);

                if (target->side == SIDE_HERO)
                {
                    s32 picture = SPRITE_LUIGI_ITEM;

                    if (target == mario)
                        picture -= LUIGI_PICTURES;
                    sprite_set_action(target, ITEM_FEEL_STRONG, picture, 0);
                    target->sprite->endMode = ANIM_HOLD_LAST;
                }

                break;

            default:
                break;
            }
        }

        effect_spawn_at(gItemEffects[gWorld->lastPick[LIST_ITEMS][~gWorld->active->id]],
                        TO_PIXELS(target->posX), TO_PIXELS(target->posY) + 2, TO_PIXELS(target->posZ) - 2,
                        target);

        switch (gWorld->usedItem->kind)
        {
        case ITEM_KIND_HEAL_HP:
            points = points_restored(target->part->hp, target->part->maxHp, gWorld->usedItem->amount);
            heal_popup_spawn(points - target->part->hp, TO_PIXELS(target->baseX), TO_PIXELS(target->baseY),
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
            heal_popup_spawn(points - target->part->bp, TO_PIXELS(target->baseX), TO_PIXELS(target->baseY),
                             target->ofsZ, 1);
            target->part->bp = points;
            break;

        case ITEM_KIND_HEAL_HP_BP:
            points = points_restored(target->part->bp, target->part->maxBp, gWorld->usedItem->amount);
            heal_popup_spawn(points - target->part->bp, TO_PIXELS(target->baseX) - 12,
                             TO_PIXELS(target->baseY) - 4, target->ofsZ, 1);
            target->part->bp = points;

            points = points_restored(target->part->hp, target->part->maxHp, gWorld->usedItem->amount);
            heal_popup_spawn(points - target->part->hp, TO_PIXELS(target->baseX) + 12,
                             TO_PIXELS(target->baseY) + 4, target->ofsZ, 1);
            target->part->hp = points;
            break;

        case ITEM_KIND_BATTLE_POW:
            effect_spawn_at(EFFECT_PEPPER, TO_PIXELS(target->posX), TO_PIXELS(target->posY) + 2,
                            TO_PIXELS(target->posZ) - 2, target);
            status_change_pow(target->part, gWorld->usedItem->amount + FIXED(1), 200);
            status_try_heavy(target->part, 200);
            break;

        case ITEM_KIND_BATTLE_DEF:
            effect_spawn_at(EFFECT_PEPPER, TO_PIXELS(target->posX), TO_PIXELS(target->posY) + 2,
                            TO_PIXELS(target->posZ) - 2, target);
            status_change_def(target->part, gWorld->usedItem->amount + FIXED(1), 200);
            status_try_light(target->part, 200);
            break;

        default:
            actor_release(self);
            break;
        }

        self->state = item_end;
    }
}

static void item_end(struct Actor *self)
{
    struct Actor *target = self->target;

    if (target->sprite->animDone)
    {
        if (target->side == SIDE_HERO || target->side == SIDE_ENEMY)
        {
            sprite_set_action(target, REST_ACTION, OWN_SPRITE, 0);
            target->sprite->endMode = ANIM_LOOP;
        }

        actor_release(self);
    }
}

static void revive_jump_to_bro(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    if (self->side == SIDE_HERO)
    {
        sprite_set_action(self, KO_HURRY_OVER, self == mario ? SPRITE_MARIO_KO : SPRITE_LUIGI_KO, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;
    }

    self->sprite->endMode = ANIM_HOLD_LAST;
    path_set_end(self, target == mario ? 54 : 40, target == mario ? 92 : 124, 0, FIXED(1));
    path_set_jump(self, PIXELS(4), 40);
    play_sound(SE_BRO_JUMP, -1);

    self->state = revive_land;
}

static void revive_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (path_step(self) == 0)
    {
        if (self->side == SIDE_HERO)
        {
            sprite_set_action(self, REVIVE_LAND, self == mario ? SPRITE_MARIO_REVIVE : SPRITE_LUIGI_REVIVE,
                              0);
            self->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->posX = target->posX;
        self->posY = target->posY;
        self->posZ = target->posZ;
        self->timer = 24;
        play_sound(SE_TAKE_HOLD, -1);

        self->state = revive_show_mushroom;
    }
}

static void revive_show_mushroom(struct Actor *self)
{
    if (self->timer > 0)
    {
        self->timer--;
    }
    else
    {
        actor_spawn_child(self, SPRITE_MUSHROOM, NULL);
        self->child->drawDepth = self->drawDepth - 1;
        sprite_set_action(self->child, MUSHROOM_SHOW, SAME_SPRITE, 0);
        self->state = revive_give_mushroom;
    }
}

static void revive_give_mushroom(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (self->child->sprite->animDone)
    {
        play_sound(SE_ITEM_CAUGHT, -1);

        if (self->side == SIDE_HERO)
        {
            s32 picture = SPRITE_LUIGI_REVIVE;

            if (self == mario)
                picture -= LUIGI_PICTURES;
            sprite_set_action(self, REVIVE_GIVE, picture, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;
        }

        sprite_set_action(self->target, REVIVE_OPEN_MOUTH,
                          self == mario ? SPRITE_LUIGI_REVIVE : SPRITE_MARIO_REVIVE, 0);
        self->target->sprite->endMode = ANIM_HOLD_LAST;

        sprite_set_action(self->child, MUSHROOM_DROP, SPRITE_MUSHROOM, 0);

        self->child->state = revive_mushroom_eaten;
        self->state = revive_jump_home;
    }
}

static void revive_jump_home(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (self->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (self->side == SIDE_HERO)
        {
            s32 picture = SPRITE_LUIGI_KO;

            if (self == mario)
                picture -= LUIGI_PICTURES;
            sprite_set_action(self, KO_JUMP_HOME, picture, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->posX = (self == mario) ? PIXELS(40) : PIXELS(54);
        self->baseX = self->posX;
        self->posY = (self == mario) ? PIXELS(124) : PIXELS(92);
        self->baseY = self->posY;
        path_set_end(self, self == mario ? 54 : 40, self == mario ? 92 : 124, 0, FIXED(1));
        path_set_jump(self, PIXELS(4), 40);

        self->state = revive_jump_home_wait;
    }
}

static void revive_jump_home_wait(struct Actor *self)
{
    if (path_step(self) == 0)
    {
        sprite_set_action(self, REST_ACTION, OWN_SPRITE, 0);
        self->state = NULL;
    }
}

static void revive_mushroom_eaten(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    if (self->sprite->animDone)
    {
        effect_spawn_at(gItemEffects[gWorld->lastPick[LIST_ITEMS][~gWorld->active->id]],
                        TO_PIXELS(target->posX), TO_PIXELS(target->posY) + 2, TO_PIXELS(target->posZ) - 2,
                        target);
        sprite_set_action(target, REVIVE_SWALLOW, target == mario ? SPRITE_MARIO_REVIVE : SPRITE_LUIGI_REVIVE,
                          0);
        target->sprite->endMode = ANIM_HOLD_LAST;

        actor_release(self);
        target->timer = 24;

        target->state = revive_stand_up;
    }
}

/* The bro takes its slot in the battle again. */
static void revive_stand_up(struct Actor *self)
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
    hadTurn = part->hadTurn;
    homeX = part->homeX;
    homeY = part->homeY;
    homeZ = part->homeZ;
    place_part_in_slot(part->slot, part->id, TO_PIXELS(self->baseX), TO_PIXELS(self->baseY),
                       TO_PIXELS(self->baseZ), 0, 1);

    part->homeX = homeX;
    part->homeY = homeY;
    part->homeZ = homeZ;
    part->hadTurn = hadTurn;

    gWorld->koState = KO_NONE;
    play_sound(SE_BRO_JUMP, -1);
    sprite_set_action(self, HERO_JUMP, OWN_SPRITE, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;

    path_set_end(self, self == mario ? 54 : 40, self == mario ? 92 : 124, 0, FIXED(1));
    path_set_jump(self, PIXELS(3), 32);

    self->state = revive_bro_jump;
}

static void revive_bro_jump(struct Actor *self)
{
    path_step(self);
    if (self->baseZ >= self->posZ)
    {
        sprite_set_action(self, HERO_FALL, OWN_SPRITE, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;

        self->state = revive_bro_land;
    }
}

static void revive_bro_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (path_step(self) == 0)
    {
        sprite_set_action(self, HERO_STAND, self == mario ? SPRITE_MARIO_WIN : SPRITE_LUIGI_WIN, 0);
        self->sprite->endMode = ANIM_LOOP;

        self->timer = 60;
        self->state = revive_cheer;
    }
}

static void revive_cheer(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (self->timer > 0)
    {
        self->timer--;
    }
    else
    {
        sprite_set_action(mario, KO_TIP_CAP, SPRITE_MARIO_KO, 0);
        sprite_set_action(luigi, KO_TIP_CAP, SPRITE_LUIGI_KO, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;
        self->state = revive_cheer_mario;
    }
}

static void revive_cheer_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (self->sprite->animDone)
    {
        play_sound(SE_MARIO_HERE, -1);
        sprite_set_action(mario, KO_WINK, SPRITE_MARIO_KO, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;

        self->state = revive_cheer_luigi;
    }
}

static void revive_cheer_luigi(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_LUIGI_REVIVED, -1);
    sprite_set_action(luigi, KO_WINK, SPRITE_LUIGI_KO, 0);
    luigi->sprite->endMode = ANIM_HOLD_LAST;

    self->state = revive_cheer_end;
}

static void revive_cheer_end(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (self->sprite->animDone)
    {
        sprite_set_action(mario, REST_ACTION, OWN_SPRITE, 0);
        sprite_set_action(luigi, REST_ACTION, OWN_SPRITE, 0);
        self->state = NULL;
    }
}

static void item_open_drink(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *marker;

    if (self->side == SIDE_HERO)
    {
        s32 picture = SPRITE_LUIGI_ITEM;

        if (self == mario)
            picture -= LUIGI_PICTURES;
        sprite_set_action(self, ITEM_HOLD_OUT_DRINK, picture, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;
    }

    marker = actor_spawn_child(self, 0, NULL);
    sprite_set_action(marker, DRINK_DRIP, SPRITE_DRINK, 0);
    marker->shadow = 1;

    self->state = item_pour_drink;
}

static void item_pour_drink(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct Actor *food;
    struct Actor *tail;
    s32 served;

    if (self->sprite->animDone)
    {
        /* A helping for the target, and one for the other bro, too, if the item is for both. The one who is served first comes last in the chain. */
        for (served = 0; served < 2; served++)
        {
            food = actor_spawn_child(self, 0, NULL);
            food->shadow = 1;
            food->posX += FIXED(16);
            food->baseX = food->posX;
            food->baseY = food->posY;
            food->posZ += FIXED(16);
            food->baseZ = food->posZ;

            if (gWorld->usedItem->forBoth == 0)
                break;

            target = (target == mario) ? luigi : mario;
            self->target = target;
            if (target->side != SIDE_HERO)
                break;
        }

        tail = self->child;
        while (tail->child != NULL)
            tail = tail->child;

        if (self == target)
        {
            if (self->side == SIDE_HERO)
            {
                s32 picture = SPRITE_LUIGI_ITEM;

                if (self == mario)
                    picture -= LUIGI_PICTURES;
                sprite_set_action(self, ITEM_POUR_UP, picture, 0);
                self->sprite->endMode = ANIM_HOLD_LAST;
            }

            sprite_set_action(tail, DRINK_POUR, SAME_SPRITE, 0);
            self->path_start(24);
        }
        else
        {
            if (self->side == SIDE_HERO)
            {
                s32 picture = SPRITE_LUIGI_ITEM;

                if (self == mario)
                    picture -= LUIGI_PICTURES;
                sprite_set_action(self, ITEM_POUR_OVER, picture, 0);
                self->sprite->endMode = ANIM_HOLD_LAST;
            }

            item_open_mouth(target, mario);

            sprite_set_action(tail, DRINK_POUR_OVER, SAME_SPRITE, 0);
            self->path_start(8);
        }

        self->state = item_throw_drink;
    }
}

static void item_throw_drink(struct Actor *self)
{
    struct Actor *food;

    path_advance_flagged(self);
    if (self->arrived)
    {
        struct Actor *last = self->child;

        while (last->child != NULL)
            last = last->child;

        actor_release(last);
        play_sound(SE_TAKE_HOLD, -1);

        for (food = self->child; food != NULL; food = food->child)
        {
            struct Actor *eater = food->target;

            if (food->side == SIDE_HERO || food->side == SIDE_ENEMY)
            {
                sprite_set_action(food, ITEM_PICTURE_DROP_RISES, gWorld->usedItem->icon + SPRITE_ITEM, 0);
                food->sprite->endMode = ANIM_HOLD_LAST;
            }

            /* Food in the air goes on to its eater (Actor.target). */
            if (self == eater)
            {
                if (food->side == SIDE_HERO || food->side == SIDE_ENEMY)
                {
                    s32 aimX = TO_PIXELS(self->baseX) + self->ofsX + 4;
                    s32 aimY = TO_PIXELS(self->baseY) + self->ofsY;
                    path_set_end(food, aimX, aimY, TO_PIXELS(self->baseZ) + self->ofsZ - 8, -1);
                    path_set_height_over(food, eater, 40);
                    path_set_jump_speed(food, FIXED(4.5));
                }
            }
            else if (food->side == SIDE_HERO || food->side == SIDE_ENEMY)
            {
                s32 aimX = TO_PIXELS(eater->baseX) + eater->ofsX + 4;
                s32 aimY = TO_PIXELS(eater->baseY) + eater->ofsY;
                path_set_end(food, aimX, aimY, TO_PIXELS(eater->baseZ) + eater->ofsZ - 8, -1);
                path_set_height_over(food, eater, 40);
                path_set_jump_speed(food, FIXED(4.5));
            }

            food->state = item_drink_arrive;
        }

        self->state = NULL;
    }
}

static void item_drink_arrive(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_step(self);
    s32 whole = self->dhStep;
    s32 rise = self->ground;
    if (self->step_reached_at(DIV(rise << 14, whole)) &&
        (self->side == SIDE_HERO || self->side == SIDE_ENEMY))
    {
        sprite_set_action(self, ITEM_PICTURE_DROP_FALLS, SAME_SPRITE, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (self->arrived)
    {
        struct Actor *dataBody;

        play_sound(SE_ITEM_CAUGHT, -1);
        sprite_hide(self->sprite);
        dataBody = &self->part->body;
        if (dataBody->side == SIDE_HERO || dataBody->side == SIDE_ENEMY)
        {
            sprite_set_action(dataBody, REST_ACTION, OWN_SPRITE, 0);
            dataBody->sprite->endMode = ANIM_LOOP;
        }

        if ((target->part->status & STATUS_NO_TURN) == 0 && target->side == SIDE_HERO)
        {
            s32 picture = SPRITE_LUIGI_ITEM;

            if (target == mario)
                picture -= LUIGI_PICTURES;
            sprite_set_action(target, ITEM_CHEW, picture, 0);
            target->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = item_take_effect;
    }
}
