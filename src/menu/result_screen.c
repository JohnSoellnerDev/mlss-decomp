/* agbcc: -fno-builtin */
/* Battle result screen: EXP and coin tally, level-up stat screen and the hero entry panel. */

#include <string.h>
#include "global.h"
#include "struct/level_exp.h"
#include "struct/sprite_flags12.h"
#include "struct/state_owner.h"
#include "struct/result_owner.h"
#include "struct/world_obj.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "struct/sprite_bits1_f.h"
#include "struct/figure.h"
#include "struct/item_entry.h"
#include "struct/level_up_buf.h"
#include "struct/display_entry.h"
#include "struct/text_row12.h"
#include "struct/sprite.h"
#include "struct/work.h"
#include "struct/task.h"
#include "struct/obj_flags76.h"
#include "struct/menu.h"
#include "struct/task_node.h"
#include "struct/sprite_mode_bits.h"
#include "struct/scene.h"
#include "struct/effect.h"
#include "struct/actor_part.h"
#include "gfx/sprite_objects.h"
#include "gfx/tile_slots.h"
#include "menu/result_screen.h"
#include "structs.h"
#include "stack_arg.h"
#include "system/ram_routines.h"
#include "actor/actor_motion.h"
#include "battle/battle_display.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "battle/battle_end.h"
#include "gfx/sprite_parts.h"
#include "script/party_rewards.h"
#include "script/slot_values.h"
#include "gfx/screen_wipe.h"
#include "battle/turn_states.h"
#include "effect/particle_points.h"
#include "hero/partner_chase.h"
#include "script/part_cmds.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "struct/gear_row.h"
#include "globals.h"
#include "struct/actor.h"
#include "struct/level_exp.h"
#include "struct/mode_block.h"
#include "struct/draw_node.h"
#include "struct/sprite_node.h"
#include "struct/bro_stats.h"
#include "menu/menu_objects.h"
#include "struct/party.h"

/* sprite resources of the heroes' figures (MARIO_ANIM_BASE + 3, LUIGI_ANIM_BASE + 3) */
#define MARIO_FIG_SPRITE 0x2003
#define LUIGI_FIG_SPRITE 0x2050

static inline void fig_sprite_action_0(struct WorldObj *fig, u32 action)
{
    sprite_set_action((struct Actor *)&fig->sprite8, 0, action, 0);
}

void state_heroes_walk_to_end(struct StateOwner *owner)
{
    struct World *world;
    struct WorldObj *fig;
    s32 walking;
    s32 i;
    s32 n;
    s16 anim;

    /* Walk end: each figure that is still walking slides left (x18 is in 1/256 px) until it reaches
     * the focus character's last x plus 0x20 px. When none is left walking, the walk-end map
     * rects are drawn into slot4 (language-dependent glyph tiles), the figures switch to their
     * stand sprite, and the owner moves on to state_draw_rows. */
    walking = 0;
    for (i = 0; i < 2; i++)
    {
        world = gWorld;
        fig = (struct WorldObj *)world->fig[i];
        if (fig != NULL && (fig->ctrl7E & 6) == 2)
        {
            fig->x18 += -0x300;
            if (fig->x18 < ((s16)obj_last_x(world->focus24C) << 8) + 0x2000)
                fig->xD8 = fig->x18 = ((s16)obj_last_x(gWorld->focus24C) << 8) + 0x2000;
            else
                walking = 1;
        }
    }
    if (walking)
        return;

    if (gWorld->fig[1] != NULL)
    {
        if ((((struct WorldObj *)gWorld->fig[0])->ctrl7E & 6) == 2)
            copy_map_rect_add(gWorld->slot4, 1, 7, 5, 7, 6,
                              (u16 *)(*(u32 *)((gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                                 : gSys.lang == 3 ? 0x22
                                                                 : gSys.lang == 4 ? 0x23
                                                                                  : 0x20]
                                                << 2) +
                                               (u32)gMapTable) +
                                      (u32)gMapTable),
                              0x9000);
        if ((((struct WorldObj *)gWorld->fig[1])->ctrl7E & 6) == 2)
            copy_map_rect_add(gWorld->slot4, 1, 7, 0xB, 7, 6,
                              (u16 *)((*(u32 *)((gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                                  : gSys.lang == 3 ? 0x22
                                                                  : gSys.lang == 4 ? 0x23
                                                                                   : 0x20]
                                                 << 2) +
                                                (u32)gMapTable) +
                                       (u32)gMapTable) +
                                      0x180),
                              0x9000);
    }
    else
    {
        anim = ((struct WorldObj *)gWorld->fig[0])->animIndex;
        if (anim == -1)
            copy_map_rect_add(gWorld->slot4, 1, 7, 5, 7, 6,
                              (u16 *)(*(u32 *)((gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                                 : gSys.lang == 3 ? 0x22
                                                                 : gSys.lang == 4 ? 0x23
                                                                                  : 0x20]
                                                << 2) +
                                               (u32)gMapTable) +
                                      (u32)gMapTable),
                              0x9000);
        else if (anim == -2)
            copy_map_rect_add(gWorld->slot4, 1, 7, 5, 7, 6,
                              (u16 *)((*(u32 *)((gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                                  : gSys.lang == 3 ? 0x22
                                                                  : gSys.lang == 4 ? 0x23
                                                                                   : 0x20]
                                                 << 2) +
                                                (u32)gMapTable) +
                                       (u32)gMapTable) +
                                      0x180),
                              0x9000);
    }

    /* Portrait and text rows; n is the number of rows, from the world's mid count (WorldBits2BE). */
    n = 3;
    if (gWorld->status.bits.count != 0)
        n = (gWorld->status.bits.count * 11 + 1) / 8 + 2;
    copy_map_rect_add(gWorld->slot4, 1, 0xE, 5, 0x10, n - 1,
                      (u16 *)(({
                                  u32 gi = gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                            : gSys.lang == 3 ? 0x22
                                                            : gSys.lang == 4 ? 0x23
                                                                             : 0x20]
                                           << 2;
                                  register u32 m asm("r1") = (u32)gMapTable;
                                  (m + *(u32 *)(gi + m));
                              }) +
                              0xE),
                      0x8000);
    copy_map_rect_add(gWorld->slot4, 1, 0xE, n + 4, 0x10, 1,
                      (u16 *)(({
                                  u32 gi = gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                            : gSys.lang == 3 ? 0x22
                                                            : gSys.lang == 4 ? 0x23
                                                                             : 0x20]
                                           << 2;
                                  register u32 m asm("r1") = (u32)gMapTable;
                                  (m + *(u32 *)(gi + m));
                              }) +
                              0x18E),
                      0x8000);
    copy_map_rect_add(gWorld->slot4, 1, 0xE, n + 5, 0x10, 1,
                      (u16 *)(({
                                  u32 gi = gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                            : gSys.lang == 3 ? 0x22
                                                            : gSys.lang == 4 ? 0x23
                                                                             : 0x20]
                                           << 2;
                                  register u32 m asm("r1") = (u32)gMapTable;
                                  (m + *(u32 *)(gi + m));
                              }) +
                              0x1CE),
                      0x8000);
    copy_map_rect_add(gWorld->slot4, 1, 0xE, 0xD, 7, 4,
                      (u16 *)(({
                                  u32 gi = gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                            : gSys.lang == 3 ? 0x22
                                                            : gSys.lang == 4 ? 0x23
                                                                             : 0x20]
                                           << 2;
                                  register u32 m asm("r1") = (u32)gMapTable;
                                  (m + *(u32 *)(gi + m));
                              }) +
                              0x20E),
                      0x8000);
    copy_map_rect_add(gWorld->slot4, 1, 0x15, 0xD, 7, 4,
                      (u16 *)(({
                                  u32 gi = gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                            : gSys.lang == 3 ? 0x22
                                                            : gSys.lang == 4 ? 0x23
                                                                             : 0x20]
                                           << 2;
                                  register u32 m asm("r1") = (u32)gMapTable;
                                  (m + *(u32 *)(gi + m));
                              }) +
                              0x21C),
                      0x9000);
    set_tile_slot(gWorld->slot4, 2, 0, 0xF, 6, 0xF, 0xB);
    fill_slot(gWorld->slot4, 2, 0x90);

    /* Each walking-stopped figure switches to its stand sprite (Mario's when animIndex is -1, else Luigi's)
     * and gets its sprite flags cleared. */
    fig = (struct WorldObj *)gWorld->fig[0];
    if (fig != NULL && (fig->ctrl7E & 6) == 2)
    {
        if (fig->animIndex == -1)
            fig_sprite_action_0(fig, MARIO_FIG_SPRITE);
        else
            fig_sprite_action_0(fig, LUIGI_FIG_SPRITE);
        ((struct SpriteFlags12 *)((u8 *)((struct Actor *)&fig->sprite8)->sprite + 0x12))->bit4 = 0;
        ((struct SpriteFlags12 *)((u8 *)((struct Actor *)&fig->sprite8)->sprite + 0x12))->mode = 0;
    }
    fig = (struct WorldObj *)gWorld->fig[1];
    if (fig != NULL && (fig->ctrl7E & 6) == 2)
    {
        if (fig->animIndex == -1)
            fig_sprite_action_0(fig, MARIO_FIG_SPRITE);
        else
            fig_sprite_action_0(fig, LUIGI_FIG_SPRITE);
        ((struct SpriteFlags12 *)((u8 *)((struct Actor *)&fig->sprite8)->sprite + 0x12))->bit4 = 0;
        ((struct SpriteFlags12 *)((u8 *)((struct Actor *)&fig->sprite8)->sprite + 0x12))->mode = 0;
    }
    owner->unk10 = 0;
    owner->callback = (u32)state_draw_rows;
}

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

/* gSys offsets: two 1 KiB OAM buffers, the bit picking the one being filled, and the write
 * cursor of the OAM queue (a u8 * to the next free entry). */
#define SYS_OAM_BUFFER 0x80

/* Table records that start with (or hold) a per-language list of text pointers. */
extern u8 **gStatusDefaultTextTable[];

/* Draws the status rows (each 0xB lines apart, starting at owner->timer) with their icon, value
   and name, until the rows are done or the frame's scanline passes 0x8C. It then copies the rows'
   tiles to VRAM and either saves the next row in owner->timer or moves on to the display entries. */
void state_draw_rows(struct ResultOwner *owner)
{
    u8 *tiles;
    s32 row;
    s32 firstTile;
    s32 rowCount;
    s32 icon;
    u8 *text;
    u32 vcount;

    tiles = gWorld->tileBank;
    row = (s16)owner->timer;
    firstTile = (row * 0xB + 1) / 8;
    rowCount = 1;
    if (gWorld->status.bits.count != 0)
        rowCount = gWorld->status.bits.count;
    if (row == 0)
    {
        MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, tiles, 0x10E0);
        gWorld->digitObj = task_create_list_48(oam_add_status_icons, NULL);
    }
    for (;;)
    {
        icon = 0;
        if (gWorld->status.bits.count != 0)
        {
            icon = ((struct Work *)gWorkBuf)->statusIcons[row];
            vram_slots_draw_number(tiles, 0xF, 0x68, (row * 0xB + 1),
                                   ((struct Work *)gWorkBuf)->statusValue[row], 1, 0, NULL);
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
            text = *gStringTable12[0x7F & icon].names[gSysLang];
            break;
        case 4:
            text = *gItemTable[0x7F & icon].names[gSysLang];
            break;
        default:
            text = *gStatusDefaultTextTable[gSysLang];
            break;
        }
        draw_text(tiles, 0xF, 8, (row * 0xB + 1), text, 1);
        row++;
        if (rowCount <= row || (vcount_store((u8 *)&vcount) & 0xFF) > 0x8C)
        {
            copy_slot_tiles(gWorld->slot4, 2, tiles + firstTile * 0xF * 0x20, firstTile * 0xF,
                            ((row * 0xB + 8) / 8 - firstTile) * 0xF);
            if (row < rowCount)
                owner->timer = row;
            else
                owner->state = state_create_display_entries;
            return;
        }
    }
}

/* DisplaySub.unk1A: a 12-bit value under 4 other bits. */
struct Low12
{
    u16 value : 12;
    u16 hi : 4;
};

/* Adds a display entry to gWorld->list48 that shows two numbers (value and stat)
 * in BCD, with its own draw task. Pass width 0xFFFFFB2E to size the entry from the
 * digits of value, otherwise width is used as given. */
struct DisplayEntry *create_display_entry(void *data, u32 value, u32 stat, u32 mode, HalfArg s0, HalfArg s1,
                                          HalfArg s2, HalfArg s3, u32 s4, u32 s5, u32 s6, u32 s7, s32 width)
{
    struct DisplayEntry *entry;
    struct DisplaySub *sub;
    u32 valueBcd;
    u32 statBcd;

    entry =
        (struct DisplayEntry *)list_add_task((struct TaskNode **)&gWorld->taskList, state_display_entry_draw);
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

/* Draws one state display entry. While the data is inside the sub-display's range, the counter is split
 * between the left and right digit groups in proportion to the data's position (BCD), both groups are
 * drawn, and a sprite command is queued for the label; once the data is past the range, the sub-display is
 * released and the entry moves on to draw_entry_flags. */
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
    dataY = *(s16 *)(data + 0x10);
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
            bit = ((sub->unk10 << 16) >> 28) & 1;
            draw_digits_c0_p12(leftDigits, tileA, palette, bit);
        }
        else
        {
            bit = ((sub->unk10 << 16) >> 28) & 1;
            draw_digits_c0_p11(leftDigits, tileA, palette, bit);
        }
        if (dataY < (s32)splitBottom)
        {
            bit = ((entry->unk10 << 16) >> 28) & 1;
            draw_digits_49_p12(drawW, x2, y2, bit);
        }
        else
        {
            bit = ((entry->unk10 << 16) >> 28) & 1;
            draw_digits_49_p11(drawW, x2, y2, bit);
        }
        if (dataY < (s32)splitTop)
        {
            register u16 k asm("r1");

            val = (palette + 6) & 0xFF;
            sysb = &gSys;
            queue = *(u8 **)&sysb->oamCur;
            *(u16 *)queue = val;
            *(u16 *)(queue + 2) = tile2;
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
            *(u16 *)(queue + 2) = tile2;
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

/* The word at 4 in a hero's gParty record: experience in its low 24 bits (struct BroStats). */
struct PartyExp
{
    u32 exp : 24;
    u32 hi : 8;
};

/* The experience of the hero `fig` shows: party member 0 for anim -1, else member 1. */
static inline u32 fig_hero_exp(struct Figure *fig)
{
    if (fig->anim == -1)
        return gParty->bros[0].exp;
    else
        return gParty->bros[1].exp;
}

/* Result screen: makes the display entries for the EXP each hero won and the coins, in the screen's layout. With both
 * heroes in the party each gets its own EXP line; with one, only that hero's line. Then the screen waits for confirm. */
void state_create_display_entries(struct ResultOwner *owner)
{
    s32 n;

    n = 0;
    if (gWorld->fig[1] != NULL && (gWorld->fig[0]->ctrl & 6) == 2 && (gWorld->fig[1]->ctrl & 6) == 2)
    {
        gWorld->entry380[n] = create_display_entry(owner, gWorld->expGain, fig_hero_exp(gWorld->fig[0]), -1,
                                                   0, 0x5A, 0x5A, 0x14, 0x6C, 0x2A, 0x6C, 0x40, -1234);
        n++;
        gWorld->entry380[n] = create_display_entry(owner, gWorld->expGain, fig_hero_exp(gWorld->fig[1]), -1,
                                                   0, 0x5A, 0x5A, 0x14, 0x6C, 0x5A, 0x6C, 0x70, -1234);
        n++;
        gWorld->entry380[n] = create_display_entry(owner, gWorld->unk18, gParty->coins, -2, 0, 0x5A, 0x5A,
                                                   0x14, 0xA4, 0x6E, 0xCC, 0x70, -1234);
    }
    else
    {
        if (gWorld->fig[1] == NULL)
        {
            gWorld->entry380[n] =
                create_display_entry(owner, gWorld->expGain, fig_hero_exp(gWorld->fig[0]), -1, 0, 0x28, 0x28,
                                     0x14, 0x6C, 0x2A, 0x6C, 0x40, -1234);
            n++;
        }
        else if ((gWorld->fig[0]->ctrl & 6) == 2)
        {
            gWorld->entry380[n] =
                create_display_entry(owner, gWorld->expGain, fig_hero_exp(gWorld->fig[0]), -1, 0, 0x5A, 0x5A,
                                     0x14, 0x6C, 0x2A, 0x6C, 0x40, -1234);
            n++;
        }
        else
        {
            gWorld->entry380[n] =
                create_display_entry(owner, gWorld->expGain, fig_hero_exp(gWorld->fig[1]), -1, 0, 0x5A, 0x5A,
                                     0x14, 0x6C, 0x5A, 0x6C, 0x70, -1234);
            n++;
        }
        gWorld->entry380[n] = create_display_entry(owner, gWorld->unk18, gParty->coins, -2, 0, 0x3C, 0x3C,
                                                   0x14, 0xA4, 0x6E, 0xCC, 0x70, -1234);
    }
    owner->timer = 0;
    owner->state = state_result_wait_confirm;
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
    if (fig == NULL)
        return;
    if ((fig->ctrl & 6) != 2)
        return;
    modeBits = ((u8 *)gWorld)[8] << 28;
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
    if (fig != NULL && (fig->ctrl & 6) == 2)
    {
        if (fig->anim == -1)
            sprite_set_action((struct Actor *)fig->sprite, action, artMember0, 0);
        else
            sprite_set_action((struct Actor *)fig->sprite, action, artMember1, 0);
        fig->link->flags.bits.hold = 0;
        fig->link->flags.bits.mode = 0;
    }
    fig->link->flags.bits.mode = 1;
}

static inline void party_add_score(struct Figure *fig)
{
    struct BroStats *m;

    m = &(gParty->bros)[~fig->anim];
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
void state_result_wait_confirm(struct ResultOwner *owner)
{
    void *banner_tiles;
    u16 *party_coins;
    struct Figure *fig;
    s32 i;

    if (gWorld->fig[1] != NULL)
    {
        if ((gWorld->fig[0]->ctrl & 6) == 2 && owner->timer == 0x5A)
        {
            set_slot_value(0x79, -1);
            obj_apply_world_mode(gWorld->fig[0]);
            copy_map_rect_add(gWorld->slot4, 1, 7, 5, 7, 6,
                              (u16 *)(*(u32 *)((gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                                 : gSys.lang == 3 ? 0x22
                                                                 : gSys.lang == 4 ? 0x23
                                                                                  : 0x20]
                                                << 2) +
                                               (u32)gMapTable) +
                                      (u32)gMapTable),
                              0x8000);
        }
        if ((gWorld->fig[1]->ctrl & 6) == 2 && (s16)owner->timer == 0x5A)
        {
            obj_apply_world_mode(gWorld->fig[1]);
            copy_map_rect_add(gWorld->slot4, 1, 7, 0xB, 7, 6,
                              (u16 *)((*(u32 *)((gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                                  : gSys.lang == 3 ? 0x22
                                                                  : gSys.lang == 4 ? 0x23
                                                                                   : 0x20]
                                                 << 2) +
                                                (u32)gMapTable) +
                                       (u32)gMapTable) +
                                      0x180),
                              0x8000);
        }
        if ((s16)owner->timer == 0x5A)
        {
            copy_map_rect_add(gWorld->slot4, 1, 0x15, 0xD, 7, 4,
                              (u16 *)(({
                                          u32 gi = gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                                    : gSys.lang == 3 ? 0x22
                                                                    : gSys.lang == 4 ? 0x23
                                                                                     : 0x20]
                                                   << 2;
                                          register u32 m asm("r1") = (u32)gMapTable;
                                          (m + *(u32 *)(gi + m));
                                      }) +
                                      0x21C),
                              0x8000);
        }
    }
    else
    {
        if ((s16)owner->timer == 0x28)
        {
            set_slot_value(0x79, -1);
            obj_apply_world_mode(gWorld->fig[0]);
            if (gWorld->fig[0]->anim == -1)
                banner_tiles = (u8 *)(*(u32 *)((gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                                 : gSys.lang == 3 ? 0x22
                                                                 : gSys.lang == 4 ? 0x23
                                                                                  : 0x20]
                                                << 2) +
                                               (u32)gMapTable) +
                                      (u32)gMapTable);
            else
                banner_tiles = (u8 *)(*(u32 *)((gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                                 : gSys.lang == 3 ? 0x22
                                                                 : gSys.lang == 4 ? 0x23
                                                                                  : 0x20]
                                                << 2) +
                                               (u32)gMapTable) +
                                      (u32)gMapTable) +
                               0x180;
            copy_map_rect_add(gWorld->slot4, 1, 7, 5, 7, 6, banner_tiles, 0x8000);
        }
        if (owner->timer == 0x3C)
        {
            copy_map_rect_add(gWorld->slot4, 1, 0x15, 0xD, 7, 4,
                              (u16 *)(({
                                          u32 gi = gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                                    : gSys.lang == 3 ? 0x22
                                                                    : gSys.lang == 4 ? 0x23
                                                                                     : 0x20]
                                                   << 2;
                                          register u32 m asm("r1") = (u32)gMapTable;
                                          (m + *(u32 *)(gi + m));
                                      }) +
                                      0x21C),
                              0x8000);
        }
    }

    if ((s16)owner->timer <= 0x6D)
    {
        if (gSys.keys[1].pressed & 1)
        {
            if (gWorld->fig[1] != NULL)
            {
                if ((gWorld->fig[0]->ctrl & 6) == 2 && (s16)owner->timer <= 0x59)
                {
                    obj_apply_world_mode(gWorld->fig[0]);
                    copy_map_rect_add(gWorld->slot4, 1, 7, 5, 7, 6,
                                      (u16 *)(*(u32 *)((gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                                         : gSys.lang == 3 ? 0x22
                                                                         : gSys.lang == 4 ? 0x23
                                                                                          : 0x20]
                                                        << 2) +
                                                       (u32)gMapTable) +
                                              (u32)gMapTable),
                                      0x8000);
                }
                if ((gWorld->fig[1]->ctrl & 6) == 2 && owner->timer <= 0x59)
                {
                    obj_apply_world_mode(gWorld->fig[1]);
                    copy_map_rect_add(gWorld->slot4, 1, 7, 0xB, 7, 6,
                                      (u16 *)((*(u32 *)((gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                                          : gSys.lang == 3 ? 0x22
                                                                          : gSys.lang == 4 ? 0x23
                                                                                           : 0x20]
                                                         << 2) +
                                                        (u32)gMapTable) +
                                               (u32)gMapTable) +
                                              0x180),
                                      0x8000);
                }
                if (owner->timer <= 0x59)
                {
                    copy_map_rect_add(gWorld->slot4, 1, 0x15, 0xD, 7, 4,
                                      (u16 *)(({
                                                  u32 gi = gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                                            : gSys.lang == 3 ? 0x22
                                                                            : gSys.lang == 4 ? 0x23
                                                                                             : 0x20]
                                                           << 2;
                                                  register u32 m asm("r1") = (u32)gMapTable;
                                                  (m + *(u32 *)(gi + m));
                                              }) +
                                              0x21C),
                                      0x8000);
                }
            }
            else
            {
                if ((s16)owner->timer <= 0x27)
                {
                    obj_apply_world_mode(gWorld->fig[0]);
                    if (gWorld->fig[0]->anim == -1)
                        banner_tiles = (u8 *)(*(u32 *)((gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                                         : gSys.lang == 3 ? 0x22
                                                                         : gSys.lang == 4 ? 0x23
                                                                                          : 0x20]
                                                        << 2) +
                                                       (u32)gMapTable) +
                                              (u32)gMapTable);
                    else
                        banner_tiles = (u8 *)(*(u32 *)((gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                                         : gSys.lang == 3 ? 0x22
                                                                         : gSys.lang == 4 ? 0x23
                                                                                          : 0x20]
                                                        << 2) +
                                                       (u32)gMapTable) +
                                              (u32)gMapTable) +
                                       0x180;
                    copy_map_rect_add(gWorld->slot4, 1, 7, 5, 7, 6, banner_tiles, 0x8000);
                }
                if ((s16)owner->timer <= 0x3B)
                {
                    copy_map_rect_add(gWorld->slot4, 1, 0x15, 0xD, 7, 4,
                                      (u16 *)(({
                                                  u32 gi = gGlyphIndexTable[gSys.lang == 2   ? 0x21
                                                                            : gSys.lang == 3 ? 0x22
                                                                            : gSys.lang == 4 ? 0x23
                                                                                             : 0x20]
                                                           << 2;
                                                  register u32 m asm("r1") = (u32)gMapTable;
                                                  (m + *(u32 *)(gi + m));
                                              }) +
                                              0x21C),
                                      0x8000);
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
            party_coins = &gParty->coins;
            *party_coins += gWorld->unk18;
            if (*party_coins > 9999)
                *party_coins = 9999;
            for (i = 0; i < 2; i++)
            {
                fig = gWorld->fig[i];
                if (fig != NULL && (fig->ctrl & 6) == 2)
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
void state_assign_figure(struct ResultOwner *owner)
{
    struct Figure *fig;
    struct BroStats *member;
    s32 partyIdx;
    s32 level;
    const struct LevelExp *levelRec;
    const struct LevelExp *prevRec;
    s32 i;
    s32 j;

    for (i = 0; i < 2; i++)
    {
        fig = gWorld->fig[i];
        if (fig == NULL)
            continue;
        partyIdx = ~fig->anim;
        member = &(gParty->bros)[partyIdx];
        level = member->level;
        if (level >= 99)
            continue;
        levelRec = &gLevelExpTable[partyIdx][level];
        prevRec = levelRec - 1;
        if (member->exp < (u32)prevRec->exp)
            continue;
        clear_map_rect(gWorld->slot4, 0, 0, 0, 0x1E, 0x14);
        clear_map_rect(gWorld->slot4, 1, 0, 0, 0x1E, 0x14);
        if (gWorld->marker368 != NULL)
        {
            obj_release_node((void *)gWorld->marker368);
            gWorld->marker368 = NULL;
        }
        if (gWorld->obj36C != NULL)
        {
            obj_release_node((void *)gWorld->obj36C);
            gWorld->obj36C = NULL;
        }
        if (gWorld->digitObj != NULL)
        {
            gWorld->digitObj->fn = NULL;
            gWorld->digitObj = NULL;
        }
        if (gWorld->scrollObj37C != NULL)
        {
            obj_release(gWorld->scrollObj37C);
            gWorld->scrollObj37C = NULL;
        }
        if (gWorld->spriteChain != NULL)
        {
            obj_release(gWorld->spriteChain);
            gWorld->spriteChain = NULL;
        }
        if (gWorld->listOut != NULL)
        {
            gWorld->listOut->fn = NULL;
            gWorld->listOut = NULL;
        }
        for (j = 0; j < 6; j++)
        {
            if (gWorld->entry380[j] != NULL)
            {
                gWorld->entry380[j]->state = NULL;
                gWorld->entry380[j] = NULL;
            }
        }
        fig->link->flags.bits.hold = 0;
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
void state_show_hero_label(struct ResultOwner *owner)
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

/* Start the figure's jump toward the focus object (it lands in state_figure_land). Then fill the level-up
 * buffer with the stat gains for every level the party member has reached, and record the member as the
 * one leveling up. */
void state_figure_jump_start(struct ResultOwner *owner)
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
    struct BroStats *member;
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
    partyIdx = (s16)owner->posX;
    dx = ((s16)obj_last_x(gWorld->focus24C) << 8) - (fig->x - 0x7800);
    dy = ((s16)obj_last_y(gWorld->focus24C) << 8) - (fig->posY - 0xA000);
    dh = 0x3800 - fig->z;
    fig->jumpTime = jump_velocity(&vx, &vy, &vh, dx, dy, dh, dh + 0x1E00, 0xA00, 0x100, NULL);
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
    if (fig != NULL && (fig->ctrl & 6) == 2)
    {
        if (fig->anim == -1)
            sprite_set_action((struct Actor *)fig->sprite, 0, artMember0, 0);
        else
            sprite_set_action((struct Actor *)fig->sprite, 0, artMember1, 0);
        fig->link->flags.bits.hold = 0;
        fig->link->flags.bits.mode = 0;
    }
    owner->state = state_figure_land;

    member = &(gParty->bros)[partyIdx];
    levelCount = member->level + 1;
    hpGain = 0;
    powGain = 0;
    defGain = 0;
    speedGain = 0;
    stacheGain = 0;
    bpGain = 0;
    for (i = 0; i < levelCount; i++)
    {
        hpGain += gLevelExpTable[partyIdx][i].inc[0];
        bpGain += gLevelExpTable[partyIdx][i].inc[1];
        powGain += gLevelExpTable[partyIdx][i].inc[2];
        defGain += gLevelExpTable[partyIdx][i].inc[5];
        speedGain += gLevelExpTable[partyIdx][i].inc[3];
        stacheGain += gLevelExpTable[partyIdx][i].inc[4];
    }
    work = (struct LevelUpBuf *)gWorkBuf;
    work->hpGain = hpGain;
    work->bpGain = bpGain;
    work->powGain = powGain;
    work->defGain = defGain;
    work->speedGain = speedGain;
    work->stacheGain = stacheGain;
    work->before.stat.hp = *(u16 *)((u8 *)member + 0x10);
    work->before.stat.bp = *(u16 *)((u8 *)member + 0x16);
    work->before.stat.pow = *(u16 *)((u8 *)member + 0x1A);
    work->before.stat.def = *(u16 *)((u8 *)member + 0x22);
    work->before.stat.speed = *(u16 *)((u8 *)member + 0x1E);
    work->before.stat.stache = *(u16 *)((u8 *)member + 0x26);
    owner->scrollStep = partyIdx;
}

/* While obj->timer runs down, shows the digit sprite at 4x size at the centre of the screen
 * ((0x68 or 0x78, 0x44), two affine 32x32 objects) beside the plain digits; when it runs out it
 * restarts the timer at 0xC0 and hands over to state_digits_slide. With the timer already at 0
 * it only draws the digits. */
void task_countdown_digits(struct ResultOwner *obj)
{
    s32 affineIndex;
    u32 bank;
    u32 off;
    struct OamAffineParams *affine;
    u8 *queue;
    struct Sys *sys;

    if (obj->timer == 0)
    {
        draw_digits_49_p11(obj->index, obj->posX + 8, obj->posY - 8, 0);
    }
    else
    {
        obj->timer--;
        if (obj->timer != 0)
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
            if (obj->index <= 8)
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
            draw_digits_49_p11(obj->index, obj->posX + 8, obj->posY - 8, 0);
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
void state_digits_slide(struct ResultOwner *obj)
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
    if (obj->timer <= 0)
    {
        obj->index = (u32)obj->sprite;
        if (obj->index == 0x10)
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
        affine->pa = 0x100 - obj->timer;
        affine->pb = 0;
        affine->pc = 0;
        affine->pd = 0x100 - obj->timer;

        x = obj->posX;
        if (obj->index <= 8)
        {
            x += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((0x68 - x) * obj->timer) << 8,
                                                            ((0x100 - obj->timer) * 3) << 8);
        }
        else
        {
            x += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((0x78 - x) * (s16)obj->timer) << 8,
                                                            ((0x100 - (s16)obj->timer) * 3) << 8);
            if (obj->index == 9)
            {
                x += 4;
            }
        }
        y = obj->posY +
            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((0x44 - obj->posY) * (s16)obj->timer) << 8,
                                                       ((0x100 - (s16)obj->timer) * 3) << 8);

        /* two affine, double-size 32x32 objects sharing the affine slot */
        sys = &gSys;
        queue = *(u8 **)&sys->oamCur;
        *(u16 *)queue = *(u16 *)(queue + 8) = ((y - 0x20) & 0xFF) | 0x300;
        *(u16 *)(queue + 2) = *(u16 *)(queue + 0xA) = ((x - 0x20) & 0x1FF) | (affineIndex << 9) | 0x8000;
        *(u16 *)(queue + 4) = 0xB390;
        *(u16 *)(queue + 0xC) = 0xB3A0;
        *(u8 **)&sys->oamCur = queue + 0x10;
        draw_digits_49_p11(obj->index, obj->posX + 8, obj->posY - 8, 0);
    }
}

struct Widget
{
    u16 unk0;
    u8 filler2[0x12 - 0x2];
    u16 unk12;
};

/* The gGlyphIndexTable entries used here (indices into gMapTable) */
extern u16 gMapIndexCell; /* gMapTable index of the stat row highlight */

#define PARTY_HERO_SIZE 0x3C        /* one hero's record in gParty: Mario's at 0, Luigi's at 0x3C */
#define SPRITE_FLAG_ANIM_DONE 0x08  /* Sprite.flags: the current animation has finished */

/* gWorkBuf + LEVELUP_STATS / LEVELUP_GAINS: u16 per stat row (6), the stat after the level-up and its gain */
#define LEVELUP_STATS 0x8E1C
#define LEVELUP_GAINS 0x8E28

/* gWorkBuf + HERO_PANEL_DIGITS: the 10 bonus digits the hero panel's roulette cycles through */
#define HERO_PANEL_DIGITS 0x8E34
#define HERO_PANEL_DIGIT_COUNT 10

/* Owner->timer of the digit roulette: frame within the current digit (low 11 bits), digit index above */
#define ROULETTE_FRAME_MASK 0x7FF
#define ROULETTE_DIGIT_SHIFT 11
extern const u8 gStatTable[];

static inline void fig_sprite_action_4(struct Figure *fig, u32 action)
{
    sprite_set_action((struct Actor *)((u8 *)fig + 8), 4, action, 0);
}

static inline void fig_sprite_action_5(struct Figure *fig, u32 action)
{
    sprite_set_action((struct Actor *)((u8 *)fig + 8), 5, action, 0);
}

/* The figure lands: it eases down by its acceleration until it reaches its target height, then
   snaps to the target and shows the result panel. The panel's title label depends on the game
   language, and a countdown task counts up the figure's points in BCD. The owner then moves on
   to the tally state. */
void state_figure_land(struct ResultOwner *owner)
{
    struct Figure *fig;
    struct Sprite *widget;
    struct Task *task;
    s32 langOffset = 0x8C0;
    u32 labelId;
    u8 language;
    s32 points;

    fig = owner->fig;
    fig->stepZ += fig->jumpTime;
    fig->x += fig->dx;
    fig->posY += fig->dy;
    fig->z += (s16)fig->stepZ;
    if ((s16)fig->stepZ <= 0 && fig->targetZ >= fig->z)
    {
        fig->x = fig->targetX;
        fig->posY = fig->targetY;
        fig->z = fig->targetZ;
        if (fig != NULL && (fig->ctrl & 6) == 2)
        {
            if (fig->anim == -1)
                fig_sprite_action_4(fig, 0x2003);
            else
                fig_sprite_action_4(fig, 0x2050);
            fig->link->flags.bits.hold = 0;
            fig->link->flags.bits.mode = 0;
        }
        fig->link->flags.bits.mode = 1;
        widget = (struct Sprite *)spawn_obj_by_id(0x7003, fig->anim != -1, 0, 1);
        gWorld->marker368 = (u8 *)widget;
        sprite_entry_update(widget);
        widget->x = 0x78;
        widget->y = 0x1C;
        language = ((u8 *)&gSys)[langOffset];
        if (language <= 4)
        {
            switch (language)
            {
            case 0:
                labelId = 0x7004;
                break;
            case 1:
                labelId = 0x7005;
                break;
            case 2:
                labelId = 0x7006;
                break;
            case 3:
                labelId = 0x7007;
                break;
            case 4:
                labelId = 0x7008;
                break;
            }
        }
        widget = (struct Sprite *)spawn_obj_by_id(labelId, 0, 0, 1);
        gWorld->obj36C = (struct Widget *)widget;
        sprite_entry_update(widget);
        widget->x = 0x78;
        widget->y = 0x40;
        widget->flags.bits.hold = 1;
        {
            s32 raw = (s8) * &fig->level;
            points = raw;
        }
        task = (struct Task *)list_add_task((void *)&gWorld->taskList, task_countdown_digits);
        task->unk12 = 0x78;
        if (points <= 9)
            task->unk12 = 0x74;
        task->unk14 = 0x3A;
        task->unk16 = to_bcd(points);
        task->timer = 0;
        gWorld->digitObj = (struct TaskNode *)task;
        owner->state = state_tally_hero_stats;
    }
}

// Level-up tally for one hero, one step per frame: counts owner->timer down, then, once the hero's
// exp reaches the next threshold, raises its level, adds the gains to the six stats in the work
// buffer (capped at 999), starts the sprite park and the digit roulette, and goes to state_slide_back.
void state_tally_hero_stats(struct ResultOwner *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        s32 partyIdx = owner->posX;
        struct BroStats *hero = &gParty->bros[partyIdx];
        u8 level = hero->level;
        const struct LevelExp *levelRec = &gLevelExpTable[partyIdx][level];
        const struct LevelExp *prevRec = levelRec - 1;
        s32 newLevel = level;
        s32 hp = *(u16 *)(gWorkBuf + 0x8E10);
        s32 bp = *(u16 *)(gWorkBuf + 0x8E12);
        s32 pow = *(u16 *)(gWorkBuf + 0x8E14);
        s32 def = *(u16 *)(gWorkBuf + 0x8E16);
        s32 speed = *(u16 *)(gWorkBuf + 0x8E18);
        s32 stache = *(u16 *)(gWorkBuf + 0x8E1A);
        u32 threshold = prevRec->exp;
        struct ResultOwner *task;
        u8 *wb;

        if (threshold <= hero->exp && (newLevel == 1 || (levelRec - 2)->exp <= threshold))
        {
            prevRec = levelRec;
            newLevel++;
            hp += prevRec->inc[0];
            bp += prevRec->inc[1];
            pow += prevRec->inc[2];
            def += prevRec->inc[5];
            speed += prevRec->inc[3];
            stache += prevRec->inc[4];
            if (hp > 999)
                hp = 999;
            if (bp > 999)
                bp = 999;
            if (pow > 999)
                pow = 999;
            if (def > 999)
                def = 999;
            if (speed > 999)
                speed = 999;
            if (stache > 999)
                stache = 999;
        }
        hero->level = newLevel;
        wb = gWorkBuf;
        *(u16 *)(wb + LEVELUP_STATS) = hp;
        *(u16 *)(wb + LEVELUP_STATS + 2) = bp;
        *(u16 *)(wb + LEVELUP_STATS + 4) = pow;
        *(u16 *)(wb + LEVELUP_STATS + 6) = def;
        *(u16 *)(wb + LEVELUP_STATS + 8) = speed;
        *(u16 *)(wb + LEVELUP_STATS + 10) = stache;
        task = (struct ResultOwner *)task_create_list_4c(state_sprite_park, gWorld->obj36C);
        task->timer = 0x46;
        if (partyIdx != 0)
            set_slot_value(0x7B, -1);
        else
            set_slot_value(0x7A, -1);
        task = (struct ResultOwner *)task_create_list_4c(state_draw_pose_digits, NULL);
        task->posX = owner->posX;
        task->fig = owner->fig;
        task->timer = 0x1E;
        owner->timer = 0x96;
        owner->state = state_slide_back;
    }
}

/* Result panel slide-out, one step per frame. While owner->timer is running it counts down; once
 * it reaches zero, the figure and the panel's three widgets move back by 3 units, the timer is
 * reset for the next step, and the owner goes to state_create_result_entries. */
void state_slide_back(struct ResultOwner *owner)
{
    u16 remaining = owner->timer;
    s16 signedTimer = owner->timer;

    if (signedTimer > 0)
    {
        owner->timer = remaining - 1;
    }
    else
    {
        struct World *world;

        owner->timer = 0x40;
        owner->fig->x += -0x300;
        world = gWorld;
        ((struct Widget *)world->marker368)->unk0 -= 3;
        ((struct Widget *)world->digitObj)->unk12 -= 3;
        world->obj36C->unk0 -= 3;
        owner->timer -= 3;
        owner->state = state_create_result_entries;
    }
}

/* Level-up results, the step that builds the stat list: slides the panel and its digits in while the timer runs,
 * then, once it's done, draws the result map and creates one display entry per stat (new value, gain since
 * before the level-up), and moves on to state_map_copy_and_list. */
void state_create_result_entries(struct ResultOwner *owner)
{
    struct Figure *fig = owner->fig;
    struct World *world;
    s32 overshoot;
    s32 i;
    s32 gain_x;
    s32 stat_x;
    s32 row_y;
    s32 row_y2;
    s32 width;

    fig->x += -0x300;
    world = gWorld;
    ((struct Widget *)world->marker368)->unk0 -= 3;
    ((struct Widget *)world->digitObj)->unk12 -= 3;
    world->obj36C->unk0 -= 3;
    gBg3HOfsShadow += 3;
    owner->timer -= 3;
    overshoot = owner->timer - 0x18;
    if (overshoot > 0)
        return;
    if (overshoot != 0)
    {
        fig->x -= overshoot << 8;
        ((struct Widget *)world->marker368)->unk0 -= overshoot;
        ((struct Widget *)world->digitObj)->unk12 -= overshoot;
        world->obj36C->unk0 -= overshoot;
        gBg3HOfsShadow += overshoot;
        owner->timer -= overshoot;
    }
    owner->timer = 0;
    gBg3HOfsShadow = 0;
    clear_map_rect(gWorld->slot4, 1, 8, 4, 0xE, 0xD);
    if (fig->anim == -1)
        copy_map_rect_add(gWorld->slot4, 1, 3, 4, 0xE, 0xD,
                          (void *)(*(u32 *)((gGlyphIndexTable[0x24] << 2) + (u32)gMapTable) + (u32)gMapTable),
                          0x8000);
    else
        copy_map_rect_add(gWorld->slot4, 1, 3, 4, 0xE, 0xD,
                          (void *)(*(u32 *)((gGlyphIndexTable[0x25] << 2) + (u32)gMapTable) + (u32)gMapTable),
                          0x8000);
    width = 0xA8;
    i = 0;
    gain_x = 0x2A;
    stat_x = 0x28;
    row_y = 0x5D;
    row_y2 = 0x20;
    for (; i < 6; i++)
    {
        gWorld->entry380[i] = create_display_entry(
            owner,
            ((struct LevelUpBuf *)gWorkBuf)->stats[i] - ((struct LevelUpBuf *)gWorkBuf)->before.list[i],
            ((struct LevelUpBuf *)gWorkBuf)->before.list[i], 0x999, row_y2, row_y, row_y, 0xC, 0xC0, stat_x,
            width, gain_x, width);
        gain_x += 0x10;
        stat_x += 0x10;
        row_y += 0xC;
        row_y2 += 0xC;
    }
    owner->timer = 0;
    owner->state = state_map_copy_and_list;
}

/* Draws a row of seven markers from the owner's position up to its sprite, while gWorld->obj278 is
 * set (otherwise the owner's state is cleared). Each marker sits at the sprite's x - 4 (9 bits) and
 * the row's y positions are spread evenly from the owner's position; the row stops 0x12 short of
 * the sprite's y, or 0xE short when the sprite's action is 4. The markers go into the OAM buffer,
 * which the owner's cursor then moves past. */
void task_draw_sprite_row(struct ResultOwner *owner)
{
    struct Sprite *sprite;
    u16 *oam;
    s32 x;
    s32 y;
    s32 rowLen;
    s32 i;

    if (gWorld->obj278 == NULL)
    {
        owner->state = NULL;
        return;
    }
    sprite = owner->sprite;
    x = (sprite->x - 4) & 0x1FF;
    rowLen = sprite->y - owner->posY - 0x12;
    if (sprite->anim == 4)
        rowLen = sprite->y - owner->posY - 0xE;
    oam = gSys.oamCur;
    for (i = 0; i < 7; i++)
    {
        y = owner->posY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(i * rowLen, 6);
        oam[0] = (y & 0xFF) | 0x8000;
        oam[1] = x;
        oam[2] = 0xB0A5;
        oam += 4;
    }
    gSys.oamCur = oam;
}

void state_hero_entry_timeline(struct ResultOwner *owner)
{
    s32 i;
    u16 *cell;
    s32 layer;
    u32 row;
    u32 *map;
    u32 next;
    u16 timer;
    s16 signedTimer;

    i = 0;
    cell = &gMapIndexCell;
    layer = 5;
    row = (u32)gMapTable;
    map = gMapTable;
    for (; i < 6; i++)
    {
        if (((struct ResultOwner *)gWorld->entry380[i]->sub)->timer == owner->timer + 1)
            copy_map_rect_add(gWorld->slot4, 0, 0xC, layer, 6, 2, (void *)(map[*cell] + row), 0x8200);
        layer += 2;
        next = row + 0x80;
        row = next;
    }
    timer = owner->timer;
    signedTimer = owner->timer;
    if (signedTimer <= 0x5B)
    {
        owner->timer = timer + 1;
        if (gSys.keys[1].pressed & 1)
        {
            owner->timer = 0x5C;
            copy_map_rect_add(
                gWorld->slot4, 0, 0xC, 5, 6, 0xC,
                (void *)(*(u32 *)((gGlyphIndexTable[0x26] << 2) + (u32)gMapTable) + (u32)gMapTable), 0x8200);
        }
    }
    else if (signedTimer == 0x5C)
    {
        sound_stop_song(0x36);
        if (gSys.keys[1].pressed & 1)
        {
            set_slot_value(0x79, -1);
            owner->timer++;
        }
    }
    else if (signedTimer <= 0xA4)
    {
        owner->timer = timer + 1;
        if (gSys.keys[1].pressed & 1)
            owner->timer = 0xA5;
    }
    else
    {
        s32 partyIdx = owner->posX;
        struct BroStats *hero = &gParty->bros[partyIdx];
        u8 *wb = gWorkBuf;
        struct ResultOwner *arrows;
        struct ResultOwner *cursor;
        struct Sprite *sprite;
        s16 rowY;
        struct ResultOwner *task;
        struct Figure *fig;

        hero->maxHpBase = *(u16 *)(wb + LEVELUP_STATS);
        hero->maxBpBase = *(u16 *)(wb + LEVELUP_STATS + 2);
        hero->powBase = *(u16 *)(wb + LEVELUP_STATS + 4);
        hero->speedBase = *(u16 *)(wb + LEVELUP_STATS + 6);
        hero->defBase = *(u16 *)(wb + LEVELUP_STATS + 8);
        hero->stacheBase = *(u16 *)(wb + LEVELUP_STATS + 10);
        arrows = (struct ResultOwner *)obj_spawn(NULL, 0x401F, (s16)obj_last_x(gWorld->focus24C) + 0x104,
                                                 (s16)obj_last_y(gWorld->focus24C) + 0xA0, 0x84, 1, 1);
        gWorld->scrollObj37C = arrows;
        ((struct SpriteBits1F *)arrows->sprite)->a = 0;
        ((struct SpriteBits1F *)arrows->sprite)->b = 0;
        ((struct SpriteBits1F *)arrows->sprite)->c = 0;
        ((struct SpriteBits1F *)arrows->sprite)->d = 0;
        ((struct ObjFlags76 *)arrows)->bit6 = 1;
        ((struct ObjFlags76 *)arrows)->mode = 3;
        gWorld->active = NULL;
        place_world_object(arrows->baseX / 0x100, arrows->baseY / 0x100,
                           0x70 - (s16)obj_last_y(gWorld->focus24C), 3, 0x7003);
        cursor = (struct ResultOwner *)gWorld->obj278;
        rowY = 0x1C;
        sprite = cursor->sprite;
        task = (struct ResultOwner *)list_add_task((struct TaskNode **)(&gWorld->taskList),
                                                   task_draw_sprite_row);
        task->posY = rowY;
        task->sprite = sprite;
        ((struct ObjFlags76 *)arrows)->mode = 3;
        fig = owner->fig;
        sound_stop_song(0x79);
        if (fig != NULL && (fig->ctrl & 6) == 2)
        {
            if (fig->anim == -1)
                fig_sprite_action_5(fig, 0x2003);
            else
                fig_sprite_action_5(fig, 0x2050);
            fig->link->flags.bits.hold = 0;
            fig->link->flags.bits.mode = 0;
        }
        owner->state = state_scroll_entry_to_focus;
        set_slot_value(0x162, -1);
    }
}

/*
 * State: slides the scroll arrows and the stat row cursor in from the right, a pixel a frame, until
 * they are at screen x 0xD0. Then puts both exactly there, starts the cursor's action 4 on row 0
 * and hands over to state_obj_anim_5_when_active.
 */
void state_scroll_entry_to_focus(struct ResultOwner *owner)
{
    struct World *world = gWorld;
    struct Scroll *arrows = world->scrollObj37C;
    struct ResultOwner *cursor = (struct ResultOwner *)world->obj278;
    s32 x;
    s32 screenX;
    s32 screenY;
    s32 screenZ;
    s32 stopX;

    x = arrows->pos10 - 0x100;
    arrows->pos10 = x;
    ((struct Scroll *)cursor)->pos10 = x;
    x = arrows->pos10;
    if (x < 0)
    {
        x += 0xFF;
    }
    screenX = x >> 8;
    screenY = 0;
    screenZ = 0;
    offset_three_words(world->focus24C, &screenX, &screenY, &screenZ, 0);
    if (screenX <= 0xD0)
    {
        /* the camera's x plus 0xD0, in 8.8 fixed point */
        stopX = (obj_last_x(gWorld->focus24C) << 16) >> 8;
        stopX += 0xD000;
        arrows->pos10 = stopX;
        ((struct Scroll *)cursor)->pos10 = stopX;
        sprite_set_action((struct Actor *)cursor, 4, 0, 0);
        gWorld->cursor342 = 0;
        owner->state = state_obj_anim_5_when_active;
    }
}

/*
 * State: picking the stat row for the level-up bonus (gWorld->pose342, rows 0-5). Up/down (with
 * key repeat) move the cursor one row, wrapping round; the scroll arrows animate while up/down
 * are held. A confirms the row: the cursor plays action 6 and state_show_hero_panel starts the
 * bonus roulette.
 */
void state_select_pose(struct ResultOwner *owner)
{
    struct ResultOwner *cursor = (struct ResultOwner *)gWorld->obj278;
    struct Scroll *arrows = gWorld->scrollObj37C;
    s32 row = gWorld->cursor342 & 0x7F;
    struct Sys *sys;
    u16 *repeatKeys;

    /* gSys + 0x3E: keys pressed this frame, + 0x40: released, + 0x42: pressed or repeating */
    sys = &gSys;
    repeatKeys = &sys->keys[1].fired;
    if (*repeatKeys & DPAD_UP)
    {
        set_slot_value(0x5F, -1);
        row--;
    }
    if (*repeatKeys & DPAD_DOWN)
    {
        set_slot_value(0x5F, -1);
        row++;
    }
    if (row < 0)
    {
        s32 x;
        s32 y;

        row = 5;
        x = cursor->baseX / 0x100;
        y = cursor->baseY / 0x100;
        set_marker_position(x, y, 0x20 - (s16)obj_last_y(gWorld->focus24C));
    }
    if (row > 5)
    {
        s32 x;
        s32 y;

        row = 0;
        x = cursor->baseX / 0x100;
        y = cursor->baseY / 0x100;
        set_marker_position(x, y, 0x70 - (s16)obj_last_y(gWorld->focus24C));
    }
    if (row != gWorld->cursor342)
    {
        s32 z;
        s32 x;
        s32 y;
        s32 cameraY;
        s32 rowY;

        /* the cursor slides to the new row, 16 pixels per row from y 0x30 */
        gWorld->cursor342 = row;
        cameraY = (s16)obj_last_y(gWorld->focus24C);
        rowY = row << 4;
        rowY += 0x30;
        z = 0xA0 - (cameraY + rowY);
        x = cursor->baseX / 0x100;
        y = cursor->baseY / 0x100;
        place_world_object(x, y, z, 5, 0x7001);
    }
    if (gSys.keys[1].pressed & DPAD_UP)
        sprite_set_action((struct Actor *)arrows, 1, 0, 0);
    else if (gSys.keys[1].pressed & DPAD_DOWN)
        sprite_set_action((struct Actor *)arrows, 2, 0, 0);
    else if (gSys.keys[1].released & (DPAD_UP | DPAD_DOWN))
        sprite_set_action((struct Actor *)arrows, 0, 0, 0);
    if (gSys.keys[1].pressed & A_BUTTON)
    {
        if (arrows->sprite8->anim != 0)
            sprite_set_action((struct Actor *)arrows, 0, 0, 0);
        sprite_set_action((struct Actor *)cursor, 6, 0, 0);
        set_slot_value(0x60, -1);
        owner->state = state_show_hero_panel;
    }
}

void hero_panel_digits(u8 *digits, u32 heroCtx, u8 *tblA, u8 *tblB, u32 pose, s32 hero)
{
    s32 table[4][20];
    s32 stats[3];
    s32 valueA;
    s32 scale;
    double fRow;
    double fScale;
    s32 row;
    s32 classScale;
    s32 adjusted;
    s32 acc;
    s32 j;
    s32 quotient;
    s32 pick;
    s32 prev;
    s32 i;
    s32 limit;
    s32 *st;

    valueA = ((u16 *)tblA)[pose];
    row = ((u16 *)tblB)[pose];
    adjusted = 0;
    memcpy(table, gStatTable, sizeof(table));

    if (hero == 0)
    {
        switch (pose)
        {
        case 0:
            classScale = 0x14C;
            scale = 0x133;
            break;
        case 1:
            classScale = scale = 0x133;
            break;
        case 2:
            classScale = scale = 0x133;
            break;
        case 3:
            classScale = scale = 0x133;
            break;
        case 4:
            classScale = scale = 0x133;
            break;
        case 5:
            classScale = scale = 0x14C;
            break;
        }
    }
    else
    {
        switch (pose)
        {
        case 0:
            classScale = 0x119;
            scale = 0x133;
            break;
        case 1:
            classScale = scale = 0x133;
            break;
        case 2:
            classScale = scale = 0x133;
            break;
        case 3:
            classScale = scale = 0x119;
            break;
        case 4:
            classScale = scale = 0x133;
            break;
        case 5:
            classScale = scale = 0x14C;
            break;
        }
    }

    st = stats;
    fRow = row;
    acc = (fRow * 0.75 * 256.0);
    fScale = (classScale * ((s32)heroCtx + row));
    st[0] = acc + (s32)(fScale * 0.25);
    st[1] = (s32)(fRow * 0.5 * 256.0) + (s32)(fScale * 0.5);
    st[2] = (s32)(fRow * 0.25 * 256.0) + (s32)(fScale * 0.75);

    for (j = 0; j < 3; j++)
    {
        if ((valueA << 8) < stats[j])
            break;
    }

    quotient = (s32)(heroCtx << 8) / 5;
    if (quotient <= 0xFF)
        quotient = 0x100;
    scale = (scale * quotient) / 256;
    if (j == 1)
        scale = (((scale - 0x100) * 2) / 3) + 0x100;
    if (j == 2)
        scale = ((scale - 0x100) / 3) + 0x100;
    if (j == 3)
        scale = 0x100;

    pick = rand_below(4, mt19937_next()) * 5;
    for (i = 0; i < 5; i++)
    {
        digits[i] = (table[j][pick + i] * scale) / 1024 + 1;
        if (digits[i] > (s32)heroCtx / 10 + 3 || digits[i] > 5)
        {
            adjusted++;
            if (digits[i] > (s32)heroCtx / 10 + 3)
                digits[i] = (s32)heroCtx / 10 + 3;
            if (digits[i] > 5)
                digits[i] = 5;
        }
    }

    prev = pick;
    pick = rand_below(4, mt19937_next()) * 5;
    if (prev == pick)
        pick = rand_below(4, mt19937_next()) * 5;
    for (i = 0; i < 5; i++)
    {
        digits[5 + i] = (table[j][pick + i] * scale) / 1024 + 1;
        if (digits[5 + i] > (s32)heroCtx / 10 + 3 || digits[5 + i] > 5)
        {
            adjusted++;
            if (digits[5 + i] > (s32)heroCtx / 10 + 3)
                digits[5 + i] = (s32)heroCtx / 10 + 3;
            if (digits[5 + i] > 5)
                digits[5 + i] = 5;
        }
    }

    if (adjusted > 3)
    {
        adjusted /= 2;
        if (adjusted > 0)
        {
            limit = (s32)heroCtx / 10 + 3;
            do
            {
                j = 0;
                do
                {
                    j++;
                    i = rand_below(10, mt19937_next());
                    if (digits[i] == 5 || digits[i] == limit)
                    {
                        digits[i] /= 2;
                        j = 100;
                    }
                } while (j <= 31);
                adjusted--;
            } while (adjusted > 0);
        }
    }
}

/*
 * Level-up state: once the stat cursor's confirm animation has finished, rolls the 10 bonus digits
 * for the chosen stat row (from the hero's level and that row's new stat and gain), plays the
 * cursor's action 7, starts the roulette sound 0x123 and lets state_digit_input_wait spin the
 * roulette.
 */
void state_show_hero_panel(struct ResultOwner *owner)
{
    struct World *world = gWorld;
    struct ResultOwner *cursor = (struct ResultOwner *)world->obj278;

    if (cursor->sprite->flags.byte & SPRITE_FLAG_ANIM_DONE)
    {
        s32 heroIdx = owner->posX;
        struct BroStats *hero = &gParty->bros[heroIdx];
        u8 *workBuf = gWorkBuf;
        u8 *bonusDigits = workBuf + HERO_PANEL_DIGITS;
        u8 level = hero->level;

        hero_panel_digits(bonusDigits, level, workBuf + LEVELUP_STATS, workBuf + LEVELUP_GAINS,
                          world->cursor342, heroIdx);
        sprite_set_action((struct Actor *)cursor, 7, 0, 0);
        owner->timer = 0;
        owner->state = state_digit_input_wait;
        set_slot_value(0x123, -1);
    }
}

/*
 * One frame of the hero panel's bonus roulette: each of the 10 digits stays for
 * framesPerDigit frames while it rolls in over the previous one. owner->timer packs
 * the frame and the digit index; owner->index holds the current digit as BCD.
 * Returns the new packed timer.
 */
u32 draw_digit_cycle(struct ResultOwner *owner, s32 framesPerDigit)
{
    u32 frame;
    s32 digit;
    u32 prevBcd;
    u32 angle;
    u32 rowY;
    u8 *digits;

    frame = owner->timer & ROULETTE_FRAME_MASK;
    digit = owner->timer >> ROULETTE_DIGIT_SHIFT;
    if (frame == 0)
    {
        digit++;
        if (digit == HERO_PANEL_DIGIT_COUNT)
        {
            digit = 0;
        }
        digits = gWorkBuf + HERO_PANEL_DIGITS;
        owner->index = to_bcd(digits[digit]);
    }
    frame++;
    if (frame == framesPerDigit)
    {
        frame = 0;
    }
    if (digit != 0)
    {
        prevBcd = to_bcd(*(gWorkBuf + digit + (HERO_PANEL_DIGITS - 1)));
    }
    else
    {
        prevBcd = to_bcd(*(gWorkBuf + (HERO_PANEL_DIGITS + HERO_PANEL_DIGIT_COUNT - 1)));
    }
    rowY = gWorld->cursor342 * 0x10 + 0x28;
    /* roll progress: 0..63 is a quarter turn of the sine table */
    angle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(frame << 6, framesPerDigit);
    draw_number_rotated(owner->index, prevBcd, number_right_edge(owner->index, 0xB8), rowY, angle);
    return frame | digit << ROULETTE_DIGIT_SHIFT;
}

/* Digit input: the digit keeps spinning (draw_digit_cycle). A locks it in and moves on to the
   next column (state_fx_step_counter); B sets the stat row cursor's action and hands over to
   state_obj_anim_5_when_active. */
void state_digit_input_wait(struct ResultOwner *owner)
{
    struct ResultOwner *cursor;

    owner->timer = draw_digit_cycle(owner, 3);
    cursor = (struct ResultOwner *)gWorld->obj278;
    if (gSys.keys[1].pressed & A_BUTTON)
    {
        owner->posY = 1;
        set_slot_value(0x60, -1);
        owner->state = state_fx_step_counter;
    }
    else if (gSys.keys[1].pressed & B_BUTTON)
    {
        sprite_set_action((struct Actor *)cursor, 6, 0, 0xB);
        cursor->sprite->animSpeed = 0xF0;
        set_slot_value(0x61, -1);
        owner->state = state_obj_anim_5_when_active;
        sound_stop_song(0x123);
    }
}

/* Draws the owner's value as digits in its row, one frame at a time. After 10 frames it spawns the
 * sprite that goes next to the digits, stops the song and moves to the free-draw state. */
void state_draw_value_step(struct ResultOwner *owner)
{
    s32 rowY = ((gWorld->cursor342 << 1) + 5) << 3;
    s32 value = owner->index;
    s32 rightEdge = number_right_edge(value, 0xB8);
    struct Sprite *sprite;

    draw_digits_c0_p11(value, rightEdge, rowY, 0);
    owner->timer++;
    if (owner->timer > 9)
    {
        sprite = (struct Sprite *)spawn_obj_by_id(0x7003, 8, 0, 1);
        sprite_entry_update(sprite);
        sprite->x = 0xB8;
        sprite->y = rowY + 0xA;
        sprite->unkE = 0;
        owner->sprite = sprite;
        owner->timer = 0;
        owner->state = state_pose_draw_free;
        sound_stop_song(0x123);
    }
}

/* Owner state for the level-up bonus: draws the points waiting in owner->index (BCD) beside
 * the stat row picked in gWorld->pose342. After ten frames it converts them to decimal, shows
 * them as a display entry next to that row, adds them to the hero's stat (capped at 999) and
 * moves on to state_entry_countdown. */
void state_add_points_to_hero(struct ResultOwner *owner)
{
    u8 statRow = gWorld->cursor342;
    s32 statRowX2 = statRow << 1;
    s32 rowSlot = (statRowX2 + 5) << 3;
    s32 points = owner->index;
    s32 rightEdge = number_right_edge(points, 0xB8);
    s32 timer;

    draw_digits_c0_p11(points, rightEdge, rowSlot, 0);
    timer = (u16)owner->timer + 1;
    owner->timer = timer;
    if ((s16)timer > 9)
    {
        u16 bcd = owner->index;
        struct DisplayEntry *entry;
        struct BroStats *hero;
        u16 statValue;
        u8 *stats;
        s32 decimal;

        owner->index = (bcd & 0xF) + ((s16)bcd >> 4) * 10;
        gWorld->entry380[statRow]->state = NULL;
        decimal = owner->index;
        stats = gWorkBuf + LEVELUP_STATS;
        statValue = *(u16 *)(stats + statRowX2);
        entry = create_display_entry(owner, decimal, statValue, 0x999, 0, 0, 0x20, 0xC,
                                     (owner->index <= 9) ? 0xBC : 0xC0, rowSlot, 0xA8, (statRow << 4) + 0x2A,
                                     0xA8);
        gWorld->entry380[statRow] = entry;
        hero = &gParty->bros[owner->posX];
        switch (gWorld->cursor342)
        {
        case 0:
            hero->maxHpBase += owner->index;
            if (hero->maxHpBase > 0x3E7)
                hero->maxHpBase = 0x3E7;
            break;
        case 1:
            hero->maxBpBase += owner->index;
            if (hero->maxBpBase > 0x3E7)
                hero->maxBpBase = 0x3E7;
            break;
        case 2:
            hero->powBase += owner->index;
            if (hero->powBase > 0x3E7)
                hero->powBase = 0x3E7;
            break;
        case 3:
            hero->speedBase += owner->index;
            if (hero->speedBase > 0x3E7)
                hero->speedBase = 0x3E7;
            break;
        case 4:
            hero->defBase += owner->index;
            if (hero->defBase > 0x3E7)
                hero->defBase = 0x3E7;
            break;
        case 5:
            hero->stacheBase += owner->index;
            if (hero->stacheBase > 0x3E7)
                hero->stacheBase = 0x3E7;
            break;
        }
        owner->timer = 1;
        owner->state = state_entry_countdown;
    }
}

static inline void fig_sprite_action(struct Figure *fig, u32 action)
{
    sprite_set_action((struct Actor *)((u8 *)fig + 8), 6, action, 0);
}

/* Owner state after the points are tallied: counts owner->timer up to 0x2C, starting song 0x79
 * (set_slot_value queues a song at a volume) at 0x20. Then stops the song, puts the figure (if
 * it is idle) back into its standing action, makes its sprite visible again and waits for the
 * object to go active (state_wait_obj_active). */
void state_entry_countdown(struct ResultOwner *owner)
{
    struct Figure *fig;

    if (owner->timer <= 0x2B)
    {
        if (owner->timer == 0x20)
            set_slot_value(0x79, -1);
        owner->timer++;
    }
    else
    {
        sound_stop_song(0x79);
        fig = owner->fig;
        if (fig != NULL && (fig->ctrl & 6) == 2)
        {
            if (fig->anim == -1)
                fig_sprite_action(fig, 0x2003);
            else
                fig_sprite_action(fig, 0x2050);
            fig->link->flags.bits.hold = 0;
            fig->link->flags.bits.mode = 0;
        }
        fig->link->flags.bits.mode = 1;
        owner->state = state_wait_obj_active;
    }
}

struct MsBits
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 rest : 3;
};

struct PoseTail
{
    u8 filler0[0xC4];
    s8 unkC4; /* aim point offset Y (pixels), as Obj.unkCC */
    s8 unkC5; /* aim point offset height, as Obj.unkCD */
};

struct CurObj
{
    u8 filler0[0xEC];
    s16 notPartyIndex; // ~index of the hero's record in gParty
};

struct Pos38
{
    u8 filler0[0x38];
    s32 x;
    s32 y;
    s32 z;
};

struct OrbitRoot
{
    u8 filler0[0x4];
    struct DrawNode *link; /* draws the root's sprite at each node of its chain */
    struct Sprite *sprite;
    struct SpriteNode head;
    u8 filler28[0x38 - 0x28];
    s32 posX;
    s32 posY;
    s32 posH;
    u8 filler44[0x9C - 0x44];
    s32 scale;
};

struct MapObj;

struct Scene;
/* gMapTable entry `id` (an offset from gMapTable), plus `frame` words */
#define MAP_TABLE_FRAME(id, frame)                                         \
    ({                                                                     \
        u32 _off = (u32)(id) << 2;                                         \
        u8 *_map = (u8 *)gMapTable;                                        \
        (u8 *)(*(u32 *)(_map + _off) + (u32)(_map + ((s32)(frame) << 2))); \
    })

extern const u32 gLangTextA[];
extern const u32 gLangTextB[];
extern const u32 *gHeroEntryTextTable[][3];

struct Actor;
/* gWorkBuf + WORK_WIPE_POINT: three s16 (x, y, size) a wipe is centred on */
#define WORK_WIPE_POINT 0x8E10

extern u8 gSceneTable0820218c[];
struct MenuTable;
struct TaskNode;

/* Level-up screen, once A is pressed: recalculates the shown hero's stats and gives its figure the new
 * level, then state_assign_figure looks for a hero with another level up. If it's the other hero, a
 * task moves this figure back (state_move_to_target) and the screen goes on to state_spawn_list_entry;
 * the same hero again goes to state_figure_jump_start. No more level ups: state_apply_hero_stats. */
void state_hero_select_confirm(struct ResultOwner *owner)
{
    struct BroStats *member;
    struct Figure *figure;
    struct ResultOwner *task;
    s32 partyIndex;

    if ((gSys.keys[1].pressed ^ A_BUTTON) & A_BUTTON)
    {
        return;
    }
    partyIndex = owner->posX;
    member = &gParty->bros[partyIndex];
    recalc_char_stats(partyIndex);
    figure = owner->fig;
    figure->level = member->level;
    state_assign_figure(owner);
    if (owner->state != state_apply_hero_stats)
    {
        if (owner->fig != figure)
        {
            task = (struct ResultOwner *)list_add_task((struct TaskNode **)(&gWorld->list4C),
                                                       state_move_to_target);
            task->fig = figure;
            display_finish(1, -1);
            gWorld->menu248->unk34 = 0x20;
            gWorld->menu248->unk4A = 0xC;
            owner->state = state_spawn_list_entry;
        }
        else
        {
            owner->state = state_figure_jump_start;
        }
    }
}

/* Draws frame 0 of the animated border strip (gMapTable entry gGlyphIndexTable[0x27], an offset
 * from gMapTable) as the 30x2-cell top (row 0) and bottom (row 18) of tilemap 1 with palette 8
 * (+0x8000), then lets state_toggle_map_tiles flip between its two frames (posX), timer from 0. */
void state_init_map_tiles(struct ResultOwner *owner)
{
    copy_map_rect_add(gWorld->slot4, 1, 0, 0, 0x1E, 2,
                      (u16 *)(*(u32 *)((gGlyphIndexTable[0x27] << 2) + (u32)gMapTable) + (u32)gMapTable),
                      0x8000);
    copy_map_rect_add(gWorld->slot4, 1, 0, 0x12, 0x1E, 2,
                      (u16 *)(*(u32 *)((gGlyphIndexTable[0x27] << 2) + (u32)gMapTable) + (u32)gMapTable),
                      0x8000);
    owner->posX = 0; /* border frame */
    owner->timer = 0;
    owner->state = state_toggle_map_tiles;
}

/* Task state for the map border: every 13 frames it swaps the border strip between its two frames
 * (owner->posX, 0 or 1) and redraws the top and bottom rows of tilemap 1 with it. */
void state_toggle_map_tiles(struct ResultOwner *owner)
{
    u16 timer = owner->timer;
    s32 ticks = timer + 1;

    owner->timer = ticks;
    if ((s16)ticks > 12)
    {
        owner->timer = 0;
        owner->posX = owner->posX ^ 1;
        copy_map_rect_add(gWorld->slot4, 1, 0, 0, 0x1E, 2,
                          (u16 *)(MAP_TABLE_FRAME(gGlyphIndexTable[0x27], owner->posX)), 0x8000);
        copy_map_rect_add(gWorld->slot4, 1, 0, 0x12, 0x1E, 2,
                          (u16 *)(MAP_TABLE_FRAME(gGlyphIndexTable[0x27], owner->posX)), 0x8000);
    }
}

/* Task state: moves the owner's figure toward its destination at 4 pixels a frame (move_step). Once
 * it is within 18 pixels it snaps onto the destination, sets all four 2-bit fields of its sprite's
 * byte 0x1F to 2 and ends the task. */
void state_move_to_target(struct ResultOwner *owner)
{
    struct Figure *obj;
    s8 *flags;
    u8 *ufl;
    s16 stepX;
    s16 stepY;
    s16 stepH;

    obj = owner->fig;
    if (move_step(&stepX, &stepY, &stepH, obj->destX - obj->x, obj->destY - obj->posY, obj->destZ - obj->z,
                  0x400) > 0x480)
    {
        obj->x += stepX;
        obj->posY += stepY;
        obj->z += stepH;
    }
    else
    {
        flags = (s8 *)&obj->link->unk1F;
        *flags = (*flags & ~0x03) | 0x02;
        flags = (s8 *)&obj->link->unk1F;
        *flags = (*flags & ~0x0C) | 0x08;
        flags = (s8 *)&obj->link->unk1F;
        *flags = (*flags & ~0x30) | 0x20;
        ufl = &obj->link->unk1F.byte;
        *ufl = (*ufl & 0x3F) | 0x80;
        obj->x = obj->destX;
        obj->posY = obj->destY;
        obj->z = obj->destZ;
        owner->state = NULL;
    }
}

/* Counts the owner's timer down; when it runs out, shows the hero's byte 0x30 as two BCD
 * digits (the tens digit only when non-zero) in VRAM tile rows 0x49/0x4A, after clearing the
 * digit tile area, and moves the owner on to state_build_hero_sprites. */
void state_draw_pose_digits(struct ResultOwner *owner)
{
    u16 timer = owner->timer;
    s32 signedTimer = owner->timer;
    u32 digits;
    u32 vramBase;
    u8 **memRoutines;
    s32 heroIdx;
    u8 *hero;

    if (signedTimer > 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        heroIdx = owner->posX;
        hero = (u8 *)gParty + heroIdx * 0x3C;
        digits = to_bcd(hero[0x30]);
        gWorld->digitObj->obj = (void *)digits;
        gWorld->digitObj->timer = 0x1E;
        memRoutines = &gMemRoutines;
        vramBase = 0x06010000;
        ((void (*)(u32, void *, u32))*memRoutines)(0, (void *)0x06017200, 0x400);
        MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(
            (u8 *)((((digits & 0xF) * 2 + 0x49) << 5) + vramBase), (u8 *)(vramBase + 0x72C0), 0x20);
        MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(
            (u8 *)((((digits & 0xF) * 2 + 0x4A) << 5) + vramBase), (u8 *)(vramBase + 0x7340), 0x20);
        digits >>= 4;
        if (digits != 0)
        {
            MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(
                (u8 *)((((digits & 0xF) * 2 + 0x49) << 5) + vramBase), (u8 *)(vramBase + 0x74A0), 0x20);
            MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(
                (u8 *)((((digits & 0xF) * 2 + 0x4A) << 5) + vramBase), (u8 *)(vramBase + 0x7520), 0x20);
        }
        owner->state = state_build_hero_sprites;
    }
}

/* Battle state that builds the hero's orbiting sprites: copies the picture for the hero (the party's
 * or a non-party one) into the map source, spawns the orbit root (0x7003) at the point of gWorld->obj24C,
 * and links 12 sprite nodes to it, the others spaced evenly on a circle 0x30 pixels out. Then it
 * hands over to state_orbit_sprites. */
void state_build_hero_sprites(struct ResultOwner *owner)
{
    struct OrbitRoot *orbit;
    struct DrawNode *orbitLink;
    struct SpriteNode *node;
    s8 *flags;
    s32 i;
    u32 angle;
    s32 x;
    s32 y;

    if ((s16)gWorld->digitObj->timer > 0)
    {
        return;
    }
    if (((struct CurObj *)owner->fig)->notPartyIndex == -1)
    {
        copy_map_rect_add(gWorld->slot4, 1, 8, 4, 0xE, 0xD,
                          (u16 *)(*(u32 *)((gGlyphIndexTable[0x24] << 2) + (u32)gMapTable) + (u32)gMapTable),
                          0x8000);
    }
    else
    {
        copy_map_rect_add(gWorld->slot4, 1, 8, 4, 0xE, 0xD,
                          (u16 *)(*(u32 *)((gGlyphIndexTable[0x25] << 2) + (u32)gMapTable) + (u32)gMapTable),
                          0x8000);
    }
    x = (s16)obj_last_x(gWorld->focus24C) + 0x78;
    y = (s16)obj_last_y(gWorld->focus24C) + 0xA0;
    orbit = (struct OrbitRoot *)obj_spawn(NULL, 0x7003, x, y, 0x50, 0, 1);
    sprite_set_action((struct Actor *)orbit, 2, 0, 0);
    flags = (s8 *)&orbit->sprite->unk1F;
    *flags &= ~0x03;
    flags = (s8 *)&orbit->sprite->unk1F;
    *flags &= ~0x0C;
    flags = (s8 *)&orbit->sprite->unk1F;
    *flags &= ~0x30;
    orbit->sprite->unk1F.byte &= 0x3F;
    orbit->scale = 0x30;
    orbit->head.x += (gCosineTable[0] / 0x40) * orbit->scale;
    orbit->head.z += (gSineTable[0] / 0x40) * orbit->scale;
    orbitLink = sprite_node_take();
    orbit->link = orbitLink;
    orbitLink->sprite = orbit->sprite;
    orbitLink->chain = &orbit->head.next;
    for (i = 1; i < 12; i++)
    {
        angle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(i << 8, 0xC);
        node = sprite_node_alloc(orbit->posX + (gCosineTable[angle & 0xFF] / 0x40) * orbit->scale,
                                 orbit->posY, orbit->posH + (gSineTable[angle & 0xFF] / 0x40) * orbit->scale);
        node->next = orbit->head.next;
        orbit->head.next = node;
    }
    gWorld->spriteChain = orbit;
    owner->state = state_orbit_sprites;
    set_slot_value(0x3E, -1);
}

/* Spreads the chain's twelve nodes on a circle around the focus object; the radius grows by 6
   per call, and at 160 the chain is released and the owner waits 0x28 frames. */
void state_orbit_sprites(struct ResultOwner *owner)
{
    struct OrbitRoot *chain;
    struct SpriteNode *node;
    s32 *scale;
    s32 i;
    u32 angle;
    s32 centerX;

    chain = gWorld->spriteChain;
    chain->scale += 6;
    for (node = &chain->head, i = 0; i < 12; i++)
    {
        angle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(i << 8, 0xC);
        scale = &chain->scale;
        centerX = ((obj_last_x(gWorld->focus24C) << 16) >> 8) + 0x7800;
        node->x = centerX + (gCosineTable[angle & 0xFF] / 0x40) * *scale;
        node->z = (gSineTable[angle & 0xFF] / 0x40) * *scale + 0x5000;
        node = node->next;
    }
    if (chain->scale > 159)
    {
        obj_release((struct Actor *)chain);
        gWorld->spriteChain = NULL;
        owner->timer = 0x28;
        owner->state = NULL;
    }
}

// Copies each hero's level, HP, BP and stats from its gParty record into its battle figure
// (an HP of 0 becomes 1), raises the pending flag 0x10 and moves on to state_menu_open_wait.
void state_apply_hero_stats(struct ResultOwner *owner)
{
    u8 *recordEnd;
    struct BroStats *member;
    struct Figure *fig;
    u16 hp;
    u16 partyHp;

    // The figure keeps ~index, so -notPartyIndex records in is the end of the hero's record.
    fig = gWorld->fig[0];
    recordEnd = (u8 *)gParty - ((struct CurObj *)fig)->notPartyIndex * 0x3C;
    member = (struct BroStats *)(recordEnd - 0x3C);
    ((struct MsBits *)&fig->ctrl)->mode = 1;
    fig->level = ((struct BroStats *)recordEnd)[-1].level;
    partyHp = member->hp;
    hp = 1;
    if (partyHp != 0)
    {
        hp = partyHp;
    }
    fig->hp = hp;
    fig->maxHp = member->maxHp;
    fig->stat106 = member->def;
    fig->stat102 = member->pow;
    fig->stat104 = member->speed;
    fig->stat108 = member->stache;
    fig->bp = member->bp;
    fig->maxBp = member->maxBp;
    fig->unk12B = ((struct BroStats *)recordEnd)[-1].gearStat[1] + 1;
    fig->unk12C = ((struct BroStats *)recordEnd)[-1].gearStat[3] + 1;
    fig->unk12D = ((struct BroStats *)recordEnd)[-1].gearStat[4] + 1;

    fig = gWorld->fig[1];
    if (fig != NULL)
    {
        recordEnd = (u8 *)gParty - ((struct CurObj *)fig)->notPartyIndex * 0x3C;
        member = (struct BroStats *)(recordEnd - 0x3C);
        ((struct MsBits *)&fig->ctrl)->mode = 1;
        fig->level = ((struct BroStats *)recordEnd)[-1].level;
        partyHp = member->hp;
        hp = 1;
        if (partyHp != 0)
        {
            hp = partyHp;
        }
        fig->hp = hp;
        fig->maxHp = member->maxHp;
        fig->stat106 = member->def;
        fig->stat102 = member->pow;
        fig->stat104 = member->speed;
        fig->stat108 = member->stache;
        fig->bp = member->bp;
        fig->maxBp = member->maxBp;
        fig->unk12B = ((struct BroStats *)recordEnd)[-1].gearStat[1] + 1;
        fig->unk12C = ((struct BroStats *)recordEnd)[-1].gearStat[3] + 1;
        fig->unk12D = ((struct BroStats *)recordEnd)[-1].gearStat[4] + 1;
    }
    set_cur_flags_pending(0x10);
    owner->timer = 1;
    owner->state = state_menu_open_wait;
}

// Waits out owner->timer, then for flag 2 of gWorld->flags2BF.byte with the menu no longer running. Then
// it either opens the menu (gWorld->unk4 is 0 and figMode2C0 bit 0x20 is clear) or, unless flag 0x20
// is set, copies each hero figure's HP and BP back into its gParty record (an HP of 0 becomes 1),
// turns the serial link off and ends the task. The counterpart of state_apply_hero_stats.
void state_menu_open_wait(struct ResultOwner *owner)
{
    s32 partyIndex;
    struct BroStats *member;

    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else if ((gWorld->flags2BF.byte & 2) != 0 &&
             (u8)display_fade_running((struct MenuTable *)gWorld->menu248) == 0)
    {
        if (gWorld->unk4 == 0 && (gWorld->figMode2C0.byte & 0x20) == 0)
        {
            menu_open_setup();
            return;
        }
        if ((gWorld->flags2BF.byte & 0x20) == 0)
        {
            slot_reset(1);
            partyIndex = ~((struct CurObj *)gWorld->fig[0])->notPartyIndex;
            member = &gParty->bros[partyIndex];
            member->hp = gWorld->slots[partyIndex + 6]->hp;
            member->bp = ((struct Figure *)gWorld->slots[partyIndex + 6])->bp;
            if (member->hp == 0)
            {
                member->hp = 1;
            }
            if (gWorld->fig[1] != NULL)
            {
                partyIndex = ~((struct CurObj *)gWorld->fig[1])->notPartyIndex;
                member = &gParty->bros[partyIndex];
                member->hp = gWorld->slots[partyIndex + 6]->hp;
                member->bp = ((struct Figure *)gWorld->slots[partyIndex + 6])->bp;
                if (member->hp == 0)
                {
                    member->hp = 1;
                }
            }
            serial_link_disable();
            owner->state = NULL;
        }
    }
}

/* Loads the three texts next_text_id cycles through (unk398) from entry `entry` of
 * gHeroEntryTextTable in the current language (0 where the entry has none), restarting the
 * cycle (state3A4) first when unk290 is set. */
void set_text_ptrs(u32 entry)
{
    if (gWorld->timerObj != NULL)
    {
        gWorld->state3A4 = 0;
    }
    gWorld->unk398[0] = gHeroEntryTextTable[entry][0] != NULL ? gHeroEntryTextTable[entry][0][gSys.lang] : 0;
    gWorld->unk398[1] = gHeroEntryTextTable[entry][1] != NULL ? gHeroEntryTextTable[entry][1][gSys.lang] : 0;
    gWorld->unk398[2] = gHeroEntryTextTable[entry][2] != NULL ? gHeroEntryTextTable[entry][2][gSys.lang] : 0;
}

/* Returns the next non-zero text of the three set_text_ptrs loaded, cycling state3A4 through
 * 0, 1, 2. The second text is a table of 8 texts per hero: it is resolved with unk3A5, taking
 * hero 1's half when the current object is party member 1 (notPartyIndex ~1), and is first swapped
 * for gLangTextB when it is gLangTextA and unk33E is at most 1. */
u32 next_text_id(void)
{
    u32 text;
    u8 index;

    do
    {
        index = gWorld->state3A4;
        text = gWorld->unk398[index];
        if (index == 2)
        {
            gWorld->state3A4 = 0;
        }
        else
        {
            gWorld->state3A4 = index + 1;
        }
    } while (text == 0);

    /* the text just taken was the second one */
    if (gWorld->state3A4 == 2)
    {
        if (gWorld->cursorB33E <= 1)
        {
            if (text == gLangTextA[gSys.lang])
            {
                text = gLangTextB[gSys.lang];
            }
        }
        if (((struct CurObj *)gWorld->active)->notPartyIndex == ~1)
        {
            text = ((u32 *)text)[gWorld->unk3A5 + 8];
        }
        else
        {
            text = ((u32 *)text)[gWorld->unk3A5];
        }
    }
    return text;
}

/* Returns 1 when the battle is idle, so a state may go on: gWorld->unk40 and unk44 are clear and
   none of the 8 slot objects has unk111 bit 0 or any of unk7E bits 3-5 set. If flags0B bit 1 is
   set, it clears it and returns 0, so the caller waits one more frame. Returns 0 otherwise. */
u8 world_list_idle(void)
{
    struct Figure **slot;
    s32 flags;
    s32 mask;
    s32 i;

    if (gWorld->unk40 != 0)
    {
        return 0;
    }
    if (gWorld->unk44 != 0)
    {
        return 0;
    }
    flags = gWorld->flags0B.byte;
    if (flags & 2)
    {
        mask = ~2;
        mask &= flags;
        gWorld->flags0B.byte = mask;
        return 0;
    }
    /* the slot table, four slots per pass */
    i = 0;
    slot = (struct Figure **)gWorld->slots;
    for (; i < 8; i += 4)
    {
        if (slot[0]->unk111 & 1)
        {
            return 0;
        }
        if (slot[0]->ctrl & 0x38)
        {
            return 0;
        }
        if (slot[1]->unk111 & 1)
        {
            return 0;
        }
        if (slot[1]->ctrl & 0x38)
        {
            return 0;
        }
        if (slot[2]->unk111 & 1)
        {
            return 0;
        }
        if (slot[2]->ctrl & 0x38)
        {
            return 0;
        }
        if (slot[3]->unk111 & 1)
        {
            return 0;
        }
        if (slot[3]->ctrl & 0x38)
        {
            return 0;
        }
        slot += 4;
    }
    return 1;
}

/* Adds amount to the status icon `icon` (values capped at 9). The icons are kept sorted; a new
 * icon goes in at its sorted place if there are fewer than 4 of them. */
void symbol_add(s32 icon, s32 amount)
{
    s32 i;
    s32 j;

    for (i = 0; i < gWorld->status.bits.count; i++)
    {
        if (((struct Work *)gWorkBuf)->statusIcons[i] > icon)
        {
            break;
        }
        if (((struct Work *)gWorkBuf)->statusIcons[i] == icon)
        {
            ((struct Work *)gWorkBuf)->statusValue[i] += amount;
            if (((struct Work *)gWorkBuf)->statusValue[i] > 9)
            {
                ((struct Work *)gWorkBuf)->statusValue[i] = 9;
            }
            return;
        }
    }
    if (gWorld->status.bits.count > 3)
    {
        return;
    }
    for (j = gWorld->status.bits.count; j > i; j--)
    {
        ((struct Work *)gWorkBuf)->statusValue[j] = ((struct Work *)gWorkBuf)->statusValue[j - 1];
        ((struct Work *)gWorkBuf)->statusIcons[j] = ((struct Work *)gWorkBuf)->statusIcons[j - 1];
    }
    ((struct Work *)gWorkBuf)->statusValue[j] = amount;
    ((struct Work *)gWorkBuf)->statusIcons[j] = icon;
    gWorld->status.bits.count++;
}

void oam_add_status_icons(void)
{
    struct Sys *sys;
    struct Sys *sys2;
    u16 *dst;
    s32 i;
    s32 count;
    u32 icon;

    sys = &gSys;
    dst = sys->oamCur;
    count = gWorld->status.bits.count;
    for (i = 0, sys2 = &gSys; i < count; i++)
    {
        switch (((struct Work *)gWorkBuf)->statusIcons[i] >> 7)
        {
        case 1:
            icon = 0xC;
            break;
        case 2:
            icon = (gRowTable + (((struct Work *)gWorkBuf)->statusIcons[i] & 0x7F))->wearers11 + 0xC;
            break;
        case 3:
            icon = (((struct Work *)gWorkBuf)->statusIcons[i] & 0x7F) + 8;
            break;
        case 4:
            icon = (gItemTable + (((struct Work *)gWorkBuf)->statusIcons[i] & 0x7F))->icon;
            break;
        }
        *dst++ = (i * 11 + 0x32) & 0xFF;
        *dst++ = 0x77;
        *dst = (icon + 0xA8) | (((icon == 5 || icon == 7 || icon == 8 || icon == 9) + 0xB) << 12);
        dst += 2;
    }
    sys2->oamCur = dst;
}

/* Marker sequence, first step: once the timer runs out and no state is busy, hero hero33F takes
 * action 0 (sprite 0x2067 or 0x2038), a new marker sprite 0x8004 appears at that hero's aim point
 * (animation mode 1), and its sound (0xFD or 0xEF) plays. After gClaimKindTable[3] frames
 * state_marker_reset follows. */
void state_marker_show(struct ResultOwner *owner)
{
    u16 timer = owner->timer;
    s32 signedTimer = owner->timer;

    if (signedTimer != 0)
    {
        owner->timer = timer - 1;
    }
    else if (!(u8)is_state_busy())
    {
        struct Figure *hero = (struct Figure *)gWorld->slots[gWorld->hero33F + 6];
        /* the hero's body, at Obj + 8 */
        struct Pos38 *pose = (struct Pos38 *)((u8 *)hero + 8);
        struct Sprite *marker;
        s32 x;
        s32 y;
        s32 groundY;
        s32 flags;
        s32 mask;

        sprite_set_action((struct Actor *)((u8 *)hero + 8), 0, gWorld->hero33F ? 0x2067 : 0x2038, 0);
        marker = (struct Sprite *)spawn_obj_by_id(0x8004, 3, 2, 0);
        owner->sprite = marker;
        sprite_entry_update(marker);
        /* positions are in 1/256 pixels; the screen y is y - z */
        x = pose->x;
        if (x < 0)
        {
            x += 0xFF;
        }
        marker->x = x >> 8;
        groundY = pose->y - pose->z;
        if (groundY < 0)
        {
            groundY += 0xFF;
        }
        y = groundY >> 8;
        marker->y = hero->aimY + y - hero->aimH;
        /* MsBits mode (bits 1-2) = 1 */
        flags = marker->flags.byte;
        mask = ~6;
        mask &= flags;
        mask |= 2;
        marker->flags.byte = mask;
        owner->timer = gClaimKindTable[3];
        owner->state = state_marker_reset;
        set_slot_value(gWorld->hero33F ? 0xFD : 0xEF, -1);
    }
}

/* Marker state: counts owner->timer down one frame at a time. At zero it detaches the sprite and plays the
   hero's marker action (1 with 0x204E when hero340 is set, else 4 with 0x2001), restarts the timer at 16
   frames and switches to state_marker_place_hero. */
void state_marker_reset(struct ResultOwner *owner)
{
    u16 timer = owner->timer;

    if (owner->timer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        obj_detach_active(owner->sprite);
        sprite_set_action((struct Actor *)((u8 *)gWorld->slots[gWorld->hero340 + 6] + 8),
                          gWorld->hero340 ? 1 : 4, gWorld->hero340 ? 0x204E : 0x2001, 0);
        owner->timer = 0x10;
        owner->state = state_marker_place_hero;
        owner->state(owner);
    }
}

/* Marker sequence: once the timer runs out, restarts the marker sprite on animation 1 and places it
 * at hero hero340's aim point (animation mode 1). Plays sound 0x29, then
 * state_marker_reset_then_text follows after gClaimKindTable[1] frames. */
void state_marker_place_hero(struct ResultOwner *owner)
{
    u16 timer = owner->timer;
    s32 signedTimer = owner->timer;

    if (signedTimer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        struct Figure *hero = (struct Figure *)gWorld->slots[gWorld->hero340 + 6];
        /* the hero's body, at Obj + 8 */
        struct Pos38 *pose = (struct Pos38 *)((u8 *)hero + 8);
        struct Sprite *marker = owner->sprite;
        s32 x;
        s32 y;
        s32 flags;
        s32 mask;

        /* signedTimer is 0 here */
        obj_load_record(marker, 1, -1, NULL, signedTimer);
        sprite_entry_update(marker);
        /* positions are in 1/256 pixels; the screen y is y - z */
        x = pose->x;
        if (x < 0)
        {
            x += 0xFF;
        }
        marker->x = x >> 8;
        y = pose->y - pose->z;
        if (y < 0)
        {
            y += 0xFF;
        }
        y >>= 8;
        marker->y = hero->aimY + y - hero->aimH;
        /* MsBits mode (bits 1-2) = 1 */
        flags = marker->flags.byte;
        mask = ~6;
        mask &= flags;
        mask |= 2;
        marker->flags.byte = mask;
        owner->timer = gClaimKindTable[1];
        owner->state = state_marker_reset_then_text;
        set_slot_value(0x29, -1);
    }
}

/* Marker sequence: once the timer runs out, plays action 1 on hero hero33F's body and turns the
   marker sprite into the text graphic for the current language (anim 6), placed at the hero's
   aim point. Plays sound 0x155 and goes straight on to state_marker_reset_then_anim with a
   0x40-frame timer. */
void state_marker_text_place(struct ResultOwner *owner)
{
    u16 timer = owner->timer;
    s32 signedTimer = owner->timer;

    if (signedTimer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        /* the hero's body, at Obj + 8 */
        struct ResultOwner *body = (struct ResultOwner *)((u8 *)gWorld->slots[gWorld->hero33F + 6] + 8);
        struct Sprite *marker = owner->sprite;
        s32 keep;
        s32 x;
        s32 y;

        sprite_set_action((struct Actor *)body, 1, 0, 0);
        body->sprite->flags.bits.mode = 1;
        switch (gSys.lang)
        {
        case 0:
            obj_setup_load(marker, 0x2088);
            break;
        case 1:
            obj_setup_load(marker, 0x20A2);
            break;
        case 2:
            obj_setup_load(marker, 0x209E);
            break;
        case 3:
            obj_setup_load(marker, 0x209A);
            break;
        case 4:
            obj_setup_load(marker, 0x20A6);
            break;
        }
        keep = -1;
        obj_load_record(marker, 6, keep, NULL, 0);
        sprite_entry_update(marker);
        x = ((struct Pos38 *)body)->x;
        if (x < 0)
        {
            x += 0xFF;
        }
        marker->x = x >> 8;
        y = ((struct Pos38 *)body)->y - ((struct Pos38 *)body)->z;
        if (y < 0)
        {
            y += 0xFF;
        }
        y >>= 8;
        marker->y = ((struct PoseTail *)body)->unkC4 + y - ((struct PoseTail *)body)->unkC5;
        marker->flags.bits.mode = 1;
        set_slot_value(0x155, keep);
        owner->timer = 0x40;
        owner->state = state_marker_reset_then_anim;
        owner->state(owner);
    }
}

/* Marker sequence: once the timer runs out, turns the marker sprite back into graphic 0x8004
 * (animation 0) and places it at hero hero340's aim point (animation mode 1). Plays sound 0x28,
 * then state_hero_anim_notify follows after gClaimKindTable[0] frames. */
void state_marker_gfx_place(struct ResultOwner *owner)
{
    u16 timer = owner->timer;
    s32 signedTimer = owner->timer;

    if (signedTimer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        struct Figure *hero = (struct Figure *)gWorld->slots[gWorld->hero340 + 6];
        /* the hero's body, at Obj + 8 */
        struct Pos38 *pose = (struct Pos38 *)((u8 *)hero + 8);
        struct Sprite *marker = owner->sprite;
        s32 x;
        s32 y;
        s32 flags;
        s32 mask;

        obj_setup_load(marker, 0x8004);
        /* signedTimer is 0 here */
        obj_load_record(marker, 0, -1, NULL, signedTimer);
        sprite_entry_update(marker);
        /* positions are in 1/256 pixels; the screen y is y - z */
        x = pose->x;
        if (x < 0)
        {
            x += 0xFF;
        }
        marker->x = x >> 8;
        y = pose->y - pose->z;
        if (y < 0)
        {
            y += 0xFF;
        }
        y >>= 8;
        marker->y = hero->aimY + y - hero->aimH;
        /* MsBits mode (bits 1-2) = 1 */
        flags = marker->flags.byte;
        mask = ~6;
        mask &= flags;
        mask |= 2;
        marker->flags.byte = mask;
        owner->timer = gClaimKindTable[0];
        owner->state = state_hero_anim_notify;
        set_slot_value(0x28, -1);
    }
}

/* Hero animation wait: counts owner->timer down to 0. Then it releases the owner's sprite,
 * sets the other hero's sprite to action 3 (0x2067 or 0x2038 by which hero is in front),
 * makes that sprite's flags 1-2 read as just bit 1, moves the owner to
 * state_hero_anim_when_active, and plays the hero's sound slot (0x102 or 0xE9). */
void state_hero_anim_notify(struct ResultOwner *owner)
{
    u16 timer = owner->timer;

    if (owner->timer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        struct ResultOwner *hero;
        s32 spriteFlags;
        s32 newFlags;

        obj_release_node(owner->sprite);
        hero = (struct ResultOwner *)((u8 *)gWorld->slots[gWorld->hero340 + 6] + 8);
        sprite_set_action((struct Actor *)hero, 3, gWorld->hero340 ? 0x2067 : 0x2038, 0);
        spriteFlags = hero->sprite->flags.byte;
        newFlags = ~6;
        newFlags &= spriteFlags;
        newFlags |= 2;
        hero->sprite->flags.byte = newFlags;
        owner->state = state_hero_anim_when_active;
        set_slot_value(gWorld->hero340 ? 0x102 : 0xE9, -1);
    }
}

/* Marker sequence, after state_hero_anim_notify: once hero hero340's action 3 has finished (sprite flag 8),
 * that hero goes back to its standing action (action 4, sprite 0x2001 for hero A; action 1, 0x204E for
 * hero B) and hero hero33F's body takes action 3 in animation mode 1. Sound 0x53 plays and
 * state_hero_sprite_check follows. */
void state_hero_anim_when_active(struct ResultOwner *owner)
{
    u8 heroIndex;
    struct ResultOwner *body;

    heroIndex = gWorld->hero340;
    body = (struct ResultOwner *)((u8 *)gWorld->slots[heroIndex + 6] + 8);
    if ((body->sprite->flags.byte & 8) != 0)
    {
        sprite_set_action((struct Actor *)body, gWorld->hero340 ? 1 : 4, gWorld->hero340 ? 0x204E : 0x2001,
                          0);
        body = (struct ResultOwner *)((u8 *)gWorld->slots[gWorld->hero33F + 6] + 8);
        sprite_set_action((struct Actor *)body, 3, 0, 0);
        body->sprite->flags.bits.mode = 1;
        owner->state = state_hero_sprite_check;
        set_slot_value(0x53, -1);
    }
}

/* Waits out the owner's timer, then stops both heroes' animations (sprite action -1 on each hero's
   body, looked up through the hero's list slot) and clears bit 0 of flags0B. The owner then moves
   on to state_check_slots. */
void state_heroes_anim_stop(struct ResultOwner *owner)
{
    u16 timer = owner->timer;

    if (owner->timer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        s32 flags;
        s32 mask;

        sprite_set_action((struct Actor *)((u8 *)gWorld->slots[gWorld->hero33F + 6] + 8), -1, -1, 0);
        sprite_set_action((struct Actor *)((u8 *)gWorld->slots[gWorld->hero340 + 6] + 8), -1, -1, 0);
        flags = gWorld->flags0B.byte;
        mask = ~1;
        mask &= flags;
        gWorld->flags0B.byte = mask;
        owner->state = (void (*)(struct ResultOwner *))state_check_slots;
    }
}

static inline struct Menu *menu_root(void)
{
    return gWorld->menu248;
}

/* Owner state: after owner->timer runs out and nothing else is busy, refreshes the 8 entries of
 * the menu (menu248), spawns the menu sprite 0x7009 (in the current language) above the screen at
 * x 0x78, starts display effect 4 (level 0x40) on every palette except the ones the heroes'
 * figures and the menu sprite use (their unk14 masks), sets the mark callbacks and waits 16
 * frames in state_wait_menu_clear. */
void state_menu_build(struct ResultOwner *owner)
{
    u16 timer = owner->timer;
    s32 signedTimer = owner->timer;
    s32 i;
    s32 entry;
    struct Sprite *menu;
    u32 heroMask;
    u32 menuMask;
    s32 objMask;
    u32 bgMask;

    if (signedTimer != 0)
    {
        owner->timer = timer - 1;
    }
    else if (!(u8)is_state_busy())
    {
        i = 0;
        do
        {
            menu_entry_refresh((struct MenuTable *)menu_root(), i, 0);
            entry = i + 1;
            menu_entry_refresh((struct MenuTable *)menu_root(), entry, 0);
            entry = i + 2;
            menu_entry_refresh((struct MenuTable *)menu_root(), entry, 0);
            entry = i + 3;
            menu_entry_refresh((struct MenuTable *)menu_root(), entry, 0);
            i += 4;
            if (i > 7)
            {
                break;
            }
        } while (1);

        menu = (struct Sprite *)spawn_obj_by_id(0x7009, gSys.lang, 0, 1);
        gWorld->marker368 = (u8 *)menu;
        sprite_entry_update(menu);
        menu->x = 0x78;
        menu->y = 0xFFF0; /* -16: just above the screen, state_menu_slide_in brings it down */
        menu->unkE = 0;
        menu->flags.bits.hold = 1;
        bgMask = 0xFFFF;
        heroMask = gWorld->fig[0]->link->slotMask;
        menuMask = menu->slotMask;
        if (gWorld->fig[1] != NULL)
        {
            objMask = ~(gWorld->fig[1]->link->slotMask | heroMask | menuMask);
        }
        else
        {
            objMask = ~(heroMask | menuMask);
        }
        draw_sprite_block(4, 0, 0x40, bgMask, (u16)objMask);
        set_mark_callbacks();
        owner->timer = 0x10;
        owner->state = state_wait_menu_clear;
    }
}

/* Owner state: counts the owner's timer down, then slides the menu (placed at y -16) down 16 pixels
   a frame. Once it passes y 0x5F it is pinned at 0x60, its b4 bit is cleared and mode set to 1, the
   owner waits 0x60 frames, and it moves on to state_menu_alloc_scene (switch 0x8B is set). */
void state_menu_slide_in(struct ResultOwner *owner)
{
    u16 timer = owner->timer;
    s32 signedTimer = owner->timer;

    if (signedTimer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        struct Sprite *menu = (struct Sprite *)gWorld->marker368;
        s32 newY;

        newY = *(u16 *)&menu->y + 0x10;
        *&menu->y = newY;
        if ((s16)newY > 0x5F)
        {
            menu->y = 0x60;
            menu->flags.bits.hold = 0;
            menu->flags.bits.mode = 1;
            owner->timer = 0x60;
            owner->state = state_menu_alloc_scene;
            set_slot_value(0x8B, -1);
        }
    }
}

/* Owner state: once owner->timer runs out, starts a 360-frame screen wipe (shape 15) centred
 * 8 pixels above the leading hero's figure (the second one when it exists and figMode2C0 bit 2
 * is set) that calls menu_init_clear when it ends, then moves on to state_menu_clear_vram. */
void state_menu_alloc_scene(struct ResultOwner *owner)
{
    u16 timer = owner->timer;
    s32 signedTimer = owner->timer;

    if (signedTimer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        struct World *world = gWorld;
        u32 heroIdx;
        struct Figure *hero;
        struct Pos38 *pose;
        u8 *work;
        void *task;
        s32 screenX;
        s32 screenY;
        s32 height;
        u8 second;

        heroIdx = 0;
        if (world->fig[1] != NULL)
        {
            second = world->figMode2C0.byte & 4;
            heroIdx = second != 0;
        }
        hero = world->fig[heroIdx];
        pose = (struct Pos38 *)((u8 *)hero + 8);
        work = gWorkBuf;
        screenX = pose->x;
        if (screenX < 0)
        {
            screenX += 0xFF;
        }
        screenX >>= 8;
        *(s16 *)(work + WORK_WIPE_POINT) = screenX;
        height = pose->y - pose->z;
        if (height < 0)
        {
            height += 0xFF;
        }
        screenY = height >> 8;
        screenY -= 8;
        *(s16 *)(work + WORK_WIPE_POINT + 2) = screenY;
        *(s16 *)(work + WORK_WIPE_POINT + 4) = 0xF0;
        task = heap_alloc2(0x44, 0, gSceneTable0820218c, 0);
        world->scene = (struct Scene *)spawn_kind_sprite(task, 7, gSceneTable0820218c, 15, 360,
                                                         (u32)(gWorkBuf + WORK_WIPE_POINT), signedTimer, 0x37,
                                                         (void (*)(u32))menu_init_clear);
        owner->state = state_menu_clear_vram;
    }
}

struct SavedList
{
    u8 filler0[4];
    void *unk4;
    void *unk8;
};

struct Link2
{
    u8 filler0[0x14];
    u16 unk14;
};

struct Cand
{
    u8 filler0[0x10];
    struct Link2 *link;
};

struct Pos
{
    u8 filler0[0x18];
    s32 x;
    s32 y;
    s32 z;
};

struct Callback
{
    u8 filler0[0x4C];
    void (*fn)(void *);
};

struct Chance
{
    u8 filler0[0x28];
    u16 unk28;
    u16 unk2A;
};

/* Menu scroll, middle phase: the scene keeps scrolling, each frame faster (scrollStep grows by 0x19),
 * until the timer runs out; then it plays the scroll sound and moves on to state_menu_scroll_begin. */
void state_menu_scroll_wait(struct ResultOwner *owner)
{
    struct World *world = gWorld;
    u16 *scrollPos = &world->scene->pos40.scroll;
    s32 scrollBase = *scrollPos - 1;
    s32 pixels = owner->scrollStep;

    if (pixels < 0)
    {
        pixels += 0xFF;
    }
    pixels >>= 8;
    *scrollPos = scrollBase - pixels;
    owner->scrollStep += 0x19;
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        set_slot_value((world->figMode2C0.byte & 4) ? 0xFA : 0xE8, -1);
        owner->timer = 0x28;
        owner->state = state_menu_scroll_begin;
    }
}

/* Clears both palette shadows and marks every palette dirty (gSys[0] is objPalDirty, gSys[1] bgPalDirty),
   clears the menu's unk44 flag, and starts the timer task that finishes the menu clear. */
void menu_init_clear(void)
{
    gWorld->menu248->unk44 = 0;
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, gBgPaletteShadow, 0x200);
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, gObjPaletteShadow, 0x200);
    gSys.objPalDirty = 0xFFFF;
    gSys.bgPalDirty = 0xFFFF;
    task_create_list_4c(state_clear_menu_flag_and_end, NULL)->timer = 0x20;
}

/* Counts the owner's timer down; when it runs out, clears the world's menu flag and ends the state. */
void state_clear_menu_flag_and_end(struct ResultOwner *owner)
{
    u16 timer = owner->timer;
    s16 signedTimer = owner->timer;

    if (signedTimer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        struct World *world = gWorld;
        s32 flags = world->flags2BF.byte;
        s32 mask = ~0x20;

        mask &= flags;
        world->flags2BF.byte = mask;
        owner->state = NULL;
    }
}

/* Menu state that brakes the scene scroll: each frame it moves the scroll down by 1 plus the owner's
 * scrollStep (8.8 fixed point) and adds 25 to scrollStep. Once the scroll is at or below zero it is
 * pinned to 0 and the owner's state is cleared. */
void state_menu_scroll_stop(struct ResultOwner *owner)
{
    struct World *world = gWorld;
    union ScenePos *pos = &world->scene->pos40;
    s32 scrollBase = pos->scroll - 1;
    s32 pixels = owner->scrollStep;

    if (pixels < 0)
    {
        pixels += 0xFF;
    }
    pixels >>= 8;
    pos->scroll = scrollBase - pixels;
    owner->scrollStep += 0x19;
    pos = &world->scene->pos40;
    if ((s16)pos->scroll <= 0)
    {
        pos->scroll = 0;
        owner->state = NULL;
    }
}

/* Menu scroll, first phase: while the owner's timer runs, moves the scene scroll one step per frame
 * and counts the timer down. When it reaches zero, clears the scroll step and moves on to state_menu_scroll_stop. */
void state_menu_scroll_begin(struct ResultOwner *owner)
{
    s32 timer = owner->timer;

    if (timer != 0)
    {
        gWorld->scene->pos40.scroll++;
        owner->timer--;
    }
    else
    {
        owner->scrollStep = timer;
        owner->state = state_menu_scroll_stop;
    }
}

/* Menu state: sets bit 0 of the BG2CNT shadow, clears the shadow word at 0x0200001E and the
   register it feeds, fills 0x20 words at VRAM 0x06008000 with 0x11111111, then waits 0x40
   frames in state_menu_scroll_wait with the scroll step reset. */
void state_menu_clear_vram(struct ResultOwner *owner)
{
    vu16 *bg = &gBg2CntShadow;

    *bg |= 1;
    bg += 8;
    gBg3VOfsShadow = 0;
    *bg = gBg3VOfsShadow;
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0x11111111, (void *)0x06008000, 0x20);
    owner->timer = 0x40;
    owner->scrollStep = 0;
    owner->state = state_menu_scroll_wait;
}

/* Menu-open state: counts the owner's timer down, then once both of the world's pending fields (unk27C,
 * unk280) are clear it pauses the display, sets a 0x20-frame timer and moves on to state_menu_slide_in. */
void state_wait_menu_clear(struct ResultOwner *owner)
{
    u16 timer = owner->timer;

    if (owner->timer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        struct World *world = gWorld;

        if (((u32)world->marks[0] | (u32)world->marks[1]) == 0)
        {
            display_pause();
            owner->timer = 0x20;
            owner->state = state_menu_slide_in;
        }
    }
}

/* Opens the menu: sets bit 5 on the figure and sprite mode fields of the world, loads the menu
   sprite's code, fills its 0x500-byte VRAM block and starts state_menu_build as a task. */
void menu_open_setup(void)
{
    struct World *world = gWorld;

    ((struct SpriteModeBits *)&world->figMode2C0)->bit5 = 1;
    ((struct SpriteModeBits *)&world->flags2BF)->bit5 = 1;
    ensure_code_entry(0x7009);
    alloc_code_entry(0x7009);
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0x80008000, (void *)0x0600F800, 0x500);
    task_create_list_4c(state_menu_build, NULL)->timer = 0;
}

/* Marker sequence, first step for the marker hero (hero33F: 0 = A, 1 = B): waits until that hero's sprite
   reports flag 8, then sets a timer of 8 and hands over to state_heroes_anim_stop. */
void state_hero_sprite_check(struct ResultOwner *owner)
{
    struct ActorPart *hero = gWorld->slots[gWorld->hero33F + 6];

    if (hero->body.sprite->flags.byte & 8)
    {
        owner->timer = 8;
        owner->state = state_heroes_anim_stop;
        owner->state(owner);
    }
}

/* Marker sequence, final step for the marker hero (hero33F: 0 = A, 1 = B): counts the timer down, then
   once it runs out plays action 2 on that hero's body, restarts the timer, hands over to
   state_marker_gfx_place and plays the hero's sound (0xF3 for A, 0x103 for B). */
void state_hero_anim_then_notify(struct ResultOwner *owner)
{
    u16 timer = owner->timer;

    if (owner->timer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        sprite_set_action(&gWorld->slots[gWorld->hero33F + 6]->body, 2, 0, 0);
        owner->timer = 0x20;
        owner->state = state_marker_gfx_place;
        owner->state(owner);
        set_slot_value(gWorld->hero33F ? 0x103 : 0xF3, -1);
    }
}

/* Counts the owner's timer down. When it runs out, detaches the owner's sprite, restarts the timer at
 * 0x20 and moves on to state_hero_anim_then_notify, which runs at once. */
void state_marker_reset_then_anim(struct ResultOwner *owner)
{
    u16 timer = owner->timer;

    if (owner->timer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        obj_detach_active(owner->sprite);
        owner->timer = 0x20;
        owner->state = state_hero_anim_then_notify;
        owner->state(owner);
    }
}

/* Counts the owner's timer down; when it runs out, detaches the owner's sprite, sets the timer to 16 and
   runs state_marker_text_place. */
void state_marker_reset_then_text(struct ResultOwner *owner)
{
    u16 timer = owner->timer;

    if (owner->timer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        obj_detach_active(owner->sprite);
        owner->timer = 0x10;
        owner->state = state_marker_text_place;
        owner->state(owner);
    }
}

/* Loads the marker's graphics (codes 0x2038, 0x2067 and the standing sprite of the active brother: 0x204E
   when gWorld->unk340 is set, else hero A's 0x2001), then shows the marker after 4 frames. */
void state_queue_texts(struct ResultOwner *owner)
{
    s32 standingCode;

    ensure_code_entry(0x2038);
    ensure_code_entry(0x2067);
    standingCode = gWorld->hero340 ? 0x204E : 0x2001;
    ensure_code_entry(standingCode);
    alloc_code_entry(0x2038);
    alloc_code_entry(0x2067);
    alloc_code_entry(gWorld->hero340 ? 0x204E : 0x2001);
    owner->timer = 4;
    owner->state = state_marker_show;
    owner->state(owner);
}

/* Adds one symbol 0x200 to the player. A random roll out of 100 picks its rarity: kind 1 for most rolls,
 * kind 2 above 0x5B and kind 3 above 0x61. */
void add_random_symbol_200(void)
{
    s32 roll = rand_below(100, mt19937_next());
    s32 tier;

    tier = roll >= 0;
    if (roll > 0x5B)
    {
        tier++;
    }
    if (roll > 0x61)
    {
        tier++;
    }
    symbol_add(0x200, tier);
}

/* Adds the symbol of a battle part to the player's symbols, with a chance: a sure drop (sure != 0) always
 * adds the symbol in unk28, otherwise the symbol in unk2A is added when a roll of 0-30 falls under its
 * 5-bit chance plus bonus. The symbol id is the value's top 11 bits. */
void chance_add_symbol(struct Chance *chance, s32 bonus, s32 sure)
{
    u32 value;

    if (chance == NULL)
    {
        return;
    }
    if (sure == 0)
    {
        u32 bits = ((u8 *)chance)[0x2A];
        s32 chanceRoll = ((bits << 27) >> 27) + bonus;

        if (chanceRoll <= rand_below(0x1F, mt19937_next()))
        {
            return;
        }
        value = chance->unk2A;
    }
    else
    {
        value = chance->unk28;
    }
    value >>= 5;
    if (value != 0)
    {
        symbol_add(value, 1);
    }
}

/* Copies the owner's block mode into the world's mode byte, then refreshes the slot markers. */
void copy_obj_mode_to_world(struct ResultOwner *owner)
{
    gWorld->stateByte = owner->block->mode;
    update_slot_markers();
}

/* Stores the world's new game mode (mode3A5) and sets flags0B bit 6 (0x40) to flag the change. */
void set_world_mode_byte(u8 mode)
{
    s32 flags;

    gWorld->unk3A5 = mode;
    flags = gWorld->flags0B.byte;
    gWorld->flags0B.byte = flags | 0x40;
}

/* Counts the owner's timer down; once it runs out, parks the owner's sprite at screen (0x78, 0x40),
 * clears its bit 4 and bits 1-2, sets bit 1 of its flags, and returns the owner to state 0. */
void state_sprite_park(struct ResultOwner *owner)
{
    struct Sprite *sprite = owner->sprite;
    u16 timer = owner->timer;
    s16 signedTimer = owner->timer;

    if (signedTimer > 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        s32 spriteFlags = sprite->flags.byte;
        s32 mask = ~0x10;

        mask &= spriteFlags;
        sprite->x = 0x78;
        sprite->y = 0x40;
        mask &= ~6;
        sprite->flags.byte = mask | 2;
        owner->state = NULL;
    }
}

/* Waits for the target object's sprite to finish its animation (flags bit 0x08). Then the owner moves on
   to state_hero_select_confirm. */
void state_wait_obj_active(struct ResultOwner *owner)
{
    if (owner->fig->link->flags.byte & 8)
    {
        owner->state = state_hero_select_confirm;
    }
}

/* Draws the owner's number, right-aligned at x 0xB8 on the level-up stat row (gWorld->pose342,
 * 16 px rows, offset 0x28). When the sprite's flag 8 is set, releases the sprite and moves on to
 * state_cursor_anim_step. */
void state_pose_draw_free(struct ResultOwner *owner)
{
    s32 rowY = (gWorld->cursor342 << 4) + 0x28;
    s32 number = owner->index;
    s32 rightX = number_right_edge(number, 0xB8);

    draw_digits_c0_p11(number, rightX, rowY, 0);
    if (owner->sprite->flags.byte & 8)
    {
        obj_release_node(owner->sprite);
        owner->timer = 0;
        owner->state = state_cursor_anim_step;
    }
}

/* Digit entry for one column: the digit keeps spinning (draw_digit_cycle, with posY * 3 frames per
   digit). When the cycle's low 11 bits are zero the column is locked in and posY moves on to the next
   column; after column 7 the state goes on to state_draw_value_step. */
void state_fx_step_counter(struct ResultOwner *owner)
{
    u16 old;
    u32 cycle = draw_digit_cycle(owner, owner->posY * 3);
    u32 masked;

    owner->timer = cycle;
    masked = cycle & 0x7FF;
    if (masked == 0)
    {
        old = owner->posY;
        owner->posY = old + 1;
        if ((s16)old > 7)
        {
            owner->timer = masked;
            owner->state = state_draw_value_step;
        }
    }
}

/* Once the stat row cursor (gWorld->obj278) has its sprite's flag 0x08 set, plays its action 5, sets
 * the sprite's unk20 to 0x10 and moves owner on to state_select_pose. */
void state_obj_anim_5_when_active(struct ResultOwner *owner)
{
    struct ResultOwner *cursor = (struct ResultOwner *)gWorld->obj278;

    if (cursor->sprite->flags.byte & 8)
    {
        sprite_set_action((struct Actor *)cursor, 5, 0, 0);
        cursor->sprite->animSpeed = 0x10;
        owner->state = state_select_pose;
    }
}

// Clears the BG3 scroll shadow (gBg3HOfsShadow: the x, y scroll the map is drawn at), copies the
// map's frame tile rows into the map source, adds the list task state_init_map_tiles, then moves
// on to state_hero_entry_timeline and starts the song-slot 0x36 cue.
void state_map_copy_and_list(struct ResultOwner *owner)
{
    void *mapSrc;

    gBg3HOfsShadow = 0;
    mapSrc = gWorld->slot4;
    copy_map_rect_add(mapSrc, 0, 0xC, 5, 6, 0xC,
                      (void *)(*(u32 *)((gGlyphIndexTable[0x26] << 2) + (u32)gMapTable) + (u32)gMapTable),
                      0x9200);
    gWorld->listOut = list_add_task((struct TaskNode **)(&gWorld->list4C), state_init_map_tiles);
    owner->state = state_hero_entry_timeline;
    set_slot_value(0x36, -1);
}

// State handler: draws the owner's index as a number, left-aligned 8 pixels right of and 8 pixels above
// the owner's position.
void draw_obj_at_xy(struct ResultOwner *owner)
{
    draw_digits_49_p11(owner->index, owner->posX + 8, owner->posY - 8, 0);
}

/* Once the world is free, adds a list task (state_wait_result_then_close) that waits for the result,
   copies the figure's X position and target into it, and moves the figure on to state_figure_jump_start. */
void state_spawn_list_entry(struct ResultOwner *owner)
{
    if (!(u8)is_state_busy())
    {
        struct ResultOwner *entry = (struct ResultOwner *)list_add_task((struct TaskNode **)(&gWorld->list4C),
                                                                        state_wait_result_then_close);

        s32 posX = owner->posX;

        entry->posX = posX;
        entry->fig = owner->fig;
        owner->state = state_figure_jump_start;
    }
}

/* Draws the owner's target value as hex digits at its position. Bit 12 of the timer (set) right-aligns the
 * digits to the number's right edge. */
void draw_entry_flags(struct ResultOwner *owner)
{
    void *value = owner->fig;
    s32 x = owner->posX;
    s32 y = owner->posY;
    u16 timer = owner->timer;

    draw_digits_49_p11((s32)value, x, y, ((s16)timer >> 12) & 1);
}

/* Counts the owner's timer down. When it runs out and the world is free ((u8)is_state_busy() is 0), spawns the
   record object 0x7002, loads its record 0, pauses the display and moves on to state_heroes_walk_to_end. */
void state_load_record_when_free(struct ResultOwner *owner)
{
    u16 timer = owner->timer;

    if (owner->timer > 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        u8 busy = is_state_busy();

        if (busy == 0)
        {
            void *obj = spawn_obj_by_id(0x7002, 0, 0, 0);

            obj_load_record(obj, 0, -1, NULL, busy);
            display_pause();
            owner->state = (void (*)(struct ResultOwner *))state_heroes_walk_to_end;
        }
    }
}

/* Battle state: sets the old effect's mode (flags5 bits 0-1) to 1, clears bit 6 of the flags
   byte at +0x122 of all 8 slot objects, goes on to state_wait_free_then_2199, marks flag
   0x20000000 pending and loads the fixed label entries. */
void state_clear_hero_flags(struct ResultOwner *owner)
{
    struct Effect *effect = gWorld->oldEffect;
    s32 flags = effect->flags5;
    s32 mask = ~3;
    s32 i;

    mask &= flags;
    flags = mask | 1;
    effect->flags5 = flags;
    for (i = 0; i < 8; i++)
    {
        u8 *slotFlags = (u8 *)gWorld->slots[i] + 0x122;

        *(s8 *)slotFlags &= ~0x40;
    }
    owner->state = state_wait_free_then_2199;
    set_cur_flags_pending(0x20000000);
    draw_fixed_labels();
}

/* Sets the old effect's mode to 2 (the low two bits of flags5), moves the owner on to state_apply_hero_stats
   and requests the 0x200000 update. */
void state_effect_mode_2(struct ResultOwner *owner)
{
    struct Effect *effect = gWorld->oldEffect;
    s32 flags = effect->flags5;
    s32 mask = ~3;

    mask &= flags;
    flags = mask | 2;
    effect->flags5 = flags;
    owner->state = state_apply_hero_stats;
    set_cur_flags_pending(0x200000);
}

/* Ends the current effect: clears its low two flag bits, releases the slot objects and mark callbacks,
 * starts song 0xB on slot 1, then moves the owner on to the result-effects state. */
void state_effect_release(struct ResultOwner *owner)
{
    struct Effect *effect = gWorld->oldEffect;
    s32 flags = effect->flags5;
    s32 mask = ~3;

    mask &= flags;
    effect->flags5 = mask;
    set_mark_callbacks();
    release_slot_objects();
    set_slot_target(1, 0xB, -1);
    owner->state = (void (*)(struct ResultOwner *))state_play_result_effects;
    set_cur_flags_pending(0x400000);
}

/* Waits until the world's object list is idle and bit 2 of flags2BF is clear. Then, if the menu is in mode 2, it clears
 * both mark states, and it moves the owner on to world_objects_tick. */
void state_wait_menu_ready(struct ResultOwner *owner)
{
    if (world_list_idle())
    {
        struct World *world = gWorld;

        if ((world->flags2BF.byte & 4) == 0)
        {
            if (world->mode346 == 2)
            {
                set_mark_state(0, 0);
                set_mark_state(1, 0);
            }
            owner->state = (void (*)(struct ResultOwner *))world_objects_tick;
        }
    }
}

/* Counts the owner's timer down one step; once it has run out and no state is busy, refreshes the slot
 * markers and moves on to state_update_hero_markers. */
void state_countdown_then_clear(struct ResultOwner *owner)
{
    s32 timer = (u16)owner->timer - 1;

    owner->timer = timer;
    if ((s16)timer <= 0)
    {
        if (!(u8)is_state_busy())
        {
            update_slot_markers();
            owner->state = (void (*)(struct ResultOwner *))state_update_hero_markers;
        }
    }
}

/* Once no task is pending on the world (task310 is clear), runs the sequence for the current object
 * (at curObj + 8), hands the owner back to world_mode_step and sets flags 4. */
void state_active_obj_release(struct ResultOwner *owner)
{
    struct World *world = gWorld;

    if (world->statusObj == NULL)
    {
        u8 *curObj = world->active;

        noop_stub_080826AC();
        run_sequence_of_obj_b((struct Actor *)(curObj + 8));
        owner->state = (void (*)(struct ResultOwner *))world_mode_step;
        set_cur_flags_both(4);
    }
}

/* Waits until the game is not busy and flags0B bit 2 is clear. Then it starts the pair at curObj + 8,
   takes one from the item count in unk349 and clears that slot to 0xFF (none), and moves to
   state_update_hero_markers with flag 8 set. */
void state_obj_release_when_free(struct ResultOwner *owner)
{
    if (!(u8)is_state_busy())
    {
        if ((gWorld->flags0B.byte & 4) == 0)
        {
            pair_begin((struct Actor *)(gWorld->active + 8));
            change_item_count(gWorld->item349, -1);
            gWorld->item349 = 0xFF;
            owner->state = (void (*)(struct ResultOwner *))state_update_hero_markers;
            set_cur_flags(8);
        }
    }
}

/* Once no task is pending on the world, loads the sprite tables for the
 * current item and moves the object to state_obj_release_when_free. */
void state_stop_menu_obj(struct ResultOwner *owner)
{
    struct World *world = gWorld;

    if (world->statusObj == NULL)
    {
        sprite_load_tables(world->item349);
        owner->state = state_obj_release_when_free;
        set_cur_flags_both(4);
    }
}

/* Frees the saved list the menu owner was holding: releases its sprite nodes (if any) and its node,
   then goes back to the state saved in gWorkBuf. */
void state_free_saved_list(struct ResultOwner *owner)
{
    void **slot = (void **)&gWorld->node364;
    struct SpriteNode *node = ((struct SavedList *)*slot)->unk8;

    while (node != NULL)
        node = sprite_node_release(node);
    obj_release_node(((struct SavedList *)*slot)->unk4);
    ((struct SavedList *)*slot)->unk4 = NULL;
    *slot = NULL;
    owner->state = ((struct Work *)gWorkBuf)->savedState;
}

/* Opens the menu from the active state, once the game is no longer busy: the owner waits for the menu
 * to be ready (state_wait_menu_ready), the current object's flags 0x100 are set, the menu entry part of
 * the current object is reset, and bit 2 of flags2BF is set. */
void state_menu_open_active(struct ResultOwner *owner)
{
    if (!(u8)is_state_busy())
    {
        s32 flags;

        owner->state = state_wait_menu_ready;
        set_cur_flags_both(0x100);
        reset_entry_part((struct OwnerObj *)gWorld->cur, gWorld->active[0xF4],
                         *(u32 *)(gWorld->active + 0xE8));
        flags = gWorld->flags2BF.byte;
        gWorld->flags2BF.byte = flags | 4;
    }
}

/* Steps the figure picked by figMode2C0's low bit until its motion is done; then sets that figure to
   action 4, the figure selected by figMode2C0 bit 2 to action 9, and hands the owner over to figure_sync_step. */
void state_show_figs(struct ResultOwner *owner)
{
    struct World *world = gWorld;
    u32 figSide = ((u32)world->figMode2C0.byte << 29) >> 31;
    s32 movingIdx = 1;
    struct ResultOwner *moving;

    movingIdx ^= figSide;
    moving = (struct ResultOwner *)((u8 *)world->fig[movingIdx] + 8);
    if (step_motion((struct Actor *)moving) == 0)
    {
        struct ResultOwner *selected;
        u32 figMode = gWorld->figMode2C0.byte;
        s32 selOffset = 4;
        u8 *figs;

        selOffset &= figMode;
        figs = (u8 *)gWorld + 0x80;
        selected = (struct ResultOwner *)((u8 *)*(struct Figure **)(figs + selOffset) + 8);
        sprite_set_action((struct Actor *)moving, 4, 0, 0);
        sprite_set_action((struct Actor *)selected, 9, 0, 0);
        owner->state = (void (*)(struct ResultOwner *))figure_sync_step;
    }
}

/* Waits until the figure that figMode2C0 bit 2 does not pick has its sprite flag bit 3 set; then hands the owner
 * over to state_camera. */
void state_fig_active_call(struct ResultOwner *owner)
{
    struct World *world = gWorld;
    u32 figSide = ((u32)world->figMode2C0.byte << 29) >> 31;
    s32 figIndex = 1;
    struct Figure *fig;

    figIndex ^= figSide;
    fig = world->fig[figIndex];
    if (fig->link->flags.byte & 8)
    {
        owner->state = (void (*)(struct ResultOwner *))state_camera;
        owner->state(owner);
    }
}

/* Runs the current object's callback (its fn at +0x4C) if it has one. Otherwise the owner goes back
   to the state saved in gWorkBuf->savedState and runs that. */
void state_call_active_callback(struct ResultOwner *owner)
{
    struct Callback *obj = (struct Callback *)(gWorld->active + 8);

    if (obj->fn != NULL)
    {
        obj->fn(obj);
    }
    else
    {
        owner->state = ((struct Work *)gWorkBuf)->savedState;
        owner->state(owner);
    }
}

/* Unless the current object's flag byte (0x122) has bit 5 (0x20) set, switches the owner to the
   state saved in the work buffer and runs it once right away. */
void state_call_saved_if_flag(struct ResultOwner *owner)
{
    u8 *curFlags = gWorld->active + 0x122;

    if ((*curFlags & 0x20) == 0)
    {
        owner->state = ((struct Work *)gWorkBuf)->savedState;
        owner->state(owner);
    }
}

/* Waiting for the current object to settle: a pending flag (bit 1 of flags0B) is cleared first. Then, while the
 * object's timer at +0xF6 runs, the owner goes on to state_update_bits once its bits 0x38 (+0x7E) are clear.
 * When the timer is 0 and no state is busy, it chooses the hero. */
void state_obj_wait_then_select(struct ResultOwner *owner)
{
    struct World *world = gWorld;
    u8 *curObj = world->active;
    s32 flags = world->flags0B.byte;

    if (flags & 2)
    {
        s32 cleared = ~2;

        cleared &= flags;
        world->flags0B.byte = cleared;
    }
    else if (*(s16 *)(curObj + 0xF6) != 0)
    {
        if ((curObj[0x7E] & 0x38) == 0)
        {
            owner->state = (void (*)(struct ResultOwner *))state_update_bits;
        }
    }
    else if (!(u8)is_state_busy())
    {
        owner->state = (void (*)(struct ResultOwner *))state_choose_hero;
    }
}

/* Waits on world flag bit 1 (flags0B): while it is set, clears it. Once it is clear, puts the owner
 * back into the state saved in gWorkBuf (the state it had before the flag was raised). */
void state_restore_saved_when_flag(struct ResultOwner *owner)
{
    struct World *world = gWorld;
    s32 flags = world->flags0B.byte;

    if (flags & 2)
    {
        s32 mask = ~2;

        mask &= flags;
        world->flags0B.byte = mask;
    }
    else
    {
        owner->state = ((struct Work *)gWorkBuf)->savedState;
    }
}

/* Once the world is free, spawns the owner's effect (picked by its index) at the current object's
   position, offset by two units on y and two units down in height, then moves on to state_move. */
void state_place_sprite_at_obj(struct ResultOwner *owner)
{
    struct Pos *pos;
    u8 *obj;

    if ((u8)is_state_busy() == 0)
    {
        obj = gWorld->active;
        pos = (struct Pos *)obj;
        effect_spawn_at(gEffectCodeTable[(u16)owner->index], pos->x / 0x100, pos->y / 0x100 + 2,
                        pos->z / 0x100 - 2, (struct Actor *)(obj + 8));
        owner->state = (void (*)(struct ResultOwner *))state_move;
    }
}

/* Picks the owner's effect from its status (kept in scrollStep): 1 gives effect 0, 2 gives effect 8,
 * anything else gives effect 0xE. Loads that effect's code, then moves on to state_place_sprite_at_obj. */
void state_select_by_status(struct ResultOwner *owner)
{
    s16 status = owner->scrollStep;
    u16 effectIndex;

    if (status != 1)
    {
        effectIndex = 0xE;
        if (status == 2)
        {
            effectIndex = 8;
        }
    }
    else
    {
        effectIndex = 0;
    }
    owner->index = effectIndex;
    owner->state = state_place_sprite_at_obj;
    load_table_entries(gEffectCodeTable[(u16)owner->index]);
}

/* Once the menu is done: points the mark callbacks at panel_slide_end, draws the
   active candidate's sprite, and starts a 12-frame pause before state_wait_then_clear. */
void state_wait_result_then_close(struct ResultOwner *owner)
{
    if ((u8)display_fade_running((struct MenuTable *)gWorld->menu248) != 1)
    {
        struct Figure *target = owner->fig;
        struct Cand *cand;

        set_mark_callbacks();
        cand = (struct Cand *)active_candidate((struct Rec *)target);
        if (cand != NULL)
        {
            draw_sprite_block(4, 0, 0x20, 0, cand->link->unk14);
        }
        owner->timer = 0xC;
        owner->state = state_wait_then_clear;
    }
}

/* Draws this owner's number, right-aligned at x 0xB8 on the row of the world's pose342 (16 px rows,
 * offset 0x28). After ten frames it queues state_scroll_clamp_then_finish on the world's task list
 * and moves on to state_add_points_to_hero. */
void state_cursor_anim_step(struct ResultOwner *owner)
{
    s32 row_y = (gWorld->cursor342 << 4) + 0x28;
    s32 number = owner->index;
    s32 right_x = number_right_edge(number, 0xB8);

    draw_digits_c0_p11(number, right_x, row_y, 0);
    owner->timer++;
    if (owner->timer > 9)
    {
        list_add_task((struct TaskNode **)(&gWorld->list4C), state_scroll_clamp_then_finish);
        owner->timer = 0;
        owner->state = state_add_points_to_hero;
    }
}

/* Waits while the world's flag 4 is set or the state is busy. Once both are clear, runs
 * candidate_dispatch and moves the owner to state_fig_flags_reset. */
void state_wait_free_then_2199(struct ResultOwner *owner)
{
    if ((gWorld->flags0B.byte & 4) == 0)
    {
        if (!(u8)is_state_busy())
        {
            candidate_dispatch();
            owner->state = (void (*)(struct ResultOwner *))state_fig_flags_reset;
        }
    }
}

/* Task: slides the level-up scroll arrows right, 3 px a frame (8.8 fixed point). Once they are
 * past screen x 0x103 it releases them and the marker, clears the scroll pointer and ends the state. */
void state_scroll_clamp_then_finish(struct ResultOwner *owner)
{
    struct Scroll *arrows = gWorld->scrollObj37C;
    struct Scroll *cursor = (struct Scroll *)gWorld->obj278;
    s32 pos;
    s32 x;
    s32 screenX;
    s32 screenY;
    s32 screenZ;

    pos = arrows->pos10 + 0x300;
    arrows->pos10 = pos;
    cursor->pos10 = pos;
    x = arrows->pos10;
    if (x < 0)
    {
        x += 0xFF;
    }
    x >>= 8;
    screenX = x;
    screenY = 0;
    screenZ = 0;
    offset_three_words(gWorld->focus24C, &screenX, &screenY, &screenZ, 0);
    if (screenX > 0x103)
    {
        release_marker_object();
        obj_release((struct Actor *)arrows);
        gWorld->scrollObj37C = NULL;
        owner->state = NULL;
    }
}

/* State handler: counts owner->timer down one per frame. At zero it pauses the display and clears
 * owner->state, which ends the wait. */
void state_wait_then_clear(struct ResultOwner *owner)
{
    s32 timer = owner->timer;

    if (timer != 0)
    {
        owner->timer--;
    }
    else
    {
        display_pause();
        owner->state = NULL;
    }
}
