/* Battle turn state machine: choosing the acting bro, joint moves, hero select and the hero
 * menu. */

#include "global.h"
#include "struct/battle_work.h"
#include "struct/party.h"
#include "struct/world.h"
#include "struct/task_node.h"
#include "struct/bros_attack.h"
#include "struct/sys.h"
#include "struct/byte_bits.h"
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
#include "struct/item_entry.h"
#include "globals.h"
#include "struct/actor_part.h"
#include "struct/battle_params.h"
#include "struct/actor.h"
#include "struct/draw_node.h"
#include "struct/sprite_node.h"
#include "actor/actor_inline.h"

/* Starts a scene: turns on the serial link, puts every world part back at its home position,
   sets the two brothers' motions for their current poses, lists the party slots that are in use
   (unit ids 1..17, not 0xFF) into unk32C, and moves the task on to state_prepare_world. */
void world_begin_scene(struct TaskNode *task)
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
            anim_set_motion_a(hero, 0x180, 200);
        if (hero->gearEffect[1] == GEAR_EFFECT_DEF_UP)
            anim_set_motion_b(hero, 0x180, 200);
        gWorld->ko.bits.turnOrder = hero->gearEffect[1] == GEAR_EFFECT_AFTER_MARIO    ? 1
                                    : hero->gearEffect[1] == GEAR_EFFECT_BEFORE_MARIO ? 2
                                                                                      : 0;
    }
    hero = gWorld->fig[0];
    if (hero->gearEffect[0] == GEAR_EFFECT_POW_UP)
        anim_set_motion_a(hero, 0x180, 200);
    if (hero->gearEffect[1] == GEAR_EFFECT_DEF_UP)
        anim_set_motion_b(hero, 0x180, 200);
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
    task->fn = state_prepare_world;
}

/* State: once the world entry is ready, loads the VRAM tiles, clears the text pointers, forgets what both
 * brothers picked last, fills 0x200 bytes of sprite VRAM (0x06017600) with 0x33, sets world mode
 * bits 2 and the current flags, and moves the task on to world_objects_tick. */
void state_prepare_world(struct TaskNode *task)
{
    s32 bro;

    if (world_entry_ready() == 0)
    {
        load_vram_tiles(gWorld->tileWindow);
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
        task->fn = world_objects_tick; /* the task's state */
    }
}

/* Ends the actions of the eight battlers: runs each one's handler68 once, and takes each one that still has a
   sprite off the object list, clearing its speed counters, flag bits and handlers. Then clears the list entries
   and goes on to state_select_target, or to state_wait_free_slots when one side has nobody left. */
void world_objects_tick(struct TaskNode *owner)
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
            obj_list_remove(&part->body);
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
    clear_list_entries();
    if (gWorld->heroesLeft == 0 || gWorld->enemiesLeft == 0)
    {
        next = state_wait_free_slots;
    }
    else
    {
        next = state_select_target;
    }
    owner->fn = next; /* the owner task's state */
}

/* Picks who has the next turn: among the battlers still fighting that had none this round, the fastest one
   (speed * speedScale; GEAR_EFFECT_FIRST beats all), ties broken at random. Luigi's trousers can make him
   follow or precede Mario (ko.turnOrder). When everybody had a turn, the next round starts. Otherwise the
   turn starts with state_start; task->step tells it what the bro's gear gives back (1: HP, 2: BP). */
void state_select_target(struct TaskNode *task)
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
        if (score == bestScore)
        {
            ties++;
            if (rand_below(ties, mt19937_next()) == 0)
                goto take;
        }
        if (score > bestScore)
        {
            ties = 1;
        take:
            target = cand;
            bestScore = score;
        }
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
            anim_chance_start(target, 200);
            break;
        case 2:
            anim_bit400_step(target, 200);
            break;
        }
        target->turns.bits.weight = 0;
    }
    gWorld->active = target;
    target->attackFlags.bits.hadTurn = 1;
    target->turnCount++;
    task->fn = state_start;
    spawn_slot_markers();
    task->step = 0;
    if (target->id < 0)
    {
        release_slot_objects();
        if (target->gearEffect[1] == GEAR_EFFECT_HP_REGEN)
            task->step = 1;
        if (target->gearEffect[0] == GEAR_EFFECT_BP_REGEN)
            task->step |= 2;
    }
}

// HeroData.slot (Battler.slot) of the brothers

// First sprite image of each bro's battle set (sprite_set_action's arg); hero B's is 0x2F further on.
#define IMAGES_HERO_A 0x2039
#define IMAGES_HERO_B 0x2068

struct Actor;

/* Starts the active battler's turn: the turn goes on to state_ready_check when owner->step is set, else to
   state_wait_menu. The turns of STATUS_DOWN or STATUS_TRIPPED count down; when they run out, the battler
   gets up first (state_call_saved_if_flag / state_call_active_callback, with the chosen state as the saved
   one, Work.savedState). */
void state_start(struct TaskNode *owner)
{
    struct ActorPart *battler;
    void (*next)(struct TaskNode *);
    s32 kind;

    battler = gWorld->active;
    sprite_load_active_tables();
    kind = owner->step;
    next = state_wait_menu;
    if (kind != 0)
        next = state_ready_check;
    owner->fn = next;
    battler->turns.bits.statusEnds = 0;
    if (battler->status & STATUS_DOWN)
    {
        u32 left = battler->turns.bits.down - 1;

        battler->turns.bits.down = left;
        if ((left & 7) == 0)
        {
            anim_bit100_release(battler);
            gWorkBuf->savedState = owner->fn;
            owner->fn = state_call_saved_if_flag;
        }
    }
    else if (battler->status & STATUS_TRIPPED)
    {
        u32 left = battler->turns.bits.down - 1;

        battler->turns.bits.down = left;
        if ((left & 7) == 0)
        {
            place_and_start_action5(&battler->body, 0x10, 0x500);
            gWorkBuf->savedState = owner->fn;
            owner->fn = state_call_active_callback;
            battler->status &= ~STATUS_NO_TURN;
        }
    }
}

/* Battle state after the bros' turn starts with a joint move pending (a bro's turn, slot < 0, and
   carrying). When neither bro is under STATUS_DOWN, the joint move starts (figure_pair_begin),
   keeping this state as the saved one; otherwise the turn goes on to state_select_by_status, with
   state_wait_menu as the saved state. */
void state_ready_check(struct TaskNode *owner)
{
    void (*fn)(struct TaskNode *);

    if (gWorld->active->id < 0 && gWorld->brosFlags.bits.carrying)
    {
        if (((gWorld->fig[0]->status | gWorld->fig[1]->status) & STATUS_DOWN) == 0)
        {
            gWorkBuf->savedState = owner->fn;
            owner->fn = figure_pair_begin;
            return;
        }
    }
    owner->x = 2;
    owner->y = 2;
    fn = state_select_by_status;
    owner->fn = fn;
    gWorkBuf->savedState = state_wait_menu;
    fn(owner);
}

/* Heals the active bro after its effect (state_place_sprite_at_obj): owner->step bit 0 adds owner->x HP,
 * bit 1 adds owner->y BP, each shown as popup digits and capped at the maximum. */
void state_move(struct TaskNode *owner)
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
        popup_digit_spawn((s16)owner->x, body->baseX / 0x100, body->baseY / 0x100, signed_byte_e4(bro), kind);
        break;
    case 2:
        popup_digit_spawn((s16)owner->y, body->baseX / 0x100, body->baseY / 0x100, signed_byte_e4(bro), 1);
        break;
    case 3:
        popup_digit_spawn((s16)owner->x, body->baseX / 0x100 + 0xC, body->baseY / 0x100 + 4,
                          signed_byte_e4(bro), 1);
        popup_digit_spawn((s16)owner->y, body->baseX / 0x100 - 0xC, body->baseY / 0x100 - 4,
                          signed_byte_e4(bro), 1);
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
    owner->fn = state_restore_saved_when_flag;
}

/* Battle state before the active battler picks an action. A bro's turn (slot < 0) with a joint move
   pending (carrying) and neither bro under STATUS_DOWN starts the joint move
   (figure_pair_begin, keeping this state as the saved one). Otherwise a poisoned battler
   loses HP, unless the poison ends this turn, and the turn goes to state_obj_wait_then_select; else on to state_update_bits. */
void state_wait_menu(struct TaskNode *owner)
{
    struct ActorPart *battler;

    battler = gWorld->active;
    if (battler->id < 0 && gWorld->brosFlags.bits.carrying)
    {
        if (((gWorld->fig[0]->status | gWorld->fig[1]->status) & STATUS_DOWN) == 0)
        {
            gWorkBuf->savedState = owner->fn;
            owner->fn = figure_pair_begin;
            return;
        }
    }
    sprite_load_active_tables();
    if ((battler->status & STATUS_POISONED) != 0 && battler->turns.b.byte0.bits.poison != 1)
    {
        hero_random_offset(&battler->body);
        draw_obj_pose(&battler->body);
        owner->fn = state_obj_wait_then_select;
        return;
    }
    owner->fn = state_update_bits;
}

/* Battle state at the start of the current battler's turn: picks the next state (state_camera, or
   state_message when ko is 1, carrying is clear and both heroes can act),
   then counts down the battler's status timers. A status whose turns run out ends; after
   STATUS_POISON_SHORT the chosen state runs after state_call_saved_if_flag. A battler that can't act
   (STATUS_NO_TURN) is skipped: the turn goes to state_select_target. */
void state_update_bits(struct TaskNode *owner)
{
    struct ActorPart *battler;

    battler = gWorld->active;
    if ((gWorld->ko.bits.state) != 1 || gWorld->brosFlags.bits.carrying ||
        ((gWorld->fig[0]->status | gWorld->fig[1]->status) & STATUS_NO_TURN))
        owner->fn = state_camera;
    else
        owner->fn = state_message;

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
                // Run the chosen state after state_call_saved_if_flag.
                gWorkBuf->savedState = owner->fn;
                owner->fn = state_call_saved_if_flag;
                battler->turns.bits.statusEnds = 0;
            }
            else
            {
                battler->turns.bits.statusEnds = 1;
            }
            anim_stop_mode(battler);
        }
    }
    if (battler->turns.word & TURNS_WEIGHT)
    {
        u32 left = battler->turns.bits.weight - 1;

        battler->turns.bits.weight = left;
        if ((left & 7) == 0)
        {
            battler->turns.bits.weight = 1;
            anim_end_mode(battler);
        }
    }
    if (battler->status & STATUS_NO_TURN)
        owner->fn = state_select_target;
}

/*
 * Battle state after the turn's status update (state_update_bits); waits while a state is busy.
 * When the current battler is in mode 2 and has something pending at +0xE8, the brothers standing
 * on the field get their +0x74 cleared, ko bit 4 is cleared, bit 6 of +0x122 is cleared on
 * all 8 battlers in the list, ko bit 3 is set and the turn goes to state_menu_open_active
 * (also kept as the saved state); with nothing pending it goes to world_objects_tick. In any other
 * mode the sprites are refreshed and state_select_targets runs right away.
 */
void state_camera(struct TaskNode *owner)
{
    struct ActorPart *battler;
    struct ActorPart *bro1;
    struct ActorPart *bro2;
    s32 mask;
    s32 off;

    battler = gWorld->active;
    if (((u8)is_state_busy()) != 0)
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
            noop_stub_080826AC();
            /* the saved state, run by state_call_saved_if_flag and the like */
            gWorkBuf->savedState = state_menu_open_active;
            owner->fn = state_menu_open_active;
            /* find_lowest_order_pose has to look again: turns.b.flags.bits.poseCached = 0 for all eight */
            off = 0x122;
            mask = ~0x40;
            *((u8 *)gWorld->slots[0] + off) &= mask;
            *((u8 *)gWorld->slots[1] + off) &= mask;
            *((u8 *)gWorld->slots[2] + off) &= mask;
            *((u8 *)gWorld->slots[3] + off) &= mask;
            *((u8 *)gWorld->slots[4] + off) &= mask;
            *((u8 *)gWorld->slots[5] + off) &= mask;
            *((u8 *)gWorld->slots[HERO_SLOT_A] + off) &= mask;
            *((u8 *)gWorld->slots[HERO_SLOT_B] + off) &= mask;
            gWorld->ko.bits.marksHeld = 1;
        }
        else
        {
            owner->fn = world_objects_tick;
        }
    }
    else
    {
        refresh_sprite_state();
        enter_task_state(owner, state_select_targets);
    }
}

/* Message state: once nothing is busy and unkB bit 2 is clear, plays the message sound (3, or 0x15 when ko
   bit 2 is clear), shows the message text (0x2039 or 0x2068 by the same bit) on the figure part that isn't the
   active one, sets that figure to mode 2 and hands the owner to state_fig_active_call. */
void state_message(struct TaskNode *owner)
{
    if ((u8)is_state_busy())
        return;
    if (gWorld->displayFlags.bits.heroJumps)
        return;
    set_slot_value(gWorld->ko.bits.hero ? 3 : 0x15, -1);
    sprite_set_action(&gWorld->fig[1 ^ gWorld->ko.bits.hero]->body, 2,
                      (gWorld->ko.bits.hero) ? 0x2039 : 0x2068, 0);
    gWorld->ko.bits.state = KO_CARRIED;
    owner->fn = state_fig_active_call;
}

/* Unless gWorld->unkB bit 2 is set: frees the slot objects, then the bro who isn't taking the turn
   (hero A when ko bit 2 says hero B's turn, else hero B) plays action 3 with its images and
   jumps to its screen spot (0x28, 0x7C) or (0x36, 0x5C) with step 0x400 and offsets 0x20. The state
   goes on to state_show_figs (run once right away), which waits for it to land; sound 0x2B plays
   (set_slot_value). */
void state_setup_menu(struct TaskNode *owner)
{
    struct Actor *body;
    u32 dest_x;
    u32 dest_y;
    u32 images;

    if (gWorld->displayFlags.bits.heroJumps)
        return;
    release_slot_objects();
    if (gWorld->ko.bits.hero)
    {
        body = &gWorld->fig[0]->body;
        dest_x = 0x28;
        dest_y = 0x7C;
        images = IMAGES_HERO_A;
    }
    else
    {
        body = &gWorld->fig[1]->body;
        dest_x = 0x36;
        dest_y = 0x5C;
        images = IMAGES_HERO_B;
    }
    sprite_set_action(body, 3, images, 0);
    place_targets(body, dest_x, dest_y, 0, 0x100);
    set_step_and_offsets(body, 0x400, 0x20);
    enter_task_state(owner, state_show_figs);
    set_slot_value(0x2B, -1);
}

/* Waits for the other bro (fig[1 ^ ko bit 2]) to finish its animation. Meanwhile, while its
   sprite asks for it (+0x23), it is drawn one layer over the active bro (Battler +0x7D). Once the
   animation has ended (sprite +0x12 bit 3): carrying is set, both bros start their next
   animation (the second bro's set is 0x2F further on), the other bro's position becomes its home
   (its data's +0xD8 x/y/h) and the state goes back to the saved one (unk8). */
void figure_sync_step(struct TaskNode *obj)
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
        sprite_set_action(part_other, 0, gWorld->ko.bits.hero ? 0x203A : 0x2069, 0);
        sprite_set_action(part_active, 0, gWorld->ko.bits.hero ? 0x206A : 0x203B, 0);
        part_other->part->homeX = part_other->posX;
        part_other->part->homeY = part_other->posY;
        part_other->part->homeZ = part_other->posZ;
        obj->fn = obj->obj;
    }
}

/* Starts the bros' joint move: clears carrying, plays mode 5 on the other bro and mode 10 on the
   active one, each with its own image (hero A's images start at 0x2039, hero B's 0x2F further on),
   sets both sprites' +0x12 mode to 1, moves the active bro 22 px back (x is 24.8 fixed point) and
   goes on to figure_pair_place. */
void figure_pair_begin(struct TaskNode *owner)
{
    struct Actor *part_other;
    struct Actor *part_active;
    struct Sprite *sprite_other;

    part_other = &gWorld->fig[1 ^ gWorld->ko.bits.hero]->body;
    part_active = &gWorld->fig[gWorld->ko.bits.hero]->body;
    gWorld->brosFlags.bits.carrying = 0;
    sprite_set_action(part_other, 5, gWorld->ko.bits.hero ? 0x2039 : 0x2068, 0);
    sprite_set_action(part_active, 0xA, gWorld->ko.bits.hero ? 0x2068 : 0x2039, 0);
    sprite_other = part_other->sprite;
    part_active->sprite->flags.bits.mode = 1;
    sprite_other->flags.bits.mode = 1;
    part_active->posX -= 0x1600;
    owner->fn = figure_pair_place;
}

/* Once the other bro's animation has ended (sprite +0x12 bit 3): the other bro plays mode 6 and the
   active one mode 1, the other bro jumps to screen spot (0x28, 0x7C), or (0x36, 0x5C) when hero B is
   the active one, with step 0x400 and offsets 0x20, the state goes on to figure_pair_step (run once
   right away) and sound 0x2B plays. */
void figure_pair_place(struct TaskNode *owner)
{
    struct Actor *part_other;
    struct Actor *part_active;

    part_other = &gWorld->fig[1 ^ gWorld->ko.bits.hero]->body;
    if (part_other->sprite->flags.bits.animDone)
    {
        part_active = &gWorld->fig[gWorld->ko.bits.hero]->body;
        sprite_set_action(part_other, 6, 0, 0);
        sprite_set_action(part_active, 1, 0, 0);
        place_targets(part_other, gWorld->ko.bits.hero ? 0x36 : 0x28, gWorld->ko.bits.hero ? 0x5C : 0x7C, 0,
                      0x100);
        set_step_and_offsets(part_other, 0x400, 0x20);
        enter_task_state(owner, figure_pair_step);
        set_slot_value(0x2B, -1); /* plays sound 0x2B */
    }
}

/*
 * Steps the bro whose turn it is (chosen by bit 2 of ko, the other one is the next to act).
 * When its motion is done it stops, copies its position into the part's target block, marks the
 * pair as finished (mode 2) and sets obj's timer to 10.
 */
void figure_pair_step(struct TaskNode *obj)
{
    struct Actor *hero = &gWorld->fig[1 ^ gWorld->ko.bits.hero]->body;

    if (!step_motion(hero))
    {
        sprite_set_action(hero, 0, -1, 0);
        hero->part->homeX = hero->posX;
        hero->part->homeY = hero->posY;
        hero->part->homeZ = hero->posZ;
        gWorld->ko.bits.state = KO_CARRIED;
        obj->fn = gWorkBuf->savedState;
        obj->timer = 0xA;
    }
}

extern struct BrosAttack gStatusRowA[];
extern struct BrosAttack gStatusRowB[];

/* Fills the target menus for the current battler: the two-entry status list (list0, with the
   hero-only entries), the status rows the party can pick (list1 with the affordable count) and the
   status flags for the fighter pair. Waits while owner->timer runs down. */
void state_select_targets(struct TaskNode *obj)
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
    cur->body.owner = 0;
    for (i = 0; i < 8; i++)
    {
        other = gWorld->slots[i];
        if (&other->body != NULL && ACTOR_ACTIVE(&other->body))
        {
            anim_ensure_pose(other);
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
    else
    {
        if (test_flag(gSaveData->roomFlags, NULL, 0x209))
            gWorld->soloAttacks[i++] = 2;
    }
    gWorld->soloCount = i;
    party_entry = &gParty->bros[side];
    rows = gStatusRowA;
    if (side != 0)
        rows = gStatusRowB;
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
    obj->fn = figure_vectors_setup;
    set_cur_flags_pending(2);
}

/* Starts moving each bro that is on the field and can act to a spot beside
   its home X over 4 frames, with its move animation and facing the way it goes: in front of home
   when it's the current battler, behind it otherwise (alone, hero A goes a little in front). Then
   the state goes on to figure_status_enter. */
void figure_vectors_setup(struct TaskNode *owner)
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
    owner->fn = figure_status_enter;
}

/* Waits until neither bro's body is busy (flag 0x10 at +0x81), then sets each bro on the field
   to its idle action (action 1 for the current battler, -1 for the other) facing right again,
   loads OBJ palette 14 (entry 0xF, or 0x10 on a Game Boy Player) into the palette shadow, creates the
   status objects and goes on to hero_select_begin. */
void figure_status_enter(struct TaskNode *owner)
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
    MEM_COPY(map_table_palette(0xF), gObjPalette14Shadow, 0x20);
    // The palette shadow changed.
    gSys.objPalDirty |= 0x4000;
    create_status_objects();
    owner->fn = hero_select_begin;
}

void hero_select_begin(struct TaskNode *owner)
{
    s32 hero;
    s32 k;
    u32 pick;
    place_at_active(0xF);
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
    setup_status_panel();
    set_status_entry(gWorld->commandCount, gWorld->commands, 0);
    gWorld->menuMode = 0;
    gWorld->active->body.touchFlags.bits.hitMario = 0;
    owner->fn = hero_select_step;
}

/* Fig.mode bits 1-2: the side a figure is on (hero_select_target picks from side 2). */
#define FIG_SIDE(fig) (((u32)(fig)->body.mode.byte << 29) >> 30)

/* Fig.attackFlags bit of a figure that can't be picked as a target. */
#define FIG_UNTARGETABLE 0x20

/* Fig.flags7F as bits (bit 3: set while the figure is busy choosing, hero_select_step) */
struct FigFlags7F
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 rest : 4;
};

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

/* Runs one frame of the hero-select menu: moves the status cursor, shows the
 * chosen row's text, and when the cursor is confirmed opens the matching
 * sub-menu (attack, item, mark, or leaving the menu for the setup screens). */
void hero_select_step(struct TaskNode *owner)
{
    u32 cursor;
    u8 command;
    void (*next_state)(struct TaskNode *);

    hero_select_input();
    cursor = status_cursor_step(gWorld->commandCursor, gWorld->commandCount);
    gWorld->command = gWorld->commands[cursor];
    command = gWorld->command;
    if (cursor != gWorld->commandCursor)
    {
        gWorld->commandCursor = cursor;
        show_slot4_text_left((void *)((u32 *)gStatusTable[gSys.lang])[command]);
        gWorld->brosAttackRows = NULL;
    }
    if (slot_marker_step(cursor) == 0)
    {
        return;
    }
    switch (command)
    {
    case COMMAND_SOLO:
        if (gWorld->soloCount > 1)
        {
            gWorld->active->body.touchFlags.bits.hitMario = 1;
            set_world_mode_byte(1);
            set_world_effect(LIST_SOLO);
            owner->fn = hero_select_cursor;
            release_slot4_tiles();
        }
        else
        {
            gWorld->soloAttack = command;
            hero_select_target();
        }
        break;
    case COMMAND_BROS:
        gWorld->active->body.touchFlags.bits.hitMario = 1;
        set_world_mode_byte(3);
        set_world_effect(LIST_BROS);
        gWorld->brosAttackRows = (gWorld->active == gWorld->slots[HERO_SLOT_A]) ? gStatusRowA : gStatusRowB;
        queue_obj_upload_entry();
        owner->fn = hero_select_pick_step;
        break;
    case COMMAND_ITEM:
        gWorld->active->body.touchFlags.bits.hitMario = 1;
        gWorld->itemCursor |= CURSOR_AWAY;
        set_world_mode_byte(6);
        owner->fn = hero_select_frame;
        set_world_effect(LIST_ITEMS);
        queue_mark_display();
        break;
    case COMMAND_FLEE:
        state_status_release(gWorld->statusObj);
        release_marker_object();
        command &= gWorld->ko.byte;
        next_state = state_setup_menu;
        if (command == 0)
        {
            next_state = state_wait_free_slots;
        }
        owner->fn = next_state;
        owner->obj = state_wait_free_slots;
        release_slot4_tiles();
        return;
    default:
        return;
    }
    set_status_word();
}

/* Confirms the hero's target: when pick_target_by_input is done, takes the figure on side 2 under the
 * target cursor (or else the leftmost one), shows its name, stores the target, and sets the hero's
 * animation row from the chosen command in attackFlags bits 0-4. Animation tables: gAnim278
 * is Mario's (list[6]), gAnim374 Luigi's. */
void hero_select_target(void)
{
    struct ActorPart *hero;
    struct ActorPart *target;
    struct ActorPart *fig;
    struct Sys *sys;
    s32 i;
    u32 animRow;
    u8 *flags110;
    u32 oldFlags;
    s32 newFlags;
    const struct Attack *attack;

    hero = gWorld->active;
    if ((u8)pick_target_by_input(hero, 2) != 0)
    {
        target = NULL;
        i = 0;
        sys = &gSys;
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
        hero->body.owner = &target->body;
        show_slot4_text_centered((void *)(*(*(u32 ***)target->template)[sys->lang]));
        status_anim_start();
        set_status_entry(1, NULL, 0);
        clear_world_effect();
        refresh_world_object(target, 0xD);
        set_world_mode_byte(2);
        /* the chosen command (command, bits 0-6) becomes the hero's animation row, bits 0-4 of attackFlags */
        animRow = gWorld->soloAttack & 0x7F;
        flags110 = &hero->attackFlags.byte;
        animRow &= 0x1F;
        oldFlags = *flags110;
        newFlags = ~0x1F;
        newFlags &= oldFlags;
        newFlags |= animRow;
        *flags110 = newFlags;
        if (hero == gWorld->slots[HERO_SLOT_A])
            attack = gAnim278 + (((u32)newFlags << 27) >> 27);
        else
            attack = gAnim374 + (((u32)newFlags << 27) >> 27);
        hero->body.attack = attack;
        gWorld->targetMode = SIDE_ENEMY;
        set_slot_value(0x77, -1);
        gWorld->stateTask.fn = hero_marker_create;
    }
}

/* Hero-select cursor step. When status_cursor_step returns a row other than the stored one, the
   choice is confirmed: the active figure leaves its busy state, is placed back at its spot and the
   menu returns to hero_select_step. Otherwise the up/down keys move the selection over the rows
   (wrapping), the marker follows it, and a press on a row sends the figure to pick a target or plays
   the refusal sound. */
void hero_select_cursor(struct TaskNode *owner)
{
    struct ActorPart *active;
    s32 cursor;
    s32 last;

    if (!gWorld->hitFlags.bits.blocksKeys && (gSys.keys[0].pressed & 0x300))
        set_slot_value(0x15F, -1);
    active = gWorld->active;
    hero_select_input();
    cursor = status_cursor_step(gWorld->commandCursor, gWorld->commandCount);
    if (cursor != (gWorld->commandCursor & CURSOR_ENTRY))
    {
        struct Actor *body = &active->body;

        active->body.touchFlags.bits.hitMario = 0;
        if (body->sprite->anim == 0)
            sprite_set_action(body, 1, 0, 0);
        if (body->sprite->anim == 0xE)
            sprite_set_action(body, 1, 0, 0);
        active->body.touchFlags.bits.hitMario = 0;
        body->owner = NULL;
        clear_world_effect();
        place_at_active(0xF);
        gWorld->soloAttack = 0xFF;
        gWorld->soloCursor |= CURSOR_AWAY;
        gWorld->commandCursor = cursor | CURSOR_AWAY;
        set_world_mode_byte(0);
        owner->fn = hero_select_step;
    }
    else
    {
        cursor = gWorld->soloCursor & CURSOR_ENTRY;
        last = gWorld->soloCount - 1;
        if (gSys.keys[1].fired & 0x40)
        {
            if (last != 0)
                set_slot_value(0x5F, -1);
            cursor--;
        }
        if (gSys.keys[1].fired & 0x80)
        {
            if (last != 0)
                set_slot_value(0x5F, -1);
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
            update_slot_marker(
                cursor, LIST_SOLO,
                ((u8)((gWorld->active->status >> STATUS_SEALED_SHIFT) >> gWorld->soloAttack) ^ 1) & 1, 0);
            gWorld->cursorObj->sprite->priority.byte = 0;
        }
        if (slot_marker_step(gWorld->commandCursor & CURSOR_ENTRY) > 0)
        {
            if (((u8)((gWorld->active->status >> STATUS_SEALED_SHIFT) >> gWorld->soloAttack) ^ 1) & 1)
                hero_select_target();
            else
                set_slot_value(0x47, -1);
        }
    }
}

void hero_select_pick_step(struct TaskNode *owner)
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
    hero_select_input();
    cursor = status_cursor_step(gWorld->commandCursor, gWorld->commandCount);
    if (cursor != (gWorld->commandCursor & CURSOR_ENTRY))
    {
        struct Actor *body = &active->body;

        active->body.touchFlags.bits.hitMario = 0;
        if (body->sprite->anim == 0)
            sprite_set_action(body, 1, 0, 0);
        if (body->sprite->anim == 0xE)
            sprite_set_action(body, 1, 0, 0);
        body->owner = NULL;
        clear_world_effect();
        place_at_active(0xF);
        gWorld->brosAttack = 0xFF;
        gWorld->brosCursor |= CURSOR_AWAY;
        gWorld->commandCursor = cursor | CURSOR_AWAY;
        set_world_mode_byte(0);
        owner->fn = hero_select_step;
        return;
    }

    cursor = gWorld->brosCursor & CURSOR_ENTRY;
    last = gWorld->brosCount - 1;
    if (gSys.keys[1].fired & 0x40)
    {
        if (last != 0)
            set_slot_value(0x5F, -1);
        cursor--;
    }
    else if (gSys.keys[1].fired & 0x80)
    {
        if (last != 0)
            set_slot_value(0x5F, -1);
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
    if (gSys.keys[1].pressed & 0x100)
    {
        set_slot_value(0x5F, -1);
        level++;
    }
    else if (gSys.keys[1].pressed & 0x200)
    {
        set_slot_value(0x5F, -1);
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
        update_slot_marker(cursor, LIST_BROS,
                           ((u8)((gWorld->active->status >> STATUS_SEALED_SHIFT) >> kind) ^ 1) & 1, cost);
        gWorld->cursorObj->sprite->priority.byte = 0;
        show_slot4_text_left((void *)row->text[gSys.lang][1]);
        upload_obj_tiles((u16)level);
    }
    else if (level != oldLevel)
    {
        gWorld->turnFlags.bits.brosLevel = level;
        gWorld->brosLevels = (gWorld->brosLevels & ~(3 << (sel * 2))) | (level << (sel * 2));
        set_world_effect(LIST_BROS);
        upload_obj_tiles((u16)level);
    }
    tile_upload_step(level);
    if (slot_marker_step(gWorld->commandCursor & CURSOR_ENTRY) <= 0)
        return;

    need = level <= 1 ? row->costEarly : row->cost;
    if (need <= active->bp)
    {
        u16 bits = active->status >> STATUS_SEALED_SHIFT;

        if (sel > 2 ? !(bits & (sel <= 5 ? 2 : 4)) : (bits ^ 1) & 1)
        {
            if ((u8)pick_target_by_input(active, 2) != 0)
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
                active->body.owner = &best->body;
                show_slot4_text_centered((void *)(*(*(u32 ***)best->template)[gSys.lang]));
                clear_world_effect();
                refresh_world_object(best, 0xD);
                status_anim_start();
                set_status_entry(1, NULL, 0);
                set_world_mode_byte(5);
                active->attackFlags.bits.attack = sel + 3;
                gWorld->targetMode = SIDE_ENEMY;
                owner->fn = hero_marker_create;
            }
            set_slot_value(0x77, -1);
            return;
        }
    }
    set_slot_value(0x47, -1);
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

/* Back to the command blocks: the body stands, loses its target and is busy again. */
static inline void hero_actor_cancel(struct Actor *actor)
{
    hero_actor_stand(actor);
    actor->owner = NULL;
    ((struct FigFlags7F *)((u8 *)actor + 0x77))->bit3 = 1;
}

/* Hero select, item cursor: a cancel or a repeat-key step moves the cursor over the item list,
   the item's name is shown, and the item's marks are set. When the item can be used on one of the
   two heroes, the target is picked (the active hero or a candidate) and the marker state is
   started; otherwise the buzzer plays. If the step-cursor check at the top moved, the owner goes
   to hero_select_step instead. */
void hero_select_frame(struct TaskNode *owner)
{
    struct ActorPart *active;
    s32 cursor;
    s32 lastIndex;
    u32 item;
    s32 markStep;
    s32 i;
    s32 canUse;
    struct ActorPart *fig;
    struct ActorPart *target;

    if (!gWorld->hitFlags.bits.blocksKeys && (gSys.keys[0].pressed & 0x300))
        set_slot_value(0x15F, -1);
    active = gWorld->active;
    hero_select_input();
    cursor = status_cursor_step(gWorld->commandCursor, gWorld->commandCount);
    if (cursor != (gWorld->commandCursor & CURSOR_ENTRY))
    {
        struct Actor *body = &active->body;

        active->body.touchFlags.bits.hitMario = 0;
        if (body->sprite->anim == 0)
            sprite_set_action(body, 1, 0, 0);
        if (body->sprite->anim == 0xE)
            sprite_set_action(body, 1, 0, 0);
        body->owner = NULL;
        clear_world_effect();
        place_at_active(0xF);
        set_mark_state(0, 0);
        set_mark_state(1, 0);
        gWorld->item = 0xFF;
        gWorld->commandCursor = cursor | CURSOR_AWAY;
        set_world_mode_byte(0);
        owner->fn = hero_select_step;
        return;
    }

    cursor = gWorld->itemCursor & CURSOR_ENTRY;
    lastIndex = gWorld->itemCount - 1;
    if (gSys.keys[1].fired & 0x40)
    {
        if (lastIndex != 0)
            set_slot_value(0x5F, -1);
        cursor--;
    }
    if (gSys.keys[1].fired & 0x80)
    {
        if (lastIndex != 0)
            set_slot_value(0x5F, -1);
        cursor++;
    }
    if (cursor < 0)
        cursor = lastIndex;
    if (cursor > lastIndex)
        cursor = 0;
    gWorld->item = gWorld->items[cursor];
    item = gWorld->item;
    gWorld->usedItem = &gItemTable[item];
    if (!(u8)is_state_busy())
    {
        switch (gWorld->usedItem->kind)
        {
        case ITEM_KIND_HEAL_HP:
            set_mark_state(0, 2);
            set_mark_state(1, 2);
            break;
        case ITEM_KIND_HEAL_BP:
            set_mark_state(0, 1);
            set_mark_state(1, 1);
            break;
        default:
            set_mark_state(0, 0);
            set_mark_state(1, 0);
            break;
        }
    }
    if (cursor != gWorld->itemCursor)
    {
        register u8 zero asm("r0");

        gWorld->itemCursor = cursor;
        update_slot_marker(cursor, LIST_ITEMS, 1, 0);
        gWorld->cursorObj->sprite->priority.byte = zero = 0;
        show_slot4_text_left(gItemTable[item].names[gSys.lang][1]);
    }
    markStep = slot_marker_step(gWorld->commandCursor & CURSOR_ENTRY);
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
        set_slot_value(0x77, -1);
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
                fig = candidate_for_slot(active);
                if (active->hp < active->maxHp || fig == NULL || fig->body.mode.bits.side == SIDE_OUT)
                    target = active;
                else
                    target = fig;
                gWorld->targetMode = SIDE_HERO;
            }
            active->body.owner = &target->body;
            owner->fn = hero_marker_create;
            break;
        case ITEM_KIND_REVIVE:
            target = candidate_for_slot(active);
            active->body.owner = &target->body;
            gWorld->targetMode = SIDE_OUT;
            owner->fn = hero_marker_create;
            break;
        case ITEM_KIND_HEAL_BP:
        {
            struct ActorPart *cand = candidate_for_slot(active);

            if (active->bp < active->maxBp || cand == NULL || cand->body.mode.bits.side == SIDE_OUT)
                target = active;
            else
                target = cand;
            active->body.owner = &target->body;
            gWorld->targetMode = SIDE_HERO;
            owner->fn = hero_marker_create;
            break;
        }
        case 12:
        {
            struct ActorPart *cand = candidate_for_slot(active);

            if (active->hp < active->maxHp || active->bp < active->maxBp || cand == NULL ||
                cand->body.mode.bits.side == SIDE_OUT)
                target = active;
            else
                target = cand;
            gWorld->targetMode = SIDE_HERO;
            active->body.owner = &target->body;
            owner->fn = hero_marker_create;
            break;
        }
        case 2:
            fig = candidate_for_slot(active);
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
            active->body.owner = &target->body;
            owner->fn = hero_marker_create;
            break;
        case 13:
        case 14:
            candidate_for_slot(active);
            target = active;
            active->body.owner = &active->body;
            gWorld->targetMode = SIDE_HERO;
            owner->fn = hero_marker_create;
            break;
        default:
            set_slot_value(0x47, -1);
            return;
        }

        status_anim_start();
        set_status_entry(1, NULL, 0);
        clear_world_effect();
        if (target != NULL)
        {
            if (gWorld->targetMode & TARGET_BOTH)
                show_slot4_text_centered(gStatusTextTable[gSys.lang][2]);
            else if (target->id < 0)
                show_slot4_text_centered(gStatusTextTable[gSys.lang][~target->id]);
            else
                show_slot4_text_centered((void *)(*target->template->names[gSys.lang]));
            if (target->body.mode.bits.side == SIDE_HERO)
                refresh_world_object(target, 0x11);
            else
                refresh_world_object(target, 0xD);
        }
        set_world_mode_byte(7);
        active->attackFlags.bits.attack = 0x1F;
    }
    else
    {
        set_slot_value(0x47, -1);
    }
}

void hero_marker_sync(void)
{
    struct ActorPart *active = gWorld->active;
    struct Actor *target = active->body.owner;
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
        figp = &gWorld->slots[HERO_SLOT_A];
        if (FIG_SIDE(*figp) != SIDE_OUT || (*figp)->attackFlags.bits.untargetable)
            figp = &gWorld->slots[HERO_SLOT_B];
        m->x = (*figp)->body.baseX + ((*figp)->setup->ofsX << 8);
        m->y = (*figp)->body.baseY + ((*figp)->setup->ofsY << 8);
        m->z = (*figp)->body.baseZ + 0x2000;
        m->flags.bits.flip = 1;
        m = m->next;
    }
    for (; m != NULL; m = m->next)
        m->x = 0x80000000;
}

/* Builds the target markers once the hero has none (marker80): a marker sprite (0x7001, frame 0x16)
   in gWorld->targetMarks with one sprite node per figure on side (targetMode & 0x7F) that can be targeted,
   or a single node in mode 3, which hero_marker_sync then places. With targetMode bit 7 set it also
   puts a second marker (frame, b23 and h2A + 1 taken from the hero's sprite) next to the active
   figure's candidate (markerSprite), and the menu goes on in state_hero_menu_marker, else in
   state_hero_menu_plain. */
void hero_marker_create(struct TaskNode *owner)
{
    struct StatusTask *panel;
    struct SpriteNode *node;
    struct ActorPart **figSlot;
    struct ActorPart *fig;
    struct ActorPart *cand;
    struct Sprite *sprite;
    u32 side;
    u32 mode;
    s32 i;

    if (gWorld->cursorObj->motionLeft != 0)
        return;
    figSlot = gWorld->slots;
    gWorld->targetMarks = sprite_node_take();
    gWorld->targetMarks->sprite = spawn_obj_by_id(0x7001, 0x16, 1, 1);
    sprite_entry_update(gWorld->targetMarks->sprite);
    mode = gWorld->targetMode;
    if (mode != SIDE_OUT)
    {
        /* a node for each targetable figure on that side, two figures per pass */
        side = mode & TARGET_SIDE;
        gWorld->targetMarks->chain = NULL;
        for (i = 7; i >= 0; i -= 2)
        {
            fig = figSlot[0];
            if (FIG_SIDE(fig) == side)
            {
                if (!fig->attackFlags.bits.untargetable)
                {
                    node = sprite_node_alloc(0x80000000, 0, 0);
                    node->next = gWorld->targetMarks->chain;
                    gWorld->targetMarks->chain = node;
                }
            }
            fig = figSlot[1];
            if (FIG_SIDE(fig) == side)
            {
                if (!fig->attackFlags.bits.untargetable)
                {
                    node = sprite_node_alloc(0x80000000, 0, 0);
                    node->next = gWorld->targetMarks->chain;
                    gWorld->targetMarks->chain = node;
                }
            }
            figSlot += 2;
        }
    }
    else
    {
        node = sprite_node_alloc(0x80000000, 0, 0);
        node->next = NULL;
        gWorld->targetMarks->chain = node;
    }
    hero_marker_sync();
    panel = gWorld->statusObj;
    panel->index = 0;
    panel->hopSpeed = 0;
    if (gWorld->targetMode & TARGET_BOTH)
    {
        cand = active_candidate(gWorld->active);
        if (cand != NULL)
        {
            sprite = spawn_obj_by_id(0x7001, gWorld->cursorObj->sprite->anim, 2, 1);
            sprite_entry_update(sprite);
            sprite->x = (cand->body.baseX / 0x100) + 0x20;
            sprite->y = (cand->body.baseY / 0x100) - 4;
            sprite->frame = gWorld->cursorObj->sprite->frame;
            sprite->frameTime = gWorld->cursorObj->sprite->frameTime + 1;
            gWorld->markerSprite = sprite;
        }
        owner->fn = state_hero_menu_marker;
    }
    else
    {
        owner->fn = state_hero_menu_plain;
    }
}

extern u8 **gHeroMenuTextA[];

void state_hero_menu_plain(struct TaskNode *owner)
{
    struct ActorPart *fig;
    struct Actor *target;
    struct Actor *actor;
    s32 idx;
    s32 i;

    fig = gWorld->active;
    target = fig->body.owner;
    pick_target_by_input(fig, gWorld->targetMode);
    if (target != fig->body.owner)
    {
        target = fig->body.owner;
        if (target == NULL)
        {
            show_slot4_text_centered(gHeroMenuTextA[gSys.lang][0]);
            place_at_active(0xF);
            gWorld->active->body.touchFlags.bits.hitMario = 0;
        }
        else
        {
            struct ActorPart *owner28 = target->part;
            s16 hero = owner28->id;

            if (hero < 0)
            {
                u8 **text = gStatusTextTable[gSys.lang];

                if (hero != -1)
                    text++;
                show_slot4_text_centered(*text);
            }
            else
            {
                show_slot4_text_centered((void *)(*(*((u32 ***)owner28->template))[gSys.lang]));
            }
            if (target->mode.bits.side == SIDE_HERO)
                refresh_world_object(target->part, 0x11);
            else
                refresh_world_object(target->part, 0xD);
            gWorld->active->body.touchFlags.bits.hitMario = 1;
        }
        hero_marker_sync();
        set_slot_value(0x5F, -1);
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
        case 2:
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
                set_slot_value(0x47, -1);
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
            gWorkBuf->savedState = state_stop_menu_obj;
            owner->fn = state_free_saved_list;
            for (i = 0; i < 8; i++)
                gWorld->slots[i]->turns.bits.poseCached = 0;
            gWorld->ko.bits.marksHeld = 1;
        }
        else
        {
            set_slot_value(0x60, -1);
            gWorkBuf->savedState = state_active_obj_release;
            owner->fn = state_free_saved_list;
            for (i = 0; i < 8; i++)
                gWorld->slots[i]->turns.bits.poseCached = 0;
            gWorld->ko.bits.marksHeld = 1;
        }
        state_status_release(gWorld->statusObj);
        release_marker_object();
        spawn_linked_children();
        spawn_timer_child();
        sprite_refresh_display();
        return;
    }

    hero_select_input();
    i = slot_marker_step(0);
    if (gWorld->turnFlags.bits.noCancel)
        return;
    if (i >= 0 && !(gSys.keys[1].pressed & 0x300))
        return;
    actor = &fig->body;
    hero_actor_cancel(actor);
    switch (gWorld->command)
    {
    case COMMAND_SOLO:
        if (gWorld->soloCount > 1)
        {
            gWorld->soloCursor |= CURSOR_AWAY;
            set_world_mode_byte(1);
            set_world_effect(LIST_SOLO);
            release_slot4_tiles();
            status_anim_wait();
            set_status_entry(gWorld->commandCount, gWorld->commands, 0);
            gWorkBuf->savedState = hero_select_cursor;
            owner->fn = state_free_saved_list;
        }
        else
        {
            actor->touchFlags.bits.hitMario = 0;
            fig->body.owner = NULL;
            place_at_active(0xF);
            gWorld->soloAttack = 0xFF;
            gWorld->commandCursor |= CURSOR_AWAY;
            set_world_mode_byte(0);
            status_anim_wait();
            set_status_entry(gWorld->commandCount, gWorld->commands, 0);
            gWorkBuf->savedState = hero_select_step;
            owner->fn = state_free_saved_list;
        }
        break;
    case COMMAND_BROS:
        gWorld->brosCursor |= CURSOR_AWAY;
        set_world_mode_byte(3);
        set_world_effect(LIST_BROS);
        status_anim_wait();
        set_status_entry(gWorld->commandCount, gWorld->commands, 0);
        queue_obj_upload_entry();
        gWorkBuf->savedState = hero_select_pick_step;
        owner->fn = state_free_saved_list;
        break;
    case COMMAND_ITEM:
        gWorld->itemCursor |= CURSOR_AWAY;
        set_world_mode_byte(6);
        set_world_effect(LIST_ITEMS);
        status_anim_wait();
        set_status_entry(gWorld->commandCount, gWorld->commands, 0);
        gWorkBuf->savedState = hero_select_frame;
        owner->fn = state_free_saved_list;
        break;
    }
    if (gWorld->commandCursor & CURSOR_AWAY)
        setup_status_panel();
    set_slot_value(0x61, -1);
}

/*
 * Battle state: the acting bro picks the target of a command that acts on both
 * bros (gWorld->markerSprite is the cursor sprite over the partner). The d-pad moves
 * the target; once one is picked, confirming stores the command for this bro and
 * starts it (or buzzes when neither bro could use it: both at full HP); the cancel
 * block or R/L goes back to the command blocks.
 */
void state_hero_menu_marker(struct TaskNode *owner)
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
    target = bro->body.owner;
    pick_target_by_input(bro, gWorld->targetMode);
    if (target != bro->body.owner)
    {
        /* the target changed: update the help text, the cursor and the marker */
        target = bro->body.owner;
        if (target == NULL)
        {
            show_slot4_text_centered(gHeroMenuTextA[gSys.lang][0]);
            place_at_active(0xF);
            gWorld->active->body.touchFlags.bits.hitMario = 0;
            if (gWorld->markerSprite != NULL)
                obj_detach_active(gWorld->markerSprite);
        }
        else
        {
            show_slot4_text_centered(gStatusTextTable[gSys.lang][2]);
            refresh_world_object(target->part, 0x11);
            gWorld->active->body.touchFlags.bits.hitMario = 1;
            if (gWorld->markerSprite != NULL)
            {
                sprite_entry_update(gWorld->markerSprite);
                gWorld->markerSprite->frame = 0;
                /* draw the marker just above the leader's sprite */
                gWorld->markerSprite->frameTime = gWorld->cursorObj->sprite->frameTime + 1;
            }
        }
        hero_marker_sync();
        set_slot_value(0x5F, -1);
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
            obj_release_node(gWorld->markerSprite);
            gWorld->markerSprite = NULL;
        }
        bro1 = gWorld->fig[0];
        bro2 = gWorld->fig[1];
        /* only useful if a bro still standing is below max HP */
        if (!((bro1->body.mode.bits.side == SIDE_HERO && bro1->hp < bro1->maxHp) ||
              (bro2 != NULL && bro2->body.mode.bits.side == SIDE_HERO && bro2->hp < bro2->maxHp)))
        {
            set_slot_value(0x47, -1);
        }
        else
        {
            gWorkBuf->savedState = state_stop_menu_obj;
            owner->fn = state_free_saved_list;
            for (i = 0; i < 8; i++)
                gWorld->slots[i]->turns.bits.poseCached = 0;
            gWorld->ko.bits.marksHeld = 1;
            state_status_release(gWorld->statusObj);
            release_marker_object();
            spawn_linked_children();
            spawn_timer_child();
            sprite_refresh_display();
        }
    }
    else
    {
        hero_select_input();
        blockResult = slot_marker_step(0);
        if (!gWorld->turnFlags.bits.noCancel &&
            (blockResult < 0 || (gSys.keys[1].pressed & (R_BUTTON | L_BUTTON))))
        {
            /* back out to the command blocks */
            if (gWorld->markerSprite != NULL)
            {
                obj_release_node(gWorld->markerSprite);
                gWorld->markerSprite = NULL;
            }
            hero_actor_stand(broActor);
            broActor->owner = NULL;
            broActor->touchFlags.bits.hitMario = 1;
            gWorld->itemCursor |= CURSOR_AWAY;
            set_world_mode_byte(6);
            set_world_effect(LIST_ITEMS);
            status_anim_wait();
            set_status_entry(gWorld->commandCount, gWorld->commands, 0);
            gWorkBuf->savedState = hero_select_frame;
            owner->fn = state_free_saved_list;
            if (gWorld->commandCursor & CURSOR_AWAY)
                setup_status_panel();
            set_slot_value(0x61, -1);
        }
    }
}
