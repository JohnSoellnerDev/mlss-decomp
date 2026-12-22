#ifndef GUARD_FIELD_OBJ_CHILD_FORWARD_H
#define GUARD_FIELD_OBJ_CHILD_FORWARD_H

#include "global.h"

struct FieldObj;
struct FieldObj;
struct FieldObj;
struct WaterShot;

/* The parts of the objects that differ from the base class: the shots of the bros, the bros, the enemies
 * and the bodies of the enemies. */

void shot_place_sprite(struct WaterShot *obj, s16 camX, s16 camY);
void shot_end(struct WaterShot *obj);
void shot_store_previous(struct WaterShot *obj);
struct WaterShot *shot_init(struct WaterShot *obj, u32 lo3);
s32 obj_link_on_floor(struct FieldObj *obj);
void bro_settle_on_floor(struct FieldObj *obj, struct FieldObj **entries, u32 a, u32 b);
u8 bro_stop_at_tiles(struct FieldObj *obj);
void bro_update_slowdown(struct FieldObj *obj);
void bro_restore_action_set(struct FieldObj *obj);
void bro_end_hammer(struct FieldObj *obj);
void bro_start_exhausted(struct FieldObj *obj);
void bro_set_table_sprite(struct FieldObj *obj, u8 table_id);
void bro_override_table_sprite(struct FieldObj *obj, u8 value);
void bro_step_motion(struct FieldObj *obj, struct FieldObj **entries);
struct FieldObj *enemy_init(struct FieldObj *obj, u32 defId, u32 childArg);
void enemy_start_toss(struct FieldObj *obj);
void enemy_step_toss(struct FieldObj *obj);
void enemy_start_defeat(struct FieldObj *obj);
void enemy_start_recovery(struct FieldObj *obj);
void enemy_end_blink(struct FieldObj *obj);
struct FieldObj *enemy_body_init(struct FieldObj *obj, u32 def, u32 index, u32 defIndex,
                                 struct FieldObj *linked);
void enemy_update_depth(struct FieldObj *obj, struct FieldObj **entries, u32 cellStep);
u32 enemy_stop_at_tiles(struct FieldObj *obj);
void enemy_resolve_contacts(struct FieldObj *obj, struct FieldObj **entries, s32 count, u32 flag);
void enemy_clear_contacts(struct FieldObj *obj);
struct OamNode *enemy_emit_shadow(struct FieldObj *obj, struct OamNode *oam, struct FieldObj **entries);
void enemy_step_blink(struct FieldObj *obj);
void enemy_update_priority(struct FieldObj *obj);
void enemy_place_sprite(struct FieldObj *obj, u32 camX, u32 camY, struct FieldObj **entries);
void enemy_show_sprite(struct FieldObj *obj);
void enemy_store_previous(struct FieldObj *obj);
void enemy_refresh_motion(struct FieldObj *obj, u32 force);
void enemy_save_sprite(struct FieldObj *obj);
void enemy_create_sprites(struct FieldObj *obj, const u16 *ids, const u16 *extras, void *table);
void enemy_revive(struct FieldObj *obj);
void enemy_destroy(struct FieldObj *obj, u32 flags);

#endif /* GUARD_FIELD_OBJ_CHILD_FORWARD_H */
