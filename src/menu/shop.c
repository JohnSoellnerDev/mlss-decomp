/* agbcc: -fno-builtin */
/* Shop screen: sell and buy lists, amount choice, gear shop cursor, sprites and item panel. */

#include "global.h"
#include "struct/party.h"
#include "struct/menu_keys.h"
#include "struct/menu_item_entry.h"
#include "struct/gear_row.h"
#include "struct/sub_obj.h"
#include "struct/sys.h"
#include "struct/menu_obj.h"
#include "struct/menu_sprite.h"
#include "struct/obj_lists.h"
#include "struct/bro_stats.h"
#include "system/link_window.h"
#include "ram_routines.h"
#include "gfx/sprite_parts.h"
#include "menu/char_menu.h"
#include "menu/menu_objects.h"
#include "menu/shop.h"
#include "scene/obj_blocks.h"
#include "scene/scene_obj.h"
#include "scene/script_owner.h"
#include "scene/sprite_nodes.h"
#include "system/save_game.h"
#include "text/text_window.h"
#include "menu/menu_screen.h"
#include "system/agb_main.h"

extern struct Sys gSys;

#define KEYS_ALL 0x3FF /* all 10 GBA buttons */

/* gMenuStageTables: per stage, the list of its entries (an entry < 0 marks a stage). */
struct MenuStageTables
{
    const s16 *list[4];
};

/* Bits 0-9 of the halfword at gSys + 0x78: the enabled keys. */
struct SysKeyMask
{
    u16 keys : 10;
    u16 rest : 6;
};
extern const u8 gScreenCallbacks[];
extern const u8 gSubCallbacks[];
extern const u8 gScreenTagTask[];
extern const u8 gScreenTagMenu[];
extern const u8 gScreenTagAnim[];
extern u8 gUnk_03000388[];
extern struct Party *gParty;

/* Constructor of a menu screen task: inserts it, blanks the display, saves the key input settings
 * (enabled keys, repeat delay and rate) and switches to all keys with repeat 10/8, stores the two
 * flag bytes, and creates its sub-task, menu object and animation record (both children point
 * back at the screen). menu_screen_destroy is its destructor. */
struct MenuObj *menu_screen_init(struct MenuObj *obj, u32 prio, const void *tag, u32 flagsBD, u32 flagsBE, s32 neg)
{
    struct SubObj *subTask;
    struct SubObj *menuBlock;
    struct MenuKeys *keys;
    u16 enabledKeys;

    task_insert((struct ListNode *)obj, prio, (u8 *)tag);
    obj->vtable = gScreenCallbacks;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    keys = (struct MenuKeys *)gUnk_03000388;
    obj->keys3C = keys;
    enabledKeys = keys->enableMask3C;
    obj->keyMask8E = ((u32)enabledKeys << 22) >> 22;
    keys->enableMask3C = enabledKeys | KEYS_ALL;
    obj->repeatDelay90 = obj->keys3C->repeatDelay8;
    obj->repeatRate91 = obj->keys3C->repeatRate9;
    obj->keys3C->repeatDelay8 = 10;
    obj->keys3C->repeatRate9 = 8;
    obj->flagsBD = flagsBD;
    obj->flagsBE = flagsBE;
    subTask = heap_alloc2(0x1C, 0, gScreenTagTask, 1);
    task_insert((struct ListNode *)subTask, 8, (u8 *)gScreenTagTask);
    subTask->h = (s32)gSubCallbacks;
    obj->sub1C = subTask;
    menuBlock = heap_alloc2(0x5C, 0, gScreenTagMenu, 1);
    obj->sub20 = (struct SubObj *)menu_obj_init((struct MenuTable *)menuBlock, 8, gScreenTagMenu, 8);
    obj->anim28 = clear_anim_record(heap_alloc2(0x10, 0, gScreenTagAnim, 1));
    obj->sub1C->owner14 = obj;
    obj->sub20->owner14 = obj;
    return obj;
}

/* Tears down a screen made by menu_screen_init: clears the display, window and blend shadow
   registers (EWRAM 0x02000000 mirrors the I/O registers), cancels the DMA to 0x0600D000, runs the
   pending object callbacks, destroys the owner and frees the screen's buffers (which ones depends
   on flagsBD and flagsBE bit 0), its anim record, menu object and sub-task, then removes the
   screen task itself with `mode`. */
void menu_screen_destroy(struct MenuObj *obj, u32 mode)
{
    void *last;

    obj->vtable = gScreenCallbacks;
    *(u16 *)0x02000000 = 0; /* DISPCNT */
    *(u16 *)0x02000048 = 0; /* WININ */
    *(u16 *)0x0200004A = 0; /* WINOUT */
    *(u16 *)0x02000050 = 0; /* BLDCNT */
    dma_cancel_request(0x0600D000);
    run_pending_obj_callbacks();
    if (obj->owner24 != 0)
    {
        owner_destroy(obj->owner24, 3);
    }
    if (obj->block38 != 0)
    {
        heap_free_a(obj->block38);
    }
    if (obj->flagsBD == 0)
    {
        if (obj->unk58 != 0)
        {
            heap_free_a(obj->unk58);
        }
        if (obj->unk54 != 0)
        {
            heap_free_a(obj->unk54);
        }
        last = obj->unk40;
        if (last != 0)
        {
            heap_free_a(last);
        }
    }
    else if (obj->flagsBE & 1)
    {
        if (obj->unk50 != 0)
        {
            heap_free_a(obj->unk50);
        }
        if (obj->unk4C != 0)
        {
            heap_free_a(obj->unk4C);
        }
        if (obj->unk48 != 0)
        {
            heap_free_a(obj->unk48);
        }
        last = obj->unk44;
        if (last != 0)
        {
            heap_free_a(last);
        }
    }
    else
    {
        if (obj->unk58 != 0)
        {
            heap_free_a(obj->unk58);
        }
        last = obj->unk40;
        if (last != 0)
        {
            heap_free_a(last);
        }
    }
    heap_free_b(obj->anim28);
    obj->anim28 = 0;
    if (obj->sub20 != 0)
    {
        menu_obj_free((struct MenuTable *)obj->sub20, 3);
    }
    obj->sub20 = 0;
    if (obj->sub1C != 0)
    {
        task_remove((struct ListNode *)obj->sub1C, 3);
    }
    obj->sub1C = 0;
    task_remove((struct ListNode *)obj, mode);
}

extern u8 *gUnk_03000FC0;
extern void (*gUnk_03000C78)(void);
extern u8 gUnk_03000C80;
extern void (*gUnk_03000C84)(const void *src, void *dst);
extern const u8 gMenuListBlockATag[];
extern const u8 gMenuListBlockBTag[];
extern const u8 gMenuListBlockCTag[];
extern const u8 gMenuListAFlagsTag[];
extern const u8 gMenuListAValuesTag[];
extern const u8 gMenuListBFlagsTag[];
extern const u8 gMenuListCFlagsTag[];
extern const u8 gMenuListBValuesTag[];
extern const u8 gMenuListCValuesTag[];
extern const u8 gMenuTilesTag[];
extern const u8 gTagRawBlock[];
extern const u8 gMenuOwnerTag[];
extern const struct MenuStageTables gMenuStageTables;
extern const u8 gMenuRowIds[];
extern const u8 gMenuListCounts[];
extern const struct MenuItemEntry gItemTable[];
extern const struct GearRow gRowTable[];
extern const struct GearRow gRowTableC[];
void sub_0800063C(void);
void cpu_set(const void *src, void *dst, u32 mode);
void *memcpy(void *dst, const void *src, unsigned long n);

extern u16 gUnk_02000080;
extern u16 gUnk_02000008;
extern u16 gUnk_0200000A;
extern u16 gUnk_0200000C;
extern vu16 gUnk_02000012;
extern vu16 gUnk_02000014;
extern vu16 gUnk_02000018;
extern vu16 gUnk_0200001C;
extern vu16 gUnk_0200001E;
void menu_screen_state_step(struct MenuObj *obj)
{
    switch (obj->state0)
    {
    case 0:
    {
        s32 stop;
        s32 last;
        s32 k;
        s32 j;
        struct MenuStageTables tables;
        u8 *sys;

        sys = (u8 *)&gSys;
        *(u32 *)(sys + 0x884) = 0;
        obj->flagB8 = 0;
        obj->stepB9 = 0;
        if (obj->flagsBD == 0)
            obj->unkBA = 0;
        else
            obj->unkBA = 1;
        obj->unkC0 = 0;
        obj->unkC1 = 0;
        obj->countA8 = 0;
        obj->countAC = 0;
        obj->countAE = 0;
        obj->cursorC4 = 0;
        obj->rowC5 = 0;
        obj->priceB2 = 0;
        obj->amountC2 = 1;
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x237 + obj->flagsBE))
        {
            obj->newBF = 1;
            set_flag(gUnk_03000FC0 + 0x38C, 0, 0x237 + obj->flagsBE, 0);
        }
        else
        {
            obj->newBF = 0;
        }
        obj->indexB4 = 0;
        obj->kindB6 = 3;
        obj->valueB0 = 0;
        if (obj->flagsBD == 0)
        {
            obj->unk40 = heap_alloc(0x100, 1, gMenuListBlockATag, 1);
            obj->unk54 = heap_alloc(0x200, 1, gMenuListBlockBTag, 1);
            obj->unk58 = heap_alloc(0x200, 1, gMenuListBlockCTag, 1);
            menu_list_build((struct MenuList *)obj);
            menu_cursor_update((struct MenuList *)obj);
        }
        else
        {
            stop = -1;
            last = stop;
            tables = gMenuStageTables;
            for (k = 5; k > 0; k--)
            {
                if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x227 + k))
                {
                    if (k == 5)
                        stop = -100;
                    else
                        stop = -(k + 1);
                    break;
                }
            }
            for (j = 0; tables.list[obj->flagsBE][j] != stop;)
            {
                if (tables.list[obj->flagsBE][j] > -1)
                {
                    obj->countA8++;
                    if (obj->flagsBE & 1)
                    {
                        if ((tables.list[obj->flagsBE][j] >> 7) == 1)
                            obj->countAC++;
                        else
                            obj->countAE++;
                    }
                }
                else
                {
                    last = tables.list[obj->flagsBE][j];
                }
                j++;
                if (tables.list[obj->flagsBE][j] < stop)
                    break;
            }
            if (obj->flagsBE & 1)
            {
                s32 nC = 0;
                s32 nB = 0;
                s32 mark = 0;

                obj->unk44 = heap_alloc(obj->countA8, 1, gMenuListBFlagsTag, 1);
                obj->unk48 = heap_alloc(obj->countA8, 1, gMenuListCFlagsTag, 1);
                obj->unk4C = heap_alloc(obj->countA8 * 2, 1, gMenuListBValuesTag, 1);
                obj->unk50 = heap_alloc(obj->countA8 * 2, 1, gMenuListCValuesTag, 1);
                for (j = 0; tables.list[obj->flagsBE][j] != stop; j++)
                {
                    if (tables.list[obj->flagsBE][j] > -1)
                    {
                        if ((tables.list[obj->flagsBE][j] >> 7) == 1)
                        {
                            obj->unk44[nC] = tables.list[obj->flagsBE][j] & 0x7F;
                            obj->unk4C[nC] = menu_item_value(obj, gRowTableC[obj->unk44[nC]].price4, gRowTableC[obj->unk44[nC]].indexE, 3, 0);
                            if (mark)
                                obj->unk44[nC] |= 0x80;
                            nC++;
                        }
                        else
                        {
                            obj->unk48[nB] = tables.list[obj->flagsBE][j] & 0x7F;
                            obj->unk50[nB] = menu_item_value(obj, gRowTable[obj->unk48[nB]].price4, gRowTable[obj->unk48[nB]].indexE, gRowTable[obj->unk48[nB]].wearers11, 0);
                            if (mark)
                                obj->unk48[nB] |= 0x80;
                            nB++;
                        }
                    }
                    else
                    {
                        if (tables.list[obj->flagsBE][j] < stop)
                            break;
                        if (stop != -1 && tables.list[obj->flagsBE][j] == last && obj->newBF)
                            mark = 1;
                    }
                }
            }
            else
            {
                s32 n = 0;
                s32 mark = 0;

                obj->unk40 = heap_alloc(obj->countA8, 1, gMenuListAFlagsTag, 1);
                obj->unk58 = heap_alloc(obj->countA8 * 2, 1, gMenuListAValuesTag, 1);
                for (j = 0; tables.list[obj->flagsBE][j] != stop; j++)
                {
                    if (tables.list[obj->flagsBE][j] > -1)
                    {
                        obj->unk40[n] = tables.list[obj->flagsBE][j] & 0x7F;
                        obj->unk58[n] = menu_item_value(obj, gItemTable[obj->unk40[n]].amountA, gItemTable[obj->unk40[n]].index3, 3, 0);
                        if (mark)
                            obj->unk40[n] |= 0x80;
                        n++;
                    }
                    else
                    {
                        if (tables.list[obj->flagsBE][j] < stop)
                            break;
                        if (stop != -1 && tables.list[obj->flagsBE][j] == last && obj->newBF)
                            mark = 1;
                    }
                }
                obj->valueB0 = menu_item_value(obj, 0, gItemTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].index3, 3, 0);
            }
        }
        obj->unkC6 = 0;
        obj->block38 = heap_alloc(0x800, 1, gMenuTilesTag, 1);
        dma_copy_or_queue(obj->block38, (void *)0x0600D000, 0x800, 0x20, 1);
        obj->state0 = 1;
        break;
    }
    case 1:
    {
        u8 *sys;

        gUnk_03000C78 = 0;
        sys = (u8 *)&gSys;
        *(u32 *)(sys + 0x884) = 0;
        obj->data98 = (const void *)rom_table_entry(0, 0);
        obj->size94 = read_varlen_plus1((u8 *)obj->data98);
        obj->buf9C = heap_alloc_raw(1, obj->size94, gTagRawBlock);
        gUnk_03000C84(obj->data98, obj->buf9C);
        obj->data98 = (const void *)rom_table_entry(sys[0x8C0] + 1, 0);
        unpack_to_block(obj->data98, obj->buf9C + 0x1400, 0);
        obj->state0 = 2;
        break;
    }
    case 2:
        cpu_set(obj->buf9C, (void *)0x06010400, (obj->size94 / 4 & 0x1FFFFF) | 0x04000000);
        heap_free(obj->buf9C);
        obj->state0 = 3;
        break;
    case 3:
        init_obj_09a8(obj->size94 + 0x400, 0, 0, 0);
        obj->state0 = 4;
        break;
    case 4:
        menu_sprites_init(obj);
        obj->state0 = 5;
        break;
    case 5:
        obj->owner24 = owner_create(heap_alloc2(0x2C, 0, gMenuOwnerTag, 0), 7, (u8 *)gMenuOwnerTag);
        ((struct SubObj *)obj->owner24)->owner14 = obj;
        ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)0x06008000, 0x4000);
        obj->entry34 = owner_init_entry(obj->owner24, 0, 0xF, 0x06008000, 0x4B00, obj->block38, 0, 0x7000, 0xF, 1);
        obj->flagB8 = 3;
        menu_redraw_step((struct ViewFrame *)obj);
        obj->state0 = 6;
        break;
    case 6:
        obj->vramA4 = 0;
        obj->data98 = (const void *)rom_table_entry(0x31, 0);
        obj->sizeA0 = read_varlen_plus1((u8 *)obj->data98);
        obj->buf9C = heap_alloc_raw(1, obj->sizeA0, gTagRawBlock);
        gUnk_03000C84(obj->data98, obj->buf9C);
        obj->state0 = 7;
        break;
    case 7:
        cpu_set(obj->buf9C, (void *)(obj->vramA4 + 0x06000000), (obj->sizeA0 / 4 & 0x1FFFFF) | 0x04000000);
        heap_free(obj->buf9C);
        obj->vramA4 += obj->sizeA0;
        if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->vramA4, 0x800) != 0)
            obj->vramA4 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->vramA4, 0x800) * 0x800 + 0x800;
        obj->state0 = 8;
        break;
    case 8:
    {
        s32 i;

        {
            u8 ids[9];

            memcpy(ids, gMenuRowIds + 1, 9);
            for (i = 0; i < 9; i++)
            {
                obj->data98 = (const void *)rom_table_entry(ids[i], 0);
                obj->vram7C[i] = obj->vramA4;
                ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)(obj->vramA4 + 0x06000000), 0x800);
                obj->sizeA0 = unpack_to_block(obj->data98, (void *)(obj->vramA4 + 0x06000000), 0);
                obj->vramA4 += obj->sizeA0;
                if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->vramA4, 0x800) != 0)
                    obj->vramA4 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->vramA4, 0x800) * 0x800 + 0x800;
            }
            obj->state0 = 9;
        }
        break;
    }
    case 9:
    {
        s32 len;
        vu16 *bg;

        {
            u8 *sys = (u8 *)&gSys;

            if ((sys[0x888] & 6) == 0)
                obj->data98 = (const void *)rom_table_entry(0x32, &len);
            else
                obj->data98 = (const void *)rom_table_entry(0x33, &len);
        }
        cpu_set(obj->data98, (void *)0x02000080, (len / 4 & 0x1FFFFF) | 0x04000000);
        {
            u8 *sys = (u8 *)&gSys;
            s32 all = 0xFFFF;

            *(u16 *)(sys + 2) = all;
        }
        {
            register vu16 *ofs asm("r2") = &gUnk_02000012;

            *ofs = gUnk_02000014 = 0;
            ofs += 2;
            *ofs = gUnk_02000018 = 0;
            ofs += 2;
            *ofs = gUnk_0200001C = 0;
            gUnk_0200001E = gUnk_0200001E = 0;
        }
        bg = &gUnk_02000008;
        *bg = 0x1A08;
        bg += 3;
        *bg = ((obj->vram7C[0] >> 11) & 0x1F) << 8 | 2;
        if (obj->flagsBD == 0)
        {
            bg -= 1;
            *bg = ((obj->vram7C[8] >> 11) & 0x1F) << 8 | 2;
            obj->dispcntA6 = 0x1D40;
        }
        else if (obj->flagsBE & 1)
        {
            bg = &gUnk_0200000C;
            *bg = ((obj->vram7C[2] >> 11) & 0x1F) << 8 | 2;
            bg -= 1;
            *bg = ((obj->vram7C[6] >> 11) & 0x1F) << 8 | 2;
            obj->dispcntA6 = 0x1F40;
        }
        else
        {
            gUnk_0200000C = ((obj->vram7C[1] >> 11) & 0x1F) << 8 | 2;
            obj->dispcntA6 = 0x1D40;
        }
        REG_BUF_DISPCNT = obj->dispcntA6;
        obj->state0 = 10;
        break;
    }
    case 10:
        if (gUnk_03000C80 != 0)
            break;
        gUnk_03000C78 = sub_0800063C;
        obj->flagB8 = 1;
        obj->state0 = 11;
        break;
    case 11:
        sub_081302FC((struct MenuSub *)obj);
        obj->state0 = 12;
        break;
    case 12:
        if (sub_081302BC((struct MenuSub *)obj) != 0)
            break;
        if (obj->flagsBD == 0)
            obj->state0 = 13;
        else if (obj->flagsBE & 1)
            obj->state0 = 15;
        else
            obj->state0 = 14;
        break;
    case 13:
    {
        u8 result = menu_list_input(obj);

        if (result == 1)
            break;
        if (result == 2)
            obj->state0 = 0x10;
        break;
    }
    case 14:
    {
        u8 result = 0;

        if (obj->modeBB == 1)
        {
            if (poll_spline_path(obj->anim28, &obj->path68, &obj->path6C) == 0)
            {
                u8 *party;
                u8 item;
                u8 *owned;

                obj_load_record((struct RecObj *)obj->hand30, 6, -1, (void (*)(void *, s32))0, 0);
                sprite_update_cd0((struct ObjNode *)obj->hand30);
                obj->hand30->flags12.bits.prio = 2;
                obj->flagB8 = 1;
                obj->modeBB = 2;
                party = (u8 *)gParty;
                item = obj->unk40[obj->cursorC4 & 0x7F] & 0x7F;
                party += 0x8A;
                owned = party + item;
                if (*owned == 0xFF)
                    *owned = obj->amountC2;
                else
                    *owned += obj->amountC2;
                gParty->coins -= obj->priceB2 * obj->amountC2;
                obj->cursorC4 &= 0x7F;
                obj->amountC2 = 1;
                set_slot_value(0x67, -1);
            }
        }
        else if (obj->modeBB == 2)
        {
            if (obj->hand30->flags12.byte & 8)
            {
                obj->modeBB = 0;
                sprite_update_cd0((struct ObjNode *)obj->cursor2C);
                obj->cursor2C->x = 0x24;
                obj->cursor2C->y = obj->rowC5 * 11 + 0x1C;
            }
        }
        else
        {
            result = menu_amount_input(obj);
        }
        if (result == 1)
            break;
        if (result == 2)
            obj->state0 = 0x10;
        break;
    }
    case 15:
    {
        u8 result = 0;

        if (obj->modeBB == 1)
        {
            if (poll_spline_path(obj->anim28, &obj->path68, &obj->path6C) == 0)
            {
                u8 counts[2];
                u8 *owned[2];
                u8 *slots[2];
                u8 *p;
                s32 k;

                memcpy(counts, gMenuListCounts, 2);
                owned[0] = gParty->gearCount;
                owned[1] = gParty->gearCCount;
                slots[0] = (u8 *)gParty + 0x172;
                slots[1] = (u8 *)gParty + 0x13A;
                obj_load_record((struct RecObj *)obj->hand30, 6, -1, (void (*)(void *, s32))0, 0);
                sprite_update_cd0((struct ObjNode *)obj->hand30);
                if (obj->broBC != 0xFF)
                {
                    obj->hand30->x = 0x14;
                    obj->hand30->y = 0x4C;
                }
                else
                {
                    obj->hand30->x = 0xC0;
                    obj->hand30->y = 0x2C;
                }
                obj->hand30->flags12.bits.prio = 2;
                obj->flagB8 = 1;
                obj->stepB9 = 1;
                obj->modeBB = 2;
                p = owned[obj->unkC0 & 0x7F] + (obj->unk40[obj->cursorC4 & 0x7F] & 0x7F);
                if (*p == 0xFF)
                {
                    *p = 1;
                    for (k = 0; k < counts[obj->unkC0 & 0x7F]; k++)
                    {
                        if (slots[obj->unkC0 & 0x7F][k] == 0xFF)
                        {
                            slots[obj->unkC0 & 0x7F][k] = obj->unk40[obj->cursorC4 & 0x7F] & 0x7F;
                            break;
                        }
                    }
                }
                else
                {
                    *p += 1;
                }
                gParty->coins -= obj->unk58[obj->cursorC4 & 0x7F];
                if (obj->broBC != 0xFF)
                {
                    char_menu_cell(obj->unkC0 & 0x7F, obj->unk40[obj->cursorC4 & 0x7F] & 0x7F, obj->broBC, 0);
                    obj->unk40[obj->cursorC4 & 0x7F] &= 0x7F;
                }
                set_slot_value(0x67, -1);
            }
        }
        else if (obj->modeBB == 2)
        {
            if (obj->hand30->flags12.byte & 8)
            {
                obj->unkC6 = 0;
                obj->cursorC4 &= 0x7F;
                gUnk_0200000A = (obj->vram7C[obj->unkC1 + 4] >> 11) << 8 | 2;
                obj->modeBB = 0;
                sprite_update_cd0((struct ObjNode *)obj->cursor2C);
                obj->cursor2C->x = 0x24;
                obj->cursor2C->y = obj->rowC5 * 11 + 0xC;
                obj->flagB8 = 1;
                obj->stepB9 = 1;
            }
        }
        else
        {
            result = menu_entry_cursor_step_0812D0FC(obj);
        }
        if (result == 1)
            break;
        if (result == 2)
            obj->state0 = 0x10;
        break;
    }
    case 0x10:
        sub_081302D4((struct MenuSub *)obj);
        obj->state0 = 0x11;
        break;
    case 0x11:
    {
        u8 busy = sub_081302BC((struct MenuSub *)obj);

        if (busy == 0)
        {
            u8 *sys;

            gUnk_02000080 = busy;
            sys = (u8 *)&gSys;
            *(u16 *)(sys + 2) = 1;
            ((struct SysKeyMask *)(sys + 0x78))->keys = obj->keyMask8E;
            obj->keys3C->repeatDelay8 = obj->repeatDelay90;
            obj->keys3C->repeatRate9 = obj->repeatRate91;
            if (obj != 0)
                menu_screen_destroy(obj, 3);
            set_flags_2_3(obj->parent14);
        }
        break;
    }
    }
}

extern struct ObjLists gUnk_0203FFB8;
extern u32 (*gUnk_03000D48)();

/* A sprite of the menu screen (create_obj_de4): the cursor and the hand. */
/* The screen that owns a menu (MenuObj.parent14). */
struct MenuParent
{
    u8 filler0[0x208];
    u8 flags208; /* bit 2: the bro in front (0 Mario, 1 Luigi); bits 4 and 6: a bro is missing */
};

u16 *draw_sprite(u16 *oam, s16 x, s16 y, u8 mode, u8 shape, u8 size, u16 tile, u8 prio, u8 palette, u8 flipH, u8 flipV);
u32 draw_decimal_sprites(u8 flags, u32 value, u32 oam, s16 x, u16 y, u8 width, s8 palette, s8 spacing);
u32 draw_party_stats(u32 oam, u8 bro, u8 prevGear, u8 gear, u8 force);
u32 draw_party_stats_2(u32 oam, u8 bro, u8 prevGear, u8 gear, u8 force);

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
                gParty->items[obj->unk40[obj->cursorC4 & 0x7F]] -= obj->amountC2;
                if (gParty->items[obj->unk40[obj->cursorC4 & 0x7F]] == 0)
                    list = 1;
            }
            else if (obj->countAA <= (obj->cursorC4 & 0x7F) && (obj->cursorC4 & 0x7F) < obj->countAA + obj->countAE
                     && obj->countAE != 0)
            {
                gParty->gearCount[obj->unk40[obj->cursorC4 & 0x7F]] -= obj->amountC2;
                if (gParty->gearCount[obj->unk40[obj->cursorC4 & 0x7F]] == 0
                    || (gParty->gearCount[obj->unk40[obj->cursorC4 & 0x7F]] == 2
                        && gParty->bros[0].gear[1] == obj->unk40[obj->cursorC4 & 0x7F]
                        && gParty->bros[0].gear[1] == gParty->bros[1].gear[1])
                    || (gParty->gearCount[obj->unk40[obj->cursorC4 & 0x7F]] == 1
                        && (gParty->bros[0].gear[1] == obj->unk40[obj->cursorC4 & 0x7F]
                            || gParty->bros[1].gear[1] == obj->unk40[obj->cursorC4 & 0x7F])))
                    list = 2;
            }
            else if (obj->countAA + obj->countAE <= (obj->cursorC4 & 0x7F) && (obj->cursorC4 & 0x7F) < obj->countA8
                     && obj->countAC != 0)
            {
                gParty->gearCCount[obj->unk40[obj->cursorC4 & 0x7F]] -= obj->amountC2;
                if (gParty->gearCCount[obj->unk40[obj->cursorC4 & 0x7F]] == 0
                    || (gParty->gearCCount[obj->unk40[obj->cursorC4 & 0x7F]] == 2
                        && gParty->bros[0].gear[0] == obj->unk40[obj->cursorC4 & 0x7F]
                        && gParty->bros[0].gear[0] == gParty->bros[1].gear[0])
                    || (gParty->gearCCount[obj->unk40[obj->cursorC4 & 0x7F]] == 1
                        && (gParty->bros[0].gear[0] == obj->unk40[obj->cursorC4 & 0x7F]
                            || gParty->bros[1].gear[0] == obj->unk40[obj->cursorC4 & 0x7F])))
                    list = 3;
            }
            gParty->coins += obj->priceB2 * obj->amountC2;
            if (gParty->coins > 9999)
                gParty->coins = 9999;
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
                obj_release_slots((struct ObjNode *)obj->cursor2C);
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
            obj->maxC3 = gParty->items[obj->unk40[obj->cursorC4]];
            obj->priceB2 = obj->unk58[obj->cursorC4];
        }
        else if (obj->countAA <= obj->cursorC4 && obj->cursorC4 < obj->countAA + obj->countAE && obj->countAE != 0)
        {
            obj->maxC3 = gParty->gearCount[obj->unk40[obj->cursorC4]];
            if (gParty->bros[0].gear[1] == obj->unk40[obj->cursorC4])
                obj->maxC3--;
            if (gParty->bros[1].gear[1] == obj->unk40[obj->cursorC4])
                obj->maxC3--;
            obj->priceB2 = obj->unk58[obj->cursorC4];
        }
        else if (obj->countAA + obj->countAE <= obj->cursorC4 && obj->cursorC4 < obj->countA8 && obj->countAC != 0)
        {
            obj->maxC3 = gParty->gearCCount[obj->unk40[obj->cursorC4]];
            if (gParty->bros[0].gear[0] == obj->unk40[obj->cursorC4])
                obj->maxC3--;
            if (gParty->bros[1].gear[0] == obj->unk40[obj->cursorC4])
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
    menu_cursor_update((struct MenuList *)obj);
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
            obj_release_slots((struct ObjNode *)obj->cursor2C);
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
        u16 most = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(gParty->coins, price);
        struct Party *party = gParty;
        u8 owned;

        if (party->items[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F] != 99 && price <= party->coins)
        {
            obj->amountC2 = 1;
            if (most > 99)
                most = 99;
            if (party->items[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F] != 0xFF)
            {
                owned = party->items[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F];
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
    struct MenuParent *parent = (struct MenuParent *)obj->parent14;
    u8 *carried[2];
    u32 chosen;

    carried[0] = gParty->gearCount;
    carried[1] = gParty->gearCCount;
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
                obj_release_slots((struct ObjNode *)obj->cursor2C);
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
                obj_release_slots((struct ObjNode *)obj->cursor2C);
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
                        obj_release_slots((struct ObjNode *)obj->cursor2C);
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
                    && obj->unk58[obj->cursorC4] <= gParty->coins)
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
    obj->cursor2C = (struct MenuSprite *)create_obj_de4(5, 0x6000, 1, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->cursor2C, 0, -1, (void (*)(void *, s32))0, 0);
    sprite_update_cd0((struct ObjNode *)obj->cursor2C);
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

    obj->hand30 = (struct MenuSprite *)create_obj_de4(5, 0x6000, 1, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->hand30, 6, -1, (void (*)(void *, s32))0, 0);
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
    obj->hand30->flags12.bits.prio = 2;
    update_obj_list();
    obj_list_pass_0a8c();
    gUnk_03000D48(gUnk_0203FFB8.root, gUnk_0203FFB8.root + 0xA14);
}

/* Draws the shop panel's sprites and numbers: the hand with the icon of the entry it carries,
 * the box with the entry's price and value, the list rows (price, icon, which bro wears the gear,
 * the mark of a new entry) with the scroll arrows, the coins, the amount carried of the entry
 * under the cursor, the amount and the total price while choosing an amount, and on the gear
 * screen the stats of the bro who tries the gear on. Returns the next free OAM entry. */
u32 draw_party_panel(struct MenuObj *obj, u32 oam)
{
    u8 *carried[2];
    u16 tile;
    u16 rowTile;
    s32 listRow;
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
        oam = (u32)draw_sprite((u16 *)oam, obj->path68 >> 8, obj->path6C >> 8, 0, 0, 0, tile, 2, 2, 0, 0);
    }

    if (obj->flagsBD == 0 || !(obj->flagsBE & 1) || (obj->unkC0 & 0x80))
    {
        oam = (u32)draw_sprite((u16 *)oam, 0xA5, 0xD, 0, 1, 1, 0x144, 1, 0, 0, 0);
        if (obj->flagsBD == 0)
        {
            oam = draw_decimal_sprites(9, MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(obj->unk54[obj->cursorC4 & 0x7F], 4),
                                       oam, 0xA8, 8, 3, -1, -1);
            oam = draw_decimal_sprites(0x12, obj->valueB0, oam, 0xBF, 5, 3, 6, 6);
            oam = (u32)draw_sprite((u16 *)oam, 0xC8, 0x10, 0, 1, 0, 0xF5, 2, 1, 0, 0);
            oam = (u32)draw_sprite((u16 *)oam, 0xD2, 0xC, 0, 0, 0, 0xF2, 2, 1, 0, 0);
            {
                s32 j;
                for (j = 0; j < 2; j++)
                {
                    s32 wears = (obj->kindB6 >> j) & 1;

                    if ((u8)wears)
                        oam = (u32)draw_sprite((u16 *)oam, 0xD9 + j * 3, 8 + j * 8, 0, 1, 0, 0x25C + j * 2, 2, 2, 0, 0);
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
                oam = draw_decimal_sprites(9, gItemTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].amountA,
                                           oam, 0xA8, 8, 3, -1, -1);
            }
            oam = draw_decimal_sprites(0x12, obj->valueB0, oam, 0xBF, 5, 3, 6, 6);
            oam = (u32)draw_sprite((u16 *)oam, 0xC8, 0x10, 0, 1, 0, 0xF3, 2, 1, 0, 0);
            oam = (u32)draw_sprite((u16 *)oam, 0xD2, 0xC, 0, 0, 0, 0xF2, 2, 1, 0, 0);
            {
                s32 j;
                for (j = 0; j < 2; j++)
                {
                    s32 wears = (obj->kindB6 >> j) & 1;

                    if ((u8)wears)
                        oam = (u32)draw_sprite((u16 *)oam, 0xD9 + j * 3, 8 + j * 8, 0, 1, 0, 0x25C + j * 2, 2, 2, 0, 0);
                }
            }
        }

        if (obj->flagsBD == 0 || !(obj->flagsBE & 1))
        {
            if (obj->rowC5 <= 1)
                oam = (u32)draw_sprite((u16 *)oam, 0xA0, 0x18, 0, 1, 1, 0x278, 2, 0, 0, 0);
            else if (obj->rowC5 <= 3)
                oam = (u32)draw_sprite((u16 *)oam, 0xA0, 0x18, 0, 2, 2, 0x27C, 2, 0, 0, 0);
            else
            {
                oam = (u32)draw_sprite((u16 *)oam, 0xA0, 0x18, 0, 2, 2, 0x284, 2, 0, 0, 0);
                oam = (u32)draw_sprite((u16 *)oam, 0xA0, 0x38, 0, 0, 1, 0x28C, 2, 0, 0, 0);
            }
        }
        else
        {
            if (obj->rowC5 == 0)
                oam = (u32)draw_sprite((u16 *)oam, 0xA0, 0x18, 0, 1, 1, 0x156, 2, 0, 0, 0);
            else if (obj->rowC5 <= 2)
                oam = (u32)draw_sprite((u16 *)oam, 0xA0, 0x18, 0, 1, 1, 0x278, 2, 0, 0, 0);
            else if (obj->rowC5 <= 4)
                oam = (u32)draw_sprite((u16 *)oam, 0xA0, 0x18, 0, 2, 2, 0x27C, 2, 0, 0, 0);
            else
            {
                oam = (u32)draw_sprite((u16 *)oam, 0xA0, 0x18, 0, 2, 2, 0x284, 2, 0, 0, 0);
                oam = (u32)draw_sprite((u16 *)oam, 0xA0, 0x38, 0, 0, 1, 0x28C, 2, 0, 0, 0);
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
                oam = (u32)draw_sprite((u16 *)oam, 8, 0x43, 0, 2, 2, (obj->unkC0 & 0x7F) * 8 + 0x260, 2, 2, 0, 0);
            }
            else
            {
                oam = (u32)draw_sprite((u16 *)oam, 0x18, 0x20, 0, 2, 2, 0x260, 2, 2, hi, hi);
                oam = (u32)draw_sprite((u16 *)oam, 0x18, 0x3A, 0, 2, 2, 0x268, 2, 2, hi, hi);
            }
        }
        else
        {
            oam = (u32)draw_sprite((u16 *)oam, 0, 0, 0, 0, 2, 0x220, 1, 2, 0, 0);
        }
        if (obj->flagsBD != 0 && (obj->flagsBE & 1) && !(obj->unkC0 & 0x80))
            goto rows;
    }
    if (obj->countA8 > 6)
    {
        for (i = 0; i < 2; i++)
            oam = (u32)draw_sprite((u16 *)oam, 0x50, i * 0x48 + ((obj->unkC0 & 0x80) ? 0 : 0x10), 0, 0, 0, 0x67, 0, 2, 0, i);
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
            u32 item = obj->unk40[idx];
            s32 y;

            role = 0;
            if (idx < obj->countAA)
            {
                rowTile = 0x1CC + gItemTable[item].tile2;
            }
            else if (obj->countAA <= idx && idx < obj->countAA + obj->countAE && obj->countAE != 0)
            {
                if (item == gParty->bros[0].gear[1] && item == gParty->bros[1].gear[1])
                    role = 3;
                else if (item == gParty->bros[0].gear[1])
                    role = 1;
                else if (item == gParty->bros[1].gear[1])
                    role = 2;
                rowTile = 0x1DA + gRowTable[item].wearers11;
            }
            else if (obj->countAA + obj->countAE <= idx && idx < obj->countA8 && obj->countAC != 0)
            {
                if (item == gParty->bros[0].gear[0])
                {
                    if (item == gParty->bros[1].gear[0])
                        role = 3;
                    else
                        role = 1;
                }
                else if (item == gParty->bros[1].gear[0])
                    role = 2;
                rowTile = 0x1DA;
            }
            oam = draw_decimal_sprites(0x11, obj->unk58[idx], oam, 0x88, row * 11 + 0x14, 3, -1, -1);
            y = (s16)(row * 11 + 0x18);
            oam = (u32)draw_sprite((u16 *)oam, 0x1C, y, 0, 0, 0, rowTile, 2, 2, 0, 0);
            if (role == 3)
            {
                idx++;
                row++;
                oam = (u32)draw_sprite((u16 *)oam, 0xE, y, 0, 0, 0, 0xF0, 2, 2, 0, 0);
                oam = (u32)draw_sprite((u16 *)oam, 0x14, y, 0, 0, 0, 0xF1, 2, 2, 0, 0);
            }
            else
            {
                idx++;
                row++;
                if (role != 0)
                    oam = (u32)draw_sprite((u16 *)oam, 0x14, y, 0, 0, 0, role + 0xEF, 2, 2, 0, 0);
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
            u8 role;

            idx = (obj->cursorC4 & 0x7F) - obj->rowC5;
            if (idx < 0)
                idx = obj->countA8 + (obj->cursorC4 & 0x7F) - obj->rowC5;
            for (listRow = 0; obj->countA8 <= 5 ? listRow < obj->countA8 : listRow <= 5; listRow++)
            {
                u32 item = obj->unk40[idx] & 0x7F;
                u16 price;
                u16 icon;

                role = 0;
                if (obj->unkC0 & 0x7F)
                {
                    if (item == gParty->bros[0].gear[0] && item == gParty->bros[1].gear[0])
                        role = 3;
                    else if (item == gParty->bros[0].gear[0])
                        role = 1;
                    else if (item == gParty->bros[1].gear[0])
                        role = 2;
                    price = obj->unk58[idx];
                    icon = 0x1DA;
                }
                else
                {
                    if (item == gParty->bros[0].gear[1])
                    {
                        if (item == gParty->bros[1].gear[1])
                            role = 3;
                        else
                            role = 1;
                    }
                    else if (item == gParty->bros[1].gear[1])
                        role = 2;
                    price = obj->unk58[idx];
                    icon = 0x1DA + gRowTable[item].wearers11;
                }
                oam = draw_decimal_sprites(0x11, price, oam, 0x88, listRow * 11 + 4, 3, -1, -1);
                oam = (u32)draw_sprite((u16 *)oam, 0x1C, (s16)(listRow * 11 + 8), 0, 0, 0, icon, 2, 2, 0, 0);
                /* Both bros wear it: two markers; one bro: one marker. */
                if (role == 3)
                {
                    for (i = 0; i < 2; i++)
                        oam = (u32)draw_sprite((u16 *)oam, 0xE + i * 6, (s16)(listRow * 11 + 8), 0, 0, 0, 0xF0 + i, 2, 2, 0, 0);
                }
                else if (role != 0)
                {
                    oam = (u32)draw_sprite((u16 *)oam, 0x14, (s16)(listRow * 11 + 8), 0, 0, 0, role + 0xEF, 2, 2, 0, 0);
                }
                if (obj->unk40[idx] & 0x80)
                    oam = (u32)draw_sprite((u16 *)oam, 0xC, (s16)(listRow * 11 + 8), 0, 1, 0, 0xF7, 2, 2, 0, 0);
                idx++;
                if (idx >= obj->countA8)
                    idx = 0;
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
            oam = (u32)draw_sprite((u16 *)oam, 0x1C, y, 0, 0, 0, 0x1C8 + gItemTable[item].tile1, 2, 2, 0, 0);
            if (obj->unk40[idx] & 0x80)
                oam = (u32)draw_sprite((u16 *)oam, 0xC, y, 0, 1, 0, 0xF7, 2, 2, 0, 0);
            idx++;
            if (idx >= obj->countA8)
                idx = 0;
        }
    }

    oam = draw_decimal_sprites(0x10, gParty->coins, oam, 0xC0, 0x48, 4, -1, 7);
    if (obj->flagsBD != 0)
    {
        if (obj->flagsBE & 1)
        {
            u8 *count;

            if (!(obj->unkC0 & 0x80))
                goto cursor;
            carried[0] = gParty->gearCount;
            carried[1] = gParty->gearCCount;
            if (obj->unkC0 & 0x7F)
                oam = (u32)draw_sprite((u16 *)oam, 0xC0, 0x2C, 0, 0, 0, 0x1DA, 2, 2, 0, 0);
            else
                oam = (u32)draw_sprite((u16 *)oam, 0xC0, 0x2C, 0, 0, 0,
                                  0x1DA + gRowTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].wearers11, 2, 2, 0, 0);
            count = &carried[obj->unkC0 & 0x7F][obj->unk40[obj->cursorC4 & 0x7F] & 0x7F];
            if (*count == 0xFF)
                oam = draw_decimal_sprites(9, 0, oam, 0xC0, 0x30, 2, -1, -1);
            else
                oam = draw_decimal_sprites(9, *count, oam, 0xC0, 0x30, 2, -1, -1);
        }
        else
        {
            oam = (u32)draw_sprite((u16 *)oam, 0xC0, 0x2C, 0, 0, 0,
                              0x1C8 + gItemTable[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F].tile1, 2, 2, 0, 0);
            if (gParty->items[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F] == 0xFF)
                oam = draw_decimal_sprites(9, 0, oam, 0xC0, 0x30, 2, -1, -1);
            else
                oam = draw_decimal_sprites(9, gParty->items[obj->unk40[obj->cursorC4 & 0x7F] & 0x7F], oam, 0xC0,
                                           0x30, 2, -1, -1);
        }
    }
    else
    {
        u8 item = obj->unk40[obj->cursorC4 & 0x7F] & 0x7F;

        if ((obj->cursorC4 & 0x7F) < obj->countAA)
        {
            tailTile = 0x1CC + gItemTable[item].tile2;
            carriedCount = gParty->items[item];
        }
        else if (obj->countAA <= (obj->cursorC4 & 0x7F) && (obj->cursorC4 & 0x7F) < obj->countAA + obj->countAE
                 && obj->countAE != 0)
        {
            tailTile = 0x1DA + gRowTable[item].wearers11;
            carriedCount = gParty->gearCount[item];
        }
        else if (obj->countAA + obj->countAE <= (obj->cursorC4 & 0x7F) && (obj->cursorC4 & 0x7F) < obj->countA8
                 && obj->countAC != 0)
        {
            tailTile = 0x1DA;
            carriedCount = gParty->gearCCount[item];
        }
        oam = (u32)draw_sprite((u16 *)oam, 0xC0, 0x2C, 0, 0, 0, tailTile, 2, 2, 0, 0);
        oam = draw_decimal_sprites(9, carriedCount, oam, 0xC0, 0x30, 2, -1, -1);
    }

cursor:
    if (obj->cursorC4 & 0x80)
    {
        if (!(obj->flagsBE & 1) || obj->flagsBD == 0)
        {
            oam = draw_decimal_sprites(9, obj->amountC2, oam, 0x9C, 0x68, 3, -1, -1);
            oam = (u32)draw_sprite((u16 *)oam, 0xB3, 0x6D, 0, 0, 0, 0x4C, 1, 0, 0, 0);
            if (obj->maxC3 > 1)
            {
                s32 n;

                for (n = 0; n < 2; n++)
                    oam = (u32)draw_sprite((u16 *)oam, 0xA4, 0x64 + n * 0x13, 0, 0, 0, 0x67, 0, 2, 0, n);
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
                u8 worn[2] = { gParty->bros[obj->unkC1].gear[1], gParty->bros[obj->unkC1].gear[0] };
                if ((obj->unkC0 & 0x7F) == 0)
                {
                    oam = (u32)draw_sprite((u16 *)oam, 8, 0x64, 0, 1, 2, 0xC0, 2, 2, 0, 0);
                    oam = (u32)draw_sprite((u16 *)oam, 0x70, 0x64, 0, 1, 2, 0xD8, 2, 2, 0, 0);
                    oam = draw_decimal_sprites(9, gParty->bros[obj->unkC1].maxHp, oam, 0x28, 0x64, 3, -1, -1);
                    oam = draw_decimal_sprites(9, gParty->bros[obj->unkC1].speed, oam, 0x90, 0x64, 3, -1, -1);
                    oam = draw_party_stats(oam, obj->unkC1, worn[obj->unkC0 & 0x7F],
                                           obj->unk40[obj->cursorC4 & 0x7F] & 0x7F, 1);
                }
                else if ((obj->unkC0 & 0x7F) == 1)
                {
                    oam = (u32)draw_sprite((u16 *)oam, 8, 0x64, 0, 1, 2, 0xC8, 2, 2, 0, 0);
                    oam = (u32)draw_sprite((u16 *)oam, 0x70, 0x64, 0, 1, 2, 0xD0, 2, 2, 0, 0);
                    oam = draw_decimal_sprites(9, gParty->bros[obj->unkC1].maxBp, oam, 0x28, 0x64, 3, -1, -1);
                    oam = draw_decimal_sprites(9, gParty->bros[obj->unkC1].pow, oam, 0x90, 0x64, 3, -1, -1);
                    oam = draw_party_stats_2(oam, obj->unkC1, worn[obj->unkC0 & 0x7F],
                                             obj->unk40[obj->cursorC4 & 0x7F] & 0x7F, 1);
                }
            }
            oam = (u32)draw_sprite((u16 *)oam, 0x1C, 0x46, 0, 0, 1, 0x14E, 1, 0, 0, 0);
            oam = (u32)draw_sprite((u16 *)oam, 0x6C, 0x46, 0, 0, 1, 0x152, 1, 0, 0, 0);
        }
    }
    return oam;
}
