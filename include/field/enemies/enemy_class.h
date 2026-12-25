#ifndef GUARD_FIELD_ENEMIES_ENEMY_CLASS_H
#define GUARD_FIELD_ENEMIES_ENEMY_CLASS_H

#include "global.h"
#include "struct/field_obj_class.h"

struct FieldObj;
struct OamNode;

struct FieldObj *enemy_init(struct FieldObj *enemy, u32 defId, u32 index);
void enemy_start_toss(struct FieldObj *enemy);
void enemy_step_toss(struct FieldObj *enemy);
void enemy_start_defeat(struct FieldObj *enemy);
void enemy_start_recovery(struct FieldObj *enemy);
void enemy_end_blink(struct FieldObj *enemy);
struct FieldObj *enemy_body_init(struct FieldObj *body, u32 def, u32 index, u8 bodyDef,
                                 struct FieldObj *enemy);

void enemy_update_depth(struct FieldObj *enemy, struct FieldObj **entries, u8 cellStep);
ObjSides enemy_stop_at_tiles(struct FieldObj *enemy);
void enemy_resolve_contacts(struct FieldObj *enemy, struct FieldObj **entries, s32 count, u8 buried);
void enemy_clear_contacts(struct FieldObj *enemy);
struct OamNode *enemy_emit_shadow(struct FieldObj *enemy, struct OamNode *oam, struct FieldObj **entries);
void enemy_step_blink(struct FieldObj *enemy);
void enemy_update_priority(struct FieldObj *enemy);

void enemy_place_sprite(struct FieldObj *enemy, s16 camX, s16 camY, struct FieldObj **entries);
void enemy_show_sprite(struct FieldObj *enemy);
void enemy_store_previous(struct FieldObj *enemy);
void enemy_refresh_motion(struct FieldObj *enemy, u32 force);
void enemy_save_sprite(struct FieldObj *enemy);
void enemy_create_sprites(struct FieldObj *enemy, const u16 *ids, const u16 *extras, void *table);
void enemy_revive(struct FieldObj *enemy);
void enemy_destroy(struct FieldObj *enemy, u32 flags);

#endif /* GUARD_FIELD_ENEMIES_ENEMY_CLASS_H */
