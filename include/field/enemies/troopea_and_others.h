#ifndef GUARD_FIELD_ENEMIES_TROOPEA_AND_OTHERS_H
#define GUARD_FIELD_ENEMIES_TROOPEA_AND_OTHERS_H

#include "global.h"
#include "field/enemies/enemy_base.h"
#include "gfx/sprite.h"
#include "struct/field_obj.h"

struct Room;

void troopea_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void troopea_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void troopea_notice(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void troopea_ready_dash(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void troopea_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void paratroopea_start(struct Room *room, struct FieldObj *enemy);
void paratroopea_run(struct Room *room, struct FieldObj *enemy);
void paratroopea_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_start_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

bool enemy_bro_in_sight(struct Room *room, struct FieldObj *enemy);
bool paratroopea_can_land(struct Room *room, struct FieldObj *enemy, s32 floor, s32 underside, s32 top);
void paratroopea_take_off(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void sharpea_held_start(struct Room *room, struct FieldObj *enemy);
void sharpea_fly(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sharpea_rush(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void lakipea_start(struct Room *room, struct FieldObj *enemy);
void lakipea_run(struct Room *room, struct FieldObj *enemy);
void lakipea_wait_throw(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void lakipea_throw_sharpea(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void lakipea_move_thrown(struct Room *room, struct FieldObj *enemy);
void lakipea_follow_bro(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void paratroopea_start_strike(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_strike(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_start_fall(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_start_climb(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void sharpea_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sharpea_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sharpea_start_rush(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

/* Starts to wait `frames` frames (enemy_wait); then the step `then` follows. */
#define ENEMY_WAIT(ai, steps, frames, then) \
    {                                       \
        (ai)->waitTimer = (frames);         \
        (steps)->now = enemy_wait;          \
        (steps)->afterWait = (then);        \
    }

/* Shows an animation from the frame `frame` on (-1: from its first one). */
#define ENEMY_SHOW_ANIM(enemy, anim, frame)                         \
    {                                                               \
        sprite_set_anim((enemy)->sprite, (anim), (frame), NULL, 0); \
        sprite_step_anim((enemy)->sprite);                          \
    }

/* The box for the bros and the one for the map get the same size (24.8). */
#define SET_BODY_BOX(body, width, height, depth) \
    {                                            \
        (body)->tileBoxWidth = (width);          \
        (body)->boxWidth = (width);              \
        (body)->tileBoxHeight = (height);        \
        (body)->boxHeight = (height);            \
        (body)->tileBoxDepth = (depth);          \
        (body)->boxDepth = (depth);              \
    }

/* Goes down by moveStepZ; the animation is held once it has run. */
#define ENEMY_SINK(enemy)                       \
    {                                           \
        if ((enemy)->sprite->flags.animDone)    \
            (enemy)->state = OBJ_STATE_STILL;   \
        (enemy)->zOffset -= (enemy)->moveStepZ; \
    }

/* The place the enemy returns to is where it is now. `ai` is its FieldObj.ai. */
#define ENEMY_SET_HOME(enemy, ai)             \
    {                                         \
        (ai)->homeX = (enemy)->posX;          \
        (ai)->homeY = (enemy)->posY;          \
        (ai)->homeZ = (enemy)->posZ;          \
        (ai)->homeZOffset = (enemy)->zOffset; \
    }

/* How far apart two places are along one axis */
static inline s32 axis_length(s32 delta)
{
    if (delta < 0)
        delta = -delta;
    return delta;
}

void parabeanie_run(struct Room *room, struct FieldObj *enemy);
void parabeanie_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void parabeanie_start_aim(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void parabeanie_dive(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void tanoomba_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void tanoomba_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void tanoomba_notice(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void tanoomba_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void tanoomba_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void tanoomba_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void bob_omb_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void bob_omb_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void bob_omb_notice(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void bob_omb_charge(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void bob_omb_lost_bro(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void bob_omb_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void bob_omb_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void bob_omb_start_swell(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void bob_omb_start(struct Room *room, struct FieldObj *enemy);

bool tanoomba_sees_bro(struct Room *room, struct FieldObj *enemy, struct FieldObj **out);
void tanoomba_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void tanoomba_notice_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void tanoomba_start(struct Room *room, struct FieldObj *enemy);

void parabeanie_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void parabeanie_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void parabeanie_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void parabeanie_start(struct Room *room, struct FieldObj *enemy);

void lakipea_pick_mood(struct FieldObj *enemy);
bool sharpea_behind_barrier(struct FieldObj *enemy, struct FieldObj *bro);
void sharpea_held(struct Room *room, struct FieldObj *enemy);
void sharpea_thrown_start(struct Room *room, struct FieldObj *enemy);
void sharpea_start(struct Room *room, struct FieldObj *enemy);

void paratroopea_take_off_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_sit(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_climb(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_fall(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

bool troopea_sees_bro(struct Room *room, struct FieldObj *enemy, struct FieldObj **out);
void troopea_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void troopea_start_dash(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void troopea_notice_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void troopea_start(struct Room *room, struct FieldObj *enemy);

void enemy_mode_none(struct Room *room, struct FieldObj *enemy);
void enemy_mode_wander_rush(struct Room *room, struct FieldObj *enemy);
void bob_omb_swell(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_sit_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void troopea_dash(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void troopea_leave_shell(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void troopea_leave_shell_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

#endif /* GUARD_FIELD_ENEMIES_TROOPEA_AND_OTHERS_H */
