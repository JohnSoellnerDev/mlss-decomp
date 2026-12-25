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
#include "menu/menu_sprites.h"
#include "minigame/tile_ring.h"
#include "struct/bro_sprite.h"
#include "struct/bro_voice.h"
#include "struct/game_over.h"
#include "struct/game_vars.h"
#include "struct/io_shadow.h"
#include "struct/lang_text.h"
#include "struct/menu_sound.h"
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
#include "system/unpack.h"
#include "text/text_printer.h"

/* One choice of a Game Over screen (gGameOverChoices[style]). */
struct GameOverChoice
{
    struct RoomExit exit; /* where it goes on */
    u8 **text;            /* one per language */
};

extern const u8 gGameOverClass[];
extern const u8 gGameOverDrawTaskClass[];
extern struct GameOverChoice *gGameOverChoices[];
extern const u8 gHeapTagGameOverDrawTask[];
extern const u8 gHeapTagGameOverUnpack[];
extern const u8 gGameOverTextEnEs[];
extern const s16 gGameOverSignPositions[][2]; /* x and y of GameOver.signs */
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

#define TEXT_LAST_SAVE 0x110DE4 /* "Continue from last saved area" */

/* The two rows of the map in which the name of the chosen place is shown */
#define PLACE_NAME_MAP (BG_MAP(24) + BG_MAP_SIZE / 2)

/* Starts the Game Over screen over a room; style selects where one can go on (gGameOverChoices). */
struct GameOver *game_over_init(struct GameOver *screen, u8 prio, const u8 *tag, u8 style)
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

    task_insert(&screen->task, prio, tag);
    screen->task.vtable = gGameOverClass;
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
    REG_BUF_BLDY = FADE_FRAMES;
    REG_BUF_DISPCNT = 0;
    frame_update();

    choice = gGameOverChoices[style];
    gSys.tickOn = 0;
    screen->flags.hasSave = save_slot_in_use();
    screen->save = screen->flags.hasSave ? &gSaveFile->slots[gSaveSlotCtl.bits.slot].data : NULL;
    screen->style = style;
    screen->firstChoice = !screen->flags.hasSave;

    screen->lastChoice = 1;
    while (!choice[screen->lastChoice - 1].exit.last)
        screen->lastChoice++;

    screen->cursor = screen->firstChoice;
    screen->timer = FADE_FRAMES;
    screen->flags.showsParty = screen->flags.hasSave ^ 1;

    drawTask = heap_new(sizeof(struct Task), 0, gHeapTagGameOverDrawTask, 0);
    task_insert(drawTask, 8, gHeapTagGameOverDrawTask);
    drawTask->vtable = gGameOverDrawTaskClass;
    screen->drawTask = drawTask;
    drawTask->parent = &screen->task;

    unpacked = heap_new_array(2 * BG_CHAR_SIZE, 1, gHeapTagGameOverUnpack, 0);
    slots = 0;
    src = menu_gfx_get(MENU_GFX_SAVE_BG, NULL);
    gRamDecompressRoutine(src, unpacked);
    CpuFastCopy(unpacked, BG_TILES(1, 0), read_packed_length(src));
    src = menu_gfx_get(MENU_GFX_GAME_OVER_MAP, NULL);
    gRamDecompressRoutine(src, unpacked);
    CpuFastCopy(unpacked, BG_MAP(25), read_packed_length(src));

    src = menu_gfx_get(gSys.gbPlayer == 0 ? MENU_GFX_SAVE_PALETTES : MENU_GFX_SAVE_PALETTES_GBPLAYER, &size);
    CpuFastCopy(src, BG_PALETTE(0), size);
    gSys.bgPalDirty = ALL_PALETTES;
    gRamDecompressRoutine(gGameOverTextEnEs, unpacked);
    CpuFastCopy(unpacked, OBJ_TILES(0), read_packed_length(gGameOverTextEnEs));

    src = menu_gfx_get(MENU_GFX_SAVE_SPRITES, NULL);
    gRamDecompressRoutine(src, unpacked);
    label_tiles_unpack(unpacked);
    CpuFastCopy(unpacked, OBJ_TILES(32), read_packed_length(src));
    gUnpackTask = NULL;

    if (unpacked != NULL)
        heap_delete_array(unpacked);

    sprites_init(512 * TILE_SIZE_4BPP, 0, 0, 0);
    obj_palettes_load(5, PALETTES_SAVE_MENU, 0, 0, 0, &slots, -1);
    obj_palettes_load(5, PALETTES_MENU_BROS, 0, 0, 0, &slots, -1);
    screen->cursorSprite = sprite_new(5, SPRITE_SAVE_MENU, 1, -1, -1, -1, -1);
    sprite_set_anim(screen->cursorSprite, 0, -1, NULL, 0);
    sprite_turn_on(screen->cursorSprite);
    screen->cursorSprite->x = 32;
    screen->cursorSprite->y = screen->cursor * 28 + 49;

    for (i = screen->flags.hasSave ? 0 : 2; i < 4; i++)
    {
        party = i < 2 ? &screen->save->party : gParty;
        hide = 0;

        if (i < 2)
        {
            if (!screen->save->room.together && !screen->save->room.switching &&
                screen->save->room.leader != i)
            {
                hide = 1;
            }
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
        {
            id = SPRITE_MISSING_BRO;
        }

        screen->broSprites[i] = sprite_new(0, id, 1, -1, -1, -1, -1);
        sprite_set_anim(screen->broSprites[i], !hide ? party->sprites[i & 1].anim : (i & 1), -1, NULL, 0);
        sprite_set_anim(screen->broSprites[i], screen->broSprites[i]->anim,
                        !hide ? party->sprites[i & 1].frame : 0, NULL, 0);
        screen->broSprites[i]->oam.flipX = party->sprites[i & 1].flipped;
        screen->broSprites[i]->oam.flipY = party->sprites[i & 1].upsideDown;
        SPRITE_SET_POS(screen->broSprites[i], (i & 1) ? 148 : 188, 104);
        screen->broSprites[i]->flags.hold = 1;

        {
            struct Sprite *s = screen->broSprites[i];

            s->priority.prio3 = 3;
            s->priority.prio2 = 3;
            s->priority.prio1 = 3;
            s->priority.prio0 = 3;
        }

        screen->otherFaces[i] = party->sprites[i & 1].otherFace;
    }

    sprite_turn_on(screen->broSprites[screen->flags.showsParty * 2]);
    sprite_turn_on(screen->broSprites[screen->flags.showsParty * 2 + 1]);

    for (j = 0; j < 4; j++)
    {
        screen->signs[j] = sprite_new(5, SPRITE_SAVE_MENU, 1, -1, -1, -1, -1);
        sprite_set_anim(screen->signs[j], j + 3, -1, NULL, 0);
        sprite_turn_on(screen->signs[j]);
        screen->signs[j]->x = gGameOverSignPositions[j][0];
        screen->signs[j]->y = gGameOverSignPositions[j][1];
        screen->signs[j]->flags.hold = 1;
    }

    screen->textDriver = NEW(heap_new_array(GLYPH_ROUTINES_SIZE, 0, gHeapTagGameOverTextDriver, 1));
    text_printer_init(screen->textDriver, gFonts);
    screen->printer = NEW(heap_new(sizeof(struct TextPrinter), 0, gHeapTagGameOverPrinter, 1));
    screen->canvasBuf = NEW(heap_new_array(256 * TILE_SIZE_4BPP + 31, 1, gHeapTagGameOverCanvas, 1));
    screen->canvas = (void *)ALIGN_UP(screen->canvasBuf, 32);

    text_printer_setup(screen->printer, screen->canvas, 16, 32, 0, 0, 1, 2, 5, 0);
    if (screen->flags.hasSave)
    {
        text_set_string(screen->printer, 0, 43, LANG_TEXT(TEXT_LAST_SAVE) + 2);
        TEXT_PRINT_ALL(screen->printer);
    }

    textId = 69;
    choice = gGameOverChoices[style];
    lang = &gSysLang;
    while (1)
    {
        text_set_string(screen->printer, 0, textId, choice->text[*lang] + 2);
        TEXT_PRINT_ALL(screen->printer);
        if (choice->exit.last)
            break;

        choice++;
        textId += 26;
    }

    CpuFastCopy(screen->canvas, BG_TILES(0, 0), 256 * TILE_SIZE_4BPP);
    MEM_FILL(0, screen->canvas, 192 * TILE_SIZE_4BPP);
    text_printer_setup(screen->printer, screen->canvas, 32, 32, 0, 0, 1, 2, 11, 3);
    if (screen->flags.hasSave)
    {
        struct SaveRoom *room = &screen->save->room;

        text = room_area_name(room->bros[room->leader].room);
        text_set_string(screen->printer, 0, 0, text);
        TEXT_PRINT_IN_LINE(screen->printer);
    }

    for (k = 0; k < screen->lastChoice; k++)
    {
        text = room_area_name(gGameOverChoices[screen->style][k].exit.room);
        text_set_string(screen->printer, 0, (k + 1) * 16, text);
        TEXT_PRINT_IN_LINE(screen->printer);
    }

    CpuFastCopy(screen->canvas, BG_TILES(0, 256), 192 * TILE_SIZE_4BPP);
    map = screen->canvasBuf;
    tile = TILEMAP_PALETTE(14);
    MEM_FILL(0, map, BG_MAP_SIZE / 2);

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

    CpuFastCopy(screen->canvasBuf, BG_MAP(24), BG_MAP_SIZE / 2);
    map = screen->canvasBuf;
    tile = TILEMAP_PALETTE(14) | 256;
    MEM_FILL(0, map, 6 * 32 * 2);

    for (row = 0; row < 6; row++)
    {
        for (x = 0; x < 32; x++)
            *map++ = tile++;
    }

    CpuFastCopy(screen->canvasBuf + screen->cursor * 128, PLACE_NAME_MAP, 2 * 32 * 2);

    gUnpackTask = unpack_queue_run;
    CpuFastCopy(gSys.gbPlayer == 0 ? gGameOverObjPalette : gGameOverObjPaletteGbPlayer, OBJ_PALETTE(12),
                PALETTE_SIZE);
    gSys.objPalDirty = ALL_PALETTES;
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
            music_set_volume(1, 0, 32);
            play_sound(SE_MARIO_CONFIRMS, -1);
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
                play_sound(SE_MENU_MOVE, -1);
            }
            else if (gSys.keys[0].fired & DPAD_DOWN)
            {
                if (++screen->cursor > screen->lastChoice)
                    screen->cursor = screen->firstChoice;
                play_sound(SE_MENU_MOVE, -1);
            }

            old = screen->flags.showsParty != 0;
            screen->flags.showsParty = screen->cursor != 0;
            if (screen->flags.showsParty != old)
            {
                sprite_turn_on(screen->broSprites[screen->flags.showsParty * 2]);
                sprite_turn_on(screen->broSprites[screen->flags.showsParty * 2 + 1]);
                sprite_turn_off(screen->broSprites[old * 2]);
                sprite_turn_off(screen->broSprites[old * 2 + 1]);
            }

            if (prev != screen->cursor)
            {
                dma_copy_or_queue(screen->canvasBuf + (screen->cursor * 128), PLACE_NAME_MAP, 2 * 32 * 2, 32,
                                  DMA_NEXT_VBLANK);
            }

            screen->cursorSprite->y = (screen->cursor * 26) + 49;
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
            gParty->bros[PARTY_MARIO].hp = gParty->bros[PARTY_MARIO].maxHp;
            gParty->bros[PARTY_MARIO].bp = gParty->bros[PARTY_MARIO].maxBp;
            gParty->bros[PARTY_LUIGI].hp = gParty->bros[PARTY_LUIGI].maxHp;
            gParty->bros[PARTY_LUIGI].bp = gParty->bros[PARTY_LUIGI].maxBp;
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
    u8 *otherFaces;
    u32 playTime;
    struct Party *party;
    u32 seconds;

    oam[0] = OAM_WIDE;
    oam[1] = 128 | OAM_SIZE(2);

    if (gSys.lang == LANG_SPANISH)
        oam[2] = OAM_PALETTE(12) | 0x10;
    else
        oam[2] = OAM_PALETTE(12);

    oam += 4;
    oam[0] = OAM_WIDE;
    oam[1] = 160 | OAM_SIZE(2);

    if (gSys.lang == LANG_SPANISH)
        oam[2] = OAM_PALETTE(12) | 0x18;
    else
        oam[2] = OAM_PALETTE(12) | 8;

    oam += 4;

    if (!screen->flags.showsParty)
        party = &screen->save->party;
    else
        party = gParty;

    if (!screen->flags.showsParty)
        playTime = screen->save->playTime;
    else
        playTime = gSys.playTime;

    otherFaces = screen->otherFaces;
    if (screen->flags.showsParty)
        otherFaces = &screen->otherFaces[2];

    oam = draw_file_levels(oam, party->bros[PARTY_MARIO].level, party->bros[PARTY_LUIGI].level, 0);
    seconds = UDIV(playTime, 60 * 60);
    oam = draw_coins_and_time(oam, UDIV(seconds, 60), UMOD(seconds, 60), party->coins);
    sprites_draw();
    WRITE_OAM_NODES(oam);
    oam = draw_file_portraits(oam, otherFaces[0], otherFaces[1]);
    gSys.oamCur = oam;
}

/* Destructor of the Game Over screen (flags & 1: frees it too) */
void game_over_destroy(struct GameOver *screen, u32 flags)
{
    game_over_tear_down(screen, flags);
}

/* Makes obj the task that draws the Game Over screen. */
struct Task *game_over_draw_task_init(struct Task *obj, u8 prio, const u8 *tag)
{
    task_insert(obj, prio, tag);
    obj->vtable = gGameOverDrawTaskClass;
    return obj;
}
