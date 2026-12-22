/* The advanced form of Thunder Bros. (pair_tracked.c): Mario steps aside and bats the glowing Luigi at the
 * target with his hammer (A). When Luigi strikes it in time (B) it is blown off its place, else he slides
 * through under it and only tosses it up. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sys.h"
#include "system/ram_routines.h"
#include "actor/owner_moves.h"
#include "gfx/sprite_objects.h"
#include "hero/object_states.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/thunder_moves.h"
#include "hero/timed_press.h"
#include "actor/actor_inline.h"

void thunder_adv_start(struct Actor *self)
{
    struct Actor *mario;

    gWorld->mode.bits.advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(mario) - 0x1E, AIM_Y(mario), 0, -1);
        path_set_speed(mario, 0x300);
    }
    HERO_REST(mario);
    mario->sprite->oam.bits.flipX = 0;
    HERO_END(mario);
    self->state = thunder_adv_luigi_lands;
}

void thunder_adv_wait_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == 0)
    {
        play_sound(0x2E, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            luigi->motionStart = DIV(PATH_END, 0x20);
            luigi->progress = 0; /* 0 */
            luigi->flags.bits.absTarget = 0;
        }
        HERO_PLAY_ONCE(mario, 0, SPRITE_MARIO_HAMMER);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = thunder_adv_swing;
    }
}

void thunder_adv_swing(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressStart;
    s32 pressEnd;
    s32 perFrame;
    s32 slowStart;
    s32 goOnFrom;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = 0x4000;
    pressEnd = PATH_END;
    path_advance_flagged(luigi);
    perFrame = luigi->motionStart;
    slowStart = pressStart - perFrame * 14;
    pressStart -= perFrame * 12;
    goOnFrom = pressStart;

    if (luigi->progress < pressEnd)
    {
        luigi->flags.bits.absTarget = 0;
    }
    do
    {
        if (TIMING_RESULT(luigi) != TIMING_PENDING)
            break;

        PRESS_SLOW_DOWN(luigi, slowStart, 30, mario, luigi, target);

        PRESS_WINDOW(luigi, pressStart, pressEnd, mario, A_BUTTON, -8, -0x24, 1, 0x2E, -8, mario, luigi,
                     target);
    } while (0);

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, pressEnd, mario, A_BUTTON, 0x2E, -8, mario, luigi, target);
    }
    ON_GOOD_PRESS(luigi, goOnFrom, pressEnd, thunder_adv_bat)

    if (step_reached(luigi, pressStart) && ACTOR_ACTIVE(mario))
    {
        ACTOR_PLAY_LOOP(mario, 1, SPRITE_MARIO_HAMMER);
    }

    if (!luigi->flags.motion.done)
        return;

    play_sound(0xAF, -1);
    HERO_PLAY_ONCE(mario, 3, SPRITE_MARIO_HAMMER);
    HERO_START_PATH(luigi, 6);
    self->state = thunder_adv_weak_start;
}

void thunder_adv_weak_start(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x11F, -1);
        THUNDER_PLAY_LOOP(luigi, 0xE);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) - 10, AIM_Y(target), 0, -1);
            path_set_speed(luigi, 0x300);
        }
        self->state = thunder_adv_weak_hit;
    }
}

void thunder_adv_weak_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    PUT_AT_ACTOR(luigi->child, luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x55, -1);
        actor_release(luigi->child);
        SET_HIT_STATUS(luigi, 0, 0xE6);
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_THUNDER | HIT_PIERCES |
                           HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
        luigi->count++;
        SPAWN_HIT_EFFECT_AT(0x6C4, target, 0, 0);
        THUNDER_PLAY_ONCE(luigi, 0xF);
        self->state = thunder_adv_weak_wait;
    }
}

void thunder_adv_weak_wait(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_START_PATH(luigi, 0x10);
        self->state = thunder_adv_weak_return;
    }
}

void thunder_adv_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x53, -1);
        BROS_RETURN_HOME(mario, luigi, 0x400);
    }
}

void thunder_adv_bat(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    effect_spawn_at(0x2FE6, POS_PX(self), self);
    HERO_PLAY_ONCE(mario, 2, SPRITE_MARIO_HAMMER);
    THUNDER_PLAY_ONCE(luigi, 0xC);
    luigi->child->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = thunder_adv_bat_wait;
}

void thunder_adv_bat_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_STAND(mario);
        HERO_START_PATH(luigi, 10);
        self->state = thunder_adv_launch;
    }
}

void thunder_adv_launch(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 x;
    s32 y;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x41, -1);
        THUNDER_PLAY_LOOP(luigi, 0xD);
        if (ACTOR_ACTIVE(luigi))
        {
            x = target->baseX / 0x100;
            x += target->ofsX;
            y = target->baseY / 0x100;
            y += target->ofsY;
            path_set_end(luigi, x, y, 0, -1);
            path_set_speed(luigi, 0x300);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = thunder_adv_fly;
    }
}

void thunder_adv_fly(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    struct Actor *child;
    s32 pressEnd;
    s32 pressStart;
    s32 perFrame;
    s32 slowStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pressStart = PATH_END;
    path_step(luigi);
    child = luigi->child;
    PUT_AT_ACTOR(child, luigi);
    perFrame = luigi->motionStart;
    slowStart = pressEnd - perFrame * 4;
    pressEnd += perFrame * 10;

    if (luigi->progress < pressEnd)
    {
        luigi->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, slowStart, 25, mario, luigi, target);
        PRESS_WINDOW(luigi, pressStart, pressEnd, luigi, B_BUTTON, 0x18, 0, 2, 0x2E, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, pressEnd, luigi, B_BUTTON, 0x2E, 0, mario, luigi, target);
    }
    ON_GOOD_PRESS(luigi, pressStart, pressEnd, thunder_adv_blast)

    if (!luigi->flags.motion.done)
        return;

    play_sound(0x9B, -1);
    if (target->baseZ == 0 && ACTOR_ACTIVE(target))
        target->state = thunder_adv_enemy_tossed;
    THUNDER_PLAY_ONCE(luigi, 0x12);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    HERO_START_PATH(luigi, 8);
    target->work.partner.joined = 1;
    self->state = thunder_adv_toss_rise;
}

/* sprite_set_action arguments for a hero standing still, without and with a pose. */
extern u8 gRoom149Layer0[];

/* Luigi rises under the target and tosses it up as soon as he reaches it. */
void thunder_adv_toss_rise(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    if (target->work.partner.joined != 0 && (target->baseZ << 6) < luigi->ofsZ * luigi->progress &&
        ACTOR_ACTIVE(target))
    {
        target->state = thunder_adv_enemy_tossed;
    }
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) - 24, AIM_Y(target), 0, -1);
            luigi->arcHeight = 0x20; /* arc height */
            path_set_jump_speed(luigi, 0x600);
        }
        THUNDER_PLAY_ONCE(luigi, 0x13);
        self->state = thunder_adv_toss_fly;
    }
}

void thunder_adv_toss_fly(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    PUT_AT_ACTOR(luigi->child, luigi);
    if (target->work.partner.joined != 0 && target->baseZ < luigi->posZ + luigi->ofsZ && ACTOR_ACTIVE(target))
    {
        target->state = thunder_adv_enemy_tossed;
    }
    if (luigi->flags.motion.done)
    {
        play_sound(0x65, -1);
        HERO_PLAY_ONCE(luigi, 0, SPRITE_LUIGI_STUMBLE);
        self->state = thunder_adv_toss_return;
    }
}

void thunder_adv_toss_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    s16 *facing;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.bits.animDone)
    {
        actor_release(luigi->child);
        play_sound(0x53, -1);

        HERO_GO_HOME(mario, 0x400);
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_REST(mario);
            mario->sprite->oam.bits.flipX = (facing = (s16 *)&mario->targetX)[0] >= facing[1];
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        HERO_END(mario);

        HERO_GO_HOME(luigi, 0x400);
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_REST(luigi);
            luigi->sprite->oam.bits.flipX = (facing = (s16 *)&luigi->targetX)[0] >= facing[1];
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        HERO_END(luigi);
    }
}

/* The state of the target: it gets the hit and flies back to its place. An enemy that hammers can't hit stays
 * where it is. */
void thunder_adv_enemy_tossed(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *hitObj = self;
    struct ActorPart *part;
    struct ActorPart *head;

    if (self->part->template->reaction.byte & REACTION_AVOIDS_HAMMER)
    {
        self->state = NULL;
        return;
    }
    self->part->battleFlags.bits.bit3 = 1;
    self->part->battleFlags.bits.staysUp = 1;
    SET_HIT_STATUS(luigi, 0x46, 0xCC);
    bro_attack_hit(luigi, self, 0, 0,
                   HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(5) | HIT_THUNDER | HIT_PIERCES |
                       HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
    luigi->count++;
    SPAWN_HIT_EFFECT_AT(0x6C4, self, 0, 0);
    self->work.partner.joined = 0;
    head = self->part;
    if (head->link != NULL)
    {
        struct ActorPart *root;
        self->state = NULL;
        root = head;
        while (!root->template->status.bits.mainPart)
        {
            root = root->link;
        }
        self = &root->body;
        root->body.motionSpeed = hitObj->motionSpeed;
    }
    self->target = hitObj;
    if (ACTOR_ACTIVE(self))
    {
        part = self->part;
        path_set_end(self, HOME_PX(part), -1);
        SET_JUMP_ARC(self, self->part->homeZ / 0x100 + 0x30, 0x600);
    }
    self->state = thunder_adv_tossed_land;
}

void thunder_adv_blast(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    play_sound(0x15E, -1);
    actor_release(luigi->child);
    if (ACTOR_ACTIVE(target))
    {
        target->state = thunder_adv_enemy_blasted;
    }
    effect_spawn_at(0x6AF, POS_PX(luigi), luigi);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    THUNDER_PLAY_ONCE(luigi, 0x10);
    self->state = thunder_adv_blast_hop;
}

void thunder_adv_blast_hop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        THUNDER_PLAY_ONCE(luigi, 0x11);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 24, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, 0x30, 0x600);
        }
        self->state = thunder_adv_blast_land;
    }
}

void thunder_adv_blast_land(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(luigi), luigi);
        HERO_ACT_ONCE(luigi, HERO_LAND);
        luigi->sprite->oam.bits.flipX = 1;
        self->state = thunder_adv_blast_return;
    }
}

void thunder_adv_blast_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    s16 *span;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);

        HERO_GO_HOME(mario, 0x400);
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_REST(mario);
            mario->sprite->oam.bits.flipX = (span = (s16 *)&mario->targetX)[0] >= span[1];
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        HERO_END(mario);

        HERO_GO_HOME(luigi, 0x400);
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_REST(luigi);
            luigi->sprite->oam.bits.flipX = (span = (s16 *)&luigi->targetX)[0] >= span[1];
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        HERO_END(luigi);
    }
}

void thunder_adv_enemy_blasted(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *hitObj = self;
    struct ActorPart *part;

    if (self->part->template->reaction.byte & REACTION_AVOIDS_HAMMER)
    {
        SET_HIT_STATUS(luigi, 0x48, 0xF3);
        bro_attack_hit(luigi, self, 0, 0,
                       HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(6) | HIT_THUNDER | HIT_PIERCES |
                           HIT_REACHES | HIT_LOWERS_POW | HIT_POPUP_ON_GROUND);
        luigi->count++;
        SPAWN_HIT_EFFECT_AT(0x6C4, self, 0, 0);
        self->state = NULL;
        return;
    }
    self->part->battleFlags.bits.staysUp = 1;
    SET_HIT_STATUS(luigi, 0x48, 0xF3);
    bro_attack_hit(luigi, self, 0, 0,
                   HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(6) | HIT_THUNDER | HIT_PIERCES |
                       HIT_REACHES | HIT_LOWERS_POW | HIT_POPUP_ON_GROUND);
    luigi->count++;
    SPAWN_HIT_EFFECT_AT(0x6C4, self, 0, 0);

    if (self->part->link != NULL)
    {
        struct ActorPart *walk;
        self->state = NULL;
        walk = self->part;
        while (!walk->template->status.bits.mainPart)
        {
            walk = walk->link;
        }
        self = &walk->body;
        walk->body.motionSpeed = hitObj->motionSpeed;
    }
    self->target = hitObj;
    if (ACTOR_ACTIVE(self))
    {
        part = self->part;
        path_set_end(self, HOME_PX(part), -1);
        SET_JUMP_ARC(self, self->part->homeZ / 0x100 + 0x40, 0x580);
    }
    self->state = thunder_adv_blasted_land;
}

void thunder_adv_blasted_land(struct Actor *self)
{
    struct Actor *target = self->target;
    path_step(self);
    if (self->flags.motion.done)
    {
        play_sound(0x2E, -1);
        self->state = NULL;
        target->part->battleFlags.bits.staysUp = 0;
        if (target->part->hp == 0)
        {
            enemy_defeat(target);
        }
        else
        {
            target->state = NULL;
        }
    }
}

void thunder_adv_tossed_land(struct Actor *self)
{
    struct Actor *target = self->target;

    path_step(self);
    if (self->flags.motion.done)
    {
        play_sound(0x2E, -1);
        self->state = NULL;
        target->part->battleFlags.bits.staysUp = 0;
        if (target->part->hp == 0)
        {
            enemy_defeat(target);
        }
        else
        {
            target->state = NULL;
        }
    }
}
