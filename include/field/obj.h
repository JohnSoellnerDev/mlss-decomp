#ifndef GUARD_FIELD_OBJ_H
#define GUARD_FIELD_OBJ_H

#include "global.h"
#include "struct/field_obj_class.h"
#include "struct/map_units.h"

struct FieldObj;
struct PaletteFader;
struct OamNode;

/* The sizes of a sprite in pixels, SIZE_ROW_LENGTH bytes of packed fields: 5 bits for a width (half of it,
 * less one), 6 for a height or depth (less one). The box is the one for other objects, the tile box the one
 * for the map. */
#define SIZE_ROW_LENGTH     7
#define FRAME_ANIM(attr)    ((attr) & 0x7F)
#define FRAME_FLIPPED(attr) ((attr) >> 7)

#define ROW_BOX_WIDTH(row)       ((((row[0] >> 3) << 1) & 0x3F) + 2)
#define ROW_BOX_HEIGHT(row)      ((((row[0] << 3) | (row[1] >> 5)) & 0x3F) + 1)
#define ROW_BOX_DEPTH(row)       ((((row[1] << 1) | (row[2] >> 7)) & 0x3F) + 1)
#define ROW_TILE_BOX_WIDTH(row)  ((((row[2] >> 2) << 1) & 0x3F) + 2)
#define ROW_TILE_BOX_HEIGHT(row) ((((row[2] << 4) | (row[3] >> 4)) & 0x3F) + 1)
#define ROW_TILE_BOX_DEPTH(row)  ((((row[3] << 2) | (row[4] >> 6)) & 0x3F) + 1)
#define ROW_BOX_OFS_Y(row)       (row[4] & 0x3F)
#define ROW_SPRITE_WIDTH(row)    ((((row[5] >> 3) << 1) & 0x3F) + 2)
#define ROW_SPRITE_HEIGHT(row)   ((((row[5] << 3) | (row[6] >> 5)) & 0x3F) + 1)

/* A jump 30 pixels high, as the bros do it */
#define DEFAULT_GRAVITY    FIXED(0.46)
#define DEFAULT_JUMP_SPEED 0x52C

enum ObjBox /* for obj_set_box_size */
{
    BOX_FOR_OBJS,
    BOX_FOR_TILES,
};

struct FieldObj *obj_init(struct FieldObj *obj, s32 def, u32 index);
void obj_store_previous(struct FieldObj *obj);

/* Starts a jump: the launch speed that reaches `height` pixels under `gravity` (-1: the object's
 * defaults). */
void obj_jump_to_height(struct FieldObj *obj, s32 height, s32 gravity, s32 airSpeed);
void obj_jump_at_speed(struct FieldObj *obj, u32 velocity, u32 gravity, s32 airSpeed);
void obj_step_jump(struct FieldObj *obj);

void obj_update_action(struct FieldObj *obj);
void obj_build_sprite(struct FieldObj *obj, const u16 *kinds, const u16 *extras, struct PaletteFader *fader);
void obj_load_sprite(struct FieldObj *obj);
void obj_restart_anim(struct FieldObj *obj, u8 mode, s32 anim, s32 flip);
void obj_save_sprite(struct FieldObj *obj);

void obj_refresh_motion(struct FieldObj *obj, u32 force);
void obj_sync_facing(struct FieldObj *obj, u8 force);
void obj_place_sprite(struct FieldObj *obj, s16 camX, s16 camY, struct FieldObj **objs);
void obj_update_priority(struct FieldObj *obj);
struct OamNode *obj_emit_shadow(struct FieldObj *obj, struct OamNode *node, struct FieldObj **list);
void obj_load_boxes(struct FieldObj *obj);
void obj_set_box_size(struct FieldObj *obj, u32 box, u8 width, u8 depth, u8 height);

void obj_ride_platform(struct FieldObj *obj, struct FieldObj **list);
void obj_resolve_contacts(struct FieldObj *obj, struct FieldObj **list, u32 count, u8 buried);
u32 obj_stop_at_tiles(struct FieldObj *obj);

#endif /* GUARD_FIELD_OBJ_H */
