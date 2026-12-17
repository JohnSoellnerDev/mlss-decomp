#include "global.h"
#include "struct/status_scroll.h"
#include "structs.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/sprite_node.h"
#include "struct/part.h"
#include "struct/flags76_bits.h"
#include "struct/status_obj.h"
#include "actor/actor_motion.h"
#include "actor/part_flight.h"
#include "effect/particle_points.h"
#include "field/map_loader.h"
#include "gfx/sprite_objects.h"
#include "menu/menu_objects.h"
#include "menu/menu_screen.h"
#include "scene/scene_obj.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "system/agb_main.h"

struct StatusChild
{
    u8 filler0[0x18];
    const u8 *classData;
};

// The spawned child takes over two flag bits of its parent.
static inline void part_child_flags(struct Part *obj, struct Part *child)
{
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
}

extern const u8 gClassStatusChild[];
extern const u8 gClassStatusObj[];
extern struct StatusScroll *gUnk_03001008;




/* Destructor of the status screen task: clears its class, runs the pending callbacks, frees the
 * buffers and child objects it owns (the menu, map loader and child task when set), then removes
 * the task itself with taskKind. */
void destroy_status_obj(struct StatusObj *obj, u32 taskKind)
{
    obj->classData = gClassStatusObj;
    run_pending_obj_callbacks();
    heap_free_b(obj->driver);
    heap_free_b(obj->small);
    if (obj->gfx != 0)
    {
        heap_free_a(obj->gfx);
    }
    heap_free_b(gUnk_03001008);
    if (obj->menu != 0)
    {
        menu_obj_free(obj->menu, 3);
    }
    if (obj->map != 0)
    {
        destroy_map_obj_loader(obj->map, 3);
    }
    if (obj->ptr2C0 != 0)
    {
        task_remove(obj->ptr2C0, 3);
    }
    task_remove((struct ListNode *)obj, taskKind);
}

/* Inserts obj as a task in slot `slot`, sets its class to the status-child class (gClassStatusChild) and
 * returns it. */
struct StatusChild *init_status_child(struct StatusChild *obj, u8 slot, u8 *data)
{
    task_insert((struct ListNode *)obj, slot, data);
    obj->classData = gClassStatusChild;
    return obj;
}
