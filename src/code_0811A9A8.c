/* agbcc: -fno-builtin */
#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/menu_keys.h"
#include "struct/menu_parent.h"
#include "struct/sprite_rec.h"
#include "struct/item_entry.h"
#include "gfx/sprite_parts.h"
#include "menu/char_menu.h"
#include "menu/item_use.h"
#include "menu/menu_cursor.h"
#include "menu/menu_objects.h"
#include "system/agb_main.h"
#include "system/link_window.h"
#include "text/text_window.h"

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

struct WindowObj
{
    u8 state;
    u8 filler1[0x14 - 0x1];
    struct MenuParent *parent14;
    const void *cls18;
    struct WindowChild *child1C;
    void *menu20;
    void *owner24;
    struct WindowGfx *sub28;
    void *buf2C;
    struct SpriteRec *sprite30;
    struct SpriteRec *sprite34;
    struct SpriteRec *sprite38;
    struct PageSprite *page3C;
    void *icon40;
    u8 filler44[0x4C - 0x44];
    u32 words4C[2];
    u32 unk54;
    u32 words58[4];
    u32 words68[7];
    void *ptr84;
    struct WindowSlide *slide88;
    u8 list8C[26]; /* build_menu_list buffers */
    u8 kindA6[56]; /* kind of each entry (index into gSymbolTable) */
    u8 textDE[46]; /* char_menu_cell rows, picked by b19E bits 0-6 */
    u8 text10C[44];
    u8 text138[12];
    u8 filler144[0x14A - 0x144];
    u8 slideMax14A;
    u8 slideStep14B;
    u8 slideMin14C;
    u8 b14D;
    u8 b14E;
    u8 state14F;
    u8 unk150;
    u8 flags151;
    u8 redraw152;
    u8 redraw153;
    u8 byte154;
    u8 b155;
    u8 sub156;
    u8 filler157[0x164 - 0x157];
    u16 unk164;
    u8 filler166;
    u8 unk167;
    u8 b168;
    u8 filler169[0x16C - 0x169];
    s32 size16C; /* size of the unpacked graphics in p174 */
    u8 filler170[0x178 - 0x170];
    s32 size178;
    u16 vram17C;
    u16 blend17E;
    struct MenuKeys *keys180;
    u16 shadow184; /* enabled keys before the window opened */
    u8 unk186; /* key repeat delay before the window opened */
    u8 unk187; /* key repeat rate before the window opened */
    u8 b188;
    u8 cursor189;
    u8 count18A;
    u8 symbol18B[3]; /* entry of each place (index into list8C), bit 7: chosen */
    u8 row18E[3]; /* cursor row of each place */
    u8 count191[3]; /* entries of each place */
    u8 place194; /* place under the cursor */
    u8 filler195;
    u8 mark196; /* target of the chosen entry (0xFD both bros, 0xFF none) */
    u8 rebuild197; /* the icon sprite has to be set up again */
    u8 mode198; /* 0 rolling, 1 stopped, 2 holding */
    u8 pick199; /* stat picked by the reel (0xFF: none) */
    u8 pickPrev19A;
    u8 timer19B;
    u8 filler19C[0x19E - 0x19C];
    u8 sel19E; /* category (bits 0-6), bit 7: the category is entered */
    u8 side19F; /* page side */
    u8 mode1A0; /* 0 browse, 1 switch page side, 2 open */
    u8 counts1A1[3]; /* rows of each category */
    u8 row1A4;
    u8 column1A5;
    u8 b1A6;
    u8 filler1A7;
    s32 path1A8; /* poll_spline_path outputs */
    s32 path1AC;
    s16 anim1B0[6];
    u8 b1BC;
    u8 b1BD;
    u8 b1BE;
    u8 area1BF[2]; /* area ids of the two map labels */
    u8 labelWidth[2]; /* pixel width of each label, rounded up */
    u8 labelX1C3[2];
    u8 labelY1C5[2];
    u8 filler1C7;
    u16 h1C8[12];
    void *screenGfx[11];
    u8 filler20C[0x220 - 0x20C];
    void *ptr220;
    u8 filler224[0x258 - 0x224];
    void *labelGfx[2]; /* rendered label tiles, 0x20-aligned inside */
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

/* The records of the two bros */
struct Party
{
    struct PartyStats bro[2];
};

extern struct Party *gParty;
extern const struct ItemEntry gItemTable[];
extern const struct SymbolEntry gSymbolTable[];
extern const struct IconPair gIconPtrs;
extern u8 *gUnk_03000FC0; /* the save block: game flags at +0x38C */
extern u16 gUnk_0200000A;  /* BG1CNT shadow */
extern u16 gUnk_0200000C;  /* BG2CNT shadow */

struct ObjNode;
void sprite_update_cd0(struct ObjNode *obj);
void obj_release_slots(struct ObjNode *obj);
u32 mt19937_next(void);
void setup_obj_10bc(struct ObjNode *obj, u32 bank, u32 index, u32 withSize, s32 tiles, s32 unused, s32 size, s32 index2);

/* Reads one of the game flags of the save block */
#define menu_flag(id) test_flag(gUnk_03000FC0 + 0x38C, 0, id)

/* Puts the cursor on the current category; the flags 0x220 and 0x222 decide which categories exist. */
#define place_category(obj) \
    ((obj)->sprite30->y = 0x2C - ((u8)menu_flag(0x220) << 4) - ((u8)menu_flag(0x222) << 3) + (obj)->sel19E * (0x20 - ((u8)menu_flag(0x222) << 3)))

/* After the entries of the current place were collected again: clamps the chosen entry and the
 * cursor row to the new count (oldCount is the count before). */
#define REEL_FIX_COUNTS(obj, oldCount)                                                          \
    {                                                                                           \
        if ((obj)->count191[(obj)->place194] == 0)                                              \
        {                                                                                       \
            (obj)->symbol18B[(obj)->place194] &= 0x7F;                                          \
            obj_release_slots((struct ObjNode *)(obj)->sprite30);                                                 \
        }                                                                                       \
        else if ((oldCount) == 7 && (obj)->count191[(obj)->place194] == 6)                      \
        {                                                                                       \
            (obj)->symbol18B[(obj)->place194] = 0;                                              \
            (obj)->row18E[(obj)->place194] = 0;                                                 \
        }                                                                                       \
        else                                                                                    \
        {                                                                                       \
            (obj)->symbol18B[(obj)->place194] &= 0x7F;                                          \
            if ((obj)->count191[(obj)->place194] - 1 < (obj)->symbol18B[(obj)->place194])       \
            {                                                                                   \
                (obj)->symbol18B[(obj)->place194] = (obj)->count191[(obj)->place194] - 1;       \
                if ((obj)->count191[(obj)->place194] - 1 <= 5                                   \
                    && (obj)->symbol18B[(obj)->place194] < (obj)->row18E[(obj)->place194])      \
                    (obj)->row18E[(obj)->place194] = (obj)->symbol18B[(obj)->place194];         \
            }                                                                                   \
        }                                                                                       \
    }

/* Puts the marker on the cursor row of the current place */
static inline void reel_place_marker(struct WindowObj *obj)
{
    obj->sprite30->x = 0x4E;
    obj->sprite30->y = obj->row18E[obj->place194] * 11 + 12;
}

/* Shows the marker again if the current place has entries, then puts it on the cursor row */
static inline void reel_show_marker(struct WindowObj *obj)
{
    if (obj->count191[obj->place194] != 0)
        sprite_update_cd0((struct ObjNode *)obj->sprite30);
    obj->sprite30->x = 0x4E;
    obj->sprite30->y = obj->row18E[obj->place194] * 11 + 12;
}

/* BG2 control value of place 0 for the entry kinds 4 to 9, which use the second tile block */
static inline u16 reel_bg_scroll(struct WindowObj *obj)
{
    return ((((obj->vram17C + 0x800) / 0x800) & 0x1F) << 8) | 2;
}

/* The same marker placement, written out where the place address is shared with the code around it */
#define PLACE_MARKER(obj)                                                   \
    {                                                                       \
        (obj)->sprite30->x = 0x4E;                                          \
        (obj)->sprite30->y = (obj)->row18E[(obj)->place194] * 11 + 12;      \
    }

/* The kind of the entry chosen in the current place */
#define REEL_ITEM_KIND(obj) (gItemTable[(obj)->list8C[(obj)->symbol18B[(obj)->place194] & 0x7F]].kind)

/* After the entry of a place changed: redraws its marker, background or icon */
#define REEL_ENTRY_CHANGED(obj, oldSprite)                                                        \
    {                                                                                             \
        if ((obj)->count191[(obj)->place194] != 1)                                                \
            set_slot_value(0x5F, -1);                                                             \
        PLACE_MARKER(obj);                                                                        \
        if ((obj)->place194 == 0)                                                                 \
        {                                                                                         \
            if ((u8)(REEL_ITEM_KIND(obj) - 4) <= 5)                                               \
                gUnk_0200000C = reel_bg_scroll(obj);                                              \
            else                                                                                  \
                gUnk_0200000C = (((obj)->vram17C / 0x800) << 8) | 2;                              \
        }                                                                                         \
        else if ((obj)->place194 == 1)                                                            \
        {                                                                                         \
            if ((oldSprite) != gSymbolTable[(obj)->kindA6[(obj)->symbol18B[(obj)->place194]]].sprite) \
            {                                                                                     \
                (obj)->rebuild197 = 1;                                                            \
            }                                                                                     \
            else                                                                                  \
            {                                                                                     \
                obj_load_record((obj)->icon40,                                                    \
                                gSymbolTable[(obj)->kindA6[(obj)->symbol18B[(obj)->place194]]].record, \
                                -1, 0, 0);                                                        \
                sprite_update_cd0((obj)->icon40);                                                 \
            }                                                                                     \
        }                                                                                         \
        (obj)->redraw152 = 1;                                                                     \
        (obj)->redraw153 = 1;                                                                     \
        (obj)->mode198 = 0;                                                                       \
    }

/* After L or R switched the place: shows its marker, icon and background */
#define REEL_PLACE_CHANGED(obj)                                                                   \
    {                                                                                             \
        u8 kind_;                                                                                 \
                                                                                                  \
        if ((obj)->count191[(obj)->place194] == 0)                                                \
            obj_release_slots((struct ObjNode *)(obj)->sprite30);                                                   \
        else                                                                                      \
            sprite_update_cd0((struct ObjNode *)(obj)->sprite30);                                                   \
        if ((obj)->place194 == 1)                                                                 \
            sprite_update_cd0((obj)->icon40);                                                     \
        else if ((obj)->place194 == 0 && (kind_ = REEL_ITEM_KIND(obj)) > 3 && kind_ <= 9)         \
            gUnk_0200000C = reel_bg_scroll(obj);                                                  \
        else                                                                                      \
            gUnk_0200000C = (((obj)->vram17C / 0x800) << 8) | 2;                                  \
        set_slot_value(0x5F, -1);                                                                 \
        PLACE_MARKER(obj);                                                                        \
        (obj)->redraw152 = 1;                                                                     \
        (obj)->redraw153 = 1;                                                                     \
        (obj)->mode198 = 0;                                                                       \
    }

/* State 1 of the character menu: the reel of the three places (entry, row and count each). Mode 0
 * rolls a random stat every sixth frame; mode 2 waits 60 frames, then uses the chosen entry and
 * collects the entries again. Then the keys move the cursor, choose entries and targets, switch
 * places with L and R, or close the menu with B (returns 2 then, otherwise 0). */
u8 menu_reel_state1(struct WindowObj *obj)
{
    struct MenuParent *parent;
    struct IconPair icons;
    u8 mode;
    u8 place;
    u8 count;
    u32 pressed;
    u32 result;
    u32 aPlace; /* place under the cursor when A is pressed (0 in that path) */
    u8 done;

    parent = obj->parent14;
    icons = gIconPtrs;
    mode = obj->mode198;
    if (mode == 0)
    {
        if ((u8)(++obj->timer19B % 6) == 0)
        {
            obj->pickPrev19A = obj->pick199;
            obj->pick199 = mt19937_next() % 6;
            if (obj->pick199 == obj->pickPrev19A)
            {
                if (++obj->pick199 > 5)
                    obj->pick199 = mode;
            }
        }
    }
    else if (mode == 2)
    {
        u8 oldCount;

        if (++obj->timer19B <= 60)
            goto end;
        oldCount = obj->count191[obj->place194];
        text_slot_set(obj->list8C[obj->symbol18B[obj->place194] & 0x7F], obj->mark196, obj->pick199);
        obj->mark196 = 0;
        obj->count191[obj->place194] = build_menu_list(obj->list8C, 3, 0);
        REEL_FIX_COUNTS(obj, oldCount);
        obj_load_record((struct RecObj *)obj->sprite30, 0, 0, (void (*)(void *, s32))0, 0);
        reel_show_marker(obj);
        set_slot_value(0x67, -1);
        obj->redraw152 = 1;
        obj->redraw153 = 1;
        obj->mode198 = 1;
        obj->timer19B = 0;
        goto end;
    }

    /* the icon sprite of place 1 is set up again once the redraw is done */
    if (obj->rebuild197 != 0 && (done = obj->redraw152) == 0)
    {
        setup_obj_10bc(obj->icon40, 7, gSymbolTable[obj->kindA6[obj->symbol18B[obj->place194]]].sprite, 1, -1, -1, -1, -1);
        obj_load_record(obj->icon40, gSymbolTable[obj->kindA6[obj->symbol18B[obj->place194]]].record, -1, 0, done);
        sprite_update_cd0(obj->icon40);
        obj->rebuild197 = done;
        goto end;
    }

    if (obj->symbol18B[obj->place194] & 0x80)
    {
        /* an entry is chosen: R and L pick the target, A uses it, B takes the choice back */
        if ((obj->keys180->newKeys2 & 0x20) && obj->mark196 != 0xFD)
        {
            if (obj->mark196 == 1)
                goto end;
            obj->mark196 = 1;
            set_slot_value(0x5F, -1);
            obj->sprite30->x = icons.image[obj->mark196];
            obj->sprite30->y = 0x5D;
            goto end;
        }
        if ((obj->keys180->newKeys2 & 0x10) && obj->mark196 != 0xFD)
        {
            if (obj->mark196 == 0)
                goto end;
            obj->mark196 = 0;
            set_slot_value(0x5F, -1);
            obj->sprite30->x = icons.image[obj->mark196];
            obj->sprite30->y = 0x5D;
            goto end;
        }
        pressed = obj->keys180->newKeys2 & 1;
        if (pressed)
        {
            u16 stats[6] = {
                gParty->bro[obj->mark196].stat10, gParty->bro[obj->mark196].stat1E,
                gParty->bro[obj->mark196].stat26, gParty->bro[obj->mark196].stat16,
                gParty->bro[obj->mark196].stat1A, gParty->bro[obj->mark196].stat22,
            };

            result = 0;
            if (gItemTable[obj->list8C[obj->symbol18B[obj->place194] & 0x7F]].kind == 0xA)
            {
                /* the reel: stop at a stat that is not maxed out yet */
                if (!parent->sameArea && (s8)parent->side == obj->mark196)
                {
                    obj->pick199 = 0xFF;
                }
                else
                {
                    s32 tries;

                    for (tries = 0; tries < 6; tries++)
                    {
                        if (stats[obj->pick199] <= 0x3E6)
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
                {
                    set_slot_value(0x50, -1);
                    goto end;
                }
                set_slot_value(0x67, -1);
                obj_release_slots((struct ObjNode *)obj->sprite30);
                obj->mode198 = 2;
                obj->timer19B = 0;
                goto end;
            }

            obj->pick199 = 0xFF;
            if (!parent->sameArea)
            {
                if ((s8)parent->side == obj->mark196
                    && (u8)text_slot_set(obj->list8C[obj->symbol18B[obj->place194] & 0x7F], obj->mark196, obj->pick199) == 1)
                    result = 1;
            }
            else
            {
                if ((u8)(obj->list8C[obj->symbol18B[obj->place194] & 0x7F] - 4) <= 3)
                {
                    if ((u8)text_slot_set(obj->list8C[obj->symbol18B[obj->place194] & 0x7F], obj->mark196, obj->pick199) == 1)
                        result = 1;
                }
                else if ((u8)text_slot_set(obj->list8C[obj->symbol18B[obj->place194] & 0x7F], obj->mark196, obj->pick199) == 1)
                {
                    result = 1;
                }
            }
            if (!result)
            {
                set_slot_value(0x50, -1);
                goto end;
            }

            /* the entry was used: collect the entries again */
            {
                u8 oldCount = obj->count191[obj->place194];

                obj->mark196 = 0;
                obj->count191[obj->place194] = build_menu_list(obj->list8C, 3, 0);
                REEL_FIX_COUNTS(obj, oldCount);
            }
            obj_load_record((struct RecObj *)obj->sprite30, 0, 0, (void (*)(void *, s32))0, 0);
            reel_place_marker(obj);
            set_slot_value(0x67, -1);
            obj->redraw152 = 1;
            obj->redraw153 = 1;
            goto end;
        }
        if (!(obj->keys180->newKeys2 & 2))
            goto end;
        obj->symbol18B[obj->place194] &= 0x7F;
        obj->mark196 = pressed;
        set_slot_value(0x61, -1);
        obj_load_record((struct RecObj *)obj->sprite30, 0, 0, (void (*)(void *, s32))0, pressed);
        PLACE_MARKER(obj);
        obj->redraw152 = 1;
        obj->redraw153 = 1;
        goto end;
    }

    /* up: the previous entry of the place */
    if ((obj->keys180->repeatKeys6 & 0x40) && (count = obj->count191[obj->place194]) != 0)
    {
        u16 oldSprite;
        u8 place;

        if (obj->place194 == 1)
            oldSprite = gSymbolTable[obj->kindA6[obj->symbol18B[obj->place194]]].sprite;
        if (obj->symbol18B[obj->place194] == 0)
            obj->symbol18B[obj->place194] = count - 1;
        else
            obj->symbol18B[obj->place194] = obj->symbol18B[obj->place194] - 1;
        place = obj->place194;
        if (obj->count191[place] <= 6 && obj->symbol18B[place] == obj->count191[place] - 1)
            obj->row18E[place] = obj->symbol18B[place];
        else if (obj->row18E[obj->place194] != 0)
            obj->row18E[obj->place194]--;
        REEL_ENTRY_CHANGED(obj, oldSprite);
        goto end;
    }

    /* down: the next entry of the place */
    if ((obj->keys180->repeatKeys6 & 0x80) && obj->count191[obj->place194] != 0)
    {
        u16 oldSprite;
        u8 place;

        if (obj->place194 == 1)
            oldSprite = gSymbolTable[obj->kindA6[obj->symbol18B[obj->place194]]].sprite;
        if (obj->symbol18B[obj->place194] == obj->count191[obj->place194] - 1)
            obj->symbol18B[obj->place194] = 0;
        else
            obj->symbol18B[obj->place194]++;
        place = obj->place194;
        if (obj->count191[place] <= 6 && obj->symbol18B[place] == 0)
            obj->row18E[place] = 0;
        else if (obj->row18E[obj->place194] != 5)
            obj->row18E[obj->place194]++;
        REEL_ENTRY_CHANGED(obj, oldSprite);
        goto end;
    }

    /* A on place 0: choose the entry and find out whom it can be used on */
    if ((obj->keys180->newKeys2 & 1) && (aPlace = obj->place194) == 0)
    {
        u32 savedHp = 0;
        u32 side;

        if (!parent->sameArea)
        {
            savedHp = gParty->bro[(side = parent->side) ^ 1].hp;
            gParty->bro[side ^ 1].hp = aPlace;
        }
        obj->mark196 = text_slot_status(obj->list8C[obj->symbol18B[obj->place194]]);
        if (!(gItemTable[obj->list8C[obj->symbol18B[obj->place194] & 0x7F]].flags4 & 1))
            obj->mark196 |= 0xFF;
        if (gParty->bro[(side = parent->side) ^ 1].hp == 0)
            gParty->bro[side ^ 1].hp = savedHp;
        if (obj->mark196 == 0xFF)
        {
            set_slot_value(0x50, -1);
            goto end;
        }
        if (obj->mark196 == 0xFD)
        {
            if (!parent->sameArea)
            {
                obj->mark196 = parent->side;
                obj->sprite30->x = icons.image[obj->mark196];
                obj->sprite30->y = 0x5D;
            }
            else
            {
                obj->sprite30->x = 0x66;
                obj->sprite30->y = 0x35;
                obj_load_record((struct RecObj *)obj->sprite30, 5, 0, (void (*)(void *, s32))0, aPlace);
            }
            obj->symbol18B[obj->place194] |= 0x80;
            set_slot_value(0x60, -1);
            obj->redraw152 = 1;
            obj->redraw153 = 1;
            goto end;
        }
        obj->symbol18B[obj->place194] |= 0x80;
        set_slot_value(0x60, -1);
        obj->redraw152 = 1;
        obj->redraw153 = 1;
        obj->mode198 = aPlace;
        obj->sprite30->x = icons.image[obj->mark196];
        obj->sprite30->y = 0x5D;
        goto end;
    }

    /* B: close the menu */
    if (obj->keys180->newKeys2 & 2)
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
        obj->slide88->layers[0].tile = obj->h1C8[1];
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
        return 2;
    }

    /* L and R: the previous or next place */
    if ((u16)(obj->keys180->newKeys2 & 0x200))
    {
        if (obj->place194 == 1)
            obj_release_slots(obj->icon40);
        if (obj->place194 == 0)
            obj->place194 = 2;
        else
            obj->place194--;
        REEL_PLACE_CHANGED(obj);
        goto end;
    }
    if (obj->keys180->newKeys2 & 0x100)
    {
        if (obj->place194 == 1)
            obj_release_slots(obj->icon40);
        if (obj->place194 == 2)
            obj->place194 = 0;
        else
            obj->place194++;
        REEL_PLACE_CHANGED(obj);
    }
end:
    return 0;
}

/* One frame of the character menu cursor. Mode 0 browses the categories and their cells, mode 1
 * flips the page side once the page sprite is idle, mode 2 opens the menu. */
u8 char_menu_cursor_step(struct WindowObj *obj)
{
    struct MenuParent *parent;
    u8 *tables[3];
    u8 mode;

    parent = obj->parent14;
    mode = obj->mode1A0;
    if (mode != 0)
    {
        if (mode == 2)
        {
            sub_08115F54(obj->menu20, 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
            obj->sub156 = 1;
            obj->state14F = 8;
            obj->blend17E = 0x3E40;
            *(u16 *)0x02000040 = 0xF0; /* WIN0H shadow */
            *(u16 *)0x02000048 = 0x19; /* WININ shadow */
            *(u16 *)0x0200004A = 0x1F; /* WINOUT shadow */
            obj->byte154 = 1;
            set_slot_value(0x61, -1);
            obj->slide88->state = 3;
            obj->slide88->layers[0].tile = obj->h1C8[1];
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
            obj->mode1A0 = 0;
        }
        else
        {
            struct PageSprite *page = obj->page3C;
            if ((page->flags12 & 8) || (page->b23 == 0 && page->b20 < 0))
            {
                obj->mode1A0 = 0;
                obj->side19F ^= 1;
                obj_load_record((struct RecObj *)obj->page3C, obj->side19F + 1, -1, (void (*)(void *, s32))0, 0);
                sprite_update_cd0((struct ObjNode *)obj->page3C);
                gUnk_0200000C = ((obj->h1C8[obj->side19F + 3] >> 11) << 8) | 2;
                obj->redraw152 = 1;
                obj->redraw153 = 1;
            }
        }
    }
    else
    {
        u8 entered = obj->sel19E & 0x80;

        if (entered)
        {
            if (obj->keys180->newKeys2 & 1)
            {
                u8 cat;
                tables[0] = obj->textDE;
                tables[1] = obj->text10C;
                tables[2] = obj->text138;
                if (!parent->sameArea && (s8)parent->side != obj->side19F)
                {
                    set_slot_value(0x50, -1);
                }
                else if (cat = obj->sel19E & 0x7F,
                         char_menu_cell(cat, tables[cat][obj->row1A4], obj->side19F, 1))
                {
                    obj->b1A6 = 1;
                    obj->anim1B0[0] = 0x64;
                    obj->anim1B0[1] = obj->column1A5 * 11 + 0x18;
                    obj->anim1B0[4] = 0x64;
                    obj->anim1B0[5] = 8;
                    obj->anim1B0[2] = 0x50;
                    obj->anim1B0[3] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->anim1B0[1] + obj->anim1B0[5], 2);
                    init_anim_record(obj->buf2C, obj->anim1B0, 3, 0x1000);
                    obj->path1A8 = 0x6400;
                    obj->path1AC = (obj->column1A5 * 11 + 0x18) << 8;
                    set_slot_value(0x60, -1);
                }
                else
                {
                    set_slot_value(0x50, -1);
                }
            }
            else if ((u16)(obj->keys180->newKeys2 & 2))
            {
                obj->sel19E = obj->sel19E & 0x7F;
                gUnk_0200000A = ((obj->h1C8[6] >> 11) << 8) | 2;
                place_category(obj);
                obj->redraw152 = 1;
                obj->redraw153 = 1;
                set_slot_value(0x61, -1);
            }
            else if (obj->keys180->repeatKeys6 & 0x40)
            {
                u8 row = obj->row1A4;
                u8 count;
                if (row == obj->counts1A1[obj->sel19E & 0x7F] - 1)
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
            else if (obj->keys180->repeatKeys6 & 0x80)
            {
                if (obj->row1A4 == 0)
                    obj->row1A4 = obj->counts1A1[obj->sel19E & 0x7F] - 1;
                else
                    obj->row1A4--;
                if (obj->counts1A1[obj->sel19E & 0x7F] <= 6 && obj->row1A4 == obj->counts1A1[obj->sel19E & 0x7F] - 1)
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
            if (obj->keys180->newKeys2 & 1)
            {
                obj->row1A4 = obj->counts1A1[obj->sel19E] - 1;
                obj->column1A5 = 0;
                obj->sel19E |= 0x80;
                obj->sprite30->y = obj->column1A5 * 11 + 0x1C;
                gUnk_0200000A = ((obj->h1C8[5] >> 11) << 8) | 2;
                obj->redraw152 = 1;
                obj->redraw153 = 1;
                set_slot_value(0x5F, -1);
            }
            else if (obj->keys180->newKeys2 & 2)
            {
                obj->mode1A0 = 2;
                obj_release_slots((struct ObjNode *)obj->page3C);
            }
            else
            {
                if ((u16)(obj->keys180->repeatKeys6 & 0x40))
                {
                    u8 before = obj->sel19E;
                    if ((u8)menu_flag(0x220))
                    {
                        if ((u8)menu_flag(0x222))
                        {
                            if (obj->sel19E == 0)
                            {
                                obj->sel19E = 2;
                                goto back_done;
                            }
                        }
                        else if (obj->sel19E == 0)
                        {
                            obj->sel19E = 1;
                            goto back_done;
                        }
                        obj->sel19E--;
                    }
                back_done:
                    if (before != obj->sel19E)
                    {
                        set_slot_value(0x5F, -1);
                        obj->redraw152 = 1;
                        obj->redraw153 = 1;
                        place_category(obj);
                    }
                }
                else if (obj->keys180->repeatKeys6 & 0x80)
                {
                    u8 before = obj->sel19E;
                    if ((u8)menu_flag(0x220))
                    {
                        if ((u8)menu_flag(0x222) && obj->sel19E == 2)
                        {
                            obj->sel19E = 0;
                            obj->redraw152 = 1;
                            obj->redraw153 = 1;
                        }
                        else if (!(u8)menu_flag(0x222) && obj->sel19E == 1)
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
                    if (before != obj->sel19E)
                    {
                        set_slot_value(0x5F, -1);
                        obj->redraw152 = 1;
                        obj->redraw153 = 1;
                        place_category(obj);
                    }
                }
            }
        }
        if (obj->keys180->newKeys2 & 0x300)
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
                obj_load_record((struct RecObj *)obj->page3C, 0, 5, (void (*)(void *, s32))0, 0);
                sprite_update_cd0((struct ObjNode *)obj->page3C);
                obj->page3C->b20 = 0xF0;
                ((struct PageSpriteBits *)obj->page3C)->mode = 1;
            }
            if ((obj->keys180->newKeys2 & 0x300) && obj->side19F == 0)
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
                obj_load_record((struct RecObj *)obj->page3C, 0, 0, (void (*)(void *, s32))0, 0);
                sprite_update_cd0((struct ObjNode *)obj->page3C);
                obj->page3C->b20 = 0x10;
                ((struct PageSpriteBits *)obj->page3C)->mode = 1;
            }
        }
    }
    return 0;
}
