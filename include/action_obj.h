#ifndef ACTION_OBJ_H
#define ACTION_OBJ_H

#include "global.h"
#include "struct/action_flag_bits.h"
#include "struct/action_record.h"
#include "struct/half_bit0.h"
#include "struct/half_bit4.h"
#include "struct/layout_node.h"
#include "struct/layout_offsets.h"
#include "struct/action_part.h"
#include "struct/action_obj.h"

struct SpriteTake
{
    u8 filler0[0x04];
    struct ActionRecord *record;
    struct LayoutNode *pos;
};

struct Bits78
{
    u8 lo5 : 5;
    u8 hi3 : 3;
};

#endif
