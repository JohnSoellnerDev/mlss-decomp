/* The map of the area: its picture, the bros on it and how it scrolls. */

#include "global.h"
#include "field/field_map.h"
#include "field/field_map_load.h"
#include "gfx/palette_fader.h"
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
    u16 x;
    u16 y;
};

/* The area map */
extern struct Pos16 gAreaMapArrowPos[];
extern s8 gAreaMapScrollSteps[];
extern u8 gAreaMapClass[];
extern u8 gAreaMapSpriteTaskClass[];
extern u8 gHeapTagAreaMapSprites[];
extern u8 gHeapTagAreaMapFader[];
extern u8 gHeapTagAreaMapMap[];
extern const struct AreaMapEntry gAreaMapTable[];

/* Opens the map of the area a room belongs to. */
struct AreaMapScreen *area_map_create(struct AreaMapScreen *window, u8 prio, const u8 *tag, u16 room)
{
    const struct AreaMapEntry *entry;
    struct Task *block;
    struct PaletteFader *fader;
    struct FieldMap *map;

    task_insert(&window->task, prio, tag);
    window->task.vtable = gAreaMapClass;

    REG_BUF_DISPCNT = 0;
    gSys.palMask = 0;
    window->room = room;
    window->mapLayout = MAP_OF_THE_WORLD;
    window->scrollX = 0;
    window->scrollY = 0;
    window->mapWidth = 0;
    window->mapHeight = 0;

    window->markerX = SCREEN_WIDTH / 2;
    window->markerY = SCREEN_HEIGHT / 2;

    for (entry = gAreaMapTable; entry->room != AREA_MAPS_END; entry++)
    {
        if (entry->room == room)
        {
            window->mapLayout = entry->layout;
            window->markerX = entry->markerX;
            window->markerY = entry->markerY;
            break;
        }
    }

    block = heap_new(sizeof(struct Task), 0, gHeapTagAreaMapSprites, 1);
    task_insert(block, 8, gHeapTagAreaMapSprites);
    block->vtable = gAreaMapSpriteTaskClass;
    window->spriteTask = block;
    block->parent = &window->task;
    task_pause(block);

    fader = palette_fader_init(heap_new(sizeof(struct PaletteFader), 0, gHeapTagAreaMapFader, 0), 8,
                               gHeapTagAreaMapFader, 8);
    window->fader = fader;
    fader->task.parent = &window->task;
    task_pause(&fader->task);

    map = field_map_init(heap_new(sizeof(struct FieldMap), 0, gHeapTagAreaMapMap, 0), 8, gHeapTagAreaMapMap,
                         window->mapLayout, window->scrollX, window->scrollY, window->fader);
    window->map = map;
    map->task.parent = &window->task;
    sprites_init(174 * TILE_SIZE_4BPP, 0, 1, 128);

    return window;
}

static inline void area_map_sprite_task_free(struct Task *task, u32 flags)
{
    task->vtable = gAreaMapSpriteTaskClass;
    task_remove(task, flags);
}

static inline void area_map_free(struct AreaMapScreen *map, u32 flags)
{
    map->task.vtable = gAreaMapClass;
    sprites_free();
    if (map->map != NULL)
        field_map_destroy(map->map, 3);
    if (map->spriteTask != NULL)
        area_map_sprite_task_free(map->spriteTask, 3);
    if (map->fader != NULL)
        palette_fader_destroy(map->fader, 3);
    task_remove(&map->task, flags);
}

/* Runs the map: once it is loaded, puts the marker in the middle, fades in and scrolls with the d-pad until B
 * is pressed. */
void area_map_update(struct AreaMapScreen *window)
{
    s32 i;
    u32 dir;
    struct Pos16 *points;

    switch (window->task.state)
    {
    case AREA_MAP_LOAD:
        if (window->map->phase != 0)
            break;

        i = 0;
        points = gAreaMapArrowPos;
        for (; i < 4; i++)
        {
            window->arrows[i] = sprite_new(0, SPRITE_AREA_MAP_ARROW, 1, -1, -1, -1, -1);
            sprite_set_anim(window->arrows[i], i, -1, NULL, 0);
            window->arrows[i]->x = points[i].x;
            window->arrows[i]->y = points[i].y;
        }

        window->marker = sprite_new(0, SPRITE_AREA_MAP_MARKER, 1, -1, -1, -1, -1);
        sprite_set_anim(window->marker, 0, -1, NULL, 0);
        window->marker->priority.prio0 = 2;
        task_resume(window->spriteTask);
        field_map_get_layer_size(window->map, 2, &window->mapWidth, &window->mapHeight);

        window->task.state = AREA_MAP_PLACE;
        break;

    case AREA_MAP_PLACE:
        if (gUnpackQueueCount != 0)
            break;

        task_resume(&window->fader->task);
        sprite_turn_on(window->marker);
        window->scrollX = window->markerX - SCREEN_WIDTH / 2;
        window->scrollY = window->markerY - SCREEN_HEIGHT / 2 - 8;
        area_map_clamp_scroll(window);
        area_map_place_sprites(window);

        window->task.state = AREA_MAP_PALETTES;
        break;

    case AREA_MAP_PALETTES:
        if (window->marker->loadFlags.palReady)
            break;

        gSys.palMask = -1;
        palette_fade_start(window->fader, PALETTE_FADE_IN, RGB_BLACK, 16, ALL_PALETTES, ALL_PALETTES, NULL,
                           NULL);
        REG_BUF_DISPCNT =
            DISPCNT_OBJ_ON | DISPCNT_BG3_ON | DISPCNT_BG2_ON | DISPCNT_BG1_ON | DISPCNT_OBJ_1D_MAP;
        window->task.state = AREA_MAP_FADE_IN;
        break;

    case AREA_MAP_FADE_IN:
        if (palette_fade_state(window->fader) == PALETTE_FADE_NONE)
            window->task.state = AREA_MAP_SCROLL;
        break;

    case AREA_MAP_SCROLL:
        if (gSys.keys[0].pressed & B_BUTTON)
        {
            palette_fade_start(window->fader, PALETTE_FADE_OUT, RGB_BLACK, 16, ALL_PALETTES, ALL_PALETTES,
                               NULL, NULL);
            play_sound(SE_MENU_BACK, -1);
            window->task.state = AREA_MAP_FADE_OUT;
        }
        else
        {
            dir = (gSys.keys[0].held & (DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN)) >> 4;
            window->scrollX += gAreaMapScrollSteps[dir * 2];
            window->scrollY += gAreaMapScrollSteps[dir * 2 + 1];
        }

        area_map_clamp_scroll(window);
        area_map_place_sprites(window);
        break;

    case AREA_MAP_FADE_OUT:
        if (palette_fade_state(window->fader) != PALETTE_FADE_NONE)
            break;

        task_resume(window->task.parent);
        if (window != NULL)
            area_map_free(window, 3);
        break;
    }

    if (window->task.state >= AREA_MAP_FADE_IN && window->task.state <= AREA_MAP_FADE_OUT)
        sprites_step_anims();
}

/* Places the marker and shows the arrows at the edges with more map beyond. */
void area_map_place_sprites(struct AreaMapScreen *window)
{
    window->marker->x = window->markerX - window->scrollX;
    window->marker->y = window->markerY - window->scrollY;

    if (window->scrollY == 0)
        sprite_turn_off(window->arrows[0]);
    else
        sprite_turn_on(window->arrows[0]);

    if (window->scrollX == window->mapWidth - SCREEN_WIDTH)
        sprite_turn_off(window->arrows[1]);
    else
        sprite_turn_on(window->arrows[1]);

    if (window->scrollY == window->mapHeight - SCREEN_HEIGHT)
        sprite_turn_off(window->arrows[2]);
    else
        sprite_turn_on(window->arrows[2]);

    if (window->scrollX == 0)
        sprite_turn_off(window->arrows[3]);
    else
        sprite_turn_on(window->arrows[3]);
}

/* The task that writes the sprites */
void area_map_draw_sprites(void)
{
    u16 *oam;

    oam = gSys.oamCur;
    sprites_draw();
    WRITE_OAM_NODES(oam);
    gSys.oamCur = oam;
}

void area_map_clamp_scroll(struct AreaMapScreen *window)
{
    if (window->scrollX < 0)
        window->scrollX = 0;
    else if (window->scrollX > window->mapWidth - SCREEN_WIDTH)
        window->scrollX = window->mapWidth - SCREEN_WIDTH;

    if (window->scrollY < 0)
        window->scrollY = 0;
    else if (window->scrollY > window->mapHeight - SCREEN_HEIGHT)
        window->scrollY = window->mapHeight - SCREEN_HEIGHT;

    field_map_aim_camera(window->map, window->scrollX, window->scrollY);
}

void area_map_destroy(struct AreaMapScreen *window, u32 flags)
{
    area_map_free(window, flags);
}

void area_map_sprite_task_destroy(struct Task *task, u32 flags)
{
    area_map_sprite_task_free(task, flags);
}

struct Task *area_map_sprite_task_create(struct Task *task, u8 prio, const u8 *tag)
{
    task_insert(task, prio, tag);
    task->vtable = gAreaMapSpriteTaskClass;
    return task;
}
