/* The part of a turn in which somebody acts, what follows from it, and the end of a battle: saving the bros' HP
 * and counting the rewards. */

#include "global.h"
#include "struct/battle_work.h"
#include "struct/menu_sound.h"
#include "struct/party.h"
#include "struct/items.h"
#include "struct/part_template.h"
#include "struct/script.h"
#include "struct/task.h"
#include "actor/actor_motion.h"
#include "battle/battle_display.h"
#include "battle/battle_end.h"
#include "battle/turn_states.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_orbit.h"
#include "menu/result_screen.h"
#include "script/part_cmds.h"
#include "script/party_rewards.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "struct/sys.h"
#include "struct/bros_attack.h"
#include "struct/world.h"
#include "struct/sprite.h"
#include "gfx/archive.h"
#include "struct/game_vars.h"
#include "struct/actor.h"
#include "struct/actor_part.h"

/* The bit of a side in the masks of busy sides */
#define SIDE_BIT(side) (1 << (side))

/* sprite resources of the heroes' figures (SPRITE_MARIO + 3, SPRITE_LUIGI + 3) */

/* Runs one frame of all actors: shows the hits, moves them and runs their states. Returns the sides that are
 * still busy, one bit each (also in gWorld->busyKinds). */
u32 battle_actors_step(void)
{
    struct Actor *obj;
    u32 modes;

    modes = 0;
    for (obj = gWorld->layers; obj != NULL; obj = obj->next)
    {
        if (obj->attacker != 0)
        {
            actor_show_hit(obj);
            modes |= SIDE_BIT(obj->mode.bits.side);
        }
    }
    for (obj = gWorld->layers; obj != NULL; obj = obj->next)
    {
        if (obj->state != 0)
        {
            if (!obj->showFlags.bits.paused)
            {
                if (obj->part != NULL && !obj->flags.bits.taskMoves && obj->motionLeft != 0)
                {
                    motion_step(obj);
                }
                obj->state(obj);
                if (obj->state == 0)
                {
                    /* the state ended: stop its motion */
                    if (obj->part->id < 0)
                    {
                        obj->sprite->animSpeed = 0x10;
                    }
                    obj->flags.bits.absTarget = 0;
                    obj->motionStart = 0;
                    obj->progress = 0;
                    obj->motionLeft = 0;
                    obj->targetX = 0;
                    obj->targetY = 0;
                    obj->targetZ = 0;
                    obj->u.dx = 0;
                    obj->dy = 0;
                    obj->dh = 0;
                    obj->arcHeight = 0;
                    obj->dhStep = 0;
                    obj->ground = 0;
                }
            }
        }
        else if (obj->part != NULL && !obj->flags.bits.taskMoves && obj->motionLeft != 0)
        {
            motion_step(obj);
        }
    }
    for (obj = gWorld->layers; obj != NULL; obj = obj->next)
    {
        if (obj->state != 0)
        {
            modes |= SIDE_BIT(obj->mode.bits.side);
        }
    }
    gWorld->busyKinds = modes;
    return modes;
}

/* Starts the chosen attack once its graphics are loaded; a Bros. Attack is paid now. attackKinds notes which
 * kind of attack each bro used, two bits per bro. */
void turn_start_attack(struct TaskNode *owner)
{
    struct ActorPart *curObj;
    struct Actor *actor;
    struct ActorPart *part;
    s32 bp;
    u32 step;
    u32 steps;

    if ((u8)is_unpacking() != 0)
        return;
    if (gWorld->displayFlags.bits.heroJumps)
        return;
    curObj = gWorld->active;
    actor = &curObj->body;
    actor->attack->routine(actor);
    curObj->body.touchFlags.bits.hitOnce = 0;
    curObj->body.touchFlags.bits.skipHurt = 0;
    if (gWorld->command == COMMAND_BROS)
    {
        steps = ((gWorld->brosAttack & 0x7F) / 3) + 1;
        gWorld->attackKinds = steps | (steps << 2);
        part = actor->part;
        bp = part->bp;
        if (gWorld->turnFlags.bits.brosLevel <= 1)
            step = gWorld->brosAttackRows[gWorld->brosAttack].costEarly;
        else
            step = gWorld->brosAttackRows[gWorld->brosAttack].cost;
        part->bp = bp - step;
    }
    else
    {
        gWorld->attackKinds = (gWorld->soloAttack & 0x7F) + 1;
        if (gWorld->active->id == PART_ID_LUIGI)
            gWorld->attackKinds <<= 2;
    }
    owner->fn = turn_run_action;
    battle_set_events(BATTLE_EVENT_ACTION);
}

/* Runs the turn's action until nobody is busy. While an enemy attacks, A and B make the bros dodge by a jump or
 * with the hammer, whichever the attack asks for; the buttons of a bro who can't only buzz. */
void turn_run_action(struct TaskNode *owner)
{
    struct ActorPart *hero;
    u32 modes;

    modes = battle_actors_step();
    if (!(modes & SIDE_BIT(SIDE_HERO)))
        gWorld->brosAttack = 0xFF;
    if (gWorld->turnFlags.bits.canDodge && (modes & SIDE_BIT(SIDE_ENEMY)) && gWorld->brosAttack == 0xFF)
    {
        if (!gWorld->hitFlags.bits.blocksKeys && (gSys.keys[0].pressed & (R_BUTTON | L_BUTTON)))
            play_sound(SE_KEY_BLOCKED, -1);

        hero = gWorld->slots[SLOT_MARIO];
        if (hero == NULL || hero->body.part == NULL || hero->body.mode.bits.side != SIDE_HERO)
        {
            if (!gWorld->hitFlags.bits.blocksKeys && (gSys.keys[0].pressed & A_BUTTON))
                play_sound(SE_KEY_BLOCKED, -1);
        }
        else if (hero->body.state == 0 && !hero->body.mode.bits.hold && !(hero->status & STATUS_NO_TURN) &&
                 (gSys.keys[1].pressed & A_BUTTON))
        {
            switch (gWorld->dodge)
            {
            case DODGE_JUMP:
            case DODGE_SHELL:
                if (!(hero->status & STATUS_NO_JUMP))
                {
                    if (gWorld->attackKinds == 0)
                        gWorld->attackKinds = 1;
                    hero_dodge_by_jump(&hero->body);
                }
                break;
            case DODGE_HAMMER:
                if (test_flag(gGameVars->roomFlags, NULL, FLAG_DODGE_WITH_HAMMERS) &&
                    !(hero->status & STATUS_NO_HAMMER))
                {
                    if (gWorld->attackKinds == 0)
                        gWorld->attackKinds = 2;
                    hero->body.work.vars[3] = 1;
                    hero_dodge_by_hammer(&hero->body);
                }
                break;
            }
        }

        hero = gWorld->slots[SLOT_LUIGI];
        if (hero == NULL || hero->body.part == NULL || hero->body.mode.bits.side != SIDE_HERO)
        {
            if (!gWorld->hitFlags.bits.blocksKeys && (gSys.keys[0].pressed & B_BUTTON))
                play_sound(SE_KEY_BLOCKED, -1);
        }
        else if (hero->body.state == 0 && !hero->body.mode.bits.hold && !(hero->status & STATUS_NO_TURN) &&
                 (gSys.keys[1].pressed & B_BUTTON))
        {
            switch (gWorld->dodge)
            {
            case DODGE_JUMP:
            case DODGE_SHELL:
                if (!(hero->status & STATUS_NO_JUMP))
                {
                    if (gWorld->attackKinds == 0)
                        gWorld->attackKinds = 4;
                    hero_dodge_by_jump(&hero->body);
                }
                break;
            case DODGE_HAMMER:
                if (test_flag(gGameVars->roomFlags, NULL, FLAG_DODGE_WITH_HAMMERS) &&
                    !(hero->status & STATUS_NO_HAMMER))
                {
                    if (gWorld->attackKinds == 0)
                        gWorld->attackKinds = 8;
                    hero->body.work.vars[3] = 2;
                    hero_dodge_by_hammer(&hero->body);
                }
                break;
            }
        }
    }
    if (modes == 0)
    {
        gWorld->turnFlags.bits.canDodge = 0;
        if (gWorld->drainDamage != 0)
            turn_drain_start(owner);
        else
            turn_finish_action(owner);
    }
}

/* With the right badge a solo attack gives the bro a tenth of the damage back as HP (at least 1). */
void turn_drain_start(struct TaskNode *owner)
{
    struct ActorPart *curObj;
    s32 index;

    owner->fn = turn_drain_start;
    if (battle_is_idle() == 0)
    {
        return;
    }
    curObj = gWorld->active;
    owner->x = 0;
    switch (curObj->gearEffect[0])
    {
    case GEAR_EFFECT_HEAL_JUMP:
        owner->x = gWorld->drainDamage / 10;
        break;
    case GEAR_EFFECT_HEAL_HAMMER:
        owner->x = gWorld->drainDamage / 10;
        break;
    case GEAR_EFFECT_HEAL_HAND:
        owner->x = gWorld->drainDamage / 10;
        break;
    }
    if (owner->x <= 0)
        owner->x = 1;
    owner->step = 1;
    gWorld->drainDamage = 0;
    gWorkBuf->savedState = turn_finish_action;
    if (owner->step != 1)
    {
        index = 0xE;
        if (owner->step == 2)
        {
            index = 8;
        }
    }
    else
    {
        index = 0;
    }
    owner->index = index;
    owner->fn = turn_regen_effect;
    load_effect_sprites(gItemEffects[(u16)owner->index]);
}

/* After a Bros. Attack that was done perfectly often enough, the bros find out that it has an advanced form. */
void turn_finish_action(struct TaskNode *owner)
{
    struct ActorPart *mario;
    struct ActorPart *luigi;
    u32 pick;

    owner->fn = turn_finish_action;
    if (battle_is_idle() == 0)
    {
        return;
    }
    owner->fn = turn_check_sides;
    if (gWorld->active->id >= 0)
    {
        battle_clear_events(BATTLE_EVENT_ENEMY_ATTACK);
        battle_raise_events_and_pause(BATTLE_EVENT_ENEMY_ATTACK_OVER);
    }
    else if (gWorld->displayFlags.bits.perfect)
    {
        mario = gWorld->heroes[0];
        luigi = gWorld->heroes[1];
        pick = 0;
        if (mario->body.mode.bits.side == SIDE_HERO && luigi->body.mode.bits.side == SIDE_HERO &&
            !(mario->status & STATUS_NO_TURN) && !(luigi->status & STATUS_NO_TURN))
        {
            pick = bros_move_count_perfect();
        }
        if (pick != 0)
        {
            gWorld->soloCount = pick - 1;
            gWorld->brosCount = -pick + 2;
            owner->fn = hint_scene_start;
        }
        else
        {
            gWorld->displayFlags.bits.perfect = 0;
        }
        battle_clear_events(BATTLE_EVENT_ACTION);
        battle_raise_events_and_pause(BATTLE_EVENT_BRO_ACTION_OVER);
    }
    else
    {
        battle_clear_events(BATTLE_EVENT_ACTION);
        battle_raise_events_and_pause(BATTLE_EVENT_BRO_ACTION_OVER);
    }
    gWorld->brosFlags.bits.showButtons = 0;
}

/* Waits for the enemy's script. Then the battle ends when a side has nobody left, else the turn. */
void turn_check_sides(struct TaskNode *owner)
{
    struct ActorPart *obj;
    s32 i;
    u32 mode;

    if (battle_script_part_flags(gWorld->cur, gWorld->active->slot) != 0)
    {
        return;
    }
    if (gWorld->heroesLeft == 0 || gWorld->enemiesLeft == 0)
    {
        owner->fn = battle_end_start;
        return;
    }
    owner->fn = turn_wait_enemy_script;
    for (i = 0; i < 8; i++)
    {
        obj = gWorld->slots[i];
        mode = MODE_SIDE & obj->body.mode.byte;
        if (mode != SIDE_OUT << 1 && mode != 0 && !obj->attackFlags.bits.hadTurn)
        {
            break;
        }
    }
    if (i == 8)
    {
        /* the round is over */
        battle_raise_events_and_pause(BATTLE_EVENT_ROUND_OVER);
    }
    battle_raise_events_and_pause(BATTLE_EVENT_ENEMY_TURN_OVER);
}

/* Before the bros celebrate, the one who is carried is put down. */
void battle_end_start(struct TaskNode *owner)
{
    s32 i;

    if (battle_is_idle() == 0)
    {
        return;
    }
    if (gWorld->displayFlags.bits.heroJumps)
    {
        return;
    }
    if (gWorld->brosFlags.bits.carrying && gWorld->enemiesLeft == 0 &&
        !((gWorld->heroes[0]->status | gWorld->heroes[1]->status) & STATUS_NO_TURN))
    {
        gWorkBuf->savedState = battle_end_start;
        owner->fn = ko_put_down_start;
        return;
    }
    if (gWorld->command == COMMAND_ITEM)
    {
        for (i = 0; i < 2; i++)
            hp_panel_set_mode(i, HP_PANEL_HP_AND_BP);
    }
    hint_window_start_slide_out();
    turn_end(owner);
    owner->fn = battle_end_save_bros;
}

/* Writes the bros' HP (at least 1) and BP back and goes on by how the battle ended. */
void battle_end_save_bros(struct TaskNode *owner)
{
    s32 broIndex;
    struct BroStats *hero;
    u32 byte4;
    void (*next)(struct TaskNode *);

    broIndex = ~gWorld->heroes[0]->id;
    hero = &gParty->bros[broIndex];
    hero->hp = gWorld->slots[broIndex + SLOT_MARIO]->hp;
    hero->bp = gWorld->slots[broIndex + SLOT_MARIO]->bp;
    if (hero->hp == 0)
    {
        hero->hp = 1;
    }
    if (gWorld->heroes[1] != NULL)
    {
        broIndex = ~gWorld->heroes[1]->id;
        hero = &gParty->bros[broIndex];
        hero->hp = gWorld->slots[broIndex + SLOT_MARIO]->hp;
        hero->bp = gWorld->slots[broIndex + SLOT_MARIO]->bp;
        if (hero->hp == 0)
        {
            hero->hp = 1;
        }
    }
    byte4 = gWorld->heroesLeft;
    if (byte4 == 0 || gWorld->enemiesLeft == 0)
    {
        next = battle_end_lost;
        if (byte4 != 0)
        {
            next = battle_end_won;
        }
    }
    else
    {
        next = battle_end_fled;
    }
    next(owner);
}

/* Adds up the EXP, coins and dropped items of the beaten enemies. Gear raises the chances, adds a Mushroom or
 * doubles the coins or the EXP (the latter only when nobody was hurt). */
void battle_end_count_rewards(struct TaskNode *owner)
{
    struct ActorPart *figure;
    struct ActorPart *enemy;
    const struct PartTemplate *template;
    u32 kind1 = 0;
    u32 kind2 = 0;
    u32 item1 = 0;
    u32 item2 = 0;
    s32 tens;
    s32 bonus;
    s32 sure;
    s32 count;
    u8 extra;
    s32 i;

    figure = gWorld->heroes[1];
    if (figure != NULL && figure->body.mode.bits.side == SIDE_HERO)
    {
        figure->status = 0;
        kind2 = figure->gearEffect[1];
        item2 = figure->gearEffect[2];
    }
    figure = gWorld->heroes[0];
    if (figure != NULL && figure->body.mode.bits.side == SIDE_HERO)
    {
        figure->status = 0;
        kind1 = figure->gearEffect[1];
        item1 = figure->gearEffect[2];
    }
    gWorld->status.bits.count = 0;

    tens = 0;
    if (kind1 == GEAR_EFFECT_ITEM_GRAB)
        tens++;
    if (kind2 == GEAR_EFFECT_ITEM_GRAB)
        tens++;
    bonus = tens * 12;
    sure = (item1 == GEAR_EFFECT_RARE_ITEMS) | (item2 == GEAR_EFFECT_RARE_ITEMS);

    for (i = 0; i < gWorld->beatenKinds; i++)
    {
        template = &gPartTemplates[gWorkBuf->beatenIds[i]];
        for (count = gWorkBuf->beatenCounts[i]; count > 0; count--)
            reward_add_drop(template, bonus, sure);
    }

    for (i = 0; i < 6; i++)
    {
        enemy = gWorld->slots[i];
        if (enemy->template != NULL)
        {
            gWorld->expGain += enemy->template->exp;
            gWorld->coinGain += enemy->template->coins;
            if (!enemy->turns.half.hi.bits.dropState)
                reward_add_drop(enemy->template, bonus, sure);
        }
    }

    extra = kind1 == GEAR_EFFECT_WIN_MUSHROOM;
    count = extra;
    if (kind2 == GEAR_EFFECT_WIN_MUSHROOM)
        count++;
    for (; count != 0; count--)
        reward_add_mushrooms();

    for (i = 0; i < gWorld->status.bits.count; i++)
        party_give(gWorkBuf->rewards[i] >> 7, gWorkBuf->rewards[i] & 0x7F, gWorkBuf->rewardCounts[i]);

    if (item1 == GEAR_EFFECT_DOUBLE_COINS || item2 == GEAR_EFFECT_DOUBLE_COINS)
        gWorld->coinGain *= 2;
    if (!gWorld->hitFlags.bits.heroHurt &&
        (item1 == GEAR_EFFECT_DOUBLE_EXP || item2 == GEAR_EFFECT_DOUBLE_EXP))
        gWorld->expGain *= 2;
    owner->fn = result_screen_load;
}

/* The bros run away; coins they drop are not counted any more. */
void battle_fled_run(struct TaskNode *owner)
{
    u32 busyModes = battle_actors_step();

    if (!(busyModes & SIDE_BIT(SIDE_HERO)))
    {
        gWorld->brosAttack = 0xFF;
    }
    if (busyModes != 0)
    {
        struct ActorPart *fig = gWorld->heroes[0];
        if (fig != NULL && fig->body.state == 0)
        {
            fig->status &= (u16)~STATUS_WEIGHT;
        }
        fig = gWorld->heroes[1];
        if (fig != NULL && fig->body.state == 0)
        {
            fig->status &= (u16)~STATUS_WEIGHT;
        }
    }
    else
    {
        battle_end_load_bros(owner);
    }
}

/* Darkens all but a bro who is down and loads the graphics of the result screen. */
void result_screen_load(struct TaskNode *owner)
{
    u32 glyphIndex;

    if (gWorld->ko.bits.state != KO_NONE)
    {
        battle_fade_start(4, 0, 0x20, 0xFF, gWorld->heroes[gWorld->ko.bits.hero]->sprite->palMask);
        glyphIndex = gBattlePictureIds[0];
    }
    else
    {
        battle_fade_start(4, 0, 0x20, 0xFF, 0);
        glyphIndex = gBattlePictureIds[0];
    }
    queue_tile_upload(2, battle_picture(glyphIndex), (void *)0x06008000, 0xE40, NULL, 0);
    load_sprite_tiles(0x7002);
    load_sprite_tiles(SPRITE_MARIO_STAND);
    load_sprite_tiles(SPRITE_LUIGI_STAND);
    load_sprite_tiles(0x401F);
    load_sprite_tile_map(SPRITE_MARIO_STAND);
    load_sprite_tile_map(SPRITE_LUIGI_STAND);
    load_sprite_tile_map(0x401F);
    owner->timer = 12;
    owner->fn = result_screen_wait_load;
}
