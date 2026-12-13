#include "global.h"

struct Effect
{
    u8 filler0[8];
    u16 unk8;
    u16 unkA;
};

struct OwnerState
{
    u8 filler0[0x1788];
    u32 flags1788;
    u8 filler178C[0x1798 - 0x178C];
    u32 flags1798;
    u8 filler179C[0x179D - 0x179C];
    u8 state179D;
};

struct Owner
{
    u8 filler0[0x2C];
    struct OwnerState *state;
};

struct SlotObj
{
    u8 filler0[8];
    u8 *obj8;
    u8 filler0C[0x10 - 0xC];
    s32 drawX;
    s32 drawY;
    s32 drawZ;
    u8 filler1C[0x28 - 0x1C];
    struct RingBlock *ring;
    u8 filler2C[0x38 - 0x2C];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler44[0x70 - 0x44];
    u16 savedAnimSet; /* refresh_slot_view: the sprite's animation set, for slot_apply_anim */
    u16 savedAction;  /* refresh_slot_view: the sprite's action in that set */
#define unk70 savedAnimSet
#define unk72 savedAction
    u8 filler74[0x76 - 0x74];
    u8 state76;
    u8 filler77[0x79 - 0x77];
    u8 flag79;
    s16 timer7A;
    u16 unk7C;
    u8 filler7E[0x84 - 0x7E];
    s32 vecX;
    s32 vecY;
    s32 vecZ;
    u8 filler90[0xC5 - 0x90];
    u8 biasC5;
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

struct ObjFlags
{
    u8 filler0[0xA0];
    u16 flagsA0;
    u8 filler[0xFE - 0xA2];
    u8 bitsFE;
};

struct HitRec
{
    u8 filler0[0x24];
    u16 h24;
    u16 h26;
};

struct Slot
{
    u8 filler0[0x10];
    u32 unk10;
    u8 filler14[0x7E - 0x14];
    u8 flags7E;         /* bits 1-2: lock bits (both set: scripts can't change its fields) */
    u8 filler7F[0xA4 - 0x7F];
    u32 unkA4;
    u32 unkA8;
    u32 unkAC;
    u8 fillerB0[0xD8 - 0xB0];
    u32 unkD8;
    u32 unkDC;
    u32 unkE0;
    u8 fillerE4[0xEC - 0xE4];
    s16 keyEC;
    struct HitRec *recF0;
    u8 fillerF4[0xF6 - 0xF4];
    s16 unkF6;
    s16 unkF8;
    u8 fillerFA[0xFC - 0xFA];
    s16 unkFC;
    u8 fillerFE[0x102 - 0xFE];
    s16 unk102;
    s16 unk104;
    s16 unk106;
    s16 unk108;
    u8 filler10A[0x10E - 0x10A];
    u16 unk10E;
    u8 flag110;
    u8 status111;       /* bit 1: busy this frame */
    u8 filler112[0x11E - 0x112];
    u16 unk11E;
};

/* A party member's record in gParty (0x3C bytes). */
struct PartyMember
{
    u8 filler0[0x4];
    u32 exp : 24;
    u32 hi : 8;
    u8 filler8[0x10 - 0x8];
    u16 stat10;
    u16 stat12;
    u8 filler14[0x16 - 0x14];
    u16 stat16;
    u16 stat18;
    u16 stat1A;
    u16 stat1C;
    u16 stat1E;
    u16 stat20;
    u8 filler22[0x28 - 0x22];
    u16 stat28;
    u8 filler2A[0x30 - 0x2A];
    u8 level;
    u8 filler31[0x3C - 0x31];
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

struct World
{
    u8 filler0[0x16];
    u16 pos16;
    u16 pos18;
    u8 filler1A[0x1C - 0x1A];
    u8 *ptr1C;
    u8 filler20[0x24 - 0x20];
    void *callback24;
    u8 filler28[0x58 - 0x28];
    struct Slot *slots[8];
    u8 filler78[0x7C - 0x78];
    struct Cam *cam;
    u8 *bro1;
    u8 *bro2;
    u8 filler88[0x244 - 0x88];
    struct Owner *cur;
    void *ptr248;
    void *camera;
    u8 filler250[0x2BF - 0x250];
    u8 flags2BF;
    u8 filler2C0[0x2D8 - 0x2C0];
    struct Effect *effect;
    u8 filler2DC[0x2F0 - 0x2DC];
    u32 word2F0;
    u32 pending2F4;
    u8 flag2F8;
    u8 filler2F9[0x2FC - 0x2F9];
    u32 table2FC[5];
    void *ptr310;
    u8 filler314[0x318 - 0x314];
    u32 bits318;
    u8 filler31C[0x32C - 0x31C];
    u8 ownedList[0x341 - 0x32C];
    u8 ownedCount341;
    u8 unk342;
    u8 unk343;
    u8 unk344;
    u8 unk345;
    u8 filler346[0x350 - 0x346];
    u8 unk350[0x3A6 - 0x350];
    u8 count3A6;
};

struct Cam
{
    u8 filler0[0x34];
    struct CamTarget *target;
};

struct CamTarget
{
    u8 filler0[0x28];
    u8 *ptr28;
};

struct CopyNode
{
    u32 unk0;
    u8 filler4[0x14 - 0x4];
    u32 unk14;
};

struct TaskObj
{
    u8 filler0[0xE8];
    u32 unkE8;
    u8 filler[0xF4 - 0xEC];
    u8 unkF4;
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

struct Flags8
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

/* A slot index below WORLD_SLOT_COUNT is an object of gWorld->slots; the others are objects of
   gWorkBuf, WORK_SLOT_OBJ_SIZE bytes each, indexed from gWorkBuf + WORK_SLOT_OBJS. */
#define WORLD_SLOT_COUNT 8
#define WORK_SLOT_OBJS 0x300
#define WORK_SLOT_OBJ_SIZE 0xD0

// SlotObj.state76 bit 0: the slot's flip flag, saved by refresh_slot_view
struct SlotState76
{
    u8 filler0[0x76];
    u8 savedFlip : 1;
    u8 rest : 7;
};

// Slot.flag110 bit 6: the slot faces the other way (mirrored)
struct SlotFlag110
{
    u8 filler0[0x110];
    u8 lo6 : 6;
    u8 flip : 1;
    u8 bit7 : 1;
};

// The sprite of a slot's object (SlotObj.obj8)
struct SlotSprite
{
    u8 filler0[0xE];
    u16 unkE;
    u8 filler10;
    u8 lo11 : 6;
    u8 flip : 1;     // drawn mirrored
    u8 bit7 : 1;
    u8 filler12[0x16 - 0x12];
    u16 animId;      // animation set: ((animBank << 12) + 0x1000) | animId
    u8 filler18[0x1E - 0x18];
    u8 animBank : 4;
    u8 hi1E : 4;
    u8 filler1F[0x21 - 0x1F];
    u8 action;       // current action in the set (sprite_set_action)
    u8 filler22[0x29 - 0x22];
    u8 bit0_29 : 1;
    u8 bit1_29 : 1;
    u8 hi29 : 6;
    u8 filler2A[0x5C - 0x2A];
    u32 unk5C;
    u32 unk60;
};


void give_reward(u32 item, u32 amount, u32 flag);
u32 change_item_count(u8 index, u16 amount);
extern const u8 gRomMotionTable[];
u32 place_part_in_slot(s32 slot, s32 mode, s32 a2, s32 a3, s32 s0, s32 s4, s32 s8);
void run_slot_script(s32 index);
void sprite_entry_update(void *obj);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);

u8 is_state_busy(void);
void pool_slot_init(u32 a, u32 b);
void apply_offset_row(u32 value, u32 delta);
void draw_sprite_small(u32 kind, u32 x, u32 y);
void draw_sprite_block(u32 a, u32 b, u32 c, u32 d, u32 e);
void display_finish(u32 a, s32 b);
void display_pause(void);
void update_slot_markers(void);
void release_slot_objects(void);
void task_slot_write(struct Owner *cur, u32 kind, u32 entry);
void obj_detach_active(void *obj);
void obj_release(void *obj);
void record_slot_hit(struct Slot *slot, struct World *world);
void state_hero_menu_plain(void);
u8 sub_obj_running(void *menu);
u8 world_entry_ready(void);
void start_motion(void *obj);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, void *owner);
void offset_three_words(void *camera, s32 *a, s32 *b, s32 *c, u32 hide);
void slot_set_timer(s16 idx, u32 value);
void sprite_set_action(void *obj, u32 action, u32 arg, u32 extra);
void task_spawn_wait_idle(void *obj);
u32 cmd_reset_obj_part(struct Owner *obj, u8 *state, u32 *params, u8 idx);

/* Saves slot idx's current animation set and action (and, for a gWorld slot, its flip flag) in its
   object, so that slot_apply_anim can put them back later. Slots 0-7 are gWorld->slots' objects,
   higher ones objects of gWorkBuf. */
void refresh_slot_view(void *unused0, s16 idx)
{
    register s32 index asm("r2") = idx;
    struct SlotObj *obj;
    struct SlotSprite *sprite;
    if (index <= WORLD_SLOT_COUNT - 1)
    {
        struct World *world = gWorld;
        register u32 offset asm("r1") = index * sizeof(struct Slot *);
        register u32 slots asm("r0") = (u32)world->slots;
        slots += offset;
        obj = (struct SlotObj *)(*(u8 **)slots + 8);
    }
    else
    {
        register u32 offset asm("r0");
        u8 **work = &gWorkBuf;
        offset = WORK_SLOT_OBJ_SIZE * index;
        offset += (u32)*work;
        obj = (struct SlotObj *)(offset + WORK_SLOT_OBJS);
    }
    sprite = (struct SlotSprite *)obj->obj8;
    if (sprite != NULL)
    {
        obj->savedAnimSet = ((sprite->animBank << 12) + 0x1000) | sprite->animId;
        obj->savedAction = ((struct SlotSprite *)obj->obj8)->action;
        if (idx <= WORLD_SLOT_COUNT - 1)
            ((struct SlotState76 *)obj)->savedFlip = ((struct SlotFlag110 *)gWorld->slots[idx])->flip;
    }
}
/* Puts back what refresh_slot_view saved for slot idx (0-7: a slot's object in gWorld->slots,
   otherwise object idx of gWorkBuf): its flip flag on the slot and its sprite, and its animation
       set (savedAnimSet) and action (savedAction), which are then cleared. */
void slot_apply_anim(void *unused0, s16 idx)
{
    register s32 index asm("r2") = idx;
    struct SlotObj *obj;
    if (index <= 7)
    {
        struct World *world = gWorld;
        register u32 offset asm("r1") = index * sizeof(struct Slot *);
        register u32 slots asm("r0") = (u32)world->slots;
        slots += offset;
        obj = (struct SlotObj *)(*(u8 **)slots + 8);
    }
    else
    {
        register u32 offset asm("r0");
        u8 **work = &gWorkBuf;
        offset = 0xD0 * index;
        offset += (u32)*work;
        obj = (struct SlotObj *)(offset + 0x300);
    }
    if (idx <= 7)
        ((struct SlotFlag110 *)gWorld->slots[idx])->flip = ((struct SlotState76 *)obj)->savedFlip;
    if (obj->obj8 != NULL)
    {
        ((struct SlotSprite *)obj->obj8)->flip = ((struct SlotState76 *)obj)->savedFlip;
        sprite_set_action(obj, obj->unk72, obj->unk70, 0);
        obj->unk72 = 0;
        obj->unk70 = 0;
    }
}

/* Reloads the animation record of a slot's sprite (slot 0-7 in the world's slot table, 8 and up in the object pool)
   and keeps the sprite's flip, callback and flag state across the reload. */
void slot_reload_record(void *unused0, s16 idx, u16 record)
{
    register s32 slot asm("r3") = idx;
    struct SlotObj *obj;
    struct SlotSprite *sprite;
    if (slot <= 7)
    {
        struct World *world = gWorld;
        register u32 offset asm("r1") = slot * sizeof(struct Slot *);
        register u32 slots asm("r0") = (u32)world->slots;
        slots += offset;
        obj = (struct SlotObj *)(*(u8 **)slots + 8);
    }
    else
    {
        register u32 offset asm("r0");
        u8 **pool = &gWorkBuf;
        offset = 0xD0 * slot;
        offset += (u32)*pool;
        obj = (struct SlotObj *)(offset + 0x300);
    }
    sprite = (struct SlotSprite *)obj->obj8;
    if (sprite != NULL)
    {
        u8 flip = sprite->flip;
        u16 savedE = sprite->unkE;
        u32 saved5C = sprite->unk5C;
        u32 saved60 = sprite->unk60;
        u8 bit29 = sprite->bit1_29;
        obj_load_record(sprite, sprite->action, (s16)record, 0, 0);
        sprite->flip = flip;
        sprite->unkE = savedE;
        sprite->unk5C = saved5C;
        sprite->unk60 = saved60;
        sprite->bit1_29 = bit29;
    }
}

// Sets slot idx. Slots 0-7 are the world's slot objects; the others are records in the work
// buffer (0xD0 bytes each, from +0x300). With mode 0 it sets the slot's timer (slot_set_timer);
// otherwise it sets the slot's speed (unk7C): bit 6 of value gives a 4-bit value << 4, a nonzero
// value is used << 8, and 0 restores the default kept at +0x90. The slot's timer is then cleared.
void slot_set_value(void *unused0, s16 idx, u32 value, u8 mode)
{
    register s32 slot asm("r2") = idx;
    struct SlotObj *obj;
    if (slot <= 7)
    {
        struct World *world = gWorld;
        register u32 offset asm("r1") = slot * sizeof(struct Slot *);
        register u32 slotPtr asm("r0") = (u32)world->slots;
        slotPtr += offset;
        obj = (struct SlotObj *)(*(u8 **)slotPtr + 8);
    }
    else
    {
        register u32 offset asm("r0");
        u8 **workBuf = &gWorkBuf;
        offset = 0xD0 * slot;
        offset += (u32)*workBuf;
        obj = (struct SlotObj *)(offset + 0x300);
    }
    if (mode != 0)
    {
        if ((value & 0x40) != 0)
            obj->unk7C = (value & 0xF) << 4;
        else if (value != 0)
            obj->unk7C = value << 8;
        else
            obj->unk7C = *(u16 *)((u8 *)obj + 0x90);
        obj->timer7A = 0;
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
    s32 ownerKey = gWorld->slots[slotIdx]->keyEC;
    struct Slot *slot = gWorld->slots[slotIdx];

    switch (field)
    {
    case 8:
        return slot->unkF6;
    case 9:
        return ownerKey < 0 ? slot->unk102 : -1;
    case 10:
        return slot->unk106;
    case 11:
        return ownerKey < 0 ? slot->unkFC : -1;
    case 14:
        return -1;
    case 15:
        return slot->unk104;
    case 16:
        return slot->unk108;
    case 17:
        return slot->unk11E;
    case 18:
        return slot->unkA4;
    case 19:
        return slot->unkA8;
    case 20:
        return slot->unkAC;
    case 24:
        return slot->unk10E;
    case 25:
        return ((struct SlotFlags7E *)slot)->lock;
    case 26:
        if ((slot->flags7E & 6) == 2 || (slot->flags7E & 6) == 4)
            return 1;
        return 0;
    case 28:
        return ((struct SlotStatus111 *)slot)->busy;
    case 29:
        return slot->flag110 >> 7;
    default:
        if (ownerKey < 0)
        {
            struct PartyMember *member = (struct PartyMember *)gParty - ownerKey - 1;

            switch (field)
            {
            case 0:
                return member->stat10;
            case 1:
                return member->stat1A;
            case 2:
                return member->stat1E;
            case 3:
                return member->stat16;
            case 4:
                return member->stat12;
            case 5:
                return member->stat1C;
            case 6:
                return member->stat20;
            case 7:
                return member->stat18;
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
u32 world_frame_index(void)
{
    s32 index;
    u32 entry;
    if (gWorld->ptr310 == 0)
        return -1;
    index = *(s16 *)((u8 *)gWorld->ptr310 + 0x10);
    entry = gWorld->table2FC[index];
    if (entry == 0)
        return -1;
    if (gWorld->cam->target != 0)
    {
        if (gWorld->callback24 != (void *)state_hero_menu_plain)
            return -1;
        return gWorld->cam->target->ptr28[0xF4] + 0x11;
    }
    if (*(u32 *)((u8 *)entry + 0x9C) == 5)
        return 0x10;
    if ((gWorld->unk343 & 0x80) == 0)
        return gWorld->unk343 + 4;
    if ((gWorld->unk344 & 0x80) == 0)
        return gWorld->unk344 + 7;
    if ((gWorld->unk345 & 0x80) == 0)
        return gWorld->unk345 + 0x19;
    if ((gWorld->unk342 & 0x80) == 0)
        return gWorld->unk342;
    return -1;
}

/* Frame index for the world's current entry, or -1 when there is none. While the hero menu is
   open (camera target set) it is the target's frame + 0x11; an entry of kind 5 gives 0x10;
   otherwise it is flags2BF >> 6 unless unk344 bit 7 is set. */
u32 world_frame_index_b(void)
{
    s32 index;
    u32 entry;
    if (gWorld->ptr310 == 0)
        return -1;
    index = *(s16 *)((u8 *)gWorld->ptr310 + 0x10);
    entry = gWorld->table2FC[index];
    if (entry == 0)
        return -1;
    if (gWorld->cam->target != 0)
    {
        if (gWorld->callback24 != (void *)state_hero_menu_plain)
            return -1;
        return gWorld->cam->target->ptr28[0xF4] + 0x11;
    }
    if (*(u32 *)((u8 *)entry + 0x9C) == 5)
        return 0x10;
    if ((gWorld->unk344 & 0x80) == 0)
        return gWorld->flags2BF >> 6;
    return -1;
}

/* Adds the signed amount to the count of reward id: id >> 7 picks the table in gParty (1: 0xBA,
   2: 0xF2, 3: 0xAA, 6: 0x12A; 4 goes to change_item_count, 5 does nothing) and id & 0x7F the slot,
   where 0xFF counts as 0. A count that would drop below 0 is cleared and 0 returned.
   Not matching: the target returns change_item_count's result without narrowing it, and keeps its
   own "return 0" block for case 5, which here is cross-jumped into the identical tail of the
   negative branch (with a u32 return type the first part matches, the second stays). */
NONMATCH("asm/code_080F7100/apply_slot_reward.s", u8 apply_slot_reward(u16 id, u16 amount))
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
        return ((u8 (*)(u8, s16))change_item_count)(id, amount);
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
        }
        else
        {
            *addr = count;
            result = 1;
        }
    }
    return result;
}
END_NONMATCH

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
    bro_recalc(gWorld->bro1);
    bro_recalc(gWorld->bro2);
}

u32 change_item_count(u8 index, u16 amount)
{
  u8 *entry = gWorld->ownedList;
  u8 *counters = gParty + 0x8A;
  s16 left = gWorld->ownedCount341;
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
      left = gWorld->ownedCount341;
      entry = gWorld->ownedList + left;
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
      gWorld->ownedCount341++;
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
      gWorld->ownedCount341--;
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
void record_slot_hit(struct Slot *slot, struct World *world)
{
    s32 i;

    if (slot->recF0 == NULL)
        return;
    gWorld->pos16 += slot->recF0->h24;
    gWorld->pos18 += slot->recF0->h26;
    for (i = 0; i < gWorld->count3A6; i++)
    {
        if (slot->keyEC == ((struct WorkHits *)gWorkBuf)->hitKeys[i])
        {
            if (((struct WorkHits *)gWorkBuf)->hitCounts[i] < 0xFF)
                ((struct WorkHits *)gWorkBuf)->hitCounts[i]++;
            return;
        }
    }
    /* not listed yet: i is the first free entry */
    if (gWorld->count3A6 < 4)
    {
        ((struct WorkHits *)gWorkBuf)->hitKeys[i] = slot->keyEC;
        ((struct WorkHits *)gWorkBuf)->hitCounts[i] = 1;
        gWorld->count3A6++;
    }
}

/* Sets the given flag bits on the current owner's state (both flag words). Bits that are
   pending in the world are taken off the pending list and flag2F8 is raised. */
void set_cur_flags_pending(u32 bits)
{
    struct OwnerState *state = gWorld->cur->state;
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
    gWorld->cur->state->flags1788 &= ~bits;
}

/* Sets the given flag bits in the current owner's first flag word (flags1788). Unlike set_cur_flags_both, the
   second word (flags1798) and the pending list are left alone. */
void set_cur_flags(u32 bits)
{
    gWorld->cur->state->flags1788 |= bits;
}

/* Sets the given flag bits in both flag words of the current owner's state. */
void set_cur_flags_both(u32 bits)
{
    struct OwnerState *state = gWorld->cur->state;
    state->flags1788 |= bits;
    state->flags1798 |= bits;
}

struct Bit0Bits
{
    u8 b0 : 1;
    u8 hi7 : 7;
};

/* Sets bit 0 (the flag at gWorld->flags2BF) to `active`. Turning it on refreshes the slot markers;
   turning it off releases the slot objects. */
void set_world_flag0(u8 active)
{
    if (active != 0)
        update_slot_markers();
    else
        release_slot_objects();
    ((struct Bit0Bits *)&gWorld->flags2BF)->b0 = active & 1;
}

/* Starts the motion of slot object `index`: slots 0-7 live in the world's slot table, higher indices in the work buffer
   (0xD0 bytes each, from 0x300). When refresh_ring is set and the object has a ring block, its three vectors are copied
   into the ring at 0xD8, 0xDC and 0xE0 and the object waits for idle. */
void slot_start_motion(s16 index, u8 refresh_ring)
{
    struct SlotObj *obj;
    register s32 i asm("r2") = index;
    if (i <= 7)
    {
        struct World *world = gWorld;
        register u32 offset asm("r1") = i * sizeof(u8 *);
        register u32 slots asm("r0") = (u32)world->slots;
        slots += offset;
        obj = (struct SlotObj *)(*(u8 **)slots + 8);
    }
    else
    {
        register u32 offset asm("r0");
        u8 **work = &gWorkBuf;
        offset = 0xD0 * i;
        offset += (u32)*work;
        obj = (struct SlotObj *)(offset + 0x300);
    }
    start_motion(obj);
    task_spawn_wait_idle(obj);
    if (obj->ring != 0 && refresh_ring != 0)
    {
        u8 *ring = (u8 *)obj->ring;
        *(s32 *)(ring + 0xD8) = obj->vecX;
        *(s32 *)(ring + 0xDC) = obj->vecY;
        *(s32 *)(ring + 0xE0) = obj->vecZ;
    }
}

/* Sets the timer of slot index's object (timer7A) and clears unk7C. Slots 0-7 are gWorld->slots' objects,
   higher ones objects of gWorkBuf, like refresh_slot_view. */
void slot_set_timer(s16 index, u32 timer)
{
    struct SlotObj *obj;
    register s32 slot asm("r2") = index;
    if (slot <= WORLD_SLOT_COUNT - 1)
    {
        struct World *world = gWorld;
        register u32 offset asm("r1") = slot * sizeof(struct Slot *);
        register u32 slots asm("r0") = (u32)world->slots;
        slots += offset;
        obj = (struct SlotObj *)(*(u8 **)slots + 8);
    }
    else
    {
        register u32 offset asm("r0");
        u8 **work = &gWorkBuf;
        offset = WORK_SLOT_OBJ_SIZE * slot;
        offset += (u32)*work;
        obj = (struct SlotObj *)(offset + WORK_SLOT_OBJS);
    }
    obj->timer7A = timer;
    obj->unk7C = 0;
}

struct Bit5Of79
{
    u8 lo5 : 5;
    u8 b5 : 1;
    u8 hi2 : 2;
};

/* Sets the position of slot object idx: slots 0-7 are found through the world's slot table, the rest in the work buffer. x, y and z are stored in 8.8 fixed point, flag goes to bit 5 of flag79. */
void slot_set_vec(s16 idx, s32 x, s32 y, s32 z, u8 flag)
{
    register struct SlotObj *obj asm("r12");
    register s32 i asm("r2") = idx;
    if (i <= 7)
    {
        struct World *world = gWorld;
        register u32 offset asm("r1") = i * sizeof(u8 *);
        register u32 slots asm("r0") = (u32)world->slots;
        slots += offset;
        obj = (struct SlotObj *)(*(u8 **)slots + 8);
    }
    else
    {
        register u32 offset asm("r0");
        u8 **work = &gWorkBuf;
        offset = 0xD0 * i;
        offset += (u32)*work;
        obj = (struct SlotObj *)(offset + 0x300);
    }
    obj->vecX = x << 8;
    obj->vecY = y << 8;
    obj->vecZ = z << 8;
    ((struct Bit5Of79 *)&obj->flag79)->b5 = flag;
}

/* Adds the object's slot (unkF4) with its entry (unkE8) to the current owner's task list,
   then sets bit 2 (0x4) of gWorld->flags2BF. */
void obj_task_attach(struct TaskObj *obj)
{
    s32 flags;

    task_slot_write(gWorld->cur, obj->unkF4, obj->unkE8);
    flags = gWorld->flags2BF;
    flags |= 4;
    gWorld->flags2BF = flags;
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
    ((struct PartRec *)task->state)[partIdx + 1].unkA0 = 0;
    cmd_reset_obj_part(task, (u8 *)task->state, args, partIdx);
    flags = gWorld->flags2BF;
    flags |= 4;
    gWorld->flags2BF = flags;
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
        struct Slot *slot = gWorld->slots[i];
        if (slot != 0 && (slot->flags7E & 6) == 4)
        {
            s32 span = slot->unkF8 - slot->unkF6;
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
        struct Slot *slot = gWorld->slots[i];
        if (slot != 0 && (slot->flags7E & 6) == 4)
        {
            s32 key = slot->unkF6;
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
        struct Slot *slot = gWorld->slots[i];
        if (slot != 0 && (slot->flags7E & 6) == 4)
        {
            s32 key = slot->unkF6;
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
    register s32 index asm("r2") = idx;
    struct SlotObj *obj;
    if (index <= WORLD_SLOT_COUNT - 1)
    {
        struct World *world = gWorld;
        register u32 offset asm("r1") = index * sizeof(struct Slot *);
        register u32 slots asm("r0") = (u32)world->slots;
        slots += offset;
        obj = (struct SlotObj *)(*(u8 **)slots + 8);
    }
    else
    {
        register u32 offset asm("r0");
        u8 **work = &gWorkBuf;
        offset = WORK_SLOT_OBJ_SIZE * index;
        offset += (u32)*work;
        obj = (struct SlotObj *)(offset + WORK_SLOT_OBJS);
    }
    *outX = obj->drawX / 0x100;
    *outY = obj->drawY / 0x100;
    *outZ = obj->drawZ / 0x100;
}

/* Moves slot idx's draw position: x, y, z are pixel offsets (8.8 fixed point) added to the slot's base
 * position. Slots 0-7 come from world->slots, the others from gWorkBuf. The result is also written to
 * the slot's ring position block at +0xD8. */
void slot_set_pos_rel(void *unused0, s16 idx, s32 x, s32 y, s32 z)
{
    register s32 slot asm("r2") = idx;
    struct SlotObj *obj;
    u32 addr;
    u32 addr2;
    s32 px;
    s32 py;
    s32 pz;
    if (slot <= 7)
    {
        struct World *world = gWorld;
        register u32 offset asm("r1") = slot * sizeof(struct Slot *);
        register u32 slots asm("r0") = (u32)world->slots;
        slots += offset;
        obj = (struct SlotObj *)(*(u8 **)slots + 8);
    }
    else
    {
        register u32 offset asm("r0");
        u8 **work = &gWorkBuf;
        offset = 0xD0 * slot;
        offset += (u32)*work;
        obj = (struct SlotObj *)(offset + 0x300);
    }
    addr = (u32)obj->ring + 0xD8;
    px = x << 8;
    px += obj->posX;
    obj->drawX = px;
    *(s32 *)addr = px;
    addr2 = addr + 4;
    py = y << 8;
    py += obj->posY;
    obj->drawY = py;
    *(s32 *)addr2 = py;
    addr = addr2 + 4;
    pz = z << 8;
    pz += obj->posZ;
    obj->drawZ = pz;
    *(s32 *)addr = pz;
}

/* Sets a slot's draw position to the absolute point (x, y, z), in whole pixels: each coordinate is stored
 * in 24.8 fixed point in drawX/drawY/drawZ and mirrored into the slot's ring block. Slots 0-7 live in
 * world->slots; the others are in the work buffer after WORK_SLOT_OBJS. */
void slot_set_pos_abs(void *unused0, s16 idx, s32 x, s32 y, s32 z)
{
    register s32 slot asm("r2") = idx;
    struct SlotObj *obj;
    u32 ring_addr;
    u32 ring_addr2;
    if (slot <= 7)
    {
        struct World *world = gWorld;
        register u32 offset asm("r1") = slot * sizeof(struct Slot *);
        register u32 slots asm("r0") = (u32)world->slots;
        slots += offset;
        obj = (struct SlotObj *)(*(u8 **)slots + 8);
    }
    else
    {
        register u32 offset asm("r0");
        u8 **work = &gWorkBuf;
        offset = 0xD0 * slot;
        offset += (u32)*work;
        obj = (struct SlotObj *)(offset + WORK_SLOT_OBJS);
    }
    ring_addr = (u32)obj->ring + 0xD8;
    obj->drawX = x << 8;
    *(u32 *)ring_addr = x << 8;
    ring_addr2 = ring_addr + 4;
    obj->drawY = y << 8;
    *(u32 *)ring_addr2 = y << 8;
    ring_addr = ring_addr2 + 4;
    obj->drawZ = z << 8;
    *(u32 *)ring_addr = z << 8;
}

/* Sets the 6-bit field (bit6 = flag) in the byte at 0x110 of slot `idx` (its world slot entry, when
 * idx <= 7), and the same field in the sprite object that goes with it, when there is one. */
void slot_set_flag6(void *unused0, s16 idx, u8 flag)
{
    struct SprBits11
    {
        u8 filler0[0x11];
        s8 lo6 : 6;
        s8 bit6 : 1;
        s8 bit7 : 1;
    };
    struct SlotBits110
    {
        u8 filler0[0x110];
        s8 lo6 : 6;
        s8 bit6 : 1;
        s8 bit7 : 1;
    };
    register s32 i asm("r2") = idx;
    struct SlotObj *obj;
    struct SprBits11 *sprite;
    if (i <= 7)
    {
        struct World *world = gWorld;
        register u32 offset asm("r1") = i * sizeof(struct Slot *);
        register u32 slots asm("r0") = (u32)world->slots;
        slots += offset;
        obj = (struct SlotObj *)(*(u8 **)slots + 8);
    }
    else
    {
        register u32 offset asm("r0");
        u8 **work = &gWorkBuf;
        offset = 0xD0 * i;
        offset += (u32)*work;
        obj = (struct SlotObj *)(offset + 0x300);
    }
    sprite = (struct SprBits11 *)obj->obj8;
    if (idx <= 7)
        ((struct SlotBits110 *)gWorld->slots[idx])->bit6 = flag;
    if (sprite != NULL)
    {
        s32 value = (s8)flag;
        sprite->bit6 = value;
    }
}
void sprite_set_action(void *obj, u32 action, u32 arg, u32 extra);
/* Sets the bias byte (biasC5) of slot idx's object. Slots 0-7 are gWorld->slots' objects, higher
 * ones objects of gWorkBuf, as in slot_set_timer. */
void slot_set_bias(void *unused0, s16 idx, u8 bias)
{
    register s32 slot asm("r3") = idx;
    struct SlotObj *obj;
    if (slot <= WORLD_SLOT_COUNT - 1)
    {
        struct World *world = gWorld;
        register u32 offset asm("r1") = slot * sizeof(struct Slot *);
        register u32 slots asm("r0") = (u32)world->slots;
        slots += offset;
        obj = (struct SlotObj *)(*(u8 **)slots + 8);
    }
    else
    {
        register u32 offset asm("r0");
        u8 **work = &gWorkBuf;
        offset = WORK_SLOT_OBJ_SIZE * slot;
        offset += (u32)*work;
        obj = (struct SlotObj *)(offset + WORK_SLOT_OBJS);
    }
    obj->biasC5 = bias;
}

/* Writes slot idx's object position, in pixels (posX/Y/Z / 0x100), to outX/outY/outZ, shifted by the
 * camera's offset: slots 0-7 are read from the world's slot table, the others from the work buffer.
 * A NULL output goes to a scratch value. */
void slot_pos_offset(void *unused0, s16 idx, s32 *outX, s32 *outY, s32 *outZ)
{
    s32 tmp[3];
    register s32 i asm("r3") = idx;
    struct SlotObj *slot;
    if (i <= 7)
    {
        struct World *world = gWorld;
        register u32 offset asm("r1") = i * sizeof(struct Slot *);
        register u32 slots asm("r0") = (u32)world->slots;
        slots += offset;
        slot = (struct SlotObj *)(*(u8 **)slots + 8);
    }
    else
    {
        register u32 offset asm("r0");
        u8 **work = &gWorkBuf;
        offset = 0xD0 * i;
        offset += (u32)*work;
        slot = (struct SlotObj *)(offset + 0x300);
    }
    if (outX == NULL)
        outX = &tmp[0];
    if (outY == NULL)
        outY = &tmp[1];
    if (outZ == NULL)
        outZ = &tmp[2];
    *outX = slot->posX / 0x100;
    *outY = slot->posY / 0x100;
    *outZ = slot->posZ / 0x100;
    offset_three_words(gWorld->camera, outX, outY, outZ, 0);
}

/* Looks through the slot's ring of 4 entries for an active one (flagF set) whose key matches *keyPtr,
 * where key 0x3F matches any entry. On a hit the node's unk0 takes its unk14 and it returns 0; else 1. */
u32 ring_find_entry(struct SlotObj *slot, struct CopyNode *node, u32 *keyPtr)
{
    s16 count = 0;
    struct RingEntry *entry = slot->ring->entries;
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
u32 ring_release_key(struct SlotObj *obj, void *unused1, u32 *key)
{
    s16 count = 0;
    struct RingEntry *entry = obj->ring->entries;
    do
    {
        if (entry->flagF != 0 && entry->keyC == *key)
        {
            u32 off = (u8)count;
            struct RingEntry *hit = obj->ring->entries + off;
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
    if (sub_obj_running(gWorld->ptr248) != 0 || world_entry_ready() != 0
        || (gWorld->flags2BF & 0x20) != 0 || gWorld->word2F0 != 0)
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
    if ((owner->state->state179D & 0x7F) != 0)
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
    ((struct StateBits *)&owner->state->state179D)->lo2 = 1;
    return 1;
}

void offset_three_words(void *camera, s32 *a, s32 *b, s32 *c, u32 hide);
/* Script command: spawns effect args[1] at the position of slot args[0] plus the offsets args[2..4] (in pixels).
 * Slots 0-7 keep their object at slot + 8; higher indices use the SlotObj records in gWorkBuf (0xD0 bytes each,
 * starting at +0x300). Returns 1. */
u32 cmd_slot_place(void *unused0, void *unused1, s32 *args)
{
    register s32 index asm("r3") = args[0];
    struct SlotObj *obj;
    u32 effectId;
    s32 x;
    s32 y;
    s32 z;
    if (index <= 7)
    {
        struct World *world = gWorld;
        register u32 offset asm("r1") = index * sizeof(struct Slot *);
        register u32 slotPtr asm("r0") = (u32)world->slots;
        slotPtr += offset;
        obj = (struct SlotObj *)(*(u8 **)slotPtr + 8);
    }
    else
    {
        register u32 offset asm("r0");
        u8 **work = &gWorkBuf;
        offset = 0xD0 * index;
        offset += (u32)*work;
        obj = (struct SlotObj *)(offset + 0x300);
    }
    effectId = args[1];
    x = obj->posX / 0x100 + args[2];
    y = obj->posY / 0x100 + args[3];
    z = obj->posZ / 0x100 + args[4];
    effect_spawn_at(effectId, x, y, z, obj);
    return 1;
}

extern const u8 gRomMotionTable[];
u32 place_part_in_slot(s32 slot, s32 mode, s32 a2, s32 a3, s32 s0, s32 s4, s32 s8);
void run_slot_script(s32 index);
void sprite_entry_update(void *obj);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
/* Script command: records a hit on slot args[0], places that slot's part at its spot in gRomMotionTable
 * for the current layout, runs the slot's script and refreshes its sprite. Returns 1. */
u32 cmd_slot_start_table(void *owner, void *rec, s32 *args)
{
    struct Slot *slot = gWorld->slots[args[0]];
    u8 *slotInfo;
    u8 *motion;
    u32 layout;

    ((void (*)(struct Slot *))record_slot_hit)(slot);
    slotInfo = gWorld->ptr1C;
    layout = slotInfo[1];
    motion = (u8 *)gRomMotionTable + (((layout << 1) + layout) << 3) + (args[0] << 2);
    place_part_in_slot(args[0], *(u16 *)((args[0] << 2) + slotInfo + 8),
        ((s32)(*(u16 *)motion << 22)) >> 22,
        ((s32)(*(u32 *)motion << 12)) >> 22,
        ((s32)(*(u16 *)(motion + 2) << 18)) >> 22,
        (*(u32 *)motion << 1) >> 31,
        0);
    run_slot_script(args[0]);
    sprite_entry_update((void *)slot->unk10);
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
        gWorld->unk350[idx] = *block;
    return 1;
}

/* Command 0x83 (see the command switch in code_080F2448.c): block holds {flag, value}. When flag is
 * 0, stores value in gWorld->effect->unk8 and clears unkA. Returns 1. */
u32 cmd_effect_set(void *unused0, void *unused1, u32 *block)
{
    u32 flag = *block++;
    if (flag == 0)
    {
        gWorld->effect->unk8 = *block;
        gWorld->effect->unkA = flag;
    }
    return 1;
}

struct Lo3Bits
{
    u8 lo3 : 3;
    u8 hi5 : 5;
};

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
            record_slot_hit(*(struct Slot **)((slotIndex << 2) + worldAddr + 0x58), (struct World *)worldAddr);
            break;
        }
        case 1:
        {
            u8 *flags = &obj->bitsFE;
            register u8 mask asm("r0") = 7;
            u32 value = mask & *(u8 *)args;
            u32 oldFlags = *flags;
            register s32 cleared asm("r0") = ~7;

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
        gWorld->bits318 = (gWorld->bits318 & ~(3 << shift)) | ((*args - 1) << shift);
        v = *args - 1;
        flags = &gWorld->flags2BF;
        v <<= 6;
        *flags = (*flags & 0x3F) | v;
    }
    return 1;
}

/* Script command: applies offset row args[1] (gOffsetRows) to the object in slot args[0]. Always returns 1. */
u32 cmd_slot_offset_row(void *unused0, void *unused1, u32 *args)
{
    apply_offset_row(gWorld->slots[args[0]]->unk10, args[1]);
    return 1;
}

/* Script command: copies the position (unkD8, unkDC, unkE0) of slot args[1] into slot args[0].
   Returns the byte after the two slot indices. */
u8 cmd_slot_copy_pos(void *unused0, void *unused1, u32 *args)
{
    struct Slot *dst = gWorld->slots[*args++];
    struct Slot *src = gWorld->slots[*args++];
    dst->unkD8 = src->unkD8;
    dst->unkDC = src->unkDC;
    dst->unkE0 = src->unkE0;
    return *(u8 *)args;
}

/* Script command: sets (mode 0) or adds to (mode 1) a slot's position, unkD8/unkDC/unkE0, in 8.8 fixed
   point. The block holds mode, slot index, then x, y and h in whole units; mode 1 adds y and h in the
   order its original code uses. Returns 1. */
u32 cmd_slot_ring_pos(void *unused0, void *unused1, u32 *block)
{
    struct Slot *slot = gWorld->slots[block[1]];
    u32 mode = *block++;
    switch (mode)
    {
        case 0:
            slot->unkD8 = block[1] << 8;
            slot->unkDC = block[2] << 8;
            slot->unkE0 = block[3] << 8;
            break;
        case 1:
            slot->unkD8 += block[1] << 8;
            slot->unkDC += block[3] << 8;
            slot->unkE0 += block[2] << 8;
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
        struct SlotObj *obj = (struct SlotObj *)(pool - 0x680);
        if ((obj->state76 & 6) == 6)
            obj_release(obj);
    }
    return 1;
}

/* Script command: initialises pool slot args[0] with height args[1]. Returns 1 (done). */
u32 cmd_call_ca04(void *unused0, void *unused1, u32 *args)
{
    pool_slot_init(args[0], args[1]);
    return 1;
}
