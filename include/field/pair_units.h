#ifndef GUARD_FIELD_PAIR_UNITS_H
#define GUARD_FIELD_PAIR_UNITS_H

#include "global.h"

struct FieldObj;
struct Room;

/* What the tables of the growing (gRegrowSteps and the like) hold for every four frames */
#define REGROW_SIZE 0x7F /* index of the sprite and its height in the table of the sizes */
#define REGROW_LAST 0x80

/* How each technique is broken off when a battle begins. */

void bro_step_regrow(struct Room *room, struct FieldObj *bro);
void bro_dig_out_for_battle(struct Room *room, struct FieldObj *bro);
void bro_regrow_for_battle(struct Room *room, struct FieldObj *bro);
void bro_break_barrel_for_battle(struct Room *room, struct FieldObj *bro);
void bros_break_barrel_for_battle(struct Room *room);
void bro_spit_out_for_battle(struct Room *room, struct FieldObj *bro);
void bro_drop_technique(struct Room *room, struct FieldObj *bro);

#endif /* GUARD_FIELD_PAIR_UNITS_H */
