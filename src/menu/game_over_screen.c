/* The Game Over screen: the picture, trying the battle again, and back to the title. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/bros/bros_update.h"
#include "field/bros/bros_walk.h"
#include "field/room.h"
#include "field/room_change.h"
#include "field/room_update.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "menu/file_select.h"
#include "menu/game_over_screen.h"
#include "menu/logos.h"
#include "menu/menu_draw.h"
#include "minigame/tile_ring.h"
#include "struct/bro_sprite.h"
#include "struct/game_vars.h"
#include "struct/io_shadow.h"
#include "struct/lang_text.h"
#include "struct/party.h"
#include "struct/room.h"
#include "struct/save_file.h"
#include "struct/songs.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/text_printer.h"
#include "struct/unpack_job.h"
#include "system/dma_queue.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/save.h"
#include "system/save_slots.h"
#include "system/session.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/umull_high.h"
#include "system/unpack.h"
#include "text/text_printer.h"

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
