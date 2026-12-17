#include "global.h"
#include "effect/particle_points.h"
#include "effect/point_model_bounce_turn.h"
#include "effect/point_model_shrink_oam.h"
#include "effect/point_model_zoom_accel.h"
#include "effect/point_model_zoom_grow_spin.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"


extern const u8 gStartObjZoomGrow23678[];
extern const u8 gStartObjZoomGrow23494[];
extern const u8 gStartSpriteListDrawCopy[];
extern const u8 gStartSpriteListDraw[];

#include "point1_obj.h"
#include "ram_routines.h"

// Spawns the zoom-grow effect obj_zoom_grow2_3678 (2 points, start data gStartObjZoomGrow23678) at x, y, z.
// flag goes to both of fx_obj_spawn's flag arguments.
void spawn_obj_zoom_grow2_3678(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_grow2_3678, 0x2080, 3, 0, 2, flag, flag,
                 (u32 *)gStartObjZoomGrow23678, 2);
}

/* Spawns the zoom-grow effect (obj_zoom_grow2_3494) at x, y, z, with flag set on both of its flag bits. */
void spawn_obj_zoom_grow2_3494(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_grow2_3494, 0x2080, 2, 0, 2, flag, flag,
                 (u32 *)gStartObjZoomGrow23494, 2);
}

/* Spawns the copy of sprite_list_draw (sprite_list_draw_copy, 2 points, start data gStartSpriteListDrawCopy)
 * at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_sprite_list_draw_copy(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, sprite_list_draw_copy, 0x2080, 1, 0, 2, flag, flag,
                 (u32 *)gStartSpriteListDrawCopy, 2);
}

/* Spawns the sprite-list draw effect at the given position. */
void spawn_sprite_list_draw(u32 posX, u32 posY, u32 posZ, u32 flag)
{
    fx_obj_spawn(posX, posY, posZ, 0, sprite_list_draw, 0x2080, 0, 0, 2, flag, flag,
                 (u32 *)gStartSpriteListDraw, 2);
}

// One-point effect that grows: draws its sprite at the model's one point (8.8 fixed point
// offset from the object, mirrored when it faces left), and every frame the scale kept in
// obj->data grows by 0x40 (1/4) and becomes the sprite's X and Y scale.
void obj_point_grow_814c(struct Point1Obj *obj)
{
    struct Point1Local pt;
    u32 *words;
    struct PartObj *rec;
    u32 oamFlags;
    u32 modelSaved;
    s32 i;
    s32 *pY;
    s32 *pZ;
    u32 *pModel;
    s32 px;
    s32 pos;
    s32 t;
    u32 size;

    // State: the size word in obj->data, followed by the point.
    words = obj->data;
    size = *words++;
    rec = obj->rec;
    pt.model = rec->model;
    oamFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, oamFlags);
    pY = &pt.y;
    pZ = &pt.z;
    pModel = &pt.model;
    for (i = 0; i < 1; i++) {
        // The point's offset from the object.
        px = *words++;
        pt.x = px;
        pt.y = *words++;
        pt.z = *words++;
        if (obj->flags & POINT1_OBJ_MIRRORED) {
            pos = obj->posX;
            t = px;
            if (t < 0) {
                t += 0xFF;
            }
            t >>= 8;
            pt.x = pos - t;
        } else {
            pos = obj->posX;
            t = px;
            if (t < 0) {
                t += 0xFF;
            }
            t >>= 8;
            pt.x = pos + t;
        }
        pos = obj->posY;
        t = pt.y;
        if (t < 0) {
            t += 0xFF;
        }
        t >>= 8;
        pt.y = pos + t;
        pos = obj->posZ;
        t = pt.z;
        if (t < 0) {
            t += 0xFF;
        }
        t >>= 8;
        pt.z = pos + t;
        offset_words_camera(&pt.x, pY, pZ, 0);
        oam_place_points(pModel, oamFlags, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    size += 0x40;
    rec->unk4 = size;
    rec->unk6 = size;
    words = obj->data;
    *words = size;
}
