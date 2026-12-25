/* Gear: putting it on, the lists of it, what its bonuses do, and how many points an item gives back. */

#include <string.h>

#include "global.h"
#include "menu/gear.h"
#include "struct/items.h"
#include "struct/party.h"
#include "system/party.h"

/* Puts a piece of gear on a bro and works out his stats. Returns false if he cannot wear it, or the other bro
 * wears the only one. With probeOnly set it only finds that out. */
bool gear_equip(u8 slotKind, u8 item, u8 member, u8 probeOnly)
{
    u8 *slots[3] = { &BRO(member).gear[WORN_PANTS], &BRO(member).gear[WORN_BADGE],
                     &BRO(member).gear[WORN_ACCESSORY] };
    u8 otherGear[3] = { BRO(member ^ 1).gear[WORN_PANTS], BRO(member ^ 1).gear[WORN_BADGE],
                        BRO(member ^ 1).gear[WORN_ACCESSORY] };
    u8 *owned[3] = { gParty->pantsCount, gParty->badgeCount, gParty->accessoryCount };
    u8 stats[2];
    u8 amounts[2];

    if (owned[slotKind][item] == 1 && otherGear[slotKind] == item)
        return false;
    if (slotKind == GEAR_PANTS && ((gPantsTable[item].wearers >> member) & 1) == 0)
        return false;

    if (probeOnly == 0)
    {
        *slots[slotKind] = item;

        if (slotKind != GEAR_ACCESSORIES)
        {
            party_update_stats(member);

            if (slotKind == GEAR_PANTS)
            {
                BRO(member).gearStat[WORN_PANTS_STAT] = stats[0] = gPantsTable[item].stat1;
                BRO(member).gearStat[WORN_PANTS_EFFECT] = stats[1] = gPantsTable[item].stat2;
                amounts[0] = gPantsTable[item].amount1;
                amounts[1] = gPantsTable[item].amount2;
            }
            else
            {
                BRO(member).gearStat[WORN_BADGE_STAT] = stats[0] = gBadgeTable[item].stat1;
                BRO(member).gearStat[WORN_BADGE_EFFECT] = stats[1] = gBadgeTable[item].stat2;
                amounts[0] = gBadgeTable[item].amount1;
                amounts[1] = gBadgeTable[item].amount2;
            }
        }
        else
        {
            BRO(member).stache = BRO(member).stacheBase;
            BRO(member).gearStat[WORN_ACCESSORY_EFFECT] = gAccessoryTable[item].stat;

            if (gAccessoryTable[item].stat == GEAR_EFFECT_DOUBLE_STACHE - 1)
            {
                BRO(member).stache = BRO(member).stacheBase * 2;
                if (BRO(member).stache >= STAT_MAX)
                    BRO(member).stache = STAT_MAX;
            }
        }
    }

    return true;
}

extern const u8 gGearListSizes[];

/* Lists the gear of one kind that the bros have, with skipWorn only what nobody wears. The rest of the list
 * is filled up with GEAR_NONE. Returns how many there are; out may be NULL. */
u8 gear_list_fill(u8 kind, u8 *out, u8 skipWorn)
{
    u8 count = 0;
    u8 marioGear[3] = { gParty->bros[PARTY_MARIO].gear[WORN_PANTS],
                        gParty->bros[PARTY_MARIO].gear[WORN_BADGE],
                        gParty->bros[PARTY_MARIO].gear[WORN_ACCESSORY] };
    u8 luigiGear[3] = { gParty->bros[PARTY_LUIGI].gear[WORN_PANTS],
                        gParty->bros[PARTY_LUIGI].gear[WORN_BADGE],
                        gParty->bros[PARTY_LUIGI].gear[WORN_ACCESSORY] };
    u8 *itemLists[3] = { gParty->pantsOrder, gParty->badgeOrder, gParty->accessoryOrder };
    u8 *itemState[3] = { gParty->pantsCount, gParty->badgeCount, gParty->accessoryCount };
    u8 entryCounts[3];
    u8 *end;
    s32 i;

    memcpy(entryCounts, gGearListSizes, sizeof entryCounts);
    end = out + entryCounts[kind];

    for (i = 0; i < entryCounts[kind]; i++)
    {
        if (itemLists[kind][i] == GEAR_NONE)
            continue;
        if (itemState[kind][itemLists[kind][i]] == 0 || itemState[kind][itemLists[kind][i]] == ITEM_NEVER_HAD)
            continue;

        if (skipWorn == 1)
        {
            if (itemLists[kind][i] == marioGear[kind])
            {
                if (itemLists[kind][i] == luigiGear[kind] && itemState[kind][marioGear[kind]] == 2)
                    continue;
                if (itemState[kind][marioGear[kind]] == 1)
                    continue;
            }

            if (itemLists[kind][i] == luigiGear[kind] && itemState[kind][luigiGear[kind]] == 1)
                continue;
        }

        count++;
        if (out != NULL)
            *out++ = itemLists[kind][i];
    }

    while (out < end)
        *out++ = GEAR_NONE;

    return count;
}

/* What the first bonus of the gear of a kind (enum GearList) that a bro wears does (GearRow.stat1), or
 * GEAR_STAT_NONE */
u8 gear_first_bonus_stat(u8 kind, u8 bro)
{
    u8 statKind;

    switch (kind)
    {
    case GEAR_PANTS:
        if (BRO(bro).gear[WORN_PANTS] == GEAR_NONE)
            statKind = GEAR_STAT_NONE;
        else
            statKind = gPantsTable[BRO(bro).gear[WORN_PANTS]].stat1;
        break;

    case GEAR_BADGES:
        if (BRO(bro).gear[WORN_BADGE] == GEAR_NONE)
            statKind = GEAR_STAT_NONE;
        else
            statKind = gBadgeTable[BRO(bro).gear[WORN_BADGE]].stat1;
        break;

    case GEAR_ACCESSORIES:
        statKind = GEAR_STAT_NONE;
        break;
    }

    return statKind;
}

/* The same for the second bonus; accessories have only this one. */
u8 gear_second_bonus_stat(u8 kind, u8 bro)
{
    u8 statKind;

    switch (kind)
    {
    case GEAR_PANTS:
        if (BRO(bro).gear[WORN_PANTS] == GEAR_NONE)
            statKind = GEAR_STAT_NONE;
        else
            statKind = gPantsTable[BRO(bro).gear[WORN_PANTS]].stat2;
        break;

    case GEAR_BADGES:
        if (BRO(bro).gear[WORN_BADGE] == GEAR_NONE)
            statKind = GEAR_STAT_NONE;
        else
            statKind = gBadgeTable[BRO(bro).gear[WORN_BADGE]].stat2;
        break;

    case GEAR_ACCESSORIES:
        if (BRO(bro).gear[WORN_ACCESSORY] == GEAR_NONE)
            statKind = GEAR_STAT_NONE;
        else
            statKind = gAccessoryTable[BRO(bro).gear[WORN_ACCESSORY]].stat;
        break;
    }

    return statKind;
}

/* HP or BP after an item that gives `amount` of them, or a share of the most (ITEM_AMOUNT_...) */
s32 points_restored(s32 points, s32 maxPoints, s32 amount)
{
    switch (amount)
    {
    case ITEM_AMOUNT_QUARTER:
        points = maxPoints >> 2;
        if (maxPoints & 3)
            points++;
        break;

    case ITEM_AMOUNT_HALF:
        points = maxPoints >> 1;
        if (maxPoints & 1)
            points++;
        break;

    case ITEM_AMOUNT_FULL:
        points = maxPoints;
        break;

    default:
        points += amount;
        if (maxPoints < points)
            points = maxPoints;
        break;
    }

    return points;
}
