#ifndef GUARD_FIELD_ENEMIES_GUNNER_GUY_BOO_MAGIKOOPA_H
#define GUARD_FIELD_ENEMIES_GUNNER_GUY_BOO_MAGIKOOPA_H

#include "global.h"

struct EnemySteps;
struct FieldObj;
struct Room;

/* The Gunner Guy, a cannon that shoots to its side or towards the viewer. Its body is the shot, which has
 * steps of its own. The second half is in gunner_guy_boo_magikoopa.cpp. */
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

void gunner_guy_start(struct Room *room, struct Enemy *enemy);
bool gunner_guy_bro_ahead_unused(struct Room *room, struct FieldObj *enemy, struct FieldObj *bro);

void magikoopa_start(struct Room *room, struct Enemy *enemy);

void boo_start(struct Room *room, struct Enemy *enemy);

#endif /* GUARD_FIELD_ENEMIES_GUNNER_GUY_BOO_MAGIKOOPA_H */
