#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/anim_task.h"
#include "actor/actor_candidates.h"
#include "battle/battle_display.h"
#include "gfx/sprite_list.h"
#include "system/agb_main.h"
#include "struct/world.h"

extern struct World *gWorld;

/* the sprite id a pose's animation was loaded from, like the 0x2xxx ids sprite_set_action takes */
#define POSE_ANIM_ID(pose) ((pose)->unk16 | ((((u32)(pose)->unk1E << 28) >> 16) + 0x1000))

/* AnimObj.index of the two heroes: the bitwise NOT of their gParty index */
#define HERO_INDEX_MARIO -1
#define HERO_INDEX_LUIGI -2

/* AnimObj.stepB2 (a figure jump's vertical speed, added to its height unk18) drops by this each frame */
#define FIGURE_JUMP_GRAVITY 0xB3

/* each hero's first animation id; a jump only starts from it */
#define MARIO_ANIM_BASE 0x2000
#define LUIGI_ANIM_BASE 0x204D

/* A battle status slot's object (obj_spawn 0x7001): kind is the status it shows. */
struct StatusSlot
{
    u8 filler0[0x74];
    u8 listSlot;
    u8 filler75[0x78 - 0x75];
    u8 flags78;
    u8 filler79[0x9C - 0x79];
    s32 kind;
    u32 state;
};

struct StatusMarker
{
    u8 filler0[0x10];
    s16 index;
};

/* The task that lays out the status slots: kinds[i] is slot i's kind (0x7F: kind 4, else
   kinds[i] + base); without a table every slot is kind 5. */
struct StatusTask
{
    u8 filler0[4];
    void (*state)(struct StatusTask *);
    u8 filler8[4];
    u8 *kinds;
    u8 filler10[0x12 - 0x10];
    s16 count;
    s16 base;
    s16 shown;
};

struct Flags78Hi3
{
    u8 lo5 : 5;
    u8 hi3 : 3;
};

struct WorldView
{
    u8 filler0[0x7 - 0x0];
    u8 lock; /* bits 5-7: the status slot picked, plus 1 */
    u8 filler8[0xA - 0x8];
    u8 modeByte;
    u8 flags0B;
    u8 fillerC;
    u8 flags0D;
    u8 fillerE[0x1C - 0xE];
    u8 *flagPtr1C;
    u8 filler20[0x74 - 0x20];
    s32 unk74;
    u8 filler78[0x7C - 0x78];
    struct ActiveObj *active;
    struct AnimObj *fig80[2];
    u8 filler88[0x1B8 - 0x88];
    struct Unit24 *units;
    struct Fig *defaultTarget;
    u8 filler1C0[0x1F0 - 0x1C0];
    u8 *tileBank;
    u8 filler1F4[0x24C - 0x1F4];
    void *unk24C;
    void *slot4Tiles;
    u8 filler254[0x278 - 0x254];
    struct Obj *markerObj;
    struct Obj *marks[2];
    struct Obj *slotObjs[2];
    struct WorldEffect *effect;
    struct Obj *timerObj;
    u8 filler294[0x29C - 0x294];
    struct Voice voice29C;
    u32 unk2B0;
    u8 filler2B4[0x2BC - 0x2B4];
    u8 uploadState;
    u8 filler2BD[0x2BF - 0x2BD];
    u8 flags2BF;
    u8 figMode : 2; /* 0: no hero block drawn */
    u8 figLead2 : 1; /* fig2 leads */
    u8 figModeHi : 5;
    u8 flags2C1;
    s8 scroll[3]; /* first list entry shown, per list kind */
    s8 cursorRow[3]; /* row of the cursor in the 5 shown, per list kind */
    u8 filler2C8[0x2F9 - 0x2C8];
    u8 stateByte;
    u8 filler2FA[0x2FC - 0x2FA];
    struct BattleObj *slots[4];
    struct BattleObj *held[1]; /* lock slot 5: the slot taken out of slots[] (status_anim_start) */
    struct Obj *statusObj;
    u16 counter314;
    u16 scroll316;
    u32 tierBits;
    u8 filler31C[0x32C - 0x31C];
    u8 items2[19]; /* entries of list kind 2 */
    u8 count0;
    u8 count1;
    u8 count2;
    u8 filler342;
    u8 sel[3]; /* selected entry (low 7 bits), per list kind */
    u8 filler346[0x348 - 0x346];
};

struct AnimObj
{
    u8 filler0[0x8 - 0x0];
    struct AnimPic pic;
    u8 filler14[0x18 - 0x14];
    s32 unk18;
    u8 filler1C[0x28 - 0x1C];
    u8 *anim;
    u8 filler2C[0x40 - 0x2C];
    s32 unk40;
    u8 filler44[0x4C - 0x44];
    u32 unk4C;
    u8 filler50[0x58 - 0x50];
    u32 unk58;
    u8 filler5C[0x77 - 0x5C];
    u8 flags77;
    u8 filler78[0x7E - 0x78];
    u8 ctrl;
    u8 filler7F[0xB2 - 0x7F];
    u16 stepB2;
    u8 fillerB4[0xEC - 0xB4];
    s16 index;
    u8 fillerEE[0xF0 - 0xEE];
    u8 *part;
    u8 fillerF4[0x108 - 0xF4];
    s16 unk108; /* a party member's stat28 (code_08105A30.c) */
    u16 factor10A;
    u16 factor10C;
    u8 filler10E[0x118 - 0x10E];
    void *lowestPose;
    u16 factor11C;
    u16 bits;
    u8 unk120;
    u8 unk121;
    u8 flags;
    u8 filler123[0x126 - 0x123];
    u16 unk126;
    u8 unk128;
    u8 unk129;
    u8 unk12A;
    u8 filler12B;
    u8 unk12C;
    u8 filler12D[0x130 - 0x12D];
};

/* AnimObj.bits: the battle statuses a figure has (see code_08108AC8.c). */
enum AnimStatusBits
{
    ANIM_STATUS_BIT1 = 0x0001,     /* bits 0-1: one of two exclusive statuses (anim_bit1_chance) */
    ANIM_STATUS_BIT2 = 0x0002,     /* (anim_bit2_chance) */
    ANIM_STATUS_MOTION_A = 0x000C, /* 4: raised, 8: lowered, by factor10A (anim_set_motion_a) */
    ANIM_STATUS_MOTION_B = 0x0030, /* 0x10: raised, 0x20: lowered, by factor10C (anim_set_motion_b) */
    ANIM_STATUS_MOTION_C = 0x00C0, /* 0x40: raised, 0x80: lowered, by factor11C (anim_set_motion_c) */
    ANIM_STATUS_BIT100 = 0x0100,   /* 0x100 and 0x200 exclude each other */
    ANIM_STATUS_BIT200 = 0x0200,
    ANIM_STATUS_BIT400 = 0x0400,   /* 0x400 and 0x800 cancel each other out (anim_bit400_step) */
    ANIM_STATUS_BIT800 = 0x0800,   /* (anim_chance_start) */
    ANIM_STATUS_BIT1000 = 0x1000,  /* bits 12-15: rolled by anim_roll_bit* */
    ANIM_STATUS_BIT2000 = 0x2000,
    ANIM_STATUS_BIT4000 = 0x4000,
    ANIM_STATUS_BIT8000 = 0x8000
};

/* Bits 15-17 of the word at AnimObj+0x120: the turns status 0x400 / 0x800 has left. */
#define ANIM_STATUS_400_800_TURNS 0x38000

/* AnimObj.unk12C of a hero with status 0x800 / 0x400 of its own, which it keeps
   (anim_end_mode gives it back when the timed one ends). */
#define FIGURE_KIND_OWN_BIT800 0x13
#define FIGURE_KIND_OWN_BIT400 0x14

struct SpriteObj;
void sprite_set_action(struct SpriteObj *obj, s32 mode, s32 image, s32 flags);
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);
void ensure_code_entry(u32 key);
u32 is_state_busy(void);
struct TaskNode;
struct TaskNode *task_create_list_40(void *fn);
struct TaskNode *task_create_list_4c(void *fn, void *obj);

/* Called when the turns of status 0x400 / 0x800 run out: clears both statuses, gives a hero whose
   unk12C says it has one of them of its own (0x13: 0x800, 0x14: 0x400) that status back and
   refreshes its pose, then clears the turn counter. */
void anim_end_mode(struct AnimObj *obj)
{
    if (*(u32 *)((u8 *)obj + 0x120) & ANIM_STATUS_400_800_TURNS)
    {
        obj->bits &= ~(ANIM_STATUS_BIT400 | ANIM_STATUS_BIT800) & 0xFFFF;
        if (obj->index < 0)
        {
            u32 kind = obj->unk12C;
            u32 bits = obj->bits;
            u32 next;

            if (kind != FIGURE_KIND_OWN_BIT800)
            {
                next = bits;
                if (kind == FIGURE_KIND_OWN_BIT400)
                {
                    next |= ANIM_STATUS_BIT400;
                }
            }
            else
            {
                next = ANIM_STATUS_BIT800 | bits;
            }
            obj->bits = next;
            obj->unk128 = 0xFF;
            obj->unk126 = 1;
            obj->unk12A = 1;
            ((struct AnimFlags *)&obj->flags)->bit6 = 1;
        }
        *(u32 *)((u8 *)obj + 0x120) &= ~ANIM_STATUS_400_800_TURNS;
    }
}

/* Ends a hero's marker once its pose has finished: stops the marker's action, clears the figure's
   bit 5, returns the task to state 0 and stops the hero's song (0x147 for Mario, 0xF5 for Luigi). */
void state_hero_marker_end(struct AnimTask *owner)
{
    struct AnimObj *obj = owner->obj;
    struct AnimPic *pic = &obj->pic;

    if (pic->pose->flags & 8)
    {
        u32 song;
        s32 index;

        sprite_set_action((struct SpriteObj *)pic, -1, -1, 0);
        ((struct AnimFlags *)&obj->flags)->bit5 = 0;
        owner->state = 0;
        index = obj->index;
        song = 0xF5;
        if (index == HERO_INDEX_MARIO)
        {
            song += 0x52;
        }
        sound_stop_song(song);
    }
}

// Starts the hero marker when its control bits say it is active (bits 1-2 == 2): plays the marker
// action (a lower one when the object has no index), moves the owner to state_hero_marker_end and
// sets the matching slot value. Otherwise it clears the object's bit 5 and resets the owner's state.
void state_hero_marker_begin(struct AnimTask *owner)
{
    struct AnimObj *obj = owner->obj;

    if ((obj->ctrl & 6) == 2)
    {
        struct AnimPic *pic = &obj->pic;
        s32 index;
        s32 noIndex;
        u32 action;
        u32 slot;

        index = obj->index;
        noIndex = -1;
        action = 0x2057;
        if (index == noIndex)
        {
            action -= 0x2F;
        }
        sprite_set_action((struct SpriteObj *)pic, 2, action, 0);
        owner->state = state_hero_marker_end;
        if (obj->index == noIndex)
        {
            slot = 0x147;
        }
        else
        {
            slot = 0xF5;
        }
        set_slot_value(slot, noIndex);
    }
    else
    {
        ((struct AnimFlags *)&obj->flags)->bit5 = 0;
        owner->state = 0;
    }
}

/* Like state_hero_marker_end, but leaves the hero's song playing: once the marker's pose has finished, stops
   the marker's action, clears the figure's bit 5 and returns the task to state 0. */
void state_hero_marker_end_quiet(struct AnimTask *owner)
{
    struct AnimObj *obj = owner->obj;
    struct AnimPic *pic = &obj->pic;

    if (pic->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)pic, -1, -1, 0);
        ((struct AnimFlags *)&obj->flags)->bit5 = 0;
        owner->state = 0;
    }
}

/* Counts owner->timer down one frame at a time. When it runs out, plays sound 0x151
   (set_slot_value with -1) and moves the task on to state_hero_marker_end_quiet. */
void state_countdown_slot(struct AnimTask *owner)
{
    u16 timer = owner->timer;

    if ((s16)owner->timer != 0)
    {
        s32 remaining = timer - 1;

        owner->timer = remaining;
        if ((remaining << 16) != 0)
        {
            return;
        }
    }
    set_slot_value(0x151, -1);
    owner->state = state_hero_marker_end_quiet;
}

/* Waits until the game isn't busy, then starts the hero's ready pose (0x202B for Mario, 0x205A for
 * Luigi), plays the ready sound slot (0xF0 or 0xFE) and counts 16 frames in state_countdown_slot. */
void state_wait_ready(struct AnimTask *owner)
{
    if (!(u8)is_state_busy()) {
        struct AnimObj *obj = owner->obj;
        struct AnimPic *pic = &obj->pic;
        u32 action;
        u32 slot;

        if (obj->index == HERO_INDEX_MARIO)
        {
            action = 0x202B;
        }
        else
        {
            action = 0x205A;
        }
        sprite_set_action((struct SpriteObj *)pic, 0, action, 0);
        if (obj->index == HERO_INDEX_MARIO)
        {
            slot = 0xF0;
        }
        else
        {
            slot = 0xFE;
        }
        set_slot_value(slot, -1);
        owner->timer = 0x10;
        owner->state = state_countdown_slot;
    }
}

/* Figure wait control: while the figure's control bits are 2, it loads its wait animation
   (0x205A, or 0x202B when the figure is Mario, HERO_INDEX_MARIO) and goes to state_wait_ready.
   Otherwise it clears flags bit 5 and ends the state. */
void task_wait_control(struct AnimTask *owner)
{
    struct AnimObj *obj = owner->obj;

    if ((obj->ctrl & 6) == 2)
    {
        s32 index;
        s32 mario;
        u32 action;

        index = obj->index;
        mario = HERO_INDEX_MARIO;
        action = 0x205A;
        if (index == mario)
        {
            action -= 0x2F;
        }
        ensure_code_entry(action);
        owner->state = state_wait_ready;
    }
    else
    {
        ((struct AnimFlags *)&obj->flags)->bit5 = 0;
        owner->state = 0;
    }
}

/* Clears the lowered flag 0x80 of ANIM_STATUS_MOTION_C in obj->bits and resets its factor (factor11C)
 * to 0x100, unchanged, when the status is set. */
void anim_bit80_scale11c(struct AnimObj *obj)
{
    if (obj->bits & 0x80)
    {
        obj->bits &= ~0x80;
        obj->factor11C = 0x100;
    }
}

/* Clears the "lowered" bit 0x20 of the motion B status (ANIM_STATUS_MOTION_B) once it has been
 * applied, and resets the motion factor factor10C to 0x100 (8.8 fixed point: unchanged). */
void anim_bit20_scale10c(struct AnimObj *obj)
{
    if (obj->bits & 0x20)
    {
        obj->bits &= 0xFFDF;
        obj->factor10C = 0x100;
    }
}

/* When the lowered bit (8) of the stat motion is set, clears it and resets the motion factor to
   1.0 (0x100 in 8.8 fixed point, unchanged). */
void anim_bit8_scale10a(struct AnimObj *obj)
{
    if (obj->bits & 8)
    {
        obj->bits &= 0xFFF7;
        obj->factor10A = 0x100;
    }
}

/* Clears the four high status bits (0xF000: the 0x1000 to 0x8000 flags) of obj->bits and keeps the low 12 bits. */
void anim_clear_high_bits(struct AnimObj *obj)
{
    obj->bits &= 0xFFF;
}

/* Stops an animation's mode bits (low two bits of bits). An object with no index (index < 0)
 * that isn't already flagged 0x20 gets a wait task (task_wait_control) that watches it, and
 * the flag is set. */
void anim_stop_mode(struct AnimObj *obj)
{
    if (obj->bits & 3)
    {
        if (obj->index < 0)
        {
            if ((obj->flags & 0x20) == 0)
            {
                struct AnimTask *task = (struct AnimTask *)task_create_list_40(task_wait_control);

                task->obj = obj;
                ((struct AnimFlags *)&obj->flags)->bit5 = 1;
            }
        }
        obj->bits &= 0xFFFC;
    }
}

/* Rolls a percent chance for the animation object: does nothing (returns 0) if its 0x8000 bit is
   already set or the roll misses. On a hit, sets the 0x8000 bit and puts its flags in mode 3, then
   returns 1. */
s32 anim_roll_bit8000(struct AnimObj *obj, s32 chance)
{
    if (obj->bits & 0x8000)
    {
        return 0;
    }
    if (chance < rand_below(100, mt19937_next()))
    {
        return 0;
    }
    obj->bits = (s16)(obj->bits & 0xFFF) | (s16)0x8000;
    ((struct AnimFlags *)&obj->flags)->mode = 3;
    return 1;
}

/* Rolls a percent chance (rand_below(100) must be <= chance to succeed). If the roll succeeds and
 * the object's 0x4000 bit is still clear, sets that bit (keeping the low 12 bits) and switches its
 * mode to 3. Returns 1 when the bit was set, 0 otherwise. Sibling rolls set 0x2000, 0x1000, 0x8000. */
s32 anim_roll_bit4000(struct AnimObj *obj, s32 chance)
{
    if (obj->bits & 0x4000)
    {
        return 0;
    }
    if (chance < rand_below(100, mt19937_next()))
    {
        return 0;
    }
    obj->bits = (obj->bits & 0xFFF) | 0x4000;
    ((struct AnimFlags *)&obj->flags)->mode = 3;
    return 1;
}

/* Rolls the 0x2000 status (bits 12-15 are the rolled statuses, see AnimStatusBits) for obj: fails if
   obj already has it or a d100 roll comes up above chance. On success it replaces the rolled bits
   with 0x2000 and sets the pose's mode to 3. Returns 1 if the status was given. */
s32 anim_roll_bit2000(struct AnimObj *obj, s32 chance)
{
    if (obj->bits & ANIM_STATUS_BIT2000)
    {
        return 0;
    }
    if (chance < rand_below(100, mt19937_next()))
    {
        return 0;
    }
    obj->bits = (obj->bits & 0xFFF) | ANIM_STATUS_BIT2000;
    ((struct AnimFlags *)&obj->flags)->mode = 3;
    return 1;
}

/* Rolls a chance percent (0-99) for an animation object that doesn't yet have bit 0x1000 set.
   On success it sets bit 0x1000, switches the flags' mode to 3 and returns 1; otherwise returns 0. */
s32 anim_roll_bit1000(struct AnimObj *obj, s32 chance)
{
    if (obj->bits & 0x1000)
    {
        return 0;
    }
    if (chance < rand_below(100, mt19937_next()))
    {
        return 0;
    }
    obj->bits = (obj->bits & 0xFFF) | 0x1000;
    ((struct AnimFlags *)&obj->flags)->mode = 3;
    return 1;
}

/* Looks up the figure's lowest-order pose the first time it is needed; flag bit 6 marks it as cached. */
void anim_ensure_pose(struct AnimObj *anim)
{
    if ((anim->flags & 0x40) == 0)
    {
        anim->lowestPose = find_lowest_order_pose((struct Actor *)&anim->pic);
        ((struct AnimFlags *)&anim->flags)->bit6 = 1;
    }
}

/* Clears the motion status bits in clearMask (ANIM_STATUS_MOTION_A/B/C). Each motion whose bits are cleared
 * gets its factor back to 0x100 (8.8, unchanged). */
void anim_clear_flag_bits(struct AnimObj *obj, u32 clearMask)
{
    if (clearMask & ANIM_STATUS_MOTION_A)
    {
        obj->factor10A = 0x100;
    }
    if (clearMask & ANIM_STATUS_MOTION_B)
    {
        obj->factor10C = 0x100;
    }
    if (clearMask & ANIM_STATUS_MOTION_C)
    {
        obj->factor11C = 0x100;
    }
    obj->bits &= ~clearMask;
}

/* A or B pressed: makes hero figure gWorld->fig80[slot] jump. Plays the buzzer (0x15F, unless
 * flags2C1 bit 3 mutes it) when that figure is missing or not under player control. The jump
 * only starts while the hero is in pose kind 0, 1 or 0xE showing his base animation (Mario 0x2000,
 * Luigi 0x204D): it sets flags0B bit 2 and starts the jump task (state_figure_wait) on his body. */
void figure_select_action(s32 slot)
{
    struct AnimObj *hero = (struct AnimObj *)gWorld->fig[slot];
    struct AnimPose *pose;
    u8 kind;
    s16 heroIndex;

    if (hero == NULL)
    {
        if ((gWorld->flags2C1.byte & 8) == 0)
            set_slot_value(0x15F, -1);
        return;
    }
    /* control mode (bits 1-2) must be 1 */
    if ((hero->ctrl & 6) != 2)
    {
        if ((gWorld->flags2C1.byte & 8) == 0)
            set_slot_value(0x15F, -1);
        return;
    }
    pose = hero->pic.pose;
    kind = pose->kind21;
    if ((kind == 0 || kind == 0xE || kind == 1)
        && ((heroIndex = hero->index) != HERO_INDEX_MARIO || POSE_ANIM_ID(pose) == MARIO_ANIM_BASE)
        && (heroIndex != HERO_INDEX_LUIGI || POSE_ANIM_ID(pose) == LUIGI_ANIM_BASE))
    {
        gWorld->flags0B.bits.bit2 = 1;
        task_create_list_4c(state_figure_wait, (u8 *)hero + 8);
    }
}

/* Task state after figure_select_action: sets flags0B bit 2 and checks that the hero is still in his
 * base animation (kind 0, 1 or 0xE, and POSE_ANIM_ID of MARIO_ANIM_BASE or LUIGI_ANIM_BASE). If so, the
 * jump starts (state_figure_begin). Otherwise the task ends and bit 2 is cleared. */
void state_figure_wait(struct AnimTask *owner)
{
    struct AnimObj *obj = owner->obj;
    struct AnimPose *sprite;
    u8 kind;
    s16 heroIndex;

    gWorld->flags0B.bits.bit2 = 1;
    sprite = obj->pic.sprite;
    kind = sprite->kind21;
    if (!((kind == 0 || kind == 0xE || kind == 1)
          && ((heroIndex = *(s16 *)(obj->anim + 0xEC)) != HERO_INDEX_MARIO
              || POSE_ANIM_ID(sprite) == MARIO_ANIM_BASE)
          && (heroIndex != HERO_INDEX_LUIGI || POSE_ANIM_ID(sprite) == LUIGI_ANIM_BASE)))
    {
        owner->state = 0;
        gWorld->flags0B.bits.bit2 = 0;
    }
    else
    {
        owner->state = state_figure_begin;
        owner->state(owner);
    }
}

/* Starts a figure's jump (task state after state_figure_wait): ends the task if the object is
 * busy with a state of its own; otherwise plays sound 0x2B, sets the jump's starting speed and
 * plays the jump action (5; the active hero uses 0xA unless bit 3 of its flags77 is set), then
 * moves on to state_figure_move. World.flags0B bit 2 stays set while the jump runs. */
void state_figure_begin(struct AnimTask *owner)
{
    struct AnimObj *obj = owner->obj;
    u32 (*isqrt)(u32);

    gWorld->flags0B.bits.bit2 = 1;
    if (obj->unk4C != 0)
    {
        gWorld->flags0B.bits.bit2 = 0;
        owner->state = 0;
        return;
    }
    set_slot_value(0x2B, -1);
    isqrt = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt);
    obj->stepB2 = ((s32)isqrt(0xB37D29) - FIGURE_JUMP_GRAVITY) / 2;
    if (obj == (struct AnimObj *)(gWorld->active + 8))
    {
        sprite_set_action((struct SpriteObj *)obj, (*(gWorld->active + 0x7F) & 8) ? 5 : 0xA, 0, 0);
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
    }
    ((struct AnimPoseFlags *)&obj->pic.sprite->flags)->mode = 1;
    owner->state = state_figure_move;
}

/* A figure's jump: each frame gravity lowers stepB2 and the height (unk18) follows it. When it falls
   back to the ground it lands (action 6, except for gWorld->active + 8) and the task moves on to
   state_figure_limit. */
void state_figure_move(struct AnimTask *owner)
{
    struct AnimObj *obj = owner->obj;

    gWorld->flags0B.bits.bit2 = 1;
    if (obj->unk4C != 0)
    {
        gWorld->flags0B.bits.bit2 = 0;
        owner->state = 0;
        return;
    }
    obj->stepB2 -= FIGURE_JUMP_GRAVITY;
    obj->unk18 = obj->unk40 + (s16)obj->stepB2;
    if ((s16)obj->stepB2 > 0)
    {
        return;
    }
    if ((u8 *)obj != gWorld->active + 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
    }
    ((struct AnimPoseFlags *)&obj->pic.sprite->flags)->mode = 1;
    ((struct AnimFlags77 *)&obj->flags77)->low3 = 1;
    owner->state = state_figure_limit;
}

/* Figure jump state, after the rise: the figure keeps falling by FIGURE_JUMP_GRAVITY per frame until it reaches
 * the height of its animation's ground (anim + 0xE0). There it is put back on the ground: the action is reset
 * (unless it's the hero marker), and the state moves on to state_figure_end. A figure whose unk4C is set is
 * released at once. */
void state_figure_limit(struct AnimTask *owner)
{
    struct AnimObj *obj = owner->obj;

    gWorld->flags0B.bits.bit2 = 1;
    if (obj->unk4C != 0)
    {
        gWorld->flags0B.bits.bit2 = 0;
        owner->state = 0;
        return;
    }
    obj->stepB2 -= FIGURE_JUMP_GRAVITY;
    obj->unk18 = obj->unk40 + (s16)obj->stepB2;
    if (obj->unk18 > *(s32 *)(obj->anim + 0xE0))
    {
        return;
    }
    obj->unk58 = 0;
    ((struct AnimFlags77 *)&obj->flags77)->low3 = 0;
    obj->unk18 = *(s32 *)(obj->anim + 0xE0);
    if ((u8 *)obj != gWorld->active + 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
    }
    owner->state = state_figure_end;
}

/* Last state of a figure's action. It sets the world's busy bit (bit2) and ends at once when
   the figure's unk4C is set. The hero marker's action comes from its flag bits; any other figure
   waits until its sprite's flag 8 is set, then gets action 0. Then the busy bit is cleared and the
   task goes back to state 0. */
void state_figure_end(struct AnimTask *owner)
{
    struct AnimObj *obj = owner->obj;

    gWorld->flags0B.bits.bit2 = 1;
    if (obj->unk4C != 0)
    {
        gWorld->flags0B.bits.bit2 = 0;
        owner->state = 0;
        return;
    }
    if (obj == (struct AnimObj *)(gWorld->active + 8))
    {
        u32 flagBits = (u32)*(gWorld->active + 0x7F) >> 3;
        u32 action = 1;

        action &= ~flagBits;
        sprite_set_action((struct SpriteObj *)obj, action, 0, 0);
    }
    else
    {
        if ((obj->pic.sprite->flags & 8) == 0)
        {
            return;
        }
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
    }
    gWorld->flags0B.bits.bit2 = 0;
    owner->state = 0;
}

/* Lays out the battle status slots for the task: slot i gets the kind from task->kinds (0x7F: kind 4,
 * else plus kindBase; without a table every slot is kind 5), creating the slot object where there is
 * none, and releases the slots past task->count. A slot the lock has picked up goes back into its place
 * first. Sets the scroll step for the slots shown. */
void status_slots_setup(struct StatusTask *task)
{
    s32 count;
    s32 kindBase;
    u8 *kinds;
    struct StatusSlot *picked;
    struct StatusSlot *slot;
    s32 kind;
    s32 i;

    count = task->count;
    kindBase = task->base;
    kinds = task->kinds;
    if (gWorld->affine.byte & 0xE0)
    {
        /* lock slots 1-4 are slots[0-3], 5 is held[0] */
        picked = (struct StatusSlot *)((struct WorldView *)gWorld)->held[(gWorld->affine.byte >> 5) - 5];
        for (i = 0;; i++)
        {
            if (kinds != NULL)
                kind = kinds[i];
            else
                kind = 5;
            if (kind == 0x7F)
                kind = 4;
            else if (kinds != NULL)
                kind += kindBase;
            if (kind == picked->kind)
                break;
        }
        if ((struct StatusSlot *)gWorld->table2FC[i] != NULL)
            obj_release((struct PoolObj *)((struct StatusSlot *)gWorld->table2FC[i]));
        ((struct WorldView *)gWorld)->slots[i] = (struct BattleObj *)picked;
        ((struct WorldView *)gWorld)->held[(gWorld->affine.byte >> 5) - 5] = NULL;
        gWorld->affine.bits.hi3 = i + 1;
    }
    for (i = 0; i < count; i++)
    {
        slot = (struct StatusSlot *)gWorld->table2FC[i];
        if (slot == NULL)
        {
            slot = (struct StatusSlot *)obj_spawn(NULL, 0x7001, *(s32 *)(gWorld->active + 0x40) / 0x100, *(s32 *)(gWorld->active + 0x44) / 0x100, 0x30, 0, 1);
            slot->listSlot = 0xFF;
            ((struct Flags78Hi3 *)&slot->flags78)->hi3 = 1;
            ((struct WorldView *)gWorld)->slots[i] = (struct BattleObj *)slot;
        }
        if (kinds != NULL)
            kind = kinds[i];
        else
            kind = 5;
        if (kind == 0x7F)
            kind = 4;
        else if (kinds != NULL)
            kind += kindBase;
        slot->kind = kind;
        slot->state = 0;
    }
    for (i = count; i < 4; i++)
    {
        if ((struct StatusSlot *)gWorld->table2FC[i] != NULL)
            obj_release((struct PoolObj *)((struct StatusSlot *)gWorld->table2FC[i]));
        gWorld->table2FC[i] = NULL;
    }
    task->shown = count;
    gWorld->counter314 = 0;
    gWorld->scroll316 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((struct StatusMarker *)gWorld->statusObj)->index << 8, count);
    task->state = (void (*)(struct StatusTask *))state_status_wait_slot;
}
