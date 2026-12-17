#include "global.h"
#include "structs.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/map_obj.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/map_obj_orbit.h"
#include "effect/particle_points.h"
#include "field/map_loader.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"


extern const u8 gMapObjLoaderClass[];

/* Loads the map's layer data and tiles, draws its metatiles, then DMAs the background map to VRAM 0x06000000. */
void load_map_view(struct MapObj *obj)
{
    load_layer_columns((u8 *)obj);
    load_layer12_tiles(obj, 0);
    draw_layer_metatiles((u8 *)obj);
    dma_copy_or_queue(obj->bgMap, (void *)0x06000000, 0x3000, 0x20, 0);
}

/* Starts loading map area sel: the load phase is set to -5 (0xFFFB), then the area's map state is loaded. */
void begin_map_load(struct MapObj *obj, u16 sel)
{
    obj->loadPhase = 0xFFFB;
    obj->loadSel = sel;
    map_view_load_map_state(obj, obj->loadSel);
}

/* Tears down a map object loader: marks its class in the H slot, cancels its pending DMA to VRAM 0x06000000,
 * frees the wait, angle, bgMap and unk98 buffers that are set, and removes the object from its task list. */
void destroy_map_obj_loader(struct MapObj *obj, u32 arg)
{
    /* the loader keeps its class pointer in the H slot */
    obj->posH = (s32)gMapObjLoaderClass;
    dma_cancel_request(0x06000000);
    if (obj->wait != 0)
    {
        heap_free_a((void *)obj->wait);
    }
    if (obj->angle != 0)
    {
        heap_free_a((void *)obj->angle);
    }
    if (obj->unk98 != 0)
    {
        heap_free_a(obj->unk98);
    }
    if (obj->bgMap != 0)
    {
        heap_free_a(obj->bgMap);
    }
    task_remove((struct ListNode *)obj, arg);
}

static inline void inherit_flags_77(struct MapObj *parent, struct MapObj *child)
{
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)parent)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)parent)->bit5;
}
