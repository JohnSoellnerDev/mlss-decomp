#include "global.h"

struct Obj;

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

/* Obj byte 0x2D8: the partner's room flag (0x1F: with the leader) and facing */
struct PartnerBits
{
    u8 lo5 : 5;
    u8 dir : 3;
} __attribute__((packed));

/* A bro's place in a save slot's field state */
struct SaveBro
{
    u16 room;
    u32 dir : 3;
    u32 rest2 : 13;
    s16 x;
    s16 y;
    s16 z;
    s16 h;
};

/* The field state a save slot keeps (save slot + 4, see obj_fill_sprite_entry) */
struct SaveField
{
    u32 bitF8 : 1;
    u32 bit208_0 : 1;
    u32 bit208_1 : 1;
    u32 bit208_2 : 1;
    u32 bit208_3 : 1;
    u32 bit208_4 : 1;
    u32 hi26B : 3;
    u32 unk9 : 1;
    u32 mid246 : 3;
    u32 midFA : 5;
    u32 bit208_6 : 1;
    u32 bit208_7 : 1;
    u32 keys : 10;
    u32 unk30 : 2;
    struct SaveBro bros[2];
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

struct Desc
{
    u8 filler0[0xC];
    s32 posX;
    s32 posY;
    s32 tag;
    s32 unk18;
    u8 filler1C[0x54 - 0x1C];
    u8 unk54;
};

extern struct SysRam gSys;
extern const u16 gInputSequenceKeys[];
u8 *bank_data_5bit(u16 bank, u8 *out);
// Finds or allocates OBJ palette slots for palette `palId` (bank in its top nibble, else `bank`)
// and copies it into the palette buffer unless `noCopy`; `slot` -1 takes any free slot.
// Writes the mask of the slots used to *slotMask.
void find_or_alloc_obj_slots(u32 bank, u32 palId, u32 skipMatch, u32 noCopy, u32 flag, u32 *slotMask, s32 slot);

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

void obj_set_sprite_link(void *ent, u32 zero);
void obj_load_record(void *rec, u32 a, s32 b, u32 c, u32 d);
void obj_update_flags_from_child(void *ent);

struct Bits8
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
} __attribute__((packed));

struct Word22C
{
    u32 lo : 10;
    u32 id : 12;
    u32 hi : 10;
};

struct SceneItem
{
    u8 filler0[0x54];
    u8 index54;
    u8 filler55[0x20C - 0x55];
    struct Bits8 bits20C;
    u8 filler20D[0x20F - 0x20D];
    struct Bits8 bits20F;
    struct Bits8 bits210;
    u8 filler211[0x22C - 0x211];
    struct Word22C bits22C;
    u8 filler230[0x239 - 0x230];
    u8 mode239;
    u8 filler23A[0x338 - 0x23A];
    struct EntClass *info;
    u8 flags33C;
    u8 filler33D[0x344 - 0x33D];
    struct SceneItem *child;
    u8 filler348[0x352 - 0x348];
    struct Bits8 bits352;
    u8 filler353[0x368 - 0x353];
    u32 ptr368;
};

struct SceneSlot
{
    u8 data[0x18];
};

struct SceneObj
{
    u8 filler0[0x1C];
    u8 *unk1C;
    u8 filler20[0x28 - 0x20];
    struct SceneItem *entries[0x20];
    u32 slotsA8[8];
    u32 unkC8;
    u32 unkCC;
    u8 filler0D0[0xFB - 0xD0];
    u8 flagsFB;
    u8 filler0FC[0x10B - 0xFC];
    u8 entryCount;
    u8 filler10C[0x10E - 0x10C];
    u8 first1;
    u8 count1;
    u8 first2;
    u8 count2;
    u8 first3;
    u8 count3;
    u8 first4;
    u8 count4;
    u8 first5;
    u8 count5;
    u8 first6;
    u8 count6;
    u8 first7;
    u8 count7;
    u8 hint11C;
    u8 sum11D;
    u8 filler11E[0x208 - 0x11E];
    u8 flags208;
    u8 filler209[0x20C - 0x209];
    struct SceneSlot slots20C[2];
    u8 filler23C[0x314 - 0x23C];
    void *child314;
};

extern u8 *gUnk_03000FC0;
extern const u8 gHeapTagItemKind0[];
extern const u8 gHeapTagItemKind1[];
extern const u8 gHeapTagItemKind2[];
extern const u8 gSceneObjKind3Tag[];
extern const u8 gSceneObjKind4Tag[];
extern const u8 gSceneObjKind5Tag[];
extern const u8 gSceneObjKind6Tag[];
extern const u8 gSceneObjKind7Tag[];
extern const u8 gSceneObjItemTag[];

void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
u32 object_def_mode(u16 bank, u8 index);
u8 bank_byte1_high(u16 bank, u8 *out);
void *obj_init_defaults(void *rec, u32 def, u32 i);
void *obj_init(void *rec, u32 def, u32 i);
void *obj_init_with_child(void *rec, u32 def, u32 i);
void *obj_init_flags(void *rec, u32 def, u32 i);
void *obj_init_state(void *rec, u32 def, u32 i);
void obj_set_motion_params(void *item, u32 a, u32 b, u32 c, u32 d);
u8 test_flag(u8 *table, u8 *tableB, u16 id);
u32 set_low3_bits(void *h, u32 idx);

NONMATCH("asm/code_08025650/obj_update_entities.s", void obj_update_entities(struct EntObj *obj))
{
  struct Lo3Bits
  {
    u8 lo3 : 3;
    u8 rest : 5;
  };
  struct RecBits12
  {
    u8 b0 : 1;
    u8 b12 : 2;
    u8 b3 : 1;
    u8 rest : 4;
  };
  s32 first;
  if (obj->listPStart != 0)
  {
    struct EntEntity **slot = &obj->entries[obj->listPStart];
    u32 remaining = obj->listPCount;
    while (remaining != 0)
    {
      if ((obj->flags209 & 1) == 0)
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
          d->cb(((u8 *) e) + d->viewOff, &obj->entries[((struct Bits8 *) (&obj->flags208))->b2 ^ 1], 1, 0);
        }
      }
      {
        struct EntEntity *e = *slot;
        struct EntDesc *d = &e->info->desc;
        d->cb(((u8 *) e) + d->viewOff, &obj->entries[2], obj->entryCount - 2, 0);
      }
      if (obj->listCStart)
      {
        remaining--;
      }
      else
      {
        remaining--;
      }
    }

    slot++;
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
      obj_update_flags_from_child(*slot);
      remaining--;
      slot++;
    }

  }
  if (obj->listB1Start != 0)
  {
    first = obj->listB1Start;
  }
  else
    if (obj->listB2Start != 0)
  {
    first = obj->listB2Start;
  }
  else
  {
    first = 0;
  }
  if (first > 0)
  {
    struct EntEntity **slot = &obj->entries[first];
    u32 remaining = obj->listB1Count + obj->listB2Count;
    while (remaining != 0)
    {
      struct EntEntity *e = *slot;
      if ((e->record->kind21 == 1) && ((e->record->flags12 & 8) != 0))
      {
        obj_set_sprite_link(e, 0);
        ((struct Lo3Bits *) (&(*slot)->flags214))->lo3 = 0;
        obj_load_record((*slot)->record, 0, 0, 0, 0);
        ((struct RecBits12 *) (&(*slot)->record->flags12))->b12 = 0;
        ((struct RecBits12 *) (&(*slot)->record->flags12))->b3 = 0;
      }
      remaining--;
      slot++;
    }

  }
}
END_NONMATCH

void obj_advance_motion(void *sub);
void obj_update_state(void *obj);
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
            obj_advance_motion(*slot);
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
            obj_update_state(*slot);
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

/* obj->record as read by obj_test_mode: the keys of the frame */
struct KeyState
{
    u16 held;
    u16 pressed; /* newly pressed this frame */
};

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
u32 obj_test_mode(struct Obj *obj, u32 mode)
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

extern u32 gUnk_03000FFC;
extern u32 gUnk_03000D40;
extern u16 gUnk_03000D3C;
NONMATCH("asm/code_08025650/obj_fill_sprite_entry.s", void obj_fill_sprite_entry(struct Obj *obj))
{
    u8 *base = (u8 *)gUnk_03000FFC + (((gUnk_03000D40 << 0x1C) >> 0x1E) * 0x6F8 + 0x10);
    struct SaveField *field = (struct SaveField *)(base + 4);
    struct SaveBro *lead;
    struct SaveBro *partner;

    field->bitF8 = obj->bitF8_6;
    field->bit208_0 = obj->bit208_0;
    field->bit208_1 = obj->bit208_1;
    field->bit208_2 = obj->bit208_2;
    field->bit208_3 = obj->bit208_3;
    field->bit208_4 = obj->bit208_4;
    field->hi26B = obj->unk26B >> 5;
    field->mid246 = (obj->unk246 & 0x1C) >> 2;
    field->midFA = obj->mid5FA;
    field->bit208_6 = obj->bit208_6;
    field->bit208_7 = obj->bit208_7;
    field->keys = gUnk_03000D3C;

    lead = &field->bros[obj->bit208_2];
    lead->room = obj->room;
    lead->dir = obj->sub200->dir;
    lead->x = obj->sub200->x / 0x100;
    lead->y = obj->sub200->y / 0x100;
    lead->z = obj->sub200->z / 0x100;
    lead->h = obj->sub200->h / 0x100;

    partner = &field->bros[obj->bit208_2 ^ 1];
    if (obj->partnerLo5 == 0x1F)
    {
        partner->room = obj->room;
        partner->dir = obj->sub204->dir;
        partner->x = obj->sub204->x / 0x100;
        partner->y = obj->sub204->y / 0x100;
        partner->z = obj->sub204->z / 0x100;
        partner->h = obj->sub204->h / 0x100;
    }
    else
    {
        partner->room = obj->unk2DA;
        partner->dir = obj->partnerDir;
        partner->x = obj->unk2DC / 0x100;
        partner->y = obj->unk2E0 / 0x100;
        partner->z = obj->unk2E4 / 0x100;
        partner->h = obj->unk2E8 / 0x100;
    }
}
END_NONMATCH

/*
 * Looks for the map hit block that the descriptor's point (posX, posY, in pixels) is on, among the object's hit
 * entries. Entries marked blocked are skipped, and so are non-solid entries unless desc->unk54 is 1. A point
 * inside the block's inner box returns its index; a point in the margin around it (8 pixels further out) returns
 * the index with 0x80 set. Returns -1 when no block is hit.
 */
u32 obj_find_hit_entry(struct Obj *obj, struct Desc *desc)
{
    struct HitEntry *e;
    s32 i;
    s32 t;
    u16 px;
    u16 py;
    s16 tag;
    s32 left;
    s32 right;
    s32 top;
    s32 bottom;

    if (obj->entryCount != 0)
    {
        e = obj->hits;
        t = desc->posX;
        if (t < 0)
            t += 0xFF;
        px = t >> 8;
        t = desc->posY;
        if (t < 0)
            t += 0xFF;
        py = t >> 8;
        t = desc->tag;
        if (t < 0)
            t += 0x7FF;
        tag = t >> 11;
        for (i = 0; i < obj->entryCount; e++, i++)
        {
            if (e->flags.blocked)
                continue;
            if (desc->unk18 != 0)
                continue;
            if (tag != e->tag)
                continue;
            if (desc->unk54 != 1 && !e->flags.solid)
                continue;
            left = e->gx << 4;
            right = left + 0xF;
            top = e->gy << 4;
            bottom = top + 0xF;
            left += 4;
            right -= 4;
            top += 7;
            if ((s16)px >= left && (s16)px <= right && (s16)py >= top && (s16)py <= bottom)
                return i;
            left -= 8;
            right += 8;
            top -= 8;
            bottom += 8;
            if ((s16)px >= left && (s16)px <= right && (s16)py >= top && (s16)py <= bottom)
                return i | 0x80;
        }
    }
    return -1;
}

struct DescRecord
{
    u8 filler0[0xE];
    u16 unkE;
    u8 filler10[0x12 - 0x10];
    u8 flags12;
    u8 filler13[0x1F - 0x13];
    u8 flags1F;
    u8 filler20[0x23 - 0x20];
    u8 order23;
};

struct DescFlags12
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct DescFlags1F
{
    u8 mode : 2;
    u8 rest : 6;
};

struct DescSlot
{
    struct DescRecord *rec;
    s16 x;
    s16 y;
};

struct DescHolder
{
    u8 filler0[0x25C];
    struct DescSlot slots[4];
};

// u8 stack argument the original passes unpromoted (ldrb on the stack slot)
typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));

extern u8 gSlotByCount[];
void obj_queue_update(void *sprite);
void set_slot_value(s32 slot, s32 value);

/* Shows a description entry for `count` (1-4) of obj: uses the holder slot whose record has flags12 bit 5 set,
 * or else the one with the highest draw order (order23). It loads record count - 1 into that slot, places it at
 * (x, y - z - h) in 1/256 units, and plays the entry's sound when flagArg is set. */
void obj_draw_desc_entries(struct Obj *obj, s32 x, s32 y, s32 z, s32 h, s32 count, ByteArg unused, ByteArg flagArg)
{
    struct DescSlot *slot;
    s32 i;
    s32 bestOrder;
    s32 recordId;
    u8 playSound;
    playSound = flagArg.value;

    if (count == 0)
        return;
    slot = NULL;
    recordId = count - 1;
    for (i = 0; i < 4; i++)
    {
        if (((struct DescHolder *)obj->unk1C)->slots[i].rec->flags12 & 0x20)
        {
            slot = &((struct DescHolder *)obj->unk1C)->slots[i];
            break;
        }
    }
    if (slot == NULL)
    {
        bestOrder = -1;
        for (i = 0; i < 4; i++)
        {
            if (((struct DescHolder *)obj->unk1C)->slots[i].rec->order23 > bestOrder)
            {
                slot = &((struct DescHolder *)obj->unk1C)->slots[i];
                bestOrder = ((struct DescHolder *)obj->unk1C)->slots[i].rec->order23;
            }
        }
    }
    x /= 256;
    y = (y - z - h) / 256;
    obj_load_record(slot->rec, recordId, 0, 0, 0);
    obj_queue_update(slot->rec);
    ((struct DescFlags12 *)&slot->rec->flags12)->mode = 2;
    slot->rec->unkE = 0x800 - y;
    ((struct DescFlags1F *)&slot->rec->flags1F)->mode = 1;
    slot->x = x;
    slot->y = y;
    if (playSound)
        set_slot_value(gSlotByCount[count], -1);
}

extern u8 gItemTable[];
extern u8 gStringTable12[];
extern u8 *gPrefixPtr;
void refresh_bg_layer(u32 arg);

struct FcBits
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
};

// Writes the "got an item" message for a block's drop into the text buffer (obj->unk1C + 0x27C):
// the prefix string, then the drop's name in the current language (kinds 4-11: the item's name
// from gItemTable; kinds 12 and up: an entry of gStringTable12; kinds 0-3 have no message), then
// the control codes FF 0C 1E FF 0A. The name's first string is skipped; its second is copied.
// Sets unkFC bit 1 to flag and starts the message timer (unk10A) at 20.
void obj_build_message(struct Obj *obj, u32 unused, u32 kind, u32 id, u32 flag)
{
    u8 *name = 0;
    u8 *entry;
    u32 offset;
    u32 table;
    u8 *dst;
    u8 *prefix;
    u8 ch;

    if ((u32)(kind - 4) <= 7)
    {
        // gItemTable: 16 bytes per item, its name table at +0xC.
        offset = id << 4;
        table = (u32)gItemTable;
        table += 0xC;
    }
    else
    {
        if ((s32)kind <= 11)
            goto check;
        // gStringTable12: 12 bytes per entry, its name table first.
        offset = id << 1;
        offset += id;
        offset <<= 2;
        table = (u32)gStringTable12;
    }
    entry = (u8 *)(offset + table);
    {
        u32 lang = gSys.lang8C0;
        u32 *names = *(u32 **)entry;
        name = *(u8 **)names[lang];
    }
check:
    if (name != 0)
    {
        refresh_bg_layer(obj->unk31C);
        dst = obj->unk1C + 0x27C;
        prefix = gPrefixPtr;
        ch = *prefix;
        if (ch != 0)
        {
            do
            {
                *dst = ch;
                prefix++;
                dst++;
                ch = *prefix;
            } while (ch != 0);
        }
        while (*name != 0)
        {
            name++;
        }
        name++;
        while (*name != 0)
        {
            *dst++ = *name++;
        }
        *dst++ = 0xFF;
        *dst++ = 0xC;
        *dst++ = 0x1E;
        *dst++ = 0xFF;
        *dst = 0xA;
        dst[1] = 0;
        ((struct FcBits *)&obj->unkFC)->b1 = flag;
        obj->unk10A = 0x14;
    }
}

// Loads the object's palettes into OBJ palette slots: every palette id in the bank's list
// (any free slot), then a variant palette for unk246 kinds 0x10 and 4 into slot 12, and the
// shared palettes 0x8003, 0x8000 and 0x8001 into slots 13-15.
void obj_load_resources(struct Obj *obj, u16 id)
{
    u32 slotMask;
    u8 *palId;
    s32 i;
    u32 kind;

    palId = obj->resList = bank_data_5bit(id, &obj->resCount);
    for (i = 0; i < obj->resCount; i++, palId += 2)
    {
        find_or_alloc_obj_slots(0, *(u16 *)palId, 0, 0, 0, &slotMask, -1);
    }
    kind = obj->unk246 & 0x1C;
    if (kind == 0x10)
    {
        find_or_alloc_obj_slots(0, 0x1003, 0, 0, 0, &slotMask, 0xC);
    }
    else if (kind == 4)
    {
        find_or_alloc_obj_slots(0, 0x1004, 0, 0, 0, &slotMask, 0xC);
    }
    find_or_alloc_obj_slots(0, 0x8003, 0, 0, 0, &slotMask, 0xD);
    find_or_alloc_obj_slots(0, 0x8000, 0, 0, 0, &slotMask, 0xE);
    find_or_alloc_obj_slots(0, 0x8001, 0, 0, 0, &slotMask, 0xF);
}

void *create_obj_de4(u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);
void attached_sprite_obj_setup_sprite(u32 slot);
/* Sets up the scene object's sprites: creates its 4 sprite records, then runs each entry's view
 * callback, the active bro first, then the other bro, then the rest of the entries. Finally it
 * sets up the 8 attached sprites. */
void sprites_obj_setup_sprites(struct SceneObj *obj)
{
    void *sprite;
    s32 i;

    for (i = 0; i < 4; i++)
    {
        sprite = create_obj_de4(0, 0x8009, 1, -1, -1, -1, -1);
        *(void **)(obj->unk1C + 0x25C + i * 8) = sprite;
        obj_load_record(sprite, 0, -1, 0, 0);
    }

    {
        struct SceneItem *active = obj->entries[((struct Bits8 *)&obj->flags208)->b2];
        struct EntDesc10 *desc = &active->info->desc10;
        desc->cb((u8 *)active + desc->viewOff, obj->unkC8, obj->unkCC, obj->child314);
    }
    {
        u32 other = ((struct Bits8 *)&obj->flags208)->b2;
        struct SceneItem *e;

        other ^= 1;
        e = obj->entries[other];
        if (e != 0)
        {
            struct EntDesc10 *desc = &e->info->desc10;
            desc->cb((u8 *)e + desc->viewOff, obj->unkC8, obj->unkCC, obj->child314);
        }
    }
    for (i = 2; i < obj->entryCount; i++)
    {
        struct SceneItem *entry = obj->entries[i];
        struct EntDesc10 *desc = &entry->info->desc10;
        desc->cb((u8 *)entry + desc->viewOff, obj->unkC8, obj->unkCC, obj->child314);
    }
    for (i = 0; i < 8; i++)
        attached_sprite_obj_setup_sprite(obj->slotsA8[i]);
}

// Creates the scene's entries from object definition `def`. Kind 0 are the bros (entries
// 0 and 1, each with its slot in slots20C); kinds 1-7 are allocated by kind, and since
// the definition lists each kind together, first<k>/count<k> record where each kind's
// run starts and how long it is. Then marks the leading bro (flags208 bit 2), notes the
// first entry of kinds 1-3 and their total, and allocates the 8 slot objects.
void build_scene_children(struct SceneObj *obj, u32 def)
{
    s32 index;
    s32 slot;
    u8 kind;
    u32 firstTarget;
    struct SceneItem *entry;

    bank_byte1_high(def, &obj->entryCount);
    obj->first1 = 0;
    obj->count1 = 0;
    obj->first3 = 0;
    obj->count3 = 0;
    obj->first7 = 0;
    obj->count7 = 0;
    obj->first5 = 0;
    obj->count5 = 0;
    obj->first4 = 0;
    obj->count4 = 0;
    obj->first6 = 0;
    obj->count6 = 0;
    obj->first2 = 0;
    obj->count2 = 0;

    for (index = 0; index < obj->entryCount; index++)
    {
        kind = object_def_mode(def, index);
        switch (kind)
        {
        case 0:
            entry = obj_init_defaults(heap_alloc2(0x38C, 1, gHeapTagItemKind0, 1), def, index);
            if (obj->flagsFB & 4)
                obj_set_motion_params(entry, 0x100, 0x100, 0xD2, 0xD);
            else
                obj_set_motion_params(entry, 0x200, 0x200, 0x52C, 0x75);
            entry->ptr368 = (u32)&obj->slots20C[index];
            obj->entries[index] = entry;
            break;
        case 1:
            obj->entries[index] = obj_init(heap_alloc2(0x33C, 1, gHeapTagItemKind1, 1), def, index);
            if (obj->first1 == 0)
                obj->first1 = index;
            obj->count1++;
            break;
        case 2:
            obj->entries[index] = obj_init(heap_alloc2(0x33C, 1, gHeapTagItemKind2, 1), def, index);
            if (obj->first2 == 0)
                obj->first2 = index;
            obj->count2++;
            break;
        case 3:
            obj->entries[index] = obj_init_with_child(heap_alloc2(0x348, 1, gSceneObjKind3Tag, 1), def, index);
            if (obj->entries[index]->child != 0)
                obj->entries[index]->child->index54 = index;
            if (obj->first3 == 0)
                obj->first3 = index;
            obj->count3++;
            break;
        case 4:
            obj->entries[index] = obj_init(heap_alloc2(0x33C, 1, gSceneObjKind4Tag, 1), def, index);
            if (obj->first4 == 0)
                obj->first4 = index;
            obj->count4++;
            break;
        case 5:
            entry = obj_init(heap_alloc2(0x33C, 1, gSceneObjKind5Tag, 1), def, index);
            // Its story flag (0x1160 + id) set: start with these bits cleared.
            if (test_flag(gUnk_03000FC0 + 0x38C, 0, entry->bits22C.id + 0x1160) == 1)
            {
                entry->bits20C.b0 = 0;
                entry->bits20F.b1 = 0;
            }
            entry->bits210.b5 = 1;
            obj->entries[index] = entry;
            if (obj->first5 == 0)
                obj->first5 = index;
            obj->count5++;
            break;
        case 6:
            obj->entries[index] = obj_init_flags(heap_alloc2(0x33C, 1, gSceneObjKind6Tag, 1), def, index);
            if (obj->first6 == 0)
                obj->first6 = index;
            obj->count6++;
            break;
        case 7:
            obj->entries[index] = obj_init_state(heap_alloc2(0x350, 1, gSceneObjKind7Tag, 1), def, index);
            if (obj->first7 == 0)
                obj->first7 = index;
            obj->count7++;
            break;
        default:
            obj->entries[index] = 0;
            break;
        }
        obj->entries[index]->bits210.b4 = obj->entries[index]->bits20C.b5;
        obj->entries[index]->mode239 = 0x10 >> ((struct Bits8 *)&obj->flagsFB)->b2;
        obj->entries[index]->index54 = index;
    }

    obj->entries[((struct Bits8 *)&obj->flags208)->b2]->bits352.b7 = 1;
    firstTarget = obj->first1;
    if (firstTarget == 0)
    {
        firstTarget = obj->first2;
        if (firstTarget == 0)
            firstTarget = obj->first3;
    }
    obj->hint11C = firstTarget;
    obj->sum11D = obj->count1 + obj->count2 + obj->count3;

    for (slot = 0; slot < 8; slot++)
        obj->slotsA8[slot] = set_low3_bits(heap_alloc2(0x4C, 1, gSceneObjItemTag, 1), slot);
}


extern const u8 gTagSblk[];
void *obj_init_from_entry(void *rec, u8 *entry, u16 blockId, s32 a, s32 b);
/*
 * Fills the object's entries from its block table: the header holds the block count, the first
 * block id and the offset back to the 8-byte block entries. Object blocks (type 0, 0x20 or 0x40,
 * with or without 0x10) each become a sub-object in entries[]; hit blocks (0xA0 and 0xC0, solid
 * unless 0xA0) go in hits[], blocked while their story flag (0x1360 + block id) is set.
 */
void build_object_table(struct Obj *obj)
{
    u8 *header;
    u8 *block;
    u16 blockId;
    s32 count;
    s32 i;
    u8 type;
    struct SceneItem *item;
    u32 tag;

    header = obj->blockTable;
    blockId = (header[2] << 8) | header[1];
    count = header[0];
    block = header - ((header[4] << 8) | header[3]);
    obj->entryCount = 0;
    for (i = 0; i < count; i++, blockId++, block += 8)
    {
        type = block[0];
        switch (type & ~0x10)
        {
        case 0:
        case 0x20:
        case 0x40:
            item = obj_init_from_entry(heap_alloc2(0x350, 1, gTagSblk, 1), block, blockId, -1, -1);
            if ((type & 0x10) && (item->flags33C & 1))
                item->bits20F.b1 = 0;
            item->index54 = obj->entryTotal;
            obj->entries[obj->entryTotal] = (struct Obj *)item;
            if (obj->cntF == 0)
                obj->cntF = obj->entryTotal;
            obj->cntG++;
            obj->entryTotal++;
            break;
        case 0xA0:
        case 0xC0:
            obj->hits[obj->entryCount].flags.solid = (type != 0xA0);
            obj->hits[obj->entryCount].flags.blocked = test_flag(gUnk_03000FC0 + 0x38C, 0, blockId + 0x1360);
            obj->hits[obj->entryCount].gx = block[1];
            obj->hits[obj->entryCount].gy = block[2];
            obj->hits[obj->entryCount].tag = tag = (block[3] & 0x7F) + ((((block[5] & 0x20) ? 0xFFFFFFE0 : 0) | (u8)(block[5] >> 1)) >> 3);
            obj->hits[obj->entryCount].blockId = blockId;
            obj->hits[obj->entryCount].def = block;
            obj->entryCount++;
            break;
        }
    }
}
