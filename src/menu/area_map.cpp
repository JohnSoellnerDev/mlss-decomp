/* The map of the area: its picture, the bros on it and how it scrolls. */

#include "global.h"
#include "field/field_map.h"
#include "field/field_map_load.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "menu/area_map.h"
#include "struct/area_entry.h"
#include "struct/field_map.h"
#include "struct/menu_sound.h"
#include "struct/palette_fader.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/unpack_job.h"
#include "system/heap.h"
#include "system/sound.h"
#include "system/task.h"

/* Ends gAreaMapTable */
#define AREA_MAPS_END 0xFFFF

#define SPRITE_AREA_MAP_MARKER 0x80FD
#define SPRITE_AREA_MAP_ARROW  0x80FE

struct Pos16
{
    u16 x, y;
};

AreaMapEntry gAreaMapTable[] = {
#include "data/menu/area_map/gAreaMapTable.inc"
};

/* The area map */
Pos16 gAreaMapArrowPos[] = {
#include "data/menu/area_map/gAreaMapArrowPos.inc"
};

s8 gAreaMapScrollSteps[] = {
#include "data/menu/area_map/gAreaMapScrollSteps.inc"
};

AreaMapSpriteTask::AreaMapSpriteTask(u8 prio, const char *tag) : Task(prio, tag) {}

AreaMapSpriteTask::~AreaMapSpriteTask() {}

/* Opens the map of the area a room belongs to. */
AreaMapScreen::AreaMapScreen(u8 prio, const char *tag, u16 room) : Task(prio, tag)
{
    REG_BUF_DISPCNT = 0;
    gSys.palMask = 0;
    this->room = room;

    mapLayout = MAP_OF_THE_WORLD;
    scrollX = 0;
    scrollY = 0;
    mapWidth = 0;
    mapHeight = 0;
    markerX = SCREEN_WIDTH / 2;
    markerY = SCREEN_HEIGHT / 2;

    for (const AreaMapEntry *entry = gAreaMapTable; entry->room != AREA_MAPS_END; entry++)
    {
        if (entry->room == room)
        {
            mapLayout = entry->layout;
            markerX = entry->markerX;
            markerY = entry->markerY;
            break;
        }
    }

    spriteTask = new (HEAP_IWRAM, "SBDR", true) AreaMapSpriteTask(8, "SBDR");
    spriteTask->parent = this;
    spriteTask->pause();

    fader = new (HEAP_IWRAM, "PANM", false) PaletteFader(8, "PANM", 8);
    fader->parent = this;
    fader->pause();

    map = new (HEAP_IWRAM, "S_MP", false) FieldMap(8, "S_MP", mapLayout, scrollX, scrollY, fader);
    map->parent = this;
    sprites_init(174 * TILE_SIZE_4BPP, 0, 1, 128);
}

AreaMapScreen::~AreaMapScreen()
{
    sprites_free();
    delete map;
    delete spriteTask;
    delete fader;
}

/* Runs the map: once it is loaded, puts the marker in the middle, fades in and scrolls with the d-pad until B
 * is pressed. */
void AreaMapScreen::run()
{
    s32 i;
    Pos16 *points;

    switch (state)
    {
    case AREA_MAP_LOAD:
        /* wait until the map is loaded */
        if (map->phase != 0)
            break;

        /* the four arrows, at the places of the table */
        i = 0;
        points = gAreaMapArrowPos;

        for (; i < 4; i++)
        {
            arrows[i] = sprite_new(0, SPRITE_AREA_MAP_ARROW, 1, -1, -1, -1, -1);
            sprite_set_anim(arrows[i], i, -1, NULL, 0);
            arrows[i]->x = points[i].x;
            arrows[i]->y = points[i].y;
        }

        /* the marker for the current place */
        marker = sprite_new(0, SPRITE_AREA_MAP_MARKER, 1, -1, -1, -1, -1);
        sprite_set_anim(marker, 0, -1, NULL, 0);
        marker->prio0 = 2;
        spriteTask->resume();

        /* the size of the map, for the scrolling limits */
        map->get_layer_size(2, &mapWidth, &mapHeight);
        state = AREA_MAP_PLACE;
        break;

    case AREA_MAP_PLACE:
        /* wait until the pictures are unpacked */
        if (gUnpackQueueCount != 0)
            break;

        fader->resume();
        sprite_turn_on(marker);

        /* the screen is centred on the marker */
        scrollX = markerX - SCREEN_WIDTH / 2;
        scrollY = markerY - SCREEN_HEIGHT / 2 - 8;
        clamp_scroll();
        place_sprites();

        state = AREA_MAP_PALETTES;
        break;

    case AREA_MAP_PALETTES:
        /* wait until the marker's palette is ready */
        if (marker->palReady)
            break;

        gSys.palMask = -1;

        /* fade in from black, then the map shows */
        fader->fade_start(PALETTE_FADE_IN, RGB_BLACK, 16, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
        REG_BUF_DISPCNT =
            DISPCNT_OBJ_ON | DISPCNT_BG3_ON | DISPCNT_BG2_ON | DISPCNT_BG1_ON | DISPCNT_OBJ_1D_MAP;
        state = AREA_MAP_FADE_IN;
        break;

    case AREA_MAP_FADE_IN:
        /* when the fade is done, the map can be scrolled */
        if (fader->fade_state() == PALETTE_FADE_NONE)
            state = AREA_MAP_SCROLL;

        break;

    case AREA_MAP_SCROLL:
        /* B: the map fades out, and a sound plays */
        if (gSys.keys[KEY_SLOT_PAD].pressed & B_BUTTON)
        {
            fader->fade_start(PALETTE_FADE_OUT, RGB_BLACK, 16, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
            play_sound(SE_MENU_BACK, -1);
            state = AREA_MAP_FADE_OUT;
        }
        else
        {
            /* the d-pad moves the map: the direction is read from the held keys */
            u32 dir = (gSys.keys[KEY_SLOT_PAD].held & (DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN)) >> 4;

            scrollX += gAreaMapScrollSteps[dir * 2];
            scrollY += gAreaMapScrollSteps[dir * 2 + 1];
        }

        /* the scroll stays within the map */
        clamp_scroll();
        place_sprites();
        break;

    case AREA_MAP_FADE_OUT:
        /* wait for the fade out */
        if (fader->fade_state() != PALETTE_FADE_NONE)
            break;

        /* the parent screen is back, and this screen is deleted */
        parent->resume();
        delete this;
        break;
    }

    /* the animations of the sprites go on while the map is shown */
    if (state >= AREA_MAP_FADE_IN && state <= AREA_MAP_FADE_OUT)
        sprites_step_anims();
}

/* Places the marker and shows the arrows at the edges with more map beyond. */
void AreaMapScreen::place_sprites()
{
    marker->x = markerX - scrollX;
    marker->y = markerY - scrollY;

    if (scrollY == 0)
        sprite_turn_off(arrows[0]);
    else
        sprite_turn_on(arrows[0]);

    if (scrollX == mapWidth - SCREEN_WIDTH)
        sprite_turn_off(arrows[1]);
    else
        sprite_turn_on(arrows[1]);

    if (scrollY == mapHeight - SCREEN_HEIGHT)
        sprite_turn_off(arrows[2]);
    else
        sprite_turn_on(arrows[2]);

    if (scrollX == 0)
        sprite_turn_off(arrows[3]);
    else
        sprite_turn_on(arrows[3]);
}

void AreaMapScreen::clamp_scroll()
{
    if (scrollX < 0)
        scrollX = 0;
    else if (scrollX > mapWidth - SCREEN_WIDTH)
        scrollX = mapWidth - SCREEN_WIDTH;

    if (scrollY < 0)
        scrollY = 0;
    else if (scrollY > mapHeight - SCREEN_HEIGHT)
        scrollY = mapHeight - SCREEN_HEIGHT;

    map->aim_camera(scrollX, scrollY);
}

/* The task that writes the sprites */
void AreaMapSpriteTask::run()
{
    u16 *oam = gSys.oamCur;

    sprites_draw();
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
    oam = gWriteOamNodes(gObjLists.oamNodes, oam);
    gSys.oamCur = oam;
}
