/* agbcc: -fno-builtin */
/* What the bros have: the start of a new game, getting things, and the stats with the bonuses of the gear. */

#include "global.h"
#include "struct/party.h"
#include "system/ram_routines.h"
#include "script/party_rewards.h"
#include "system/agb_main.h"
#include "struct/sys.h"
#include "agb/libagbsyscall.h"
#include "struct/items.h"
#include "globals.h"

extern const struct BroStats gBrosStartStats[];

#define NO_GEAR 0xFF
#define NEVER_HAD 0xFF

#define MAX_COINS 9999
#define MAX_GEAR 9 /* of one kind */
#define MAX_ITEMS 99
#define MAX_STAT 999

/* The stats that the pants change, for the menus */
#define WEAR_START_PANTS(bro)                                                   \
    if (!(gParty->bros[bro].gear[1] & 0x80))                                    \
    {                                                                           \
        const struct GearRow *pants = gPantsTable;                              \
                                                                                \
        gParty->bros[bro].gearStat[2] = pants[gParty->bros[bro].gear[1]].stat1; \
        gParty->bros[bro].gearStat[3] = pants[gParty->bros[bro].gear[1]].stat2; \
        party_update_stats(bro);                                                \
    }

/* A bonus of the gear */
#define RAISE_STAT(stat)                                                        \
    {                                                                           \
        gParty->bros[bro].stat = gParty->bros[bro].stat##Base + bonusAmount[i]; \
        if (gParty->bros[bro].stat > MAX_STAT)                                  \
            gParty->bros[bro].stat = MAX_STAT;                                  \
    }

/* Gives gear: a new kind is listed after the others. */
#define GIVE_GEAR(order, counts, kinds)    \
    for (i = 0; i < (kinds); i++)          \
    {                                      \
        slot = (order)[i];                 \
        if (slot == NO_GEAR || slot == id) \
        {                                  \
            if (slot == NO_GEAR)           \
            {                              \
                (order)[i] = id;           \
                (counts)[id] = 0;          \
            }                              \
            (counts)[id] += amount;        \
            if ((counts)[id] > MAX_GEAR)   \
                (counts)[id] = MAX_GEAR;   \
            result = 1;                    \
            break;                         \
        }                                  \
    }

/* Gives items or beans; more than 99 are lost. */
#define GIVE_ITEM(counts)          \
    if ((counts)[id] == NEVER_HAD) \
        (counts)[id] = 0;          \
    (counts)[id] += amount;        \
    if ((counts)[id] > MAX_ITEMS)  \
    {                              \
        (counts)[id] = MAX_ITEMS;  \
        break;                     \
    }                              \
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
    for (i = 0; i < 0x20; i++)
        gParty->items[i] |= NEVER_HAD;
    for (i = 0; i < 8; i++)
        gParty->keyItems[i] = 0;
    for (i = 0; i < 8; i++)
        gParty->beans[i] |= NEVER_HAD;
    for (i = 0; i < 0x38; i++)
        gParty->badgeCount[i] |= NEVER_HAD;
    for (i = 0; i < 0x38; i++)
        gParty->pantsCount[i] |= NEVER_HAD;
    for (i = 0; i < 0x10; i++)
        gParty->accessoryCount[i] |= NEVER_HAD;
    for (i = 0; i < 0x38; i++)
        gParty->badgeOrder[i] |= NO_GEAR;
    for (i = 0; i < 0x38; i++)
        gParty->pantsOrder[i] |= NO_GEAR;
    for (i = 0; i < 0x10; i++)
        gParty->accessoryOrder[i] |= NO_GEAR;

    gParty->pantsCount[gParty->bros[PARTY_MARIO].gear[1]] = 1;
    gParty->pantsCount[gParty->bros[PARTY_LUIGI].gear[1]] = 1;
    gParty->pantsOrder[0] = gParty->bros[PARTY_MARIO].gear[1];
    gParty->pantsOrder[1] = gParty->bros[PARTY_LUIGI].gear[1];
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
        GIVE_GEAR(gParty->pantsOrder, gParty->pantsCount, 0x2E);
        break;
    case GOODS_BADGE:
        GIVE_GEAR(gParty->badgeOrder, gParty->badgeCount, 0x2C);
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

    bonusKind[0] = gPantsTable[gParty->bros[bro].gear[1]].stat1;
    bonusKind[1] = gPantsTable[gParty->bros[bro].gear[1]].stat2;
    if (gParty->bros[bro].gear[0] != NO_GEAR)
    {
        bonusKind[2] = gBadgeTable[gParty->bros[bro].gear[0]].stat1;
        bonusKind[3] = gBadgeTable[gParty->bros[bro].gear[0]].stat2;
    }
    else
    {
        bonusKind[2] = 0xFF;
        bonusKind[3] = 0xFF;
    }
    bonusAmount[0] = gPantsTable[gParty->bros[bro].gear[1]].amount1;
    bonusAmount[1] = gPantsTable[gParty->bros[bro].gear[1]].amount2;
    if (gParty->bros[bro].gear[0] != NO_GEAR)
    {
        bonusAmount[2] = gBadgeTable[gParty->bros[bro].gear[0]].amount1;
        bonusAmount[3] = gBadgeTable[gParty->bros[bro].gear[0]].amount2;
    }
    else
    {
        bonusAmount[2] = 0xFF;
        bonusAmount[3] = 0xFF;
    }
    gParty->bros[bro].maxHp = gParty->bros[bro].maxHpBase;
    gParty->bros[bro].pow = gParty->bros[bro].powBase;
    gParty->bros[bro].speed = gParty->bros[bro].speedBase;
    gParty->bros[bro].def = gParty->bros[bro].defBase;
    gParty->bros[bro].stache = gParty->bros[bro].stacheBase;
    gParty->bros[bro].maxBp = gParty->bros[bro].maxBpBase;
    for (i = 0; i < 4; i++)
    {
        if (bonusKind[i] >= GEAR_STAT_MAX_HP && bonusKind[i] != 0xFF)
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
