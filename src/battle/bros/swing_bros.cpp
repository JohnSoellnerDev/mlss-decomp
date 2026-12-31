/* Swing Bros. (gMarioBrosAttacks[1]): Luigi runs to Mario, who grabs him (A) and swings him round while A is
 * held; letting go throws him at the marked enemy, and B on arrival makes it a good hit. In the advanced
 * form Mario jumps after him, and both drop on the target and squash it. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_map.h"
#include "battle/battle_sprites.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/swing_bros.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/menu_sound.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/sound.h"

enum MashWork
{
    MASH_PRESSES,
    MASH_BUTTON, /* the next one to press, A and B in turn */
    MASH_LANDED = 3
};

/* the enemies a bros attack hits one after the other */
enum QueueWork
{
    QUEUE_NEXT, /* World.slots index, -1: none */
    QUEUE_TURNS,
    QUEUE_TOO_SOON, /* letting go of the button now makes a bad throw */
    QUEUE_FRAMES    /* 8.8, until that changes */
};

#define EFFECT_SWING_TURN 0x2FBA

static void swing_bros_line_up(struct Actor *self);
static void swing_bros_mario_arrive(struct Actor *self);
static void swing_bros_wait_luigi(struct Actor *self);
static void swing_bros_get_ready(struct Actor *self);
static void swing_bros_luigi_run(struct Actor *self);
static void swing_bros_grab(struct Actor *self);
static void swing_bros_missed_fall(struct Actor *self);
static void swing_bros_missed_fly(struct Actor *self);
static void swing_bros_missed_aim(struct Actor *self);
static void swing_bros_missed_hop(struct Actor *self);
static void swing_bros_missed_hit(struct Actor *self);
static void swing_bros_missed_recoil(struct Actor *self);
static void swing_bros_missed_return(struct Actor *self);
static void swing_bros_spin_start(struct Actor *self);
static void swing_bros_spin_slow(struct Actor *self);
static void swing_bros_spin_medium(struct Actor *self);
static void swing_bros_spin_fast(struct Actor *self);
static void swing_bros_slip_throw(struct Actor *self);
static void swing_bros_slip_aim(struct Actor *self);
static void swing_bros_slip_hop(struct Actor *self);
static void swing_bros_slip_hit(struct Actor *self);
static void swing_bros_throw_slow(struct Actor *self);
static void swing_bros_fly_slow(struct Actor *self);
static void swing_bros_weak_hit(struct Actor *self);
static void swing_bros_good_hit(struct Actor *self);
static void swing_bros_throw_medium(struct Actor *self);
static void swing_bros_fly_medium(struct Actor *self);
static void swing_bros_throw_fast(struct Actor *self);
static void swing_bros_fly_fast(struct Actor *self);
static void swing_bros_weak_bounce(struct Actor *self);
static void swing_bros_weak_land(struct Actor *self);
static void swing_bros_weak_return(struct Actor *self);
static void swing_adv_jump(struct Actor *self);
static void swing_adv_grab(struct Actor *self);
static void swing_adv_grab_start(struct Actor *self);
static void swing_adv_whirl(struct Actor *self);
static void swing_adv_catch(struct Actor *self);
static void swing_adv_hover(struct Actor *self);
static void swing_adv_drop(struct Actor *self);
static void swing_adv_squash(struct Actor *self);
static void swing_adv_weak_hit(struct Actor *self);
static void swing_adv_weak_bounce(struct Actor *self);
static void swing_adv_weak_return(struct Actor *self);
static void swing_adv_shake_start(struct Actor *self);
static void swing_adv_shake(struct Actor *self);
static void swing_adv_good_bounce(struct Actor *self);
static void swing_adv_good_return(struct Actor *self);
static void swing_item_jump(struct Actor *self);
static void swing_item_fly(struct Actor *self);
static void swing_item_end(struct Actor *self);

u32 swing_bros_start(struct Actor *self)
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
    target->motionSpeed = 0x100;
    luigi->motionSpeed = 0x100;
    mario->motionSpeed = 0x100;
    self->state = swing_bros_line_up;
    luigi->count = 0;
    mario->count = 0;
    heroes_draw_in_front(target);

    return 1;
}

static void swing_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->brosMove = BROS_SWING;
    gWorld->advance = ((gParty->bros[PARTY_MARIO].hintJump >> 1) & 1) +
                      ((gParty->bros[PARTY_MARIO].advancedJump >> 1) & 1) * 2;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(SE_BRO_HURRY, -1);

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        path_set_end_on_screen(luigi, 80, 110, 0);
        path_set_speed(luigi, 0x200);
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

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end_on_screen(mario, 40, 110, 0);
        path_set_speed(mario, 0x200);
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

    self->state = swing_bros_mario_arrive;
}

static void swing_bros_mario_arrive(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HERO_STAND, OWN_SPRITE, 0);
            mario->sprite->flipX = 0;
            mario->sprite->endMode = ANIM_LOOP;
        }

        self->state = swing_bros_wait_luigi;
    }
}

static void swing_bros_wait_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == NULL)
    {
        mario->path_start(16);

        self->state = swing_bros_get_ready;
    }
}

static void swing_bros_get_ready(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);
    if (mario->arrived)
    {
        play_sound(SE_LANDING, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_SWING_REACH, SPRITE_MARIO_SWING, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_SWING_LEAP, SPRITE_LUIGI_SWING, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = swing_bros_luigi_run;
    }
}

static void swing_bros_luigi_run(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, mario->baseX / ONE_PIXEL + mario->ofsX + 12,
                         mario->baseY / ONE_PIXEL + mario->ofsY, mario->baseZ / ONE_PIXEL, -1);
            path_set_speed(luigi, 0x200);
        }

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = swing_bros_grab;
    }
}

/* Luigi runs up to Mario; without A in time he runs past him. */
static void swing_bros_grab(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;

    path_step(luigi);
    perFrame = luigi->motionStart;
    slowStart = pressEnd + perFrame * -7;
    pressStart = pressEnd - perFrame * 6;
    pressEnd += perFrame * 4;

    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    if (((luigi->timing >> 12) & 0xF) == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 40);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 0, -40, BUTTON_HOLD);
            if ((gSys.keys[1].pressed & A_BUTTON) != 0)
            {
                battle_word_show(WORD_OK, mario, 24, -24);
                luigi->timing = (luigi->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }

        if (luigi->timing >> 12 == TIMING_PENDING)
        {
            if (luigi->step_reached(pressEnd))
            {
                gWorld->pressDone |= A_BUTTON;

                luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                body_speed_slow(mario, luigi, target, 100);

                bros_undim_background();
                hero_hide_button(mario);
            }
            else if (luigi->progress <= pressEnd)
            {
                if ((gSys.keys[1].pressed & A_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
                {
                    gWorld->pressDone |= A_BUTTON;

                    if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                    {
                        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                        body_speed_slow(mario, luigi, target, 100);

                        bros_undim_background();
                        hero_hide_button(mario);
                        battle_word_show(WORD_MISS, mario, 24, -24);
                    }
                }
            }
        }
    }

    s32 result = luigi->timing >> 12;

    if (result != TIMING_PENDING && luigi->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = swing_bros_spin_start;
        self->state(self);

        return;
    }

    if (!luigi->arrived)
        return;

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_SWING_MISS, SPRITE_MARIO_SWING, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_SWING_CRASH, SPRITE_LUIGI_SWING, 0);
        luigi->sprite->endMode = ANIM_LOOP;
    }

    self->state = swing_bros_missed_fall;
}

/* Mario did not grab Luigi, who stumbles out of the picture ... */
static void swing_bros_missed_fall(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        luigi->baseX = luigi->posX = luigi->posX - 16 * ONE_PIXEL;

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_SWING_SIT_DAZED, SPRITE_LUIGI_SWING, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            s32 spriteOfsY = luigi->sprite->y;

            path_set_end_on_screen(luigi, -24, spriteOfsY, 0);

            u16 peak = 40;

            luigi->arcHeight = peak;
            path_set_jump_speed(luigi, 0x600);
        }

        self->state = swing_bros_missed_fly;
    }
}

/* Off the screen on the left Luigi comes back in from the right. */
static void swing_bros_missed_fly(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    if (luigi->arrived)
    {
        effect_spawn_at(EFFECT_BOUNCE, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                        luigi->posZ / ONE_PIXEL, luigi);
        play_sound(SE_HOP, -1);
        luigi->posX += 288 * ONE_PIXEL;
        luigi->baseX = luigi->posX;
        luigi->baseY = luigi->posY = target->posY;

        self->state = swing_bros_missed_aim;
    }
}

/* ... and hops at the target from the other side, 30 px at a time. */
static void swing_bros_missed_aim(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if ((target->posX - luigi->posX) / 16 < -720)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->baseX / ONE_PIXEL + luigi->ofsX - 30,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY, 0, -1);

            u16 peak = 40;

            luigi->arcHeight = peak;
            path_set_jump_speed(luigi, 0x600);
        }

        luigi->work[0] = 1;
    }
    else
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX,
                         target->baseY / ONE_PIXEL + target->ofsY, target->baseZ / ONE_PIXEL + target->ofsZ,
                         -1);

            u16 peak = 40;

            luigi->arcHeight = peak;
            path_set_jump_speed(luigi, 0x600);
        }

        luigi->work[0] = 0;
    }

    self->state = swing_bros_missed_hop;
}

static void swing_bros_missed_hop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    u32 result;

    path_step(luigi);
    if (luigi->arrived)
    {
        if (luigi->work[0] != 0)
        {
            effect_spawn_at(EFFECT_BOUNCE, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                            luigi->posZ / ONE_PIXEL, luigi);
            play_sound(SE_HOP, -1);
            if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
                self->state = swing_bros_missed_aim;
        }
        else
        {
            play_sound(SE_HIT, -1);

            luigi->statusArg = 0;
            luigi->statusExtra = 0x100;

            result = bro_attack_hit(luigi, target, 0, 0,
                                    HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | (0 << 8) |
                                        HIT_AS_JUMP | HIT_REACHES | HIT_POPUP_ON_BODY);
            luigi->count++;

            if (result == ATTACK_ON_SPIKES)
            {
                hero_start_return(luigi);
            }
            else
            {
                if (target->part->hp > 0 || target->part->staysUp)
                {
                    s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
                    s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;
                    s32 aimZ = target->baseZ / ONE_PIXEL + target->ofsZ;

                    effect_spawn_at(EFFECT_WEAK_HIT, aimX, aimY, aimZ, target);
                }

                if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
                {
                    sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_HURT_BACKWARDS, 0);
                    luigi->sprite->endMode = ANIM_HOLD_LAST;
                }

                luigi->sprite->flipX = 1;
                self->state = swing_bros_missed_hit;
            }
        }
    }
}

static void swing_bros_missed_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    luigi->dx = 0x400;
    luigi->dh = 4 * ONE_PIXEL;
    self->state = swing_bros_missed_recoil;
}

static void swing_bros_missed_recoil(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    luigi->dx = (luigi->dx * 222) / 256;
    luigi->dh -= 0x80;
    luigi->posX += luigi->dx;

    luigi->posZ += luigi->dh;
    if (luigi->posZ <= -4 * ONE_PIXEL)
    {
        play_sound(SE_KNOCK, -1);
        luigi->dx = 0;
        luigi->dh = 0;
        luigi->posZ = 0;
        luigi->path_start(8);

        self->state = swing_bros_missed_return;
    }
}

static void swing_bros_missed_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        luigi->posZ = 0;
        play_sound(SE_BRO_HURRY, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            struct ActorPart *home = luigi->part;
            path_set_end(luigi, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(luigi, 0x400);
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

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *home = mario->part;
            path_set_end(mario, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(mario, 0x400);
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
}

/* Links the enemies that can be thrown at in a ring (work[QUEUE_NEXT], -2 = not in it, -1 = last) for the
 * marker to go round, starting with the chosen target. */
static void swing_bros_spin_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct Actor *spawned;
    struct Actor *slot;
    u32 lastPlace;
    u32 place;

    effect_spawn_at(EFFECT_SWING_TURN, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                    mario->posZ / ONE_PIXEL + 8, mario);

    luigi->posX = mario->baseX;
    luigi->posY = mario->baseY;
    luigi->posZ = mario->baseZ;
    luigi->drawDepth = mario->drawDepth - 1;

    body_speed_slow(mario, luigi, target, 100);

    spawned = actor_spawn_child(mario, 0, NULL);
    spawned->noShadow = 1;
    spawned->ownDepth = 1;

    lastPlace = target->part->slot;
    place = lastPlace;
    mario->work[QUEUE_NEXT] = lastPlace;
    mario->work[QUEUE_TURNS] = 0;

    for (;;)
    {
        if (++place == 6)
            place = 0;
        if (place == target->part->slot)
            break;

        slot = &gWorld->slots[place]->body;
        slot->work[QUEUE_NEXT] = -2;

        if (slot->side == SIDE_ENEMY && !slot->part->untargetable)
        {
            gWorld->slots[lastPlace]->body.work[QUEUE_NEXT] = place;
            lastPlace = place;
            mario->work[QUEUE_TURNS]++;
        }
    }

    gWorld->slots[lastPlace]->body.work[QUEUE_NEXT] = -1;
    play_sound(SE_SPIN, -1);
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, SWING_SPIN, SPRITE_MARIO_SWING, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, SWING_SPIN, SPRITE_LUIGI_SWING, 0);
        luigi->sprite->endMode = ANIM_LOOP;
    }

    luigi->work[QUEUE_NEXT] = mario->work[QUEUE_NEXT];
    luigi->work[QUEUE_TURNS] = 1;
    luigi->work[QUEUE_TOO_SOON] = 1;
    luigi->work[QUEUE_FRAMES] = 0x1400;
    mario->target = &gWorld->slots[luigi->work[QUEUE_NEXT]]->body;

    mario->child->posX = mario->target->posX + mario->target->part->setup->ofsX * ONE_PIXEL;
    mario->child->posY = mario->target->posY + mario->target->part->setup->ofsY * ONE_PIXEL;
    mario->child->posZ = mario->target->posZ + mario->target->part->setup->ofsZ * ONE_PIXEL - 12 * ONE_PIXEL;

    sprite_set_action(mario->child, gWorld->showButtons ? SWING_MARKER_WITH_BUTTON : SWING_MARKER_CIRCLE,
                      SPRITE_SWING_MARKER, 0);
    mario->child->sprite->depth = enemy_front_sprite(mario->child)->depth - 2;

    self->state = swing_bros_spin_slow;
}

static void swing_bros_spin_slow(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (((gSys.keys[1].held ^ A_BUTTON) & A_BUTTON) != 0)
    {
        bros_undim_background();
        hero_hide_button(mario);

        if (luigi->work[QUEUE_TOO_SOON])
        {
            battle_word_show(WORD_MISS, mario, 22, -40);
            if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
                self->state = swing_bros_slip_throw;
            return;
        }

        battle_word_show(WORD_GOOD, mario, 22, -40);
        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
            self->state = swing_bros_throw_slow;
        return;
    }

    luigi->work[QUEUE_FRAMES] -= gWorld->slowPress ? 0xCC : 0x100;
    if (luigi->work[QUEUE_FRAMES] > 0)
        return;
    if (luigi->work[QUEUE_TOO_SOON])
    {
        luigi->work[QUEUE_TOO_SOON] = 0;
        luigi->work[QUEUE_FRAMES] = 0x1E00;
        sprite_set_action(mario->child, gWorld->showButtons ? SWING_MARKER_NOW_WITH_BUTTON : SWING_MARKER_NOW,
                          SPRITE_SWING_MARKER, 0);
        return;
    }

    luigi->work[QUEUE_TOO_SOON] = 1;
    luigi->work[QUEUE_FRAMES] = 0x1400;
    sprite_set_action(mario->child, gWorld->showButtons ? SWING_MARKER_WITH_BUTTON : SWING_MARKER_CIRCLE,
                      SPRITE_SWING_MARKER, 0);

    luigi->work[QUEUE_NEXT] = gWorld->slots[luigi->work[QUEUE_NEXT]]->body.work[QUEUE_NEXT];
    if (luigi->work[QUEUE_NEXT] == -1)
    {
        luigi->work[QUEUE_TURNS]--;
        luigi->work[QUEUE_NEXT] = mario->work[QUEUE_NEXT];
    }

    mario->target = &gWorld->slots[luigi->work[QUEUE_NEXT]]->body;

    mario->child->posX = mario->target->posX + mario->target->part->setup->ofsX * ONE_PIXEL;
    mario->child->posY = mario->target->posY + mario->target->part->setup->ofsY * ONE_PIXEL;
    mario->child->posZ = mario->target->posZ + mario->target->part->setup->ofsZ * ONE_PIXEL - 12 * ONE_PIXEL;

    mario->child->sprite->depth = enemy_front_sprite(mario->child)->depth - 2;

    if (luigi->work[QUEUE_TURNS] > 0)
        return;

    play_sound(SE_SPIN, -1);
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, SWING_SPIN_FAST, SPRITE_MARIO_SWING, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, SWING_SPIN_FAST, SPRITE_LUIGI_SWING, 0);
        luigi->sprite->endMode = ANIM_LOOP;
    }

    luigi->work[QUEUE_TURNS] = 2;
    luigi->work[QUEUE_FRAMES] = 0xF00;

    self->state = swing_bros_spin_medium;
}

static void swing_bros_spin_medium(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    u8 depth;

    if (((gSys.keys[1].held ^ A_BUTTON) & A_BUTTON) != 0)
    {
        bros_undim_background();
        hero_hide_button(mario);

        if (luigi->work[QUEUE_TOO_SOON])
        {
            battle_word_show(WORD_MISS, mario, 22, -40);
            if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
                self->state = swing_bros_slip_throw;
            return;
        }

        battle_word_show(WORD_GOOD, mario, 22, -40);
        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
            self->state = swing_bros_throw_medium;
        return;
    }

    luigi->work[QUEUE_FRAMES] -= gWorld->slowPress ? 0xCC : 0x100;
    if (luigi->work[QUEUE_FRAMES] > 0)
        return;
    if (luigi->work[QUEUE_TOO_SOON])
    {
        luigi->work[QUEUE_TOO_SOON] = 0;
        luigi->work[QUEUE_FRAMES] = 0x1400;
        sprite_set_action(mario->child, gWorld->showButtons ? SWING_MARKER_NOW_WITH_BUTTON : SWING_MARKER_NOW,
                          SPRITE_SWING_MARKER, 0);
        return;
    }

    luigi->work[QUEUE_TOO_SOON] = 1;
    luigi->work[QUEUE_FRAMES] = 0xF00;
    sprite_set_action(mario->child, gWorld->showButtons ? SWING_MARKER_WITH_BUTTON : SWING_MARKER_CIRCLE,
                      SPRITE_SWING_MARKER, 0);

    luigi->work[QUEUE_NEXT] = gWorld->slots[luigi->work[QUEUE_NEXT]]->body.work[QUEUE_NEXT];
    if (luigi->work[QUEUE_NEXT] == -1)
    {
        luigi->work[QUEUE_TURNS]--;
        luigi->work[QUEUE_NEXT] = mario->work[QUEUE_NEXT];
    }

    mario->target = &gWorld->slots[luigi->work[QUEUE_NEXT]]->body;

    mario->child->posX = mario->target->posX + mario->target->part->setup->ofsX * ONE_PIXEL;
    mario->child->posY = mario->target->posY + mario->target->part->setup->ofsY * ONE_PIXEL;
    mario->child->posZ = mario->target->posZ + mario->target->part->setup->ofsZ * ONE_PIXEL - 12 * ONE_PIXEL;

    mario->child->sprite->depth = enemy_front_sprite(mario->child)->depth - 2;

    if (luigi->work[QUEUE_TURNS] > 0)
        return;

    play_sound(SE_SPIN, -1);
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, SWING_SPIN_FASTEST, SPRITE_MARIO_SWING, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, SWING_SPIN_FASTEST, SPRITE_LUIGI_SWING, 0);
        luigi->sprite->endMode = ANIM_LOOP;
    }

    depth = luigi->drawDepth - 1;
    mario->drawDepth = depth;
    luigi->work[QUEUE_TURNS] = 5;
    luigi->work[QUEUE_FRAMES] = 0x700;

    self->state = swing_bros_spin_fast;
}

/* Holding on for too long throws Luigi at any of the enemies. */
static void swing_bros_spin_fast(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 occupied;
    s32 i;

    if (((gSys.keys[1].held ^ A_BUTTON) & A_BUTTON) != 0)
    {
        bros_undim_background();
        hero_hide_button(mario);

        if (luigi->work[QUEUE_TOO_SOON])
        {
            battle_word_show(WORD_MISS, mario, 22, -40);
            if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
                self->state = swing_bros_slip_throw;
            return;
        }

        battle_word_show(WORD_GOOD, mario, 22, -40);
        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
            self->state = swing_bros_throw_fast;
        return;
    }

    luigi->work[QUEUE_FRAMES] -= gWorld->slowPress ? 0xCC : 0x100;
    if (luigi->work[QUEUE_FRAMES] > 0)
        return;
    if (luigi->work[QUEUE_TOO_SOON])
    {
        luigi->work[QUEUE_TOO_SOON] = 0;
        luigi->work[QUEUE_FRAMES] = 0xA00;
        sprite_set_action(mario->child, gWorld->showButtons ? SWING_MARKER_NOW_WITH_BUTTON : SWING_MARKER_NOW,
                          SPRITE_SWING_MARKER, 0);
        return;
    }

    luigi->work[QUEUE_TOO_SOON] = 1;
    luigi->work[QUEUE_FRAMES] = 0x700;
    sprite_set_action(mario->child, gWorld->showButtons ? SWING_MARKER_WITH_BUTTON : SWING_MARKER_CIRCLE,
                      SPRITE_SWING_MARKER, 0);

    luigi->work[QUEUE_NEXT] = gWorld->slots[luigi->work[QUEUE_NEXT]]->body.work[QUEUE_NEXT];
    if (luigi->work[QUEUE_NEXT] == -1)
    {
        luigi->work[QUEUE_TURNS]--;
        luigi->work[QUEUE_NEXT] = mario->work[QUEUE_NEXT];
    }

    mario->target = &gWorld->slots[luigi->work[QUEUE_NEXT]]->body;

    mario->child->posX = mario->target->posX + mario->target->part->setup->ofsX * ONE_PIXEL;
    mario->child->posY = mario->target->posY + mario->target->part->setup->ofsY * ONE_PIXEL;
    mario->child->posZ = mario->target->posZ + mario->target->part->setup->ofsZ * ONE_PIXEL - 12 * ONE_PIXEL;

    mario->child->sprite->depth = enemy_front_sprite(mario->child)->depth - 2;

    if (luigi->work[QUEUE_TURNS] > 0)
        return;

    /* out of laps: pick an occupied slot at random (reservoir sampling) */
    hero_hide_button(mario);
    bros_undim_background();
    actor_release(mario->child);

    occupied = 0;
    for (i = 0; i < 6; i++)
    {
        struct Actor *slot = &gWorld->slots[i]->body;

        if (slot->work[QUEUE_NEXT] != -2)
        {
            occupied++;
            if (rand_below(occupied, mt19937_next()) == 0)
                mario->target = slot;
        }
    }

    self->state = swing_bros_slip_throw;
}

/* Mario let go at the wrong moment: Luigi lands on his feet and hops to the target. */
static void swing_bros_slip_throw(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        if (mario->child != NULL && mario->child->sprite->anim != SWING_MARKER_CIRCLE)
            sprite_set_action(mario->child, SWING_MARKER_CIRCLE, SAME_SPRITE, 0);

        luigi->drawDepth = mario->drawDepth;
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, SWING_THROW, SPRITE_MARIO_SWING, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->baseX = luigi->posX = mario->baseX + 10 * ONE_PIXEL;
        luigi->baseY = luigi->posY = mario->baseY;
        luigi->baseZ = luigi->posZ = mario->baseZ + 6 * ONE_PIXEL;
        play_sound(SE_DIVE, -1);

        self->state = swing_bros_slip_aim;
    }
}

static void swing_bros_slip_aim(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 stepX;
    s32 stepY;

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_SWING_SLIP_DOWN, SPRITE_LUIGI_SWING, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    /* distances in 1/16 px */
    dx = (target->posX - luigi->posX) / 16;
    dy = (target->posY - luigi->posY) / 16;

    dist = gSqrt(dx * dx + dy * dy);
    if (dist > 720)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            stepX = DIV(dx * 30, dist);
            stepY = DIV(dy * 30, dist);
            path_set_end(luigi, luigi->baseX / ONE_PIXEL + luigi->ofsX + stepX,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY + stepY, 0, -1);

            u16 peak = 40;

            luigi->arcHeight = peak;
            path_set_jump_speed(luigi, 0x600);
        }
    }
    else
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX,
                         target->baseY / ONE_PIXEL + target->ofsY, 0, -1);

            u16 peak = 40;

            luigi->arcHeight = peak;
            path_set_jump_speed(luigi, 0x600);
        }

        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
            self->state = swing_bros_slip_hit;
        return;
    }

    self->state = swing_bros_slip_hop;
}

static void swing_bros_slip_hop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    s32 whole = luigi->dhStep;
    s32 rise = luigi->ground;
    if (luigi->step_reached_at(DIV(rise << 14, whole)) &&
        (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY))
    {
        sprite_set_action(luigi, LUIGI_SWING_SLIP_LEVEL, SPRITE_LUIGI_SWING, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->sprite->anim == LUIGI_SWING_SLIP_LEVEL && luigi->posZ < 38 * ONE_PIXEL &&
        (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY))
    {
        sprite_set_action(luigi, LUIGI_SWING_SLIP_UP, SPRITE_LUIGI_SWING, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->arrived)
    {
        play_sound(SE_HOP, -1);
        effect_spawn_at(EFFECT_BOUNCE, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                        luigi->posZ / ONE_PIXEL, luigi);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_SWING_SLIP_LEVEL, SPRITE_LUIGI_SWING, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
            self->state = swing_bros_slip_aim;
    }
}

static void swing_bros_slip_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 result;

    path_step(luigi);
    s32 whole = luigi->dhStep;
    s32 rise = luigi->ground;
    if (luigi->step_reached_at(DIV(rise << 14, whole)) &&
        (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY))
    {
        sprite_set_action(luigi, LUIGI_SWING_SLIP_LEVEL, SPRITE_LUIGI_SWING, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->sprite->anim == LUIGI_SWING_SLIP_LEVEL && luigi->posZ < 38 * ONE_PIXEL &&
        (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY))
    {
        sprite_set_action(luigi, LUIGI_SWING_SLIP_UP, SPRITE_LUIGI_SWING, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (!luigi->arrived)
        return;

    play_sound(SE_BUMP, -1);
    actor_release(mario->child);
    luigi->statusArg = 0;
    luigi->statusExtra = 0x100;

    result = bro_attack_hit(luigi, target, 0, 0,
                            HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | (1 << 8) | HIT_AS_JUMP |
                                HIT_REACHES | HIT_POPUP_ON_BODY);
    luigi->count++;

    if (result == ATTACK_ON_SPIKES)
    {
        hero_start_return(luigi);
        return;
    }

    if (target->part->hp > 0 || target->part->staysUp)
    {
        s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
        s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;
        s32 aimZ = target->baseZ / ONE_PIXEL + target->ofsZ;

        effect_spawn_at(EFFECT_WEAK_HIT, aimX, aimY, aimZ, target);
    }

    play_sound(SE_BRO_HURRY, -1);
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        struct ActorPart *home = luigi->part;
        path_set_end(luigi, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL, -1);
        path_set_speed(luigi, 0x400);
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

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        struct ActorPart *home = mario->part;
        path_set_end(mario, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL, -1);
        path_set_speed(mario, 0x400);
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

static void swing_bros_throw_slow(struct Actor *self)
{
    /* Mario lets go of Luigi, who flies at the target */
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (mario->sprite->animDone)
    {
        play_sound(SE_DIVE, -1);
        if (mario->child->sprite->anim != SWING_MARKER_NOW)
            sprite_set_action(mario->child, SWING_MARKER_NOW, SAME_SPRITE, 0);

        luigi->drawDepth = mario->drawDepth;
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, SWING_THROW, SPRITE_MARIO_SWING, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, SWING_THROW, SPRITE_LUIGI_SWING, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->baseX = luigi->posX = mario->baseX + 10 * ONE_PIXEL;
        luigi->baseY = luigi->posY = mario->baseY;
        luigi->baseZ = luigi->posZ = mario->baseZ + 6 * ONE_PIXEL;

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX - 24,
                         target->baseY / ONE_PIXEL + target->ofsY,
                         target->baseZ / ONE_PIXEL + target->ofsZ - 12, -1);
            path_set_speed(luigi, 0x380);
        }

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = swing_bros_fly_slow;
    }
}

static void swing_bros_fly_slow(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 arrival;
    s32 rate;
    s32 slowStart;
    s32 pressStart;
    s32 press;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    arrival = PATH_END;
    path_step(luigi);
    rate = luigi->motionStart;
    slowStart = end - rate * 10;
    pressStart = end - rate * 8;

    if (luigi->progress < end)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 40);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, end))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GREAT, luigi, 46, 0);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                luigi->timing = (luigi->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(end))
        {
            gWorld->pressDone |= B_BUTTON;

            luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (luigi->progress <= end)
        {
            if ((gSys.keys[1].pressed & B_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 46, 0);
                }
            }
        }
    }

    press = luigi->timing >> 12;
    if (press != TIMING_PENDING && luigi->step_in_window(arrival, end) && press == TIMING_HIT)
    {
        actor_release(mario->child);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_SWING_FLIP_OFF, SPRITE_LUIGI_SWING, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        target->part->staysUp = 1;
        luigi->statusArg = 0;
        luigi->statusExtra = 0x100;

        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | (3 << 8) | HIT_AS_JUMP |
                           HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        luigi->count++;
        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;
            s32 aimZ = target->baseZ / ONE_PIXEL + target->ofsZ;

            effect_spawn_at(EFFECT_GOOD_HIT, aimX, aimY, aimZ, target);
        }

        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
            self->state = swing_bros_good_hit;
        return;
    }

    if (!luigi->arrived)
        return;

    play_sound(SE_HIT, -1);
    actor_release(mario->child);
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_SWING_KICK_OFF, SPRITE_LUIGI_SWING, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->statusArg = 0;
    luigi->statusExtra = 0x100;

    result = bro_attack_hit(luigi, target, 0, 0,
                            HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | (2 << 8) | HIT_AS_JUMP |
                                HIT_REACHES | HIT_POPUP_ON_BODY);
    luigi->count++;

    if (result == ATTACK_ON_SPIKES)
    {
        hero_start_return(luigi);
        return;
    }

    if (target->part->hp > 0 || target->part->staysUp)
    {
        s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
        s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;
        s32 aimZ = target->baseZ / ONE_PIXEL + target->ofsZ;

        effect_spawn_at(EFFECT_WEAK_HIT, aimX, aimY, aimZ, target);
    }

    if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
        self->state = swing_bros_weak_hit;
}

static void swing_bros_weak_hit(struct Actor *self)
{
    self->state = swing_bros_weak_bounce;
}

static void swing_bros_good_hit(struct Actor *self)
{
    self->state = swing_adv_jump;
}

static void swing_bros_throw_medium(struct Actor *self)
{
    /* Mario lets go of Luigi, who flies at the target */
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (mario->sprite->animDone)
    {
        play_sound(SE_DIVE, -1);
        if (mario->child->sprite->anim != SWING_MARKER_NOW)
            sprite_set_action(mario->child, SWING_MARKER_NOW, SAME_SPRITE, 0);

        luigi->drawDepth = mario->drawDepth;
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, SWING_THROW, SPRITE_MARIO_SWING, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, SWING_THROW, SPRITE_LUIGI_SWING, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->baseX = luigi->posX = mario->baseX + 10 * ONE_PIXEL;
        luigi->baseY = luigi->posY = mario->baseY;
        luigi->baseZ = luigi->posZ = mario->baseZ + 6 * ONE_PIXEL;

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX - 24,
                         target->baseY / ONE_PIXEL + target->ofsY,
                         target->baseZ / ONE_PIXEL + target->ofsZ - 12, -1);
            path_set_speed(luigi, 0x480);
        }

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = swing_bros_fly_medium;
    }
}

static void swing_bros_fly_medium(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 arrival;
    s32 rate;
    s32 slowStart;
    s32 pressStart;
    s32 press;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    arrival = PATH_END;
    path_step(luigi);
    rate = luigi->motionStart;
    slowStart = end - rate * 10;
    pressStart = end - rate * 8;

    if (luigi->progress < end)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 40);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, end))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GREAT, luigi, 46, 0);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                luigi->timing = (luigi->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(end))
        {
            gWorld->pressDone |= B_BUTTON;

            luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (luigi->progress <= end)
        {
            if ((gSys.keys[1].pressed & B_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 46, 0);
                }
            }
        }
    }

    press = luigi->timing >> 12;
    if (press != TIMING_PENDING && luigi->step_in_window(arrival, end) && press == TIMING_HIT)
    {
        actor_release(mario->child);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_SWING_FLIP_OFF, SPRITE_LUIGI_SWING, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        target->part->staysUp = 1;
        luigi->statusArg = 0;
        luigi->statusExtra = 0x100;

        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | (5 << 8) | HIT_AS_JUMP |
                           HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        luigi->count++;
        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;
            s32 aimZ = target->baseZ / ONE_PIXEL + target->ofsZ;

            effect_spawn_at(EFFECT_GOOD_HIT_2, aimX, aimY, aimZ, target);
        }

        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
            self->state = swing_bros_good_hit;
        return;
    }

    if (!luigi->arrived)
        return;

    play_sound(SE_HIT, -1);
    actor_release(mario->child);
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_SWING_KICK_OFF, SPRITE_LUIGI_SWING, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->statusArg = 0;
    luigi->statusExtra = 0x100;

    result = bro_attack_hit(luigi, target, 0, 0,
                            HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | (4 << 8) | HIT_AS_JUMP |
                                HIT_REACHES | HIT_POPUP_ON_BODY);
    luigi->count++;

    if (result == ATTACK_ON_SPIKES)
    {
        hero_start_return(luigi);
        return;
    }

    if (target->part->hp > 0 || target->part->staysUp)
    {
        s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
        s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;
        s32 aimZ = target->baseZ / ONE_PIXEL + target->ofsZ;

        effect_spawn_at(EFFECT_WEAK_HIT_2, aimX, aimY, aimZ, target);
    }

    if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
        self->state = swing_bros_weak_hit;
}

static void swing_bros_throw_fast(struct Actor *self)
{
    /* Mario lets go of Luigi, who flies at the target */
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (mario->sprite->animDone)
    {
        play_sound(SE_DIVE, -1);
        if (mario->child->sprite->anim != SWING_MARKER_NOW)
            sprite_set_action(mario->child, SWING_MARKER_NOW, SAME_SPRITE, 0);

        luigi->drawDepth = mario->drawDepth;
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, SWING_THROW, SPRITE_MARIO_SWING, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, SWING_THROW, SPRITE_LUIGI_SWING, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->baseX = luigi->posX = mario->baseX + 10 * ONE_PIXEL;
        luigi->baseY = luigi->posY = mario->baseY;
        luigi->baseZ = luigi->posZ = mario->baseZ + 6 * ONE_PIXEL;

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX - 24,
                         target->baseY / ONE_PIXEL + target->ofsY,
                         target->baseZ / ONE_PIXEL + target->ofsZ - 12, -1);
            path_set_speed(luigi, 0x600);
        }

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = swing_bros_fly_fast;
    }
}

static void swing_bros_fly_fast(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 arrival;
    s32 rate;
    s32 slowStart;
    s32 pressStart;
    s32 press;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    arrival = PATH_END;
    path_step(luigi);
    rate = luigi->motionStart;
    slowStart = end - rate * 8;
    pressStart = end - rate * 6;

    if (luigi->progress < end)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 40);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, end))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GREAT, luigi, 46, 0);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                luigi->timing = (luigi->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(end))
        {
            gWorld->pressDone |= B_BUTTON;

            luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (luigi->progress <= end)
        {
            if ((gSys.keys[1].pressed & B_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 46, 0);
                }
            }
        }
    }

    press = luigi->timing >> 12;
    if (press != TIMING_PENDING && luigi->step_in_window(arrival, end) && press == TIMING_HIT)
    {
        actor_release(mario->child);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_SWING_FLIP_OFF, SPRITE_LUIGI_SWING, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        target->part->staysUp = 1;
        luigi->statusArg = 0;
        luigi->statusExtra = 0x100;

        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | (7 << 8) | HIT_AS_JUMP |
                           HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        luigi->count++;
        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;
            s32 aimZ = target->baseZ / ONE_PIXEL + target->ofsZ;

            effect_spawn_at(EFFECT_GOOD_HIT_3, aimX, aimY, aimZ, target);
        }

        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
            self->state = swing_bros_good_hit;
        return;
    }

    if (!luigi->arrived)
        return;

    play_sound(SE_HIT, -1);
    actor_release(mario->child);
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_SWING_KICK_OFF, SPRITE_LUIGI_SWING, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->statusArg = 0;
    luigi->statusExtra = 0x100;

    result = bro_attack_hit(luigi, target, 0, 0,
                            HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | (6 << 8) | HIT_AS_JUMP |
                                HIT_REACHES | HIT_POPUP_ON_BODY);
    luigi->count++;

    if (result == ATTACK_ON_SPIKES)
    {
        hero_start_return(luigi);
        return;
    }

    if (target->part->hp > 0 || target->part->staysUp)
    {
        s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
        s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;
        s32 aimZ = target->baseZ / ONE_PIXEL + target->ofsZ;

        effect_spawn_at(EFFECT_WEAK_HIT_3, aimX, aimY, aimZ, target);
    }

    if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
        self->state = swing_bros_weak_hit;
}

static void swing_bros_weak_bounce(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->baseX / ONE_PIXEL + luigi->ofsX - 60,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY, 0, -1);

            luigi->arcHeight = luigi->baseZ / ONE_PIXEL + 16;
            path_set_jump_speed(luigi, 0x600);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_JUMP, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_JUMP, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = swing_bros_weak_land;
    }
}

static void swing_bros_weak_land(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_step(luigi);
    s32 whole = luigi->dhStep;
    s32 rise = luigi->ground;
    if (luigi->step_reached_at(DIV(rise << 14, whole)) &&
        (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY))
    {
        if (luigi->part->id == PART_ID_MARIO)
            sprite_set_action(luigi, HERO_FALL, SPRITE_MARIO, 0);
        else
            sprite_set_action(luigi, HERO_FALL, SPRITE_LUIGI, 0);

        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_LAND, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_LAND, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        effect_spawn_at(EFFECT_LANDING, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                        luigi->posZ / ONE_PIXEL, luigi);
        self->state = swing_bros_weak_return;
    }
}

static void swing_bros_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            struct ActorPart *home = luigi->part;
            path_set_end(luigi, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(luigi, 0x400);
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

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *home = mario->part;
            path_set_end(mario, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(mario, 0x400);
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
}

static void swing_adv_jump(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, mario->baseX / ONE_PIXEL + mario->ofsX + 32,
                         mario->baseY / ONE_PIXEL + mario->ofsY, 0, -1);

            u16 peak = luigi->baseZ / ONE_PIXEL + 32;

            luigi->arcHeight = peak;
            path_set_jump_speed(luigi, 0x399);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, luigi->baseX / ONE_PIXEL + luigi->ofsX,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY, luigi->baseZ / ONE_PIXEL + 24, -1);

            u16 peak = 32;

            mario->arcHeight = peak;
            path_set_jump_speed(mario, 0x600);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_SWING_FLY, SPRITE_LUIGI_SWING, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = swing_adv_grab;
    }
}

/* Both are in the air; the normal attack ends here with Luigi's landing. */
static void swing_adv_grab(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pressStart;
    s32 perFrame;
    s32 slowStart;
    s32 pathEnd;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = PATH_END;
    pathEnd = PATH_END;
    pressEnd = PATH_END;
    path_step(luigi);

    if (gWorld->advance != ADVANCE_NONE)
    {
        pressEnd = DIV(luigi->ground << 14, luigi->dhStep);
        perFrame = luigi->motionStart;
        slowStart = pressEnd - perFrame * 4;
        pressStart = pressEnd - perFrame * 2;
        pathEnd = pressStart;
        pressEnd += perFrame * 6;

        if (luigi->progress < pressEnd)
            luigi->arrived = 0;

        if (luigi->timing >> 12 == TIMING_PENDING)
        {
            if (luigi->step_reached(slowStart))
            {
                body_speed_slow(mario, luigi, target, 30);

                bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
            }

            if (luigi->step_in_window(pressStart, pressEnd))
            {
                hero_show_button(mario, PRESS_KEY_A_OR_BOTH, 8, -40, BUTTON_TAP);
                if (gSys.keys[1].pressed & A_BUTTON)
                {
                    battle_word_show(WORD_ADVANCE, mario, 8, -40);
                    hero_hide_button(mario);
                    gWorld->pressDone |= A_BUTTON;

                    if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                    {
                        body_speed_slow(mario, luigi, target, 100);

                        bros_undim_background();
                    }
                    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_HIT << 12);
                }
            }

            if (luigi->timing >> 12 == TIMING_PENDING)
            {
                if (luigi->step_reached(pressEnd))
                {
                    gWorld->pressDone |= PRESS_KEY_A_OR_BOTH;

                    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                }
                else if (luigi->progress <= pressEnd)
                {
                    if ((gSys.keys[1].pressed & PRESS_KEY_A_OR_BOTH) ||
                        (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
                    {
                        gWorld->pressDone |= PRESS_KEY_A_OR_BOTH;

                        if ((gWorld->pressOpen & ~PRESS_KEY_A_OR_BOTH) == 0)
                        {
                            luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                            body_speed_slow(mario, luigi, target, 100);

                            bros_undim_background();
                            hero_hide_button(mario);
                            battle_word_show(WORD_MISS, mario, 8, -40);
                        }
                    }
                }
            }
        }

        s32 result = luigi->timing >> 12;

        if (result != TIMING_PENDING && luigi->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
        {
            luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
            self->state = swing_adv_grab_start;
            self->state(self);

            return;
        }
    }

    if (luigi->step_reached(pressStart))
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_SWING_REACH_DOWN, SPRITE_LUIGI_SWING, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_SWING_REACH_UP, SPRITE_MARIO_SWING, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }
    }

    if (luigi->step_reached(pressEnd))
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_SWING_FLY, SPRITE_LUIGI_SWING, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HERO_STAND, OWN_SPRITE, 0);
            mario->sprite->flipX = 0;
            mario->sprite->endMode = ANIM_LOOP;
        }
    }

    if (luigi->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        target->part->staysUp = 0;
        if (target->part->hp == 0)
            enemy_defeat(target);

        play_sound(SE_BRO_HURRY, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            struct ActorPart *home = luigi->part;
            path_set_end(luigi, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(luigi, 0x400);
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

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *home = mario->part;
            path_set_end(mario, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(mario, 0x400);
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
}

static void swing_adv_grab_start(struct Actor *self)
{
    struct Actor *mario;

    gWorld->advance = ADVANCE_RUNNING;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_SWING_STRETCH, SPRITE_MARIO_SWING, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    self->state = swing_adv_whirl;
}

static void swing_adv_whirl(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(&gWorld->slots[SLOT_LUIGI]->body);

    if (mario->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_SWING_TRAIL, SPRITE_MARIO_SWING, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = swing_adv_catch;
    }
}

static void swing_adv_catch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(mario);
    path_step(luigi);
    if (mario->posX >= luigi->posX)
    {
        play_sound(SE_TAKE_HOLD, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_SWING_AIR_SPIN_FAST, SPRITE_MARIO_SWING, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_SWING_AIR_SPIN_FAST, SPRITE_LUIGI_SWING, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        mario->targetX = target->posX + target->ofsX * ONE_PIXEL;
        mario->targetY = target->posY + target->ofsY * ONE_PIXEL;
        mario->targetZ = target->posZ + target->ofsZ * ONE_PIXEL + 48 * ONE_PIXEL;
        mario->swingTurnDue = true;

        self->state = swing_adv_hover;
    }
}

/* Mario, whirling Luigi round, drifts until he is above the target. */
static void swing_adv_hover(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 easedX;
    s32 easedY;
    s32 dist;

    easedX = (mario->posX * 230 + mario->targetX * 26) / 256;
    easedY = (mario->posY * 230 + mario->targetY * 26) / 256;

    mario->posX += (easedX - mario->baseX + mario->dx) / 2;
    mario->posY += (easedY - mario->baseY + mario->dy) / 2;
    mario->posZ += ONE_PIXEL;

    luigi->posX = mario->posX;
    luigi->posY = mario->posY;
    luigi->posZ = mario->posZ;
    mario->dx = mario->posX - mario->baseX;
    mario->dy = mario->posY - mario->baseY;

    dist = gSqrt(mario->dx * mario->dx + mario->dy * mario->dy);
    if (dist < 0x10 && mario->swingTurnDue)
    {
        mario->swingTurnDue = false;
        effect_spawn_at(EFFECT_SWING_TURN, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL - 14, mario);
    }

    if (dist < 9)
    {
        play_sound(SE_HEAVE, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_SWING_AIR_SPIN, SPRITE_MARIO_SWING, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_SWING_AIR_SPIN, SPRITE_LUIGI_SWING, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        mario->dh = mario->posZ - mario->baseZ;
        mario->targetZ = target->posZ + target->ofsZ * ONE_PIXEL;
        mario->work[MASH_LANDED] = 1;

        self->state = swing_adv_drop;
    }
}

/* A press during the drop is too early and forfeits the item. */
static void swing_adv_drop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->work[MASH_LANDED] != 0 && (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
    {
        battle_word_show(WORD_MISS, luigi, 22, 0);
        mario->work[MASH_LANDED] = 0;
    }

    mario->dh = (mario->dh * 0xD9 - (s32)(0.3 * 0x10000)) / 256;
    mario->posZ += mario->dh;
    luigi->posZ = mario->posZ;
    if (mario->targetZ >= mario->posZ)
    {
        luigi->path_start(11);

        mario->work[MASH_PRESSES] = 0;
        mario->work[MASH_BUTTON] = 1;
        mario->dh /= 2;
        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);

        self->state = swing_adv_squash;
    }
}

/* They press the target flat; the first press of A or B in time goes on with the shaking. */
static void swing_adv_squash(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pressStart;
    s32 pathEnd;
    s32 vel;
    s32 newVel;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pressStart = 0;
    pathEnd = PATH_END;
    path_advance_flagged(luigi);
    vel = mario->dh;

    if (target->sprite->scaleY < 0xA0)
        newVel = vel / 2;
    else
        newVel = vel * 243 / 256;

    mario->dh = newVel;
    mario->posZ += mario->dh;
    luigi->posZ = mario->posZ;
    target->sprite->scaleY = DIV(luigi->posZ - target->posZ, target->ofsZ);

    if (mario->work[MASH_LANDED] != 0)
    {
        if (luigi->progress < pressEnd)
            luigi->arrived = 0;

        if (luigi->timing >> 12 == TIMING_PENDING)
        {
            if (luigi->step_reached(0))
            {
                body_speed_slow(mario, luigi, target, 60);

                bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
            }

            if (luigi->step_in_window(pressStart, pathEnd))
            {
                hero_show_button(luigi, A_BUTTON | B_BUTTON, 0, -16, BUTTON_MASH);
                if ((gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
                    (luigi->timing = (luigi->timing & 0xFFF) | (TIMING_HIT << 12));
            }

            if (luigi->timing >> 12 == TIMING_PENDING)
            {
                if (luigi->step_reached(pressEnd))
                {
                    gWorld->pressDone |= A_BUTTON | B_BUTTON;
                    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                }
                else if (luigi->progress <= pressEnd && (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
                {
                    gWorld->pressDone |= A_BUTTON | B_BUTTON;
                    if ((gWorld->pressDone & ~(A_BUTTON | B_BUTTON)) == 0)
                    {
                        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                        body_speed_slow(mario, luigi, target, 100);

                        bros_undim_background();
                        hero_hide_button(luigi);
                    }
                }
            }
        }

        s32 result = luigi->timing >> 12;

        if (result != TIMING_PENDING && luigi->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
        {
            luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
            self->state = swing_adv_shake_start;
            self->state(self);

            return;
        }
    }

    if (luigi->timing >> 12 == TIMING_HIT && (gSys.keys[1].pressed & mario->work[MASH_BUTTON]) != 0)
    {
        mario->work[MASH_PRESSES]++;
        mario->work[MASH_BUTTON] ^= A_BUTTON | B_BUTTON;
    }

    if (luigi->arrived)
        self->state = swing_adv_weak_hit;
}

static void swing_adv_weak_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_HIT, -1);

        /* The enemy is hit; both heroes jump off it, Luigi to the right and Mario mirroring him to the left */
        target->part->staysUp = 0;
        luigi->statusArg = 0;
        luigi->statusExtra = 0x100;

        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | (8 << 8) | HIT_PIERCES |
                           HIT_REACHES | HIT_POPUP_ON_BODY);
        luigi->count++;
        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;
            s32 aimZ = target->baseZ / ONE_PIXEL + target->ofsZ;

            effect_spawn_at(EFFECT_WEAK_HIT_3, aimX, aimY, aimZ, target);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_JUMP, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_JUMP, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_JUMP, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_JUMP, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->sprite->flipX = 1;

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->baseX / ONE_PIXEL + luigi->ofsX + 40,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY, 0, -1);

            luigi->arcHeight = luigi->baseZ / ONE_PIXEL + 40;
            path_set_jump_speed(luigi, 0x600);
        }

        mario->targetX = mario->posX;
        self->state = swing_adv_weak_bounce;
    }
}

static void swing_adv_weak_bounce(struct Actor *self)
{
    /* The jump off the enemy, which goes back to its height */
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);

    if (target->sprite->scaleY < 0x100)
    {
        target->sprite->scaleY += 8;
        if (target->sprite->scaleY > 0x100)
            target->sprite->scaleY = 0x100;
    }

    mario->posX = mario->targetX * 2 - luigi->posX;
    mario->posY = luigi->posY;
    mario->posZ = luigi->posZ;

    s32 whole = luigi->dhStep;
    s32 rise = luigi->ground;
    if (luigi->step_reached_at(DIV(rise << 14, whole)))
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_FALL, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_FALL, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_FALL, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_FALL, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }
    }

    if (luigi->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        target->sprite->scaleY = 0x100;
        effect_spawn_at(EFFECT_LANDING, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                        luigi->posZ / ONE_PIXEL, luigi);
        effect_spawn_at(EFFECT_LANDING, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_LAND, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_LAND, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_LAND, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_LAND, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = swing_adv_weak_return;
    }
}

static void swing_adv_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            struct ActorPart *home = luigi->part;
            path_set_end(luigi, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(luigi, 0x400);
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

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *home = mario->part;
            path_set_end(mario, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(mario, 0x400);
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
}

static void swing_adv_shake_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if ((gSys.keys[1].pressed & mario->work[MASH_BUTTON]) != 0)
    {
        mario->work[MASH_PRESSES]++;
        mario->work[MASH_BUTTON] ^= A_BUTTON | B_BUTTON;
    }

    if (mario->sprite->animDone)
    {
        mario->path_start(80);

        self->state = swing_adv_shake;
    }
}

/* Enough presses of A and B in turn make the target drop one of its two items, once per battle. The more
 * likely it drops them at all, the fewer presses it takes. */
static void swing_adv_shake(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct PartTemplate *drops;
    struct Actor *fxObj;
    s32 weightTotal;
    u32 itemId;
    u32 itemKind;
    u32 fxId;

    path_advance_flagged(mario);
    drops = target->part->tmpl;

    weightTotal = drops->dropWeight1 + drops->dropWeight0;
    if (weightTotal != 0 && (gSys.keys[1].pressed & mario->work[MASH_BUTTON]) != 0)
    {
        mario->work[MASH_PRESSES]++;
        mario->work[MASH_BUTTON] ^= A_BUTTON | B_BUTTON;

        u8 phase[3] = { 15, 10, 8 };

        if (target->part->turns.dropState == 0 &&
            DIV(phase[gWorld->brosLevel] * 8, weightTotal + 4) < mario->work[MASH_PRESSES])
        {
            mario->work[MASH_BUTTON] = 0;

            body_speed_slow(mario, luigi, target, 100);

            hero_hide_button(luigi);
            bros_undim_background();
            battle_word_show(WORD_GREAT, mario, 40, -24);

            if (drops->dropWeight0 <= rand_below(weightTotal, mt19937_next()))
                itemId = drops->dropItem1;
            else
                itemId = drops->dropItem0;

            battle_change_goods(itemId, 1);
            target->part->turns.dropState = 1;
            fxId = 0;

            itemKind = itemId >> 7;
            if (itemKind == GOODS_ITEM)
            {
                fxId = gItemTable[itemId & 0x7F].icon + SPRITE_ITEM;
                info_line_show(*gItemTable[itemId & 0x7F].names[gSys.lang]);
                play_sound(SE_ITEM_USED, -1);
            }
            else if (itemKind == GOODS_BADGE)
            {
                fxId = SPRITE_STOLEN_BADGE;
                info_line_show(*gBadgeTable[itemId & 0x7F].names[gSys.lang]);
                play_sound(SE_ITEM_USED, -1);
            }
            else if (itemKind == GOODS_PANTS)
            {
                fxId = SPRITE_STOLEN_PANTS;
                info_line_show(*gPantsTable[itemId & 0x7F].names[gSys.lang]);
                play_sound(SE_ITEM_USED, -1);
            }

            if (fxId != 0)
            {
                fxObj = actor_spawn_child(mario, fxId, NULL);
                fxObj->posX = target->posX + target->ofsX * ONE_PIXEL;
                fxObj->posY = target->posY + target->ofsY * ONE_PIXEL;
                fxObj->posZ = target->posZ + target->ofsZ * ONE_PIXEL;
                fxObj->shadow = 1;

                if (fxObj->side == SIDE_HERO || fxObj->side == SIDE_ENEMY)
                    fxObj->state = swing_item_jump;
            }
        }
    }

    if (mario->arrived)
    {
        play_sound(SE_BUMP, -1);

        body_speed_slow(mario, luigi, target, 100);

        hero_hide_button(luigi);
        bros_undim_background();

        /* The enemy is hit; both heroes jump off it, Luigi to the right and Mario mirroring him to the left */
        target->part->staysUp = 0;
        luigi->statusArg = 0;
        luigi->statusExtra = 0x100;

        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | (8 << 8) | HIT_PIERCES |
                           HIT_REACHES | HIT_POPUP_ON_BODY);
        luigi->count++;
        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;
            s32 aimZ = target->baseZ / ONE_PIXEL + target->ofsZ;

            effect_spawn_at(EFFECT_GOOD_HIT_3, aimX, aimY, aimZ, target);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_JUMP, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_JUMP, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_JUMP, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_JUMP, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->sprite->flipX = 1;

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->baseX / ONE_PIXEL + luigi->ofsX + 40,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY, 0, -1);

            luigi->arcHeight = luigi->baseZ / ONE_PIXEL + 40;
            path_set_jump_speed(luigi, 0x600);
        }

        mario->targetX = mario->posX;
        self->state = swing_adv_good_bounce;
    }
}

static void swing_adv_good_bounce(struct Actor *self)
{
    /* The jump off the enemy, which goes back to its height */
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);

    if (target->sprite->scaleY < 0x100)
    {
        target->sprite->scaleY += 8;
        if (target->sprite->scaleY > 0x100)
            target->sprite->scaleY = 0x100;
    }

    mario->posX = mario->targetX * 2 - luigi->posX;
    mario->posY = luigi->posY;
    mario->posZ = luigi->posZ;

    s32 whole = luigi->dhStep;
    s32 rise = luigi->ground;
    if (luigi->step_reached_at(DIV(rise << 14, whole)))
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_FALL, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_FALL, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_FALL, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_FALL, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }
    }

    if (luigi->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        target->sprite->scaleY = 0x100;
        effect_spawn_at(EFFECT_LANDING, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                        luigi->posZ / ONE_PIXEL, luigi);
        effect_spawn_at(EFFECT_LANDING, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_LAND, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_LAND, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_LAND, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_LAND, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = swing_adv_good_return;
    }
}

static void swing_adv_good_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            struct ActorPart *home = luigi->part;
            path_set_end(luigi, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(luigi, 0x400);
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

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *home = mario->part;
            path_set_end(mario, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(mario, 0x400);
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
}

static void swing_item_jump(struct Actor *self)
{
    if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
    {
        path_set_end(self, self->baseX / ONE_PIXEL + self->ofsX - 30, self->baseY / ONE_PIXEL + self->ofsY, 0,
                     -1);

        self->arcHeight = self->baseZ / ONE_PIXEL + 40;
        path_set_jump_speed(self, 0x600);
    }

    self->state = swing_item_fly;
}

static void swing_item_fly(struct Actor *self)
{
    path_step(self);
    if (self->arrived)
    {
        sprite_hide(self->sprite);
        self->state = swing_item_end;
    }
}

static void swing_item_end(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == NULL && luigi->state == NULL)
    {
        info_line_release();
        actor_release(self);
    }
}
