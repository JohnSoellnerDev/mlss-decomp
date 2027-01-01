/* Items and gear: what a block gives, the lists in the menus, which bro needs an item, what using it does,
 * putting gear on and its bonuses. */

#include "global.h"
#include "field/hit_block.h"
#include "field/room_build.h"
#include "math/mt19937.h"
#include "menu/gear.h"
#include "menu/items.h"
#include "struct/items.h"
#include "struct/party.h"
#include "system/interwork_glue.h"
#include "system/party.h"
#include "system/ram_routines.h"

/* What a hit block drops: one of two rewards, each a kind and an amount */
struct DropRoll
{
    u32 chance  : 2; /* of the first one, 0-3 */
    u32 item1   : 4;
    u32 amount1 : 7;
    u32 item2   : 4;
    u32 amount2 : 7;
};

extern const DropRoll gDropRollTable[];

#define ITEM_STAT_NONE 0xFF /* no stat was chosen */

/* Rolls which of its two drops a block gives, and gives it. Two kinds have one for Mario and one for Luigi,
 * the others choose by chance. Returns what comes out of the block: its kind (pants and key items look like
 * a Mushroom and Nuts, an item as ItemEntry.shopIcon says), DROP_GIVEN and the count. */
u16 drop_roll(u16 index, u8 blockKind, u8 bro)
{
    u8 drop;
    u8 amount;

    if (blockKind == BLOCK_HIDDEN || blockKind == BLOCK_PER_BRO)
    {
        if (bro == PARTY_MARIO)
        {
            drop = gDropRollTable[index].item1;
            amount = gDropRollTable[index].amount1;
        }
        else
        {
            drop = gDropRollTable[index].item2;
            amount = gDropRollTable[index].amount2;
        }
    }
    else
    {
        u8 roll = rand_below(4, mt19937_next());

        if (roll <= gDropRollTable[index].chance)
        {
            drop = gDropRollTable[index].item1;
            amount = gDropRollTable[index].amount1;
        }
        else
        {
            drop = gDropRollTable[index].item2;
            amount = gDropRollTable[index].amount2;
        }
    }

    u32 count = amount;
    if (drop >= GOODS_COINS)
        amount = 0;
    if (drop != 0)
        party_give(drop, amount, 1);

    /* from here on, drop is what the block shows */
    switch (drop)
    {
    case 0:
        drop = DROP_NOTHING;
        break;

    case GOODS_PANTS:
        drop = DROP_MUSHROOM;
        break;

    case GOODS_ITEM:
        drop = gItemTable[amount].shopIcon;
        break;

    case GOODS_KEY_ITEM:
        drop = DROP_NUTS;
        break;

    case GOODS_BEAN:
        drop = DROP_BEAN + amount;
        break;

    case GOODS_COINS:
        drop = DROP_COIN;
        break;

    case GOODS_5_COINS:
        drop = DROP_COINS;
        break;

    case GOODS_BADGE:
    case GOODS_10_COINS:
        drop = DROP_MANY_COINS;
        break;

    default:
        break;
    }

    u32 packed = (count << 5) | DROP_GIVEN;
    drop &= 0xF;
    return drop | packed;
}

/* ==========================================================================
 * Lists of items, and who needs HP or BP
 * ========================================================================== */

/* Lists what the bros have in a bag (enum Bag); an item also has to have one of the bits of mask in its
 * flags. The rest of the list is filled up with ITEM_NONE. Returns how many there are; out may be NULL. */
u8 item_list_fill(u8 *out, u8 mask, u8 bag)
{
    u8 count = 0;
    u16 counts[3] = { 25, 52, 4 };
    u8 *lists[3] = { gParty->items, gParty->keyItems, gParty->beans };
    u8 *end = out + counts[bag];

    for (s32 i = 0; i < counts[bag]; i++)
    {
        if ((bag == BAG_KEY_ITEMS ? (lists[bag][i >> 3] >> (i & 7)) & 1
                                  : (lists[bag][i] != 0 && lists[bag][i] != ITEM_NEVER_HAD)) &&
            (bag != BAG_ITEMS || (gItemTable[i].flags & mask)))
        {
            count++;
            if (out != NULL)
                *out++ = i;
        }
    }

    while (out < end)
        *out++ = ITEM_NONE;

    return count;
}

/* The bro who has lost the larger share of his HP, ITEM_TARGET_NONE if nobody needs any. A bro who is down
 * does not count. */
static u32 bro_needing_hp(void)
{
    if (gParty->bros[PARTY_MARIO].hp == 0 || gParty->bros[PARTY_MARIO].hp == gParty->bros[PARTY_MARIO].maxHp)
    {
        if (gParty->bros[PARTY_LUIGI].hp == 0 ||
            gParty->bros[PARTY_LUIGI].hp == gParty->bros[PARTY_LUIGI].maxHp)
            return ITEM_TARGET_NONE;

        return PARTY_LUIGI;
    }

    if (gParty->bros[PARTY_LUIGI].hp == 0 || gParty->bros[PARTY_LUIGI].hp == gParty->bros[PARTY_LUIGI].maxHp)
        return PARTY_MARIO;

    s32 marioPercent = gParty->bros[PARTY_MARIO].hp * 100;
    marioPercent = DIV(marioPercent, gParty->bros[PARTY_MARIO].maxHp);
    s32 luigiPercent = gParty->bros[PARTY_LUIGI].hp * 100;
    luigiPercent = DIV(luigiPercent, gParty->bros[PARTY_LUIGI].maxHp);
    return marioPercent > luigiPercent;
}

/* The same for BP */
static u32 bro_needing_bp(void)
{
    if ((gParty->bros[PARTY_MARIO].bp == gParty->bros[PARTY_MARIO].maxBp &&
         gParty->bros[PARTY_LUIGI].bp == gParty->bros[PARTY_LUIGI].maxBp) ||
        (gParty->bros[PARTY_MARIO].hp == 0 && gParty->bros[PARTY_LUIGI].hp == 0) ||
        (gParty->bros[PARTY_MARIO].hp == 0 &&
         gParty->bros[PARTY_LUIGI].bp == gParty->bros[PARTY_LUIGI].maxBp) ||
        (gParty->bros[PARTY_LUIGI].hp == 0 &&
         gParty->bros[PARTY_MARIO].bp == gParty->bros[PARTY_MARIO].maxBp))
        return ITEM_TARGET_NONE;

    if (gParty->bros[PARTY_LUIGI].hp == 0 || gParty->bros[PARTY_LUIGI].bp == gParty->bros[PARTY_LUIGI].maxBp)
        return PARTY_MARIO;
    if (gParty->bros[PARTY_MARIO].hp == 0 || gParty->bros[PARTY_MARIO].bp == gParty->bros[PARTY_MARIO].maxBp)
        return PARTY_LUIGI;

    s32 marioPercent = gParty->bros[PARTY_MARIO].bp * 100;
    marioPercent = DIV(marioPercent, gParty->bros[PARTY_MARIO].maxBp);
    s32 luigiPercent = gParty->bros[PARTY_LUIGI].bp * 100;
    luigiPercent = DIV(luigiPercent, gParty->bros[PARTY_LUIGI].maxBp);
    u32 result;

    if (marioPercent == 0 && luigiPercent == 0)
        result = gParty->bros[PARTY_MARIO].maxBp > gParty->bros[PARTY_LUIGI].maxBp;
    else
        result = marioPercent > luigiPercent;

    return result;
}

/* ==========================================================================
 * Whom an item can be used on
 * ========================================================================== */

/* Whom an item can be used on: a bro or an ITEM_TARGET_..., ITEM_TARGET_NONE also if the bros do not have
 * it. */
u32 item_find_target(u8 id)
{
    const ItemEntry *item = &gItemTable[id];
    u32 result = ITEM_TARGET_NONE;
    s32 i;
    u32 hp;
    u32 bp;

    /* the item is not in the bag: no target */
    if (gParty->items[id] == ITEM_NEVER_HAD || gParty->items[id] == 0)
        return ITEM_TARGET_NONE;

    /* the target depends on what the item does */
    switch (item->kind)
    {
    case ITEM_KIND_HEAL_HP:
        /* the nuts work on both bros, unless the living one is full or both are down */
        if (id >= ITEM_NUTS && id <= ITEM_MAX_NUTS)
        {
            if ((gParty->bros[PARTY_MARIO].hp == gParty->bros[PARTY_MARIO].maxHp &&
                 gParty->bros[PARTY_LUIGI].hp == gParty->bros[PARTY_LUIGI].maxHp) ||
                (gParty->bros[PARTY_MARIO].hp == 0 && gParty->bros[PARTY_LUIGI].hp == 0) ||
                (gParty->bros[PARTY_MARIO].hp == gParty->bros[PARTY_MARIO].maxHp &&
                 gParty->bros[PARTY_LUIGI].hp == 0) ||
                (gParty->bros[PARTY_MARIO].hp == 0 &&
                 gParty->bros[PARTY_LUIGI].hp == gParty->bros[PARTY_LUIGI].maxHp))
            {
                result = ITEM_TARGET_NONE;
            }
            else
            {
                result = ITEM_TARGET_BOTH;
            }
        }
        else
        {
            /* the other items go to the bro who needs HP most */
            result = bro_needing_hp();
        }

        break;

    case ITEM_KIND_HEAL_BP:
        result = bro_needing_bp();
        break;

    /* an item for HP and BP: HP first, then BP, else Mario */
    case ITEM_KIND_HEAL_HP_BP:
        hp = bro_needing_hp();
        bp = bro_needing_bp();
        if (hp == ITEM_TARGET_NONE && bp == ITEM_TARGET_NONE)
            result = ITEM_TARGET_NONE;
        else if (hp != ITEM_TARGET_NONE)
            result = hp;
        else if (bp != ITEM_TARGET_NONE)
            result = bp;
        else
            result = PARTY_MARIO;

        break;

    /* a cure goes to the bro who is still up; with both up, either one */
    case ITEM_KIND_CURE:
        if (gParty->bros[PARTY_MARIO].hp == 0)
        {
            if (gParty->bros[PARTY_LUIGI].hp == 0)
                return ITEM_TARGET_NONE;

            result = PARTY_LUIGI;
        }
        else if (gParty->bros[PARTY_LUIGI].hp == 0)
        {
            result = PARTY_MARIO;
        }
        else
        {
            result = ITEM_TARGET_EITHER;
        }

        break;

    /* revive: the first bro who is down */
    case ITEM_KIND_REVIVE:
        for (i = 0; i < 2; i++)
        {
            BroStats *bro = gParty->bros;

            bro += i;
            if (bro->hp == 0)
            {
                result = i;
                break;
            }
        }

        if (i == 2)
            result = ITEM_TARGET_NONE;

        break;

    /* a raise of the max HP goes to the bro with the lower maximum, if both can take it */
    case ITEM_KIND_RAISE_MAX_HP:
        if (gParty->bros[PARTY_MARIO].hp == 0 || gParty->bros[PARTY_MARIO].maxHpBase == STAT_MAX)
        {
            if (gParty->bros[PARTY_LUIGI].hp == 0 || gParty->bros[PARTY_LUIGI].maxHpBase == STAT_MAX)
                result = ITEM_TARGET_NONE;
            else
                result = PARTY_LUIGI;
        }
        else if (gParty->bros[PARTY_LUIGI].hp == 0 || gParty->bros[PARTY_LUIGI].maxHpBase == STAT_MAX)
        {
            result = PARTY_MARIO;
        }
        else
        {
            result = gParty->bros[PARTY_MARIO].maxHpBase > gParty->bros[PARTY_LUIGI].maxHpBase;
        }

        break;

    case ITEM_KIND_RAISE_SPEED:
        if (gParty->bros[PARTY_MARIO].hp == 0 || gParty->bros[PARTY_MARIO].speedBase == STAT_MAX)
        {
            if (gParty->bros[PARTY_LUIGI].hp == 0 || gParty->bros[PARTY_LUIGI].speedBase == STAT_MAX)
                result = ITEM_TARGET_NONE;
            else
                result = PARTY_LUIGI;
        }
        else if (gParty->bros[PARTY_LUIGI].hp == 0 || gParty->bros[PARTY_LUIGI].speedBase == STAT_MAX)
        {
            result = PARTY_MARIO;
        }
        else
        {
            result = gParty->bros[PARTY_MARIO].speedBase > gParty->bros[PARTY_LUIGI].speedBase;
        }

        break;

    case ITEM_KIND_RAISE_STACHE:
        if (gParty->bros[PARTY_MARIO].hp == 0 || gParty->bros[PARTY_MARIO].stacheBase == STAT_MAX)
        {
            if (gParty->bros[PARTY_LUIGI].hp == 0 || gParty->bros[PARTY_LUIGI].stacheBase == STAT_MAX)
                result = ITEM_TARGET_NONE;
            else
                result = PARTY_LUIGI;
        }
        else if (gParty->bros[PARTY_LUIGI].hp == 0 || gParty->bros[PARTY_LUIGI].stacheBase == STAT_MAX)
        {
            result = PARTY_MARIO;
        }
        else
        {
            result = gParty->bros[PARTY_MARIO].stacheBase > gParty->bros[PARTY_LUIGI].stacheBase;
        }

        break;

    case ITEM_KIND_RAISE_MAX_BP:
        if (gParty->bros[PARTY_MARIO].hp == 0 || gParty->bros[PARTY_MARIO].maxBpBase == STAT_MAX)
        {
            if (gParty->bros[PARTY_LUIGI].hp == 0 || gParty->bros[PARTY_LUIGI].maxBpBase == STAT_MAX)
                result = ITEM_TARGET_NONE;
            else
                result = PARTY_LUIGI;
        }
        else if (gParty->bros[PARTY_LUIGI].hp == 0 || gParty->bros[PARTY_LUIGI].maxBpBase == STAT_MAX)
        {
            result = PARTY_MARIO;
        }
        else
        {
            result = gParty->bros[PARTY_MARIO].maxBpBase > gParty->bros[PARTY_LUIGI].maxBpBase;
        }

        break;

    case ITEM_KIND_RAISE_POW:
        if (gParty->bros[PARTY_MARIO].hp == 0 || gParty->bros[PARTY_MARIO].powBase == STAT_MAX)
        {
            if (gParty->bros[PARTY_LUIGI].hp == 0 || gParty->bros[PARTY_LUIGI].powBase == STAT_MAX)
                result = ITEM_TARGET_NONE;
            else
                result = PARTY_LUIGI;
        }
        else if (gParty->bros[PARTY_LUIGI].hp == 0 || gParty->bros[PARTY_LUIGI].powBase == STAT_MAX)
        {
            result = PARTY_MARIO;
        }
        else
        {
            result = gParty->bros[PARTY_MARIO].powBase > gParty->bros[PARTY_LUIGI].powBase;
        }

        break;

    case ITEM_KIND_RAISE_DEF:
        if (gParty->bros[PARTY_MARIO].hp == 0 || gParty->bros[PARTY_MARIO].defBase == STAT_MAX)
        {
            if (gParty->bros[PARTY_LUIGI].hp == 0 || gParty->bros[PARTY_LUIGI].defBase == STAT_MAX)
                result = ITEM_TARGET_NONE;
            else
                result = PARTY_LUIGI;
        }
        else if (gParty->bros[PARTY_LUIGI].hp == 0 || gParty->bros[PARTY_LUIGI].defBase == STAT_MAX)
        {
            result = PARTY_MARIO;
        }
        else
        {
            result = gParty->bros[PARTY_MARIO].defBase > gParty->bros[PARTY_LUIGI].defBase;
        }

        break;

    /* a raise of a chosen stat: the first bro who has a stat below its max */
    case ITEM_KIND_RAISE_CHOSEN:
    {
        u32 which = 0;
        s32 stat = 0;

        for (which = 0; which <= 1; which++)
        {
            BroStats *bro = &gParty->bros[which];
            u16 stats[6] = { bro->maxHpBase, bro->speedBase, bro->stacheBase,
                             bro->maxBpBase, bro->powBase,   bro->defBase };

            for (stat = 0; stat <= 5; stat++)
            {
                if (stats[stat] != STAT_MAX)
                    break;
            }

            if (stat != 6)
                break;
        }

        result = which;

        /* both bros are at the max in every stat: nobody gets it */
        if (which == 2 && stat == 6)
            result = ITEM_TARGET_NONE;

        break;
    }
    }

    return result;
}

/* What the item raises the points to, which is at most their maximum. */
static s32 raise_points(u16 *points, s32 max, s32 amount)
{
    s32 value = *points;

    switch (amount)
    {
    case ITEM_AMOUNT_QUARTER:
        /* a quarter of the maximum, rounded up */
        value = max >> 2;
        if (max & 3)
            value++;

        break;

    case ITEM_AMOUNT_HALF:
        value = max >> 1;
        if (max & 1)
            value++;

        break;

    default:
        /* a fixed amount is added; if that is over the maximum, it is full */
        value += amount;
        if (max >= value)
            break;

    case ITEM_AMOUNT_FULL:
        value = max;
        break;
    }

    return value;
}

/* ==========================================================================
 * Using an item on a bro
 * ========================================================================== */

/* Uses an item on a bro or on both, and takes it away. stat is the stat that ITEM_KIND_RAISE_CHOSEN raises.
 * Returns 0 if it had no effect. Raising the BP limits maxBpBase twice and never maxBp, as in the original
 * game. */
bool item_apply(u8 id, u8 target, u8 stat)
{
    const ItemEntry *item = &gItemTable[id];
    u8 kind;

    /* no item in the bag: nothing happens */
    if (gParty->items[id] == ITEM_NEVER_HAD)
        return false;
    if (gParty->items[id] == 0)
        return false;

    /* a chosen raise becomes the raise of the stat the player picked */
    if (item->kind == ITEM_KIND_RAISE_CHOSEN)
    {
        if (stat != ITEM_STAT_NONE)
            kind = stat + ITEM_KIND_RAISE_MAX_HP;
        else
            return false;
    }
    else
    {
        kind = item->kind;
    }

    /* what the item does, by kind */
    switch (kind)
    {
    case ITEM_KIND_HEAL_HP:
        /* both bros: each one who is up gets the healing */
        if (target == ITEM_TARGET_BOTH)
        {
            if (gParty->bros[PARTY_MARIO].hp != 0 &&
                gParty->bros[PARTY_MARIO].maxHp > gParty->bros[PARTY_MARIO].hp)
            {
                gParty->bros[PARTY_MARIO].hp = raise_points(&gParty->bros[PARTY_MARIO].hp,
                                                            gParty->bros[PARTY_MARIO].maxHp, item->amount);
            }

            /* Luigi is down: no heal for him, and the nuts end */
            if (gParty->bros[PARTY_LUIGI].hp == 0)
                break;
            if (gParty->bros[PARTY_LUIGI].hp == 1)
                kind = 0;
            if (gParty->bros[PARTY_LUIGI].maxHp <= gParty->bros[PARTY_LUIGI].hp)
                break;

            gParty->bros[PARTY_LUIGI].hp =
                raise_points(&gParty->bros[PARTY_LUIGI].hp, gParty->bros[PARTY_LUIGI].maxHp, item->amount);
            break;
        }

        /* a single bro who is down cannot be healed by this */
        if (gParty->bros[target].hp == 0)
            return false;
        if (gParty->bros[target].maxHp <= gParty->bros[target].hp)
            return false;

        gParty->bros[target].hp =
            raise_points(&gParty->bros[target].hp, gParty->bros[target].maxHp, item->amount);
        break;

    case ITEM_KIND_HEAL_BP:
        /* full BP: the item has no effect */
        if (gParty->bros[target].maxBp <= gParty->bros[target].bp)
            return false;

        gParty->bros[target].bp =
            raise_points(&gParty->bros[target].bp, gParty->bros[target].maxBp, item->amount);
        break;

    case ITEM_KIND_HEAL_HP_BP:
        /* no effect if the bro is down, or both HP and BP are full */
        if (gParty->bros[target].hp == 0 || (gParty->bros[target].maxHp <= gParty->bros[target].hp &&
                                             gParty->bros[target].maxBp <= gParty->bros[target].bp))
        {
            return false;
        }

        /* HP and BP are each raised, if they are not full */
        if (gParty->bros[target].maxHp > gParty->bros[target].hp)
        {
            gParty->bros[target].hp =
                raise_points(&gParty->bros[target].hp, gParty->bros[target].maxHp, item->amount);
        }

        if (gParty->bros[target].maxBp > gParty->bros[target].bp)
        {
            gParty->bros[target].bp =
                raise_points(&gParty->bros[target].bp, gParty->bros[target].maxBp, item->amount);
        }

        break;

    case ITEM_KIND_REVIVE:
        /* only a bro who is down can be revived */
        if (gParty->bros[target].hp != 0)
            return false;

        gParty->bros[target].hp =
            raise_points(&gParty->bros[target].hp, gParty->bros[target].maxHp, item->amount);
        break;

    case ITEM_KIND_RAISE_MAX_HP:
        /* the base max HP goes up, and the real max with it, up to the limit */
        if (gParty->bros[target].maxHpBase >= STAT_MAX)
            return false;

        gParty->bros[target].maxHpBase += item->amount;
        if (gParty->bros[target].maxHpBase >= STAT_MAX)
            gParty->bros[target].maxHpBase = STAT_MAX;

        gParty->bros[target].maxHp += item->amount;
        if (gParty->bros[target].maxHp >= STAT_MAX)
            gParty->bros[target].maxHp = STAT_MAX;

        break;

    case ITEM_KIND_RAISE_SPEED:
        if (gParty->bros[target].speedBase >= STAT_MAX)
            return false;

        gParty->bros[target].speedBase += item->amount;
        if (gParty->bros[target].speedBase >= STAT_MAX)
            gParty->bros[target].speedBase = STAT_MAX;

        gParty->bros[target].speed += item->amount;
        if (gParty->bros[target].speed >= STAT_MAX)
            gParty->bros[target].speed = STAT_MAX;

        break;

    case ITEM_KIND_RAISE_STACHE:
        if (gParty->bros[target].stacheBase >= STAT_MAX)
            return false;

        gParty->bros[target].stacheBase += item->amount;
        if (gParty->bros[target].stacheBase >= STAT_MAX)
            gParty->bros[target].stacheBase = STAT_MAX;

        gParty->bros[target].stache += item->amount;
        if (gParty->bros[target].stache >= STAT_MAX)
            gParty->bros[target].stache = STAT_MAX;

        break;

    case ITEM_KIND_RAISE_MAX_BP:
        if (gParty->bros[target].maxBpBase >= STAT_MAX)
            return false;

        gParty->bros[target].maxBpBase += item->amount;
        if (gParty->bros[target].maxBpBase >= STAT_MAX)
            gParty->bros[target].maxBpBase = STAT_MAX;

        /* the real max BP goes up; the limit is checked on the base again, as in the original */
        gParty->bros[target].maxBp += item->amount;
        if (gParty->bros[target].maxBpBase >= STAT_MAX)
            gParty->bros[target].maxBpBase = STAT_MAX;

        break;

    case ITEM_KIND_RAISE_POW:
        if (gParty->bros[target].powBase >= STAT_MAX)
            return false;

        gParty->bros[target].powBase += item->amount;
        if (gParty->bros[target].powBase >= STAT_MAX)
            gParty->bros[target].powBase = STAT_MAX;

        gParty->bros[target].pow += item->amount;
        if (gParty->bros[target].pow >= STAT_MAX)
            gParty->bros[target].pow = STAT_MAX;

        break;

    case ITEM_KIND_RAISE_DEF:
        if (gParty->bros[target].defBase >= STAT_MAX)
            return false;

        gParty->bros[target].defBase += item->amount;
        if (gParty->bros[target].defBase >= STAT_MAX)
            gParty->bros[target].defBase = STAT_MAX;

        gParty->bros[target].def += item->amount;
        if (gParty->bros[target].def >= STAT_MAX)
            gParty->bros[target].def = STAT_MAX;

        break;
    }

    /* the item is used up */
    gParty->items[id]--;
    return true;
}

/* ==========================================================================
 * Gear: putting it on and listing it
 * ========================================================================== */

/* Puts a piece of gear on a bro and works out his stats. Returns false if he cannot wear it, or the other bro
 * wears the only one. With probeOnly set it only finds that out. */
bool gear_equip(u8 slotKind, u8 item, u8 member, u8 probeOnly)
{
    u8 *slots[3] = { &gParty->bros[member].gear[WORN_PANTS], &gParty->bros[member].gear[WORN_BADGE],
                     &gParty->bros[member].gear[WORN_ACCESSORY] };
    u8 otherGear[3] = { gParty->bros[member ^ 1].gear[WORN_PANTS], gParty->bros[member ^ 1].gear[WORN_BADGE],
                        gParty->bros[member ^ 1].gear[WORN_ACCESSORY] };
    u8 *owned[3] = { gParty->pantsCount, gParty->badgeCount, gParty->accessoryCount };
    u8 stats[2];
    u8 amounts[2];

    /* the only one of this gear is worn by the other bro: no */
    if (owned[slotKind][item] == 1 && otherGear[slotKind] == item)
        return false;

    /* pants: only for the bros who fit them */
    if (slotKind == GEAR_PANTS && ((gPantsTable[item].wearers >> member) & 1) == 0)
        return false;

    /* only a real equip changes anything; a probe just answers */
    if (probeOnly == 0)
    {
        *slots[slotKind] = item;

        /* pants and badges: the stats of the bro are worked out again */
        if (slotKind != GEAR_ACCESSORIES)
        {
            party_update_stats(member);

            if (slotKind == GEAR_PANTS)
            {
                gParty->bros[member].gearStat[WORN_PANTS_STAT] = stats[0] = gPantsTable[item].stat1;
                gParty->bros[member].gearStat[WORN_PANTS_EFFECT] = stats[1] = gPantsTable[item].stat2;
                amounts[0] = gPantsTable[item].amount1;
                amounts[1] = gPantsTable[item].amount2;
            }
            else
            {
                gParty->bros[member].gearStat[WORN_BADGE_STAT] = stats[0] = gBadgeTable[item].stat1;
                gParty->bros[member].gearStat[WORN_BADGE_EFFECT] = stats[1] = gBadgeTable[item].stat2;
                amounts[0] = gBadgeTable[item].amount1;
                amounts[1] = gBadgeTable[item].amount2;
            }
        }
        else
        {
            /* an accessory resets the stache to its base; a double-stache accessory doubles it */
            gParty->bros[member].stache = gParty->bros[member].stacheBase;
            gParty->bros[member].gearStat[WORN_ACCESSORY_EFFECT] = gAccessoryTable[item].stat;

            if (gAccessoryTable[item].stat == GEAR_EFFECT_DOUBLE_STACHE - 1)
            {
                gParty->bros[member].stache = gParty->bros[member].stacheBase * 2;
                if (gParty->bros[member].stache >= STAT_MAX)
                    gParty->bros[member].stache = STAT_MAX;
            }
        }
    }

    return true;
}

/* ==========================================================================
 * Gear: the lists of what the bros have
 * ========================================================================== */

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
    u8 entryCounts[3] = { 46, 44, 7 };
    u8 *end;
    s32 i;

    end = out + entryCounts[kind];

    /* every entry of the list, in its order */
    for (i = 0; i < entryCounts[kind]; i++)
    {
        if (itemLists[kind][i] == GEAR_NONE)
            continue;

        /* gear that is not owned is left out */
        if (itemState[kind][itemLists[kind][i]] == 0 || itemState[kind][itemLists[kind][i]] == ITEM_NEVER_HAD)
            continue;

        /* with skipWorn, gear that is worn and has no spare is left out */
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

    /* the rest of the list is filled with GEAR_NONE */
    while (out < end)
        *out++ = GEAR_NONE;

    return count;
}

/* ==========================================================================
 * Gear: the bonus stats of a piece
 * ========================================================================== */

/* What the first bonus of the gear of a kind (enum GearList) that a bro wears does (GearRow.stat1), or
 * GEAR_STAT_NONE */
u8 gear_first_bonus_stat(u8 kind, u8 bro)
{
    u8 statKind;

    switch (kind)
    {
    case GEAR_PANTS:
        if (gParty->bros[bro].gear[WORN_PANTS] == GEAR_NONE)
            statKind = GEAR_STAT_NONE;
        else
            statKind = gPantsTable[gParty->bros[bro].gear[WORN_PANTS]].stat1;

        break;

    case GEAR_BADGES:
        if (gParty->bros[bro].gear[WORN_BADGE] == GEAR_NONE)
            statKind = GEAR_STAT_NONE;
        else
            statKind = gBadgeTable[gParty->bros[bro].gear[WORN_BADGE]].stat1;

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
        /* nothing worn: no second stat */
        if (gParty->bros[bro].gear[WORN_PANTS] == GEAR_NONE)
            statKind = GEAR_STAT_NONE;
        else
            statKind = gPantsTable[gParty->bros[bro].gear[WORN_PANTS]].stat2;

        break;

    case GEAR_BADGES:
        if (gParty->bros[bro].gear[WORN_BADGE] == GEAR_NONE)
            statKind = GEAR_STAT_NONE;
        else
            statKind = gBadgeTable[gParty->bros[bro].gear[WORN_BADGE]].stat2;

        break;

    case GEAR_ACCESSORIES:
        if (gParty->bros[bro].gear[WORN_ACCESSORY] == GEAR_NONE)
            statKind = GEAR_STAT_NONE;
        else
            statKind = gAccessoryTable[gParty->bros[bro].gear[WORN_ACCESSORY]].stat;

        break;
    }

    return statKind;
}

/* ==========================================================================
 * The points an item restores
 * ========================================================================== */

/* HP or BP after an item that gives `amount` of them, or a share of the most (ITEM_AMOUNT_...) */
s32 points_restored(s32 points, s32 maxPoints, s32 amount)
{
    switch (amount)
    {
    case ITEM_AMOUNT_QUARTER:
        /* a quarter of the maximum, rounded up */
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
        /* a fixed amount is added, but never above the maximum */
        points += amount;
        if (maxPoints < points)
            points = maxPoints;

        break;
    }

    return points;
}
