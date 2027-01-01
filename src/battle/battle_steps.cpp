/* The course of a battle, as states of gWorld->stateTask: whose turn it is, what the statuses do at the start
 * of it, the player's choice (turn_choose_*), acting, the end of the battle, experience and coins, the level
 * up, the hint scene and the game over. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_map.h"
#include "battle/battle_rewards.h"
#include "battle/battle_screen.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/battle_steps.h"
#include "battle/battle_vram.h"
#include "battle/bros/dodge.h"
#include "battle/bros/item_use.h"
#include "battle/damage.h"
#include "battle/game_over.h"
#include "battle/level_up.h"
#include "battle/result_screen.h"
#include "battle/status.h"
#include "battle/tile_window.h"
#include "battle/turn.h"
#include "effect/battle_effects.h"
#include "gba/oam.h"
#include "gfx/archive.h"
#include "gfx/sprite.h"
#include "math/mt19937.h"
#include "script/battle_values.h"
#include "script/script_vars.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_params.h"
#include "struct/battle_sound.h"
#include "struct/battle_work.h"
#include "struct/bros_attack.h"
#include "struct/game_vars.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/menu_sound.h"
#include "struct/palette_fader.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/songs.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/text_obj.h"
#include "struct/tile_window.h"
#include "struct/wipe_task.h"
#include "struct/world.h"
#include "system/gbplayer.h"
#include "system/heap.h"
#include "system/interwork_glue.h"
#include "system/party.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* TaskNode.step of the task that begins a bro's turn */
#define REGEN_HP 1

#define REGEN_BP 2

#include "data/battle/battle_steps/gStatusTextPtrs_refs.inc"

u8 *gStatusTextPtrs[] = {
#include "data/battle/battle_steps/gStatusTextPtrs.inc"
};

u8 **gBroNames[] = {
#include "data/battle/battle_steps/gBroNames.inc"
};

/* x of a mark that is not shown */
#define MARK_NOWHERE 0x80000000

u8 **gHeroMenuTextA[] = {
#include "data/battle/battle_steps/gHeroMenuTextA.inc"
};

#define MAX_EXP 999999U

/* The palettes of the labels: a number that still counts is dim */
#define LABEL_LIT TILEMAP_PALETTE(8)

#define LABEL_DIM 0x9000

u8 **gNoRewardTexts[] = {
#include "data/battle/battle_steps/gNoRewardTexts.inc"
};

u8 **gTextLangTable[] = {
#include "data/battle/battle_steps/gTextLangTable.inc"
};

/* the names of the commands, by language */
u8 **gCommandNames[] = {
#include "data/battle/battle_steps/gCommandNames.inc"
};

#include "data/battle/battle_steps/gBlockGameHelpPtrs_refs.inc"

void *gBlockGameHelpPtrs[] = {
#include "data/battle/battle_steps/gBlockGameHelpPtrs.inc"
};

/* result_count_add: no x for the arrow */
#define ARROW_LEFT_OF_GAIN -1234

/* ==========================================================================
 * The experience of the bros
 * ========================================================================== */

/* The experience of Mario or Luigi */
static u32 bro_exp(ActorPart *bro)
{
    if (bro->id == PART_ID_MARIO)
        return gParty->bros[PARTY_MARIO].exp;
    else
        return gParty->bros[PARTY_LUIGI].exp;
}

#define SPRITE_LEVEL_UP 0x7003

/* The rows of the bonus (World.commandCursor) */
enum BonusStat
{
    BONUS_HP,
    BONUS_BP,
    BONUS_POW,
    BONUS_DEF,
    BONUS_SPEED,
    BONUS_STACHE
};

#define MAX_LEVEL 99

/* The "level up" sign of the language */
static u32 level_up_sign(void)
{
    switch (gSys.lang)
    {
    case LANG_ENGLISH:
        return SPRITE_LEVEL_UP_ENGLISH;
    case LANG_FRENCH:
        return SPRITE_LEVEL_UP_FRENCH;
    case LANG_GERMAN:
        return SPRITE_LEVEL_UP_GERMAN;
    case LANG_ITALIAN:
        return SPRITE_LEVEL_UP_ITALIAN;
    case LANG_SPANISH:
        return SPRITE_LEVEL_UP_SPANISH;
    }
}

/* timer of the digit roulette: frame within the current digit (low 11 bits), digit index above */
#define ROULETTE_FRAME_MASK 0x7FF

#define ROULETTE_DIGIT_SHIFT 11

static void battle_begin_wait(TaskNode *task);
static void turn_end(TaskNode *owner);
static void turn_next_battler(TaskNode *task);
static void turn_start(TaskNode *owner);
static void turn_regen_start(TaskNode *owner);
static void turn_regen_load(TaskNode *owner);
static void turn_regen_effect(TaskNode *owner);
static void turn_regen_apply(TaskNode *owner);
static void turn_regen_wait(TaskNode *owner);

static void turn_poison_check(TaskNode *owner);
static void turn_poison_wait(TaskNode *owner);
static void turn_count_statuses(TaskNode *owner);
static void turn_act(TaskNode *owner);
static void turn_wait_status_end(TaskNode *owner);
static void ko_react_start(TaskNode *owner);

static void turn_wait_got_up(TaskNode *owner);
static void ko_react_wait(TaskNode *owner);
static void ko_pick_up_land(TaskNode *owner);
static void ko_pick_up_end(TaskNode *obj);
static void turn_start_enemy_script(TaskNode *owner);
static void ko_put_down_start(TaskNode *owner);
static void ko_put_down_jump(TaskNode *owner);
static void ko_put_down_land(TaskNode *obj);

static void turn_build_commands(TaskNode *obj);
static void turn_bros_step_forward(TaskNode *owner);
static void turn_bros_stand(TaskNode *owner);
static void turn_show_commands(TaskNode *owner);
static void turn_choose_command(TaskNode *owner);
static void turn_aim_solo_attack(void);
static void turn_choose_solo_attack(TaskNode *owner);
static void turn_choose_bros_attack(TaskNode *owner);
static void turn_choose_item(TaskNode *owner);

static void target_marks_show(TaskNode *owner);
static void target_marks_hide(TaskNode *owner);

static void turn_load_item(TaskNode *owner);
static void turn_load_attack(TaskNode *owner);
static void turn_choose_both_bros(TaskNode *owner);
static void turn_wait_enemy_script(TaskNode *owner);
static void turn_start_attack(TaskNode *owner);
static void turn_drain_start(TaskNode *owner);
static void turn_finish_action(TaskNode *owner);
static void turn_check_sides(TaskNode *owner);

static void battle_end_start(TaskNode *owner);
static void battle_end_save_bros(TaskNode *owner);
static void battle_end_won(TaskNode *owner);
static void battle_end_count_rewards(TaskNode *owner);
static void battle_end_lost(TaskNode *owner);
static void battle_end_fled(TaskNode *owner);
static void battle_fled_start(TaskNode *owner);
static void battle_fled_run(TaskNode *owner);

static void result_screen_load(TaskNode *owner);
static void result_screen_wait_load(TaskNode *owner);
static void result_bros_walk_up(TaskNode *owner);
static void result_draw_rewards(TaskNode *owner);
static void result_count_draw(ResultCount *count);
static void result_count_draw_total(ResultCount *count);
static void result_counts_start(TaskNode *owner);
static void result_count_up(TaskNode *owner);

static void level_up_find_bro(TaskNode *owner);
static void level_up_load_gfx(TaskNode *owner);
static void level_up_wait_load(TaskNode *owner);
static void level_up_bro_jumps(TaskNode *owner);
static void level_number_draw_big(TaskNode *obj);
static void level_number_shrink(TaskNode *obj);
static void level_number_draw(TaskNode *owner);

static void level_up_bro_lands(TaskNode *owner);
static void level_up_raise_level(TaskNode *owner);
static void level_up_slide_start(TaskNode *owner);
static void level_up_slide_left(TaskNode *owner);
static void level_up_show_stats(TaskNode *owner);
static void level_up_count_stats(TaskNode *owner);

static void bonus_cursor_slide_in(TaskNode *owner);
static void bonus_cursor_ready(TaskNode *owner);
static void bonus_choose_stat(TaskNode *owner);
static void bonus_roulette_start(TaskNode *owner);
static void bonus_roulette_run(TaskNode *owner);
static void bonus_roulette_slow_down(TaskNode *owner);
static void bonus_roulette_stop(TaskNode *owner);
static void bonus_burst_wait(TaskNode *owner);
static void bonus_show_points(TaskNode *owner);
static void bonus_add_points(TaskNode *owner);
static void bonus_count_up(TaskNode *owner);

static void level_up_wait_pose(TaskNode *owner);
static void level_up_wait_key(TaskNode *owner);
static void level_up_border_start(TaskNode *owner);
static void level_up_border_anim(TaskNode *owner);
static void level_up_bro_returns(TaskNode *owner);
static void level_up_new_number(TaskNode *owner);
static void level_up_ring_start(TaskNode *owner);
static void level_up_ring_grow(TaskNode *owner);

static void battle_end_finish(TaskNode *owner);
static void level_up_banner_anim(TaskNode *owner);
static void level_up_darken(TaskNode *owner);
static void level_up_hold_dark(TaskNode *owner);
static void bonus_cursor_slide_out(TaskNode *owner);
static void hint_window_set_mode(u8 mode);
static bool battle_is_idle(void);
static void reward_icons_draw(void);

static void hint_scene_other_turns(TaskNode *owner);
static void hint_scene_other_asks(TaskNode *owner);
static void hint_scene_other_gets_it(TaskNode *owner);
static void hint_scene_cheer(TaskNode *owner);
static void game_over_text_falls(TaskNode *owner);
static void game_over_wipe_start(TaskNode *owner);
static void reward_add_drop(const PartTemplate *tmpl, s32 bonus, s32 sure);
static void reward_add_mushrooms(void);

static void hint_scene_start(TaskNode *owner);
static void hint_scene_asked(TaskNode *owner);
static void hint_scene_told(TaskNode *owner);
static void hint_scene_cheer_end(TaskNode *owner);
static void game_over_wait_panels(TaskNode *owner);
static void game_over_prepare_bg(TaskNode *owner);
static void game_over_wipe_pause(TaskNode *owner);
static void game_over_wipe_done(void *shape);

/* The number of the level below the signs */
static TaskNode *level_number_add(s32 level)
{
    TaskNode *number = task_list_add(&gWorld->drawTasks, level_number_draw_big);

    number->x = 120;
    if (level <= 9)
        number->x = 116;

    number->y = 58;
    number->index = to_bcd(level);
    number->timer = 0;
    return number;
}

/* 8.8 fixed point */
#define FACTOR_1_1 0x119

#define FACTOR_1_2 0x133
#define FACTOR_1_3 0x14C

void *gHintControls[] = {
#include "data/battle/battle_steps/gHintControls.inc"
};

void *gHintControlsOneBlock[] = {
#include "data/battle/battle_steps/gHintControlsOneBlock.inc"
};

#include "data/battle/battle_steps/gJapaneseCommandNames_refs.inc"

/* "Solo Attack!", "Bros. Attack!", "Item!" and "Run!" in Japanese, in the characters of the Japanese game; nothing
 * uses them */
void *gJapaneseCommandNames[] = {
#include "data/battle/battle_steps/gJapaneseCommandNames.inc"
};

void *const *gHintTexts[][3] = {
#include "data/battle/battle_steps/gHintTexts.inc"
};

/* Actions of SPRITE_EMOTE; gEmoteDurations has their times */
enum HintEmote
{
    EMOTE_NOTICES = 0,
    EMOTE_ASKS = 1,
    EMOTE_IDEA = 3
};

#define SPRITE_GAME_OVER 0x7009

/* The first round starts: everybody stands at home, gear raises the bros' POW and DEF, and the items the
 * player owns are listed. */
void battle_begin_rounds(TaskNode *task)
{
    ActorPart *hero;

    gbplayer_link_open();

    for (s32 i = 0; i < 8; i++)
    {
        ActorPart *part = gWorld->slots[i];

        if (part->hp != 0)
        {
            part->body.baseX = part->body.pos.x = part->homeX;
            part->body.baseY = part->body.pos.y = part->homeY;
            part->body.baseZ = part->body.pos.z = part->homeZ;
        }

        part->turnCount = 0;
    }

    if (gWorld->heroes[1] != NULL)
    {
        hero = gWorld->heroes[1];
        if (hero->gearEffect[WORN_BADGE] == GEAR_EFFECT_POW_UP)
            status_change_pow(hero, 0x180, 200);
        if (hero->gearEffect[WORN_PANTS] == GEAR_EFFECT_DEF_UP)
            status_change_def(hero, 0x180, 200);

        gWorld->turnOrder = hero->gearEffect[WORN_PANTS] == GEAR_EFFECT_AFTER_MARIO ? TURN_ORDER_AFTER_MARIO
                            : hero->gearEffect[WORN_PANTS] == GEAR_EFFECT_BEFORE_MARIO
                                ? TURN_ORDER_BEFORE_MARIO
                                : TURN_ORDER_BY_SPEED;
    }

    hero = gWorld->heroes[0];
    if (hero->gearEffect[WORN_BADGE] == GEAR_EFFECT_POW_UP)
        status_change_pow(hero, 0x180, 200);
    if (hero->gearEffect[WORN_PANTS] == GEAR_EFFECT_DEF_UP)
        status_change_def(hero, 0x180, 200);

    s32 listCount = 0;
    u8 *slotList = gWorld->items;
    u8 *owned = gParty->items;

    for (s32 slot = 0; slot < 18; slot++)
    {
        if (owned[slot] != ITEM_NEVER_HAD && owned[slot] != 0)
        {
            slotList[listCount] = slot;
            listCount++;
        }
    }

    gWorld->itemCount = listCount;
    gWorld->round = 1;
    task->fn = battle_begin_wait;
}

/* ==========================================================================
 * Turns: the start, the end and who goes next
 * ========================================================================== */

/* Once the screen has faded in: nothing has been picked yet, and the first turn can start. */
static void battle_begin_wait(TaskNode *task)
{
    if (!battle_fade_running())
    {
        gWorld->tileWindow->load_frames();
        hint_texts_set(0);

        for (s32 bro = 0; bro < 2; bro++)
        {
            gWorld->lastPick[LIST_SOLO][bro] = NOT_PICKED;
            gWorld->lastPick[LIST_BROS][bro] = NOT_PICKED;
            gWorld->lastPick[LIST_ITEMS][bro] = NOT_PICKED;
            gWorld->lastTarget[bro] = NO_LAST_TARGET;
        }

        gMemFill(ALL_PIXELS(3), OBJ_TILES(BOX_TILE), 16 * TILE_SIZE_4BPP);
        gWorld->phase = BATTLE_PHASE_TURNS;
        battle_raise_events(BATTLE_EVENT_BEGUN);
        gWorld->params->fadeColour = 0;
        task->fn = turn_end;
    }
}

/* Everything the last turn left on the eight battlers goes. The battle is over when a side has nobody
 * left. */
static void turn_end(TaskNode *owner)
{
    void (*next)(TaskNode *);

    for (s32 i = 0; i < 8; i++)
    {
        ActorPart *part = gWorld->slots[i];

        if (part->body.onEnd != NULL)
            part->body.onEnd(&part->body);

        /* a battler with a sprite: its contacts, hurt and attack are cleared */
        if (part->body.sprite != NULL)
        {
            contact_list_remove(&part->body);
            part->body.dx = 0;
            part->body.dy = 0;
            part->body.dh = 0;
            part->body.hurt = 0;
            part->body.paused = 0;
            part->body.attack = NULL;
            part->body.onEnd = NULL;
            part->body.onHit = NULL;
        }
    }

    /* the tiles that the turn added are released */
    release_added_tiles();

    if (gWorld->heroesLeft == 0 || gWorld->enemiesLeft == 0)
        next = battle_end_start;
    else
        next = turn_next_battler;

    owner->fn = next;
}

/* Picks who has the next turn: among the battlers that had none this round the fastest one, ties broken at
 * random. Gear can make a bro the first of all or put Luigi right before or after Mario. When everybody had a
 * turn, the next round starts. task->step tells turn_start what the bro's gear gives back (REGEN_HP,
 * REGEN_BP). */
static void turn_next_battler(TaskNode *task)
{
    ActorPart *cand;
    ActorPart *target = NULL;
    s32 bestScore = 0;
    s32 ties = 0;
    s32 luigiBlocked = 0;

    /* with a fixed order, Luigi can be held back until Mario has had his turn */
    if (gWorld->turnOrder != TURN_ORDER_BY_SPEED)
    {
        cand = gWorld->heroes[0];
        luigiBlocked = 0;

        /* A bug: the second condition is always true. Meant is that Mario can act. */
        if (cand->body.side == SIDE_HERO && ~(cand->status & STATUS_NO_TURN) != 0 &&
            !gWorld->heroes[1]->hadTurn)
        {
            luigiBlocked = 1;
        }
    }

    /* the fastest battler who has not had a turn yet */
    for (s32 i = 0; i < 8; i++)
    {
        s32 score;

        cand = gWorld->slots[i];
        if (cand->body.side != SIDE_HERO && cand->body.side != SIDE_ENEMY)
            continue;
        if (cand->hadTurn)
            continue;

        /* Luigi waits while Mario can still act */
        if (cand->id == PART_ID_LUIGI && luigiBlocked && !gWorld->heroes[0]->hadTurn)
            continue;

        /* gear can put a battler first of all */
        if (cand->gearEffect[WORN_PANTS] != GEAR_EFFECT_FIRST)
            score = cand->speed * cand->speedScale / 256;
        else
            score = S32_MAX;

        /* a tie: each battler of the tie has the same chance */
        if (score != bestScore || rand_below(++ties, mt19937_next()) != 0)
        {
            if (score <= bestScore)
                continue;

            ties = 1;
        }

        target = cand;
        bestScore = score;
    }

    /* everybody has had a turn: a new round starts */
    if (target == NULL)
    {
        for (s32 j = 0; j < 8; j++)
        {
            cand = gWorld->slots[j];
            if (cand->body.side != SIDE_OUT)
                cand->hadTurn = 0;
        }

        gWorld->round++;
        return;
    }

    /* with a fixed order, Luigi goes right after Mario, or right before him */
    if (luigiBlocked)
    {
        ActorPart *bro = gWorld->heroes[1];

        if (bro->body.side == SIDE_HERO)
        {
            switch (gWorld->turnOrder)
            {
            case TURN_ORDER_AFTER_MARIO:
                if (gWorld->heroes[0]->hadTurn)
                    target = bro;

                break;

            case TURN_ORDER_BEFORE_MARIO:
                if (target->id == PART_ID_MARIO)
                    target = bro;

                break;
            }
        }
    }

    /* random weight from the gear: the weight is lifted, or it becomes light or heavy */
    if (target->gearEffect[WORN_PANTS] == GEAR_EFFECT_RANDOM_WEIGHT)
    {
        switch (rand_below(3, mt19937_next()))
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

        target->turns.weight = 0;
    }

    /* this battler has the turn now */
    gWorld->active = target;
    target->hadTurn = 1;
    target->turnCount++;

    task->fn = turn_start;
    hp_panels_create();
    task->step = 0;

    if (target->id < 0)
    {
        dodge_signs_release();

        /* the gear gives HP or BP back at the start of this turn */
        if (target->gearEffect[WORN_PANTS] == GEAR_EFFECT_HP_REGEN)
            task->step = REGEN_HP;
        if (target->gearEffect[WORN_BADGE] == GEAR_EFFECT_BP_REGEN)
            task->step |= REGEN_BP;
    }
}

/* The turns of lying down count down first, and with the last one the battler gets up. */
static void turn_start(TaskNode *owner)
{
    void (*next)(TaskNode *);
    s32 kind;
    ActorPart *battler = gWorld->active;

    load_all_slot_effects();
    kind = owner->step;
    next = turn_poison_check;

    /* a pending regen or drain goes first, the poison check after it */
    if (kind != 0)
        next = turn_regen_start;

    owner->fn = next;
    battler->turns.statusEnds = 0;

    /* the down count goes down by one each turn */
    if (battler->status & STATUS_DOWN)
    {
        if (--battler->turns.down == 0)
        {
            status_end_down(battler);
            gWorkBuf->savedState = owner->fn;
            owner->fn = turn_wait_status_end;
        }
    }
    else if (battler->status & STATUS_TRIPPED)
    {
        if (--battler->turns.down == 0)
        {
            /* the hero gets up with a jump in place */
            hero_jump_in_place(&battler->body, 16, 0x500);
            gWorkBuf->savedState = owner->fn;
            owner->fn = turn_wait_got_up;
            battler->status &= ~STATUS_NO_TURN;
        }
    }
}

/* ==========================================================================
 * Gear regen, poison and statuses of a turn
 * ========================================================================== */

/* Gear gives the bro 2 HP or BP (or both) at the start of the turn; a bro who is carried is put down
 * before. */
static void turn_regen_start(TaskNode *owner)
{
    void (*fn)(TaskNode *);

    if (gWorld->active->id < 0 && gWorld->carrying &&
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

/* The effect is the one of the item that heals HP, BP or both. */
static void turn_regen_load(TaskNode *owner)
{
    owner->index = owner->step == 1 ? 0 : owner->step == 2 ? 8 : 14;
    owner->fn = turn_regen_effect;
    load_effect_sprites(gItemEffects[(u16)owner->index]);
}

static void turn_regen_effect(TaskNode *owner)
{
    if (is_unpacking() == 0)
    {
        ActorPart *obj = gWorld->active;

        effect_spawn_at(gItemEffects[(u16)owner->index], obj->body.pos.x / ONE_PIXEL,
                        obj->body.pos.y / ONE_PIXEL + 2, obj->body.pos.z / ONE_PIXEL - 2, &obj->body);
        owner->fn = turn_regen_apply;
    }
}

/* Adds what turn_regen_start or turn_drain_start has worked out: x HP when bit 0 of step is set, y BP for bit
 * 1. */
static void turn_regen_apply(TaskNode *owner)
{
    /* the heal waits while other tasks block */
    if (gWorld->blockingTasks != 0)
        return;

    ActorPart *bro = gWorld->active;
    Actor *body = &bro->body;

    s32 kind = owner->step;

    /* the popups show what is gained: HP, BP, or both */
    switch (kind)
    {
    case REGEN_HP:
        heal_popup_spawn(owner->x, body->baseX / ONE_PIXEL, body->baseY / ONE_PIXEL, part_height(bro), kind);
        break;

    case REGEN_BP:
        heal_popup_spawn(owner->y, body->baseX / ONE_PIXEL, body->baseY / ONE_PIXEL, part_height(bro), 1);
        break;

    case REGEN_HP | REGEN_BP:
        heal_popup_spawn(owner->x, body->baseX / ONE_PIXEL + 12, body->baseY / ONE_PIXEL + 4,
                         part_height(bro), 1);
        heal_popup_spawn(owner->y, body->baseX / ONE_PIXEL - 12, body->baseY / ONE_PIXEL - 4,
                         part_height(bro), 1);
        break;
    }

    /* HP is added, up to the maximum */
    if (owner->step & REGEN_HP)
    {
        bro->hp += owner->x;
        if (bro->hp > bro->maxHp)
            bro->hp = bro->maxHp;
    }

    if (owner->step & REGEN_BP)
    {
        bro->bp += owner->y;
        if (bro->bp > bro->maxBp)
            bro->bp = bro->maxBp;
    }

    owner->fn = turn_regen_wait;
}

static void turn_regen_wait(TaskNode *owner)
{
    if (gWorld->popupBusy)
        gWorld->popupBusy = 0;
    else
        owner->fn = gWorkBuf->savedState;
}

/* A bro who is carried is put down, then the poison hurts, except in its last turn. */
static void turn_poison_check(TaskNode *owner)
{
    ActorPart *battler = gWorld->active;

    if (battler->id < 0 && gWorld->carrying &&
        ((gWorld->heroes[0]->status | gWorld->heroes[1]->status) & STATUS_DOWN) == 0)
    {
        gWorkBuf->savedState = owner->fn;
        owner->fn = ko_put_down_start;
        return;
    }

    load_all_slot_effects();

    if ((battler->status & STATUS_POISONED) != 0 && battler->turns.poison != 1)
    {
        poison_hurt(&battler->body);
        actor_show_hit(&battler->body);
        owner->fn = turn_poison_wait;
        return;
    }

    owner->fn = turn_count_statuses;
}

/* Once the poison's damage has been shown, the turn goes on, or it ends when the battler has fallen. */
static void turn_poison_wait(TaskNode *owner)
{
    ActorPart *curObj = gWorld->active;

    if (gWorld->popupBusy)
    {
        gWorld->popupBusy = 0;
    }
    else if (curObj->hp != 0)
    {
        if (curObj->body.hold == 0)
            owner->fn = turn_count_statuses;
    }
    else if (!is_unpacking())
    {
        owner->fn = turn_finish_action;
    }
}

/* Counts the turns of the battler's statuses down and ends those that have run out. Who can't act is
 * skipped. */
static void turn_count_statuses(TaskNode *owner)
{
    ActorPart *battler = gWorld->active;

    /* a bro who is down gets a reaction first, unless the other one carries him or cannot act */
    if (gWorld->koState != KO_DOWN || gWorld->carrying ||
        ((gWorld->heroes[0]->status | gWorld->heroes[1]->status) & STATUS_NO_TURN))
    {
        owner->fn = turn_act;
    }
    else
    {
        owner->fn = ko_react_start;
    }

    /* the seal ends when its turns are done */
    if (battler->turns.sealed != 0)
    {
        if (--battler->turns.sealed == 0)
            battler->status &= ~STATUS_SEALED;
    }

    /* the boosts end when their turns are gone, back to normal */
    if (battler->status & STATUS_POW)
    {
        if (--battler->turns.pow == 0)
        {
            battler->status &= ~STATUS_POW;
            battler->powScale = 0x100;
        }
    }

    if (battler->status & STATUS_DEF)
    {
        if (--battler->turns.def == 0)
        {
            battler->status &= ~STATUS_DEF;
            battler->defScale = 0x100;
        }
    }

    if (battler->status & STATUS_SPEED)
    {
        if (--battler->turns.speed == 0)
        {
            battler->status &= ~STATUS_SPEED;
            battler->speedScale = 0x100;
        }
    }

    /* the end of the short poison shows a scene, unless the battler cannot take turns */
    if (battler->status & STATUS_POISON_SHORT)
    {
        if (--battler->turns.poison == 0)
        {
            if ((battler->status & STATUS_NO_TURN) == 0)
            {
                gWorkBuf->savedState = owner->fn;
                owner->fn = turn_wait_status_end;
                battler->turns.statusEnds = 0;
            }
            else
            {
                battler->turns.statusEnds = 1;
            }

            status_end_poison(battler);
        }
    }

    /* the weight ends after its turns */
    if (battler->turns.weight != 0)
    {
        if (--battler->turns.weight == 0)
        {
            battler->turns.weight = 1;
            status_end_weight(battler);
        }
    }

    /* a battler who cannot take a turn passes it on */
    if (battler->status & STATUS_NO_TURN)
        owner->fn = turn_next_battler;
}

/* ==========================================================================
 * Turns of the bros and the enemies
 * ========================================================================== */

/* An enemy's turn is its battle script, a bro's starts with the choice of a command. */
static void turn_act(TaskNode *owner)
{
    ActorPart *battler = gWorld->active;

    if (is_unpacking() != 0)
        return;

    if (battler->body.side == SIDE_ENEMY)
    {
        if (battler->turnScript != 0)
        {
            ActorPart *bro1 = gWorld->heroes[0];
            ActorPart *bro2 = gWorld->heroes[1];

            if (bro1 != NULL && bro1->body.side == SIDE_HERO)
                bro1->body.attack = NULL;
            if (bro2 != NULL && bro2->body.side == SIDE_HERO)
                bro2->body.attack = NULL;

            gWorld->acted = 0;
            load_attack_nop();

            /* the saved state, run by turn_wait_status_end and the like */
            gWorkBuf->savedState = turn_start_enemy_script;
            owner->fn = turn_start_enemy_script;

            /* enemy_front_sprite has to look again */
            for (s32 i = 0; i < 8; i++)
                gWorld->slots[i]->turns.frontCached = 0;

            gWorld->marksHeld = 1;
        }
        else
        {
            owner->fn = turn_end;
        }
    }
    else
    {
        menu_palette_give_back();
        owner->fn = turn_build_commands;
        owner->fn(owner);
    }
}

/* Waits for the scene of a status that ends, then goes on with gWorkBuf->savedState. */
static void turn_wait_status_end(TaskNode *owner)
{
    if (gWorld->active->turns.statusEnds == 0u)
    {
        owner->fn = gWorkBuf->savedState;
        owner->fn(owner);
    }
}

/* ==========================================================================
 * A bro who went down: reaction, pick-up and put-down
 * ========================================================================== */

/* The first turn after a bro went down: the other one reacts to it before he does anything else. */
static void ko_react_start(TaskNode *owner)
{
    if (is_unpacking())
        return;
    if (gWorld->heroJumps)
        return;

    play_sound(gWorld->koHero ? SE_MARIO_MISSES_LUIGI : SE_LUIGI_MISSES_MARIO, -1);
    sprite_set_action(&gWorld->heroes[1 ^ gWorld->koHero]->body, KO_SHOCKED,
                      gWorld->koHero ? SPRITE_MARIO_KO : SPRITE_LUIGI_KO, 0);
    gWorld->koState = KO_SEEN;
    owner->fn = ko_react_wait;
}

/* Runs the battler's own state (getting up) before the turn goes on with gWorkBuf->savedState. */
static void turn_wait_got_up(TaskNode *owner)
{
    Actor *obj = &gWorld->active->body;

    if (obj->state != NULL)
    {
        obj->state(obj);
    }
    else
    {
        owner->fn = gWorkBuf->savedState;
        owner->fn(owner);
    }
}

static void ko_react_wait(TaskNode *owner)
{
    u32 figSide = gWorld->koHero;
    s32 figIndex = 1;

    figIndex ^= figSide;
    if (gWorld->heroes[figIndex]->body.sprite->animDone)
    {
        owner->fn = turn_act;
        owner->fn(owner);
    }
}

/* The bro who is still standing jumps to the one who is down to take him on his back; runs before the bros
 * flee or are attacked. owner->obj is the state after it. */
void ko_pick_up_start(TaskNode *owner)
{
    Actor *body;
    u32 dest_x, dest_y;
    u32 images;

    /* nothing happens while a hero is already jumping */
    if (gWorld->heroJumps)
        return;

    dodge_signs_release();

    /* which bro is down sets the sprites and the landing spot */
    if (gWorld->koHero)
    {
        body = &gWorld->heroes[0]->body;
        dest_x = 40;
        dest_y = 124;
        images = SPRITE_MARIO_KO;
    }
    else
    {
        body = &gWorld->heroes[1]->body;
        dest_x = 54;
        dest_y = 92;
        images = SPRITE_LUIGI_KO;
    }

    /* the bro hurries to the spot on a short jump */
    sprite_set_action(body, KO_HURRY_OVER, images, 0);
    path_set_end(body, dest_x, dest_y, 0, 0x100);
    path_set_jump(body, 4 * ONE_PIXEL, 32);

    owner->fn = ko_pick_up_land;
    owner->fn(owner);
    play_sound(SE_BRO_JUMP, -1);
}

static void ko_pick_up_land(TaskNode *owner)
{
    u32 figSide = gWorld->koHero;
    s32 movingIdx = 1;

    movingIdx ^= figSide;
    Actor *moving = &gWorld->heroes[movingIdx]->body;
    if (path_step(moving) == 0)
    {
        Actor *selected = &gWorld->heroes[gWorld->koHero]->body;

        sprite_set_action(moving, KO_LIFT, SAME_SPRITE, 0);
        sprite_set_action(selected, KO_LIFTED, SAME_SPRITE, 0);
        owner->fn = ko_pick_up_end;
    }
}

/* Once the other bro is on his back, both are drawn by one bro's place, which becomes his home. */
static void ko_pick_up_end(TaskNode *obj)
{
    Actor *carrier = &gWorld->heroes[1 ^ gWorld->koHero]->body;
    Actor *carried = &gWorld->heroes[gWorld->koHero]->body;

    if (carrier->sprite->frame != 0)
        carrier->drawDepth = carried->drawDepth + 1;

    if (carrier->sprite->animDone)
    {
        gWorld->carrying = 1;
        sprite_set_action(carrier, HERO_STAND, gWorld->koHero ? SPRITE_MARIO_CARRIES : SPRITE_LUIGI_CARRIES,
                          0);
        sprite_set_action(carried, HERO_STAND, gWorld->koHero ? SPRITE_LUIGI_ON_BACK : SPRITE_MARIO_ON_BACK,
                          0);

        carrier->part->homeX = carrier->pos.x;
        carrier->part->homeY = carrier->pos.y;
        carrier->part->homeZ = carrier->pos.z;
        obj->fn = obj->obj;
    }
}

static void turn_start_enemy_script(TaskNode *owner)
{
    if (!is_unpacking())
    {
        owner->fn = turn_wait_enemy_script;
        battle_raise_events(BATTLE_EVENT_ENEMY_TURN);
        gWorld->cur->start_part(gWorld->active->slot, gWorld->active->turnScript);
        gWorld->scriptBusy = 1;
    }
}

/* The carried bro is put down before a turn; gWorkBuf->savedState goes on after it. */
static void ko_put_down_start(TaskNode *owner)
{
    Actor *carrier = &gWorld->heroes[1 ^ gWorld->koHero]->body;
    Actor *carried = &gWorld->heroes[gWorld->koHero]->body;

    gWorld->carrying = 0;
    sprite_set_action(carrier, KO_PUT_DOWN, gWorld->koHero ? SPRITE_MARIO_KO : SPRITE_LUIGI_KO, 0);
    sprite_set_action(carried, KO_LET_DOWN, gWorld->koHero ? SPRITE_LUIGI_KO : SPRITE_MARIO_KO, 0);
    Sprite *carrierSprite = carrier->sprite;

    carried->sprite->endMode = ANIM_HOLD_LAST;
    carrierSprite->endMode = ANIM_HOLD_LAST;
    carried->pos.x -= 22 * ONE_PIXEL;
    owner->fn = ko_put_down_jump;
}

static void ko_put_down_jump(TaskNode *owner)
{
    Actor *carrier = &gWorld->heroes[1 ^ gWorld->koHero]->body;

    if (carrier->sprite->animDone)
    {
        Actor *carried = &gWorld->heroes[gWorld->koHero]->body;

        sprite_set_action(carrier, KO_JUMP_HOME, SAME_SPRITE, 0);
        sprite_set_action(carried, KO_LIE, SAME_SPRITE, 0);
        path_set_end(carrier, gWorld->koHero ? 54 : 40, gWorld->koHero ? 92 : 124, 0, 0x100);
        path_set_jump(carrier, 4 * ONE_PIXEL, 32);

        owner->fn = ko_put_down_land;
        owner->fn(owner);
        play_sound(SE_BRO_JUMP, -1);
    }
}

static void ko_put_down_land(TaskNode *obj)
{
    Actor *hero = &gWorld->heroes[1 ^ gWorld->koHero]->body;

    if (!path_step(hero))
    {
        sprite_set_action(hero, HERO_STAND, OWN_SPRITE, 0);
        hero->part->homeX = hero->pos.x;
        hero->part->homeY = hero->pos.y;
        hero->part->homeZ = hero->pos.z;
        gWorld->koState = KO_SEEN;

        obj->fn = gWorkBuf->savedState;
        obj->timer = 10;
    }
}

/* ==========================================================================
 * The commands the bros can pick
 * ========================================================================== */

/* Lists the commands, solo attacks and Bros. Attacks the bro has learned. The Bros. Attack list counts as
 * empty when he can't pay for any of them. */
static void turn_build_commands(TaskNode *obj)
{
    s32 i;

    /* the list is built once the timer has run out */
    if (obj->timer != 0)
    {
        obj->timer--;
        return;
    }

    ActorPart *cur = gWorld->active;
    s32 hasMario = 0;
    s32 hasLuigi = 0;
    s32 side = ~cur->id;
    cur->body.target = NULL;

    /* which bros are on the field: the Bros. Attacks need both */
    for (i = 0; i < 8; i++)
    {
        ActorPart *other = gWorld->slots[i];

        if (&other->body != NULL && IN_PLAY(&other->body))
        {
            part_cache_front_sprite(other);

            if (other->id == PART_ID_LUIGI)
                hasLuigi = 1;
            else if (other->id == PART_ID_MARIO)
                hasMario = 1;
        }
    }

    gWorld->marksHeld = 0;
    i = 0;

    /* the solo attack is always there */
    gWorld->commands[i++] = COMMAND_SOLO;

    if (gWorld->heroes[0] != NULL && gWorld->heroes[1] != NULL &&
        test_flag(gGameVars->roomFlags, NULL, FLAG_BROS_ATTACKS))
        gWorld->commands[i++] = COMMAND_BROS;

    /* flee and items are listed when the room's flags allow them */
    if (test_flag(gGameVars->roomFlags, NULL, FLAG_FLEE))
        gWorld->commands[i++] = COMMAND_FLEE;
    if (test_flag(gGameVars->roomFlags, NULL, FLAG_ITEMS))
        gWorld->commands[i++] = COMMAND_ITEM;

    gWorld->commandCount = i;
    i = 0;

    /* the jump is always there, the hammer when the flags say so */
    gWorld->soloAttacks[i++] = SOLO_JUMP;
    if (test_flag(gGameVars->roomFlags, NULL, FLAG_HAMMERS))
        gWorld->soloAttacks[i++] = SOLO_HAMMER;

    /* the hand attack: Mario's is the Firebrand, Luigi's the Thunderhand */
    if (side == 0)
    {
        if (test_flag(gGameVars->roomFlags, NULL, FLAG_FIREBRAND))
            gWorld->soloAttacks[i++] = SOLO_HAND;
    }
    else if (test_flag(gGameVars->roomFlags, NULL, FLAG_THUNDERHAND))
    {
        gWorld->soloAttacks[i++] = SOLO_HAND;
    }

    gWorld->soloCount = i;

    /* the bro's stats, and his list of Bros. Attacks */
    BroStats *stats = &gParty->bros[side];
    BrosAttack *rows = gMarioBrosAttacks;
    if (side != 0)
        rows = gLuigiBrosAttacks;

    s32 tooDear = 0;
    s32 listed = 0;

    /* the Bros. Attacks need both bros on the field */
    if (hasMario && hasLuigi)
    {
        s32 bit = 1;

        /* the Bros. Attacks are listed by jump, hammer and hand, the ones the bro knows */
        if (side == 0)
        {
            i = 0;
            for (; i < 3; i++)
            {
                if (stats->brosJump & bit)
                {
                    /* an attack he cannot pay for is counted as too dear */
                    if (rows[i].cost > gWorld->active->bp)
                        tooDear++;

                    gWorld->brosAttacks[listed++] = i;
                }

                bit <<= 1;
            }

            bit = 1;

            for (; i < 6; i++)
            {
                if (stats->brosHammer & bit)
                {
                    if (rows[i].cost > gWorld->active->bp)
                        tooDear++;

                    gWorld->brosAttacks[listed++] = i;
                }

                bit <<= 1;
            }

            bit = 1;

            for (; i < 9; i++)
            {
                if (stats->brosHand & bit)
                {
                    if (rows[i].cost > gWorld->active->bp)
                        tooDear++;

                    gWorld->brosAttacks[listed++] = i;
                }

                bit <<= 1;
            }
        }
        else
        {
            i = 0;
            for (; i < 3; i++)
            {
                if (stats->brosJump & bit)
                {
                    if (rows[i].cost > gWorld->active->bp)
                        tooDear++;

                    gWorld->brosAttacks[listed++] = i;
                }

                bit <<= 1;
            }

            bit = 1;

            for (; i < 6; i++)
            {
                if (stats->brosHammer & bit)
                {
                    if (rows[i].cost > gWorld->active->bp)
                        tooDear++;

                    gWorld->brosAttacks[listed++] = i;
                }

                bit <<= 1;
            }

            bit = 1;

            for (; i < 9; i++)
            {
                if (stats->brosHand & bit)
                {
                    if (rows[i].cost > gWorld->active->bp)
                        tooDear++;

                    gWorld->brosAttacks[listed++] = i;
                }

                bit <<= 1;
            }
        }
    }

    /* the list is empty when none of the attacks is affordable */
    gWorld->brosCount = (listed > tooDear) ? listed : 0;
    obj->fn = turn_bros_step_forward;
    battle_raise_events_and_pause(BATTLE_EVENT_BRO_TURN);
}

/* ==========================================================================
 * Stepping forward and the ring of commands
 * ========================================================================== */

/* The bro whose turn it is steps forward, the other one back. */
static void turn_bros_step_forward(TaskNode *owner)
{
    /* each bro walks to his place */
    for (s32 i = 0; i < 2; i++)
    {
        ActorPart *bro = gWorld->heroes[i];

        if (bro == NULL)
            continue;
        if (bro->body.side != SIDE_HERO)
            continue;
        if (bro->status & STATUS_NO_TURN)
            continue;

        bro->body.dhStep = 0;

        /* Luigi steps forward or back from his home, as he has the turn or not */
        if (i == 1)
        {
            if (gWorld->active == bro)
                slot_set_target(bro->slot, bro->homeX / ONE_PIXEL + 18, bro->body.baseY / ONE_PIXEL, 0, 1);
            else
                slot_set_target(bro->slot, bro->homeX / ONE_PIXEL - 16, bro->body.baseY / ONE_PIXEL, 0, 1);
        }
        else if (gWorld->heroes[1] != NULL)
        {
            /* Mario, with Luigi in the party */
            if (gWorld->active == bro)
                slot_set_target(bro->slot, bro->homeX / ONE_PIXEL + 4, bro->body.baseY / ONE_PIXEL, 0, 1);
            else
                slot_set_target(bro->slot, bro->homeX / ONE_PIXEL - 30, bro->body.baseY / ONE_PIXEL, 0, 1);
        }
        else
        {
            /* Mario alone goes to the same spot, whoever has the turn */
            slot_set_target(bro->slot, bro->homeX / ONE_PIXEL + 11, bro->body.baseY / ONE_PIXEL, 0, 1);
        }

        /* a short, fast walk */
        slot_set_move_time(bro->slot, 4);
        slot_start_motion(bro->slot, 0);

        /* the walk pose of the bro */
        if (bro->id == PART_ID_MARIO)
            sprite_set_action(&bro->body, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
        else
            sprite_set_action(&bro->body, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

        /* a bro who walks to the left turns around */
        if (bro->body.targetX < bro->body.baseX)
            bro->body.sprite->flipX = 1;
    }

    owner->fn = turn_bros_stand;
}

/* When the bros have stopped walking, the one with the turn is ready to choose and the hint window opens. */
static void turn_bros_stand(TaskNode *owner)
{
    if (gWorld->heroes[0] != NULL && gWorld->heroes[0]->body.taskMoves)
        return;
    if (gWorld->heroes[1] != NULL && gWorld->heroes[1]->body.taskMoves)
        return;

    for (u32 i = 0; i < 2; i++)
    {
        ActorPart *bro = gWorld->heroes[i];

        if (bro != NULL && bro->body.side == SIDE_HERO)
        {
            /* the bro with the turn chooses, the other one rests */
            if (bro == gWorld->active)
                sprite_set_action(&bro->body, HERO_CHOOSE, OWN_SPRITE, 0);
            else
                sprite_set_action(&bro->body, REST_ACTION, OWN_SPRITE, 0);

            bro->body.sprite->flipX = 0;
        }
    }

    MEM_COPY(ARCHIVE_ENTRY(gBattlePictures, gBattlePictureIds[PICTURE_HINT_PALETTE + (gSys.gbPlayer != 0)]),
             OBJ_PALETTE(14), PALETTE_SIZE);
    gSys.objPalDirty |= 1 << 14;

    /* the hint window slides in */
    hint_window_open_sliding();
    owner->fn = turn_show_commands;
}

/* Puts the cursor of every list on what the bro picked last and shows the command blocks. */
static void turn_show_commands(TaskNode *owner)
{
    /* the cursor points at the bro whose turn it is */
    cursor_point_at_active(CURSOR_ON_ACTIVE);
    s32 hero = ~gWorld->active->id;
    gWorld->commandCursor = CURSOR_AWAY;
    u32 pick = gWorld->lastPick[LIST_SOLO][hero];
    gWorld->soloCursor = CURSOR_AWAY;

    /* each list: the cursor goes back to what the bro picked last time */
    if (pick != NOT_PICKED)
    {
        for (s32 i = 0; i < gWorld->soloCount; i++)
        {
            if (gWorld->soloAttacks[i] == pick)
            {
                gWorld->soloCursor = i | CURSOR_AWAY;
                break;
            }
        }
    }

    /* the same for the Bros. Attacks */
    pick = gWorld->lastPick[LIST_BROS][hero];
    gWorld->brosCursor = CURSOR_AWAY;

    if (pick != NOT_PICKED)
    {
        for (s32 i = 0; i < gWorld->brosCount; i++)
        {
            if (gWorld->brosAttacks[i] == pick)
            {
                gWorld->brosCursor = i | CURSOR_AWAY;
                break;
            }
        }
    }

    /* the levels of his Bros. Attacks */
    gWorld->brosLevels = gParty->bros[hero].brosLevels;
    pick = gWorld->lastPick[LIST_ITEMS][hero];
    gWorld->itemCursor = CURSOR_AWAY;

    if (pick != NOT_PICKED)
    {
        for (s32 i = 0; i < gWorld->itemCount; i++)
        {
            if (gWorld->items[i] >= pick)
            {
                gWorld->itemCursor = i | CURSOR_AWAY;
                break;
            }
        }

        /* the item list: the row he was in, scrolled to show the item he picked */
        s32 sel = gWorld->itemCursor & CURSOR_ENTRY;
        s32 row = gWorld->savedRow[hero][LIST_ITEMS];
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
        gWorld->item = NOT_PICKED;
    }

    /* all three lists get the scroll and the row they had for this bro */
    for (s32 k = 0; k < 3; k++)
    {
        gWorld->listScroll[k] = gWorld->savedScroll[hero][k];
        gWorld->listRow[k] = gWorld->savedRow[hero][k];
    }

    /* the target he chose last time */
    gWorld->targetSlot = gWorld->lastTarget[hero];
    gWorld->blockRadius = 0;
    gWorld->blockAngle = 127;
    info_line_open();

    /* the ring of command blocks appears */
    command_ring_show(gWorld->commandCount, gWorld->commands, 0);
    gWorld->hintMode = HINT_COMMANDS;
    gWorld->active->body.hitMario = 0;
    owner->fn = turn_choose_command;
}

/* The player turns the ring of command blocks and hits one by jumping. */
static void turn_choose_command(TaskNode *owner)
{
    void (*next_state)(TaskNode *);

    bros_jump_by_buttons();

    /* turning the ring moves the cursor to the next command */
    u32 cursor = command_ring_move_cursor(gWorld->commandCursor, gWorld->commandCount);
    gWorld->command = gWorld->commands[cursor];
    u8 command = gWorld->command;

    /* a new command: its name shows in the info line */
    if (cursor != gWorld->commandCursor)
    {
        gWorld->commandCursor = cursor;
        info_line_show(gCommandNames[gSys.lang][command]);
        gWorld->brosAttackRows = NULL;
    }

    /* the command is chosen by a jump onto its block */
    if (command_block_check_hit(cursor) == 0)
        return;

    switch (command)
    {
    case COMMAND_SOLO:
        /* with one solo attack, the choice of attacks is skipped */
        if (gWorld->soloCount > 1)
        {
            gWorld->active->body.hitMario = 1;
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
        gWorld->active->body.hitMario = 1;
        hint_window_set_mode(HINT_BROS_LIST);
        list_window_show(LIST_BROS);

        /* the bros' attack rows of Mario or Luigi, whoever has the turn */
        gWorld->brosAttackRows =
            (gWorld->active == gWorld->slots[SLOT_MARIO]) ? gMarioBrosAttacks : gLuigiBrosAttacks;
        bros_level_icon_load();

        owner->fn = turn_choose_bros_attack;
        break;

    case COMMAND_ITEM:
        gWorld->active->body.hitMario = 1;
        gWorld->itemCursor |= CURSOR_AWAY;
        hint_window_set_mode(HINT_ITEM_LIST);

        owner->fn = turn_choose_item;
        list_window_show(LIST_ITEMS);
        hp_panel_load_tiles();
        break;

    case COMMAND_FLEE:
        command_ring_close(gWorld->commandRing);
        cursor_release();
        owner->fn = gWorld->koState == KO_NONE ? battle_end_start : ko_pick_up_start;
        owner->obj = battle_end_start;
        info_line_release();
        return;

    default:
        return;
    }

    command_block_hop();
}

/* ==========================================================================
 * Choosing a solo attack and its target
 * ========================================================================== */

/* Goes on to the choice of a target, with the last one of the bro or else the enemy furthest left. */
static void turn_aim_solo_attack(void)
{
    ActorPart *hero = gWorld->active;

    if (target_pick_by_dpad(hero, SIDE_ENEMY))
    {
        const Attack *attack;

        /* The target of the last turn if it is still there, else the enemy furthest left */
        ActorPart *target = NULL;

        for (s32 i = 0; i < 8; i++)
        {
            ActorPart *enemy;

            enemy = gWorld->slots[i];
            if (enemy->body.side != SIDE_ENEMY)
                continue;
            if (enemy->untargetable)
                continue;

            if (gWorld->targetSlot == enemy->slot)
            {
                target = enemy;
                break;
            }

            if (target != NULL && enemy->body.baseX / ONE_PIXEL + enemy->setup->ofsX >=
                                      target->body.baseX / ONE_PIXEL + target->setup->ofsX)
            {
                continue;
            }

            target = enemy;
        }

        /* the target is set: its name shows, and the cursor points at it */
        gWorld->target = &target->body;
        hero->body.target = &target->body;
        info_line_show_centered(*target->tmpl->names[gSys.lang]);

        command_block_take_out();
        command_ring_show(1, NULL, 0);
        list_window_close();
        cursor_point_at_part(target, CURSOR_ON_ENEMY);
        hint_window_set_mode(HINT_SOLO_TARGET);

        /* the solo attack picked in the list */
        hero->attackIndex = gWorld->soloAttack & PICKED_ROW;

        /* Mario and Luigi have their own solo attacks */
        if (hero == gWorld->slots[SLOT_MARIO])
            attack = &gMarioSoloAttacks[hero->attackIndex];
        else
            attack = &gLuigiSoloAttacks[hero->attackIndex];

        hero->body.attack = attack;
        gWorld->targetMode = SIDE_ENEMY;
        play_sound(SE_MENU_PICK, -1);
        gWorld->stateTask.fn = target_marks_show;
    }
}

/* The hero who stands there turns to the player. */
static void hero_face_player(Actor *hero)
{
    if (hero->sprite->anim == HERO_STAND)
        sprite_set_action(hero, HERO_CHOOSE, SAME_SPRITE, 0);
    if (hero->sprite->anim == HERO_STAND_WEAK)
        sprite_set_action(hero, HERO_CHOOSE, SAME_SPRITE, 0);
}

/* The player picks a solo attack from its list, or turns the ring back to the commands. */
static void turn_choose_solo_attack(TaskNode *owner)
{
    /* a blocked key makes the sound */
    if (!gWorld->blocksKeys && (gSys.keys[KEY_SLOT_PAD].pressed & (R_BUTTON | L_BUTTON)))
        play_sound(SE_KEY_BLOCKED, -1);

    ActorPart *active = gWorld->active;
    bros_jump_by_buttons();

    s32 cursor = command_ring_move_cursor(gWorld->commandCursor, gWorld->commandCount);

    /* the ring turned: back to the command list */
    if (cursor != (gWorld->commandCursor & CURSOR_ENTRY))
    {
        Actor *body = &active->body;

        body->hitMario = 0;
        hero_face_player(body);
        body->hitMario = 0;
        body->target = NULL;
        list_window_close();

        cursor_point_at_active(CURSOR_ON_ACTIVE);
        gWorld->soloAttack = NOT_PICKED;
        gWorld->soloCursor |= CURSOR_AWAY;
        gWorld->commandCursor = cursor | CURSOR_AWAY;
        hint_window_set_mode(HINT_COMMANDS);
        owner->fn = turn_choose_command;
    }
    else
    {
        cursor = gWorld->soloCursor & CURSOR_ENTRY;
        s32 last = gWorld->soloCount - 1;

        /* Moves the cursor of a list with up and down; it goes round at both ends. */
        if (gSys.keys[KEY_SLOT_GAME].fired & DPAD_UP)
        {
            if (last != 0)
                play_sound(SE_MENU_MOVE, -1);

            cursor--;
        }

        if (gSys.keys[KEY_SLOT_GAME].fired & DPAD_DOWN)
        {
            if (last != 0)
                play_sound(SE_MENU_MOVE, -1);

            cursor++;
        }

        if (cursor < 0)
            cursor = last;
        if (cursor > last)
            cursor = 0;

        /* the attack under the cursor */
        gWorld->soloAttack = gWorld->soloAttacks[cursor];

        /* a new attack: its name shows, and the cursor moves to it */
        if (cursor != gWorld->soloCursor)
        {
            gWorld->soloCursor = cursor;
            cursor_place_in_list(cursor, LIST_SOLO,
                                 !((gWorld->active->status >> STATUS_SEALED_SHIFT) >> gWorld->soloAttack & 1),
                                 0);
            gWorld->cursor->sprite->prio0 = gWorld->cursor->sprite->prio1 = gWorld->cursor->sprite->prio2 =
                gWorld->cursor->sprite->prio3 = 0;
        }

        /* a jump onto the block picks the attack */
        if (command_block_check_hit(gWorld->commandCursor & CURSOR_ENTRY) > 0)
        {
            /* a sealed bro cannot use the attack: the refuse sound plays */
            if (!((gWorld->active->status >> STATUS_SEALED_SHIFT) >> gWorld->soloAttack & 1))
                turn_aim_solo_attack();
            else
                play_sound(SE_MENU_REFUSE, -1);
        }
    }
}

/* ==========================================================================
 * Choosing a Bros. Attack and its level
 * ========================================================================== */

/* Up and down pick the attack, L and R its level (slow, normal, expert). */
static void turn_choose_bros_attack(TaskNode *owner)
{
    ActorPart *active = gWorld->active;

    bros_jump_by_buttons();

    s32 cursor = command_ring_move_cursor(gWorld->commandCursor, gWorld->commandCount);

    /* the ring turned: back to the command choice */
    if (cursor != (gWorld->commandCursor & CURSOR_ENTRY))
    {
        Actor *body = &active->body;

        active->body.hitMario = 0;
        hero_face_player(body);
        body->target = NULL;
        list_window_close();
        cursor_point_at_active(CURSOR_ON_ACTIVE);

        gWorld->brosAttack = NOT_PICKED;
        gWorld->brosCursor |= CURSOR_AWAY;
        gWorld->commandCursor = cursor | CURSOR_AWAY;
        hint_window_set_mode(HINT_COMMANDS);
        owner->fn = turn_choose_command;
        return;
    }

    cursor = gWorld->brosCursor & CURSOR_ENTRY;
    s32 last = gWorld->brosCount - 1;

    if (gSys.keys[KEY_SLOT_GAME].fired & DPAD_UP)
    {
        if (last != 0)
            play_sound(SE_MENU_MOVE, -1);

        cursor--;
    }
    else if (gSys.keys[KEY_SLOT_GAME].fired & DPAD_DOWN)
    {
        if (last != 0)
            play_sound(SE_MENU_MOVE, -1);

        cursor++;
    }

    /* the cursor goes round at both ends */
    if (cursor < 0)
        cursor = last;
    if (cursor > last)
        cursor = 0;

    /* the attack under the cursor */
    gWorld->brosAttack = gWorld->brosAttacks[cursor];
    s32 sel = gWorld->brosAttack & PICKED_ROW;
    s32 level = (gWorld->brosLevels >> (sel * 2)) & 3;
    s32 oldLevel = level;

    /* R and L change the level of the attack */
    if (gSys.keys[KEY_SLOT_GAME].pressed & R_BUTTON)
    {
        play_sound(SE_MENU_MOVE, -1);
        level++;
    }
    else if (gSys.keys[KEY_SLOT_GAME].pressed & L_BUTTON)
    {
        play_sound(SE_MENU_MOVE, -1);
        level--;
    }

    if (level < 0)
        level = 2;
    if (level > 2)
        level = 0;

    /* the attack of this row is the one the bro uses */
    BrosAttack *row = gWorld->brosAttackRows + sel;
    gWorld->active->body.attack = &row->attack;

    /* a new attack: its name shows, and the cursor moves to it */
    if (cursor != gWorld->brosCursor)
    {
        gWorld->brosCursor = cursor;
        gWorld->brosLevel = level;
        BroStats *hero = &gParty->bros[~active->id];
        u8 kind = sel > 2 ? (sel <= 5 ? SOLO_HAMMER : SOLO_HAND) : SOLO_JUMP;
        u16 cursorAnim = 0;

        switch (kind)
        {
        case SOLO_JUMP:
            if ((hero->hintJump | hero->advancedJump) & (1 << sel))
                cursorAnim = CURSOR_ADVANCED - CURSOR_LIST;

            break;

        case SOLO_HAMMER:
            if ((hero->hintHammer | hero->advancedHammer) & (1 << (sel - 3)))
                cursorAnim = CURSOR_ADVANCED - CURSOR_LIST;

            break;

        case SOLO_HAND:
            if ((hero->hintHand | hero->advancedHand) & (1 << (sel - 6)))
                cursorAnim = CURSOR_ADVANCED - CURSOR_LIST;

            break;
        }

        /* the cursor for an advanced form has a sign beside it, in the player's language */
        if (cursorAnim != 0)
        {
            s32 langAnim;

            if (gSys.lang != LANG_ENGLISH)
                langAnim = cursorAnim + (gSys.lang * 2 + 10);
            else
                langAnim = cursorAnim;

            cursorAnim = langAnim;
        }

        cursor_place_in_list(cursor, LIST_BROS,
                             !((gWorld->active->status >> STATUS_SEALED_SHIFT) & (1 << kind)), cursorAnim);
        gWorld->cursor->sprite->prio0 = gWorld->cursor->sprite->prio1 = gWorld->cursor->sprite->prio2 =
            gWorld->cursor->sprite->prio3 = 0;
        info_line_show(row->text[gSys.lang][1]);
        bros_level_icon_show(level);
    }
    else if (level != oldLevel)
    {
        gWorld->brosLevel = level;
        gWorld->brosLevels = (gWorld->brosLevels & ~(3 << (sel * 2))) | (level << (sel * 2));
        list_window_show(LIST_BROS);
        bros_level_icon_show(level);
    }

    bros_level_icon_step(level);

    /* a jump onto the block picks the attack */
    if (command_block_check_hit(gWorld->commandCursor & CURSOR_ENTRY) <= 0)
        return;

    /* the price depends on the level */
    s32 need = level <= 1 ? row->costEarly : row->cost;
    if (need <= active->bp)
    {
        u16 bits = active->status >> STATUS_SEALED_SHIFT;

        /* a sealed bro cannot use this kind of attack */
        if (sel > 2 ? !(bits & (sel <= 5 ? 1 << SOLO_HAMMER : 1 << SOLO_HAND)) : !(bits & (1 << SOLO_JUMP)))
        {
            if (target_pick_by_dpad(active, SIDE_ENEMY))
            {
                /* The target of the last turn if it is still there, else the enemy furthest left */
                ActorPart *best = NULL;

                for (s32 i = 0; i < 8; i++)
                {
                    ActorPart *enemy = gWorld->slots[i];

                    if (enemy->body.side != SIDE_ENEMY)
                        continue;
                    if (enemy->untargetable)
                        continue;

                    if (gWorld->targetSlot == enemy->slot)
                    {
                        best = enemy;
                        break;
                    }

                    if (best != NULL && enemy->body.baseX / ONE_PIXEL + enemy->setup->ofsX >=
                                            best->body.baseX / ONE_PIXEL + best->setup->ofsX)
                    {
                        continue;
                    }

                    best = enemy;
                }

                gWorld->target = &best->body;
                active->body.target = &best->body;
                info_line_show_centered(*best->tmpl->names[gSys.lang]);
                list_window_close();
                cursor_point_at_part(best, CURSOR_ON_ENEMY);

                command_block_take_out();
                command_ring_show(1, NULL, 0);
                hint_window_set_mode(HINT_BROS_TARGET);
                active->attackIndex = sel + 3;
                gWorld->targetMode = SIDE_ENEMY;
                owner->fn = target_marks_show;
            }

            play_sound(SE_MENU_PICK, -1);
            return;
        }
    }

    /* the attack cannot be used: the refuse sound plays */
    play_sound(SE_MENU_REFUSE, -1);
}

/* ==========================================================================
 * Choosing an item
 * ========================================================================== */

/* An item can only be picked when it is of use to one of the bros. The first target is the bro whose turn it
 * is, unless only the other one needs it. */
static void turn_choose_item(TaskNode *owner)
{
    ActorPart *fig;

    /* L or R while the keys are blocked: a sound says so */
    if (!gWorld->blocksKeys && (gSys.keys[KEY_SLOT_PAD].pressed & (R_BUTTON | L_BUTTON)))
        play_sound(SE_KEY_BLOCKED, -1);

    ActorPart *active = gWorld->active;
    bros_jump_by_buttons();

    s32 cursor = command_ring_move_cursor(gWorld->commandCursor, gWorld->commandCount);

    /* the ring turned: back to the command choice */
    if (cursor != (gWorld->commandCursor & CURSOR_ENTRY))
    {
        Actor *body = &active->body;

        active->body.hitMario = 0;
        hero_face_player(body);
        body->target = NULL;
        list_window_close();
        cursor_point_at_active(CURSOR_ON_ACTIVE);

        /* the panels show both bros again */
        for (s32 j = 0; j < 2; j++)
            hp_panel_set_mode(j, HP_PANEL_HP_AND_BP);

        gWorld->item = NOT_PICKED;
        gWorld->commandCursor = cursor | CURSOR_AWAY;
        hint_window_set_mode(HINT_COMMANDS);
        owner->fn = turn_choose_command;
        return;
    }

    cursor = gWorld->itemCursor & CURSOR_ENTRY;
    s32 lastIndex = gWorld->itemCount - 1;

    /* Moves the cursor of a list with up and down; it goes round at both ends. */
    if (gSys.keys[KEY_SLOT_GAME].fired & DPAD_UP)
    {
        if (lastIndex != 0)
            play_sound(SE_MENU_MOVE, -1);

        cursor--;
    }

    if (gSys.keys[KEY_SLOT_GAME].fired & DPAD_DOWN)
    {
        if (lastIndex != 0)
            play_sound(SE_MENU_MOVE, -1);

        cursor++;
    }

    if (cursor < 0)
        cursor = lastIndex;
    if (cursor > lastIndex)
        cursor = 0;

    /* the item under the cursor */
    gWorld->item = gWorld->items[cursor];
    u32 item = gWorld->item;
    gWorld->usedItem = &gItemTable[item];

    if (!is_unpacking())
    {
        /* the panels show what the item heals: HP, BP or both */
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

    /* a new item: the cursor moves to it, and its name shows */
    if (cursor != gWorld->itemCursor)
    {
        gWorld->itemCursor = cursor;
        cursor_place_in_list(cursor, LIST_ITEMS, 1, 0);
        gWorld->cursor->sprite->prio0 = gWorld->cursor->sprite->prio1 = gWorld->cursor->sprite->prio2 =
            gWorld->cursor->sprite->prio3 = 0;
        info_line_show(gItemTable[item].names[gSys.lang][1]);
    }

    /* the item is used with a jump onto its block, and only if the bag has it */
    s32 blockHit = command_block_check_hit(gWorld->commandCursor & CURSOR_ENTRY);
    if (gParty->items[item] == 0 || blockHit <= 0)
        return;

    s32 canUse = 0;

    /* the item is of use if one of the bros needs what it gives */
    for (s32 i = 0; i < 2; i++)
    {
        fig = gWorld->heroes[i];
        if (fig == NULL)
            continue;

        switch (gItemTable[item].kind)
        {
        case ITEM_KIND_HEAL_HP:
            if (fig->body.side == SIDE_HERO && fig->hp < fig->maxHp)
                canUse = 1;

            break;

        case ITEM_KIND_REVIVE:
            if (fig->body.side == SIDE_OUT)
                canUse = 1;

            break;

        case ITEM_KIND_HEAL_BP:
            if (fig->body.side == SIDE_HERO && fig->bp < fig->maxBp)
                canUse = 1;

            break;

        case ITEM_KIND_HEAL_HP_BP:
            if (fig->body.side == SIDE_HERO && (fig->hp < fig->maxHp || fig->bp < fig->maxBp))
                canUse = 1;

            break;

        case ITEM_KIND_CURE:
            if (fig->body.side != SIDE_HERO)
                break;

            /* the cure: the gear decides which status it is for */
            switch (fig->gearEffect[WORN_PANTS])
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
                if ((fig->status & STATUS_WEIGHT) && (fig->turns.weight != 0))
                    canUse = 1;

                break;
            }

            /* a bro with a curable status can be cured */
            if (fig->status & STATUS_CURABLE)
                canUse = 1;

            break;

        case ITEM_KIND_BATTLE_POW:
        case ITEM_KIND_BATTLE_DEF:
            canUse = 1;
            break;
        }
    }

    /* someone needs it: the item picks its targets */
    if (canUse)
    {
        ActorPart *target;

        play_sound(SE_MENU_PICK, -1);

        /* who gets the item depends on its kind */
        switch (gWorld->usedItem->kind)
        {
        case ITEM_KIND_HEAL_HP:
            /* an item for both bros: both get it */
            if (gWorld->usedItem->forBoth)
            {
                target = active;
                gWorld->targetMode = TARGET_BOTH | SIDE_HERO;
            }
            else
            {
                fig = other_hero(active);

                /* the bro who picked it when he is hurt or the other one is gone; else the other bro */
                if (active->hp < active->maxHp || fig == NULL || fig->body.side == SIDE_OUT)
                    target = active;
                else
                    target = fig;

                gWorld->targetMode = SIDE_HERO;
            }

            active->body.target = &target->body;
            owner->fn = target_marks_show;
            break;

        case ITEM_KIND_REVIVE:
            /* a revive goes to the other bro, who is down */
            target = other_hero(active);
            active->body.target = &target->body;
            gWorld->targetMode = SIDE_OUT;
            owner->fn = target_marks_show;
            break;

        case ITEM_KIND_HEAL_BP:
        {
            ActorPart *cand = other_hero(active);

            /* the one who picked it when he is short of BP or the other one is gone; else the other */
            if (active->bp < active->maxBp || cand == NULL || cand->body.side == SIDE_OUT)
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
            ActorPart *cand = other_hero(active);

            if (active->hp < active->maxHp || active->bp < active->maxBp || cand == NULL ||
                cand->body.side == SIDE_OUT)
            {
                target = active;
            }
            else
            {
                target = cand;
            }

            gWorld->targetMode = SIDE_HERO;
            active->body.target = &target->body;
            owner->fn = target_marks_show;
            break;
        }

        case ITEM_KIND_CURE:
            fig = other_hero(active);

            /* the bro who picked it when he is curable or the other one is gone */
            if ((active->status & STATUS_CURABLE) || fig == NULL || fig->body.side == SIDE_OUT)
                target = active;
            else
                target = fig;

            /* the gear decides which status the cure is for */
            switch (active->gearEffect[WORN_PANTS])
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
                if ((active->status & STATUS_WEIGHT) && (active->turns.weight != 0))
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

            /* the battle item works on the bro who picked it */
            target = active;
            active->body.target = &active->body;
            gWorld->targetMode = SIDE_HERO;
            owner->fn = target_marks_show;
            break;

        default:
            play_sound(SE_MENU_REFUSE, -1);
            return;
        }

        /* the command ring goes away; now the target is picked */
        command_block_take_out();
        command_ring_show(1, NULL, 0);
        list_window_close();

        /* the target's name shows, and the cursor points at it */
        if (target != NULL)
        {
            if (gWorld->targetMode & TARGET_BOTH)
                info_line_show_centered(gBroNames[gSys.lang][2]);
            else if (target->id < 0)
                info_line_show_centered(gBroNames[gSys.lang][~target->id]);
            else
                info_line_show_centered(*target->tmpl->names[gSys.lang]);

            if (target->body.side == SIDE_HERO)
                cursor_point_at_part(target, CURSOR_ON_BRO);
            else
                cursor_point_at_part(target, CURSOR_ON_ENEMY);
        }

        /* the hint window asks for the target */
        hint_window_set_mode(HINT_ITEM_TARGET);
        active->attackIndex = HERO_ATTACK_ITEM;
    }
    else
    {
        play_sound(SE_MENU_REFUSE, -1);
    }
}

/* ==========================================================================
 * Target marks: who can be picked
 * ========================================================================== */

/* Puts a mark over everybody who can be picked now, except the one the cursor is on. Marks without use wait
 * far outside the screen. */
static void target_marks_place(void)
{
    ActorPart *active = gWorld->active;
    Actor *target = active->body.target;
    SpriteNode *m = gWorld->targetMarks->chain;

    if (target != NULL)
    {
        /* the first mark is over the bro who picks */
        m->x = active->body.baseX - 4 * ONE_PIXEL;
        m->y = active->body.baseY;
        m->z = active->homeZ + 48 * ONE_PIXEL;
        m->flip = 1;
        m = m->next;

        /* with an item for both bros, the other marks stay out of sight */
        if (gWorld->targetMode & TARGET_BOTH)
        {
            for (; m != NULL; m = m->next)
                m->x = MARK_NOWHERE;

            return;
        }
    }

    u8 mode = gWorld->targetMode;

    /* the marks for the side of the targets, but not for the one the cursor is on */
    if (mode != SIDE_OUT)
    {
        u32 side = mode & TARGET_SIDE;
        ActorPart **figSlot = gWorld->slots;

        for (s16 n = 8; n != 0; n--)
        {
            ActorPart *fig = *figSlot;

            if (fig->body.side == side && !fig->untargetable && &fig->body != target)
            {
                /* an enemy's mark sits at its middle, a bro's mark beside him */
                if (fig->body.side == SIDE_ENEMY)
                {
                    m->x = fig->body.baseX + fig->setup->ofsX * ONE_PIXEL;
                    m->y = fig->body.baseY + fig->setup->ofsY * ONE_PIXEL;
                    m->z = fig->body.baseZ + fig->setup->ofsZ * ONE_PIXEL;
                    m->flip = 0;
                }
                else
                {
                    m->x = fig->body.baseX + 4 * ONE_PIXEL;
                    m->y = fig->body.baseY;
                    m->z = 8 * ONE_PIXEL;
                    m->flip = 1;
                }

                m = m->next;
            }

            figSlot++;
        }
    }
    else
    {
        if (m == NULL)
            return;

        /* the mark goes over the bro who is down: Mario, or Luigi when Mario is up or cannot be picked */
        ActorPart **figp = &gWorld->slots[SLOT_MARIO];
        u32 side = (*figp)->body.side;
        if (side != SIDE_OUT || (*figp)->untargetable)
            figp = &gWorld->slots[SLOT_LUIGI];

        m->x = (*figp)->body.baseX + (*figp)->setup->ofsX * ONE_PIXEL;
        m->y = (*figp)->body.baseY + (*figp)->setup->ofsY * ONE_PIXEL;
        m->z = (*figp)->body.baseZ + 32 * ONE_PIXEL;
        m->flip = 1;
        m = m->next;
    }

    /* the marks left over are moved out of sight */
    for (; m != NULL; m = m->next)
        m->x = MARK_NOWHERE;
}

/* Makes a mark for everybody on the target side. An item for both bros also gets a second cursor over the
 * other bro. */
static void target_marks_show(TaskNode *owner)
{
    SpriteNode *node;

    /* the marks wait until the cursor has stopped moving */
    if (gWorld->cursor->motionLeft != 0)
        return;

    ActorPart **figSlot = gWorld->slots;
    gWorld->targetMarks = draw_node_take();
    gWorld->targetMarks->sprite = sprite_create(SPRITE_BATTLE_ICONS, ICON_TARGET_MARK, 1, 1);
    sprite_show(gWorld->targetMarks->sprite);

    if (gWorld->targetMode != SIDE_OUT)
    {
        /* a node for each targetable figure on that side */
        u32 side = gWorld->targetMode & TARGET_SIDE;

        gWorld->targetMarks->chain = NULL;

        for (s32 i = 0; i < 8; i++)
        {
            ActorPart *fig = *figSlot;

            if (fig->body.side == side && !fig->untargetable)
            {
                node = sprite_node_alloc(MARK_NOWHERE, 0, 0);
                node->next = gWorld->targetMarks->chain;
                gWorld->targetMarks->chain = node;
            }

            figSlot++;
        }
    }
    else
    {
        node = sprite_node_alloc(MARK_NOWHERE, 0, 0);
        node->next = NULL;
        gWorld->targetMarks->chain = node;
    }

    target_marks_place();
    CommandRing *panel = gWorld->commandRing;
    panel->index = 0;
    panel->hopSpeed = 0;

    /* an item for both bros: the other bro gets a second cursor */
    if (gWorld->targetMode & TARGET_BOTH)
    {
        /* the second cursor is a sign beside the other bro */
        ActorPart *cand = other_active_hero(gWorld->active);

        if (cand != NULL)
        {
            Sprite *sprite = sprite_create(SPRITE_BATTLE_ICONS, gWorld->cursor->sprite->anim, 2, 1);

            sprite_show(sprite);
            sprite->x = cand->body.baseX / ONE_PIXEL + 32;
            sprite->y = cand->body.baseY / ONE_PIXEL - 4;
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

/* And back to the enemies, with weak knees if he has few HP. */
static void hero_face_enemies(Actor *hero)
{
    if (hero->sprite->anim == HERO_CHOOSE)
    {
        sprite_set_action(hero, HERO_STAND, SAME_SPRITE, 0);
        if (hero->sprite->anim == HERO_CHOOSE)
            sprite_set_action(hero, HERO_STAND_WEAK, SAME_SPRITE, 0);
    }
}

/* ==========================================================================
 * Choosing the target
 * ========================================================================== */

/* The player picks the target. Without one (the cursor on the bro himself) the block takes the choice back,
 * as L and R do. */
void turn_choose_target(TaskNode *owner)
{
    ActorPart *fig;

    fig = gWorld->active;
    Actor *target = fig->body.target;

    /* the D-pad moves the target among the ones that can be picked */
    target_pick_by_dpad(fig, gWorld->targetMode);

    /* the target changed: the cursor moves to the new one, and its name shows */
    if (target != fig->body.target)
    {
        target = fig->body.target;
        if (target == NULL)
        {
            info_line_show_centered(gHeroMenuTextA[gSys.lang][0]);
            cursor_point_at_active(CURSOR_ON_ACTIVE);
            gWorld->active->body.hitMario = 0;
        }
        else
        {
            s16 hero = target->part->id;

            /* the name of the bro, or of the enemy */
            if (hero < 0)
            {
                u8 **text = gBroNames[gSys.lang];

                if (hero != PART_ID_MARIO)
                    text++;

                info_line_show_centered(*text);
            }
            else
            {
                info_line_show_centered(*target->part->tmpl->names[gSys.lang]);
            }

            /* the cursor points at the bro or at the enemy */
            if (target->side == SIDE_HERO)
                cursor_point_at_part(target->part, CURSOR_ON_BRO);
            else
                cursor_point_at_part(target->part, CURSOR_ON_ENEMY);

            gWorld->active->body.hitMario = 1;
        }

        /* the marks move to the new target */
        target_marks_place();
        play_sound(SE_MENU_MOVE, -1);
    }

    /* no target: the bro faces the player; else he faces the enemies */
    if (target == NULL)
    {
        Actor *bro = &fig->body;

        hero_face_player(bro);
    }

    else
    {
        Actor *bro = &fig->body;

        hero_face_enemies(bro);
    }

    /* a confirmed choice is remembered for this bro's next turn */
    if (gWorld->confirm && target != NULL)
    {
        s32 idx = ~gWorld->active->id;

        switch (gWorld->command)
        {
        case COMMAND_SOLO:
            /* the solo attack, with the place in its list */
            gWorld->lastPick[LIST_SOLO][idx] = gWorld->soloAttack;
            gWorld->savedScroll[idx][LIST_SOLO] = gWorld->listScroll[LIST_SOLO];
            gWorld->savedRow[idx][LIST_SOLO] = gWorld->listRow[LIST_SOLO];
            break;

        case COMMAND_BROS:
        {
            u32 sel = gWorld->brosAttack;
            s16 mask = 3 << (sel * 2);

            /* the Bros. Attack and its levels */
            gWorld->lastPick[LIST_BROS][idx] = sel;
            gParty->bros[idx].brosLevels =
                (gParty->bros[idx].brosLevels & ~mask) | (gWorld->brosLevels & mask);
            gWorld->savedScroll[idx][LIST_BROS] = gWorld->listScroll[LIST_BROS];
            gWorld->savedRow[idx][LIST_BROS] = gWorld->listRow[LIST_BROS];

            /* slow and normal show the buttons, expert does not */
            switch (gWorld->brosLevel)
            {
            case 0:
                gWorld->dims = 1;
                gWorld->slowPress = 1;
                gWorld->showButtons = 1;
                gWorld->unused5 = 1;
                break;

            case 1:
                gWorld->dims = 0;
                gWorld->slowPress = 0;
                gWorld->showButtons = 1;
                gWorld->unused5 = 1;
                break;

            case 2:
                gWorld->dims = 0;
                gWorld->slowPress = 0;
                gWorld->showButtons = 0;
                gWorld->unused5 = 0;
                break;
            }

            break;
        }

        case COMMAND_ITEM:
        {
            ActorPart *f = target->part;
            u32 ok = 0;

            /* the item must do something for this target, or it is refused */
            switch (gWorld->usedItem->kind)
            {
            case ITEM_KIND_HEAL_HP:
                if (f->hp < f->maxHp)
                    ok = 1;

                break;

            case ITEM_KIND_REVIVE:
                if (target->side == SIDE_OUT)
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
                switch (f->gearEffect[WORN_PANTS])
                {
                default:
                    if ((f->status & STATUS_WEIGHT) && (f->turns.weight != 0))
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

            /* the item does nothing here: the refuse sound, and the choice stays */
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

        /* an enemy target is remembered for the next turn */
        if (target->side == SIDE_ENEMY)
            gWorld->lastTarget[idx] = target->part->slot;

        /* the marks go away first, then the item or the attack starts */
        if (gWorld->command == COMMAND_ITEM)
        {
            gWorkBuf->savedState = turn_load_item;
            owner->fn = target_marks_hide;
            for (s32 i = 0; i < 8; i++)
                gWorld->slots[i]->turns.frontCached = 0;

            gWorld->marksHeld = 1;
        }
        else
        {
            play_sound(SE_MENU_CONFIRM, -1);
            gWorkBuf->savedState = turn_load_attack;
            owner->fn = target_marks_hide;
            for (s32 i = 0; i < 8; i++)
                gWorld->slots[i]->turns.frontCached = 0;

            gWorld->marksHeld = 1;
        }

        /* Everything the menu shows goes. */
        command_ring_close(gWorld->commandRing);
        cursor_release();
        info_line_start_slide_out();
        hint_window_start_slide_out();
        menu_palette_borrow();
        return;
    }

    /* a jump on the block, or L or R, takes the choice back */
    bros_jump_by_buttons();
    s32 i = command_block_check_hit(0);
    if (gWorld->noCancel)
        return;
    if (i >= 0 && !(gSys.keys[KEY_SLOT_GAME].pressed & (R_BUTTON | L_BUTTON)))
        return;

    Actor *actor = &fig->body;

    /* The bro stands in front of a list again, without a target. */
    hero_face_enemies(actor);
    actor->target = NULL;
    actor->hitMario = 1;

    /* back to the list of the command he chose */
    switch (gWorld->command)
    {
    case COMMAND_SOLO:
        /* with one solo attack, he goes back to the commands */
        if (gWorld->soloCount > 1)
        {
            gWorld->soloCursor |= CURSOR_AWAY;
            hint_window_set_mode(HINT_SOLO_LIST);
            list_window_show(LIST_SOLO);
            info_line_release();

            command_block_put_back();
            command_ring_show(gWorld->commandCount, gWorld->commands, 0);
            gWorkBuf->savedState = turn_choose_solo_attack;
            owner->fn = target_marks_hide;
        }
        else
        {
            actor->hitMario = 0;
            fig->body.target = NULL;
            cursor_point_at_active(CURSOR_ON_ACTIVE);
            gWorld->soloAttack = NOT_PICKED;
            gWorld->commandCursor |= CURSOR_AWAY;
            hint_window_set_mode(HINT_COMMANDS);

            command_block_put_back();
            command_ring_show(gWorld->commandCount, gWorld->commands, 0);
            gWorkBuf->savedState = turn_choose_command;
            owner->fn = target_marks_hide;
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

/* Removes the marks over the targets, then goes on with gWorkBuf->savedState. */
static void target_marks_hide(TaskNode *owner)
{
    DrawNode **marks = &gWorld->targetMarks;
    SpriteNode *node = (*marks)->chain;

    while (node != NULL)
        node = sprite_node_release(node);

    hidden_sprite_release((*marks)->sprite);
    (*marks)->sprite = NULL;
    *marks = NULL;
    owner->fn = gWorkBuf->savedState;
}

static void turn_load_item(TaskNode *owner)
{
    if (gWorld->commandRing == NULL)
    {
        load_item_sprites(gWorld->item);
        owner->fn = turn_start_item;
        battle_raise_events(BATTLE_EVENT_BRO_CHOSE);
    }
}

/* The item is taken away as soon as the bro starts to use it. */
void turn_start_item(TaskNode *owner)
{
    if (!is_unpacking() && !gWorld->heroJumps)
    {
        item_use_start(&gWorld->active->body);
        battle_change_item_count(gWorld->item, -1);
        gWorld->item = NOT_PICKED;
        owner->fn = turn_run_action;
        battle_set_events(BATTLE_EVENT_ACTION);
    }
}

static void turn_load_attack(TaskNode *owner)
{
    if (gWorld->commandRing == NULL)
    {
        ActorPart *curObj = gWorld->active;

        load_attack_nop();
        load_actor_sprites(&curObj->body);
        owner->fn = turn_start_attack;
        battle_raise_events(BATTLE_EVENT_BRO_CHOSE);
    }
}

/* ==========================================================================
 * Items for both bros
 * ========================================================================== */

/* Like turn_choose_target for an item for both bros: it can only be confirmed or taken back. */
static void turn_choose_both_bros(TaskNode *owner)
{
    ActorPart *bro;
    ActorPart *bro2;

    bro = gWorld->active;
    Actor *target = bro->body.target;
    target_pick_by_dpad(bro, gWorld->targetMode);

    if (target != bro->body.target)
    {
        /* the target changed: update the help text, the cursor and the marker */
        target = bro->body.target;
        if (target == NULL)
        {
            info_line_show_centered(gHeroMenuTextA[gSys.lang][0]);
            cursor_point_at_active(CURSOR_ON_ACTIVE);
            gWorld->active->body.hitMario = 0;
            if (gWorld->nameSign != NULL)
                sprite_hide(gWorld->nameSign);
        }
        else
        {
            info_line_show_centered(gBroNames[gSys.lang][2]);
            cursor_point_at_part(target->part, CURSOR_ON_BRO);
            gWorld->active->body.hitMario = 1;

            if (gWorld->nameSign != NULL)
            {
                sprite_show(gWorld->nameSign);
                gWorld->nameSign->frame = 0;

                /* the sign and the cursor play in step */
                gWorld->nameSign->frameTime = gWorld->cursor->sprite->frameTime + 1;
            }
        }

        target_marks_place();
        play_sound(SE_MENU_MOVE, -1);
    }

    if (target == NULL)
    {
        Actor *bro2 = &bro->body;

        hero_face_player(bro2);
    }

    else
    {
        Actor *bro2 = &bro->body;

        hero_face_enemies(bro2);
    }

    Actor *broActor = &bro->body;

    if (gWorld->confirm && target != NULL)
    {
        /* confirmed: remember the chosen command for this bro */
        s32 broIndex = ~gWorld->active->id;

        gWorld->lastPick[LIST_ITEMS][broIndex] = gWorld->item;
        gWorld->savedScroll[broIndex][LIST_ITEMS] = gWorld->listScroll[LIST_ITEMS];
        gWorld->savedRow[broIndex][LIST_ITEMS] = gWorld->listRow[LIST_ITEMS];

        if (gWorld->nameSign != NULL)
        {
            hidden_sprite_release(gWorld->nameSign);
            gWorld->nameSign = NULL;
        }

        ActorPart *bro1 = gWorld->heroes[0];
        bro2 = gWorld->heroes[1];

        /* only useful if a bro still standing is below max HP */
        if (!((bro1->body.side == SIDE_HERO && bro1->hp < bro1->maxHp) ||
              (bro2 != NULL && bro2->body.side == SIDE_HERO && bro2->hp < bro2->maxHp)))
        {
            play_sound(SE_MENU_REFUSE, -1);
        }
        else
        {
            gWorkBuf->savedState = turn_load_item;
            owner->fn = target_marks_hide;
            for (s32 i = 0; i < 8; i++)
                gWorld->slots[i]->turns.frontCached = 0;

            gWorld->marksHeld = 1;

            /* Everything the menu shows goes. */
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

        s32 blockResult = command_block_check_hit(0);
        if (!gWorld->noCancel &&
            (blockResult < 0 || (gSys.keys[KEY_SLOT_GAME].pressed & (R_BUTTON | L_BUTTON))))
        {
            /* back out to the command blocks */
            if (gWorld->nameSign != NULL)
            {
                hidden_sprite_release(gWorld->nameSign);
                gWorld->nameSign = NULL;
            }

            /* The bro stands in front of a list again, without a target. */
            hero_face_enemies(broActor);
            broActor->target = NULL;
            broActor->hitMario = 1;

            gWorld->itemCursor |= CURSOR_AWAY;
            hint_window_set_mode(HINT_ITEM_LIST);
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

/* A script has started an attack: after a short pause the turn runs it like any other. */
void turn_resume_action(TaskNode *owner)
{
    owner->timer--;

    if (owner->timer <= 0 && !is_unpacking())
    {
        dodge_signs_update();
        owner->fn = turn_run_action;
    }
}

/* The enemy's script does the rest of his turn; a script that attacks puts the turn into turn_resume_action
 * meanwhile. */
static void turn_wait_enemy_script(TaskNode *owner)
{
    if (battle_is_idle() && !gWorld->scriptBusy)
    {
        if (gWorld->command == COMMAND_ITEM)
        {
            s32 i;

            for (i = 0; i < 2; i++)
                hp_panel_set_mode(i, HP_PANEL_HP_AND_BP);
        }

        owner->fn = turn_end;
    }
}

/* ==========================================================================
 * Running the action of a turn
 * ========================================================================== */

/* Runs one frame of all actors: shows the hits, moves them and runs their states. Returns the sides that are
 * still busy, one bit each (also in gWorld->busyKinds). */
static u32 battle_actors_step(void)
{
    Actor *obj;
    u32 modes;

    modes = 0;

    /* the hits on the screen: a side with a hit stays busy */
    for (obj = gWorld->layers; obj != NULL; obj = obj->next)
    {
        if (obj->attacker != 0)
        {
            actor_show_hit(obj);
            modes |= 1 << obj->side;
        }
    }

    /* each actor is moved, then its state runs */
    for (obj = gWorld->layers; obj != NULL; obj = obj->next)
    {
        if (obj->state != 0)
        {
            if (!obj->paused)
            {
                /* the motion goes first, then the state runs */
                if (obj->part != NULL && !obj->taskMoves && obj->motionLeft != 0)
                    motion_step(obj);

                obj->state(obj);

                if (obj->state == 0)
                {
                    /* the state ended: stop its motion */
                    if (obj->part->id < 0)
                        obj->sprite->animSpeed = 16;

                    obj->arrived = 0;
                    obj->motionStart = 0;
                    obj->progress = 0;
                    obj->motionLeft = 0;
                    obj->targetX = 0;
                    obj->targetY = 0;
                    obj->targetZ = 0;

                    obj->dx = 0;
                    obj->dy = 0;
                    obj->dh = 0;
                    obj->arcHeight = 0;
                    obj->dhStep = 0;
                    obj->ground = 0;
                }
            }
        }
        else if (obj->part != NULL && !obj->taskMoves && obj->motionLeft != 0)
        {
            motion_step(obj);
        }
    }

    /* the sides that are still busy */
    for (obj = gWorld->layers; obj != NULL; obj = obj->next)
    {
        if (obj->state != 0)
            modes |= 1 << obj->side;
    }

    gWorld->busyKinds = modes;
    return modes;
}

/* Starts the chosen attack once its graphics are loaded; a Bros. Attack is paid now. attackKinds notes which
 * kind of attack each bro used, two bits per bro. */
static void turn_start_attack(TaskNode *owner)
{
    Actor *actor;

    /* the attack waits until its graphics are unpacked */
    if (is_unpacking() != 0)
        return;
    if (gWorld->heroJumps)
        return;

    actor = &gWorld->active->body;
    actor->attack->routine(actor);
    actor->hitOnce = 0;
    actor->skipHurt = 0;

    /* a Bros. Attack: both bros get its kind, and its BP cost is paid now */
    if (gWorld->command == COMMAND_BROS)
    {
        u32 step;
        u32 steps = ((gWorld->brosAttack & PICKED_ROW) / BROS_ROWS_PER_SOLO) + ATTACK_KIND_JUMP;

        gWorld->attackKinds = steps | (steps << 2);
        ActorPart *part = actor->part;
        s32 bp = part->bp;

        if (gWorld->brosLevel <= 1)
            step = gWorld->brosAttackRows[gWorld->brosAttack].costEarly;
        else
            step = gWorld->brosAttackRows[gWorld->brosAttack].cost;

        part->bp = bp - step;
    }
    else
    {
        /* a solo attack: the kind of this bro only, shifted for Luigi */
        gWorld->attackKinds = (gWorld->soloAttack & PICKED_ROW) + ATTACK_KIND_JUMP;
        if (gWorld->active->id == PART_ID_LUIGI)
            gWorld->attackKinds <<= 2;
    }

    owner->fn = turn_run_action;
    battle_set_events(BATTLE_EVENT_ACTION);
}

/* Runs the turn's action until nobody is busy. While an enemy attacks, A and B make the bros dodge by a jump
 * or with the hammer, whichever the attack asks for; the buttons of a bro who can't only buzz. */
void turn_run_action(TaskNode *owner)
{
    u32 modes = battle_actors_step();

    /* no bro is busy: the Bros. Attack is no longer picked */
    if (!(modes & (1 << SIDE_HERO)))
        gWorld->brosAttack = NOT_PICKED;

    if (gWorld->canDodge && (modes & (1 << SIDE_ENEMY)) && gWorld->brosAttack == NOT_PICKED)
    {
        /* a blocked key makes the sound */
        if (!gWorld->blocksKeys && (gSys.keys[KEY_SLOT_PAD].pressed & (R_BUTTON | L_BUTTON)))
            play_sound(SE_KEY_BLOCKED, -1);

        /* Mario dodges with A */
        ActorPart *hero = gWorld->slots[SLOT_MARIO];
        if (hero == NULL || hero->body.part == NULL || hero->body.side != SIDE_HERO)
        {
            /* no Mario to dodge: a press of A makes the sound */
            if (!gWorld->blocksKeys && (gSys.keys[KEY_SLOT_PAD].pressed & A_BUTTON))
                play_sound(SE_KEY_BLOCKED, -1);
        }
        else if (hero->body.state == 0 && !hero->body.hold && !(hero->status & STATUS_NO_TURN) &&
                 (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON))
        {
            /* the dodge is a jump or a hammer, as the attack asks */
            switch (gWorld->dodge)
            {
            case DODGE_JUMP:
            case DODGE_SHELL:
                /* a bro who cannot jump does not dodge */
                if (!(hero->status & STATUS_NO_JUMP))
                {
                    if (gWorld->attackKinds == ATTACK_KIND_NONE)
                        gWorld->attackKinds = ATTACK_KIND_JUMP;

                    hero_dodge_by_jump(&hero->body);
                }

                break;

            case DODGE_HAMMER:
                /* the hammer dodge is only there when the room allows it */
                if (test_flag(gGameVars->roomFlags, NULL, FLAG_DODGE_WITH_HAMMERS) &&
                    !(hero->status & STATUS_NO_HAMMER))
                {
                    if (gWorld->attackKinds == ATTACK_KIND_NONE)
                        gWorld->attackKinds = ATTACK_KIND_HAMMER;

                    /* the hammer swings with the button of this bro */
                    hero->body.work[WORK_SWING_BUTTON] = A_BUTTON;
                    hero_dodge_by_hammer(&hero->body);
                }

                break;
            }
        }

        /* Luigi dodges with B */
        hero = gWorld->slots[SLOT_LUIGI];
        if (hero == NULL || hero->body.part == NULL || hero->body.side != SIDE_HERO)
        {
            if (!gWorld->blocksKeys && (gSys.keys[KEY_SLOT_PAD].pressed & B_BUTTON))
                play_sound(SE_KEY_BLOCKED, -1);
        }
        else if (hero->body.state == 0 && !hero->body.hold && !(hero->status & STATUS_NO_TURN) &&
                 (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON))
        {
            switch (gWorld->dodge)
            {
            case DODGE_JUMP:
            case DODGE_SHELL:
                if (!(hero->status & STATUS_NO_JUMP))
                {
                    if (gWorld->attackKinds == ATTACK_KIND_NONE)
                        gWorld->attackKinds = ATTACK_KIND_JUMP << 2;

                    hero_dodge_by_jump(&hero->body);
                }

                break;

            case DODGE_HAMMER:
                if (test_flag(gGameVars->roomFlags, NULL, FLAG_DODGE_WITH_HAMMERS) &&
                    !(hero->status & STATUS_NO_HAMMER))
                {
                    if (gWorld->attackKinds == ATTACK_KIND_NONE)
                        gWorld->attackKinds = ATTACK_KIND_HAMMER << 2;

                    hero->body.work[WORK_SWING_BUTTON] = B_BUTTON;
                    hero_dodge_by_hammer(&hero->body);
                }

                break;
            }
        }
    }

    /* no actor is busy: the action is over */
    if (modes == 0)
    {
        gWorld->canDodge = 0;

        /* a drain from the badge is paid out first */
        if (gWorld->drainDamage != 0)
            turn_drain_start(owner);
        else
            turn_finish_action(owner);
    }
}

/* With the right badge a solo attack gives the bro a tenth of the damage back as HP (at least 1). */
static void turn_drain_start(TaskNode *owner)
{
    owner->fn = turn_drain_start;
    if (!battle_is_idle())
        return;

    ActorPart *curObj = gWorld->active;
    owner->x = 0;

    switch (curObj->gearEffect[WORN_BADGE])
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

    owner->step = REGEN_HP;
    gWorld->drainDamage = 0;
    gWorkBuf->savedState = turn_finish_action;
    turn_regen_load(owner);
}

/* ==========================================================================
 * After the action: the turn ends and the hint scene
 * ========================================================================== */

/* After a Bros. Attack that was done perfectly often enough, the bros find out that it has an advanced
 * form. */
static void turn_finish_action(TaskNode *owner)
{
    owner->fn = turn_finish_action;

    /* waits until nothing else is going on */
    if (!battle_is_idle())
        return;

    /* the next step checks which sides are left */
    owner->fn = turn_check_sides;

    /* an enemy's turn ends: its attack is over */
    if (gWorld->active->id >= 0)
    {
        battle_clear_events(BATTLE_EVENT_ENEMY_ATTACK);
        battle_raise_events_and_pause(BATTLE_EVENT_ENEMY_ATTACK_OVER);
    }
    else if (gWorld->perfect)
    {
        /* a bro's turn: a perfect Bros. Attack may show its advanced form */
        ActorPart *mario = gWorld->heroes[0];
        ActorPart *luigi = gWorld->heroes[1];
        u32 pick = 0;

        /* both bros must be up and able to act to count the perfect moves */
        if (mario->body.side == SIDE_HERO && luigi->body.side == SIDE_HERO &&
            !(mario->status & STATUS_NO_TURN) && !(luigi->status & STATUS_NO_TURN))
        {
            pick = bros_move_count_perfect();
        }

        if (pick != 0)
        {
            /* the counts tell the hint scene which moves were perfect */
            gWorld->soloCount = pick - 1;
            gWorld->brosCount = -pick + 2;
            owner->fn = hint_scene_start;
        }
        else
        {
            gWorld->perfect = 0;
        }

        /* the bros' action is over, and the scripts are told */
        battle_clear_events(BATTLE_EVENT_ACTION);
        battle_raise_events_and_pause(BATTLE_EVENT_BRO_ACTION_OVER);
    }
    else
    {
        battle_clear_events(BATTLE_EVENT_ACTION);
        battle_raise_events_and_pause(BATTLE_EVENT_BRO_ACTION_OVER);
    }

    /* the buttons go away */
    gWorld->showButtons = 0;
}

/* Waits for the enemy's script. Then the battle ends when a side has nobody left, else the turn. */
static void turn_check_sides(TaskNode *owner)
{
    s32 i;

    if (gWorld->cur->part_flags(gWorld->active->slot) != 0)
        return;

    if (gWorld->heroesLeft == 0 || gWorld->enemiesLeft == 0)
    {
        owner->fn = battle_end_start;
        return;
    }

    owner->fn = turn_wait_enemy_script;

    for (i = 0; i < 8; i++)
    {
        ActorPart *obj = gWorld->slots[i];

        if (obj->body.side != SIDE_OUT && obj->body.side != SIDE_NONE && !obj->hadTurn)
            break;
    }

    if (i == 8)
    {
        /* the round is over */
        battle_raise_events_and_pause(BATTLE_EVENT_ROUND_OVER);
    }

    battle_raise_events_and_pause(BATTLE_EVENT_ENEMY_TURN_OVER);
}

/* Before the bros celebrate, the one who is carried is put down. */
static void battle_end_start(TaskNode *owner)
{
    if (!battle_is_idle())
        return;
    if (gWorld->heroJumps)
        return;

    if (gWorld->carrying && gWorld->enemiesLeft == 0 &&
        !((gWorld->heroes[0]->status | gWorld->heroes[1]->status) & STATUS_NO_TURN))
    {
        gWorkBuf->savedState = battle_end_start;
        owner->fn = ko_put_down_start;
        return;
    }

    if (gWorld->command == COMMAND_ITEM)
    {
        for (s32 i = 0; i < 2; i++)
            hp_panel_set_mode(i, HP_PANEL_HP_AND_BP);
    }

    hint_window_start_slide_out();
    turn_end(owner);
    owner->fn = battle_end_save_bros;
}

/* Writes the bros' HP (at least 1) and BP back and goes on by how the battle ended. */
static void battle_end_save_bros(TaskNode *owner)
{
    BroStats *hero;
    void (*next)(TaskNode *);
    s32 broIndex = ~gWorld->heroes[0]->id;

    hero = &gParty->bros[broIndex];
    hero->hp = gWorld->slots[broIndex + SLOT_MARIO]->hp;
    hero->bp = gWorld->slots[broIndex + SLOT_MARIO]->bp;
    if (hero->hp == 0)
        hero->hp = 1;

    /* the second bro, if he is in the battle, is saved the same way */
    if (gWorld->heroes[1] != NULL)
    {
        broIndex = ~gWorld->heroes[1]->id;
        hero = &gParty->bros[broIndex];
        hero->hp = gWorld->slots[broIndex + SLOT_MARIO]->hp;
        hero->bp = gWorld->slots[broIndex + SLOT_MARIO]->bp;

        if (hero->hp == 0)
            hero->hp = 1;
    }

    /* the next step depends on the end: lost, won or fled */
    if (gWorld->heroesLeft == 0 || gWorld->enemiesLeft == 0)
    {
        next = battle_end_lost;
        if (gWorld->heroesLeft != 0)
            next = battle_end_won;
    }
    else
    {
        next = battle_end_fled;
    }

    next(owner);
}

static void battle_end_won(TaskNode *owner)
{
    gWorld->params->result = BATTLE_WON;
    hp_panels_close();
    dodge_signs_release();
    music_play(1, SONG_BATTLE_WON, -1);
    owner->fn = battle_end_count_rewards;
    battle_raise_events_and_pause(BATTLE_EVENT_WON);
}

/* ==========================================================================
 * Battle end: rewards and the bros
 * ========================================================================== */

/* Adds up the EXP, coins and dropped items of the beaten enemies. Gear raises the chances, adds a Mushroom or
 * doubles the coins or the EXP (the latter only when nobody was hurt). */
static void battle_end_count_rewards(TaskNode *owner)
{
    u32 marioTrousers = 0;
    u32 luigiTrousers = 0;
    u32 marioAccessory = 0;
    u32 luigiAccessory = 0;
    s32 count;
    s32 i;
    ActorPart *bro = gWorld->heroes[1];

    /* Luigi's gear: the pants and the accessory decide the rewards */
    if (bro != NULL && bro->body.side == SIDE_HERO)
    {
        /* the statuses end with the battle */
        bro->status = 0;
        luigiTrousers = bro->gearEffect[WORN_PANTS];
        luigiAccessory = bro->gearEffect[WORN_ACCESSORY];
    }

    /* the same for Mario */
    bro = gWorld->heroes[0];
    if (bro != NULL && bro->body.side == SIDE_HERO)
    {
        bro->status = 0;
        marioTrousers = bro->gearEffect[WORN_PANTS];
        marioAccessory = bro->gearEffect[WORN_ACCESSORY];
    }

    gWorld->iconCount = 0;
    s32 grabbers = 0;

    /* pants that grab items: each one adds to the bonus */
    if (marioTrousers == GEAR_EFFECT_ITEM_GRAB)
        grabbers++;
    if (luigiTrousers == GEAR_EFFECT_ITEM_GRAB)
        grabbers++;

    /* the bonus is 12 for each grabber */
    s32 bonus = grabbers * 12;

    /* the rare-items accessory makes the first drop certain */
    s32 sure = (marioAccessory == GEAR_EFFECT_RARE_ITEMS) | (luigiAccessory == GEAR_EFFECT_RARE_ITEMS);

    /* each beaten enemy rolls for its drops, once for each time it was beaten */
    for (i = 0; i < gWorld->beatenKinds; i++)
    {
        const PartTemplate *tmpl = &gPartTemplates[gWorkBuf->beatenIds[i]];

        for (count = gWorkBuf->beatenCounts[i]; count > 0; count--)
            reward_add_drop(tmpl, bonus, sure);
    }

    for (i = 0; i < 6; i++)
    {
        ActorPart *enemy = gWorld->slots[i];

        if (enemy->tmpl != NULL)
        {
            gWorld->expGain += enemy->tmpl->exp;
            gWorld->coinGain += enemy->tmpl->coins;

            /* an enemy whose drop is not done yet rolls for it */
            if (enemy->turns.dropState == 0)
                reward_add_drop(enemy->tmpl, bonus, sure);
        }
    }

    /* pants that win a Mushroom: one for each bro who wears them */
    u8 mushrooms = marioTrousers == GEAR_EFFECT_WIN_MUSHROOM;
    count = mushrooms;
    if (luigiTrousers == GEAR_EFFECT_WIN_MUSHROOM)
        count++;
    for (; count != 0; count--)
        reward_add_mushrooms();

    /* each reward goes to the party: its kind and its number are in one value */
    for (i = 0; i < gWorld->iconCount; i++)
    {
        party_give(gWorkBuf->rewards[i] >> 7, gWorkBuf->rewards[i] & 0x7F, gWorkBuf->rewardCounts[i]);
    }

    /* the double coins accessory doubles the coins */
    if (marioAccessory == GEAR_EFFECT_DOUBLE_COINS || luigiAccessory == GEAR_EFFECT_DOUBLE_COINS)
        gWorld->coinGain *= 2;

    /* the double EXP accessory doubles the EXP, when nobody was hurt */
    if (!gWorld->heroHurt &&
        (marioAccessory == GEAR_EFFECT_DOUBLE_EXP || luigiAccessory == GEAR_EFFECT_DOUBLE_EXP))
    {
        gWorld->expGain *= 2;
    }

    owner->fn = result_screen_load;
}

static void battle_end_lost(TaskNode *owner)
{
    gWorld->params->result = BATTLE_LOST;
    owner->fn = battle_end_load_bros;
    battle_raise_events_and_pause(BATTLE_EVENT_LOST);
}

static void battle_end_fled(TaskNode *owner)
{
    gWorld->params->result = BATTLE_FLED;
    for (s32 i = 0; i < 8; i++)
        gWorld->slots[i]->turns.frontCached = 0;

    owner->fn = battle_fled_start;
    battle_raise_events_and_pause(BATTLE_EVENT_FLED);
    load_flee_sprites();
}

static void battle_fled_start(TaskNode *owner)
{
    if (!gWorld->heroJumps && !is_unpacking())
    {
        bros_start_fleeing();
        owner->fn = battle_fled_run;
    }
}

/* The bros run away; coins they drop are not counted any more. */
static void battle_fled_run(TaskNode *owner)
{
    u32 busyModes = battle_actors_step();

    if (!(busyModes & (1 << SIDE_HERO)))
        gWorld->brosAttack = NOT_PICKED;

    if (busyModes != 0)
    {
        ActorPart *fig = gWorld->heroes[0];

        if (fig != NULL && fig->body.state == 0)
            fig->status &= ~STATUS_WEIGHT;

        fig = gWorld->heroes[1];
        if (fig != NULL && fig->body.state == 0)
            fig->status &= ~STATUS_WEIGHT;
    }
    else
    {
        battle_end_load_bros(owner);
    }
}

/* Darkens all but a bro who is down and loads the graphics of the result screen. */
static void result_screen_load(TaskNode *owner)
{
    u32 glyphIndex;

    if (gWorld->koState != KO_NONE)
    {
        battle_fade_start(PALETTE_FADE_OUT, RGB_BLACK, 32, 255,
                          gWorld->heroes[gWorld->koHero]->sprite->palMask);
        glyphIndex = gBattlePictureIds[PICTURE_RESULT_TILES];
    }
    else
    {
        battle_fade_start(PALETTE_FADE_OUT, RGB_BLACK, 32, 255, 0);
        glyphIndex = gBattlePictureIds[PICTURE_RESULT_TILES];
    }

    queue_tile_upload(2, ARCHIVE_ENTRY(gBattlePictures, glyphIndex), BG_TILES(2, 0), 114 * TILE_SIZE_4BPP,
                      NULL, 0);
    load_sprite_tiles(SPRITE_RESULT);
    load_sprite_tiles(SPRITE_MARIO_WIN);
    load_sprite_tiles(SPRITE_LUIGI_WIN);
    load_sprite_tiles(SPRITE_LEVEL_UP_LAKITU);

    load_sprite_tile_map(SPRITE_MARIO_WIN);
    load_sprite_tile_map(SPRITE_LUIGI_WIN);
    load_sprite_tile_map(SPRITE_LEVEL_UP_LAKITU);
    owner->timer = 12;
    owner->fn = result_screen_wait_load;
}

/* When the graphics are there, the bros walk up. */
static void result_screen_wait_load(TaskNode *owner)
{
    if (owner->timer > 0)
    {
        owner->timer--;
    }
    else
    {
        if (!is_unpacking())
        {
            sprite_set_anim(sprite_create(SPRITE_RESULT, 0, 0, 0), 0, -1, NULL, 0);
            battle_fade_hold();
            owner->fn = result_bros_walk_up;
        }
    }
}

/* The bro shows an action of SPRITE_MARIO_WIN or SPRITE_LUIGI_WIN. */
static void bro_pose(ActorPart *bro, u32 action)
{
    if (bro != NULL && bro->body.side == SIDE_HERO)
    {
        if (bro->id == PART_ID_MARIO)
            sprite_set_action(&bro->body, action, SPRITE_MARIO_WIN, 0);
        else
            sprite_set_action(&bro->body, action, SPRITE_LUIGI_WIN, 0);

        bro->body.sprite->hold = 0;
        bro->body.sprite->endMode = ANIM_LOOP;
    }
}

/* ==========================================================================
 * The result screen: bros and rewards
 * ========================================================================== */

/* The bros walk to the left edge of the screen. When both are there, the labels appear, dim as long as the
 * numbers count, and the list of the rewards is drawn. */
static void result_bros_walk_up(TaskNode *owner)
{
    s32 walking = 0;

    for (s32 i = 0; i < 2; i++)
    {
        ActorPart *bro = gWorld->heroes[i];

        if (bro != NULL && bro->body.side == SIDE_HERO)
        {
            /* each bro walks 3 pixels to the left */
            bro->body.pos.x -= 3 * ONE_PIXEL;

            /* a bro who reaches the edge of the screen stops there */
            if (bro->body.pos.x < gWorld->battleMap->camera_x() * ONE_PIXEL + 32 * ONE_PIXEL)
                bro->homeX = bro->body.pos.x = gWorld->battleMap->camera_x() * ONE_PIXEL + 32 * ONE_PIXEL;
            else
                walking = 1;
        }
    }

    /* the labels wait until both bros are there */
    if (walking)
        return;

    /* the labels of the bros who are up are dim while the numbers count */
    if (gWorld->heroes[1] != NULL)
    {
        if (gWorld->heroes[0]->body.side == SIDE_HERO)
            gWorld->tileWindow->copy_rect(1, 7, 5, 7, 6, RESULT_LABELS, LABEL_DIM);
        if (gWorld->heroes[1]->body.side == SIDE_HERO)
            gWorld->tileWindow->copy_rect(1, 7, 11, 7, 6, RESULT_LABELS + 6 * 32, LABEL_DIM);
    }
    else
    {
        s16 anim = gWorld->heroes[0]->id;

        if (anim == -1)
            gWorld->tileWindow->copy_rect(1, 7, 5, 7, 6, RESULT_LABELS, LABEL_DIM);
        else if (anim == -2)
            gWorld->tileWindow->copy_rect(1, 7, 5, 7, 6, RESULT_LABELS + 6 * 32, LABEL_DIM);
    }

    /* the frame around the list of rewards, n tile rows high */
    s32 n = 3;
    if (gWorld->iconCount != 0)
        n = (gWorld->iconCount * 11 + 1) / 8 + 2;

    gWorld->tileWindow->copy_rect(1, 14, 5, 16, n - 1, RESULT_LABELS + 6 + 1, TILEMAP_PALETTE(8));
    gWorld->tileWindow->copy_rect(1, 14, n + 4, 16, 1, RESULT_LABELS + 6 * 32 + 7, TILEMAP_PALETTE(8));
    gWorld->tileWindow->copy_rect(1, 14, n + 5, 16, 1, RESULT_LABELS + 7 * 32 + 7, TILEMAP_PALETTE(8));
    gWorld->tileWindow->copy_rect(1, 14, 13, 7, 4, RESULT_LABELS + 8 * 32 + 7, TILEMAP_PALETTE(8));
    gWorld->tileWindow->copy_rect(1, 21, 13, 7, 4, RESULT_LABELS + 8 * 32 + 14, LABEL_DIM);
    gWorld->tileWindow->slot_set(2, 0, 15, 6, 15, 11);
    gWorld->tileWindow->slot_fill(2, 0x90);

    /* the bros spin in their win pose */
    ActorPart *bro = gWorld->heroes[0];
    bro_pose(bro, WIN_SPIN);
    bro = gWorld->heroes[1];
    bro_pose(bro, WIN_SPIN);
    owner->timer = 0;
    owner->fn = result_draw_rewards;
}

/* Draws the names and amounts of the rewards, or "nothing", 11 pixels a row, as many per frame as the time
 * until scanline 140 allows; owner->timer is the next row. */
static void result_draw_rewards(TaskNode *owner)
{
    u8 *tiles = gWorld->tileBank;
    s32 row = owner->timer;
    s32 firstTile = (row * 11 + 1) / 8;
    s32 rowCount = 1;

    /* with no reward, one row says nothing */
    if (gWorld->iconCount != 0)
        rowCount = gWorld->iconCount;

    /* the first row clears the text tiles and starts the icons */
    if (row == 0)
    {
        gMemFill(0, tiles, 135 * TILE_SIZE_4BPP);
        gWorld->levelNumber = draw_task_add(reward_icons_draw, NULL);
    }

    for (;;)
    {
        u8 vcount;
        u8 *text;
        s32 icon = 0;

        /* a reward: its amount is written in the number column */
        if (gWorld->iconCount != 0)
        {
            icon = gWorkBuf->rewards[row];
            draw_text_number(tiles, 15, 104, row * 11 + 1, gWorkBuf->rewardCounts[row], 1, 0, NULL);
        }

        /* the name of the reward: badge, pants, bean, item, or nothing */
        switch (icon >> 7)
        {
        case GOODS_BADGE:
            text = *gBadgeTable[icon & 0x7F].names[gSys.lang];
            break;
        case GOODS_PANTS:
            text = *gPantsTable[icon & 0x7F].names[gSys.lang];
            break;
        case GOODS_BEAN:
            text = *gBeanTable[icon & 0x7F].names[gSys.lang];
            break;
        case GOODS_ITEM:
            text = *gItemTable[icon & 0x7F].names[gSys.lang];
            break;
        default:
            text = *gNoRewardTexts[gSys.lang];
            break;
        }

        draw_text(tiles, 15, 8, row * 11 + 1, text, 1);

        row++;
        if (rowCount <= row || vcount_store(&vcount) > 140)
        {
            gWorld->tileWindow->slot_queue_tiles(2, tiles + firstTile * 15 * 32, firstTile * 15,
                                                 ((row * 11 + 8) / 8 - firstTile) * 15);

            if (row < rowCount)
                owner->timer = row;
            else
                owner->fn = result_counts_start;

            return;
        }
    }
}

/* Makes a task of gWorld->drawTasks that shows `gain` and `total` and counts the one down and the other up,
 * from owner->timer == start for `frames` frames. The limit of the total is -1 (999999), -2 (9999) or the
 * number itself. Both numbers are drawn in palette 12 until their "until" time and in palette 11 from then
 * on; with ARROW_LEFT_OF_GAIN the arrow between them goes left of the gain's digits. */
static ResultCount *result_count_add(TaskNode *owner, u32 gain, u32 total, u32 limit, s32 gainUntil,
                                     s32 totalUntil, s32 start, s32 frames, u32 gainX, u32 gainY, u32 totalX,
                                     u32 totalY, s32 arrowX)
{
    ResultCount *count;

    /* a task that draws both numbers is added to the draw list */
    count = task_list_add(&gWorld->drawTasks, result_count_draw);
    ResultGain *info = (ResultGain *)sprite_node_alloc_empty();
    s32 gainBcd = to_bcd(gain);
    u32 totalBcd = to_bcd(total);

    count->owner = owner;
    count->gain = info;
    count->limit = limit;

    /* the gain and the total, with the times when each one changes palette */
    info->gain = gain;
    info->gainBcd = gainBcd;
    info->total = total;
    info->totalBcd = totalBcd;
    info->until = gainUntil;
    count->until = totalUntil;

    /* the count runs from the start time for the given number of frames */
    info->start = start;
    info->frames = frames;
    info->x = OAM_X(gainX);
    info->y = gainY & 0xFF;
    count->x = OAM_X(totalX);
    count->y = totalY & 0xFF;

    if (arrowX == ARROW_LEFT_OF_GAIN)
    {
        /* the arrow starts 8 pixels left of the gain and moves 8 left per digit */
        arrowX = gainX - 8;
        do
        {
            gainBcd >>= 4;
            arrowX -= 8;
        } while (gainBcd != 0);
    }

    count->arrowX = OAM_X(arrowX);
    gWorld->tally = 0;
    return count;
}

/* Draws a gain, an arrow and the total. Once all of the gain has been added, only the total stays
 * (result_count_draw_total). */
static void result_count_draw(ResultCount *count)
{
    s32 limit;
    TaskNode *owner = count->owner;
    ResultGain *info = count->gain;
    s32 gain = info->gain;

    u32 gainBcd = info->gainBcd;
    u32 total = info->total;
    s32 totalBcd = info->totalBcd;
    s32 gainUntil = info->until & RESULT_UNTIL_MASK;
    s32 totalUntil = count->until & RESULT_UNTIL_MASK;

    /* the number of digits the count can show */
    if (count->limit > 0)
        limit = count->limit;
    else if (count->limit == LIMIT_IS_4_DIGITS)
        limit = LIMIT_4_DIGITS;
    else
        limit = LIMIT_6_DIGITS;

    s32 start = info->start;
    s32 frames = info->frames;
    u32 gainX = info->x;
    u32 gainY = info->y;
    u32 totalX = count->x;
    u32 totalY = count->y;
    u32 arrowX = count->arrowX;

    s32 now = owner->timer;

    /* while the count runs, the gain goes down and the total goes up */
    if (now < start + frames)
    {
        if (start < now)
        {
            /* the part of the gain added so far */
            s32 added = DIV((now - start) * gain, frames);

            gainBcd = to_bcd(gain - added);
            totalBcd = to_bcd(total + added);
            if (totalBcd > limit)
                totalBcd = limit;
            if (gWorld->tally != added)
                gWorld->tally = added;
        }

        if (now < gainUntil)
            draw_big_digits_luigi(gainBcd, gainX, gainY, (info->until >> 12) & 1);
        else
            draw_big_digits_mario(gainBcd, gainX, gainY, (info->until >> 12) & 1);

        if (now < totalUntil)
            draw_digits_luigi(totalBcd, totalX, totalY, (count->until >> 12) & 1);
        else
            draw_digits_mario(totalBcd, totalX, totalY, (count->until >> 12) & 1);

        /* the arrow is lit while the gain runs */
        if (now < gainUntil)
        {
            u16 *oam;
            s32 y = OAM_Y(gainY + 6);

            oam = gSys.oamCur;
            oam[0] = y;
            oam[1] = arrowX;
            oam[2] = OAM_PALETTE(12) | 0xD4;
            gSys.oamCur = oam + 4;
        }
        else
        {
            u16 *oam;
            s32 y = OAM_Y(gainY + 6);

            oam = gSys.oamCur;
            oam[0] = y;
            oam[1] = arrowX;
            oam[2] = OAM_PALETTE(11) | 0xD4;
            gSys.oamCur = oam + 4;
        }
    }
    else
    {
        /* the gain is done: its sprite goes, and the total gets the whole gain */
        sprite_node_release((SpriteNode *)info);
        totalBcd = to_bcd(total + gain);
        if (totalBcd > limit)
            totalBcd = limit;

        count->total = totalBcd;
        count->fn = result_count_draw_total;
        count->fn(count);
    }
}

/* Draws the total of a count that is done. */
static void result_count_draw_total(ResultCount *count)
{
    draw_digits_mario(count->total, count->x, count->y, (count->until >> 12) & 1);
}

/* ==========================================================================
 * Starting the counts of EXP and coins
 * ========================================================================== */

/* Starts the counts of the EXP of each bro who is up and of the coins. */
static void result_counts_start(TaskNode *owner)
{
    s32 n = 0;

    /* both bros are up: each has an EXP count, then the coins */
    if (gWorld->heroes[1] != NULL && gWorld->heroes[0]->body.side == SIDE_HERO &&
        gWorld->heroes[1]->body.side == SIDE_HERO)
    {
        /* Mario's EXP count */
        gWorld->resultCounts[n] =
            result_count_add(owner, gWorld->expGain, bro_exp(gWorld->heroes[0]), LIMIT_IS_6_DIGITS, 0, 90, 90,
                             20, 108, 42, 108, 64, ARROW_LEFT_OF_GAIN);

        n++;

        /* Luigi's EXP count */
        gWorld->resultCounts[n] =
            result_count_add(owner, gWorld->expGain, bro_exp(gWorld->heroes[1]), LIMIT_IS_6_DIGITS, 0, 90, 90,
                             20, 108, 90, 108, 112, ARROW_LEFT_OF_GAIN);
        n++;

        /* the coins count last */
        gWorld->resultCounts[n] = result_count_add(owner, gWorld->coinGain, gParty->coins, LIMIT_IS_4_DIGITS,
                                                   0, 90, 90, 20, 164, 110, 204, 112, ARROW_LEFT_OF_GAIN);
    }
    else
    {
        /* one bro only: his EXP count, the coins below it */
        if (gWorld->heroes[1] == NULL)
        {
            gWorld->resultCounts[n] =
                result_count_add(owner, gWorld->expGain, bro_exp(gWorld->heroes[0]), LIMIT_IS_6_DIGITS, 0, 40,
                                 40, 20, 108, 42, 108, 64, ARROW_LEFT_OF_GAIN);
            n++;
        }
        else if (gWorld->heroes[0]->body.side == SIDE_HERO)
        {
            gWorld->resultCounts[n] =
                result_count_add(owner, gWorld->expGain, bro_exp(gWorld->heroes[0]), LIMIT_IS_6_DIGITS, 0, 90,
                                 90, 20, 108, 42, 108, 64, ARROW_LEFT_OF_GAIN);
            n++;
        }
        else
        {
            gWorld->resultCounts[n] =
                result_count_add(owner, gWorld->expGain, bro_exp(gWorld->heroes[1]), LIMIT_IS_6_DIGITS, 0, 90,
                                 90, 20, 108, 90, 108, 112, ARROW_LEFT_OF_GAIN);
            n++;
        }

        gWorld->resultCounts[n] = result_count_add(owner, gWorld->coinGain, gParty->coins, LIMIT_IS_4_DIGITS,
                                                   0, 60, 60, 20, 164, 110, 204, 112, ARROW_LEFT_OF_GAIN);
    }

    owner->timer = 0;
    owner->fn = result_count_up;
}

/* The bro shows the victory pose of his last attack (World.attackKinds). */
static void result_bro_pose(ActorPart *bro)
{
    if (bro == NULL)
        return;
    if (bro->body.side != SIDE_HERO)
        return;

    u32 action = gWorld->attackKinds & 3;
    if (action == 0)
    {
        action = (gWorld->attackKinds >> 2) & 3;
        if (action == 0)
            action = ATTACK_KIND_JUMP;
    }

    bro_pose(bro, action);
    bro->body.sprite->endMode = ANIM_HOLD_LAST;
}

/* The numbers count up for up to 90 frames; each label lights up and the bros show their poses when they
 * are done. A skips to the end. Another A adds the coins and the EXP to the party data and goes on with the
 * level ups. */
static void result_count_up(TaskNode *owner)
{
    u16 *banner_tiles;

    /* with two bros, the labels light up when the count is done, at frame 90 */
    if (gWorld->heroes[1] != NULL)
    {
        if (gWorld->heroes[0]->body.side == SIDE_HERO && owner->timer == 90)
        {
            /* the count's sound, and Mario shows his pose */
            play_sound(SE_COUNT, -1);
            result_bro_pose(gWorld->heroes[0]);
            gWorld->tileWindow->copy_rect(1, 7, 5, 7, 6, RESULT_LABELS, LABEL_LIT);
        }

        if (gWorld->heroes[1]->body.side == SIDE_HERO && owner->timer == 90)
        {
            result_bro_pose(gWorld->heroes[1]);
            gWorld->tileWindow->copy_rect(1, 7, 11, 7, 6, RESULT_LABELS + 6 * 32, LABEL_LIT);
        }

        /* the total's label lights up */
        if (owner->timer == 90)
            gWorld->tileWindow->copy_rect(1, 21, 13, 7, 4, RESULT_LABELS + 8 * 32 + 14, LABEL_LIT);
    }
    else
    {
        /* with one bro, the banner comes at frame 40 and the total at frame 60 */
        if (owner->timer == 40)
        {
            play_sound(SE_COUNT, -1);
            result_bro_pose(gWorld->heroes[0]);

            if (gWorld->heroes[0]->id == PART_ID_MARIO)
                banner_tiles = RESULT_LABELS;
            else
                banner_tiles = RESULT_LABELS + 6 * 32;

            gWorld->tileWindow->copy_rect(1, 7, 5, 7, 6, banner_tiles, TILEMAP_PALETTE(8));
        }

        if (owner->timer == 60)
            gWorld->tileWindow->copy_rect(1, 21, 13, 7, 4, RESULT_LABELS + 8 * 32 + 14, LABEL_LIT);
    }

    /* the count runs up to frame 109, unless A skips it */
    if (owner->timer <= 109)
    {
        /* A skips the count: everything lights up at once */
        if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
        {
            if (gWorld->heroes[1] != NULL)
            {
                if (gWorld->heroes[0]->body.side == SIDE_HERO && owner->timer <= 89)
                {
                    result_bro_pose(gWorld->heroes[0]);
                    gWorld->tileWindow->copy_rect(1, 7, 5, 7, 6, RESULT_LABELS, LABEL_LIT);
                }

                if (gWorld->heroes[1]->body.side == SIDE_HERO && owner->timer <= 89)
                {
                    result_bro_pose(gWorld->heroes[1]);
                    gWorld->tileWindow->copy_rect(1, 7, 11, 7, 6, RESULT_LABELS + 6 * 32, LABEL_LIT);
                }

                if (owner->timer <= 89)
                    gWorld->tileWindow->copy_rect(1, 21, 13, 7, 4, RESULT_LABELS + 8 * 32 + 14, LABEL_LIT);
            }
            else
            {
                if (owner->timer < 40)
                {
                    result_bro_pose(gWorld->heroes[0]);

                    if (gWorld->heroes[0]->id == PART_ID_MARIO)
                        banner_tiles = RESULT_LABELS;
                    else
                        banner_tiles = RESULT_LABELS + 6 * 32;

                    gWorld->tileWindow->copy_rect(1, 7, 5, 7, 6, banner_tiles, TILEMAP_PALETTE(8));
                }

                if (owner->timer <= 59)
                    gWorld->tileWindow->copy_rect(1, 21, 13, 7, 4, RESULT_LABELS + 8 * 32 + 14, LABEL_LIT);
            }

            owner->timer = 110;
        }
        else
        {
            owner->timer++;
        }
    }
    else
    {
        /* the count is over: its sound stops */
        sound_stop_song(SE_COUNT);

        /* the next A press takes the coins and the EXP into the party */
        if (!(gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON))
            return;

        /* the coins go to the party, up to the maximum */
        gParty->coins += gWorld->coinGain;
        if (gParty->coins > MAX_COINS)
            gParty->coins = MAX_COINS;

        /* the EXP goes to each bro who is up, up to the maximum */
        for (s32 i = 0; i < 2; i++)
        {
            ActorPart *bro = gWorld->heroes[i];

            if (bro != NULL && bro->body.side == SIDE_HERO)
            {
                BroStats *m = &gParty->bros[~bro->id];

                m->exp += gWorld->expGain;
                if (m->exp > MAX_EXP)
                    m->exp = MAX_EXP;
            }
        }

        /* the level ups are checked, bro by bro */
        owner->timer = 0;
        owner->fn = level_up_find_bro;
    }
}

/* ==========================================================================
 * Level up: the bro, the screen and the gains
 * ========================================================================== */

/* Clears the screen and starts the level up of the first bro whose EXP are enough for the next level. When
 * there is none, the battle ends. */
static void level_up_find_bro(TaskNode *owner)
{
    for (s32 i = 0; i < 2; i++)
    {
        ActorPart *bro = gWorld->heroes[i];

        if (bro == NULL)
            continue;

        s32 index = ~bro->id;
        BroStats *stats = &gParty->bros[index];
        s32 level = stats->level;
        if (level >= MAX_LEVEL)
            continue;

        /* the EXP of the last level; with less, no level up yet */
        const LevelExp *prevRec = &gLevelExpTable[index][level] - 1;
        if (stats->exp < prevRec->exp)
            continue;

        /* the screen is cleared for the level up */
        gWorld->tileWindow->clear_rect(0, 0, 0, 30, 20);
        gWorld->tileWindow->clear_rect(1, 0, 0, 30, 20);

        /* the signs of the result screen go */
        if (gWorld->nameSign != NULL)
        {
            hidden_sprite_release(gWorld->nameSign);
            gWorld->nameSign = NULL;
        }

        if (gWorld->levelUpSign != NULL)
        {
            hidden_sprite_release(gWorld->levelUpSign);
            gWorld->levelUpSign = NULL;
        }

        if (gWorld->levelNumber != NULL)
        {
            gWorld->levelNumber->fn = NULL;
            gWorld->levelNumber = NULL;
        }

        /* Lakitu and the ring go away */
        if (gWorld->lakitu != NULL)
        {
            actor_release(gWorld->lakitu);
            gWorld->lakitu = NULL;
        }

        if (gWorld->ringObj != NULL)
        {
            actor_release(gWorld->ringObj);
            gWorld->ringObj = NULL;
        }

        if (gWorld->levelUpBorder != NULL)
        {
            gWorld->levelUpBorder->fn = NULL;
            gWorld->levelUpBorder = NULL;
        }

        /* the counts of the result screen go */
        for (s32 j = 0; j < 6; j++)
        {
            if (gWorld->resultCounts[j] != NULL)
            {
                gWorld->resultCounts[j]->fn = NULL;
                gWorld->resultCounts[j] = NULL;
            }
        }

        /* the bro sprite is no longer held */
        bro->body.sprite->hold = 0;
        owner->x = index;
        owner->data = bro;
        owner->fn = level_up_load_gfx;
        return;
    }

    /* no bro can level up: the battle's end goes on */
    owner->fn = battle_end_load_bros;
}

/* Loads the graphics of the level up: the sprites, the sign of the language and the tiles of BG0. */
static void level_up_load_gfx(TaskNode *owner)
{
    load_sprite_tiles(SPRITE_LEVEL_UP);
    load_sprite_tile_map(SPRITE_LEVEL_UP);
    u32 sign = level_up_sign();
    load_sprite_tiles(sign);
    load_sprite_tile_map(sign);

    queue_tile_upload(2, ARCHIVE_ENTRY(gBattlePictures, gBattlePictureIds[PICTURE_LEVEL_UP_TILES]),
                      BG_TILES(2, 0), 73 * TILE_SIZE_4BPP, NULL, 0);
    queue_tile_upload(
        2, ARCHIVE_ENTRY(gBattlePictures, gBattlePictureIds[PICTURE_LEVEL_UP_LANG_TILES + gSys.lang]),
        BG_TILES(2, 73), 41 * TILE_SIZE_4BPP, NULL, 0);

    owner->timer = 0;
    owner->step = 3;
    owner->fn = level_up_wait_load;
}

/* When the graphics are there, the screen gets darker and the bro jumps. */
static void level_up_wait_load(TaskNode *owner)
{
    if (!is_unpacking())
    {
        TaskNode *entry = task_list_add(&gWorld->lateTasks, level_up_darken);
        s32 posX = owner->x;

        entry->x = posX;
        entry->data = owner->data;
        owner->fn = level_up_bro_jumps;
    }
}

/* ==========================================================================
 * Level up: the jump and the gains
 * ========================================================================== */

/* The bro who jumps to the middle for his level up */
enum LevelUpWork
{
    LEVEL_UP_ACCEL /* added to the upward speed every frame (jump_velocity) */
};

/* The bro jumps to the middle of the screen. The gains so far (of all his levels) and his stats go to the
 * work buffer. */
static void level_up_bro_jumps(TaskNode *owner)
{
    s16 vx, vy;
    s16 vh;
    ActorPart *bro = owner->data;
    s32 index = owner->x;

    /* the way from his place to the middle of the screen */
    s32 dx = gWorld->battleMap->camera_x() * ONE_PIXEL - (bro->body.pos.x - 120 * ONE_PIXEL);
    s32 dy = gWorld->battleMap->camera_y() * ONE_PIXEL - (bro->body.pos.y - 160 * ONE_PIXEL);
    s32 dh = 56 * ONE_PIXEL - bro->body.pos.z;

    /* the jump takes him to the middle of the screen */
    bro->body.work[LEVEL_UP_ACCEL] =
        jump_velocity(&vx, &vy, &vh, dx, dy, dh, dh + 30 * ONE_PIXEL, 0xA00, 0x100, NULL);
    bro->body.dx = vx;
    bro->body.dy = vy;
    bro->body.dh = vh;
    bro->body.targetX = dx + bro->body.pos.x;
    bro->body.targetY = dy + bro->body.pos.y;
    bro->body.targetZ = dh + bro->body.pos.z;
    bro->body.noShadow = 1;

    bro->body.sprite->prio0 = 0;
    bro->body.sprite->prio1 = 0;
    bro->body.sprite->prio2 = 0;
    bro->body.sprite->prio3 = 0;

    /* he spins in his win pose while he jumps */
    bro_pose(bro, WIN_SPIN);
    owner->fn = level_up_bro_lands;

    /* the gains of all levels up to the new one */
    BroStats *stats = &gParty->bros[index];
    s32 levelCount = stats->level + 1;
    s32 hpGain = 0;
    s32 powGain = 0;
    s32 defGain = 0;

    s32 speedGain = 0;
    s32 stacheGain = 0;
    s32 bpGain = 0;

    /* each stat gains the sum of its increases */
    for (s32 i = 0; i < levelCount; i++)
    {
        hpGain += gLevelExpTable[index][i].inc[LEVEL_HP];
        bpGain += gLevelExpTable[index][i].inc[LEVEL_BP];
        powGain += gLevelExpTable[index][i].inc[LEVEL_POW];
        defGain += gLevelExpTable[index][i].inc[LEVEL_DEF];
        speedGain += gLevelExpTable[index][i].inc[LEVEL_SPEED];
        stacheGain += gLevelExpTable[index][i].inc[LEVEL_STACHE];
    }

    /* the gains go to the work buffer for the level-up screen */
    gWorkBuf->gains.stat.hp = hpGain;
    gWorkBuf->gains.stat.bp = bpGain;
    gWorkBuf->gains.stat.pow = powGain;
    gWorkBuf->gains.stat.def = defGain;
    gWorkBuf->gains.stat.speed = speedGain;
    gWorkBuf->gains.stat.stache = stacheGain;

    /* the stats before the level up, for the screen */
    gWorkBuf->before.stats.stat.hp = stats->maxHpBase;
    gWorkBuf->before.stats.stat.bp = stats->maxBpBase;
    gWorkBuf->before.stats.stat.pow = stats->powBase;
    gWorkBuf->before.stats.stat.def = stats->defBase;
    gWorkBuf->before.stats.stat.speed = stats->speedBase;
    gWorkBuf->before.stats.stat.stache = stats->stacheBase;
    owner->step = index;
}

/* Draws the number of the level. */
static void level_number_draw(TaskNode *owner)
{
    draw_digits_mario(owner->index, owner->x + 8, owner->y - 8, 0);
}

/* Draws the level. While the timer runs, the new number is also shown at four times its size (two affine
 * sprites) in the middle; then it shrinks into place. */
static void level_number_draw_big(TaskNode *obj)
{
    if (obj->timer == 0)
    {
        level_number_draw(obj);
    }
    else if (--obj->timer != 0)
    {
        s32 affineIndex = gWorld->affineNext--;
        OamAffineParams *affine = &gSys.affine[gSys.oamBank][affineIndex];

        /* 4x zoom */
        affine->pa = 64;
        affine->pb = 0;
        affine->pc = 0;
        affine->pd = 64;

        /* two affine, double-size 32x32 objects sharing the affine slot */
        u16 *oam = gSys.oamCur;
        oam[4] = (68 - 32) | OAM_AFFINE_DOUBLE;
        oam[0] = (68 - 32) | OAM_AFFINE_DOUBLE;

        if (obj->index <= 8)
        {
            oam[5] = OAM_MATRIX(affineIndex) | (OAM_SIZE(2) | (104 - 32));
            oam[1] = OAM_MATRIX(affineIndex) | (OAM_SIZE(2) | (104 - 32));
        }
        else
        {
            oam[5] = OAM_MATRIX(affineIndex) | (OAM_SIZE(2) | (120 - 32));
            oam[1] = OAM_MATRIX(affineIndex) | (OAM_SIZE(2) | (120 - 32));
        }

        oam[2] = OAM_PALETTE(11) | 0x390;
        oam[6] = OAM_PALETTE(11) | 0x3A0;
        gSys.oamCur = oam + 8;
        level_number_draw(obj);
    }
    else
    {
        obj->timer = 192;
        obj->fn = level_number_shrink;
        obj->fn(obj);
    }
}

/* ==========================================================================
 * Level up: the number that shrinks into its place
 * ========================================================================== */

/* The big number shrinks and moves to its place, where it replaces the old one. */
static void level_number_shrink(TaskNode *obj)
{
    obj->timer -= 19;

    if (obj->timer <= 0)
    {
        /* the number is the new one from now on */
        obj->index = obj->number;
        if (obj->index == 16)
            obj->x += 4;

        obj->timer = 0;
        obj->fn = level_number_draw;
        obj->fn(obj);
    }
    else
    {
        /* the number is scaled down each frame, using an affine slot */
        s32 affineIndex = gWorld->affineNext--;
        OamAffineParams *affine = &gSys.affine[gSys.oamBank][affineIndex];

        affine->pa = 0x100 - obj->timer;
        affine->pb = 0;
        affine->pc = 0;
        affine->pd = 0x100 - obj->timer;
        s32 x = obj->x;

        /* the number moves to its place: x 104 or 120, depending on the number */
        if (obj->index <= 8)
        {
            x += DIV((104 - x) * obj->timer * ONE_PIXEL, (256 - obj->timer) * 3 * ONE_PIXEL);
        }
        else
        {
            x += DIV((120 - x) * obj->timer * ONE_PIXEL, (256 - obj->timer) * 3 * ONE_PIXEL);
            if (obj->index == 9)
                x += 4;
        }

        /* the number moves to its place as it shrinks */
        s32 y = obj->y + DIV(((68 - obj->y) * obj->timer) << 8, ((256 - obj->timer) * 3) << 8);

        /* two affine, double-size 32x32 objects sharing the affine slot */
        u16 *oam = gSys.oamCur;
        oam[0] = oam[4] = OAM_Y(y - 32) | OAM_AFFINE_DOUBLE;
        oam[1] = oam[5] = OAM_X(x - 32) | OAM_MATRIX(affineIndex) | OAM_SIZE(2);
        oam[2] = OAM_PALETTE(11) | 0x390;
        oam[6] = OAM_PALETTE(11) | 0x3A0;
        gSys.oamCur = oam + 8;
        level_number_draw(obj);
    }
}

/* The bro lands in the middle. The signs with his name and "level up" and the number of his level appear. */
static void level_up_bro_lands(TaskNode *owner)
{
    ActorPart *bro = owner->data;

    /* his speed changes, then he moves by it */
    bro->body.dh += bro->body.work[LEVEL_UP_ACCEL];
    bro->body.pos.x += bro->body.dx;
    bro->body.pos.y += bro->body.dy;
    bro->body.pos.z += bro->body.dh;

    if (bro->body.dh <= 0 && bro->body.targetZ >= bro->body.pos.z)
    {
        bro->body.pos.x = bro->body.targetX;
        bro->body.pos.y = bro->body.targetY;
        bro->body.pos.z = bro->body.targetZ;
        bro_pose(bro, WIN_LAND);
        bro->body.sprite->endMode = ANIM_HOLD_LAST;

        /* the sign with the bro's name, for Mario or for Luigi */
        Sprite *sign = sprite_create(SPRITE_LEVEL_UP, bro->id != PART_ID_MARIO, 0, 1);
        gWorld->nameSign = sign;
        sprite_show(sign);
        sign->x = 120;
        sign->y = 28;

        sign = sprite_create(level_up_sign(), 0, 0, 1);
        gWorld->levelUpSign = sign;
        sprite_show(sign);
        sign->x = 120;
        sign->y = 64;
        sign->hold = 1;

        /* the number of the new level is shown */
        gWorld->levelNumber = level_number_add(bro->level);
        owner->fn = level_up_raise_level;
    }
}

/* ==========================================================================
 * Level up: the new level and its stats
 * ========================================================================== */

/* After the pause the bro gets the next level and its gains (up to STAT_MAX), as long as it is not the last
 * one and his EXP are enough. Then tasks animate the "level up" sign and change the number. */
static void level_up_raise_level(TaskNode *owner)
{
    /* first the pause runs out */
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        s32 index = owner->x;
        BroStats *hero = &gParty->bros[index];
        u8 level = hero->level;
        const LevelExp *levelRec = &gLevelExpTable[index][level];
        const LevelExp *prevRec = levelRec - 1;
        s32 newLevel = level;

        /* the stats before the level up; they are raised if there is a new level */
        s32 hp = gWorkBuf->before.stats.stat.hp;
        s32 bp = gWorkBuf->before.stats.stat.bp;
        s32 pow = gWorkBuf->before.stats.stat.pow;
        s32 def = gWorkBuf->before.stats.stat.def;
        s32 speed = gWorkBuf->before.stats.stat.speed;
        s32 stache = gWorkBuf->before.stats.stat.stache;

        /* a new level when the bro has the EXP for it */
        u32 threshold = prevRec->exp;
        if (threshold <= hero->exp && (newLevel == 1 || (levelRec - 2)->exp <= threshold))
        {
            /* the gains of the new level are added to the stats */
            prevRec = levelRec;
            newLevel++;
            hp += prevRec->inc[LEVEL_HP];
            bp += prevRec->inc[LEVEL_BP];
            pow += prevRec->inc[LEVEL_POW];
            def += prevRec->inc[LEVEL_DEF];
            speed += prevRec->inc[LEVEL_SPEED];
            stache += prevRec->inc[LEVEL_STACHE];

            /* no stat goes above its maximum */
            if (hp > STAT_MAX)
                hp = STAT_MAX;
            if (bp > STAT_MAX)
                bp = STAT_MAX;

            if (pow > STAT_MAX)
                pow = STAT_MAX;
            if (def > STAT_MAX)
                def = STAT_MAX;

            if (speed > STAT_MAX)
                speed = STAT_MAX;
            if (stache > STAT_MAX)
                stache = STAT_MAX;
        }

        /* the new level is saved, and the new stats go to the screen */
        hero->level = newLevel;
        gWorkBuf->after.stat.hp = hp;
        gWorkBuf->after.stat.bp = bp;
        gWorkBuf->after.stat.pow = pow;
        gWorkBuf->after.stat.def = def;
        gWorkBuf->after.stat.speed = speed;
        gWorkBuf->after.stat.stache = stache;

        /* the sign animates and the number changes, as tasks of their own */
        TaskNode *task = late_task_add(level_up_banner_anim, gWorld->levelUpSign);
        task->timer = 70;

        /* the level-up sound of Luigi or of Mario */
        if (index != 0)
            play_sound(SE_LUIGI_LEVEL_UP, -1);
        else
            play_sound(SE_MARIO_LEVEL_UP, -1);

        /* the new number comes 30 frames later */
        task = late_task_add(level_up_new_number, NULL);
        task->x = owner->x;
        task->data = owner->data;
        task->timer = 30;

        /* a long pause, then everything slides to the left */
        owner->timer = 150;
        owner->fn = level_up_slide_start;
    }
}

/* After a pause everything starts to move to the left, 3 pixels a frame. */
static void level_up_slide_start(TaskNode *owner)
{
    if (owner->timer > 0)
    {
        owner->timer--;
    }
    else
    {
        owner->timer = 64;
        ActorPart *bro = owner->data;
        bro->body.pos.x -= 3 * ONE_PIXEL;

        gWorld->nameSign->x -= 3;
        gWorld->levelNumber->x -= 3;
        gWorld->levelUpSign->x -= 3;
        owner->timer -= 3;
        owner->fn = level_up_slide_left;
    }
}

/* ==========================================================================
 * Level up: the slide and the stat rows
 * ========================================================================== */

/* Moves the bro, the signs, the number and BG3 to the left. Once they are there, the six stats appear at the
 * right, which count up one after the other. */
static void level_up_slide_left(TaskNode *owner)
{
    ActorPart *bro = owner->data;

    /* everything moves 3 pixels to the left each frame */
    bro->body.pos.x -= 3 * ONE_PIXEL;
    gWorld->nameSign->x -= 3;
    gWorld->levelNumber->x -= 3;
    gWorld->levelUpSign->x -= 3;
    REG_BUF_BG3HOFS += 3;
    owner->timer -= 3;

    /* when the slide would go past 24, the last step is shortened */
    s32 overshoot = owner->timer - 24;
    if (overshoot > 0)
        return;

    if (overshoot != 0)
    {
        bro->body.pos.x -= overshoot * ONE_PIXEL;
        gWorld->nameSign->x -= overshoot;
        gWorld->levelNumber->x -= overshoot;
        gWorld->levelUpSign->x -= overshoot;
        REG_BUF_BG3HOFS += overshoot;
        owner->timer -= overshoot;
    }

    /* everything is in place */
    owner->timer = 0;
    REG_BUF_BG3HOFS = 0;

    /* the bro's picture is drawn at the left */
    gWorld->tileWindow->clear_rect(1, 8, 4, 14, 13);

    if (bro->id == PART_ID_MARIO)
    {
        gWorld->tileWindow->copy_rect(1, 3, 4, 14, 13,
                                      (u16 *)ARCHIVE_ENTRY(gBattlePictures, gBattlePictureIds[PICTURE_MARIO]),
                                      TILEMAP_PALETTE(8));
    }
    else
    {
        gWorld->tileWindow->copy_rect(1, 3, 4, 14, 13,
                                      (u16 *)ARCHIVE_ENTRY(gBattlePictures, gBattlePictureIds[PICTURE_LUIGI]),
                                      TILEMAP_PALETTE(8));
    }

    s32 width = 168;
    s32 i = 0;
    s32 gain_x = 42;
    s32 stat_x = 40;
    s32 row_y = 93;
    s32 row_y2 = 32;

    /* six stat rows, each with a count of its gain */
    for (; i < 6; i++)
    {
        gWorld->resultCounts[i] = result_count_add(
            owner, gWorkBuf->after.list[i] - gWorkBuf->before.stats.list[i], gWorkBuf->before.stats.list[i],
            LIMIT_3_DIGITS, row_y2, row_y, row_y, 12, 192, stat_x, width, gain_x, width);

        gain_x += 16;
        stat_x += 16;
        row_y += 12;
        row_y2 += 12;
    }

    owner->timer = 0;
    owner->fn = level_up_show_stats;
}

/* Draws the bars behind the stats, still dark, and the border. */
static void level_up_show_stats(TaskNode *owner)
{
    REG_BUF_BG3HOFS = 0;
    gWorld->tileWindow->copy_rect(0, 12, 5, 6, 12,
                                  (u16 *)ARCHIVE_ENTRY(gBattlePictures, gBattlePictureIds[PICTURE_STAT_BARS]),
                                  TILEMAP_PALETTE(9) | 512);
    gWorld->levelUpBorder = task_list_add(&gWorld->lateTasks, level_up_border_start);

    owner->fn = level_up_count_stats;
    play_sound(SE_STATS_COUNT, -1);
}

/* Draws the rope the bonus cursor hangs on: seven links between the top and the cursor. */
static void bonus_cursor_draw_rope(TaskNode *owner)
{
    if (gWorld->cursor == NULL)
    {
        owner->fn = NULL;
        return;
    }

    Sprite *sprite = owner->obj;
    s32 x = OAM_X(sprite->x - 4);
    s32 rowLen = sprite->y - owner->y - 18;
    if (sprite->anim == LEVEL_UP_CURSOR_TURNS)
        rowLen = sprite->y - owner->y - 14;

    u16 *oam = gSys.oamCur;

    for (s32 i = 0; i < 7; i++)
    {
        s32 y = owner->y + DIV(i * rowLen, 6);

        oam[0] = OAM_Y(y) | OAM_TALL;
        oam[1] = x;
        oam[2] = OAM_PALETTE(11) | 0xA5;
        oam += 4;
    }

    gSys.oamCur = oam;
}

/* ==========================================================================
 * Level up: the stats count up
 * ========================================================================== */

/* The stats count up; the bar of each lights up when its number starts. A skips to the end of the count,
 * another A ends it. Then the bros's stats are stored and the cursor for the bonus comes in. */
static void level_up_count_stats(TaskNode *owner)
{
    /* the bar of each stat lights up when its count starts */
    for (s32 i = 0; i < 6; i++)
    {
        if (gWorld->resultCounts[i]->gain->until == owner->timer + 1)
            gWorld->tileWindow->copy_rect(
                0, 12, 5 + i * 2, 6, 2,
                (u16 *)ARCHIVE_ENTRY(gBattlePictures, gBattlePictureIds[PICTURE_STAT_BARS]) + i * 64,
                TILEMAP_PALETTE(8) | 512);
    }

    if (owner->timer <= 91)
    {
        owner->timer++;

        if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
        {
            /* A ends the count: all bars light up */
            owner->timer = 92;
            gWorld->tileWindow->copy_rect(
                0, 12, 5, 6, 12, (u16 *)ARCHIVE_ENTRY(gBattlePictures, gBattlePictureIds[PICTURE_STAT_BARS]),
                TILEMAP_PALETTE(8) | 512);
        }
    }
    else if (owner->timer == 92)
    {
        /* the count's sound stops */
        sound_stop_song(SE_STATS_COUNT);

        if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
        {
            /* A goes on to the bonus */
            play_sound(SE_COUNT, -1);
            owner->timer++;
        }
    }
    else if (owner->timer <= 164)
    {
        /* the wait: A ends it at once */
        owner->timer++;
        if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            owner->timer = 165;
    }
    else
    {
        s32 index = owner->x;
        BroStats *hero = &gParty->bros[index];

        /* the new stats are stored for the bro */
        hero->maxHpBase = gWorkBuf->after.stat.hp;
        hero->maxBpBase = gWorkBuf->after.stat.bp;
        hero->powBase = gWorkBuf->after.stat.pow;
        hero->defBase = gWorkBuf->after.stat.def;
        hero->speedBase = gWorkBuf->after.stat.speed;
        hero->stacheBase = gWorkBuf->after.stat.stache;

        /* Lakitu comes in with the cursor for the bonus */
        Actor *lakitu = actor_spawn(NULL, SPRITE_LEVEL_UP_LAKITU, gWorld->battleMap->camera_x() + 260,
                                    gWorld->battleMap->camera_y() + 160, 132, 1, 1);
        gWorld->lakitu = lakitu;

        lakitu->sprite->prio0 = 0;
        lakitu->sprite->prio1 = 0;
        lakitu->sprite->prio2 = 0;
        lakitu->sprite->prio3 = 0;
        lakitu->noContact = 1;
        lakitu->side = SIDE_OUT;

        /* no bro has the turn now */
        gWorld->active = NULL;
        cursor_place(lakitu->baseX / ONE_PIXEL, lakitu->baseY / ONE_PIXEL,
                     112 - gWorld->battleMap->camera_y(), LEVEL_UP_CURSOR_COMES, SPRITE_LEVEL_UP);

        Actor *cursor = gWorld->cursor;
        s16 rowY = 28;
        Sprite *sprite = cursor->sprite;

        /* the rope from the top to the cursor is drawn by a task */
        TaskNode *task = task_list_add(&gWorld->drawTasks, bonus_cursor_draw_rope);
        task->y = rowY;
        task->obj = sprite;

        lakitu->side = SIDE_OUT;
        ActorPart *bro = owner->data;
        sound_stop_song(SE_COUNT);

        /* the bro waits in his pose */
        bro_pose(bro, WIN_WAIT);

        owner->fn = bonus_cursor_slide_in;
        play_sound(SE_BONUS_CURSOR, -1);
    }
}

/* Lakitu brings the cursor for the bonus on his rope. They come in from the right, a pixel a frame, up to x
 * 208. */
static void bonus_cursor_slide_in(TaskNode *owner)
{
    Actor *lakitu = gWorld->lakitu;
    Actor *cursor = gWorld->cursor;

    cursor->pos.x = lakitu->pos.x -= ONE_PIXEL;
    s32 screenX = lakitu->pos.x / ONE_PIXEL;
    s32 screenY = 0;
    s32 screenZ = 0;
    gWorld->battleMap->world_to_screen(&screenX, &screenY, &screenZ, 0);

    if (screenX <= 208)
    {
        cursor->pos.x = lakitu->pos.x = gWorld->battleMap->camera_x() * ONE_PIXEL + 208 * ONE_PIXEL;
        sprite_set_action(cursor, LEVEL_UP_CURSOR_TURNS, SAME_SPRITE, 0);
        gWorld->commandCursor = 0;
        owner->fn = bonus_cursor_ready;
    }
}

/* Once the cursor has turned, it points at the row. */
static void bonus_cursor_ready(TaskNode *owner)
{
    Actor *cursor = gWorld->cursor;

    if (cursor->sprite->animDone)
    {
        sprite_set_action(cursor, LEVEL_UP_CURSOR_POINTS, SAME_SPRITE, 0);
        cursor->sprite->animSpeed = 16;
        owner->fn = bonus_choose_stat;
    }
}

/* ==========================================================================
 * The bonus for the level up: the stat and the roulette
 * ========================================================================== */

/* Choosing the stat that gets the bonus: Up and Down move the cursor, which wraps around, A grabs the row. */
static void bonus_choose_stat(TaskNode *owner)
{
    Actor *cursor = gWorld->cursor;
    Actor *lakitu = gWorld->lakitu;
    s32 row = gWorld->commandCursor & CURSOR_ENTRY;

    /* up and down move the row */
    if (gSys.keys[KEY_SLOT_GAME].fired & DPAD_UP)
    {
        play_sound(SE_MENU_MOVE, -1);
        row--;
    }

    if (gSys.keys[KEY_SLOT_GAME].fired & DPAD_DOWN)
    {
        play_sound(SE_MENU_MOVE, -1);
        row++;
    }

    /* above the first row, the cursor jumps to the last one */
    if (row < 0)
    {
        row = 5;
        cursor_set_position(cursor->baseX / ONE_PIXEL, cursor->baseY / ONE_PIXEL,
                            32 - gWorld->battleMap->camera_y());
    }

    /* below the last row, the cursor jumps to the first one */
    if (row > 5)
    {
        row = 0;
        cursor_set_position(cursor->baseX / ONE_PIXEL, cursor->baseY / ONE_PIXEL,
                            112 - gWorld->battleMap->camera_y());
    }

    if (row != gWorld->commandCursor)
    {
        /* the cursor slides to the new row, 16 pixels per row from y 48 */
        gWorld->commandCursor = row;
        s32 cameraY = gWorld->battleMap->camera_y();
        s32 rowY = row << 4;
        rowY += 48;
        s32 z = 160 - (cameraY + rowY);
        s32 x = cursor->baseX / ONE_PIXEL;
        s32 y = cursor->baseY / ONE_PIXEL;
        cursor_place(x, y, z, LEVEL_UP_CURSOR_POINTS, SPRITE_BATTLE_ICONS);
    }

    /* Lakitu pulls his rope up or lets it down with the D-pad */
    if (gSys.keys[KEY_SLOT_GAME].pressed & DPAD_UP)
        sprite_set_action(lakitu, LAKITU_PULL_UP, SAME_SPRITE, 0);
    else if (gSys.keys[KEY_SLOT_GAME].pressed & DPAD_DOWN)
        sprite_set_action(lakitu, LAKITU_LET_DOWN, SAME_SPRITE, 0);
    else if (gSys.keys[KEY_SLOT_GAME].released & (DPAD_UP | DPAD_DOWN))
        sprite_set_action(lakitu, LAKITU_WAIT, SAME_SPRITE, 0);

    /* A grabs the row: Lakitu waits and the cursor grabs it */
    if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
    {
        if (lakitu->sprite->anim != LAKITU_WAIT)
            sprite_set_action(lakitu, LAKITU_WAIT, SAME_SPRITE, 0);

        sprite_set_action(cursor, LEVEL_UP_CURSOR_GRABS, SAME_SPRITE, 0);
        play_sound(SE_MENU_CONFIRM, -1);
        owner->fn = bonus_roulette_start;
    }
}

/* Rolls the ten numbers (1-5) of the bonus roulette from two random rows of a table. The table is
 * chosen by how far the stat is behind (or ahead of) what the bro should have at his level, so a neglected
 * stat gets more, and the numbers grow with the level. */
static void bonus_digits_roll(u8 *digits, s32 level, u16 *statList, u16 *gains, u32 stat, s32 hero)
{
    s32 value = statList[stat];
    s32 gain = gains[stat];
    s32 adjusted = 0;
    s32 table[4][20] = { { 1, 5, 3, 4, 2, 2, 4, 3, 2, 8, 4, 5, 8, 2, 4, 2, 8, 4, 3, 8 },
                         { 4, 1, 2, 5, 6, 2, 2, 5, 1, 6, 4, 2, 6, 2, 8, 3, 8, 2, 6, 1 },
                         { 1, 4, 1, 3, 1, 1, 4, 2, 4, 2, 4, 2, 3, 5, 1, 3, 2, 6, 1, 8 },
                         { 1, 4, 1, 2, 1, 1, 4, 1, 3, 2, 2, 1, 4, 1, 4, 2, 4, 1, 2, 4 } };
    s32 stats[3];
    s32 scale;
    double fGain;
    double fScale;
    s32 classScale;
    s32 acc;
    s32 j;
    s32 quotient;
    s32 pick;
    s32 prev;
    s32 i;
    s32 limit;
    s32 *st;

    /* the factors of the stat: Mario's and Luigi's differ */
    if (hero == 0)
    {
        switch (stat)
        {
        case BONUS_HP:
            classScale = FACTOR_1_3;
            scale = FACTOR_1_2;
            break;

        case BONUS_BP:
            classScale = scale = FACTOR_1_2;
            break;

        case BONUS_POW:
            classScale = scale = FACTOR_1_2;
            break;

        case BONUS_DEF:
            classScale = scale = FACTOR_1_2;
            break;

        case BONUS_SPEED:
            classScale = scale = FACTOR_1_2;
            break;

        case BONUS_STACHE:
            classScale = scale = FACTOR_1_3;
            break;
        }
    }
    else
    {
        switch (stat)
        {
        case BONUS_HP:
            classScale = FACTOR_1_1;
            scale = FACTOR_1_2;
            break;

        case BONUS_BP:
            classScale = scale = FACTOR_1_2;
            break;

        case BONUS_POW:
            classScale = scale = FACTOR_1_2;
            break;

        case BONUS_DEF:
            classScale = scale = FACTOR_1_1;
            break;

        case BONUS_SPEED:
            classScale = scale = FACTOR_1_2;
            break;

        case BONUS_STACHE:
            classScale = scale = FACTOR_1_3;
            break;
        }
    }

    /* three thresholds for the stat, from its gain and its level */
    st = stats;
    fGain = gain;
    acc = fGain * 0.75 * 256.0;
    fScale = classScale * (level + gain);
    st[0] = acc + (s32)(fScale * 0.25);
    st[1] = (s32)(fGain * 0.5 * 256.0) + (s32)(fScale * 0.5);
    st[2] = (s32)(fGain * 0.25 * 256.0) + (s32)(fScale * 0.75);

    /* the stat's value picks a row of the table: a stat that lags behind gets the bigger numbers */
    for (j = 0; j < 3; j++)
    {
        if ((value << 8) < stats[j])
            break;
    }

    /* the scale grows with the level */
    quotient = (level << 8) / 5;
    if (quotient < 256)
        quotient = 0x100;
    scale = (scale * quotient) / 256;

    /* the further ahead the stat is, the smaller the scale */
    if (j == 1)
        scale = (((scale - 0x100) * 2) / 3) + 0x100;
    if (j == 2)
        scale = ((scale - 0x100) / 3) + 0x100;
    if (j == 3)
        scale = 0x100;

    /* the first five numbers come from one random group of the row */
    pick = rand_below(4, mt19937_next()) * 5;

    for (i = 0; i < 5; i++)
    {
        /* a number is the table value times the scale, at least 1 */
        digits[i] = (table[j][pick + i] * scale) / 1024 + 1;

        /* a number is kept within the limit of the level and within 5 */
        if (digits[i] > level / 10 + 3 || digits[i] > 5)
        {
            adjusted++;
            if (digits[i] > level / 10 + 3)
                digits[i] = level / 10 + 3;
            if (digits[i] > 5)
                digits[i] = 5;
        }
    }

    /* the second five numbers come from another group */
    prev = pick;
    pick = rand_below(4, mt19937_next()) * 5;

    /* the same group as the first five is drawn again */
    if (prev == pick)
        pick = rand_below(4, mt19937_next()) * 5;

    /* the second five numbers, with the same limits */
    for (i = 0; i < 5; i++)
    {
        digits[5 + i] = (table[j][pick + i] * scale) / 1024 + 1;

        if (digits[5 + i] > level / 10 + 3 || digits[5 + i] > 5)
        {
            adjusted++;
            if (digits[5 + i] > level / 10 + 3)
                digits[5 + i] = level / 10 + 3;
            if (digits[5 + i] > 5)
                digits[5 + i] = 5;
        }
    }

    /* many numbers were capped: some of the 5s and limits are halved at random */
    if (adjusted > 3)
    {
        adjusted /= 2;
        if (adjusted > 0)
        {
            limit = level / 10 + 3;

            do
            {
                j = 0;
                do
                {
                    j++;

                    i = rand_below(10, mt19937_next());
                    if (digits[i] == 5 || digits[i] == limit)
                    {
                        digits[i] /= 2;
                        j = 100;
                    }
                } while (j < 32);

                adjusted--;
            } while (adjusted > 0);
        }
    }
}

/* Once the cursor has grabbed the row, the roulette with the ten numbers starts. */
static void bonus_roulette_start(TaskNode *owner)
{
    Actor *cursor = gWorld->cursor;

    if (cursor->sprite->animDone)
    {
        s32 index = owner->x;
        BroStats *hero = &gParty->bros[index];

        bonus_digits_roll(gWorkBuf->bonusDigits, hero->level, gWorkBuf->after.list, gWorkBuf->gains.list,
                          gWorld->commandCursor, index);
        sprite_set_action(cursor, LEVEL_UP_CURSOR_WAITS, SAME_SPRITE, 0);

        owner->timer = 0;
        owner->fn = bonus_roulette_run;
        play_sound(SE_BONUS_ROULETTE, -1);
    }
}

/* Draws a frame of the roulette and returns its new timer: the numbers follow each other every framesPerDigit
 * frames and roll in from above. The current one is in owner->index (decimal digits). */
static u32 bonus_roulette_draw(TaskNode *owner, s32 framesPerDigit)
{
    u32 prevBcd;
    u32 frame = owner->timer & ROULETTE_FRAME_MASK;
    s32 digit = owner->timer >> ROULETTE_DIGIT_SHIFT;

    if (frame == 0)
    {
        digit++;
        if (digit == BONUS_DIGIT_COUNT)
            digit = 0;
        owner->index = to_bcd(gWorkBuf->bonusDigits[digit]);
    }

    frame++;
    if (frame == framesPerDigit)
        frame = 0;

    if (digit != 0)
        prevBcd = to_bcd(gWorkBuf->bonusDigits[digit - 1]);
    else
        prevBcd = to_bcd(gWorkBuf->bonusDigits[BONUS_DIGIT_COUNT - 1]);

    u32 rowY = (gWorld->commandCursor * 2 + 5) * 8;

    /* roll progress: 0..63 is a quarter turn of the sine table */
    u32 angle = DIV(frame << 6, framesPerDigit);
    draw_big_number_rolling(owner->index, prevBcd, number_right_edge(owner->index, 184), rowY, angle);
    return frame | digit << ROULETTE_DIGIT_SHIFT;
}

/* The roulette runs, 3 frames per number, until A stops it. B goes back to choosing the stat. */
static void bonus_roulette_run(TaskNode *owner)
{
    owner->timer = bonus_roulette_draw(owner, 3);
    Actor *cursor = gWorld->cursor;

    if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
    {
        owner->y = 1;
        play_sound(SE_MENU_CONFIRM, -1);
        owner->fn = bonus_roulette_slow_down;
    }
    else if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
    {
        sprite_set_action(cursor, LEVEL_UP_CURSOR_GRABS, SAME_SPRITE, 11);
        cursor->sprite->animSpeed = -16;
        play_sound(SE_MENU_BACK, -1);
        owner->fn = bonus_cursor_ready;
        sound_stop_song(SE_BONUS_ROULETTE);
    }
}

/* The roulette gets slower with every number (owner->y) and stops after the eighth. */
static void bonus_roulette_slow_down(TaskNode *owner)
{
    u32 cycle = bonus_roulette_draw(owner, owner->y * 3);

    owner->timer = cycle;

    if ((cycle & 0x7FF) == 0)
    {
        if (owner->y++ > 7)
        {
            owner->timer = 0;
            owner->fn = bonus_roulette_stop;
        }
    }
}

/* The number that has come up stands still for ten frames, then a star bursts beside it. */
static void bonus_roulette_stop(TaskNode *owner)
{
    s32 rowY = (gWorld->commandCursor * 2 + 5) * 8;
    s32 value = owner->index;
    s32 rightEdge = number_right_edge(value, 184);

    draw_big_digits_mario(value, rightEdge, rowY, 0);

    if (++owner->timer > 9)
    {
        Sprite *sprite = sprite_create(SPRITE_LEVEL_UP, LEVEL_UP_BURST, 0, 1);

        sprite_show(sprite);
        sprite->x = 184;
        sprite->y = rowY + 10;
        sprite->depth = 0;

        owner->obj = sprite;
        owner->timer = 0;
        owner->fn = bonus_burst_wait;
        sound_stop_song(SE_BONUS_ROULETTE);
    }
}

/* Shows the number until the star has burst. */
static void bonus_burst_wait(TaskNode *owner)
{
    s32 rowY = gWorld->commandCursor * 16 + 40;
    s32 number = owner->index;
    s32 rightX = number_right_edge(number, 184);

    draw_big_digits_mario(number, rightX, rowY, 0);

    Sprite *sprite = owner->obj;
    if (sprite->animDone)
    {
        hidden_sprite_release(sprite);
        owner->timer = 0;
        owner->fn = bonus_show_points;
    }
}

/* Shows the number for ten more frames, then the cursor leaves. */
static void bonus_show_points(TaskNode *owner)
{
    s32 row_y = gWorld->commandCursor * 16 + 40;
    s32 number = owner->index;
    s32 right_x = number_right_edge(number, 184);

    draw_big_digits_mario(number, right_x, row_y, 0);

    if (++owner->timer > 9)
    {
        task_list_add(&gWorld->lateTasks, bonus_cursor_slide_out);
        owner->timer = 0;
        owner->fn = bonus_add_points;
    }
}

/* ==========================================================================
 * The bonus points go into the stat
 * ========================================================================== */

/* The points of the bonus (decimal digits in owner->index) stand beside the row for ten frames, then they are
 * added to the bro's stat, and the row counts up. */
static void bonus_add_points(TaskNode *owner)
{
    u8 statRow = gWorld->commandCursor;
    s32 rowY = (statRow * 2 + 5) * 8;
    s32 points = owner->index;
    s32 rightEdge = number_right_edge(points, 184);

    draw_big_digits_mario(points, rightEdge, rowY, 0);

    /* after ten frames the points go into the stat */
    if (++owner->timer > 9)
    {
        /* the two decimal digits become one number */
        owner->index = (owner->index & 0xF) + (owner->index >> 4) * 10;
        gWorld->resultCounts[statRow]->fn = NULL;

        /* the old count of the row stops, and a new one counts the stat up */
        ResultCount *entry =
            result_count_add(owner, owner->index, gWorkBuf->after.list[statRow], LIMIT_3_DIGITS, 0, 0, 32, 12,
                             (owner->index <= 9) ? 188 : 192, rowY, 168, statRow * 16 + 42, 168);
        gWorld->resultCounts[statRow] = entry;

        /* the points go to the stat of the bro */
        BroStats *hero = &gParty->bros[owner->x];

        /* the row picks the stat the points go to */
        switch (gWorld->commandCursor)
        {
        case BONUS_HP:
            hero->maxHpBase += owner->index;

            /* never above the maximum */
            if (hero->maxHpBase > STAT_MAX)
                hero->maxHpBase = STAT_MAX;

            break;

        case BONUS_BP:
            hero->maxBpBase += owner->index;
            if (hero->maxBpBase > STAT_MAX)
                hero->maxBpBase = STAT_MAX;

            break;

        case BONUS_POW:
            hero->powBase += owner->index;
            if (hero->powBase > STAT_MAX)
                hero->powBase = STAT_MAX;

            break;

        case BONUS_DEF:
            hero->defBase += owner->index;
            if (hero->defBase > STAT_MAX)
                hero->defBase = STAT_MAX;

            break;

        case BONUS_SPEED:
            hero->speedBase += owner->index;
            if (hero->speedBase > STAT_MAX)
                hero->speedBase = STAT_MAX;

            break;

        case BONUS_STACHE:
            hero->stacheBase += owner->index;
            if (hero->stacheBase > STAT_MAX)
                hero->stacheBase = STAT_MAX;

            break;
        }

        owner->timer = 1;
        owner->fn = bonus_count_up;
    }
}

/* The stat counts up by the bonus; then the bro shows his pose again. */
static void bonus_count_up(TaskNode *owner)
{
    if (owner->timer <= 43)
    {
        if (owner->timer == 32)
            play_sound(SE_COUNT, -1);

        owner->timer++;
    }
    else
    {
        sound_stop_song(SE_COUNT);
        ActorPart *bro = owner->data;
        bro_pose(bro, WIN_POSE_LEVEL);
        bro->body.sprite->endMode = ANIM_HOLD_LAST;
        owner->fn = level_up_wait_pose;
    }
}

/* Waits for the end of the bro's pose. */
static void level_up_wait_pose(TaskNode *owner)
{
    ActorPart *bro = owner->data;

    if (bro->body.sprite->animDone)
        owner->fn = level_up_wait_key;
}

/* A ends the level up: the bro's stats are worked out anew, and the next level up starts, of the same bro at
 * once, of the other one after this one has gone back. Without another one the battle ends. */
static void level_up_wait_key(TaskNode *owner)
{
    if (!(gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON))
        return;

    s32 index = owner->x;
    BroStats *stats = &gParty->bros[index];
    party_update_stats(index);
    ActorPart *bro = owner->data;
    bro->level = stats->level;
    level_up_find_bro(owner);

    if (owner->fn != battle_end_load_bros)
    {
        if (owner->data != bro)
        {
            TaskNode *task = task_list_add(&gWorld->lateTasks, level_up_bro_returns);

            task->data = bro;
            battle_fade_resume(1, -1);
            gWorld->fader->fadeFrames = 32;
            gWorld->fader->fadeLevel = 12;
            owner->fn = level_up_wait_load;
        }
        else
        {
            owner->fn = level_up_bro_jumps;
        }
    }
}

/* Draws the border at the top and the bottom of the screen; level_up_border_anim moves it. */
static void level_up_border_start(TaskNode *owner)
{
    gWorld->tileWindow->copy_rect(1, 0, 0, 30, 2,
                                  (u16 *)ARCHIVE_ENTRY(gBattlePictures, gBattlePictureIds[PICTURE_BORDER]),
                                  TILEMAP_PALETTE(8));
    gWorld->tileWindow->copy_rect(1, 0, 18, 30, 2,
                                  (u16 *)ARCHIVE_ENTRY(gBattlePictures, gBattlePictureIds[PICTURE_BORDER]),
                                  TILEMAP_PALETTE(8));

    owner->x = 0; /* border frame */
    owner->timer = 0;
    owner->fn = level_up_border_anim;
}

/* The border changes between its two frames every 13 frames. */
static void level_up_border_anim(TaskNode *owner)
{
    owner->timer++;

    if (owner->timer > 12)
    {
        owner->timer = 0;
        owner->x ^= 1;
        gWorld->tileWindow->copy_rect(
            1, 0, 0, 30, 2,
            (u16 *)ARCHIVE_ENTRY(gBattlePictures, gBattlePictureIds[PICTURE_BORDER]) + owner->x * 2,
            TILEMAP_PALETTE(8));
        gWorld->tileWindow->copy_rect(
            1, 0, 18, 30, 2,
            (u16 *)ARCHIVE_ENTRY(gBattlePictures, gBattlePictureIds[PICTURE_BORDER]) + owner->x * 2,
            TILEMAP_PALETTE(8));
    }
}

/* The bro goes back to his place, 4 pixels a frame. */
static void level_up_bro_returns(TaskNode *owner)
{
    s16 stepX, stepY;
    s16 stepH;
    ActorPart *obj = owner->data;

    if (set_velocity_3d(&stepX, &stepY, &stepH, obj->homeX - obj->body.pos.x, obj->homeY - obj->body.pos.y,
                        obj->homeZ - obj->body.pos.z, 0x400) > 0x480)
    {
        obj->body.pos.x += stepX;
        obj->body.pos.y += stepY;
        obj->body.pos.z += stepH;
    }
    else
    {
        obj->body.sprite->prio0 = 2;
        obj->body.sprite->prio1 = 2;
        obj->body.sprite->prio2 = 2;
        obj->body.sprite->prio3 = 2;

        obj->body.pos.x = obj->homeX;
        obj->body.pos.y = obj->homeY;
        obj->body.pos.z = obj->homeZ;
        owner->fn = NULL;
    }
}

/* After a pause the digits of the new level are copied to the tiles of the big number, and the stars
 * appear. */
static void level_up_new_number(TaskNode *owner)
{
    if (owner->timer > 0)
    {
        owner->timer--;
    }
    else
    {
        s32 index = owner->x;
        BroStats *hero = &gParty->bros[index];
        u32 digits = to_bcd(hero->level);

        /* the big number gets the digits of the new level; its timer is set to 30 */
        gWorld->levelNumber->number = digits;
        gWorld->levelNumber->timer = 30;
        u8 *vram = (u8 *)OBJ_VRAM;
        gMemFill(0, vram + 912 * TILE_SIZE_4BPP, 32 * TILE_SIZE_4BPP);

        /* the ones digit's tiles are copied into the big number */
        MEM_COPY(vram + ((digits & 0xF) * 2 + 73) * TILE_SIZE_4BPP, vram + 918 * TILE_SIZE_4BPP,
                 TILE_SIZE_4BPP);
        MEM_COPY(vram + ((digits & 0xF) * 2 + 74) * TILE_SIZE_4BPP, vram + 922 * TILE_SIZE_4BPP,
                 TILE_SIZE_4BPP);

        digits >>= 4;
        if (digits != 0)
        {
            /* the tens digit's tiles are copied, if there is one */
            MEM_COPY(vram + ((digits & 0xF) * 2 + 73) * TILE_SIZE_4BPP, vram + 933 * TILE_SIZE_4BPP,
                     TILE_SIZE_4BPP);
            MEM_COPY(vram + ((digits & 0xF) * 2 + 74) * TILE_SIZE_4BPP, vram + 937 * TILE_SIZE_4BPP,
                     TILE_SIZE_4BPP);
        }

        owner->fn = level_up_ring_start;
    }
}

/* ==========================================================================
 * Level up: the big picture and the ring
 * ========================================================================== */

/* Shows the big picture of the bro and lets a ring of twelve stars burst from the middle. */
static void level_up_ring_start(TaskNode *owner)
{
    /* waits until the level number is done */
    if (gWorld->levelNumber->timer > 0)
        return;

    ActorPart *bro = owner->data;
    if (bro->id == PART_ID_MARIO)
    {
        gWorld->tileWindow->copy_rect(1, 8, 4, 14, 13,
                                      (u16 *)ARCHIVE_ENTRY(gBattlePictures, gBattlePictureIds[PICTURE_MARIO]),
                                      TILEMAP_PALETTE(8));
    }
    else
    {
        gWorld->tileWindow->copy_rect(1, 8, 4, 14, 13,
                                      (u16 *)ARCHIVE_ENTRY(gBattlePictures, gBattlePictureIds[PICTURE_LUIGI]),
                                      TILEMAP_PALETTE(8));
    }

    /* the ring starts from the camera position */
    s32 x = gWorld->battleMap->camera_x() + 120;
    s32 y = gWorld->battleMap->camera_y() + 160;
    Actor *orbit = actor_spawn(NULL, SPRITE_LEVEL_UP, x, y, 80, 0, 1);
    sprite_set_action(orbit, LEVEL_UP_STAR, SAME_SPRITE, 0);
    orbit->sprite->prio0 = 0;
    orbit->sprite->prio1 = 0;
    orbit->sprite->prio2 = 0;
    orbit->sprite->prio3 = 0;

    /* the stars are on a circle of radius 48 */
    orbit->work[CIRCLE_RADIUS] = 48;
    orbit->pos.x += gCosineTable[0] / 64 * orbit->work[CIRCLE_RADIUS];
    orbit->pos.z += gSineTable[0] / 64 * orbit->work[CIRCLE_RADIUS];
    orbit->node = draw_node_take();
    orbit->node->sprite = orbit->sprite;
    orbit->node->chain = &orbit->pos;

    /* eleven more stars on the circle, evenly spaced */
    for (s32 i = 1; i < 12; i++)
    {
        u32 angle = DIV(i << 8, 12);
        SpriteNode *node = sprite_node_alloc(
            orbit->baseX + gCosineTable[angle & 0xFF] / 64 * orbit->work[CIRCLE_RADIUS], orbit->baseY,
            orbit->baseZ + gSineTable[angle & 0xFF] / 64 * orbit->work[CIRCLE_RADIUS]);

        node->next = orbit->pos.next;
        orbit->pos.next = node;
    }

    /* the ring is kept; it grows in the next step */
    gWorld->ringObj = orbit;
    owner->fn = level_up_ring_grow;
    play_sound(SE_LEVEL_UP_STARS, -1);
}

/* The ring grows by 6 pixels a frame until it has left the screen. */
static void level_up_ring_grow(TaskNode *owner)
{
    Actor *chain;
    SpriteNode *node;
    s32 i;

    chain = gWorld->ringObj;
    chain->work[CIRCLE_RADIUS] += 6;

    for (node = &chain->pos, i = 0; i < 12; i++)
    {
        u32 angle = DIV(i << 8, 12);
        s32 *scale = &chain->work[CIRCLE_RADIUS];
        s32 centerX = gWorld->battleMap->camera_x() * ONE_PIXEL + SCREEN_WIDTH / 2 * ONE_PIXEL;

        node->x = centerX + gCosineTable[angle & 0xFF] / 64 * *scale;
        node->z = gSineTable[angle & 0xFF] / 64 * *scale + 80 * ONE_PIXEL;
        node = node->next;
    }

    if (chain->work[CIRCLE_RADIUS] >= SCREEN_HEIGHT)
    {
        actor_release(chain);
        gWorld->ringObj = NULL;
        owner->timer = 40;
        owner->fn = NULL;
    }
}

/* ==========================================================================
 * The end of the battle: the bros take their stats
 * ========================================================================== */

/* The battle bros take over the stats from the party data, which the level-up screen may have changed. */
void battle_end_load_bros(TaskNode *owner)
{
    ActorPart *bro = gWorld->heroes[0];

    /* The bro takes over his stats from the party data. */
    BroStats *stats = gParty->bros - bro->id - 1;

    /* the bro is on the field again */
    bro->body.side = SIDE_HERO;
    bro->level = stats->level;
    bro->hp = stats->hp != 0 ? stats->hp : 1;
    bro->maxHp = stats->maxHp;
    bro->speed = stats->speed;
    bro->pow = stats->pow;

    bro->def = stats->def;
    bro->stache = stats->stache;
    bro->bp = stats->bp;
    bro->maxBp = stats->maxBp;
    bro->gearEffect[WORN_BADGE] = stats->gearStat[WORN_BADGE_EFFECT] + 1;
    bro->gearEffect[WORN_PANTS] = stats->gearStat[WORN_PANTS_EFFECT] + 1;
    bro->gearEffect[WORN_ACCESSORY] = stats->gearStat[WORN_ACCESSORY_EFFECT] + 1;

    /* then Luigi, if he is in the battle */
    bro = gWorld->heroes[1];
    if (bro != NULL)
    {
        BroStats *stats = gParty->bros - bro->id - 1;

        bro->body.side = SIDE_HERO;
        bro->level = stats->level;
        bro->hp = stats->hp != 0 ? stats->hp : 1;
        bro->maxHp = stats->maxHp;
        bro->speed = stats->speed;
        bro->pow = stats->pow;

        bro->def = stats->def;
        bro->stache = stats->stache;
        bro->bp = stats->bp;
        bro->maxBp = stats->maxBp;
        bro->gearEffect[WORN_BADGE] = stats->gearStat[WORN_BADGE_EFFECT] + 1;
        bro->gearEffect[WORN_PANTS] = stats->gearStat[WORN_PANTS_EFFECT] + 1;
        bro->gearEffect[WORN_ACCESSORY] = stats->gearStat[WORN_ACCESSORY_EFFECT] + 1;
    }

    /* an event is raised, and the next step waits for it */
    battle_raise_events_and_pause(BATTLE_EVENT_CLOSED);
    owner->timer = 1;
    owner->fn = battle_end_finish;
}

/* Waits until the battle's script is over and the screen dark. A lost battle shows the game over scene first;
 * then HP and BP are written back and the battle ends. */
static void battle_end_finish(TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else if (gWorld->scriptOver && gWorld->fader->fade_state() == PALETTE_FADE_NONE)
    {
        if (gWorld->heroesLeft == 0 && !gWorld->gameOver)
        {
            game_over_start();
            return;
        }

        if (!gWorld->menuOpen)
        {
            /* the music stops */
            music_stop(1);
            s32 index = ~gWorld->heroes[0]->id;
            BroStats *stats = &gParty->bros[index];
            stats->hp = gWorld->slots[index + SLOT_MARIO]->hp;
            stats->bp = gWorld->slots[index + SLOT_MARIO]->bp;

            if (stats->hp == 0)
                stats->hp = 1;

            if (gWorld->heroes[1] != NULL)
            {
                index = ~gWorld->heroes[1]->id;
                stats = &gParty->bros[index];
                stats->hp = gWorld->slots[index + SLOT_MARIO]->hp;
                stats->bp = gWorld->slots[index + SLOT_MARIO]->bp;

                if (stats->hp == 0)
                    stats->hp = 1;
            }

            /* the Game Boy Player link is closed */
            gbplayer_link_close();
            owner->fn = NULL;
        }
    }
}

/* After a pause the "level up" sign, back in its place, plays its animation once. */
static void level_up_banner_anim(TaskNode *owner)
{
    Sprite *sprite = owner->obj;

    if (owner->timer > 0)
    {
        owner->timer--;
    }
    else
    {
        sprite->hold = 0;
        sprite->x = 120;
        sprite->y = 64;
        sprite->endMode = ANIM_HOLD_LAST;
        owner->fn = NULL;
    }
}

/* Once the screen has faded in, darkens everything but the bro who gets the level up. */
static void level_up_darken(TaskNode *owner)
{
    if (gWorld->fader->fade_state() != PALETTE_FADES_IN)
    {
        ActorPart *target = owner->data;

        hp_panels_close();
        ActorPart *cand = other_active_hero(target);
        if (cand != NULL)
            battle_fade_start(PALETTE_FADE_OUT, RGB_BLACK, 32, 0, cand->body.sprite->palMask);

        owner->timer = 12;
        owner->fn = level_up_hold_dark;
    }
}

/* Keeps the screen as dark as it is then. */
static void level_up_hold_dark(TaskNode *owner)
{
    s32 timer = owner->timer;

    if (timer != 0)
    {
        owner->timer--;
    }
    else
    {
        battle_fade_hold();
        owner->fn = NULL;
    }
}

/* Lakitu and the cursor for the bonus leave to the right. */
static void bonus_cursor_slide_out(TaskNode *owner)
{
    Actor *lakitu = gWorld->lakitu;
    Actor *cursor = gWorld->cursor;

    cursor->pos.x = lakitu->pos.x += 3 * ONE_PIXEL;
    s32 screenX = lakitu->pos.x / ONE_PIXEL;
    s32 screenY = 0;
    s32 screenZ = 0;
    gWorld->battleMap->world_to_screen(&screenX, &screenY, &screenZ, 0);

    if (screenX > 259)
    {
        cursor_release();
        actor_release(lakitu);
        gWorld->lakitu = NULL;
        owner->fn = NULL;
    }
}

/* ==========================================================================
 * The hint window: its texts
 * ========================================================================== */

/* Picks which text of the hint window is shown (its row in the table of the second text). */
static void hint_window_set_mode(u8 mode)
{
    gWorld->hintMode = mode;
    gWorld->textChanged = 1;
}

/* Sets the texts the hint window shows in turn: an entry of gHintTexts, in the language. */
void hint_texts_set(u32 entry)
{
    if (gWorld->hintWindow != NULL)
        gWorld->hintTextIndex = 0;

    gWorld->hintTexts[0] = gHintTexts[entry][0] != NULL ? gHintTexts[entry][0][gSys.lang] : NULL;
    gWorld->hintTexts[1] = gHintTexts[entry][1] != NULL ? gHintTexts[entry][1][gSys.lang] : NULL;
    gWorld->hintTexts[2] = gHintTexts[entry][2] != NULL ? gHintTexts[entry][2][gSys.lang] : NULL;
}

/* The next text of the hint window. The second one is a table of the controls, 8 (enum HintMode) for each
 * bro; there is another table for a ring with only one block. */
u8 *hint_text_next(void)
{
    void *text;

    do
    {
        text = gWorld->hintTexts[gWorld->hintTextIndex];

        if (gWorld->hintTextIndex == 2)
            gWorld->hintTextIndex = 0;
        else
            gWorld->hintTextIndex++;
    } while (text == NULL);

    /* the text just taken was the second one */
    if (gWorld->hintTextIndex == 2)
    {
        if (gWorld->commandCount <= 1 && text == gHintControls[gSys.lang])
            text = gHintControlsOneBlock[gSys.lang];

        if (gWorld->active->id == ~1)
            text = ((void **)text)[gWorld->hintMode + 8];
        else
            text = ((void **)text)[gWorld->hintMode];
    }

    return text;
}

/* 1 when nothing is going on in the battle, so its next state may start: no task that blocks it, nobody who
 * falls or is held. A popup that is still busy costs one more frame. */
static bool battle_is_idle(void)
{
    if (gWorld->blockingTasks != NULL)
        return false;
    if (gWorld->modelTasks != NULL)
        return false;

    if (gWorld->popupBusy)
    {
        gWorld->popupBusy = 0;
        return false;
    }

    for (s32 i = 0; i < 8; i++)
    {
        if (gWorld->slots[i]->goingDown)
            return false;
        if (gWorld->slots[i]->body.hold)
            return false;
    }

    return true;
}

/* Adds `amount` (up to 9) of a reward to the list of the result screen. The list is sorted and holds four. */
static void reward_add(s32 icon, s32 amount)
{
    s32 i;
    s32 j;

    /* the list is sorted by icon; the place of this one is looked up */
    for (i = 0; i < gWorld->iconCount; i++)
    {
        if (gWorkBuf->rewards[i] > icon)
        {
            break;
        }

        if (gWorkBuf->rewards[i] == icon)
        {
            gWorkBuf->rewardCounts[i] += amount;

            if (gWorkBuf->rewardCounts[i] > 9)
            {
                gWorkBuf->rewardCounts[i] = 9;
            }

            return;
        }
    }

    /* the list holds four: a fifth reward is dropped */
    if (gWorld->iconCount > 3)
    {
        return;
    }

    /* the entries from the place on move one place down */
    for (j = gWorld->iconCount; j > i; j--)
    {
        gWorkBuf->rewardCounts[j] = gWorkBuf->rewardCounts[j - 1];
        gWorkBuf->rewards[j] = gWorkBuf->rewards[j - 1];
    }

    gWorkBuf->rewardCounts[j] = amount;
    gWorkBuf->rewards[j] = icon;
    gWorld->iconCount++;
}

/* Draws the icons of the rewards. */
static void reward_icons_draw(void)
{
    u16 *dst = gSys.oamCur;
    s32 count = gWorld->iconCount;

    for (s32 i = 0; i < count; i++)
    {
        u32 icon;

        /* the kind is in the top bits: badge, pants, bean or item */
        switch (gWorkBuf->rewards[i] >> 7)
        {
        case GOODS_BADGE:
            icon = 12;
            break;
        case GOODS_PANTS:
            icon = (gPantsTable + (gWorkBuf->rewards[i] & 0x7F))->wearers + 12;
            break;
        case GOODS_BEAN:
            icon = (gWorkBuf->rewards[i] & 0x7F) + 8;
            break;
        case GOODS_ITEM:
            icon = (gItemTable + (gWorkBuf->rewards[i] & 0x7F))->icon;
            break;
        }

        *dst++ = OAM_Y(i * 11 + 50);
        *dst++ = OAM_X(119);
        *dst = (icon + 168) | (((icon == 5 || icon == 7 || icon == 8 || icon == 9) + 11) << 12);
        dst += 2;
    }

    gSys.oamCur = dst;
}

/* ==========================================================================
 * The hint scene: an advanced form is found
 * ========================================================================== */

/* The first bro has an idea. */
static void hint_scene_notice(TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else if (!is_unpacking())
    {
        Actor *hero = &gWorld->slots[gWorld->soloCount + SLOT_MARIO]->body;

        sprite_set_action(hero, HINT_THINK, gWorld->soloCount ? SPRITE_LUIGI_HINT : SPRITE_MARIO_HINT, 0);
        Sprite *emote = sprite_create(SPRITE_EMOTE, EMOTE_IDEA, 2, 0);
        owner->obj = emote;

        sprite_show(emote);
        emote->x = hero->baseX / ONE_PIXEL;
        emote->y = (hero->baseY - hero->baseZ) / 256 + hero->ofsY - hero->ofsZ;
        emote->endMode = ANIM_HOLD_LAST;

        owner->timer = gEmoteDurations[EMOTE_IDEA];
        owner->fn = hint_scene_other_turns;
        play_sound(gWorld->soloCount ? SE_LUIGI_THANKS : SE_MARIO_HAS_IDEA, -1);
    }
}

/* The other bro turns to him. */
static void hint_scene_other_turns(TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        sprite_hide(owner->obj);
        sprite_set_action(&gWorld->slots[gWorld->brosCount + SLOT_MARIO]->body,
                          gWorld->brosCount ? LOOK_BACK_RIGHT : LOOK_FRONT,
                          gWorld->brosCount ? SPRITE_LUIGI_LOOK : SPRITE_MARIO_LOOK, 0);
        owner->timer = 16;
        owner->fn = hint_scene_other_asks;
        owner->fn(owner);
    }
}

/* The other bro asks. */
static void hint_scene_other_asks(TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        Actor *hero = &gWorld->slots[gWorld->brosCount + SLOT_MARIO]->body;
        Sprite *emote = owner->obj;

        sprite_set_anim(emote, EMOTE_ASKS, -1, NULL, 0);
        sprite_show(emote);
        emote->x = hero->baseX / ONE_PIXEL;
        emote->y = (hero->baseY - hero->baseZ) / 256 + hero->ofsY - hero->ofsZ;
        emote->endMode = ANIM_HOLD_LAST;

        owner->timer = gEmoteDurations[EMOTE_ASKS];
        owner->fn = hint_scene_asked;
        play_sound(SE_QUESTION, -1);
    }
}

/* The first bro says what he has found out, in a speech bubble of the language */
static void hint_scene_tell(TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        Actor *body = &gWorld->slots[gWorld->soloCount + SLOT_MARIO]->body;
        Sprite *emote = owner->obj;

        /* the first bro gets his telling pose, and holds it at the end */
        sprite_set_action(body, HINT_TELL, SAME_SPRITE, 0);
        body->sprite->endMode = ANIM_HOLD_LAST;

        /* the bubble shows its word in the game's language */
        switch (gSys.lang)
        {
        case LANG_ENGLISH:
            hidden_sprite_set_id(emote, SPRITE_WORD_ADVANCE);
            break;
        case LANG_FRENCH:
            hidden_sprite_set_id(emote, SPRITE_WORD_ADVANCE_FRENCH);
            break;
        case LANG_GERMAN:
            hidden_sprite_set_id(emote, SPRITE_WORD_ADVANCE_GERMAN);
            break;
        case LANG_ITALIAN:
            hidden_sprite_set_id(emote, SPRITE_WORD_ADVANCE_ITALIAN);
            break;
        case LANG_SPANISH:
            hidden_sprite_set_id(emote, SPRITE_WORD_ADVANCE_SPANISH);
            break;
        }

        /* the bubble is shown at the first bro's place */
        sprite_set_anim(emote, WORD_ADVANCE_PICTURE, -1, NULL, 0);
        sprite_show(emote);
        emote->x = body->baseX / ONE_PIXEL;
        emote->y = (body->baseY - body->baseZ) / 256 + body->ofsY - body->ofsZ;
        emote->endMode = ANIM_HOLD_LAST;

        /* the sound plays; the next step starts after 64 frames */
        play_sound(SE_ADVANCE, -1);
        owner->timer = 64;
        owner->fn = hint_scene_told;
        owner->fn(owner);
    }
}

/* The other bro does not get it at once. */
static void hint_scene_other_wonders(TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        Actor *hero = &gWorld->slots[gWorld->brosCount + SLOT_MARIO]->body;
        Sprite *emote = owner->obj;

        hidden_sprite_set_id(emote, SPRITE_EMOTE);
        sprite_set_anim(emote, EMOTE_NOTICES, -1, NULL, 0);
        sprite_show(emote);
        emote->x = hero->baseX / ONE_PIXEL;
        emote->y = (hero->baseY - hero->baseZ) / 256 + hero->ofsY - hero->ofsZ;
        emote->endMode = ANIM_HOLD_LAST;

        owner->timer = gEmoteDurations[EMOTE_NOTICES];
        owner->fn = hint_scene_other_gets_it;
        play_sound(SE_NOTICE, -1);
    }
}

/* Now he has understood. */
static void hint_scene_other_gets_it(TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        hidden_sprite_release(owner->obj);
        Actor *hero = &gWorld->slots[gWorld->brosCount + SLOT_MARIO]->body;
        sprite_set_action(hero, HINT_CHEER, gWorld->brosCount ? SPRITE_LUIGI_HINT : SPRITE_MARIO_HINT, 0);
        hero->sprite->endMode = ANIM_HOLD_LAST;
        owner->fn = hint_scene_cheer;
        play_sound(gWorld->brosCount ? SE_LUIGI_CHEERS : SE_MARIO_CHEERS, -1);
    }
}

/* Both are happy. */
static void hint_scene_cheer(TaskNode *owner)
{
    Actor *body = &gWorld->slots[gWorld->brosCount + SLOT_MARIO]->body;

    if (body->sprite->animDone)
    {
        sprite_set_action(body, gWorld->brosCount ? LOOK_BACK_RIGHT : LOOK_FRONT,
                          gWorld->brosCount ? SPRITE_LUIGI_LOOK : SPRITE_MARIO_LOOK, 0);
        body = &gWorld->slots[gWorld->soloCount + SLOT_MARIO]->body;
        sprite_set_action(body, HINT_CHEER, SAME_SPRITE, 0);
        body->sprite->endMode = ANIM_HOLD_LAST;

        owner->fn = hint_scene_cheer_end;
        play_sound(SE_BRO_HURRY, -1);
    }
}

/* They go back to their fighting stance, and the next turn starts. */
static void hint_scene_end(TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        sprite_set_action(&gWorld->slots[gWorld->soloCount + SLOT_MARIO]->body, REST_ACTION, OWN_SPRITE, 0);
        sprite_set_action(&gWorld->slots[gWorld->brosCount + SLOT_MARIO]->body, REST_ACTION, OWN_SPRITE, 0);
        gWorld->perfect = 0;
        owner->fn = turn_check_sides;
    }
}

/* ==========================================================================
 * Game over: the text and the circle
 * ========================================================================== */

/* Game over, second step: once the timer has run out and nothing else is busy, shows the "game over" sprite
 * of the language (SPRITE_GAME_OVER) just above the screen and darkens every palette except its own and those
 * of the fallen heroes, whose panels go. */
static void game_over_show_text(TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else if (!is_unpacking())
    {
        s32 objMask;

        for (s32 i = 0; i < 8; i++)
            gWorld->fader->anim_stop(i, 0);

        Sprite *menu = sprite_create(SPRITE_GAME_OVER, gSys.lang, 0, 1);
        gWorld->nameSign = menu;
        sprite_show(menu);
        menu->x = 120;
        menu->y = -16; /* just above the screen, game_over_text_falls brings it down */
        menu->depth = 0;
        menu->hold = 1;

        u16 bgMask = ALL_PALETTES;
        u32 heroMask = gWorld->heroes[0]->body.sprite->palMask;
        u32 menuMask = menu->palMask;

        if (gWorld->heroes[1] != NULL)
            objMask = ~(gWorld->heroes[1]->body.sprite->palMask | heroMask | menuMask);
        else
            objMask = ~(heroMask | menuMask);

        battle_fade_start(PALETTE_FADE_OUT, RGB_BLACK, 64, bgMask, objMask);
        hp_panels_close();
        owner->timer = 16;
        owner->fn = game_over_wait_panels;
    }
}

/* Game over: the text comes down 16 pixels a frame until y 0x60, where its animation starts and a sound
 * plays; 0x60 frames later the screen closes. */
static void game_over_text_falls(TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        Sprite *menu = gWorld->nameSign;

        menu->y += 16;

        if (menu->y >= 96)
        {
            menu->y = 96;
            menu->hold = 0;
            menu->endMode = ANIM_HOLD_LAST;

            owner->timer = 96;
            owner->fn = game_over_wipe_start;
            play_sound(SE_THUD, -1);
        }
    }
}

/* Game over: a circle closes around the hero who fell last. It would take 360 frames, but the next states
 * change its time so that it closes ever faster, stands still for a moment and then closes for good. */
static void game_over_wipe_start(TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        World *world = gWorld;
        Actor *pose = &world->heroes[world->heroes[1] != NULL && world->koHero]->body;

        gWorkBuf->before.wipeCircle.x = pose->baseX / ONE_PIXEL;
        gWorkBuf->before.wipeCircle.y = (pose->baseY - pose->baseZ) / ONE_PIXEL - 8;
        gWorkBuf->before.wipeCircle.radius = 240;

        world->screenWipe = new (HEAP_IWRAM, "WIPE", false) WipeTask(
            7, "WIPE", WIPE_CIRCLE_CLOSE, 360, &gWorkBuf->before.wipeCircle, 0, 55, game_over_wipe_done);
        owner->fn = game_over_prepare_bg;
    }
}

/* Game over: the circle closes, each frame faster (step, 8.8 frames, grows by 0x19). When the timer runs out,
 * the fallen hero's voice is heard and the circle stops for a moment. */
static void game_over_wipe_close(TaskNode *owner)
{
    gWorld->screenWipe->time.left -= owner->step / 256 + 1;
    owner->step += 25;

    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        play_sound(gWorld->koHero ? SE_LUIGI_GAME_OVER : SE_MARIO_GAME_OVER, -1);
        owner->timer = 40;
        owner->fn = game_over_wipe_pause;
    }
}

/* Has the signs under the bros show how the attack that the actor starts is dodged. */
void dodge_signs_show_attack(Actor *obj)
{
    gWorld->dodge = obj->attack->dodge;
    dodge_signs_update();
}

/* ==========================================================================
 * Drops of the beaten enemies
 * ========================================================================== */

/* Adds one of the two items an enemy may drop: the first for certain (sure != 0), else the second when a roll
 * of 0-30 is below its weight plus bonus. */
static void reward_add_drop(const PartTemplate *tmpl, s32 bonus, s32 sure)
{
    u32 item;

    if (tmpl == NULL)
        return;

    if (sure == 0)
    {
        s32 weight = tmpl->dropWeight1 + bonus;
        s32 roll = rand_below(31, mt19937_next());

        if (weight <= roll)
            return;

        item = tmpl->dropItem1;
    }
    else
    {
        item = tmpl->dropItem0;
    }

    if (item != 0)
        reward_add(item, 1);
}

/* One Mushroom, in 6% of all cases two, in 2% three. */
static void reward_add_mushrooms(void)
{
    s32 roll = rand_below(100, mt19937_next());
    s32 tier = roll >= 0;

    if (roll > 91)
        tier++;
    if (roll > 97)
        tier++;

    reward_add(GOODS_ITEM << 7 | ITEM_MUSHROOM, tier);
}

/* The bros find out that their attack has an advanced form (hint_scene_*): the first bro (number soloCount)
 * tells the other (brosCount) about it. */
static void hint_scene_start(TaskNode *owner)
{
    load_sprite_tiles(SPRITE_MARIO_HINT);
    load_sprite_tiles(SPRITE_LUIGI_HINT);
    s32 standingCode = gWorld->brosCount ? SPRITE_LUIGI_LOOK : SPRITE_MARIO_LOOK;
    load_sprite_tiles(standingCode);
    load_sprite_tile_map(SPRITE_MARIO_HINT);
    load_sprite_tile_map(SPRITE_LUIGI_HINT);
    load_sprite_tile_map(gWorld->brosCount ? SPRITE_LUIGI_LOOK : SPRITE_MARIO_LOOK);

    owner->timer = 4;
    owner->fn = hint_scene_notice;
    owner->fn(owner);
}

static void hint_scene_asked(TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        sprite_hide(owner->obj);
        owner->timer = 16;
        owner->fn = hint_scene_tell;
        owner->fn(owner);
    }
}

static void hint_scene_told(TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        sprite_hide(owner->obj);
        owner->timer = 32;
        owner->fn = hint_scene_gesture;
        owner->fn(owner);
    }
}

void hint_scene_gesture(TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        sprite_set_action(&gWorld->slots[gWorld->soloCount + SLOT_MARIO]->body, HINT_SHOW, SAME_SPRITE, 0);
        owner->timer = 32;
        owner->fn = hint_scene_other_wonders;
        owner->fn(owner);
        play_sound(gWorld->soloCount ? SE_LUIGI_SHOWS : SE_MARIO_SHOWS, -1);
    }
}

static void hint_scene_cheer_end(TaskNode *owner)
{
    ActorPart *hero = gWorld->slots[gWorld->soloCount + SLOT_MARIO];

    if (hero->body.sprite->animDone)
    {
        owner->timer = 8;
        owner->fn = hint_scene_end;
        owner->fn(owner);
    }
}

/* The battle is lost: loads the "game over" sprite (SPRITE_GAME_OVER) and starts the scene as a task of its
 * own. */
void game_over_start(void)
{
    World *world = gWorld;

    world->gameOver = 1;
    world->menuOpen = 1;
    load_sprite_tiles(SPRITE_GAME_OVER);
    load_sprite_tile_map(SPRITE_GAME_OVER);
    gMemFill(TWICE(TILEMAP_PALETTE(8)), BG_MAP(31), SCREEN_MAP_SIZE);
    TaskNode *text = late_task_add(game_over_show_text, NULL);
    text->timer = 0;
}

static void game_over_wait_panels(TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else if (((u32)gWorld->hpPanels[0] | (u32)gWorld->hpPanels[1]) == 0)
    {
        battle_fade_hold();
        owner->timer = 32;
        owner->fn = game_over_text_falls;
    }
}

/* Game over: puts BG2 behind and fills the first tile with colour 1, then lets the circle close for 0x40
 * frames. */
static void game_over_prepare_bg(TaskNode *owner)
{
    REG_BUF_BG2CNT |= 1;
    REG_BUF_BG3HOFS = REG_BUF_BG3VOFS = 0;
    gMemFill(ALL_PIXELS(1), BG_TILES(2, 0), TILE_SIZE_4BPP);
    owner->timer = 64;
    owner->step = 0;
    owner->fn = game_over_wipe_close;
}

/* Game over: makes up for the frame the wipe takes itself, so it stands still while the timer runs. */
static void game_over_wipe_pause(TaskNode *owner)
{
    if (owner->timer != 0)
    {
        gWorld->screenWipe->time.left++;
        owner->timer--;
    }
    else
    {
        owner->step = 0;
        owner->fn = game_over_wipe_finish;
    }
}

/* Game over: the circle closes for good, each frame faster (see game_over_wipe_close). */
void game_over_wipe_finish(TaskNode *owner)
{
    gWorld->screenWipe->time.left -= owner->step / 256 + 1;
    owner->step += 25;

    if (gWorld->screenWipe->time.left <= 0)
    {
        gWorld->screenWipe->time.left = 0;
        owner->fn = NULL;
    }
}

static void game_over_end(TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        gWorld->menuOpen = 0;
        owner->fn = NULL;
    }
}

/* The game over circle has closed: makes all palettes black and lets a task end the scene 0x20 frames
 * later. */
static void game_over_wipe_done(void *shape)
{
    gWorld->fader->savedFrames = 0;
    gMemFill(0, BG_PALETTE(0), BG_PLTT_SIZE);
    gMemFill(0, OBJ_PALETTE(0), BG_PLTT_SIZE);
    gSys.objPalDirty = ALL_PALETTES;
    gSys.bgPalDirty = ALL_PALETTES;
    TaskNode *end = late_task_add(game_over_end, NULL);
    end->timer = 32;
}
