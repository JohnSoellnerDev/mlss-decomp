/* Entity update for a scene object: per-entity steps, collision masks, the key test and the
 * button-sequence check. */

#include "global.h"
#include "struct/key_state.h"
#include "struct/lo3_bits.h"
#include "structs.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "gfx/sprite_parts.h"
#include "scene/entity_update.h"

struct SubObj
{
    u8 filler0[0xC];
    s32 x;
    s32 y;
    s32 z;
    s32 h;
    u8 filler1C[0x24 - 0x1C];
    u8 dir : 3;
    u8 rest24 : 5;
    u8 filler25[0x368 - 0x25];
    u8 *table;
};

struct Obj
{
    u8 filler0[0xC];
    s32 posX;
    s32 posY;
    s32 depth;
    s32 depthDelta;
    u8 *unk1C;
    u8 filler20[0x28 - 0x20];
    struct Obj *entries[2];
    u8 filler30[0x40 - 0x30];
    s32 deltaDir;
    u8 filler44[0xCC - 0x44];
    u8 *resList;
    u8 *record;
    u8 filler0D4[0xDC - 0xD4];
    u8 *blockTable; /* count, first block id (u16), offset back to its 8-byte entries (u16) */
    u8 filler0E0[0xF8 - 0xE0];
    u32 lo6F8 : 6;
    u32 bitF8_6 : 1;
    u32 bitF8_7 : 1;
    u8 fillerF9;
    u32 lo5FA : 5;
    u32 mid5FA : 5;
    u32 hi6FA : 6;
    u8 unkFC;
    u8 filler0FD[0x10A - 0xFD];
    u8 unk10A;
    u8 entryTotal;
    u8 filler10C;
    u8 resCount;
    u8 cntA;
    u8 filler10F;
    u8 cntB;
    u8 filler111;
    u8 cntC;
    u8 filler113;
    u8 cntD;
    u8 filler115;
    u8 cntE;
    u8 filler117[0x11A - 0x117];
    u8 cntF;
    u8 cntG;
    u8 filler11C[0x124 - 0x11C];
    u16 room;
    u8 filler126[0x12A - 0x126];
    u8 testLevel;
    u8 filler12B[0x134 - 0x12B];
    /* the map's hit blocks (build_object_table) */
    struct HitEntry
    {
        struct
        {
            u8 solid : 1;   /* not an 0xA0 block: hit even when desc->unk54 != 1 */
            u8 blocked : 1; /* its story flag (0x1360 + blockId) is set */
            u8 rest : 6;
        } __attribute__((packed)) flags;
        u8 gx;
        u8 gy;
        u8 tag;
        u16 blockId;
        u8 filler6[2];
        u8 *def; /* its 8-byte block entry */
    } hits[16];
    u8 entryCount;
    u8 filler1F5;
    u16 seqTimer;
    s8 seqIndex;
    u8 filler1F9[0x200 - 0x1F9];
    struct SubObj *sub200;
    struct SubObj *sub204;
    u32 bit208_0 : 1;
    u32 bit208_1 : 1;
    u32 bit208_2 : 1; /* which bro leads */
    u32 bit208_3 : 1;
    u32 bit208_4 : 1;
    u32 bit208_5 : 1;
    u32 bit208_6 : 1;
    u32 bit208_7 : 1;
    u8 filler209[0x246 - 0x209];
    u8 unk246;
    u8 filler247[0x26B - 0x247];
    u8 unk26B;
    u8 filler26C[0x270 - 0x26C];
    s16 boxYOfs;
    u16 boxXSize;
    u16 boxDepthSize;
    u16 boxYSize;
    u8 filler278[0x2D8 - 0x278];
    u8 partnerLo5 : 5; /* 0x1F: the partner is with the leader (obj_fill_sprite_entry) */
    u8 partnerDir : 3;
    u8 filler2D9;
    u16 unk2DA;
    s32 unk2DC;
    s32 unk2E0;
    s32 unk2E4;
    s32 unk2E8;
    u8 filler2EC[0x31C - 0x2EC];
    u32 unk31C;
};

struct SysRam
{
    u8 filler0[0x28];
    u16 keys28;
    u16 pressed;
    u8 filler2C[0x8C0 - 0x2C];
    u8 lang8C0;
};

extern struct SysRam gSys;
extern const u16 gInputSequenceKeys[];
// Finds or allocates OBJ palette slots for palette `palId` (bank in its top nibble, else `bank`)
// and copies it into the palette buffer unless `noCopy`; `slot` -1 takes any free slot.
// Writes the mask of the slots used to *slotMask.

typedef void (*EntCb)(void *view, void *sel, u32 a, u32 b);

struct EntDesc
{
    s16 viewOff;
    u16 filler2;
    EntCb cb;
};

struct EntDesc1
{
    s16 viewOff;
    u16 filler2;
    void (*cb)(void *view);
};

struct EntDesc3
{
    s16 viewOff;
    u16 filler2;
    void (*cb)(void *view, void *entries, u32 a);
};

struct EntDesc10
{
    s16 viewOff;
    u16 filler2;
    void (*cb)(void *view, u32 a, u32 b, void *c);
};

struct EntClass
{
    u8 filler0[0x10];
    struct EntDesc10 desc10;
    u8 filler18[0x60 - 0x18];
    struct EntDesc desc;
    struct EntDesc1 desc68;
    struct EntDesc3 desc70;
};

struct EntRecord
{
    u8 filler0[0x12];
    u8 flags12;
    u8 filler13[0x21 - 0x13];
    u8 kind21;
};

struct EntEntity
{
    u8 filler0[0x214];
    u8 flags214;
    u8 filler215[0x294 - 0x215];
    struct EntRecord *record;
    u8 filler298[0x338 - 0x298];
    struct EntClass *info;
};

struct EntObj
{
    u8 filler0[0x28];
    struct EntEntity *entries[0x2B];
    u8 filler0D4[0x10B - 0xD4];
    u8 entryCount;
    u8 filler10C[0x10E - 0x10C];
    u8 listPStart;
    u8 listPCount;
    u8 listAStart;
    u8 listACount;
    u8 listCStart;
    u8 listCCount;
    u8 listB1Start;
    u8 listB1Count;
    u8 listB2Start;
    u8 listB2Count;
    u8 listDStart;
    u8 listDCount;
    u8 listEStart;
    u8 listECount;
    u8 filler11C[0x208 - 0x11C];
    u8 flags208;
    u8 flags209;
    u8 filler20A[0x246 - 0x20A];
    u8 state246;
};


void obj_update_entities(struct EntObj *obj)
{
  struct RecBits12
  {
    u8 b0 : 1;
    u8 b12 : 2;
    u8 b3 : 1;
    u8 rest : 4;
  };
  s32 first;
  struct EntEntity **slot;
  if (obj->listPStart != 0)
  {
    u32 remaining;
    slot = &obj->entries[obj->listPStart];
    remaining = obj->listPCount;
    while (remaining != 0)
    {
      if (!((struct Bits8 *) (&obj->flags209))->b0)
      {
        if ((obj->state246 & 0x1C) != 0xC)
        {
          struct EntEntity *e = *slot;
          struct EntDesc *d = &e->info->desc;
          d->cb(((u8 *) e) + d->viewOff, &obj->entries[((struct Bits8 *) (&obj->flags208))->b2], 1, 0);
        }
        if (((obj->flags208 & 0x10) == 0) || ((obj->state246 & 0x1C) == 0xC))
        {
          struct EntEntity *e = *slot;
          struct EntDesc *d = &e->info->desc;
          u8 *view = ((u8 *) e) + d->viewOff;
          u32 sel = ((struct Bits8 *) (&obj->flags208))->b2;
          d->cb(view, &obj->entries[sel ^ 1], 1, 0);
        }
      }
      {
        struct EntEntity *e = *slot++;
        struct EntDesc *d = &e->info->desc;
        d->cb(((u8 *) e) + d->viewOff, &obj->entries[2], obj->entryCount - 2, 0);
      }
      remaining--;
    }
  }
  if (obj->listAStart != 0)
  {
    struct EntEntity **slot = &obj->entries[obj->listAStart];
    u32 remaining = obj->listACount;
    while (remaining != 0)
    {
      u32 sel;
      u32 count;
      if ((obj->state246 & 0x1C) == 0xC)
      {
        struct EntEntity *e = *slot;
        struct EntDesc *d = &e->info->desc;
        d->cb(((u8 *) e) + d->viewOff, obj->entries, 1, 0);
        sel = 2;
        count = obj->entryCount - 2;
      }
      else
      {
        sel = 0;
        count = obj->entryCount;
      }
      {
        struct EntEntity *e = *slot;
        struct EntDesc *d = &e->info->desc;
        d->cb(((u8 *) e) + d->viewOff, &obj->entries[sel], count, 0);
      }
      remaining--;
      slot++;
    }
  }
  if (obj->listCStart != 0)
  {
    struct EntEntity **slot = &obj->entries[obj->listCStart];
    u32 remaining = obj->listCCount;
    while (remaining != 0)
    {
      u32 sel;
      u32 count;
      if ((obj->state246 & 0x1C) == 0x10)
      {
        sel = 1;
        count = obj->entryCount - 1;
      }
      else
      {
        sel = 2;
        count = obj->entryCount - 2;
      }
      {
        struct EntEntity *e = *slot;
        struct EntDesc *d = &e->info->desc;
        d->cb(((u8 *) e) + d->viewOff, &obj->entries[sel], count, 0);
      }
      obj_update_flags_from_child((u8 *)(*slot));
      remaining--;
      slot++;
    }
  }
  if (obj->listB1Start != 0)
  {
    first = obj->listB1Start;
  }
  else if (obj->listB2Start != 0)
  {
    first = obj->listB2Start;
  }
  else
  {
    first = 0;
  }
  if (first > 0)
  {
    u32 remaining;
    slot = &obj->entries[first];
    remaining = obj->listB1Count + obj->listB2Count;
    while (remaining != 0)
    {
      struct EntEntity *e = *slot;
      if ((e->record->kind21 == 1) && ((e->record->flags12 & 8) != 0))
      {
        obj_set_sprite_link((struct FieldObj *)e, 0);
        ((struct Lo3Bits *) (&(*slot)->flags214))->lo3 = 0;
        obj_load_record((struct RecObj *)(*slot)->record, 0, 0, (void (*)(void *, s32))0, 0);
        ((struct RecBits12 *) (&(*slot)->record->flags12))->b12 = 0;
        ((struct RecBits12 *) (&(*slot)->record->flags12))->b3 = 0;
      }
      remaining--;
      slot++;
    }
  }
}

// Updates every entity from the first one of the first non-empty group (P, A, C, B1, B2, E; group D
// is not checked) to the end of obj->entries: advances its motion, calls its class's two update
// methods (+0x68, then +0x70 with the entity list) and updates its state.
void process_obj_entries(struct EntObj *obj)
{
    s32 first;
    u32 remaining;
    struct EntEntity **slot;

    if (obj->listPStart != 0)
        first = obj->listPStart;
    else if (obj->listAStart != 0)
        first = obj->listAStart;
    else if (obj->listCStart != 0)
        first = obj->listCStart;
    else if (obj->listB1Start != 0)
        first = obj->listB1Start;
    else if (obj->listB2Start != 0)
        first = obj->listB2Start;
    else if (obj->listEStart != 0)
        first = obj->listEStart;
    else
        first = 0;

    if (first > 0)
    {
        slot = &obj->entries[first];
        remaining = obj->entryCount - first;
        while (remaining != 0)
        {
            obj_advance_motion((struct FieldObj *)(*slot));
            {
                /* virtual call: the method gets the entity adjusted by viewOff */
                struct EntEntity *ent = *slot;
                struct EntDesc1 *method = &ent->info->desc68;
                method->cb((u8 *)ent + method->viewOff);
            }
            {
                struct EntEntity *ent = *slot;
                struct EntDesc3 *method = &ent->info->desc70;
                method->cb((u8 *)ent + method->viewOff, obj->entries, 0);
            }
            obj_update_state((struct FieldObj *)(*slot));
            remaining--;
            slot++;
        }
    }
}

/* Returns a 2-bit mask of which of the owner's first two entries overlap entry idx in the
 * box sense: bit k is set when entries[k]'s x extent, y extent and depth (with its depthDelta
 * applied) all overlap the subject's. Used as a quick "who is this touching" test. */
u32 obj_collision_mask(struct Obj *owner, u32 idx)
{
    struct Obj *subject;
    struct Obj *other;
    u8 mask;
    s32 k;
    s32 leftS;
    s32 yS;
    s32 depthS;
    s32 leftO;
    s32 yO;
    s32 depthO;
    s32 lo;
    s32 hi;
    u32 fullO;

    subject = owner->entries[idx];
    mask = 0;
    leftS = subject->posX - (subject->boxXSize >> 1);
    yS = subject->posY + subject->boxYOfs;
    depthS = subject->depth;
    if (subject->depthDelta > 0 || (subject->depthDelta < 0 && subject->deltaDir < 0))
        depthS += subject->depthDelta;
    for (k = 0; k < 2; k++)
    {
        other = owner->entries[k];
        fullO = other->boxXSize;
        leftO = other->posX - (fullO >> 1);
        if (leftO < leftS)
        {
            hi = leftO + fullO;
            lo = leftS;
        }
        else
        {
            hi = subject->boxXSize + leftS;
            lo = leftO;
        }
        if (hi - lo <= 0)
            continue;
        yO = other->posY + other->boxYOfs;
        if (yO > yS)
            hi = yS - (yO - other->boxYSize);
        else
            hi = yO - (yS - subject->boxYSize);
        if (hi <= 0)
            continue;
        depthO = other->depth;
        yO = other->depthDelta;
        if (yO > 0 || (yO < 0 && other->deltaDir < 0))
            depthO += yO;
        if (depthO <= depthS)
            hi = depthO + other->boxDepthSize - depthS;
        else
            hi = depthS + subject->boxDepthSize - depthO;
        if (hi < 0)
            continue;
        mask |= 1 << k;
    }
    return mask;
}

extern u8 gUnk_02000100[];

/* A bro's key table (SubObj.table) */
struct BroKeyTable
{
    u8 filler0[4];
    u16 actionKeys; /* the bro's own action button */
    u16 unk6;
};

/* Tests one key condition for a controllable obj (testLevel 2 and up), returns 1 when it holds:
 * 0/1: bro 0x200's / 0x204's action button pressed with neither L nor R held;
 * 2/3: bro 0x200's / 0x204's unk6 key pressed while the other bro's isn't held;
 * 4: Start pressed; 5: only Select pressed, without L or R held;
 * 6: L held and R pressed, or R held and L pressed; 7: L and R both held (gSys keys). */
u8 obj_test_mode(struct Obj *obj, u32 mode)
{
    if (obj->testLevel <= 1)
        return 0;
    if (mode > 7)
        return 0;
    switch (mode)
    {
    case 0:
    {
        struct KeyState *keys = (struct KeyState *)obj->record;
        if ((keys->held & (L_BUTTON | R_BUTTON)) == 0)
        {
            struct BroKeyTable *bro = (struct BroKeyTable *)obj->sub200->table;
            if (keys->pressed & bro->actionKeys)
                return 1;
        }
        break;
    }
    case 1:
    {
        struct KeyState *keys = (struct KeyState *)obj->record;
        if ((keys->held & (L_BUTTON | R_BUTTON)) == 0)
        {
            struct BroKeyTable *bro = (struct BroKeyTable *)obj->sub204->table;
            if (keys->pressed & bro->actionKeys)
                return 1;
        }
        break;
    }
    case 2:
    {
        struct KeyState *keys = (struct KeyState *)obj->record;
        struct BroKeyTable *bro = (struct BroKeyTable *)obj->sub204->table;
        if (keys->held & bro->unk6)
            break;
        bro = (struct BroKeyTable *)obj->sub200->table;
        if (keys->pressed & bro->unk6)
            return 1;
        break;
    }
    case 3:
    {
        struct KeyState *keys = (struct KeyState *)obj->record;
        struct BroKeyTable *bro = (struct BroKeyTable *)obj->sub200->table;
        if (keys->held & bro->unk6)
            break;
        bro = (struct BroKeyTable *)obj->sub204->table;
        if (keys->pressed & bro->unk6)
            return 1;
        break;
    }
    case 4:
        if (((struct KeyState *)obj->record)->pressed & START_BUTTON)
            return 1;
        break;
    case 5:
        /* held & (L | R) == 0 and pressed == Select, read as one word */
        if ((*(u32 *)obj->record & 0xFFFF0300) == 0x40000)
            return 1;
        break;
    case 6:
        /* pressed R with L held */
        if ((*(u32 *)obj->record & 0x01000200) == 0x01000200)
            return 1;
        /* pressed L with R held: the mask 0x02000100 comes through a symbol at that address */
        if ((*(u32 *)obj->record & (u32)gUnk_02000100) == (u32)gUnk_02000100)
            return 1;
        break;
    case 7:
        if ((gSys.keys28 & (L_BUTTON | R_BUTTON)) == (L_BUTTON | R_BUTTON))
            return 1;
        break;
    }
    return 0;
}

/* Advances the button-sequence check (a cheat code: 10 presses) by this frame's key press. Each correct
 * press restarts a 30-frame window (seqTimer); a wrong key or a timeout resets the sequence. Returns 1
 * when the whole sequence was entered in time, else 0. */
u32 obj_sequence_step(struct Obj *obj)
{
    if (gSys.pressed != 0)
    {
        if (gSys.pressed == gInputSequenceKeys[obj->seqIndex])
        {
            obj->seqIndex++;
            if ((u8)obj->seqIndex == 10)
            {
                obj->seqIndex = 0;
                obj->seqTimer = 0xFFFF;
                return 1;
            }
            obj->seqTimer = 0x1E;
        }
        else
        {
            obj->seqIndex = 0;
            obj->seqTimer = 0xFFFF;
        }
    }
    obj->seqTimer--;
    if ((s16)obj->seqTimer <= 0)
    {
        obj->seqIndex = 0;
        obj->seqTimer = 0xFFFF;
    }
    return 0;
}
