/* agbcc: -fno-builtin */
/* The short states of a battle, one after the other as the game has them: of the hint scene, the level up,
 * the end of the battle, a turn, and of battlers that are knocked out, poisoned or healed. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_end.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_map.h"
#include "battle/battle_rewards.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/battle_steps.h"
#include "battle/bros/item_use.h"
#include "battle/hint_scene.h"
#include "battle/level_up.h"
#include "battle/result_screen.h"
#include "battle/tile_window.h"
#include "battle/turn.h"
#include "effect/battle_effects.h"
#include "gfx/archive.h"
#include "gfx/palette_fader.h"
#include "gfx/sprite.h"
#include "math/mt19937.h"
#include "script/battle_threads.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_params.h"
#include "struct/battle_work.h"
#include "struct/items.h"
#include "struct/part_template.h"
#include "struct/script.h"
#include "struct/songs.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/task.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/sound.h"

/* The sprites of the result screen: the icons, the level up and the game over sign (an action per
 * language) */
#define SPRITE_RESULT 0x7002

struct Actor;

void hint_scene_cheer_end(struct TaskNode *owner)
{
    struct ActorPart *hero = gWorld->slots[gWorld->soloCount + SLOT_MARIO];

    if (hero->body.sprite->flags.bits.animDone)
    {
        owner->timer = 8;
        enter_task_state(owner, hint_scene_end);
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
        sprite_set_action(&gWorld->slots[gWorld->soloCount + SLOT_MARIO]->body, 2, 0, 0);
        owner->timer = 0x20;
        enter_task_state(owner, hint_scene_other_wonders);
        play_sound(gWorld->soloCount ? 0x103 : 0xF3, -1);
    }
}

void hint_scene_told(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        sprite_hide(owner->obj);
        owner->timer = 0x20;
        enter_task_state(owner, hint_scene_gesture);
    }
}

void hint_scene_asked(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        sprite_hide(owner->obj);
        owner->timer = 0x10;
        enter_task_state(owner, hint_scene_tell);
    }
}

/* The bros find out that their attack has an advanced form (hint_scene_*): the first bro (number soloCount)
 * tells the other (brosCount) about it. */
void hint_scene_start(struct TaskNode *owner)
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
    enter_task_state(owner, hint_scene_notice);
}

/* One Mushroom, in 6% of all cases two, in 2% three. */
void reward_add_mushrooms(void)
{
    s32 roll = rand_below(100, mt19937_next());
    s32 tier;

    tier = roll >= 0;
    if (roll > 0x5B)
        tier++;
    if (roll > 0x61)
        tier++;
    reward_add(0x200, tier);
}

/* Adds one of the two items an enemy may drop: the first for certain (sure != 0), else the second when a roll
 * of 0-30 is below its weight plus bonus. */
void reward_add_drop(const struct PartTemplate *template, s32 bonus, s32 sure)
{
    u32 item;

    if (template == NULL)
        return;
    if (sure == 0)
    {
        if (template->dropWeight1 + bonus <= rand_below(0x1F, mt19937_next()))
            return;
        item = template->dropItem1;
    }
    else
    {
        item = template->dropItem0;
    }
    if (item != 0)
        reward_add(item, 1);
}

/* Has the signs under the bros show how the attack that the actor starts is dodged. */
void dodge_signs_show_attack(struct Actor *obj)
{
    gWorld->dodge = obj->attack->dodge;
    dodge_signs_update();
}

/* Picks which text of the hint window is shown (its row in the table of the second text). */
void hint_window_set_mode(u8 mode)
{
    gWorld->hintMode = mode;
    gWorld->displayFlags.bits.textChanged = 1;
}

/* After a pause the "level up" sign, back in its place, plays its animation once. */
void level_up_banner_anim(struct TaskNode *owner)
{
    struct Sprite *sprite = owner->obj;

    if (owner->timer > 0)
    {
        owner->timer--;
    }
    else
    {
        sprite->flags.bits.hold = 0;
        sprite->x = 0x78;
        sprite->y = 0x40;
        sprite->flags.bits.mode = ANIM_HOLD_LAST;
        owner->fn = NULL;
    }
}

/* Waits for the end of the bro's pose. */
void level_up_wait_pose(struct TaskNode *owner)
{
    struct ActorPart *bro = owner->data;

    if (bro->body.sprite->flags.bits.animDone)
        owner->fn = level_up_wait_key;
}

/* Shows the number until the star has burst. */
void bonus_burst_wait(struct TaskNode *owner)
{
    s32 rowY = (gWorld->commandCursor << 4) + 0x28;
    s32 number = owner->index;
    s32 rightX = number_right_edge(number, 0xB8);
    struct Sprite *sprite;

    draw_big_digits_mario(number, rightX, rowY, 0);
    sprite = owner->obj;
    if (sprite->flags.bits.animDone)
    {
        hidden_sprite_release(sprite);
        owner->timer = 0;
        owner->fn = bonus_show_points;
    }
}

/* The roulette gets slower with every number (owner->y) and stops after the eighth. */
void bonus_roulette_slow_down(struct TaskNode *owner)
{
    u32 cycle = bonus_roulette_draw(owner, owner->y * 3);
    u32 masked;

    owner->timer = cycle;
    masked = cycle & 0x7FF;
    if (masked == 0)
    {
        if (owner->y++ > 7)
        {
            owner->timer = 0;
            owner->fn = bonus_roulette_stop;
        }
    }
}

/* Once the cursor has turned, it points at the row. */
void bonus_cursor_ready(struct TaskNode *owner)
{
    struct Actor *cursor = gWorld->cursor;

    if (cursor->sprite->flags.bits.animDone)
    {
        sprite_set_action(cursor, LEVEL_UP_CURSOR_POINTS, 0, 0);
        cursor->sprite->animSpeed = 0x10;
        owner->fn = bonus_choose_stat;
    }
}

/* Draws the bars behind the stats, still dark, and the border. */
void level_up_show_stats(struct TaskNode *owner)
{
    REG_BUF_BG3HOFS = 0;
    tile_window_copy_rect(gWorld->tileWindow, 0, 0xC, 5, 6, 0xC,
                          BATTLE_PICTURE(gBattlePictureIds[PICTURE_STAT_BARS]), 0x9200);
    gWorld->levelUpBorder = task_list_add(&gWorld->lateTasks, level_up_border_start);
    owner->fn = level_up_count_stats;
    play_sound(SE_STATS_COUNT, -1);
}

/* Draws the number of the level. */
void level_number_draw(struct TaskNode *owner)
{
    draw_digits_mario(owner->index, owner->x + 8, owner->y - 8, 0);
}

/* When the graphics are there, the screen gets darker and the bro jumps. */
void level_up_wait_load(struct TaskNode *owner)
{
    if (!(u8)is_unpacking())
    {
        struct TaskNode *entry = task_list_add(&gWorld->lateTasks, level_up_darken);

        s32 posX = owner->x;

        entry->x = posX;
        entry->data = owner->data;
        owner->fn = level_up_bro_jumps;
    }
}

/* Draws the total of a count that is done. */
void result_count_draw_total(struct ResultCount *count)
{
    draw_digits_mario(count->u.total, count->x, count->y, (count->until >> 12) & 1);
}

/* When the graphics are there, the bros walk up. */
void result_screen_wait_load(struct TaskNode *owner)
{
    if (owner->timer > 0)
    {
        owner->timer--;
    }
    else
    {
        u8 busy = is_unpacking();

        if (busy == 0)
        {
            void *obj = sprite_create(SPRITE_RESULT, 0, 0, 0);

            sprite_set_anim(obj, 0, -1, NULL, 0);
            battle_fade_hold();
            owner->fn = result_bros_walk_up;
        }
    }
}

void battle_end_fled(struct TaskNode *owner)
{
    s32 i;

    gWorld->params->result = BATTLE_FLED;
    for (i = 0; i < 8; i++)
        gWorld->slots[i]->turns.b.flags.bits.poseCached = 0;
    owner->fn = battle_fled_start;
    battle_raise_events_and_pause(BATTLE_EVENT_FLED);
    load_flee_sprites();
}

void battle_end_lost(struct TaskNode *owner)
{
    gWorld->params->result = BATTLE_LOST;
    owner->fn = battle_end_load_bros;
    battle_raise_events_and_pause(BATTLE_EVENT_LOST);
}

void battle_end_won(struct TaskNode *owner)
{
    gWorld->params->result = BATTLE_WON;
    hp_panels_close();
    dodge_signs_release();
    music_play(1, SONG_BATTLE_WON, -1);
    owner->fn = battle_end_count_rewards;
    battle_raise_events_and_pause(BATTLE_EVENT_WON);
}

/* The enemy's script does the rest of his turn; a script that attacks puts the turn into turn_resume_action
 * meanwhile. */
void turn_wait_enemy_script(struct TaskNode *owner)
{
    s32 i;

    if (battle_is_idle() && !gWorld->turnFlags.bits.scriptBusy)
    {
        if (gWorld->command == 2)
        {
            for (i = 0; i < 2; i++)
                hp_panel_set_mode(i, HP_PANEL_HP_AND_BP);
        }
        owner->fn = turn_end;
    }
}

/* A script has started an attack: after a short pause the turn runs it like any other. */
void turn_resume_action(struct TaskNode *owner)
{
    s32 timer = (u16)owner->timer - 1;

    owner->timer = timer;
    if ((s16)timer <= 0 && !(u8)is_unpacking())
    {
        dodge_signs_update();
        owner->fn = turn_run_action;
    }
}

void turn_load_attack(struct TaskNode *owner)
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

/* The item is taken away as soon as the bro starts to use it. */
void turn_start_item(struct TaskNode *owner)
{
    if (!(u8)is_unpacking() && !gWorld->displayFlags.bits.heroJumps)
    {
        item_use_start(&gWorld->active->body);
        battle_change_item_count(gWorld->item, -1);
        gWorld->item = 0xFF;
        owner->fn = turn_run_action;
        battle_set_events(BATTLE_EVENT_ACTION);
    }
}

void turn_load_item(struct TaskNode *owner)
{
    if (gWorld->commandRing == NULL)
    {
        load_item_sprites(gWorld->item);
        owner->fn = turn_start_item;
        battle_raise_events(BATTLE_EVENT_BRO_CHOSE);
    }
}

/* Removes the marks over the targets, then goes on with gWorkBuf->savedState. */
void target_marks_hide(struct TaskNode *owner)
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

void turn_start_enemy_script(struct TaskNode *owner)
{
    if (!(u8)is_unpacking())
    {
        owner->fn = turn_wait_enemy_script;
        battle_raise_events(BATTLE_EVENT_ENEMY_TURN);
        battle_script_start_part(gWorld->cur, gWorld->active->slot, gWorld->active->turnScript);
        gWorld->turnFlags.bits.scriptBusy = 1;
    }
}

void ko_pick_up_land(struct TaskNode *owner)
{
    u32 figSide = gWorld->ko.bits.hero;
    s32 movingIdx = 1;
    struct Actor *moving;

    movingIdx ^= figSide;
    moving = &gWorld->heroes[movingIdx]->body;
    if (path_step(moving) == 0)
    {
        struct Actor *selected = &gWorld->heroes[gWorld->ko.bits.hero]->body;

        sprite_set_action(moving, 4, 0, 0);
        sprite_set_action(selected, 9, 0, 0);
        owner->fn = ko_pick_up_end;
    }
}

void ko_react_wait(struct TaskNode *owner)
{
    u32 figSide = gWorld->ko.bits.hero;
    s32 figIndex = 1;

    figIndex ^= figSide;
    if (gWorld->heroes[figIndex]->body.sprite->flags.bits.animDone)
        enter_task_state(owner, turn_act);
}

/* Runs the battler's own state (getting up) before the turn goes on with gWorkBuf->savedState. */
void turn_wait_got_up(struct TaskNode *owner)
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

/* Waits for the scene of a status that ends, then goes on with gWorkBuf->savedState. */
void turn_wait_status_end(struct TaskNode *owner)
{
    if (!gWorld->active->turns.b.flags.bits.statusEnds)
    {
        owner->fn = gWorkBuf->savedState;
        owner->fn(owner);
    }
}

/* Once the poison's damage has been shown, the turn goes on, or it ends when the battler has fallen. */
void turn_poison_wait(struct TaskNode *owner)
{
    struct ActorPart *curObj = gWorld->active;

    if (gWorld->displayFlags.bits.popupBusy)
    {
        gWorld->displayFlags.bits.popupBusy = 0;
    }
    else if (curObj->hp != 0)
    {
        if (curObj->body.mode.bits.hold == 0)
            owner->fn = turn_count_statuses;
    }
    else if (!(u8)is_unpacking())
    {
        owner->fn = turn_finish_action;
    }
}

void turn_regen_wait(struct TaskNode *owner)
{
    if (gWorld->displayFlags.bits.popupBusy)
        gWorld->displayFlags.bits.popupBusy = 0;
    else
        owner->fn = gWorkBuf->savedState;
}

void turn_regen_effect(struct TaskNode *owner)
{
    struct ActorPart *obj;

    if ((u8)is_unpacking() == 0)
    {
        obj = gWorld->active;
        effect_spawn_at(gItemEffects[(u16)owner->index], obj->body.posX / 0x100, obj->body.posY / 0x100 + 2,
                        obj->body.posZ / 0x100 - 2, &obj->body);
        owner->fn = turn_regen_apply;
    }
}

/* The effect is the one of the item that heals HP, BP or both. */
void turn_regen_load(struct TaskNode *owner)
{
    s16 status = owner->step;
    u16 effectIndex;

    if (status != 1)
    {
        effectIndex = 0xE;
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

/* Once the screen has faded in, darkens everything but the bro who gets the level up. */
void level_up_darken(struct TaskNode *owner)
{
    if ((u8)palette_fade_state(gWorld->fader) != 1)
    {
        struct ActorPart *target = owner->data;
        struct ActorPart *cand;

        hp_panels_close();
        cand = other_active_hero(target);
        if (cand != NULL)
            battle_fade_start(4, 0, 0x20, 0, cand->body.sprite->palMask);
        owner->timer = 0xC;
        owner->fn = level_up_hold_dark;
    }
}

/* Shows the number for ten more frames, then the cursor leaves. */
void bonus_show_points(struct TaskNode *owner)
{
    s32 row_y = (gWorld->commandCursor << 4) + 0x28;
    s32 number = owner->index;
    s32 right_x = number_right_edge(number, 0xB8);

    draw_big_digits_mario(number, right_x, row_y, 0);
    if (++owner->timer > 9)
    {
        task_list_add(&gWorld->lateTasks, bonus_cursor_slide_out);
        owner->timer = 0;
        owner->fn = bonus_add_points;
    }
}

void battle_fled_start(struct TaskNode *owner)
{
    if (!gWorld->displayFlags.bits.heroJumps && !(u8)is_unpacking())
    {
        bros_start_fleeing();
        owner->fn = battle_fled_run;
    }
}

/* The bonus cursor and its arrows leave to the right. */
void bonus_cursor_slide_out(struct TaskNode *owner)
{
    struct Actor *arrows = gWorld->arrowsObj;
    struct Actor *cursor = gWorld->cursor;
    s32 screenX;
    s32 screenY;
    s32 screenZ;

    cursor->posX = arrows->posX += 0x300;
    screenX = arrows->posX / 0x100;
    screenY = 0;
    screenZ = 0;
    battle_map_world_to_screen(gWorld->battleMap, &screenX, &screenY, &screenZ, 0);
    if (screenX > 0x103)
    {
        cursor_release();
        actor_release(arrows);
        gWorld->arrowsObj = NULL;
        owner->fn = NULL;
    }
}

/* Keeps the screen as dark as it is then. */
void level_up_hold_dark(struct TaskNode *owner)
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
