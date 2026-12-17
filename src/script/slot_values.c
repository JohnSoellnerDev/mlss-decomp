/* Reads and writes slot values and positions for scripts, plus world flags and item rewards. */

#include "global.h"
#include "struct/owner.h"
#include "struct/party_member.h"
#include "struct/task_obj.h"
#include "struct/bit0_bits.h"
#include "struct/obj_flags.h"
#include "struct/cam_target.h"
#include "struct/spr_bits11.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/battle_obj.h"
#include "struct/effect.h"
#include "struct/owner_obj.h"
#include "struct/sys.h"
#include "actor/actor_motion.h"
#include "battle/battle_display.h"
#include "battle/turn_states.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "script/part_cmds.h"
#include "script/party_rewards.h"
#include "script/scene_task.h"
#include "script/slot_values.h"
#include "effect/particle_points.h"
#include "structs.h"
#include "actor/actor_candidates.h"
#include "menu/result_screen.h"
#include "text/text_window.h"

struct OwnerState
{
    u8 filler0[0x1788];
    u32 flags1788;
    u8 filler178C[0x1798 - 0x178C];
    u32 flags1798;
    u8 filler179C[0x179D - 0x179C];
    u8 state179D;
};

struct RingEntry
{
    u32 unk0;
    u8 filler4[0xC - 0x4];
    u8 keyC;
    u8 filler[0xF - 0xD];
    u8 flagF;
};

struct RingBlock
{
    struct RingEntry *entries;
};

struct HitRec
{
    u8 filler0[0x24];
    u16 h24;
    u16 h26;
};

/* gLevelExpTable: per party member 99 records of 12 bytes; experience is 24 bits at byte 6. */
struct LevelExp
{
    u8 filler0[6];
    u32 exp : 24;
    u8 filler9[3];
} __attribute__((packed, aligned(2)));

extern const struct LevelExp gLevelExpTable[][99];

// Slot.flags7E bits 1-2: the lock bits
struct SlotFlags7E
{
    u8 filler0[0x7E];
    u8 bit0 : 1;
    u8 lock : 2;
    u8 rest : 5;
};

// Slot.status111 bit 1: busy this frame
struct SlotStatus111
{
    u8 filler0[0x111];
    u8 bit0 : 1;
    u8 busy : 1;
    u8 rest : 6;
};

/* An enemy's record in gWorkBuf (0x2C bytes each, from gWorkBuf + WORK_ENEMY_RECS). */
struct WorkEnemy
{
    u8 filler0[4];
    u8 unk4;
    u8 filler5;
    u16 unk6;
    u8 filler8[0x1A - 0x8];
    u16 unk1A;
    u8 filler1C[0x24 - 0x1C];
    u16 unk24;
    u16 unk26;
    u8 filler28[0x2C - 0x28];
};

#define WORK_ENEMY_RECS 0x33E0

struct Cam
{
    u8 filler0[0x34];
    struct CamTarget *target;
};

struct CopyNode
{
    u32 unk0;
    u8 filler4[0x14 - 0x4];
    u32 unk14;
};

struct SubStartCmd
{
    u32 mode;
    u32 arg;
    u16 unk8;
    u16 unkA;
    u16 unkC;
};

extern struct World *gWorld;
extern u8 *gWorkBuf;

struct WorkHits
{
    u8 filler0[0x8E3E];
    u16 hitKeys[4];
    u8 hitCounts[4];
};
extern u8 *gParty;
extern u8 gItemTable[];

/* A slot index below WORLD_SLOT_COUNT is an object of gWorld->slots; the others are objects of
   gWorkBuf, WORK_SLOT_OBJ_SIZE bytes each, indexed from gWorkBuf + WORK_SLOT_OBJS. */
#define WORLD_SLOT_COUNT 8
#define WORK_SLOT_OBJS 0x300
#define WORK_SLOT_OBJ_SIZE 0xD0

extern const u8 gRomMotionTable[];
void run_slot_script(s32 index);

u8 is_state_busy(void);
void draw_sprite_small(u32 kind, u32 x, u32 y);
void draw_sprite_block(u32 a, u32 b, u32 c, u32 d, u32 e);
void display_finish(u32 a, s32 b);
void display_pause(void);
void obj_detach_active(void *obj);
u8 sub_obj_running(void *menu);
void offset_three_words(u8 *camera, s32 *a, s32 *b, s32 *d, u32 hide);
void task_spawn_wait_idle(void *obj);

// Sets slot idx. Slots 0-7 are the world's slot objects; the others are records in the work
// buffer (0xD0 bytes each, from +0x300). With mode 0 it sets the slot's timer (slot_set_timer);
// otherwise it sets the slot's speed (unk7C): bit 6 of value gives a 4-bit value << 4, a nonzero
// value is used << 8, and 0 restores the default kept at +0x90. The slot's timer is then cleared.
void slot_set_value(void *unused0, s16 idx, u32 value, u8 mode)
{
    s32 slot = idx;
    struct Actor *obj;
    if (slot <= 7)
    {
        struct World *world = gWorld;
        u32 offset = slot * sizeof(struct ActorPart *);
        u32 slotPtr = (u32)world->slots;
        slotPtr += offset;
        obj = (struct Actor *)(*(u8 **)slotPtr + 8);
    }
    else
    {
        u32 offset;
        u8 **workBuf = &gWorkBuf;
        offset = 0xD0 * slot;
        offset += (u32)*workBuf;
        obj = (struct Actor *)(offset + 0x300);
    }
    if (mode != 0)
    {
        if ((value & 0x40) != 0)
            obj->motionSpeed = (value & 0xF) << 4;
        else if (value != 0)
            obj->motionSpeed = value << 8;
        else
            obj->motionSpeed = *(u16 *)((u8 *)obj + 0x90);
        obj->motionStart = 0;
    }
    else
        slot_set_timer(idx, value);
}

// Reads one field of a slot for the scripts (field ids are the script's numbers). Slot fields are
// 8-29. Its keyEC names the owner: below 0 is a party member (the stats 0-7, level 0x15, exp 0x16,
// 0x17 and the exp table entry of its level, 0x1B), 0 or more is an enemy in the work buffer.
// Unknown fields and fields of the other owner kind read -1.
s32 slot_get_field(void *unused0, s16 slotIdx, s32 field)
{
    s32 ownerKey = gWorld->slots[slotIdx]->slot;
    struct ActorPart *slot = gWorld->slots[slotIdx];

    switch (field)
    {
    case 8:
        return slot->hp;
    case 9:
        return ownerKey < 0 ? slot->power : -1;
    case 10:
        return slot->speed;
    case 11:
        return ownerKey < 0 ? slot->sp : -1;
    case 14:
        return -1;
    case 15:
        return slot->defense;
    case 16:
        return slot->unk108;
    case 17:
        return slot->unk11E;
    case 18:
        return (u32)slot->body.param9C;
    case 19:
        return (u32)slot->body.paramA0;
    case 20:
        return (u32)slot->body.paramA4;
    case 24:
        return slot->unk10E;
    case 25:
        return ((struct SlotFlags7E *)slot)->lock;
    case 26:
        if ((slot->body.mode & 6) == 2 || (slot->body.mode & 6) == 4)
            return 1;
        return 0;
    case 28:
        return ((struct SlotStatus111 *)slot)->busy;
    case 29:
        return slot->flags110 >> 7;
    default:
        if (ownerKey < 0)
        {
            struct PartyMember *member = (struct PartyMember *)gParty - ownerKey - 1;

            switch (field)
            {
            case 0:
                return member->hpMaxBase;
            case 1:
                return member->unk1A;
            case 2:
                return member->unk1E;
            case 3:
                return member->bpMaxBase;
            case 4:
                return member->hpMax;
            case 5:
                return member->unk1C;
            case 6:
                return member->stat20;
            case 7:
                return member->bpMax;
            case 0x15:
                return member->level;
            case 0x16:
                return member->exp;
            case 0x17:
                return *(u16 *)(gParty + 0x88);
            case 0x1B:
                return gLevelExpTable[~ownerKey][member->level - 1].exp;
            }
        }
        else
        {
            struct WorkEnemy *enemy = (struct WorkEnemy *)(gWorkBuf + WORK_ENEMY_RECS) + slotIdx;

            switch (field)
            {
            case 0:
            case 4:
                return enemy->unk6;
            case 2:
            case 6:
                return enemy->unk1A;
            case 0x15:
                return enemy->unk4;
            case 0x16:
                return enemy->unk24;
            case 0x17:
                return enemy->unk26;
            }
        }
        break;
    }
    return -1;
}

/* Value 6 of the script's get-value command: what the current entry (table2FC, picked by the s16
 * at ptr310 + 0x10) has chosen, as one index, or -1. With a camera target that is its part's byte
 * +0xF4 + 0x11 (only in state_hero_menu_plain), with entry mode 5 (+0x9C) 0x10, otherwise the first
 * of unk343 (+4), unk344 (+7), unk345 (+0x19) and unk342 (+0) that is set (bit 7 clear). */
u32 world_frame_index(struct Owner *owner)
{
    s32 index;
    struct BattleObj *entry;
    if (gWorld->statusObj == 0)
        return -1;
    index = *(s16 *)((u8 *)gWorld->statusObj + 0x10);
    entry = gWorld->table2FC[index];
    if (entry == 0)
        return -1;
    if (((struct Cam *)gWorld->active)->target != 0)
    {
        if (gWorld->callback24 != (void *)state_hero_menu_plain)
            return -1;
        return ((struct Cam *)gWorld->active)->target->ptr28[0xF4] + 0x11;
    }
    if (entry->kind == 5)
        return 0x10;
    if ((gWorld->count343 & 0x80) == 0)
        return gWorld->count343 + 4;
    if ((gWorld->cursor344 & 0x80) == 0)
        return gWorld->cursor344 + 7;
    if ((gWorld->unk345 & 0x80) == 0)
        return gWorld->unk345 + 0x19;
    if ((gWorld->cursor342 & 0x80) == 0)
        return gWorld->cursor342;
    return -1;
}

/* Frame index for the world's current entry, or -1 when there is none. While the hero menu is
   open (camera target set) it is the target's frame + 0x11; an entry of kind 5 gives 0x10;
   otherwise it is flags2BF >> 6 unless unk344 bit 7 is set. */
u32 world_frame_index_b(struct Owner *owner)
{
    s32 index;
    struct BattleObj *entry;
    if (gWorld->statusObj == 0)
        return -1;
    index = *(s16 *)((u8 *)gWorld->statusObj + 0x10);
    entry = gWorld->table2FC[index];
    if (entry == 0)
        return -1;
    if (((struct Cam *)gWorld->active)->target != 0)
    {
        if (gWorld->callback24 != (void *)state_hero_menu_plain)
            return -1;
        return ((struct Cam *)gWorld->active)->target->ptr28[0xF4] + 0x11;
    }
    if (entry->kind == 5)
        return 0x10;
    if ((gWorld->cursor344 & 0x80) == 0)
        return gWorld->flags2BF.byte >> 6;
    return -1;
}

/* Adds the signed amount to the count of reward id: id >> 7 picks the table in gParty (1: 0xBA,
   2: 0xF2, 3: 0xAA, 6: 0x12A; 4 goes to change_item_count, 5 does nothing) and id & 0x7F the slot,
   where 0xFF counts as 0. A count that would drop below 0 is cleared and 0 returned.
   Case 4 returns through the "done" label: that return is the only one that copies a variable
   into r0, so the negative branch's "return 0" stays apart from case 5's. */
u32 apply_slot_reward(u16 id, u16 amount)
{
    u8 *addr;
    u16 count;
    s32 delta;
    u32 result;

    switch (id >> 7)
    {
    case 1:
        addr = gParty + 0xBA + (id & 0x7F);
        break;
    case 2:
        addr = gParty + 0xF2 + (id & 0x7F);
        break;
    case 3:
        addr = gParty + 0xAA + (id & 0x7F);
        break;
    case 6:
        addr = gParty + 0x12A + (id & 0x7F);
        break;
    case 4:
        result = ((u32 (*)(u8, s16))change_item_count)(id, amount);
        goto done;
    case 5:
        return 0;
    }
    count = (*addr == 0xFF) ? 0 : *addr;
    delta = (s16)amount;
    if (delta > 0)
    {
        count += delta;
        give_reward((u8)(id >> 7), (u8)id & 0x7F, (u8)amount);
        return *addr == (s16)count;
    }
    {
        s32 diff = ((s16)count + delta) << 16;
        count = diff >> 16;
        if (diff < 0)
        {
            *addr = 0;
            result = 0;
        done:
            return result;
        }
        *addr = count;
        return 1;
    }
}

/* A bro's stat at 0x108: his base value (gParty + 0x28, 60 bytes per bro, indexed by ~bro[0xEC])
   plus the bonus from the four gear slots (0xFF: empty), weighted 0x33, 0x33, 0x4C, 0x66, / 0x100;
   at most 999. */
static inline void bro_recalc(u8 *bro)
{
    if (bro != 0 && bro[0x12C] == 0x19)
    {
        s32 first = (gParty[0x8A] != 0xFF) ? gParty[0x8A] * 0x33 : 0;
        s32 sum = first;
        struct PartyMember *member;
        u32 stat;

        if (gParty[0x8B] != 0xFF)
            sum += (u16)(gParty[0x8B] * 0x33);
        if (gParty[0x8C] != 0xFF)
            sum += (u16)(gParty[0x8C] * 0x4C);
        member = (struct PartyMember *)gParty + ~*(s16 *)(bro + 0xEC);
        stat = member->stat28 + ((gParty[0x8D] != 0xFF) ? sum + gParty[0x8D] * 0x66 : sum) / 0x100;
        *(u16 *)(bro + 0x108) = stat;
        if ((s16)stat > 999)
            *(u16 *)(bro + 0x108) = 999;
    }
}

static inline void bro_recalc_both(void)
{
    bro_recalc((u8 *)gWorld->fig[0]);
    bro_recalc((u8 *)gWorld->fig[1]);
}

u32 change_item_count(u8 index, s16 amount)
{
  u8 *entry = gWorld->table32C;
  u8 *counters = gParty + 0x8A;
  s16 left = gWorld->count2;
  u8 *counter;
  u8 *table;
  for (; left != 0; left--, entry++)
  {
    if ((*entry) == index)
    {
      break;
    }
  }

  if (((s16) amount) > 0)
  {
    counter = counters + index;
    if (left == 0)
    {
      left = gWorld->count2;
      entry = gWorld->table32C + left;
      for (; left != 0; left--, entry--)
      {
        if ((*entry) < index)
        {
          break;
        }
        entry[1] = *entry;
      }

      if (left != 0)
      {
        entry[1] = index;
      }
      else
      {
        *entry = index;
      }
      *counter = 0;
      gWorld->count2++;
    }
    if (((*counter) + ((s16) amount)) > 99)
    {
      amount = 99 - *counter;
    }
    give_reward(4, index, (u8) amount);
    table = gItemTable;
    if ((table + (index << 4))[2] == 0)
    {
      bro_recalc_both();
    }
    return 1;
  }
  if (left != 0)
  {
    if ((counters[index] + ((s16) amount)) > 0)
    {
      counters[index] += amount;
    }
    else
    {
      do
      {
        *entry = entry[1];
        left--;
        entry++;
      }
      while (left != 0);
      counters[index] = 0;
      gWorld->count2--;
    }
    table = gItemTable;
    if ((table + (index << 4))[2] == 0)
    {
      bro_recalc_both();
    }
    return 1;
  }
  return 0;
}

/* Script command (cmd_obj_flags kind 0) for a battle object: adds its record's two u16 values (h24,
   h26; presumably the rewards it gives) to gWorld's totals pos16/pos18, then counts it in the work
   buffer's list of up to 4 object keys: an existing key's count goes up (to at most 0xFF), a new
   key is added with count 1 while there is room. `world` is gWorld and isn't used. */
void record_slot_hit(struct ActorPart *slot, struct World *world)
{
    s32 i;

    if (slot->info == NULL)
        return;
    gWorld->expGain += ((struct HitRec *)slot->info)->h24;
    gWorld->unk18 += ((struct HitRec *)slot->info)->h26;
    for (i = 0; i < gWorld->count3A6; i++)
    {
        if (slot->slot == ((struct WorkHits *)gWorkBuf)->hitKeys[i])
        {
            if (((struct WorkHits *)gWorkBuf)->hitCounts[i] < 0xFF)
                ((struct WorkHits *)gWorkBuf)->hitCounts[i]++;
            return;
        }
    }
    /* not listed yet: i is the first free entry */
    if (gWorld->count3A6 < 4)
    {
        ((struct WorkHits *)gWorkBuf)->hitKeys[i] = slot->slot;
        ((struct WorkHits *)gWorkBuf)->hitCounts[i] = 1;
        gWorld->count3A6++;
    }
}

/* Sets the given flag bits on the current owner's state (both flag words). Bits that are
   pending in the world are taken off the pending list and flag2F8 is raised. */
void set_cur_flags_pending(u32 bits)
{
    struct OwnerState *state = gWorld->cur->unk2C;
    state->flags1788 |= bits;
    state->flags1798 |= bits;
    if ((gWorld->pending2F4 & bits) != 0)
    {
        gWorld->pending2F4 ^= bits;
        gWorld->flag2F8 = 1;
    }
}

/* Clears the given flag bits in the current owner's state flags (offset 0x1788). */
void clear_cur_flags(u32 bits)
{
    gWorld->cur->unk2C->flags1788 &= ~bits;
}

/* Sets the given flag bits in the current owner's first flag word (flags1788). Unlike set_cur_flags_both, the
   second word (flags1798) and the pending list are left alone. */
void set_cur_flags(u32 bits)
{
    gWorld->cur->unk2C->flags1788 |= bits;
}

/* Sets the given flag bits in both flag words of the current owner's state. */
void set_cur_flags_both(u32 bits)
{
    struct OwnerState *state = gWorld->cur->unk2C;
    state->flags1788 |= bits;
    state->flags1798 |= bits;
}

/* Sets bit 0 (the flag at gWorld->flags2BF) to `active`. Turning it on refreshes the slot markers;
   turning it off releases the slot objects. */
void set_world_flag0(u8 active)
{
    if (active != 0)
        update_slot_markers();
    else
        release_slot_objects();
    ((struct Bit0Bits *)&gWorld->flags2BF.byte)->bit0 = active & 1;
}

/* Starts the motion of slot object `index`: slots 0-7 live in the world's slot table, higher indices in the work buffer
   (0xD0 bytes each, from 0x300). When refresh_ring is set and the object has a ring block, its three vectors are copied
   into the ring at 0xD8, 0xDC and 0xE0 and the object waits for idle. */
void slot_start_motion(s16 index, u8 refresh_ring)
{
    struct Actor *obj;
    s32 i = index;
    if (i <= 7)
    {
        struct World *world = gWorld;
        u32 offset = i * sizeof(u8 *);
        u32 slots = (u32)world->slots;
        slots += offset;
        obj = (struct Actor *)(*(u8 **)slots + 8);
    }
    else
    {
        u32 offset;
        u8 **work = &gWorkBuf;
        offset = 0xD0 * i;
        offset += (u32)*work;
        obj = (struct Actor *)(offset + 0x300);
    }
    start_motion((struct MotionObj *)obj);
    task_spawn_wait_idle(obj);
    if (obj->part != 0 && refresh_ring != 0)
    {
        struct ActorPart *part = obj->part;
        part->targetX = obj->targetX;
        part->targetY = obj->targetY;
        part->targetH = obj->targetZ;
    }
}

/* Sets the timer of slot index's object (timer7A) and clears unk7C. Slots 0-7 are gWorld->slots' objects,
   higher ones objects of gWorkBuf, like refresh_slot_view. */
void slot_set_timer(s16 index, u32 timer)
{
    struct Actor *obj;
    s32 slot = index;
    if (slot <= WORLD_SLOT_COUNT - 1)
    {
        struct World *world = gWorld;
        u32 offset = slot * sizeof(struct ActorPart *);
        u32 slots = (u32)world->slots;
        slots += offset;
        obj = (struct Actor *)(*(u8 **)slots + 8);
    }
    else
    {
        u32 offset;
        u8 **work = &gWorkBuf;
        offset = WORK_SLOT_OBJ_SIZE * slot;
        offset += (u32)*work;
        obj = (struct Actor *)(offset + WORK_SLOT_OBJS);
    }
    obj->motionStart = timer;
    obj->motionSpeed = 0;
}

struct Bit5Of79
{
    u8 lo5 : 5;
    u8 b5 : 1;
    u8 hi2 : 2;
};

/* Sets the position of slot object idx: slots 0-7 are found through the world's slot table, the rest in the work buffer. x, y and z are stored in 8.8 fixed point, flag goes to bit 5 of flag79. */
void slot_set_vec(idx, x, y, z, flag)
    s16 idx;
    s32 x;
    s32 y;
    s32 z;
    u8 flag;
{
    struct Actor *obj;
    s32 i = idx;
    if (i <= 7)
    {
        struct World *world = gWorld;
        u32 offset = i * sizeof(u8 *);
        u32 slots = (u32)world->slots;
        slots += offset;
        obj = (struct Actor *)(*(u8 **)slots + 8);
    }
    else
    {
        u32 offset;
        u8 **work = &gWorkBuf;
        offset = 0xD0 * i;
        offset += (u32)*work;
        obj = (struct Actor *)(offset + 0x300);
    }
    obj->targetX = x << 8;
    obj->targetY = y << 8;
    obj->targetZ = z << 8;
    ((struct Bit5Of79 *)&obj->flags)->b5 = flag;
}

/* Adds the object's slot (unkF4) with its entry (unkE8) to the current owner's task list,
   then sets bit 2 (0x4) of gWorld->flags2BF. */
void obj_task_attach(struct TaskObj *obj)
{
    s32 flags;

    task_slot_write((u8 *)gWorld->cur, obj->unkF4, obj->unkE8);
    flags = gWorld->flags2BF.byte;
    flags |= 4;
    gWorld->flags2BF.byte = flags;
}

/* Attaches the object's part slot (index unkF4) to the current task: clears the slot's 0xA0 field, restarts it through cmd_reset_obj_part with params {1, unkE8}, then sets bit 2 (0x4) of gWorld->flags2BF. */
void obj_task_attach_idx(struct TaskObj *obj)
{
    struct PartRec
    {
        u8 filler0[0xA0];
        u16 unkA0;
        u8 fillerA2[0x100 - 0xA2];
    };
    struct World *world = gWorld;
    u8 partIdx = obj->unkF4;
    struct Owner *task = world->cur;
    u32 arg2 = obj->unkE8;
    u32 args[2];
    s32 flags;
    args[0] = 1;
    args[1] = arg2;
    ((struct PartRec *)task->unk2C)[partIdx + 1].unkA0 = 0;
    cmd_reset_obj_part((struct OwnerObj *)task, (u8 *)task->unk2C, args, partIdx);
    flags = gWorld->flags2BF.byte;
    flags |= 4;
    gWorld->flags2BF.byte = flags;
}
/* Returns the index (0-5) of the slot in lock state 2 whose span (unkF8 - unkF6) is widest and
   above threshold, or 0xFFFFFFFF when no slot is. */
u32 slot_widest_span(void *unused0, s32 threshold)
{
    s32 widest = threshold;
    u32 widestIdx = 0xFFFFFFFF;
    s16 i;
    for (i = 0; i <= 5; i++)
    {
        struct ActorPart *slot = gWorld->slots[i];
        if (slot != 0 && (slot->body.mode & 6) == 4)
        {
            s32 span = slot->maxHp - slot->hp;
            if (span > widest)
            {
                widest = span;
                widestIdx = i;
            }
        }
    }
    return widestIdx;
}

/* Returns the index (0..5) of the slot with the smallest key (unkF6) below threshold, among the slots
 * whose flags7E bits 1-2 are 4. Returns 0xFFFFFFFF when none qualifies. */
u32 slot_find_min_key(void *unused0, s32 threshold)
{
    s32 bestKey = threshold;
    u32 bestIdx = 0xFFFFFFFF;
    s16 i;
    for (i = 0; i <= 5; i++)
    {
        struct ActorPart *slot = gWorld->slots[i];
        if (slot != 0 && (slot->body.mode & 6) == 4)
        {
            s32 key = slot->hp;
            if (key < bestKey)
            {
                bestKey = key;
                bestIdx = i;
            }
        }
    }
    return bestIdx;
}

/* Returns the index (0-5) of the slot with the largest key (unkF6) above threshold, among the slots
   whose lock bits (flags7E bits 1-2) are 2, or 0xFFFFFFFF if none qualifies. */
u32 slot_find_max_key(void *unused0, s32 threshold)
{
    s32 bestKey = threshold;
    u32 bestIndex = 0xFFFFFFFF;
    s16 i;
    for (i = 0; i <= 5; i++)
    {
        struct ActorPart *slot = gWorld->slots[i];
        if (slot != 0 && (slot->body.mode & 6) == 4)
        {
            s32 key = slot->hp;
            if (key > bestKey)
            {
                bestKey = key;
                bestIndex = i;
            }
        }
    }
    return bestIndex;
}

/* Reads slot idx's draw position in whole pixels (drawX/Y/Z in 8.8 fixed point, divided by 0x100) into outX,
 * outY and outZ. Slots 0-7 are gWorld's slot objects, higher ones objects of gWorkBuf. */
void slot_read_pos(void *unused0, s16 idx, s16 *outX, s16 *outY, s16 *outZ)
{
    s32 index = idx;
    struct Actor *obj;
    if (index <= WORLD_SLOT_COUNT - 1)
    {
        struct World *world = gWorld;
        u32 offset = index * sizeof(struct ActorPart *);
        u32 slots = (u32)world->slots;
        slots += offset;
        obj = (struct Actor *)(*(u8 **)slots + 8);
    }
    else
    {
        u32 offset;
        u8 **work = &gWorkBuf;
        offset = WORK_SLOT_OBJ_SIZE * index;
        offset += (u32)*work;
        obj = (struct Actor *)(offset + WORK_SLOT_OBJS);
    }
    *outX = obj->posX / 0x100;
    *outY = obj->posY / 0x100;
    *outZ = obj->posZ / 0x100;
}

/* Moves slot idx's draw position: x, y, z are pixel offsets (8.8 fixed point) added to the slot's base
 * position. Slots 0-7 come from world->slots, the others from gWorkBuf. The result is also written to
 * the slot's ring position block at +0xD8. */
void slot_set_pos_rel(void *unused0, s16 idx, s32 x, s32 y, s32 z)
{
    s32 slot = idx;
    struct Actor *obj;
    u32 addr;
    u32 addr2;
    s32 px;
    s32 py;
    s32 pz;
    if (slot <= 7)
    {
        struct World *world = gWorld;
        u32 offset = slot * sizeof(struct ActorPart *);
        u32 slots = (u32)world->slots;
        slots += offset;
        obj = (struct Actor *)(*(u8 **)slots + 8);
    }
    else
    {
        u32 offset;
        u8 **work = &gWorkBuf;
        offset = 0xD0 * slot;
        offset += (u32)*work;
        obj = (struct Actor *)(offset + 0x300);
    }
    addr = (u32)obj->part + 0xD8;
    px = x << 8;
    px += obj->baseX;
    obj->posX = px;
    *(s32 *)addr = px;
    addr2 = addr + 4;
    py = y << 8;
    py += obj->baseY;
    obj->posY = py;
    *(s32 *)addr2 = py;
    addr = addr2 + 4;
    pz = z << 8;
    pz += obj->baseZ;
    obj->posZ = pz;
    *(s32 *)addr = pz;
}

/* Sets a slot's draw position to the absolute point (x, y, z), in whole pixels: each coordinate is stored
 * in 24.8 fixed point in drawX/drawY/drawZ and mirrored into the slot's ring block. Slots 0-7 live in
 * world->slots; the others are in the work buffer after WORK_SLOT_OBJS. */
void slot_set_pos_abs(void *unused0, s16 idx, s32 x, s32 y, s32 z)
{
    s32 slot = idx;
    struct Actor *obj;
    u32 ring_addr;
    u32 ring_addr2;
    if (slot <= 7)
    {
        struct World *world = gWorld;
        u32 offset = slot * sizeof(struct ActorPart *);
        u32 slots = (u32)world->slots;
        slots += offset;
        obj = (struct Actor *)(*(u8 **)slots + 8);
    }
    else
    {
        u32 offset;
        u8 **work = &gWorkBuf;
        offset = 0xD0 * slot;
        offset += (u32)*work;
        obj = (struct Actor *)(offset + WORK_SLOT_OBJS);
    }
    ring_addr = (u32)obj->part + 0xD8;
    obj->posX = x << 8;
    *(u32 *)ring_addr = x << 8;
    ring_addr2 = ring_addr + 4;
    obj->posY = y << 8;
    *(u32 *)ring_addr2 = y << 8;
    ring_addr = ring_addr2 + 4;
    obj->posZ = z << 8;
    *(u32 *)ring_addr = z << 8;
}

/* Sets the 6-bit field (bit6 = flag) in the byte at 0x110 of slot `idx` (its world slot entry, when
 * idx <= 7), and the same field in the sprite object that goes with it, when there is one. */
void slot_set_flag6(unused0, idx, flag) void *unused0; s16 idx; u8 flag;
{
    struct SlotBits110
    {
        u8 filler0[0x110];
        s8 lo6 : 6;
        s8 bit6 : 1;
        s8 bit7 : 1;
    };
    s32 i = idx;
    struct Actor *obj;
    struct SprBits11 *sprite;
    if (i <= 7)
    {
        struct World *world = gWorld;
        u32 offset = i * sizeof(struct ActorPart *);
        u32 slots = (u32)world->slots;
        slots += offset;
        obj = (struct Actor *)(*(u8 **)slots + 8);
    }
    else
    {
        u32 offset;
        u8 **work = &gWorkBuf;
        offset = 0xD0 * i;
        offset += (u32)*work;
        obj = (struct Actor *)(offset + 0x300);
    }
    sprite = (struct SprBits11 *)obj->sprite;
    if (idx <= 7)
        ((struct SlotBits110 *)gWorld->slots[idx])->bit6 = flag;
    if (sprite != NULL)
    {
        s32 value = (s8)flag;
        sprite->bit6 = value;
    }
}
/* Sets the bias byte (biasC5) of slot idx's object. Slots 0-7 are gWorld->slots' objects, higher
 * ones objects of gWorkBuf, as in slot_set_timer. */
void slot_set_bias(unused0, idx, bias) void *unused0; s16 idx; u8 bias;
{
    s32 slot = idx;
    struct Actor *obj;
    if (slot <= WORLD_SLOT_COUNT - 1)
    {
        struct World *world = gWorld;
        u32 offset = slot * sizeof(struct ActorPart *);
        u32 slots = (u32)world->slots;
        slots += offset;
        obj = (struct Actor *)(*(u8 **)slots + 8);
    }
    else
    {
        u32 offset;
        u8 **work = &gWorkBuf;
        offset = WORK_SLOT_OBJ_SIZE * slot;
        offset += (u32)*work;
        obj = (struct Actor *)(offset + WORK_SLOT_OBJS);
    }
    obj->ofsZ = bias;
}

/* Writes slot idx's object position, in pixels (posX/Y/Z / 0x100), to outX/outY/outZ, shifted by the
 * camera's offset: slots 0-7 are read from the world's slot table, the others from the work buffer.
 * A NULL output goes to a scratch value. */
void slot_pos_offset(void *unused0, s16 idx, s32 *outX, s32 *outY, s32 *outZ)
{
    s32 tmp[3];
    s32 i = idx;
    struct Actor *slot;
    if (i <= 7)
    {
        struct World *world = gWorld;
        u32 offset = i * sizeof(struct ActorPart *);
        u32 slots = (u32)world->slots;
        slots += offset;
        slot = (struct Actor *)(*(u8 **)slots + 8);
    }
    else
    {
        u32 offset;
        u8 **work = &gWorkBuf;
        offset = 0xD0 * i;
        offset += (u32)*work;
        slot = (struct Actor *)(offset + 0x300);
    }
    if (outX == NULL)
        outX = &tmp[0];
    if (outY == NULL)
        outY = &tmp[1];
    if (outZ == NULL)
        outZ = &tmp[2];
    *outX = slot->baseX / 0x100;
    *outY = slot->baseY / 0x100;
    *outZ = slot->baseZ / 0x100;
    offset_three_words(gWorld->focus24C, outX, outY, outZ, 0);
}

/* Looks through the slot's ring of 4 entries for an active one (flagF set) whose key matches *keyPtr,
 * where key 0x3F matches any entry. On a hit the node's unk0 takes its unk14 and it returns 0; else 1. */
u32 ring_find_entry(struct Actor *slot, struct CopyNode *node, u32 *keyPtr)
{
    s16 count = 0;
    struct RingEntry *entry = ((struct RingBlock *)slot->part)->entries;
    do
    {
        if (entry->flagF != 0)
        {
            if (entry->keyC == *keyPtr || *keyPtr == 0x3F)
            {
                node->unk0 = node->unk14;
                return 0;
            }
        }
        count++;
        entry++;
    } while (count <= 3);
    return 1;
}

/* Finds the ring entry in use with key *key among the four, detaches the object it holds and
   frees the entry. Always returns 1. */
u32 ring_release_key(struct Actor *obj, void *unused1, u32 *key)
{
    s16 count = 0;
    struct RingEntry *entry = ((struct RingBlock *)obj->part)->entries;
    do
    {
        if (entry->flagF != 0 && entry->keyC == *key)
        {
            u32 off = (u8)count;
            struct RingEntry *hit = ((struct RingBlock *)obj->part)->entries + off;
            obj_detach_active((void *)hit->unk0);
            hit->flagF = 0;
            return 1;
        }
        count++;
        entry++;
    } while (count <= 3);
    return 1;
}

/* Script command 0x30 (mode switch): cmd[0] 0 or 1 finishes the display in that mode, 2 pauses it.
 * Other values do nothing. Always returns 1. */
u32 cmd_mode_switch(void *unused0, void *unused1, u32 *cmd)
{
    switch ((s32)cmd[0])
    {
        case 0:
            display_finish(0, -1);
            break;
        case 1:
            display_finish(1, -1);
            break;
        case 2:
            display_pause();
            break;
    }
    return 1;
}

/* Script command 0x2F: wait until the menu objects, the entry menu, flag 0x20 and word2F0 are all idle.
 * While anything is still busy, jump back to the saved position (node->unk14) and stop (return 0);
 * otherwise carry on with the next command (return 1). */
u32 world_state_copy(void *unused0, struct CopyNode *node)
{
    if (sub_obj_running(gWorld->menu248) != 0 || world_entry_ready() != 0
        || (gWorld->flags2BF.byte & 0x20) != 0 || gWorld->word2F0 != 0)
    {
        node->unk0 = node->unk14;
        return 0;
    }
    return 1;
}

/* Script command: draws the sprite block described by cmd. Bit 0 of mode picks the block kind (4 or 0),
 * and mode values above 1 set the 0x7FFF limit. Always continues with the next command (returns 1). */
u32 cmd_sub_start_ext(void *unused0, void *unused1, struct SubStartCmd *cmd)
{
    s32 modeBit = cmd->mode & 1;
    u32 kind = ((-modeBit | modeBit) >> 31) & 4;
    u32 limit = 0;
    if ((s32)cmd->mode > 1)
        limit = 0x7FFF;
    draw_sprite_block(kind, limit, cmd->arg, cmd->unk8, cmd->unkC);
    return 1;
}

/* Script command: draws the small sprite at cmd->arg. Bit 0 of mode picks the sprite kind (4 or 0),
 * and mode values above 1 set the 0x7FFF limit. Always continues with the next command (returns 1). */
u32 cmd_sub_start(void *unused0, void *unused1, struct SubStartCmd *cmd)
{
    s32 modeBit = cmd->mode & 1;
    u32 kind = ((-modeBit | modeBit) >> 31) & 4;
    u32 limit = 0;
    if ((s32)cmd->mode > 1)
        limit = 0x7FFF;
    draw_sprite_small(kind, limit, cmd->arg);
    return 1;
}

u32 owner_state_copy(struct Owner *owner, struct CopyNode *node)
{
    /* Copy step: while the owner's state is busy (low 7 bits of state179D set), the node takes its saved
     * value (unk14) and the copy waits (returns 0); otherwise returns 1 to go on. */
    if ((owner->unk2C->state179D & 0x7F) != 0)
    {
        node->unk0 = node->unk14;
        return 0;
    }
    return 1;
}

struct StateBits
{
    u8 lo2 : 2;
    u8 hi6 : 6;
};

/* Marks the owner's state as busy: sets the low 2 bits of state179D to 1, which owner_state_copy waits on. Returns 1. */
u32 owner_state_set(struct Owner *owner)
{
    ((struct StateBits *)&owner->unk2C->state179D)->lo2 = 1;
    return 1;
}
/* Script command: spawns effect args[1] at the position of slot args[0] plus the offsets args[2..4] (in pixels).
 * Slots 0-7 keep their object at slot + 8; higher indices use the SlotObj records in gWorkBuf (0xD0 bytes each,
 * starting at +0x300). Returns 1. */
u32 cmd_slot_place(void *unused0, void *unused1, s32 *args)
{
    s32 index = args[0];
    struct Actor *obj;
    u32 effectId;
    s32 x;
    s32 y;
    s32 z;
    if (index <= 7)
    {
        struct World *world = gWorld;
        u32 offset = index * sizeof(struct ActorPart *);
        u32 slotPtr = (u32)world->slots;
        slotPtr += offset;
        obj = (struct Actor *)(*(u8 **)slotPtr + 8);
    }
    else
    {
        u32 offset;
        u8 **work = &gWorkBuf;
        offset = 0xD0 * index;
        offset += (u32)*work;
        obj = (struct Actor *)(offset + 0x300);
    }
    effectId = args[1];
    x = obj->baseX / 0x100 + args[2];
    y = obj->baseY / 0x100 + args[3];
    z = obj->baseZ / 0x100 + args[4];
    effect_spawn_at(effectId, x, y, z, obj);
    return 1;
}
/* Script command: records a hit on slot args[0], places that slot's part at its spot in gRomMotionTable
 * for the current layout, runs the slot's script and refreshes its sprite. Returns 1. */
u32 cmd_slot_start_table(void *owner, void *rec, s32 *args)
{
    struct ActorPart *slot = gWorld->slots[args[0]];
    u8 *slotInfo;
    u8 *motion;
    u32 layout;

    ((void (*)(struct ActorPart *))record_slot_hit)(slot);
    slotInfo = gWorld->unk1C;
    layout = slotInfo[1];
    motion = (u8 *)gRomMotionTable + (((layout << 1) + layout) << 3) + (args[0] << 2);
    place_part_in_slot(args[0], *(u16 *)((args[0] << 2) + slotInfo + 8),
        ((s32)(*(u16 *)motion << 22)) >> 22,
        ((s32)(*(u32 *)motion << 12)) >> 22,
        ((s32)(*(u16 *)(motion + 2) << 18)) >> 22,
        (*(u32 *)motion << 1) >> 31,
        0);
    run_slot_script(args[0]);
    sprite_entry_update((void *)(u32)slot->body.sprite);
    return 1;
}

/* Script command that does nothing and reports success (1) at once. */
u32 cmd_noop(void)
{
    return 1;
}

/* Copy step: while the world is busy (is_state_busy), the node takes its saved value (unk14) and
 * the copy waits (returns 0); once the world is free it returns 1 to go on. */
u32 busy_state_copy(void *unused0, struct CopyNode *node)
{
    if (is_state_busy())
    {
        node->unk0 = node->unk14;
        return 0;
    }
    return 1;
}

/* Command 0x84 (see the command switch in code_080F2448.c): block holds {id, flag, value}. When flag is
 * 0, stores value in gWorld->unk350 at index id - 6. Returns 1. */
u32 cmd_world_set_byte350(void *unused0, void *unused1, u32 *block)
{
    u16 idx = *block++ - 6;
    if (*block++ == 0)
        gWorld->slot350[idx] = *block;
    return 1;
}

/* Command 0x83 (see the command switch in code_080F2448.c): block holds {flag, value}. When flag is
 * 0, stores value in gWorld->effect->unk8 and clears unkA. Returns 1. */
u32 cmd_effect_set(void *unused0, void *unused1, u32 *block)
{
    u32 flag = *block++;
    if (flag == 0)
    {
        gWorld->oldEffect->unk8 = *block;
        gWorld->oldEffect->unkA = flag;
    }
    return 1;
}

/* Script command on an object's flags. Sub-command 0 records a hit on the slot named by the next word
 * (gWorld's slot table at +0x58). Sub-command 1 sets the object's low 3 bits of bitsFE from the next
 * byte, and sets bit 0x1000 of flagsA0. Returns 0 when the command was handled here, 1 otherwise. */
u32 cmd_obj_flags(void *unused0, struct ObjFlags *obj, u32 *args)
{
    u32 subcmd = *args++;
    switch (subcmd)
    {
        case 0:
        {
            u32 slotIndex = *args;
            u32 worldAddr = (u32)gWorld;
            record_slot_hit(*(struct ActorPart **)((slotIndex << 2) + worldAddr + 0x58), (struct World *)worldAddr);
            break;
        }
        case 1:
        {
            u8 *flags = &obj->bitsFE;
            register u8 mask asm("r0") = 7;
            u32 value = mask & *(u8 *)args;
            u32 oldFlags = *flags;
            s32 cleared = ~7;

            cleared &= oldFlags;
            cleared |= value;
            *flags = cleared;
            obj->flagsA0 |= 0x1000;
            return 0;
        }
    }
    return 1;
}

/* Command: when the first argument is 0, sets the 2-bit field of gWorld->bits318 chosen by the second
 * argument (field 7 is bits 0-1, each step up is two bits) to the third argument - 1, and copies that
 * value into the top two bits of gWorld->flags2BF (the frame index read by world_frame_index_b).
 * Always returns 1. */
u32 cmd_world_bits318(void *unused0, void *unused1, u32 *args)
{
    if (*args++ == 0)
    {
        u32 shift = (*args++ - 7) << 1;
        u32 v;
        u8 *flags;
        gWorld->levels318 = (gWorld->levels318 & ~(3 << shift)) | ((*args - 1) << shift);
        v = *args - 1;
        flags = &gWorld->flags2BF.byte;
        v <<= 6;
        *flags = (*flags & 0x3F) | v;
    }
    return 1;
}

/* Script command: applies offset row args[1] (gOffsetRows) to the object in slot args[0]. Always returns 1. */
u32 cmd_slot_offset_row(void *unused0, void *unused1, u32 *args)
{
    apply_offset_row((struct PartObj *)(u32)gWorld->slots[args[0]]->body.sprite, args[1]);
    return 1;
}

/* Script command: copies the position (unkD8, unkDC, unkE0) of slot args[1] into slot args[0].
   Returns the byte after the two slot indices. */
u8 cmd_slot_copy_pos(void *unused0, void *unused1, u32 *args)
{
    struct ActorPart *dst = gWorld->slots[*args++];
    struct ActorPart *src = gWorld->slots[*args++];
    dst->targetX = (u32)src->targetX;
    dst->targetY = (u32)src->targetY;
    dst->targetH = (u32)src->targetH;
    return *(u8 *)args;
}

/* Script command: sets (mode 0) or adds to (mode 1) a slot's position, unkD8/unkDC/unkE0, in 8.8 fixed
   point. The block holds mode, slot index, then x, y and h in whole units; mode 1 adds y and h in the
   order its original code uses. Returns 1. */
u32 cmd_slot_ring_pos(void *unused0, void *unused1, u32 *block)
{
    struct ActorPart *slot = gWorld->slots[block[1]];
    u32 mode = *block++;
    switch (mode)
    {
        case 0:
            slot->targetX = block[1] << 8;
            slot->targetY = block[2] << 8;
            slot->targetH = block[3] << 8;
            break;
        case 1:
            slot->targetX += block[1] << 8;
            slot->targetY += block[3] << 8;
            slot->targetH += block[2] << 8;
            break;
    }
    return 1;
}

/* Script command for the fixed object slots (numbers 8-15, OBJ_FIXED_FIRST on): when the slot number is
 * above 7, releases that slot's object if both bits 1 and 2 of its state byte are set. */
u32 buf_obj_call_if_state(void *unused0, void *unused1, s32 *p)
{
    s32 slot = *p;
    if (slot > 7)
    {
        u8 *pool = gWorkBuf + (slot * 0xD0 + 0x980);
        struct Actor *obj = (struct Actor *)(pool - 0x680);
        if ((obj->mode & 6) == 6)
            obj_release((struct PoolObj *)obj);
    }
    return 1;
}

/* Script command: initialises pool slot args[0] with height args[1]. Returns 1 (done). */
u32 cmd_call_ca04(void *unused0, void *unused1, u32 *args)
{
    pool_slot_init(args[0], args[1]);
    return 1;
}

extern struct Sys gSys;

struct WorldSlotTable
{
    u8 filler0[0x58];
    u8 *slots[8];
};
void slot_read_pos(void *unused0, s16 idx, s16 *outX, s16 *outY, s16 *outZ);
void slot_set_pos_abs(void *unused0, s16 idx, s32 x, s32 y, s32 z);
void refresh_slot_view(void *unused0, s16 idx);
void slot_reload_record(void *unused0, s32 idx, s32 record);
void slot_set_flag6(void *unused0, s32 idx, s32 flag);
void start_timer_display(void);
void voice_message_step(struct Obj *obj);
u32 slot_find_max_key(void *unused0, s32 threshold);
u32 slot_find_min_key(void *unused0, s32 threshold);
u32 slot_widest_span(void *unused0, s32 threshold);
s32 slot_get_field(void *unused0, s16 slotIdx, s32 field);

u32 change_item_count(u8 index, s16 amount);
void set_mark_callbacks(void);
void spawn_slot_markers(void);
void set_world_flag0(u8 flag);
void update_slot_markers(void);
void release_slot_objects(void);
void release_timer_tiles(void);

struct Flags110
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

/* Script command 0x79: sets bit 5 of the byte at +0x110 of slot args[1] to 1 when args[0] is 0, else to 0. Returns 1 (done). */
u32 cmd_slot_flag_20(void *obj, u32 unused, u32 *args)
{
    u8 *slot = ((u8 *)gWorld->slots[args[1]]);
    u32 flag = 0;

    if (args[0] == 0)
    {
        flag = 1;
    }
    ((struct Flags110 *)(slot + 0x110))->bit5 = flag;
    return 1;
}

/* Script command: picks the slot entry by args[0], then sets its halfword at +0xD0 to args[1], its 7-bit field
 * at +0xD4 to args[2] with bit 7 set, and its halfword at +0xD2 to args[3]. Returns 1 (done). */
u32 cmd_slot_set_fields(struct OwnerObj *obj, u32 unused, u32 *p)
{
    u8 *entry = (u8 *)gWorld->slots[*(p++)];
    long value = *(p++);
    u32 halfword;
    u16 *dst;
    u32 flagsByte;
    u8 *flags;

    *((u16 *)(entry + 0xD0)) = value;
    flagsByte = (0, *p);
    halfword = flagsByte;
    ;
    flags = entry + 0xD4;
    ((struct Lo7Bits *)flags)->lo7 = (*(p++)) & 0x7F;
    halfword = (0, *p);
    *(dst = (u16 *)(entry + 0xD2)) = halfword;
    ((struct Lo7Bits *)flags)->bit7 = 1;
    return 1;
}

/* Script command: sets the slot that node's index byte (+0xFD) picks in the world's slot table. Writes
 * args[0] to the slot's halfword at +0xD0, args[1] (7 bits) to the flags at +0xD4 with bit 7 set, and
 * args[2] to the halfword at +0xD2. Returns 1 (done). */
u32 obj_slot_set_fields(struct OwnerObj *owner, u8 *node, u32 *args)
{
    u8 *entry = ((u8 *)gWorld->slots[((u32)node[0xFD] << 28) >> 28]);
    u32 value = *args++;
    u32 field;
    u32 value2;
    u8 *flags;

    *(u16 *)(entry + 0xD0) = value;
    field = *args;
    value2 = field;
    flags = entry + 0xD4;
    ((struct Lo7Bits *)flags)->lo7 = *args++ & 0x7F;
    value2 = *args;
    *(u16 *)(entry + 0xD2) = value2;
    ((struct Lo7Bits *)flags)->bit7 = 1;
    return 1;
}

/* Script command 0x74: when args[0] is negative, takes the current record (world +0x7C); otherwise
 * takes slot args[0] of the world's slot table. If that record's +0x54 word is set, its target at +8
 * goes to set_targets_from_record. Always returns 1. */
u32 cmd_call_cf0(void *obj, u32 unused, s32 *args)
{
    u8 *world = (u8 *)gWorld;
    u8 *cur = *(u8 **)(world + 0x7C);

    if (cur != 0)
    {
        s32 slot = args[0];
        u8 *rec;

        if (slot < 0)
        {
            rec = cur;
        }
        else
        {
            rec = ((struct WorldSlotTable *)world)->slots[slot];
        }
        if (*(u32 *)(rec + 0x54) != 0)
        {
            set_targets_from_record((struct Actor *)(rec + 8));
        }
    }
    return 1;
}

/* Object-chain command. Opcode 0 waits until an entry in the record's slot chain (the list that starts at
 * slot + 8 and links through each entry's first word) has its +0x4C word set, then sets bit 0x200 in the
 * record's flags at +0xA0. Opcode 1 waits until the slot's +0x54 word is set, then copies the record's saved
 * word at +0x14 over its first word. Returns 1 while it has to wait, 0 when done. */
u32 cmd_obj_chain(struct OwnerObj *owner, u8 *rec, u32 *args)
{
    switch (args[0])
    {
    case 0:
    {
        u8 *entry = ((u8 *)gWorld->slots[((u32)rec[0xFD] << 28) >> 28]) + 8;
        u16 *flags;
        register u16 oldFlags asm("r1");
        register u32 bit asm("r3");
        register u32 newFlags asm("r0");

        while (entry != 0)
        {
            if (*(u32 *)(entry + 0x4C) != 0)
                break;
            entry = *(u8 **)entry;
        }
        if (entry == 0)
            return 1;
        flags = (u16 *)(rec + 0xA0);
        oldFlags = *flags;
        bit = 0x200;
        newFlags = bit | oldFlags;
        *flags = newFlags;
        break;
    }
    case 1:
    {
        u8 *slot = ((u8 *)gWorld->slots[((u32)rec[0xFD] << 28) >> 28]);

        if (*(u32 *)(slot + 0x54) != 0)
        {
            *(u32 *)rec = *(u32 *)(rec + 0x14);
            break;
        }
        return 1;
    }
    }
    return 0;
}

/* Script command: stores args[0] in the u16 at gWorld + 0x2B4 and sets bit 3 of the byte at gWorld + 0x2C1. Always returns 1. */
u32 cmd_world_flag_2b4(void *obj, u32 unused, u32 *args)
{
    u8 *world = (u8 *)gWorld;
    u32 value = args[0];

    *(u16 *)(world + 0x2B4) = value;
    world[0x2C1] |= 8;
    return 1;
}

/* Script command: sets which of the 10 key bits are enabled from args[0]. A set bit in args[0] means
 * that key is disabled, so the stored enable mask is its inverse. */
u32 cmd_key_word(void *obj, u32 unused, u32 *args)
{
    struct Sys *sys = &gSys;
    u16 enable = ~*args & 0x3FF;

    sys->keyMask = enable;
    return 1;
}

/* Script command: swaps two of the world's 8 slots, args[0] and args[1] (slot pointers at gWorld + 0x58),
 * and stores each object's new slot index at its byte 0xF4. */
u32 cmd_swap_slots(void *obj, u32 unused, u32 *args)
{
    u8 *world = (u8 *)gWorld;
    u32 indexA = args[0];
    u32 off = indexA << 2;
    u8 **table = (u8 **)(world + 0x58);
    u8 **slotA = (u8 **)((u8 *)table + off);
    u8 *oldA = *slotA;
    u8 **slotB = table + args[1];
    u8 *oldB = *slotB;

    *slotA = oldB;
    *slotB = oldA;
    (*slotA)[0xF4] = indexA;
    ((u8 *)gWorld->slots[args[1]])[0xF4] = args[1];
    return 1;
}

struct WorkRec
{
    u8 filler0[0xD0];
};

/* World-mode script command: the first word is the sub-op and the word after it the value. Sub-op 0
   spawns the slot markers (or only sets their callbacks when the value is 0), 1 sets the world flag,
   2 stores (value == 0) in gWorld bit 3 and updates or releases the slot objects, 3 starts or
   releases the timer display, 4 stores the value in gWorld bit 4. Returns 1. */
u32 world_cmds_cmd_world_mode(void *obj, u32 unused, u32 *args)
{
    switch (*args++)
    {
    case 0:
        if (args[0] != 0)
        {
            spawn_slot_markers();
        }
        else
        {
            set_mark_callbacks();
        }
        break;
    case 1:
        set_world_flag0((u8)args[0]);
        break;
    case 2:
        gWorld->flags0B.bits.bit3 = (args[0] == 0);
        if (args[0] != 0)
        {
            update_slot_markers();
        }
        else
        {
            release_slot_objects();
        }
        break;
    case 3:
        if (args[0] != 0)
        {
            start_timer_display();
        }
        else
        {
            release_timer_tiles();
        }
        break;
    case 4:
        gWorld->flags2BF.bits.bit4 = args[0];
        break;
    }
    return 1;
}

struct EffectMode
{
    u8 filler0[5];
    u8 mode : 2;
};

/* Script command 0x6C: sets the effect's 2-bit mode from the command's first argument: mode 0 when
   bit 0 is set, otherwise mode 1 when bit 1 is set and mode 2 when it isn't. Then makes the world
   apply the hero stats again (state_apply_hero_stats). */
u32 cmd_effect_mode(void *obj, u32 unused, u32 *args)
{
    u8 *effect = (u8 *)gWorld->oldEffect;
    u32 op = *args;
    u32 mode;

    if ((((u8)op ^ 1) & 1) != 0)
    {
        u32 bit = op & 2;

        mode = 2;
        if (bit != 0)
        {
            mode = 1;
        }
    }
    else
    {
        mode = 0;
    }
    ((struct EffectMode *)effect)->mode = mode;
    *(void **)&gWorld->callback24 = state_apply_hero_stats;
    return 1;
}


/* Script command 0x34 (reward / item change): a record whose first field is 0 and whose kind
 * (bits 7 and up of the flag word) is 4 changes an item count. The item is the flag word's low
 * 7 bits, the amount is the record's word 4 (negated when word 3 is set), and the change goes
 * through change_item_count. Any other record is handed to cmd_update_and_store. */
u8 cmd_reward_or_update(struct OwnerObj *obj, u32 rec, u32 *cmd, u32 vars)
{
    if (cmd[1] == 0)
    {
        if ((s32)cmd[2] >> 7 == 4)
        {
            cmd[2] &= 0x7F;
            if (cmd[3] != 0)
            {
                cmd[4] = -cmd[4];
            }
            change_item_count(((u8 *)cmd)[8], *(s16 *)((u8 *)cmd + 0x10));
            return 1;
        }
    }
    return cmd_update_and_store((u8 *)obj + 0x1C, (struct ScriptObj *)rec, (s32 *)cmd, vars);
}

/* Script command: find a slot by the record's key (the largest key for mode 0,
   the smallest for mode 1, the widest span for mode 2) and store its result in
   the record's variable. */
u32 cmd_find_slot_set_var(struct OwnerObj *obj, u8 *var, s16 *rec, u8 *ctx)
{
    u32 value;

    switch (*(s32 *)(rec + 2))
    {
    case 0:
        value = slot_find_max_key(obj, *(s32 *)(rec + 4));
        break;
    case 1:
        value = slot_find_min_key(obj, *(s32 *)(rec + 4));
        break;
    case 2:
        value = slot_widest_span(obj, *(s32 *)(rec + 4));
        break;
    }
    set_var(ctx, var + 0x18, obj->state + 0x1794, var + 0xA8, rec[0], value);
    return 1;
}

/* Script command 0x64: sets the variable named by args[0] to one field of a slot (slot index in
   args[2], the field selector a 32-bit value at args + 4), then returns 1 to carry on. */
u32 cmd_slot_get_set_var(struct OwnerObj *obj, u8 *thread, s16 *args, u8 *frame)
{
    u32 value = slot_get_field(obj, args[2], *(s32 *)(args + 4));

    set_var(frame, thread + 0x18, obj->state + 0x1794, thread + 0xA8, args[0], value);
    return 1;
}

/* Runs one flag record command. The opcode at *p selects the action: 0 ORs the operand into the world's
   flag word unless world[0x2F8] is set; 1 ends the record (copies dst[5] to dst[0]) when the state's
   flag word lacks the operand's bit; 2 sets the text pointers, then runs the voice message or the timer
   display. Returns 0 when the record ends, 1 to carry on. */
u32 cmd_flag_op(struct OwnerObj *obj, u32 *dst, u32 *p)
{
    switch ((s32)*p++)
    {
    case 0:
    {
        u8 *world = (u8 *)gWorld;

        if (world[0x2F8] == 0)
        {
            *(u32 *)(world + 0x2F4) |= p[0];
        }
        break;
    }
    case 1:
        if ((*(u32 *)(obj->state + 0x1788) & p[0]) == 0)
        {
            dst[0] = dst[5];
            return 0;
        }
        break;
    case 2:
        set_text_ptrs(p[0]);
        if (gWorld->timerObj != NULL)
        {
            voice_message_step(gWorld->timerObj);
        }
        else
        {
            start_timer_display();
        }
        break;
    }
    return 1;
}

/* Script command: sets the world's flag at gWorld + 0x2F8 (flag2F8) to 1 when args[0] is 0, and to 0
 * when args[0] is 1. Other values leave it alone. Always returns 1. */
u32 cmd_world_flag_2f8(void *obj, u32 unused, u32 *args)
{
    u8 *dst;
    u8 val;

    switch (args[0])
    {
    case 0:
        dst = ((u8 *)gWorld) + 0x2F8;
        val = 1;
        break;
    case 1:
        dst = ((u8 *)gWorld) + 0x2F8;
        val = 0;
        break;
    default:
        return 1;
    }
    *dst = val;
    return 1;
}

// Script command: refreshes slot args[0] (its view, record and flag 6), then marks the slot's
// entry as changed (bit 4 of the byte at +0x12). Slots below 8 live in the world's slot table;
// higher numbers index the work buffer. Returns 1.
u32 cmd_slot_refresh(struct OwnerObj *obj, u32 unused, s16 *args)
{
    u8 *entry;
    s32 slot;

    refresh_slot_view(obj, args[0]);
    slot_reload_record(obj, args[0], args[2]);
    slot_set_flag6(obj, args[0], ((s8 *)args)[8]);
    slot = *(s32 *)args;
    if (slot < 8)
    {
        struct WorldSlotTable *world = (struct WorldSlotTable *)gWorld;
        u8 *offset = (u8 *)(slot * sizeof(u8 *));
        u32 slots;
        slots = (u32)world->slots;
        slots += (u32)offset;
        entry = *(u8 **)slots + 8;
    }
    else
    {
        u32 offset;
        u8 **work = (u8 **)&gWorkBuf;
        offset = sizeof(struct WorkRec) * slot;
        offset += (u32)*work;
        entry = (u8 *)offset + 0x300;
    }
    ((u8 *)*(u8 **)(entry + 8))[0x12] |= 0x10;
    return 1;
}

/*
 * Script command: moves slot `args[0]`'s position by the offsets args[1..3] and sets the owner's
 * slot for the current base (state byte 0x179C: 1-6 map to slots 0-5, 7 and up to 0-5 as well)
 * to that position. Returns 0.
 */
u32 cmd_slot_shift_pos(struct OwnerObj *obj, u32 unused, s32 *args)
{
    u8 slotBase = obj->state[0x179C];
    u8 slot;
    s16 curX, curY, curZ;

    if (slotBase < 7)
    {
        slot = slotBase - 1;
    }
    else
    {
        slot = slotBase - 7;
    }
    slot_read_pos(obj, (s16)args[0], &curX, &curY, &curZ);
    slot_set_pos_abs(obj, slot, args[1] + curX, args[2] + curY, args[3] + curZ);
    return 0;
}

/*
 * Script command: reads the position of slot args[0] and sets the owner's slot for the current base
 * (state byte 0x179C: 1-6 map to slots 0-5, 7 and up to 0-5 as well) to that position. Returns 0.
 */
u32 cmd_slot_resync_pos(struct OwnerObj *obj, u32 unused, s16 *args)
{
    u8 slotBase = obj->state[0x179C];
    u8 slot;
    s16 x, y, z;

    if (slotBase < 7)
    {
        slot = slotBase - 1;
    }
    else
    {
        slot = slotBase - 7;
    }
    slot_read_pos(obj, args[0], &x, &y, &z);
    slot_set_pos_abs(obj, slot, x, y, z);
    return 0;
}
