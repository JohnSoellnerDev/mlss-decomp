#ifndef GUARD_STRUCT_CT_LINK_H
#define GUARD_STRUCT_CT_LINK_H

#include "global.h"

// CtObj.link: which of the room's entities the object touches (obj_push_out records it).
struct CtLink
{
    s8 idx : 7; /* the entity's index in CtPair.entries, CT_NO_CONTACT for none */
    u8 contact : 1; /* 1: it is that entity's partner that is touched */
};

#endif // GUARD_STRUCT_CT_LINK_H
