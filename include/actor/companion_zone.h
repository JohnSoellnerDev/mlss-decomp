#ifndef GUARD_ACTOR_COMPANION_ZONE_H
#define GUARD_ACTOR_COMPANION_ZONE_H

#include "global.h"
#include "struct/vtable.h"

struct FieldObj;
struct EnemySteps;
struct Room;

/* The Boo and the Magikoopa on the map (gEntityModeDataTable 44 and 45) and the second half of the Gunner Guy,
 * which begins in companion_ai.c. */

void boo_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void boo_lurk(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void boo_appear(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void boo_vanish(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void boo_load_params(struct FieldObj *enemy);
u32 boo_is_seen(struct FieldObj *boo, struct FieldObj *bro);
void magikoopa_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void magikoopa_wave_wand(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void magikoopa_run_spell(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void magikoopa_spell_init(struct FieldObj *spell);
void magikoopa_play_cast(struct Room *room, struct FieldObj *enemy, u16 phase, u8 turns);
void magikoopa_place_spell(struct FieldObj *enemy, u8 flies);
u32 spell_box_depth(s16 scale);
u32 spell_box_height(s16 scale);
u32 spell_box_width(s16 scale);
s16 spell_scale(s8 kind);
u32 magikoopa_sees(struct FieldObj *enemy, struct FieldObj *bro);
void magikoopa_start(struct Room *room, struct FieldObj *enemy);
void boo_change_visibility(struct FieldObj *enemy, u8 vanishes);
u32 boo_bro_faces_quadrant(struct FieldObj *bro, s32 pastFirst, s32 beforeLast, u8 ahead, u8 first, u8 last);
void boo_play_pose(struct FieldObj *enemy, u8 pose);
void boo_hide_face(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void boo_start(struct Room *room, struct FieldObj *enemy);
void gunner_shot_hide(struct FieldObj *shot);
void gunner_guy_start_follow(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void gunner_guy_shoot(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void boo_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void boo_hide_face_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void gunner_shot_start_drop(struct Room *room, struct FieldObj *shot, struct EnemySteps *steps);
void gunner_shot_start_straight(struct Room *room, struct FieldObj *shot, struct EnemySteps *steps);
void gunner_guy_after_shot(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void gunner_shot_drop(struct Room *room, struct FieldObj *shot, struct EnemySteps *steps);
void gunner_shot_fly(struct Room *room, struct FieldObj *shot, struct EnemySteps *steps);
void gunner_shot_roll(struct Room *room, struct FieldObj *shot, struct EnemySteps *steps);

#endif /* GUARD_ACTOR_COMPANION_ZONE_H */
