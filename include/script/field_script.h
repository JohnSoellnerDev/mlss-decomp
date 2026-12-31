#ifndef GUARD_SCRIPT_FIELD_SCRIPT_H
#define GUARD_SCRIPT_FIELD_SCRIPT_H

#include "global.h"
#include "struct/room.h"
#include "struct/script.h"

/* Tests one kind of condition for a watch */
typedef u8 (*ScriptCondition)(struct Room *room, struct ScriptWatch *watch);

extern const ScriptCondition gScriptConditions[];

#endif /* GUARD_SCRIPT_FIELD_SCRIPT_H */
