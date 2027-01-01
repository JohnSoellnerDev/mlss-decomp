/* The objects drawn over the map without a place on it, and an object that wanders about. */

#include "global.h"
#include "field/enemies/enemy_base.h"
#include "field/obj.h"
#include "field/overlay_obj.h"
#include "math/mt19937.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sprite.h"

/* Constructor of an object that a script places on the screen instead of the map. */
OverlayObj::OverlayObj(u32 def, u32 index) : FieldObj(def, index)
{
    solidToBros = 0;
    stoppedByBros = 0;
    touchable = 0;
    stoppedByObjs = 0;
    solidToObjs = 0;
    stoppedByTiles = 0;

    autoPriority = 0;
    followsFloor = 0;
    shadowKind = SHADOW_NONE;
    activeOffscreen = 1;
    interacts = 0;
    depthLayer = 0;
}

/* The methods of FieldObj that do nothing here. The three functions between them are in no virtual table and
 * nothing calls them: perhaps they were to replace methods of FieldObj too, which do not have their form. */
void OverlayObj::store_previous() {}

void nop_method_5(void) {}

void OverlayObj::clear_contacts() {}

void nop_method_3(void) {}

u8 OverlayObj::stop_at_tiles() {}

void nop_method_1(void) {}

/* Creates the object's sprite in front of everything. */
void OverlayObj::create_sprite(const u16 *spriteIds, const u16 *animIds, PaletteFader *codes)
{
    FieldObj::create_sprite(spriteIds, animIds, codes);
    sprite->prio0 = sprite->prio1 = 0;
}

/* The object's position is one on the screen. */
void OverlayObj::place_sprite(s16 camX, s16 camY, FieldObj **entries)
{
    if (visible)
    {
        sprite->x = posX / ONE_PIXEL;
        sprite->y = posY / ONE_PIXEL;
        sprite->depth = depthLayer << 12;
    }
}
