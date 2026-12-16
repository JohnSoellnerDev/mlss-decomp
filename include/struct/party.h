#ifndef GUARD_STRUCT_PARTY_H
#define GUARD_STRUCT_PARTY_H

#include "global.h"
#include "struct/bro_stats.h"

/* gParty: the two bros' records first. */
struct Party
{
    struct BroStats bros[2];
};

#endif // GUARD_STRUCT_PARTY_H
