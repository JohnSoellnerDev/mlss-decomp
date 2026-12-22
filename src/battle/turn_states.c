/* Battle turn state machine: choosing the acting bro, joint moves, hero select and the hero
 * menu. */

#include "global.h"
#include "struct/party.h"
#include "struct/bro_attack_flags.h"
#include "struct/bit4_bits.h"
#include "struct/world.h"
#include "struct/state_owner.h"
#include "struct/status_row.h"
#include "struct/sys.h"
#include "struct/byte_bits.h"
#include "struct/sys_keys.h"
#include "struct/menu_owner.h"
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
#include "struct/world_slot_rec.h"
#include "struct/world_state.h"
#include "struct/actor.h"
#include "struct/draw_node.h"
#include "struct/sprite_node.h"

#define WORLD ((struct WorldState *)gWorld)

/* Starts a scene: turns on the serial link, puts every world part back at its home position,
   sets the two brothers' motions for their current poses, lists the party slots that are in use
   (unit ids 1..17, not 0xFF) into unk32C, and moves the task on to state_prepare_world. */
void world_begin_scene(u32 *task)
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
        if (hero->gearEffect[0] == 8)
            anim_set_motion_a(hero, 0x180, 200);
        if (hero->gearEffect[1] == 0x16)
            anim_set_motion_b(hero, 0x180, 200);
        gWorld->figMode2C0.bits.bro2Pose = hero->gearEffect[1] == 0xC   ? 1
                                           : hero->gearEffect[1] == 0xD ? 2
                                                                        : 0;
    }
    hero = gWorld->fig[0];
    if (hero->gearEffect[0] == 8)
        anim_set_motion_a(hero, 0x180, 200);
    if (hero->gearEffect[1] == 0x16)
        anim_set_motion_b(hero, 0x180, 200);
    listCount = 0;
    slotList = WORLD->unk32C;
    slotFlags = gParty->items;
    for (slot = 0; slot < 18; slot++)
    {
        if (slotFlags[slot] != 0xFF && slotFlags[slot] != 0)
        {
            slotList[listCount] = slot;
            listCount++;
        }
    }
    gWorld->count2 = listCount;
    gWorld->unk2BB = 1;
    task[1] = (u32)state_prepare_world;
}

/* State: once the world entry is ready, loads the VRAM tiles, clears the text pointers, resets both
 * brothers' bytes at 0x34A, fills 0x200 bytes of sprite VRAM (0x06017600) with 0x33, sets world mode
 * bits 2 and the current flags, and moves the task on to world_objects_tick. */
void state_prepare_world(u32 *task)
{
    u8 ready;
    s32 bro;

    ready = world_entry_ready();
    if (ready == 0)
    {
        load_vram_tiles(gWorld->slot4);
        set_text_ptrs(0);
        for (bro = 0; bro < 2; bro++)
        {
            gWorld->pick34A[0][bro] = 0xFF;
            gWorld->pick34A[1][bro] = 0xFF;
            gWorld->pick34A[2][bro] = 0xFF;
            gWorld->slot350[bro] = 0x80;
        }
        ((void (*)(u32, void *, u32))gMemRoutines)(0x33333333, (void *)0x06017600, 0x200);
        gWorld->mode.bits.lo2 = 2;
        set_cur_flags_both(1);
        ((struct WorldSlotRec *)gWorld->oldEffect)->unkA = ready;
        task[1] = (u32)world_objects_tick; /* the task's state */
    }
}

/* Ends the world's eight objects (WORLD->parts; each holds an actor at +8): runs each one's
   callback once, and takes each one that still has a sprite off the object list, clearing its motion
   (+0xB6..+0xBB), flag bits and callbacks. Then clears the list entries and goes on to
   state_select_target, or to state_wait_free_slots while world byte 4 or 5 is 0. */
void world_objects_tick(u32 *owner)
{
    s32 i;
    u8 *part;
    u8 *parts;
    s32 off;
    u32 zero;
    void (*next)(void);
    void (*callback)(u8 *);

    for (i = 0, zero = 0; i < 8; i++)
    {
        parts = (u8 *)gWorld;
        off = i << 2;
        parts = parts + 0x58; /* WORLD->parts */
        part = *(u8 **)(parts + off);
        callback = *(void (**)(u8 *))(part + 0x70);
        if (callback != NULL)
        {
            callback(part + 8);
        }
        /* WorldPart.gfx: the actor has a sprite */
        if (*(void **)(part + 0x10) != NULL)
        {
            obj_list_remove((struct Actor *)(part + 8));
            *(u16 *)(part + 0xB6) = zero;
            *(u16 *)(part + 0xB8) = zero;
            *(u16 *)(part + 0xBA) = zero;
            part[0x7E] &= 0x7F;
            ((struct Bit4Bits *)(part + 0x80))->bit4 = 0;
            *(u32 *)(part + 0x74) = zero;
            *(u32 *)(part + 0x70) = zero;
            *(u32 *)(part + 0x5C) = zero;
        }
    }
    clear_list_entries();
    if (gWorld->unk4 == 0 || gWorld->unk5 == 0)
    {
        next = (void (*)(void))state_wait_free_slots;
    }
    else
    {
        next = (void (*)(void))state_select_target;
    }
    owner[1] = (u32)next; /* the owner task's state */
}

/* Picks the next acting figure for the state's turn: among the eight world parts whose ctrl bits (0x7E & 6)
   are 2 or 4 and which are not busy (0x110 bit 7), the one with the highest score (speed at 0x106 times
   0x11C / 256; a part at 0x12C == 0xE scores highest) wins, ties broken at random. The second bro can
   replace the pick depending on bro2Pose. With no candidate, the parts are released and the skip counter
   goes up. Otherwise the figure is marked busy, its turn count goes up and the task starts state_start. */
void state_select_target(u32 *task)
{
    struct ActorPart *target;
    s32 bestScore;
    s32 ties;
    s32 luigiBlocked;
    s32 i;
    struct ActorPart *cand;
    s32 score;
    s32 ctrl;
    struct ActorPart *bro;
    u16 turns;
    u32 zero;

    target = NULL;
    bestScore = 0;
    ties = 0;
    luigiBlocked = 0;
    if (gWorld->figMode2C0.bits.bro2Pose != 0)
    {
        cand = gWorld->fig[0];
        luigiBlocked = 0;
        if ((cand->body.mode.byte & 6) == 2 && ~(cand->status & 0x300) != 0 &&
            (gWorld->fig[1]->flags110.byte & 0x80) == 0)
        {
            luigiBlocked = 1;
        }
    }
    for (i = 0; i < 8; i++)
    {
        cand = gWorld->slots[i];
        ctrl = cand->body.mode.byte & 6;
        if (ctrl != 2 && ctrl != 4)
            continue;
        if (cand->flags110.byte & 0x80)
            continue;
        if (cand->id == -2 && luigiBlocked && (gWorld->fig[0]->flags110.byte & 0x80) == 0)
            continue;
        if (cand->gearEffect[1] != 0xE)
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
            if ((cand->body.mode.byte & 6) != 6)
                cand->flags110.byte &= 0x7F;
        }
        gWorld->unk2BB++;
        return;
    }
    if (luigiBlocked)
    {
        bro = gWorld->fig[1];
        if ((bro->body.mode.byte & 6) == 2)
        {
            switch (gWorld->figMode2C0.bits.bro2Pose)
            {
            case 1:
                if (gWorld->fig[0]->flags110.byte & 0x80)
                    target = bro;
                break;
            case 2:
                if (target->id == -1)
                    target = bro;
                break;
            }
        }
    }
    if (target->gearEffect[1] == 0x15)
    {
        switch ((u32)rand_below(3, mt19937_next()))
        {
        case 0:
            target->status &= 0xF3FF;
            break;
        case 1:
            anim_chance_start(target, 200);
            break;
        case 2:
            anim_bit400_step(target, 200);
            break;
        }
        target->turns.word &= 0xFFFC7FFF;
    }
    WORLD->unk7C = target;
    target->flags110.bits.hadTurn = 1;
    turns = target->turnCount + 1;
    zero = 0;
    target->turnCount = turns;
    task[1] = (u32)state_start;
    spawn_slot_markers();
    *(u16 *)(task + 6) = zero;
    if (target->id < 0)
    {
        release_slot_objects();
        if (target->gearEffect[1] == 0xB)
            *(u16 *)(task + 6) = 1;
        if (target->gearEffect[0] == 3)
            *(u16 *)(task + 6) |= 2;
    }
}

struct FigWorld
{
    u8 filler0[0xB];
    u8 unkB;
    u8 flags0C;
    u8 filler0D[0x40 - 0xD];
    u32 unk40;
    u8 filler44[0x58 - 0x44];
    struct ActorPart *list[8];
    u8 filler78[0x7C - 0x78];
    struct ActorPart *cur;
    struct ActorPart *fig[2];
    u8 filler88[0x2C0 - 0x88];
    u8 flags2C0;
    u8 filler2C1;
    s8 scroll[3];          /* first list entry shown, per list kind */
    s8 cursorRow[3];       /* cursor row in the 5 shown, per list kind */
    s8 savedScroll[2][3];  /* scroll[] of each hero's last turn */
    s8 savedRow[2][3];     /* cursorRow[] of each hero's last turn */
    u8 filler2D4[0x314 - 0x2D4];
    u16 unk314;
    u16 unk316;
    u32 tierBits;
    u8 status31C[0x320 - 0x31C];
    u8 list0[3];           /* entries of list kind 0 */
    u8 list1[0x32C - 0x323];
    u8 list2[0x33E - 0x32C];
    u8 unk33E;
    u8 count[3];           /* entries in each list */
    u8 unk342;
    u8 sel[3];             /* selected entry (low 7 bits), per list kind */
    u8 filler346[0x349 - 0x346];
    u8 unk349;
    u8 pick0[2];           /* each hero's last pick in list 0 */
    u8 pick1[2];
    u8 pick2[2];
    u8 unk350[2];
    u8 unk352;
    u8 filler353[0x3A5 - 0x353];
    u8 unk3A5;
};

struct FigBits
{
    u8 mode : 2;
    u8 bit2 : 1;
} __attribute__((packed));

// HeroData.slot (Battler.slot) of the brothers
#define SLOT_HERO_A -1
#define SLOT_HERO_B -2

// First sprite image of each bro's battle set (sprite_set_action's arg); hero B's is 0x2F further on.
#define IMAGES_HERO_A 0x2039
#define IMAGES_HERO_B 0x2068

struct ObjMode12
{
    u8 filler0[0x12];
    u8 lo : 1;
    u8 mode : 2;
    u8 hi : 5;
};

struct FigObj
{
    u8 filler0[4];
    u32 unk4;
    u32 unk8;
    u8 filler0C[0x10 - 0xC];
    u16 unk10;
};

struct Actor;

/* Starts the active bro's turn: the turn goes on to state_ready_check when owner->unk18 is set, else to
   state_wait_menu. Status bits 8-9 (0x100, 0x200) count down in timer12; when it runs out, bit 8 is
   lifted by anim_bit100_release, or for bit 9 the bro is put back on the ground with action 5 and the
   bits are cleared. That turn first runs the follow-up (state_call_saved_if_flag /
   state_call_active_callback) and keeps the chosen state as the saved one (gWorkBuf + 0x8E58). */
void state_start(struct StateOwner *owner)
{
    struct ActorPart *battler;
    u16 *status;
    u32 next;
    s32 kind;

    battler = gWorld->active;
    sprite_load_active_tables();
    kind = owner->unk18;
    next = (u32)state_wait_menu;
    if (kind != 0)
        next = (u32)state_ready_check;
    owner->callback = next;
    battler->turns.bits.bit21 = 0;
    status = &battler->status;
    if (*status & 0x100)
    {
        u32 left = battler->turns.bits.status8 - 1;

        battler->turns.bits.status8 = left;
        if ((left & 7) == 0)
        {
            anim_bit100_release(battler);
            *(u32 *)(gWorkBuf + 0x8E58) = owner->callback;
            owner->callback = (u32)state_call_saved_if_flag;
        }
    }
    else if (*status & 0x200)
    {
        u32 left = battler->turns.bits.status8 - 1;

        battler->turns.bits.status8 = left;
        if ((left & 7) == 0)
        {
            place_and_start_action5(&battler->body, 0x10, 0x500);
            *(u32 *)(gWorkBuf + 0x8E58) = owner->callback;
            owner->callback = (u32)state_call_active_callback;
            *status &= 0xFCFF;
        }
    }
}

/* Battle state after the bros' turn starts with a joint move pending (a bro's turn, slot < 0, and
   flags0C bit 7). When neither bro is under status bit 8, the joint move starts (figure_pair_begin),
   keeping this state as the saved one; otherwise the turn goes on to state_select_by_status, with
   state_wait_menu as the saved state. */
void state_ready_check(struct StateOwner *owner)
{
    struct FigWorld *world;
    u16 *statusA;
    u16 *statusB;
    void (*fn)(struct StateOwner *);

    world = (struct FigWorld *)gWorld;
    if (world->cur->id < 0 && (world->flags0C & 0x80))
    {
        statusA = &world->fig[0]->status;
        statusB = &world->fig[1]->status;
        if (((*statusA | *statusB) & 0x100) == 0)
        {
            *(u32 *)(gWorkBuf + 0x8E58) = owner->callback;
            owner->callback = (u32)figure_pair_begin;
            return;
        }
    }
    owner->unk12 = 2;
    owner->unk14 = 2;
    fn = (void (*)(struct StateOwner *))state_select_by_status;
    owner->callback = (u32)fn;
    *(u32 *)(gWorkBuf + 0x8E58) = (u32)state_wait_menu;
    fn(owner);
}

/* Heals the active bro after its effect (state_place_sprite_at_obj): owner->unk18 bit 0 adds owner->unk12 HP,
 * bit 1 adds owner->unk14 BP, each shown as popup digits and capped at the maximum. */
void state_move(struct StateOwner *owner)
{
    struct FigWorld *world;
    struct ActorPart *bro;
    struct Actor *body;
    s32 kind;

    world = (struct FigWorld *)gWorld;
    if (world->unk40 != 0)
        return;
    bro = world->cur;
    body = &bro->body;
    kind = owner->unk18;
    switch (kind)
    {
    case 1:
        popup_digit_spawn((s16)owner->unk12, body->baseX / 0x100, body->baseY / 0x100,
                          signed_byte_e4((struct PartObj *)bro), kind);
        break;
    case 2:
        popup_digit_spawn((s16)owner->unk14, body->baseX / 0x100, body->baseY / 0x100,
                          signed_byte_e4((struct PartObj *)bro), 1);
        break;
    case 3:
        popup_digit_spawn((s16)owner->unk12, body->baseX / 0x100 + 0xC, body->baseY / 0x100 + 4,
                          signed_byte_e4((struct PartObj *)bro), 1);
        popup_digit_spawn((s16)owner->unk14, body->baseX / 0x100 - 0xC, body->baseY / 0x100 - 4,
                          signed_byte_e4((struct PartObj *)bro), 1);
        break;
    }
    if (owner->unk18 & 1)
    {
        bro->hp += owner->unk12;
        if (bro->hp > bro->maxHp)
            bro->hp = bro->maxHp;
    }
    if (owner->unk18 & 2)
    {
        bro->bp += owner->unk14;
        if (bro->bp > bro->maxBp)
            bro->bp = bro->maxBp;
    }
    owner->callback = (u32)state_restore_saved_when_flag;
}

/* Battle state before the active battler picks an action. A bro's turn (slot < 0) with a joint move
   pending (flags0C bit 7) and neither bro under status bit 8 starts the joint move
   (figure_pair_begin, keeping this state as the saved one). Otherwise a battler that can't act
   (status bits 0-1) and has more than this turn of it left (timer0 != 1) wobbles in place and the
   turn goes to state_obj_wait_then_select; else on to state_update_bits. */
void state_wait_menu(struct StateOwner *owner)
{
    struct FigWorld *world;
    struct ActorPart *battler;
    u16 *statusA;
    u16 *statusB;

    world = (struct FigWorld *)gWorld;
    battler = world->cur;
    if (battler->id < 0 && (world->flags0C & 0x80))
    {
        statusA = &world->fig[0]->status;
        statusB = &world->fig[1]->status;
        if (((*statusA | *statusB) & 0x100) == 0)
        {
            *(u32 *)(gWorkBuf + 0x8E58) = owner->callback;
            owner->callback = (u32)figure_pair_begin;
            return;
        }
    }
    sprite_load_active_tables();
    /* status bits 0-1, and the low byte of the countdown word after it (timer0) */
    if ((battler->status & 3) != 0 && (battler->turns.bytes[0] & 7) != 1)
    {
        struct Actor *body = &battler->body;

        hero_random_offset(body);
        draw_obj_pose(body);
        owner->callback = (u32)state_obj_wait_then_select;
        return;
    }
    owner->callback = (u32)state_update_bits;
}

/* Battle state at the start of the current battler's turn: picks the next state (state_camera, or
   state_message when flags2C0 is 1, flags0C bit 7 is clear and neither hero has status bits 8-9),
   then counts down the battler's status timers. A stat timer that runs out clears its status bits
   and resets its multiplier to 0x100; when the bit-0 status runs out the animation stops and,
   unless bits 8-9 are set, the chosen state runs after state_call_saved_if_flag. With status bits
   8-9 set the turn goes to state_select_target. */
void state_update_bits(struct StateOwner *owner)
{
    struct FigWorld *world;
    struct ActorPart *battler;

    world = (struct FigWorld *)gWorld;
    battler = world->cur;
    if ((world->flags2C0 & 3) != 1 || (world->flags0C & 0x80) ||
        ((world->fig[0]->status | world->fig[1]->status) & 0x300))
        owner->callback = (u32)state_camera;
    else
        owner->callback = (u32)state_message;

    if (battler->turns.bytes[2] & 0x1C)
    {
        u32 left = battler->turns.bits.status12 - 1;

        battler->turns.bits.status12 = left;
        if ((left & 7) == 0)
            battler->status &= 0xFFF;
    }
    if (battler->status & 0xC)
    {
        u32 left = battler->turns.bits.pow - 1;

        battler->turns.bits.pow = left;
        if ((left & 7) == 0)
        {
            battler->status &= 0xFFF3;
            battler->powScale = 0x100;
        }
    }
    if (battler->status & 0x30)
    {
        u32 left = battler->turns.bits.def - 1;

        battler->turns.bits.def = left;
        if ((left & 7) == 0)
        {
            battler->status &= 0xFFCF;
            battler->defScale = 0x100;
        }
    }
    if (battler->status & 0xC0)
    {
        u32 left = battler->turns.bits.speed - 1;

        battler->turns.bits.speed = left;
        if ((left & 7) == 0)
        {
            battler->status &= 0xFF3F;
            battler->speedScale = 0x100;
        }
    }
    if (battler->status & 1)
    {
        u32 left = battler->turns.bits.status0 - 1;

        battler->turns.bits.status0 = left;
        if ((left & 7) == 0)
        {
            if ((battler->status & 0x300) == 0)
            {
                // Run the chosen state after state_call_saved_if_flag.
                *(u32 *)(gWorkBuf + 0x8E58) = owner->callback;
                owner->callback = (u32)state_call_saved_if_flag;
                battler->turns.bits.bit21 = 0;
            }
            else
            {
                battler->turns.bits.bit21 = 1;
            }
            anim_stop_mode(battler);
        }
    }
    if (battler->turns.word & 0x38000)
    {
        u32 left = battler->turns.bits.status10 - 1;

        battler->turns.bits.status10 = left;
        if ((left & 7) == 0)
        {
            battler->turns.bits.status10 = 1;
            anim_end_mode(battler);
        }
    }
    if (battler->status & 0x300)
        owner->callback = (u32)state_select_target;
}

/*
 * Battle state after the turn's status update (state_update_bits); waits while a state is busy.
 * When the current battler is in mode 2 and has something pending at +0xE8, the brothers standing
 * on the field get their +0x74 cleared, flags2C0 bit 4 is cleared, bit 6 of +0x122 is cleared on
 * all 8 battlers in the list, flags2C0 bit 3 is set and the turn goes to state_menu_open_active
 * (also kept as the saved state); with nothing pending it goes to world_objects_tick. In any other
 * mode the sprites are refreshed and state_select_targets runs right away.
 */
void state_camera(struct StateOwner *owner)
{
    struct ActorPart *battler;
    struct ActorPart *bro1;
    struct ActorPart *bro2;
    u32 busy;
    s32 mask;
    s32 off;
    void (*next)(struct StateOwner *);

    battler = gWorld->active;
    busy = (u8)is_state_busy();
    if (busy != 0)
        return;
    if (battler->body.mode.bits.side == 2)
    {
        if (battler->unkE8 != 0)
        {
            bro1 = gWorld->fig[0];
            bro2 = gWorld->fig[1];
            if (bro1 != NULL && bro1->body.mode.bits.side == 1)
                *(u32 *)((u8 *)bro1 + 0x74) = busy; /* 0 */
            if (bro2 != NULL && bro2->body.mode.bits.side == 1)
                *(u32 *)((u8 *)bro2 + 0x74) = 0;
            gWorld->figMode2C0.bits.spawned = 0;
            noop_stub_080826AC();
            /* the saved state, run by state_call_saved_if_flag and the like */
            *(u32 *)(gWorkBuf + 0x8E58) = (u32)state_menu_open_active;
            owner->callback = (u32)state_menu_open_active;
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
            gWorld->figMode2C0.bits.bit3 = 1;
        }
        else
        {
            owner->callback = (u32)world_objects_tick;
        }
    }
    else
    {
        refresh_sprite_state();
        next = (void (*)(struct StateOwner *))state_select_targets;
        owner->callback = (u32)next;
        next(owner);
    }
}

/* Message state: once nothing is busy and unkB bit 2 is clear, plays the message sound (3, or 0x15 when flags2C0
   bit 2 is clear), shows the message text (0x2039 or 0x2068 by the same bit) on the figure part that isn't the
   active one, sets that figure to mode 2 and hands the owner to state_fig_active_call. */
void state_message(struct StateOwner *owner)
{
    struct FigWorld *world;
    struct Actor *figPart;
    u32 msgText;
    u32 sound;

    if ((u8)is_state_busy())
        return;
    if (gWorld->flags0B.bits.bit2)
        return;
    sound = gWorld->figMode2C0.bits.figLead2 ? 3 : 0x15;
    set_slot_value(sound, -1);
    world = (struct FigWorld *)gWorld;
    figPart = &world->fig[1 ^ ((struct FigBits *)&world->flags2C0)->bit2]->body;
    msgText = (world->flags2C0 & 4) ? 0x2039 : 0x2068;
    sprite_set_action(figPart, 2, msgText, 0);
    gWorld->figMode2C0.bits.mode = 2;
    owner->callback = (u32)state_fig_active_call;
}

/* Unless gWorld->unkB bit 2 is set: frees the slot objects, then the bro who isn't taking the turn
   (hero A when flags2C0 bit 2 says hero B's turn, else hero B) plays action 3 with its images and
   jumps to its screen spot (0x28, 0x7C) or (0x36, 0x5C) with step 0x400 and offsets 0x20. The state
   goes on to state_show_figs (run once right away), which waits for it to land; sound 0x2B plays
   (set_slot_value). */
void state_setup_menu(struct StateOwner *owner)
{
    struct FigWorld *world;
    struct Actor *body;
    u32 dest_x;
    u32 dest_y;
    u32 images;
    void (*next)(struct StateOwner *);

    if (gWorld->flags0B.bits.bit2)
        return;
    release_slot_objects();
    world = (struct FigWorld *)gWorld;
    if (world->flags2C0 & 4)
    {
        body = &world->fig[0]->body;
        dest_x = 0x28;
        dest_y = 0x7C;
        images = IMAGES_HERO_A;
    }
    else
    {
        body = &world->fig[1]->body;
        dest_x = 0x36;
        dest_y = 0x5C;
        images = IMAGES_HERO_B;
    }
    sprite_set_action(body, 3, images, 0);
    place_targets(body, dest_x, dest_y, 0, 0x100);
    set_step_and_offsets(body, 0x400, 0x20);
    next = (void (*)(struct StateOwner *))state_show_figs;
    owner->callback = (u32)next;
    next(owner);
    set_slot_value(0x2B, -1);
}

/* Waits for the other bro (fig[1 ^ flags2C0 bit 2]) to finish its animation. Meanwhile, while its
   sprite asks for it (+0x23), it is drawn one layer over the active bro (Battler +0x7D). Once the
   animation has ended (sprite +0x12 bit 3): flags0C bit 7 is set, both bros start their next
   animation (the second bro's set is 0x2F further on), the other bro's position becomes its home
   (its data's +0xD8 x/y/h) and the state goes back to the saved one (unk8). */
void figure_sync_step(struct FigObj *obj)
{
    struct FigWorld *world;
    struct Actor *part_other;
    struct Actor *part_active;
    struct ActorPart *fig_other;
    struct ActorPart *fig_active;
    s32 second_bro;
    u32 anim;
    u32 order;
    u32 home_x;
    u32 home_y;
    u32 home_h;

    world = (struct FigWorld *)gWorld;
    fig_other = world->fig[1 ^ ((struct FigBits *)&world->flags2C0)->bit2];
    part_other = &fig_other->body;
    fig_active = world->fig[((struct FigBits *)&world->flags2C0)->bit2];
    part_active = &fig_active->body;
    if (part_other->sprite->frame != 0)
    {
        order = fig_active->body.drawDepth + 1;
        fig_other->body.drawDepth = order;
    }
    if (part_other->sprite->flags.byte & 8)
    {
        {
            s32 flags = gWorld->flagsC.byte;
            flags |= 0x80;
            gWorld->flagsC.byte = flags;
        }
        second_bro = gWorld->figMode2C0.byte & 4;
        anim = 0x2069;
        if (second_bro)
            anim -= 0x2F;
        sprite_set_action(part_other, 0, anim, 0);
        second_bro = gWorld->figMode2C0.byte & 4;
        anim = 0x203B;
        if (second_bro)
            anim += 0x2F;
        sprite_set_action(part_active, 0, anim, 0);
        home_x = (u32)&part_other->part->homeX;
        *(u32 *)home_x = part_other->posX;
        home_y = home_x + 4;
        *(u32 *)home_y = part_other->posY;
        home_h = home_y + 4;
        *(u32 *)home_h = part_other->posZ;
        obj->unk4 = obj->unk8;
    }
}

/* Starts the bros' joint move: clears flags0C bit 7, plays mode 5 on the other bro and mode 10 on the
   active one, each with its own image (hero A's images start at 0x2039, hero B's 0x2F further on),
   sets both sprites' +0x12 mode to 1, moves the active bro 22 px back (x is 24.8 fixed point) and
   goes on to figure_pair_place. */
void figure_pair_begin(struct StateOwner *owner)
{
    struct FigWorld *world;
    struct Actor *part_other;
    struct Actor *part_active;
    u8 *sprite_other;
    u8 *sprite_active;
    u32 image;
    s32 hero_b_active;

    world = (struct FigWorld *)gWorld;
    part_other = &world->fig[1 ^ ((struct FigBits *)&world->flags2C0)->bit2]->body;
    part_active = &world->fig[((struct FigBits *)&world->flags2C0)->bit2]->body;
    world->flags0C &= 0x7F;
    hero_b_active = gWorld->figMode2C0.byte & 4;
    image = 0x2068;
    if (hero_b_active)
        image -= 0x2F;
    sprite_set_action(part_other, 5, image, 0);
    hero_b_active = gWorld->figMode2C0.byte & 4;
    image = 0x2039;
    if (hero_b_active)
        image += 0x2F;
    sprite_set_action(part_active, 0xA, image, 0);
    sprite_other = (u8 *)part_other->sprite;
    sprite_active = (u8 *)part_active->sprite;
    ((struct ObjMode12 *)sprite_active)->mode = 1;
    ((struct ObjMode12 *)sprite_other)->mode = 1;
    part_active->posX -= 0x1600;
    owner->callback = (u32)figure_pair_place;
}

/* Once the other bro's animation has ended (sprite +0x12 bit 3): the other bro plays mode 6 and the
   active one mode 1, the other bro jumps to screen spot (0x28, 0x7C), or (0x36, 0x5C) when hero B is
   the active one, with step 0x400 and offsets 0x20, the state goes on to figure_pair_step (run once
   right away) and sound 0x2B plays. */
void figure_pair_place(struct StateOwner *owner)
{
    struct FigWorld *world;
    struct Actor *part_other;
    struct Actor *part_active;
    u32 dest_x;
    u32 dest_y;
    u8 hero_b_active;
    void (*next)(struct StateOwner *);

    world = (struct FigWorld *)gWorld;
    part_other = &world->fig[1 ^ ((struct FigBits *)&world->flags2C0)->bit2]->body;
    if (part_other->sprite->flags.byte & 8)
    {
        part_active = &world->fig[((struct FigBits *)&world->flags2C0)->bit2]->body;
        sprite_set_action(part_other, 6, 0, 0);
        sprite_set_action(part_active, 1, 0, 0);
        hero_b_active = gWorld->figMode2C0.byte & 4;
        dest_x = 0x28;
        if (hero_b_active != 0)
            dest_x = 0x36;
        dest_y = 0x7C;
        if (hero_b_active != 0)
            dest_y = 0x5C;
        place_targets(part_other, dest_x, dest_y, 0, 0x100);
        set_step_and_offsets(part_other, 0x400, 0x20);
        next = (void (*)(struct StateOwner *))figure_pair_step;
        owner->callback = (u32)next;
        next(owner);
        set_slot_value(0x2B, -1); /* plays sound 0x2B */
    }
}

/*
 * Steps the bro whose turn it is (chosen by bit 2 of flags2C0, the other one is the next to act).
 * When its motion is done it stops, copies its position into the part's target block, marks the
 * pair as finished (mode 2) and sets obj's timer to 10.
 */
void figure_pair_step(struct FigObj *obj)
{
    struct FigWorld *world;
    struct Actor *part;
    u32 dst;
    u32 dstY;
    u32 dstH;
    u32 active;
    u32 bit2;

    world = (struct FigWorld *)gWorld;
    bit2 = ((u32)world->flags2C0 << 29) >> 31;
    active = 1;
    active ^= bit2;
    part = &world->fig[active]->body;
    if (!step_motion(part))
    {
        sprite_set_action(part, 0, -1, 0);
        dst = (u32)part->part + 0xD8;
        *(u32 *)dst = part->posX;
        dstY = dst + 4;
        *(u32 *)dstY = part->posY;
        dstH = dstY + 4;
        *(u32 *)dstH = part->posZ;
        gWorld->figMode2C0.bits.mode = 2;
        obj->unk4 = *(u32 *)(gWorkBuf + 0x8E58);
        obj->unk10 = 0xA;
    }
}

/* A gParty entry (0x3C bytes per bro): three groups of 6 bits, 3 of each used by
   state_select_targets for entries 0-2, 3-5 and 6-8 of the third menu list */
struct PartyBits
{
    u8 filler0[7];
    u8 lo7 : 2;
    u8 bitsA : 6;
    u16 bitsB : 6;
    u16 bitsC : 6;
    u16 hi8 : 4;
};

extern struct StatusRow gStatusRowA[];
extern struct StatusRow gStatusRowB[];

/* Fills the target menus for the current battler: the two-entry status list (list0, with the
   hero-only entries), the status rows the party can pick (list1 with the affordable count) and the
   status flags for the fighter pair. Waits while the battler's timer (unk10) runs down. */
void state_select_targets(struct FigObj *obj)
{
    struct ActorPart *cur;
    struct ActorPart *other;
    s32 has_hero_a;
    s32 has_hero_b;
    s32 side;
    s32 i;
    struct PartyBits *party_entry;
    struct StatusRow *rows;
    s32 n_unaffordable;
    s32 n_list1;
    s32 bit;
    u16 timer;

    timer = obj->unk10;
    if ((s16)obj->unk10 != 0)
    {
        obj->unk10 = timer - 1;
        return;
    }
    cur = gWorld->active;
    has_hero_a = 0;
    has_hero_b = 0;
    side = ~cur->id;
    *(u32 *)((u8 *)cur + 0x34) = 0;
    for (i = 0; i < 8; i++)
    {
        other = gWorld->slots[i];
        if ((u8 *)other + 8 != NULL && ((other->body.mode.byte & 6) == 2 || (other->body.mode.byte & 6) == 4))
        {
            anim_ensure_pose(other);
            if (other->id == SLOT_HERO_B)
                has_hero_b = 1;
            else if (other->id == SLOT_HERO_A)
                has_hero_a = 1;
        }
    }
    gWorld->figMode2C0.bits.bit3 = 0;
    i = 0;
    gWorld->table31C[i++] = 0;
    if (gWorld->fig[0] != NULL && gWorld->fig[1] != NULL && test_flag(gSaveData + 0x38C, NULL, 0x232))
        gWorld->table31C[i++] = 1;
    if (test_flag(gSaveData + 0x38C, NULL, 0x234))
        gWorld->table31C[i++] = 3;
    if (test_flag(gSaveData + 0x38C, NULL, 0x233))
        gWorld->table31C[i++] = 2;
    gWorld->cursorB33E = i;
    i = 0;
    gWorld->table320[i++] = 0;
    if (test_flag(gSaveData + 0x38C, NULL, 0x203))
        gWorld->table320[i++] = 1;
    if (side == 0)
    {
        if (test_flag(gSaveData + 0x38C, NULL, 0x208))
            gWorld->table320[i++] = 2;
    }
    else
    {
        if (test_flag(gSaveData + 0x38C, NULL, 0x209))
            gWorld->table320[i++] = 2;
    }
    gWorld->hero33F = i;
    party_entry = (struct PartyBits *)&gParty->bros[side];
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
                if (party_entry->bitsA & bit)
                {
                    if (rows[i].cost > gWorld->active->bp)
                        n_unaffordable++;
                    gWorld->table323[n_list1++] = i;
                }
                bit <<= 1;
            }
            for (bit = 1; i < 6; i++)
            {
                if (party_entry->bitsB & bit)
                {
                    if (rows[i].cost > gWorld->active->bp)
                        n_unaffordable++;
                    gWorld->table323[n_list1++] = i;
                }
                bit <<= 1;
            }
            for (bit = 1; i < 9; i++)
            {
                if (party_entry->bitsC & bit)
                {
                    if (rows[i].cost > gWorld->active->bp)
                        n_unaffordable++;
                    gWorld->table323[n_list1++] = i;
                }
                bit <<= 1;
            }
        }
        else
        {
            for (i = 0; i < 3; i++)
            {
                if (party_entry->bitsA & bit)
                {
                    if (rows[i].cost > gWorld->active->bp)
                        n_unaffordable++;
                    gWorld->table323[n_list1++] = i;
                }
                bit <<= 1;
            }
            for (bit = 1; i < 6; i++)
            {
                if (party_entry->bitsB & bit)
                {
                    if (rows[i].cost > gWorld->active->bp)
                        n_unaffordable++;
                    gWorld->table323[n_list1++] = i;
                }
                bit <<= 1;
            }
            for (bit = 1; i < 9; i++)
            {
                if (party_entry->bitsC & bit)
                {
                    if (rows[i].cost > gWorld->active->bp)
                        n_unaffordable++;
                    gWorld->table323[n_list1++] = i;
                }
                bit <<= 1;
            }
        }
    }
    gWorld->hero340 = (n_list1 > n_unaffordable) ? n_list1 : 0;
    obj->unk4 = (u32)figure_vectors_setup;
    set_cur_flags_pending(2);
}

/* Starts moving each bro that is on the field and free (status bits 8-9 clear) to a spot beside
   its home X over 4 frames, with its move animation and facing the way it goes: in front of home
   when it's the current battler, behind it otherwise (alone, hero A goes a little in front). Then
   the state goes on to figure_status_enter. */
void figure_vectors_setup(struct StateOwner *owner)
{
    struct FigWorld *world;
    struct ActorPart *bro;
    s32 i;
    u32 held;
    u32 slot;
    s32 x;
    s32 y;

    for (i = 0; i < 2; i++)
    {
        world = (struct FigWorld *)gWorld;
        bro = world->fig[i];
        if (bro == NULL)
            continue;
        if (bro->body.mode.bits.side != 1)
            continue;
        held = bro->status & 0x300;
        if (held != 0)
            continue;
        bro->body.dhStep = held; // 0
        if (i == 1)
        {
            if (world->cur == bro)
            {
                slot = bro->slot;
                x = bro->homeX / 0x100 + 0x12;
                y = bro->body.baseY / 0x100;
                slot_set_vec(slot, x, y, 0, i);
            }
            else
            {
                slot = bro->slot;
                x = bro->homeX / 0x100 - 0x10;
                y = bro->body.baseY / 0x100;
                slot_set_vec(slot, x, y, 0, i);
            }
        }
        else if (world->fig[1] != NULL)
        {
            if (world->cur == bro)
            {
                slot = bro->slot;
                x = bro->homeX / 0x100 + 4;
            }
            else
            {
                slot = bro->slot;
                x = bro->homeX / 0x100 - 0x1E;
            }
            y = bro->body.baseY / 0x100;
            slot_set_vec(slot, x, y, 0, 1);
        }
        else
        {
            slot = bro->slot;
            x = bro->homeX / 0x100 + 0xB;
            y = bro->body.baseY / 0x100;
            slot_set_vec(slot, x, y, 0, 1);
        }
        slot_set_timer(bro->slot, 4);
        slot_start_motion(bro->slot, 0);
        if (bro->id == SLOT_HERO_A)
            sprite_set_action((&bro->body), 0, 0x2002, 0);
        else
            sprite_set_action((&bro->body), 0, 0x204F, 0);
        // Moving left: flip the sprite.
        if (bro->body.targetX < bro->body.baseX)
            bro->body.sprite->oam.bits.flipX = 1;
    }
    owner->callback = (u32)figure_status_enter;
}

/* Waits until neither bro's body is busy (flag 0x10 at +0x81), then sets each bro on the field
   to its idle action (action 1 for the current battler, -1 for the other) facing right again,
   loads OBJ palette 14 (entry 0xF, or 0x10 in link mode) into the palette shadow, creates the
   status objects and goes on to hero_select_begin. */
void figure_status_enter(struct StateOwner *owner)
{
    struct FigWorld *world;
    struct ActorPart *bro;
    u32 i;
    u32 paletteIndex;
    void (*copy)(u8 *, u8 *, u32);

    if (gWorld->fig[0] != NULL && (gWorld->fig[0]->body.flags.byte & 0x10) != 0)
        return;
    if (gWorld->fig[1] != NULL && (gWorld->fig[1]->body.flags.byte & 0x10) != 0)
        return;
    for (i = 0; i < 2; i++)
    {
        world = (struct FigWorld *)gWorld;
        bro = world->fig[i];
        if (bro != NULL && bro->body.mode.bits.side == 1)
        {
            if (bro == world->cur)
                sprite_set_action((&bro->body), 1, -1, 0);
            else
                sprite_set_action((&bro->body), -1, -1, 0);
            // Face right: clear the sprite's flip bit.
            bro->body.sprite->oam.bits.flipX = 0;
        }
    }
    copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
    paletteIndex = gGlyphIndexTable[gSys.linkMode ? 0x10 : 0xF];
    copy((u8 *)gMapTable + *(gMapTable + paletteIndex), gObjPalette14Shadow, 0x20);
    // The palette shadow changed.
    gSys.objPalDirty |= 0x4000;
    create_status_objects();
    owner->callback = (u32)hero_select_begin;
}

void hero_select_begin(struct StateOwner *owner)
{
    u8 *new_var;
    s32 hero;
    s32 k;
    u32 pick;
    place_at_active((struct TaskNode *)0xF);
    hero = ~gWorld->active->id;
    gWorld->cursor342 = 0x80;
    {
        s32 i;
        pick = gWorld->pick34A[0][hero];
        gWorld->count343 = 0x80;
        if (pick != 0xFF)
        {
            for (i = 0; i < gWorld->hero33F; i++)
            {
                if (gWorld->table320[i] == pick)
                {
                    gWorld->count343 = i | 0x80;
                    break;
                }
            }
        }
    }
    {
        s32 i;
        pick = gWorld->pick34A[1][hero];
        gWorld->cursor344 = 0x80;
        if (pick != 0xFF)
        {
            for (i = 0; i < gWorld->hero340; i++)
            {
                if (gWorld->table323[i] == pick)
                {
                    gWorld->cursor344 = i | 0x80;
                    break;
                }
            }
        }
    }
    gWorld->levels318 = *((u32 *)((new_var = (u8 *)gParty) - (-(hero * 0x3C))));
    {
        s32 i;
        pick = gWorld->pick34A[2][hero];
        gWorld->unk345 = 0x80;
        if (pick != 0xFF)
        {
            s32 sel;
            s32 row;
            for (i = 0; i < gWorld->count2; i++)
            {
                if (gWorld->table32C[i] >= pick)
                {
                    gWorld->unk345 = i | 0x80;
                    break;
                }
            }

            sel = gWorld->unk345 & 0x7F;
            row = ((struct FigWorld *)gWorld)->savedRow[hero][2];
            if ((sel - row) < 0)
            {
                sel += gWorld->count2;
            }
            if (gWorld->count2 > 5)
            {
                sel -= row;
            }
            else
            {
                row = sel;
                sel = 0;
            }
            ((struct FigWorld *)gWorld)->savedScroll[hero][2] = sel;
            ((struct FigWorld *)gWorld)->savedRow[hero][2] = row;
            gWorld->item349 = 0xFF;
        }
    }
    for (k = 0; k < 3; k++)
    {
        ((struct FigWorld *)gWorld)->scroll[k] = ((struct FigWorld *)gWorld)->savedScroll[hero][k];
        ((struct FigWorld *)gWorld)->cursorRow[k] = ((struct FigWorld *)gWorld)->savedRow[hero][k];
    }

    gWorld->cursor352 = gWorld->slot350[hero];
    gWorld->counter314 = 0;
    gWorld->scroll316 = 0x7F;
    setup_status_panel();
    set_status_entry(gWorld->cursorB33E, gWorld->table31C, 0);
    gWorld->unk3A5 = 0;
    gWorld->active->body.flags77.bits.unk77_3 = 0;
    owner->callback = (u32)hero_select_step;
}

/* Fig.ctrl7E bits 1-2: the side a figure is on (hero_select_target picks from side 2). */
#define FIG_SIDE(fig) (((u32)(fig)->body.mode.byte << 29) >> 30)

/* Fig.flags110 bit of a figure that can't be picked as a target. */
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

/* An attack's cost raised by the setting in gSys[0x8C0]. */
static inline s32 scaled_cost(s32 cost)
{
    return gSys.lang != 0 ? cost + (gSys.lang * 2 + 10) : cost;
}

extern const u32 gStatusTable[];

/* Runs one frame of the hero-select menu: moves the status cursor, shows the
 * chosen row's text, and when the cursor is confirmed opens the matching
 * sub-menu (attack, item, mark, or leaving the menu for the setup screens). */
void hero_select_step(struct MenuOwner *owner)
{
    u32 cursor;
    u8 command;
    void (*next_state)(struct MenuOwner *);

    hero_select_input();
    cursor = status_cursor_step(gWorld->cursor342, gWorld->cursorB33E);
    gWorld->mode346 = gWorld->table31C[cursor];
    command = gWorld->mode346;
    if (cursor != gWorld->cursor342)
    {
        gWorld->cursor342 = cursor;
        show_slot4_text_left((void *)((u32 *)gStatusTable[gSys.lang])[command]);
        gWorld->unk1B8 = 0;
    }
    if (slot_marker_step(cursor) == 0)
    {
        return;
    }
    switch (command)
    {
    case 0:
        if (gWorld->hero33F > 1)
        {
            gWorld->active->body.flags77.bits.unk77_3 = 1;
            set_world_mode_byte(1);
            set_world_effect(0);
            owner->state = hero_select_cursor;
            release_slot4_tiles();
        }
        else
        {
            gWorld->sel347 = command;
            hero_select_target();
        }
        break;
    case 1:
        gWorld->active->body.flags77.bits.unk77_3 = 1;
        set_world_mode_byte(3);
        set_world_effect(1);
        gWorld->unk1B8 = (gWorld->active == gWorld->slots[6]) ? ((u32)gStatusRowA) : ((u32)gStatusRowB);
        queue_obj_upload_entry();
        owner->state = hero_select_pick_step;
        break;
    case 2:
        gWorld->active->body.flags77.bits.unk77_3 = 1;
        ((struct {
             u8 low7 : 7;
             u8 bit7 : 1;
         } *)&gWorld->unk345)
            ->bit7 = 1;
        set_world_mode_byte(6);
        owner->state = hero_select_frame;
        set_world_effect(2);
        queue_mark_display();
        break;
    case 3:
        state_status_release(gWorld->statusObj);
        release_marker_object();
        command &= gWorld->figMode2C0.byte;
        next_state = (void (*)(struct MenuOwner *))state_setup_menu;
        if (command == 0)
        {
            next_state = (void (*)(struct MenuOwner *))state_wait_free_slots;
        }
        owner->state = next_state;
        owner->state2 = (void (*)(struct MenuOwner *))state_wait_free_slots;
        release_slot4_tiles();
        return;
    default:
        return;
    }
    set_status_word();
}

/* Confirms the hero's target: when pick_target_by_input is done, takes the figure on side 2 under the
 * target cursor (or else the leftmost one), shows its name, stores the target, and sets the hero's
 * animation row from the chosen command (sel347) in flags110 bits 0-4. Animation tables: gAnim278
 * is Mario's (list[6]), gAnim374 Luigi's. */
void hero_select_target(void)
{
    struct ActorPart *hero;
    struct ActorPart *target;
    struct ActorPart *fig;
    struct Sys *sys;
    s32 i;
    u32 ***nameTable;
    u32 animRow;
    u8 *flags110;
    u32 oldFlags;
    s32 newFlags;
    const u8 *anim;

    hero = gWorld->active;
    if ((u8)pick_target_by_input(hero, 2) != 0)
    {
        target = NULL;
        i = 0;
        sys = &gSys;
        for (; i < 8; i++)
        {
            fig = gWorld->slots[i];
            if ((fig->body.mode.byte & 6) != 4)
                continue;
            if (fig->flags110.byte & FIG_UNTARGETABLE)
                continue;
            if (gWorld->cursor352 == fig->slot)
            {
                target = fig;
                break;
            }
            if (target != NULL && fig->body.baseX / 0x100 + fig->setup->ofsX >=
                                      target->body.baseX / 0x100 + target->setup->ofsX)
                continue;
            target = fig;
        }
        gWorld->target1BC = &target->body;
        hero->body.owner = &target->body;
        nameTable = (u32 ***)target->template;
        show_slot4_text_centered((void *)(*(*nameTable)[sys->lang]));
        status_anim_start();
        set_status_entry(1, NULL, 0);
        clear_world_effect();
        refresh_world_object(target, 0xD);
        set_world_mode_byte(2);
        /* the chosen command (sel347, bits 0-6) becomes the hero's animation row, bits 0-4 of flags110 */
        animRow = gWorld->sel347 & 0x7F;
        flags110 = &hero->flags110.byte;
        animRow &= 0x1F;
        oldFlags = *flags110;
        newFlags = ~0x1F;
        newFlags &= oldFlags;
        newFlags |= animRow;
        *flags110 = newFlags;
        if (hero == gWorld->slots[6])
            anim = gAnim278 + (((u32)newFlags << 27) >> 27) * 12;
        else
            anim = gAnim374 + (((u32)newFlags << 27) >> 27) * 12;
        hero->body.anim = anim;
        gWorld->mode2BD = 2;
        set_slot_value(0x77, -1);
        gWorld->callback24 = (void (*)(void))hero_marker_create;
    }
}

/* Hero-select cursor step. When status_cursor_step returns a row other than the stored one, the
   choice is confirmed: the active figure leaves its busy state, is placed back at its spot and the
   menu returns to hero_select_step. Otherwise the up/down keys move the selection over the rows
   (wrapping), the marker follows it, and a press on a row sends the figure to pick a target or plays
   the refusal sound. */
void hero_select_cursor(struct MenuOwner *owner)
{
    struct ActorPart *active;
    s32 cursor;
    s32 last;

    if (!(gWorld->flags2C1.byte & 8) && (gSys.keys[0].pressed & 0x300))
        set_slot_value(0x15F, -1);
    active = gWorld->active;
    hero_select_input();
    cursor = status_cursor_step(gWorld->cursor342, gWorld->cursorB33E);
    if (cursor != (gWorld->cursor342 & 0x7F))
    {
        struct Actor *body = &active->body;

        active->body.flags77.bits.unk77_3 = 0;
        if (body->sprite->anim == 0)
            sprite_set_action(body, 1, 0, 0);
        if (body->sprite->anim == 0xE)
            sprite_set_action(body, 1, 0, 0);
        active->body.flags77.bits.unk77_3 = 0;
        body->owner = NULL;
        clear_world_effect();
        place_at_active((struct TaskNode *)0xF);
        gWorld->sel347 = 0xFF;
        gWorld->count343 |= 0x80;
        gWorld->cursor342 = cursor | 0x80;
        set_world_mode_byte(0);
        owner->state = hero_select_step;
    }
    else
    {
        cursor = gWorld->count343 & 0x7F;
        last = gWorld->hero33F - 1;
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
        gWorld->sel347 = gWorld->table320[cursor];
        if (cursor != gWorld->count343)
        {
            gWorld->count343 = cursor;
            update_slot_marker(cursor, 0, ((u8)((gWorld->active->status >> 12) >> gWorld->sel347) ^ 1) & 1,
                               0);
            (((struct Actor *)gWorld->obj278)->sprite)->priority.byte = 0;
        }
        if (slot_marker_step(gWorld->cursor342 & 0x7F) > 0)
        {
            if (((u8)((gWorld->active->status >> 12) >> gWorld->sel347) ^ 1) & 1)
                hero_select_target();
            else
                set_slot_value(0x47, -1);
        }
    }
}

void hero_select_pick_step(struct MenuOwner *owner)
{
    struct ActorPart *active;
    s32 cursor;
    s32 last;
    s32 sel;
    s32 level;
    s32 oldLevel;
    struct StatusRow *row;
    struct BroAttackFlags *hero;
    u8 kind;
    u16 cost;
    s32 need;
    s32 up;

    active = gWorld->active;
    hero_select_input();
    cursor = status_cursor_step(gWorld->cursor342, gWorld->cursorB33E);
    if (cursor != (gWorld->cursor342 & 0x7F))
    {
        struct Actor *body = &active->body;

        active->body.flags77.bits.unk77_3 = 0;
        if (body->sprite->anim == 0)
            sprite_set_action(body, 1, 0, 0);
        if (body->sprite->anim == 0xE)
            sprite_set_action(body, 1, 0, 0);
        body->owner = NULL;
        clear_world_effect();
        place_at_active((struct TaskNode *)0xF);
        gWorld->heroSel = 0xFF;
        gWorld->cursor344 |= 0x80;
        gWorld->cursor342 = cursor | 0x80;
        set_world_mode_byte(0);
        owner->state = hero_select_step;
        return;
    }

    cursor = gWorld->cursor344 & 0x7F;
    last = gWorld->hero340 - 1;
    up = gSys.keys[1].fired & 0x40;
    row = (struct StatusRow *)&gSys;
    if (up)
    {
        if (last != 0)
            set_slot_value(0x5F, -1);
        cursor--;
    }
    else if (((struct SysKeys *)row)->repeat & 0x80)
    {
        if (last != 0)
            set_slot_value(0x5F, -1);
        cursor++;
    }
    if (cursor < 0)
        cursor = last;
    if (cursor > last)
        cursor = 0;
    gWorld->heroSel = gWorld->table323[cursor];
    sel = gWorld->heroSel & 0x7F;
    level = (gWorld->levels318 >> (sel * 2)) & 3;
    oldLevel = level;
    if (((struct SysKeys *)row)->keys3E & 0x100)
    {
        set_slot_value(0x5F, -1);
        level++;
    }
    else if (((struct SysKeys *)row)->keys3E & 0x200)
    {
        set_slot_value(0x5F, -1);
        level--;
    }
    if (level < 0)
        level = 2;
    if (level > 2)
        level = 0;
    row = (struct StatusRow *)gWorld->unk1B8 + sel;
    gWorld->active->body.anim = (const u8 *)row;
    if (cursor != gWorld->cursor344)
    {
        gWorld->cursor344 = cursor;
        gWorld->flags2BF.bits.level = level;
        hero = (struct BroAttackFlags *)gParty + ~active->id;
        kind = sel > 2 ? (sel <= 5 ? 1 : 2) : 0;
        cost = 0;
        switch (kind)
        {
        case 0:
            if (flag_bit(hero->open0 | hero->done0, sel))
                cost = 10;
            break;
        case 1:
            if (flag_bit(hero->open1 | hero->done1, sel - 3))
                cost = 10;
            break;
        case 2:
            if (flag_bit(hero->open2 | hero->done2, sel - 6))
                cost = 10;
            break;
        }
        if (cost != 0)
            cost = scaled_cost(cost);
        update_slot_marker(cursor, 1, ((u8)((gWorld->active->status >> 12) >> kind) ^ 1) & 1, cost);
        (((struct Actor *)gWorld->obj278)->sprite)->priority.byte = 0;
        show_slot4_text_left((void *)row->text[gSys.lang][1]);
        upload_obj_tiles((u16)level);
    }
    else if (level != oldLevel)
    {
        gWorld->flags2BF.bits.level = level;
        gWorld->levels318 = (gWorld->levels318 & ~(3 << (sel * 2))) | (level << (sel * 2));
        set_world_effect(1);
        upload_obj_tiles((u16)level);
    }
    tile_upload_step(level);
    if (slot_marker_step(gWorld->cursor342 & 0x7F) <= 0)
        return;

    need = level <= 1 ? row->cost10 : row->cost;
    if (need <= active->bp)
    {
        u16 bits = active->status >> 12;

        if (sel > 2 ? !(bits & (sel <= 5 ? 2 : 4)) : (bits ^ 1) & 1)
        {
            if ((u8)pick_target_by_input(active, 2) != 0)
            {
                struct ActorPart *best;
                struct ActorPart *obj;
                s32 i;
                u32 ***tab;

                best = NULL;
                i = 0;
                row = (struct StatusRow *)&gSys;
                for (; i < 8; i++)
                {
                    obj = gWorld->slots[i];
                    if ((obj->body.mode.byte & 6) != 4)
                        continue;
                    if (obj->flags110.byte & FIG_UNTARGETABLE)
                        continue;
                    if (gWorld->cursor352 == obj->slot)
                    {
                        best = obj;
                        break;
                    }
                    if (best != NULL && obj->body.baseX / 0x100 + obj->setup->ofsX >=
                                            best->body.baseX / 0x100 + best->setup->ofsX)
                        continue;
                    best = obj;
                }
                gWorld->target1BC = &best->body;
                active->body.owner = &best->body;
                tab = (u32 ***)best->template;
                show_slot4_text_centered((void *)(*(*tab)[((u8 *)row)[0x8C0]]));
                clear_world_effect();
                refresh_world_object(best, 0xD);
                status_anim_start();
                set_status_entry(1, NULL, 0);
                set_world_mode_byte(5);
                active->flags110.bits.attack = sel + 3;
                gWorld->mode2BD = 2;
                owner->state = hero_marker_create;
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

/* gWorkBuf + 0x8E58: the state state_free_saved_list goes back to. */
struct WorkBufSaved
{
    u8 filler0[0x8E58];
    void (*saved)(struct MenuOwner *);
};

/* Hero select, item cursor: a cancel or a repeat-key step moves the cursor over the item list,
   the item's name is shown, and the item's marks are set. When the item can be used on one of the
   two heroes, the target is picked (the active hero or a candidate) and the marker state is
   started; otherwise the buzzer plays. If the step-cursor check at the top moved, the owner goes
   to hero_select_step instead. */
void hero_select_frame(struct MenuOwner *owner)
{
    struct ActorPart *active;
    s32 cursor;
    s32 lastIndex;
    u32 item;
    s32 markStep;
    s32 i;
    s32 canUse;
    u8 *itemCounts;
    struct ActorPart *fig;
    struct ActorPart *target;

    if (!(gWorld->flags2C1.byte & 8) && (gSys.keys[0].pressed & 0x300))
        set_slot_value(0x15F, -1);
    active = gWorld->active;
    hero_select_input();
    cursor = status_cursor_step(gWorld->cursor342, gWorld->cursorB33E);
    if (cursor != (gWorld->cursor342 & 0x7F))
    {
        struct Actor *body = &active->body;

        active->body.flags77.bits.unk77_3 = 0;
        if (body->sprite->anim == 0)
            sprite_set_action(body, 1, 0, 0);
        if (body->sprite->anim == 0xE)
            sprite_set_action(body, 1, 0, 0);
        body->owner = NULL;
        clear_world_effect();
        place_at_active((struct TaskNode *)0xF);
        set_mark_state(0, 0);
        set_mark_state(1, 0);
        gWorld->item349 = 0xFF;
        gWorld->cursor342 = cursor | 0x80;
        set_world_mode_byte(0);
        owner->state = hero_select_step;
        return;
    }

    cursor = gWorld->unk345 & 0x7F;
    lastIndex = gWorld->count2 - 1;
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
    gWorld->item349 = gWorld->table32C[cursor];
    item = gWorld->item349;
    gWorld->curEntry = (struct ActionEntry *)&gItemTable[item];
    if (!(u8)is_state_busy())
    {
        switch (*(u8 *)gWorld->curEntry)
        {
        case 1:
            set_mark_state(0, 2);
            set_mark_state(1, 2);
            break;
        case 0xB:
            set_mark_state(0, 1);
            set_mark_state(1, 1);
            break;
        default:
            set_mark_state(0, 0);
            set_mark_state(1, 0);
            break;
        }
    }
    if (cursor != gWorld->unk345)
    {
        register u8 zero asm("r0");

        gWorld->unk345 = cursor;
        update_slot_marker(cursor, 2, 1, 0);
        (((struct Actor *)gWorld->obj278)->sprite)->priority.byte = (zero = 0);
        show_slot4_text_left(gItemTable[item].names[gSys.lang][1]);
    }
    markStep = slot_marker_step(gWorld->cursor342 & 0x7F);
    itemCounts = gParty->items;
    if (itemCounts[item] == 0 || markStep <= 0)
        return;

    canUse = 0;
    for (i = 0; i < 2; i++)
    {
        fig = gWorld->fig[i];
        if (fig == NULL)
            continue;
        switch (gItemTable[item].kind)
        {
        case 1:
            if ((fig->body.mode.byte & 6) == 2 && fig->hp < fig->maxHp)
                canUse = 1;
            break;
        case 3:
            if ((fig->body.mode.byte & 6) == 6)
                canUse = 1;
            break;
        case 11:
            if ((fig->body.mode.byte & 6) == 2 && fig->bp < fig->maxBp)
                canUse = 1;
            break;
        case 12:
            if ((fig->body.mode.byte & 6) == 2 && (fig->hp < fig->maxHp || fig->bp < fig->maxBp))
                canUse = 1;
            break;
        case 2:
            if ((fig->body.mode.byte & 6) != 2)
                break;
            switch (fig->gearEffect[1])
            {
            case 0x13:
                if (!(fig->status & 0x800))
                    canUse = 1;
                break;
            case 0x14:
                if (!(fig->status & 0x400))
                    canUse = 1;
                break;
            default:
                if ((fig->status & 0xC00) && (fig->turns.word & 0x38000))
                    canUse = 1;
                break;
            }
            if (fig->status & 0xF1AB)
                canUse = 1;
            break;
        case 13:
        case 14:
            canUse = 1;
            break;
        }
    }
    if (canUse)
    {
        set_slot_value(0x77, -1);
        switch (*(u8 *)gWorld->curEntry)
        {
        case 1:
            if (((u8 *)gWorld->curEntry)[5] != 0)
            {
                target = active;
                gWorld->mode2BD = 0x81;
            }
            else
            {
                fig = candidate_for_slot(active);
                if (active->hp < active->maxHp || fig == NULL || (fig->body.mode.byte & 6) == 6)
                    target = active;
                else
                    target = fig;
                gWorld->mode2BD = 1;
            }
            active->body.owner = &target->body;
            owner->state = hero_marker_create;
            break;
        case 3:
            target = candidate_for_slot(active);
            active->body.owner = &target->body;
            gWorld->mode2BD = 3;
            owner->state = hero_marker_create;
            break;
        case 11:
        {
            struct ActorPart *cand = candidate_for_slot(active);

            if (active->bp < active->maxBp || cand == NULL || (cand->body.mode.byte & 6) == 6)
                target = active;
            else
                target = cand;
            active->body.owner = &target->body;
            gWorld->mode2BD = 1;
            owner->state = hero_marker_create;
            break;
        }
        case 12:
        {
            struct ActorPart *cand = candidate_for_slot(active);

            if (active->hp < active->maxHp || active->bp < active->maxBp || cand == NULL ||
                (cand->body.mode.byte & 6) == 6)
                target = active;
            else
                target = cand;
            gWorld->mode2BD = 1;
            active->body.owner = &target->body;
            owner->state = hero_marker_create;
            break;
        }
        case 2:
            fig = candidate_for_slot(active);
            if ((active->status & 0xF1AB) || fig == NULL || (fig->body.mode.byte & 6) == 6)
                target = active;
            else
                target = fig;
            switch (active->gearEffect[1])
            {
            case 0x13:
                if (!(active->status & 0x800))
                    target = active;
                break;
            case 0x14:
                if (!(active->status & 0x400))
                    target = active;
                break;
            default:
                if ((active->status & 0xC00) && (active->turns.word & 0x38000))
                    target = active;
                break;
            }
            gWorld->mode2BD = 1;
            active->body.owner = &target->body;
            owner->state = hero_marker_create;
            break;
        case 13:
        case 14:
            candidate_for_slot(active);
            target = active;
            active->body.owner = &active->body;
            gWorld->mode2BD = 1;
            owner->state = hero_marker_create;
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
            if (gWorld->mode2BD & 0x80)
                show_slot4_text_centered(gStatusTextTable[gSys.lang][2]);
            else if (target->id < 0)
                show_slot4_text_centered(gStatusTextTable[gSys.lang][~target->id]);
            else
                show_slot4_text_centered((void *)(*(target->template->names)[gSys.lang]));
            if ((target->body.mode.byte & 6) == 2)
                refresh_world_object(target, 0x11);
            else
                refresh_world_object(target, 0xD);
        }
        set_world_mode_byte(7);
        active->flags110.bits.attack = 0x1F;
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
    struct SpriteNode *m = (struct SpriteNode *)gWorld->node364->chain;
    u8 mode;

    if (target != NULL)
    {
        m->x = active->body.baseX - 0x400;
        m->y = active->body.baseY;
        m->z = active->homeZ + 0x3000;
        m->flags.bits.flip = 1;
        m = m->next;
        if (gWorld->mode2BD & 0x80)
        {
            for (; m != NULL; m = m->next)
                m->x = 0x80000000;
            return;
        }
    }
    mode = gWorld->mode2BD;
    if (mode != 3)
    {
        u32 side = mode & 0x7F;
        struct ActorPart **figSlot = gWorld->slots;
        u16 n = 8;
        u32 next;

        do
        {
            struct ActorPart *fig = *figSlot;

            if (fig->body.mode.bits.side == side && !(fig->flags110.byte & FIG_UNTARGETABLE) &&
                &fig->body != target)
            {
                if (fig->body.mode.bits.side == 2)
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
        if (FIG_SIDE(*figp) != 3 || ((*figp)->flags110.byte & FIG_UNTARGETABLE))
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
   in gWorld->node364 with one sprite node per figure on side (mode2BD & 0x7F) that can be targeted,
   or a single node in mode 3, which hero_marker_sync then places. With mode2BD bit 7 set it also
   puts a second marker (frame, b23 and h2A + 1 taken from the hero's sprite) next to the active
   figure's candidate (marker368), and the menu goes on in state_hero_menu_marker, else in
   state_hero_menu_plain. */
void hero_marker_create(struct MenuOwner *owner)
{
    struct World *world;
    struct StatusTask *panel;
    struct Actor *hero;
    struct SpriteNode *node;
    struct ActorPart **figSlot;
    struct ActorPart *fig;
    struct ActorPart *cand;
    struct Sprite *sprite;
    u32 marker;
    u32 side;
    u32 mode;
    s32 i;

    hero = (struct Actor *)gWorld->obj278;
    marker = hero->motionLeft;
    if (marker != 0)
        return;
    figSlot = gWorld->slots;
    gWorld->node364 = sprite_node_take();
    gWorld->node364->sprite = (struct Sprite *)spawn_obj_by_id(0x7001, 0x16, 1, 1);
    sprite_entry_update(gWorld->node364->sprite);
    mode = gWorld->mode2BD;
    if (mode != 3)
    {
        /* a node for each targetable figure on that side, two figures per pass */
        side = mode & 0x7F;
        gWorld->node364->chain = (struct SpriteNode **)marker;
        for (i = 7; i >= 0; i -= 2)
        {
            fig = figSlot[0];
            if (FIG_SIDE(fig) == side)
            {
                if (!(fig->flags110.byte & FIG_UNTARGETABLE))
                {
                    node = sprite_node_alloc(0x80000000, 0, 0);
                    node->next = (struct SpriteNode *)gWorld->node364->chain;
                    gWorld->node364->chain = (struct SpriteNode **)node;
                }
            }
            fig = figSlot[1];
            if (FIG_SIDE(fig) == side)
            {
                if (!(fig->flags110.byte & FIG_UNTARGETABLE))
                {
                    node = sprite_node_alloc(0x80000000, 0, 0);
                    node->next = (struct SpriteNode *)gWorld->node364->chain;
                    gWorld->node364->chain = (struct SpriteNode **)node;
                }
            }
            figSlot += 2;
        }
    }
    else
    {
        node = sprite_node_alloc(0x80000000, 0, 0);
        node->next = (struct SpriteNode *)marker;
        gWorld->node364->chain = (struct SpriteNode **)node;
    }
    hero_marker_sync();
    world = gWorld;
    panel = world->statusObj;
    panel->index = 0;
    panel->hopSpeed = 0;
    if (world->mode2BD & 0x80)
    {
        cand = active_candidate(world->active);
        if (cand != NULL)
        {
            sprite = (struct Sprite *)spawn_obj_by_id(0x7001, ((struct Actor *)gWorld->obj278)->sprite->anim,
                                                      2, 1);
            sprite_entry_update(sprite);
            sprite->x = (cand->body.baseX / 0x100) + 0x20;
            sprite->y = (cand->body.baseY / 0x100) - 4;
            sprite->frame = ((struct Actor *)gWorld->obj278)->sprite->frame;
            sprite->frameTime = ((struct Actor *)gWorld->obj278)->sprite->frameTime + 1;
            gWorld->marker368 = (u8 *)sprite;
        }
        owner->state = (void (*)(struct MenuOwner *))state_hero_menu_marker;
    }
    else
    {
        owner->state = state_hero_menu_plain;
    }
}

extern u8 **gHeroMenuTextA[];

void state_hero_menu_plain(struct MenuOwner *owner)
{
    struct ActorPart *fig;
    struct Actor *target;
    struct Actor *actor;
    s32 idx;
    s32 i;

    fig = (struct ActorPart *)gWorld->active;
    target = fig->body.owner;
    pick_target_by_input(fig, gWorld->mode2BD);
    if (target != fig->body.owner)
    {
        target = fig->body.owner;
        if (target == NULL)
        {
            show_slot4_text_centered(gHeroMenuTextA[gSys.lang][0]);
            place_at_active((struct TaskNode *)0xF);
            gWorld->active->body.flags77.bits.unk77_3 = 0;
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
                u32 ***tab = (u32 ***)owner28->template;

                show_slot4_text_centered((void *)(*(*tab)[gSys.lang]));
            }
            if ((target->mode.byte & 6) == 2)
                refresh_world_object(target->part, 0x11);
            else
                refresh_world_object(target->part, 0xD);
            gWorld->active->body.flags77.bits.unk77_3 = 1;
        }
        hero_marker_sync();
        set_slot_value(0x5F, -1);
    }
    if (target == NULL)
        hero_actor_walk(&fig->body);
    else
        hero_actor_stand(&fig->body);

    if (gWorld->status.bits.keyBit0 && target != NULL)
    {
        idx = ~gWorld->active->id;
        switch (gWorld->mode346)
        {
        case 0:
            gWorld->pick34A[0][idx] = gWorld->sel347;
            gWorld->cmdA2C8[idx][0] = gWorld->cmd2C2[0][0];
            gWorld->cmdB2CE[idx][0] = gWorld->cmd2C2[1][0];
            break;
        case 1:
        {
            u32 sel = gWorld->heroSel;
            s16 mask = 3 << (sel * 2);
            u8 *base;
            struct BroAttackFlags *party;

            gWorld->pick34A[1][idx] = sel;
            base = (u8 *)gParty;
            party = (struct BroAttackFlags *)base + idx;
            party->levels0 = (party->levels0 & ~mask) | (gWorld->levels318 & mask);
            gWorld->cmdA2C8[idx][1] = gWorld->cmd2C2[0][1];
            gWorld->cmdB2CE[idx][1] = gWorld->cmd2C2[1][1];
            switch (gWorld->flags2BF.byte >> 6)
            {
            case 0:
                gWorld->flagsC.bits.bit2 = 1;
                gWorld->flagsC.bits.bit3 = 1;
                gWorld->flagsC.bits.bit4 = 1;
                gWorld->flagsC.bits.bit5 = 1;
                break;
            case 1:
                gWorld->flagsC.bits.bit2 = 0;
                gWorld->flagsC.bits.bit3 = 0;
                gWorld->flagsC.bits.bit4 = 1;
                gWorld->flagsC.bits.bit5 = 1;
                break;
            case 2:
                gWorld->flagsC.bits.bit2 = 0;
                gWorld->flagsC.bits.bit3 = 0;
                gWorld->flagsC.bits.bit4 = 0;
                gWorld->flagsC.bits.bit5 = 0;
                break;
            }
            break;
        }
        case 2:
        {
            struct ActorPart *f = target->part;
            u32 ok = 0;

            switch (*(u8 *)gWorld->curEntry)
            {
            case 1:
                if (f->hp < f->maxHp)
                    ok = 1;
                break;
            case 3:
                if ((target->mode.byte & 6) == 6)
                    ok = 1;
                break;
            case 11:
                if (f->bp < f->maxBp)
                    ok = 1;
                break;
            case 12:
                if (f->hp < f->maxHp || f->bp < f->maxBp)
                    ok = 1;
                break;
            case 2:
                switch (f->gearEffect[1])
                {
                default:
                    if ((f->status & 0xC00) && (f->turns.word & 0x38000))
                        ok = 1;
                    break;
                case 0x13:
                    if (!(f->status & 0x800))
                        ok = 1;
                    break;
                case 0x14:
                    if (!(f->status & 0x400))
                        ok = 1;
                    break;
                }
                if (f->status & 0xF1AB)
                    ok = 1;
                break;
            case 13:
            case 14:
                ok = 1;
                break;
            }
            if (ok == 0)
            {
                set_slot_value(0x47, -1);
                return;
            }
            gWorld->pick34A[2][idx] = gWorld->item349;
            gWorld->cmdA2C8[idx][2] = gWorld->cmd2C2[0][2];
            gWorld->cmdB2CE[idx][2] = gWorld->cmd2C2[1][2];
            break;
        }
        }
        if ((target->mode.byte & 6) == 4)
            gWorld->slot350[idx] = target->part->slot;
        if (gWorld->mode346 == 2)
        {
            ((struct WorkBufSaved *)gWorkBuf)->saved = (void (*)(struct MenuOwner *))state_stop_menu_obj;
            owner->state = (void (*)(struct MenuOwner *))state_free_saved_list;
            for (i = 0; i < 8; i++)
                gWorld->slots[i]->turns.bits.poseCached = 0;
            gWorld->figMode2C0.bits.bit3 = 1;
        }
        else
        {
            set_slot_value(0x60, -1);
            *(u32 *)(gWorkBuf + 0x8E58) = (u32)state_active_obj_release;
            owner->state = (void (*)(struct MenuOwner *))state_free_saved_list;
            for (i = 0; i < 8; i++)
                gWorld->slots[i]->turns.bits.poseCached = 0;
            gWorld->figMode2C0.bits.bit3 = 1;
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
    if (gWorld->flags2BF.bits.bit4)
        return;
    if (i >= 0 && !(gSys.keys[1].pressed & 0x300))
        return;
    actor = &fig->body;
    hero_actor_cancel(actor);
    switch (gWorld->mode346)
    {
    case 0:
        if (gWorld->hero33F > 1)
        {
            gWorld->count343 |= 0x80;
            set_world_mode_byte(1);
            set_world_effect(0);
            release_slot4_tiles();
            status_anim_wait();
            set_status_entry(gWorld->cursorB33E, gWorld->table31C, 0);
            *(u32 *)(gWorkBuf + 0x8E58) = (u32)hero_select_cursor;
            owner->state = (void (*)(struct MenuOwner *))state_free_saved_list;
        }
        else
        {
            actor->flags77.bits.unk77_3 = 0;
            fig->body.owner = NULL;
            place_at_active((struct TaskNode *)0xF);
            gWorld->sel347 = 0xFF;
            gWorld->cursor342 |= 0x80;
            set_world_mode_byte(0);
            status_anim_wait();
            set_status_entry(gWorld->cursorB33E, gWorld->table31C, 0);
            *(u32 *)(gWorkBuf + 0x8E58) = (u32)hero_select_step;
            owner->state = (void (*)(struct MenuOwner *))state_free_saved_list;
        }
        break;
    case 1:
        gWorld->cursor344 |= 0x80;
        set_world_mode_byte(3);
        set_world_effect(1);
        status_anim_wait();
        set_status_entry(gWorld->cursorB33E, gWorld->table31C, 0);
        queue_obj_upload_entry();
        *(u32 *)(gWorkBuf + 0x8E58) = (u32)hero_select_pick_step;
        owner->state = (void (*)(struct MenuOwner *))state_free_saved_list;
        break;
    case 2:
        gWorld->unk345 |= 0x80;
        set_world_mode_byte(6);
        set_world_effect(2);
        status_anim_wait();
        set_status_entry(gWorld->cursorB33E, gWorld->table31C, 0);
        *(u32 *)(gWorkBuf + 0x8E58) = (u32)hero_select_frame;
        owner->state = (void (*)(struct MenuOwner *))state_free_saved_list;
        break;
    }
    if (gWorld->cursor342 & 0x80)
        setup_status_panel();
    set_slot_value(0x61, -1);
}

/*
 * Battle state: the acting bro picks the target of a command that acts on both
 * bros (gWorld->marker368 is the cursor sprite over the partner). The d-pad moves
 * the target; once one is picked, confirming stores the command for this bro and
 * starts it (or buzzes when neither bro could use it: both at full HP); the cancel
 * block or R/L goes back to the command blocks.
 */
void state_hero_menu_marker(struct StateOwner *owner)
{
    struct ActorPart *bro;
    struct Actor *target;
    struct Actor *broActor;
    struct ActorPart *bro1;
    struct ActorPart *bro2;
    s32 broIndex;
    s32 blockResult;
    u8 locked;
    s32 i;

    bro = gWorld->active;
    target = bro->body.owner;
    pick_target_by_input(bro, gWorld->mode2BD);
    if (target != bro->body.owner)
    {
        /* the target changed: update the help text, the cursor and the marker */
        target = bro->body.owner;
        if (target == NULL)
        {
            show_slot4_text_centered(gHeroMenuTextA[gSys.lang][0]);
            place_at_active((struct TaskNode *)0xF);
            gWorld->active->body.flags77.bits.unk77_3 = 0;
            if (gWorld->marker368 != NULL)
                obj_detach_active(gWorld->marker368);
        }
        else
        {
            show_slot4_text_centered(gStatusTextTable[gSys.lang][2]);
            refresh_world_object(target->part, 0x11);
            gWorld->active->body.flags77.bits.unk77_3 = 1;
            if (gWorld->marker368 != NULL)
            {
                sprite_entry_update((struct Sprite *)gWorld->marker368);
                gWorld->marker368[0x23] = 0;
                /* draw the marker just above the leader's sprite */
                *(u16 *)(gWorld->marker368 + 0x2A) = ((struct Actor *)gWorld->obj278)->sprite->frameTime + 1;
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
    if (gWorld->status.bits.keyBit0 && target != NULL)
    {
        /* confirmed: remember the chosen command for this bro */
        broIndex = ~gWorld->active->id;
        gWorld->pick34A[2][broIndex] = gWorld->item349;
        gWorld->cmdA2C8[broIndex][2] = gWorld->cmd2C2[0][2];
        gWorld->cmdB2CE[broIndex][2] = gWorld->cmd2C2[1][2];
        if (gWorld->marker368 != NULL)
        {
            obj_release_node((struct Sprite *)gWorld->marker368);
            gWorld->marker368 = NULL;
        }
        bro1 = gWorld->fig[0];
        bro2 = gWorld->fig[1];
        /* only useful if a bro still standing is below max HP */
        if (!(((bro1->body.mode.byte & 6) == 2 && bro1->hp < bro1->maxHp) ||
              (bro2 != NULL && (bro2->body.mode.byte & 6) == 2 && bro2->hp < bro2->maxHp)))
        {
            set_slot_value(0x47, -1);
        }
        else
        {
            *(u32 *)(gWorkBuf + 0x8E58) = (u32)state_stop_menu_obj;
            owner->callback = (u32)state_free_saved_list;
            for (i = 0; i < 8; i++)
                gWorld->slots[i]->turns.bits.poseCached = 0;
            gWorld->figMode2C0.bits.bit3 = 1;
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
        locked = gWorld->flags2BF.byte & 0x10;
        if (locked == 0 && (blockResult < 0 || (gSys.keys[1].pressed & (R_BUTTON | L_BUTTON))))
        {
            /* back out to the command blocks */
            if (gWorld->marker368 != NULL)
            {
                obj_release_node((struct Sprite *)gWorld->marker368);
                gWorld->marker368 = NULL;
            }
            hero_actor_stand(broActor);
            broActor->owner = NULL;
            broActor->flags77.bits.unk77_3 = 1;
            gWorld->unk345 |= 0x80;
            set_world_mode_byte(6);
            set_world_effect(2);
            status_anim_wait();
            set_status_entry(gWorld->cursorB33E, gWorld->table31C, 0);
            *(u32 *)(gWorkBuf + 0x8E58) = (u32)hero_select_frame;
            owner->callback = (u32)state_free_saved_list;
            if (gWorld->cursor342 & 0x80)
                setup_status_panel();
            set_slot_value(0x61, -1);
        }
    }
}
