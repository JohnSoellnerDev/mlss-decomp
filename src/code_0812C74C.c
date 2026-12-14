/* agbcc: -fno-builtin */
#include "global.h"
#include "ram_routines.h"

struct ObjLists
{
    u8 filler0[0x3C];
    u32 root;
};

extern struct ObjLists gUnk_0203FFB8;
extern u32 (*gUnk_03000D48)();

/* A sprite of the menu screen (create_obj_de4): the cursor and the hand. */
struct MenuSprite
{
    s16 x;
    s16 y;
    u8 filler4[0xE - 0x4];
    u16 attrE;
    u8 b0_10 : 1;
    u8 pal10 : 5;
    u8 hi10 : 2;
    u8 filler11;
    u8 b0_12 : 1;
    u8 prio12 : 2;
    u8 rest12 : 5;
    u8 filler13[0x1F - 0x13];
    u8 lo1F : 2;
    u8 b2_1F : 2;
    u8 b4_1F : 2;
    u8 b6_1F : 2;
    u8 filler20[0x29 - 0x20];
    u8 b0_29 : 1;
    u8 b1_29 : 1;
    u8 b2_29 : 3;
    u8 b5_29 : 1;
    u8 b6_29 : 2;
};

/* The key input settings (gUnk_03000388) as the menu reads them. */
struct MenuKeys
{
    u16 held0;
    u16 newKeys2;    /* keys newly pressed this frame */
    u16 unk4;
    u16 repeatKeys6; /* keys newly pressed or repeating */
};

/* An entry of gItemTable (16 bytes). */
struct MenuItemEntry
{
    u8 filler0;
    u8 tile1;   /* its icon among the shop's tiles */
    u8 tile2;   /* its icon among the bag's tiles */
    u8 index3;
    u8 filler4[0xA - 0x4];
    u16 priceA;
    u8 fillerC[0x10 - 0xC];
};

/* The screen that owns a menu (MenuObj.parent14). */
struct MenuParent
{
    u8 filler0[0x208];
    u8 flags208; /* bit 2: the bro in front (0 Mario, 1 Luigi); bits 4 and 6: a bro is missing */
};

/* A shop menu screen (menu_screen_init in code_0812A8F8): flagsBD set lists the stage's items
 * (flagsBE bit 0 for the gear and badge lists), clear lists the bros' items. */
struct MenuObj
{
    u8 state0;
    u8 filler1[0x14 - 0x1];
    struct MenuParent *parent14;
    u8 filler18[0x28 - 0x18];
    void *anim28;
    struct MenuSprite *cursor2C;
    struct MenuSprite *hand30;
    u8 filler34[0x3C - 0x34];
    struct MenuKeys *keys3C;
    u8 *unk40;    /* entries of the list: ids, bit 7 marks a new one */
    u8 *unk44;
    u8 *unk48;
    u16 *unk4C;
    u16 *unk50;
    u16 *unk54;   /* per entry: a second value (the price box shows it divided by 4) */
    u16 *unk58;   /* per entry: its price */
    u8 filler5C[0x68 - 0x5C];
    s32 path68;   /* start point of the hand's path */
    s32 path6C;
    s16 points70[6]; /* the hand's path: three points x, y */
    u16 vram7C[9];   /* VRAM offsets of the loaded tile maps */
    u8 filler8E[0xA8 - 0x8E];
    u16 countA8;  /* entries */
    u16 countAA;  /* items (the first entries) */
    u16 countAC;  /* gRowTableC rows (the last entries) */
    u16 countAE;  /* gRowTable rows (after the items) */
    u16 valueB0;  /* menu_item_value of the entry under the cursor */
    u16 priceB2;
    u16 indexB4;
    u16 kindB6;
    u8 flagB8;    /* menu_redraw_step */
    u8 stepB9;
    u8 unkBA;
    u8 modeBB;    /* 1: hand moving, 2: hand animating */
    u8 broBC;     /* the bro who tries the gear on (0xFF: none) */
    u8 flagsBD;
    u8 flagsBE;
    u8 newBF;
    u8 unkC0;     /* gear screen: bits 0-6 the table (0 gRowTable, 1 gRowTableC), bit 7 chosen */
    u8 unkC1;     /* gear screen: which of two tile maps is shown on BG1 */
    u8 amountC2;  /* amount to buy or sell */
    u8 maxC3;     /* the most that can be bought or sold */
    u8 cursorC4;  /* bits 0-6: entry under the cursor, bit 7: choosing the amount */
    u8 rowC5;     /* screen row of the cursor, 0-5 */
    u8 unkC6;     /* gear screen: bits 0-6 the bro choice, bit 7 choosing the bro */
};

/* One bro's record in gParty: his stats and the rows of the gear tables he wears. */
struct PartyBro
{
    u8 filler0[0x12];
    u16 unk12;
    u8 filler14[0x18 - 0x14];
    u16 unk18;
    u8 filler1A[0x1C - 0x1A];
    u16 unk1C;
    u8 filler1E[0x24 - 0x1E];
    u16 unk24;
    u8 filler26[0x31 - 0x26];
    u8 gearC31; /* worn row of gRowTableC */
    u8 gear32;  /* worn row of gRowTable */
    u8 gear33;  /* worn row of gRowTable8 */
    u8 filler34[0x3C - 0x34];
};

/* The party record (gParty): Mario's and Luigi's records, the coins and how many of each item
 * and gear row they carry (worn gear included). */
struct PartyItems
{
    struct PartyBro bros[2];
    u8 filler78[0x88 - 0x78];
    u16 coins88;
    u8 items8A[0xBA - 0x8A]; /* per item: the amount carried (0xFF: never had one) */
    u8 gearCBA[0xF2 - 0xBA]; /* per gRowTableC row */
    u8 gearF2[0x38];         /* per gRowTable row */
};

extern struct PartyItems *gParty;

/* A row of gRowTable and gRowTableC (20 bytes). */
struct GearRow
{
    u8 filler0[4];
    u16 price4;
    u8 filler6[0xE - 0x6];
    u8 indexE;
    u8 fillerF[0x11 - 0xF];
    u8 wearers11; /* bit per bro who can wear it (gRowTable) */
    u8 filler12[0x14 - 0x12];
};

extern const struct GearRow gRowTable[];
extern const struct GearRow gRowTableC[];
extern u16 gUnk_0200000A; /* BG1CNT shadow */
extern u16 gUnk_0200000C; /* BG2CNT shadow */
extern const struct MenuItemEntry gItemTable[];

void *create_obj_de4(u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void sprite_update_cd0(void *sprite);
void update_obj_list(void);
void obj_list_pass_0a8c(void);
void set_slot_value(u32 id, s32 value);
void init_anim_record(void *rec, void *points, u16 count, s16 speed);
void obj_release_slots(void *obj);
u16 menu_item_value(void *menu, u16 amount, u8 index, u8 kind, u8 bonusMode);
u32 draw_sprite(u32 oam, s16 x, s16 y, u8 mode, u8 shape, u8 size, u16 tile, u8 prio, u8 palette, u8 flipH, u8 flipV);
u32 draw_decimal_sprites(u8 flags, u32 value, u32 oam, s16 x, u16 y, u8 width, s8 palette, s8 spacing);
u32 draw_party_stats(u32 oam, u8 bro, u8 prevGear, u8 gear, u8 force);
u32 draw_party_stats_2(u32 oam, u8 bro, u8 prevGear, u8 gear, u8 force);
void *memcpy(void *dst, const void *src, unsigned long n);
void menu_cursor_update(struct MenuObj *obj);

/* The shop's sell list: items, then gRowTable rows, then gRowTableC rows. Without the amount
 * cursor (bit 7 of cursorC4), A starts it with the amount carried as the most (worn gear left
 * out), B leaves the list (returns 2), Up and Down move the cursor. With the amount cursor, A
 * sells: the coins go up by amount * price (at most 9999) and an entry with none left to sell is
 * taken out of the list (returns 2 when the list is empty); B ends the amount cursor, Up and Down
 * change the amount between 1 and maxC3. Returns 0 otherwise. */
u8 menu_list_input(struct MenuObj *obj)
{
    struct MenuKeys *keys;
    u16 up;

    if (obj->cursorC4 & 0x80)
    {
        struct MenuKeys *input;

        if (obj->keys3C->newKeys2 & A_BUTTON)
        {
            u16 *lists[3];
            s32 total;
            s32 list;
            s32 i;

            total = obj->countA8;
            list = 0;
            if ((obj->cursorC4 & 0x7F) < obj->countAA)
            {
                gParty->items8A[obj->unk40[obj->cursorC4 & 0x7F]] -= obj->amountC2;
                if (gParty->items8A[obj->unk40[obj->cursorC4 & 0x7F]] == 0)
                    list = 1;
            }
            else if (obj->countAA <= (obj->cursorC4 & 0x7F) && (obj->cursorC4 & 0x7F) < obj->countAA + obj->countAE
                     && obj->countAE != 0)
            {
                gParty->gearF2[obj->unk40[obj->cursorC4 & 0x7F]] -= obj->amountC2;
                if (gParty->gearF2[obj->unk40[obj->cursorC4 & 0x7F]] == 0
                    || (gParty->gearF2[obj->unk40[obj->cursorC4 & 0x7F]] == 2
                        && gParty->bros[0].gear32 == obj->unk40[obj->cursorC4 & 0x7F]
                        && gParty->bros[0].gear32 == gParty->bros[1].gear32)
                    || (gParty->gearF2[obj->unk40[obj->cursorC4 & 0x7F]] == 1
                        && (gParty->bros[0].gear32 == obj->unk40[obj->cursorC4 & 0x7F]
                            || gParty->bros[1].gear32 == obj->unk40[obj->cursorC4 & 0x7F])))
                    list = 2;
            }
            else if (obj->countAA + obj->countAE <= (obj->cursorC4 & 0x7F) && (obj->cursorC4 & 0x7F) < obj->countA8
                     && obj->countAC != 0)
            {
                gParty->gearCBA[obj->unk40[obj->cursorC4 & 0x7F]] -= obj->amountC2;
                if (gParty->gearCBA[obj->unk40[obj->cursorC4 & 0x7F]] == 0
                    || (gParty->gearCBA[obj->unk40[obj->cursorC4 & 0x7F]] == 2
                        && gParty->bros[0].gearC31 == obj->unk40[obj->cursorC4 & 0x7F]
                        && gParty->bros[0].gearC31 == gParty->bros[1].gearC31)
                    || (gParty->gearCBA[obj->unk40[obj->cursorC4 & 0x7F]] == 1
                        && (gParty->bros[0].gearC31 == obj->unk40[obj->cursorC4 & 0x7F]
                            || gParty->bros[1].gearC31 == obj->unk40[obj->cursorC4 & 0x7F])))
                    list = 3;
            }
            gParty->coins88 += obj->priceB2 * obj->amountC2;
            if (gParty->coins88 > 9999)
                gParty->coins88 = 9999;
            obj->priceB2 = 0;
            set_slot_value(0x67, -1);
            if (list != 0)
            {
                lists[0] = &obj->countAA;
                lists[1] = &obj->countAE;
                lists[2] = &obj->countAC;
                for (i = obj->cursorC4 & 0x7F; i < obj->countA8 - 1; i++)
                {
                    obj->unk40[i] = obj->unk40[i + 1];
                    obj->unk54[i] = obj->unk54[i + 1];
                    obj->unk58[i] = obj->unk58[i + 1];
                }
                obj->unk40[obj->countA8 - 1] = 0xFF;
                obj->unk54[obj->countA8 - 1] = 0xFFFF;
                obj->unk58[obj->countA8 - 1] = 0xFFFF;
                (*lists[list - 1])--;
                obj->countA8--;
            }
            if (obj->countA8 == 0)
            {
                obj_release_slots(obj->cursor2C);
                return 2;
            }
            if (total == 7 && obj->countA8 == 6)
            {
                obj->cursorC4 = 0;
                obj->rowC5 = 0;
            }
            else
            {
                obj->cursorC4 &= 0x7F;
                if (obj->countA8 - 1 < obj->cursorC4)
                {
                    obj->cursorC4 = obj->countA8 - 1;
                    if (obj->countA8 - 1 <= 5 && obj->cursorC4 < obj->rowC5)
                        obj->rowC5 = obj->cursorC4;
                }
            }
            obj->amountC2 = 1;
            obj->cursor2C->x = 0x24;
            obj->cursor2C->y = obj->rowC5 * 11 + 0x1C;
            obj->flagB8 = 1;
            obj->stepB9 = 1;
        }
        input = obj->keys3C;
        if (input->newKeys2 & B_BUTTON)
        {
            obj->cursorC4 &= 0x7F;
            obj->amountC2 = 1;
            obj->cursor2C->x = 0x24;
            obj->cursor2C->y = obj->rowC5 * 11 + 0x1C;
            obj->flagB8 = 1;
            obj->stepB9 = 1;
            set_slot_value(0x61, -1);
            return 0;
        }
        if (input->repeatKeys6 & DPAD_UP)
        {
            if (++obj->amountC2 > obj->maxC3)
                obj->amountC2 = 1;
        }
        else if (input->repeatKeys6 & DPAD_DOWN)
        {
            if (--obj->amountC2 == 0)
                obj->amountC2 = obj->maxC3;
        }
        else
        {
            return 0;
        }
        set_slot_value(0x5F, -1);
        return 0;
    }

    keys = obj->keys3C;
    if (keys->newKeys2 & B_BUTTON)
    {
        set_slot_value(0x61, -1);
        return 2;
    }
    if (keys->newKeys2 & A_BUTTON)
    {
        obj->amountC2 = 1;
        if (obj->cursorC4 < obj->countAA)
        {
            obj->maxC3 = gParty->items8A[obj->unk40[obj->cursorC4]];
            obj->priceB2 = obj->unk58[obj->cursorC4];
        }
        else if (obj->countAA <= obj->cursorC4 && obj->cursorC4 < obj->countAA + obj->countAE && obj->countAE != 0)
        {
            obj->maxC3 = gParty->gearF2[obj->unk40[obj->cursorC4]];
            if (gParty->bros[0].gear32 == obj->unk40[obj->cursorC4])
                obj->maxC3--;
            if (gParty->bros[1].gear32 == obj->unk40[obj->cursorC4])
                obj->maxC3--;
            obj->priceB2 = obj->unk58[obj->cursorC4];
        }
        else if (obj->countAA + obj->countAE <= obj->cursorC4 && obj->cursorC4 < obj->countA8 && obj->countAC != 0)
        {
            obj->maxC3 = gParty->gearCBA[obj->unk40[obj->cursorC4]];
            if (gParty->bros[0].gearC31 == obj->unk40[obj->cursorC4])
                obj->maxC3--;
            if (gParty->bros[1].gearC31 == obj->unk40[obj->cursorC4])
                obj->maxC3--;
            obj->priceB2 = obj->unk58[obj->cursorC4];
        }
        obj->cursorC4 |= 0x80;
        obj->cursor2C->x = 0xA4;
        obj->cursor2C->y = 0x72;
        obj->unkBA = 0;
        obj->flagB8 = 1;
        obj->stepB9 = 1;
        set_slot_value(0x60, -1);
        return 0;
    }
    up = keys->repeatKeys6 & DPAD_UP;
    if (up)
    {
        if (obj->cursorC4 == 0)
            obj->cursorC4 = obj->countA8 - 1;
        else
            obj->cursorC4--;
        if (obj->countA8 <= 6 && obj->cursorC4 == obj->countA8 - 1)
            obj->rowC5 = obj->countA8 - 1;
        else if (obj->rowC5 != 0)
            obj->rowC5--;
    }
    else if (keys->repeatKeys6 & DPAD_DOWN)
    {
        if (obj->cursorC4 == obj->countA8 - 1)
            obj->cursorC4 = 0;
        else
            obj->cursorC4++;
        if (obj->countA8 <= 6 && obj->cursorC4 == 0)
            obj->rowC5 = 0;
        else if (obj->rowC5 != 5)
            obj->rowC5++;
    }
    else
    {
        return 0;
    }
    obj->cursor2C->y = obj->rowC5 * 11 + 0x1C;
    set_slot_value(0x5F, -1);
    menu_cursor_update(obj);
    obj->flagB8 = 1;
    obj->stepB9 = 1;
    return 0;
}

/* Choosing how many of a shop entry to buy. Without the amount cursor (bit 7 of cursorC4), A
 * starts it when the entry can be bought (the most is the coins divided by the price, at most 99
 * in all with the ones already owned), B leaves the list (returns 2), Up and Down move the
 * cursor. With the amount cursor, A starts the hand's path from the entry's row to the bag, B
 * ends the amount cursor, Up and Down change the amount between 1 and maxC3. Returns 0
 * otherwise. */
u8 menu_amount_input(struct MenuObj *obj)
{
    struct MenuKeys *keys;
    u16 up;

    if (obj->cursorC4 & 0x80)
    {
        struct MenuKeys *input;

        if (obj->keys3C->newKeys2 & A_BUTTON)
        {
            obj->modeBB = 1;
            obj->points70[0] = 0x1C;
            obj->points70[1] = obj->rowC5 * 11 + 0x18;
            obj->points70[4] = 0xC0;
            obj->points70[5] = 0x2C;
            obj->points70[2] = 0xC0;
            obj->points70[3] = obj->rowC5 * 11 + 0x18;
            init_anim_record(obj->anim28, obj->points70, 3, 0xA00);
            obj->path68 = 0x1C00;
            obj->path6C = (obj->rowC5 * 11 + 0x18) << 8;
            set_slot_value(0x60, -1);
            obj_release_slots(obj->cursor2C);
        }
        input = obj->keys3C;
        if (input->newKeys2 & B_BUTTON)
        {
            obj->cursorC4 &= 0x7F;
            obj->amountC2 = 1;
            obj->cursor2C->x = 0x24;
            obj->cursor2C->y = obj->rowC5 * 11 + 0x1C;
            obj->flagB8 = 1;
            obj->stepB9 = 1;
            set_slot_value(0x61, -1);
            return 0;
        }
        if (input->repeatKeys6 & DPAD_UP)
        {
            if (++obj->amountC2 > obj->maxC3)
                obj->amountC2 = 1;
        }
        else if (input->repeatKeys6 & DPAD_DOWN)
        {
            if (--obj->amountC2 == 0)
                obj->amountC2 = obj->maxC3;
        }
        else
        {
            return 0;
        }
        set_slot_value(0x5F, -1);
        return 0;
    }

    keys = obj->keys3C;
    if (keys->newKeys2 & B_BUTTON)
    {
        set_slot_value(0x61, -1);
        return 2;
    }
    if (keys->newKeys2 & A_BUTTON)
    {
        u16 price = obj->unk58[obj->cursorC4];
        u16 most = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(gParty->coins88, price);
        struct PartyItems *party = gParty;
        u8 owned;

        if (party->items8A[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F] != 99 && price <= party->coins88)
        {
            obj->amountC2 = 1;
            if (most > 99)
                most = 99;
            if (party->items8A[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F] != 0xFF)
            {
                owned = party->items8A[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F];
                if (owned + most > 99)
                    most = 99 - owned;
            }
            obj->maxC3 = most;
            obj->priceB2 = price;
            obj->cursorC4 |= 0x80;
            obj->cursor2C->x = 0xA4;
            obj->cursor2C->y = 0x72;
            obj->unkBA = 0;
            obj->flagB8 = 1;
            obj->stepB9 = 1;
            set_slot_value(0x60, -1);
            return 0;
        }
        else
        {
            set_slot_value(0x50, -1);
            return 0;
        }
    }
    up = keys->repeatKeys6 & DPAD_UP;
    if (up)
    {
        if (obj->cursorC4 == 0)
            obj->cursorC4 = obj->countA8 - 1;
        else
            obj->cursorC4--;
        if (obj->countA8 <= 6 && obj->cursorC4 == obj->countA8 - 1)
            obj->rowC5 = obj->countA8 - 1;
        else if (obj->rowC5 != 0)
            obj->rowC5--;
        obj->cursor2C->y = obj->rowC5 * 11 + 0x1C;
        obj->valueB0 = menu_item_value(obj, 0, gItemTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].index3, 3, 0);
        obj->flagB8 = 1;
        obj->stepB9 = 1;
        set_slot_value(0x5F, -1);
    }
    else if (keys->repeatKeys6 & DPAD_DOWN)
    {
        if (obj->cursorC4 == obj->countA8 - 1)
            obj->cursorC4 = 0;
        else
            obj->cursorC4++;
        if (obj->countA8 <= 6 && obj->cursorC4 == 0)
            obj->rowC5 = 0;
        else if (obj->rowC5 != 5)
            obj->rowC5++;
        obj->cursor2C->y = obj->rowC5 * 11 + 0x1C;
        obj->valueB0 = menu_item_value(obj, 0, gItemTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].index3, 3, 0);
        obj->flagB8 = 1;
        obj->stepB9 = 1;
        set_slot_value(0x5F, -1);
    }
    return 0;
}

/* One step of the gear shop's cursor. unkC0 picks the table (gRowTable or gRowTableC, Up and
 * Down, A chooses it, B leaves with 2), cursorC4 the entry in it (A chooses one the bros can
 * afford and do not carry nine of yet), unkC6 the bro who tries it on (Left and Right, A starts
 * the hand's path to him or back when he cannot wear it). L and R switch the tile map shown on
 * BG1 while no entry is chosen. Returns 0 otherwise. */
u8 menu_entry_cursor_step_0812D0FC(struct MenuObj *obj)
{
    struct MenuParent *parent = obj->parent14;
    u8 *carried[2];
    u32 chosen;

    carried[0] = gParty->gearF2;
    carried[1] = gParty->gearCBA;
    if (obj->unkC0 & 0x80)
    {
        if (obj->unkC6 & 0x80)
        {
            if (obj->keys3C->newKeys2 & A_BUTTON)
            {
                if (obj->unkC0 & 0x7F)
                {
                    u8 flags = parent->flags208;

                    if (!(flags & 0x50))
                    {
                        if (!(obj->unkC6 & 0x7F))
                            obj->broBC = (u32)(flags << 29) >> 31;
                        else
                            obj->broBC = 0xFF;
                    }
                    else if ((obj->unkC6 & 0x7F) == 2)
                        obj->broBC = 0xFF;
                    else
                        obj->broBC = obj->unkC6 & 0x7F;
                }
                else
                {
                    u8 flags = parent->flags208;

                    if (!(flags & 0x50))
                    {
                        if (!(obj->unkC6 & 0x7F))
                            obj->broBC = (u32)(flags << 29) >> 31;
                        else
                            obj->broBC = 0xFF;
                    }
                    else
                    {
                        u8 bro = obj->unkC6 & 0x7F;
                        u8 wearers = gRowTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].wearers11;

                        if (bro != (wearers + 1) >> 1)
                        {
                            if (wearers == 3)
                                obj->broBC = bro;
                            else
                                obj->broBC = wearers - 1;
                        }
                        else
                            obj->broBC = 0xFF;
                    }
                }
                obj->modeBB = 1;
                obj->points70[0] = 0x1C;
                obj->points70[1] = obj->rowC5 * 11 + 8;
                if (obj->broBC != 0xFF)
                {
                    obj->points70[4] = 0x10;
                    obj->points70[5] = 0x48;
                    obj->points70[2] = 0;
                    obj->points70[3] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->points70[1] + obj->points70[5], 2);
                    set_slot_value(0x60, -1);
                }
                else
                {
                    obj->points70[4] = 0xC0;
                    obj->points70[5] = 0x2C;
                    obj->points70[2] = 0xC0;
                    obj->points70[3] = obj->rowC5 * 11 + 8;
                    set_slot_value(0x61, -1);
                }
                init_anim_record(obj->anim28, obj->points70, 3, 0xA00);
                obj->path68 = 0x1C00;
                obj->path6C = (obj->rowC5 * 11 + 8) << 8;
                obj_release_slots(obj->cursor2C);
            }
            else if (obj->keys3C->newKeys2 & B_BUTTON)
            {
                obj->broBC = 0xFF;
                obj->modeBB = 1;
                obj->points70[0] = 0x1C;
                obj->points70[1] = obj->rowC5 * 11 + 8;
                obj->points70[4] = 0xC0;
                obj->points70[5] = 0x2C;
                obj->points70[2] = 0xC0;
                obj->points70[3] = obj->rowC5 * 11 + 8;
                init_anim_record(obj->anim28, obj->points70, 3, 0xA00);
                obj->path68 = 0x1C00;
                obj->path6C = (obj->rowC5 * 11 + 8) << 8;
                obj_release_slots(obj->cursor2C);
                set_slot_value(0x61, -1);
            }
            else if (obj->keys3C->newKeys2 & DPAD_LEFT)
            {
                if (obj->unkC6 & 0x7F)
                {
                    obj->unkC6 = obj->unkC6 - 1;
                    obj->cursor2C->x = (obj->unkC6 & 0x7F) * 62 + 0x18;
                }
                set_slot_value(0x5F, -1);
            }
            else if (obj->keys3C->newKeys2 & DPAD_RIGHT)
            {
                if (obj->unkC0 & 0x7F)
                {
                    if (!(parent->flags208 & 0x50))
                    {
                        if ((obj->unkC6 & 0x7F) != 1)
                        {
                            obj->unkC6 = obj->unkC6 + 1;
                            obj->cursor2C->x = (obj->unkC6 & 0x7F) * 62 + 0x18;
                        }
                    }
                    else if ((obj->unkC6 & 0x7F) != 2)
                    {
                        obj->unkC6 = obj->unkC6 + 1;
                        obj->cursor2C->x = (obj->unkC6 & 0x7F) * 62 + 0x18;
                    }
                }
                else
                {
                    u8 flags = parent->flags208;

                    if (!(flags & 0x50)
                        && (gRowTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].wearers11 >> ((u32)(flags << 29) >> 31)) & 1)
                    {
                        if ((obj->unkC6 & 0x7F) != 1)
                        {
                            obj->unkC6 = obj->unkC6 + 1;
                            obj->cursor2C->x = (obj->unkC6 & 0x7F) * 62 + 0x18;
                        }
                    }
                    else if ((obj->unkC6 & 0x7F) != (gRowTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].wearers11 + 1) >> 1)
                    {
                        obj->unkC6++;
                        obj->cursor2C->x = (obj->unkC6 & 0x7F) * 62 + 0x18;
                    }
                }
                set_slot_value(0x5F, -1);
            }
        }
        else if ((chosen = (u8)(obj->cursorC4 & 0x80)) != 0)
        {
            struct MenuKeys *input = obj->keys3C;
            u16 keys = input->newKeys2;

            if (keys & B_BUTTON)
            {
                obj->cursorC4 &= 0x7F;
                gUnk_0200000A = (obj->vram7C[obj->unkC1 + 4] >> 11) << 8 | 2;
                obj->cursor2C->x = 0x24;
                obj->cursor2C->y = obj->rowC5 * 11 + 0xC;
                obj->flagB8 = 1;
                obj->stepB9 = 1;
                set_slot_value(0x61, -1);
            }
            else if (keys & A_BUTTON)
            {
                if (obj->unkC6 != 0)
                {
                    obj->cursorC4 &= 0x7F;
                    gUnk_0200000A = (obj->vram7C[obj->unkC1 + 4] >> 11) << 8 | 2;
                    obj->cursor2C->x = 0x24;
                    obj->cursor2C->y = obj->rowC5 * 11 + 0xC;
                    obj->flagB8 = 1;
                    obj->stepB9 = 1;
                    set_slot_value(0x61, -1);
                }
                else
                {
                    u8 flags = parent->flags208;

                    if (!(flags & 0x50) && !(obj->unkC0 & 0x7F)
                        && !((gRowTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].wearers11 >> ((u32)(flags << 29) >> 31)) & 1))
                    {
                        obj->broBC = 0xFF;
                        obj->modeBB = 1;
                        obj->points70[0] = 0x1C;
                        obj->points70[1] = obj->rowC5 * 11 + 8;
                        obj->points70[4] = 0xC0;
                        obj->points70[5] = 0x2C;
                        obj->points70[2] = 0xC0;
                        obj->points70[3] = obj->rowC5 * 11 + 8;
                        init_anim_record(obj->anim28, obj->points70, 3, 0xA00);
                        obj->path68 = 0x1C00;
                        obj->path6C = (obj->rowC5 * 11 + 8) << 8;
                        obj_release_slots(obj->cursor2C);
                    }
                    else
                    {
                        obj->unkC6 = 0x80;
                        obj->cursor2C->x = 0x18;
                        obj->flagB8 = 1;
                        obj->stepB9 = 1;
                    }
                    set_slot_value(0x60, -1);
                }
            }
            else if (input->repeatKeys6 & DPAD_LEFT)
            {
                if (obj->unkC6 == 1)
                {
                    obj->unkC6 = 0;
                    obj->cursor2C->x = 0x18;
                }
                set_slot_value(0x5F, -1);
            }
            else if (input->repeatKeys6 & DPAD_RIGHT)
            {
                if (obj->unkC6 == 0)
                {
                    obj->unkC6 = 1;
                    obj->cursor2C->x = 0x56;
                }
                set_slot_value(0x5F, -1);
            }
        }
        else
        {
            struct MenuKeys *input;
            u16 up;

            if (obj->keys3C->newKeys2 & B_BUTTON)
            {
                obj->unkC0 &= 0x7F;
                obj->cursor2C->x = 0x24;
                obj->cursor2C->y = obj->unkC0 * 24 + 0x2B;
                gUnk_0200000C = (obj->vram7C[2] >> 11) << 8 | 2;
                gUnk_0200000A = (obj->vram7C[obj->unkC1 + 6] >> 11) << 8 | 2;
                obj->flagB8 = 1;
                obj->stepB9 = 1;
                obj->unkBA = 1;
                set_slot_value(0x61, -1);
            }
            input = obj->keys3C;
            if (input->newKeys2 & A_BUTTON)
            {
                if (carried[obj->unkC0 & 0x7F][obj->unk40[obj->cursorC4] & 0x7F] != 9
                    && obj->unk58[obj->cursorC4] <= gParty->coins88)
                {
                    obj->unkC6 = chosen;
                    obj->cursorC4 |= 0x80;
                    obj->cursor2C->x = obj->unkC6 * 62 + 0x18;
                    obj->cursor2C->y = 0x7E;
                    gUnk_0200000A = (obj->vram7C[obj->unkC1 + 6] >> 11) << 8 | 2;
                    obj->flagB8 = 1;
                    obj->stepB9 = 1;
                    set_slot_value(0x60, -1);
                }
                else
                {
                    set_slot_value(0x50, -1);
                }
            }
            else
            {
                up = input->repeatKeys6 & DPAD_UP;
                if (up)
                {
                    if (obj->cursorC4 == 0)
                        obj->cursorC4 = obj->countA8 - 1;
                    else
                        obj->cursorC4--;
                    if (obj->countA8 <= 6 && obj->cursorC4 == obj->countA8 - 1)
                        obj->rowC5 = obj->countA8 - 1;
                    else if (obj->rowC5 != 0)
                        obj->rowC5--;
                    obj->cursor2C->y = obj->rowC5 * 11 + 0xC;
                    set_slot_value(0x5F, -1);
                    if (obj->unkC0 & 0x7F)
                    {
                        obj->kindB6 = 3;
                        obj->indexB4 = gRowTableC[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].indexE;
                    }
                    else
                    {
                        obj->kindB6 = gRowTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].wearers11;
                        obj->indexB4 = gRowTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].indexE;
                    }
                    obj->valueB0 = menu_item_value(obj, 0, obj->indexB4, obj->kindB6, 0);
                    obj->flagB8 = 1;
                    obj->stepB9 = 1;
                }
                else if (input->repeatKeys6 & DPAD_DOWN)
                {
                    if (obj->cursorC4 == obj->countA8 - 1)
                        obj->cursorC4 = 0;
                    else
                        obj->cursorC4++;
                    if (obj->countA8 <= 6 && obj->cursorC4 == 0)
                        obj->rowC5 = 0;
                    else if (obj->rowC5 != 5)
                        obj->rowC5++;
                    obj->cursor2C->y = obj->rowC5 * 11 + 0xC;
                    set_slot_value(0x5F, -1);
                    if (obj->unkC0 & 0x7F)
                {
                    obj->kindB6 = 3;
                    obj->indexB4 = gRowTableC[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].indexE;
                }
                else
                {
                    obj->kindB6 = gRowTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].wearers11;
                    obj->indexB4 = gRowTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].indexE;
                    }
                    obj->valueB0 = menu_item_value(obj, 0, obj->indexB4, obj->kindB6, 0);
                    obj->flagB8 = 1;
                    obj->stepB9 = 1;
                }
            }
        }
    }
    else
    {
        struct MenuKeys *input = obj->keys3C;
        u16 keys = input->newKeys2;

        if (keys & B_BUTTON)
        {
            set_slot_value(0x61, -1);
            return 2;
        }
        if (keys & A_BUTTON)
        {
            obj->countA8 = obj->unkC0 != 0 ? obj->countAC : obj->countAE;
            obj->unk40 = obj->unkC0 != 0 ? obj->unk44 : obj->unk48;
            obj->unk58 = obj->unkC0 != 0 ? obj->unk4C : obj->unk50;
            obj->cursorC4 = 0;
            obj->rowC5 = 0;
            obj->unkC0 |= 0x80;
            obj->cursor2C->x = 0x24;
            obj->cursor2C->y = obj->rowC5 * 11 + 0xC;
            gUnk_0200000C = (obj->vram7C[3] >> 11) << 8 | 2;
            gUnk_0200000A = (obj->vram7C[obj->unkC1 + 4] >> 11) << 8 | 2;
            if (obj->unkC0 & 0x7F)
            {
                obj->kindB6 = 3;
                obj->indexB4 = gRowTableC[obj->unk40[obj->cursorC4 & 0x7F]].indexE;
            }
            else
            {
                obj->kindB6 = gRowTable[obj->unk40[obj->cursorC4 & 0x7F]].wearers11;
                obj->indexB4 = gRowTable[obj->unk40[obj->cursorC4 & 0x7F]].indexE;
            }
            obj->valueB0 = menu_item_value(obj, 0, obj->indexB4, obj->kindB6, 0);
            obj->unkBA = 0;
            obj->flagB8 = 1;
            obj->stepB9 = 1;
            set_slot_value(0x60, -1);
        }
        else if (input->repeatKeys6 & DPAD_UP)
        {
            if (obj->unkC0 == 1)
            {
                obj->unkC0 = 0;
                obj->cursor2C->y = 0x2B;
                obj->flagB8 = 1;
                obj->stepB9 = 1;
            }
            set_slot_value(0x5F, -1);
        }
        else if (input->repeatKeys6 & DPAD_DOWN)
        {
            if (obj->unkC0 == 0)
            {
                obj->unkC0 = 1;
                obj->cursor2C->y = 0x43;
                obj->flagB8 = 1;
                obj->stepB9 = 1;
            }
            set_slot_value(0x5F, -1);
        }
    }
    if (!(obj->cursorC4 & 0x80) && (obj->keys3C->newKeys2 & (R_BUTTON | L_BUTTON)))
    {
        obj->unkC1 ^= 1;
        gUnk_0200000A = (obj->vram7C[obj->unkC1 + 6 - (obj->unkC0 >> 7) * 2] >> 11) << 8 | 2;
        obj->flagB8 = 1;
        obj->stepB9 = 1;
    }
    return 0;
}

/* Creates the menu's two sprites: the cursor (record 0) at x 0x24, on the row of the entry under
 * the cursor (or of unkC0 in a stage's gear and badge lists), and the hand (record 6) at
 * 0xC0, 0x2C. Then runs the object list passes once. */
void menu_sprites_init(struct MenuObj *obj)
{
    obj->cursor2C = create_obj_de4(5, 0x6000, 1, -1, -1, -1, -1);
    obj_load_record(obj->cursor2C, 0, -1, 0, 0);
    sprite_update_cd0(obj->cursor2C);
    if (obj->flagsBD == 0 || !(obj->flagsBE & 1))
    {
        obj->cursor2C->x = 0x24;
        obj->cursor2C->y = obj->cursorC4 * 11 + 0x1C;
    }
    else
    {
        obj->cursor2C->x = 0x24;
        obj->cursor2C->y = obj->unkC0 * 24 + 0x2B;
    }
    obj->cursor2C->lo1F = 0;
    obj->cursor2C->b2_1F = 0;
    obj->cursor2C->b4_1F = 0;
    obj->cursor2C->b6_1F = 0;
    obj->cursor2C->attrE = 0xEFFF;
    obj->cursor2C->pal10 = 0;
    obj->cursor2C->b1_29 = 0;
    obj->cursor2C->b5_29 = 0;

    obj->hand30 = create_obj_de4(5, 0x6000, 1, -1, -1, -1, -1);
    obj_load_record(obj->hand30, 6, -1, 0, 0);
    obj->hand30->x = 0xC0;
    obj->hand30->y = 0x2C;
    obj->hand30->attrE = 0xEFFF;
    obj->hand30->lo1F = 0;
    obj->hand30->b2_1F = 0;
    obj->hand30->b4_1F = 0;
    obj->hand30->b6_1F = 0;
    obj->hand30->pal10 = 0;
    obj->hand30->b1_29 = 0;
    obj->hand30->b5_29 = 0;
    obj->hand30->prio12 = 2;
    update_obj_list();
    obj_list_pass_0a8c();
    gUnk_03000D48(gUnk_0203FFB8.root, gUnk_0203FFB8.root + 0xA14);
}

/* Draws the shop panel's sprites and numbers: the hand with the icon of the entry it carries,
 * the box with the entry's price and value, the list rows (price, icon, which bro wears the gear,
 * the mark of a new entry) with the scroll arrows, the coins, the amount carried of the entry
 * under the cursor, the amount and the total price while choosing an amount, and on the gear
 * screen the stats of the bro who tries the gear on. Returns the next free OAM entry.
 * Not matching yet. The first kindB6 loop matches. In the second one the constants 0 and 1 swap
 * r1 and r2. In the gear list the original keeps the zero for the double marker and the new-entry
 * mark in sl, set once before the loop, and its frame is 4 bytes bigger (next and nextRow at
 * [sp,#92] and [sp,#96]). Writing the role test as `if (role == 3) {...} else { next...;
 * if (role != 0) draw; }` gives the original's test order, but obj then takes sl. The rest are
 * register choices: 0x7F and the kind in sl/r8 in the stats part, and a few reload registers. */
NONMATCH("asm/code_0812C74C/draw_party_panel.s", u32 draw_party_panel(struct MenuObj *obj, u32 oam))
{
    u8 *carried[2];
    u16 tile;
    u16 rowTile;
    u16 tailTile;
    u32 carriedCount;
    s32 i;

    if (obj->modeBB == 1)
    {
        if (obj->flagsBD != 0)
        {
            if (obj->flagsBE & 1)
            {
                if (obj->unkC0 & 0x7F)
                    tile = 0x1DA;
                else
                    tile = 0x1DA + gRowTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].wearers11;
            }
            else
            {
                tile = 0x1C8 + gItemTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].tile1;
            }
        }
        oam = draw_sprite(oam, obj->path68 >> 8, obj->path6C >> 8, 0, 0, 0, tile, 2, 2, 0, 0);
    }

    if (obj->flagsBD == 0 || !(obj->flagsBE & 1) || (obj->unkC0 & 0x80))
    {
        oam = draw_sprite(oam, 0xA5, 0xD, 0, 1, 1, 0x144, 1, 0, 0, 0);
        if (obj->flagsBD == 0)
        {
            oam = draw_decimal_sprites(9, MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(obj->unk54[obj->cursorC4 & 0x7F], 4),
                                       oam, 0xA8, 8, 3, -1, -1);
            oam = draw_decimal_sprites(0x12, obj->valueB0, oam, 0xBF, 5, 3, 6, 6);
            oam = draw_sprite(oam, 0xC8, 0x10, 0, 1, 0, 0xF5, 2, 1, 0, 0);
            oam = draw_sprite(oam, 0xD2, 0xC, 0, 0, 0, 0xF2, 2, 1, 0, 0);
            {
                s32 j;
                for (j = 0; j < 2; j++)
                {
                    if ((obj->kindB6 >> j) & 1)
                        oam = draw_sprite(oam, 0xD9 + j * 3, 8 + j * 8, 0, 1, 0, 0x25C + j * 2, 2, 2, 0, 0);
                }
            }
        }
        else
        {
            if (obj->flagsBE & 1)
            {
                oam = draw_decimal_sprites(9,
                                           (obj->unkC0 & 0x7F)
                                               ? gRowTableC[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].price4
                                               : gRowTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].price4,
                                           oam, 0xA8, 8, 3, -1, -1);
            }
            else
            {
                oam = draw_decimal_sprites(9, gItemTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].priceA,
                                           oam, 0xA8, 8, 3, -1, -1);
            }
            oam = draw_decimal_sprites(0x12, obj->valueB0, oam, 0xBF, 5, 3, 6, 6);
            oam = draw_sprite(oam, 0xC8, 0x10, 0, 1, 0, 0xF3, 2, 1, 0, 0);
            oam = draw_sprite(oam, 0xD2, 0xC, 0, 0, 0, 0xF2, 2, 1, 0, 0);
            {
                s32 j;
                for (j = 0; j < 2; j++)
                {
                    if ((obj->kindB6 >> j) & 1)
                        oam = draw_sprite(oam, 0xD9 + j * 3, 8 + j * 8, 0, 1, 0, 0x25C + j * 2, 2, 2, 0, 0);
                }
            }
        }

        if (obj->flagsBD == 0 || !(obj->flagsBE & 1))
        {
            if (obj->rowC5 <= 1)
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 1, 1, 0x278, 2, 0, 0, 0);
            else if (obj->rowC5 <= 3)
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 2, 2, 0x27C, 2, 0, 0, 0);
            else
            {
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 2, 2, 0x284, 2, 0, 0, 0);
                oam = draw_sprite(oam, 0xA0, 0x38, 0, 0, 1, 0x28C, 2, 0, 0, 0);
            }
        }
        else
        {
            if (obj->rowC5 == 0)
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 1, 1, 0x156, 2, 0, 0, 0);
            else if (obj->rowC5 <= 2)
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 1, 1, 0x278, 2, 0, 0, 0);
            else if (obj->rowC5 <= 4)
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 2, 2, 0x27C, 2, 0, 0, 0);
            else
            {
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 2, 2, 0x284, 2, 0, 0, 0);
                oam = draw_sprite(oam, 0xA0, 0x38, 0, 0, 1, 0x28C, 2, 0, 0, 0);
            }
        }
    }

    if (obj->flagsBD != 0)
    {
        if (obj->flagsBE & 1)
        {
            u8 hi = obj->unkC0 & 0x80;

            if (hi)
            {
                oam = draw_sprite(oam, 8, 0x43, 0, 2, 2, (obj->unkC0 & 0x7F) * 8 + 0x260, 2, 2, 0, 0);
            }
            else
            {
                oam = draw_sprite(oam, 0x18, 0x20, 0, 2, 2, 0x260, 2, 2, hi, hi);
                oam = draw_sprite(oam, 0x18, 0x3A, 0, 2, 2, 0x268, 2, 2, hi, hi);
            }
        }
        else
        {
            oam = draw_sprite(oam, 0, 0, 0, 0, 2, 0x220, 1, 2, 0, 0);
        }
        if (obj->flagsBD != 0 && (obj->flagsBE & 1) && !(obj->unkC0 & 0x80))
            goto rows;
    }
    if (obj->countA8 > 6)
    {
        for (i = 0; i < 2; i++)
            oam = draw_sprite(oam, 0x50, i * 0x48 + ((obj->unkC0 & 0x80) ? 0 : 0x10), 0, 0, 0, 0x67, 0, 2, 0, i);
    }

rows:
    if (obj->flagsBD == 0)
    {
        s32 idx;
        s32 row;
        u8 role;

        idx = (obj->cursorC4 & 0x7F) - obj->rowC5;
        if (idx < 0)
            idx = obj->countA8 + (obj->cursorC4 & 0x7F) - obj->rowC5;
        for (row = 0; obj->countA8 <= 5 ? row < obj->countA8 : row <= 5;)
        {
            u8 item = obj->unk40[idx];
            s32 y;

            role = 0;
            if (idx < obj->countAA)
            {
                rowTile = 0x1CC + gItemTable[item].tile2;
            }
            else if (obj->countAA <= idx && idx < obj->countAA + obj->countAE && obj->countAE != 0)
            {
                if (item == gParty->bros[0].gear32 && item == gParty->bros[1].gear32)
                    role = 3;
                else if (item == gParty->bros[0].gear32)
                    role = 1;
                else if (item == gParty->bros[1].gear32)
                    role = 2;
                rowTile = 0x1DA + gRowTable[item].wearers11;
            }
            else if (obj->countAA + obj->countAE <= idx && idx < obj->countA8 && obj->countAC != 0)
            {
                if (item == gParty->bros[0].gearC31)
                {
                    if (item == gParty->bros[1].gearC31)
                        role = 3;
                    else
                        role = 1;
                }
                else if (item == gParty->bros[1].gearC31)
                    role = 2;
                rowTile = 0x1DA;
            }
            oam = draw_decimal_sprites(0x11, obj->unk58[idx], oam, 0x88, row * 11 + 0x14, 3, -1, -1);
            y = (s16)(row * 11 + 0x18);
            oam = draw_sprite(oam, 0x1C, y, 0, 0, 0, rowTile, 2, 2, 0, 0);
            if (role == 3)
            {
                idx++;
                row++;
                oam = draw_sprite(oam, 0xE, y, 0, 0, 0, 0xF0, 2, 2, 0, 0);
                oam = draw_sprite(oam, 0x14, y, 0, 0, 0, 0xF1, 2, 2, 0, 0);
            }
            else
            {
                idx++;
                row++;
                if (role != 0)
                    oam = draw_sprite(oam, 0x14, y, 0, 0, 0, role + 0xEF, 2, 2, 0, 0);
            }
            if (idx >= obj->countA8)
                idx = 0;
        }
    }
    else if (obj->flagsBE & 1)
    {
        if (obj->unkC0 & 0x80)
        {
            s32 idx;
            s32 listRow;
            u8 role;

            idx = (obj->cursorC4 & 0x7F) - obj->rowC5;
            if (idx < 0)
                idx = obj->countA8 + (obj->cursorC4 & 0x7F) - obj->rowC5;
            for (listRow = 0; obj->countA8 <= 5 ? listRow < obj->countA8 : listRow <= 5;)
            {
                u8 item = obj->unk40[idx] & 0x7F;
                u16 price;
                u16 icon;
                s32 y;
                s32 next;
                s32 nextRow;

                role = 0;
                if (obj->unkC0 & 0x7F)
                {
                    if (item == gParty->bros[0].gearC31 && item == gParty->bros[1].gearC31)
                        role = 3;
                    else if (item == gParty->bros[0].gearC31)
                        role = 1;
                    else if (item == gParty->bros[1].gearC31)
                        role = 2;
                    price = obj->unk58[idx];
                    icon = 0x1DA;
                }
                else
                {
                    if (item == gParty->bros[0].gear32)
                    {
                        if (item == gParty->bros[1].gear32)
                            role = 3;
                        else
                            role = 1;
                    }
                    else if (item == gParty->bros[1].gear32)
                        role = 2;
                    price = obj->unk58[idx];
                    icon = 0x1DA + gRowTable[item].wearers11;
                }
                oam = draw_decimal_sprites(0x11, price, oam, 0x88, listRow * 11 + 4, 3, -1, -1);
                y = (s16)(listRow * 11 + 8);
                oam = draw_sprite(oam, 0x1C, y, 0, 0, 0, icon, 2, 2, 0, 0);
                /* Both bros wear it: two markers; one bro: one marker. The next entry and row
                 * are worked out in every case, the new-entry mark below still uses the current ones. */
                switch (role)
                {
                case 3:
                    next = idx + 1;
                    nextRow = listRow + 1;
                    oam = draw_sprite(oam, 0xE, y, 0, 0, 0, 0xF0, 2, 2, 0, 0);
                    oam = draw_sprite(oam, 0x14, y, 0, 0, 0, 0xF1, 2, 2, 0, 0);
                    break;
                case 0:
                    next = idx + 1;
                    nextRow = listRow + 1;
                    break;
                default:
                    next = idx + 1;
                    nextRow = listRow + 1;
                    oam = draw_sprite(oam, 0x14, y, 0, 0, 0, role + 0xEF, 2, 2, 0, 0);
                    break;
                }
                if (obj->unk40[idx] & 0x80)
                    oam = draw_sprite(oam, 0xC, (s16)(listRow * 11 + 8), 0, 1, 0, 0xF7, 2, 2, 0, 0);
                idx = next;
                if (idx >= obj->countA8)
                    idx = 0;
                listRow = nextRow;
            }
        }
    }
    else
    {
        s32 idx;
        s32 row;

        idx = (obj->cursorC4 & 0x7F) - obj->rowC5;
        if (idx < 0)
            idx = obj->countA8 + (obj->cursorC4 & 0x7F) - obj->rowC5;
        for (row = 0; obj->countA8 <= 5 ? row < obj->countA8 : row <= 5; row++)
        {
            u8 item = obj->unk40[idx] & 0x7F;
            s32 y;

            oam = draw_decimal_sprites(0x11, obj->unk58[idx], oam, 0x88, row * 11 + 0x14, 3, -1, -1);
            y = (s16)(row * 11 + 0x18);
            oam = draw_sprite(oam, 0x1C, y, 0, 0, 0, 0x1C8 + gItemTable[item].tile1, 2, 2, 0, 0);
            if (obj->unk40[idx] & 0x80)
                oam = draw_sprite(oam, 0xC, y, 0, 1, 0, 0xF7, 2, 2, 0, 0);
            idx++;
            if (idx >= obj->countA8)
                idx = 0;
        }
    }

    oam = draw_decimal_sprites(0x10, gParty->coins88, oam, 0xC0, 0x48, 4, -1, 7);
    if (obj->flagsBD != 0)
    {
        if (obj->flagsBE & 1)
        {
            u8 *count;

            if (!(obj->unkC0 & 0x80))
                goto cursor;
            carried[0] = gParty->gearF2;
            carried[1] = gParty->gearCBA;
            if (obj->unkC0 & 0x7F)
                oam = draw_sprite(oam, 0xC0, 0x2C, 0, 0, 0, 0x1DA, 2, 2, 0, 0);
            else
                oam = draw_sprite(oam, 0xC0, 0x2C, 0, 0, 0,
                                  0x1DA + gRowTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].wearers11, 2, 2, 0, 0);
            count = &carried[obj->unkC0 & 0x7F][obj->unk40[obj->cursorC4 & 0x7F] & 0x7F];
            if (*count == 0xFF)
                oam = draw_decimal_sprites(9, 0, oam, 0xC0, 0x30, 2, -1, -1);
            else
                oam = draw_decimal_sprites(9, *count, oam, 0xC0, 0x30, 2, -1, -1);
        }
        else
        {
            u8 *count;

            oam = draw_sprite(oam, 0xC0, 0x2C, 0, 0, 0,
                              0x1C8 + gItemTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].tile1, 2, 2, 0, 0);
            count = &gParty->items8A[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F];
            if (*count == 0xFF)
                oam = draw_decimal_sprites(9, 0, oam, 0xC0, 0x30, 2, -1, -1);
            else
                oam = draw_decimal_sprites(9, *count, oam, 0xC0, 0x30, 2, -1, -1);
        }
    }
    else
    {
        u8 item = obj->unk40[obj->cursorC4 & 0x7F] & 0x7F;

        if ((obj->cursorC4 & 0x7F) < obj->countAA)
        {
            tailTile = 0x1CC + gItemTable[item].tile2;
            carriedCount = gParty->items8A[item];
        }
        else if (obj->countAA <= (obj->cursorC4 & 0x7F) && (obj->cursorC4 & 0x7F) < obj->countAA + obj->countAE
                 && obj->countAE != 0)
        {
            tailTile = 0x1DA + gRowTable[item].wearers11;
            carriedCount = gParty->gearF2[item];
        }
        else if (obj->countAA + obj->countAE <= (obj->cursorC4 & 0x7F) && (obj->cursorC4 & 0x7F) < obj->countA8
                 && obj->countAC != 0)
        {
            tailTile = 0x1DA;
            carriedCount = gParty->gearCBA[item];
        }
        oam = draw_sprite(oam, 0xC0, 0x2C, 0, 0, 0, tailTile, 2, 2, 0, 0);
        oam = draw_decimal_sprites(9, carriedCount, oam, 0xC0, 0x30, 2, -1, -1);
    }

cursor:
    if (obj->cursorC4 & 0x80)
    {
        if (!(obj->flagsBE & 1) || obj->flagsBD == 0)
        {
            oam = draw_decimal_sprites(9, obj->amountC2, oam, 0x9C, 0x68, 3, -1, -1);
            oam = draw_sprite(oam, 0xB3, 0x6D, 0, 0, 0, 0x4C, 1, 0, 0, 0);
            if (obj->maxC3 > 1)
            {
                for (i = 0; i < 2; i++)
                    oam = draw_sprite(oam, 0xA4, 0x64 + i * 0x13, 0, 0, 0, 0x67, 0, 2, 0, i);
            }
            if (obj->flagsBD == 0)
                oam = draw_decimal_sprites(8, obj->priceB2 * obj->amountC2, oam, 0xBB, 0x68, 4, -1, -1);
            else
                oam = draw_decimal_sprites(8, obj->priceB2 * obj->amountC2, oam, 0xBB, 0x68, 4, -1, -1);
        }
        else
            goto stats;
    }
    if (obj->flagsBD == 0)
        return oam;
stats:
    if (obj->flagsBE & 1)
    {
        u8 hi = obj->cursorC4 & 0x80;

        if (hi == 0)
        {
            if (obj->unkC0 & 0x80)
            {
                u8 worn[2] = { gParty->bros[obj->unkC1].gear32, gParty->bros[obj->unkC1].gearC31 };
                u8 kind;

                kind = obj->unkC0 & 0x7F;
                if (kind == 0)
                {
                    oam = draw_sprite(oam, 8, 0x64, 0, 1, 2, 0xC0, 2, 2, 0, 0);
                    oam = draw_sprite(oam, 0x70, 0x64, 0, 1, 2, 0xD8, 2, 2, 0, 0);
                    oam = draw_decimal_sprites(9, gParty->bros[obj->unkC1].unk12, oam, 0x28, 0x64, 3, -1, -1);
                    oam = draw_decimal_sprites(9, gParty->bros[obj->unkC1].unk24, oam, 0x90, 0x64, 3, -1, -1);
                    oam = draw_party_stats(oam, obj->unkC1, worn[obj->unkC0 & 0x7F],
                                           obj->unk40[obj->cursorC4 & 0x7F] & 0x7F, 1);
                }
                else if (kind == 1)
                {
                    oam = draw_sprite(oam, 8, 0x64, 0, 1, 2, 0xC8, 2, 2, 0, 0);
                    oam = draw_sprite(oam, 0x70, 0x64, 0, 1, 2, 0xD0, 2, 2, 0, 0);
                    oam = draw_decimal_sprites(9, gParty->bros[obj->unkC1].unk18, oam, 0x28, 0x64, 3, -1, -1);
                    oam = draw_decimal_sprites(9, gParty->bros[obj->unkC1].unk1C, oam, 0x90, 0x64, 3, -1, -1);
                    oam = draw_party_stats_2(oam, obj->unkC1, worn[obj->unkC0 & 0x7F],
                                             obj->unk40[obj->cursorC4 & 0x7F] & 0x7F, 1);
                }
            }
            oam = draw_sprite(oam, 0x1C, 0x46, 0, 0, 1, 0x14E, 1, 0, 0, 0);
            oam = draw_sprite(oam, 0x6C, 0x46, 0, 0, 1, 0x152, 1, 0, 0, 0);
        }
    }
    return oam;
}
END_NONMATCH
