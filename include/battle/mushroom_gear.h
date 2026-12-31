#ifndef GUARD_BATTLE_MUSHROOM_GEAR_H
#define GUARD_BATTLE_MUSHROOM_GEAR_H

#include "struct/actor_part.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/party.h"

/* GEAR_EFFECT_MUSHROOM_LUCK: raises the stache of a hero by 0.2, 0.2, 0.3 and 0.4 for each of the four kinds
 * of Mushrooms carried, at most 999. */
inline void hero_add_mushroom_luck(struct ActorPart *hero)
{
    if (hero != NULL && hero->gearEffect[WORN_PANTS] == GEAR_EFFECT_MUSHROOM_LUCK)
    {
        s32 sum =
            (gParty->items[ITEM_MUSHROOM] != ITEM_NEVER_HAD ? gParty->items[ITEM_MUSHROOM] * 0x33 : 0) +
            (gParty->items[ITEM_SUPER_MUSHROOM] != ITEM_NEVER_HAD ? gParty->items[ITEM_SUPER_MUSHROOM] * 0x33
                                                                  : 0) +
            (gParty->items[ITEM_ULTRA_MUSHROOM] != ITEM_NEVER_HAD ? gParty->items[ITEM_ULTRA_MUSHROOM] * 0x4C
                                                                  : 0);

        hero->stache =
            gParty->bros[~hero->id].stache + (sum + (gParty->items[ITEM_MAX_MUSHROOM] != ITEM_NEVER_HAD
                                                         ? gParty->items[ITEM_MAX_MUSHROOM] * 0x66
                                                         : 0)) /
                                                 256;
        if (hero->stache > STAT_MAX)
            hero->stache = STAT_MAX;
    }
}

#endif /* GUARD_BATTLE_MUSHROOM_GEAR_H */
