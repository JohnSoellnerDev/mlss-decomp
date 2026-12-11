#include "global.h"
#include "ram_routines.h"

struct TaskObj
{
    u8 filler0[0x18];
    const void *classPtr18;
};

struct SaveEntry
{
    u8 filler0[0x12];
    u16 unk12;
    u8 filler14[0x17 - 0x14];
    u8 unk17;
    u8 filler18[0x1C - 0x18];
};

struct SaveScreen
{
    u8 unk0;
    u8 filler1[0x13];
    void *unk14;
    u8 filler18[0x48 - 0x18];
    void *unk48;
    u8 filler4C[0xE4 - 0x4C];
    u16 unkE4;
    u16 unkE6;
    u8 filler0E8[0xEE - 0xE8];
    u8 unkEE;
    u8 unkEF;
    u8 filler0F0[0xF1 - 0xF0];
    u8 unkF1;
    u8 filler0F2[0xF3 - 0xF2];
    u8 unkF3;
    u8 filler0F4[0xFA - 0xF4];
    s8 unkFA;
    u8 filler0FB[0x100 - 0xFB];
    struct SaveEntry entries[3];
    u8 unk154[3];
    u8 unk157;
    u8 filler158[0x15C - 0x158];
    void *child15C;
};

struct ObjList
{
    u8 filler0[0x3C];
    void *unk3C;
};

struct SysPal
{
    u8 filler0[0x880];
    u32 unk880;
    u32 unk884;
    u8 filler888[0x8C0 - 0x888];
    u8 lang;
};

struct Quad
{
    u32 w[4];
};

struct SpriteListEnt
{
    u16 kind;
    u8 record;
    u8 frame;
    u8 filler4[4];
};

struct SpriteListRow
{
    struct SpriteListEnt ent[3];
    u8 mode;
    u8 filler19[3];
};

struct SpriteListObj
{
    u8 filler0[0x1C];
    void *unk1C;
    void *unk20[6];
    void *unk38[4];
    u8 filler48[0xEC - 0x48];
    u16 unkEC;
    u8 filler0EE[0xF1 - 0xEE];
    u8 unkF1;
    u8 unkF2;
    u8 filler0F3[0xFA - 0xF3];
    s8 unkFA;
    u8 filler0FB[0x100 - 0xFB];
    struct SpriteListRow unk100[3];
};

struct SpriteObj
{
    u16 attr0;
    u16 attr1;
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

static inline struct Bits1F *bits1F(void *p)
{
    return (struct Bits1F *)&((struct SpriteObj *)p)->unk1F;
}

static inline struct Bits10 *bits10(void *p)
{
    return (struct Bits10 *)&((struct SpriteObj *)p)->unk10;
}

static inline struct Bits12 *bits12(void *p)
{
    return (struct Bits12 *)&((struct SpriteObj *)p)->unk12;
}

static inline struct Bits29 *bits29(void *p)
{
    return (struct Bits29 *)&((struct SpriteObj *)p)->unk29;
}

extern const struct Quad gSetupTable[];
extern u8 gSys[];
extern u32 gUnk_03000FFC;
extern const u8 gSaveScreenChildClass[];
extern u8 gUnk_0203FFB8[];
extern u32 gUnk_03000D48;
extern u32 gUnk_03000D4C;

void task_insert(void *node, u8 kind, u32 data);
void save_slot_info(void *out, u8 slot);
void sub_08115F54(void *child, u32 a1, u32 a2, u32 a3, u32 a4, u32 a5, u32 a6, u32 a7);
u32 sub_obj_running(void *menu);
void set_slot_fields(u32 idx, u8 level, u8 period);
void set_slot_target(u32 idx, u32 value, u32 mode);
u32 draw_two_values(void *oam, u8 a, u8 b, u32 flag);
void update_obj_list(void);
void obj_list_pass_0a8c(void);
void obj_redraw_box(struct SaveScreen *obj);
u32 draw_list_rows(struct SaveScreen *obj, u32 oam);
void cpu_set(const void *src, void *dst, u32 ctl);
u32 table_085213b8(u32 index);
void psg_wave_setup(u8 *base, u32 width, u32 x, u32 y, u32 glyph, s32 ch, u32 pal, u32 zero);
u32 text_sprites_b(u32 oam, u32 a, u32 b, u32 c);
u32 draw_member_status(u32 oam, u32 a, u32 b);
u32 draw_sprite(u32 oam, u32 x, u32 size, u32 zero, u32 a4, u32 a5, u32 a6, u32 a7, u32 a8, u32 a9, u32 a10);
void *create_obj_de4(u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void sprite_update_cd0(void *sprite);
u32 find_or_alloc_obj_slots(u32 a, u32 b, u32 c, u32 d, u32 e, void *f, s32 g);

struct AnimKeys
{
    u16 held;
    u16 pressed;
    u16 filler4;
    u16 repeat;
};

struct AnimObj
{
    u8 filler0[0x1C];
    struct SpriteObj *sprite;
    struct SpriteObj *rows[6];
    u8 filler38[0x50 - 0x38];
    struct AnimKeys *keys;
    u8 filler54[0xDC - 0x54];
    u16 unkDC;
    u16 unkDE;
    u8 filler0E0[0xE6 - 0xE0];
    u16 unkE6;
    u8 filler0E8[0xEA - 0xE8];
    u16 timer;
    u16 unkEC;
    u8 unkEE;
    u8 filler0EF;
    u8 unkF0;
    u8 unkF1;
    u8 unkF2;
    u8 unkF3;
    u8 unkF4;
    u8 unkF5[4];
    s8 cursor;
    s8 unkFA;
    u8 unkFB;
    u8 filler0FC[0x154 - 0xFC];
    u8 unk154[3];
    u8 unk157;
};

struct SysBits88A
{
    u8 bit0_2 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6_7 : 2;
} __attribute__((packed));

extern u16 gUnk_0200000C;
void set_slot_value(u32 id, s32 value);
u32 stash_sound_slots(u8 *dst, u32 value);
void obj_release_slots(void *sprite);
/* Per-frame step of the menu object: waits out the idle timer, plays the pending row animation,
   then moves the cursor and row selection from the pressed and repeated keys. Returns 1 or 2
   when the menu closes (A on the last entry, B on the top level), 0 while it runs. */
u32 obj_anim_step(struct AnimObj *obj)
{
    s8 *cursor;
    s8 *mode;
    s8 *flags;
    u8 *sel;
    u8 *sys;
    s8 bit;
    s32 cursorVal;
    s32 i;
    s32 selecting;

    if (obj->timer != 0)
    {
        if (++obj->timer > 0xB4)
        {
            if ((obj->keys->pressed & 3) != 0)
            {
                obj->timer = 0;
                obj->unkEE = 1;
                sprite_update_cd0(obj->sprite);
            }
            else if (obj->timer > 300)
            {
                obj->timer = 0;
                obj->unkEE = 1;
                sprite_update_cd0(obj->sprite);
            }
        }
        return 0;
    }
    if (obj->unkF2 != 0)
    {
        if (((obj->unkF1 >> obj->unkFA) & 1) == 0)
        {
            gUnk_0200000C = ((obj->unkDC >> 11) << 8) | 2;
            obj->unkE6 = 0x1D40;
        }
        else if (((obj->unkF3 >> obj->unkFA) & 1) != 0)
        {
            gUnk_0200000C = ((obj->unkDE >> 11) << 8) | 2;
            obj->unkE6 = 0x1D40;
        }
        else
        {
            obj->unkE6 = 0x1940;
        }
        *(u16 *)0x02000000 = obj->unkE6;
        obj->unkEE = 1;
        obj->unkF2 = 0;
        return 0;
    }

    if ((obj->keys->pressed & 1) != 0)
    {
        cursor = &obj->cursor;
        if (*cursor != 0)
        {
            mode = (s8 *)&obj->unkFB;
            if (*mode != 0)
            {
                if ((bit = *mode & 0x10) != 0)
                {
                    if ((*mode & 0xF) != 0)
                    {
                        set_slot_value(0x60, -1);
                        obj->unkEE = 1;
                        *mode = 0x20;
                        obj->sprite->attr0 = 0x2E;
                        obj->sprite->attr1 = 0x60;
                    }
                    else
                    {
                        set_slot_value(0x61, -1);
                        *mode = 0;
                        obj->sprite->attr0 = 0x22;
                        obj->sprite->attr1 = (*cursor - 1) * 12 + 0x28;
                        obj->unkEE = 1;
                    }
                }
                else if ((bit = *mode & 0x20) != 0)
                {
                    if (*mode == 0x21)
                    {
                        obj->unkF4 = stash_sound_slots(obj->unkF5, 0x1E);
                        obj->unkF0 = 3;
                        obj->unkEE = 1;
                        obj->unkEC = 0;
                        set_slot_value(0x60, -1);
                        obj_release_slots(obj->sprite);
                        sys = gSys;
                        ((struct SysBits88A *)&sys[0x88A])->bit5 = 0;
                        ((struct SysBits88A *)&sys[0x88A])->bit3 = 0;
                        return 1;
                    }
                    else
                    {
                        set_slot_value(0x61, -1);
                        *mode = 0;
                        obj->sprite->attr0 = 0x22;
                        obj->sprite->attr1 = (*cursor - 1) * 12 + 0x28;
                        obj->unkEE = 1;
                    }
                }
                else
                {
                    obj->unkF4 = stash_sound_slots(obj->unkF5, 0x1E);
                    obj->unkF0 = 2;
                    obj->unkEE = 1;
                    obj->unkEC = 0;
                    set_slot_value(0x60, -1);
                    obj_release_slots(obj->sprite);
                    sys = gSys;
                    ((struct SysBits88A *)&sys[0x88A])->bit5 = 0;
                    ((struct SysBits88A *)&sys[0x88A])->bit3 = 0;
                    return 1;
                }
            }
            else
            {
                cursorVal = *cursor;
                switch (cursorVal - 1)
                {
                case 0:
                    set_slot_value(0x60, -1);
                    return 2;
                case 1:
                    if (obj->unk157 == 0)
                    {
                        obj->timer = 1;
                        obj_release_slots(obj->sprite);
                    }
                    else
                    {
                        set_slot_value(0x60, -1);
                        *mode = 1;
                        obj->sprite->attr0 = (obj->unk154[cursorVal - 2] << 5) + 0x20;
                        obj->sprite->attr1 = 0x16;
                    }
                    obj->unkEE = 1;
                    break;
                case 2:
                    set_slot_value(0x60, -1);
                    obj->unkEE = 1;
                    *mode = 0x10;
                    obj->sprite->attr0 = 0x2E;
                    obj->sprite->attr1 = 0x60;
                    break;
                case 3:
                    set_slot_value(0x61, -1);
                    obj->sprite->attr0 = (obj->unkFA << 5) + 0x20;
                    obj->sprite->attr1 = 0x16;
                    *cursor = 0;
                    obj->unkEE = 1;
                    break;
                }
            }
        }
        else
        {
            set_slot_value(0x60, -1);
            obj->unkEE = 1;
            *cursor = 1;
            obj->sprite->attr0 = 0x22;
            obj->sprite->attr1 = (*cursor - 1) * 12 + 0x28;
        }
    }
    else if ((obj->keys->pressed & 2) != 0)
    {
        if (obj->cursor != 0)
        {
            set_slot_value(0x61, -1);
            if (*(s8 *)&obj->unkFB != 0)
            {
                *(s8 *)&obj->unkFB = 0;
                obj->sprite->attr0 = 0x22;
                obj->sprite->attr1 = (obj->cursor - 1) * 12 + 0x28;
            }
            else
            {
                obj->cursor = 0;
                obj->sprite->attr0 = (obj->unkFA << 5) + 0x20;
                obj->sprite->attr1 = 0x16;
            }
            obj->unkEE = 1;
        }
        else
        {
            set_slot_value(0x61, -1);
            obj->unkF0 = 1;
            return 2;
        }
    }
    else
    {
        flags = (s8 *)&obj->unkFB;
        selecting = *flags & 0x30;
        sel = (u8 *)flags;
        if (selecting != 0)
        {
            if ((obj->keys->pressed & 0x80) != 0)
            {
                if ((*flags & 0xF) != 0)
                    *flags &= ~0xF;
                else
                    *flags = (*flags & ~0xF) + 1;
                set_slot_value(0x5F, -1);
                obj->sprite->attr0 = 0x2E;
                obj->sprite->attr1 = 0x60 - (*sel & 0xF) * 13;
            }
            else if ((obj->keys->pressed & 0x40) != 0)
            {
                if ((*flags & 0xF) != 0)
                    *flags &= ~0xF;
                else
                    *flags = (*flags & ~0xF) + 1;
                set_slot_value(0x5F, -1);
                obj->sprite->attr0 = 0x2E;
                obj->sprite->attr1 = 0x60 - (*sel & 0xF) * 13;
            }
        }
        else if ((obj->keys->repeat & 0x20) != 0)
        {
            if (obj->cursor == 0)
            {
                set_slot_value(0x5F, -1);
                if (((obj->unkF1 >> obj->unkFA) & 1) != 0)
                {
                    obj->rows[obj->unkFA * 2]->attr1 = 0xB4;
                    obj->rows[obj->unkFA * 2 + 1]->attr1 = 0xB4;
                }
                if (--obj->unkFA < 0)
                    obj->unkFA = 2;
                if (((obj->unkF1 >> obj->unkFA) & 1) != 0)
                {
                    obj->rows[obj->unkFA * 2]->attr1 = 0x68;
                    obj->rows[obj->unkFA * 2 + 1]->attr1 = 0x68;
                }
                obj->sprite->attr0 = (obj->unkFA << 5) + 0x20;
                obj->sprite->attr1 = 0x16;
                obj->unkF2 = 1;
            }
            else if (*flags != 0)
            {
                if (obj->unk157 == 2)
                    set_slot_value(0x5F, -1);
                if (--*flags <= 0)
                    *flags = obj->unk157;
                obj->sprite->attr0 = (obj->unk154[*flags - 1] << 5) + 0x20;
                obj->sprite->attr1 = 0x16;
            }
        }
        else if ((obj->keys->repeat & 0x10) != 0)
        {
            if (obj->cursor == 0)
            {
                set_slot_value(0x5F, -1);
                if (((obj->unkF1 >> obj->unkFA) & 1) != 0)
                {
                    obj->rows[obj->unkFA * 2]->attr1 = 0xB4;
                    obj->rows[obj->unkFA * 2 + 1]->attr1 = 0xB4;
                }
                if (++obj->unkFA > 2)
                    obj->unkFA = 0;
                if (((obj->unkF1 >> obj->unkFA) & 1) != 0)
                {
                    for (i = 0; i < 2; i++)
                    {
                        obj->rows[obj->unkFA * 2]->attr1 = 0x68;
                        obj->rows[obj->unkFA * 2 + 1]->attr1 = 0x68;
                    }
                }
                obj->sprite->attr0 = (obj->unkFA << 5) + 0x20;
                obj->sprite->attr1 = 0x16;
                obj->unkF2 = 1;
            }
            else if (*flags != 0)
            {
                if (obj->unk157 == 2)
                    set_slot_value(0x5F, -1);
                if (++*flags >= obj->unk157 + 1)
                    *flags = 1;
                obj->sprite->attr0 = (obj->unk154[*flags - 1] << 5) + 0x20;
                obj->sprite->attr1 = 0x16;
            }
        }
        else if ((obj->keys->repeat & 0x40) != 0)
        {
            if (obj->cursor != 0 && *flags == 0)
            {
                set_slot_value(0x5F, -1);
                if (((obj->unkF1 >> obj->unkFA) & 1) != 0)
                {
                    if (--obj->cursor <= 0)
                        obj->cursor = 4;
                }
                else if (obj->cursor == 1)
                    obj->cursor = 4;
                else
                    obj->cursor = 1;
                obj->sprite->attr0 = 0x22;
                obj->sprite->attr1 = (obj->cursor - 1) * 12 + 0x28;
            }
        }
        else if ((obj->keys->repeat & 0x80) != 0)
        {
            if (obj->cursor != 0 && *flags == 0)
            {
                set_slot_value(0x5F, -1);
                if (((obj->unkF1 >> obj->unkFA) & 1) != 0)
                {
                    if (++obj->cursor > 4)
                        obj->cursor = 1;
                }
                else if (obj->cursor == 4)
                    obj->cursor = 1;
                else
                    obj->cursor = 4;
                obj->sprite->attr0 = 0x22;
                obj->sprite->attr1 = (obj->cursor - 1) * 12 + 0x28;
            }
        }
    }
    return 0;
}

NONMATCH("asm/code_081272CC/obj_build_sprite_list.s", void obj_build_sprite_list(struct SpriteListObj *obj))
{
    struct Quad tableA;
    struct Quad tableB;
    u8 *flag;
    s32 k;
    s32 zero;

    tableA = gSetupTable[0];
    tableB = *(const struct Quad *)((u32)gSetupTable + sizeof(struct Quad));
    flag = &obj->unkF2;
    if (*flag == 0)
    {
        find_or_alloc_obj_slots(5, 0x6003, 0, 0, 0, (u8 *)obj + 0x4C, -1);
        obj->unk1C = create_obj_de4(5, 0x6005, 0, -1, -1, -1, -1);
        obj_load_record(obj->unk1C, 0, -1, 0, 0);
        sprite_update_cd0(obj->unk1C);
        ((struct SpriteObj *)obj->unk1C)->attr0 = ((s8)obj->unkFA << 5) + 0x20;
        ((struct SpriteObj *)obj->unk1C)->attr1 = 0x16;
        ((struct SpriteObj *)obj->unk1C)->attr2 = 0xEFFF;
        bits1F(obj->unk1C)->f0 = 0;
        bits1F(obj->unk1C)->f2 = 0;
        bits1F(obj->unk1C)->f4 = 0;
        bits1F(obj->unk1C)->f6 = 0;
        bits10(obj->unk1C)->b1_5 = 0;
        bits29(obj->unk1C)->b1 = 0;
        bits29(obj->unk1C)->b5 = 0;
        *flag = 1;
    }
    else if (*flag == 1)
    {
        obj->unk38[obj->unkEC] = create_obj_de4(5, 0x6005, 0, -1, -1, -1, -1);
        obj_load_record(obj->unk38[obj->unkEC], obj->unkEC + 3, -1, 0, 0);
        sprite_update_cd0(obj->unk38[obj->unkEC]);
        ((struct SpriteObj *)obj->unk38[obj->unkEC])->attr0 = tableA.w[obj->unkEC];
        ((struct SpriteObj *)obj->unk38[obj->unkEC])->attr1 = tableB.w[obj->unkEC];
        ((struct SpriteObj *)obj->unk38[obj->unkEC])->attr2 = 0xEFFF;
        bits1F(obj->unk38[obj->unkEC])->f0 = 1;
        bits1F(obj->unk38[obj->unkEC])->f2 = 1;
        bits1F(obj->unk38[obj->unkEC])->f4 = 1;
        bits1F(obj->unk38[obj->unkEC])->f6 = 1;
        bits10(obj->unk38[obj->unkEC])->b1_5 = 0;
        bits29(obj->unk38[obj->unkEC])->b1 = 0;
        bits29(obj->unk38[obj->unkEC])->b5 = 0;
        bits12(obj->unk38[obj->unkEC])->b4 = 1;
        bits12(obj->unk38[obj->unkEC])->b1_2 = 1;
        if (++obj->unkEC == 4)
            obj->unkF2 = 2;
    }
    else
    {
        s32 i;

        for (i = 0; i < 3; i++)
        {
            for (k = 0; k < 2; k++)
            {
                if (obj->unk100[i].ent[k].kind != 0
                    && (obj->unk100[i].mode == 2 || obj->unk100[i].mode == k))
                {
                    obj->unk20[i * 2 + k] = create_obj_de4(0, obj->unk100[i].ent[k].kind, 1, -1, -1, -1, -1);
                    obj_load_record(obj->unk20[i * 2 + k], obj->unk100[i].ent[k].record, -1, 0, 0);
                    obj_load_record(obj->unk20[i * 2 + k], obj->unk100[i].ent[k].record,
                        obj->unk100[i].ent[k].frame, 0, 0);
                    sprite_update_cd0(obj->unk20[i * 2 + k]);
                    ((struct SpriteObj *)obj->unk20[i * 2 + k])->attr0 = 0xBC - k * 0x28;
                    ((struct SpriteObj *)obj->unk20[i * 2 + k])->attr1 = (i != 0) ? 0xB4 : 0x68;
                    ((struct SpriteObj *)obj->unk20[i * 2 + k])->attr2 = 0xEFFF;
                    bits1F(obj->unk20[i * 2 + k])->f0 = 3;
                    bits1F(obj->unk20[i * 2 + k])->f2 = 3;
                    bits1F(obj->unk20[i * 2 + k])->f4 = 3;
                    bits1F(obj->unk20[i * 2 + k])->f6 = 3;
                    bits10(obj->unk20[i * 2 + k])->b1_5 = 0;
                    bits29(obj->unk20[i * 2 + k])->b1 = 0;
                    bits29(obj->unk20[i * 2 + k])->b5 = 0;
                    bits12(obj->unk20[i * 2 + k])->b4 = 1;
                    bits12(obj->unk20[i * 2 + k])->b1_2 = 1;
                }
                else
                {
                    s32 bit = (obj->unkF1 >> i) & 1;
                    if (bit != 0)
                    {
                        find_or_alloc_obj_slots(5, 0x6002, 0, 0, 0, (u8 *)obj + 0x4C, -1);
                        obj->unk20[i * 2 + k] = create_obj_de4(5, 0x6006, 1, -1, -1, -1, -1);
                        obj_load_record(obj->unk20[i * 2 + k], k, -1, 0, 0);
                        sprite_update_cd0(obj->unk20[i * 2 + k]);
                        ((struct SpriteObj *)obj->unk20[i * 2 + k])->attr0 = 0xBC - k * 0x28;
                        ((struct SpriteObj *)obj->unk20[i * 2 + k])->attr1 = (i != 0) ? 0xB4 : 0x68;
                        ((struct SpriteObj *)obj->unk20[i * 2 + k])->attr2 = 0xEFFF;
                        bits1F(obj->unk20[i * 2 + k])->f0 = 3;
                        bits1F(obj->unk20[i * 2 + k])->f2 = 3;
                        bits1F(obj->unk20[i * 2 + k])->f4 = 3;
                        bits1F(obj->unk20[i * 2 + k])->f6 = 3;
                        bits10(obj->unk20[i * 2 + k])->b1_5 = 0;
                        bits29(obj->unk20[i * 2 + k])->b1 = 0;
                        bits29(obj->unk20[i * 2 + k])->b5 = 0;
                    }
                    else
                    {
                        obj->unk20[i * 2 + k] = (void *)bit;
                    }
                }
            }
        }
        zero = 0;
        update_obj_list();
        obj_list_pass_0a8c();
        ((void (*)(void *, void *))gUnk_03000D48)(((struct ObjList *)gUnk_0203FFB8)->unk3C,
            (u8 *)((struct ObjList *)gUnk_0203FFB8)->unk3C + 0xA14);
        obj->unkF2 = zero;
        obj->unkEC = zero;
    }
}
END_NONMATCH

u32 draw_list_rows(struct SaveScreen *obj, u32 oam)
{
    u32 rowY;
    unsigned tile;
    u8 *entry;
    u8 *member;
    s32 i;
    s32 shape;
    s32 y;

    entry = (u8 *)obj + obj->unkFA * 0x1C;
    oam = text_sprites_b(oam, entry[0x116], entry[0x117], *(u16 *)(entry + 0x110));
    member = (u8 *)obj + obj->unkFA * 0x1C;
    oam = draw_member_status(oam, member[0x104], member[0x10C]);
    for (i = 0; i < 3; i++)
    {
        y = 8;
        rowY = 0xD;
        tile = 0x52;
        shape = 1;
        if (obj->unkFA == i)
        {
            y = 0;
            rowY = 6;
            tile = 0x42;
            shape = 0;
        }
        if (((obj->unkF1 >> i) & 1) == 0)
        {
            oam = draw_sprite(oam, (s16)(i * 0x20 + 0x18), (s16)y, 0, shape, 2, (u16)(tile + 0x20), 2, 3, 0, 0);
        }
        else
        {
            oam = draw_sprite(oam, (s16)(i * 0x20 + 0x20), rowY, 0, 1, 0, (u16)(0x92 + i * 2), 2, 3, 0, 0);
            oam = draw_sprite(oam, (s16)(i * 0x20 + 0x18), (s16)y, 0, shape, 2, (u16)(tile + 0x38), 2, 3, 0, 0);
        }
    }
    return oam;
}

struct RedrawObj
{
    u8 filler0[0x54];
    void *unk54;
    void *unk58;
    void *unk5C;
    void *unk60;
    u8 filler64[0xBC - 0x64];
    u8 *unkBC;
    u8 filler0C0[0xE8 - 0xC0];
    u16 unkE8;
    u16 unkEA;
    u8 filler0EC[0xEE - 0xEC];
    u8 unkEE;
    u8 filler0EF[0xF0 - 0xEF];
    u8 unkF0;
    u8 unkF1;
    u8 filler0F2[0xFA - 0xF2];
    s8 unkFA;
    u8 unkFB;
    u8 filler0FC[0x100 - 0xFC];
    u8 unk100[3][0x1C];
    u8 filler154[0x160 - 0x154];
    u8 *unk160;
};

extern void *gLangTracksA[];
extern void *gLangTracksB[];

void draw_text(void *buf, u32 width, u32 x, u32 y, void *text, u32 palette);
void *free_list_alloc(void *heap, u32 size);
u32 vram_tile_index(void *addr);
void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
void free_list_move(void *head, void *block);
void fill_tile_rect(void *map, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f);
u32 area_table_lookup_081240AC(u16 entry);
void voice_setup_params(void *voice, void *src, u32 art, u32 zero, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f);
void *voice_set_data_ptr(void *voice, u32 a, u32 b, void *ptr);
u32 track_run(void *track);

static inline s32 track_more(const u8 *p)
{
    return p[0] != 0 || p[-1] == 0xFF;
}

/* The VRAM offset of the screen's tile blocks (obj->unk160 -> +0x28 -> +4 -> +0x194). */
#define cfg_value(obj) (*(u32 *)(*(u8 **)(*(u8 **)((obj)->unk160 + 0x28) + 4) + 0x194))

void obj_redraw_box(struct SaveScreen *self)
{
    struct RedrawObj *obj = (struct RedrawObj *)self;
    u32 mode = obj->unkEE;
    void **tbl;
    u8 idx;

    if (mode == 1)
    {
        tbl = gLangTracksA[((struct SysPal *)gSys)->lang];
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk58, 0xF20);
        if (obj->unkF0 > 1)
        {
            u32 i;

            idx = ((obj->unkF0 & mode) << 2) + 7;
            voice_setup_params((u8 *)obj + 0x64, obj->unk58, 0xB, 0, 0, 0, 0, 2, 5, 4);
            voice_set_data_ptr((u8 *)obj + 0x64, 0, 4, tbl[idx]);
            for (i = 0; ((u8 *)tbl[idx])[i] != 0 || ((u8 *)tbl[idx])[i - 1] == 0xFF; i++)
                track_run((u8 *)obj + 0x64);
        }
        else if (obj->unkEA != 0)
        {
            u32 i;

            voice_setup_params((u8 *)obj + 0x64, obj->unk58, 0xB, 0, 0, 0, 0, 2, 9, 4);
            voice_set_data_ptr((u8 *)obj + 0x64, 0, 4, tbl[8]);
            for (i = 0; ((u8 *)tbl[8])[i] != 0 || ((u8 *)tbl[8])[i - 1] == 0xFF; i++)
                track_run((u8 *)obj + 0x64);
        }
        else if (obj->unkE8 == 0xFFFF)
        {
            void **tblB = gLangTracksB[((struct SysPal *)gSys)->lang];
            u32 i;

            voice_setup_params((u8 *)obj + 0x64, obj->unk58, 0xB, 0, 0, 0, 0, 2, 9, 4);
            voice_set_data_ptr((u8 *)obj + 0x64, 0, 0xB, tblB[7]);
            for (i = 0; ((u8 *)tbl[7])[i] != 0 || ((u8 *)tblB[7])[i - 1] == 0xFF; i++)
                track_run((u8 *)obj + 0x64);
        }
        else
        {
            s8 bit;

            if ((bit = obj->unkFB & 0x20) != 0)
            {
                u32 i;

                voice_setup_params((u8 *)obj + 0x64, obj->unk58, 0xB, 0, 0, 0, 0, 2, 9, 4);
                voice_set_data_ptr((u8 *)obj + 0x64, 0, 4, tbl[10]);
                for (i = 0; ((u8 *)tbl[10])[i] != 0 || ((u8 *)tbl[10])[i - 1] == 0xFF; i++)
                    track_run((u8 *)obj + 0x64);
                draw_text(obj->unk58, 0xB, 0xC, 0x30, tbl[12], 5);
                draw_text(obj->unk58, 0xB, 0xC, 0x3C, tbl[13], 5);
            }
            else if ((bit = obj->unkFB & 0x10) != 0)
            {
                u32 i;

                voice_setup_params((u8 *)obj + 0x64, obj->unk58, 0xB, 0, 0, 0, 0, 2, 5, 4);
                voice_set_data_ptr((u8 *)obj + 0x64, 0, 4, tbl[9]);
                for (i = 0; ((u8 *)tbl[9])[i] != 0 || ((u8 *)tbl[9])[i - 1] == 0xFF; i++)
                    track_run((u8 *)obj + 0x64);
                draw_text(obj->unk58, 0xB, 0xC, 0x30, tbl[12], 5);
                draw_text(obj->unk58, 0xB, 0xC, 0x3C, tbl[13], 5);
            }
            else if (obj->unkFB != 0)
            {
                u32 i;

                voice_setup_params((u8 *)obj + 0x64, obj->unk58, 0xB, 0, 0, 0, 0, 2, 5, 4);
                voice_set_data_ptr((u8 *)obj + 0x64, 0, 4, tbl[6]);
                for (i = 0; ((u8 *)tbl[6])[i] != 0 || ((u8 *)tbl[6])[i - 1] == 0xFF; i++)
                    track_run((u8 *)obj + 0x64);
            }
            else
            {
                s32 row;

                for (row = 0; row <= 3; row++)
                {
                    if (((obj->unkF1 >> obj->unkFA) & 1) != 0 || row == 0 || row == 3)
                        draw_text(obj->unk58, 0xB, 0, (u16)(row * 12 + 4), tbl[row], 5);
                }
            }
        }

        /* common tail of the mode 1 path */
        dma_copy_or_queue(obj->unk58, (u8 *)obj->unk58 - cfg_value(obj), 0xF20, 0x20, 0);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk5C, 0x8A0);
        if (((struct SaveScreen *)obj)->entries[obj->unkFA].unk12 == 0xFFFF)
        {
            void **tblB = gLangTracksB[((struct SysPal *)gSys)->lang];

            voice_setup_params((u8 *)obj + 0xB4, obj->unk5C, 0x17, 0, 0, 0, 0, 2, 0xB, 4);
            voice_set_data_ptr((u8 *)obj + 0xB4, 0, 8, tblB[10]);
            do
            {
                u8 *cp = obj->unkBC;
                if (cp[0] == 0xFF && cp[1] == 0)
                    obj->unkBC = cp + 2;
            } while ((u16)track_run((u8 *)obj + 0xB4) != 0);
        }
        else if ((obj->unkF1 >> obj->unkFA) & 1)
        {
            voice_setup_params((u8 *)obj + 0xB4, obj->unk5C, 0x17, 0, 0, 0, 0, 2, 0xB, 4);
            voice_set_data_ptr((u8 *)obj + 0xB4, 0, 8, (void *)area_table_lookup_081240AC(((struct SaveScreen *)obj)->entries[obj->unkFA].unk12));
            do
            {
                u8 *cp = obj->unkBC;
                if (cp[0] == 0xFF && cp[1] == 0)
                    obj->unkBC = cp + 2;
            } while ((u16)track_run((u8 *)obj + 0xB4) != 0);
        }
        dma_copy_or_queue(obj->unk5C, (u8 *)obj->unk5C - cfg_value(obj), 0x8A0, 0x20, 0);
    }
    else if (mode == 2)
    {
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk58, 0xF20);
        free_list_move(obj->unk60, (u8 *)obj->unk58 - cfg_value(obj));
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk5C, 0x8A0);
        free_list_move(obj->unk60, (u8 *)obj->unk5C - cfg_value(obj));
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk54, 0x800);
    }
    else if (mode == 3)
    {
        obj->unk58 = (u8 *)free_list_alloc(obj->unk60, 0xF20) + cfg_value(obj);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk58, 0xF20);
        fill_tile_rect(obj->unk54, 0x20, 0x20, 0xB, 0xB, (u16)(vram_tile_index((u8 *)obj->unk58 - cfg_value(obj)) | 0xE000), 1);
        obj->unk5C = (u8 *)free_list_alloc(obj->unk60, 0x8A0) + cfg_value(obj);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk5C, 0x8A0);
        fill_tile_rect(obj->unk54, 0x20, 0x78, 0x17, mode, (u16)(vram_tile_index((u8 *)obj->unk5C - cfg_value(obj)) | 0xE000), 1);
    }

    obj->unkEE = 0;
    MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->unk54, (void *)0x0600D000, 0x800);
}

void update_entry_flags(struct SaveScreen *obj)
{
    s32 k;
    u16 src;

    obj->unk157 = 0;
    obj->unkF3 = 0;
    for (k = 0; k <= 2; k++)
    {
        s32 visible = (obj->unkF1 >> k) & 1;
        u8 *count = &obj->unk157;

        if (visible == 0)
        {
            obj->unk154[*count] = k;
            (*count)++;
            src = visible;
            cpu_set(&src, &obj->entries[k], 0x0100000E);
            obj->entries[k].unk17 = 0;
            if (((u8 *)obj->unk48)[k * 0x6F8 + 0x10] == 0xFF)
                obj->entries[k].unk12 = 0xFFFF;
        }
        else
        {
            save_slot_info(&obj->entries[k], k);
            if (obj->entries[k].unk12 == 0x113)
                obj->unkF3 |= 1 << k;
        }
    }
}

/* Per-frame draw of the save screen once its menu (obj->unk14) is past its setup states:
 * redraw the box if asked, draw the selected slot's two bro values when that slot holds a save,
 * run the object list and the IWRAM sprite routines, then the slot rows, appending to the
 * OAM write cursor at gSys+0x880. */
void update_screen(struct SaveScreen *obj)
{
    u32 sysBase = (u32)gSys;
    u32 *oamCursor = (u32 *)(sysBase + 0x880);
    u32 oam = *oamCursor;
    struct SaveScreen *menu = (struct SaveScreen *)obj->unk14;
    if (menu->unk0 > 3)
    {
        u8 usedSlots;
        s8 slot;
        if (menu->unkEE != 0)
            obj_redraw_box(menu);
        usedSlots = menu->unkF1;
        slot = menu->unkFA;
        if ((usedSlots >> slot) & 1)
        {
            u8 *info = (u8 *)menu + slot * 0x1C;
            u8 value0 = info[0x114];
            u8 value1 = info[0x115];
            u8 *secondShown = &menu->unkF3;
            oam = draw_two_values((void *)oam, value0, value1, (1 << slot) & *secondShown);
        }
        update_obj_list();
        obj_list_pass_0a8c();
        ((void (*)(void *, void *))gUnk_03000D48)(((struct ObjList *)gUnk_0203FFB8)->unk3C,
            (u8 *)((struct ObjList *)gUnk_0203FFB8)->unk3C + 0xA14);
        oam = ((u32 (*)(void *, u32))gUnk_03000D4C)(((struct ObjList *)gUnk_0203FFB8)->unk3C, oam);
        oam = draw_list_rows(menu, oam);
        *oamCursor = oam;
    }
}

/* Inserts `task` as a child of the task tree with the given kind and data, then gives it the
 * save-screen child class (classPtr18). Returns the task. */
void *create_child_task(void *task, u8 kind, u32 data)
{
    task_insert(task, kind, data);
    ((struct TaskObj *)task)->classPtr18 = gSaveScreenChildClass;
    return task;
}

/* Returns 1 while the save screen's child animation is still running. When it has
 * finished, unkEF is cleared and 0 is returned. */
u32 child_busy(struct SaveScreen *screen)
{
    u32 result;
    u8 running = sub_obj_running(screen->child15C);
    if (running != 0)
        result = 1;
    else
    {
        screen->unkEF = running;
        result = 0;
    }
    return result;
}

/* Starts the fade-out: the child fades to colour over 16 frames while sound
 * slot 0 ramps down to silence over the same 16 frames. Marks the child as running. */
void start_child_anim(struct SaveScreen *obj, u16 colour)
{
    sub_08115F54(obj->child15C, 4, colour, 0x10, 0xFFFF, 0xFFFF, 0, 0);
    set_slot_fields(0, 0, 0x10);
    obj->unkEF = 1;
}

/* Resets the child animation: fades the child's palette back in from the saved colour, starts slot 0's
 * song 0x1E at full level, copies the saved value to 0x02000000 and marks the child animation as running. */
void reset_child_anim(struct SaveScreen *obj)
{
    ((struct SysPal *)gSys)->unk884 = -1;
    sub_08115F54(obj->child15C, 0, obj->unkE4, 0x10, 0xFFFF, 0xFFFF, 0, 0);
    set_slot_target(0, 0x1E, 0);
    set_slot_fields(0, 0xFF, 0x10);
    *(u16 *)0x02000000 = obj->unkE6;
    obj->unkEF = 1;
}

/* Draws the two values of the save screen's current slot (index in unkFA, 0x1C-byte slot records
 * from obj+0), with a flag saying whether that slot's bit is set in unkF3. Returns draw_two_values' result. */
u32 draw_slot_two_values(struct SaveScreen *obj, void *oam)
{
    s8 idx = obj->unkFA;
    u8 *entry = (u8 *)obj + idx * 0x1C;
    u8 a1 = entry[0x114];
    u8 a2 = entry[0x115];
    u8 *flags = &obj->unkF3;
    return draw_two_values(oam, a1, a2, (1 << idx) & *flags);
}

/* Fills info, the summary the save menu shows for save slot slotIndex: a copy
   of the slot's name and stats, its play time as hours and minutes (clamped
   to 99:59), the slot's bit 0 as a field, and a status code. */
void save_slot_info(void *info, u8 slotIndex)
{
    u8 *base = (u8 *)gUnk_03000FFC;
    u32 off = slotIndex * 0x6F8;
    u8 *saved = base + off;
    u32 t;
    u8 *playTimeBase;
    u8 *playTime;
    u8 *slotBase;
    u32 w;
    u32 status;

    ((u8 *)info)[0x14] = saved[0x60];
    ((u8 *)info)[0x15] = saved[0x9C];
    *(long long *)info = *(long long *)(saved + 0xA8);
    *(long long *)((u8 *)info + 8) = *(long long *)(saved + 0xB0);
    *(u16 *)((u8 *)info + 0x10) = *(u16 *)(saved + 0xB8);
    t = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(*(u32 *)(playTime = (playTimeBase = base + 0x700) + off), 216000);
    if (t > 0x63)
    {
        ((u8 *)info)[0x17] = 0x3B;
        ((u8 *)info)[0x16] = 0x63;
    }
    else
    {
        ((u8 *)info)[0x16] = t;
        t = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(*(u32 *)playTime, 0xE10);
        ((u8 *)info)[0x17] = MATH_ROUTINE(u32 (*)(u32, u32), iwram_math_08199424)(t, 0x3C);
    }
    w = slotIndex * 0x6F8;
    slotBase = base + w;
    t = ((u32)slotBase[0x14] << 28) >> 31;
    *(u16 *)((u8 *)info + 0x12) = *(u16 *)(base + (t * 12 + w) + 0x18);
    status = ((s32)(slotBase[0x14] << 26) < 0 || (s32)(slotBase[0x16] << 29) < 0) ? 2 : ((u32)slotBase[0x14] << 28) >> 31;
    ((u8 *)info)[0x18] = status;
}

/* Draws a 0-terminated string into the tile buffer base at (x, y), moving right by each glyph's
   width and stopping at the right edge of maxTiles tiles. Byte 0xFF is padding and is skipped.
   Byte 0xFE selects font 1 for the next glyph (if font 1 is missing, the 0xFE byte is dropped);
   any other byte is drawn in font 0. */
void draw_text_line(u8 *base, u8 maxTiles, u16 x, u16 y, u8 *text, u8 palette)
{
    u32 **fonts;
    s32 ch;
    s32 fontIdx;
    s32 nextX;

    fonts = (u32 **)table_085213b8(1);
    y = ((fonts[0][0] & 0xF) << 2) + y;
    y++;
    palette &= 0xF;
    while (*text != 0)
    {
        if (x + 8 > maxTiles * 8)
            break;
        do
        {
            ch = *text++;
        } while (ch == 0xFF);
        fontIdx = 0xFF - ch;
        if (fontIdx == 0xFF)
            break;
        if (fontIdx > 1)
            fontIdx = 0;
        else
        {
            if (fonts[fontIdx] == 0)
                continue;
            ch = *text++;
        }
        psg_wave_setup(base, maxTiles, x, y, (u32)fonts[fontIdx], ch, palette, 0);
        nextX = x + 1;
        x = nextX + ((fonts[fontIdx][ch / 8 + 1] >> ((ch & 7) << 2)) & 0xF);
    }
}
