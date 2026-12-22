/* The Game Over screen, the logos at the start, the title screen, and the set-up of the serial link for
 * Mario Bros. */

#include "global.h"
#include "struct/party.h"
#include "struct/lang_text.h"
#include "struct/sys.h"
#include "struct/byte_bits.h"
#include "struct/bro_stats.h"
#include "struct/save_ctl.h"
#include "struct/save_file.h"
#include "struct/reset_info.h"
#include "struct/room_exit.h"
#include "struct/sprite.h"
#include "struct/oam_node.h"
#include "gfx/sprite_parts.h"
#include "menu/party_stats.h"
#include "scene/obj_blocks.h"
#include "scene/sprite_nodes.h"
#include "system/save_game.h"
#include "system/agb_main.h"
#include "system/ram_routines.h"
#include "hero/hero_follow.h"
#include "scene/pair_frame.h"
#include "scene/scene_modes.h"
#include "scene/scene_obj.h"
#include "scene/scene_obj_update.h"
#include "scene/scene_overlay.h"
#include "system/link_window.h"
#include "system/save_slots.h"
#include "text/window.h"
#include "text/text_printer.h"
#include "system/umull_high.h"
#include "agb/libagbsyscall.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/io_shadow.h"
#include "struct/task.h"
#include "struct/room.h"

extern void (*gRamDecompressRoutine)(const void *src, void *dst);

/* One choice of a Game Over screen (gStyleRecordPtrs[style]). */
struct GameOverChoice
{
    struct RoomExit exit; /* where it goes on */
    u8 **text; /* one per language */
};

/* The Game Over screen: the first choice loads the save, the others go on in a room. */
struct GameOver
{
    struct Task task;
    u16 timer; /* fades */
    u8 filler1E[0x20 - 0x1E];
    void *canvasBuf;
    void *canvas; /* canvasBuf, aligned to 32 bytes */
    void *textDriver;
    struct TextPrinter *printer;
    struct Task *drawTask; /* textbox_draw_oam */

    union
    {
        u8 byte;

        struct
        {
            u8 hasSave : 1;
            u8 showsParty : 1; /* the bros as they are, not as they were saved */
            u8 rest : 6;
        } __attribute__((packed)) bits;
    } __attribute__((packed)) flags;

    u8 style;
    s8 cursor;
    u8 firstChoice; /* 1 without a save */
    u8 lastChoice;
    u8 hud[4]; /* PartySpriteRec.hud of the bros in the save, then of those in the party */
    u8 filler3D[0x40 - 0x3D];
    struct SaveData *save; /* of the slot in use, or NULL */
    struct Sprite *cursorSprite;
    struct Sprite *broSprites[4]; /* like hud */
    struct Sprite *signs[4];
};

/* GameOver.task.state */
enum GameOverState
{
    GAME_OVER_START,
    GAME_OVER_FADE_IN,
    GAME_OVER_CHOOSE,
    GAME_OVER_LOAD_SAVE, /* after a fade out */
    GAME_OVER_GO_ON
};

extern const u8 gOverlayVtable[];
extern const u8 gChildVtable[];
extern struct GameOverChoice *gStyleRecordPtrs[];
extern const u8 gTagGodr[];
extern const u8 gTagDstw[];
extern const u8 gGameOverTextEnEs[];
extern const u16 gOverlayOamTemplate[]; /* x and y of GameOver.signs */
extern const u8 gTagBbwf[];
extern const u8 gTagBbwi[];
extern const u8 gTagBbww[];
extern const u8 gOverlayPalA[];
extern const u8 gOverlayPalB[];
extern u16 gObjPalette12Shadow[];

struct GameOver *overlay_init(struct GameOver *obj, u8 kind, const void *tag, u8 style)
{
    struct GameOverChoice *choice;
    struct Task *child;
    void *gfx;
    void *src;
    s32 size;
    u16 slots;
    s32 i;
    s32 j;
    s32 k;
    struct Party *party;
    u32 hide;
    u32 id;
    u8 voiceId;
    u16 more;
    u16 *map;
    u16 tile;
    s32 row;
    s32 x;
    struct TextPrinter *tr;
    void *text;
    u8 *lang;
    u16 *pal = (u16 *)gBgPaletteShadow;
    u32 zero;

    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gOverlayVtable;
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
    REG_BUF_BLDY = 0x10;
    REG_BUF_DISPCNT = 0;
    frame_update();
    choice = gStyleRecordPtrs[style];
    gSys.tickOn = 0;
    obj->flags.bits.hasSave = save_slot_in_use();
    obj->save = obj->flags.bits.hasSave ? &gSaveImageBuf->slots[gSaveSlotCtl.bits.slot].data : NULL;
    obj->style = style;
    obj->firstChoice = !obj->flags.bits.hasSave;
    obj->lastChoice = 1;
    while (!(choice[obj->lastChoice - 1].exit.last))
        obj->lastChoice++;
    obj->cursor = obj->firstChoice;
    obj->timer = 0x10;
    obj->flags.bits.showsParty = obj->flags.bits.hasSave ^ 1;
    child = heap_alloc2(sizeof(struct Task), 0, gTagGodr, 0);
    task_insert(child, 8, gTagGodr);
    child->vtable = gChildVtable;
    obj->drawTask = child;
    child->parent = &obj->task;
    gfx = heap_alloc(0x8000, 1, gTagDstw, 0);
    slots = 0;
    src = (void *)rom_table_entry(0x25, NULL);
    gRamDecompressRoutine(src, gfx);
    CpuFastCopy(gfx, (void *)0x06004000, read_varlen_plus1(src));
    src = (void *)rom_table_entry(0x2D, NULL);
    gRamDecompressRoutine(src, gfx);
    CpuFastCopy(gfx, (void *)0x0600C800, read_varlen_plus1(src));
    src = (void *)rom_table_entry(gSys.gbPlayer == 0 ? 0x2B : 0x2C, &size);
    {
        u32 n = (size / 4) & 0x1FFFFF;

        cpu_fast_set(src, pal, n);
    }
    gSys.bgPalDirty = 0xFFFF;
    gRamDecompressRoutine(gGameOverTextEnEs, gfx);
    CpuFastCopy(gfx, (void *)0x06010000, read_varlen_plus1(gGameOverTextEnEs));
    src = (void *)rom_table_entry(6, NULL);
    gRamDecompressRoutine(src, gfx);
    refresh_hud_tiles(gfx);
    CpuFastCopy(gfx, (void *)0x06010400, read_varlen_plus1(src));
    gUnpackTailRoutine = NULL;
    if (gfx != NULL)
        heap_free_a(gfx);
    init_obj_09a8(0x4000, 0, 0, 0);
    find_or_alloc_obj_slots(5, 0x6003, 0, 0, 0, &slots, -1);
    find_or_alloc_obj_slots(5, 0x6002, 0, 0, 0, &slots, -1);
    obj->cursorSprite = create_obj_de4(5, 0x6005, 1, -1, -1, -1, -1);
    obj_load_record(obj->cursorSprite, 0, -1, NULL, 0);
    sprite_update_cd0(obj->cursorSprite);
    obj->cursorSprite->x = 0x20;
    obj->cursorSprite->y = obj->cursor * 28 + 0x31;
    zero = 0;
    for (i = obj->flags.bits.hasSave ? 0 : 2; i < 4; i++)
    {
        party = i < 2 ? &obj->save->party : gParty;
        hide = 0;
        if (i < 2)
        {
            if (!obj->save->room.together && !obj->save->room.switching)
                hide = obj->save->room.leader != i;
        }
        else
        {
            struct Room *room = (struct Room *)obj->task.parent;

            if (!room->together && !room->switching && room->leader != (i & 1))
                hide = 1;
        }
        if (!hide)
        {
            id = party->sprites[i & 1].spriteId;
            if (id == 0)
                id = !(i & 1) ? 0x1001 : 0x1002;
        }
        else
            id = 0x6006;
        obj->broSprites[i] = create_obj_de4(0, id, 1, -1, -1, -1, -1);
        obj_load_record(obj->broSprites[i], !hide ? party->sprites[i & 1].record : (i & 1), -1, NULL, 0);
        obj_load_record(obj->broSprites[i], obj->broSprites[i]->anim, !hide ? party->sprites[i & 1].frame : 0,
                        NULL, 0);
        {
            struct Sprite *s = obj->broSprites[i];
            u32 flip = party->sprites[i & 1].flipped;

            s->oam.bits.flipX = flip;
        }
        obj->broSprites[i]->oam.bits.flipY = party->sprites[i & 1].bit1;
        do
        {
            obj->broSprites[i]->x = (i & 1) ? 0x94 : 0xBC;
        } while (0);
        obj->broSprites[i]->y = 0x68;
        obj->broSprites[i]->flags.bits.hold = 1;
        {
            struct Sprite *s = obj->broSprites[i];

            s->priority.bits.prio3 = 3;
            s->priority.bits.prio2 = 3;
            s->priority.bits.prio1 = 3;
            s->priority.bits.prio0 = 3;
        }
        obj->hud[i] = party->sprites[i & 1].hud;
    }
    sprite_update_cd0(obj->broSprites[obj->flags.bits.showsParty * 2]);
    sprite_update_cd0(obj->broSprites[obj->flags.bits.showsParty * 2 + 1]);
    for (j = 0; j < 4; j++)
    {
        obj->signs[j] = create_obj_de4(5, 0x6005, 1, -1, -1, -1, -1);
        obj_load_record(obj->signs[j], j + 3, -1, NULL, 0);
        sprite_update_cd0(obj->signs[j]);
        obj->signs[j]->x = gOverlayOamTemplate[j * 2];
        obj->signs[j]->y = gOverlayOamTemplate[j * 2 + 1];
        obj->signs[j]->flags.byte |= 0x10; /* hold */
    }
    obj->textDriver = heap_alloc((u32)umull_high - (u32)iwram_overlay, 0, gTagBbwf, 1);
    text_printer_init(obj->textDriver, gDriverParams);
    obj->printer = heap_alloc2(0x14, 0, gTagBbwi, 1);
    obj->canvasBuf = heap_alloc(0x201F, 1, gTagBbww, 1);
    obj->canvas = (void *)(((u32)obj->canvasBuf + 0x1F) & 0xFFFFFFE0);
    /* This call passes the margins and the spacing as full words. */
    ((void (*)(struct TextPrinter *, void *, u32, u32, u32, u32, u32, u32, u32, u32))text_printer_setup)(
        obj->printer, obj->canvas, 0x10, 0x20, zero, zero, 1, 2, 5, zero);
    if (obj->flags.bits.hasSave)
    {
        text_set_string(obj->printer, 0, 0x2B, LANG_TEXT(0x110DE4) + 2);
        do
        {
            struct TextPrinter *voice = obj->printer;
            u8 *d = voice->text;

            if (d[0] == 0xFF && d[1] == 0x0B && d[2] == 1)
                voice->text = d + 3;
        } while ((text_print_char(obj->printer) << 16) != 0);
    }
    voiceId = 0x45;
    choice = gStyleRecordPtrs[style];
    lang = &gSysLang;
next:
    text_set_string(obj->printer, 0, voiceId, choice->text[*lang] + 2);
    do
    {
        struct TextPrinter *voice = obj->printer;
        u8 *d = voice->text;
        u8 c = d[0];

        tr = voice;
        if (c == 0xFF && d[1] == 0x0B && d[2] == 1)
            tr->text = d + 3;
        more = text_print_char(tr);
    } while (more != 0);
    do
    {
        if (choice->exit.last)
            goto done;
    } while (0);
    choice++;
    voiceId += 0x1A;
    goto next;
done:
    CpuFastCopy(obj->canvas, (void *)0x06000000, 0x2000);
    MEM_FILL(0, obj->canvas, 0x1800);
    text_printer_setup(obj->printer, obj->canvas, 0x20, 0x20, 0, 0, 1, 2, 0xB, 3);
    if (obj->flags.bits.hasSave)
    {
        struct SaveRoom *room = &obj->save->room;

        text = (void *)area_table_lookup_081240AC(room->bros[room->leader].room);
        text_set_string(obj->printer, 0, 0, text);
        do
        {
            struct TextPrinter *voice = obj->printer;
            u8 *d = voice->text;
            u8 c = d[0];

            tr = voice;
            if (c == 0xFF)
            {
                if (d[1] == 0)
                    tr->text = d + 2;
                else if (d[1] == 0x0B && d[2] == 1)
                    tr->text = d + 3;
            }
        } while ((u16)text_print_char(tr) != 0);
    }
    for (k = 0; k < obj->lastChoice;)
    {
        text = (void *)area_table_lookup_081240AC(gStyleRecordPtrs[obj->style][k].exit.room);
        text_set_string(obj->printer, 0, ++k << 4, text);
        do
        {
            struct TextPrinter *voice = obj->printer;
            u8 *d = voice->text;
            u8 c = d[0];

            tr = voice;
            if (c == 0xFF)
            {
                if (d[1] == 0)
                    tr->text = d + 2;
                else if (d[1] == 0x0B && d[2] == 1)
                    tr->text = d + 3;
            }
        } while ((u16)text_print_char(tr) != 0);
    }
    CpuFastCopy(obj->canvas, (void *)0x06002000, 0x1800);
    map = obj->canvasBuf;
    tile = 0xE000;
    MEM_FILL(0, map, 0x400);
    row = 0;
    do
    {
        s32 nextRow = row + 1;
        s32 col;

        for (col = 0; col < 16; col++)
            *map++ = tile++;
        map += 16;
        row = nextRow;
    } while (row < 16);
    CpuFastCopy(obj->canvasBuf, (void *)0x0600C000, 0x400);
    map = obj->canvasBuf;
    tile = 0xE100;
    MEM_FILL(0, map, 0x180);
    for (row = 0; row < 6; row++)
        for (x = 0; x < 32; x++)
            *map++ = tile++;
    CpuFastCopy(obj->canvasBuf + obj->cursor * 0x80, (void *)0x0600C400, 0x80);
    gUnpackTailRoutine = decompress_routine_tail;
    CpuFastCopy(gSys.gbPlayer == 0 ? gOverlayPalB : gOverlayPalA, gObjPalette12Shadow, 0x20);
    gSys.objPalDirty = 0xFFFF;
    *(u16 *)gBgPaletteShadow = 0;
    gSys.bgPalDirty |= 1;
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
    REG_BUF_BLDY = 0x10;
    REG_BUF_BG2CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(24);
    REG_BUF_BG3CNT = BGCNT_PRIORITY(2) | BGCNT_CHARBASE(1) | BGCNT_SCREENBASE(25);
    REG_BUF_BG2VOFS = REG_BUF_BG2HOFS = 0;
    REG_BUF_BG3VOFS = REG_BUF_BG3HOFS = 0;
    set_slot_target(1, 0x1E, -1);
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
    return obj;
}

extern void *gMapScrollBuf; /* map scroll buffer (gMapScrollTag): see struct HblankScroll */
extern const u8 gScrollGroupEnd[]; /* last scanline of each scroll group */

/* The map scroll buffer. groupPos[] are the layers' scroll positions (24.8 fixed point, the first four
 * scroll every frame); lineHofs[0] is the BG1 horizontal offset of the first scanline, and
 * lineHofs[1..] is the HBlank DMA source for the rest. */
struct HblankScroll
{
    s32 groupPos[5];
    u16 lineHofs[160];
};

/* The logos at the start: Mario and Luigi run into Nintendo's logo, which falls down to them, and fly off, then
 * the developer's logo shows. */
struct LogoScene
{
    struct Task task;
    s8 timer;
    u8 brosMove : 1;
    u8 rest1D : 7;
    u8 filler1E[0x20 - 0x1E];
    s32 logoY; /* these are 24.8 */
    s32 marioX;
    s32 luigiX;
    s32 marioY;
    s32 luigiY;
    s32 gravity;
    s32 speedY;
    struct Task *drawTask; /* flip_oam_buffer */
    struct Sprite *mario;
    struct Sprite *luigi;
    struct Sprite *developer; /* its logo */
};

/* LogoScene.task.state */
enum LogoState
{
    LOGO_FALL,
    LOGO_SHAKE,
    LOGO_HOLD,
    LOGO_FADE_OUT,
    DEVELOPER_FADE_IN,
    DEVELOPER_HOLD,
    DEVELOPER_FADE_OUT
};

extern u8 gMapSceneClass[];
extern u8 gMapScrollTag[];
extern u8 gDigitsObjTag[];
extern u8 gGfxWorkBlockTag[];
extern u8 gTitleSkyCopyright[];
extern u8 gSharedBg083a61ec[];
extern u8 gMapStartBg0Map[];
extern u8 gMapStartBg1Map[];
extern u8 gMapStartBg2Map[];
extern u8 gMapStartFirstObjectByLang[];
extern u8 gMapStartObjectTable[];
extern u8 gMapPaletteA[];
extern u8 gMapPaletteB[];

/* overlay_free, inlined where the screen deletes itself. */
static inline void overlay_delete(struct GameOver *obj, u32 flags)
{
    obj->task.vtable = gOverlayVtable;
    if (obj->drawTask != 0)
        task_remove(obj->drawTask, 3);
    if (obj->canvasBuf != 0)
        heap_free_a(obj->canvasBuf);
    if (obj->textDriver != 0)
        heap_free_a(obj->textDriver);
    heap_free_b(obj->printer);
    run_pending_obj_callbacks();
    task_remove(&obj->task, flags);
}

void overlay_update(struct GameOver *obj)
{
    switch (obj->task.state)
    {
    case GAME_OVER_START:
        obj->task.state = GAME_OVER_FADE_IN;
        break;

    case GAME_OVER_FADE_IN:
    {
        s32 timer = obj->timer - 1;

        obj->timer = timer;
        gBgRequestPtr->evy = timer;
        if (gBgRequestPtr->evy == 0)
        {
            obj->timer = 60;
            obj->task.state++;
        }
        break;
    }

    case GAME_OVER_CHOOSE:
        if (gSys.keys[0].pressed & A_BUTTON)
        {
            obj->timer = 0x10;
            set_slot_fields(1, 0, 0x20);
            set_slot_value(10, -1);
            obj->task.state = (obj->cursor == 0) ? GAME_OVER_LOAD_SAVE : GAME_OVER_GO_ON;
        }
        else
        {
            s32 prev = obj->cursor;
            u32 old;
            s32 idx;

            if (gSys.keys[0].fired & DPAD_UP)
            {
                if ((--obj->cursor) < obj->firstChoice)
                {
                    obj->cursor = obj->lastChoice;
                }
                set_slot_value(0x5F, -1);
            }
            else if (gSys.keys[0].fired & DPAD_DOWN)
            {
                if ((++obj->cursor) > obj->lastChoice)
                {
                    obj->cursor = obj->firstChoice;
                }
                set_slot_value(0x5F, -1);
            }
            old = obj->flags.byte >> 1;
            old = old & 1;
            obj->flags.bits.showsParty = obj->cursor != 0;
            if (obj->flags.bits.showsParty != old)
            {
                idx = obj->flags.bits.showsParty * 2;
                sprite_update_cd0(obj->broSprites[idx]);
                sprite_update_cd0(obj->broSprites[(obj->flags.bits.showsParty * 2) + 1]);
                obj_release_slots(obj->broSprites[old * 2]);
                obj_release_slots(obj->broSprites[(old * 2) + 1]);
            }
            if (prev != obj->cursor)
            {
                dma_copy_or_queue(obj->canvasBuf + (obj->cursor * 0x80), (void *)0x0600C400, 0x80, 0x20, 0);
            }
            obj->cursorSprite->y = (obj->cursor * 0x1A) + 0x31;
        }
        break;

    case GAME_OVER_LOAD_SAVE:
    {
        s32 timer = obj->timer - 1;

        obj->timer = timer;
        if (obj->timer == 0)
        {
            slot_reset(1);
            if (obj != NULL)
            {
                overlay_delete(obj, 3);
            }
            if (obj->task.parent != NULL)
            {
                obj_teardown_subs((struct Room *)obj->task.parent, 3);
            }
            state_free();
            gBgRequestPtr->effect = 0;
            gSaveSlotCtl.bits.bit1 = 1;
            MEM_FILL(0, gSaveData, sizeof(struct GameVars));
            load_save_slot();
            state_load();
            set_sys24_request(gSaveImageBuf->slots[gSaveSlotCtl.bits.slot].data.playTime);
            link_window_open(1);
            return;
        }
        gBgRequestPtr->evy = 0x10 - timer;
        break;
    }

    case GAME_OVER_GO_ON:
    {
        s32 timer = obj->timer - 1;

        obj->timer = timer;
        if (obj->timer == 0)
        {
            struct GameOverChoice *rec = &gStyleRecordPtrs[obj->style][obj->cursor - 1];
            struct Room *owner = (struct Room *)obj->task.parent;
            struct BroStats *bros;
            u16 *wait;
            s32 zero;

            slot_reset(1);
            if (obj != NULL)
            {
                overlay_delete(obj, 3);
            }
            set_flags_2_3(&owner->task);
            owner->exit = &rec->exit;
            wait = &owner->fadeColour;
            zero = 0;
            *wait = zero;
            owner->startsBattle = 0;
            owner->tornDown = 0;
            if (owner->backup->taken)
            {
                obj_pack_attrs(owner);
            }
            if ((!owner->together && owner->unk208_7))
            {
                follow_anchor(owner, 1);
            }
            pair_set_mode(owner, PAIR_MOVE_NONE, 0);
            draw_entity_sprite(owner);
            owner->unkF8_2 = 1;
            gSys.tickOn = 1;
            bros = (struct BroStats *)gParty;
            bros[0].hp = bros[0].maxHp;
            bros[0].bp = bros[0].maxBp;
            bros[1].hp = bros[1].maxHp;
            bros[1].bp = bros[1].maxBp;
            return;
        }
        gBgRequestPtr->evy = 0x10 - timer;
        break;
    }
    }

    update_obj_list();
}

/* Draws the Game Over screen's sprites, and the bros' levels, the time, the coins and the bros' faces of the
 * save or of the party, whichever the cursor is on. */
void textbox_draw_oam(struct Task *task)
{
    struct GameOver *screen = (struct GameOver *)task->parent;
    u16 *oam = gSys.oamCur;
    u8 *hud;
    u32 playTime;
    struct Party *party;
    u32 seconds;

    oam[0] = 0x4000;
    oam[1] = 0x8080;
    if (gSys.lang == 4)
        oam[2] = 0xC010;
    else
        oam[2] = 0xC000;
    oam += 4;
    oam[0] = 0x4000;
    oam[1] = 0x80A0;
    if (gSys.lang == 4)
        oam[2] = 0xC018;
    else
        oam[2] = 0xC008;
    oam += 4;
    if (!screen->flags.bits.showsParty)
        party = &screen->save->party;
    else
        party = gParty;
    if (!screen->flags.bits.showsParty)
        playTime = screen->save->playTime;
    else
        playTime = gSys.playTime;
    hud = screen->hud;
    if (screen->flags.bits.showsParty)
        hud = &screen->hud[2];
    oam = draw_two_values(oam, party->bros[0].level, party->bros[1].level, 0);
    seconds = UDIV(playTime, 60 * 60);
    oam = text_sprites_b(oam, UDIV(seconds, 60), UMOD(seconds, 60), party->coins);
    obj_list_pass_0a8c();
    gSpriteSortRoutine(gObjLists.buf3C, gObjLists.buf3C + 0xA14);
    oam = gSpriteEmitRoutine(gObjLists.buf3C, oam);
    oam = draw_member_status(oam, hud[0], hud[1]);
    gSys.oamCur = oam;
}

/* Destructor of the Game Over screen (flags & 1: frees it too) */
void overlay_free(struct GameOver *obj, u32 flags)
{
    obj->task.vtable = gOverlayVtable;
    if (obj->drawTask != NULL)
    {
        task_remove(obj->drawTask, 3);
    }
    if (obj->canvasBuf != NULL)
    {
        heap_free_a(obj->canvasBuf);
    }
    if (obj->textDriver != NULL)
    {
        heap_free_a(obj->textDriver);
    }
    heap_free_b(obj->printer);
    run_pending_obj_callbacks();
    task_remove(&obj->task, flags);
}

/* Makes obj the task that draws the Game Over screen. */
struct Task *overlay_child_init(struct Task *obj, u8 kind, u8 *data)
{
    task_insert(obj, kind, data);
    obj->vtable = gChildVtable;
    return obj;
}

extern u8 gSceneStepClass[];
extern u8 gSceneChildClass[];
extern const u8 gNintendoLogo[];
extern const u8 gSceneBgMapA[];
extern const u8 gSceneBgMapB[];
extern const u8 gDeveloperLogoCorporationMap[];
extern const u8 gScenePalette[];

/* Starts the logos. */
struct LogoScene *scene_create(struct LogoScene *obj, u32 prio, const void *tag)
{
    struct Task *child;
    u8 *block;
    struct ScoreRecord *record;

    task_insert(&obj->task, prio, tag);
    obj->task.vtable = gSceneStepClass;
    *(u16 *)BG_PLTT_BUF = 0x7FFF;
    gSys.bgPalDirty = 1;
    REG_BUF_DISPCNT = 0;
    frame_update();
    child = heap_alloc2(sizeof(struct Task), 0, gDigitsObjTag, 0);
    task_insert(child, 8, gDigitsObjTag);
    child->vtable = gSceneChildClass;
    obj->drawTask = child;
    child->parent = &obj->task;
    gUnpackTailRoutine = NULL;
    init_obj_09a8(0, 0, 0, 0x80);
    ((struct {
        u8 lo2 : 2;
        u8 b2 : 1;
        u8 rest : 5;
    } *)&gObjLists)
        ->b2 = 1;
    obj->mario = create_obj_de4(2, 0x1001, 1, -1, -1, -1, -1);
    obj_load_record(obj->mario, 0xC, -1, NULL, 0);
    obj->mario->x = 0x50;
    obj->mario->y = 0xFFDD;
    obj->mario->oam.flip.x = 1;
    obj->luigi = create_obj_de4(2, 0x1002, 1, -1, -1, -1, -1);
    obj_load_record(obj->luigi, 0xC, -1, NULL, 0);
    obj->luigi->x = 0xA0;
    obj->luigi->y = 0xFFDD;
    obj->developer = create_obj_de4(7, 0x814F, 1, -1, -1, -1, -1);
    obj_load_record(obj->developer, 0, -1, NULL, 0);
    obj->developer->x = 0x78;
    obj->developer->y = 0x4A;
    lookup_or_alloc_13b4(0, 0x100D, -1, 1);
    lookup_or_alloc_13b4(0, 0x100E, -1, 1);
    obj->marioX = 0x5000;
    obj->marioY = 0xFFFFDD00;
    obj->luigiX = 0xA000;
    obj->luigiY = 0xFFFFDD00;
    block = heap_alloc(0x8000, 1, gGfxWorkBlockTag, 0);
    gRamDecompressRoutine(gNintendoLogo, block);
    CpuFastCopy(block, (void *)0x06008000, (u32)read_varlen_plus1(gNintendoLogo));
    CpuFastCopy(gSceneBgMapA, (void *)0x0600E000, 0x500);
    CpuFastFill(0, (void *)0x0600E500, 0x300);
    gRamDecompressRoutine(gDeveloperLogoCorporationMap, block);
    CpuFastCopy(block, (void *)0x0600C000, (u32)read_varlen_plus1(gDeveloperLogoCorporationMap));
    CpuFastCopy(gSceneBgMapB, (void *)0x0600E800, 0x500);
    heap_free_b(block);
    gUnpackTailRoutine = decompress_routine_tail;
    record = ptr_03000ffc_plus_1ff8();
    gResetInfo.score = record->score;
    gResetInfo.phase = record->phase;
    gResetInfo.bootMode = BOOT_NORMAL;
    gResetInfo.easySleep = gSaveImageBuf->opts.easySleep;
    gResetInfo.autoSleep = gSaveImageBuf->opts.autoSleep;
    gResetInfo.lang = gSaveImageBuf->opts.lang;
    gResetInfo.gbPlayer = gSys.gbPlayer;
    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(28);
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 99;
    obj->logoY = 0x6300;
    CpuFastCopy(gScenePalette, (void *)BG_PLTT_BUF, 0x20);
    *(u16 *)BG_PLTT_BUF = 0x7FFF;
    gSys.bgPalDirty = 0xFFFF;
    sprite_update_cd0(obj->mario);
    sprite_update_cd0(obj->luigi);
    obj->speedY = 0;
    obj->gravity = 0x75;
    obj->brosMove = 1;
    obj->task.state = LOGO_FALL;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_OBJ_ON;
    return obj;
}

extern const u8 gTextboxScenePalette[];
extern const u8 gSceneNextTaskTag[];
extern const u8 gTextboxOpenTag[];

/* Runs the logos: moves the bros and Nintendo's logo, fades to the developer's, which a key skips, and goes on to
 * the title screen, or to the choice of the language when there is none yet. */
void scene_step(struct LogoScene *obj)
{
    switch (obj->task.state)
    {
    case LOGO_FALL:
        obj->marioY += obj->speedY;
        obj->luigiY += obj->speedY;
        obj->logoY -= obj->speedY;
        obj->speedY += obj->gravity;
        if (obj->logoY <= 0)
        {
            obj->timer = 0x10;
            obj->logoY = 0;
            obj->speedY = -0x52C;
            set_slot_value(0x86, -1);
            obj->task.state = LOGO_SHAKE;
        }
        break;
    case LOGO_SHAKE:
        if (obj->timer > 10)
            obj->logoY ^= 0x200;
        else
            obj->logoY ^= 0x100;
        if (--obj->timer == 0)
        {
            obj->timer = 100;
            REG_BUF_BG0VOFS = 0;
            obj->task.state = LOGO_HOLD;
        }
        break;
    case LOGO_HOLD:
        if (obj->timer == 0x50)
            set_slot_value(0xDD, -1);
        if (--obj->timer == 0)
        {
            obj->timer = 0x10;
            REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
            REG_BUF_BLDY = 0;
            obj->task.state = LOGO_FADE_OUT;
        }
        break;
    case LOGO_FADE_OUT:
    {
        s32 timer;

        obj->timer--;
        REG_BUF_BLDY = 0x10 - obj->timer;
        timer = obj->timer;
        if (timer == 0)
        {
            obj_release_slots(obj->mario);
            obj_release_slots(obj->luigi);
            CpuFastCopy(gTextboxScenePalette, gBgPaletteShadow, 0x20);
            gSys.bgPalDirty = 0xFFFF;
            REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(3) | BGCNT_SCREENBASE(29);
            sprite_update_cd0(obj->developer);
            obj->developer->flags.bits.hold = 1;
            obj->timer = 0x10;
            obj->task.state = DEVELOPER_FADE_IN;
        }
        break;
    }
    case DEVELOPER_FADE_IN:
    {
        s32 timer;

        obj->timer--;
        REG_BUF_BLDY = obj->timer;
        if (gSys.keys[0].pressed & (A_BUTTON | B_BUTTON | START_BUTTON))
        {
            u32 level = (u8)obj->timer;

            obj->timer = 0x10 - level;
            obj->task.state = DEVELOPER_FADE_OUT;
            break;
        }
        timer = obj->timer;
        if (timer == 0)
        {
            obj->timer = 0x78;
            obj->developer->flags.bits.hold = 0;
            obj->developer->flags.bits.mode = 1;
            obj->task.state = DEVELOPER_HOLD;
        }
        break;
    }
    case DEVELOPER_HOLD:
        if (!(gSys.keys[0].pressed & (A_BUTTON | B_BUTTON | START_BUTTON)) && --obj->timer != 0)
            break;
        obj->timer = 0x10;
        obj->task.state = DEVELOPER_FADE_OUT;
        break;
    case DEVELOPER_FADE_OUT:
    {
        s32 timer;

        obj->timer--;
        REG_BUF_BLDY = 0x10 - obj->timer;
        timer = obj->timer;
        if (timer == 0)
        {
            if (obj != NULL)
            {
                obj->task.vtable = gSceneStepClass;
                run_pending_obj_callbacks();
                if (obj->drawTask != NULL)
                    task_remove(obj->drawTask, 3);
                task_remove(&obj->task, 3);
            }
            if (gSys.lang == LANG_NONE)
            {
                gSys.lang = 0;
                textbox_open(heap_alloc2(0x54, 0, gTextboxOpenTag, 0), 8, (u8 *)gTextboxOpenTag, 1);
            }
            else
            {
                scene_start_task(heap_alloc2(0xE4, 0, gSceneNextTaskTag, 0), 8, (u8 *)gSceneNextTaskTag, 0);
            }
            return;
        }
        break;
    }
    }
    if (obj->task.state <= LOGO_HOLD)
    {
        s32 bgY;

        if (obj->task.state != LOGO_FALL && obj->brosMove)
        {
            obj->marioX -= 0x180;
            obj->luigiX += 0x180;
            obj->marioY += obj->speedY;
            obj->luigiY += obj->speedY;
            obj->speedY += obj->gravity;
            if (obj->marioY > 0x5DFF)
            {
                obj->marioY = 0x5E00;
                obj->luigiY = 0x5E00;
                setup_obj_10bc(obj->mario, 2, 0x100D, 1, -1, -1, -1, -1);
                obj_load_record(obj->mario, 0, -1, NULL, 0);
                sprite_update_cd0(obj->mario);
                obj->mario->oam.flip.x ^= 1;
                obj->mario->flags.bits.mode = 1;
                setup_obj_10bc(obj->luigi, 2, 0x100E, 1, -1, -1, -1, -1);
                obj_load_record(obj->luigi, 0, -1, NULL, 0);
                sprite_update_cd0(obj->luigi);
                obj->luigi->flags.bits.mode = 1;
                obj->brosMove = 0;
            }
        }
        bgY = obj->logoY / 256;
        REG_BUF_BG0VOFS = bgY;
        obj->mario->x = obj->marioX / 256;
        obj->mario->y = obj->marioY / 256;
        obj->luigi->x = obj->luigiX / 256;
        obj->luigi->y = obj->luigiY / 256;
    }
    update_obj_list();
}

/* bg_affine_set's source and result (BgAffineSet). */
struct BgAffineSrc
{
    s32 texX;
    s32 texY;
    s16 scrX;
    s16 scrY;
    s16 sx;
    s16 sy;
    u16 alpha;
    u8 filler12[2];
};

struct BgAffineDst
{
    s16 pa;
    s16 pb;
    s16 pc;
    s16 pd;
    s32 dx;
    s32 dy;
};

/* Task that draws the title screen's sprites and the record of Mario Bros. */
struct TitleRecord
{
    struct Task task;
    u8 score[6]; /* decimal digits, the first is the highest */
    u8 phase[2];
};

/* A part of the title that flies in and grows; then a table makes it wobble. */
struct TitleZoom
{
    s16 t; /* speed, then the row of the table */
    u8 filler2[2];
    s32 y;
    s32 scaleX; /* 0x100: normal */
    s32 scaleY;
};

#define TITLE_PARTS 6

/* TitleScreen.sprites */
enum TitleSprite
{
    TITLE_PROMPT, /* "press start" */
    TITLE_CURSOR,
    TITLE_ENTRIES, /* three of them */
    TITLE_HERO = 5, /* falls in and throws the title up */
    TITLE_ZOOM2,
    TITLE_ICON, /* of the entry under the cursor */
    TITLE_ZOOM1
};

/* TitleScreen.task.state */
enum TitleState
{
    TITLE_FADE_IN,
    TITLE_INTRO,
    TITLE_WAIT,
    TITLE_PRESS_START,
    TITLE_OPEN_MENU,
    TITLE_MENU,
    TITLE_LEAVE
};

/* The title screen with the main menu: the game, Mario Bros. and the options (scene_start_task). */
struct TitleScreen
{
    struct Task task;
    s8 timer;
    u8 iconAnim : 2; /* 0: comes, 1: rests, 2: goes */
    u8 fadeNext : 2; /* index of the state after TITLE_FADE_IN */
    u8 skipping : 1; /* fades out of the intro */
    u8 canSkip : 1;
    u8 row : 2; /* the cursor jumps up to it */
    u8 filler1E[2];
    s32 heroX; /* 24.8, like the others */
    s32 heroY;
    s16 heroSpeedX;
    s16 heroSpeedY;
    struct TitleZoom zooms[3]; /* BG2, TITLE_ZOOM1 and TITLE_ZOOM2 */
    s16 promptSpeed;
    u8 filler5E[2];
    s32 promptY;
    s32 cursorX;
    s32 cursorY;
    s16 cursorSpeedX;
    s16 cursorSpeedY;
    u8 filler70[0x80 - 0x70];
    s8 parts[TITLE_PARTS]; /* step of the hero, the zooms, the prompt and the cursor; < 0: does not move */
    u16 frame; /* since the hero's last step began */
    u8 filler88[0x94 - 0x88];
    struct BgAffineSrc affSrc; /* BG2 */
    struct BgAffineDst affDst;
    struct TitleRecord *record;
    s8 cursor;
    u8 fillerBD[3];
    struct Sprite *sprites[9]; /* enum TitleSprite */
};

/* Starts the title screen: with its intro when mode is 0, else at the menu with the cursor on entry mode - 1. */
struct TitleScreen *scene_start_task(struct TitleScreen *obj, u32 prio, u8 *tag, u32 mode)
{
    struct Sys *sys;
    struct ScoreRecord *record;
    void *block;
    u16 *first;
    u16 *tbl;
    u32 code;
    u32 i;
    u8 *palette;
    task_insert(&obj->task, prio, tag);
    obj->task.vtable = gMapSceneClass;
    *(u16 *)gBgPaletteShadow = 0x7FFF;
    sys = &gSys;
    sys->bgPalDirty = 1;
    REG_BUF_DISPCNT = 0;
    frame_update();
    sys->keys[0].interval = 8;
    record = ptr_03000ffc_plus_1ff8();
    gResetInfo.score = record->score;
    gResetInfo.phase = record->phase;
    gResetInfo.bootMode = BOOT_NORMAL;
    gResetInfo.easySleep = gSaveImageBuf->opts.easySleep;
    gResetInfo.autoSleep = gSaveImageBuf->opts.autoSleep;
    gResetInfo.lang = gSaveImageBuf->opts.lang;
    gResetInfo.gbPlayer = sys->gbPlayer;
    gMapScrollBuf = (u8 *)heap_alloc2(0x154, 0, gMapScrollTag, 1);
    STORE_NEW(obj->record, set_obj_digits(heap_alloc2(0x24, 0, gDigitsObjTag, 0), 8, gDigitsObjTag,
                                          gResetInfo.score, gResetInfo.phase));
    obj->record->task.parent = &obj->task;
    obj->cursor = (mode != 0) ? (mode - 1) : 0;
    obj->iconAnim = 0;
    obj->timer = 0x10;
    obj->skipping = 0;
    obj->canSkip = 1;
    obj->parts[0] = 0;
    for (i = 1; i < 6; i++)
        obj->parts[i] = 0xFF;
    gUnpackTailRoutine = NULL;
    block = heap_alloc(0x8000, 1, gGfxWorkBlockTag, 0);
    gRamDecompressRoutine(gTitleSkyCopyright, block);
    CpuFastCopy(block, (void *)0x06000000, (u32)read_varlen_plus1(gTitleSkyCopyright));
    gRamDecompressRoutine(gSharedBg083a61ec, block);
    CpuFastCopy(block, (void *)0x06004000, (u32)read_varlen_plus1(gSharedBg083a61ec));
    CpuFastCopy(gMapStartBg0Map, (void *)0x0600C000, 0x500);
    CpuFastCopy(gMapStartBg1Map, (void *)0x0600D000, 0x1000);
    CpuFastCopy(gMapStartBg2Map, (void *)0x0600C800, 0x4E0);
    heap_free_b(block);
    init_obj_09a8(0, 0, 0, 0);
    first = (u16 *)gMapStartFirstObjectByLang;
    code = first[gSys.lang];
    tbl = (u16 *)gMapStartObjectTable;
    obj->sprites[TITLE_PROMPT] = create_obj_de4(0, code, tbl[1], -1, -1, -1, -1);
    obj_load_record(obj->sprites[TITLE_PROMPT], 0, -1, NULL, 0);
    for (i = 1; i < 9; i++)
    {
        *(obj->sprites + i) = create_obj_de4(0, tbl[i * 2], tbl[(i * 2) + 1], -1, -1, -1, -1);
        obj_load_record(*(obj->sprites + i), 0, -1, NULL, 0);
    }

    if (mode == 0)
    {
        obj->heroX = 0x7800;
        obj->heroY = 0;
        {
            u32 scale = 0x200;
            obj->heroSpeedY = scale;
        }
        obj_load_record(obj->sprites[TITLE_HERO], 0, 0, NULL, 0);
        obj->sprites[TITLE_HERO]->x = 0x78;
        obj->sprites[TITLE_HERO]->y = 0;
        obj->sprites[TITLE_HERO]->priority.bits.prio0 = 0;
        obj->sprites[TITLE_HERO]->priority.bits.prio1 = 1;
        obj->sprites[TITLE_HERO]->depth = 2;
        sprite_update_cd0(obj->sprites[TITLE_HERO]);
    }
    else
        map_obj_draw_obj_setup_sprites(obj, mode);
    gUnpackTailRoutine = decompress_routine_tail;
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BUF_BLDY = 0x10;
    REG_BUF_BG0CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(24);
    REG_BUF_BG1CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(26) | BGCNT_TXT512x256;
    REG_BUF_BG2CNT =
        BGCNT_PRIORITY(0) | BGCNT_CHARBASE(1) | BGCNT_256COLOR | BGCNT_SCREENBASE(25) | BGCNT_TXT512x256;
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 0;
    REG_BUF_BG1HOFS = 0;
    REG_BUF_BG1VOFS = 0;
    if (gSys.gbPlayer == 0)
        palette = gMapPaletteB;
    else
        palette = gMapPaletteA;
    CpuFastCopy(palette, gBgPaletteShadow, 0x1C0);
    *(u16 *)gBgPaletteShadow = 0x7FFF;
    gSys.bgPalDirty = 0xFFFF;
    gSys.objPalDirty = -1;
    set_irq_callback(2, hblank_scroll_table_dma);
    set_slot_target(0, 0x29, -1);
    if (mode == 0)
    {
        obj->fadeNext = 0;
        REG_BUF_DISPCNT |= DISPCNT_MODE_1 | DISPCNT_OBJ_1D_MAP | DISPCNT_BG1_ON | DISPCNT_OBJ_ON;
    }
    else
    {
        obj->fadeNext = 2;
        REG_BUF_DISPCNT |= DISPCNT_MODE_1 | DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON |
                           DISPCNT_BG2_ON | DISPCNT_OBJ_ON;
    }
    return obj;
}

void scene_reset_sprites(struct TitleScreen *obj)
{
    obj_release_slots(obj->sprites[TITLE_ZOOM2]);
    obj_load_record(obj->sprites[TITLE_ZOOM1], 0, 0, NULL, 0);
    obj->sprites[TITLE_ZOOM1]->x = 0x79;
    obj->sprites[TITLE_ZOOM1]->y = 0x50;
    obj->sprites[TITLE_ZOOM1]->scaleX = 0x100;
    obj->sprites[TITLE_ZOOM1]->scaleY = 0x100;
    obj->sprites[TITLE_ZOOM1]->priority.bits.prio0 = 0;
    obj->sprites[TITLE_ZOOM1]->priority.bits.prio1 = 0;
    obj->sprites[TITLE_ZOOM1]->depth = 2;
    sprite_update_cd0(obj->sprites[TITLE_ZOOM1]);
    obj_load_record(obj->sprites[TITLE_HERO], 2, 0, NULL, 0);
    obj->sprites[TITLE_HERO]->x = 0x78;
    obj->sprites[TITLE_HERO]->y = 0x8C;
    obj->sprites[TITLE_HERO]->priority.bits.prio0 = 0;
    obj->sprites[TITLE_HERO]->priority.bits.prio1 = 1;
    obj->sprites[TITLE_HERO]->depth = 2;
    obj->sprites[TITLE_HERO]->flags.bits.hold = 1;
    sprite_update_cd0(obj->sprites[TITLE_HERO]);
    obj->heroX = 0x7800;
    obj->heroY = 0x8C00;
    obj->canSkip = 0;
    /* plain addresses: reload turns each address load into `adds rX, #d` of the previous one */
    REG_BUF_BG2HOFS = 0;
    REG_BUF_BG2VOFS = 0;
    REG_BUF_BG2PA = 0x100;
    REG_BUF_BG2PB = 0;
    REG_BUF_BG2PC = 0;
    REG_BUF_BG2PD = 0x100;
    REG_BUF_BG2X = 0;
    REG_BUF_BG2Y = 0;
    REG_BUF_BG0CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(24);
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 0;
    REG_BUF_DISPCNT |= DISPCNT_BG0_ON;
    obj->zooms[0].y = 0;
    obj->zooms[0].scaleX = 0x100;
    obj->zooms[0].scaleY = 0x100;
    obj->parts[0] = 0xFF;
}

extern const u8 gAnimTable083a8e38[];

void map_obj_draw_obj_setup_sprites(struct TitleScreen *obj, u32 count)
{
    u8 i;
    s32 j;
    s32 y;
    struct Sprite **slot;
    const u8 *table;
    u8 *lang;
    obj_release_slots(obj->sprites[TITLE_ZOOM2]);
    obj_release_slots(obj->sprites[TITLE_PROMPT]);
    i = 2;
    j = 0;
    table = gAnimTable083a8e38;
    lang = &gSysLang;
    for (y = 0x64; y < 0xA0; i++, j++, y += 20)
    {
        slot = &obj->sprites[i];
        obj_load_record(*slot, table[((*lang) * 3) + j], 0, NULL, 0);
        (*slot)->x = 0xB4;
        (*slot)->y = y;
        sprite_update_cd0(*slot);
    }

    obj_load_record(obj->sprites[TITLE_CURSOR], 0xD, 0, NULL, 0);
    obj->sprites[TITLE_CURSOR]->x = 0x70;
    obj->sprites[TITLE_CURSOR]->y = (obj->cursor * 20) + 0x5C;
    sprite_update_cd0(obj->sprites[TITLE_CURSOR]);
    obj_load_record(obj->sprites[TITLE_ZOOM1], 0, 0, NULL, 0);
    obj->sprites[TITLE_ZOOM1]->x = 0x79;
    obj->sprites[TITLE_ZOOM1]->y = 0x50;
    obj->sprites[TITLE_ZOOM1]->scaleX = 0x100;
    obj->sprites[TITLE_ZOOM1]->scaleY = 0x100;
    obj->sprites[TITLE_ZOOM1]->priority.bits.prio0 = 0;
    obj->sprites[TITLE_ZOOM1]->priority.bits.prio1 = 0;
    obj->sprites[TITLE_ZOOM1]->depth = 2;
    sprite_update_cd0(obj->sprites[TITLE_ZOOM1]);
    obj_load_record(obj->sprites[TITLE_HERO], 4, 0, NULL, 0);
    obj->sprites[TITLE_HERO]->x = 0x40;
    obj->sprites[TITLE_HERO]->y = 0x8C;
    obj->sprites[TITLE_HERO]->priority.bits.prio0 = 0;
    obj->sprites[TITLE_HERO]->priority.bits.prio1 = 1;
    obj->sprites[TITLE_HERO]->depth = 2;
    sprite_update_cd0(obj->sprites[TITLE_HERO]);
    obj_load_record(obj->sprites[TITLE_ICON], ((count - 1) * 3) + 1, 0, NULL, 0);
    obj->sprites[TITLE_ICON]->x = 0x40;
    obj->sprites[TITLE_ICON]->y = 0x8C;
    obj->sprites[TITLE_ICON]->priority.bits.prio0 = 1;
    obj->sprites[TITLE_ICON]->depth = 1;
    sprite_update_cd0(obj->sprites[TITLE_ICON]);
    obj->iconAnim = 1;
    gBgRequestPtr->win0On = 1;
    gBgRequestPtr->win0Right = 0xF0;
    gBgRequestPtr->win0Left = 0;
    gBgRequestPtr->win0Bottom = 0xA0;
    gBgRequestPtr->win0Top = 0x90;
    gBgRequestPtr->in0Bg0 = 1;
    gBgRequestPtr->in0Bg1 = 1;
    gBgRequestPtr->in0Bg2 = 1;
    gBgRequestPtr->in0Bg3 = 1;
    gBgRequestPtr->in0Obj = 0;
    gBgRequestPtr->in0Eff = 1;
    gBgRequestPtr->outBg0 = 1;
    gBgRequestPtr->outBg1 = 1;
    gBgRequestPtr->outBg2 = 1;
    gBgRequestPtr->outBg3 = 1;
    gBgRequestPtr->outObj = 1;
    gBgRequestPtr->outEff = 1;
    REG_BUF_BG2HOFS = 0;
    REG_BUF_BG2VOFS = 0;
    REG_BUF_BG2PA = 0x100;
    REG_BUF_BG2PB = 0;
    REG_BUF_BG2PC = 0;
    REG_BUF_BG2PD = 0x100;
    REG_BUF_BG2X = 0;
    REG_BUF_BG2Y = 0;
    obj->zooms[0].y = 0;
    obj->zooms[0].scaleX = 0x100;
    obj->zooms[0].scaleY = 0x100;
    sio_multi_setup();
}

/* HBlank interrupt: moves the map's four scroll layers one step, sets each scanline's BG1 horizontal
 * offset from the scroll group it falls in, then starts the HBlank DMA that feeds the remaining
 * scanlines' offsets to BG1HOFS. */
void hblank_scroll_table_dma(void)
{
    struct HblankScroll *scroll;
    u16 *line;
    s32 group;
    u8 lineNo;
    u16 hofs;
    register u32 lastLine asm("r3");
    u8 *base;
    vu16 *bg1Hofs;
    vu32 *dma;

    scroll = gMapScrollBuf;
    scroll->groupPos[0] -= 0x40;
    scroll->groupPos[1] -= 0x80;
    scroll->groupPos[2] -= 0x40;
    scroll->groupPos[3] -= 0x20;
    lineNo = 0;
    line = scroll->lineHofs;
    group = 0;
    do
    {
        do
        {
            u8 *tbl = gMapScrollBuf;

            hofs = *(s32 *)(tbl + (group << 2)) / 0x100;
            lastLine = gScrollGroupEnd[group];
        } while (0);
        group++;
        while (lineNo <= lastLine)
        {
            *line = hofs;
            lineNo++;
            line++;
        }
    } while (group <= 4);
    bg1Hofs = (vu16 *)0x04000014;
    base = gMapScrollBuf;
    *bg1Hofs = *(u16 *)(base + 0x14);
    dma = (vu32 *)0x040000B0;
    *(vu16 *)0x040000BA = 0;
    dma[0] = (u32)(base + 0x16);
    dma[1] = (u32)bg1Hofs;
    dma[2] = 0xA2400001;
}

/* ROM data, but declared without const: the original's load is not "unchanging", so the extend
 * after `obj->state = ...; if (obj->state == 2)` stays (lsls/lsrs after the strb). */
extern u8 gFadeNextStateTable[];
extern const s16 gMapZoomTweenTable[];
extern const s16 gObjTweenSlot2[];
extern const s16 gObjTweenSlot3[];
extern const u8 gMapFadeOpenScreenTag[];

void map_scene_update(struct TitleScreen *obj)
{
    update_obj_list();
    switch (obj->task.state)
    {
    case TITLE_FADE_IN:
    {
        s32 t;

        obj->timer--;
        REG_BUF_BLDY = obj->timer;
        t = obj->timer;
        if (t == 0)
        {
            obj->task.state = gFadeNextStateTable[obj->fadeNext];
            if (obj->task.state == TITLE_WAIT)
                obj->timer = 60;
        }
        break;
    }
    case TITLE_INTRO:
    {
        s32 i;

        for (i = 0; i < TITLE_PARTS; i++)
        {
            if (obj->parts[i] < 0)
                continue;
            switch (i)
            {
            case 0:
                switch (obj->parts[0])
                {
                case 0:
                    obj->heroY += obj->heroSpeedY;
                    obj->heroSpeedY += 0x20;
                    if (obj->heroY > 0x8BFF)
                    {
                        obj->heroY = 0x8C00;
                        obj_load_record(obj->sprites[TITLE_HERO], 1, 0, NULL, 0);
                        obj->sprites[TITLE_HERO]->flags.bits.mode = 1;
                        obj->parts[0] = 1;
                    }
                    break;
                case 1:
                    if (obj->sprites[TITLE_HERO]->flags.bits.animDone)
                    {
                        obj_load_record(obj->sprites[TITLE_HERO], 2, 0, NULL, 0);
                        obj->sprites[TITLE_HERO]->flags.bits.mode = 1;
                        obj->parts[0] = 2;
                    }
                    break;
                case 2:
                    if (obj->sprites[TITLE_HERO]->flags.bits.animDone)
                    {
                        obj_load_record(obj->sprites[TITLE_HERO], 3, 0, NULL, 0);
                        obj->sprites[TITLE_HERO]->flags.bits.mode = 1;
                        obj->parts[0] = 3;
                    }
                    break;
                case 3:
                    if (obj->sprites[TITLE_HERO]->flags.bits.animDone)
                    {
                        obj_load_record(obj->sprites[TITLE_HERO], 4, 0, NULL, 0);
                        REG_BUF_DISPCNT |= DISPCNT_BG2_ON;
                        obj->zooms[0].t = 0xA00;
                        obj->zooms[0].y = 0x9100;
                        obj->zooms[0].scaleX = 0x33;
                        obj->zooms[0].scaleY = 0x33;
                        obj->affSrc.texX = 0x7800;
                        obj->affSrc.texY = 0x4000;
                        obj->affSrc.scrX = 0x78;
                        obj->affSrc.scrY = 0x40;
                        obj->affSrc.sx = 0x100;
                        obj->affSrc.sy = 0x100;
                        obj->affSrc.alpha = 0;
                        obj->parts[0] = 4;
                        obj->parts[1] = 0;
                        obj->frame = 0;
                    }
                    break;
                case 4:
                    if (obj->frame < 0xFFFF)
                    {
                        switch (obj->frame)
                        {
                        case 0x20:
                            obj->zooms[1].t = 0x9A6;
                            obj->zooms[1].y = 0x9200;
                            obj->zooms[1].scaleX = 0x33;
                            obj->zooms[1].scaleY = 0x33;
                            obj_load_record(obj->sprites[TITLE_ZOOM1], 0, 0, NULL, 0);
                            obj->sprites[TITLE_ZOOM1]->x = 0x79;
                            obj->sprites[TITLE_ZOOM1]->y = 0x92;
                            obj->sprites[TITLE_ZOOM1]->scaleX = 0x33;
                            obj->sprites[TITLE_ZOOM1]->scaleY = 0x33;
                            obj->sprites[TITLE_ZOOM1]->priority.bits.prio0 = 1;
                            obj->sprites[TITLE_ZOOM1]->priority.bits.prio1 = 1;
                            obj->sprites[TITLE_ZOOM1]->depth = 0;
                            sprite_update_cd0(obj->sprites[TITLE_ZOOM1]);
                            obj->parts[2] = 0;
                            break;
                        case 0x40:
                            obj->zooms[2].t = 0x799;
                            obj->zooms[2].y = 0x8F00;
                            obj->zooms[2].scaleX = 0x33;
                            obj->zooms[2].scaleY = 0x33;
                            obj_load_record(obj->sprites[TITLE_ZOOM2], 0, 0, NULL, 0);
                            obj->sprites[TITLE_ZOOM2]->x = 0x76;
                            obj->sprites[TITLE_ZOOM2]->y = 0x8F;
                            obj->sprites[TITLE_ZOOM2]->scaleX = 0x33;
                            obj->sprites[TITLE_ZOOM2]->scaleY = 0x33;
                            obj->sprites[TITLE_ZOOM2]->priority.bits.prio0 = 1;
                            obj->sprites[TITLE_ZOOM2]->priority.bits.prio1 = 1;
                            obj->sprites[TITLE_ZOOM2]->depth = 0;
                            sprite_update_cd0(obj->sprites[TITLE_ZOOM2]);
                            obj->parts[3] = 0;
                            break;
                        }
                        obj->frame++;
                    }
                    break;
                case 5:
                    if (obj->sprites[TITLE_HERO]->flags.bits.animDone)
                    {
                        obj_load_record(obj->sprites[TITLE_HERO], 2, 0, NULL, 0);
                        obj->sprites[TITLE_HERO]->flags.bits.hold = 1;
                        obj_release_slots(obj->sprites[TITLE_ZOOM2]);
                        obj->parts[0] = -1;
                        REG_BUF_BG0CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(24);
                        REG_BUF_BG0HOFS = 0;
                        REG_BUF_BG0VOFS = 0;
                        REG_BUF_DISPCNT |= DISPCNT_BG0_ON;
                        if (!obj->skipping)
                        {
                            obj->timer = 60;
                            obj->task.state = TITLE_WAIT;
                        }
                    }
                    break;
                }
                obj->sprites[TITLE_HERO]->x = obj->heroX / 256;
                obj->sprites[TITLE_HERO]->y = obj->heroY / 256;
                break;
            case 1:
            {
                switch (obj->parts[1])
                {
                case 0:
                    obj->zooms[0].t -= 0x62;
                    obj->zooms[0].y -= obj->zooms[0].t;
                    obj->zooms[0].scaleX += 5;
                    obj->zooms[0].scaleY = obj->zooms[0].scaleX;
                    if (obj->zooms[0].scaleX > 0xFF)
                    {
                        REG_BUF_BG2CNT = BGCNT_PRIORITY(1) | BGCNT_CHARBASE(1) | BGCNT_256COLOR |
                                         BGCNT_SCREENBASE(25) | BGCNT_TXT512x256;
                        obj->zooms[0].scaleX = 0x100;
                        obj->parts[1] = 1;
                        obj->zooms[0].t = 0;
                    }
                    break;
                case 1:
                    obj->zooms[0].scaleX = gMapZoomTweenTable[obj->zooms[0].t * 2];
                    obj->zooms[0].scaleY = gMapZoomTweenTable[obj->zooms[0].t * 2 + 1];
                    if ((u16)++obj->zooms[0].t == 0x11)
                        obj->parts[1] = -1;
                    break;
                }
                obj->affSrc.sx = DIV(0x10000, obj->zooms[0].scaleX);
                obj->affSrc.sy = DIV(0x10000, obj->zooms[0].scaleY);
                obj->affSrc.scrY = obj->zooms[0].y / 256;
                bg_affine_set(&obj->affSrc, &obj->affDst, 1);
                REG_BUF_BG2PA = obj->affDst.pa;
                REG_BUF_BG2PB = obj->affDst.pb;
                REG_BUF_BG2PC = obj->affDst.pc;
                REG_BUF_BG2PD = obj->affDst.pd;
                REG_BUF_BG2X = obj->affDst.dx;
                REG_BUF_BG2Y = obj->affDst.dy;
                break;
            }
            case 2:
                switch (obj->parts[2])
                {
                case 0:
                    obj->zooms[1].t -= 0x62;
                    obj->zooms[1].y -= obj->zooms[1].t;
                    obj->zooms[1].scaleX += 5;
                    obj->zooms[1].scaleY = obj->zooms[1].scaleX;
                    if (obj->zooms[1].scaleX > 0xFF)
                    {
                        obj->zooms[1].scaleX = 0x100;
                        obj->parts[2] = 1;
                        obj->zooms[1].t = 0;
                    }
                    break;
                case 1:
                    obj->zooms[1].scaleX = gObjTweenSlot2[obj->zooms[1].t * 2];
                    obj->zooms[1].scaleY = gObjTweenSlot2[obj->zooms[1].t * 2 + 1];
                    if ((u16)++obj->zooms[1].t == 0x11)
                        obj->parts[2] = -1;
                    break;
                }
                obj->sprites[TITLE_ZOOM1]->y = obj->zooms[1].y / 256;
                obj->sprites[TITLE_ZOOM1]->scaleX = obj->zooms[1].scaleX;
                obj->sprites[TITLE_ZOOM1]->scaleY = obj->zooms[1].scaleY;
                break;
            case 3:
                switch (obj->parts[3])
                {
                case 0:
                    obj->zooms[2].t -= 0x62;
                    if (obj->zooms[2].t < 0)
                    {
                        struct Sprite *sprite = obj->sprites[TITLE_ZOOM2];

                        sprite->priority.bits.prio1 = 0;
                        sprite->priority.bits.prio0 = 0;
                    }
                    obj->zooms[2].y -= obj->zooms[2].t;
                    obj->zooms[2].scaleX += 5;
                    obj->zooms[2].scaleY = obj->zooms[2].scaleX;
                    if (obj->zooms[2].scaleX > 0xFF)
                    {
                        obj->zooms[2].scaleX = 0x100;
                        obj->parts[3] = 1;
                        obj->zooms[2].t = 0;
                    }
                    break;
                case 1:
                    obj->zooms[2].scaleX = gObjTweenSlot3[obj->zooms[2].t * 2];
                    obj->zooms[2].scaleY = gObjTweenSlot3[obj->zooms[2].t * 2 + 1];
                    if ((u16)++obj->zooms[2].t == 0x11)
                    {
                        obj_load_record(obj->sprites[TITLE_HERO], 5, 0, NULL, 0);
                        obj->parts[0] = 5;
                        obj->canSkip = 0;
                        obj->parts[3] = -1;
                    }
                    break;
                }
                obj->sprites[TITLE_ZOOM2]->y = obj->zooms[2].y / 256;
                obj->sprites[TITLE_ZOOM2]->scaleX = obj->zooms[2].scaleX;
                obj->sprites[TITLE_ZOOM2]->scaleY = obj->zooms[2].scaleY;
                break;
            }
        }
        if (!obj->skipping)
        {
            if (obj->canSkip && (gSys.keys[0].pressed & (A_BUTTON | B_BUTTON | SELECT_BUTTON | START_BUTTON)))
            {
                obj->skipping = 1;
                obj->timer = 0x10;
            }
        }
        else
        {
            s32 t;

            obj->timer--;
            /* a plain address (not REG_BUF_BLDY): this store makes CSE forget the flags byte */
            REG_BUF_BLDY = 0x10 - obj->timer;
            t = obj->timer;
            if (t == 0)
            {
                obj->task.state = TITLE_FADE_IN;
                obj->fadeNext = 1;
                obj->timer = 0x10;
                scene_reset_sprites(obj);
                REG_BUF_DISPCNT |= DISPCNT_MODE_1 | DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON |
                                   DISPCNT_BG2_ON | DISPCNT_OBJ_ON;
            }
        }
        break;
    }
    case TITLE_WAIT:
        if (--obj->timer == 0)
        {
            obj->promptY = 0x7800;
            obj_load_record(obj->sprites[TITLE_PROMPT], 0, 0, NULL, 0);
            obj->sprites[TITLE_PROMPT]->x = 0x78;
            obj->sprites[TITLE_PROMPT]->y = 0x78;
            obj->sprites[TITLE_PROMPT]->priority.bits.prio0 = 0;
            obj->sprites[TITLE_PROMPT]->priority.bits.prio1 = 0;
            obj->sprites[TITLE_PROMPT]->depth = 0;
            sprite_update_cd0(obj->sprites[TITLE_PROMPT]);
            obj->task.state = TITLE_PRESS_START;
        }
        break;
    case TITLE_PRESS_START:
        if (gSys.keys[0].pressed & (A_BUTTON | START_BUTTON))
        {
            obj->promptSpeed = 0;
            obj->parts[4] = 2;
            obj->heroSpeedX = 0;
            obj->parts[0] = 6;
            set_slot_value(0x60, -1);
            obj->task.state = TITLE_OPEN_MENU;
        }
        break;
    case TITLE_OPEN_MENU:
    {
        s32 i;

        for (i = 0; i < TITLE_PARTS; i++)
        {
            if (obj->parts[i] < 0)
                continue;
            switch (i)
            {
            case 0:
                switch (obj->parts[0])
                {
                case 6:
                    obj->heroSpeedX -= 0x66;
                    obj->heroX += obj->heroSpeedX;
                    if (obj->heroX <= 0x2000)
                    {
                        obj->heroX = 0x4000;
                        obj_load_record(obj->sprites[TITLE_HERO], 6, 0, NULL, 0);
                        obj->frame = 0;
                        obj->parts[0] = 7;
                    }
                    break;
                case 7:
                    if (obj->sprites[TITLE_HERO]->flags.bits.animDone)
                    {
                        obj_load_record(obj->sprites[TITLE_HERO], 4, 0, NULL, 0);
                        obj->parts[0] = -1;
                    }
                    if (obj->frame < 0xFFFF)
                    {
                        if (obj->frame == 0xF)
                        {
                            obj->cursorX = 0x4000;
                            obj->cursorY = 0x8200;
                            obj->cursorSpeedX = 0x180;
                            obj->cursorSpeedY = 0x600;
                            obj_load_record(obj->sprites[TITLE_CURSOR], 0xB, 0, NULL, 0);
                            obj->sprites[TITLE_CURSOR]->x = 0x40;
                            obj->sprites[TITLE_CURSOR]->y = 0x82;
                            obj->sprites[TITLE_CURSOR]->priority.bits.prio0 = 0;
                            obj->sprites[TITLE_CURSOR]->priority.bits.prio1 = 0;
                            obj->sprites[TITLE_CURSOR]->depth = 0;
                            sprite_update_cd0(obj->sprites[TITLE_CURSOR]);
                            obj->parts[5] = 0;
                        }
                        obj->frame++;
                    }
                    break;
                }
                obj->sprites[TITLE_HERO]->x = obj->heroX / 256;
                obj->sprites[TITLE_HERO]->y = obj->heroY / 256;
                break;
            case 4:
                if (obj->parts[4] == 2)
                {
                    obj->promptSpeed -= 0x62;
                    obj->promptY -= obj->promptSpeed;
                    if (obj->promptY > 0xAFFF)
                    {
                        obj_release_slots(obj->sprites[TITLE_PROMPT]);
                        obj->parts[4] = -1;
                    }
                }
                obj->sprites[TITLE_PROMPT]->y = obj->promptY / 256;
                break;
            case 5:
                switch (obj->parts[5])
                {
                case 0:
                    obj->cursorSpeedY -= 0x62;
                    obj->cursorY -= obj->cursorSpeedY;
                    obj->cursorX += obj->cursorSpeedX;
                    if (obj->cursorSpeedY < 0 && obj->cursorY > 0x8BFF)
                    {
                        obj->cursorY = 0x8C00;
                        obj->row = 2;
                        obj->parts[5] = 1;
                    }
                    break;
                case 1:
                    if (obj->cursorY / 256 <= obj->row * 20 + 0x5C)
                    {
                        obj_load_record(obj->sprites[TITLE_ENTRIES + obj->row],
                                        gAnimTable083a8e38[gSys.lang * 3 + obj->row], 0, NULL, 0);
                        obj->sprites[TITLE_ENTRIES + obj->row]->x = 0xB4;
                        obj->sprites[TITLE_ENTRIES + obj->row]->y = obj->row * 20 + 0x64;
                        sprite_update_cd0(obj->sprites[TITLE_ENTRIES + obj->row]);
                        if (obj->row == 0)
                        {
                            obj_load_record(obj->sprites[TITLE_CURSOR], 0xC, 0, NULL, 0);
                            obj->parts[5] = 2;
                        }
                        else
                        {
                            obj->row--;
                        }
                    }
                    if (obj->parts[5] == 1)
                        obj->cursorY -= 0x600;
                    break;
                case 2:
                    if (obj->sprites[TITLE_CURSOR]->flags.bits.animDone)
                    {
                        obj_load_record(obj->sprites[TITLE_CURSOR], 0xD, 0, NULL, 0);
                        obj_load_record(obj->sprites[TITLE_ICON], 0, 0, NULL, 0);
                        obj->sprites[TITLE_ICON]->x = 0x40;
                        obj->sprites[TITLE_ICON]->y = 0x8C;
                        obj->sprites[TITLE_ICON]->priority.bits.prio0 = 1;
                        obj->sprites[TITLE_ICON]->depth = 1;
                        sprite_update_cd0(obj->sprites[TITLE_ICON]);
                        obj->iconAnim = 0;
                        gBgRequestPtr->win0On = 1;
                        gBgRequestPtr->win0Right = 0xF0;
                        gBgRequestPtr->win0Left = 0;
                        gBgRequestPtr->win0Bottom = 0xA0;
                        gBgRequestPtr->win0Top = 0x90;
                        gBgRequestPtr->in0Bg0 = 1;
                        gBgRequestPtr->in0Bg1 = 1;
                        gBgRequestPtr->in0Bg2 = 1;
                        gBgRequestPtr->in0Bg3 = 1;
                        gBgRequestPtr->in0Obj = 0;
                        gBgRequestPtr->in0Eff = 1;
                        gBgRequestPtr->outBg0 = 1;
                        gBgRequestPtr->outBg1 = 1;
                        gBgRequestPtr->outBg2 = 1;
                        gBgRequestPtr->outBg3 = 1;
                        gBgRequestPtr->outObj = 1;
                        gBgRequestPtr->outEff = 1;
                        sio_multi_setup();
                        obj->task.state = TITLE_MENU;
                    }
                    break;
                }
                obj->sprites[TITLE_CURSOR]->x = obj->cursorX / 256;
                obj->sprites[TITLE_CURSOR]->y = obj->cursorY / 256;
                break;
            }
        }
        break;
    }
    case TITLE_MENU:
        if (gSys.keys[0].pressed & (A_BUTTON | START_BUTTON))
        {
            REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
            REG_BUF_BLDY = 0;
            obj->timer = 0x10;
            set_slot_value(0x60, -1);
            set_slot_fields(0, 0, 0x10);
            obj->task.state = TITLE_LEAVE;
        }
        else
        {
            s8 prev = obj->cursor;

            if (gSys.keys[0].fired & DPAD_UP)
            {
                if (--obj->cursor < 0)
                    obj->cursor = 2;
                set_slot_value(0x5F, -1);
            }
            else if (gSys.keys[0].fired & DPAD_DOWN)
            {
                if (++obj->cursor > 2)
                    obj->cursor = 0;
                set_slot_value(0x5F, -1);
            }
            if (obj->cursor != prev)
            {
                if (obj->iconAnim != 2)
                    obj_load_record(obj->sprites[TITLE_ICON], prev * 3 + 2, 0, NULL, 0);
                obj->iconAnim = 2;
                obj->sprites[TITLE_CURSOR]->y = obj->cursor * 20 + 0x5C;
            }
        }
        break;
    case TITLE_LEAVE:
    {
        s32 t;

        obj->timer--;
        REG_BUF_BLDY = 0x10 - obj->timer;
        t = obj->timer;
        if (t != 0)
            break;
        if (obj != NULL)
        {
            obj->task.vtable = gMapSceneClass;
            DmaStop(0);
            set_irq_callback(2, NULL);
            if (obj->record != NULL)
                task_remove(&obj->record->task, 3);
            heap_free_b(gMapScrollBuf);
            run_pending_obj_callbacks();
            *(u16 *)gBgPaletteShadow = 0x7FFF;
            gSys.bgPalDirty |= 1;
            REG_BUF_DISPCNT = 0;
            gSys.keys[0].interval = 2;
            frame_update();
            task_remove(&obj->task, 3);
        }
        switch (obj->cursor)
        {
        case 0:
            sio_reset_and_ack();
            serial_alloc_buffers(0);
            REG_BUF_BLDCNT = 0;
            open_screen(heap_alloc2(0x164, 0, gMapFadeOpenScreenTag, 0), 8, (u8 *)gMapFadeOpenScreenTag,
                        0xFFFF);
            break;
        case 1:
            gResetInfo.bootMode = BOOT_MARIO_BROS;
            REG_BUF_BLDCNT = 0;
            soft_reset(0x40);
            break;
        case 2:
            sio_reset_and_ack();
            textbox_open(heap_alloc2(0x54, 0, gTextboxOpenTag, 0), 8, (u8 *)gTextboxOpenTag, 0);
            break;
        }
        return;
    }
    }
    switch (obj->iconAnim)
    {
    case 0:
        if (obj->sprites[TITLE_ICON]->flags.bits.animDone)
        {
            obj_load_record(obj->sprites[TITLE_ICON], obj->cursor * 3 + 1, 0, NULL, 0);
            obj->iconAnim = 1;
        }
        break;
    case 2:
        if (obj->sprites[TITLE_ICON]->flags.bits.animDone)
        {
            obj_load_record(obj->sprites[TITLE_ICON], obj->cursor * 3, 0, NULL, 0);
            obj->iconAnim = 0;
        }
        break;
    }
}

extern const s16 gUnitMarkerTopY[];
extern const s16 gUnitMarkerBottomY[];
extern u8 gObjDigitsClass[];

/* Draws the title's sprites, and the record on the picture of Mario Bros. while the cursor is on it. */
void oam_draw_unit_markers(struct TitleRecord *obj)
{
    struct TitleScreen *title = (struct TitleScreen *)obj->task.parent;
    u16 *oam;
    struct ObjListHead *lists;
    struct OamNode *node;
    s32 i;
    s32 j;
    s16 top;
    s16 bottom;
    obj_list_pass_0a8c();
    oam = gSys.oamCur;
    lists = &gObjLists;
    if ((u8)(title->sprites[TITLE_ICON]->anim - 3) <= 2)
    {
        node = lists->oamCur;
        top = gUnitMarkerTopY[title->sprites[TITLE_ICON]->cell - 10];
        for (i = 0; i < 6; i++)
        {
            node->attr0 = top - 0x22;
            node->attr1 = (i * 7) + 0x2B;
            node->attr2 = (obj->score[i] + 0x2C) | 0x2400;
            node->attr3 = 0;
            node->key = 0x40000000;
            node = node->next;
        }

        bottom = gUnitMarkerBottomY[title->sprites[TITLE_ICON]->cell - 10];
        for (j = 0; j < 2; j++)
        {
            node->attr0 = bottom - 0x15;
            node->attr1 = (j * 7) + 0x40;
            node->attr2 = (obj->phase[j] + 0x2C) | 0x2400;
            node->attr3 = 0;
            node->key = 0x40000000;
            node = node->next;
        }

        lists->oamCur = node;
    }
    gSpriteSortRoutine(gObjLists.buf3C, gObjLists.buf3C + 0xA14);
    oam = gSpriteEmitRoutine(gObjLists.buf3C, oam);
    gSys.oamCur = oam;
}

/* Makes obj the task that draws the title's sprites and the record: `score` as 6 decimal digits and `phase` as 2 */
struct TitleRecord *set_obj_digits(struct TitleRecord *obj, u8 kind, u8 *tag, u32 score, u8 phase)
{
    s32 i;

    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gObjDigitsClass;
    for (i = 0; i < 6; i++)
    {
        ((u8 *)obj)[0x21 - i] = score % 10;
        score /= 10;
    }
    for (i = 0; i < 2; i++)
    {
        obj->phase[1 - i] = phase % 10;
        phase /= 10;
    }
    return obj;
}

/* Destructor of the title screen (kind & 1: frees it too) */
void map_scene_free(struct TitleScreen *obj, u32 kind)
{
    struct Sys *sys;
    u32 bits;
    u16 zero;
    u16 oldFlags;

    obj->task.vtable = gMapSceneClass;
    DmaStop(0);
    set_irq_callback(2, NULL);
    if (obj->record != NULL)
    {
        task_remove(&obj->record->task, 3);
    }
    heap_free_b(gMapScrollBuf);
    run_pending_obj_callbacks();
    *(u16 *)gBgPaletteShadow = 0x7FFF;
    sys = &gSys;
    oldFlags = sys->bgPalDirty;
    bits = 1;
    zero = 0;
    bits |= oldFlags;
    sys->bgPalDirty = bits;
    REG_BUF_DISPCNT = zero;
    sys->keys[0].interval = 2;
    frame_update();
    task_remove(&obj->task, kind);
}

/* Builds this frame's OAM entries from the object list and stores the end of the list in the
   OAM write pointer (gSys.oamCur), which the next vblank DMA uses. */
void flip_oam_buffer(void)
{
    struct Sys *sys = &gSys;
    u16 **oamWritePtr = &sys->oamCur;
    u16 *oam = *oamWritePtr;

    obj_list_pass_0a8c();
    gSpriteSortRoutine(gObjLists.buf3C, gObjLists.buf3C + 0xA14);
    oam = gSpriteEmitRoutine(gObjLists.buf3C, oam);
    *oamWritePtr = oam;
}

/* Destructor of the logos (kind & 1: frees them too) */
void scene_step_free(struct LogoScene *scene, u32 kind)
{
    scene->task.vtable = gSceneStepClass;
    run_pending_obj_callbacks();
    if (scene->drawTask != NULL)
    {
        task_remove(scene->drawTask, 3);
    }
    task_remove(&scene->task, kind);
}

/* Makes obj the task that draws the sprites of the logos. */
struct Task *scene_child_init(struct Task *obj, u8 prio, u8 *data)
{
    task_insert(obj, prio, data);
    obj->vtable = gSceneChildClass;
    return obj;
}

/* Serial IRQ callback (slot 1): loads the idle word 0xFEFE into the multi-play send register for the next
 * exchange. */
void sio_send_callback(void)
{
    REG_SIOMLT_SEND = 0xFEFE;
}

/* Resets the serial port: masks the serial interrupt (IE bit 7) while it clears its pending flag
   (IF bit 7), then starts the port in multi-player mode with the serial IRQ enabled. */
void sio_reset_and_ack(void)
{
    REG_IME = 0;
    REG_IE &= ~IRQ_SERIAL;
    REG_IF = REG_IF | 0x80;
    REG_IME = 1;
    REG_IME = 0;
    REG_SIOCNT = 0x2003;
    REG_IME = 1;
}

/* Sets up the GBA multi-play link: the send callback on IRQ slot 1, multi mode at 115200 bps with
   the serial interrupt on, the idle send word, then the serial IRQ enabled and any stale flag cleared. */
void sio_multi_setup(void)
{
    set_irq_callback(1, sio_send_callback);
    REG_IME = 0;
    REG_RCNT = 0;
    REG_SIOCNT = SIO_MULTI_MODE;
    REG_SIOCNT = REG_SIOCNT | SIO_IRQ_ENABLE | SIO_115200_BPS;
    REG_SIOMLT_SEND = 0xFEFE;
    REG_IME = 1;
    REG_IME = 0;
    REG_IE |= IRQ_SERIAL;
    REG_IF = REG_IF | 0x80;
    REG_IME = 1;
}

/* Copies the record that Mario Bros. left in gResetInfo into the save data where it is higher, and saves if
   anything changed. On a successful save the record is reset to its default in both places. Returns 1 when nothing changed, else the save result. */
u32 check_warm_reset_counter(void)
{
    struct ScoreRecord *record;
    struct ScoreRecord *fresh;
    u32 score;
    u8 phase;
    u32 changed;
    u8 result;

    record = ptr_03000ffc_plus_1ff8();
    score = record->score;
    phase = record->phase;
    changed = 0;
    if (gResetInfo.score > score)
    {
        changed = 1;
        record->score = gResetInfo.score;
    }
    if (gResetInfo.phase > phase)
    {
        changed = 1;
        record->phase = gResetInfo.phase;
    }
    if (changed != 0)
    {
        result = eeprom_save_slots(record, 0);
        if (result == 0)
        {
            fresh = ptr_03000ffc_plus_1ff8();
            fresh->score = DEFAULT_RECORD_SCORE;
            fresh->phase = DEFAULT_RECORD_PHASE;
            gResetInfo.score = DEFAULT_RECORD_SCORE;
            gResetInfo.phase = fresh->phase;
        }
        return result;
    }
    return 1;
}
