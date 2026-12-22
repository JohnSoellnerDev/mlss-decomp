/* The turns of a battle, as states of gWorld->stateTask: who is next, what the statuses do at the start of a
 * turn, picking up a bro who is down, and the player's choice of command, attack or item and target
 * (turn_choose_*). */

#include "global.h"
#include "struct/battle_work.h"
#include "struct/menu_sound.h"
#include "struct/party.h"
#include "struct/world.h"
#include "struct/task.h"
#include "struct/bros_attack.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "battle/battle_display.h"
#include "battle/battle_end.h"
#include "battle/turn_states.h"
#include "effect/particle_points.h"
#include "menu/result_screen.h"
#include "script/slot_values.h"
#include "gfx/tile_slots.h"
#include "system/agb_main.h"
#include "gfx/sprite_objects.h"
#include "gfx/archive.h"
#include "system/ram_routines.h"
#include "battle/partner_contact.h"
#include "gfx/model_parts.h"
#include "text/text_window.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "struct/items.h"
#include "globals.h"
#include "struct/actor_part.h"
#include "struct/battle_params.h"
#include "struct/actor.h"
#include "struct/sprite_node.h"
#include "actor/actor_inline.h"

/* The first round starts: everybody stands at home, gear raises the bros' POW and DEF, and the items the player
 * owns are listed. */
void battle_begin_rounds(struct TaskNode *task)
{
    s32 i;
    struct ActorPart *part;
    struct ActorPart *hero;
    u8 *slotList;
    u8 *slotFlags;
    s32 listCount;
    s32 slot;

    serial_link_enable();
    for (i = 0; i < 8; i++)
    {
        part = gWorld->slots[i];
        if (part->hp != 0)
        {
            part->body.baseX = part->body.posX = part->homeX;
            part->body.baseY = part->body.posY = part->homeY;
            part->body.baseZ = part->body.posZ = part->homeZ;
        }
        part->turnCount = 0;
    }
    if (gWorld->fig[1] != NULL)
    {
        hero = gWorld->fig[1];
        if (hero->gearEffect[0] == GEAR_EFFECT_POW_UP)
            status_change_pow(hero, 0x180, 200);
        if (hero->gearEffect[1] == GEAR_EFFECT_DEF_UP)
            status_change_def(hero, 0x180, 200);
        gWorld->ko.bits.turnOrder = hero->gearEffect[1] == GEAR_EFFECT_AFTER_MARIO    ? 1
                                    : hero->gearEffect[1] == GEAR_EFFECT_BEFORE_MARIO ? 2
                                                                                      : 0;
    }
    hero = gWorld->fig[0];
    if (hero->gearEffect[0] == GEAR_EFFECT_POW_UP)
        status_change_pow(hero, 0x180, 200);
    if (hero->gearEffect[1] == GEAR_EFFECT_DEF_UP)
        status_change_def(hero, 0x180, 200);
    listCount = 0;
    slotList = gWorld->items;
    slotFlags = gParty->items;
    for (slot = 0; slot < 18; slot++)
    {
        if (slotFlags[slot] != 0xFF && slotFlags[slot] != 0)
        {
            slotList[listCount] = slot;
            listCount++;
        }
    }
    gWorld->itemCount = listCount;
    gWorld->round = 1;
    task->fn = battle_begin_wait;
}

/* Once the screen has faded in: nothing has been picked yet, and the first turn can start. */
void battle_begin_wait(struct TaskNode *task)
{
    s32 bro;

    if (battle_fade_running() == 0)
    {
        tile_window_load_frames(gWorld->tileWindow);
        set_text_ptrs(0);
        for (bro = 0; bro < 2; bro++)
        {
            gWorld->lastPick[LIST_SOLO][bro] = 0xFF;
            gWorld->lastPick[LIST_BROS][bro] = 0xFF;
            gWorld->lastPick[LIST_ITEMS][bro] = 0xFF;
            gWorld->lastTarget[bro] = 0x80;
        }
        MEM_FILL(0x33333333, (void *)0x06017600, 0x200);
        gWorld->mode.bits.phase = 2;
        set_cur_flags_both(1);
        gWorld->params->fadeColour = 0;
        task->fn = turn_end;
    }
}

/* Everything the last turn left on the eight battlers goes. The battle is over when a side has nobody left. */
void turn_end(struct TaskNode *owner)
{
    s32 i;
    struct ActorPart *part;
    void (*next)(struct TaskNode *);

    for (i = 0; i < 8; i++)
    {
        part = gWorld->slots[i];
        if (part->body.handler68 != NULL)
            part->body.handler68(&part->body);
        if (part->body.sprite != NULL)
        {
            contact_list_remove(&part->body);
            part->body.u.dx = 0;
            part->body.dy = 0;
            part->body.dh = 0;
            part->body.mode.bits.hurt = 0;
            part->body.showFlags.bits.paused = 0;
            part->body.attack = NULL;
            part->body.handler68 = NULL;
            part->body.handler54 = NULL;
        }
    }
    release_added_tiles();
    if (gWorld->heroesLeft == 0 || gWorld->enemiesLeft == 0)
    {
        next = battle_end_start;
    }
    else
    {
        next = turn_next_battler;
    }
    owner->fn = next;
}

/* Picks who has the next turn: among the battlers that had none this round the fastest one, ties broken at
 * random. Gear can make a bro the first of all or put Luigi right before or after Mario. When everybody had a
 * turn, the next round starts. task->step tells turn_start what the bro's gear gives back (1: HP, 2: BP). */
void turn_next_battler(struct TaskNode *task)
{
    struct ActorPart *target;
    s32 bestScore;
    s32 ties;
    s32 luigiBlocked;
    s32 i;
    struct ActorPart *cand;
    s32 score;
    struct ActorPart *bro;

    target = NULL;
    bestScore = 0;
    ties = 0;
    luigiBlocked = 0;
    if (gWorld->ko.bits.turnOrder != 0)
    {
        cand = gWorld->fig[0];
        luigiBlocked = 0;
        if (cand->body.mode.bits.side == SIDE_HERO && ~(cand->status & STATUS_NO_TURN) != 0 &&
            !gWorld->fig[1]->attackFlags.bits.hadTurn)
        {
            luigiBlocked = 1;
        }
    }
    for (i = 0; i < 8; i++)
    {
        cand = gWorld->slots[i];
        if (!ACTOR_ACTIVE(&cand->body))
            continue;
        if (cand->attackFlags.bits.hadTurn)
            continue;
        if (cand->id == PART_ID_LUIGI && luigiBlocked && !gWorld->fig[0]->attackFlags.bits.hadTurn)
            continue;
        if (cand->gearEffect[1] != GEAR_EFFECT_FIRST)
            score = cand->speed * cand->speedScale / 256;
        else
            score = 0x7FFFFFFF;
        if (score != bestScore || rand_below(++ties, mt19937_next()) != 0)
        {
            if (score <= bestScore)
                continue;
            ties = 1;
        }
        target = cand;
        bestScore = score;
    }
    if (target == NULL)
    {
        s32 j;

        for (j = 0; j < 8; j++)
        {
            cand = gWorld->slots[j];
            if (cand->body.mode.bits.side != SIDE_OUT)
                cand->attackFlags.bits.hadTurn = 0;
        }
        gWorld->round++;
        return;
    }
    if (luigiBlocked)
    {
        bro = gWorld->fig[1];
        if (bro->body.mode.bits.side == SIDE_HERO)
        {
            switch (gWorld->ko.bits.turnOrder)
            {
            case 1:
                if (gWorld->fig[0]->attackFlags.bits.hadTurn)
                    target = bro;
                break;
            case 2:
                if (target->id == PART_ID_MARIO)
                    target = bro;
                break;
            }
        }
    }
    if (target->gearEffect[1] == GEAR_EFFECT_RANDOM_WEIGHT)
    {
        switch ((u32)rand_below(3, mt19937_next()))
        {
        case 0:
            target->status &= ~STATUS_WEIGHT;
            break;
        case 1:
            status_try_light(target, 200);
            break;
        case 2:
            status_try_heavy(target, 200);
            break;
        }
        target->turns.bits.weight = 0;
    }
    gWorld->active = target;
    target->attackFlags.bits.hadTurn = 1;
    target->turnCount++;
    task->fn = turn_start;
    hp_panels_create();
    task->step = 0;
    if (target->id < 0)
    {
        dodge_signs_release();
        if (target->gearEffect[1] == GEAR_EFFECT_HP_REGEN)
            task->step = 1;
        if (target->gearEffect[0] == GEAR_EFFECT_BP_REGEN)
            task->step |= 2;
    }
}

/* The turns of lying down count down first, and with the last one the battler gets up. */
void turn_start(struct TaskNode *owner)
{
    struct ActorPart *battler;
    void (*next)(struct TaskNode *);
    s32 kind;

    battler = gWorld->active;
    load_all_slot_effects();
    kind = owner->step;
    next = turn_poison_check;
    if (kind != 0)
        next = turn_regen_start;
    owner->fn = next;
    battler->turns.bits.statusEnds = 0;
    if (battler->status & STATUS_DOWN)
    {
        u32 left = battler->turns.bits.down - 1;

        battler->turns.bits.down = left;
        if ((left & 7) == 0)
        {
            status_end_down(battler);
            gWorkBuf->savedState = owner->fn;
            owner->fn = turn_wait_status_end;
        }
    }
    else if (battler->status & STATUS_TRIPPED)
    {
        u32 left = battler->turns.bits.down - 1;

        battler->turns.bits.down = left;
        if ((left & 7) == 0)
        {
            hero_jump_in_place(&battler->body, 0x10, 0x500);
            gWorkBuf->savedState = owner->fn;
            owner->fn = turn_wait_got_up;
            battler->status &= ~STATUS_NO_TURN;
        }
    }
}

/* Gear gives the bro 2 HP or BP (or both) at the start of the turn; a bro who is carried is put down before. */
void turn_regen_start(struct TaskNode *owner)
{
    void (*fn)(struct TaskNode *);

    if (gWorld->active->id < 0 && gWorld->brosFlags.bits.carrying &&
        ((gWorld->fig[0]->status | gWorld->fig[1]->status) & STATUS_DOWN) == 0)
    {
        gWorkBuf->savedState = owner->fn;
        owner->fn = ko_put_down_start;
        return;
    }
    owner->x = 2;
    owner->y = 2;
    fn = turn_regen_load;
    owner->fn = fn;
    gWorkBuf->savedState = turn_poison_check;
    fn(owner);
}

/* Adds what turn_regen_start or turn_drain_start has worked out: x HP when bit 0 of step is set, y BP for bit
 * 1. */
void turn_regen_apply(struct TaskNode *owner)
{
    struct ActorPart *bro;
    struct Actor *body;
    s32 kind;

    if (gWorld->blockingTasks != 0)
        return;
    bro = gWorld->active;
    body = &bro->body;
    kind = owner->step;
    switch (kind)
    {
    case 1:
        heal_popup_spawn(owner->x, body->baseX / 0x100, body->baseY / 0x100, part_height(bro), kind);
        break;
    case 2:
        heal_popup_spawn(owner->y, body->baseX / 0x100, body->baseY / 0x100, part_height(bro), 1);
        break;
    case 3:
        heal_popup_spawn(owner->x, body->baseX / 0x100 + 0xC, body->baseY / 0x100 + 4, part_height(bro), 1);
        heal_popup_spawn(owner->y, body->baseX / 0x100 - 0xC, body->baseY / 0x100 - 4, part_height(bro), 1);
        break;
    }
    if (owner->step & 1)
    {
        bro->hp += owner->x;
        if (bro->hp > bro->maxHp)
            bro->hp = bro->maxHp;
    }
    if (owner->step & 2)
    {
        bro->bp += owner->y;
        if (bro->bp > bro->maxBp)
            bro->bp = bro->maxBp;
    }
    owner->fn = turn_regen_wait;
}

/* A bro who is carried is put down, then the poison hurts, except in its last turn. */
void turn_poison_check(struct TaskNode *owner)
{
    struct ActorPart *battler;

    battler = gWorld->active;
    if (battler->id < 0 && gWorld->brosFlags.bits.carrying &&
        ((gWorld->fig[0]->status | gWorld->fig[1]->status) & STATUS_DOWN) == 0)
    {
        gWorkBuf->savedState = owner->fn;
        owner->fn = ko_put_down_start;
        return;
    }
    load_all_slot_effects();
    if ((battler->status & STATUS_POISONED) != 0 && battler->turns.b.byte0.bits.poison != 1)
    {
        hero_random_offset(&battler->body);
        actor_show_hit(&battler->body);
        owner->fn = turn_poison_wait;
        return;
    }
    owner->fn = turn_count_statuses;
}

/* Counts the turns of the battler's statuses down and ends those that have run out. Who can't act is skipped. */
void turn_count_statuses(struct TaskNode *owner)
{
    struct ActorPart *battler;

    battler = gWorld->active;
    if (gWorld->ko.bits.state != KO_DOWN || gWorld->brosFlags.bits.carrying ||
        ((gWorld->fig[0]->status | gWorld->fig[1]->status) & STATUS_NO_TURN))
        owner->fn = turn_act;
    else
        owner->fn = ko_react_start;

    if (battler->turns.b.flags.bits.sealed)
    {
        u32 left = battler->turns.bits.sealed - 1;

        battler->turns.bits.sealed = left;
        if ((left & 7) == 0)
            battler->status &= ~STATUS_SEALED;
    }
    if (battler->status & STATUS_POW)
    {
        u32 left = battler->turns.bits.pow - 1;

        battler->turns.bits.pow = left;
        if ((left & 7) == 0)
        {
            battler->status &= ~STATUS_POW;
            battler->powScale = 0x100;
        }
    }
    if (battler->status & STATUS_DEF)
    {
        u32 left = battler->turns.bits.def - 1;

        battler->turns.bits.def = left;
        if ((left & 7) == 0)
        {
            battler->status &= ~STATUS_DEF;
            battler->defScale = 0x100;
        }
    }
    if (battler->status & STATUS_SPEED)
    {
        u32 left = battler->turns.bits.speed - 1;

        battler->turns.bits.speed = left;
        if ((left & 7) == 0)
        {
            battler->status &= ~STATUS_SPEED;
            battler->speedScale = 0x100;
        }
    }
    if (battler->status & STATUS_POISON_SHORT)
    {
        u32 left = battler->turns.bits.poison - 1;

        battler->turns.bits.poison = left;
        if ((left & 7) == 0)
        {
            if ((battler->status & STATUS_NO_TURN) == 0)
            {
                // Run the chosen state after turn_wait_status_end.
                gWorkBuf->savedState = owner->fn;
                owner->fn = turn_wait_status_end;
                battler->turns.bits.statusEnds = 0;
            }
            else
            {
                battler->turns.bits.statusEnds = 1;
            }
            status_end_poison(battler);
        }
    }
    if (battler->turns.word & TURNS_WEIGHT)
    {
        u32 left = battler->turns.bits.weight - 1;

        battler->turns.bits.weight = left;
        if ((left & 7) == 0)
        {
            battler->turns.bits.weight = 1;
            status_end_weight(battler);
        }
    }
    if (battler->status & STATUS_NO_TURN)
        owner->fn = turn_next_battler;
}

/* An enemy's turn is its battle script, a bro's starts with the choice of a command. */
void turn_act(struct TaskNode *owner)
{
    s32 i;
    struct ActorPart *battler;
    struct ActorPart *bro1;
    struct ActorPart *bro2;

    battler = gWorld->active;
    if (((u8)is_unpacking()) != 0)
        return;
    if (battler->body.mode.bits.side == SIDE_ENEMY)
    {
        if (battler->turnScript != 0)
        {
            bro1 = gWorld->fig[0];
            bro2 = gWorld->fig[1];
            if (bro1 != NULL && bro1->body.mode.bits.side == SIDE_HERO)
                bro1->body.attack = NULL;
            if (bro2 != NULL && bro2->body.mode.bits.side == SIDE_HERO)
                bro2->body.attack = NULL;
            gWorld->ko.bits.acted = 0;
            load_next_action_nop();
            /* the saved state, run by turn_wait_status_end and the like */
            gWorkBuf->savedState = turn_start_enemy_script;
            owner->fn = turn_start_enemy_script;
            /* enemy_front_sprite has to look again */
            for (i = 0; i < 8; i++)
                gWorld->slots[i]->turns.b.flags.bits.poseCached = 0;
            gWorld->ko.bits.marksHeld = 1;
        }
        else
        {
            owner->fn = turn_end;
        }
    }
    else
    {
        menu_palette_give_back();
        enter_task_state(owner, turn_build_commands);
    }
}

/* The first turn after a bro went down: the other one reacts to it before he does anything else. */
void ko_react_start(struct TaskNode *owner)
{
    if ((u8)is_unpacking())
        return;
    if (gWorld->displayFlags.bits.heroJumps)
        return;
    play_sound(gWorld->ko.bits.hero ? 3 : 0x15, -1);
    sprite_set_action(&gWorld->fig[1 ^ gWorld->ko.bits.hero]->body, 2,
                      gWorld->ko.bits.hero ? SPRITE_MARIO_KO : SPRITE_LUIGI_KO, 0);
    gWorld->ko.bits.state = KO_SEEN;
    owner->fn = ko_react_wait;
}

/* The bro who is still standing jumps to the one who is down to take him on his back; runs before the bros flee
 * or are attacked. owner->obj is the state after it. */
void ko_pick_up_start(struct TaskNode *owner)
{
    struct Actor *body;
    u32 dest_x;
    u32 dest_y;
    u32 images;

    if (gWorld->displayFlags.bits.heroJumps)
        return;
    dodge_signs_release();
    if (gWorld->ko.bits.hero)
    {
        body = &gWorld->fig[0]->body;
        dest_x = 0x28;
        dest_y = 0x7C;
        images = SPRITE_MARIO_KO;
    }
    else
    {
        body = &gWorld->fig[1]->body;
        dest_x = 0x36;
        dest_y = 0x5C;
        images = SPRITE_LUIGI_KO;
    }
    sprite_set_action(body, 3, images, 0);
    path_set_end(body, dest_x, dest_y, 0, 0x100);
    path_set_jump(body, 0x400, 0x20);
    enter_task_state(owner, ko_pick_up_land);
    play_sound(0x2B, -1);
}

/* Once the other bro is on his back, both are drawn by one bro's place, which becomes his home. */
void ko_pick_up_end(struct TaskNode *obj)
{
    struct Actor *part_other;
    struct Actor *part_active;
    struct ActorPart *fig_other;
    struct ActorPart *fig_active;

    fig_other = gWorld->fig[1 ^ gWorld->ko.bits.hero];
    part_other = &fig_other->body;
    fig_active = gWorld->fig[gWorld->ko.bits.hero];
    part_active = &fig_active->body;
    if (part_other->sprite->frame != 0)
    {
        fig_other->body.drawDepth = fig_active->body.drawDepth + 1;
    }
    if (part_other->sprite->flags.bits.animDone)
    {
        gWorld->brosFlags.bits.carrying = 1;
        sprite_set_action(part_other, 0, gWorld->ko.bits.hero ? SPRITE_MARIO_CARRIES : SPRITE_LUIGI_CARRIES,
                          0);
        sprite_set_action(part_active, 0, gWorld->ko.bits.hero ? SPRITE_LUIGI_ON_BACK : SPRITE_MARIO_ON_BACK,
                          0);
        part_other->part->homeX = part_other->posX;
        part_other->part->homeY = part_other->posY;
        part_other->part->homeZ = part_other->posZ;
        obj->fn = obj->obj;
    }
}

/* The carried bro is put down before a turn; gWorkBuf->savedState goes on after it. */
void ko_put_down_start(struct TaskNode *owner)
{
    struct Actor *part_other;
    struct Actor *part_active;
    struct Sprite *sprite_other;

    part_other = &gWorld->fig[1 ^ gWorld->ko.bits.hero]->body;
    part_active = &gWorld->fig[gWorld->ko.bits.hero]->body;
    gWorld->brosFlags.bits.carrying = 0;
    sprite_set_action(part_other, 5, gWorld->ko.bits.hero ? SPRITE_MARIO_KO : SPRITE_LUIGI_KO, 0);
    sprite_set_action(part_active, 0xA, gWorld->ko.bits.hero ? SPRITE_LUIGI_KO : SPRITE_MARIO_KO, 0);
    sprite_other = part_other->sprite;
    part_active->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    sprite_other->flags.bits.mode = ANIM_HOLD_LAST;
    part_active->posX -= 0x1600;
    owner->fn = ko_put_down_jump;
}

void ko_put_down_jump(struct TaskNode *owner)
{
    struct Actor *part_other;
    struct Actor *part_active;

    part_other = &gWorld->fig[1 ^ gWorld->ko.bits.hero]->body;
    if (part_other->sprite->flags.bits.animDone)
    {
        part_active = &gWorld->fig[gWorld->ko.bits.hero]->body;
        sprite_set_action(part_other, 6, 0, 0);
        sprite_set_action(part_active, 1, 0, 0);
        path_set_end(part_other, gWorld->ko.bits.hero ? 0x36 : 0x28, gWorld->ko.bits.hero ? 0x5C : 0x7C, 0,
                     0x100);
        path_set_jump(part_other, 0x400, 0x20);
        enter_task_state(owner, ko_put_down_land);
        play_sound(0x2B, -1);
    }
}

void ko_put_down_land(struct TaskNode *obj)
{
    struct Actor *hero = &gWorld->fig[1 ^ gWorld->ko.bits.hero]->body;

    if (!path_step(hero))
    {
        sprite_set_action(hero, 0, -1, 0);
        hero->part->homeX = hero->posX;
        hero->part->homeY = hero->posY;
        hero->part->homeZ = hero->posZ;
        gWorld->ko.bits.state = KO_SEEN;
        obj->fn = gWorkBuf->savedState;
        obj->timer = 0xA;
    }
}

extern struct BrosAttack gMarioBrosAttacks[];
extern struct BrosAttack gLuigiBrosAttacks[];

/* Lists the commands, solo attacks and Bros. Attacks the bro has learned. The Bros. Attack list counts as empty
 * when he can't pay for any of them. */
void turn_build_commands(struct TaskNode *obj)
{
    struct ActorPart *cur;
    struct ActorPart *other;
    s32 has_hero_a;
    s32 has_hero_b;
    s32 side;
    s32 i;
    struct BroStats *party_entry;
    struct BrosAttack *rows;
    s32 n_unaffordable;
    s32 n_list1;
    s32 bit;

    if (obj->timer != 0)
    {
        obj->timer--;
        return;
    }
    cur = gWorld->active;
    has_hero_a = 0;
    has_hero_b = 0;
    side = ~cur->id;
    cur->body.target = 0;
    for (i = 0; i < 8; i++)
    {
        other = gWorld->slots[i];
        if (&other->body != NULL && ACTOR_ACTIVE(&other->body))
        {
            part_cache_front_sprite(other);
            if (other->id == PART_ID_LUIGI)
                has_hero_b = 1;
            else if (other->id == PART_ID_MARIO)
                has_hero_a = 1;
        }
    }
    gWorld->ko.bits.marksHeld = 0;
    i = 0;
    gWorld->commands[i++] = COMMAND_SOLO;
    if (gWorld->fig[0] != NULL && gWorld->fig[1] != NULL && test_flag(gSaveData->roomFlags, NULL, 0x232))
        gWorld->commands[i++] = COMMAND_BROS;
    if (test_flag(gSaveData->roomFlags, NULL, 0x234))
        gWorld->commands[i++] = COMMAND_FLEE;
    if (test_flag(gSaveData->roomFlags, NULL, 0x233))
        gWorld->commands[i++] = COMMAND_ITEM;
    gWorld->commandCount = i;
    i = 0;
    gWorld->soloAttacks[i++] = 0;
    if (test_flag(gSaveData->roomFlags, NULL, 0x203))
        gWorld->soloAttacks[i++] = 1;
    if (side == 0)
    {
        if (test_flag(gSaveData->roomFlags, NULL, 0x208))
            gWorld->soloAttacks[i++] = 2;
    }
    else if (test_flag(gSaveData->roomFlags, NULL, 0x209))
        gWorld->soloAttacks[i++] = 2;
    gWorld->soloCount = i;
    party_entry = &gParty->bros[side];
    rows = gMarioBrosAttacks;
    if (side != 0)
        rows = gLuigiBrosAttacks;
    n_unaffordable = 0;
    n_list1 = 0;
    if (has_hero_a && has_hero_b)
    {
        bit = 1;
        if (side == 0)
        {
            for (i = 0; i < 3; i++)
            {
                if (party_entry->brosJump & bit)
                {
                    if (rows[i].cost > gWorld->active->bp)
                        n_unaffordable++;
                    gWorld->brosAttacks[n_list1++] = i;
                }
                bit <<= 1;
            }
            for (bit = 1; i < 6; i++)
            {
                if (party_entry->brosHammer & bit)
                {
                    if (rows[i].cost > gWorld->active->bp)
                        n_unaffordable++;
                    gWorld->brosAttacks[n_list1++] = i;
                }
                bit <<= 1;
            }
            for (bit = 1; i < 9; i++)
            {
                if (party_entry->brosHand & bit)
                {
                    if (rows[i].cost > gWorld->active->bp)
                        n_unaffordable++;
                    gWorld->brosAttacks[n_list1++] = i;
                }
                bit <<= 1;
            }
        }
        else
        {
            for (i = 0; i < 3; i++)
            {
                if (party_entry->brosJump & bit)
                {
                    if (rows[i].cost > gWorld->active->bp)
                        n_unaffordable++;
                    gWorld->brosAttacks[n_list1++] = i;
                }
                bit <<= 1;
            }
            for (bit = 1; i < 6; i++)
            {
                if (party_entry->brosHammer & bit)
                {
                    if (rows[i].cost > gWorld->active->bp)
                        n_unaffordable++;
                    gWorld->brosAttacks[n_list1++] = i;
                }
                bit <<= 1;
            }
            for (bit = 1; i < 9; i++)
            {
                if (party_entry->brosHand & bit)
                {
                    if (rows[i].cost > gWorld->active->bp)
                        n_unaffordable++;
                    gWorld->brosAttacks[n_list1++] = i;
                }
                bit <<= 1;
            }
        }
    }
    gWorld->brosCount = (n_list1 > n_unaffordable) ? n_list1 : 0;
    obj->fn = turn_bros_step_forward;
    set_cur_flags_pending(2);
}

/* The bro whose turn it is steps forward, the other one back. */
void turn_bros_step_forward(struct TaskNode *owner)
{
    struct ActorPart *bro;
    s32 i;
    u32 held;
    u32 slot;
    s32 x;

    for (i = 0; i < 2; i++)
    {
        bro = gWorld->fig[i];
        if (bro == NULL)
            continue;
        if (bro->body.mode.bits.side != SIDE_HERO)
            continue;
        held = bro->status & STATUS_NO_TURN;
        if (held != 0)
            continue;
        bro->body.dhStep = held; // 0
        if (i == 1)
        {
            if (gWorld->active == bro)
            {
                slot_set_vec(bro->slot, bro->homeX / 0x100 + 0x12, bro->body.baseY / 0x100, 0, i);
            }
            else
            {
                slot_set_vec(bro->slot, bro->homeX / 0x100 - 0x10, bro->body.baseY / 0x100, 0, i);
            }
        }
        else if (gWorld->fig[1] != NULL)
        {
            if (gWorld->active == bro)
            {
                slot = bro->slot;
                x = bro->homeX / 0x100 + 4;
            }
            else
            {
                slot = bro->slot;
                x = bro->homeX / 0x100 - 0x1E;
            }
            slot_set_vec(slot, x, bro->body.baseY / 0x100, 0, 1);
        }
        else
        {
            slot_set_vec(bro->slot, bro->homeX / 0x100 + 0xB, bro->body.baseY / 0x100, 0, 1);
        }
        slot_set_timer(bro->slot, 4);
        slot_start_motion(bro->slot, 0);
        if (bro->id == PART_ID_MARIO)
            sprite_set_action(&bro->body, HERO_STAND, SPRITE_MARIO_REST, 0);
        else
            sprite_set_action(&bro->body, HERO_STAND, SPRITE_LUIGI_REST, 0);
        // Moving left: flip the sprite.
        if (bro->body.targetX < bro->body.baseX)
            bro->body.sprite->oam.bits.flipX = 1;
    }
    owner->fn = turn_bros_stand;
}

void turn_bros_stand(struct TaskNode *owner)
{
    struct ActorPart *bro;
    u32 i;

    if (gWorld->fig[0] != NULL && gWorld->fig[0]->body.flags.bits.taskMoves)
        return;
    if (gWorld->fig[1] != NULL && gWorld->fig[1]->body.flags.bits.taskMoves)
        return;
    for (i = 0; i < 2; i++)
    {
        bro = gWorld->fig[i];
        if (bro != NULL && bro->body.mode.bits.side == SIDE_HERO)
        {
            if (bro == gWorld->active)
                sprite_set_action(&bro->body, 1, -1, 0);
            else
                sprite_set_action(&bro->body, -1, -1, 0);
            // Face right: clear the sprite's flip bit.
            bro->body.sprite->oam.bits.flipX = 0;
        }
    }
    MEM_COPY(map_table_palette(0xF), OBJ_PALETTE(14), 0x20);
    // The palette shadow changed.
    gSys.objPalDirty |= 0x4000;
    hint_window_open_sliding();
    owner->fn = turn_show_commands;
}

/* Puts the cursor of every list on what the bro picked last and shows the command blocks. */
void turn_show_commands(struct TaskNode *owner)
{
    s32 hero;
    s32 k;
    u32 pick;
    cursor_point_at_active(0xF);
    hero = ~gWorld->active->id;
    gWorld->commandCursor = CURSOR_AWAY;
    {
        s32 i;
        pick = gWorld->lastPick[LIST_SOLO][hero];
        gWorld->soloCursor = CURSOR_AWAY;
        if (pick != 0xFF)
        {
            for (i = 0; i < gWorld->soloCount; i++)
            {
                if (gWorld->soloAttacks[i] == pick)
                {
                    gWorld->soloCursor = i | CURSOR_AWAY;
                    break;
                }
            }
        }
    }
    {
        s32 i;
        pick = gWorld->lastPick[LIST_BROS][hero];
        gWorld->brosCursor = CURSOR_AWAY;
        if (pick != 0xFF)
        {
            for (i = 0; i < gWorld->brosCount; i++)
            {
                if (gWorld->brosAttacks[i] == pick)
                {
                    gWorld->brosCursor = i | CURSOR_AWAY;
                    break;
                }
            }
        }
    }
    gWorld->brosLevels = gParty->bros[hero].brosLevels;
    {
        s32 i;
        pick = gWorld->lastPick[LIST_ITEMS][hero];
        gWorld->itemCursor = CURSOR_AWAY;
        if (pick != 0xFF)
        {
            s32 sel;
            s32 row;
            for (i = 0; i < gWorld->itemCount; i++)
            {
                if (gWorld->items[i] >= pick)
                {
                    gWorld->itemCursor = i | CURSOR_AWAY;
                    break;
                }
            }

            sel = gWorld->itemCursor & CURSOR_ENTRY;
            row = gWorld->savedRow[hero][LIST_ITEMS];
            if ((sel - row) < 0)
            {
                sel += gWorld->itemCount;
            }
            if (gWorld->itemCount > 5)
            {
                sel -= row;
            }
            else
            {
                row = sel;
                sel = 0;
            }
            gWorld->savedScroll[hero][LIST_ITEMS] = sel;
            gWorld->savedRow[hero][LIST_ITEMS] = row;
            gWorld->item = 0xFF;
        }
    }
    for (k = 0; k < 3; k++)
    {
        gWorld->listScroll[k] = gWorld->savedScroll[hero][k];
        gWorld->listRow[k] = gWorld->savedRow[hero][k];
    }

    gWorld->targetSlot = gWorld->lastTarget[hero];
    gWorld->blockRadius = 0;
    gWorld->blockAngle = 0x7F;
    info_line_open();
    command_ring_show(gWorld->commandCount, gWorld->commands, 0);
    gWorld->menuMode = 0;
    gWorld->active->body.touchFlags.menu.inList = 0;
    owner->fn = turn_choose_command;
}

/* Bit n of a flag set. */
static inline u32 flag_bit(u32 flags, s32 n)
{
    return flags & (1 << n);
}

/* An attack's cost, which is higher in the languages other than English. */
static inline s32 scaled_cost(s32 cost)
{
    return gSys.lang != 0 ? cost + (gSys.lang * 2 + 10) : cost;
}

extern const u32 gStatusTable[];

/* The player turns the ring of command blocks and hits one by jumping. */
void turn_choose_command(struct TaskNode *owner)
{
    u32 cursor;
    u8 command;
    void (*next_state)(struct TaskNode *);

    bros_jump_by_buttons();
    cursor = command_ring_move_cursor(gWorld->commandCursor, gWorld->commandCount);
    gWorld->command = gWorld->commands[cursor];
    command = gWorld->command;
    if (cursor != gWorld->commandCursor)
    {
        gWorld->commandCursor = cursor;
        info_line_show((void *)((u32 *)gStatusTable[gSys.lang])[command]);
        gWorld->brosAttackRows = NULL;
    }
    if (command_block_check_hit(cursor) == 0)
    {
        return;
    }
    switch (command)
    {
    case COMMAND_SOLO:
        if (gWorld->soloCount > 1)
        {
            gWorld->active->body.touchFlags.menu.inList = 1;
            hint_window_set_mode(1);
            list_window_show(LIST_SOLO);
            owner->fn = turn_choose_solo_attack;
            info_line_release();
        }
        else
        {
            gWorld->soloAttack = command;
            turn_aim_solo_attack();
        }
        break;
    case COMMAND_BROS:
        gWorld->active->body.touchFlags.menu.inList = 1;
        hint_window_set_mode(3);
        list_window_show(LIST_BROS);
        gWorld->brosAttackRows =
            (gWorld->active == gWorld->slots[SLOT_MARIO]) ? gMarioBrosAttacks : gLuigiBrosAttacks;
        bros_level_icon_load();
        owner->fn = turn_choose_bros_attack;
        break;
    case COMMAND_ITEM:
        gWorld->active->body.touchFlags.menu.inList = 1;
        gWorld->itemCursor |= CURSOR_AWAY;
        hint_window_set_mode(6);
        owner->fn = turn_choose_item;
        list_window_show(LIST_ITEMS);
        hp_panel_load_tiles();
        break;
    case COMMAND_FLEE:
        command_ring_close(gWorld->commandRing);
        cursor_release();
        command &= gWorld->ko.byte;
        next_state = ko_pick_up_start;
        if (command == 0)
        {
            next_state = battle_end_start;
        }
        owner->fn = next_state;
        owner->obj = battle_end_start;
        info_line_release();
        return;
    default:
        return;
    }
    command_block_hop();
}

/* Goes on to the choice of a target, with the last one of the bro or else the enemy furthest left. */
void turn_aim_solo_attack(void)
{
    struct ActorPart *hero;
    struct ActorPart *target;
    struct ActorPart *fig;
    s32 i;
    u32 animRow;
    u8 *flags110;
    u32 oldFlags;
    u32 newFlags;
    const struct Attack *attack;

    hero = gWorld->active;
    if (target_pick_by_dpad(hero, SIDE_ENEMY) != 0)
    {
        target = NULL;
        i = 0;
        for (; i < 8; i++)
        {
            fig = gWorld->slots[i];
            if (fig->body.mode.bits.side != SIDE_ENEMY)
                continue;
            if (fig->attackFlags.bits.untargetable)
                continue;
            if (gWorld->targetSlot == fig->slot)
            {
                target = fig;
                break;
            }
            if (target != NULL && fig->body.baseX / 0x100 + fig->setup->ofsX >=
                                      target->body.baseX / 0x100 + target->setup->ofsX)
                continue;
            target = fig;
        }
        gWorld->target = &target->body;
        hero->body.target = &target->body;
        info_line_show_centered((void *)(*(*(u32 ***)target->template)[gSys.lang]));
        command_block_take_out();
        command_ring_show(1, NULL, 0);
        list_window_close();
        cursor_point_at_part(target, 0xD);
        hint_window_set_mode(2);
        /* the chosen command (command, bits 0-6) becomes the hero's animation row, bits 0-4 of attackFlags */
        animRow = gWorld->soloAttack & 0x7F;
        flags110 = &hero->attackFlags.byte;
        animRow &= 0x1F;
        oldFlags = *flags110;
        newFlags = ~0x1F;
        newFlags &= oldFlags;
        newFlags |= animRow;
        *flags110 = newFlags;
        if (hero == gWorld->slots[SLOT_MARIO])
            attack = gMarioSoloAttacks + ((newFlags << 27) >> 27);
        else
            attack = gLuigiSoloAttacks + ((newFlags << 27) >> 27);
        hero->body.attack = attack;
        gWorld->targetMode = SIDE_ENEMY;
        play_sound(SE_MENU_PICK, -1);
        gWorld->stateTask.fn = target_marks_show;
    }
}

void turn_choose_solo_attack(struct TaskNode *owner)
{
    struct ActorPart *active;
    s32 cursor;
    s32 last;

    if (!gWorld->hitFlags.bits.blocksKeys && (gSys.keys[0].pressed & (R_BUTTON | L_BUTTON)))
        play_sound(SE_KEY_BLOCKED, -1);
    active = gWorld->active;
    bros_jump_by_buttons();
    cursor = command_ring_move_cursor(gWorld->commandCursor, gWorld->commandCount);
    if (cursor != (gWorld->commandCursor & CURSOR_ENTRY))
    {
        struct Actor *body = &active->body;

        active->body.touchFlags.menu.inList = 0;
        if (body->sprite->anim == 0)
            sprite_set_action(body, 1, 0, 0);
        if (body->sprite->anim == 0xE)
            sprite_set_action(body, 1, 0, 0);
        active->body.touchFlags.menu.inList = 0;
        body->target = NULL;
        list_window_close();
        cursor_point_at_active(0xF);
        gWorld->soloAttack = 0xFF;
        gWorld->soloCursor |= CURSOR_AWAY;
        gWorld->commandCursor = cursor | CURSOR_AWAY;
        hint_window_set_mode(0);
        owner->fn = turn_choose_command;
    }
    else
    {
        cursor = gWorld->soloCursor & CURSOR_ENTRY;
        last = gWorld->soloCount - 1;
        if (gSys.keys[1].fired & DPAD_UP)
        {
            if (last != 0)
                play_sound(SE_MENU_MOVE, -1);
            cursor--;
        }
        if (gSys.keys[1].fired & DPAD_DOWN)
        {
            if (last != 0)
                play_sound(SE_MENU_MOVE, -1);
            cursor++;
        }
        if (cursor < 0)
            cursor = last;
        if (cursor > last)
            cursor = 0;
        gWorld->soloAttack = gWorld->soloAttacks[cursor];
        if (cursor != gWorld->soloCursor)
        {
            gWorld->soloCursor = cursor;
            cursor_place_in_list(
                cursor, LIST_SOLO,
                ((u8)((gWorld->active->status >> STATUS_SEALED_SHIFT) >> gWorld->soloAttack) ^ 1) & 1, 0);
            gWorld->cursor->sprite->priority.byte = 0;
        }
        if (command_block_check_hit(gWorld->commandCursor & CURSOR_ENTRY) > 0)
        {
            if (((u8)((gWorld->active->status >> STATUS_SEALED_SHIFT) >> gWorld->soloAttack) ^ 1) & 1)
                turn_aim_solo_attack();
            else
                play_sound(SE_MENU_REFUSE, -1);
        }
    }
}

/* Up and down pick the attack, L and R its level (slow, normal, expert). */
void turn_choose_bros_attack(struct TaskNode *owner)
{
    struct ActorPart *active;
    s32 cursor;
    s32 last;
    s32 sel;
    s32 level;
    s32 oldLevel;
    struct BrosAttack *row;
    struct BroStats *hero;
    u8 kind;
    u16 cost;
    s32 need;

    active = gWorld->active;
    bros_jump_by_buttons();
    cursor = command_ring_move_cursor(gWorld->commandCursor, gWorld->commandCount);
    if (cursor != (gWorld->commandCursor & CURSOR_ENTRY))
    {
        struct Actor *body = &active->body;

        active->body.touchFlags.menu.inList = 0;
        if (body->sprite->anim == 0)
            sprite_set_action(body, 1, 0, 0);
        if (body->sprite->anim == 0xE)
            sprite_set_action(body, 1, 0, 0);
        body->target = NULL;
        list_window_close();
        cursor_point_at_active(0xF);
        gWorld->brosAttack = 0xFF;
        gWorld->brosCursor |= CURSOR_AWAY;
        gWorld->commandCursor = cursor | CURSOR_AWAY;
        hint_window_set_mode(0);
        owner->fn = turn_choose_command;
        return;
    }

    cursor = gWorld->brosCursor & CURSOR_ENTRY;
    last = gWorld->brosCount - 1;
    if (gSys.keys[1].fired & DPAD_UP)
    {
        if (last != 0)
            play_sound(SE_MENU_MOVE, -1);
        cursor--;
    }
    else if (gSys.keys[1].fired & DPAD_DOWN)
    {
        if (last != 0)
            play_sound(SE_MENU_MOVE, -1);
        cursor++;
    }
    if (cursor < 0)
        cursor = last;
    if (cursor > last)
        cursor = 0;
    gWorld->brosAttack = gWorld->brosAttacks[cursor];
    sel = gWorld->brosAttack & 0x7F;
    level = (gWorld->brosLevels >> (sel * 2)) & 3;
    oldLevel = level;
    if (gSys.keys[1].pressed & R_BUTTON)
    {
        play_sound(SE_MENU_MOVE, -1);
        level++;
    }
    else if (gSys.keys[1].pressed & L_BUTTON)
    {
        play_sound(SE_MENU_MOVE, -1);
        level--;
    }
    if (level < 0)
        level = 2;
    if (level > 2)
        level = 0;
    row = gWorld->brosAttackRows + sel;
    gWorld->active->body.attack = &row->attack;
    if (cursor != gWorld->brosCursor)
    {
        gWorld->brosCursor = cursor;
        gWorld->turnFlags.bits.brosLevel = level;
        hero = &gParty->bros[~active->id];
        kind = sel > 2 ? (sel <= 5 ? 1 : 2) : 0;
        cost = 0;
        switch (kind)
        {
        case 0:
            if (flag_bit(hero->hintJump | hero->advancedJump, sel))
                cost = 10;
            break;
        case 1:
            if (flag_bit(hero->hintHammer | hero->advancedHammer, sel - 3))
                cost = 10;
            break;
        case 2:
            if (flag_bit(hero->hintHand | hero->advancedHand, sel - 6))
                cost = 10;
            break;
        }
        if (cost != 0)
            cost = scaled_cost(cost);
        cursor_place_in_list(cursor, LIST_BROS,
                             ((u8)((gWorld->active->status >> STATUS_SEALED_SHIFT) >> kind) ^ 1) & 1, cost);
        gWorld->cursor->sprite->priority.byte = 0;
        info_line_show((void *)row->text[gSys.lang][1]);
        bros_level_icon_show((u16)level);
    }
    else if (level != oldLevel)
    {
        gWorld->turnFlags.bits.brosLevel = level;
        gWorld->brosLevels = (gWorld->brosLevels & ~(3 << (sel * 2))) | (level << (sel * 2));
        list_window_show(LIST_BROS);
        bros_level_icon_show((u16)level);
    }
    bros_level_icon_step(level);
    if (command_block_check_hit(gWorld->commandCursor & CURSOR_ENTRY) <= 0)
        return;

    need = level <= 1 ? row->costEarly : row->cost;
    if (need <= active->bp)
    {
        u16 bits = active->status >> STATUS_SEALED_SHIFT;

        if (sel > 2 ? !(bits & (sel <= 5 ? 2 : 4)) : (bits ^ 1) & 1)
        {
            if (target_pick_by_dpad(active, SIDE_ENEMY) != 0)
            {
                struct ActorPart *best;
                struct ActorPart *obj;
                s32 i;

                best = NULL;
                i = 0;
                for (; i < 8; i++)
                {
                    obj = gWorld->slots[i];
                    if (obj->body.mode.bits.side != SIDE_ENEMY)
                        continue;
                    if (obj->attackFlags.bits.untargetable)
                        continue;
                    if (gWorld->targetSlot == obj->slot)
                    {
                        best = obj;
                        break;
                    }
                    if (best != NULL && obj->body.baseX / 0x100 + obj->setup->ofsX >=
                                            best->body.baseX / 0x100 + best->setup->ofsX)
                        continue;
                    best = obj;
                }
                gWorld->target = &best->body;
                active->body.target = &best->body;
                info_line_show_centered((void *)(*(*(u32 ***)best->template)[gSys.lang]));
                list_window_close();
                cursor_point_at_part(best, 0xD);
                command_block_take_out();
                command_ring_show(1, NULL, 0);
                hint_window_set_mode(5);
                active->attackFlags.bits.attack = sel + 3;
                gWorld->targetMode = SIDE_ENEMY;
                owner->fn = target_marks_show;
            }
            play_sound(SE_MENU_PICK, -1);
            return;
        }
    }
    play_sound(SE_MENU_REFUSE, -1);
}

extern u8 **gStatusTextTable[];

/* The walking pose for a figure's body (actions 0 and 0xE become 1). */
static inline void hero_actor_walk(struct Actor *actor)
{
    if (actor->sprite->anim == 0)
        sprite_set_action(actor, 1, 0, 0);
    if (actor->sprite->anim == 0xE)
        sprite_set_action(actor, 1, 0, 0);
}

/* The standing pose for a figure's body (action 1 becomes 0, then 0xE). */
static inline void hero_actor_stand(struct Actor *actor)
{
    if (actor->sprite->anim == 1)
    {
        sprite_set_action(actor, 0, 0, 0);
        if (actor->sprite->anim == 1)
            sprite_set_action(actor, 0xE, 0, 0);
    }
}

/* The body stands, loses its target and is in a list of the menu again. */
static inline void hero_actor_cancel(struct Actor *actor)
{
    hero_actor_stand(actor);
    actor->target = NULL;
    actor->touchFlags.menu.inList = 1;
}

/* An item can only be picked when it is of use to one of the bros. The first target is the bro whose turn it
 * is, unless only the other one needs it. */
void turn_choose_item(struct TaskNode *owner)
{
    s32 j;
    struct ActorPart *active;
    s32 cursor;
    s32 lastIndex;
    u32 item;
    s32 markStep;
    s32 i;
    s32 canUse;
    struct ActorPart *fig;
    struct ActorPart *target;

    if (!gWorld->hitFlags.bits.blocksKeys && (gSys.keys[0].pressed & (R_BUTTON | L_BUTTON)))
        play_sound(SE_KEY_BLOCKED, -1);
    active = gWorld->active;
    bros_jump_by_buttons();
    cursor = command_ring_move_cursor(gWorld->commandCursor, gWorld->commandCount);
    if (cursor != (gWorld->commandCursor & CURSOR_ENTRY))
    {
        struct Actor *body = &active->body;

        active->body.touchFlags.menu.inList = 0;
        if (body->sprite->anim == 0)
            sprite_set_action(body, 1, 0, 0);
        if (body->sprite->anim == 0xE)
            sprite_set_action(body, 1, 0, 0);
        body->target = NULL;
        list_window_close();
        cursor_point_at_active(0xF);
        for (j = 0; j < 2; j++)
            hp_panel_set_mode(j, 0);
        gWorld->item = 0xFF;
        gWorld->commandCursor = cursor | CURSOR_AWAY;
        hint_window_set_mode(0);
        owner->fn = turn_choose_command;
        return;
    }

    cursor = gWorld->itemCursor & CURSOR_ENTRY;
    lastIndex = gWorld->itemCount - 1;
    if (gSys.keys[1].fired & DPAD_UP)
    {
        if (lastIndex != 0)
            play_sound(SE_MENU_MOVE, -1);
        cursor--;
    }
    if (gSys.keys[1].fired & DPAD_DOWN)
    {
        if (lastIndex != 0)
            play_sound(SE_MENU_MOVE, -1);
        cursor++;
    }
    if (cursor < 0)
        cursor = lastIndex;
    if (cursor > lastIndex)
        cursor = 0;
    gWorld->item = gWorld->items[cursor];
    item = gWorld->item;
    gWorld->usedItem = &gItemTable[item];
    if (!(u8)is_unpacking())
    {
        switch (gWorld->usedItem->kind)
        {
        case ITEM_KIND_HEAL_HP:
            hp_panel_set_mode(0, 2);
            hp_panel_set_mode(1, 2);
            break;
        case ITEM_KIND_HEAL_BP:
            hp_panel_set_mode(0, 1);
            hp_panel_set_mode(1, 1);
            break;
        default:
            hp_panel_set_mode(0, 0);
            hp_panel_set_mode(1, 0);
            break;
        }
    }
    if (cursor != gWorld->itemCursor)
    {
        register u8 zero asm("r0");

        gWorld->itemCursor = cursor;
        cursor_place_in_list(cursor, LIST_ITEMS, 1, 0);
        gWorld->cursor->sprite->priority.byte = zero = 0;
        info_line_show(gItemTable[item].names[gSys.lang][1]);
    }
    markStep = command_block_check_hit(gWorld->commandCursor & CURSOR_ENTRY);
    if (gParty->items[item] == 0 || markStep <= 0)
        return;

    canUse = 0;
    for (i = 0; i < 2; i++)
    {
        fig = gWorld->fig[i];
        if (fig == NULL)
            continue;
        switch (gItemTable[item].kind)
        {
        case ITEM_KIND_HEAL_HP:
            if (fig->body.mode.bits.side == SIDE_HERO && fig->hp < fig->maxHp)
                canUse = 1;
            break;
        case ITEM_KIND_REVIVE:
            if (fig->body.mode.bits.side == SIDE_OUT)
                canUse = 1;
            break;
        case ITEM_KIND_HEAL_BP:
            if (fig->body.mode.bits.side == SIDE_HERO && fig->bp < fig->maxBp)
                canUse = 1;
            break;
        case ITEM_KIND_HEAL_HP_BP:
            if (fig->body.mode.bits.side == SIDE_HERO && (fig->hp < fig->maxHp || fig->bp < fig->maxBp))
                canUse = 1;
            break;
        case ITEM_KIND_CURE:
            if (fig->body.mode.bits.side != SIDE_HERO)
                break;
            switch (fig->gearEffect[1])
            {
            case GEAR_EFFECT_LIGHT:
                if (!(fig->status & STATUS_LIGHT))
                    canUse = 1;
                break;
            case GEAR_EFFECT_HEAVY:
                if (!(fig->status & STATUS_HEAVY))
                    canUse = 1;
                break;
            default:
                if ((fig->status & STATUS_WEIGHT) && (fig->turns.word & TURNS_WEIGHT))
                    canUse = 1;
                break;
            }
            if (fig->status & STATUS_CURABLE)
                canUse = 1;
            break;
        case ITEM_KIND_BOOST_A:
        case ITEM_KIND_BOOST_B:
            canUse = 1;
            break;
        }
    }
    if (canUse)
    {
        play_sound(SE_MENU_PICK, -1);
        switch (gWorld->usedItem->kind)
        {
        case ITEM_KIND_HEAL_HP:
            if (gWorld->usedItem->forBoth)
            {
                target = active;
                gWorld->targetMode = TARGET_BOTH | SIDE_HERO;
            }
            else
            {
                fig = other_hero(active);
                if (active->hp < active->maxHp || fig == NULL || fig->body.mode.bits.side == SIDE_OUT)
                    target = active;
                else
                    target = fig;
                gWorld->targetMode = SIDE_HERO;
            }
            active->body.target = &target->body;
            owner->fn = target_marks_show;
            break;
        case ITEM_KIND_REVIVE:
            target = other_hero(active);
            active->body.target = &target->body;
            gWorld->targetMode = SIDE_OUT;
            owner->fn = target_marks_show;
            break;
        case ITEM_KIND_HEAL_BP:
        {
            struct ActorPart *cand = other_hero(active);

            if (active->bp < active->maxBp || cand == NULL || cand->body.mode.bits.side == SIDE_OUT)
                target = active;
            else
                target = cand;
            active->body.target = &target->body;
            gWorld->targetMode = SIDE_HERO;
            owner->fn = target_marks_show;
            break;
        }
        case ITEM_KIND_HEAL_HP_BP:
        {
            struct ActorPart *cand = other_hero(active);

            if (active->hp < active->maxHp || active->bp < active->maxBp || cand == NULL ||
                cand->body.mode.bits.side == SIDE_OUT)
                target = active;
            else
                target = cand;
            gWorld->targetMode = SIDE_HERO;
            active->body.target = &target->body;
            owner->fn = target_marks_show;
            break;
        }
        case ITEM_KIND_CURE:
            fig = other_hero(active);
            if ((active->status & STATUS_CURABLE) || fig == NULL || fig->body.mode.bits.side == SIDE_OUT)
                target = active;
            else
                target = fig;
            switch (active->gearEffect[1])
            {
            case GEAR_EFFECT_LIGHT:
                if (!(active->status & STATUS_LIGHT))
                    target = active;
                break;
            case GEAR_EFFECT_HEAVY:
                if (!(active->status & STATUS_HEAVY))
                    target = active;
                break;
            default:
                if ((active->status & STATUS_WEIGHT) && (active->turns.word & TURNS_WEIGHT))
                    target = active;
                break;
            }
            gWorld->targetMode = SIDE_HERO;
            active->body.target = &target->body;
            owner->fn = target_marks_show;
            break;
        case ITEM_KIND_BOOST_A:
        case ITEM_KIND_BOOST_B:
            other_hero(active);
            target = active;
            active->body.target = &active->body;
            gWorld->targetMode = SIDE_HERO;
            owner->fn = target_marks_show;
            break;
        default:
            play_sound(SE_MENU_REFUSE, -1);
            return;
        }

        command_block_take_out();
        command_ring_show(1, NULL, 0);
        list_window_close();
        if (target != NULL)
        {
            if (gWorld->targetMode & TARGET_BOTH)
                info_line_show_centered(gStatusTextTable[gSys.lang][2]);
            else if (target->id < 0)
                info_line_show_centered(gStatusTextTable[gSys.lang][~target->id]);
            else
                info_line_show_centered((void *)(*target->template->names[gSys.lang]));
            if (target->body.mode.bits.side == SIDE_HERO)
                cursor_point_at_part(target, 0x11);
            else
                cursor_point_at_part(target, 0xD);
        }
        hint_window_set_mode(7);
        active->attackFlags.bits.attack = 0x1F;
    }
    else
    {
        play_sound(SE_MENU_REFUSE, -1);
    }
}

/* Puts a mark over everybody who can be picked now, except the one the cursor is on. Marks without use wait far
 * outside the screen. */
void target_marks_place(void)
{
    struct ActorPart *active = gWorld->active;
    struct Actor *target = active->body.target;
    struct SpriteNode *m = gWorld->targetMarks->chain;
    u8 mode;

    if (target != NULL)
    {
        m->x = active->body.baseX - 0x400;
        m->y = active->body.baseY;
        m->z = active->homeZ + 0x3000;
        m->flags.bits.flip = 1;
        m = m->next;
        if (gWorld->targetMode & TARGET_BOTH)
        {
            for (; m != NULL; m = m->next)
                m->x = 0x80000000;
            return;
        }
    }
    mode = gWorld->targetMode;
    if (mode != SIDE_OUT)
    {
        u32 side = mode & TARGET_SIDE;
        struct ActorPart **figSlot = gWorld->slots;
        u16 n = 8;
        u32 next;

        do
        {
            struct ActorPart *fig = *figSlot;

            if (fig->body.mode.bits.side == side && !fig->attackFlags.bits.untargetable &&
                &fig->body != target)
            {
                if (fig->body.mode.bits.side == SIDE_ENEMY)
                {
                    m->x = fig->body.baseX + (fig->setup->ofsX << 8);
                    m->y = fig->body.baseY + (fig->setup->ofsY << 8);
                    m->z = fig->body.baseZ + (fig->setup->ofsZ << 8);
                    m->flags.bits.flip = 0;
                }
                else
                {
                    m->x = fig->body.baseX + 0x400;
                    m->y = fig->body.baseY;
                    m->z = 0x800;
                    m->flags.bits.flip = 1;
                }
                m = m->next;
            }
            figSlot++;
            next = (n << 16) + 0xFFFF0000;
            n = next >> 16;
        } while (next != 0);
    }
    else
    {
        struct ActorPart **figp;

        if (m == NULL)
            return;
        figp = &gWorld->slots[SLOT_MARIO];
        if (actor_side(&(*figp)->body) != SIDE_OUT || (*figp)->attackFlags.bits.untargetable)
            figp = &gWorld->slots[SLOT_LUIGI];
        m->x = (*figp)->body.baseX + ((*figp)->setup->ofsX << 8);
        m->y = (*figp)->body.baseY + ((*figp)->setup->ofsY << 8);
        m->z = (*figp)->body.baseZ + 0x2000;
        m->flags.bits.flip = 1;
        m = m->next;
    }
    for (; m != NULL; m = m->next)
        m->x = 0x80000000;
}

/* Makes a mark for everybody on the target side. An item for both bros also gets a second cursor over the other
 * bro. */
void target_marks_show(struct TaskNode *owner)
{
    struct CommandRing *panel;
    struct SpriteNode *node;
    struct ActorPart **figSlot;
    struct ActorPart *fig;
    struct ActorPart *cand;
    struct Sprite *sprite;
    u32 side;
    u32 mode;
    s32 i;

    if (gWorld->cursor->motionLeft != 0)
        return;
    figSlot = gWorld->slots;
    gWorld->targetMarks = draw_node_take();
    gWorld->targetMarks->sprite = sprite_create(0x7001, 0x16, 1, 1);
    sprite_show(gWorld->targetMarks->sprite);
    mode = gWorld->targetMode;
    if (mode != SIDE_OUT)
    {
        /* a node for each targetable figure on that side */
        side = mode & TARGET_SIDE;
        gWorld->targetMarks->chain = NULL;
        for (i = 0; i < 8; i++)
        {
            fig = *figSlot;
            if (fig->body.mode.bits.side == side && !fig->attackFlags.bits.untargetable)
            {
                node = sprite_node_alloc(0x80000000, 0, 0);
                node->next = gWorld->targetMarks->chain;
                gWorld->targetMarks->chain = node;
            }
            figSlot++;
        }
    }
    else
    {
        node = sprite_node_alloc(0x80000000, 0, 0);
        node->next = NULL;
        gWorld->targetMarks->chain = node;
    }
    target_marks_place();
    panel = gWorld->commandRing;
    panel->index = 0;
    panel->hopSpeed = 0;
    if (gWorld->targetMode & TARGET_BOTH)
    {
        cand = other_active_hero(gWorld->active);
        if (cand != NULL)
        {
            sprite = sprite_create(0x7001, gWorld->cursor->sprite->anim, 2, 1);
            sprite_show(sprite);
            sprite->x = (cand->body.baseX / 0x100) + 0x20;
            sprite->y = (cand->body.baseY / 0x100) - 4;
            sprite->frame = gWorld->cursor->sprite->frame;
            sprite->frameTime = gWorld->cursor->sprite->frameTime + 1;
            gWorld->markerSprite = sprite;
        }
        owner->fn = turn_choose_both_bros;
    }
    else
    {
        owner->fn = turn_choose_target;
    }
}

extern u8 **gHeroMenuTextA[];

/* The player picks the target. Without one (the cursor on the bro himself) the block takes the choice back, as
 * L and R do. */
void turn_choose_target(struct TaskNode *owner)
{
    struct ActorPart *fig;
    struct Actor *target;
    struct Actor *actor;
    s32 idx;
    s32 i;

    fig = gWorld->active;
    target = fig->body.target;
    target_pick_by_dpad(fig, gWorld->targetMode);
    if (target != fig->body.target)
    {
        target = fig->body.target;
        if (target == NULL)
        {
            info_line_show_centered(gHeroMenuTextA[gSys.lang][0]);
            cursor_point_at_active(0xF);
            gWorld->active->body.touchFlags.menu.inList = 0;
        }
        else
        {
            struct ActorPart *owner28 = target->part;
            s16 hero = owner28->id;

            if (hero < 0)
            {
                u8 **text = gStatusTextTable[gSys.lang];

                if (hero != PART_ID_MARIO)
                    text++;
                info_line_show_centered(*text);
            }
            else
            {
                info_line_show_centered((void *)(*(*((u32 ***)owner28->template))[gSys.lang]));
            }
            if (target->mode.bits.side == SIDE_HERO)
                cursor_point_at_part(target->part, 0x11);
            else
                cursor_point_at_part(target->part, 0xD);
            gWorld->active->body.touchFlags.menu.inList = 1;
        }
        target_marks_place();
        play_sound(SE_MENU_MOVE, -1);
    }
    if (target == NULL)
        hero_actor_walk(&fig->body);
    else
        hero_actor_stand(&fig->body);

    if (gWorld->status.bits.confirm && target != NULL)
    {
        idx = ~gWorld->active->id;
        switch (gWorld->command)
        {
        case COMMAND_SOLO:
            gWorld->lastPick[LIST_SOLO][idx] = gWorld->soloAttack;
            gWorld->savedScroll[idx][LIST_SOLO] = gWorld->listScroll[LIST_SOLO];
            gWorld->savedRow[idx][LIST_SOLO] = gWorld->listRow[LIST_SOLO];
            break;
        case COMMAND_BROS:
        {
            u32 sel = gWorld->brosAttack;
            s16 mask = 3 << (sel * 2);
            gWorld->lastPick[LIST_BROS][idx] = sel;
            gParty->bros[idx].brosLevels =
                (gParty->bros[idx].brosLevels & ~mask) | (gWorld->brosLevels & mask);
            gWorld->savedScroll[idx][LIST_BROS] = gWorld->listScroll[LIST_BROS];
            gWorld->savedRow[idx][LIST_BROS] = gWorld->listRow[LIST_BROS];
            switch (gWorld->turnFlags.bits.brosLevel)
            {
            case 0:
                gWorld->brosFlags.bits.dims = 1;
                gWorld->brosFlags.bits.slowPress = 1;
                gWorld->brosFlags.bits.showButtons = 1;
                gWorld->brosFlags.bits.unused5 = 1;
                break;
            case 1:
                gWorld->brosFlags.bits.dims = 0;
                gWorld->brosFlags.bits.slowPress = 0;
                gWorld->brosFlags.bits.showButtons = 1;
                gWorld->brosFlags.bits.unused5 = 1;
                break;
            case 2:
                gWorld->brosFlags.bits.dims = 0;
                gWorld->brosFlags.bits.slowPress = 0;
                gWorld->brosFlags.bits.showButtons = 0;
                gWorld->brosFlags.bits.unused5 = 0;
                break;
            }
            break;
        }
        case COMMAND_ITEM:
        {
            struct ActorPart *f = target->part;
            u32 ok = 0;

            switch (gWorld->usedItem->kind)
            {
            case ITEM_KIND_HEAL_HP:
                if (f->hp < f->maxHp)
                    ok = 1;
                break;
            case ITEM_KIND_REVIVE:
                if (target->mode.bits.side == SIDE_OUT)
                    ok = 1;
                break;
            case ITEM_KIND_HEAL_BP:
                if (f->bp < f->maxBp)
                    ok = 1;
                break;
            case ITEM_KIND_HEAL_HP_BP:
                if (f->hp < f->maxHp || f->bp < f->maxBp)
                    ok = 1;
                break;
            case ITEM_KIND_CURE:
                switch (f->gearEffect[1])
                {
                default:
                    if ((f->status & STATUS_WEIGHT) && (f->turns.word & TURNS_WEIGHT))
                        ok = 1;
                    break;
                case GEAR_EFFECT_LIGHT:
                    if (!(f->status & STATUS_LIGHT))
                        ok = 1;
                    break;
                case GEAR_EFFECT_HEAVY:
                    if (!(f->status & STATUS_HEAVY))
                        ok = 1;
                    break;
                }
                if (f->status & STATUS_CURABLE)
                    ok = 1;
                break;
            case ITEM_KIND_BOOST_A:
            case ITEM_KIND_BOOST_B:
                ok = 1;
                break;
            }
            if (ok == 0)
            {
                play_sound(SE_MENU_REFUSE, -1);
                return;
            }
            gWorld->lastPick[LIST_ITEMS][idx] = gWorld->item;
            gWorld->savedScroll[idx][LIST_ITEMS] = gWorld->listScroll[LIST_ITEMS];
            gWorld->savedRow[idx][LIST_ITEMS] = gWorld->listRow[LIST_ITEMS];
            break;
        }
        }
        if (target->mode.bits.side == SIDE_ENEMY)
            gWorld->lastTarget[idx] = target->part->slot;
        if (gWorld->command == COMMAND_ITEM)
        {
            gWorkBuf->savedState = turn_load_item;
            owner->fn = target_marks_hide;
            for (i = 0; i < 8; i++)
                gWorld->slots[i]->turns.bits.poseCached = 0;
            gWorld->ko.bits.marksHeld = 1;
        }
        else
        {
            play_sound(SE_MENU_CONFIRM, -1);
            gWorkBuf->savedState = turn_load_attack;
            owner->fn = target_marks_hide;
            for (i = 0; i < 8; i++)
                gWorld->slots[i]->turns.bits.poseCached = 0;
            gWorld->ko.bits.marksHeld = 1;
        }
        command_ring_close(gWorld->commandRing);
        cursor_release();
        info_line_start_slide_out();
        hint_window_start_slide_out();
        menu_palette_borrow();
        return;
    }

    bros_jump_by_buttons();
    i = command_block_check_hit(0);
    if (gWorld->turnFlags.bits.noCancel)
        return;
    if (i >= 0 && !(gSys.keys[1].pressed & (R_BUTTON | L_BUTTON)))
        return;
    actor = &fig->body;
    hero_actor_cancel(actor);
    switch (gWorld->command)
    {
    case COMMAND_SOLO:
        if (gWorld->soloCount > 1)
        {
            gWorld->soloCursor |= CURSOR_AWAY;
            hint_window_set_mode(1);
            list_window_show(LIST_SOLO);
            info_line_release();
            command_block_put_back();
            command_ring_show(gWorld->commandCount, gWorld->commands, 0);
            gWorkBuf->savedState = turn_choose_solo_attack;
            owner->fn = target_marks_hide;
        }
        else
        {
            actor->touchFlags.menu.inList = 0;
            fig->body.target = NULL;
            cursor_point_at_active(0xF);
            gWorld->soloAttack = 0xFF;
            gWorld->commandCursor |= CURSOR_AWAY;
            hint_window_set_mode(0);
            command_block_put_back();
            command_ring_show(gWorld->commandCount, gWorld->commands, 0);
            gWorkBuf->savedState = turn_choose_command;
            owner->fn = target_marks_hide;
        }
        break;
    case COMMAND_BROS:
        gWorld->brosCursor |= CURSOR_AWAY;
        hint_window_set_mode(3);
        list_window_show(LIST_BROS);
        command_block_put_back();
        command_ring_show(gWorld->commandCount, gWorld->commands, 0);
        bros_level_icon_load();
        gWorkBuf->savedState = turn_choose_bros_attack;
        owner->fn = target_marks_hide;
        break;
    case COMMAND_ITEM:
        gWorld->itemCursor |= CURSOR_AWAY;
        hint_window_set_mode(6);
        list_window_show(LIST_ITEMS);
        command_block_put_back();
        command_ring_show(gWorld->commandCount, gWorld->commands, 0);
        gWorkBuf->savedState = turn_choose_item;
        owner->fn = target_marks_hide;
        break;
    }
    if (gWorld->commandCursor & CURSOR_AWAY)
        info_line_open();
    play_sound(SE_MENU_BACK, -1);
}

/* Like turn_choose_target for an item for both bros: it can only be confirmed or taken back. */
void turn_choose_both_bros(struct TaskNode *owner)
{
    struct ActorPart *bro;
    struct Actor *target;
    struct Actor *broActor;
    struct ActorPart *bro1;
    struct ActorPart *bro2;
    s32 broIndex;
    s32 blockResult;
    s32 i;

    bro = gWorld->active;
    target = bro->body.target;
    target_pick_by_dpad(bro, gWorld->targetMode);
    if (target != bro->body.target)
    {
        /* the target changed: update the help text, the cursor and the marker */
        target = bro->body.target;
        if (target == NULL)
        {
            info_line_show_centered(gHeroMenuTextA[gSys.lang][0]);
            cursor_point_at_active(0xF);
            gWorld->active->body.touchFlags.menu.inList = 0;
            if (gWorld->markerSprite != NULL)
                sprite_hide(gWorld->markerSprite);
        }
        else
        {
            info_line_show_centered(gStatusTextTable[gSys.lang][2]);
            cursor_point_at_part(target->part, 0x11);
            gWorld->active->body.touchFlags.menu.inList = 1;
            if (gWorld->markerSprite != NULL)
            {
                sprite_show(gWorld->markerSprite);
                gWorld->markerSprite->frame = 0;
                /* draw the marker just above the leader's sprite */
                gWorld->markerSprite->frameTime = gWorld->cursor->sprite->frameTime + 1;
            }
        }
        target_marks_place();
        play_sound(SE_MENU_MOVE, -1);
    }
    if (target == NULL)
        hero_actor_walk(&bro->body);
    else
        hero_actor_stand(&bro->body);
    broActor = &bro->body;
    if (gWorld->status.bits.confirm && target != NULL)
    {
        /* confirmed: remember the chosen command for this bro */
        broIndex = ~gWorld->active->id;
        gWorld->lastPick[LIST_ITEMS][broIndex] = gWorld->item;
        gWorld->savedScroll[broIndex][LIST_ITEMS] = gWorld->listScroll[LIST_ITEMS];
        gWorld->savedRow[broIndex][LIST_ITEMS] = gWorld->listRow[LIST_ITEMS];
        if (gWorld->markerSprite != NULL)
        {
            hidden_sprite_release(gWorld->markerSprite);
            gWorld->markerSprite = NULL;
        }
        bro1 = gWorld->fig[0];
        bro2 = gWorld->fig[1];
        /* only useful if a bro still standing is below max HP */
        if (!((bro1->body.mode.bits.side == SIDE_HERO && bro1->hp < bro1->maxHp) ||
              (bro2 != NULL && bro2->body.mode.bits.side == SIDE_HERO && bro2->hp < bro2->maxHp)))
        {
            play_sound(SE_MENU_REFUSE, -1);
        }
        else
        {
            gWorkBuf->savedState = turn_load_item;
            owner->fn = target_marks_hide;
            for (i = 0; i < 8; i++)
                gWorld->slots[i]->turns.bits.poseCached = 0;
            gWorld->ko.bits.marksHeld = 1;
            command_ring_close(gWorld->commandRing);
            cursor_release();
            info_line_start_slide_out();
            hint_window_start_slide_out();
            menu_palette_borrow();
        }
    }
    else
    {
        bros_jump_by_buttons();
        blockResult = command_block_check_hit(0);
        if (!gWorld->turnFlags.bits.noCancel &&
            (blockResult < 0 || (gSys.keys[1].pressed & (R_BUTTON | L_BUTTON))))
        {
            /* back out to the command blocks */
            if (gWorld->markerSprite != NULL)
            {
                hidden_sprite_release(gWorld->markerSprite);
                gWorld->markerSprite = NULL;
            }
            hero_actor_stand(broActor);
            broActor->target = NULL;
            broActor->touchFlags.menu.inList = 1;
            gWorld->itemCursor |= CURSOR_AWAY;
            hint_window_set_mode(6);
            list_window_show(LIST_ITEMS);
            command_block_put_back();
            command_ring_show(gWorld->commandCount, gWorld->commands, 0);
            gWorkBuf->savedState = turn_choose_item;
            owner->fn = target_marks_hide;
            if (gWorld->commandCursor & CURSOR_AWAY)
                info_line_open();
            play_sound(SE_MENU_BACK, -1);
        }
    }
}
