/* The Game Over screen, the logos at the start, the title screen, and the set-up of the serial link for
 * Mario Bros. */

#include "global.h"
#include "struct/party.h"
#include "struct/lang_text.h"
#include "struct/sys.h"
#include "struct/save_file.h"
#include "struct/reset_info.h"
#include "struct/bro_sprite.h"
#include "struct/sprite.h"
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
#include "struct/game_vars.h"
#include "struct/io_shadow.h"
#include "struct/task.h"
#include "struct/room.h"
#include "struct/file_select.h"
#include "struct/songs.h"

#define FADE_FRAMES 16
#define SOUND_CURSOR 0x5F
#define SOUND_CHOOSE 0x60
#define RGB_WHITE 0x7FFF
#define SIO_IDLE 0xFEFE /* sent when there is nothing to send */

extern void (*gRamDecompressRoutine)(const void *src, void *dst);

/* One choice of a Game Over screen (gGameOverChoices[style]). */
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
    struct Task *drawTask; /* game_over_draw_task_update */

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

extern const u8 gGameOverClass[];
extern const u8 gGameOverDrawTaskClass[];
extern struct GameOverChoice *gGameOverChoices[];
extern const u8 gHeapTagGameOverDrawTask[];
extern const u8 gHeapTagGameOverUnpack[];
extern const u8 gGameOverTextEnEs[];
extern const u16 gGameOverSignPositions[]; /* x and y of GameOver.signs */
extern const u8 gHeapTagGameOverTextDriver[];
extern const u8 gHeapTagGameOverPrinter[];
extern const u8 gHeapTagGameOverCanvas[];
extern const u8 gGameOverObjPaletteGbPlayer[];
extern const u8 gGameOverObjPalette[];

/* game_over_destroy, inlined where the screen deletes itself. */
static inline void game_over_tear_down(struct GameOver *obj, u32 flags)
{
    obj->task.vtable = gGameOverClass;
    if (obj->drawTask != 0)
        task_remove(obj->drawTask, 3);
    if (obj->canvasBuf != 0)
        heap_delete_array(obj->canvasBuf);
    if (obj->textDriver != 0)
        heap_delete_array(obj->textDriver);
    heap_delete(obj->printer);
    sprites_free();
    task_remove(&obj->task, flags);
}

/* Starts the Game Over screen over a room; style selects where one can go on (gGameOverChoices). */
struct GameOver *game_over_init(struct GameOver *screen, u8 kind, const u8 *tag, u8 style)
{
    struct GameOverChoice *choice;
    struct Task *drawTask;
    void *unpacked;
    const void *src;
    s32 size;
    u16 slots;
    s32 i;
    s32 j;
    s32 k;
    struct Party *party;
    u32 hide;
    u32 id;
    u8 textId;
    u16 *map;
    u16 tile;
    s32 row;
    s32 x;
    void *text;
    u8 *lang;
    u16 *palette = BG_PALETTE(0);
    u32 zero;

    task_insert(&screen->task, kind, tag);
    screen->task.vtable = gGameOverClass;
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
    REG_BUF_BLDY = FADE_FRAMES;
    REG_BUF_DISPCNT = 0;
    frame_update();
    choice = gGameOverChoices[style];
    gSys.tickOn = 0;
    screen->flags.bits.hasSave = save_slot_in_use();
    screen->save = screen->flags.bits.hasSave ? &gSaveFile->slots[gSaveSlotCtl.bits.slot].data : NULL;
    screen->style = style;
    screen->firstChoice = !screen->flags.bits.hasSave;
    screen->lastChoice = 1;
    while (!choice[screen->lastChoice - 1].exit.last)
        screen->lastChoice++;
    screen->cursor = screen->firstChoice;
    screen->timer = FADE_FRAMES;
    screen->flags.bits.showsParty = screen->flags.bits.hasSave ^ 1;
    drawTask = heap_new(sizeof(struct Task), 0, gHeapTagGameOverDrawTask, 0);
    task_insert(drawTask, 8, gHeapTagGameOverDrawTask);
    drawTask->vtable = gGameOverDrawTaskClass;
    screen->drawTask = drawTask;
    drawTask->parent = &screen->task;
    unpacked = heap_new_array(0x8000, 1, gHeapTagGameOverUnpack, 0);
    slots = 0;
    src = menu_gfx_get(0x25, NULL);
    gRamDecompressRoutine(src, unpacked);
    CpuFastCopy(unpacked, (void *)0x06004000, read_packed_length(src));
    src = menu_gfx_get(0x2D, NULL);
    gRamDecompressRoutine(src, unpacked);
    CpuFastCopy(unpacked, (void *)0x0600C800, read_packed_length(src));
    src = menu_gfx_get(gSys.gbPlayer == 0 ? 0x2B : 0x2C, &size);
    CpuFastCopy(src, palette, size);
    gSys.bgPalDirty = 0xFFFF;
    gRamDecompressRoutine(gGameOverTextEnEs, unpacked);
    CpuFastCopy(unpacked, (void *)0x06010000, read_packed_length(gGameOverTextEnEs));
    src = menu_gfx_get(6, NULL);
    gRamDecompressRoutine(src, unpacked);
    label_tiles_unpack(unpacked);
    CpuFastCopy(unpacked, (void *)0x06010400, read_packed_length(src));
    gUnpackMode = NULL;
    if (unpacked != NULL)
        heap_delete_array(unpacked);
    sprites_init(0x4000, 0, 0, 0);
    obj_palettes_load(5, 0x6003, 0, 0, 0, &slots, -1);
    obj_palettes_load(5, 0x6002, 0, 0, 0, &slots, -1);
    screen->cursorSprite = sprite_new(5, 0x6005, 1, -1, -1, -1, -1);
    sprite_set_anim(screen->cursorSprite, 0, -1, NULL, 0);
    sprite_turn_on(screen->cursorSprite);
    screen->cursorSprite->x = 0x20;
    screen->cursorSprite->y = screen->cursor * 28 + 0x31;
    zero = 0;
    for (i = screen->flags.bits.hasSave ? 0 : 2; i < 4; i++)
    {
        party = i < 2 ? &screen->save->party : gParty;
        hide = 0;
        if (i < 2)
        {
            if (!screen->save->room.together && !screen->save->room.switching)
                hide = screen->save->room.leader != i;
        }
        else
        {
            struct Room *room = (struct Room *)screen->task.parent;

            if (!room->together && !room->switching && room->leader != (i & 1))
                hide = 1;
        }
        if (!hide)
        {
            id = party->sprites[i & 1].spriteId;
            if (id == 0)
                id = !(i & 1) ? BRO_SPRITE_MARIO : BRO_SPRITE_LUIGI;
        }
        else
            id = 0x6006;
        screen->broSprites[i] = sprite_new(0, id, 1, -1, -1, -1, -1);
        sprite_set_anim(screen->broSprites[i], !hide ? party->sprites[i & 1].record : (i & 1), -1, NULL, 0);
        sprite_set_anim(screen->broSprites[i], screen->broSprites[i]->anim,
                        !hide ? party->sprites[i & 1].frame : 0, NULL, 0);
        {
            struct Sprite *s = screen->broSprites[i];
            u32 flip = party->sprites[i & 1].flipped;

            s->oam.bits.flipX = flip;
        }
        screen->broSprites[i]->oam.bits.flipY = party->sprites[i & 1].bit1;
        do
        {
            screen->broSprites[i]->x = (i & 1) ? 0x94 : 0xBC;
        } while (0);
        screen->broSprites[i]->y = 0x68;
        screen->broSprites[i]->flags.bits.hold = 1;
        {
            struct Sprite *s = screen->broSprites[i];

            s->priority.bits.prio3 = 3;
            s->priority.bits.prio2 = 3;
            s->priority.bits.prio1 = 3;
            s->priority.bits.prio0 = 3;
        }
        screen->hud[i] = party->sprites[i & 1].hud;
    }
    sprite_turn_on(screen->broSprites[screen->flags.bits.showsParty * 2]);
    sprite_turn_on(screen->broSprites[screen->flags.bits.showsParty * 2 + 1]);
    for (j = 0; j < 4; j++)
    {
        screen->signs[j] = sprite_new(5, 0x6005, 1, -1, -1, -1, -1);
        sprite_set_anim(screen->signs[j], j + 3, -1, NULL, 0);
        sprite_turn_on(screen->signs[j]);
        screen->signs[j]->x = gGameOverSignPositions[j * 2];
        screen->signs[j]->y = gGameOverSignPositions[j * 2 + 1];
        screen->signs[j]->flags.byte |= 0x10; /* hold */
    }
    screen->textDriver =
        heap_new_array((u32)umull_high - (u32)iwram_overlay, 0, gHeapTagGameOverTextDriver, 1);
    text_printer_init(screen->textDriver, gFonts);
    screen->printer = heap_new(sizeof(struct TextPrinter), 0, gHeapTagGameOverPrinter, 1);
    screen->canvasBuf = heap_new_array(0x201F, 1, gHeapTagGameOverCanvas, 1);
    screen->canvas = (void *)(((u32)screen->canvasBuf + 31) & ~31);
    /* This call passes the margins and the spacing as full words. */
    ((void (*)(struct TextPrinter *, void *, u32, u32, u32, u32, u32, u32, u32, u32))text_printer_setup)(
        screen->printer, screen->canvas, 0x10, 0x20, zero, zero, 1, 2, 5, zero);
    if (screen->flags.bits.hasSave)
    {
        text_set_string(screen->printer, 0, 0x2B, LANG_TEXT(0x110DE4) + 2);
        TEXT_PRINT_ALL(screen->printer);
    }
    textId = 0x45;
    choice = gGameOverChoices[style];
    lang = &gSysLang;
next:
    text_set_string(screen->printer, 0, textId, choice->text[*lang] + 2);
    TEXT_PRINT_ALL(screen->printer);
    do
    {
        if (choice->exit.last)
            goto done;
    } while (0);
    choice++;
    textId += 0x1A;
    goto next;
done:
    CpuFastCopy(screen->canvas, (void *)0x06000000, 0x2000);
    MEM_FILL(0, screen->canvas, 0x1800);
    text_printer_setup(screen->printer, screen->canvas, 0x20, 0x20, 0, 0, 1, 2, 0xB, 3);
    if (screen->flags.bits.hasSave)
    {
        struct SaveRoom *room = &screen->save->room;

        text = room_area_name(room->bros[room->leader].room);
        text_set_string(screen->printer, 0, 0, text);
        TEXT_PRINT_IN_LINE(screen->printer);
    }
    for (k = 0; k < screen->lastChoice;)
    {
        text = room_area_name(gGameOverChoices[screen->style][k].exit.room);
        text_set_string(screen->printer, 0, ++k << 4, text);
        TEXT_PRINT_IN_LINE(screen->printer);
    }
    CpuFastCopy(screen->canvas, (void *)0x06002000, 0x1800);
    map = screen->canvasBuf;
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
    CpuFastCopy(screen->canvasBuf, (void *)0x0600C000, 0x400);
    map = screen->canvasBuf;
    tile = 0xE100;
    MEM_FILL(0, map, 0x180);
    for (row = 0; row < 6; row++)
        for (x = 0; x < 32; x++)
            *map++ = tile++;
    CpuFastCopy(screen->canvasBuf + screen->cursor * 0x80, (void *)0x0600C400, 0x80);
    gUnpackMode = decompress_routine_tail;
    CpuFastCopy(gSys.gbPlayer == 0 ? gGameOverObjPalette : gGameOverObjPaletteGbPlayer, OBJ_PALETTE(12),
                0x20);
    gSys.objPalDirty = 0xFFFF;
    BG_PALETTE(0)[0] = 0;
    gSys.bgPalDirty |= 1;
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
    REG_BUF_BLDY = FADE_FRAMES;
    REG_BUF_BG2CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(24);
    REG_BUF_BG3CNT = BGCNT_PRIORITY(2) | BGCNT_CHARBASE(1) | BGCNT_SCREENBASE(25);
    REG_BUF_BG2VOFS = REG_BUF_BG2HOFS = 0;
    REG_BUF_BG3VOFS = REG_BUF_BG3HOFS = 0;
    music_play(1, SONG_FILE_SELECT, -1);
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
    return screen;
}

extern const u8 gTitleScrollGroupEnds[]; /* last scanline of each scroll group */

/* The clouds behind the title: groups of scanlines, each with its own speed. An HBlank DMA writes lineHofs to the
 * scroll register of BG1. */
struct TitleScroll
{
    s32 groupPos[5]; /* 24.8 */
    u16 lineHofs[160];
};

extern struct TitleScroll *gTitleScroll;

/* The logos at the start: Mario and Luigi run into Nintendo's logo, which falls down to them, and fly off, then
 * the developer's logo shows. */
struct Logos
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
    struct Task *drawTask; /* logos_draw_task_update */
    struct Sprite *mario;
    struct Sprite *luigi;
    struct Sprite *developer; /* its logo */
};

/* Logos.task.state */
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

extern u8 gTitleClass[];
extern u8 gHeapTagTitleScroll[];
extern u8 gHeapTagTitleRecord[];
extern u8 gHeapTagTitleUnpack[];
extern u8 gTitleSkyCopyright[];
extern u8 gTitleLogoTiles[];
extern u8 gTitleCopyrightMap[];
extern u8 gTitleSkyMap[];
extern u8 gTitleLogoMap[];
extern u8 gTitlePromptSprites[];
extern u8 gTitleSprites[];
extern u8 gTitlePaletteGbPlayer[];
extern u8 gTitlePalette[];

/* Runs the Game Over screen: the cursor, and after a fade out the save or the room that was chosen. */
void game_over_update(struct GameOver *screen)
{
    switch (screen->task.state)
    {
    case GAME_OVER_START:
        screen->task.state = GAME_OVER_FADE_IN;
        break;

    case GAME_OVER_FADE_IN:
    {
        s32 timer = screen->timer - 1;

        screen->timer = timer;
        gBgRequestPtr->evy = timer;
        if (gBgRequestPtr->evy == 0)
        {
            screen->timer = 60;
            screen->task.state++;
        }
        break;
    }

    case GAME_OVER_CHOOSE:
        if (gSys.keys[0].pressed & A_BUTTON)
        {
            screen->timer = FADE_FRAMES;
            music_set_volume(1, 0, 0x20);
            play_sound(10, -1);
            screen->task.state = screen->cursor == 0 ? GAME_OVER_LOAD_SAVE : GAME_OVER_GO_ON;
        }
        else
        {
            s32 prev = screen->cursor;
            u32 old;

            if (gSys.keys[0].fired & DPAD_UP)
            {
                if (--screen->cursor < screen->firstChoice)
                    screen->cursor = screen->lastChoice;
                play_sound(SOUND_CURSOR, -1);
            }
            else if (gSys.keys[0].fired & DPAD_DOWN)
            {
                if (++screen->cursor > screen->lastChoice)
                    screen->cursor = screen->firstChoice;
                play_sound(SOUND_CURSOR, -1);
            }
            old = screen->flags.byte >> 1;
            old = old & 1;
            screen->flags.bits.showsParty = screen->cursor != 0;
            if (screen->flags.bits.showsParty != old)
            {
                sprite_turn_on(screen->broSprites[screen->flags.bits.showsParty * 2]);
                sprite_turn_on(screen->broSprites[screen->flags.bits.showsParty * 2 + 1]);
                sprite_turn_off(screen->broSprites[old * 2]);
                sprite_turn_off(screen->broSprites[old * 2 + 1]);
            }
            if (prev != screen->cursor)
                dma_copy_or_queue(screen->canvasBuf + (screen->cursor * 0x80), (void *)0x0600C400, 0x80, 0x20,
                                  0);
            screen->cursorSprite->y = (screen->cursor * 0x1A) + 0x31;
        }
        break;

    case GAME_OVER_LOAD_SAVE:
    {
        s32 timer = screen->timer - 1;

        screen->timer = timer;
        if (screen->timer == 0)
        {
            music_stop(1);
            if (screen != NULL)
                game_over_tear_down(screen, 3);
            if (screen->task.parent != NULL)
                room_destroy((struct Room *)screen->task.parent, 3);
            party_free();
            gBgRequestPtr->effect = 0;
            gSaveSlotCtl.bits.fromSave = 1;
            MEM_FILL(0, gGameVars, sizeof(struct GameVars));
            save_slot_load_vars();
            party_load();
            start_play_time(gSaveFile->slots[gSaveSlotCtl.bits.slot].data.playTime);
            field_start(1);
            return;
        }
        gBgRequestPtr->evy = FADE_FRAMES - timer;
        break;
    }

    case GAME_OVER_GO_ON:
    {
        s32 timer = screen->timer - 1;

        screen->timer = timer;
        if (screen->timer == 0)
        {
            struct GameOverChoice *rec = &gGameOverChoices[screen->style][screen->cursor - 1];
            struct Room *owner = (struct Room *)screen->task.parent;
            struct BroStats *bros;

            music_stop(1);
            if (screen != NULL)
                game_over_tear_down(screen, 3);
            task_resume(&owner->task);
            owner->exit = &rec->exit;
            owner->fadeColour = 0;
            owner->startsBattle = 0;
            owner->tornDown = 0;
            if (owner->backup->taken)
                room_restore_backup(owner);
            if (!owner->together && owner->joinsOnLeave)
                bros_join(owner, 1);
            bros_set_pair_move(owner, PAIR_MOVE_NONE, 0);
            room_take_exit(owner);
            owner->afterGameOver = 1;
            gSys.tickOn = 1;
            bros = gParty->bros;
            bros[0].hp = bros[0].maxHp;
            bros[0].bp = bros[0].maxBp;
            bros[1].hp = bros[1].maxHp;
            bros[1].bp = bros[1].maxBp;
            return;
        }
        gBgRequestPtr->evy = FADE_FRAMES - timer;
        break;
    }
    }

    sprites_step_anims();
}

/* Draws the Game Over screen's sprites, and the bros' levels, the time, the coins and the bros' faces of the
 * save or of the party, whichever the cursor is on. */
void game_over_draw_task_update(struct Task *task)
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
    oam = draw_file_levels(oam, party->bros[0].level, party->bros[1].level, 0);
    seconds = UDIV(playTime, 60 * 60);
    oam = draw_coins_and_time(oam, UDIV(seconds, 60), UMOD(seconds, 60), party->coins);
    sprites_draw();
    WRITE_OAM_NODES(oam);
    oam = draw_file_portraits(oam, hud[0], hud[1]);
    gSys.oamCur = oam;
}

/* Destructor of the Game Over screen (flags & 1: frees it too) */
void game_over_destroy(struct GameOver *screen, u32 flags)
{
    game_over_tear_down(screen, flags);
}

/* Makes obj the task that draws the Game Over screen. */
struct Task *game_over_draw_task_init(struct Task *obj, u8 kind, const u8 *tag)
{
    task_insert(obj, kind, tag);
    obj->vtable = gGameOverDrawTaskClass;
    return obj;
}

extern u8 gLogosClass[];
extern u8 gLogosDrawTaskClass[];
extern const u8 gNintendoLogo[];
extern const u8 gNintendoLogoMap[];
extern const u8 gDeveloperLogoMap[];
extern const u8 gDeveloperLogoTiles[];
extern const u8 gNintendoLogoPalette[];

/* logos_destroy, inlined where the logos end. */
static inline void logos_tear_down(struct Logos *logos, u32 flags)
{
    logos->task.vtable = gLogosClass;
    sprites_free();
    if (logos->drawTask != NULL)
        task_remove(logos->drawTask, 3);
    task_remove(&logos->task, flags);
}

/* Starts the logos. */
struct Logos *logos_init(struct Logos *logos, u32 prio, const u8 *tag)
{
    struct Task *drawTask;
    u8 *block;
    struct ScoreRecord *record;

    task_insert(&logos->task, prio, tag);
    logos->task.vtable = gLogosClass;
    BG_PALETTE(0)[0] = RGB_WHITE;
    gSys.bgPalDirty = 1;
    REG_BUF_DISPCNT = 0;
    frame_update();
    drawTask = heap_new(sizeof(struct Task), 0, gHeapTagTitleRecord, 0);
    task_insert(drawTask, 8, gHeapTagTitleRecord);
    drawTask->vtable = gLogosDrawTaskClass;
    logos->drawTask = drawTask;
    drawTask->parent = &logos->task;
    gUnpackMode = NULL;
    sprites_init(0, 0, 0, 0x80);
    ((struct {
        u8 lo2 : 2;
        u8 b2 : 1;
        u8 rest : 5;
    } *)&gObjLists)
        ->b2 = 1;
    logos->mario = sprite_new(2, BRO_SPRITE_MARIO, 1, -1, -1, -1, -1);
    sprite_set_anim(logos->mario, 0xC, -1, NULL, 0);
    logos->mario->x = 0x50;
    logos->mario->y = 0xFFDD;
    logos->mario->oam.flip.x = 1;
    logos->luigi = sprite_new(2, BRO_SPRITE_LUIGI, 1, -1, -1, -1, -1);
    sprite_set_anim(logos->luigi, 0xC, -1, NULL, 0);
    logos->luigi->x = 0xA0;
    logos->luigi->y = 0xFFDD;
    logos->developer = sprite_new(7, 0x814F, 1, -1, -1, -1, -1);
    sprite_set_anim(logos->developer, 0, -1, NULL, 0);
    logos->developer->x = 0x78;
    logos->developer->y = 0x4A;
    sprite_load_tiles(0, 0x100D, -1, 1);
    sprite_load_tiles(0, 0x100E, -1, 1);
    logos->marioX = 0x5000;
    logos->marioY = 0xFFFFDD00;
    logos->luigiX = 0xA000;
    logos->luigiY = 0xFFFFDD00;
    block = heap_new_array(0x8000, 1, gHeapTagTitleUnpack, 0);
    gRamDecompressRoutine(gNintendoLogo, block);
    CpuFastCopy(block, (void *)0x06008000, read_packed_length(gNintendoLogo));
    CpuFastCopy(gNintendoLogoMap, (void *)0x0600E000, 0x500);
    CpuFastFill(0, (void *)0x0600E500, 0x300);
    gRamDecompressRoutine(gDeveloperLogoTiles, block);
    CpuFastCopy(block, (void *)0x0600C000, read_packed_length(gDeveloperLogoTiles));
    CpuFastCopy(gDeveloperLogoMap, (void *)0x0600E800, 0x500);
    heap_delete(block);
    gUnpackMode = decompress_routine_tail;
    record = save_record_get();
    gResetInfo.score = record->score;
    gResetInfo.phase = record->phase;
    gResetInfo.bootMode = BOOT_NORMAL;
    gResetInfo.easySleep = gSaveFile->opts.easySleep;
    gResetInfo.autoSleep = gSaveFile->opts.autoSleep;
    gResetInfo.lang = gSaveFile->opts.lang;
    gResetInfo.gbPlayer = gSys.gbPlayer;
    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(28);
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 99;
    logos->logoY = 0x6300;
    CpuFastCopy(gNintendoLogoPalette, BG_PALETTE(0), 0x20);
    BG_PALETTE(0)[0] = RGB_WHITE;
    gSys.bgPalDirty = 0xFFFF;
    sprite_turn_on(logos->mario);
    sprite_turn_on(logos->luigi);
    logos->speedY = 0;
    logos->gravity = 0x75;
    logos->brosMove = 1;
    logos->task.state = LOGO_FALL;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_OBJ_ON;
    return logos;
}

extern const u8 gDeveloperLogoPalette[];
extern const u8 gHeapTagTitle[];
extern const u8 gHeapTagOptionsMenu[];

/* Runs the logos: moves the bros and Nintendo's logo, fades to the developer's, which a key skips, and goes on to
 * the title screen, or to the choice of the language when there is none yet. */
void logos_update(struct Logos *logos)
{
    switch (logos->task.state)
    {
    case LOGO_FALL:
        logos->marioY += logos->speedY;
        logos->luigiY += logos->speedY;
        logos->logoY -= logos->speedY;
        logos->speedY += logos->gravity;
        if (logos->logoY <= 0)
        {
            logos->timer = FADE_FRAMES;
            logos->logoY = 0;
            logos->speedY = -0x52C;
            play_sound(0x86, -1);
            logos->task.state = LOGO_SHAKE;
        }
        break;
    case LOGO_SHAKE:
        if (logos->timer > 10)
            logos->logoY ^= 0x200;
        else
            logos->logoY ^= 0x100;
        if (--logos->timer == 0)
        {
            logos->timer = 100;
            REG_BUF_BG0VOFS = 0;
            logos->task.state = LOGO_HOLD;
        }
        break;
    case LOGO_HOLD:
        if (logos->timer == 80)
            play_sound(0xDD, -1);
        if (--logos->timer == 0)
        {
            logos->timer = FADE_FRAMES;
            REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
            REG_BUF_BLDY = 0;
            logos->task.state = LOGO_FADE_OUT;
        }
        break;
    case LOGO_FADE_OUT:
    {
        logos->timer--;
        REG_BUF_BLDY = FADE_FRAMES - logos->timer;
        if (logos->timer == 0)
        {
            sprite_turn_off(logos->mario);
            sprite_turn_off(logos->luigi);
            CpuFastCopy(gDeveloperLogoPalette, BG_PALETTE(0), 0x20);
            gSys.bgPalDirty = 0xFFFF;
            REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(3) | BGCNT_SCREENBASE(29);
            sprite_turn_on(logos->developer);
            logos->developer->flags.bits.hold = 1;
            logos->timer = FADE_FRAMES;
            logos->task.state = DEVELOPER_FADE_IN;
        }
        break;
    }
    case DEVELOPER_FADE_IN:
    {
        logos->timer--;
        REG_BUF_BLDY = logos->timer;
        if (gSys.keys[0].pressed & (A_BUTTON | B_BUTTON | START_BUTTON))
        {
            logos->timer = FADE_FRAMES - logos->timer;
            logos->task.state = DEVELOPER_FADE_OUT;
            break;
        }
        if (logos->timer == 0)
        {
            logos->timer = 120;
            logos->developer->flags.bits.hold = 0;
            logos->developer->flags.bits.mode = ANIM_HOLD_LAST;
            logos->task.state = DEVELOPER_HOLD;
        }
        break;
    }
    case DEVELOPER_HOLD:
        if (!(gSys.keys[0].pressed & (A_BUTTON | B_BUTTON | START_BUTTON)) && --logos->timer != 0)
            break;
        logos->timer = FADE_FRAMES;
        logos->task.state = DEVELOPER_FADE_OUT;
        break;
    case DEVELOPER_FADE_OUT:
    {
        logos->timer--;
        REG_BUF_BLDY = FADE_FRAMES - logos->timer;
        if (logos->timer == 0)
        {
            if (logos != NULL)
            {
                logos_tear_down(logos, 3);
            }
            if (gSys.lang == LANG_NONE)
            {
                gSys.lang = 0;
                options_menu_create(heap_new(0x54, 0, gHeapTagOptionsMenu, 0), 8, gHeapTagOptionsMenu, 1);
            }
            else
                title_init(heap_new(0xE4, 0, gHeapTagTitle, 0), 8, gHeapTagTitle, 0);
            return;
        }
        break;
    }
    }
    if (logos->task.state <= LOGO_HOLD)
    {
        s32 bgY;

        if (logos->task.state != LOGO_FALL && logos->brosMove)
        {
            logos->marioX -= 0x180;
            logos->luigiX += 0x180;
            logos->marioY += logos->speedY;
            logos->luigiY += logos->speedY;
            logos->speedY += logos->gravity;
            if (logos->marioY > 0x5DFF)
            {
                logos->marioY = 0x5E00;
                logos->luigiY = 0x5E00;
                sprite_change(logos->mario, 2, 0x100D, 1, -1, -1, -1, -1);
                sprite_set_anim(logos->mario, 0, -1, NULL, 0);
                sprite_turn_on(logos->mario);
                logos->mario->oam.flip.x ^= 1;
                logos->mario->flags.bits.mode = ANIM_HOLD_LAST;
                sprite_change(logos->luigi, 2, 0x100E, 1, -1, -1, -1, -1);
                sprite_set_anim(logos->luigi, 0, -1, NULL, 0);
                sprite_turn_on(logos->luigi);
                logos->luigi->flags.bits.mode = ANIM_HOLD_LAST;
                logos->brosMove = 0;
            }
        }
        REG_BUF_BG0VOFS = logos->logoY / 256;
        logos->mario->x = logos->marioX / 256;
        logos->mario->y = logos->marioY / 256;
        logos->luigi->x = logos->luigiX / 256;
        logos->luigi->y = logos->luigiY / 256;
    }
    sprites_step_anims();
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

/* The title screen with the main menu: the game, Mario Bros. and the options (title_init). */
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

#define TITLE_X 121
#define TITLE_Y 80
#define ENTRY_X 180
#define ENTRY_Y(row) (100 + (row) * 20)
#define CURSOR_Y(row) (92 + (row) * 20)
#define HERO_FLOOR_Y 140
#define HERO_MENU_X 64

/* title_destroy, inlined where the title screen ends. */
static inline void title_tear_down(struct TitleScreen *title, u32 flags)
{
    title->task.vtable = gTitleClass;
    DmaStop(0);
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
    if (title->record != NULL)
        task_remove(&title->record->task, 3);
    heap_delete(gTitleScroll);
    sprites_free();
    BG_PALETTE(0)[0] = RGB_WHITE;
    gSys.bgPalDirty |= 1;
    REG_BUF_DISPCNT = 0;
    gSys.keys[0].interval = 2;
    frame_update();
    task_remove(&title->task, flags);
}

static inline void bg2_reset(void)
{
    REG_BUF_BG2HOFS = 0;
    REG_BUF_BG2VOFS = 0;
    REG_BUF_BG2PA = 0x100;
    REG_BUF_BG2PB = 0;
    REG_BUF_BG2PC = 0;
    REG_BUF_BG2PD = 0x100;
    REG_BUF_BG2X = 0;
    REG_BUF_BG2Y = 0;
}

static inline void title_show_whole(struct TitleScreen *title)
{
    sprite_set_anim(title->sprites[TITLE_ZOOM1], 0, 0, NULL, 0);
    title->sprites[TITLE_ZOOM1]->x = TITLE_X;
    title->sprites[TITLE_ZOOM1]->y = TITLE_Y;
    title->sprites[TITLE_ZOOM1]->scaleX = 0x100;
    title->sprites[TITLE_ZOOM1]->scaleY = 0x100;
    title->sprites[TITLE_ZOOM1]->priority.bits.prio0 = 0;
    title->sprites[TITLE_ZOOM1]->priority.bits.prio1 = 0;
    title->sprites[TITLE_ZOOM1]->depth = 2;
    sprite_turn_on(title->sprites[TITLE_ZOOM1]);
}

static inline void title_window_open(void)
{
    gBgRequestPtr->win0On = 1;
    gBgRequestPtr->win0Right = SCREEN_WIDTH;
    gBgRequestPtr->win0Left = 0;
    gBgRequestPtr->win0Bottom = SCREEN_HEIGHT;
    gBgRequestPtr->win0Top = 144;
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
}

#define WOBBLE_STEPS 17
#define ZOOM_SMALL 0x33

#define TITLE_ZOOM_STEP(zoom) \
    (zoom).t -= 98;           \
    (zoom).y -= (zoom).t;     \
    (zoom).scaleX += 5;       \
    (zoom).scaleY = (zoom).scaleX
#define TITLE_WOBBLE_STEP(zoom, table)       \
    (zoom).scaleX = table[(zoom).t * 2];     \
    (zoom).scaleY = table[(zoom).t * 2 + 1]; \
    if ((u16)++(zoom).t == WOBBLE_STEPS)

/* Starts the title screen: with its intro when mode is 0, else at the menu with the cursor on entry mode - 1. */
struct TitleScreen *title_init(struct TitleScreen *title, u32 prio, const u8 *tag, u32 mode)
{
    struct ScoreRecord *record;
    void *block;
    u16 *first;
    u16 *tbl;
    u32 code;
    u32 i;
    u8 *palette;

    task_insert(&title->task, prio, tag);
    title->task.vtable = gTitleClass;
    BG_PALETTE(0)[0] = RGB_WHITE;
    gSys.bgPalDirty = 1;
    REG_BUF_DISPCNT = 0;
    frame_update();
    gSys.keys[0].interval = 8;
    record = save_record_get();
    gResetInfo.score = record->score;
    gResetInfo.phase = record->phase;
    gResetInfo.bootMode = BOOT_NORMAL;
    gResetInfo.easySleep = gSaveFile->opts.easySleep;
    gResetInfo.autoSleep = gSaveFile->opts.autoSleep;
    gResetInfo.lang = gSaveFile->opts.lang;
    gResetInfo.gbPlayer = gSys.gbPlayer;
    gTitleScroll = heap_new(sizeof(struct TitleScroll), 0, gHeapTagTitleScroll, 1);
    STORE_NEW(title->record,
              title_record_init(heap_new(sizeof(struct TitleRecord), 0, gHeapTagTitleRecord, 0), 8,
                                gHeapTagTitleRecord, gResetInfo.score, gResetInfo.phase));
    title->record->task.parent = &title->task;
    title->cursor = mode != 0 ? mode - 1 : 0;
    title->iconAnim = 0;
    title->timer = FADE_FRAMES;
    title->skipping = 0;
    title->canSkip = 1;
    title->parts[0] = 0;
    for (i = 1; i < TITLE_PARTS; i++)
        title->parts[i] = -1;
    gUnpackMode = NULL;
    block = heap_new_array(0x8000, 1, gHeapTagTitleUnpack, 0);
    gRamDecompressRoutine(gTitleSkyCopyright, block);
    CpuFastCopy(block, (void *)0x06000000, read_packed_length(gTitleSkyCopyright));
    gRamDecompressRoutine(gTitleLogoTiles, block);
    CpuFastCopy(block, (void *)0x06004000, read_packed_length(gTitleLogoTiles));
    CpuFastCopy(gTitleCopyrightMap, (void *)0x0600C000, 0x500);
    CpuFastCopy(gTitleSkyMap, (void *)0x0600D000, 0x1000);
    CpuFastCopy(gTitleLogoMap, (void *)0x0600C800, 0x4E0);
    heap_delete(block);
    sprites_init(0, 0, 0, 0);
    first = (u16 *)gTitlePromptSprites;
    code = first[gSys.lang];
    tbl = (u16 *)gTitleSprites;
    title->sprites[TITLE_PROMPT] = sprite_new(0, code, tbl[1], -1, -1, -1, -1);
    sprite_set_anim(title->sprites[TITLE_PROMPT], 0, -1, NULL, 0);
    for (i = TITLE_CURSOR; i <= TITLE_ZOOM1; i++)
    {
        *(title->sprites + i) = sprite_new(0, tbl[i * 2], tbl[i * 2 + 1], -1, -1, -1, -1);
        sprite_set_anim(*(title->sprites + i), 0, -1, NULL, 0);
    }

    if (mode == 0)
    {
        title->heroX = SCREEN_WIDTH / 2 << 8;
        title->heroY = 0;
        title->heroSpeedY = 0x200;
        sprite_set_anim(title->sprites[TITLE_HERO], 0, 0, NULL, 0);
        title->sprites[TITLE_HERO]->x = SCREEN_WIDTH / 2;
        title->sprites[TITLE_HERO]->y = 0;
        title->sprites[TITLE_HERO]->priority.bits.prio0 = 0;
        title->sprites[TITLE_HERO]->priority.bits.prio1 = 1;
        title->sprites[TITLE_HERO]->depth = 2;
        sprite_turn_on(title->sprites[TITLE_HERO]);
    }
    else
        title_show_menu(title, mode);
    gUnpackMode = decompress_routine_tail;
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BUF_BLDY = FADE_FRAMES;
    REG_BUF_BG0CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(24);
    REG_BUF_BG1CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(26) | BGCNT_TXT512x256;
    REG_BUF_BG2CNT =
        BGCNT_PRIORITY(0) | BGCNT_CHARBASE(1) | BGCNT_256COLOR | BGCNT_SCREENBASE(25) | BGCNT_TXT512x256;
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 0;
    REG_BUF_BG1HOFS = 0;
    REG_BUF_BG1VOFS = 0;
    if (gSys.gbPlayer == 0)
        palette = gTitlePalette;
    else
        palette = gTitlePaletteGbPlayer;
    CpuFastCopy(palette, BG_PALETTE(0), 0x1C0);
    BG_PALETTE(0)[0] = RGB_WHITE;
    gSys.bgPalDirty = 0xFFFF;
    gSys.objPalDirty = 0xFFFF;
    set_irq_callback(IRQ_SLOT_VBLANK, title_irq_vblank);
    music_play(0, SONG_TITLE, -1);
    if (mode == 0)
    {
        title->fadeNext = 0;
        REG_BUF_DISPCNT |= DISPCNT_MODE_1 | DISPCNT_OBJ_1D_MAP | DISPCNT_BG1_ON | DISPCNT_OBJ_ON;
    }
    else
    {
        title->fadeNext = 2;
        REG_BUF_DISPCNT |= DISPCNT_MODE_1 | DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON |
                           DISPCNT_BG2_ON | DISPCNT_OBJ_ON;
    }
    return title;
}

/* Puts everything where the intro would have left it, for one who skips it. */
void title_end_intro(struct TitleScreen *title)
{
    sprite_turn_off(title->sprites[TITLE_ZOOM2]);
    title_show_whole(title);
    sprite_set_anim(title->sprites[TITLE_HERO], 2, 0, NULL, 0);
    title->sprites[TITLE_HERO]->x = SCREEN_WIDTH / 2;
    title->sprites[TITLE_HERO]->y = HERO_FLOOR_Y;
    title->sprites[TITLE_HERO]->priority.bits.prio0 = 0;
    title->sprites[TITLE_HERO]->priority.bits.prio1 = 1;
    title->sprites[TITLE_HERO]->depth = 2;
    title->sprites[TITLE_HERO]->flags.bits.hold = 1;
    sprite_turn_on(title->sprites[TITLE_HERO]);
    title->heroX = SCREEN_WIDTH / 2 << 8;
    title->heroY = HERO_FLOOR_Y << 8;
    title->canSkip = 0;
    bg2_reset();
    REG_BUF_BG0CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(24);
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 0;
    REG_BUF_DISPCNT |= DISPCNT_BG0_ON;
    title->zooms[0].y = 0;
    title->zooms[0].scaleX = 0x100;
    title->zooms[0].scaleY = 0x100;
    title->parts[0] = -1;
}

extern const u8 gTitleEntryAnims[];

/* Shows the menu at once, with the cursor on `entry` (1-3), when one comes back to the title. */
void title_show_menu(struct TitleScreen *title, u32 entry)
{
    u8 i;
    s32 j;
    s32 y;
    const u8 *table;
    u8 *lang;
    sprite_turn_off(title->sprites[TITLE_ZOOM2]);
    sprite_turn_off(title->sprites[TITLE_PROMPT]);
    i = 2;
    j = 0;
    table = gTitleEntryAnims;
    lang = &gSysLang;
    for (y = ENTRY_Y(0); y < SCREEN_HEIGHT; i++, j++, y += 20)
    {
        sprite_set_anim(title->sprites[i], table[(*lang * 3) + j], 0, NULL, 0);
        title->sprites[i]->x = ENTRY_X;
        title->sprites[i]->y = y;
        sprite_turn_on(title->sprites[i]);
    }

    sprite_set_anim(title->sprites[TITLE_CURSOR], 0xD, 0, NULL, 0);
    title->sprites[TITLE_CURSOR]->x = 112;
    title->sprites[TITLE_CURSOR]->y = CURSOR_Y(title->cursor);
    sprite_turn_on(title->sprites[TITLE_CURSOR]);
    title_show_whole(title);
    sprite_set_anim(title->sprites[TITLE_HERO], 4, 0, NULL, 0);
    title->sprites[TITLE_HERO]->x = HERO_MENU_X;
    title->sprites[TITLE_HERO]->y = HERO_FLOOR_Y;
    title->sprites[TITLE_HERO]->priority.bits.prio0 = 0;
    title->sprites[TITLE_HERO]->priority.bits.prio1 = 1;
    title->sprites[TITLE_HERO]->depth = 2;
    sprite_turn_on(title->sprites[TITLE_HERO]);
    sprite_set_anim(title->sprites[TITLE_ICON], (entry - 1) * 3 + 1, 0, NULL, 0);
    title->sprites[TITLE_ICON]->x = HERO_MENU_X;
    title->sprites[TITLE_ICON]->y = HERO_FLOOR_Y;
    title->sprites[TITLE_ICON]->priority.bits.prio0 = 1;
    title->sprites[TITLE_ICON]->depth = 1;
    sprite_turn_on(title->sprites[TITLE_ICON]);
    title->iconAnim = 1;
    title_window_open();
    bg2_reset();
    title->zooms[0].y = 0;
    title->zooms[0].scaleX = 0x100;
    title->zooms[0].scaleY = 0x100;
    sio_start_multi();
}

/* VBlank callback: moves the clouds, fills in the scroll position of every scanline, and starts the DMA. */
void title_irq_vblank(void)
{
    struct TitleScroll *scroll = gTitleScroll;
    u16 *line;
    s32 group;
    u8 lineNo;
    vu32 *dma;

    scroll->groupPos[0] -= 0x40;
    scroll->groupPos[1] -= 0x80;
    scroll->groupPos[2] -= 0x40;
    scroll->groupPos[3] -= 0x20;
    lineNo = 0;
    line = scroll->lineHofs;
    for (group = 0; group < 5; group++)
    {
        u16 hofs = gTitleScroll->groupPos[group] / 256;
        u32 lastLine = gTitleScrollGroupEnds[group];

        while (lineNo <= lastLine)
        {
            *line = hofs;
            lineNo++;
            line++;
        }
    }
    REG_BG1HOFS = gTitleScroll->lineHofs[0];
    dma = (vu32 *)REG_ADDR_DMA0SAD;
    REG_DMA0CNT_H = 0;
    dma[0] = (u32)&gTitleScroll->lineHofs[1];
    dma[1] = (u32)&REG_BG1HOFS;
    dma[2] = DMA_EACH_HBLANK(DMA_DEST_FIXED, 1);
}

/* Not const: with it the state would be compared before it is stored. */
extern u8 gTitleFadeInNext[];
extern const s16 gTitleLogoWobble[];
extern const s16 gTitleZoom1Wobble[];
extern const s16 gTitleZoom2Wobble[];
extern const u8 gHeapTagFileSelect[];

/* Runs the title screen: the intro where the parts of the title fly in, "press start", the menu, and what
 * was chosen. */
void title_update(struct TitleScreen *title)
{
    sprites_step_anims();
    switch (title->task.state)
    {
    case TITLE_FADE_IN:
    {
        title->timer--;
        REG_BUF_BLDY = title->timer;
        if (title->timer == 0)
        {
            title->task.state = gTitleFadeInNext[title->fadeNext];
            if (title->task.state == TITLE_WAIT)
                title->timer = 60;
        }
        break;
    }
    case TITLE_INTRO:
    {
        s32 i;

        for (i = 0; i < TITLE_PARTS; i++)
        {
            if (title->parts[i] < 0)
                continue;
            switch (i)
            {
            case 0:
                switch (title->parts[0])
                {
                case 0:
                    title->heroY += title->heroSpeedY;
                    title->heroSpeedY += 0x20;
                    if (title->heroY >= HERO_FLOOR_Y << 8)
                    {
                        title->heroY = HERO_FLOOR_Y << 8;
                        sprite_set_anim(title->sprites[TITLE_HERO], 1, 0, NULL, 0);
                        title->sprites[TITLE_HERO]->flags.bits.mode = ANIM_HOLD_LAST;
                        title->parts[0] = 1;
                    }
                    break;
                case 1:
                    if (title->sprites[TITLE_HERO]->flags.bits.animDone)
                    {
                        sprite_set_anim(title->sprites[TITLE_HERO], 2, 0, NULL, 0);
                        title->sprites[TITLE_HERO]->flags.bits.mode = ANIM_HOLD_LAST;
                        title->parts[0] = 2;
                    }
                    break;
                case 2:
                    if (title->sprites[TITLE_HERO]->flags.bits.animDone)
                    {
                        sprite_set_anim(title->sprites[TITLE_HERO], 3, 0, NULL, 0);
                        title->sprites[TITLE_HERO]->flags.bits.mode = ANIM_HOLD_LAST;
                        title->parts[0] = 3;
                    }
                    break;
                case 3:
                    if (title->sprites[TITLE_HERO]->flags.bits.animDone)
                    {
                        sprite_set_anim(title->sprites[TITLE_HERO], 4, 0, NULL, 0);
                        REG_BUF_DISPCNT |= DISPCNT_BG2_ON;
                        title->zooms[0].t = 0xA00;
                        title->zooms[0].y = 145 << 8;
                        title->zooms[0].scaleX = ZOOM_SMALL;
                        title->zooms[0].scaleY = ZOOM_SMALL;
                        title->affSrc.texX = 120 << 8;
                        title->affSrc.texY = 64 << 8;
                        title->affSrc.scrX = 0x78;
                        title->affSrc.scrY = 0x40;
                        title->affSrc.sx = 0x100;
                        title->affSrc.sy = 0x100;
                        title->affSrc.alpha = 0;
                        title->parts[0] = 4;
                        title->parts[1] = 0;
                        title->frame = 0;
                    }
                    break;
                case 4:
                    if (title->frame < 0xFFFF)
                    {
                        switch (title->frame)
                        {
                        case 0x20:
                            title->zooms[1].t = 0x9A6;
                            title->zooms[1].y = 146 << 8;
                            title->zooms[1].scaleX = ZOOM_SMALL;
                            title->zooms[1].scaleY = ZOOM_SMALL;
                            sprite_set_anim(title->sprites[TITLE_ZOOM1], 0, 0, NULL, 0);
                            title->sprites[TITLE_ZOOM1]->x = TITLE_X;
                            title->sprites[TITLE_ZOOM1]->y = 0x92;
                            title->sprites[TITLE_ZOOM1]->scaleX = ZOOM_SMALL;
                            title->sprites[TITLE_ZOOM1]->scaleY = ZOOM_SMALL;
                            title->sprites[TITLE_ZOOM1]->priority.bits.prio0 = 1;
                            title->sprites[TITLE_ZOOM1]->priority.bits.prio1 = 1;
                            title->sprites[TITLE_ZOOM1]->depth = 0;
                            sprite_turn_on(title->sprites[TITLE_ZOOM1]);
                            title->parts[2] = 0;
                            break;
                        case 0x40:
                            title->zooms[2].t = 0x799;
                            title->zooms[2].y = 143 << 8;
                            title->zooms[2].scaleX = ZOOM_SMALL;
                            title->zooms[2].scaleY = ZOOM_SMALL;
                            sprite_set_anim(title->sprites[TITLE_ZOOM2], 0, 0, NULL, 0);
                            title->sprites[TITLE_ZOOM2]->x = 0x76;
                            title->sprites[TITLE_ZOOM2]->y = 0x8F;
                            title->sprites[TITLE_ZOOM2]->scaleX = ZOOM_SMALL;
                            title->sprites[TITLE_ZOOM2]->scaleY = ZOOM_SMALL;
                            title->sprites[TITLE_ZOOM2]->priority.bits.prio0 = 1;
                            title->sprites[TITLE_ZOOM2]->priority.bits.prio1 = 1;
                            title->sprites[TITLE_ZOOM2]->depth = 0;
                            sprite_turn_on(title->sprites[TITLE_ZOOM2]);
                            title->parts[3] = 0;
                            break;
                        }
                        title->frame++;
                    }
                    break;
                case 5:
                    if (title->sprites[TITLE_HERO]->flags.bits.animDone)
                    {
                        sprite_set_anim(title->sprites[TITLE_HERO], 2, 0, NULL, 0);
                        title->sprites[TITLE_HERO]->flags.bits.hold = 1;
                        sprite_turn_off(title->sprites[TITLE_ZOOM2]);
                        title->parts[0] = -1;
                        REG_BUF_BG0CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(24);
                        REG_BUF_BG0HOFS = 0;
                        REG_BUF_BG0VOFS = 0;
                        REG_BUF_DISPCNT |= DISPCNT_BG0_ON;
                        if (!title->skipping)
                        {
                            title->timer = 60;
                            title->task.state = TITLE_WAIT;
                        }
                    }
                    break;
                }
                title->sprites[TITLE_HERO]->x = title->heroX / 256;
                title->sprites[TITLE_HERO]->y = title->heroY / 256;
                break;
            case 1:
                switch (title->parts[1])
                {
                case 0:
                    TITLE_ZOOM_STEP(title->zooms[0]);
                    if (title->zooms[0].scaleX >= 0x100)
                    {
                        REG_BUF_BG2CNT = BGCNT_PRIORITY(1) | BGCNT_CHARBASE(1) | BGCNT_256COLOR |
                                         BGCNT_SCREENBASE(25) | BGCNT_TXT512x256;
                        title->zooms[0].scaleX = 0x100;
                        title->parts[1] = 1;
                        title->zooms[0].t = 0;
                    }
                    break;
                case 1:
                    TITLE_WOBBLE_STEP(title->zooms[0], gTitleLogoWobble)
                    title->parts[1] = -1;
                    break;
                }
                title->affSrc.sx = DIV(0x10000, title->zooms[0].scaleX);
                title->affSrc.sy = DIV(0x10000, title->zooms[0].scaleY);
                title->affSrc.scrY = title->zooms[0].y / 256;
                bg_affine_set(&title->affSrc, &title->affDst, 1);
                REG_BUF_BG2PA = title->affDst.pa;
                REG_BUF_BG2PB = title->affDst.pb;
                REG_BUF_BG2PC = title->affDst.pc;
                REG_BUF_BG2PD = title->affDst.pd;
                REG_BUF_BG2X = title->affDst.dx;
                REG_BUF_BG2Y = title->affDst.dy;
                break;
            case 2:
                switch (title->parts[2])
                {
                case 0:
                    TITLE_ZOOM_STEP(title->zooms[1]);
                    if (title->zooms[1].scaleX >= 0x100)
                    {
                        title->zooms[1].scaleX = 0x100;
                        title->parts[2] = 1;
                        title->zooms[1].t = 0;
                    }
                    break;
                case 1:
                    TITLE_WOBBLE_STEP(title->zooms[1], gTitleZoom1Wobble)
                    title->parts[2] = -1;
                    break;
                }
                title->sprites[TITLE_ZOOM1]->y = title->zooms[1].y / 256;
                title->sprites[TITLE_ZOOM1]->scaleX = title->zooms[1].scaleX;
                title->sprites[TITLE_ZOOM1]->scaleY = title->zooms[1].scaleY;
                break;
            case 3:
                switch (title->parts[3])
                {
                case 0:
                    title->zooms[2].t -= 0x62;
                    if (title->zooms[2].t < 0)
                    {
                        struct Sprite *sprite = title->sprites[TITLE_ZOOM2];

                        sprite->priority.bits.prio1 = 0;
                        sprite->priority.bits.prio0 = 0;
                    }
                    title->zooms[2].y -= title->zooms[2].t;
                    title->zooms[2].scaleX += 5;
                    title->zooms[2].scaleY = title->zooms[2].scaleX;
                    if (title->zooms[2].scaleX >= 0x100)
                    {
                        title->zooms[2].scaleX = 0x100;
                        title->parts[3] = 1;
                        title->zooms[2].t = 0;
                    }
                    break;
                case 1:
                    TITLE_WOBBLE_STEP(title->zooms[2], gTitleZoom2Wobble)
                    {
                        sprite_set_anim(title->sprites[TITLE_HERO], 5, 0, NULL, 0);
                        title->parts[0] = 5;
                        title->canSkip = 0;
                        title->parts[3] = -1;
                    }
                    break;
                }
                title->sprites[TITLE_ZOOM2]->y = title->zooms[2].y / 256;
                title->sprites[TITLE_ZOOM2]->scaleX = title->zooms[2].scaleX;
                title->sprites[TITLE_ZOOM2]->scaleY = title->zooms[2].scaleY;
                break;
            }
        }
        if (!title->skipping)
        {
            if (title->canSkip &&
                (gSys.keys[0].pressed & (A_BUTTON | B_BUTTON | SELECT_BUTTON | START_BUTTON)))
            {
                title->skipping = 1;
                title->timer = FADE_FRAMES;
            }
        }
        else
        {
            s32 t;

            title->timer--;
            REG_BUF_BLDY = FADE_FRAMES - title->timer;
            if (title->timer == 0)
            {
                title->task.state = TITLE_FADE_IN;
                title->fadeNext = 1;
                title->timer = FADE_FRAMES;
                title_end_intro(title);
                REG_BUF_DISPCNT |= DISPCNT_MODE_1 | DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON |
                                   DISPCNT_BG2_ON | DISPCNT_OBJ_ON;
            }
        }
        break;
    }
    case TITLE_WAIT:
        if (--title->timer == 0)
        {
            title->promptY = 120 << 8;
            sprite_set_anim(title->sprites[TITLE_PROMPT], 0, 0, NULL, 0);
            title->sprites[TITLE_PROMPT]->x = SCREEN_WIDTH / 2;
            title->sprites[TITLE_PROMPT]->y = 0x78;
            title->sprites[TITLE_PROMPT]->priority.bits.prio0 = 0;
            title->sprites[TITLE_PROMPT]->priority.bits.prio1 = 0;
            title->sprites[TITLE_PROMPT]->depth = 0;
            sprite_turn_on(title->sprites[TITLE_PROMPT]);
            title->task.state = TITLE_PRESS_START;
        }
        break;
    case TITLE_PRESS_START:
        if (gSys.keys[0].pressed & (A_BUTTON | START_BUTTON))
        {
            title->promptSpeed = 0;
            title->parts[4] = 2;
            title->heroSpeedX = 0;
            title->parts[0] = 6;
            play_sound(SOUND_CHOOSE, -1);
            title->task.state = TITLE_OPEN_MENU;
        }
        break;
    case TITLE_OPEN_MENU:
    {
        s32 i;

        for (i = 0; i < TITLE_PARTS; i++)
        {
            if (title->parts[i] < 0)
                continue;
            switch (i)
            {
            case 0:
                switch (title->parts[0])
                {
                case 6:
                    title->heroSpeedX -= 0x66;
                    title->heroX += title->heroSpeedX;
                    if (title->heroX <= 32 << 8)
                    {
                        title->heroX = HERO_MENU_X << 8;
                        sprite_set_anim(title->sprites[TITLE_HERO], 6, 0, NULL, 0);
                        title->frame = 0;
                        title->parts[0] = 7;
                    }
                    break;
                case 7:
                    if (title->sprites[TITLE_HERO]->flags.bits.animDone)
                    {
                        sprite_set_anim(title->sprites[TITLE_HERO], 4, 0, NULL, 0);
                        title->parts[0] = -1;
                    }
                    if (title->frame < 0xFFFF)
                    {
                        if (title->frame == 0xF)
                        {
                            title->cursorX = HERO_MENU_X << 8;
                            title->cursorY = 130 << 8;
                            title->cursorSpeedX = 0x180;
                            title->cursorSpeedY = 0x600;
                            sprite_set_anim(title->sprites[TITLE_CURSOR], 0xB, 0, NULL, 0);
                            title->sprites[TITLE_CURSOR]->x = HERO_MENU_X;
                            title->sprites[TITLE_CURSOR]->y = 0x82;
                            title->sprites[TITLE_CURSOR]->priority.bits.prio0 = 0;
                            title->sprites[TITLE_CURSOR]->priority.bits.prio1 = 0;
                            title->sprites[TITLE_CURSOR]->depth = 0;
                            sprite_turn_on(title->sprites[TITLE_CURSOR]);
                            title->parts[5] = 0;
                        }
                        title->frame++;
                    }
                    break;
                }
                title->sprites[TITLE_HERO]->x = title->heroX / 256;
                title->sprites[TITLE_HERO]->y = title->heroY / 256;
                break;
            case 4:
                if (title->parts[4] == 2)
                {
                    title->promptSpeed -= 0x62;
                    title->promptY -= title->promptSpeed;
                    if (title->promptY >= 176 << 8)
                    {
                        sprite_turn_off(title->sprites[TITLE_PROMPT]);
                        title->parts[4] = -1;
                    }
                }
                title->sprites[TITLE_PROMPT]->y = title->promptY / 256;
                break;
            case 5:
                switch (title->parts[5])
                {
                case 0:
                    title->cursorSpeedY -= 0x62;
                    title->cursorY -= title->cursorSpeedY;
                    title->cursorX += title->cursorSpeedX;
                    if (title->cursorSpeedY < 0 && title->cursorY >= HERO_FLOOR_Y << 8)
                    {
                        title->cursorY = HERO_FLOOR_Y << 8;
                        title->row = 2;
                        title->parts[5] = 1;
                    }
                    break;
                case 1:
                    if (title->cursorY / 256 <= CURSOR_Y(title->row))
                    {
                        sprite_set_anim(title->sprites[TITLE_ENTRIES + title->row],
                                        gTitleEntryAnims[gSys.lang * 3 + title->row], 0, NULL, 0);
                        title->sprites[TITLE_ENTRIES + title->row]->x = ENTRY_X;
                        title->sprites[TITLE_ENTRIES + title->row]->y = ENTRY_Y(title->row);
                        sprite_turn_on(title->sprites[TITLE_ENTRIES + title->row]);
                        if (title->row == 0)
                        {
                            sprite_set_anim(title->sprites[TITLE_CURSOR], 0xC, 0, NULL, 0);
                            title->parts[5] = 2;
                        }
                        else
                            title->row--;
                    }
                    if (title->parts[5] == 1)
                        title->cursorY -= 0x600;
                    break;
                case 2:
                    if (title->sprites[TITLE_CURSOR]->flags.bits.animDone)
                    {
                        sprite_set_anim(title->sprites[TITLE_CURSOR], 0xD, 0, NULL, 0);
                        sprite_set_anim(title->sprites[TITLE_ICON], 0, 0, NULL, 0);
                        title->sprites[TITLE_ICON]->x = HERO_MENU_X;
                        title->sprites[TITLE_ICON]->y = HERO_FLOOR_Y;
                        title->sprites[TITLE_ICON]->priority.bits.prio0 = 1;
                        title->sprites[TITLE_ICON]->depth = 1;
                        sprite_turn_on(title->sprites[TITLE_ICON]);
                        title->iconAnim = 0;
                        title_window_open();
                        sio_start_multi();
                        title->task.state = TITLE_MENU;
                    }
                    break;
                }
                title->sprites[TITLE_CURSOR]->x = title->cursorX / 256;
                title->sprites[TITLE_CURSOR]->y = title->cursorY / 256;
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
            title->timer = FADE_FRAMES;
            play_sound(SOUND_CHOOSE, -1);
            music_set_volume(0, 0, 0x10);
            title->task.state = TITLE_LEAVE;
        }
        else
        {
            s8 prev = title->cursor;

            if (gSys.keys[0].fired & DPAD_UP)
            {
                if (--title->cursor < 0)
                    title->cursor = 2;
                play_sound(SOUND_CURSOR, -1);
            }
            else if (gSys.keys[0].fired & DPAD_DOWN)
            {
                if (++title->cursor > 2)
                    title->cursor = 0;
                play_sound(SOUND_CURSOR, -1);
            }
            if (title->cursor != prev)
            {
                if (title->iconAnim != 2)
                    sprite_set_anim(title->sprites[TITLE_ICON], prev * 3 + 2, 0, NULL, 0);
                title->iconAnim = 2;
                title->sprites[TITLE_CURSOR]->y = CURSOR_Y(title->cursor);
            }
        }
        break;
    case TITLE_LEAVE:
    {
        title->timer--;
        REG_BUF_BLDY = FADE_FRAMES - title->timer;
        if (title->timer != 0)
            break;
        if (title != NULL)
        {
            title_tear_down(title, 3);
        }
        switch (title->cursor)
        {
        case 0:
            sio_stop();
            session_alloc(0);
            REG_BUF_BLDCNT = 0;
            file_select_create(heap_new(sizeof(struct FileSelect), 0, gHeapTagFileSelect, 0), 8,
                               gHeapTagFileSelect, 0xFFFF);
            break;
        case 1:
            gResetInfo.bootMode = BOOT_MARIO_BROS;
            REG_BUF_BLDCNT = 0;
            soft_reset(0x40);
            break;
        case 2:
            sio_stop();
            options_menu_create(heap_new(0x54, 0, gHeapTagOptionsMenu, 0), 8, gHeapTagOptionsMenu, 0);
            break;
        }
        return;
    }
    }
    switch (title->iconAnim)
    {
    case 0:
        if (title->sprites[TITLE_ICON]->flags.bits.animDone)
        {
            sprite_set_anim(title->sprites[TITLE_ICON], title->cursor * 3 + 1, 0, NULL, 0);
            title->iconAnim = 1;
        }
        break;
    case 2:
        if (title->sprites[TITLE_ICON]->flags.bits.animDone)
        {
            sprite_set_anim(title->sprites[TITLE_ICON], title->cursor * 3, 0, NULL, 0);
            title->iconAnim = 0;
        }
        break;
    }
}

extern const s16 gTitleScoreY[];
extern const s16 gTitlePhaseY[];
extern u8 gTitleRecordClass[];

/* Draws the title's sprites, and the record on the picture of Mario Bros. while the cursor is on it. */
void title_record_update(struct TitleRecord *record)
{
    struct TitleScreen *title = (struct TitleScreen *)record->task.parent;
    u16 *oam;
    struct ObjListHead *lists;
    struct OamNode *node;
    s32 i;
    s32 j;
    s16 top;
    s16 bottom;
    sprites_draw();
    oam = gSys.oamCur;
    lists = &gObjLists;
    if (title->sprites[TITLE_ICON]->anim >= 3 && title->sprites[TITLE_ICON]->anim <= 5)
    {
        node = lists->oamCur;
        top = gTitleScoreY[title->sprites[TITLE_ICON]->cell - 10];
        for (i = 0; i < 6; i++)
        {
            node->attr0 = top - 34;
            node->attr1 = 43 + i * 7;
            node->attr2 = (record->score[i] + 0x2C) | 0x2400;
            node->attr3 = 0;
            node->key = 0x40000000;
            node = node->next;
        }

        bottom = gTitlePhaseY[title->sprites[TITLE_ICON]->cell - 10];
        for (j = 0; j < 2; j++)
        {
            node->attr0 = bottom - 21;
            node->attr1 = 64 + j * 7;
            node->attr2 = (record->phase[j] + 0x2C) | 0x2400;
            node->attr3 = 0;
            node->key = 0x40000000;
            node = node->next;
        }

        lists->oamCur = node;
    }
    WRITE_OAM_NODES(oam);
    gSys.oamCur = oam;
}

/* Makes record the task that draws the title's sprites and the record of Mario Bros. */
struct TitleRecord *title_record_init(struct TitleRecord *record, u8 kind, const u8 *tag, u32 score, u8 phase)
{
    s32 i;

    task_insert(&record->task, kind, tag);
    record->task.vtable = gTitleRecordClass;
    for (i = 0; i < 6; i++)
    {
        ((u8 *)record)[0x21 - i] = score % 10;
        score /= 10;
    }
    for (i = 0; i < 2; i++)
    {
        record->phase[1 - i] = phase % 10;
        phase /= 10;
    }
    return record;
}

/* Destructor of the title screen (flags & 1: frees it too) */
void title_destroy(struct TitleScreen *title, u32 flags)
{
    title_tear_down(title, flags);
}

/* Draws the sprites of the logos. */
void logos_draw_task_update(void)
{
    u16 *oam = gSys.oamCur;

    sprites_draw();
    WRITE_OAM_NODES(oam);
    gSys.oamCur = oam;
}

/* Destructor of the logos (flags & 1: frees them too) */
void logos_destroy(struct Logos *logos, u32 flags)
{
    logos_tear_down(logos, flags);
}

/* Makes obj the task that draws the sprites of the logos. */
struct Task *logos_draw_task_init(struct Task *obj, u8 prio, const u8 *tag)
{
    task_insert(obj, prio, tag);
    obj->vtable = gLogosDrawTaskClass;
    return obj;
}

/* Serial interrupt: sends that this console has nothing to say. */
void sio_irq_send_idle(void)
{
    REG_SIOMLT_SEND = SIO_IDLE;
}

/* Turns the serial interrupt off, and clears it where it is pending. */
void sio_stop(void)
{
    REG_IME = 0;
    REG_IE &= ~IRQ_SERIAL;
    REG_IF = REG_IF | IRQ_SERIAL;
    REG_IME = 1;
    REG_IME = 0;
    REG_SIOCNT = SIO_MULTI_MODE | SIO_115200_BPS;
    REG_IME = 1;
}

/* Starts a link of several consoles, over which others can load Mario Bros. or join it. */
void sio_start_multi(void)
{
    set_irq_callback(IRQ_SLOT_SERIAL, sio_irq_send_idle);
    REG_IME = 0;
    REG_RCNT = 0;
    REG_SIOCNT = SIO_MULTI_MODE;
    REG_SIOCNT = REG_SIOCNT | SIO_IRQ_ENABLE | SIO_115200_BPS;
    REG_SIOMLT_SEND = SIO_IDLE;
    REG_IME = 1;
    REG_IME = 0;
    REG_IE |= IRQ_SERIAL;
    REG_IF = REG_IF | IRQ_SERIAL;
    REG_IME = 1;
}

/* Saves the record that Mario Bros. left in gResetInfo if it is a new one; then both go back to the default.
 * Returns 1 when there was nothing to save, else the result of saving. */
u32 save_mario_bros_record(void)
{
    struct ScoreRecord *record;
    struct ScoreRecord *fresh;
    u32 score;
    u8 phase;
    u32 changed;
    u8 result;

    record = save_record_get();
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
        result = save_record_write(record, 0);
        if (result == 0)
        {
            fresh = save_record_get();
            fresh->score = DEFAULT_RECORD_SCORE;
            fresh->phase = DEFAULT_RECORD_PHASE;
            gResetInfo.score = DEFAULT_RECORD_SCORE;
            gResetInfo.phase = fresh->phase;
        }
        return result;
    }
    return 1;
}
