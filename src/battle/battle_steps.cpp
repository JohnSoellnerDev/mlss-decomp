/* The course of a battle, as states of gWorld->stateTask: whose turn it is, what the statuses do at the start
 * of it, the player's choice (turn_choose_*), acting, the end of the battle, experience and coins, the level
 * up, the hint scene and the game over. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_end.h"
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
#include "battle/hint_scene.h"
#include "battle/level_up.h"
#include "battle/result_screen.h"
#include "battle/status.h"
#include "battle/tile_window.h"
#include "battle/turn.h"
#include "effect/battle_effects.h"
#include "gba/oam.h"
#include "gfx/archive.h"
#include "gfx/screen_wipe.h"
#include "gfx/sprite.h"
#include "math/mt19937.h"
#include "script/battle_threads.h"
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

extern struct BrosAttack gMarioBrosAttacks[];
extern struct BrosAttack gLuigiBrosAttacks[];

/* The cursor that points at a Bros. Attack with an advanced form has a sign beside it, in the player's
 * language. Returns the first animation of that cursor; `english` is the one with the English sign. */
static s32 advanced_cursor(s32 english)
{
    return gSys.lang != 0 ? english + (gSys.lang * 2 + 10) : english;
}

extern u8 **const gCommandNames[]; /* the names of the commands, by language */
extern u8 **gBroNames[];

/* x of a mark that is not shown */
#define MARK_NOWHERE 0x80000000

extern u8 **gHeroMenuTextA[];

#define MAX_EXP 999999U

/* The palettes of the labels: a number that still counts is dim */
#define LABEL_LIT TILEMAP_PALETTE(8)

#define LABEL_DIM 0x9000

extern u8 **gNoRewardTexts[];

/* result_count_add: no x for the arrow */
#define ARROW_LEFT_OF_GAIN -1234

/* The experience of Mario or Luigi */
static u32 bro_exp(struct ActorPart *bro)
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

static void battle_begin_wait(struct TaskNode *task);
static void turn_end(struct TaskNode *owner);
static void turn_next_battler(struct TaskNode *task);
static void turn_start(struct TaskNode *owner);
static void turn_regen_start(struct TaskNode *owner);
static void turn_regen_load(struct TaskNode *owner);
static void turn_regen_effect(struct TaskNode *owner);
static void turn_regen_apply(struct TaskNode *owner);
static void turn_regen_wait(struct TaskNode *owner);
static void turn_poison_check(struct TaskNode *owner);
static void turn_poison_wait(struct TaskNode *owner);
static void turn_count_statuses(struct TaskNode *owner);
static void turn_act(struct TaskNode *owner);
static void turn_wait_status_end(struct TaskNode *owner);
static void ko_react_start(struct TaskNode *owner);
static void turn_wait_got_up(struct TaskNode *owner);
static void ko_react_wait(struct TaskNode *owner);
static void ko_pick_up_land(struct TaskNode *owner);
static void ko_pick_up_end(struct TaskNode *obj);
static void turn_start_enemy_script(struct TaskNode *owner);
static void ko_put_down_start(struct TaskNode *owner);
static void ko_put_down_jump(struct TaskNode *owner);
static void ko_put_down_land(struct TaskNode *obj);
static void turn_build_commands(struct TaskNode *obj);
static void turn_bros_step_forward(struct TaskNode *owner);
static void turn_bros_stand(struct TaskNode *owner);
static void turn_show_commands(struct TaskNode *owner);
static void turn_choose_command(struct TaskNode *owner);
static void turn_aim_solo_attack(void);
static void turn_choose_solo_attack(struct TaskNode *owner);
static void turn_choose_bros_attack(struct TaskNode *owner);
static void turn_choose_item(struct TaskNode *owner);
static void target_marks_show(struct TaskNode *owner);
static void target_marks_hide(struct TaskNode *owner);
static void turn_load_item(struct TaskNode *owner);
static void turn_load_attack(struct TaskNode *owner);
static void turn_choose_both_bros(struct TaskNode *owner);
static void turn_wait_enemy_script(struct TaskNode *owner);
static void turn_start_attack(struct TaskNode *owner);
static void turn_drain_start(struct TaskNode *owner);
static void turn_finish_action(struct TaskNode *owner);
static void turn_check_sides(struct TaskNode *owner);
static void battle_end_start(struct TaskNode *owner);
static void battle_end_save_bros(struct TaskNode *owner);
static void battle_end_won(struct TaskNode *owner);
static void battle_end_count_rewards(struct TaskNode *owner);
static void battle_end_lost(struct TaskNode *owner);
static void battle_end_fled(struct TaskNode *owner);
static void battle_fled_start(struct TaskNode *owner);
static void battle_fled_run(struct TaskNode *owner);
static void result_screen_load(struct TaskNode *owner);
static void result_screen_wait_load(struct TaskNode *owner);
static void result_bros_walk_up(struct TaskNode *owner);
static void result_draw_rewards(struct TaskNode *owner);
static void result_count_draw(struct ResultCount *count);
static void result_count_draw_total(struct ResultCount *count);
static void result_counts_start(struct TaskNode *owner);
static void result_count_up(struct TaskNode *owner);
static void level_up_find_bro(struct TaskNode *owner);
static void level_up_load_gfx(struct TaskNode *owner);
static void level_up_wait_load(struct TaskNode *owner);
static void level_up_bro_jumps(struct TaskNode *owner);
static void level_number_draw_big(struct TaskNode *obj);
static void level_number_shrink(struct TaskNode *obj);
static void level_number_draw(struct TaskNode *owner);
static void level_up_bro_lands(struct TaskNode *owner);
static void level_up_raise_level(struct TaskNode *owner);
static void level_up_slide_start(struct TaskNode *owner);
static void level_up_slide_left(struct TaskNode *owner);
static void level_up_show_stats(struct TaskNode *owner);
static void level_up_count_stats(struct TaskNode *owner);
static void bonus_cursor_slide_in(struct TaskNode *owner);
static void bonus_cursor_ready(struct TaskNode *owner);
static void bonus_choose_stat(struct TaskNode *owner);
static void bonus_roulette_start(struct TaskNode *owner);
static void bonus_roulette_run(struct TaskNode *owner);
static void bonus_roulette_slow_down(struct TaskNode *owner);
static void bonus_roulette_stop(struct TaskNode *owner);
static void bonus_burst_wait(struct TaskNode *owner);
static void bonus_show_points(struct TaskNode *owner);
static void bonus_add_points(struct TaskNode *owner);
static void bonus_count_up(struct TaskNode *owner);
static void level_up_wait_pose(struct TaskNode *owner);
static void level_up_wait_key(struct TaskNode *owner);
static void level_up_border_start(struct TaskNode *owner);
static void level_up_border_anim(struct TaskNode *owner);
static void level_up_bro_returns(struct TaskNode *owner);
static void level_up_new_number(struct TaskNode *owner);
static void level_up_ring_start(struct TaskNode *owner);
static void level_up_ring_grow(struct TaskNode *owner);
static void battle_end_finish(struct TaskNode *owner);
static void level_up_banner_anim(struct TaskNode *owner);
static void level_up_darken(struct TaskNode *owner);
static void level_up_hold_dark(struct TaskNode *owner);
static void bonus_cursor_slide_out(struct TaskNode *owner);
static void hint_window_set_mode(u8 mode);
static bool battle_is_idle(void);
static void reward_icons_draw(void);
static void hint_scene_other_turns(struct TaskNode *owner);
static void hint_scene_other_asks(struct TaskNode *owner);
static void hint_scene_other_gets_it(struct TaskNode *owner);
static void hint_scene_cheer(struct TaskNode *owner);
static void game_over_text_falls(struct TaskNode *owner);
static void game_over_wipe_start(struct TaskNode *owner);
static void reward_add_drop(const struct PartTemplate *tmpl, s32 bonus, s32 sure);
static void reward_add_mushrooms(void);
static void hint_scene_start(struct TaskNode *owner);
static void hint_scene_asked(struct TaskNode *owner);
static void hint_scene_told(struct TaskNode *owner);
static void hint_scene_cheer_end(struct TaskNode *owner);
static void game_over_wait_panels(struct TaskNode *owner);
static void game_over_prepare_bg(struct TaskNode *owner);
static void game_over_wipe_pause(struct TaskNode *owner);
static void game_over_wipe_done(void *shape);

/* The number of the level below the signs */
static struct TaskNode *level_number_add(s32 level)
{
    struct TaskNode *number = task_list_add(&gWorld->drawTasks, level_number_draw_big);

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

struct Actor;
extern void *const gHintControls[];
extern void *const gHintControlsOneBlock[];
extern void *const *gHintTexts[][3];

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
void battle_begin_rounds(struct TaskNode *task)
{
    s32 i;
    struct ActorPart *part;
    struct ActorPart *hero;
    u8 *slotList;
    u8 *owned;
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

    listCount = 0;
    slotList = gWorld->items;
    owned = gParty->items;
    for (slot = 0; slot < 18; slot++)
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

/* Once the screen has faded in: nothing has been picked yet, and the first turn can start. */
static void battle_begin_wait(struct TaskNode *task)
{
    s32 bro;

    if (!battle_fade_running())
    {
        gWorld->tileWindow->load_frames();
        hint_texts_set(0);

        for (bro = 0; bro < 2; bro++)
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
static void turn_end(struct TaskNode *owner)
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
static void turn_next_battler(struct TaskNode *task)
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

    for (i = 0; i < 8; i++)
    {
        cand = gWorld->slots[i];
        if (cand->body.side != SIDE_HERO && cand->body.side != SIDE_ENEMY)
            continue;
        if (cand->hadTurn)
            continue;
        if (cand->id == PART_ID_LUIGI && luigiBlocked && !gWorld->heroes[0]->hadTurn)
            continue;

        if (cand->gearEffect[WORN_PANTS] != GEAR_EFFECT_FIRST)
            score = cand->speed * cand->speedScale / 256;
        else
            score = S32_MAX;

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
            if (cand->body.side != SIDE_OUT)
                cand->hadTurn = 0;
        }

        gWorld->round++;
        return;
    }

    if (luigiBlocked)
    {
        bro = gWorld->heroes[1];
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

    gWorld->active = target;
    target->hadTurn = 1;
    target->turnCount++;
    task->fn = turn_start;
    hp_panels_create();
    task->step = 0;

    if (target->id < 0)
    {
        dodge_signs_release();
        if (target->gearEffect[WORN_PANTS] == GEAR_EFFECT_HP_REGEN)
            task->step = REGEN_HP;
        if (target->gearEffect[WORN_BADGE] == GEAR_EFFECT_BP_REGEN)
            task->step |= REGEN_BP;
    }
}

/* The turns of lying down count down first, and with the last one the battler gets up. */
static void turn_start(struct TaskNode *owner)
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
    battler->turns.statusEnds = 0;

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
            hero_jump_in_place(&battler->body, 16, 0x500);
            gWorkBuf->savedState = owner->fn;
            owner->fn = turn_wait_got_up;
            battler->status &= ~STATUS_NO_TURN;
        }
    }
}

/* Gear gives the bro 2 HP or BP (or both) at the start of the turn; a bro who is carried is put down
 * before. */
static void turn_regen_start(struct TaskNode *owner)
{
    void (*fn)(struct TaskNode *);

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
static void turn_regen_load(struct TaskNode *owner)
{
    s16 status = owner->step;
    u16 effectIndex;

    if (status != 1)
    {
        effectIndex = 14;
        if (status == 2)
            effectIndex = 8;
    }
    else
    {
        effectIndex = 0;
    }

    owner->index = effectIndex;
    owner->fn = turn_regen_effect;
    load_effect_sprites(gItemEffects[(u16)owner->index]);
}

static void turn_regen_effect(struct TaskNode *owner)
{
    struct ActorPart *obj;

    if (is_unpacking() == 0)
    {
        obj = gWorld->active;
        effect_spawn_at(gItemEffects[(u16)owner->index], obj->body.posX / ONE_PIXEL,
                        obj->body.posY / ONE_PIXEL + 2, obj->body.posZ / ONE_PIXEL - 2, &obj->body);
        owner->fn = turn_regen_apply;
    }
}

/* Adds what turn_regen_start or turn_drain_start has worked out: x HP when bit 0 of step is set, y BP for bit
 * 1. */
static void turn_regen_apply(struct TaskNode *owner)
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

static void turn_regen_wait(struct TaskNode *owner)
{
    if (gWorld->popupBusy)
        gWorld->popupBusy = 0;
    else
        owner->fn = gWorkBuf->savedState;
}

/* A bro who is carried is put down, then the poison hurts, except in its last turn. */
static void turn_poison_check(struct TaskNode *owner)
{
    struct ActorPart *battler;

    battler = gWorld->active;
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
static void turn_poison_wait(struct TaskNode *owner)
{
    struct ActorPart *curObj = gWorld->active;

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
static void turn_count_statuses(struct TaskNode *owner)
{
    struct ActorPart *battler;

    battler = gWorld->active;

    if (gWorld->koState != KO_DOWN || gWorld->carrying ||
        ((gWorld->heroes[0]->status | gWorld->heroes[1]->status) & STATUS_NO_TURN))
    {
        owner->fn = turn_act;
    }
    else
    {
        owner->fn = ko_react_start;
    }

    if (battler->turns.sealed != 0)
    {
        if (--battler->turns.sealed == 0)
            battler->status &= ~STATUS_SEALED;
    }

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

    if (battler->turns.weight != 0)
    {
        if (--battler->turns.weight == 0)
        {
            battler->turns.weight = 1;
            status_end_weight(battler);
        }
    }

    if (battler->status & STATUS_NO_TURN)
        owner->fn = turn_next_battler;
}

/* An enemy's turn is its battle script, a bro's starts with the choice of a command. */
static void turn_act(struct TaskNode *owner)
{
    s32 i;
    struct ActorPart *battler;
    struct ActorPart *bro1;
    struct ActorPart *bro2;

    battler = gWorld->active;
    if (is_unpacking() != 0)
        return;

    if (battler->body.side == SIDE_ENEMY)
    {
        if (battler->turnScript != 0)
        {
            bro1 = gWorld->heroes[0];
            bro2 = gWorld->heroes[1];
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
            for (i = 0; i < 8; i++)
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
static void turn_wait_status_end(struct TaskNode *owner)
{
    if (gWorld->active->turns.statusEnds == 0u)
    {
        owner->fn = gWorkBuf->savedState;
        owner->fn(owner);
    }
}

/* The first turn after a bro went down: the other one reacts to it before he does anything else. */
static void ko_react_start(struct TaskNode *owner)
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
static void turn_wait_got_up(struct TaskNode *owner)
{
    struct Actor *obj = &gWorld->active->body;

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

static void ko_react_wait(struct TaskNode *owner)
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
void ko_pick_up_start(struct TaskNode *owner)
{
    struct Actor *body;
    u32 dest_x;
    u32 dest_y;
    u32 images;

    if (gWorld->heroJumps)
        return;

    dodge_signs_release();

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

    sprite_set_action(body, KO_HURRY_OVER, images, 0);
    path_set_end(body, dest_x, dest_y, 0, 0x100);
    path_set_jump(body, 4 * ONE_PIXEL, 32);
    owner->fn = ko_pick_up_land;
    owner->fn(owner);

    play_sound(SE_BRO_JUMP, -1);
}

static void ko_pick_up_land(struct TaskNode *owner)
{
    u32 figSide = gWorld->koHero;
    s32 movingIdx = 1;
    struct Actor *moving;

    movingIdx ^= figSide;
    moving = &gWorld->heroes[movingIdx]->body;
    if (path_step(moving) == 0)
    {
        struct Actor *selected = &gWorld->heroes[gWorld->koHero]->body;

        sprite_set_action(moving, KO_LIFT, SAME_SPRITE, 0);
        sprite_set_action(selected, KO_LIFTED, SAME_SPRITE, 0);
        owner->fn = ko_pick_up_end;
    }
}

/* Once the other bro is on his back, both are drawn by one bro's place, which becomes his home. */
static void ko_pick_up_end(struct TaskNode *obj)
{
    struct Actor *carrier;
    struct Actor *carried;

    carrier = &gWorld->heroes[1 ^ gWorld->koHero]->body;
    carried = &gWorld->heroes[gWorld->koHero]->body;

    if (carrier->sprite->frame != 0)
        carrier->drawDepth = carried->drawDepth + 1;

    if (carrier->sprite->animDone)
    {
        gWorld->carrying = 1;
        sprite_set_action(carrier, HERO_STAND, gWorld->koHero ? SPRITE_MARIO_CARRIES : SPRITE_LUIGI_CARRIES,
                          0);
        sprite_set_action(carried, HERO_STAND, gWorld->koHero ? SPRITE_LUIGI_ON_BACK : SPRITE_MARIO_ON_BACK,
                          0);
        carrier->part->homeX = carrier->posX;
        carrier->part->homeY = carrier->posY;
        carrier->part->homeZ = carrier->posZ;

        obj->fn = obj->obj;
    }
}

static void turn_start_enemy_script(struct TaskNode *owner)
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
static void ko_put_down_start(struct TaskNode *owner)
{
    struct Actor *carrier;
    struct Actor *carried;
    struct Sprite *carrierSprite;

    carrier = &gWorld->heroes[1 ^ gWorld->koHero]->body;
    carried = &gWorld->heroes[gWorld->koHero]->body;
    gWorld->carrying = 0;
    sprite_set_action(carrier, KO_PUT_DOWN, gWorld->koHero ? SPRITE_MARIO_KO : SPRITE_LUIGI_KO, 0);
    sprite_set_action(carried, KO_LET_DOWN, gWorld->koHero ? SPRITE_LUIGI_KO : SPRITE_MARIO_KO, 0);
    carrierSprite = carrier->sprite;
    carried->sprite->endMode = ANIM_HOLD_LAST;
    carrierSprite->endMode = ANIM_HOLD_LAST;
    carried->posX -= 22 * ONE_PIXEL;

    owner->fn = ko_put_down_jump;
}

static void ko_put_down_jump(struct TaskNode *owner)
{
    struct Actor *carrier;
    struct Actor *carried;

    carrier = &gWorld->heroes[1 ^ gWorld->koHero]->body;
    if (carrier->sprite->animDone)
    {
        carried = &gWorld->heroes[gWorld->koHero]->body;
        sprite_set_action(carrier, KO_JUMP_HOME, SAME_SPRITE, 0);
        sprite_set_action(carried, KO_LIE, SAME_SPRITE, 0);
        path_set_end(carrier, gWorld->koHero ? 54 : 40, gWorld->koHero ? 92 : 124, 0, 0x100);
        path_set_jump(carrier, 4 * ONE_PIXEL, 32);
        owner->fn = ko_put_down_land;
        owner->fn(owner);

        play_sound(SE_BRO_JUMP, -1);
    }
}

static void ko_put_down_land(struct TaskNode *obj)
{
    struct Actor *hero = &gWorld->heroes[1 ^ gWorld->koHero]->body;

    if (!path_step(hero))
    {
        sprite_set_action(hero, HERO_STAND, OWN_SPRITE, 0);
        hero->part->homeX = hero->posX;
        hero->part->homeY = hero->posY;
        hero->part->homeZ = hero->posZ;
        gWorld->koState = KO_SEEN;
        obj->fn = gWorkBuf->savedState;
        obj->timer = 10;
    }
}

/* Lists the commands, solo attacks and Bros. Attacks the bro has learned. The Bros. Attack list counts as
 * empty when he can't pay for any of them. */
static void turn_build_commands(struct TaskNode *obj)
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
        if (&other->body != NULL && (other->body.side == SIDE_HERO || other->body.side == SIDE_ENEMY))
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
    gWorld->soloAttacks[i++] = SOLO_JUMP;

    if (test_flag(gGameVars->roomFlags, NULL, FLAG_HAMMERS))
        gWorld->soloAttacks[i++] = SOLO_HAMMER;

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

    gWorld->brosCount = (listed > tooDear) ? listed : 0;
    obj->fn = turn_bros_step_forward;
    battle_raise_events_and_pause(BATTLE_EVENT_BRO_TURN);
}

/* The bro whose turn it is steps forward, the other one back. */
static void turn_bros_step_forward(struct TaskNode *owner)
{
    struct ActorPart *bro;
    s32 i;

    for (i = 0; i < 2; i++)
    {
        bro = gWorld->heroes[i];
        if (bro == NULL)
            continue;
        if (bro->body.side != SIDE_HERO)
            continue;
        if (bro->status & STATUS_NO_TURN)
            continue;

        bro->body.dhStep = 0;

        if (i == 1)
        {
            if (gWorld->active == bro)
                slot_set_target(bro->slot, bro->homeX / ONE_PIXEL + 18, bro->body.baseY / ONE_PIXEL, 0, 1);
            else
                slot_set_target(bro->slot, bro->homeX / ONE_PIXEL - 16, bro->body.baseY / ONE_PIXEL, 0, 1);
        }
        else if (gWorld->heroes[1] != NULL)
        {
            if (gWorld->active == bro)
                slot_set_target(bro->slot, bro->homeX / ONE_PIXEL + 4, bro->body.baseY / ONE_PIXEL, 0, 1);
            else
                slot_set_target(bro->slot, bro->homeX / ONE_PIXEL - 30, bro->body.baseY / ONE_PIXEL, 0, 1);
        }
        else
        {
            slot_set_target(bro->slot, bro->homeX / ONE_PIXEL + 11, bro->body.baseY / ONE_PIXEL, 0, 1);
        }

        slot_set_move_time(bro->slot, 4);
        slot_start_motion(bro->slot, 0);
        if (bro->id == PART_ID_MARIO)
            sprite_set_action(&bro->body, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
        else
            sprite_set_action(&bro->body, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

        if (bro->body.targetX < bro->body.baseX)
            bro->body.sprite->flipX = 1;
    }

    owner->fn = turn_bros_stand;
}

static void turn_bros_stand(struct TaskNode *owner)
{
    struct ActorPart *bro;
    u32 i;

    if (gWorld->heroes[0] != NULL && gWorld->heroes[0]->body.taskMoves)
        return;
    if (gWorld->heroes[1] != NULL && gWorld->heroes[1]->body.taskMoves)
        return;

    for (i = 0; i < 2; i++)
    {
        bro = gWorld->heroes[i];
        if (bro != NULL && bro->body.side == SIDE_HERO)
        {
            if (bro == gWorld->active)
                sprite_set_action(&bro->body, HERO_CHOOSE, OWN_SPRITE, 0);
            else
                sprite_set_action(&bro->body, REST_ACTION, OWN_SPRITE, 0);

            bro->body.sprite->flipX = 0;
        }
    }

    MEM_COPY(gBattlePictures + ((u32 *)gBattlePictures)[gBattlePictureIds[15 + (gSys.gbPlayer != 0)]],
             OBJ_PALETTE(14), PALETTE_SIZE);
    gSys.objPalDirty |= 1 << 14;
    hint_window_open_sliding();
    owner->fn = turn_show_commands;
}

/* Puts the cursor of every list on what the bro picked last and shows the command blocks. */
static void turn_show_commands(struct TaskNode *owner)
{
    s32 hero;
    s32 k;
    u32 pick;

    cursor_point_at_active(CURSOR_ON_ACTIVE);
    hero = ~gWorld->active->id;
    gWorld->commandCursor = CURSOR_AWAY;

    pick = gWorld->lastPick[LIST_SOLO][hero];
    gWorld->soloCursor = CURSOR_AWAY;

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

    gWorld->brosLevels = gParty->bros[hero].brosLevels;

    pick = gWorld->lastPick[LIST_ITEMS][hero];
    gWorld->itemCursor = CURSOR_AWAY;

    if (pick != NOT_PICKED)
    {
        s32 sel;
        s32 row;

        for (s32 i = 0; i < gWorld->itemCount; i++)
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
        gWorld->item = NOT_PICKED;
    }

    for (k = 0; k < 3; k++)
    {
        gWorld->listScroll[k] = gWorld->savedScroll[hero][k];
        gWorld->listRow[k] = gWorld->savedRow[hero][k];
    }

    gWorld->targetSlot = gWorld->lastTarget[hero];
    gWorld->blockRadius = 0;
    gWorld->blockAngle = 127;
    info_line_open();
    command_ring_show(gWorld->commandCount, gWorld->commands, 0);
    gWorld->hintMode = HINT_COMMANDS;
    gWorld->active->body.hitMario = 0;

    owner->fn = turn_choose_command;
}

/* The player turns the ring of command blocks and hits one by jumping. */
static void turn_choose_command(struct TaskNode *owner)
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
        info_line_show(gCommandNames[gSys.lang][command]);
        gWorld->brosAttackRows = NULL;
    }

    if (command_block_check_hit(cursor) == 0)
        return;

    switch (command)
    {
    case COMMAND_SOLO:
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

/* Goes on to the choice of a target, with the last one of the bro or else the enemy furthest left. */
static void turn_aim_solo_attack(void)
{
    struct ActorPart *hero;
    struct ActorPart *target;
    const struct Attack *attack;

    hero = gWorld->active;
    if (target_pick_by_dpad(hero, SIDE_ENEMY))
    {
        /* The target of the last turn if it is still there, else the enemy furthest left */
        target = NULL;
        struct ActorPart *enemy;
        s32 i;
        for (i = 0; i < 8; i++)
        {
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

        gWorld->target = &target->body;
        hero->body.target = &target->body;
        info_line_show_centered(*target->tmpl->names[gSys.lang]);

        command_block_take_out();
        command_ring_show(1, NULL, 0);
        list_window_close();
        cursor_point_at_part(target, CURSOR_ON_ENEMY);
        hint_window_set_mode(HINT_SOLO_TARGET);
        hero->attackIndex = gWorld->soloAttack & PICKED_ROW;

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
static void hero_face_player(struct Actor *hero)
{
    if (hero->sprite->anim == HERO_STAND)
        sprite_set_action(hero, HERO_CHOOSE, SAME_SPRITE, 0);
    if (hero->sprite->anim == HERO_STAND_WEAK)
        sprite_set_action(hero, HERO_CHOOSE, SAME_SPRITE, 0);
}

static void turn_choose_solo_attack(struct TaskNode *owner)
{
    struct ActorPart *active;
    s32 cursor;
    s32 last;

    if (!gWorld->blocksKeys && (gSys.keys[0].pressed & (R_BUTTON | L_BUTTON)))
        play_sound(SE_KEY_BLOCKED, -1);

    active = gWorld->active;
    bros_jump_by_buttons();

    cursor = command_ring_move_cursor(gWorld->commandCursor, gWorld->commandCount);
    if (cursor != (gWorld->commandCursor & CURSOR_ENTRY))
    {
        struct Actor *body = &active->body;

        active->body.hitMario = 0;

        hero_face_player(body);

        active->body.hitMario = 0;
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
        last = gWorld->soloCount - 1;

        /* Moves the cursor of a list with up and down; it goes round at both ends. */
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
            cursor_place_in_list(cursor, LIST_SOLO,
                                 !((gWorld->active->status >> STATUS_SEALED_SHIFT) >> gWorld->soloAttack & 1),
                                 0);

            struct Sprite *sprite2 = gWorld->cursor->sprite;
            sprite2->prio3 = 0;
            sprite2->prio2 = 0;
            sprite2->prio1 = 0;
            sprite2->prio0 = 0;
        }

        if (command_block_check_hit(gWorld->commandCursor & CURSOR_ENTRY) > 0)
        {
            if (!((gWorld->active->status >> STATUS_SEALED_SHIFT) >> gWorld->soloAttack & 1))
                turn_aim_solo_attack();
            else
                play_sound(SE_MENU_REFUSE, -1);
        }
    }
}

/* Up and down pick the attack, L and R its level (slow, normal, expert). */
static void turn_choose_bros_attack(struct TaskNode *owner)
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
    sel = gWorld->brosAttack & PICKED_ROW;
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
        gWorld->brosLevel = level;
        hero = &gParty->bros[~active->id];
        kind = sel > 2 ? (sel <= 5 ? SOLO_HAMMER : SOLO_HAND) : SOLO_JUMP;
        cursorAnim = 0;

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

        if (cursorAnim != 0)
            cursorAnim = advanced_cursor(cursorAnim);

        cursor_place_in_list(cursor, LIST_BROS,
                             !((gWorld->active->status >> STATUS_SEALED_SHIFT) & (1 << kind)), cursorAnim);

        struct Sprite *sprite2 = gWorld->cursor->sprite;
        sprite2->prio3 = 0;
        sprite2->prio2 = 0;
        sprite2->prio1 = 0;
        sprite2->prio0 = 0;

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
    if (command_block_check_hit(gWorld->commandCursor & CURSOR_ENTRY) <= 0)
        return;

    need = level <= 1 ? row->costEarly : row->cost;
    if (need <= active->bp)
    {
        u16 bits = active->status >> STATUS_SEALED_SHIFT;

        if (sel > 2 ? !(bits & (sel <= 5 ? 1 << SOLO_HAMMER : 1 << SOLO_HAND)) : !(bits & (1 << SOLO_JUMP)))
        {
            if (target_pick_by_dpad(active, SIDE_ENEMY))
            {
                /* The target of the last turn if it is still there, else the enemy furthest left */
                struct ActorPart *best = NULL;
                struct ActorPart *enemy;
                s32 i;
                for (i = 0; i < 8; i++)
                {
                    enemy = gWorld->slots[i];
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

    play_sound(SE_MENU_REFUSE, -1);
}

/* An item can only be picked when it is of use to one of the bros. The first target is the bro whose turn it
 * is, unless only the other one needs it. */
static void turn_choose_item(struct TaskNode *owner)
{
    s32 j;
    struct ActorPart *active;
    s32 cursor;
    s32 lastIndex;
    u32 item;
    s32 blockHit;
    s32 i;
    s32 canUse;
    struct ActorPart *fig;
    struct ActorPart *target;

    if (!gWorld->blocksKeys && (gSys.keys[0].pressed & (R_BUTTON | L_BUTTON)))
        play_sound(SE_KEY_BLOCKED, -1);

    active = gWorld->active;
    bros_jump_by_buttons();

    cursor = command_ring_move_cursor(gWorld->commandCursor, gWorld->commandCount);
    if (cursor != (gWorld->commandCursor & CURSOR_ENTRY))
    {
        struct Actor *body = &active->body;

        active->body.hitMario = 0;

        hero_face_player(body);

        body->target = NULL;
        list_window_close();
        cursor_point_at_active(CURSOR_ON_ACTIVE);

        for (j = 0; j < 2; j++)
            hp_panel_set_mode(j, HP_PANEL_HP_AND_BP);

        gWorld->item = NOT_PICKED;
        gWorld->commandCursor = cursor | CURSOR_AWAY;
        hint_window_set_mode(HINT_COMMANDS);
        owner->fn = turn_choose_command;
        return;
    }

    cursor = gWorld->itemCursor & CURSOR_ENTRY;
    lastIndex = gWorld->itemCount - 1;

    /* Moves the cursor of a list with up and down; it goes round at both ends. */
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

    if (!is_unpacking())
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

        struct Sprite *sprite2 = gWorld->cursor->sprite;
        sprite2->prio3 = 0;
        sprite2->prio2 = 0;
        sprite2->prio1 = 0;
        sprite2->prio0 = 0;

        info_line_show(gItemTable[item].names[gSys.lang][1]);
    }

    blockHit = command_block_check_hit(gWorld->commandCursor & CURSOR_ENTRY);
    if (gParty->items[item] == 0 || blockHit <= 0)
        return;

    canUse = 0;
    for (i = 0; i < 2; i++)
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

            if (fig->status & STATUS_CURABLE)
                canUse = 1;
            break;

        case ITEM_KIND_BATTLE_POW:
        case ITEM_KIND_BATTLE_DEF:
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
            target = other_hero(active);
            active->body.target = &target->body;
            gWorld->targetMode = SIDE_OUT;
            owner->fn = target_marks_show;
            break;

        case ITEM_KIND_HEAL_BP:
        {
            struct ActorPart *cand = other_hero(active);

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
            struct ActorPart *cand = other_hero(active);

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
            if ((active->status & STATUS_CURABLE) || fig == NULL || fig->body.side == SIDE_OUT)
                target = active;
            else
                target = fig;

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

        hint_window_set_mode(HINT_ITEM_TARGET);
        active->attackIndex = HERO_ATTACK_ITEM;
    }
    else
    {
        play_sound(SE_MENU_REFUSE, -1);
    }
}

/* Puts a mark over everybody who can be picked now, except the one the cursor is on. Marks without use wait
 * far outside the screen. */
static void target_marks_place(void)
{
    struct ActorPart *active = gWorld->active;
    struct Actor *target = active->body.target;
    struct SpriteNode *m = gWorld->targetMarks->chain;
    u8 mode;

    if (target != NULL)
    {
        m->x = active->body.baseX - 4 * ONE_PIXEL;
        m->y = active->body.baseY;
        m->z = active->homeZ + 48 * ONE_PIXEL;
        m->flip = 1;
        m = m->next;

        if (gWorld->targetMode & TARGET_BOTH)
        {
            for (; m != NULL; m = m->next)
                m->x = MARK_NOWHERE;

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

            if (fig->body.side == side && !fig->untargetable && &fig->body != target)
            {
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
        struct ActorPart **figp;

        if (m == NULL)
            return;

        figp = &gWorld->slots[SLOT_MARIO];
        u32 side = (*figp)->body.side;
        if (side != SIDE_OUT || (*figp)->untargetable)
            figp = &gWorld->slots[SLOT_LUIGI];
        m->x = (*figp)->body.baseX + (*figp)->setup->ofsX * ONE_PIXEL;
        m->y = (*figp)->body.baseY + (*figp)->setup->ofsY * ONE_PIXEL;
        m->z = (*figp)->body.baseZ + 32 * ONE_PIXEL;
        m->flip = 1;
        m = m->next;
    }

    for (; m != NULL; m = m->next)
        m->x = MARK_NOWHERE;
}

/* Makes a mark for everybody on the target side. An item for both bros also gets a second cursor over the
 * other bro. */
static void target_marks_show(struct TaskNode *owner)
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
    gWorld->targetMarks->sprite = sprite_create(SPRITE_BATTLE_ICONS, ICON_TARGET_MARK, 1, 1);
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
    panel = gWorld->commandRing;
    panel->index = 0;
    panel->hopSpeed = 0;

    if (gWorld->targetMode & TARGET_BOTH)
    {
        cand = other_active_hero(gWorld->active);
        if (cand != NULL)
        {
            sprite = sprite_create(SPRITE_BATTLE_ICONS, gWorld->cursor->sprite->anim, 2, 1);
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
static void hero_face_enemies(struct Actor *hero)
{
    if (hero->sprite->anim == HERO_CHOOSE)
    {
        sprite_set_action(hero, HERO_STAND, SAME_SPRITE, 0);
        if (hero->sprite->anim == HERO_CHOOSE)
            sprite_set_action(hero, HERO_STAND_WEAK, SAME_SPRITE, 0);
    }
}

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
            gWorld->active->body.hitMario = 0;
        }
        else
        {
            s16 hero = target->part->id;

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

            if (target->side == SIDE_HERO)
                cursor_point_at_part(target->part, CURSOR_ON_BRO);
            else
                cursor_point_at_part(target->part, CURSOR_ON_ENEMY);

            gWorld->active->body.hitMario = 1;
        }

        target_marks_place();
        play_sound(SE_MENU_MOVE, -1);
    }

    if (target == NULL)
    {
        struct Actor *bro = &fig->body;
        hero_face_player(bro);
    }

    else
    {
        struct Actor *bro = &fig->body;
        hero_face_enemies(bro);
    }

    if (gWorld->confirm && target != NULL)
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
            struct ActorPart *f = target->part;
            u32 ok = 0;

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

        if (target->side == SIDE_ENEMY)
            gWorld->lastTarget[idx] = target->part->slot;

        if (gWorld->command == COMMAND_ITEM)
        {
            gWorkBuf->savedState = turn_load_item;
            owner->fn = target_marks_hide;
            for (i = 0; i < 8; i++)
                gWorld->slots[i]->turns.frontCached = 0;
            gWorld->marksHeld = 1;
        }
        else
        {
            play_sound(SE_MENU_CONFIRM, -1);

            gWorkBuf->savedState = turn_load_attack;
            owner->fn = target_marks_hide;
            for (i = 0; i < 8; i++)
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

    bros_jump_by_buttons();
    i = command_block_check_hit(0);
    if (gWorld->noCancel)
        return;
    if (i >= 0 && !(gSys.keys[1].pressed & (R_BUTTON | L_BUTTON)))
        return;

    actor = &fig->body;

    /* The bro stands in front of a list again, without a target. */

    hero_face_enemies(actor);

    actor->target = NULL;
    actor->hitMario = 1;

    switch (gWorld->command)
    {
    case COMMAND_SOLO:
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
static void target_marks_hide(struct TaskNode *owner)
{
    struct DrawNode **marks = &gWorld->targetMarks;
    struct SpriteNode *node = (*marks)->chain;

    while (node != NULL)
        node = sprite_node_release(node);

    hidden_sprite_release((*marks)->sprite);
    (*marks)->sprite = NULL;
    *marks = NULL;
    owner->fn = gWorkBuf->savedState;
}

static void turn_load_item(struct TaskNode *owner)
{
    if (gWorld->commandRing == NULL)
    {
        load_item_sprites(gWorld->item);
        owner->fn = turn_start_item;
        battle_raise_events(BATTLE_EVENT_BRO_CHOSE);
    }
}

/* The item is taken away as soon as the bro starts to use it. */
void turn_start_item(struct TaskNode *owner)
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

static void turn_load_attack(struct TaskNode *owner)
{
    if (gWorld->commandRing == NULL)
    {
        struct ActorPart *curObj = gWorld->active;

        load_attack_nop();
        load_actor_sprites(&curObj->body);
        owner->fn = turn_start_attack;
        battle_raise_events(BATTLE_EVENT_BRO_CHOSE);
    }
}

/* Like turn_choose_target for an item for both bros: it can only be confirmed or taken back. */
static void turn_choose_both_bros(struct TaskNode *owner)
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
        struct Actor *bro2 = &bro->body;
        hero_face_player(bro2);
    }

    else
    {
        struct Actor *bro2 = &bro->body;
        hero_face_enemies(bro2);
    }

    broActor = &bro->body;

    if (gWorld->confirm && target != NULL)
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
        if (!((bro1->body.side == SIDE_HERO && bro1->hp < bro1->maxHp) ||
              (bro2 != NULL && bro2->body.side == SIDE_HERO && bro2->hp < bro2->maxHp)))
        {
            play_sound(SE_MENU_REFUSE, -1);
        }
        else
        {
            gWorkBuf->savedState = turn_load_item;
            owner->fn = target_marks_hide;
            for (i = 0; i < 8; i++)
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

        blockResult = command_block_check_hit(0);
        if (!gWorld->noCancel && (blockResult < 0 || (gSys.keys[1].pressed & (R_BUTTON | L_BUTTON))))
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
void turn_resume_action(struct TaskNode *owner)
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
static void turn_wait_enemy_script(struct TaskNode *owner)
{
    s32 i;

    if (battle_is_idle() && !gWorld->scriptBusy)
    {
        if (gWorld->command == COMMAND_ITEM)
        {
            for (i = 0; i < 2; i++)
                hp_panel_set_mode(i, HP_PANEL_HP_AND_BP);
        }

        owner->fn = turn_end;
    }
}

/* Runs one frame of all actors: shows the hits, moves them and runs their states. Returns the sides that are
 * still busy, one bit each (also in gWorld->busyKinds). */
static u32 battle_actors_step(void)
{
    struct Actor *obj;
    u32 modes;

    modes = 0;
    for (obj = gWorld->layers; obj != NULL; obj = obj->next)
    {
        if (obj->attacker != 0)
        {
            actor_show_hit(obj);
            modes |= 1 << obj->side;
        }
    }

    for (obj = gWorld->layers; obj != NULL; obj = obj->next)
    {
        if (obj->state != 0)
        {
            if (!obj->paused)
            {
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
static void turn_start_attack(struct TaskNode *owner)
{
    struct Actor *actor;
    struct ActorPart *part;
    s32 bp;
    u32 step;
    u32 steps;

    if (is_unpacking() != 0)
        return;
    if (gWorld->heroJumps)
        return;

    actor = &gWorld->active->body;
    actor->attack->routine(actor);
    actor->hitOnce = 0;
    actor->skipHurt = 0;

    if (gWorld->command == COMMAND_BROS)
    {
        steps = ((gWorld->brosAttack & PICKED_ROW) / BROS_ROWS_PER_SOLO) + ATTACK_KIND_JUMP;
        gWorld->attackKinds = steps | (steps << 2);
        part = actor->part;
        bp = part->bp;

        if (gWorld->brosLevel <= 1)
            step = gWorld->brosAttackRows[gWorld->brosAttack].costEarly;
        else
            step = gWorld->brosAttackRows[gWorld->brosAttack].cost;

        part->bp = bp - step;
    }
    else
    {
        gWorld->attackKinds = (gWorld->soloAttack & PICKED_ROW) + ATTACK_KIND_JUMP;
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
    if (!(modes & (1 << SIDE_HERO)))
        gWorld->brosAttack = NOT_PICKED;
    if (gWorld->canDodge && (modes & (1 << SIDE_ENEMY)) && gWorld->brosAttack == NOT_PICKED)
    {
        if (!gWorld->blocksKeys && (gSys.keys[0].pressed & (R_BUTTON | L_BUTTON)))
            play_sound(SE_KEY_BLOCKED, -1);

        hero = gWorld->slots[SLOT_MARIO];
        if (hero == NULL || hero->body.part == NULL || hero->body.side != SIDE_HERO)
        {
            if (!gWorld->blocksKeys && (gSys.keys[0].pressed & A_BUTTON))
                play_sound(SE_KEY_BLOCKED, -1);
        }
        else if (hero->body.state == 0 && !hero->body.hold && !(hero->status & STATUS_NO_TURN) &&
                 (gSys.keys[1].pressed & A_BUTTON))
        {
            switch (gWorld->dodge)
            {
            case DODGE_JUMP:
            case DODGE_SHELL:
                if (!(hero->status & STATUS_NO_JUMP))
                {
                    if (gWorld->attackKinds == ATTACK_KIND_NONE)
                        gWorld->attackKinds = ATTACK_KIND_JUMP;
                    hero_dodge_by_jump(&hero->body);
                }
                break;

            case DODGE_HAMMER:
                if (test_flag(gGameVars->roomFlags, NULL, FLAG_DODGE_WITH_HAMMERS) &&
                    !(hero->status & STATUS_NO_HAMMER))
                {
                    if (gWorld->attackKinds == ATTACK_KIND_NONE)
                        gWorld->attackKinds = ATTACK_KIND_HAMMER;
                    hero->body.work[WORK_SWING_BUTTON] = A_BUTTON;
                    hero_dodge_by_hammer(&hero->body);
                }
                break;
            }
        }

        hero = gWorld->slots[SLOT_LUIGI];
        if (hero == NULL || hero->body.part == NULL || hero->body.side != SIDE_HERO)
        {
            if (!gWorld->blocksKeys && (gSys.keys[0].pressed & B_BUTTON))
                play_sound(SE_KEY_BLOCKED, -1);
        }
        else if (hero->body.state == 0 && !hero->body.hold && !(hero->status & STATUS_NO_TURN) &&
                 (gSys.keys[1].pressed & B_BUTTON))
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

    if (modes == 0)
    {
        gWorld->canDodge = 0;
        if (gWorld->drainDamage != 0)
            turn_drain_start(owner);
        else
            turn_finish_action(owner);
    }
}

/* With the right badge a solo attack gives the bro a tenth of the damage back as HP (at least 1). */
static void turn_drain_start(struct TaskNode *owner)
{
    struct ActorPart *curObj;

    owner->fn = turn_drain_start;
    if (!battle_is_idle())
        return;

    curObj = gWorld->active;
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

/* After a Bros. Attack that was done perfectly often enough, the bros find out that it has an advanced
 * form. */
static void turn_finish_action(struct TaskNode *owner)
{
    struct ActorPart *mario;
    struct ActorPart *luigi;
    u32 pick;

    owner->fn = turn_finish_action;
    if (!battle_is_idle())
        return;

    owner->fn = turn_check_sides;

    if (gWorld->active->id >= 0)
    {
        battle_clear_events(BATTLE_EVENT_ENEMY_ATTACK);
        battle_raise_events_and_pause(BATTLE_EVENT_ENEMY_ATTACK_OVER);
    }
    else if (gWorld->perfect)
    {
        mario = gWorld->heroes[0];
        luigi = gWorld->heroes[1];
        pick = 0;

        if (mario->body.side == SIDE_HERO && luigi->body.side == SIDE_HERO &&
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
            gWorld->perfect = 0;
        }

        battle_clear_events(BATTLE_EVENT_ACTION);
        battle_raise_events_and_pause(BATTLE_EVENT_BRO_ACTION_OVER);
    }
    else
    {
        battle_clear_events(BATTLE_EVENT_ACTION);
        battle_raise_events_and_pause(BATTLE_EVENT_BRO_ACTION_OVER);
    }

    gWorld->showButtons = 0;
}

/* Waits for the enemy's script. Then the battle ends when a side has nobody left, else the turn. */
static void turn_check_sides(struct TaskNode *owner)
{
    struct ActorPart *obj;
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
        obj = gWorld->slots[i];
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
static void battle_end_start(struct TaskNode *owner)
{
    s32 i;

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
        for (i = 0; i < 2; i++)
            hp_panel_set_mode(i, HP_PANEL_HP_AND_BP);
    }

    hint_window_start_slide_out();
    turn_end(owner);
    owner->fn = battle_end_save_bros;
}

/* Writes the bros' HP (at least 1) and BP back and goes on by how the battle ended. */
static void battle_end_save_bros(struct TaskNode *owner)
{
    s32 broIndex;
    struct BroStats *hero;
    void (*next)(struct TaskNode *);

    broIndex = ~gWorld->heroes[0]->id;
    hero = &gParty->bros[broIndex];
    hero->hp = gWorld->slots[broIndex + SLOT_MARIO]->hp;
    hero->bp = gWorld->slots[broIndex + SLOT_MARIO]->bp;

    if (hero->hp == 0)
        hero->hp = 1;

    if (gWorld->heroes[1] != NULL)
    {
        broIndex = ~gWorld->heroes[1]->id;
        hero = &gParty->bros[broIndex];
        hero->hp = gWorld->slots[broIndex + SLOT_MARIO]->hp;
        hero->bp = gWorld->slots[broIndex + SLOT_MARIO]->bp;

        if (hero->hp == 0)
            hero->hp = 1;
    }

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

static void battle_end_won(struct TaskNode *owner)
{
    gWorld->params->result = BATTLE_WON;
    hp_panels_close();
    dodge_signs_release();
    music_play(1, SONG_BATTLE_WON, -1);
    owner->fn = battle_end_count_rewards;
    battle_raise_events_and_pause(BATTLE_EVENT_WON);
}

/* Adds up the EXP, coins and dropped items of the beaten enemies. Gear raises the chances, adds a Mushroom or
 * doubles the coins or the EXP (the latter only when nobody was hurt). */
static void battle_end_count_rewards(struct TaskNode *owner)
{
    struct ActorPart *bro;
    struct ActorPart *enemy;
    const struct PartTemplate *tmpl;
    u32 marioTrousers = 0;
    u32 luigiTrousers = 0;
    u32 marioAccessory = 0;
    u32 luigiAccessory = 0;
    s32 grabbers;
    s32 bonus;
    s32 sure;
    s32 count;
    u8 mushrooms;
    s32 i;

    bro = gWorld->heroes[1];
    if (bro != NULL && bro->body.side == SIDE_HERO)
    {
        bro->status = 0;
        luigiTrousers = bro->gearEffect[WORN_PANTS];
        luigiAccessory = bro->gearEffect[WORN_ACCESSORY];
    }

    bro = gWorld->heroes[0];
    if (bro != NULL && bro->body.side == SIDE_HERO)
    {
        bro->status = 0;
        marioTrousers = bro->gearEffect[WORN_PANTS];
        marioAccessory = bro->gearEffect[WORN_ACCESSORY];
    }

    gWorld->iconCount = 0;

    grabbers = 0;
    if (marioTrousers == GEAR_EFFECT_ITEM_GRAB)
        grabbers++;
    if (luigiTrousers == GEAR_EFFECT_ITEM_GRAB)
        grabbers++;
    bonus = grabbers * 12;
    sure = (marioAccessory == GEAR_EFFECT_RARE_ITEMS) | (luigiAccessory == GEAR_EFFECT_RARE_ITEMS);

    for (i = 0; i < gWorld->beatenKinds; i++)
    {
        tmpl = &gPartTemplates[gWorkBuf->beatenIds[i]];
        for (count = gWorkBuf->beatenCounts[i]; count > 0; count--)
            reward_add_drop(tmpl, bonus, sure);
    }

    for (i = 0; i < 6; i++)
    {
        enemy = gWorld->slots[i];
        if (enemy->tmpl != NULL)
        {
            gWorld->expGain += enemy->tmpl->exp;
            gWorld->coinGain += enemy->tmpl->coins;
            if (enemy->turns.dropState == 0)
                reward_add_drop(enemy->tmpl, bonus, sure);
        }
    }

    mushrooms = marioTrousers == GEAR_EFFECT_WIN_MUSHROOM;
    count = mushrooms;
    if (luigiTrousers == GEAR_EFFECT_WIN_MUSHROOM)
        count++;
    for (; count != 0; count--)
        reward_add_mushrooms();

    for (i = 0; i < gWorld->iconCount; i++)
    {
        party_give(gWorkBuf->rewards[i] >> 7, gWorkBuf->rewards[i] & 0x7F, gWorkBuf->rewardCounts[i]);
    }

    if (marioAccessory == GEAR_EFFECT_DOUBLE_COINS || luigiAccessory == GEAR_EFFECT_DOUBLE_COINS)
        gWorld->coinGain *= 2;

    if (!gWorld->heroHurt &&
        (marioAccessory == GEAR_EFFECT_DOUBLE_EXP || luigiAccessory == GEAR_EFFECT_DOUBLE_EXP))
    {
        gWorld->expGain *= 2;
    }

    owner->fn = result_screen_load;
}

static void battle_end_lost(struct TaskNode *owner)
{
    gWorld->params->result = BATTLE_LOST;
    owner->fn = battle_end_load_bros;
    battle_raise_events_and_pause(BATTLE_EVENT_LOST);
}

static void battle_end_fled(struct TaskNode *owner)
{
    s32 i;

    gWorld->params->result = BATTLE_FLED;

    for (i = 0; i < 8; i++)
        gWorld->slots[i]->turns.frontCached = 0;

    owner->fn = battle_fled_start;
    battle_raise_events_and_pause(BATTLE_EVENT_FLED);
    load_flee_sprites();
}

static void battle_fled_start(struct TaskNode *owner)
{
    if (!gWorld->heroJumps && !is_unpacking())
    {
        bros_start_fleeing();
        owner->fn = battle_fled_run;
    }
}

/* The bros run away; coins they drop are not counted any more. */
static void battle_fled_run(struct TaskNode *owner)
{
    u32 busyModes = battle_actors_step();

    if (!(busyModes & (1 << SIDE_HERO)))
        gWorld->brosAttack = NOT_PICKED;

    if (busyModes != 0)
    {
        struct ActorPart *fig = gWorld->heroes[0];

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
static void result_screen_load(struct TaskNode *owner)
{
    u32 glyphIndex;

    if (gWorld->koState != KO_NONE)
    {
        battle_fade_start(PALETTE_FADE_OUT, RGB_BLACK, 32, 255,
                          gWorld->heroes[gWorld->koHero]->sprite->palMask);
        glyphIndex = gBattlePictureIds[0];
    }
    else
    {
        battle_fade_start(PALETTE_FADE_OUT, RGB_BLACK, 32, 255, 0);
        glyphIndex = gBattlePictureIds[0];
    }

    queue_tile_upload(2, gBattlePictures + ((u32 *)gBattlePictures)[glyphIndex], BG_TILES(2, 0),
                      114 * TILE_SIZE_4BPP, NULL, 0);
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
static void result_screen_wait_load(struct TaskNode *owner)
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
static void bro_pose(struct ActorPart *bro, u32 action)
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

/* The bros walk to the left edge of the screen. When both are there, the labels appear, dim as long as the
 * numbers count, and the list of the rewards is drawn. */
static void result_bros_walk_up(struct TaskNode *owner)
{
    struct ActorPart *bro;
    s32 walking;
    s32 i;
    s32 n;
    s16 anim;

    walking = 0;
    for (i = 0; i < 2; i++)
    {
        bro = gWorld->heroes[i];
        if (bro != NULL && bro->body.side == SIDE_HERO)
        {
            bro->body.posX += -3 * ONE_PIXEL;
            if (bro->body.posX < gWorld->battleMap->camera_x() * ONE_PIXEL + 32 * ONE_PIXEL)
                bro->homeX = bro->body.posX = gWorld->battleMap->camera_x() * ONE_PIXEL + 32 * ONE_PIXEL;
            else
                walking = 1;
        }
    }

    if (walking)
        return;

    if (gWorld->heroes[1] != NULL)
    {
        if (gWorld->heroes[0]->body.side == SIDE_HERO)
            gWorld->tileWindow->copy_rect(
                1, 7, 5, 7, 6,
                (u16 *)(gBattlePictures +
                        ((u32 *)gBattlePictures)
                            [gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                               : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                               : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                           : PICTURE_LABELS]]),
                LABEL_DIM);
        if (gWorld->heroes[1]->body.side == SIDE_HERO)
            gWorld->tileWindow->copy_rect(
                1, 7, 11, 7, 6,
                (u16 *)(gBattlePictures +
                        ((u32 *)gBattlePictures)
                            [gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                               : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                               : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                           : PICTURE_LABELS]]) +
                    6 * 32,
                LABEL_DIM);
    }
    else
    {
        anim = gWorld->heroes[0]->id;
        if (anim == -1)
            gWorld->tileWindow->copy_rect(
                1, 7, 5, 7, 6,
                (u16 *)(gBattlePictures +
                        ((u32 *)gBattlePictures)
                            [gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                               : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                               : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                           : PICTURE_LABELS]]),
                LABEL_DIM);
        else if (anim == -2)
            gWorld->tileWindow->copy_rect(
                1, 7, 5, 7, 6,
                (u16 *)(gBattlePictures +
                        ((u32 *)gBattlePictures)
                            [gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                               : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                               : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                           : PICTURE_LABELS]]) +
                    6 * 32,
                LABEL_DIM);
    }

    /* the frame around the list of rewards, n tile rows high */
    n = 3;
    if (gWorld->iconCount != 0)
        n = (gWorld->iconCount * 11 + 1) / 8 + 2;

    gWorld->tileWindow->copy_rect(
        1, 14, 5, 16, n - 1,
        (u16 *)(gBattlePictures +
                ((u32 *)
                     gBattlePictures)[gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                                        : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                                        : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                                    : PICTURE_LABELS]]) +
            6 + 1,
        TILEMAP_PALETTE(8));
    gWorld->tileWindow->copy_rect(
        1, 14, n + 4, 16, 1,
        (u16 *)(gBattlePictures +
                ((u32 *)
                     gBattlePictures)[gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                                        : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                                        : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                                    : PICTURE_LABELS]]) +
            6 * 32 + 7,
        TILEMAP_PALETTE(8));
    gWorld->tileWindow->copy_rect(
        1, 14, n + 5, 16, 1,
        (u16 *)(gBattlePictures +
                ((u32 *)
                     gBattlePictures)[gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                                        : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                                        : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                                    : PICTURE_LABELS]]) +
            7 * 32 + 7,
        TILEMAP_PALETTE(8));
    gWorld->tileWindow->copy_rect(
        1, 14, 13, 7, 4,
        (u16 *)(gBattlePictures +
                ((u32 *)
                     gBattlePictures)[gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                                        : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                                        : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                                    : PICTURE_LABELS]]) +
            8 * 32 + 7,
        TILEMAP_PALETTE(8));

    gWorld->tileWindow->copy_rect(
        1, 21, 13, 7, 4,
        (u16 *)(gBattlePictures +
                ((u32 *)
                     gBattlePictures)[gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                                        : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                                        : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                                    : PICTURE_LABELS]]) +
            8 * 32 + 14,
        LABEL_DIM);
    gWorld->tileWindow->slot_set(2, 0, 15, 6, 15, 11);
    gWorld->tileWindow->slot_fill(2, 0x90);

    bro = gWorld->heroes[0];
    bro_pose(bro, WIN_SPIN);
    bro = gWorld->heroes[1];
    bro_pose(bro, WIN_SPIN);
    owner->timer = 0;

    owner->fn = result_draw_rewards;
}

/* Draws the names and amounts of the rewards, or "nothing", 11 pixels a row, as many per frame as the time
 * until scanline 140 allows; owner->timer is the next row. */
static void result_draw_rewards(struct TaskNode *owner)
{
    u8 *tiles;
    s32 row;
    s32 firstTile;
    s32 rowCount;
    s32 icon;
    u8 *text;
    u32 vcount;

    tiles = gWorld->tileBank;
    row = owner->timer;
    firstTile = (row * 11 + 1) / 8;
    rowCount = 1;

    if (gWorld->iconCount != 0)
        rowCount = gWorld->iconCount;

    if (row == 0)
    {
        gMemFill(0, tiles, 135 * TILE_SIZE_4BPP);
        gWorld->levelNumber = draw_task_add(reward_icons_draw, NULL);
    }

    for (;;)
    {
        icon = 0;

        if (gWorld->iconCount != 0)
        {
            icon = gWorkBuf->rewards[row];
            draw_text_number(tiles, 15, 104, row * 11 + 1, gWorkBuf->rewardCounts[row], 1, 0, NULL);
        }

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
        if (rowCount <= row || (vcount_store((u8 *)&vcount) & 0xFF) > 140)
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
static struct ResultCount *result_count_add(struct TaskNode *owner, u32 gain, u32 total, u32 limit,
                                            s32 gainUntil, s32 totalUntil, s32 start, s32 frames, u32 gainX,
                                            u32 gainY, u32 totalX, u32 totalY, s32 arrowX)
{
    struct ResultCount *count;
    struct ResultGain *info;
    s32 gainBcd;
    u32 totalBcd;

    count = (struct ResultCount *)task_list_add(&gWorld->drawTasks, result_count_draw);

    info = (struct ResultGain *)sprite_node_alloc_empty();
    gainBcd = to_bcd(gain);
    totalBcd = to_bcd(total);
    count->owner = owner;
    count->gain = info;
    count->limit = limit;
    info->gain = gain;
    info->gainBcd = gainBcd;
    info->total = total;
    info->totalBcd = totalBcd;
    info->until = gainUntil;
    count->until = totalUntil;
    info->start = start;
    info->frames = frames;

    info->x = OAM_X(gainX);
    info->y = gainY & 0xFF;
    count->x = OAM_X(totalX);
    count->y = totalY & 0xFF;

    if (arrowX == ARROW_LEFT_OF_GAIN)
    {
        arrowX = gainX - 8;
        do
        {
            gainBcd = gainBcd >> 4;
            arrowX -= 8;
        } while (gainBcd != 0);
    }

    count->arrowX = OAM_X(arrowX);
    gWorld->tally = 0;
    return count;
}

/* Draws a gain, an arrow and the total. Once all of the gain has been added, only the total stays
 * (result_count_draw_total). */
static void result_count_draw(struct ResultCount *count)
{
    struct ResultGain *info;
    struct TaskNode *owner;
    s32 gain;
    s32 limit;
    s32 start;
    s32 frames;
    s32 now;
    s32 totalBcd;
    s32 added;
    u32 gainBcd;
    u32 total;
    s32 gainUntil;
    s32 totalUntil;
    u32 gainX;
    u32 gainY;
    u32 totalX;
    u32 totalY;
    u32 arrowX;
    s32 y;

    owner = count->owner;
    info = count->gain;
    gain = info->gain;
    gainBcd = info->gainBcd;
    total = info->total;
    totalBcd = info->totalBcd;
    gainUntil = info->until & RESULT_UNTIL_MASK;
    totalUntil = count->until & RESULT_UNTIL_MASK;

    if (count->limit > 0)
        limit = count->limit;
    else if (count->limit == LIMIT_IS_4_DIGITS)
        limit = LIMIT_4_DIGITS;
    else
        limit = LIMIT_6_DIGITS;

    start = info->start;
    frames = info->frames;
    gainX = info->x;
    gainY = info->y;
    totalX = count->x;
    totalY = count->y;
    arrowX = count->arrowX;

    now = owner->timer;
    if (now < start + frames)
    {
        if (start < now)
        {
            added = DIV((now - start) * gain, frames);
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

        if (now < gainUntil)
        {
            u16 *oam;

            y = OAM_Y(gainY + 6);
            oam = gSys.oamCur;
            oam[0] = y;
            oam[1] = arrowX;
            oam[2] = OAM_PALETTE(12) | 0xD4;
            gSys.oamCur = oam + 4;
        }
        else
        {
            u16 *oam;

            y = OAM_Y(gainY + 6);

            oam = gSys.oamCur;
            oam[0] = y;
            oam[1] = arrowX;
            oam[2] = OAM_PALETTE(11) | 0xD4;
            gSys.oamCur = oam + 4;
        }
    }
    else
    {
        sprite_node_release((struct SpriteNode *)info);
        totalBcd = to_bcd(total + gain);
        if (totalBcd > limit)
            totalBcd = limit;

        count->total = totalBcd;
        count->fn = result_count_draw_total;
        count->fn(count);
    }
}

/* Draws the total of a count that is done. */
static void result_count_draw_total(struct ResultCount *count)
{
    draw_digits_mario(count->total, count->x, count->y, (count->until >> 12) & 1);
}

/* Starts the counts of the EXP of each bro who is up and of the coins. */
static void result_counts_start(struct TaskNode *owner)
{
    s32 n;

    n = 0;

    if (gWorld->heroes[1] != NULL && gWorld->heroes[0]->body.side == SIDE_HERO &&
        gWorld->heroes[1]->body.side == SIDE_HERO)
    {
        gWorld->resultCounts[n] =
            result_count_add(owner, gWorld->expGain, bro_exp(gWorld->heroes[0]), LIMIT_IS_6_DIGITS, 0, 90, 90,
                             20, 108, 42, 108, 64, ARROW_LEFT_OF_GAIN);
        n++;
        gWorld->resultCounts[n] =
            result_count_add(owner, gWorld->expGain, bro_exp(gWorld->heroes[1]), LIMIT_IS_6_DIGITS, 0, 90, 90,
                             20, 108, 90, 108, 112, ARROW_LEFT_OF_GAIN);
        n++;
        gWorld->resultCounts[n] = result_count_add(owner, gWorld->coinGain, gParty->coins, LIMIT_IS_4_DIGITS,
                                                   0, 90, 90, 20, 164, 110, 204, 112, ARROW_LEFT_OF_GAIN);
    }
    else
    {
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
static void result_bro_pose(struct ActorPart *bro)
{
    u32 action;

    if (bro == NULL)
        return;
    if (bro->body.side != SIDE_HERO)
        return;

    action = gWorld->attackKinds & 3;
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
static void result_count_up(struct TaskNode *owner)
{
    u16 *banner_tiles;
    struct ActorPart *bro;
    s32 i;

    if (gWorld->heroes[1] != NULL)
    {
        if (gWorld->heroes[0]->body.side == SIDE_HERO && owner->timer == 90)
        {
            play_sound(SE_COUNT, -1);
            result_bro_pose(gWorld->heroes[0]);
            gWorld->tileWindow->copy_rect(
                1, 7, 5, 7, 6,
                (u16 *)(gBattlePictures +
                        ((u32 *)gBattlePictures)
                            [gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                               : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                               : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                           : PICTURE_LABELS]]),
                LABEL_LIT);
        }

        if (gWorld->heroes[1]->body.side == SIDE_HERO && owner->timer == 90)
        {
            result_bro_pose(gWorld->heroes[1]);
            gWorld->tileWindow->copy_rect(
                1, 7, 11, 7, 6,
                (u16 *)(gBattlePictures +
                        ((u32 *)gBattlePictures)
                            [gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                               : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                               : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                           : PICTURE_LABELS]]) +
                    6 * 32,
                LABEL_LIT);
        }

        if (owner->timer == 90)
            gWorld->tileWindow->copy_rect(
                1, 21, 13, 7, 4,
                (u16 *)(gBattlePictures +
                        ((u32 *)gBattlePictures)
                            [gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                               : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                               : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                           : PICTURE_LABELS]]) +
                    8 * 32 + 14,
                LABEL_LIT);
    }
    else
    {
        if (owner->timer == 40)
        {
            play_sound(SE_COUNT, -1);

            result_bro_pose(gWorld->heroes[0]);
            if (gWorld->heroes[0]->id == PART_ID_MARIO)
                banner_tiles =
                    (u16 *)(gBattlePictures +
                            ((u32 *)gBattlePictures)
                                [gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                                   : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                                   : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                               : PICTURE_LABELS]]);
            else
                banner_tiles =
                    (u16 *)(gBattlePictures +
                            ((u32 *)gBattlePictures)
                                [gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                                   : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                                   : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                               : PICTURE_LABELS]]) +
                    6 * 32;

            gWorld->tileWindow->copy_rect(1, 7, 5, 7, 6, banner_tiles, TILEMAP_PALETTE(8));
        }

        if (owner->timer == 60)
            gWorld->tileWindow->copy_rect(
                1, 21, 13, 7, 4,
                (u16 *)(gBattlePictures +
                        ((u32 *)gBattlePictures)
                            [gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                               : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                               : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                           : PICTURE_LABELS]]) +
                    8 * 32 + 14,
                LABEL_LIT);
    }

    if (owner->timer <= 109)
    {
        if (gSys.keys[1].pressed & A_BUTTON)
        {
            if (gWorld->heroes[1] != NULL)
            {
                if (gWorld->heroes[0]->body.side == SIDE_HERO && owner->timer <= 89)
                {
                    result_bro_pose(gWorld->heroes[0]);
                    gWorld->tileWindow->copy_rect(
                        1, 7, 5, 7, 6,
                        (u16 *)(gBattlePictures +
                                ((u32 *)gBattlePictures)
                                    [gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                                       : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                                       : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                                   : PICTURE_LABELS]]),
                        LABEL_LIT);
                }

                if (gWorld->heroes[1]->body.side == SIDE_HERO && owner->timer <= 89)
                {
                    result_bro_pose(gWorld->heroes[1]);
                    gWorld->tileWindow->copy_rect(
                        1, 7, 11, 7, 6,
                        (u16 *)(gBattlePictures +
                                ((u32 *)gBattlePictures)
                                    [gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                                       : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                                       : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                                   : PICTURE_LABELS]]) +
                            6 * 32,
                        LABEL_LIT);
                }

                if (owner->timer <= 89)
                    gWorld->tileWindow->copy_rect(
                        1, 21, 13, 7, 4,
                        (u16 *)(gBattlePictures +
                                ((u32 *)gBattlePictures)
                                    [gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                                       : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                                       : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                                   : PICTURE_LABELS]]) +
                            8 * 32 + 14,
                        LABEL_LIT);
            }
            else
            {
                if (owner->timer < 40)
                {
                    result_bro_pose(gWorld->heroes[0]);
                    if (gWorld->heroes[0]->id == PART_ID_MARIO)
                        banner_tiles = (u16 *)(gBattlePictures +
                                               ((u32 *)gBattlePictures)
                                                   [gBattlePictureIds
                                                        [gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                                         : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                                         : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                                     : PICTURE_LABELS]]);
                    else
                        banner_tiles = (u16 *)(gBattlePictures +
                                               ((u32 *)gBattlePictures)
                                                   [gBattlePictureIds
                                                        [gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                                         : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                                         : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                                     : PICTURE_LABELS]]) +
                                       6 * 32;

                    gWorld->tileWindow->copy_rect(1, 7, 5, 7, 6, banner_tiles, TILEMAP_PALETTE(8));
                }

                if (owner->timer <= 59)
                    gWorld->tileWindow->copy_rect(
                        1, 21, 13, 7, 4,
                        (u16 *)(gBattlePictures +
                                ((u32 *)gBattlePictures)
                                    [gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN
                                                       : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN
                                                       : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH
                                                                                   : PICTURE_LABELS]]) +
                            8 * 32 + 14,
                        LABEL_LIT);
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
        sound_stop_song(SE_COUNT);

        if (((gSys.keys[1].pressed ^ A_BUTTON) & A_BUTTON) == 0)
        {
            gParty->coins += gWorld->coinGain;
            if (gParty->coins > MAX_COINS)
                gParty->coins = MAX_COINS;

            for (i = 0; i < 2; i++)
            {
                bro = gWorld->heroes[i];
                if (bro != NULL && bro->body.side == SIDE_HERO)
                {
                    struct BroStats *m;
                    m = &gParty->bros[~bro->id];
                    m->exp += gWorld->expGain;
                    if (m->exp > MAX_EXP)
                        m->exp = MAX_EXP;
                }
            }

            owner->timer = 0;
            owner->fn = level_up_find_bro;
        }
    }
}

/* Clears the screen and starts the level up of the first bro whose EXP are enough for the next level. When
 * there is none, the battle ends. */
static void level_up_find_bro(struct TaskNode *owner)
{
    struct ActorPart *bro;
    struct BroStats *stats;
    s32 index;
    s32 level;
    const struct LevelExp *prevRec;
    s32 i;
    s32 j;

    for (i = 0; i < 2; i++)
    {
        bro = gWorld->heroes[i];
        if (bro == NULL)
            continue;

        index = ~bro->id;
        stats = &gParty->bros[index];
        level = stats->level;
        if (level >= MAX_LEVEL)
            continue;

        prevRec = &gLevelExpTable[index][level] - 1;
        if (stats->exp < prevRec->exp)
            continue;

        gWorld->tileWindow->clear_rect(0, 0, 0, 30, 20);
        gWorld->tileWindow->clear_rect(1, 0, 0, 30, 20);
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

        for (j = 0; j < 6; j++)
        {
            if (gWorld->resultCounts[j] != NULL)
            {
                gWorld->resultCounts[j]->fn = NULL;
                gWorld->resultCounts[j] = NULL;
            }
        }

        bro->body.sprite->hold = 0;
        owner->x = index;
        owner->data = bro;
        owner->fn = level_up_load_gfx;
        return;
    }

    owner->fn = battle_end_load_bros;
}

/* Loads the graphics of the level up: the sprites, the sign of the language and the tiles of BG0. */
static void level_up_load_gfx(struct TaskNode *owner)
{
    u32 sign;

    load_sprite_tiles(SPRITE_LEVEL_UP);
    load_sprite_tile_map(SPRITE_LEVEL_UP);
    sign = level_up_sign();
    load_sprite_tiles(sign);
    load_sprite_tile_map(sign);

    queue_tile_upload(2,
                      gBattlePictures + ((u32 *)gBattlePictures)[gBattlePictureIds[PICTURE_LEVEL_UP_TILES]],
                      BG_TILES(2, 0), 73 * TILE_SIZE_4BPP, NULL, 0);
    queue_tile_upload(
        2,
        gBattlePictures +
            ((u32 *)gBattlePictures)[gBattlePictureIds[PICTURE_LEVEL_UP_LANG_TILES + gSys.lang]],
        BG_TILES(2, 73), 41 * TILE_SIZE_4BPP, NULL, 0);

    owner->timer = 0;
    owner->step = 3;
    owner->fn = level_up_wait_load;
}

/* When the graphics are there, the screen gets darker and the bro jumps. */
static void level_up_wait_load(struct TaskNode *owner)
{
    if (!is_unpacking())
    {
        struct TaskNode *entry = task_list_add(&gWorld->lateTasks, level_up_darken);

        s32 posX = owner->x;

        entry->x = posX;
        entry->data = owner->data;
        owner->fn = level_up_bro_jumps;
    }
}

/* The bro jumps to the middle of the screen. The gains so far (of all his levels) and his stats go to the
 * work buffer. */
static void level_up_bro_jumps(struct TaskNode *owner)
{
    struct ActorPart *bro;
    s32 index;
    s32 dx;
    s32 dy;
    s32 dh;
    s16 vx;
    s16 vy;
    s16 vh;
    struct BroStats *stats;
    s32 levelCount;
    s32 i;
    s32 hpGain;
    s32 bpGain;
    s32 powGain;
    s32 speedGain;
    s32 stacheGain;
    s32 defGain;

    bro = owner->data;
    index = owner->x;
    dx = gWorld->battleMap->camera_x() * ONE_PIXEL - (bro->body.posX - 120 * ONE_PIXEL);
    dy = gWorld->battleMap->camera_y() * ONE_PIXEL - (bro->body.posY - 160 * ONE_PIXEL);
    dh = 56 * ONE_PIXEL - bro->body.posZ;
    bro->body.work[0] = jump_velocity(&vx, &vy, &vh, dx, dy, dh, dh + 30 * ONE_PIXEL, 0xA00, 0x100, NULL);

    bro->body.dx = vx;
    bro->body.dy = vy;
    bro->body.dh = vh;
    bro->body.targetX = dx + bro->body.posX;
    bro->body.targetY = dy + bro->body.posY;
    bro->body.targetZ = dh + bro->body.posZ;

    bro->body.noShadow = 1;

    bro->body.sprite->prio0 = 0;
    bro->body.sprite->prio1 = 0;
    bro->body.sprite->prio2 = 0;
    bro->body.sprite->prio3 = 0;

    bro_pose(bro, WIN_SPIN);
    owner->fn = level_up_bro_lands;

    stats = &gParty->bros[index];
    levelCount = stats->level + 1;
    hpGain = 0;
    powGain = 0;
    defGain = 0;

    speedGain = 0;
    stacheGain = 0;
    bpGain = 0;

    for (i = 0; i < levelCount; i++)
    {
        hpGain += gLevelExpTable[index][i].inc[LEVEL_HP];
        bpGain += gLevelExpTable[index][i].inc[LEVEL_BP];
        powGain += gLevelExpTable[index][i].inc[LEVEL_POW];
        defGain += gLevelExpTable[index][i].inc[LEVEL_DEF];
        speedGain += gLevelExpTable[index][i].inc[LEVEL_SPEED];
        stacheGain += gLevelExpTable[index][i].inc[LEVEL_STACHE];
    }

    gWorkBuf->gains.stat.hp = hpGain;
    gWorkBuf->gains.stat.bp = bpGain;
    gWorkBuf->gains.stat.pow = powGain;
    gWorkBuf->gains.stat.def = defGain;
    gWorkBuf->gains.stat.speed = speedGain;
    gWorkBuf->gains.stat.stache = stacheGain;

    gWorkBuf->before.stats.stat.hp = stats->maxHpBase;
    gWorkBuf->before.stats.stat.bp = stats->maxBpBase;
    gWorkBuf->before.stats.stat.pow = stats->powBase;
    gWorkBuf->before.stats.stat.def = stats->defBase;
    gWorkBuf->before.stats.stat.speed = stats->speedBase;
    gWorkBuf->before.stats.stat.stache = stats->stacheBase;

    owner->step = index;
}

/* Draws the number of the level. */
static void level_number_draw(struct TaskNode *owner)
{
    draw_digits_mario(owner->index, owner->x + 8, owner->y - 8, 0);
}

/* Draws the level. While the timer runs, the new number is also shown at four times its size (two affine
 * sprites) in the middle; then it shrinks into place. */
static void level_number_draw_big(struct TaskNode *obj)
{
    s32 affineIndex;
    struct OamAffineParams *affine;
    u16 *oam;

    if (obj->timer == 0)
    {
        level_number_draw(obj);
    }
    else if (--obj->timer != 0)
    {
        affineIndex = gWorld->affineNext--;
        affine = (struct OamAffineParams *)gSys.oam[gSys.oamBank] + affineIndex;

        /* 4x zoom */
        affine->pa = 64;
        affine->pb = 0;
        affine->pc = 0;
        affine->pd = 64;

        /* two affine, double-size 32x32 objects sharing the affine slot */
        oam = gSys.oamCur;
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

/* The big number shrinks and moves to its place, where it replaces the old one. */
static void level_number_shrink(struct TaskNode *obj)
{
    s32 affineIndex;
    struct OamAffineParams *affine;
    s32 x;
    s32 y;
    u16 *oam;

    obj->timer -= 19;
    if (obj->timer <= 0)
    {
        obj->index = (u32)obj->obj;
        if (obj->index == 16)
            obj->x += 4;

        obj->timer = 0;
        obj->fn = level_number_draw;
        obj->fn(obj);
    }
    else
    {
        affineIndex = gWorld->affineNext--;
        affine = (struct OamAffineParams *)gSys.oam[gSys.oamBank] + affineIndex;
        affine->pa = 0x100 - obj->timer;
        affine->pb = 0;
        affine->pc = 0;
        affine->pd = 0x100 - obj->timer;

        x = obj->x;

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

        y = obj->y + DIV(((68 - obj->y) * obj->timer) << 8, ((256 - obj->timer) * 3) << 8);

        /* two affine, double-size 32x32 objects sharing the affine slot */
        oam = gSys.oamCur;
        oam[0] = oam[4] = OAM_Y(y - 32) | OAM_AFFINE_DOUBLE;
        oam[1] = oam[5] = OAM_X(x - 32) | OAM_MATRIX(affineIndex) | OAM_SIZE(2);
        oam[2] = OAM_PALETTE(11) | 0x390;
        oam[6] = OAM_PALETTE(11) | 0x3A0;
        gSys.oamCur = oam + 8;
        level_number_draw(obj);
    }
}

/* The bro lands in the middle. The signs with his name and "level up" and the number of his level appear. */
static void level_up_bro_lands(struct TaskNode *owner)
{
    struct ActorPart *bro;
    struct Sprite *sign;

    bro = owner->data;
    bro->body.dh += bro->body.work[0];
    bro->body.posX += bro->body.dx;
    bro->body.posY += bro->body.dy;

    bro->body.posZ += bro->body.dh;
    if (bro->body.dh <= 0 && bro->body.targetZ >= bro->body.posZ)
    {
        bro->body.posX = bro->body.targetX;
        bro->body.posY = bro->body.targetY;
        bro->body.posZ = bro->body.targetZ;
        bro_pose(bro, WIN_LAND);
        bro->body.sprite->endMode = ANIM_HOLD_LAST;

        sign = sprite_create(SPRITE_LEVEL_UP, bro->id != PART_ID_MARIO, 0, 1);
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
        gWorld->levelNumber = level_number_add(bro->level);

        owner->fn = level_up_raise_level;
    }
}

/* After the pause the bro gets the next level and its gains (up to STAT_MAX), as long as it is not the last
 * one and his EXP are enough. Then tasks animate the "level up" sign and change the number. */
static void level_up_raise_level(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        s32 index = owner->x;
        struct BroStats *hero = &gParty->bros[index];
        u8 level = hero->level;
        const struct LevelExp *levelRec = &gLevelExpTable[index][level];
        const struct LevelExp *prevRec = levelRec - 1;
        s32 newLevel = level;
        s32 hp = gWorkBuf->before.stats.stat.hp;
        s32 bp = gWorkBuf->before.stats.stat.bp;
        s32 pow = gWorkBuf->before.stats.stat.pow;
        s32 def = gWorkBuf->before.stats.stat.def;
        s32 speed = gWorkBuf->before.stats.stat.speed;
        s32 stache = gWorkBuf->before.stats.stat.stache;
        u32 threshold = prevRec->exp;
        struct TaskNode *task;

        if (threshold <= hero->exp && (newLevel == 1 || (levelRec - 2)->exp <= threshold))
        {
            prevRec = levelRec;
            newLevel++;
            hp += prevRec->inc[LEVEL_HP];
            bp += prevRec->inc[LEVEL_BP];
            pow += prevRec->inc[LEVEL_POW];
            def += prevRec->inc[LEVEL_DEF];
            speed += prevRec->inc[LEVEL_SPEED];
            stache += prevRec->inc[LEVEL_STACHE];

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

        hero->level = newLevel;
        gWorkBuf->after.stat.hp = hp;
        gWorkBuf->after.stat.bp = bp;
        gWorkBuf->after.stat.pow = pow;
        gWorkBuf->after.stat.def = def;
        gWorkBuf->after.stat.speed = speed;
        gWorkBuf->after.stat.stache = stache;
        task = late_task_add(level_up_banner_anim, gWorld->levelUpSign);
        task->timer = 70;

        if (index != 0)
            play_sound(SE_LUIGI_LEVEL_UP, -1);
        else
            play_sound(SE_MARIO_LEVEL_UP, -1);

        task = late_task_add(level_up_new_number, NULL);
        task->x = owner->x;
        task->data = owner->data;
        task->timer = 30;
        owner->timer = 150;

        owner->fn = level_up_slide_start;
    }
}

/* After a pause everything starts to move to the left, 3 pixels a frame. */
static void level_up_slide_start(struct TaskNode *owner)
{
    if (owner->timer > 0)
    {
        owner->timer--;
    }
    else
    {
        struct ActorPart *bro;

        owner->timer = 64;
        bro = owner->data;
        bro->body.posX -= 3 * ONE_PIXEL;
        gWorld->nameSign->x -= 3;
        gWorld->levelNumber->x -= 3;
        gWorld->levelUpSign->x -= 3;
        owner->timer -= 3;

        owner->fn = level_up_slide_left;
    }
}

/* Moves the bro, the signs, the number and BG3 to the left. Once they are there, the six stats appear at the
 * right, which count up one after the other. */
static void level_up_slide_left(struct TaskNode *owner)
{
    struct ActorPart *bro = owner->data;
    s32 overshoot;
    s32 i;
    s32 gain_x;
    s32 stat_x;
    s32 row_y;
    s32 row_y2;
    s32 width;

    bro->body.posX += -3 * ONE_PIXEL;
    gWorld->nameSign->x -= 3;
    gWorld->levelNumber->x -= 3;
    gWorld->levelUpSign->x -= 3;
    REG_BUF_BG3HOFS += 3;
    owner->timer -= 3;
    overshoot = owner->timer - 24;
    if (overshoot > 0)
        return;

    if (overshoot != 0)
    {
        bro->body.posX -= overshoot * ONE_PIXEL;
        gWorld->nameSign->x -= overshoot;
        gWorld->levelNumber->x -= overshoot;
        gWorld->levelUpSign->x -= overshoot;
        REG_BUF_BG3HOFS += overshoot;
        owner->timer -= overshoot;
    }

    owner->timer = 0;
    REG_BUF_BG3HOFS = 0;
    gWorld->tileWindow->clear_rect(1, 8, 4, 14, 13);

    if (bro->id == PART_ID_MARIO)
    {
        gWorld->tileWindow->copy_rect(
            1, 3, 4, 14, 13,
            (u16 *)(gBattlePictures + ((u32 *)gBattlePictures)[gBattlePictureIds[PICTURE_MARIO]]),
            TILEMAP_PALETTE(8));
    }
    else
    {
        gWorld->tileWindow->copy_rect(
            1, 3, 4, 14, 13,
            (u16 *)(gBattlePictures + ((u32 *)gBattlePictures)[gBattlePictureIds[PICTURE_LUIGI]]),
            TILEMAP_PALETTE(8));
    }

    width = 168;
    i = 0;
    gain_x = 42;

    stat_x = 40;
    row_y = 93;
    row_y2 = 32;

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
static void level_up_show_stats(struct TaskNode *owner)
{
    REG_BUF_BG3HOFS = 0;
    gWorld->tileWindow->copy_rect(
        0, 12, 5, 6, 12,
        (u16 *)(gBattlePictures + ((u32 *)gBattlePictures)[gBattlePictureIds[PICTURE_STAT_BARS]]),
        TILEMAP_PALETTE(9) | 512);
    gWorld->levelUpBorder = task_list_add(&gWorld->lateTasks, level_up_border_start);
    owner->fn = level_up_count_stats;
    play_sound(SE_STATS_COUNT, -1);
}

/* Draws the rope the bonus cursor hangs on: seven links between the top and the cursor. */
static void bonus_cursor_draw_rope(struct TaskNode *owner)
{
    struct Sprite *sprite;
    u16 *oam;
    s32 x;
    s32 y;
    s32 rowLen;
    s32 i;

    if (gWorld->cursor == NULL)
    {
        owner->fn = NULL;
        return;
    }

    sprite = owner->obj;
    x = OAM_X(sprite->x - 4);
    rowLen = sprite->y - owner->y - 18;

    if (sprite->anim == LEVEL_UP_CURSOR_TURNS)
        rowLen = sprite->y - owner->y - 14;

    oam = gSys.oamCur;
    for (i = 0; i < 7; i++)
    {
        y = owner->y + DIV(i * rowLen, 6);
        oam[0] = OAM_Y(y) | OAM_TALL;
        oam[1] = x;
        oam[2] = OAM_PALETTE(11) | 0xA5;
        oam += 4;
    }

    gSys.oamCur = oam;
}

/* The stats count up; the bar of each lights up when its number starts. A skips to the end of the count,
 * another A ends it. Then the bros's stats are stored and the cursor for the bonus comes in. */
static void level_up_count_stats(struct TaskNode *owner)
{
    s32 i;
    u16 timer;

    for (i = 0; i < 6; i++)
    {
        if (gWorld->resultCounts[i]->gain->until == owner->timer + 1)
            gWorld->tileWindow->copy_rect(
                0, 12, 5 + i * 2, 6, 2,
                (u16 *)(gBattlePictures + ((u32 *)gBattlePictures)[gBattlePictureIds[PICTURE_STAT_BARS]]) +
                    i * 64,
                TILEMAP_PALETTE(8) | 512);
    }

    timer = owner->timer;
    if (owner->timer <= 91)
    {
        owner->timer = timer + 1;

        if (gSys.keys[1].pressed & A_BUTTON)
        {
            owner->timer = 92;

            gWorld->tileWindow->copy_rect(
                0, 12, 5, 6, 12,
                (u16 *)(gBattlePictures + ((u32 *)gBattlePictures)[gBattlePictureIds[PICTURE_STAT_BARS]]),
                TILEMAP_PALETTE(8) | 512);
        }
    }
    else if (owner->timer == 92)
    {
        sound_stop_song(SE_STATS_COUNT);
        if (gSys.keys[1].pressed & A_BUTTON)
        {
            play_sound(SE_COUNT, -1);
            owner->timer++;
        }
    }
    else if (owner->timer <= 164)
    {
        owner->timer = timer + 1;
        if (gSys.keys[1].pressed & A_BUTTON)
            owner->timer = 165;
    }
    else
    {
        s32 index = owner->x;
        struct BroStats *hero = &gParty->bros[index];
        struct Actor *lakitu;
        struct Actor *cursor;
        struct Sprite *sprite;
        s16 rowY;
        struct TaskNode *task;
        struct ActorPart *bro;

        hero->maxHpBase = gWorkBuf->after.stat.hp;
        hero->maxBpBase = gWorkBuf->after.stat.bp;
        hero->powBase = gWorkBuf->after.stat.pow;
        hero->defBase = gWorkBuf->after.stat.def;
        hero->speedBase = gWorkBuf->after.stat.speed;
        hero->stacheBase = gWorkBuf->after.stat.stache;

        lakitu = actor_spawn(NULL, SPRITE_LEVEL_UP_LAKITU, gWorld->battleMap->camera_x() + 260,
                             gWorld->battleMap->camera_y() + 160, 132, 1, 1);
        gWorld->lakitu = lakitu;

        lakitu->sprite->prio0 = 0;
        lakitu->sprite->prio1 = 0;
        lakitu->sprite->prio2 = 0;
        lakitu->sprite->prio3 = 0;

        lakitu->noContact = 1;
        lakitu->side = SIDE_OUT;
        gWorld->active = NULL;

        cursor_place(lakitu->baseX / ONE_PIXEL, lakitu->baseY / ONE_PIXEL,
                     112 - gWorld->battleMap->camera_y(), LEVEL_UP_CURSOR_COMES, SPRITE_LEVEL_UP);
        cursor = gWorld->cursor;
        rowY = 28;
        sprite = cursor->sprite;
        task = task_list_add(&gWorld->drawTasks, bonus_cursor_draw_rope);
        task->y = rowY;
        task->obj = sprite;
        lakitu->side = SIDE_OUT;

        bro = owner->data;
        sound_stop_song(SE_COUNT);
        bro_pose(bro, WIN_WAIT);
        owner->fn = bonus_cursor_slide_in;
        play_sound(SE_BONUS_CURSOR, -1);
    }
}

/* Lakitu brings the cursor for the bonus on his rope. They come in from the right, a pixel a frame, up to x
 * 208. */
static void bonus_cursor_slide_in(struct TaskNode *owner)
{
    struct Actor *lakitu = gWorld->lakitu;
    struct Actor *cursor = gWorld->cursor;
    s32 screenX;
    s32 screenY;
    s32 screenZ;

    cursor->posX = lakitu->posX -= ONE_PIXEL;
    screenX = lakitu->posX / ONE_PIXEL;
    screenY = 0;
    screenZ = 0;

    gWorld->battleMap->world_to_screen(&screenX, &screenY, &screenZ, 0);
    if (screenX <= 208)
    {
        cursor->posX = lakitu->posX = gWorld->battleMap->camera_x() * ONE_PIXEL + 208 * ONE_PIXEL;
        sprite_set_action(cursor, LEVEL_UP_CURSOR_TURNS, SAME_SPRITE, 0);
        gWorld->commandCursor = 0;

        owner->fn = bonus_cursor_ready;
    }
}

/* Once the cursor has turned, it points at the row. */
static void bonus_cursor_ready(struct TaskNode *owner)
{
    struct Actor *cursor = gWorld->cursor;

    if (cursor->sprite->animDone)
    {
        sprite_set_action(cursor, LEVEL_UP_CURSOR_POINTS, SAME_SPRITE, 0);
        cursor->sprite->animSpeed = 16;
        owner->fn = bonus_choose_stat;
    }
}

/* Choosing the stat that gets the bonus: Up and Down move the cursor, which wraps around, A grabs the row. */
static void bonus_choose_stat(struct TaskNode *owner)
{
    struct Actor *cursor = gWorld->cursor;
    struct Actor *lakitu = gWorld->lakitu;
    s32 row = gWorld->commandCursor & CURSOR_ENTRY;

    if (gSys.keys[1].fired & DPAD_UP)
    {
        play_sound(SE_MENU_MOVE, -1);
        row--;
    }

    if (gSys.keys[1].fired & DPAD_DOWN)
    {
        play_sound(SE_MENU_MOVE, -1);
        row++;
    }

    if (row < 0)
    {
        row = 5;
        cursor_set_position(cursor->baseX / ONE_PIXEL, cursor->baseY / ONE_PIXEL,
                            32 - gWorld->battleMap->camera_y());
    }

    if (row > 5)
    {
        row = 0;
        cursor_set_position(cursor->baseX / ONE_PIXEL, cursor->baseY / ONE_PIXEL,
                            112 - gWorld->battleMap->camera_y());
    }

    if (row != gWorld->commandCursor)
    {
        s32 z;
        s32 x;
        s32 y;
        s32 cameraY;
        s32 rowY;

        /* the cursor slides to the new row, 16 pixels per row from y 48 */
        gWorld->commandCursor = row;
        cameraY = gWorld->battleMap->camera_y();
        rowY = row << 4;
        rowY += 48;
        z = 160 - (cameraY + rowY);
        x = cursor->baseX / ONE_PIXEL;
        y = cursor->baseY / ONE_PIXEL;
        cursor_place(x, y, z, LEVEL_UP_CURSOR_POINTS, SPRITE_BATTLE_ICONS);
    }

    if (gSys.keys[1].pressed & DPAD_UP)
        sprite_set_action(lakitu, LAKITU_PULL_UP, SAME_SPRITE, 0);
    else if (gSys.keys[1].pressed & DPAD_DOWN)
        sprite_set_action(lakitu, LAKITU_LET_DOWN, SAME_SPRITE, 0);
    else if (gSys.keys[1].released & (DPAD_UP | DPAD_DOWN))
        sprite_set_action(lakitu, LAKITU_WAIT, SAME_SPRITE, 0);

    if (gSys.keys[1].pressed & A_BUTTON)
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
static void bonus_digits_roll(u8 *digits, u32 level, u16 *statList, u16 *gains, u32 stat, s32 hero)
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

    st = stats;
    fGain = gain;
    acc = fGain * 0.75 * 256.0;
    fScale = classScale * ((s32)level + gain);
    st[0] = acc + (s32)(fScale * 0.25);
    st[1] = (s32)(fGain * 0.5 * 256.0) + (s32)(fScale * 0.5);
    st[2] = (s32)(fGain * 0.25 * 256.0) + (s32)(fScale * 0.75);

    for (j = 0; j < 3; j++)
    {
        if ((value << 8) < stats[j])
            break;
    }

    quotient = (s32)(level << 8) / 5;
    if (quotient < 256)
        quotient = 0x100;
    scale = (scale * quotient) / 256;

    if (j == 1)
        scale = (((scale - 0x100) * 2) / 3) + 0x100;
    if (j == 2)
        scale = ((scale - 0x100) / 3) + 0x100;
    if (j == 3)
        scale = 0x100;

    pick = rand_below(4, mt19937_next()) * 5;
    for (i = 0; i < 5; i++)
    {
        digits[i] = (table[j][pick + i] * scale) / 1024 + 1;
        if (digits[i] > (s32)level / 10 + 3 || digits[i] > 5)
        {
            adjusted++;
            if (digits[i] > (s32)level / 10 + 3)
                digits[i] = (s32)level / 10 + 3;
            if (digits[i] > 5)
                digits[i] = 5;
        }
    }

    prev = pick;
    pick = rand_below(4, mt19937_next()) * 5;
    if (prev == pick)
        pick = rand_below(4, mt19937_next()) * 5;

    for (i = 0; i < 5; i++)
    {
        digits[5 + i] = (table[j][pick + i] * scale) / 1024 + 1;
        if (digits[5 + i] > (s32)level / 10 + 3 || digits[5 + i] > 5)
        {
            adjusted++;
            if (digits[5 + i] > (s32)level / 10 + 3)
                digits[5 + i] = (s32)level / 10 + 3;
            if (digits[5 + i] > 5)
                digits[5 + i] = 5;
        }
    }

    if (adjusted > 3)
    {
        adjusted /= 2;
        if (adjusted > 0)
        {
            limit = (s32)level / 10 + 3;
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
static void bonus_roulette_start(struct TaskNode *owner)
{
    struct Actor *cursor = gWorld->cursor;

    if (cursor->sprite->animDone)
    {
        s32 index = owner->x;
        struct BroStats *hero = &gParty->bros[index];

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
static u32 bonus_roulette_draw(struct TaskNode *owner, s32 framesPerDigit)
{
    u32 frame;
    s32 digit;
    u32 prevBcd;
    u32 angle;
    u32 rowY;

    frame = owner->timer & ROULETTE_FRAME_MASK;
    digit = owner->timer >> ROULETTE_DIGIT_SHIFT;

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

    rowY = (gWorld->commandCursor * 2 + 5) * 8;

    /* roll progress: 0..63 is a quarter turn of the sine table */
    angle = DIV(frame << 6, framesPerDigit);
    draw_big_number_rolling(owner->index, prevBcd, number_right_edge(owner->index, 184), rowY, angle);
    return frame | digit << ROULETTE_DIGIT_SHIFT;
}

/* The roulette runs, 3 frames per number, until A stops it. B goes back to choosing the stat. */
static void bonus_roulette_run(struct TaskNode *owner)
{
    struct Actor *cursor;

    owner->timer = bonus_roulette_draw(owner, 3);
    cursor = gWorld->cursor;

    if (gSys.keys[1].pressed & A_BUTTON)
    {
        owner->y = 1;
        play_sound(SE_MENU_CONFIRM, -1);
        owner->fn = bonus_roulette_slow_down;
    }
    else if (gSys.keys[1].pressed & B_BUTTON)
    {
        sprite_set_action(cursor, LEVEL_UP_CURSOR_GRABS, SAME_SPRITE, 11);
        cursor->sprite->animSpeed = -16;
        play_sound(SE_MENU_BACK, -1);
        owner->fn = bonus_cursor_ready;
        sound_stop_song(SE_BONUS_ROULETTE);
    }
}

/* The roulette gets slower with every number (owner->y) and stops after the eighth. */
static void bonus_roulette_slow_down(struct TaskNode *owner)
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
static void bonus_roulette_stop(struct TaskNode *owner)
{
    s32 rowY = (gWorld->commandCursor * 2 + 5) * 8;
    s32 value = owner->index;
    s32 rightEdge = number_right_edge(value, 184);
    struct Sprite *sprite;

    draw_big_digits_mario(value, rightEdge, rowY, 0);

    if (++owner->timer > 9)
    {
        sprite = sprite_create(SPRITE_LEVEL_UP, LEVEL_UP_BURST, 0, 1);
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
static void bonus_burst_wait(struct TaskNode *owner)
{
    s32 rowY = (gWorld->commandCursor << 4) + 40;
    s32 number = owner->index;
    s32 rightX = number_right_edge(number, 184);
    struct Sprite *sprite;

    draw_big_digits_mario(number, rightX, rowY, 0);
    sprite = owner->obj;
    if (sprite->animDone)
    {
        hidden_sprite_release(sprite);
        owner->timer = 0;
        owner->fn = bonus_show_points;
    }
}

/* Shows the number for ten more frames, then the cursor leaves. */
static void bonus_show_points(struct TaskNode *owner)
{
    s32 row_y = (gWorld->commandCursor << 4) + 40;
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

/* The points of the bonus (decimal digits in owner->index) stand beside the row for ten frames, then they are
 * added to the bro's stat, and the row counts up. */
static void bonus_add_points(struct TaskNode *owner)
{
    u8 statRow = gWorld->commandCursor;
    s32 rowY = (statRow * 2 + 5) * 8;
    s32 points = owner->index;
    s32 rightEdge = number_right_edge(points, 184);

    draw_big_digits_mario(points, rightEdge, rowY, 0);

    if (++owner->timer > 9)
    {
        struct ResultCount *entry;
        struct BroStats *hero;

        owner->index = (owner->index & 0xF) + (owner->index >> 4) * 10;
        gWorld->resultCounts[statRow]->fn = NULL;
        entry = result_count_add(owner, owner->index, gWorkBuf->after.list[statRow], LIMIT_3_DIGITS, 0, 0, 32,
                                 12, (owner->index <= 9) ? 188 : 192, rowY, 168, (statRow << 4) + 42, 168);
        gWorld->resultCounts[statRow] = entry;
        hero = &gParty->bros[owner->x];

        switch (gWorld->commandCursor)
        {
        case BONUS_HP:
            hero->maxHpBase += owner->index;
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
static void bonus_count_up(struct TaskNode *owner)
{
    struct ActorPart *bro;

    if (owner->timer <= 43)
    {
        if (owner->timer == 32)
            play_sound(SE_COUNT, -1);
        owner->timer++;
    }
    else
    {
        sound_stop_song(SE_COUNT);
        bro = owner->data;
        bro_pose(bro, WIN_POSE_LEVEL);
        bro->body.sprite->endMode = ANIM_HOLD_LAST;
        owner->fn = level_up_wait_pose;
    }
}

/* Waits for the end of the bro's pose. */
static void level_up_wait_pose(struct TaskNode *owner)
{
    struct ActorPart *bro = owner->data;

    if (bro->body.sprite->animDone)
        owner->fn = level_up_wait_key;
}

/* A ends the level up: the bro's stats are worked out anew, and the next level up starts, of the same bro at
 * once, of the other one after this one has gone back. Without another one the battle ends. */
static void level_up_wait_key(struct TaskNode *owner)
{
    struct BroStats *stats;
    struct ActorPart *bro;
    struct TaskNode *task;
    s32 index;

    if ((gSys.keys[1].pressed ^ A_BUTTON) & A_BUTTON)
        return;

    index = owner->x;
    stats = &gParty->bros[index];
    party_update_stats(index);
    bro = owner->data;
    bro->level = stats->level;

    level_up_find_bro(owner);
    if (owner->fn != battle_end_load_bros)
    {
        if (owner->data != bro)
        {
            task = task_list_add(&gWorld->lateTasks, level_up_bro_returns);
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
static void level_up_border_start(struct TaskNode *owner)
{
    gWorld->tileWindow->copy_rect(
        1, 0, 0, 30, 2,
        (u16 *)(gBattlePictures + ((u32 *)gBattlePictures)[gBattlePictureIds[PICTURE_BORDER]]),
        TILEMAP_PALETTE(8));
    gWorld->tileWindow->copy_rect(
        1, 0, 18, 30, 2,
        (u16 *)(gBattlePictures + ((u32 *)gBattlePictures)[gBattlePictureIds[PICTURE_BORDER]]),
        TILEMAP_PALETTE(8));
    owner->x = 0; /* border frame */
    owner->timer = 0;

    owner->fn = level_up_border_anim;
}

/* The border changes between its two frames every 13 frames. */
static void level_up_border_anim(struct TaskNode *owner)
{
    u16 timer = owner->timer;
    owner->timer = timer + 1;
    if (owner->timer > 12)
    {
        owner->timer = 0;
        owner->x = owner->x ^ 1;
        gWorld->tileWindow->copy_rect(
            1, 0, 0, 30, 2,
            (u16 *)(gBattlePictures + ((u32 *)gBattlePictures)[gBattlePictureIds[PICTURE_BORDER]]) +
                owner->x * 2,
            TILEMAP_PALETTE(8));
        gWorld->tileWindow->copy_rect(
            1, 0, 18, 30, 2,
            (u16 *)(gBattlePictures + ((u32 *)gBattlePictures)[gBattlePictureIds[PICTURE_BORDER]]) +
                owner->x * 2,
            TILEMAP_PALETTE(8));
    }
}

/* The bro goes back to his place, 4 pixels a frame. */
static void level_up_bro_returns(struct TaskNode *owner)
{
    struct ActorPart *obj;
    s16 stepX;
    s16 stepY;
    s16 stepH;

    obj = owner->data;
    if (set_velocity_3d(&stepX, &stepY, &stepH, obj->homeX - obj->body.posX, obj->homeY - obj->body.posY,
                        obj->homeZ - obj->body.posZ, 0x400) > 0x480)
    {
        obj->body.posX += stepX;
        obj->body.posY += stepY;
        obj->body.posZ += stepH;
    }
    else
    {
        obj->body.sprite->prio0 = 2;
        obj->body.sprite->prio1 = 2;
        obj->body.sprite->prio2 = 2;
        obj->body.sprite->prio3 = 2;

        obj->body.posX = obj->homeX;
        obj->body.posY = obj->homeY;
        obj->body.posZ = obj->homeZ;

        owner->fn = NULL;
    }
}

/* After a pause the digits of the new level are copied to the tiles of the big number, and the stars
 * appear. */
static void level_up_new_number(struct TaskNode *owner)
{
    u32 digits;
    u8 *vram;
    s32 index;
    struct BroStats *hero;

    if (owner->timer > 0)
    {
        owner->timer--;
    }
    else
    {
        index = owner->x;
        hero = &gParty->bros[index];
        digits = to_bcd(hero->level);
        gWorld->levelNumber->obj = (void *)digits;
        gWorld->levelNumber->timer = 30;
        vram = (u8 *)OBJ_VRAM;
        gMemFill(0, vram + 912 * TILE_SIZE_4BPP, 32 * TILE_SIZE_4BPP);

        MEM_COPY(vram + ((digits & 0xF) * 2 + 73) * TILE_SIZE_4BPP, vram + 918 * TILE_SIZE_4BPP,
                 TILE_SIZE_4BPP);
        MEM_COPY(vram + ((digits & 0xF) * 2 + 74) * TILE_SIZE_4BPP, vram + 922 * TILE_SIZE_4BPP,
                 TILE_SIZE_4BPP);

        digits >>= 4;
        if (digits != 0)
        {
            MEM_COPY(vram + ((digits & 0xF) * 2 + 73) * TILE_SIZE_4BPP, vram + 933 * TILE_SIZE_4BPP,
                     TILE_SIZE_4BPP);
            MEM_COPY(vram + ((digits & 0xF) * 2 + 74) * TILE_SIZE_4BPP, vram + 937 * TILE_SIZE_4BPP,
                     TILE_SIZE_4BPP);
        }

        owner->fn = level_up_ring_start;
    }
}

/* Shows the big picture of the bro and lets a ring of twelve stars burst from the middle. */
static void level_up_ring_start(struct TaskNode *owner)
{
    struct ActorPart *bro;
    struct Actor *orbit;
    struct SpriteNode *node;
    s32 i;
    u32 angle;
    s32 x;
    s32 y;

    if (gWorld->levelNumber->timer > 0)
        return;

    bro = owner->data;
    if (bro->id == PART_ID_MARIO)
    {
        gWorld->tileWindow->copy_rect(
            1, 8, 4, 14, 13,
            (u16 *)(gBattlePictures + ((u32 *)gBattlePictures)[gBattlePictureIds[PICTURE_MARIO]]),
            TILEMAP_PALETTE(8));
    }
    else
    {
        gWorld->tileWindow->copy_rect(
            1, 8, 4, 14, 13,
            (u16 *)(gBattlePictures + ((u32 *)gBattlePictures)[gBattlePictureIds[PICTURE_LUIGI]]),
            TILEMAP_PALETTE(8));
    }

    x = gWorld->battleMap->camera_x() + 120;
    y = gWorld->battleMap->camera_y() + 160;

    orbit = actor_spawn(NULL, SPRITE_LEVEL_UP, x, y, 80, 0, 1);
    sprite_set_action(orbit, LEVEL_UP_STAR, SAME_SPRITE, 0);

    orbit->sprite->prio0 = 0;
    orbit->sprite->prio1 = 0;
    orbit->sprite->prio2 = 0;
    orbit->sprite->prio3 = 0;

    orbit->work[CIRCLE_RADIUS] = 48;
    orbit->posX += gCosineTable[0] / 64 * orbit->work[CIRCLE_RADIUS];
    orbit->posZ += gSineTable[0] / 64 * orbit->work[CIRCLE_RADIUS];

    orbit->node = draw_node_take();
    orbit->node->sprite = orbit->sprite;
    orbit->node->chain = (struct SpriteNode *)&orbit->nodes;

    for (i = 1; i < 12; i++)
    {
        angle = DIV(i << 8, 12);
        node = sprite_node_alloc(orbit->baseX + gCosineTable[angle & 0xFF] / 64 * orbit->work[CIRCLE_RADIUS],
                                 orbit->baseY,
                                 orbit->baseZ + gSineTable[angle & 0xFF] / 64 * orbit->work[CIRCLE_RADIUS]);
        node->next = orbit->nodes;
        orbit->nodes = node;
    }

    gWorld->ringObj = orbit;
    owner->fn = level_up_ring_grow;
    play_sound(SE_LEVEL_UP_STARS, -1);
}

/* The ring grows by 6 pixels a frame until it has left the screen. */
static void level_up_ring_grow(struct TaskNode *owner)
{
    struct Actor *chain;
    struct SpriteNode *node;
    s32 *scale;
    s32 i;
    u32 angle;
    s32 centerX;

    chain = gWorld->ringObj;
    chain->work[CIRCLE_RADIUS] += 6;

    for (node = (struct SpriteNode *)&chain->nodes, i = 0; i < 12; i++)
    {
        angle = DIV(i << 8, 12);
        scale = &chain->work[CIRCLE_RADIUS];
        centerX = gWorld->battleMap->camera_x() * ONE_PIXEL + SCREEN_WIDTH / 2 * ONE_PIXEL;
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

/* The battle bros take over the stats from the party data, which the level-up screen may have changed. */
void battle_end_load_bros(struct TaskNode *owner)
{
    struct ActorPart *bro;

    bro = gWorld->heroes[0];

    /* The bro takes over his stats from the party data. */
    struct BroStats *stats = gParty->bros - bro->id - 1;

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

    bro = gWorld->heroes[1];
    if (bro != NULL)
    {
        struct BroStats *stats = gParty->bros - bro->id - 1;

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

    battle_raise_events_and_pause(BATTLE_EVENT_CLOSED);
    owner->timer = 1;
    owner->fn = battle_end_finish;
}

/* Waits until the battle's script is over and the screen dark. A lost battle shows the game over scene first;
 * then HP and BP are written back and the battle ends. */
static void battle_end_finish(struct TaskNode *owner)
{
    s32 index;
    struct BroStats *stats;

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
            music_stop(1);

            index = ~gWorld->heroes[0]->id;
            stats = &gParty->bros[index];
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

            gbplayer_link_close();
            owner->fn = NULL;
        }
    }
}

/* After a pause the "level up" sign, back in its place, plays its animation once. */
static void level_up_banner_anim(struct TaskNode *owner)
{
    struct Sprite *sprite = owner->obj;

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
static void level_up_darken(struct TaskNode *owner)
{
    if (gWorld->fader->fade_state() != PALETTE_FADES_IN)
    {
        struct ActorPart *target = owner->data;
        struct ActorPart *cand;

        hp_panels_close();
        cand = other_active_hero(target);
        if (cand != NULL)
            battle_fade_start(PALETTE_FADE_OUT, RGB_BLACK, 32, 0, cand->body.sprite->palMask);

        owner->timer = 12;
        owner->fn = level_up_hold_dark;
    }
}

/* Keeps the screen as dark as it is then. */
static void level_up_hold_dark(struct TaskNode *owner)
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
static void bonus_cursor_slide_out(struct TaskNode *owner)
{
    struct Actor *lakitu = gWorld->lakitu;
    struct Actor *cursor = gWorld->cursor;
    s32 screenX;
    s32 screenY;
    s32 screenZ;

    cursor->posX = lakitu->posX += 3 * ONE_PIXEL;
    screenX = lakitu->posX / ONE_PIXEL;
    screenY = 0;
    screenZ = 0;

    gWorld->battleMap->world_to_screen(&screenX, &screenY, &screenZ, 0);
    if (screenX > 259)
    {
        cursor_release();
        actor_release(lakitu);
        gWorld->lakitu = NULL;
        owner->fn = NULL;
    }
}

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
    u8 index;

    do
    {
        index = gWorld->hintTextIndex;
        text = gWorld->hintTexts[index];

        if (index == 2)
            gWorld->hintTextIndex = 0;
        else
            gWorld->hintTextIndex = index + 1;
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
    s32 i;

    if (gWorld->blockingTasks != NULL)
        return false;
    if (gWorld->modelTasks != NULL)
        return false;
    if (gWorld->popupBusy)
    {
        gWorld->popupBusy = 0;
        return false;
    }

    for (i = 0; i < 8; i++)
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

    if (gWorld->iconCount > 3)
    {
        return;
    }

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
    u16 *dst;
    s32 i;
    s32 count;
    u32 icon;

    dst = gSys.oamCur;
    count = gWorld->iconCount;
    for (i = 0; i < count; i++)
    {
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

/* The first bro has an idea. */
static void hint_scene_notice(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else if (!is_unpacking())
    {
        struct Actor *hero = &gWorld->slots[gWorld->soloCount + SLOT_MARIO]->body;
        struct Sprite *emote;

        sprite_set_action(hero, HINT_THINK, gWorld->soloCount ? SPRITE_LUIGI_HINT : SPRITE_MARIO_HINT, 0);
        emote = sprite_create(SPRITE_EMOTE, EMOTE_IDEA, 2, 0);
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
static void hint_scene_other_turns(struct TaskNode *owner)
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
static void hint_scene_other_asks(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        struct Actor *hero = &gWorld->slots[gWorld->brosCount + SLOT_MARIO]->body;
        struct Sprite *emote = owner->obj;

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
static void hint_scene_tell(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        struct Actor *body = &gWorld->slots[gWorld->soloCount + SLOT_MARIO]->body;
        struct Sprite *emote = owner->obj;

        sprite_set_action(body, HINT_TELL, SAME_SPRITE, 0);
        body->sprite->endMode = ANIM_HOLD_LAST;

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

        sprite_set_anim(emote, WORD_ADVANCE_PICTURE, -1, NULL, 0);
        sprite_show(emote);

        emote->x = body->baseX / ONE_PIXEL;
        emote->y = (body->baseY - body->baseZ) / 256 + body->ofsY - body->ofsZ;
        emote->endMode = ANIM_HOLD_LAST;

        play_sound(SE_ADVANCE, -1);
        owner->timer = 64;
        owner->fn = hint_scene_told;
        owner->fn(owner);
    }
}

/* The other bro does not get it at once. */
static void hint_scene_other_wonders(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        struct Actor *hero = &gWorld->slots[gWorld->brosCount + SLOT_MARIO]->body;
        struct Sprite *emote = owner->obj;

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
static void hint_scene_other_gets_it(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        struct Actor *hero;

        hidden_sprite_release(owner->obj);
        hero = &gWorld->slots[gWorld->brosCount + SLOT_MARIO]->body;
        sprite_set_action(hero, HINT_CHEER, gWorld->brosCount ? SPRITE_LUIGI_HINT : SPRITE_MARIO_HINT, 0);
        hero->sprite->endMode = ANIM_HOLD_LAST;

        owner->fn = hint_scene_cheer;
        play_sound(gWorld->brosCount ? SE_LUIGI_CHEERS : SE_MARIO_CHEERS, -1);
    }
}

/* Both are happy. */
static void hint_scene_cheer(struct TaskNode *owner)
{
    struct Actor *body;

    body = &gWorld->slots[gWorld->brosCount + SLOT_MARIO]->body;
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
static void hint_scene_end(struct TaskNode *owner)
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

/* Game over, second step: once the timer has run out and nothing else is busy, shows the "game over" sprite
 * of the language (SPRITE_GAME_OVER) just above the screen and darkens every palette except its own and those
 * of the fallen heroes, whose panels go. */
static void game_over_show_text(struct TaskNode *owner)
{
    s32 i;
    struct Sprite *menu;
    u32 heroMask;
    u32 menuMask;
    s32 objMask;
    u16 bgMask;

    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else if (!is_unpacking())
    {
        for (i = 0; i < 8; i++)
            gWorld->fader->anim_stop(i, 0);

        menu = sprite_create(SPRITE_GAME_OVER, gSys.lang, 0, 1);
        gWorld->nameSign = menu;
        sprite_show(menu);
        menu->x = 120;
        menu->y = -16; /* just above the screen, game_over_text_falls brings it down */
        menu->depth = 0;
        menu->hold = 1;

        bgMask = ALL_PALETTES;
        heroMask = gWorld->heroes[0]->body.sprite->palMask;
        menuMask = menu->palMask;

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
static void game_over_text_falls(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        struct Sprite *menu = gWorld->nameSign;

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
static void game_over_wipe_start(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        struct World *world = gWorld;
        struct Actor *pose;

        pose = &world->heroes[world->heroes[1] != NULL && world->koHero]->body;
        gWorkBuf->before.wipeCircle.x = pose->baseX / ONE_PIXEL;
        gWorkBuf->before.wipeCircle.y = (pose->baseY - pose->baseZ) / ONE_PIXEL - 8;
        gWorkBuf->before.wipeCircle.radius = 240;
        world->screenWipe = new (0, "WIPE", 0) WipeTask(
            7, "WIPE", WIPE_CIRCLE_CLOSE, 360, &gWorkBuf->before.wipeCircle, 0, 55, game_over_wipe_done);

        owner->fn = game_over_prepare_bg;
    }
}

/* Game over: the circle closes, each frame faster (step, 8.8 frames, grows by 0x19). When the timer runs out,
 * the fallen hero's voice is heard and the circle stops for a moment. */
static void game_over_wipe_close(struct TaskNode *owner)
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
void dodge_signs_show_attack(struct Actor *obj)
{
    gWorld->dodge = obj->attack->dodge;
    dodge_signs_update();
}

/* Adds one of the two items an enemy may drop: the first for certain (sure != 0), else the second when a roll
 * of 0-30 is below its weight plus bonus. */
static void reward_add_drop(const struct PartTemplate *tmpl, s32 bonus, s32 sure)
{
    u32 item;

    if (tmpl == NULL)
        return;

    if (sure == 0)
    {
        if (tmpl->dropWeight1 + bonus <= (s32)rand_below(31, mt19937_next()))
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
    s32 tier;

    tier = roll >= 0;
    if (roll > 91)
        tier++;
    if (roll > 97)
        tier++;
    reward_add(GOODS_ITEM << 7 | ITEM_MUSHROOM, tier);
}

/* The bros find out that their attack has an advanced form (hint_scene_*): the first bro (number soloCount)
 * tells the other (brosCount) about it. */
static void hint_scene_start(struct TaskNode *owner)
{
    s32 standingCode;

    load_sprite_tiles(SPRITE_MARIO_HINT);
    load_sprite_tiles(SPRITE_LUIGI_HINT);
    standingCode = gWorld->brosCount ? SPRITE_LUIGI_LOOK : SPRITE_MARIO_LOOK;
    load_sprite_tiles(standingCode);
    load_sprite_tile_map(SPRITE_MARIO_HINT);
    load_sprite_tile_map(SPRITE_LUIGI_HINT);
    load_sprite_tile_map(gWorld->brosCount ? SPRITE_LUIGI_LOOK : SPRITE_MARIO_LOOK);
    owner->timer = 4;
    owner->fn = hint_scene_notice;
    owner->fn(owner);
}

static void hint_scene_asked(struct TaskNode *owner)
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

static void hint_scene_told(struct TaskNode *owner)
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

void hint_scene_gesture(struct TaskNode *owner)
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

static void hint_scene_cheer_end(struct TaskNode *owner)
{
    struct ActorPart *hero = gWorld->slots[gWorld->soloCount + SLOT_MARIO];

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
    struct World *world = gWorld;
    struct TaskNode *text;

    world->gameOver = 1;
    world->menuOpen = 1;
    load_sprite_tiles(SPRITE_GAME_OVER);
    load_sprite_tile_map(SPRITE_GAME_OVER);
    gMemFill(TWICE(TILEMAP_PALETTE(8)), BG_MAP(31), SCREEN_MAP_SIZE);
    text = late_task_add(game_over_show_text, NULL);
    text->timer = 0;
}

static void game_over_wait_panels(struct TaskNode *owner)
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
static void game_over_prepare_bg(struct TaskNode *owner)
{
    REG_BUF_BG2CNT |= 1;
    REG_BUF_BG3HOFS = REG_BUF_BG3VOFS = 0;
    gMemFill(ALL_PIXELS(1), BG_TILES(2, 0), TILE_SIZE_4BPP);
    owner->timer = 64;

    owner->step = 0;
    owner->fn = game_over_wipe_close;
}

/* Game over: makes up for the frame the wipe takes itself, so it stands still while the timer runs. */
static void game_over_wipe_pause(struct TaskNode *owner)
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
void game_over_wipe_finish(struct TaskNode *owner)
{
    gWorld->screenWipe->time.left -= owner->step / 256 + 1;
    owner->step += 25;

    if (gWorld->screenWipe->time.left <= 0)
    {
        gWorld->screenWipe->time.left = 0;
        owner->fn = NULL;
    }
}

static void game_over_end(struct TaskNode *owner)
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
    struct TaskNode *end;

    gWorld->fader->savedFrames = 0;
    gMemFill(0, BG_PALETTE(0), BG_PLTT_SIZE);
    gMemFill(0, OBJ_PALETTE(0), BG_PLTT_SIZE);
    gSys.objPalDirty = ALL_PALETTES;
    gSys.bgPalDirty = ALL_PALETTES;
    end = late_task_add(game_over_end, NULL);
    end->timer = 32;
}
