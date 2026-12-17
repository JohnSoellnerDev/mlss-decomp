#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/party_member.h"
#include "struct/sprite_bits1_f.h"
#include "struct/sprite_flags.h"
#include "struct/figure.h"
#include "struct/display_entry.h"
#include "struct/text_row12.h"
#include "struct/sprite.h"
#include "struct/work.h"
#include "actor/actor_motion.h"
#include "battle/battle_display.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "gfx/tile_slots.h"
#include "menu/result_screen.h"
#include "system/agb_main.h"
#include "struct/sys.h"
#include "struct/world.h"

extern struct World *gWorld;

extern struct Sys gSys;

/* gWorkBuf during the level-up screens: a hero's six stats before the level-up, after it, and the
 * gains (the 16-bit bit-fields store the value before working out the address, as the game does). */
struct LevelUpBuf
{
    u8 filler0[0x8E10];
    u16 hp : 16;
    u16 bp : 16;
    u16 pow : 16;
    u16 def : 16;
    u16 speed : 16;
    u16 stache : 16;
    u16 stats[6];
    u16 hpGain : 16;
    u16 bpGain : 16;
    u16 powGain : 16;
    u16 defGain : 16;
    u16 speedGain : 16;
    u16 stacheGain : 16;
};

struct FigureFlags81
{
    u8 filler0[0x81];
    u8 bit0 : 1;
    u8 rest : 7;
};

struct DisplaySub
{
    u8 filler0[0x4];
    u32 unk4;
    u32 unk8;
    u32 unkC;
    u16 unk10;
    u16 unk12;
    u16 unk14;
    u16 unk16;
    u16 unk18;
    u16 unk1A;
};

struct Owner
{
    u32 unk0;
    void (*state)(struct Owner *);
    struct Sprite *sprite;
    struct Figure *fig;
    s16 timer;
    s16 posX;
    s16 posY;
    s16 index;
    s16 scrollStep;
    u8 filler1A[0x38 - 0x1A];
    s32 baseX;
    s32 baseY;
    u8 filler40[0x6C - 0x40];
    struct ModeBlock *block;
};

struct ListNode
{
    u8 filler0[0x4];
    u32 unk4;
};

struct WorldView
{
    struct Scene *scene;
    u8 unk4;
    u8 unk5;
    u8 filler6;
    u8 digitCtr;
    u8 spriteMode;
    u8 unk9;
    u8 fillerA;
    u8 flags0B;
    u8 flags0C;
    u8 fillerD[0x16 - 0xD];
    u16 unk16;
    u16 unk18;
    u8 filler1A[0x40 - 0x1A];
    u32 unk40;
    u32 unk44;
    u8 list48[16];
    struct Obj *list58[8];
    struct WorldObj *chain;
    u8 *curObj;
    struct Obj *fig80[2];
    u8 filler88[0x1B8 - 0x88];
    u8 *table1B8;
    u8 filler1BC[0x1F0 - 0x1BC];
    u8 *tileBank;
    u8 filler1F4[0x244 - 0x1F4];
    u32 unk244;
    struct Menu *menu248;
    void *focus24C; /* the camera: offset_three_words makes positions screen-relative to it */
    void *mapSrc250;
    u8 filler254[0x278 - 0x254];
    struct Owner *obj278; /* the stat row cursor */
    u32 unk27C;
    u32 unk280;
    u8 filler284[0x290 - 0x284];
    u32 unk290;
    u8 filler294[0x2B0 - 0x294];
    u32 word2B0;
    u8 filler2B4[0x2BD - 0x2B4];
    u8 mode2BD;
    u8 unk2BE_0 : 3;
    u8 statusCount : 3; /* status icons in gWorkBuf + 0x8E4E */
    u8 unk2BE_6 : 2;
    u8 flags2BF; /* bit 5 (0x20): menu flag, cleared when a menu state ends */
    u8 figMode2C0;
    u8 flags2C1;
    u8 filler2C2[0x2C4 - 0x2C2];
    u8 slot2C4[2][3];
    u8 slot2CA[2][3];
    u8 slot2D0[2][3];
    s16 timer2D6;
    struct Effect *oldEffect;
    u8 filler2DC[0x2F9 - 0x2DC];
    u8 unk2F9;
    u8 filler2FA[0x310 - 0x2FA];
    void *task310;
    u8 filler314[0x31C - 0x314];
    u8 entry31C[34];
    u8 entry33E;
    u8 hero33F;
    u8 heroSel340;
    u8 filler341;
    u8 pose342; /* stat row picked for the level-up bonus (0-5) */
    u8 filler343[0x345 - 0x343];
    u8 entry345;
    u8 menuMode346;
    u8 counter347;
    u8 heroSel;
    u8 unk349;
    u8 filler34A[0x34E - 0x34A];
    u8 order34E[2];
    u8 filler350[0x364 - 0x350];
    void *savedList;
    struct Widget *menuObj;
    struct Widget *obj36C;
    struct Widget *digitObj;
    void *listOut374;
    void *spriteChain;
    struct Scroll *scrollObj37C; /* the up/down scroll arrows beside the stat rows */
    struct DisplayEntry *entry380[6];
    u32 unk398[3];
    u8 state3A4;
    u8 unk3A5;
    u8 unk3A6;
    u8 filler3A7;
};

/* gSys offsets: two 1 KiB OAM buffers, the bit picking the one being filled, and the write
 * cursor of the OAM queue (a u8 * to the next free entry). */
#define SYS_OAM_BUFFER 0x80
#define SYS_OAM_BANK 0x888
#define SYS_OAM_CURSOR 0x880
/* gSys[SYS_LANGUAGE]: the game's language, 0-4 */
#define SYS_LANGUAGE 0x8C0
extern u8 *gParty;
extern const u8 gLevelExpTable[];
extern u16 gGlyphIndexTable[];
extern u32 gMapTable[];

/* Table records that start with (or hold) a per-language list of text pointers. */
struct TextRow20
{
    u32 **names;
    u8 filler4[0x14 - 0x4];
};

struct ItemText
{
    u8 filler0[0xC];
    u32 **names;
};

extern u8 gSysLang;
extern u8 *gWorkBuf;
extern const struct TextRow20 gRowTable[];
extern const struct TextRow20 gRowTableC[];
extern const struct TextRow12 gStringTable12[];
extern const struct ItemText gItemTable[];
extern u32 *gStatusDefaultTextTable[];
u8 vcount_store(u32 *out);
/* Draws the status rows (each 0xB lines apart, starting at owner->timer) with their icon, value
   and name, until the rows are done or the frame's scanline passes 0x8C. It then copies the rows'
   tiles to VRAM and either saves the next row in owner->timer or moves on to the display entries. */
void state_draw_rows(struct Owner *owner)
{
    u8 *tiles;
    s32 row;
    s32 firstTile;
    s32 rowCount;
    s32 icon;
    u32 text;
    u32 vcount;

    tiles = gWorld->tileBank;
    row = (s16)(u16)owner->timer;
    firstTile = (row * 0xB + 1) / 8;
    rowCount = 1;
    if (gWorld->status.bits.count != 0)
        rowCount = gWorld->status.bits.count;
    if (row == 0)
    {
        MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, tiles, 0x10E0);
        gWorld->digitObj = (struct ListNode *)task_create_list_48(oam_add_status_icons, 0);
    }
    for (;;)
    {
        icon = 0;
        if (gWorld->status.bits.count != 0)
        {
            icon = ((struct Work *)gWorkBuf)->statusIcons[row];
            vram_slots_draw_number(tiles, 0xF, 0x68, (u16)(row * 0xB + 1), ((struct Work *)gWorkBuf)->statusValue[row], 1, 0, 0);
        }
        switch (icon >> 7)
        {
        case 1:
            text = *gRowTableC[0x7F & icon].names[gSysLang];
            break;
        case 2:
            text = *gRowTable[0x7F & icon].names[gSysLang];
            break;
        case 3:
            text = *((u32 **)gStringTable12[0x7F & icon].names)[gSysLang];
            break;
        case 4:
            text = *gItemTable[0x7F & icon].names[gSysLang];
            break;
        default:
            text = *gStatusDefaultTextTable[gSysLang];
            break;
        }
        draw_text(tiles, 0xF, 8, (u16)(row * 0xB + 1), (u8 *)text, 1);
        row++;
        if (rowCount <= row || (vcount_store(&vcount) & 0xFF) > 0x8C)
        {
            copy_slot_tiles(gWorld->slot4, 2, tiles + firstTile * 0xF * 0x20, firstTile * 0xF, ((row * 0xB + 8) / 8 - firstTile) * 0xF);
            if (row < rowCount)
                owner->timer = row;
            else
                owner->state = state_create_display_entries;
            return;
        }
    }
}

typedef struct { u16 value; } HalfArg;

/* DisplaySub.unk1A: a 12-bit value under 4 other bits. */
struct Low12
{
    u16 value : 12;
    u16 hi : 4;
};

/* Adds a display entry to gWorld->list48 that shows two numbers (value and stat)
 * in BCD, with its own draw task. Pass width 0xFFFFFB2E to size the entry from the
 * digits of value, otherwise width is used as given. */
struct DisplayEntry *create_display_entry(void *data, u32 value, u32 stat, u32 mode, HalfArg s0, HalfArg s1, HalfArg s2, HalfArg s3, u32 s4, u32 s5, u32 s6, u32 s7, s32 width)
{
    struct DisplayEntry *entry;
    struct DisplaySub *sub;
    u32 valueBcd;
    u32 statBcd;

    entry = (struct DisplayEntry *)list_add_task((struct TaskNode **)((struct WorldView *)gWorld)->list48, state_display_entry_draw);
    sub = (struct DisplaySub *)sprite_node_alloc_default();
    valueBcd = to_bcd(value);
    statBcd = to_bcd(stat);
    entry->data = data;
    entry->sub = sub;
    entry->mode18 = mode;
    sub->unk16 = value;
    sub->unk4 = valueBcd;
    sub->unk8 = stat;
    sub->unkC = statBcd;
    sub->unk10 = s0.value;
    entry->unk10 = s1.value;
    sub->unk12 = s2.value;
    sub->unk14 = s3.value;
    ((struct Low12 *)&sub->unk1A)->value = s4 & 0x1FF;
    sub->unk18 = s5 & 0xFF;
    entry->unk12 = s6 & 0x1FF;
    entry->unk14 = s7 & 0xFF;
    if (width == 0xFFFFFB2E)
    {
        width = s4 - 8;
        do
        {
            valueBcd = (s32)valueBcd >> 4;
            width -= 8;
        } while (valueBcd != 0);
    }
    entry->unk16 = width & 0x1FF;
    gWorld->timer2D4 = 0;
    return entry;
}

/* Draws one state display entry. While the data is inside the sub-display's range, the counter is split between the left and right digit groups in proportion to the data's position (BCD), both groups are drawn, and a sprite command is queued for the label; once the data is past the range, the sub-display is released and the entry moves on to draw_entry_flags. */
void state_display_entry_draw(struct DisplayEntry *entry)
{
    struct DisplaySub *sub;
    void *data;
    s32 srcVal;
    s32 limit;
    s32 subX;
    s32 subH;
    s32 dataY;
    s32 drawW;
    s32 pos;
    s32 w;
    s32 bit;
    u32 leftDigits;
    u32 leftBase;
    u32 splitTop;
    u32 splitBottom;
    u32 tileA;
    u32 palette;
    u32 x2;
    u32 y2;
    u32 tile2;
    u8 *queue;
    struct Sys *sysb;
    s32 val;

    data = entry->data;
    sub = entry->sub;
    srcVal = (s16)sub->unk16;
    leftDigits = sub->unk4;
    leftBase = sub->unk8;
    drawW = sub->unkC;
    splitTop = sub->unk10 & 0xFFF;
    splitBottom = entry->unk10 & 0xFFF;
    if ((s16)entry->mode18 > 0)
    {
        limit = (s16)entry->mode18;
    }
    else if ((s16)entry->mode18 == -2)
    {
        limit = 0x9999;
    }
    else
    {
        limit = 0x999999;
    }
    subX = (s16)sub->unk12;
    subH = (s16)sub->unk14;
    tileA = ((u32)sub->unk1A << 20) >> 20;
    palette = (s16)sub->unk18;
    x2 = (s16)entry->unk12;
    y2 = (s16)entry->unk14;
    tile2 = (s16)entry->unk16;
    dataY = *(s16 *)((u8 *)data + 0x10);
    if (dataY < subX + subH)
    {
        if (subX < dataY)
        {
            pos = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((dataY - subX) * srcVal, subH);
            leftDigits = to_bcd(srcVal - pos);
            w = to_bcd(leftBase + pos);
            drawW = w;
            if (drawW > limit)
            {
                drawW = limit;
            }
            if (gWorld->timer2D4 != pos)
            {
                gWorld->timer2D4 = pos;
            }
        }
        if (dataY < (s32)splitTop)
        {
            bit = ((s32)(sub->unk10 << 16) >> 28) & 1;
            draw_digits_c0_p12(leftDigits, tileA, palette, bit);
        }
        else
        {
            bit = ((s32)(sub->unk10 << 16) >> 28) & 1;
            draw_digits_c0_p11(leftDigits, tileA, palette, bit);
        }
        if (dataY < (s32)splitBottom)
        {
            bit = ((s32)(entry->unk10 << 16) >> 28) & 1;
            draw_digits_49_p12(drawW, x2, y2, bit);
        }
        else
        {
            bit = ((s32)(entry->unk10 << 16) >> 28) & 1;
            draw_digits_49_p11(drawW, x2, y2, bit);
        }
        if (dataY < (s32)splitTop)
        {
            register u16 k asm("r1");

            val = (palette + 6) & 0xFF;
            sysb = &gSys;
            queue = *(u8 **)&sysb->oamCur;
            *(u16 *)queue = val;
            *(u16 *)(queue + 2) = (u16)tile2;
            k = 0xC0D4;
            *(u16 *)(queue + 4) = k;
            *(u8 **)&sysb->oamCur = queue + 8;
        }
        else
        {
            register u16 k asm("r1");

            val = (palette + 6) & 0xFF;
            sysb = &gSys;
            queue = *(u8 **)&sysb->oamCur;
            *(u16 *)queue = val;
            *(u16 *)(queue + 2) = (u16)tile2;
            k = 0xB0D4;
            *(u16 *)(queue + 4) = k;
            *(u8 **)&sysb->oamCur = queue + 8;
        }
    }
    else
    {
        sprite_node_release((struct SpriteNode *)sub);
        w = to_bcd(leftBase + srcVal);
        drawW = w;
        if (drawW > limit)
        {
            drawW = limit;
        }
        entry->sub = (struct DisplaySub *)drawW;
        entry->state = (void (*)(struct DisplayEntry *))draw_entry_flags;
        entry->state(entry);
    }
}

/* The word at 4 in a hero's gParty record: experience in its low 24 bits (struct PartyMember). */
struct PartyExp
{
    u32 exp : 24;
    u32 hi : 8;
};

/* The experience of the hero `fig` shows: party member 0 for anim -1, else member 1. */
static inline u32 fig_hero_exp(struct Figure *fig)
{
    if (fig->anim == -1)
        return ((struct PartyExp *)(gParty + 0x04))->exp;
    else
        return ((struct PartyExp *)(gParty + 0x40))->exp;
}

/* Result screen: makes the display entries for the EXP each hero won and the coins, in the screen's layout. With both
 * heroes in the party each gets its own EXP line; with one, only that hero's line. Then the screen waits for confirm. */
void state_create_display_entries(struct Owner *owner)
{
    s32 n;

    n = 0;
    if (gWorld->fig[1] != 0 && (gWorld->fig[0]->ctrl & 6) == 2 && (gWorld->fig[1]->ctrl & 6) == 2)
    {
        gWorld->entry380[n] = (struct ListNode *)create_display_entry(owner, gWorld->expGain, fig_hero_exp(gWorld->fig[0]), -1,
            (HalfArg){ 0 }, (HalfArg){ 0x5A }, (HalfArg){ 0x5A }, (HalfArg){ 0x14 }, 0x6C, 0x2A, 0x6C, 0x40, -1234);
        n++;
        gWorld->entry380[n] = (struct ListNode *)create_display_entry(owner, gWorld->expGain, fig_hero_exp(gWorld->fig[1]), -1,
            (HalfArg){ 0 }, (HalfArg){ 0x5A }, (HalfArg){ 0x5A }, (HalfArg){ 0x14 }, 0x6C, 0x5A, 0x6C, 0x70, -1234);
        n++;
        gWorld->entry380[n] = (struct ListNode *)create_display_entry(owner, gWorld->unk18, *(u16 *)(gParty + 0x88), -2,
            (HalfArg){ 0 }, (HalfArg){ 0x5A }, (HalfArg){ 0x5A }, (HalfArg){ 0x14 }, 0xA4, 0x6E, 0xCC, 0x70, -1234);
    }
    else
    {
        if (gWorld->fig[1] == 0)
        {
            gWorld->entry380[n] = (struct ListNode *)create_display_entry(owner, gWorld->expGain, fig_hero_exp(gWorld->fig[0]), -1,
                (HalfArg){ 0 }, (HalfArg){ 0x28 }, (HalfArg){ 0x28 }, (HalfArg){ 0x14 }, 0x6C, 0x2A, 0x6C, 0x40, -1234);
            n++;
        }
        else if ((gWorld->fig[0]->ctrl & 6) == 2)
        {
            gWorld->entry380[n] = (struct ListNode *)create_display_entry(owner, gWorld->expGain, fig_hero_exp(gWorld->fig[0]), -1,
                (HalfArg){ 0 }, (HalfArg){ 0x5A }, (HalfArg){ 0x5A }, (HalfArg){ 0x14 }, 0x6C, 0x2A, 0x6C, 0x40, -1234);
            n++;
        }
        else
        {
            gWorld->entry380[n] = (struct ListNode *)create_display_entry(owner, gWorld->expGain, fig_hero_exp(gWorld->fig[1]), -1,
                (HalfArg){ 0 }, (HalfArg){ 0x5A }, (HalfArg){ 0x5A }, (HalfArg){ 0x14 }, 0x6C, 0x5A, 0x6C, 0x70, -1234);
            n++;
        }
        gWorld->entry380[n] = (struct ListNode *)create_display_entry(owner, gWorld->unk18, *(u16 *)(gParty + 0x88), -2,
            (HalfArg){ 0 }, (HalfArg){ 0x3C }, (HalfArg){ 0x3C }, (HalfArg){ 0x14 }, 0xA4, 0x6E, 0xCC, 0x70, -1234);
    }
    owner->timer = 0;
    owner->state = state_result_wait_confirm;
}

static inline void fig_world_action(struct Figure *fig, u32 mode)
{
    if (fig != 0 && (fig->ctrl & 6) == 2)
    {
        if (fig->anim == -1)
            sprite_set_action((struct SpriteObj *)fig->sprite, mode, 0x2003, 0);
        else
            sprite_set_action((struct SpriteObj *)fig->sprite, mode, 0x2050, 0);
        fig->link->flags.bits.bit4 = 0;
        fig->link->flags.bits.mode = 0;
    }
    fig->link->flags.bits.mode = 1;
}

/* For a figure in play (ctrl bits 1-2 == 2), plays art 0x2003 (party member 0, anim -1) or 0x2050
   (member 1) as the action that World.spriteMode picks: its bits 0-1, else bits 2-3, else 1.
   The figure's sprite is then shown in mode 1 (bit 4 cleared). */
void obj_apply_world_mode(struct Figure *fig)
{
    u32 modeBits;
    u32 action;
    u32 lowNibble;
    u32 fieldMask;
    s32 artMember0;
    s32 artMember1;

    artMember0 = 0x2003;
    artMember1 = 0x2050;
    if (fig == 0)
        return;
    if ((fig->ctrl & 6) != 2)
        return;
    modeBits = ((u32)((struct WorldView *)gWorld)->spriteMode) << 28;
    lowNibble = modeBits >> 28;
    action = 3;
    action &= lowNibble;
    fieldMask = 3;
    if (action == 0)
    {
        action = (modeBits >> 30) & fieldMask;
        if (action == 0)
            action = 1;
    }
    if (fig != 0 && (fig->ctrl & 6) == 2)
    {
        if (fig->anim == -1)
            sprite_set_action((struct SpriteObj *)fig->sprite, action, artMember0, 0);
        else
            sprite_set_action((struct SpriteObj *)fig->sprite, action, artMember1, 0);
        fig->link->flags.bits.bit4 = 0;
        fig->link->flags.bits.mode = 0;
    }
    fig->link->flags.bits.mode = 1;
}

static inline u32 lang_text(u32 base)
{
    u8 lang;
    u32 row;

    lang = gSys.lang;
    if (lang == 2)
    {
        row = 0x42;
    }
    else if (lang == 3)
    {
        row = 0x44;
    }
    else
    {
        row = 0x40;
        if (lang == 4)
        {
            row = 0x46;
        }
    }
    return gMapTable[*(u16 *)((u8 *)gGlyphIndexTable + row)] + (u32)gMapTable + base;
}

/* gLevelExpTable: per party member 99 records of 12 bytes; experience is 24 bits at byte 6. */
struct LevelExp
{
    u8 filler0[6];
    u32 exp : 24;
    u8 filler9[3];
} __attribute__((packed, aligned(2)));

static inline void party_add_score(struct Figure *fig)
{
    struct PartyMember *m;

    m = &((struct PartyMember *)gParty)[~fig->anim];
    m->exp += gWorld->expGain;
    if (m->exp > 999999U)
    {
        m->exp = 999999;
    }
}

/* Result screen, one frame per call. owner->timer counts up from 0 while the screen is drawn: the
 * figure tiles and the result text are copied into the window slot at fixed timer values (0x28 or 0x5A
 * with a second figure, 0x3C otherwise). Pressing A ends the count-up early and draws the rest. Once the
 * timer passes 0x6D and A is pressed, the song stops, the party's coins get the bonus (capped at 9999),
 * each winning figure's score is added, and the owner moves on to state_assign_figure. */
void state_result_wait_confirm(struct Owner *owner)
{
    void *banner_tiles;
    u16 *party_coins;
    struct Figure *fig;
    s32 i;

    if (gWorld->fig[1] != 0)
    {
        if ((gWorld->fig[0]->ctrl & 6) == 2 && (s16)(u16)owner->timer == 0x5A)
        {
            set_slot_value(0x79, -1);
            obj_apply_world_mode(gWorld->fig[0]);
            copy_map_rect_add(gWorld->slot4, 1, 7, 5, 7, 6,
                (u16 *)(*(u32 *)(((u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2) + (u32)gMapTable) + (u32)gMapTable), 0x8000);
        }
        if ((gWorld->fig[1]->ctrl & 6) == 2 && (s16)(u16)owner->timer == 0x5A)
        {
            obj_apply_world_mode(gWorld->fig[1]);
            copy_map_rect_add(gWorld->slot4, 1, 7, 0xB, 7, 6,
                (u16 *)((u8 *)(*(u32 *)(((u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2) + (u32)gMapTable) + (u32)gMapTable) + 0x180), 0x8000);
        }
        if ((s16)(u16)owner->timer == 0x5A)
        {
            copy_map_rect_add(gWorld->slot4, 1, 0x15, 0xD, 7, 4,
                (u16 *)(({ u32 gi = (u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2; register u32 m asm("r1") = (u32)gMapTable; (u8 *)(m + *(u32 *)(gi + m)); }) + 0x21C), 0x8000);
        }
    }
    else
    {
        if ((s16)(u16)owner->timer == 0x28)
        {
            set_slot_value(0x79, -1);
            obj_apply_world_mode(gWorld->fig[0]);
            if (gWorld->fig[0]->anim == -1)
                banner_tiles = (u8 *)(*(u32 *)(((u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2) + (u32)gMapTable) + (u32)gMapTable);
            else
                banner_tiles = (u8 *)(*(u32 *)(((u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2) + (u32)gMapTable) + (u32)gMapTable) + 0x180;
            copy_map_rect_add(gWorld->slot4, 1, 7, 5, 7, 6, banner_tiles, 0x8000);
        }
        if ((s16)(u16)owner->timer == 0x3C)
        {
            copy_map_rect_add(gWorld->slot4, 1, 0x15, 0xD, 7, 4,
                (u16 *)(({ u32 gi = (u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2; register u32 m asm("r1") = (u32)gMapTable; (u8 *)(m + *(u32 *)(gi + m)); }) + 0x21C), 0x8000);
        }
    }

    if ((s16)(u16)owner->timer <= 0x6D)
    {
        if (gSys.keys[1].pressed & 1)
        {
            if (gWorld->fig[1] != 0)
            {
                if ((gWorld->fig[0]->ctrl & 6) == 2 && (s16)(u16)owner->timer <= 0x59)
                {
                    obj_apply_world_mode(gWorld->fig[0]);
                    copy_map_rect_add(gWorld->slot4, 1, 7, 5, 7, 6,
                        (u16 *)(*(u32 *)(((u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2) + (u32)gMapTable) + (u32)gMapTable), 0x8000);
                }
                if ((gWorld->fig[1]->ctrl & 6) == 2 && (s16)(u16)owner->timer <= 0x59)
                {
                    obj_apply_world_mode(gWorld->fig[1]);
                    copy_map_rect_add(gWorld->slot4, 1, 7, 0xB, 7, 6,
                        (u16 *)((u8 *)(*(u32 *)(((u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2) + (u32)gMapTable) + (u32)gMapTable) + 0x180), 0x8000);
                }
                if ((s16)(u16)owner->timer <= 0x59)
                {
                    copy_map_rect_add(gWorld->slot4, 1, 0x15, 0xD, 7, 4,
                        (u16 *)(({ u32 gi = (u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2; register u32 m asm("r1") = (u32)gMapTable; (u8 *)(m + *(u32 *)(gi + m)); }) + 0x21C), 0x8000);
                }
            }
            else
            {
                if ((s16)(u16)owner->timer <= 0x27)
                {
                    obj_apply_world_mode(gWorld->fig[0]);
                    if (gWorld->fig[0]->anim == -1)
                        banner_tiles = (u8 *)(*(u32 *)(((u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2) + (u32)gMapTable) + (u32)gMapTable);
                    else
                        banner_tiles = (u8 *)(*(u32 *)(((u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2) + (u32)gMapTable) + (u32)gMapTable) + 0x180;
                    copy_map_rect_add(gWorld->slot4, 1, 7, 5, 7, 6, banner_tiles, 0x8000);
                }
                if ((s16)(u16)owner->timer <= 0x3B)
                {
                    copy_map_rect_add(gWorld->slot4, 1, 0x15, 0xD, 7, 4,
                        (u16 *)(({ u32 gi = (u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2; register u32 m asm("r1") = (u32)gMapTable; (u8 *)(m + *(u32 *)(gi + m)); }) + 0x21C), 0x8000);
                }
            }
            owner->timer = 0x6E;
        }
        else
        {
            owner->timer++;
        }
    }
    else
    {
        sound_stop_song(0x79);
        if (((gSys.keys[1].pressed ^ 1) & 1) == 0)
        {
            party_coins = (u16 *)(gParty + 0x88);
            *party_coins += gWorld->unk18;
            if (*party_coins > 9999)
                *party_coins = 9999;
            for (i = 0; i < 2; i++)
            {
                fig = gWorld->fig[i];
                if (fig != 0 && (fig->ctrl & 6) == 2)
                    party_add_score(fig);
            }
            owner->timer = 0;
            owner->state = state_assign_figure;
        }
    }
}

/* Picks the first of the two figures whose exp has reached its level's threshold (level below 99):
 * clears the map rects and the menu, digit, scroll and list objects, sets owner->index and
 * owner->fig, and moves the owner to state_show_hero_label. When no figure qualifies, the owner
 * goes to state_apply_hero_stats. */
void state_assign_figure(struct Owner *owner)
{
    struct Figure *fig;
    struct PartyMember *member;
    s32 partyIdx;
    s32 level;
    const struct LevelExp *levelRec;
    const struct LevelExp *prevRec;
    s32 i;
    s32 j;

    for (i = 0; i < 2; i++)
    {
        fig = gWorld->fig[i];
        if (fig == 0)
            continue;
        partyIdx = ~fig->anim;
        member = &((struct PartyMember *)gParty)[partyIdx];
        level = member->level;
        if (level >= 99)
            continue;
        levelRec = (const struct LevelExp *)(gLevelExpTable + partyIdx * 0x4A4) + level;
        prevRec = levelRec - 1;
        if (member->exp < (u32)prevRec->exp)
            continue;
        clear_map_rect(gWorld->slot4, 0, 0, 0, 0x1E, 0x14);
        clear_map_rect(gWorld->slot4, 1, 0, 0, 0x1E, 0x14);
        if ((void *)gWorld->marker368 != 0)
        {
            obj_release_node((void *)gWorld->marker368);
            gWorld->marker368 = 0;
        }
        if ((void *)gWorld->obj36C != 0)
        {
            obj_release_node((void *)gWorld->obj36C);
            gWorld->obj36C = 0;
        }
        if (gWorld->digitObj != 0)
        {
            gWorld->digitObj->unk4 = 0;
            gWorld->digitObj = 0;
        }
        if (gWorld->scrollObj37C != 0)
        {
            obj_release(gWorld->scrollObj37C);
            gWorld->scrollObj37C = 0;
        }
        if (gWorld->spriteChain != 0)
        {
            obj_release(gWorld->spriteChain);
            gWorld->spriteChain = 0;
        }
        if (gWorld->listOut != 0)
        {
            gWorld->listOut->unk4 = 0;
            gWorld->listOut = 0;
        }
        for (j = 0; j < 6; j++)
        {
            if (gWorld->entry380[j] != 0)
            {
                gWorld->entry380[j]->unk4 = 0;
                gWorld->entry380[j] = 0;
            }
        }
        fig->link->flags.bits.bit4 = 0;
        owner->posX = partyIdx;
        owner->fig = fig;
        owner->state = state_show_hero_label;
        return;
    }
    owner->state = state_apply_hero_stats;
}

/* Loads this screen's graphics: sprite set 0x7003 plus the one for the current language
 * (0x7004-0x7008), and queues two compressed BG tile uploads to VRAM: archive entry 1 (0x920
 * bytes at 0x06008000) and the language's entry 2-6 right after it. Then sets phase 3 and moves
 * on to state_spawn_list_entry. */
void state_show_hero_label(struct Owner *owner)
{
    u32 langSpriteSet;
    u16 *archiveIndex;
    u32 *archive;
    u32 entry;

    ensure_code_entry(0x7003);
    alloc_code_entry(0x7003);
    switch (gSys.lang)
    {
    case 0:
        langSpriteSet = 0x7004;
        break;
    case 1:
        langSpriteSet = 0x7005;
        break;
    case 2:
        langSpriteSet = 0x7006;
        break;
    case 3:
        langSpriteSet = 0x7007;
        break;
    case 4:
        langSpriteSet = 0x7008;
        break;
    }
    ensure_code_entry(langSpriteSet);
    alloc_code_entry(langSpriteSet);

    /* gMapTable holds offsets (from its own start) to compressed data blocks */
    archiveIndex = gGlyphIndexTable;
    entry = archiveIndex[1] << 2;
    archive = gMapTable;
    queue_display_entry(2, (u8 *)archive + *(u32 *)((u8 *)archive + entry), (void *)0x06008000, 0x920, 0, 0);
    entry = gSys.lang;
    entry += 2;
    queue_display_entry(2, (u8 *)archive + archive[archiveIndex[entry]], (void *)0x06008920, 0x520, 0, 0);

    owner->timer = 0;
    owner->scrollStep = 3;
    owner->state = state_spawn_list_entry;
}

/* Start the figure's jump toward the focus object (it lands in state_figure_land). Then fill the level-up buffer with the stat gains for every level the party member has reached, and record the member as the one leveling up. */
void state_figure_jump_start(struct Owner *owner)
{
    struct Figure *fig;
    s32 partyIdx;
    s32 dx;
    s32 dy;
    s32 dh;
    s16 vx;
    s16 vy;
    s16 vh;
    s32 artMember0;
    s32 artMember1;
    struct PartyMember *member;
    struct LevelUpBuf *work;
    s32 levelCount;
    s32 i;
    s32 hpGain;
    s32 bpGain;
    s32 powGain;
    s32 speedGain;
    s32 stacheGain;
    s32 defGain;

    fig = owner->fig;
    partyIdx = (s16)(u16)owner->posX;
    dx = ((s16)obj_last_x(gWorld->focus24C) << 8) - (fig->x - 0x7800);
    dy = ((s16)obj_last_y(gWorld->focus24C) << 8) - (fig->posY - 0xA000);
    dh = 0x3800 - fig->z;
    fig->jumpTime = jump_velocity(&vx, &vy, &vh, dx, dy, dh, dh + 0x1E00, 0xA00, 0x100, 0);
    fig->dx = vx;
    fig->dy = vy;
    fig->stepZ = vh;
    fig->targetX = dx + fig->x;
    fig->targetY = dy + fig->posY;
    fig->targetZ = dh + fig->z;
    ((struct FigureFlags81 *)fig)->bit0 = 1;
    ((struct SpriteBits1F *)fig->link)->a = 0;
    ((struct SpriteBits1F *)fig->link)->b = 0;
    ((struct SpriteBits1F *)fig->link)->c = 0;
    ((struct SpriteBits1F *)fig->link)->d = 0;
    artMember0 = 0x2003;
    artMember1 = 0x2050;
    if (fig != 0 && (fig->ctrl & 6) == 2)
    {
        if (fig->anim == -1)
            sprite_set_action((struct SpriteObj *)fig->sprite, 0, artMember0, 0);
        else
            sprite_set_action((struct SpriteObj *)fig->sprite, 0, artMember1, 0);
        fig->link->flags.bits.bit4 = 0;
        fig->link->flags.bits.mode = 0;
    }
    owner->state = state_figure_land;

    member = &((struct PartyMember *)gParty)[partyIdx];
    levelCount = member->level + 1;
    hpGain = 0;
    powGain = 0;
    defGain = 0;
    speedGain = 0;
    stacheGain = 0;
    bpGain = 0;
    for (i = 0; i < levelCount; i++)
    {
        hpGain += gLevelExpTable[partyIdx * 0x4A4 + i * 12 + 0];
        bpGain += gLevelExpTable[partyIdx * 0x4A4 + i * 12 + 1];
        powGain += gLevelExpTable[partyIdx * 0x4A4 + i * 12 + 2];
        defGain += gLevelExpTable[partyIdx * 0x4A4 + i * 12 + 5];
        speedGain += gLevelExpTable[partyIdx * 0x4A4 + i * 12 + 3];
        stacheGain += gLevelExpTable[partyIdx * 0x4A4 + i * 12 + 4];
    }
    work = (struct LevelUpBuf *)gWorkBuf;
    work->hpGain = hpGain;
    work->bpGain = bpGain;
    work->powGain = powGain;
    work->defGain = defGain;
    work->speedGain = speedGain;
    work->stacheGain = stacheGain;
    work->hp = *(u16 *)((u8 *)member + 0x10);
    work->bp = *(u16 *)((u8 *)member + 0x16);
    work->pow = *(u16 *)((u8 *)member + 0x1A);
    work->def = *(u16 *)((u8 *)member + 0x22);
    work->speed = *(u16 *)((u8 *)member + 0x1E);
    work->stache = *(u16 *)((u8 *)member + 0x26);
    owner->scrollStep = partyIdx;
}

/* While obj->timer runs down, shows the digit sprite at 4x size at the centre of the screen
 * ((0x68 or 0x78, 0x44), two affine 32x32 objects) beside the plain digits; when it runs out it
 * restarts the timer at 0xC0 and hands over to state_digits_slide. With the timer already at 0
 * it only draws the digits. */
void task_countdown_digits(struct Owner *obj)
{
    s32 affineIndex;
    u32 bank;
    u32 off;
    struct OamAffineParams *affine;
    u8 *queue;
    struct Sys *sys;

    if ((s16)(u16)obj->timer == 0)
    {
        draw_digits_49_p11((s16)obj->index, (s16)(u16)obj->posX + 8, (s16)obj->posY - 8, 0);
    }
    else
    {
        obj->timer--;
        if ((s16)(u16)obj->timer != 0)
        {
            affineIndex = gWorld->affine.bits.affineNext--;
            bank = gSys.oamBank;
            bank <<= 10;
            off = (affineIndex << 5) + (u32)(((u8 *)&gSys) + SYS_OAM_BUFFER);
            affine = (struct OamAffineParams *)(bank + off);
            /* 4x zoom */
            affine->pa = 0x40;
            affine->pb = 0;
            affine->pc = 0;
            affine->pd = 0x40;

            /* two affine, double-size 32x32 objects sharing the affine slot */
            sys = &gSys;
            queue = *(u8 **)&sys->oamCur;
            *(u16 *)(queue + 8) = (0x44 - 0x20) | 0x300;
            *(u16 *)queue = (0x44 - 0x20) | 0x300;
            if ((s16)obj->index <= 8)
            {
                *(u16 *)(queue + 0xA) = (affineIndex << 9) | (0x8000 | (0x68 - 0x20));
                *(u16 *)(queue + 2) = (affineIndex << 9) | (0x8000 | (0x68 - 0x20));
            }
            else
            {
                *(u16 *)(queue + 0xA) = (affineIndex << 9) | (0x8000 | (0x78 - 0x20));
                *(u16 *)(queue + 2) = (affineIndex << 9) | (0x8000 | (0x78 - 0x20));
            }
            *(u16 *)(queue + 4) = 0xB390;
            *(u16 *)(queue + 0xC) = 0xB3A0;
            *(u8 **)&sys->oamCur = queue + 0x10;
            draw_digits_49_p11((s16)obj->index, (s16)(u16)obj->posX + 8, (s16)obj->posY - 8, 0);
        }
        else
        {
            obj->timer = 0xC0;
            obj->state = state_digits_slide;
            obj->state(obj);
        }
    }
}

/* Shrinks the digit sprite from 4x to normal size while sliding it toward its final spot;
 * when the timer runs out it shows the new value (obj->unk8) and switches to plain drawing. */
void state_digits_slide(struct Owner *obj)
{
    s32 affineIndex;
    u32 bank;
    u32 off;
    struct OamAffineParams *affine;
    s32 x;
    s32 y;
    u8 *queue;
    struct Sys *sys;

    obj->timer -= 0x13;
    if ((s16)(u16)obj->timer <= 0)
    {
        obj->index = (u32)obj->sprite;
        if ((s16)obj->index == 0x10)
        {
            obj->posX += 4;
        }
        obj->timer = 0;
        obj->state = draw_obj_at_xy;
        obj->state(obj);
    }
    else
    {
        affineIndex = gWorld->affine.bits.affineNext--;
        bank = gSys.oamBank;
        bank <<= 10;
        off = (affineIndex << 5) + (u32)(((u8 *)&gSys) + SYS_OAM_BUFFER);
        affine = (struct OamAffineParams *)(bank + off);
        affine->pa = 0x100 - (u16)obj->timer;
        affine->pb = 0;
        affine->pc = 0;
        affine->pd = 0x100 - (u16)obj->timer;

        x = (s16)(u16)obj->posX;
        if ((s16)obj->index <= 8)
        {
            x += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((0x68 - x) * (s16)(u16)obj->timer) << 8, ((0x100 - (s16)(u16)obj->timer) * 3) << 8);
        }
        else
        {
            x += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((0x78 - x) * (s16)(u16)obj->timer) << 8, ((0x100 - (s16)(u16)obj->timer) * 3) << 8);
            if ((s16)obj->index == 9)
            {
                x += 4;
            }
        }
        y = (s16)obj->posY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((0x44 - (s16)obj->posY) * (s16)(u16)obj->timer) << 8, ((0x100 - (s16)(u16)obj->timer) * 3) << 8);

        /* two affine, double-size 32x32 objects sharing the affine slot */
        sys = &gSys;
        queue = *(u8 **)&sys->oamCur;
        *(u16 *)queue = *(u16 *)(queue + 8) = ((y - 0x20) & 0xFF) | 0x300;
        *(u16 *)(queue + 2) = *(u16 *)(queue + 0xA) = ((x - 0x20) & 0x1FF) | (affineIndex << 9) | 0x8000;
        *(u16 *)(queue + 4) = 0xB390;
        *(u16 *)(queue + 0xC) = 0xB3A0;
        *(u8 **)&sys->oamCur = queue + 0x10;
        draw_digits_49_p11((s16)obj->index, (s16)(u16)obj->posX + 8, (s16)obj->posY - 8, 0);
    }
}
