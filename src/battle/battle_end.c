/* The end of a battle: saving the bros' HP and counting the rewards. */

#include "global.h"
#include "battle/battle_end.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_rewards.h"
#include "battle/battle_setup.h"
#include "battle/battle_steps.h"
#include "battle/turn.h"
#include "gfx/archive.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_work.h"
#include "struct/items.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/task.h"
#include "struct/world.h"
#include "system/party.h"

/* Before the bros celebrate, the one who is carried is put down. */
void battle_end_start(struct TaskNode *owner)
{
    s32 i;

    if (battle_is_idle() == 0)
        return;
    if (gWorld->displayFlags.bits.heroJumps)
        return;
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
    byte4 = gWorld->heroesLeft;
    if (byte4 == 0 || gWorld->enemiesLeft == 0)
    {
        next = battle_end_lost;
        if (byte4 != 0)
            next = battle_end_won;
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
        gWorld->brosAttack = 0xFF;
    if (busyModes != 0)
    {
        struct ActorPart *fig = gWorld->heroes[0];

        if (fig != NULL && fig->body.state == 0)
            fig->status &= (u16)~STATUS_WEIGHT;
        fig = gWorld->heroes[1];
        if (fig != NULL && fig->body.state == 0)
            fig->status &= (u16)~STATUS_WEIGHT;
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
