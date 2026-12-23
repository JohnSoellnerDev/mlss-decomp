#ifndef GUARD_FIELD_BROS_BROS_BATTLE_START_H
#define GUARD_FIELD_BROS_BROS_BATTLE_START_H

#include "global.h"

struct FieldObj;
struct Room;

void room_start_battle_transition(struct Room *room, u32 unused, u32 toBattleArg);
void room_step_battle_transition(struct Room *room);
void bros_step_battle_start(struct Room *room);
void bro_step_battle_start(struct Room *room, struct FieldObj *bro);
void bros_step_joined_battle_start(struct Room *room);

/* What the tables of the growing (gRegrowSteps and the like) hold for every four frames */
#define REGROW_SIZE 0x7F /* index of the sprite and its height in the table of the sizes */
#define REGROW_LAST 0x80

void bro_step_regrow(struct Room *room, struct FieldObj *bro);
void bro_dig_out_for_battle(struct Room *room, struct FieldObj *bro);
void bro_regrow_for_battle(struct Room *room, struct FieldObj *bro);
void bro_break_barrel_for_battle(struct Room *room, struct FieldObj *bro);
void bros_break_barrel_for_battle(struct Room *room);
void bro_spit_out_for_battle(struct Room *room, struct FieldObj *bro);
void bro_drop_technique(struct Room *room, struct FieldObj *bro);

#endif /* GUARD_FIELD_BROS_BROS_BATTLE_START_H */
