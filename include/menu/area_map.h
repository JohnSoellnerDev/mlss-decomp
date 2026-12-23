#ifndef GUARD_MENU_AREA_MAP_H
#define GUARD_MENU_AREA_MAP_H

#include "global.h"
#include "struct/field_map.h"
#include "struct/palette_fader.h"
#include "struct/sprite.h"
#include "struct/task.h"

/* An area with a map of its own, for each room (ended by 0xFFFF) */
struct AreaMapEntry
{
    u16 room;
    u16 layout;
    u16 markerX;
    u16 markerY;
};

/* Task.state of the area map */
enum AreaMapState
{
    AREA_MAP_LOAD,
    AREA_MAP_PLACE, /* puts the marker in the middle */
    AREA_MAP_PALETTES,
    AREA_MAP_FADE_IN,
    AREA_MAP_SCROLL,
    AREA_MAP_FADE_OUT
};

/* The map screen: a map larger than the screen, scrolled with the d-pad, with a marker
   on it and an arrow at each edge there is more map beyond. */
struct AreaMapScreen
{
    struct Task task;
    s16 scrollX;
    s16 scrollY;
    u16 mapWidth;       /* pixels */
    u16 mapHeight;
    u16 mapLayout;      /* given to field_map_init */
    u16 markerX;        /* on the map */
    u16 markerY;
    u16 room;             /* looked up in gAreaMapTable */
    struct Sprite *arrows[4]; /* at the edges: up, right, down, left */
    struct Sprite *marker;
    struct Task *spriteTask;
    struct FieldMap *map;
    struct PaletteFader *fader;          /* fades the screen in and out */
};

struct AreaMapScreen *area_map_create(struct AreaMapScreen *window, u8 prio, const u8 *tag, u16 room);
void area_map_update(struct AreaMapScreen *window);
void area_map_place_sprites(struct AreaMapScreen *window);
void area_map_draw_sprites(void);
void area_map_clamp_scroll(struct AreaMapScreen *window);
void area_map_destroy(struct AreaMapScreen *window, u32 flags);
void area_map_sprite_task_destroy(struct Task *task, u32 flags);
struct Task *area_map_sprite_task_create(struct Task *task, u8 prio, const u8 *tag);

#endif /* GUARD_MENU_AREA_MAP_H */
