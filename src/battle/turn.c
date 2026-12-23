/* The turns of a battle, as states of gWorld->stateTask: who is next, what the statuses do at the start of a
 * turn, picking up a bro who is down, the player's choice of command, attack or item and target
 * (turn_choose_*), and the part in which somebody acts. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_end.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_rewards.h"
#include "battle/battle_screen.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/battle_steps.h"
#include "battle/bros/dodge.h"
#include "battle/damage.h"
#include "battle/status.h"
#include "battle/tile_window.h"
#include "battle/turn.h"
#include "gfx/archive.h"
#include "math/mt19937.h"
#include "script/battle_threads.h"
#include "script/battle_values.h"
#include "script/script_vars.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/battle_work.h"
#include "struct/bros_attack.h"
#include "struct/game_vars.h"
#include "struct/items.h"
#include "struct/menu_sound.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/world.h"
#include "system/gbplayer.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* The first round starts: everybody stands at home, gear raises the bros' POW and DEF, and the items the
 * player owns are listed. */
void battle_begin_rounds(struct TaskNode *task)
{
    s32 i;
    struct ActorPart *part;
    struct ActorPart *hero;
    u8 *slotList;
    u8 *slotFlags;
    s32 listCount;
    s32 slot;

    gbplayer_link_open();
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
    if (gWorld->heroes[1] != NULL)
    {
        hero = gWorld->heroes[1];
        if (hero->gearEffect[0] == GEAR_EFFECT_POW_UP)
            status_change_pow(hero, 0x180, 200);
        if (hero->gearEffect[1] == GEAR_EFFECT_DEF_UP)
            status_change_def(hero, 0x180, 200);
        gWorld->ko.bits.turnOrder = hero->gearEffect[1] == GEAR_EFFECT_AFTER_MARIO    ? 1
                                    : hero->gearEffect[1] == GEAR_EFFECT_BEFORE_MARIO ? 2
                                                                                      : 0;
    }
    hero = gWorld->heroes[0];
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
        hint_texts_set(0);
        for (bro = 0; bro < 2; bro++)
        {
            gWorld->lastPick[LIST_SOLO][bro] = 0xFF;
            gWorld->lastPick[LIST_BROS][bro] = 0xFF;
            gWorld->lastPick[LIST_ITEMS][bro] = 0xFF;
            gWorld->lastTarget[bro] = 0x80;
        }
        MEM_FILL(0x33333333, (void *)0x06017600, 0x200);
        gWorld->mode.bits.phase = 2;
        battle_raise_events(BATTLE_EVENT_BEGUN);
        gWorld->params->fadeColour = 0;
        task->fn = turn_end;
    }
}

/* Everything the last turn left on the eight battlers goes. The battle is over when a side has nobody
 * left. */
void turn_end(struct TaskNode *owner)
{
    s32 i;
    struct ActorPart *part;
    void (*next)(struct TaskNode *);

    for (i = 0; i < 8; i++)
    {
        part = gWorld->slots[i];
        if (part->body.onEnd != NULL)
            part->body.onEnd(&part->body);
        if (part->body.sprite != NULL)
        {
            contact_list_remove(&part->body);
            part->body.u.dx = 0;
            part->body.dy = 0;
            part->body.dh = 0;
            part->body.mode.bits.hurt = 0;
            part->body.showFlags.bits.paused = 0;
            part->body.attack = NULL;
            part->body.onEnd = NULL;
            part->body.onHit = NULL;
        }
    }
    release_added_tiles();
    if (gWorld->heroesLeft == 0 || gWorld->enemiesLeft == 0)
        next = battle_end_start;
    else
        next = turn_next_battler;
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
        cand = gWorld->heroes[0];
        luigiBlocked = 0;
        if (cand->body.mode.bits.side == SIDE_HERO && ~(cand->status & STATUS_NO_TURN) != 0 &&
            !gWorld->heroes[1]->attackFlags.bits.hadTurn)
            luigiBlocked = 1;
    }
    for (i = 0; i < 8; i++)
    {
        cand = gWorld->slots[i];
        if (!ACTOR_ACTIVE(&cand->body))
            continue;
        if (cand->attackFlags.bits.hadTurn)
            continue;
        if (cand->id == PART_ID_LUIGI && luigiBlocked && !gWorld->heroes[0]->attackFlags.bits.hadTurn)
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
        bro = gWorld->heroes[1];
        if (bro->body.mode.bits.side == SIDE_HERO)
        {
            switch (gWorld->ko.bits.turnOrder)
            {
            case 1:
                if (gWorld->heroes[0]->attackFlags.bits.hadTurn)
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
        if (--battler->turns.bits.down == 0)
        {
            status_end_down(battler);
            gWorkBuf->savedState = owner->fn;
            owner->fn = turn_wait_status_end;
        }
    }
    else if (battler->status & STATUS_TRIPPED)
    {
        if (--battler->turns.bits.down == 0)
        {
            hero_jump_in_place(&battler->body, 0x10, 0x500);
            gWorkBuf->savedState = owner->fn;
            owner->fn = turn_wait_got_up;
            battler->status &= ~STATUS_NO_TURN;
        }
    }
}

/* Gear gives the bro 2 HP or BP (or both) at the start of the turn; a bro who is carried is put down
 * before. */
void turn_regen_start(struct TaskNode *owner)
{
    void (*fn)(struct TaskNode *);

    if (gWorld->active->id < 0 && gWorld->brosFlags.bits.carrying &&
        ((gWorld->heroes[0]->status | gWorld->heroes[1]->status) & STATUS_DOWN) == 0)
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
        ((gWorld->heroes[0]->status | gWorld->heroes[1]->status) & STATUS_DOWN) == 0)
    {
        gWorkBuf->savedState = owner->fn;
        owner->fn = ko_put_down_start;
        return;
    }
    load_all_slot_effects();
    if ((battler->status & STATUS_POISONED) != 0 && battler->turns.b.byte0.bits.poison != 1)
    {
        poison_hurt(&battler->body);
        actor_show_hit(&battler->body);
        owner->fn = turn_poison_wait;
        return;
    }
    owner->fn = turn_count_statuses;
}

/* Counts the turns of the battler's statuses down and ends those that have run out. Who can't act is
 * skipped. */
void turn_count_statuses(struct TaskNode *owner)
{
    struct ActorPart *battler;

    battler = gWorld->active;
    if (gWorld->ko.bits.state != KO_DOWN || gWorld->brosFlags.bits.carrying ||
        ((gWorld->heroes[0]->status | gWorld->heroes[1]->status) & STATUS_NO_TURN))
        owner->fn = turn_act;
    else
        owner->fn = ko_react_start;

    if (battler->turns.b.flags.bits.sealed)
    {
        if (--battler->turns.bits.sealed == 0)
            battler->status &= ~STATUS_SEALED;
    }
    if (battler->status & STATUS_POW)
    {
        if (--battler->turns.bits.pow == 0)
        {
            battler->status &= ~STATUS_POW;
            battler->powScale = 0x100;
        }
    }
    if (battler->status & STATUS_DEF)
    {
        if (--battler->turns.bits.def == 0)
        {
            battler->status &= ~STATUS_DEF;
            battler->defScale = 0x100;
        }
    }
    if (battler->status & STATUS_SPEED)
    {
        if (--battler->turns.bits.speed == 0)
        {
            battler->status &= ~STATUS_SPEED;
            battler->speedScale = 0x100;
        }
    }
    if (battler->status & STATUS_POISON_SHORT)
    {
        if (--battler->turns.bits.poison == 0)
        {
            if ((battler->status & STATUS_NO_TURN) == 0)
            {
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
        if (--battler->turns.bits.weight == 0)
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
            bro1 = gWorld->heroes[0];
            bro2 = gWorld->heroes[1];
            if (bro1 != NULL && bro1->body.mode.bits.side == SIDE_HERO)
                bro1->body.attack = NULL;
            if (bro2 != NULL && bro2->body.mode.bits.side == SIDE_HERO)
                bro2->body.attack = NULL;
            gWorld->ko.bits.acted = 0;
            load_attack_nop();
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
    sprite_set_action(&gWorld->heroes[1 ^ gWorld->ko.bits.hero]->body, 2,
                      gWorld->ko.bits.hero ? SPRITE_MARIO_KO : SPRITE_LUIGI_KO, 0);
    gWorld->ko.bits.state = KO_SEEN;
    owner->fn = ko_react_wait;
}

/* The bro who is still standing jumps to the one who is down to take him on his back; runs before the bros
 * flee or are attacked. owner->obj is the state after it. */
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
        body = &gWorld->heroes[0]->body;
        dest_x = 0x28;
        dest_y = 0x7C;
        images = SPRITE_MARIO_KO;
    }
    else
    {
        body = &gWorld->heroes[1]->body;
        dest_x = 0x36;
        dest_y = 0x5C;
        images = SPRITE_LUIGI_KO;
    }
    sprite_set_action(body, 3, images, 0);
    path_set_end(body, dest_x, dest_y, 0, 0x100);
    path_set_jump(body, 0x400, 0x20);
    enter_task_state(owner, ko_pick_up_land);
    play_sound(SE_BRO_JUMP, -1);
}

/* Once the other bro is on his back, both are drawn by one bro's place, which becomes his home. */
void ko_pick_up_end(struct TaskNode *obj)
{
    struct Actor *part_other;
    struct Actor *part_active;
    struct ActorPart *fig_other;
    struct ActorPart *fig_active;

    fig_other = gWorld->heroes[1 ^ gWorld->ko.bits.hero];
    part_other = &fig_other->body;
    fig_active = gWorld->heroes[gWorld->ko.bits.hero];
    part_active = &fig_active->body;
    if (part_other->sprite->frame != 0)
        fig_other->body.drawDepth = fig_active->body.drawDepth + 1;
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

    part_other = &gWorld->heroes[1 ^ gWorld->ko.bits.hero]->body;
    part_active = &gWorld->heroes[gWorld->ko.bits.hero]->body;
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

    part_other = &gWorld->heroes[1 ^ gWorld->ko.bits.hero]->body;
    if (part_other->sprite->flags.bits.animDone)
    {
        part_active = &gWorld->heroes[gWorld->ko.bits.hero]->body;
        sprite_set_action(part_other, 6, 0, 0);
        sprite_set_action(part_active, 1, 0, 0);
        path_set_end(part_other, gWorld->ko.bits.hero ? 0x36 : 0x28, gWorld->ko.bits.hero ? 0x5C : 0x7C, 0,
                     0x100);
        path_set_jump(part_other, 0x400, 0x20);
        enter_task_state(owner, ko_put_down_land);
        play_sound(SE_BRO_JUMP, -1);
    }
}

void ko_put_down_land(struct TaskNode *obj)
{
    struct Actor *hero = &gWorld->heroes[1 ^ gWorld->ko.bits.hero]->body;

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

/* Adds those of three Bros. Attacks (from `i` up to `end`) that the bro has learned */
#define LIST_BROS_ATTACKS(learned, end)            \
    for (; i < (end); i++)                         \
    {                                              \
        if ((learned) & bit)                       \
        {                                          \
            if (rows[i].cost > gWorld->active->bp) \
                tooDear++;                         \
            gWorld->brosAttacks[listed++] = i;     \
        }                                          \
        bit <<= 1;                                 \
    }

/* Lists the commands, solo attacks and Bros. Attacks the bro has learned. The Bros. Attack list counts as
 * empty when he can't pay for any of them. */
void turn_build_commands(struct TaskNode *obj)
{
    struct ActorPart *cur;
    struct ActorPart *other;
    s32 hasMario;
    s32 hasLuigi;
    s32 side;
    s32 i;
    struct BroStats *stats;
    struct BrosAttack *rows;
    s32 tooDear;
    s32 listed;
    s32 bit;

    if (obj->timer != 0)
    {
        obj->timer--;
        return;
    }
    cur = gWorld->active;
    hasMario = 0;
    hasLuigi = 0;
    side = ~cur->id;
    cur->body.target = NULL;
    for (i = 0; i < 8; i++)
    {
        other = gWorld->slots[i];
        if (&other->body != NULL && ACTOR_ACTIVE(&other->body))
        {
            part_cache_front_sprite(other);
            if (other->id == PART_ID_LUIGI)
                hasLuigi = 1;
            else if (other->id == PART_ID_MARIO)
                hasMario = 1;
        }
    }
    gWorld->ko.bits.marksHeld = 0;
    i = 0;
    gWorld->commands[i++] = COMMAND_SOLO;
    if (gWorld->heroes[0] != NULL && gWorld->heroes[1] != NULL &&
        test_flag(gGameVars->roomFlags, NULL, FLAG_BROS_ATTACKS))
        gWorld->commands[i++] = COMMAND_BROS;
    if (test_flag(gGameVars->roomFlags, NULL, FLAG_FLEE))
        gWorld->commands[i++] = COMMAND_FLEE;
    if (test_flag(gGameVars->roomFlags, NULL, FLAG_ITEMS))
        gWorld->commands[i++] = COMMAND_ITEM;
    gWorld->commandCount = i;
    i = 0;
    gWorld->soloAttacks[i++] = 0;
    if (test_flag(gGameVars->roomFlags, NULL, FLAG_HAMMERS))
        gWorld->soloAttacks[i++] = 1;
    if (side == 0)
    {
        if (test_flag(gGameVars->roomFlags, NULL, FLAG_FIREBRAND))
            gWorld->soloAttacks[i++] = 2;
    }
    else if (test_flag(gGameVars->roomFlags, NULL, FLAG_THUNDERHAND))
        gWorld->soloAttacks[i++] = 2;
    gWorld->soloCount = i;
    stats = &gParty->bros[side];
    rows = gMarioBrosAttacks;
    if (side != 0)
        rows = gLuigiBrosAttacks;
    tooDear = 0;
    listed = 0;
    if (hasMario && hasLuigi)
    {
        bit = 1;
        if (side == 0)
        {
            i = 0;
            LIST_BROS_ATTACKS(stats->brosJump, 3);
            bit = 1;
            LIST_BROS_ATTACKS(stats->brosHammer, 6);
            bit = 1;
            LIST_BROS_ATTACKS(stats->brosHand, 9);
        }
        else
        {
            i = 0;
            LIST_BROS_ATTACKS(stats->brosJump, 3);
            bit = 1;
            LIST_BROS_ATTACKS(stats->brosHammer, 6);
            bit = 1;
            LIST_BROS_ATTACKS(stats->brosHand, 9);
        }
    }
    gWorld->brosCount = (listed > tooDear) ? listed : 0;
    obj->fn = turn_bros_step_forward;
    battle_raise_events_and_pause(BATTLE_EVENT_BRO_TURN);
}

/* The bro whose turn it is steps forward, the other one back. */
void turn_bros_step_forward(struct TaskNode *owner)
{
    struct ActorPart *bro;
    s32 i;

    for (i = 0; i < 2; i++)
    {
        bro = gWorld->heroes[i];
        if (bro == NULL)
            continue;
        if (bro->body.mode.bits.side != SIDE_HERO)
            continue;
        if (bro->status & STATUS_NO_TURN)
            continue;
        bro->body.dhStep = 0;
        if (i == 1)
        {
            if (gWorld->active == bro)
                slot_set_target(bro->slot, bro->homeX / 0x100 + 0x12, bro->body.baseY / 0x100, 0, 1);
            else
                slot_set_target(bro->slot, bro->homeX / 0x100 - 0x10, bro->body.baseY / 0x100, 0, 1);
        }
        else if (gWorld->heroes[1] != NULL)
        {
            if (gWorld->active == bro)
                slot_set_target(bro->slot, bro->homeX / 0x100 + 4, bro->body.baseY / 0x100, 0, 1);
            else
                slot_set_target(bro->slot, bro->homeX / 0x100 - 0x1E, bro->body.baseY / 0x100, 0, 1);
        }
        else
        {
            slot_set_target(bro->slot, bro->homeX / 0x100 + 0xB, bro->body.baseY / 0x100, 0, 1);
        }
        slot_set_move_time(bro->slot, 4);
        slot_start_motion(bro->slot, 0);
        if (bro->id == PART_ID_MARIO)
            sprite_set_action(&bro->body, HERO_STAND, SPRITE_MARIO_REST, 0);
        else
            sprite_set_action(&bro->body, HERO_STAND, SPRITE_LUIGI_REST, 0);
        if (bro->body.targetX < bro->body.baseX)
            bro->body.sprite->oam.bits.flipX = 1;
    }
    owner->fn = turn_bros_stand;
}

void turn_bros_stand(struct TaskNode *owner)
{
    struct ActorPart *bro;
    u32 i;

    if (gWorld->heroes[0] != NULL && gWorld->heroes[0]->body.flags.bits.taskMoves)
        return;
    if (gWorld->heroes[1] != NULL && gWorld->heroes[1]->body.flags.bits.taskMoves)
        return;
    for (i = 0; i < 2; i++)
    {
        bro = gWorld->heroes[i];
        if (bro != NULL && bro->body.mode.bits.side == SIDE_HERO)
        {
            if (bro == gWorld->active)
                sprite_set_action(&bro->body, 1, -1, 0);
            else
                sprite_set_action(&bro->body, -1, -1, 0);
            bro->body.sprite->oam.bits.flipX = 0;
        }
    }
    MEM_COPY(battle_picture_palette(0xF), OBJ_PALETTE(14), 0x20);
    gSys.objPalDirty |= 1 << 14;
    hint_window_open_sliding();
    owner->fn = turn_show_commands;
}

/* Puts the cursor of every list on what the bro picked last and shows the command blocks. */
void turn_show_commands(struct TaskNode *owner)
{
    s32 hero;
    s32 k;
    u32 pick;

    cursor_point_at_active(CURSOR_ON_ACTIVE);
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
            if (sel - row < 0)
                sel += gWorld->itemCount;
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
    gWorld->hintMode = HINT_COMMANDS;
    gWorld->active->body.touchFlags.menu.inList = 0;
    owner->fn = turn_choose_command;
}

/* Bit n of a flag set. */
static inline u32 flag_bit(u32 flags, s32 n)
{
    return flags & (1 << n);
}

/* The cursor that points at a Bros. Attack with an advanced form has a sign beside it, in the player's
 * language. Returns the first animation of that cursor; `english` is the one with the English sign. */
static inline s32 advanced_cursor(s32 english)
{
    return gSys.lang != 0 ? english + (gSys.lang * 2 + 10) : english;
}

extern const u32 gStatusTable[];

/* A bro who stands gets ready to jump (action 1) while the player looks for a command block. */
static inline void bro_get_ready(struct Actor *bro)
{
    if (bro->sprite->anim == 0)
        sprite_set_action(bro, 1, 0, 0);
    if (bro->sprite->anim == 0xE)
        sprite_set_action(bro, 1, 0, 0);
}

/* The bro stands again (action 0, or 0xE where 0 looks the same) */
static inline void bro_stand(struct Actor *bro)
{
    if (bro->sprite->anim == 1)
    {
        sprite_set_action(bro, 0, 0, 0);
        if (bro->sprite->anim == 1)
            sprite_set_action(bro, 0xE, 0, 0);
    }
}

/* Moves the cursor of a list with up and down; it goes round at both ends. */
#define LIST_MOVE_CURSOR(cursor, last)    \
    if (gSys.keys[1].fired & DPAD_UP)     \
    {                                     \
        if ((last) != 0)                  \
            play_sound(SE_MENU_MOVE, -1); \
        cursor--;                         \
    }                                     \
    if (gSys.keys[1].fired & DPAD_DOWN)   \
    {                                     \
        if ((last) != 0)                  \
            play_sound(SE_MENU_MOVE, -1); \
        cursor++;                         \
    }                                     \
    if (cursor < 0)                       \
        cursor = last;                    \
    if (cursor > (last))                  \
        cursor = 0;

/* The target of the last turn if it is still there, else the enemy furthest left */
static inline struct ActorPart *first_target(void)
{
    struct ActorPart *target = NULL;
    struct ActorPart *enemy;
    s32 i;

    for (i = 0; i < 8; i++)
    {
        enemy = gWorld->slots[i];
        if (enemy->body.mode.bits.side != SIDE_ENEMY)
            continue;
        if (enemy->attackFlags.bits.untargetable)
            continue;
        if (gWorld->targetSlot == enemy->slot)
        {
            target = enemy;
            break;
        }
        if (target != NULL && enemy->body.baseX / 0x100 + enemy->setup->ofsX >=
                                  target->body.baseX / 0x100 + target->setup->ofsX)
            continue;
        target = enemy;
    }
    return target;
}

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
        return;
    switch (command)
    {
    case COMMAND_SOLO:
        if (gWorld->soloCount > 1)
        {
            gWorld->active->body.touchFlags.menu.inList = 1;
            hint_window_set_mode(HINT_SOLO_LIST);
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
        hint_window_set_mode(HINT_BROS_LIST);
        list_window_show(LIST_BROS);
        gWorld->brosAttackRows =
            (gWorld->active == gWorld->slots[SLOT_MARIO]) ? gMarioBrosAttacks : gLuigiBrosAttacks;
        bros_level_icon_load();
        owner->fn = turn_choose_bros_attack;
        break;
    case COMMAND_ITEM:
        gWorld->active->body.touchFlags.menu.inList = 1;
        gWorld->itemCursor |= CURSOR_AWAY;
        hint_window_set_mode(HINT_ITEM_LIST);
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
            next_state = battle_end_start;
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
    const struct Attack *attack;

    hero = gWorld->active;
    if (target_pick_by_dpad(hero, SIDE_ENEMY) != 0)
    {
        target = first_target();
        gWorld->target = &target->body;
        hero->body.target = &target->body;
        info_line_show_centered(*target->template->names[gSys.lang]);
        command_block_take_out();
        command_ring_show(1, NULL, 0);
        list_window_close();
        cursor_point_at_part(target, CURSOR_ON_ENEMY);
        hint_window_set_mode(HINT_SOLO_TARGET);
        hero->attackFlags.bits.attack = gWorld->soloAttack & 0x7F;
        if (hero == gWorld->slots[SLOT_MARIO])
            attack = &gMarioSoloAttacks[hero->attackFlags.bits.attack];
        else
            attack = &gLuigiSoloAttacks[hero->attackFlags.bits.attack];
        hero->body.attack = attack;
        gWorld->targetMode = SIDE_ENEMY;
        play_sound(SE_MENU_PICK, -1);
        gWorld->stateTask.fn = target_marks_show;
    }
}

/* Whether the bro can use attacks of that kind (0 jump, 1 hammer, 2 hand), or an ailment keeps him from it */
#define CAN_USE(bro, kind) (((u8)(((bro)->status >> STATUS_SEALED_SHIFT) >> (kind)) ^ 1) & 1)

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
        bro_get_ready(body);
        active->body.touchFlags.menu.inList = 0;
        body->target = NULL;
        list_window_close();
        cursor_point_at_active(CURSOR_ON_ACTIVE);
        gWorld->soloAttack = 0xFF;
        gWorld->soloCursor |= CURSOR_AWAY;
        gWorld->commandCursor = cursor | CURSOR_AWAY;
        hint_window_set_mode(HINT_COMMANDS);
        owner->fn = turn_choose_command;
    }
    else
    {
        cursor = gWorld->soloCursor & CURSOR_ENTRY;
        last = gWorld->soloCount - 1;
        LIST_MOVE_CURSOR(cursor, last);
        gWorld->soloAttack = gWorld->soloAttacks[cursor];
        if (cursor != gWorld->soloCursor)
        {
            gWorld->soloCursor = cursor;
            cursor_place_in_list(cursor, LIST_SOLO, CAN_USE(gWorld->active, gWorld->soloAttack), 0);
            sprite_set_priorities(gWorld->cursor->sprite, 0);
        }
        if (command_block_check_hit(gWorld->commandCursor & CURSOR_ENTRY) > 0)
        {
            if (CAN_USE(gWorld->active, gWorld->soloAttack))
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
    u16 cursorAnim;
    s32 need;

    active = gWorld->active;
    bros_jump_by_buttons();
    cursor = command_ring_move_cursor(gWorld->commandCursor, gWorld->commandCount);
    if (cursor != (gWorld->commandCursor & CURSOR_ENTRY))
    {
        struct Actor *body = &active->body;

        active->body.touchFlags.menu.inList = 0;
        bro_get_ready(body);
        body->target = NULL;
        list_window_close();
        cursor_point_at_active(CURSOR_ON_ACTIVE);
        gWorld->brosAttack = 0xFF;
        gWorld->brosCursor |= CURSOR_AWAY;
        gWorld->commandCursor = cursor | CURSOR_AWAY;
        hint_window_set_mode(HINT_COMMANDS);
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
        cursorAnim = 0;
        switch (kind)
        {
        case 0:
            if (flag_bit(hero->hintJump | hero->advancedJump, sel))
                cursorAnim = 10;
            break;
        case 1:
            if (flag_bit(hero->hintHammer | hero->advancedHammer, sel - 3))
                cursorAnim = 10;
            break;
        case 2:
            if (flag_bit(hero->hintHand | hero->advancedHand, sel - 6))
                cursorAnim = 10;
            break;
        }
        if (cursorAnim != 0)
            cursorAnim = advanced_cursor(cursorAnim);
        cursor_place_in_list(cursor, LIST_BROS, CAN_USE(gWorld->active, kind), cursorAnim);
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
                struct ActorPart *best = first_target();

                gWorld->target = &best->body;
                active->body.target = &best->body;
                info_line_show_centered(*best->template->names[gSys.lang]);
                list_window_close();
                cursor_point_at_part(best, CURSOR_ON_ENEMY);
                command_block_take_out();
                command_ring_show(1, NULL, 0);
                hint_window_set_mode(HINT_BROS_TARGET);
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

/* The bro stands in front of a list again, without a target. */
static inline void bro_choose_again(struct Actor *actor)
{
    bro_stand(actor);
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
        bro_get_ready(body);
        body->target = NULL;
        list_window_close();
        cursor_point_at_active(CURSOR_ON_ACTIVE);
        for (j = 0; j < 2; j++)
            hp_panel_set_mode(j, HP_PANEL_HP_AND_BP);
        gWorld->item = 0xFF;
        gWorld->commandCursor = cursor | CURSOR_AWAY;
        hint_window_set_mode(HINT_COMMANDS);
        owner->fn = turn_choose_command;
        return;
    }

    cursor = gWorld->itemCursor & CURSOR_ENTRY;
    lastIndex = gWorld->itemCount - 1;
    LIST_MOVE_CURSOR(cursor, lastIndex);
    gWorld->item = gWorld->items[cursor];
    item = gWorld->item;
    gWorld->usedItem = &gItemTable[item];
    if (!(u8)is_unpacking())
    {
        switch (gWorld->usedItem->kind)
        {
        case ITEM_KIND_HEAL_HP:
            hp_panel_set_mode(0, HP_PANEL_HP);
            hp_panel_set_mode(1, HP_PANEL_HP);
            break;
        case ITEM_KIND_HEAL_BP:
            hp_panel_set_mode(0, HP_PANEL_BP);
            hp_panel_set_mode(1, HP_PANEL_BP);
            break;
        default:
            hp_panel_set_mode(0, HP_PANEL_HP_AND_BP);
            hp_panel_set_mode(1, HP_PANEL_HP_AND_BP);
            break;
        }
    }
    if (cursor != gWorld->itemCursor)
    {
        gWorld->itemCursor = cursor;
        cursor_place_in_list(cursor, LIST_ITEMS, 1, 0);
        sprite_set_priorities(gWorld->cursor->sprite, 0);
        info_line_show(gItemTable[item].names[gSys.lang][1]);
    }
    markStep = command_block_check_hit(gWorld->commandCursor & CURSOR_ENTRY);
    if (gParty->items[item] == 0 || markStep <= 0)
        return;

    canUse = 0;
    for (i = 0; i < 2; i++)
    {
        fig = gWorld->heroes[i];
        if (fig == NULL)
            continue;
        CHECK_ITEM_USEFUL(gItemTable[item].kind, fig, canUse);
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
        case ITEM_KIND_BATTLE_POW:
        case ITEM_KIND_BATTLE_DEF:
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
                info_line_show_centered(*target->template->names[gSys.lang]);
            if (target->body.mode.bits.side == SIDE_HERO)
                cursor_point_at_part(target, CURSOR_ON_BRO);
            else
                cursor_point_at_part(target, CURSOR_ON_ENEMY);
        }
        hint_window_set_mode(HINT_ITEM_TARGET);
        active->attackFlags.bits.attack = 0x1F;
    }
    else
    {
        play_sound(SE_MENU_REFUSE, -1);
    }
}

/* Puts a mark over everybody who can be picked now, except the one the cursor is on. Marks without use wait
 * far outside the screen. */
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
        s16 n;

        for (n = 8; n != 0; n--)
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
        }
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

/* Makes a mark for everybody on the target side. An item for both bros also gets a second cursor over the
 * other bro. */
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
            gWorld->nameSign = sprite;
        }
        owner->fn = turn_choose_both_bros;
    }
    else
    {
        owner->fn = turn_choose_target;
    }
}

extern u8 **gHeroMenuTextA[];

/* The target marks go and the turn goes on with `next`. The marks of the statuses stand still until the next
 * choice, and enemy_front_sprite has to look again. */
#define LEAVE_TARGET_CHOICE(next)                    \
    gWorkBuf->savedState = next;                     \
    owner->fn = target_marks_hide;                   \
    for (i = 0; i < 8; i++)                          \
        gWorld->slots[i]->turns.bits.poseCached = 0; \
    gWorld->ko.bits.marksHeld = 1

/* Everything the menu shows goes. */
static inline void menu_close(void)
{
    command_ring_close(gWorld->commandRing);
    cursor_release();
    info_line_start_slide_out();
    hint_window_start_slide_out();
    menu_palette_borrow();
}

/* Takes the choice of a target back: the command blocks return and the turn goes on with `next`. */
#define GO_BACK_TO(next)                                          \
    command_block_put_back();                                     \
    command_ring_show(gWorld->commandCount, gWorld->commands, 0); \
    gWorkBuf->savedState = next;                                  \
    owner->fn = target_marks_hide

/* The player picks the target. Without one (the cursor on the bro himself) the block takes the choice back,
 * as L and R do. */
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
            cursor_point_at_active(CURSOR_ON_ACTIVE);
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
                info_line_show_centered((void *)*owner28->template->names[gSys.lang]);
            }
            if (target->mode.bits.side == SIDE_HERO)
                cursor_point_at_part(target->part, CURSOR_ON_BRO);
            else
                cursor_point_at_part(target->part, CURSOR_ON_ENEMY);
            gWorld->active->body.touchFlags.menu.inList = 1;
        }
        target_marks_place();
        play_sound(SE_MENU_MOVE, -1);
    }
    if (target == NULL)
        bro_get_ready(&fig->body);
    else
        bro_stand(&fig->body);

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
            case ITEM_KIND_BATTLE_POW:
            case ITEM_KIND_BATTLE_DEF:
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
            LEAVE_TARGET_CHOICE(turn_load_item);
        }
        else
        {
            play_sound(SE_MENU_CONFIRM, -1);
            LEAVE_TARGET_CHOICE(turn_load_attack);
        }
        menu_close();
        return;
    }

    bros_jump_by_buttons();
    i = command_block_check_hit(0);
    if (gWorld->turnFlags.bits.noCancel)
        return;
    if (i >= 0 && !(gSys.keys[1].pressed & (R_BUTTON | L_BUTTON)))
        return;
    actor = &fig->body;
    bro_choose_again(actor);
    switch (gWorld->command)
    {
    case COMMAND_SOLO:
        if (gWorld->soloCount > 1)
        {
            gWorld->soloCursor |= CURSOR_AWAY;
            hint_window_set_mode(HINT_SOLO_LIST);
            list_window_show(LIST_SOLO);
            info_line_release();
            GO_BACK_TO(turn_choose_solo_attack);
        }
        else
        {
            actor->touchFlags.menu.inList = 0;
            fig->body.target = NULL;
            cursor_point_at_active(CURSOR_ON_ACTIVE);
            gWorld->soloAttack = 0xFF;
            gWorld->commandCursor |= CURSOR_AWAY;
            hint_window_set_mode(HINT_COMMANDS);
            GO_BACK_TO(turn_choose_command);
        }
        break;
    case COMMAND_BROS:
        gWorld->brosCursor |= CURSOR_AWAY;
        hint_window_set_mode(HINT_BROS_LIST);
        list_window_show(LIST_BROS);
        command_block_put_back();
        command_ring_show(gWorld->commandCount, gWorld->commands, 0);
        bros_level_icon_load();
        gWorkBuf->savedState = turn_choose_bros_attack;
        owner->fn = target_marks_hide;
        break;
    case COMMAND_ITEM:
        gWorld->itemCursor |= CURSOR_AWAY;
        hint_window_set_mode(HINT_ITEM_LIST);
        list_window_show(LIST_ITEMS);
        GO_BACK_TO(turn_choose_item);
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
            cursor_point_at_active(CURSOR_ON_ACTIVE);
            gWorld->active->body.touchFlags.menu.inList = 0;
            if (gWorld->nameSign != NULL)
                sprite_hide(gWorld->nameSign);
        }
        else
        {
            info_line_show_centered(gStatusTextTable[gSys.lang][2]);
            cursor_point_at_part(target->part, CURSOR_ON_BRO);
            gWorld->active->body.touchFlags.menu.inList = 1;
            if (gWorld->nameSign != NULL)
            {
                sprite_show(gWorld->nameSign);
                gWorld->nameSign->frame = 0;
                /* draw the marker just above the leader's sprite */
                gWorld->nameSign->frameTime = gWorld->cursor->sprite->frameTime + 1;
            }
        }
        target_marks_place();
        play_sound(SE_MENU_MOVE, -1);
    }
    if (target == NULL)
        bro_get_ready(&bro->body);
    else
        bro_stand(&bro->body);
    broActor = &bro->body;
    if (gWorld->status.bits.confirm && target != NULL)
    {
        /* confirmed: remember the chosen command for this bro */
        broIndex = ~gWorld->active->id;
        gWorld->lastPick[LIST_ITEMS][broIndex] = gWorld->item;
        gWorld->savedScroll[broIndex][LIST_ITEMS] = gWorld->listScroll[LIST_ITEMS];
        gWorld->savedRow[broIndex][LIST_ITEMS] = gWorld->listRow[LIST_ITEMS];
        if (gWorld->nameSign != NULL)
        {
            hidden_sprite_release(gWorld->nameSign);
            gWorld->nameSign = NULL;
        }
        bro1 = gWorld->heroes[0];
        bro2 = gWorld->heroes[1];
        /* only useful if a bro still standing is below max HP */
        if (!((bro1->body.mode.bits.side == SIDE_HERO && bro1->hp < bro1->maxHp) ||
              (bro2 != NULL && bro2->body.mode.bits.side == SIDE_HERO && bro2->hp < bro2->maxHp)))
        {
            play_sound(SE_MENU_REFUSE, -1);
        }
        else
        {
            LEAVE_TARGET_CHOICE(turn_load_item);
            menu_close();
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
            if (gWorld->nameSign != NULL)
            {
                hidden_sprite_release(gWorld->nameSign);
                gWorld->nameSign = NULL;
            }
            bro_choose_again(broActor);
            gWorld->itemCursor |= CURSOR_AWAY;
            hint_window_set_mode(HINT_ITEM_LIST);
            list_window_show(LIST_ITEMS);
            GO_BACK_TO(turn_choose_item);
            if (gWorld->commandCursor & CURSOR_AWAY)
                info_line_open();
            play_sound(SE_MENU_BACK, -1);
        }
    }
}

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
                    motion_step(obj);
                obj->state(obj);
                if (obj->state == 0)
                {
                    /* the state ended: stop its motion */
                    if (obj->part->id < 0)
                        obj->sprite->animSpeed = 0x10;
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
            modes |= SIDE_BIT(obj->mode.bits.side);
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

/* Runs the turn's action until nobody is busy. While an enemy attacks, A and B make the bros dodge by a jump
 * or with the hammer, whichever the attack asks for; the buttons of a bro who can't only buzz. */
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
        return;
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
            index = 8;
    }
    else
    {
        index = 0;
    }
    owner->index = index;
    owner->fn = turn_regen_effect;
    load_effect_sprites(gItemEffects[(u16)owner->index]);
}

/* After a Bros. Attack that was done perfectly often enough, the bros find out that it has an advanced
 * form. */
void turn_finish_action(struct TaskNode *owner)
{
    struct ActorPart *mario;
    struct ActorPart *luigi;
    u32 pick;

    owner->fn = turn_finish_action;
    if (battle_is_idle() == 0)
        return;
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
            pick = bros_move_count_perfect();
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
        return;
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
            break;
    }
    if (i == 8)
    {
        /* the round is over */
        battle_raise_events_and_pause(BATTLE_EVENT_ROUND_OVER);
    }
    battle_raise_events_and_pause(BATTLE_EVENT_ENEMY_TURN_OVER);
}
