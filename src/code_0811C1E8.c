#include "global.h"
#include "ram_routines.h"

extern u8 *gParty;
extern u8 *gUnk_03000FF8;
extern u8 *gUnk_03000FC0;
struct SysTimer {
    u8 filler0[0x24];
    u32 frames;
};
extern struct SysTimer gSys;

/* One bro's stats in gParty (as in code_081171F8.c). */
struct PartyHero
{
    u8 filler0[0xE];
    u16 hp;
    u16 hpMaxBase;
    u16 hpMax;
    u16 bp;
    u16 bpMaxBase;
    u16 bpMax;
    u8 filler1A[0x3C - 0x1A];
};

/* gParty, as an array of the two bros. */
struct Party
{
    struct PartyHero members[2];
};

u32 draw_bro_levels(u8 *screen, u32 oam);
u32 draw_decimal_sprites(u32 flags, u32 value, u32 oam, u32 x, u32 y, u32 width, u32 palette, u32 spacing);
u32 draw_sprite(u32 oam, u32 x, u32 y, u32 mode, u32 form, u32 size, u32 tile, u32 prio, u32 palette, u32 flipH, u32 flipV);
u8 test_flag(u8 *table, u8 *tableB, u16 id);

/* The object's second group of sprite slot lists (at +0x68: two words, then five lists). */
struct SlotGroup
{
    u8 filler0[8];
    void *lists[5];
};

/* One scrolling layer of a WindowSlide (as in code_08118A0C.c). */
struct SlideLayer
{
    u16 tile;
    u16 x;
    u16 y;
    u8 dx;
    u8 dy;
    u8 on;
    u8 unkD;
    u8 fillerA[0x10 - 0xA];
};

/* The window's slide state at obj+0x88. */
struct WindowSlide
{
    u8 filler0[0xC];
    u8 state;
    u8 fillerD[0x14 - 0xD];
    struct SlideLayer layers[3];
};
void mem_copy_fast(void *dst, const void *src, u32 n);
void obj_release_slots(void *slots);
void sub_08115F54(u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g, u32 h);
void set_slot_value(u32 id, s32 value);
void obj_load_record(void *rec, u32 a, s32 b, u32 c, u32 d);
void sprite_update_cd0(void *obj);
void set_irq_callback(u32 kind, void *cb);
extern u16 gUnk_02000040[];
extern u16 gUnk_0200000C[];

u32 obj_sprite_state_step(u8 *obj)
{
  u8 *party;
  u8 *state;
  struct WindowSlide *volatile *slide;
  u8 *sprite;
  u8 *form;
  vu16 *dma;
  party = *((u8 **) (obj + 0x14));
  state = obj + 0x1BD;
  if ((*state) != 0)
  {
    if ((*state) == 2)
    {
      sub_08115F54(*((u32 *) (obj + 0x20)), 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
      ((struct { u8 filler0[0x156]; u8 f[1]; } *) obj)->f[0] = 1;
      obj[0x14F] = 10;
      ((struct 
      {
        u8 filler0[0x17E];
        u16 blend[1];
      } *) obj)->blend[0] = 0x3E40;
      {
        register vu16 *win asm("r1") = (vu16 *) gUnk_02000040;
        register u32 v asm("r0");
        v = 0xF0;
        *win = v;
        win += 4;
        v = 0x19;
        *win = v;
        win++;
        v = 0x1F;
        *win = v;
      }
      obj[0x154] = 1;
      set_slot_value(0x61, -1);
      slide = (struct WindowSlide *volatile *) (obj + 0x88);
      (*slide)->state = 3;
      (*slide)->layers[0].tile = *(u16 *)(obj + 0x1CA);
      (*slide)->layers[0].on = 1;
      (*slide)->layers[0].y = 0xFF88;
      (*slide)->layers[0].dy = 0xF;
      (*slide)->layers[0].x = 0xFF60;
      (*slide)->layers[0].dx = 0xF0;
      (*slide)->layers[0].unkD = 1;
      (*slide)->layers[1].tile = 0;
      (*slide)->layers[1].on = 1;
      (*slide)->layers[1].x = 0xFF60;
      (*slide)->layers[1].dx = 0xF0;
      (*slide)->layers[1].y = 0;
      (*slide)->layers[1].dy = 0;
      (*slide)->layers[1].unkD = 1;
      obj[0x152] = 2;
      set_irq_callback(2, 0);
      dma = (vu16 *) 0x040000B0;
      dma[5] &= 0xC5FF;
      dma[5] &= 0x7FFF;
      dma[5];
      *((u16 *) (obj + 0x164)) = 1;
      obj[0x167] = 0;
      *state = 0;
    }
    else
    {
      sprite = *((u8 **) (obj + 0x3C));
      if ((sprite[0x12] & 8) || ((sprite[0x23] == 0) && (((s8) sprite[0x20]) < 0)))
      {
        ((struct { u8 f[1]; } *) state)->f[0] = 0;
        form = obj + 0x1BC;
        *form ^= 1;
        obj_load_record(*((void **) (obj + 0x3C)), (*form) + 1, -1, 0, 0);
        sprite_update_cd0(*((void **) (obj + 0x3C)));
        {
          register u16 *reg asm("r3") = gUnk_0200000C;
          *reg = ((((struct 
          {
            u8 filler0[0x1C8];
            u16 tbl[1];
          } *) obj)->tbl[(*form) * 2 + 4] >> 11) << 8) | 2;
          reg--;
          *reg = ((((struct 
          {
            u8 filler0[0x1C8];
            u16 tbl[1];
          } *) obj)->tbl[(*form) * 2 + 3] >> 11) << 8) | 2;
        }
        ((struct { u8 filler0[0x152]; u8 f[1]; } *) obj)->f[0] = 1;
      }
    }
  }
  else
  {
    if ((*((u16 *) ((*((u8 **) (obj + 0x180))) + 2))) & 2)
    {
      *state = 2;
      obj_release_slots(*((void **) (obj + 0x3C)));
    }
    if ((*((u16 *) ((*((u8 **) (obj + 0x180))) + 2))) & 0x300)
    {
      if (obj[0x1BC] == 0)
      {
        if ((party[0x208] & 0x50) == 0)
        {
          if ((party[0x208] & 4) == 0)
          {
            set_slot_value(3, -1);
          }
          else
          {
            set_slot_value(0x19, -1);
          }
        }
        else
        {
          set_slot_value(0x19, -1);
        }
        ((struct { u8 filler0[0x1BD]; u8 f[1]; } *) obj)->f[0] = 1;
        obj_load_record(*((void **) (obj + 0x3C)), 0, 0, 0, 0);
        sprite_update_cd0(*((void **) (obj + 0x3C)));
        (*((u8 **) (obj + 0x3C)))[0x20] = 0x10;
        ((struct 
        {
          u8 lo1 : 1;
          u8 mid2 : 2;
          u8 hi5 : 5;
        } *) ((*((u8 **) (obj + 0x3C))) + 0x12))->mid2 = 1;
      }
      if (((*((u16 *) ((*((u8 **) (obj + 0x180))) + 2))) & 0x300) && (obj[0x1BC] == 1))
      {
        if ((party[0x208] & 0x50) == 0)
        {
          if ((party[0x208] & 4) == 0)
          {
            set_slot_value(6, -1);
          }
          else
          {
            set_slot_value(0x15, -1);
          }
        }
        else
        {
          set_slot_value(6, -1);
        }
        ((struct { u8 filler0[0x1BD]; u8 f[1]; } *) obj)->f[0] = 1;
        obj_load_record(*((void **) (obj + 0x3C)), 0, 5, 0, 0);
        sprite_update_cd0(*((void **) (obj + 0x3C)));
        (*((u8 **) (obj + 0x3C)))[0x20] = 0xF0;
        ((struct 
        {
          u8 lo1 : 1;
          u8 mid2 : 2;
          u8 hi5 : 5;
        } *) ((*((u8 **) (obj + 0x3C))) + 0x12))->mid2 = 1;
      }
    }
  }
  return 0;
}

void obj_release_slots(void *slots);
void sub_08115F54(u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g, u32 h);
void set_slot_value(u32 id, s32 value);
void obj_load_record(void *rec, u32 a, s32 b, u32 c, u32 d);
void sprite_update_cd0(void *obj);
s32 obj_sprite_refresh(u8 *obj)
{
    u16 *keys;
    u16 pressed;
    u32 **slots;
    struct SlotGroup *group;
    struct WindowSlide *volatile *slide;
    s32 i;
    u8 *form;

    keys = *(u16 **)(obj + 0x180);
    pressed = keys[1] & 2;
    if (pressed)
    {
        group = (struct SlotGroup *)(obj + 0x68);
        slide = (struct WindowSlide *volatile *)(obj + 0x88);
        slots = (u32 **)(obj + 0x4C);
        for (i = 0; i < 9; i++)
        {
            if (slots[i] != 0)
                obj_release_slots(slots[i]);
        }
        if (group->lists[0] != 0)
            obj_release_slots(group->lists[0]);
        if (group->lists[1] != 0)
            obj_release_slots(group->lists[1]);
        if (group->lists[2] != 0)
            obj_release_slots(group->lists[2]);
        if (group->lists[3] != 0)
            obj_release_slots(group->lists[3]);
        if (group->lists[4] != 0)
            obj_release_slots(group->lists[4]);
        sub_08115F54(*(u32 *)(obj + 0x20), 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
        obj[0x156] = 1;
        obj[0x14F] = 0xC;
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x226))
            ((struct { u8 filler0[0x17E]; u16 blend; } *)obj)->blend = 0x3F40;
        else
            ((struct { u8 filler0[0x17E]; u16 blend; } *)obj)->blend = 0x3E40;
        ((struct { u8 filler0[0x154]; u8 f[1]; } *)obj)->f[0] = 1;
        set_slot_value(0x61, -1);
        (*slide)->state = 3;
        (*slide)->layers[0].tile = *(u16 *)(obj + 0x1CA);
        (*slide)->layers[0].on = 1;
        (*slide)->layers[0].y = 0xFF88;
        (*slide)->layers[0].dy = 0xF;
        (*slide)->layers[0].x = 0xA0;
        (*slide)->layers[0].dx = 0x14;
        (*slide)->layers[0].unkD = 1;
        (*slide)->layers[1].tile = 0;
        (*slide)->layers[1].on = 1;
        (*slide)->layers[1].x = 0xA0;
        (*slide)->layers[1].dx = 0x14;
        (*slide)->layers[1].y = 0;
        (*slide)->layers[1].dy = 0;
        (*slide)->layers[1].unkD = 1;
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x226))
        {
            (*slide)->layers[2].tile = 0;
            (*slide)->layers[2].on = 1;
            (*slide)->layers[2].x = 0xA0;
            (*slide)->layers[2].dx = 0x14;
            (*slide)->layers[2].y = 0;
            (*slide)->layers[2].dy = 0;
            (*slide)->layers[2].unkD = 1;
        }
        *(u16 *)(obj + 0x164) = 1;
        obj[0x167] = 0;
    }
    else if (keys[1] & 1)
    {
        form = obj + 0x1BE;
        if (*form != 0xFF)
        {
            set_slot_value(0x5F, -1);
            *form ^= 1;
            obj_load_record(*(void **)(obj + 0x30), *form, -1, 0, 0);
            sprite_update_cd0(*(void **)(obj + 0x30));
        }
    }
}

/* An OAM sprite object (create_obj_de4), as in code_08128B60.c. */
struct SpriteObj
{
    u16 x;
    u16 y;
    u8 filler4[0xA];
    u16 attr2;
    u8 unk10;
    u8 filler11;
    u8 unk12;
    u8 filler13[0xC];
    u8 unk1F;
    u8 filler20[9];
    u8 unk29;
};

struct Bits1F
{
    u8 f0 : 2;
    u8 f2 : 2;
    u8 f4 : 2;
    u8 f6 : 2;
} __attribute__((packed));

struct Bits10
{
    u8 b0 : 1;
    u8 b1_5 : 5;
    u8 b6_7 : 2;
} __attribute__((packed));

struct Bits12
{
    u8 b0 : 1;
    u8 b1_2 : 2;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5_7 : 3;
} __attribute__((packed));

struct Bits29
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2_4 : 3;
    u8 b5 : 1;
    u8 b6_7 : 2;
} __attribute__((packed));

static inline struct Bits1F *bits1F(struct SpriteObj *p)
{
    return (struct Bits1F *)&p->unk1F;
}

static inline struct Bits10 *bits10(struct SpriteObj *p)
{
    return (struct Bits10 *)&p->unk10;
}

static inline struct Bits12 *bits12(struct SpriteObj *p)
{
    return (struct Bits12 *)&p->unk12;
}

static inline struct Bits29 *bits29(struct SpriteObj *p)
{
    return (struct Bits29 *)&p->unk29;
}

/* Byte 0x208 of the party state: bit 2 is the bro shown first. */
struct PartyBits208
{
    u8 b0_1 : 2;
    u8 row : 1;
    u8 rest : 5;
} __attribute__((packed));

/* A ROM table entry (rom_table_ptr): bits 0-8 are the object's tile count. */
struct RomTableEntry
{
    u32 tiles : 9;
    u32 rest : 23;
};

/* Screen positions (x, y) of the window's sprites. */
struct LayoutPos
{
    u8 x;
    u8 y;
    u8 filler2[2];
};

/* An item's sprite: create_obj_de4 index and obj_load_record record. */
struct SymbolEntry
{
    u32 unk0;
    u16 sprite;
    u16 filler6;
    u32 record;
};

/* The bros' sprites in gUnk_03000FF8 (as in code_08128B60.c). */
struct BroSprite
{
    u16 kind;
    u8 record;
    u8 frame;
    u8 filler4[4];
};

struct ObjList
{
    u8 filler0[0x3C];
    void *unk3C;
};

/* The window object whose sprites window_obj_create_sprites makes. */
struct SpriteWindow
{
    u8 filler0[0x14];
    u8 *party;
    u8 filler18[0x30 - 0x18];
    struct SpriteObj *cursor;
    struct SpriteObj *page;
    struct SpriteObj *title;
    struct SpriteObj *bro;
    struct SpriteObj *item;
    struct SpriteObj *bros[2];
    struct SpriteObj *marks[2];
    struct SpriteObj *mark;
    struct SpriteObj *keys[4];
    struct SpriteObj *beans[7];
    struct SpriteObj *badge;
    u8 filler88[0xA6 - 0x88];
    u8 itemIds[0x148 - 0xA6];
    u8 slots[7];
    u8 page14F;
    u8 filler150;
    u8 mode151;
    u8 filler152[0x189 - 0x152];
    u8 cursor189;
    u8 count18A;
    u8 order18B[7];
    u8 hasItem192;
    u8 filler193;
    u8 itemPos194;
    u8 filler195[0x1BE - 0x195];
    u8 form1BE;
    u8 sel1BF[2];
};

extern const struct LayoutPos gLayoutTable[];
extern const struct SymbolEntry gSymbolTable[];
extern u32 gUnk_03000D48;
extern u8 gUnk_0203FFB8[];
void *create_obj_de4(u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);
u32 find_or_alloc_obj_slots(u32 a, u32 b, u32 c, u32 d, u32 e, void *f, s32 g);
u32 *rom_table_ptr(u32 bank, u32 index);
u16 read_var(u16 id);
void update_obj_list(void);
void obj_list_pass_0a8c(void);

// Creates the sprites of the save/status window: the cursor and page sprites, then (when the
// save has the extra items on) the key marks, the beans and the item sprite, the brother
// sprites and the title, and finally refreshes the object list.
void window_obj_create_sprites(struct SpriteWindow *obj)
{
    u8 *party;
    s32 i;
    s32 k;

    party = obj->party;
    find_or_alloc_obj_slots(5, 0x6000, 0, 0, 0, obj->slots, -1);
    obj->cursor = create_obj_de4(5, 0x6000, 1, -1, -1, -1, -1);
    obj_load_record(obj->cursor, 0, -1, 0, 0);
    sprite_update_cd0(obj->cursor);
    if (obj->mode151 != 0xFF)
    {
        if (obj->page14F == 0)
        {
            obj->cursor->x = 0x18;
            obj->cursor->y = obj->cursor189 * 24 + 0x46 - obj->count18A * 8;
            bits1F(obj->cursor)->f0 = 1;
            bits1F(obj->cursor)->f2 = 1;
            bits1F(obj->cursor)->f4 = 1;
            bits1F(obj->cursor)->f6 = 1;
        }
    }
    else
    {
        obj->cursor->x = 0x18;
        obj->cursor->y = obj->cursor189 * 24 + 0x46 - obj->count18A * 8;
        bits1F(obj->cursor)->f0 = 1;
        bits1F(obj->cursor)->f2 = 1;
        bits1F(obj->cursor)->f4 = 1;
        bits1F(obj->cursor)->f6 = 1;
    }
    obj->cursor->attr2 = 0xEFFF;
    bits10(obj->cursor)->b1_5 = 0;
    bits29(obj->cursor)->b1 = 0;
    bits29(obj->cursor)->b5 = 0;

    obj->page = create_obj_de4(5, 0x6000, 1, -1, -1, -1, -1);
    if (obj->mode151 != 0xFF && obj->page14F != 0)
        obj_load_record(obj->page, obj->page14F + 1, -1, 0, 0);
    else
        obj_load_record(obj->page, 1, -1, 0, 0);
    sprite_update_cd0(obj->page);
    obj->page->x = 0x18;
    if (obj->mode151 != 0xFF && obj->page14F != 0)
    {
        obj->page->y = 0x10;
        bits12(obj->page)->b4 = 1;
    }
    else
    {
        obj->page->y = obj->cursor189 * 24 + 0x46 - obj->count18A * 8;
    }
    obj->page->attr2 = 0xEFFF;
    bits1F(obj->page)->f0 = 1;
    bits1F(obj->page)->f2 = 1;
    bits1F(obj->page)->f4 = 1;
    bits1F(obj->page)->f6 = 1;
    bits10(obj->page)->b1_5 = 0;
    bits29(obj->page)->b1 = 0;
    bits29(obj->page)->b5 = 0;

    obj->badge = create_obj_de4(5, 0x6000, 1, -1, -1, -1, -1);
    obj_load_record(obj->badge, 6, -1, 0, 0);
    obj->badge->x = 0x6C;
    obj->badge->y = 0x10;
    obj->badge->attr2 = 0xEFFF;
    bits1F(obj->badge)->f0 = 0;
    bits1F(obj->badge)->f2 = 0;
    bits1F(obj->badge)->f4 = 0;
    bits1F(obj->badge)->f6 = 0;
    bits10(obj->badge)->b1_5 = 0;
    bits29(obj->badge)->b1 = 0;
    bits29(obj->badge)->b5 = 0;
    bits12(obj->badge)->b1_2 = 2;

    if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x225) && obj->mode151 == 0xFF && obj->form1BE != 0xFF)
    {
        find_or_alloc_obj_slots(7, 0x80B2, 0, 0, 0, obj->slots, -1);
        for (i = 0; i < 2; i++)
        {
            obj->marks[i] = create_obj_de4(7, 0x80D8, 1, -1, -1, -1, -1);
            if ((read_var(0x1BC8) == 0x16 || read_var(0x1BC8) == 0x19) && i == 0)
                obj_load_record(obj->marks[i], 2, -1, 0, 0);
            else
                obj_load_record(obj->marks[i], i, -1, 0, 0);
            if (read_var(0x1BC8) == 0x16 && i == 0)
            {
                obj->marks[i]->x = gLayoutTable[21].x;
                obj->marks[i]->y = gLayoutTable[21].y;
            }
            else if (read_var(0x1BC8) == 0x19 && i == 0)
            {
                obj->marks[i]->x = gLayoutTable[25].x;
                obj->marks[i]->y = gLayoutTable[25].y;
            }
            else
            {
                if (obj->sel1BF[0] == obj->sel1BF[1])
                {
                    struct SpriteObj *mark = obj->marks[i];
                    s32 x = gLayoutTable[obj->sel1BF[i]].x + (i != 0 ? -5 : 6);

                    mark->x = x;
                }
                else
                {
                    obj->marks[i]->x = gLayoutTable[obj->sel1BF[i]].x;
                }
                obj->marks[i]->y = gLayoutTable[obj->sel1BF[i]].y;
            }
            if (i == ((struct PartyBits208 *)&party[0x208])->row)
                obj->marks[i]->attr2 = 0xDFFF;
            else
                obj->marks[i]->attr2 = 0xEFFF;
            bits1F(obj->marks[i])->f0 = 0;
            bits1F(obj->marks[i])->f2 = 0;
            bits1F(obj->marks[i])->f4 = 0;
            bits1F(obj->marks[i])->f6 = 0;
            bits10(obj->marks[i])->b1_5 = 0;
            bits29(obj->marks[i])->b1 = 0;
            bits29(obj->marks[i])->b5 = 0;
        }

        find_or_alloc_obj_slots(7, 0x80B4, 0, 0, 0, obj->slots, -1);
        if ((u16)(read_var(0x1B9A) & 0x80) != 0)
        {
            u8 bit = 1;
            s32 j;

            for (j = 0; j < 4; j++, bit <<= 1)
            {
                s32 slot = j + 26;

                if ((read_var(0x1B9A) & bit) == 0)
                {
                    obj->keys[j] = create_obj_de4(7, 0x80DA, 1, -1, -1, -1, -1);
                    obj_load_record(obj->keys[j], j, -1, 0, 0);
                    if (j == 0 && (read_var(0x1B9A) & 0x40))
                    {
                        obj->keys[j]->x = gLayoutTable[slot + 4].x;
                        obj->keys[j]->y = gLayoutTable[slot + 4].y;
                    }
                    else
                    {
                        obj->keys[j]->x = gLayoutTable[slot].x;
                        obj->keys[j]->y = gLayoutTable[slot].y;
                    }
                    bits1F(obj->keys[j])->f0 = 1;
                    bits1F(obj->keys[j])->f2 = 1;
                    bits1F(obj->keys[j])->f4 = 1;
                    bits1F(obj->keys[j])->f6 = 1;
                    obj->keys[j]->attr2 = 0xEFFF;
                    bits10(obj->keys[j])->b1_5 = 0;
                    bits29(obj->keys[j])->b1 = 0;
                    bits29(obj->keys[j])->b5 = 0;
                }
            }
        }
        else if (read_var(0x1BC8) != 0 && read_var(0x1BC8) != 0x19)
        {
            obj->mark = create_obj_de4(7, 0x80DB, 1, -1, -1, -1, -1);
            obj_load_record(obj->mark, 0, -1, 0, 0);
            obj->mark->x = gLayoutTable[read_var(0x1BC8)].x;
            obj->mark->y = gLayoutTable[read_var(0x1BC8)].y;
            bits1F(obj->mark)->f0 = 1;
            bits1F(obj->mark)->f2 = 1;
            bits1F(obj->mark)->f4 = 1;
            bits1F(obj->mark)->f6 = 1;
            obj->mark->attr2 = 0xEFFF;
            bits10(obj->mark)->b1_5 = 0;
            bits29(obj->mark)->b1 = 0;
            bits29(obj->mark)->b5 = 0;
        }

        if (read_var(0x1B9E) & 0x80)
        {
            u8 bit = 1;
            s32 j;

            find_or_alloc_obj_slots(7, 0x80B3, 0, 0, 0, obj->slots, -1);
            for (j = 0; j < 7; j++, bit <<= 1)
            {
                s32 slot = j + 31;

                if ((read_var(0x1B9E) & bit) == 0)
                {
                    obj->beans[j] = create_obj_de4(7, 0x80D9, 1, -1, -1, -1, -1);
                    obj_load_record(obj->beans[j], j, -1, 0, 0);
                    obj->beans[j]->x = gLayoutTable[slot].x;
                    obj->beans[j]->y = gLayoutTable[slot].y;
                    bits1F(obj->beans[j])->f0 = 1;
                    bits1F(obj->beans[j])->f2 = 1;
                    bits1F(obj->beans[j])->f4 = 1;
                    bits1F(obj->beans[j])->f6 = 1;
                    obj->beans[j]->attr2 = 0xEFFF;
                    bits10(obj->beans[j])->b1_5 = 0;
                    bits29(obj->beans[j])->b1 = 0;
                    bits29(obj->beans[j])->b5 = 0;
                }
            }
        }
    }

    find_or_alloc_obj_slots(5, 0x6002, 0, 0, 0, obj->slots, -1);
    if ((party[0x208] & 0x50) == 0)
    {
        if ((party[0x208] & 4) == 0)
            obj->bro = create_obj_de4(5, 0x6003, 1, -1, -1, -1, -1);
        else
            obj->bro = create_obj_de4(5, 0x6004, 1, -1, -1, -1, -1);
    }
    else
    {
        obj->bro = create_obj_de4(5, 0x6002, 1, -1, -1, -1, -1);
    }
    obj_load_record(obj->bro, 1, -1, 0, 0);
    obj->bro->x = 0x28;
    obj->bro->y = 0x2E;
    obj->bro->attr2 = 0xEFFF;
    bits1F(obj->bro)->f0 = 1;
    bits1F(obj->bro)->f2 = 1;
    bits1F(obj->bro)->f4 = 1;
    bits1F(obj->bro)->f6 = 1;
    bits10(obj->bro)->b1_5 = 0;
    bits29(obj->bro)->b1 = 0;
    bits29(obj->bro)->b5 = 0;

    if (obj->hasItem192 != 0)
    {
        obj->item = create_obj_de4(7, gSymbolTable[obj->itemIds[obj->order18B[obj->itemPos194]]].sprite, 1, -1, -1, -1, -1);
        obj_load_record(obj->item, gSymbolTable[obj->itemIds[obj->order18B[obj->itemPos194]]].record, -1, 0, 0);
        obj->item->x = 0xC8;
        obj->item->y = 0x34;
        obj->item->attr2 = 0xEFFF;
        bits1F(obj->item)->f0 = 1;
        bits1F(obj->item)->f2 = 1;
        bits1F(obj->item)->f4 = 1;
        bits1F(obj->item)->f6 = 1;
        bits10(obj->item)->b1_5 = 0;
        bits29(obj->item)->b1 = 0;
        bits29(obj->item)->b5 = 0;
    }

    for (k = 0; k < 2; k++)
    {
        if (((struct BroSprite *)gUnk_03000FF8)[k].kind == 0
            || ((party[0x208] & 0x50) == 0 && ((struct PartyBits208 *)&party[0x208])->row != k))
        {
            find_or_alloc_obj_slots(5, 0x6002, 0, 0, 0, obj->slots, -1);
            obj->bros[k] = create_obj_de4(5, 0x6006, 1, -1, -1, -1, -1);
            obj_load_record(obj->bros[k], k, -1, 0, 0);
            sprite_update_cd0(obj->bros[k]);
            obj->bros[k]->x = 0xCC - k * 0x60;
            obj->bros[k]->y = 0x50;
            obj->bros[k]->attr2 = 0xEFFF;
            bits1F(obj->bros[k])->f0 = 3;
            bits1F(obj->bros[k])->f2 = 3;
            bits1F(obj->bros[k])->f4 = 3;
            bits1F(obj->bros[k])->f6 = 3;
            bits10(obj->bros[k])->b1_5 = 0;
            bits29(obj->bros[k])->b1 = 0;
            bits29(obj->bros[k])->b5 = 0;
        }
        else
        {
            find_or_alloc_obj_slots(0, ((struct RomTableEntry *)rom_table_ptr(0, ((struct BroSprite *)gUnk_03000FF8)[k].kind))->tiles, 0, 0, 0, obj->slots, -1);
            obj->bros[k] = create_obj_de4(0, ((struct BroSprite *)gUnk_03000FF8)[k].kind, 1, -1, -1, -1, -1);
            obj_load_record(obj->bros[k], ((struct BroSprite *)gUnk_03000FF8)[k].record, -1, 0, 0);
            obj_load_record(obj->bros[k], ((struct BroSprite *)gUnk_03000FF8)[k].record, ((struct BroSprite *)gUnk_03000FF8)[k].frame, 0, 0);
            sprite_update_cd0(obj->bros[k]);
            obj->bros[k]->x = 0xCC - k * 0x60;
            obj->bros[k]->y = 0x50;
            obj->bros[k]->attr2 = 0xEFFF;
            bits1F(obj->bros[k])->f0 = 3;
            bits1F(obj->bros[k])->f2 = 3;
            bits1F(obj->bros[k])->f4 = 3;
            bits1F(obj->bros[k])->f6 = 3;
            bits10(obj->bros[k])->b1_5 = 0;
            bits29(obj->bros[k])->b1 = 0;
            bits29(obj->bros[k])->b5 = 0;
            bits12(obj->bros[k])->b4 = 1;
            bits12(obj->bros[k])->b1_2 = 1;
        }
    }

    obj->title = create_obj_de4(5, 0x6001, 1, -1, -1, -1, -1);
    obj_load_record(obj->title, 0, -1, 0, 0);
    sprite_update_cd0(obj->title);
    obj->title->x = 0x78;
    obj->title->y = 0x20;
    obj->title->attr2 = 0xEFFF;
    bits1F(obj->title)->f0 = 0;
    bits1F(obj->title)->f2 = 0;
    bits1F(obj->title)->f4 = 0;
    bits1F(obj->title)->f6 = 0;
    bits10(obj->title)->b1_5 = 0;
    bits29(obj->title)->b1 = 0;
    bits29(obj->title)->b5 = 0;
    bits12(obj->title)->b1_2 = 1;
    bits12(obj->title)->b4 = 1;
    update_obj_list();
    obj_list_pass_0a8c();
    ((void (*)(void *, void *))gUnk_03000D48)(((struct ObjList *)gUnk_0203FFB8)->unk3C,
        (u8 *)((struct ObjList *)gUnk_0203FFB8)->unk3C + 0xA14);
}

/* Party overview screen: the play time (hours:minutes:seconds from the frame counter, or 99:59 once it is too big), the three party members' HP, BP and portraits, and the list of stored items, all as OAM sprites. Returns the next free OAM index. */
NONMATCH("asm/code_0811C1E8/draw_party_overview.s", u32 draw_party_overview(u8 *screen, u32 oam))
{
    u16 tiles[2] = { gUnk_03000FF8[4] ? 0x270 : 0x110, gUnk_03000FF8[0xC] ? 0x270 : 0x110 };
    u8 pals[2] = { gUnk_03000FF8[4] ? 7 : 6, gUnk_03000FF8[0xC] ? 7 : 6 };
    u32 frames;
    s32 time;
    s32 value;
    s32 i;
    u32 digitX;
    s32 row;
    s32 item;
    s32 nextItem;

    if (screen[0x188] != 0)
        oam = draw_bro_levels(screen, oam);
    oam = draw_decimal_sprites(0x10, *(u16 *)(gParty + 0x88), oam, 0x6C, 8, 4, -1, 7);
    frames = gSys.frames;
    if (frames > 0x014988F0)
    {
        oam = draw_decimal_sprites(2, 99, oam, 0x9E, 8, 2, -1, 6);
        oam = draw_decimal_sprites(2, 59, oam, 0xAC, 8, 2, -1, 6);
    }
    else
    {
        time = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(frames, 60);
        for (i = 0; i <= 1; i++)
        {
            digitX = 0xAC;
            time = time / 60;
            value = MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(time, i != 0 ? 99 : 60);
            if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(value, 10) == 0)
            {
                oam = draw_decimal_sprites(2, 0, oam, (u16)(0xAC - i * 14), 8, 1, -1, -1);
                digitX = 0xB2;
            }
            oam = draw_decimal_sprites(2, value, oam, (u16)(digitX - i * 14), 8, 2, -1, 6);
        }
    }
    oam = draw_sprite(oam, 0xA9, 8, 0, 2, 0, 0x4A, 2, 1, 0, 0);
    oam = draw_sprite(oam, 0x60, 0, 0, 1, 3, 0x100, 2, 1, 0, 0);
    oam = draw_sprite(oam, 0xA0, 0, 0, 0, 2, 0x120, 2, 1, 0, 0);
    oam = draw_sprite(oam, 0x20, 0, 0, 1, 3, 0x160, 2, 4, 0, 0);
    oam = draw_sprite(oam, 0xC0, 0, 0, 0, 2, 0x184, 2, 4, 0, 0);
    oam = draw_sprite(oam, 0xB0, 0x10, 0, 0, 1, 0x180, 2, 4, 0, 0);
    oam = draw_sprite(oam, 0x72, 0x67, 0, 0, 2, 0x194, 2, 4, 0, 0);
    oam = draw_sprite(oam, 0x72, 0x87, 0, 1, 1, 0x1A4, 2, 4, 0, 0);
    row = 0;
    for (item = 0; item < screen[0x18A]; item++, row++)
    {
        if (item == 0 && test_flag(gUnk_03000FC0 + 0x38C, 0, 0x225) == 0)
            row++;
        if (screen[0x189] != screen[0x18A] - (nextItem = item + 1))
            oam = draw_sprite(oam, 8, (s16)(screen[0x18A] * 16 + 0x20 - item * 24), 0, 0, 2, (u16)(0xB0 - row * 16), 2, 3, 0, 0);
        oam = draw_sprite(oam, 0x10, (s16)(screen[0x18A] * 16 + 0x30 - item * 24), 0, 0, 1, 0x68, 2, 5, 0, 0);
    }
    {
        s32 member;

        for (member = 0; member <= 1; member++)
        {
            oam = draw_decimal_sprites(8, ((struct Party *)gParty)->members[member].hp, oam, (u16)(0xA0 - member * 0x60), 0x50, 3, -1, -1);
            oam = draw_decimal_sprites(8, ((struct Party *)gParty)->members[member].hpMax, oam, (u16)(0xC0 - member * 0x60), 0x54, 3, -1, -1);
            oam = draw_sprite(oam, (s16)(0xB9 - member * 0x60), 0x58, 0, 0, 0, 0x49, 1, 0, 0, 0);
            oam = draw_decimal_sprites(8, ((struct Party *)gParty)->members[member].bp, oam, (u16)(0xA0 - member * 0x60), 0x68, 3, -1, -1);
            oam = draw_decimal_sprites(8, ((struct Party *)gParty)->members[member].bpMax, oam, (u16)(0xC0 - member * 0x60), 0x6C, 3, -1, -1);
            oam = draw_sprite(oam, (s16)(0xB9 - member * 0x60), 0x70, 0, 0, 0, 0x49, 1, 0, 0, 0);
            oam = draw_sprite(oam, (s16)(0xBC - member * 0x60), 0x2C, 0, 0, 2, (u16)(tiles[member] + 0x20), 3, pals[member], 0, 0);
            oam = draw_sprite(oam, (s16)(0xBC - member * 0x60), 0x4C, 0, 1, 1, (u16)(tiles[member] + 0x30), 3, pals[member], 0, 0);
            oam = draw_sprite(oam, (s16)(0x80 - member * 0x60), 0x50, 0, 1, 2, 0xC0, 2, 2, 0, 0);
            oam = draw_sprite(oam, (s16)(0x80 - member * 0x60), 0x68, 0, 1, 2, 0xC8, 2, 2, 0, 0);
        }
    }
    return oam;
}
END_NONMATCH
