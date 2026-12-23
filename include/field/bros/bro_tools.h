#ifndef GUARD_FIELD_BROS_BRO_TOOLS_H
#define GUARD_FIELD_BROS_BRO_TOOLS_H

#include "global.h"

struct FieldObj;

bool bro_tool_hits_obj(struct FieldObj *bro, u32 tool, struct FieldObj **list, u32 count);
bool bro_tool_hits_tile(struct FieldObj *bro, u32 tool);
void bro_scan_objs_above(struct FieldObj *bro, struct FieldObj **list, s32 count);

#endif /* GUARD_FIELD_BROS_BRO_TOOLS_H */
