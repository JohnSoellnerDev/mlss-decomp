#ifndef GUARD_FIELD_OBJ_CHILD_FORWARD_H
#define GUARD_FIELD_OBJ_CHILD_FORWARD_H

#include "global.h"

struct FieldObj;
struct FieldObj;
struct FieldObj;
struct WaterShot;

/* The parts of the objects that differ from the base class: the shots of the bros, the bros, the enemies
 * and the bodies of the enemies. */

void shot_place_sprite(struct WaterShot *shot, s16 camX, s16 camY);
void shot_end(struct WaterShot *shot);
void shot_store_previous(struct WaterShot *shot);
struct WaterShot *shot_init(struct WaterShot *shot, u32 slot);
s32 obj_link_on_floor(struct FieldObj *obj);
void bro_settle_on_floor(struct FieldObj *bro, struct FieldObj **entries, u32 cellStep, u32 force);
u8 bro_stop_at_tiles(struct FieldObj *bro);
void bro_update_slowdown(struct FieldObj *bro);
void bro_restore_action_set(struct FieldObj *bro);
void bro_end_hammer(struct FieldObj *bro);
void bro_start_exhausted(struct FieldObj *bro);
void bro_set_table_sprite(struct FieldObj *bro, u8 tableIndex);
void bro_override_table_sprite(struct FieldObj *bro, u8 tableIndex);
void bro_step_motion(struct FieldObj *bro, struct FieldObj **entries);
struct FieldObj *enemy_init(struct FieldObj *enemy, u32 defId, u32 index);
void enemy_start_toss(struct FieldObj *enemy);
void enemy_step_toss(struct FieldObj *enemy);
void enemy_start_defeat(struct FieldObj *enemy);
void enemy_start_recovery(struct FieldObj *enemy);
void enemy_end_blink(struct FieldObj *enemy);
struct FieldObj *enemy_body_init(struct FieldObj *body, u32 def, u32 index, u32 bodyDefArg,
                                 struct FieldObj *enemy);
void enemy_update_depth(struct FieldObj *enemy, struct FieldObj **entries, u32 cellStepArg);
u32 enemy_stop_at_tiles(struct FieldObj *enemy);
void enemy_resolve_contacts(struct FieldObj *enemy, struct FieldObj **entries, s32 count, u32 buriedArg);
void enemy_clear_contacts(struct FieldObj *enemy);
struct OamNode *enemy_emit_shadow(struct FieldObj *enemy, struct OamNode *oam, struct FieldObj **entries);
void enemy_step_blink(struct FieldObj *enemy);
void enemy_update_priority(struct FieldObj *enemy);
void enemy_place_sprite(struct FieldObj *enemy, u32 camX, u32 camY, struct FieldObj **entries);
void enemy_show_sprite(struct FieldObj *enemy);
void enemy_store_previous(struct FieldObj *enemy);
void enemy_refresh_motion(struct FieldObj *enemy, u32 force);
void enemy_save_sprite(struct FieldObj *enemy);
void enemy_create_sprites(struct FieldObj *enemy, const u16 *ids, const u16 *extras, void *table);
void enemy_revive(struct FieldObj *enemy);
void enemy_destroy(struct FieldObj *enemy, u32 flags);

#endif /* GUARD_FIELD_OBJ_CHILD_FORWARD_H */
