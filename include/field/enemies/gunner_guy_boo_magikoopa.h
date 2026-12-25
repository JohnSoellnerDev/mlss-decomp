#ifndef GUARD_FIELD_ENEMIES_GUNNER_GUY_BOO_MAGIKOOPA_H
#define GUARD_FIELD_ENEMIES_GUNNER_GUY_BOO_MAGIKOOPA_H

#include "global.h"

struct EnemySteps;
struct FieldObj;
struct Room;

/* The Gunner Guy, a cannon that shoots to its side or towards the viewer. Its body is the shot, which has
 * steps of its own. The second half is in gunner_guy_boo_magikoopa.c. */
enum GunDirection
{
    GUN_SIDEWAYS,
    GUN_DOWN,
};

enum GunnerGuyAnim /* GUN_SIDEWAYS and GUN_DOWN: it waits */
{
    GUNNER_GUY_ANIM_SHOOT_SIDEWAYS = 4,
    GUNNER_GUY_ANIM_SHOOT_DOWN,
    GUNNER_GUY_ANIM_FOLLOW_SIDEWAYS,
    GUNNER_GUY_ANIM_FOLLOW_DOWN,
    GUNNER_GUY_ANIM_SHOT
};

/* Where the cannon points: the value has the place of the hop height, which it does not need. */
#define GUN_DIRECTION(ai) ((ai)->hopHeight)

void gunner_guy_start(struct Room *room, struct FieldObj *enemy);
void gunner_guy_run(struct Room *room, struct FieldObj *enemy);
void gunner_guy_watch(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void gunner_guy_start_shot(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void gunner_guy_follow_bro(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void gunner_guy_load_params(struct FieldObj *enemy);
void gunner_guy_rest(struct FieldObj *enemy, struct EnemySteps *steps);
void gunner_shot_init(struct FieldObj *shot);
void gunner_shot_launch(struct FieldObj *shot, u8 kind);
bool gunner_guy_bro_ahead_unused(struct Room *room, struct FieldObj *enemy, struct FieldObj *bro);
bool gunner_guy_bro_beside(struct FieldObj *enemy, struct FieldObj *bro);

void boo_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void boo_lurk(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void boo_appear(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void boo_vanish(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void boo_load_params(struct FieldObj *enemy);
bool boo_is_seen(struct FieldObj *boo, struct FieldObj *bro);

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
bool magikoopa_sees(struct FieldObj *enemy, struct FieldObj *bro);
void magikoopa_start(struct Room *room, struct FieldObj *enemy);

void boo_change_visibility(struct FieldObj *enemy, u8 vanishes);
bool boo_bro_faces_quadrant(struct FieldObj *bro, s32 pastFirst, s32 beforeLast, u8 ahead, u8 first, u8 last);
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

#endif /* GUARD_FIELD_ENEMIES_GUNNER_GUY_BOO_MAGIKOOPA_H */
