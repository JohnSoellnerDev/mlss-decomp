/* The party (gParty): a new one, giving things to it, and the stats with the gear counted in. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "struct/items.h"
#include "struct/party.h"
#include "struct/sys.h"
#include "system/hardware.h"
#include "system/party.h"
#include "system/ram_routines.h"

extern const struct BroStats gBrosStartStats[];

#define NEVER_HAD 0xFF

/* The stats that the pants change, for the menus */
#define WEAR_START_PANTS(bro)                                                                            \
    if (IS_GEAR(gParty->bros[bro].gear[WORN_PANTS]))                                                     \
    {                                                                                                    \
        const struct GearRow *pants = gPantsTable;                                                       \
                                                                                                         \
        gParty->bros[bro].gearStat[WORN_PANTS_STAT] = pants[gParty->bros[bro].gear[WORN_PANTS]].stat1;   \
        gParty->bros[bro].gearStat[WORN_PANTS_EFFECT] = pants[gParty->bros[bro].gear[WORN_PANTS]].stat2; \
        party_update_stats(bro);                                                                         \
    }

/* A bonus of the gear */
#define RAISE_STAT(stat)                                                        \
    {                                                                           \
        gParty->bros[bro].stat = gParty->bros[bro].stat##Base + bonusAmount[i]; \
        if (gParty->bros[bro].stat > STAT_MAX)                                  \
            gParty->bros[bro].stat = STAT_MAX;                                  \
    }

/* Gives gear: a new kind is listed after the others. */
#define GIVE_GEAR(order, counts, kinds)      \
    for (i = 0; i < (kinds); i++)            \
    {                                        \
        slot = (order)[i];                   \
        if (slot == GEAR_NONE || slot == id) \
        {                                    \
            if (slot == GEAR_NONE)           \
            {                                \
                (order)[i] = id;             \
                (counts)[id] = 0;            \
            }                                \
                                             \
            (counts)[id] += amount;          \
            if ((counts)[id] > MAX_GEAR)     \
                (counts)[id] = MAX_GEAR;     \
            result = 1;                      \
            break;                           \
        }                                    \
    }

/* Gives items or beans; more than 99 are lost. */
#define GIVE_ITEM(counts)          \
    if ((counts)[id] == NEVER_HAD) \
        (counts)[id] = 0;          \
                                   \
    (counts)[id] += amount;        \
                                   \
    if ((counts)[id] > MAX_ITEMS)  \
    {                              \
        (counts)[id] = MAX_ITEMS;  \
        break;                     \
    }                              \
                                   \
    result = 1

/* Coins of a bigger kind; more than 9999 are lost. */
#define GIVE_COINS(coins_)             \
    {                                  \
        gParty->coins += coins_;       \
        if (gParty->coins > MAX_COINS) \
        {                              \
            gParty->coins = MAX_COINS; \
            break;                     \
        }                              \
                                       \
        result = 1;                    \
    }

/* A new game: the stats and pants the bros start with, and nothing else. */
void party_init(void)
{
    u8 i;

    for (i = 0; i < 2; i++)
        CpuCopy16(&gBrosStartStats[i], &gParty->bros[i], sizeof(struct BroStats));

    WEAR_START_PANTS(PARTY_MARIO);
    WEAR_START_PANTS(PARTY_LUIGI);
    CpuFill16(0, gParty->sprites, sizeof(gParty->sprites));
    gPartySpriteRecs = gParty->sprites;
    gParty->coins = 0;

    for (i = 0; i < 32; i++)
        gParty->items[i] |= NEVER_HAD;

    for (i = 0; i < 8; i++)
        gParty->keyItems[i] = 0;

    for (i = 0; i < 8; i++)
        gParty->beans[i] |= NEVER_HAD;

    for (i = 0; i < 56; i++)
        gParty->badgeCount[i] |= NEVER_HAD;

    for (i = 0; i < 56; i++)
        gParty->pantsCount[i] |= NEVER_HAD;

    for (i = 0; i < 16; i++)
        gParty->accessoryCount[i] |= NEVER_HAD;

    for (i = 0; i < 56; i++)
        gParty->badgeOrder[i] |= GEAR_NONE;

    for (i = 0; i < 56; i++)
        gParty->pantsOrder[i] |= GEAR_NONE;

    for (i = 0; i < 16; i++)
        gParty->accessoryOrder[i] |= GEAR_NONE;

    gParty->pantsCount[gParty->bros[PARTY_MARIO].gear[WORN_PANTS]] = 1;
    gParty->pantsCount[gParty->bros[PARTY_LUIGI].gear[WORN_PANTS]] = 1;
    gParty->pantsOrder[0] = gParty->bros[PARTY_MARIO].gear[WORN_PANTS];
    gParty->pantsOrder[1] = gParty->bros[PARTY_LUIGI].gear[WORN_PANTS];
    start_play_time(0);
}

/* Gives `amount` of something (enum Goods, and its number); returns 0 when it does not fit. Because of `id
 * >> 8` every key item gets its bit in the first byte. */
u32 party_give(u8 kind, u8 id, u8 amount)
{
    u32 result = 0;
    u8 i;
    u8 slot;

    switch (kind)
    {
    case GOODS_COINS:
        gParty->coins += amount;
        if (gParty->coins > MAX_COINS)
        {
            gParty->coins -= amount;
            break;
        }

        result = 1;
        break;

    case GOODS_5_COINS:
        GIVE_COINS(amount * 5);
        break;

    case GOODS_10_COINS:
        GIVE_COINS(amount * 10);
        break;

    case GOODS_PANTS:
        GIVE_GEAR(gParty->pantsOrder, gParty->pantsCount, 46);
        break;

    case GOODS_BADGE:
        GIVE_GEAR(gParty->badgeOrder, gParty->badgeCount, 44);
        break;

    case GOODS_ACCESSORY:
        GIVE_GEAR(gParty->accessoryOrder, gParty->accessoryCount, 7);
        break;

    case GOODS_ITEM:
        GIVE_ITEM(gParty->items);
        break;

    case GOODS_KEY_ITEM:
        if (gParty->keyItems[id >> 8] >> UMOD(id, 8))
            break;

        gParty->keyItems[id >> 8] |= 1 << UMOD(id, 8);
        result = 1;
        break;

    case GOODS_BEAN:
        GIVE_ITEM(gParty->beans);
        break;
    }

    return result;
}

/* Works out the stats of a bro from his own and the bonuses of his pants and his badge. */
void party_update_stats(u8 bro)
{
    u8 bonusKind[4];
    u16 bonusAmount[4];
    s32 i;

    bonusKind[0] = gPantsTable[gParty->bros[bro].gear[WORN_PANTS]].stat1;
    bonusKind[1] = gPantsTable[gParty->bros[bro].gear[WORN_PANTS]].stat2;

    if (gParty->bros[bro].gear[WORN_BADGE] != GEAR_NONE)
    {
        bonusKind[2] = gBadgeTable[gParty->bros[bro].gear[WORN_BADGE]].stat1;
        bonusKind[3] = gBadgeTable[gParty->bros[bro].gear[WORN_BADGE]].stat2;
    }
    else
    {
        bonusKind[2] = GEAR_STAT_NONE;
        bonusKind[3] = GEAR_STAT_NONE;
    }

    bonusAmount[0] = gPantsTable[gParty->bros[bro].gear[WORN_PANTS]].amount1;
    bonusAmount[1] = gPantsTable[gParty->bros[bro].gear[WORN_PANTS]].amount2;

    if (gParty->bros[bro].gear[WORN_BADGE] != GEAR_NONE)
    {
        bonusAmount[2] = gBadgeTable[gParty->bros[bro].gear[WORN_BADGE]].amount1;
        bonusAmount[3] = gBadgeTable[gParty->bros[bro].gear[WORN_BADGE]].amount2;
    }
    else
    {
        bonusAmount[2] = 255;
        bonusAmount[3] = 255;
    }

    gParty->bros[bro].maxHp = gParty->bros[bro].maxHpBase;
    gParty->bros[bro].pow = gParty->bros[bro].powBase;
    gParty->bros[bro].speed = gParty->bros[bro].speedBase;
    gParty->bros[bro].def = gParty->bros[bro].defBase;
    gParty->bros[bro].stache = gParty->bros[bro].stacheBase;
    gParty->bros[bro].maxBp = gParty->bros[bro].maxBpBase;

    for (i = 0; i < 4; i++)
    {
        if (bonusKind[i] >= GEAR_STAT_MAX_HP && bonusKind[i] != GEAR_STAT_NONE)
        {
            switch (bonusKind[i])
            {
            case GEAR_STAT_MAX_HP:
                RAISE_STAT(maxHp);
                break;
            case GEAR_STAT_MAX_BP:
                RAISE_STAT(maxBp);
                break;
            case GEAR_STAT_POW:
                RAISE_STAT(pow);
                break;
            case GEAR_STAT_DEF:
                RAISE_STAT(def);
                break;
            }
        }
    }

    if (gParty->bros[bro].maxHp < gParty->bros[bro].hp)
        gParty->bros[bro].hp = gParty->bros[bro].maxHp;
    if (gParty->bros[bro].maxBp < gParty->bros[bro].bp)
        gParty->bros[bro].bp = gParty->bros[bro].maxBp;
}

void clear_on_b_button(u8 *flag)
{
    if (gSys.keys[0].pressed & B_BUTTON)
        *flag = 0;
}
