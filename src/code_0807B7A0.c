#include "global.h"

struct SpriteLink
{
    u8 filler0[0xA];
    u8 flags;
    u8 filler0C[0x30 - 0xB];
    struct SpriteLink *next;
};

struct SpriteEntry
{
    u16 posX;
    u16 posY;
    u8 filler4[4];
    struct SpriteLink link8;
    u8 filler3C[0x7E - 0x3C];
    u8 state;
    u8 filler7F[0x12D - 0x7F];
    u8 type;
};

struct SpriteNode
{
    struct SpriteNode *next;
    void (*callback)(void *);
    struct SpriteEntry *entry;
    void *buffer; /* sprite table key (tbl << 12 | index), as find_entry_code returns it */
    u16 timer;
};

struct SpriteInfo
{
    u8 unk0;
    u8 unk1;
};

struct PoolRecord
{
    u8 filler0[4];
    u16 unk4;
    u16 unk6;
    u16 unk8;
    u16 unkA;
    u16 unkC;
    u8 filler0E[0x11 - 0x0E];
    u8 flags11;
    u8 flags12;
    u8 flags13;
    u16 mask14;
    u8 filler16[0x1C - 0x16];
    u16 half1C;
    u8 filler1E;
    u8 flags1F;
    u8 unk20;
    u8 filler21[0x29 - 0x21];
    u8 flags29;
    u8 filler2A[0x5C - 0x2A];
    u32 unk5C;
    u32 unk60;
};
struct ChildBits
{
    u8 f0 : 2;
    u8 f2 : 2;
    u8 f4 : 2;
    u8 f6 : 2;
};

struct PoolFlags
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct PoolBits76
{
    u8 filler0[0x76];
    u8 bit0 : 1;
    u8 busy : 2;
    u8 rest : 5;
};

struct PoolBits77
{
    u8 filler0[0x77];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct RecFlags11
{
    u8 lo2 : 2;
    u8 mid2 : 2;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
};

struct RecFlags12
{
    u8 lo4 : 4;
    u8 b4 : 1;
    u8 hi3 : 3;
};

struct RecFlags13
{
    u8 lo2 : 2;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 rest : 4;
};

struct RecFlags29
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
};

struct PoolObj
{
    struct PoolObj *next; /* in gWorld->list78, the live objects */
    void *unk4;           /* partner object pointing back here; both links are cleared on release */
    struct PoolRecord *record;
    void *buffer;         /* chain of struct SpriteNode, given back on release */
    s32 unk10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x28 - 0x1C];
    struct PoolObj *ring;    /* owner (obj_spawn's tmpl); the owner's own object sits at ring + 8 */
    u32 unk2C;
    struct PoolObj *sibling; /* next object of the same owner, chained from the owner's object */
    u32 oamStart;
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler44[0x4C - 0x44];
    u32 unk4C;
    u8 filler50[0x54 - 0x50];
    u32 unk54;
    u8 filler58[0x68 - 0x58];
    u32 link68; /* callback run with the object when it is released (0: none) */
    u32 unk6C;
    u8 filler70[0x76 - 0x70];
    u8 flags76;
    u8 filler77;
    u8 frame78;
    u8 flags79; /* 8: released together with its owner's object */
    u8 filler7A[0x7C - 0x7A];
    u16 unk7C;
    u8 filler7E[0x90 - 0x7E];
    u16 unk90;
    u8 filler92[0x9C - 0x92];
    u32 unk9C;
    u32 unkA0;
    u32 unkA4;
    u32 unkA8;
    u8 fillerAC[0xC5 - 0xAC];
    u8 unkC5; /* height of its top above posZ (s8): number popups and markers are raised by it */
    u8 fillerC6;
    s8 biasX;
    u16 unkC8;   /* unkC8-unkCC: copied from the owner's object by obj_spawn */
    u16 unkCA;
    u8 unkCC : 7;
    u8 bitCC7 : 1;
    u8 fillerCD[0xD0 - 0xCD];
};

extern u8 *gWorkBuf;
extern u8 *gMemRoutines;

/* gWorkBuf + OBJ_POOL_OFFSET: the pool of OBJ_POOL_COUNT struct PoolObj slots obj_spawn takes from */
#define OBJ_POOL_OFFSET 0x1000
#define OBJ_POOL_COUNT 16

/* gWorkBuf + OBJ_FIXED_OFFSET: the 8 struct PoolObj slots scripts take by number (OBJ_FIXED_FIRST to
   OBJ_FIXED_LAST), right before the spawn pool */
#define OBJ_FIXED_OFFSET 0x980
#define OBJ_FIXED_FIRST 8
#define OBJ_FIXED_LAST 15

/* struct PoolFlags.mode of a pool object */
#define OBJ_MODE_FREE 0
#define OBJ_MODE_SPAWNED 2 /* taken by obj_spawn */
#define OBJ_MODE_FIXED 3   /* a fixed slot taken by pool_slot_init */

/* pool_slot_init's height that leaves the object's height at 0 */
#define OBJ_HEIGHT_NONE 0xFFFFFF00

struct SpriteEnt
{
    u8 filler0[0x12];
    u8 flags12;
    u8 flags13;
    u16 mask14;
    u16 unk16;
    u8 filler18[0x1C - 0x18];
    u16 half1C;
    u8 byte1E;
    u8 filler1F[0x54 - 0x1F];
    u32 ptr54;
    u8 filler58[0x68 - 0x58];
    struct SpriteEnt *next68;
};

struct ModelCtx
{
    u8 filler0[0xC];
    u16 slotTab[(0x30 - 0xC) / 2];
    struct SpriteEnt *list30;
    u32 unk34;
    u32 unk38;
};

extern struct ModelCtx *gModelCtx;

struct DrawChild
{
    struct DrawChild *next;
    s32 x;
    s32 y;
    s32 z;
    u8 filler10[0x1B - 0x10];
    u8 flags;
};

struct DrawNode
{
    struct DrawNode *next;
    struct PoolObj *obj;
    struct DrawChild *child;
    u8 bits;
};

/* struct DrawNode.bits */
struct DrawNodeBits
{
    u8 layer : 5; /* OAM layer it was drawn on, 0: drawn without one */
    u8 rest : 3;
};

/* struct DrawChild.flags */
struct DrawChildFlags
{
    u8 lo4 : 4;
    u8 prio : 2;   /* OBJ priority */
    u8 mirror : 1;
    u8 hide : 1;
};

/* struct SpriteWorld.oamRow */
struct OamRowBits
{
    u8 layer : 5;
    u8 rest : 3;
};

struct SpriteWorld
{
    u8 unk0[4];
    u8 counter4; /* live entries whose state & 6 is 2 (release_object) */
    u8 counter5; /* live entries whose state & 6 is 4 */
    u8 unk6;
    u8 oamRow;
    u8 unk8[0xA - 8];
    u8 unkA;
    u8 unkB[0xD - 0xB];
    u8 unkD;
    u8 unkE[0x12 - 0xE];
    u16 unk12;
          u16 unk14; /* bit i set: sprite slot i is taken (alloc_slot_for_node) */
      u16 scrollX;
    u16 scrollY;
    u8 unk1A[0x1C - 0x1A];
    struct SpriteInfo *info;
    u8 unk20[0x3C - 0x20];
    struct SpriteNode *freeNodes;
    u8 unk40[0x44 - 0x40];
    struct SpriteNode *spriteList;
    u8 unk48[0x4C - 0x48];
    struct SpriteNode *list4C;
    u8 unk50[0x58 - 0x50];
    struct SlotHead *slots[8];
    struct PoolObj *list78;
    u8 unk7C[0x1C0 - 0x7C];
    u32 frames[8];
    u8 unk1E0[0x220 - 0x1E0];
    struct SpriteEnt *slot220;
    struct SpriteEnt *slot224;
    u8 unk228[0x238 - 0x228];
    struct DrawNode *nodeFree;
    struct DrawNode *nodeUsed;
    u8 unk240[0x244 - 0x240];
    void *resource244;
    struct SlotTable *table248;
    s32 *camera;
};

struct SlotMove
{
    u8 filler0[0x24];
    u16 dx;
    u16 dy;
};

struct SlotHead
{
    u8 filler0[0xF0];
    struct SlotMove *move;
};

struct StateBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 kind : 3;
    u8 top : 2;
};

struct SlotTable
{
    u8 filler0[0x2C];
    u8 *records;
};

struct MaskEntry
{
    u8 filler0[0x14];
    u16 mask;
};

struct Bit0Byte
{
    u8 bit0 : 1;
    u8 rest : 7;
};

struct SpriteFlags12
{
    u8 bit0 : 1;
    u8 mid : 2;
    u8 rest3 : 2;
    u8 bit5 : 1;
    u8 top : 2;
};

struct SpriteFlags13
{
    u8 lo2 : 2;
    u8 rest : 6;
};

extern struct SpriteWorld *gWorld;
extern const u8 gRomMotionTable[];

void heap_free(void *p);
void obj_release_node(void *node);
void obj_list_remove(void *node);
void set_state_word_1780(void *resource, u32 value);
void sprite_entry_update(struct SpriteEnt *ent);
void alloc_slot_for_node(struct SpriteNode *task);
void setup_obj_10bc(void *rec, u32 a, u32 group, u32 b, s32 c, s32 d, s32 e, s32 f);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
u32 block_flag_byte(void *obj);
void oam_list_rows_a(u32 list, u32 count, u32 layer);
void oam_list_rows_b(u32 list, u32 count);
void offset_three_words(void *camera, s32 *a, s32 *b, s32 *c, u32 hide);
void oam_place_points(u32 *cursor, u32 count, s32 x, s32 y, u32 extra, u32 attr0Or, u32 mirror);
u32 sprite_alloc(void *ctx, u32 a, u32 b, u32 c, u32 d, u32 e);
void obj_bind_slots(struct PoolRecord *rec);
void obj_release_slots(void *rec);
void list_remove_active(void *node);
u32 sprite_node_release(u32 p);
void sprite_update_cd0(void *sprite);
void list_push_active(void *obj);
u32 find_entry_code(struct SlotTable *tbl, u32 v);
u32 place_part_in_slot(s32 slot, s32 mode, s32 a2, s32 a3, s32 s0, s32 s4, s32 s8);
void menu_entry_refresh(void *entry, u32 idx, u32 arg);
struct PoolObj *obj_spawn(struct PoolObj *tmpl, u32 flags, s32 x, s32 y, s32 z, u32 vis, u32 extra);

/* Walks the world's sprite list. Each node counts its timer down: when it reaches 0 (or goes negative
   with flag 8 set in the entry's link flags), the entry is released, the node's buffer is freed and its
   callback cleared. Otherwise the entry is parked at (0x78, 0x50), and if flag 0x20 is set it is updated
   and the node's callback runs. */
void update_sprite_list(void)
{
    s32 visible;
    struct SpriteNode *node = gWorld->spriteList;
    struct SpriteEntry *entry;
    u32 linkFlags;

    if (node != NULL)
    {
        do
        {
            s16 timer;
            entry = node->entry;
            timer = --node->timer;

            if (timer == 0)
            {
                goto release;
            }
            linkFlags = entry->link8.flags;
            if (timer < 0 && (8 & linkFlags))
            {
                goto release;
            }
            entry->posX = 0x78;
            entry->posY = 0x50;
            visible = 0x20;
            visible &= linkFlags;
            if (visible)
            {
                sprite_entry_update((struct SpriteEnt *)entry);
                node->callback(node);
            }
            goto next;

        release:
            obj_release_node(entry);
            if (node->buffer != NULL)
            {
                heap_free(node->buffer);
            }
            node->callback = NULL;

        next:
            node = node->next;
        } while (node != NULL);
    }
}

/* gParty: two 0x3C-byte member records. */
struct PartyMember
{
    u8 filler0[0x28];
    u16 unk28;
    u8 filler2A[0x3C - 0x2A];
};

struct Party
{
    struct PartyMember members[2];
};

extern u8 *gParty;
extern u8 gPartTemplates[];
extern u16 gPartSetupA[];
extern u16 gPartSetupB[];
extern u8 gLevelExpTable[];

/* One 12-byte row of gLevelExpTable. */
struct LevelExpRow
{
    u8 unk0[4];
    u8 exp;
    u8 unk5[7];
};

/* A party slot's record as place_part_in_slot rebuilds it (gWorld->slots[n]). */
struct PartSlot
{
    u8 filler0[0x04];
    void *obj4;
    void *link8; /* listed in gWorld->list78 through this field */
    u8 filler0C[0x10 - 0x0C];
    u8 *obj10;
    u8 filler14[0x18 - 0x14];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler24[0x30 - 0x24];
    struct PartSlot *self;
    u8 filler34[0x40 - 0x34];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler4C[0x54 - 0x4C];
    void *hook;
    u8 filler58[0x7D - 0x58];
    u8 unk7D;
    u8 state;
    u8 filler7F;
    u8 unk80;
    u8 unk81;
    u8 filler82[0x98 - 0x82];
    u16 unk98;
    u8 filler9A[0xCB - 0x9A];
    u8 ofsX;
    u8 ofsY;
    u8 ofsZ;
    u8 fillerCE[0xD8 - 0xCE];
    s32 homeX;
    s32 homeY;
    s32 homeZ;
    u8 *setup;
    u32 unkE8;
    s16 mode;
    u8 fillerEE[0xF0 - 0xEE];
    u8 *copy;
    u8 slot;
    u8 unkF5;
    u16 unkF6;
    u16 unkF8;
    u8 fillerFA[0xFC - 0xFA];
    u16 unkFC;
    u16 unkFE;
    u8 filler100[0x102 - 0x100];
    u16 unk102;
    u16 unk104;
    u16 unk106;
    u16 unk108;
    u16 unk10A;
    u16 unk10C;
    u8 filler10E[0x110 - 0x10E];
    u8 flags110;
    u8 filler111[0x11C - 0x111];
    u16 unk11C;
    u8 filler11E[0x120 - 0x11E];
    union
    {
        u32 word;
        u16 half[2];
    } u120;
    u8 filler124[0x12B - 0x124];
    u8 unk12B;
    u8 kind;
    u8 unk12D;
};

struct PartSlotBits7E
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct PartSlotBits80
{
    u8 low : 5;
    u8 top : 3;
} __attribute__((packed));

struct PartSlotBits110
{
    u8 low : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
} __attribute__((packed));

struct PartBits122
{
    u16 low : 7;
    u16 kind : 2;
    u16 rest : 7;
};

/* The part object's byte 0x1F: three 2-bit fields. */
struct PartObjBits1F
{
    u8 a : 2;
    u8 b : 2;
    u8 c : 2;
    u8 rest : 2;
} __attribute__((packed));

/* A 0x2C-byte part template (gPartTemplates); placing a part copies it to gWorkBuf + 0x33E0. */
struct PartTemplate
{
    u32 words[11];
};

/* gWorld fields place_part_in_slot keeps a slot's object and state in while it rebuilds it. */
struct PartWorld
{
    u8 filler0[0x88];
    u8 anim[4];
    u8 *obj;
    u8 filler90[0x17E - 0x90];
    u16 unkF6;
    u8 filler180[0x184 - 0x180];
    u16 unkFC;
    u8 filler186[0x198 - 0x186];
    u8 flags110;
    u8 filler199[0x1AA - 0x199];
    u16 flags122;
};

struct PartFlagBits
{
    u8 low : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
} __attribute__((packed));

struct PartKindBits
{
    u16 low : 7;
    u16 kind : 2;
    u16 rest : 7;
} __attribute__((packed, aligned(2)));

/* The part object (gWorld->obj) halfwords place_part_in_slot resets. */
struct PartObjScale
{
    u8 filler0[4];
    u16 scaleX;
    u16 scaleY;
    u8 filler8[0xE - 0x8];
    u16 unkE;
};

/* The halfword holding PartKindBits, read and written whole. */
struct PartKindWord
{
    u16 value;
} __attribute__((packed, aligned(2)));

/* A party slot's record as place_part_in_slot rebuilds it (gWorld->slots[n]). */
struct PartRec
{
    u8 filler0[0x04];
    void *obj4;
    void *link8; /* listed in gWorld->list78 through this field */
    u8 filler0C[0x10 - 0x0C];
    u8 *obj10;
    u8 filler14[0x18 - 0x14];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler24[0x30 - 0x24];
    struct PartRec *self;
    u8 filler34[0x40 - 0x34];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler4C[0x54 - 0x4C];
    void *hook;
    u8 filler58[0x7D - 0x58];
    u8 unk7D;
    u8 state;
    u8 filler7F;
    struct PartSlotBits80 unk80;
    u8 unk81;
    u8 filler82[0x98 - 0x82];
    u16 unk98;
    u8 filler9A[0xCB - 0x9A];
    u8 ofsX;
    u8 ofsY;
    u8 ofsZ;
    u8 fillerCE[0xD8 - 0xCE];
    s32 homeX;
    s32 homeY;
    s32 homeZ;
    u8 *setup;
    u32 unkE8;
    s16 mode;
    u8 fillerEE[0xF0 - 0xEE];
    u8 *copy;
    u8 slot;
    u8 unkF5;
    u16 unkF6;
    u16 unkF8;
    u8 fillerFA[0xFC - 0xFA];
    u16 unkFC;
    u16 unkFE;
    u8 filler100[0x102 - 0x100];
    u16 unk102;
    u16 unk104;
    u16 unk106;
    u16 unk108;
    u16 unk10A;
    u16 unk10C;
    u8 filler10E[0x110 - 0x10E];
    struct PartFlagBits flags110;
    u8 filler111[0x11C - 0x111];
    u16 unk11C;
    u8 filler11E[0x120 - 0x11E];
    union
    {
        u32 word;
        struct
        {
            u16 lo;
            struct PartKindBits hi;
        } half;
    } u120;
    u8 filler124[0x12B - 0x124];
    u8 unk12B;
    u8 kind;
    u8 unk12D;
};

/* gWorld fields place_part_in_slot keeps a slot's object and state in while it rebuilds it. */
struct PartWorldState
{
    u8 filler0[0x88];
    u8 anim[4];
    u8 *obj;
    u8 filler90[0x17E - 0x90];
    u16 unkF6;
    u8 filler180[0x184 - 0x180];
    u16 unkFC;
    u8 filler186[0x198 - 0x186];
    struct PartFlagBits flags110;
    u8 filler199[0x1AA - 0x199];
    struct PartKindBits flags122;
};

/* Copies bits 7-8 (0x180) of src into *dst. */
static inline void part_copy_bits_180(s16 *dst, u16 src)
{
    *dst = (src & 0x180) | (*dst & ~0x180);
}

void anim_copy_state(void *a, void *b);
void release_object(struct SpriteEntry *obj);
void task_list_remove(void *node);
void obj_setup_load(void *obj, u32 h);
u32 mt19937_next(void);
u32 rand_below(u32 n, u32 rnd);
void anim_chance_start(void *a, u32 b);
void anim_bit400_step(void *a, u32 b);

NONMATCH("asm/code_0807B7A0/place_part_in_slot.s", u32 place_part_in_slot(s32 slot, s32 mode, s32 a2, s32 a3, s32 s0, s32 s4, s32 keep))
{
    struct PartRec *h;
    u8 *entry;
    u16 *setup;
    u8 *entrySp;
    s16 sum;
    s32 i;
    u16 setupH;
    struct PartObjBits1F bits;

    h = (struct PartRec *)gWorld->slots[slot];
    ((struct PartWorldState *)gWorld)->obj = h->obj4;
    ((struct PartWorldState *)gWorld)->unkF6 = h->unkF6;
    ((struct PartWorldState *)gWorld)->unkFC = h->unkFC;
    {
        struct PartKindWord src = *(struct PartKindWord *)&h->u120.half.hi;
        struct PartKindWord *dst = (struct PartKindWord *)&((struct PartWorldState *)gWorld)->flags122;
        s32 kindBits = src.value & 0x180;

        dst->value = ((s16)dst->value & ~0x180) | kindBits;
    }
    anim_copy_state(h, ((struct PartWorldState *)gWorld)->anim);
    release_object((struct SpriteEntry *)h);
    task_list_remove(h);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, h, 0x130);
    h->self = h;
    h->obj4 = ((struct PartWorldState *)gWorld)->obj;
    h->slot = slot;
    h->flags110.bit6 = s4;
    h->mode = mode;
    h->homeX = h->targetX = h->posX = a2 << 8;
    h->homeY = h->targetY = h->posY = a3 << 8;
    h->homeZ = h->targetZ = h->posZ = s0 << 8;
    h->unk98 = 0x100;

    if (mode < 0)
    {
        u8 *obj;

        if (mode == -2)
        {
            entry = gParty + 0x3C;
            setup = gPartSetupA;
        }
        if (mode == -1)
        {
            entry = gParty;
            setup = gPartSetupB;
        }
        obj = ((struct PartWorldState *)gWorld)->obj;
        if (*(u16 *)(entry + 0xE) != 0)
        {
            u32 kind;
            u32 pick;

            h->link8 = gWorld->list78;
            gWorld->list78 = (struct PoolObj *)&h->link8;
            ((struct PartSlotBits7E *)&h->state)->mode = 1;
            obj_setup_load(obj, *setup);
            obj_load_record(obj, 0, -1, 0, 0);
            kind = obj[0x25];
            pick = rand_below(kind, mt19937_next());
            obj_load_record(obj, 0, pick, 0, 0);
            bits = *(struct PartObjBits1F *)&obj[0x1F];
            bits.a = 2;
            bits.b = 2;
            bits.c = 2;
            *(struct PartObjBits1F *)&obj[0x1F] = bits;
        }
        else
        {
            h->state |= 6;
            bits = *(struct PartObjBits1F *)&obj[0x1F];
            bits.a = 0;
            bits.b = 0;
            bits.c = 0;
            *(struct PartObjBits1F *)&obj[0x1F] = bits;
            ((struct PartObjScale *)obj)->unkE = 0;
        }
        ((struct PartFlagBits *)&obj[0x11])->bit6 = h->flags110.bit6;
        ((struct PartObjScale *)obj)->scaleY = 0x100;
        ((struct PartObjScale *)obj)->scaleX = 0x100;
        h->unkF5 = entry[0x30];
        h->unkF6 = *(u16 *)(entry + 0xE);
        h->unkF8 = *(u16 *)(entry + 0x12);
        h->unk106 = *(u16 *)(entry + 0x20);
        h->unk102 = *(u16 *)(entry + 0x1C);
        h->unk104 = *(u16 *)(entry + 0x24);
        h->unk108 = *(u16 *)(entry + 0x28);
        h->unkFC = *(u16 *)(entry + 0x14);
        h->unkFE = *(u16 *)(entry + 0x18);
        *(u8 *)&h->unk80 = (*(u8 *)&h->unk80 & 0x1F) | 0x20;
        h->setup = (u8 *)setup;
        h->unkE8 = 0;
        h->obj10 = obj;
        h->unk12B = entry[0x35] + 1;
        h->kind = entry[0x37] + 1;
        h->unk12D = entry[0x38] + 1;
        if (h != NULL && h->kind == 0x19)
        {
            s32 first = (gParty[0x8A] != 0xFF) ? gParty[0x8A] * 51 : 0;
            s32 acc = first;
            s32 val;
            u32 base;

            if (gParty[0x8B] != 0xFF)
                acc += gParty[0x8B] * 51;
            if (gParty[0x8C] != 0xFF)
                acc += gParty[0x8C] * 0x4C;
            base = ((struct Party *)gParty)->members[~h->mode].unk28;
            if (gParty[0x8D] != 0xFF)
                val = acc + gParty[0x8D] * 0x66;
            else
                val = acc;
            h->unk108 = base + val / 256;
            if ((s16)h->unk108 > 999)
                h->unk108 = 999;
        }
        if (h->unk12D == 0x1D)
            ((struct Bit0Byte *)&gWorld->unkD)->bit0 = 1;
    }
    else
    {
        h->link8 = gWorld->list78;
        gWorld->list78 = (struct PoolObj *)&h->link8;
        entry = gPartTemplates + mode * 0x2C;
        entrySp = *(u8 **)(entry + 8);
        ((struct PartSlotBits7E *)&h->state)->mode = 2;
        h->unk7D = entrySp[0xA];
        h->unkF5 = entry[4];
        h->unkF6 = *(u16 *)(entry + 6);
        h->unkF8 = *(u16 *)(entry + 6);
        h->unk106 = *(u16 *)(entry + 0x1A);
        h->unkF6 = *(u16 *)(entry + 6);
        h->unkF8 = *(u16 *)(entry + 6);
        h->unk106 = *(u16 *)(entry + 0x1A);
        h->unk104 = *(u16 *)(entry + 0x18);

        sum = 0;
        for (i = (s8)h->unkF5 - 1; i >= 0; i--)
            sum += ((struct LevelExpRow *)gLevelExpTable)[i].exp + gLevelExpTable[0x4A8 + 12 * i];
        h->unk108 = sum / 2;
        if (entrySp[7] != 0)
            h->unk80.top = entrySp[7] - 1;
        else
            ((struct Bit0Byte *)&h->unk81)->bit0 = 1;
        h->setup = entrySp;
        h->unkE8 = *(u32 *)(entry + 0x20);
        h->copy = (u8 *)((struct PartTemplate *)(gWorkBuf + 0x33E0) + slot);
        ((struct PartTemplate *)(gWorkBuf + 0x33E0))[slot] = ((struct PartTemplate *)gPartTemplates)[mode];
        setupH = *(u16 *)h->setup;
        if (setupH != 0)
        {
            u8 *obj;
            u32 kind;
            u32 pick;

            obj = ((struct PartWorldState *)gWorld)->obj;
            obj_setup_load(obj, setupH);
            obj_load_record(obj, 0, -1, 0, 0);
            kind = obj[0x25];
            pick = rand_below(kind, mt19937_next());
            obj_load_record(obj, 0, pick, 0, 0);
            bits = *(struct PartObjBits1F *)&obj[0x1F];
            bits.a = 2;
            bits.b = 2;
            bits.c = 2;
            *(struct PartObjBits1F *)&obj[0x1F] = bits;
            ((struct PartFlagBits *)&obj[0x11])->bit6 = h->flags110.bit6;
            ((struct PartObjScale *)obj)->scaleY = 0x100;
            ((struct PartObjScale *)obj)->scaleX = 0x100;
            h->obj10 = obj;
        }
        if ((gWorld->unkA & 3) != 0 && *(void **)(entry + 0x10) != NULL)
        {
            ((void (*)(void *))*(void **)(entry + 0x10))(h);
            while (h->hook != NULL)
                ((void (*)(void *))h->hook)(&h->link8);
        }
    }

    h->unk10A = 0x100;
    h->unk10C = 0x100;
    h->unk11C = 0x100;
    h->ofsX = h->setup[4];
    h->ofsY = h->setup[5];
    h->ofsZ = h->setup[6];
    if (keep == 1)
    {
        h->unkF6 = ((struct PartWorldState *)gWorld)->unkF6;
        h->flags110.bit7 = ((struct PartWorldState *)gWorld)->flags110.bit7;
        h->unkFC = ((struct PartWorldState *)gWorld)->unkFC;
        h->u120.half.hi.kind = ((struct PartWorldState *)gWorld)->flags122.kind;
        anim_copy_state(((struct PartWorldState *)gWorld)->anim, h);
    }
    if ((h->state & 6) == 2)
        gWorld->counter4++;
    else if ((h->state & 6) == 4)
        gWorld->counter5++;
    set_state_word_1780(gWorld->resource244, gWorld->counter5);
    if (mode < 0)
    {
        switch (h->kind)
        {
        case 0x13:
            anim_chance_start(h, 0xC8);
            h->u120.word &= 0xFFFC7FFF;
            break;
        case 0x14:
            anim_bit400_step(h, 0xC8);
            h->u120.word &= 0xFFFC7FFF;
            break;
        case 0x15:
            switch (rand_below(3, mt19937_next()))
            {
            case 0:
                anim_chance_start(h, 0xC8);
                h->u120.word &= 0xFFFC7FFF;
                break;
            case 1:
                anim_bit400_step(h, 0xC8);
                h->u120.word &= 0xFFFC7FFF;
                break;
            }
            break;
        }
    }
    return (u32)h;
}
END_NONMATCH

/* Releases a sprite entry: drops its count in gWorld, unlinks the child chain from its
 * link, updates the shared state word and marks the entry released (mode 3, kind 0). */
void release_object(struct SpriteEntry *obj)
{
    if (obj != NULL)
    {
        u32 modeBits = obj->state & 6;
        struct StateBits *bits = (struct StateBits *)&obj->state;
        struct SpriteLink *child;

        if (modeBits == 2)
        {
            gWorld->counter4--;
        }
        else if (modeBits == 4)
        {
            gWorld->counter5--;
        }
        child = &obj->link8;
        if (child != NULL)
        {
            do
            {
                obj_list_remove(child);
                child = child->next;
            } while (child != NULL);
        }
        set_state_word_1780(gWorld->resource244, gWorld->counter5);
        bits->mode = 3;
        bits->kind = 0;
        if (obj->type == 0x1D)
        {
            ((struct Bit0Byte *)&gWorld->unkD)->bit0 = 0;
        }
    }
}

/* Places the part in world slot `slot` at the spot its row of gRomMotionTable gives for the current
 * layout: the three 10-bit signed offsets and the flag bit are read straight from the 4-byte entry
 * (see struct MotionEntry in code_080F5884.c). For a slot that moves and a non-negative mode, the
 * world scroll follows the slot's move when `flag` is set. Returns place_part_in_slot's result, or
 * 0 when the slot is empty. */
u32 place_from_table(s32 slot, s32 mode, s32 flag)
{
    struct SpriteWorld *world = gWorld;
    struct SlotHead *head = world->slots[slot];
    u32 result;

    if (head == NULL)
    {
        result = 0;
    }
    else
    {
        if (mode >= 0)
        {
            if (head->move != NULL)
            {
                if (flag != 0)
                {
                    world->scrollX += head->move->dx;
                    world->scrollY += head->move->dy;
                }
            }
        }
        {
            u32 layout = gWorld->info->unk1;
            u8 *motion = (u8 *)gRomMotionTable + (((layout << 1) + layout) << 3) + (slot << 2);
            result = place_part_in_slot(slot, mode,
                ((s32)(*(u16 *)motion << 22)) >> 22,
                ((s32)(*(u32 *)motion << 12)) >> 22,
                ((s32)(*(u16 *)(motion + 2) << 18)) >> 22,
                (*(u32 *)motion << 1) >> 31,
                0);
        }
    }
    return result;
}

/* Gives a sprite node's entry a sprite slot: nothing to do if the entry is hidden or has no palette
   bits, and no new slot if a slot already shows the same palette; otherwise it takes the first
   free slot (bit clear in gWorld->unk14) and loads the entry's sprite into it. */
void alloc_slot_for_node(struct SpriteNode *task)
{
    struct SpriteEnt *ent;
    u32 entryKey;
    s32 palIndex;
    s32 i;
    s32 freeSlot;
    u8 *rec;

    ent = (struct SpriteEnt *)task->entry;
    if (ent->flags12 & 0x20)
    {
        task->callback = NULL;
        return;
    }
    if (ent->flags13 & 3)
        return;
    if ((((u32)gWorld->unkA << 30) >> 30) <= 1)
        return;
    if (ent->mask14 == 0)
    {
        task->callback = NULL;
        return;
    }
    entryKey = (u16)find_entry_code(gWorld->table248, (u16)(((((u32)ent->byte1E << 28) >> 16) + 0x1000) | ent->unk16));
    palIndex = 0;
    while (((((u16)(ent->mask14 >> palIndex)) ^ 1) & 1) != 0)
        palIndex++;
    for (i = 0; i <= 7; i++)
    {
        if (((((u16)(gWorld->unk14 >> i)) ^ 1) & 1) == 0)
        {
            rec = (u8 *)(i * 0x1C + (u32)gWorld->table248->records);
            if (((((u32)rec[1]) << 28) >> 28) == palIndex && (rec[0] & 3) != 0)
            {
                task->callback = NULL;
                return;
            }
        }
    }
    freeSlot = 0;
    while ((gWorld->unk14 >> freeSlot) & 1)
        freeSlot++;
    gWorld->unk14 |= 1 << freeSlot;
    sprite_alloc(gWorld->table248, (u8)freeSlot, (u16)entryKey, (u8)(palIndex + 0x10), 0xFFFF, 0xFFFF);
    task->callback = NULL;
}

/*
 * Gives a sprite task its sprite slot. A slot already holding the same palette row
 * is refreshed and reused; otherwise the first free slot in gWorld->unk14 is taken.
 * Tasks that are hidden, disabled or have no palette clear their callback and stop.
 */
void alloc_slot_refresh_for_node(struct SpriteNode *task)
{
    struct SpriteEnt *ent;
    u32 key;
    s32 palIndex;
    s32 i;
    s32 freeSlot;
    u8 *rec;

    ent = (struct SpriteEnt *)task->entry;
    if (ent->flags12 & 0x20)
    {
        task->callback = NULL;
        return;
    }
    if (ent->flags13 & 3)
        return;
    if ((((u32)gWorld->unkA << 30) >> 30) <= 1)
        return;
    if (ent->mask14 == 0)
    {
        task->callback = NULL;
        return;
    }
    key = (u32)task->buffer;
    palIndex = 0;
    while (((((u16)(ent->mask14 >> palIndex)) ^ 1) & 1) != 0)
        palIndex++;
    for (i = 0; i <= 7; i++)
    {
        if (((((u16)(gWorld->unk14 >> i)) ^ 1) & 1) == 0)
        {
            rec = (u8 *)(i * 0x1C + (u32)gWorld->table248->records);
            if (((((u32)rec[1]) << 28) >> 28) == palIndex && (rec[0] & 3) != 0)
            {
                menu_entry_refresh(gWorld->table248, (u8)i, 0);
                sprite_alloc(gWorld->table248, (u8)i, (u16)key, (u8)(palIndex + 0x10), 0xFFFF, 0xFFFF);
                task->callback = NULL;
                return;
            }
        }
    }
    freeSlot = 0;
    while ((gWorld->unk14 >> freeSlot) & 1)
        freeSlot++;
    gWorld->unk14 |= 1 << freeSlot;
    sprite_alloc(gWorld->table248, (u8)freeSlot, (u16)key, (u8)(palIndex + 0x10), 0xFFFF, 0xFFFF);
    task->callback = NULL;
}

/* For each bit set in ent->mask14, refreshes the first slot of the table248 records (eight records of
   0x1C bytes) that is in use (byte 0, bits 0-1) and whose byte 1 low nibble is that bit number. */
void refresh_slots_for_mask(struct SpriteEnt *ent, u32 mode)
{
    u32 mask = ent->mask14;
    u32 bitIndex = 0;

    while (mask != 0)
    {
        if (mask & 1)
        {
            s32 slot;

            for (slot = 0; slot <= 7; slot++)
            {
                u8 *entry = (u8 *)(slot * 0x1C + (u32)gWorld->table248->records);

                if (((((u32)entry[1]) << 28) >> 28) == bitIndex && (entry[0] & 3) != 0)
                {
                    menu_entry_refresh(gWorld->table248, (u8)slot, (u8)mode);
                    break;
                }
            }
        }
        mask >>= 1;
        bitIndex++;
    }
}

/* Refreshes a shown sprite entry (flags12 bit 5) and puts it on the active list. An entry with
   half1C 0 and byte1E high nibble 6 has nothing to draw: when it has ptr54 it is just reset
   (mask14 0x7800). Otherwise a changed mask14 is added to gWorld->unk12, an entry of bank 1 with
   half1C 0 or 1 goes into gWorld->slot220 (or slot224 when that one is taken), and any other
   entry whose graphic (bank = byte1E low nibble, id unk16) find_entry_code knows gets an
   alloc_slot_for_node task on gWorld->list4C, unless another hidden entry with the same mask14
   already holds a slot (flags13 low 2 bits). */
void sprite_entry_update(struct SpriteEnt *ent)
{
    if (ent == NULL)
    {
        return;
    }
    if (!(ent->flags12 & 0x20))
    {
        return;
    }
    list_push_active(ent);
    if ((*(u32 *)&ent->half1C & 0x00F0FFFF) != 0x600000)
    {
        u16 oldMask = ent->mask14;
        u32 slotBits = ((u32)ent->flags13 << 30) >> 30;
        u32 bankBits;
        u16 code;
        u32 found;
        u16 newMask;
        u16 dirtyMask;
        struct SpriteEnt *other;
        struct SpriteNode *task;
        struct SpriteWorld *world;
        void (*taskFn)(void *);

        sprite_update_cd0(ent);
        if (slotBits != 0)
        {
            ((struct SpriteFlags13 *)&ent->flags13)->lo2 = slotBits;
        }
        newMask = ent->mask14;
        if (oldMask != newMask)
        {
            dirtyMask = gWorld->unk12;
            gWorld->unk12 = dirtyMask | newMask;
        }
        code = ent->half1C;
        bankBits = (u32)ent->byte1E << 28;
        if (((code | ((bankBits >> 16) + 0x1000)) - 0x2000) <= 1)
        {
            if (gWorld->slot220 == NULL)
            {
                gWorld->slot220 = ent;
            }
            else if (gWorld->slot220 != ent)
            {
                gWorld->slot224 = ent;
            }
        }
        else
        {
            found = find_entry_code(gWorld->table248, (u16)((((bankBits >> 28) + 1) << 12) | ent->unk16));
            if ((found << 16) == 0xFFFF0000)
            {
                return;
            }
            other = gModelCtx->list30;
            if (other != NULL)
            {
                do
                {
                    if (!(other->flags12 & 0x20) && other != ent && other->mask14 == ent->mask14
                        && ((struct SpriteFlags13 *)&other->flags13)->lo2 != 0)
                    {
                        return;
                    }
                    other = other->next68;
                } while (other != NULL);
            }
            taskFn = (void (*)(void *))alloc_slot_for_node;
            world = gWorld;
            task = world->freeNodes;
            world->freeNodes = task->next;
            task->next = world->list4C;
            task->callback = taskFn;
            task->timer = 0;
            world->list4C = task;
            task->entry = (struct SpriteEntry *)ent;
        }
    }
    else
    {
        if (ent->ptr54 == 0)
        {
            return;
        }
        ((struct SpriteFlags12 *)&ent->flags12)->bit5 = 0;
        ((struct SpriteFlags12 *)&ent->flags12)->mid = 0;
        ent->mask14 = 0x7800;
        ((struct SpriteFlags13 *)&ent->flags13)->lo2 = 0;
    }
}

// Lets go of the slots a sprite record holds (mask14) before it is reloaded; nothing happens
// when it is already free (flags12 bit 5) or holds none. A record with flags29 bit 4 owns its
// slots alone: they are freed in gModelCtx->slotTab and mask14 cleared (it hangs if another
// live record shares the first one). A record of kind 0x600000 (half1C 0, byte1E high nibble 6)
// is only marked free. Otherwise the table248 entry loaded into its first slot is refreshed
// when no other live record uses that slot, and obj_release_slots releases the record.
void obj_bind_slots(struct PoolRecord *rec)
{
    u16 mask;
    s32 firstSlot;
    struct SpriteEnt *other;
    s32 i;

    if (rec == NULL)
    {
        return;
    }
    if (rec->flags12 & 0x20)
    {
        return;
    }
    mask = rec->mask14;
    if (mask == 0)
    {
        return;
    }
    firstSlot = 0;
    while (((mask ^ 1) & 1) != 0)
    {
        mask >>= 1;
        firstSlot++;
    }

    if (rec->flags29 & 0x10)
    {
        for (other = gModelCtx->list30; other != NULL; other = other->next68)
        {
            if (!(other->flags12 & 0x20) && other != (struct SpriteEnt *)rec && ((other->mask14 >> firstSlot) & 1))
            {
                // an exclusive slot is shared: stop here
                for (;;)
                {
                }
            }
        }
        for (i = firstSlot; mask != 0; mask >>= 1, i++)
        {
            if (((mask ^ 1) & 1) == 0)
            {
                gModelCtx->slotTab[i] |= 0xFFFF;
            }
        }
        rec->mask14 = 0;
    }

    if ((*(u32 *)&rec->half1C & 0x00F0FFFF) == 0x600000)
    {
        ((struct SpriteFlags12 *)&rec->flags12)->bit5 = 1;
        return;
    }

    for (i = 0; i <= 7; i++)
    {
        u8 *entry = (u8 *)(i * 0x1C + (u32)gWorld->table248->records);

        // entry: byte 0 bits 0-1 in use, byte 1 bits 0-3 the slot it is loaded into
        if (((((u32)entry[1]) << 28) >> 28) == firstSlot && (entry[0] & 3) != 0)
        {
            for (other = gModelCtx->list30;; other = other->next68)
            {
                if (other == NULL)
                {
                    menu_entry_refresh(gWorld->table248, (u8)i, 0);
                    break;
                }
                if (!(other->flags12 & 0x20) && other != (struct SpriteEnt *)rec && ((other->mask14 >> firstSlot) & 1))
                {
                    break;
                }
            }
            break;
        }
    }

    obj_release_slots(rec);
}

/* Takes a free slot from the object pool (0xD0-byte objects after gWorkBuf + 0x1000), clears it, links it
   into the world's list and places it at x, y, z (pixels, stored as 8.8 fixed point). parent is the object
   it is spawned from, or NULL. A nonzero groupFlags also sets up the object's sprite record. */
struct PoolObj *obj_spawn(struct PoolObj *parent, u32 groupFlags, s32 x, s32 y, s32 z, u32 visible, u32 extra)
{
    struct PoolRecord *record;
    struct PoolObj *obj;
    u16 group;

    group = groupFlags;
    obj = (struct PoolObj *)(gWorkBuf + 0x1000);
    if (obj->flags76 & 6)
    {
        do
        {
            obj = (struct PoolObj *)((u8 *)obj + 0xD0);
        } while (obj->flags76 & 6);
    }
    record = obj->record;
    ((void (*)(u32, void *, u32))gMemRoutines)(0, obj, 0xD0);
    obj->record = record;
    obj->ring = parent;
    obj->next = gWorld->list78;
    gWorld->list78 = obj;
    if (group != 0)
    {
        obj_bind_slots(record);
        ((struct RecFlags13 *)&record->flags13)->b2 = 0;
        ((struct RecFlags13 *)&record->flags13)->b3 = 0;
        setup_obj_10bc(record, 0, group, 1, -1, -1, -1, -1);
        ((struct RecFlags13 *)&record->flags13)->b2 = 1;
        ((struct RecFlags13 *)&record->flags13)->b3 = 1;
        obj_load_record(record, 0, -1, 0, 0);
        list_remove_active(record);
        obj_load_record(record, 0, -1, 0, 0);
        sprite_entry_update((struct SpriteEnt *)record);
        {
            struct ChildBits *bits = (struct ChildBits *)&record->flags1F;

            bits->f0 = 2;
            bits->f2 = 2;
            bits->f4 = 2;
            bits->f6 = 2;
        }
        ((struct RecFlags11 *)&record->flags11)->b6 = visible & 1;
    }
    ((struct PoolFlags *)&obj->flags76)->mode = 2;
    obj->unk10 = x << 8;
    obj->posX = x << 8;
    obj->unk14 = y << 8;
    obj->posY = y << 8;
    obj->unk18 = z << 8;
    obj->posZ = z << 8;
    obj->unk90 = 0x100;
    if (parent != NULL)
    {
        struct PoolObj *ownerObj = (struct PoolObj *)((u8 *)parent + 8);

        obj->unkC8 = ownerObj->unkC8;
        obj->unkCC = ownerObj->unkCC;
        obj->unkCA = ownerObj->unkCA;
    }
    obj->bitCC7 = 0;
    return obj;
}

/*
 * Spawns an object of type `type` for src's owner at `at`'s position (src's own when NULL), facing
 * as src's record does, and chains it into src's sibling list. The child copies src's busy mode
 * and flag bits 5-6, unk6C, unk2C, unk7C and the four state parameters (unk9C-unkA8), and starts
 * with no state (unk4C) and no release callback.
 */
struct PoolObj *obj_spawn_linked(struct PoolObj *src, u32 type, struct PoolObj *at)
{
    struct PoolObj *pos = at;
    struct PoolObj *child;
    u16 kind = type;

    if (pos == NULL)
    {
        pos = src;
    }
    child = obj_spawn(src->ring, kind, pos->posX / 0x100, pos->posY / 0x100, pos->posZ / 0x100,
        ((u32)src->record->flags11 << 25) >> 31, 1);
    child->sibling = src->sibling;
    src->sibling = child;
    ((struct PoolBits76 *)child)->busy = ((struct PoolBits76 *)src)->busy;
    ((struct PoolBits77 *)child)->bit6 = ((struct PoolBits77 *)src)->bit6;
    ((struct PoolBits77 *)child)->bit5 = ((struct PoolBits77 *)src)->bit5;
    child->unk6C = src->unk6C;
    child->unk2C = src->unk2C;
    child->unk4C = 0;
    child->link68 = 0;
    child->unk7C = src->unk7C;
    child->unk9C = src->unk9C;
    child->unkA0 = src->unkA0;
    child->unkA4 = src->unkA4;
    child->unkA8 = src->unkA8;
    return child;
}

/*
 * Takes fixed object slot `slot` (OBJ_FIXED_FIRST..OBJ_FIXED_LAST) for a script: clears the object
 * (keeping its sprite record), puts it on the live list as OBJ_MODE_FIXED and sets its record's
 * four flags1F fields to 2, as obj_spawn does. Sets its height unless it is OBJ_HEIGHT_NONE. NULL for a bad or already taken slot.
 */
struct PoolObj *pool_slot_init(s32 slot, u32 height)
{
    struct PoolObj *obj;
    struct PoolRecord *rec;

    if (slot <= OBJ_FIXED_FIRST - 1)
    {
        goto none;
    }
    if (slot > OBJ_FIXED_LAST)
    {
        goto none;
    }
    {
        u8 *base = gWorkBuf + (slot * 0xD0 + OBJ_FIXED_OFFSET);
        obj = (struct PoolObj *)(base + (s32)-(OBJ_FIXED_FIRST * 0xD0));
    }
    if (((struct PoolFlags *)&obj->flags76)->mode == OBJ_MODE_FIXED)
    {
none:
        return NULL;
    }
    rec = obj->record;
    ((void (*)(u32, void *, u32))gMemRoutines)(0, obj, sizeof(struct PoolObj));
    obj->record = rec;
    obj->next = gWorld->list78;
    gWorld->list78 = obj;
    ((struct PoolFlags *)&obj->flags76)->mode = OBJ_MODE_FIXED;
    obj->unk90 = 0x100;
    rec->unk20 = 0x10;
    {
        struct ChildBits *bits = (struct ChildBits *)&rec->flags1F;
        bits->f0 = 2;
        bits->f2 = 2;
        bits->f4 = 2;
        bits->f6 = 2;
    }
    if (height != OBJ_HEIGHT_NONE)
    {
        obj->unkC5 = height;
    }
    return obj;
}

/* Releases a pooled object: runs its release callback, releases the objects that go with it when it
   is its owner's own object (else unlinks it from the owner's chain), gives back its sprite nodes,
   breaks the partner link, resets its sprite record, takes it off the live list and frees its pool
   slot. */
void obj_release(struct PoolObj *obj)
{
    if (obj != NULL)
    {
        u8 *stateFlags;
        u32 onRelease;

        ((struct StateBits *)&obj->flags76)->kind = 0;
        obj_list_remove(obj);
        onRelease = obj->link68;
        stateFlags = &obj->flags76;
        if (onRelease != 0 && onRelease != (u32)obj_release)
        {
            ((void (*)(void *))onRelease)(obj);
        }
        if (obj->ring != NULL)
        {
            struct PoolObj *ownerObj = (struct PoolObj *)((u8 *)obj->ring + 8);

            if (obj == ownerObj)
            {
                struct PoolObj *child = obj->sibling;

                if (child != NULL)
                {
                    do
                    {
                        struct PoolObj *next = child->sibling;

                        if (child->flags79 & 8)
                        {
                            obj_release(child);
                        }
                        child = next;
                    } while (child != NULL);
                }
            }
            else
            {
                struct PoolObj *prev = ownerObj;

                while (prev->sibling != NULL)
                {
                    if (obj == prev->sibling)
                    {
                        prev->sibling = obj->sibling;
                        obj->sibling = NULL;
                        break;
                    }
                    prev = prev->sibling;
                }
            }
        }
        {
            u32 node = (u32)obj->buffer;

            if (node != 0)
            {
                do
                {
                    node = sprite_node_release(node);
                } while (node != 0);
            }
        }
        if (obj->unk4 != NULL)
        {
            ((struct PoolObj *)obj->unk4)->unk4 = NULL;
            obj->unk4 = NULL;
        }
        {
            struct PoolRecord *rec = obj->record;

            rec->unk20 = 0x10;
            rec->unk4 = 0x100;
            rec->unk6 = 0x100;
            rec->unk8 = 0x100;
            rec->unkA = 0x100;
            rec->unkC = 0;
            ((struct RecFlags11 *)&rec->flags11)->mid2 = 0;
            ((struct RecFlags11 *)&rec->flags11)->b4 = 0;
            ((struct RecFlags11 *)&rec->flags11)->b5 = 0;
            ((struct RecFlags11 *)&rec->flags11)->b6 = 0;
            ((struct RecFlags11 *)&rec->flags11)->b7 = 0;
            ((struct RecFlags12 *)&rec->flags12)->b4 = 0;
            ((struct RecFlags29 *)&rec->flags29)->b1 = 0;
            rec->unk5C = 0;
            rec->unk60 = 0;
            obj_bind_slots(rec);
            list_remove_active(rec);
        }
        {
            struct PoolObj *prev = NULL;
            struct PoolObj *cur = gWorld->list78;

            for (;;)
            {
                if (cur == NULL)
                    goto unlinked;
                if (cur != obj)
                {
                    prev = cur;
                    cur = prev->next;
                    continue;
                }
                if (prev != NULL)
                    prev->next = obj->next;
                else
                    gWorld->list78 = obj->next;
                goto unlinked;
            }
        unlinked:;
        }
        {
            u32 poolOfs = (u32)obj - OBJ_POOL_OFFSET;

            if (poolOfs - (u32)gWorkBuf <= OBJ_POOL_COUNT * sizeof(struct PoolObj) - 1)
            {
                ((struct PoolFlags *)stateFlags)->mode = 0;
            }
        }
        obj->unk54 = 0;
    }
}

/* Draws every live draw node: each object's OAM rows go on the next free OAM layer (or the shared
   row when its node has no layer) and each visible child is placed at its position. Nodes whose
   object is gone go back on the free list. */
void draw_sprite_nodes(void)
{
    struct DrawNode *prev;
    struct DrawNode *node;
    struct DrawNode *next;
    struct DrawChild *child;
    struct PoolObj *obj;
    u32 oamLayer;
    u32 oamCount;
    u32 anyPlaced;
    u32 oamAttr;
    u32 hidden;
    s32 x;
    s32 y;
    s32 z;
    u32 oamCursor;

    prev = NULL;
    oamLayer = ((u32)gWorld->oamRow << 27) >> 27;
    for (node = gWorld->nodeUsed; node != NULL; node = next)
    {
        next = node->next;
        obj = node->obj;
        if (obj != NULL)
        {
            prev = node;
            oamCursor = obj->oamStart;
            oamCount = block_flag_byte(obj);
            anyPlaced = 0;
        }
        else
        {
            if (prev != NULL)
                prev->next = next;
            else
                gWorld->nodeUsed = next;
            node->next = gWorld->nodeFree;
            gWorld->nodeFree = node;
            continue;
        }
        if (oamCount == 0)
            continue;
        if (((struct DrawNodeBits *)&node->bits)->layer != 0)
        {
            ((struct DrawNodeBits *)&node->bits)->layer = oamLayer;
            oam_list_rows_a(oamCursor, oamCount, oamLayer);
            oamLayer--;
        }
        else
        {
            oam_list_rows_b(oamCursor, oamCount);
        }
        for (child = node->child; child != NULL; child = child->next)
        {
            hidden = (u8)(child->flags & 0x80);
            if (hidden != 0)
                continue;
            x = child->x / 256;
            y = child->y / 256;
            z = child->z / 256;
            offset_three_words(gWorld->camera, &x, &y, &z, hidden);
            oamAttr = (((u32)child->flags << 26) >> 30) << 10;
            oam_place_points(&oamCursor, oamCount, x, y, z << 14, oamAttr, ((u32)child->flags << 25) >> 31);
            if (!anyPlaced)
            {
                oamCursor = gModelCtx->unk38;
                anyPlaced = 1;
            }
        }
        if (anyPlaced)
            gModelCtx->unk38 = oamCursor;
    }
    ((struct OamRowBits *)&gWorld->oamRow)->layer = oamLayer;
}

/* Writes `count` sprite parts into the OAM entry list at *oamList (each entry links to the next at +0x10,
 * *oamList moves along it). The parts come from the 6-halfword point records at gWorkBuf + 0x37E8: y, attr0 bits,
 * x, attr1 bits, tile, attr2 bits. x/y are the sprite's screen position; flipX mirrors the part horizontally
 * (not for affine parts). Off-screen positions write nothing. */
void oam_place_points(u32 *oamList, u32 count, s32 x, s32 y, u32 zBits, u32 attr0Bits, u32 flipX)
{
    u16 attr0 = attr0Bits;
    u16 *pt;
    u16 coord;

    if (x < -0x40 || y < -0x40 || x > 0x130 || y > 0xE0)
        return;
    pt = (u16 *)(gWorkBuf + 0x37E8);
    if (flipX == 0)
    {
        while (count-- != 0)
        {
            u16 *oam = (u16 *)*oamList;

            coord = (*pt++ + y) & 0xFF;
            oam[0] = coord | *pt++ | attr0;
            coord = (*pt++ + x) & 0x1FF;
            oam[1] = coord | *pt++;
            oam[2] = *pt;
            coord = *pt++ & 0xC00;
            *(u32 *)(oam + 4) = (coord << 20) | zBits;
            oam[3] = 0;
            *oamList = *(u32 *)(*oamList + 0x10);
        }
    }
    else
    {
        while (count-- != 0)
        {
            u16 *entry = (u16 *)*oamList;
            u16 *oam;
            u32 affine;

            coord = (*pt++ + y) & 0xFF;
            affine = *pt & 0x100;
            oam = entry;
            if (affine)
            {
                oam[0] = coord | *pt++ | attr0;
                coord = (x - *pt++) & 0x1FF;
                oam[1] = coord | *pt++;
            }
            else
            {
                oam[0] = coord | *pt++ | attr0;
                coord = (x - *pt++) & 0x1FF;
                oam[1] = coord | (*pt++ ^ 0x1000);
            }
            entry[2] = *pt;
            coord = *pt++ & 0xC00;
            *(u32 *)(oam + 4) = (coord << 20) | zBits;
            oam[3] = 0;
            *oamList = *(u32 *)(*oamList + 0x10);
        }
    }
}

/* Four OAM entries whose attr3 words hold one affine matrix */
struct OamAffineQuad
{
    u16 attr0a[3];
    vu16 pa : 16;
    u16 attr0b[3];
    vu16 pb : 16;
    u16 attr0c[3];
    vu16 pc : 16;
    u16 attr0d[3];
    vu16 pd : 16;
};

struct PartChild
{
    struct PartChild *next;
    s32 x;
    s32 y;
    s32 z;
};

struct PartKids
{
    u8 filler0[8];
    struct PartChild *parts;
    u8 flags;
};

extern u8 gSys[];
extern u8 *gMathRoutines;
extern u8 iwram_div[];
extern u8 iwram_sqrt[];

/* Writes the OAM entries for every visible pool object, from the top layer down: multi-part objects emit each child part, single objects emit their frame, and objects with a height (posZ) above zero are drawn scaled through an affine slot. Returns the OAM position after the last entry. */
u32 emit_active_parts_oam(u32 oam)
{
    u32 out = oam;
    u32 level;
    struct PoolObj *obj;
    struct PartKids *kids;
    struct PartChild *child;
    u16 *frame;
    s32 screenX;
    s32 screenY;
    s32 screenZ;
    s32 entryX;
    s32 entryY;
    s32 entryZ;
    s32 scale;
    s32 quadCount;
    u16 lowBits;
    u8 noScale;
    s32 offX;
    s32 offY;
    struct OamAffineQuad *affine;

    if ((gWorld->unkA & 3) == 0)
        return out;
    level = ((u32)gWorld->oamRow << 27) >> 27;
    for (obj = gWorld->list78; obj != NULL; obj = obj->next)
    {
        if (obj->record == NULL)
            continue;
        if (obj->record->flags12 & 0x20)
            continue;
        if (obj->flags79 & 1)
            continue;
        kids = (struct PartKids *)obj->unk4;
        if (kids != NULL)
        {
            if (kids->flags & 0x20)
                continue;
            for (child = kids->parts; child != NULL; child = child->next)
            {
                u16 *src;
                s32 left;

                if (child->z < 0)
                    continue;
                screenX = child->x / 256;
                screenY = child->y / 256;
                screenZ = 0;
                offset_three_words(gWorld->camera, &screenX, &screenY, &screenZ, 0);
                if (screenX < -64 || screenY < -64 || screenX > 304 || screenY > 224)
                    continue;
                src = (u16 *)gWorld->frames[obj->frame78 >> 5];
                left = *src++;
                for (left--; left != -1; left--)
                {
                    lowBits = (src[0] + screenY) & 0xFF;
                    ((u16 *)out)[0] = lowBits | src[1];
                    lowBits = (src[2] + screenX) & 0x1FF;
                    ((u16 *)out)[1] = lowBits | src[3];
                    ((u16 *)out)[2] = src[4];
                    out += 8;
                    src += 5;
                }
            }
            continue;
        }

        if (obj->posZ < 0)
            continue;
        entryX = obj->posX / 256 + obj->biasX;
        entryY = obj->posY / 256;
        entryZ = 0;
        offset_three_words(gWorld->camera, &entryX, &entryY, &entryZ, 0);
        if (entryX < -64 || entryY < -64 || entryX > 304 || entryY > 224)
            continue;
        frame = (u16 *)gWorld->frames[obj->frame78 >> 5];
        quadCount = *frame++;
        if (obj->posZ == 0 || (noScale = obj->flags79 & 2) != 0)
        {
            for (quadCount--; quadCount != -1; quadCount--)
            {
                lowBits = (frame[0] + entryY) & 0xFF;
                ((u16 *)out)[0] = lowBits | frame[1];
                lowBits = (frame[2] + entryX) & 0x1FF;
                ((u16 *)out)[1] = lowBits | frame[3];
                ((u16 *)out)[2] = frame[4];
                out += 8;
                frame += 5;
            }
            continue;
        }
        scale = obj->posZ / 128 + 0x100;
        if (scale > 0x200)
            scale = 0x200;
        affine = (struct OamAffineQuad *)(gSys + 0x80 + ((((u32)gSys[0x888] << 28) >> 31) << 10) + (level << 5));
        affine->pa = scale;
        affine->pb = noScale;
        affine->pc = noScale;
        affine->pd = scale;
        if (quadCount == 1)
        {
            lowBits = (frame[0] + entryY) & 0xFF;
            ((u16 *)out)[0] = lowBits | frame[1] | 0x100;
            lowBits = (frame[2] + entryX) & 0x1FF;
            ((u16 *)out)[1] = lowBits | frame[3] | (level << 9);
            ((u16 *)out)[2] = frame[4];
            out += 8;
        }
        else
        {
            for (quadCount--; quadCount != -1; quadCount--)
            {
                offX = (s16)frame[0];
                offY = (s16)frame[2];
                if (offX != 0)
                    offX = ((s32 (*)(s32, s32))(gMathRoutines + ((u32)iwram_div - (u32)iwram_sqrt)))(offX << 8, scale);
                if (offY != 0)
                    offY = ((s32 (*)(s32, s32))(gMathRoutines + ((u32)iwram_div - (u32)iwram_sqrt)))(offY << 8, scale);
                ((u16 *)out)[0] = ((entryY + offX) & 0xFF) | frame[1] | 0x100;
                ((u16 *)out)[1] = ((entryX + offY) & 0x1FF) | frame[3] | (level << 9);
                ((u16 *)out)[2] = frame[4];
                out += 8;
                frame += 5;
            }
        }
        level--;
    }
    ((struct OamRowBits *)&gWorld->oamRow)->layer = level;
    return out;
}
