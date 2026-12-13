#include "global.h"
#include "ram_routines.h"

/* Key state of the menu (gUnk_03000388): pressed keys at +2, repeating keys at +6 */
struct MenuKeys
{
    u16 held;
    u16 pressed;
    u16 filler4;
    u16 repeat;
};

/* The parent of the menu window: flags at +0x208 */
struct MenuParent
{
    u8 filler0[0x208];
    u8 flags208_0 : 2;
    u8 side : 1;     /* page side the menu was opened on */
    u8 flags208_3 : 1;
    u8 sameArea : 1;
    u8 flags208_5 : 1;
    u8 bit6 : 1;
    u8 flags208_7 : 1;
};

/* A sprite record of the window (cursor position at +2) */
struct SpriteRec
{
    u16 x;
    s16 y;
};

/* The page sprite of the character menu */
struct PageSprite
{
    u8 filler0[0x12];
    u8 flags12;
    u8 filler13[0x20 - 0x13];
    s8 b20;
    u8 filler21[0x23 - 0x21];
    u8 b23;
};

struct PageSpriteBits
{
    u8 filler0[0x12];
    u8 bit0 : 1;
    u8 mode : 2;
    u8 bit3 : 1;
    u8 rest : 4;
};

/* One scrolling layer of a WindowSlide (0x10 bytes) */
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

struct WindowSlide
{
    u8 filler0[0xC];
    u8 state;
    u8 fillerD[0x14 - 0xD];
    struct SlideLayer layers[3];
};

/* The menu window object (as in code_08118A0C.c) */
struct WindowObj
{
    u8 filler0[0x14];
    struct MenuParent *parent14;
    u8 filler18[0x20 - 0x18];
    void *menu20;
    u8 filler24[0x2C - 0x24];
    void *anim2C;
    struct SpriteRec *sprite30;
    u8 filler34[0x3C - 0x34];
    struct PageSprite *page3C;
    void *icon40;
    u8 filler44[0x88 - 0x44];
    struct WindowSlide *slide88;
    u8 list8C[0xA6 - 0x8C];  /* entries of the place (build_menu_list, 0xFF = end) */
    u8 kindA6[0xDE - 0xA6];  /* kind of each entry (index into gSymbolTable) */
    u8 textDE[0x10C - 0xDE]; /* rows of the three categories, for char_menu_cell */
    u8 text10C[0x138 - 0x10C];
    u8 text138[0x144 - 0x138];
    u8 filler144[0x14F - 0x144];
    u8 state14F;
    u8 filler150[0x152 - 0x150];
    u8 redraw152;
    u8 redraw153;
    u8 byte154;
    u8 filler155;
    u8 sub156;
    u8 filler157[0x164 - 0x157];
    u16 unk164;
    u8 filler166;
    u8 unk167;
    u8 filler168[0x17C - 0x168];
    u16 tile17C;
    u16 blend17E;
    struct MenuKeys *keys180;
    u8 filler184[0x18B - 0x184];
    u8 symbol18B[3]; /* entry of each place (index into list8C), bit 7: chosen */
    u8 row18E[3];    /* cursor row of each place */
    u8 count191[3];  /* entries of each place */
    u8 place194;     /* place under the cursor */
    u8 filler195;
    u8 mark196;      /* target of the chosen entry (0xFD both bros, 0xFF none) */
    u8 rebuild197;   /* the icon sprite has to be set up again */
    u8 mode198;      /* 0 rolling, 1 stopped, 2 holding */
    u8 pick199;      /* stat picked by the reel (0xFF: none) */
    u8 pickPrev19A;
    u8 timer19B;
    u8 filler19C[0x19E - 0x19C];
    u8 sel19E;     /* category (bits 0-6), bit 7: the category is entered */
    u8 side19F;    /* page side */
    u8 mode1A0;    /* 0 browse, 1 switch page side, 2 open */
    u8 counts1A1[3]; /* rows of each category */
    u8 row1A4;
    u8 column1A5;
    u8 b1A6;
    u8 filler1A7;
    s32 path1A8;
    s32 path1AC;
    s16 anim1B0[6];
    u8 filler1BC[0x1C8 - 0x1BC];
    u16 attr1C8[12];
};

/* gItemTable: 0x10 bytes per item */
struct ItemEntry
{
    u8 kind;
    u8 filler1[3];
    u8 flags4; /* bit 0: can be used */
    u8 filler5[0x10 - 0x5];
};

/* gSymbolTable: 0xC bytes per entry kind */
struct SymbolEntry
{
    u32 unk0;
    u16 sprite;
    u16 filler6;
    u32 record;
};

/* A bro's record in gParty (0x3C bytes) */
struct PartyStats
{
    u8 filler0[0xE];
    u16 hp;
    u16 stat10;
    u8 filler12[0x16 - 0x12];
    u16 stat16;
    u8 filler18[0x1A - 0x18];
    u16 stat1A;
    u8 filler1C[0x1E - 0x1C];
    u16 stat1E;
    u8 filler20[0x22 - 0x20];
    u16 stat22;
    u8 filler24[0x26 - 0x24];
    u16 stat26;
    u8 filler28[0x3C - 0x28];
};

/* The two marker images (one per bro) */
struct IconPair
{
    u32 image[2];
};

extern u8 *gParty;
extern const struct ItemEntry gItemTable[];
extern const struct SymbolEntry gSymbolTable[];
extern const struct IconPair gIconPtrs;
extern u8 *gUnk_03000FC0; /* the save block: game flags at +0x38C */
extern vu16 gUnk_02000040; /* WIN0H shadow */
extern u16 gUnk_0200000A;  /* BG1CNT shadow */
extern u16 gUnk_0200000C;  /* BG2CNT shadow */

void sub_08115F54(void *sub, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g);
void set_slot_value(u32 id, s32 value);
void set_irq_callback(u32 kind, void *cb);
u8 char_menu_cell(u8 slotKind, u8 item, u8 member, u8 probeOnly);
void obj_load_record(void *rec, u32 a, s32 b, u32 c, u32 d);
void sprite_update_cd0(void *spr);
void obj_release_slots(void *obj);
void init_anim_record(void *rec, void *points, u16 count, s16 speed);
u8 test_flag(u8 *table, u8 *tableB, u16 id);
u32 mt19937_next(void);
void mem_copy_fast(void *dst, const void *src, u32 n);
u8 build_menu_list(u8 *out, u8 mask, u8 mode);
u32 text_slot_set(u8 id, u8 target, u8 stat);
u32 text_slot_status(u8 id);
void setup_obj_10bc(void *obj, u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);

/* Reads one of the game flags of the save block */
static inline u8 menu_flag(u16 id)
{
    return test_flag(gUnk_03000FC0 + 0x38C, 0, id);
}

/* Puts the cursor on the current category; the flags 0x220 and 0x222 decide which categories exist. */
static inline void place_category(struct WindowObj *obj, u8 *selp)
{
    u8 has222 = menu_flag(0x222);
    u8 has220 = menu_flag(0x220);
    u8 step222 = menu_flag(0x222);

    obj->sprite30->y = 0x2C - (has222 << 3) - (has220 << 4) + *selp * (0x20 - (step222 << 3));
}

/* The record of the bro with the given index in gParty */
#define PARTY_STATS(i) ((struct PartyStats *)(gParty + (i) * 0x3C))

/* After the entries of the current place were collected again: clamps the chosen entry and the
 * cursor row to the new count (oldCount is the count before). */
static inline void reel_fix_counts(struct WindowObj *obj, u32 oldCount)
{
    u8 place = obj->place194;
    u8 count = obj->count191[place];

    if (count == 0)
    {
        obj->symbol18B[place] &= 0x7F;
        obj_release_slots(obj->sprite30);
    }
    else if (oldCount == 7 && count == 6)
    {
        obj->symbol18B[place] = 0;
        obj->row18E[obj->place194] = 0;
    }
    else
    {
        obj->symbol18B[obj->place194] &= 0x7F;
        place = obj->place194;
        if (obj->count191[place] - 1 < obj->symbol18B[place])
        {
            obj->symbol18B[place] = obj->count191[place] - 1;
            place = obj->place194;
            if (obj->count191[place] - 1 <= 5 && obj->symbol18B[place] < obj->row18E[place])
                obj->row18E[place] = obj->symbol18B[place];
        }
    }
}

/* Puts the marker on the cursor row of the current place */
static inline void reel_place_marker(struct WindowObj *obj)
{
    obj->sprite30->x = 0x4E;
    obj->sprite30->y = obj->row18E[obj->place194] * 11 + 12;
}

/* BG2 of the place 0: the second tile block for the entry kinds 4 to 9 */
static inline void reel_set_bg(struct WindowObj *obj, u32 second)
{
    if (second)
        gUnk_0200000C = ((((s32)(obj->tile17C + 0x800) >> 11) & 0x1F) << 8) | 2;
    else
        gUnk_0200000C = ((obj->tile17C >> 11) << 8) | 2;
}

/* The kind of the entry chosen in the current place */
static inline u8 reel_item_kind(struct WindowObj *obj)
{
    return gItemTable[obj->list8C[obj->symbol18B[obj->place194] & 0x7F]].kind;
}

/* After the entry of a place changed: redraws its marker, background or icon */
static inline void reel_entry_changed(struct WindowObj *obj, u32 oldSprite)
{
    u8 place;
    u8 kind;

    reel_place_marker(obj);
    place = obj->place194;
    if (place == 0)
    {
        reel_set_bg(obj, (u8)(reel_item_kind(obj) - 4) <= 5);
    }
    else if (place == 1)
    {
        kind = obj->kindA6[obj->symbol18B[obj->place194]];
        if (oldSprite != gSymbolTable[kind].sprite)
        {
            obj->rebuild197 = place;
        }
        else
        {
            obj_load_record(obj->icon40, gSymbolTable[kind].record, -1, 0, 0);
            sprite_update_cd0(obj->icon40);
        }
    }
    obj->redraw152 = 1;
    obj->redraw153 = 1;
    obj->mode198 = 0;
}

/* State 1 of the character menu: the reel of the three places (entry, row and count each). Mode 0
 * rolls a random stat every sixth frame; mode 2 waits 60 frames, then uses the chosen entry and
 * collects the entries again. Then the keys move the cursor, choose entries and targets, switch
 * places with L and R, or close the menu with B. */
NONMATCH("asm/code_0811A9A8/menu_reel_state1.s", void menu_reel_state1(struct WindowObj *obj))
{
    struct MenuParent *parent;
    struct IconPair icons;
    u16 stats[6];
    u16 tmp[6];
    u8 mode;
    u8 oldCount;
    u8 place;
    u8 *symp;
    u8 sym;
    u8 *markp;
    u16 pressed;
    u32 oldSprite;
    u32 savedHp;
    u32 result;

    parent = obj->parent14;
    icons = gIconPtrs;
    mode = obj->mode198;
    if (mode == 0)
    {
        obj->timer19B++;
        if ((u8)(obj->timer19B % 6) == 0)
        {
            obj->pickPrev19A = obj->pick199;
            obj->pick199 = mt19937_next() % 6;
            if (obj->pick199 == obj->pickPrev19A)
            {
                obj->pick199++;
                if (obj->pick199 > 5)
                    obj->pick199 = mode;
            }
        }
    }
    else if (mode == 2)
    {
        if (++obj->timer19B <= 60)
            return;
        oldCount = obj->count191[obj->place194];
        text_slot_set(obj->list8C[obj->symbol18B[obj->place194] & 0x7F], obj->mark196, obj->pick199);
        obj->mark196 = 0;
        obj->count191[obj->place194] = build_menu_list(obj->list8C, 3, 0);
        reel_fix_counts(obj, oldCount);
        obj_load_record(obj->sprite30, 0, 0, 0, 0);
        if (obj->count191[obj->place194] != 0)
            sprite_update_cd0(obj->sprite30);
        reel_place_marker(obj);
        set_slot_value(0x67, -1);
        obj->redraw152 = 1;
        obj->redraw153 = 1;
        obj->mode198 = 1;
        obj->timer19B = 0;
        return;
    }

    /* the icon sprite of place 1 is set up again once the redraw is done */
    if (obj->rebuild197 != 0 && obj->redraw152 == 0)
    {
        u8 done = obj->redraw152;
        setup_obj_10bc(obj->icon40, 7, gSymbolTable[obj->kindA6[obj->symbol18B[obj->place194]]].sprite, 1, -1, -1, -1, -1);
        obj_load_record(obj->icon40, gSymbolTable[obj->kindA6[obj->symbol18B[obj->place194]]].record, -1, 0, done);
        sprite_update_cd0(obj->icon40);
        obj->rebuild197 = done;
        return;
    }

    place = obj->place194;
    symp = &obj->symbol18B[place];
    sym = *symp;
    if (sym & 0x80)
    {
        /* an entry is chosen: R and L pick the target, A uses it, B takes the choice back */
        markp = &obj->mark196;
        if ((obj->keys180->pressed & 0x20) && *markp != 0xFD)
        {
            if (*markp == 1)
                return;
            *markp = 1;
            set_slot_value(0x5F, -1);
            goto show_target;
        }
        if ((obj->keys180->pressed & 0x10) && *markp != 0xFD)
        {
            if (*markp == 0)
                return;
            *markp = 0;
            set_slot_value(0x5F, -1);
            goto show_target;
        }
        pressed = obj->keys180->pressed & 1;
        if (pressed)
        {
            u8 entry;

            tmp[0] = PARTY_STATS(*markp)->stat10;
            tmp[1] = PARTY_STATS(*markp)->stat1E;
            tmp[2] = PARTY_STATS(*markp)->stat26;
            tmp[3] = PARTY_STATS(*markp)->stat16;
            tmp[4] = PARTY_STATS(*markp)->stat1A;
            tmp[5] = PARTY_STATS(*markp)->stat22;
            mem_copy_fast(stats, tmp, sizeof(stats));
            result = 0;
            entry = obj->list8C[obj->symbol18B[obj->place194] & 0x7F];
            if (gItemTable[entry].kind == 0xA)
            {
                /* the reel: stop at a stat that is not maxed out yet */
                if (!parent->sameArea && parent->side == *markp)
                {
                    obj->pick199 = 0xFF;
                }
                else
                {
                    s32 tries;
                    u32 limit = 0x3E6;
                    for (tries = 0; tries < 6; tries++)
                    {
                        if (stats[obj->pick199] <= limit)
                        {
                            obj->mode198 = 1;
                            break;
                        }
                        if (++obj->pick199 == 6)
                            obj->pick199 = 0;
                    }
                    if (tries == 6)
                        obj->pick199 = 0xFF;
                }
                if (obj->pick199 == 0xFF)
                    goto refuse;
                set_slot_value(0x67, -1);
                obj_release_slots(obj->sprite30);
                obj->mode198 = 2;
                obj->timer19B = 0;
                return;
            }

            obj->pick199 = 0xFF;
            if (!parent->sameArea)
            {
                if (parent->side == *markp
                    && text_slot_set(obj->list8C[obj->symbol18B[obj->place194] & 0x7F], parent->side, obj->pick199) == 1)
                    result = 1;
            }
            else
            {
                u8 *item = &obj->list8C[obj->symbol18B[obj->place194] & 0x7F];
                if (text_slot_set(*item, *markp, obj->pick199) == 1)
                    result = 1;
            }
            if (!result)
                goto refuse;

            /* the entry was used: collect the entries again */
            oldCount = obj->count191[obj->place194];
            obj->mark196 = 0;
            obj->count191[obj->place194] = build_menu_list(obj->list8C, 3, 0);
            reel_fix_counts(obj, oldCount);
            obj_load_record(obj->sprite30, 0, 0, 0, 0);
            reel_place_marker(obj);
            set_slot_value(0x67, -1);
            obj->redraw152 = 1;
            obj->redraw153 = 1;
            return;
        }
        if (!(obj->keys180->pressed & 2))
            return;
        obj->symbol18B[obj->place194] &= 0x7F;
        obj->mark196 = pressed;
        set_slot_value(0x61, -1);
        obj_load_record(obj->sprite30, 0, 0, 0, pressed);
        reel_place_marker(obj);
        obj->redraw152 = 1;
        obj->redraw153 = 1;
        return;
    }

    /* up: the previous entry of the place */
    if ((obj->keys180->repeat & 0x40) && obj->count191[place] != 0)
    {
        u8 count = obj->count191[place];
        u8 p;
        oldSprite = 0;
        if (place == 1)
            oldSprite = gSymbolTable[obj->kindA6[*symp]].sprite;
        if (sym == 0)
            *symp = count - 1;
        else
            *symp = sym - 1;
        p = obj->place194;
        if (obj->count191[p] <= 6 && obj->symbol18B[p] == obj->count191[p] - 1)
            obj->row18E[p] = obj->symbol18B[p];
        else if (obj->row18E[obj->place194] != 0)
            obj->row18E[obj->place194]--;
        if (obj->count191[obj->place194] != 1)
            set_slot_value(0x5F, -1);
        reel_entry_changed(obj, oldSprite);
        return;
    }

    /* down: the next entry of the place */
    if ((obj->keys180->repeat & 0x80) && obj->count191[place] != 0)
    {
        u8 p;
        if (place == 1)
            oldSprite = gSymbolTable[obj->kindA6[obj->symbol18B[place]]].sprite;
        symp = &obj->symbol18B[place];
        if (*symp == obj->count191[place] - 1)
            *symp = 0;
        else
            *symp = *symp + 1;
        p = obj->place194;
        if (obj->count191[p] <= 6 && obj->symbol18B[p] == 0)
            obj->row18E[p] = obj->symbol18B[p];
        else if (obj->row18E[obj->place194] != 5)
            obj->row18E[obj->place194]++;
        if (obj->count191[obj->place194] != 1)
            set_slot_value(0x5F, -1);
        reel_entry_changed(obj, oldSprite);
        return;
    }

    /* A on place 0: choose the entry and find out whom it can be used on */
    if ((obj->keys180->pressed & 1) && (place = obj->place194) == 0)
    {
        u8 status;

        savedHp = 0;
        if (!parent->sameArea)
        {
            struct PartyStats *other = PARTY_STATS(parent->side ^ 1);
            savedHp = other->hp;
            other->hp = place;
        }
        status = text_slot_status(obj->list8C[obj->symbol18B[obj->place194]]);
        markp = &obj->mark196;
        *markp = status;
        if (!(gItemTable[obj->list8C[obj->symbol18B[obj->place194] & 0x7F]].flags4 & 1))
            *markp = status | 0xFF;
        if (PARTY_STATS(parent->side ^ 1)->hp == 0)
            PARTY_STATS(parent->side ^ 1)->hp = savedHp;
        if (*markp == 0xFF)
            goto refuse;
        if (*markp == 0xFD)
        {
            if (!parent->sameArea)
            {
                *markp = parent->side;
                obj->sprite30->x = icons.image[*markp];
                obj->sprite30->y = 0x5D;
            }
            else
            {
                obj->sprite30->x = 0x66;
                obj->sprite30->y = 0x35;
                obj_load_record(obj->sprite30, 5, 0, 0, place);
            }
            obj->symbol18B[obj->place194] |= 0x80;
            set_slot_value(0x60, -1);
            obj->redraw152 = 1;
            obj->redraw153 = 1;
            return;
        }
        obj->symbol18B[obj->place194] |= 0x80;
        set_slot_value(0x60, -1);
        obj->redraw152 = 1;
        obj->redraw153 = 1;
        obj->mode198 = place;
        goto show_target;
    }

    /* B: close the menu */
    pressed = obj->keys180->pressed;
    if (pressed & 2)
    {
        sub_08115F54(obj->menu20, 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
        obj->sub156 = 1;
        if (obj->place194 == 1)
            obj_release_slots(obj->icon40);
        obj->state14F = 6;
        obj->blend17E = 0x3E40;
        obj->byte154 = 1;
        set_slot_value(0x61, -1);
        obj->slide88->state = 3;
        obj->slide88->layers[0].tile = obj->attr1C8[1];
        obj->slide88->layers[0].on = 1;
        obj->slide88->layers[0].y = 0xFF80;
        obj->slide88->layers[0].dy = 0x10;
        obj->slide88->layers[0].x = 0xFFB0;
        obj->slide88->layers[0].dx = 0xF8;
        obj->slide88->layers[0].unkD = 1;
        obj->slide88->layers[1].tile = 0;
        obj->slide88->layers[1].on = 1;
        obj->slide88->layers[1].x = 0x50;
        obj->slide88->layers[1].dx = 6;
        obj->slide88->layers[1].y = 0;
        obj->slide88->layers[1].dy = 0;
        obj->slide88->layers[1].unkD = 1;
        obj->redraw152 = 2;
        obj->unk164 = 1;
        obj->unk167 = 0;
        obj->mode198 = 0;
        return;
    }

    /* L and R: the previous or next place */
    if (pressed & 0x200)
    {
        if (obj->place194 == 1)
            obj_release_slots(obj->icon40);
        if (obj->place194 == 0)
            obj->place194 = 2;
        else
            obj->place194--;
    }
    else
    {
        if (!(pressed & 0x100))
            return;
        if (obj->place194 == 1)
            obj_release_slots(obj->icon40);
        if (obj->place194 == 2)
            obj->place194 = 0;
        else
            obj->place194++;
    }
    if (obj->count191[obj->place194] == 0)
        obj_release_slots(obj->sprite30);
    else
        sprite_update_cd0(obj->sprite30);
    place = obj->place194;
    if (place == 1)
    {
        sprite_update_cd0(obj->icon40);
    }
    else
    {
        u8 kind;
        reel_set_bg(obj, place == 0 && (kind = reel_item_kind(obj)) > 3 && kind <= 9);
    }
    set_slot_value(0x5F, -1);
    reel_place_marker(obj);
    obj->redraw152 = 1;
    obj->redraw153 = 1;
    obj->mode198 = 0;
    return;

show_target:
    obj->sprite30->x = icons.image[*markp];
    obj->sprite30->y = 0x5D;
    return;

refuse:
    set_slot_value(0x50, -1);
}
END_NONMATCH

/* One frame of the character menu cursor. Mode 0 browses the categories and their cells, mode 1
 * flips the page side once the page sprite is idle, mode 2 opens the menu. */
NONMATCH("asm/code_0811A9A8/char_menu_cursor_step.s", u8 char_menu_cursor_step(struct WindowObj *obj))
{
    struct MenuParent *parent;
    u8 *modep;
    u8 *tables[3];
    u8 mode;

    parent = obj->parent14;
    modep = &obj->mode1A0;
    mode = *modep;
    if (mode != 0)
    {
        if (mode == 2)
        {
            vu16 *win;
            sub_08115F54(obj->menu20, 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
            obj->sub156 = 1;
            obj->state14F = 8;
            obj->blend17E = 0x3E40;
            win = &gUnk_02000040;
            *win = 0xF0;
            win += 4;
            *win = 0x19;
            win++;
            *win = 0x1F;
            obj->byte154 = 1;
            set_slot_value(0x61, -1);
            obj->slide88->state = 3;
            obj->slide88->layers[0].tile = obj->attr1C8[1];
            obj->slide88->layers[0].on = 1;
            obj->slide88->layers[0].y = 0xFF78;
            obj->slide88->layers[0].dy = 0x10;
            obj->slide88->layers[0].x = 0xFF60;
            obj->slide88->layers[0].dx = 0xEC;
            obj->slide88->layers[0].unkD = 1;
            obj->slide88->layers[1].tile = 0;
            obj->slide88->layers[1].on = 1;
            obj->slide88->layers[1].x = 0x50;
            obj->slide88->layers[1].dx = 8;
            obj->slide88->layers[1].y = 0;
            obj->slide88->layers[1].dy = 0;
            obj->slide88->layers[1].unkD = 1;
            obj->redraw152 = mode;
            set_irq_callback(2, 0);
            {
                vu16 *dma = (vu16 *)0x040000B0;
                dma[5] &= 0xC5FF;
                dma[5] &= 0x7FFF;
                dma[5];
            }
            obj->unk164 = 1;
            obj->unk167 = 0;
            *modep = 0;
        }
        else
        {
            struct PageSprite *page = obj->page3C;
            if ((page->flags12 & 8) || (page->b23 == 0 && page->b20 < 0))
            {
                *modep = 0;
                obj->side19F ^= 1;
                obj_load_record(obj->page3C, obj->side19F + 1, -1, 0, 0);
                sprite_update_cd0(obj->page3C);
                gUnk_0200000C = ((obj->attr1C8[obj->side19F + 3] >> 11) << 8) | 2;
                obj->redraw152 = 1;
                obj->redraw153 = 1;
            }
        }
    }
    else
    {
        u8 *selp = &obj->sel19E;
        s32 k80 = 0x80;
        u8 sel = *selp;
        u8 entered = k80 & sel;
        struct MenuKeys *keys;
        u16 pressed;

        if (entered)
        {
            keys = obj->keys180;
            pressed = keys->pressed;
            if (pressed & 1)
            {
                u8 cat;
                tables[0] = obj->textDE;
                tables[1] = obj->text10C;
                tables[2] = obj->text138;
                if ((parent->sameArea || parent->side == obj->side19F)
                    && (cat = obj->sel19E & 0x7F,
                        char_menu_cell(cat, tables[cat][obj->row1A4], obj->side19F, 1)))
                {
                    obj->b1A6 = 1;
                    obj->anim1B0[0] = 0x64;
                    obj->anim1B0[1] = obj->column1A5 * 11 + 0x18;
                    obj->anim1B0[4] = 0x64;
                    obj->anim1B0[5] = 8;
                    obj->anim1B0[2] = 0x50;
                    obj->anim1B0[3] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->anim1B0[1] + obj->anim1B0[5], 2);
                    init_anim_record(obj->anim2C, obj->anim1B0, 3, 0x1000);
                    obj->path1A8 = 0x6400;
                    obj->path1AC = (obj->column1A5 * 11 + 0x18) << 8;
                    set_slot_value(0x60, -1);
                }
                else
                {
                    set_slot_value(0x50, -1);
                }
            }
            else if ((u16)(pressed & 2))
            {
                *selp = sel & 0x7F;
                gUnk_0200000A = ((obj->attr1C8[6] >> 11) << 8) | 2;
                place_category(obj, selp);
                obj->redraw152 = 1;
                obj->redraw153 = 1;
                set_slot_value(0x61, -1);
            }
            else if (keys->repeat & 0x40)
            {
                u8 row = obj->row1A4;
                u8 count;
                if (row == obj->counts1A1[sel & 0x7F] - 1)
                    obj->row1A4 = 0;
                else
                    obj->row1A4 = row + 1;
                count = obj->counts1A1[obj->sel19E & 0x7F];
                if (count <= 6 && obj->row1A4 == 0)
                    obj->column1A5 = count - 1;
                else if (obj->column1A5 != 0)
                    obj->column1A5--;
                set_slot_value(0x5F, -1);
                obj->sprite30->y = obj->column1A5 * 11 + 0x1C;
                obj->redraw152 = 1;
                obj->redraw153 = 1;
            }
            else if (k80 & keys->repeat)
            {
                u8 row = obj->row1A4;
                u8 *count;
                if (row == 0)
                    row = obj->counts1A1[sel & 0x7F];
                obj->row1A4 = row - 1;
                count = &obj->counts1A1[obj->sel19E & 0x7F];
                if (*count <= 6 && obj->row1A4 == *count - 1)
                    obj->column1A5 = 0;
                else if (obj->column1A5 != 5)
                    obj->column1A5++;
                set_slot_value(0x5F, -1);
                obj->sprite30->y = obj->column1A5 * 11 + 0x1C;
                obj->redraw152 = 1;
                obj->redraw153 = 1;
            }
        }
        else
        {
            keys = obj->keys180;
            pressed = keys->pressed;
            if (pressed & 1)
            {
                obj->row1A4 = obj->counts1A1[*selp] - 1;
                obj->column1A5 = 0;
                *selp |= 0x80;
                obj->sprite30->y = obj->column1A5 * 11 + 0x1C;
                gUnk_0200000A = ((obj->attr1C8[5] >> 11) << 8) | 2;
                obj->redraw152 = 1;
                obj->redraw153 = 1;
                set_slot_value(0x5F, -1);
            }
            else if (pressed & 2)
            {
                *modep = 2;
                obj_release_slots(obj->page3C);
            }
            else
            {
                u8 before;
                if ((u16)(keys->repeat & 0x40))
                {
                    before = *selp;
                    if (menu_flag(0x220))
                    {
                        if (menu_flag(0x222))
                        {
                            if (*selp == 0)
                            {
                                *selp = 2;
                                goto back_done;
                            }
                        }
                        else if (*selp == 0)
                        {
                            *selp = 1;
                            goto back_done;
                        }
                        obj->sel19E--;
                    }
                back_done:
                    selp = &obj->sel19E;
                    if (before == *selp)
                        goto tail;
                    set_slot_value(0x5F, -1);
                }
                else
                {
                    if (!(k80 & keys->repeat))
                        goto tail;
                    before = *selp;
                    if (menu_flag(0x220))
                    {
                        if (menu_flag(0x222) && *selp == 2)
                        {
                            *selp = 0;
                            obj->redraw152 = 1;
                            obj->redraw153 = 1;
                        }
                        else if (!menu_flag(0x222) && obj->sel19E == 1)
                        {
                            obj->sel19E = 0;
                            obj->redraw152 = 1;
                            obj->redraw153 = 1;
                        }
                        else
                        {
                            obj->sel19E++;
                            obj->redraw152 = 1;
                            obj->redraw153 = 1;
                        }
                    }
                    selp = &obj->sel19E;
                    if (before == *selp)
                        goto tail;
                    set_slot_value(0x5F, -1);
                }
                obj->redraw152 = 1;
                obj->redraw153 = 1;
                place_category(obj, selp);
            }
        }
    tail:
        if (obj->keys180->pressed & 0x300)
        {
            if (obj->side19F == 1)
            {
                if (!(parent->sameArea || parent->bit6))
                {
                    if (!parent->side)
                        set_slot_value(6, -1);
                    else
                        set_slot_value(0x15, -1);
                }
                else
                {
                    set_slot_value(6, -1);
                }
                obj->mode1A0 = 1;
                obj_load_record(obj->page3C, 0, 5, 0, 0);
                sprite_update_cd0(obj->page3C);
                obj->page3C->b20 = 0xF0;
                ((struct PageSpriteBits *)obj->page3C)->mode = 1;
            }
            if ((obj->keys180->pressed & 0x300) && obj->side19F == 0)
            {
                if (!(parent->sameArea || parent->bit6))
                {
                    if (!parent->side)
                        set_slot_value(3, -1);
                    else
                        set_slot_value(0x19, -1);
                }
                else
                {
                    set_slot_value(0x19, -1);
                }
                obj->mode1A0 = 1;
                obj_load_record(obj->page3C, 0, 0, 0, 0);
                sprite_update_cd0(obj->page3C);
                obj->page3C->b20 = 0x10;
                ((struct PageSpriteBits *)obj->page3C)->mode = 1;
            }
        }
    }
    return 0;
}
END_NONMATCH
