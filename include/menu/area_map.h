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
class AreaMapScreen : public Task
{
public:
    s16 scrollX;
    s16 scrollY;
    u16 mapWidth; /* pixels */
    u16 mapHeight;

    u16 mapLayout; /* given to FieldMap() */
    u16 markerX;   /* on the map */
    u16 markerY;

    u16 room;                 /* looked up in gAreaMapTable */
    struct Sprite *arrows[4]; /* at the edges: up, right, down, left */
    struct Sprite *marker;
    struct AreaMapSpriteTask *spriteTask;
    struct FieldMap *map;
    struct PaletteFader *fader; /* fades the screen in and out */

    AreaMapScreen(u8 prio, const char *tag, u16 room);
    ~AreaMapScreen();
    virtual void run();
    void place_sprites();
    void clamp_scroll();
};

/* Draws the sprites of the area map */
class AreaMapSpriteTask : public Task
{
public:
    AreaMapSpriteTask(u8 prio, const char *tag);
    ~AreaMapSpriteTask();
    virtual void run();
};

#endif /* GUARD_MENU_AREA_MAP_H */
