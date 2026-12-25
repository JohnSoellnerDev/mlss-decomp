/* Items: what a block gives, the lists in the menus, which bro needs one, and what using it does. */

#include <string.h>

#include "global.h"
#include "field/hit_block.h"
#include "field/room_build.h"
#include "math/mt19937.h"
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

extern const struct DropRoll gDropRollTable[];

/* Rolls which of its two drops a block gives, and gives it. Two kinds have one for Mario and one for Luigi,
 * the others choose by chance. Returns what comes out of the block: DROP_KIND (pants and key items look like
 * a Mushroom and Nuts, an item as ItemEntry.shopIcon says), DROP_GIVEN and DROP_COUNT. */
u32 drop_roll(u16 index, u8 blockKind, u8 bro)
{
    u8 drop;
    u8 amount;
    u32 count;
    u32 packed;
    u8 roll;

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
        roll = rand_below(4, mt19937_next());
        if ((u32)roll <= gDropRollTable[index].chance)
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

    count = amount;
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

    packed = (count << 5) | DROP_GIVEN;
    drop &= 0xF;
    return drop | packed;
}

extern const u16 gItemListSizes[];

/* Lists what the bros have in a bag (enum Bag); an item also has to have one of the bits of mask in its
 * flags. The rest of the list is filled up with ITEM_NONE. Returns how many there are; out may be NULL. */
u8 item_list_fill(u8 *out, u8 mask, u8 bag)
{
    u8 count = 0;
    u16 counts[3];
    s32 i;

    memcpy(counts, gItemListSizes, sizeof counts);

    {
        u8 *lists[3] = { gParty->items, gParty->keyItems, gParty->beans };
        u8 *end = out + counts[bag];

        for (i = 0; i < counts[bag]; i++)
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
    }

    return count;
}

/* The bro who has lost the larger share of his HP, ITEM_TARGET_NONE if nobody needs any. A bro who is down
 * does not count. */
u32 bro_needing_hp(void)
{
    struct BroStats *bros;
    s32 marioPercent;
    s32 luigiScaled;
    s32 luigiPercent;

    bros = gParty->bros;
    if (bros[PARTY_MARIO].hp == 0 || bros[PARTY_MARIO].hp == bros[PARTY_MARIO].maxHp)
    {
        if (bros[PARTY_LUIGI].hp == 0 || bros[PARTY_LUIGI].hp == bros[PARTY_LUIGI].maxHp)
            return ITEM_TARGET_NONE;
        return PARTY_LUIGI;
    }

    if (bros[PARTY_LUIGI].hp == 0 || bros[PARTY_LUIGI].hp == bros[PARTY_LUIGI].maxHp)
        return PARTY_MARIO;

    marioPercent = bros[PARTY_MARIO].hp * 100;
    marioPercent = DIV(marioPercent, bros[PARTY_MARIO].maxHp);
    bros = gParty->bros;
    luigiScaled = bros[PARTY_LUIGI].hp * 100;
    luigiPercent = DIV(luigiScaled, bros[PARTY_LUIGI].maxHp);
    return marioPercent > luigiPercent;
}

/* The same for BP */
u32 bro_needing_bp(void)
{
    struct Party **party = &gParty;
    struct BroStats *bros;
    struct BroStats *luigi;
    s32 marioPercent;
    s32 luigiScaled;
    s32 luigiPercent;
    u16 marioBp;
    u16 marioBpMax;
    u16 marioHp;
    u32 result;

    bros = gParty->bros;
    marioBp = bros[PARTY_MARIO].bp;
    marioBpMax = bros[PARTY_MARIO].maxBp;
    if (marioBp == marioBpMax && bros[PARTY_LUIGI].bp == bros[PARTY_LUIGI].maxBp)
        return ITEM_TARGET_NONE;

    marioHp = bros[PARTY_MARIO].hp;
    if (marioHp == 0 && (bros[PARTY_LUIGI].hp == 0 || bros[PARTY_LUIGI].bp == bros[PARTY_LUIGI].maxBp))
        return ITEM_TARGET_NONE;

    luigi = bros;
    if (luigi[PARTY_LUIGI].hp == 0)
    {
        if (marioBp == marioBpMax)
            return ITEM_TARGET_NONE;
        return PARTY_MARIO;
    }

    if (luigi[PARTY_LUIGI].bp == luigi[PARTY_LUIGI].maxBp)
        return PARTY_MARIO;
    if (marioHp == 0 || marioBp == marioBpMax)
        return PARTY_LUIGI;

    marioPercent = bros[PARTY_MARIO].bp * 100;
    marioPercent = DIV(marioPercent, bros[PARTY_MARIO].maxBp);
    luigi = (*party)->bros;
    luigiScaled = luigi[PARTY_LUIGI].bp * 100;

    luigiPercent = DIV(luigiScaled, luigi[PARTY_LUIGI].maxBp);
    if (marioPercent == 0 && luigiPercent == 0)
        result = (*party)->bros[PARTY_MARIO].maxBp > (*party)->bros[PARTY_LUIGI].maxBp;
    else
        result = marioPercent > luigiPercent;

    return result;
}

/* The bro with the lower stat; not one who is down or has all of it already */
#define CHOOSE_LOWER(stat)                                                    \
    bros = gParty->bros;                                                      \
    if (bros[PARTY_MARIO].hp == 0 || bros[PARTY_MARIO].stat == STAT_MAX)      \
    {                                                                         \
        if (bros[PARTY_LUIGI].hp == 0 || bros[PARTY_LUIGI].stat == STAT_MAX)  \
            result = ITEM_TARGET_NONE;                                        \
        else                                                                  \
            result = PARTY_LUIGI;                                             \
    }                                                                         \
    else if (bros[PARTY_LUIGI].hp == 0 || bros[PARTY_LUIGI].stat == STAT_MAX) \
    {                                                                         \
        result = PARTY_MARIO;                                                 \
    }                                                                         \
    else                                                                      \
    {                                                                         \
        result = bros[PARTY_MARIO].stat > bros[PARTY_LUIGI].stat;             \
    }

/* Whom an item can be used on: a bro or an ITEM_TARGET_..., ITEM_TARGET_NONE also if the bros do not have
 * it. */
u32 item_find_target(u8 id)
{
    const struct ItemEntry *item = &gItemTable[id];
    u32 result = ITEM_TARGET_NONE;
    struct BroStats *bros;
    s32 i;
    u32 hp;
    u32 bp;

    if (gParty->items[id] == ITEM_NEVER_HAD || gParty->items[id] == 0)
        return ITEM_TARGET_NONE;

    switch (item->kind)
    {
    case ITEM_KIND_HEAL_HP:
        if (id >= ITEM_NUTS && id <= ITEM_MAX_NUTS)
        {
            bros = gParty->bros;
            if ((bros[PARTY_MARIO].hp == bros[PARTY_MARIO].maxHp &&
                 bros[PARTY_LUIGI].hp == bros[PARTY_LUIGI].maxHp) ||
                (bros[PARTY_MARIO].hp == 0 && bros[PARTY_LUIGI].hp == 0) ||
                (bros[PARTY_MARIO].hp == bros[PARTY_MARIO].maxHp && bros[PARTY_LUIGI].hp == 0) ||
                (bros[PARTY_MARIO].hp == 0 && bros[PARTY_LUIGI].hp == bros[PARTY_LUIGI].maxHp))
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
            result = bro_needing_hp();
        }
        break;

    case ITEM_KIND_HEAL_BP:
        result = bro_needing_bp();
        break;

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

    case ITEM_KIND_CURE:
        bros = gParty->bros;
        if (bros[PARTY_MARIO].hp == 0)
        {
            if (bros[PARTY_LUIGI].hp == 0)
                return ITEM_TARGET_NONE;
            result = PARTY_LUIGI;
        }
        else if (bros[PARTY_LUIGI].hp == 0)
        {
            result = PARTY_MARIO;
        }
        else
        {
            result = ITEM_TARGET_EITHER;
        }
        break;

    case ITEM_KIND_REVIVE:
        for (i = 0; i < 2; i++)
        {
            struct BroStats *bro = gParty->bros;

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

    case ITEM_KIND_RAISE_MAX_HP:
        CHOOSE_LOWER(maxHpBase);
        break;

    case ITEM_KIND_RAISE_SPEED:
        CHOOSE_LOWER(speedBase);
        break;

    case ITEM_KIND_RAISE_STACHE:
        CHOOSE_LOWER(stacheBase);
        break;

    case ITEM_KIND_RAISE_MAX_BP:
        CHOOSE_LOWER(maxBpBase);
        break;

    case ITEM_KIND_RAISE_POW:
        CHOOSE_LOWER(powBase);
        break;

    case ITEM_KIND_RAISE_DEF:
        CHOOSE_LOWER(defBase);
        break;

    case ITEM_KIND_RAISE_CHOSEN:
    {
        u32 which = 0;
        s32 stat = 0;

        for (which = 0; which <= 1; which++)
        {
            struct BroStats *bro = &gParty->bros[which];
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
        if (which == 2 && stat == 6)
            result = ITEM_TARGET_NONE;
        break;
    }
    }

    return result;
}

/* points_restored, with a pointer to the points */
static inline s32 points_raised(u16 *points, s32 max, s32 amount)
{
    s32 value = *points;

    switch (amount)
    {
    case ITEM_AMOUNT_QUARTER:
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
        value += amount;
        if (max >= value)
            break;

    case ITEM_AMOUNT_FULL:
        value = max;
        break;
    }

    return value;
}

#define ITEM_STAT_NONE 0xFF /* no stat was chosen */

#define LIMIT_STAT(stat)              \
    if (BRO(target).stat >= STAT_MAX) \
    BRO(target).stat = STAT_MAX

/* Raises a stat of the bro: his own, and the one with the gear on */
#define RAISE_STAT(base, worn)        \
    if (BRO(target).base >= STAT_MAX) \
        return 0;                     \
    BRO(target).base += item->amount; \
    LIMIT_STAT(base);                 \
    BRO(target).worn += item->amount; \
    LIMIT_STAT(worn)

/* Uses an item on a bro or on both, and takes it away. stat is the stat that ITEM_KIND_RAISE_CHOSEN raises.
 * Returns 0 if it had no effect. Raising the BP limits maxBpBase twice and never maxBp, as in the original
 * game. */
bool item_apply(u8 id, u8 target, u8 stat)
{
    const struct ItemEntry *item = &gItemTable[id];
    u8 kind;

    if (gParty->items[id] == ITEM_NEVER_HAD)
        return false;
    if (gParty->items[id] == 0)
        return false;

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

    switch (kind)
    {
    case ITEM_KIND_HEAL_HP:
        if (target == ITEM_TARGET_BOTH)
        {
            if (BRO(PARTY_MARIO).hp != 0 && BRO(PARTY_MARIO).maxHp > BRO(PARTY_MARIO).hp)
            {
                BRO(PARTY_MARIO).hp =
                    points_raised(&BRO(PARTY_MARIO).hp, BRO(PARTY_MARIO).maxHp, item->amount);
            }

            if (BRO(PARTY_LUIGI).hp == 0)
                break;

            if (BRO(PARTY_LUIGI).hp == 1)
                kind = 0;
            if (!(BRO(PARTY_LUIGI).maxHp > BRO(PARTY_LUIGI).hp))
                break;
            BRO(PARTY_LUIGI).hp = points_raised(&BRO(PARTY_LUIGI).hp, BRO(PARTY_LUIGI).maxHp, item->amount);
            break;
        }

        if (BRO(target).hp == 0)
            return false;
        if (!(BRO(target).maxHp > BRO(target).hp))
            return false;
        BRO(target).hp = points_raised(&BRO(target).hp, BRO(target).maxHp, item->amount);
        break;

    case ITEM_KIND_HEAL_BP:
        if (!(BRO(target).maxBp > BRO(target).bp))
            return false;
        BRO(target).bp = points_raised(&BRO(target).bp, BRO(target).maxBp, item->amount);
        break;

    case ITEM_KIND_HEAL_HP_BP:
        if (BRO(target).hp == 0 ||
            (BRO(target).maxHp <= BRO(target).hp && BRO(target).maxBp <= BRO(target).bp))
        {
            return false;
        }

        if (BRO(target).maxHp > BRO(target).hp)
            BRO(target).hp = points_raised(&BRO(target).hp, BRO(target).maxHp, item->amount);
        if (BRO(target).maxBp > BRO(target).bp)
            BRO(target).bp = points_raised(&BRO(target).bp, BRO(target).maxBp, item->amount);
        break;

    case ITEM_KIND_REVIVE:
        if (BRO(target).hp != 0)
            return false;
        BRO(target).hp = points_raised(&BRO(target).hp, BRO(target).maxHp, item->amount);
        break;

    case ITEM_KIND_RAISE_MAX_HP:
        RAISE_STAT(maxHpBase, maxHp);
        break;

    case ITEM_KIND_RAISE_SPEED:
        RAISE_STAT(speedBase, speed);
        break;

    case ITEM_KIND_RAISE_STACHE:
        RAISE_STAT(stacheBase, stache);
        break;

    case ITEM_KIND_RAISE_MAX_BP:
        if (BRO(target).maxBpBase >= STAT_MAX)
            return false;

        BRO(target).maxBpBase += item->amount;
        LIMIT_STAT(maxBpBase);
        BRO(target).maxBp += item->amount;
        LIMIT_STAT(maxBpBase);
        break;

    case ITEM_KIND_RAISE_POW:
        RAISE_STAT(powBase, pow);
        break;

    case ITEM_KIND_RAISE_DEF:
        RAISE_STAT(defBase, def);
        break;
    }

    gParty->items[id]--;
    return true;
}
