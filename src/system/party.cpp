/* The party (gParty): a new one, giving things to it, and the stats with the gear counted in; and the names
 * of the areas. */

#include "global.h"
#include "agb/eeprom.h"
#include "agb/libagbsyscall.h"
#include "menu/file_select.h"
#include "sound/mixer.h"
#include "struct/area_entry.h"
#include "struct/eeprom_type.h"
#include "struct/items.h"
#include "struct/party.h"
#include "struct/save_file.h"
#include "struct/sys.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/party.h"
#include "system/ram_routines.h"
#include "system/save.h"
#include "system/save_slots.h"
#include "system/session.h"
#include "system/sound.h"

Party *gParty;
PartySpriteRec *gPartySpriteRecs;

#define NEVER_HAD 0xFF

LevelExp gLevelExpTable[2][99] = {
#include "data/system/party/gLevelExpTable.inc"
};

/* How many of each have texts */
enum
{
    ITEMS = 25,
    KEY_ITEMS = 47,
    BEANS = 4,
    BADGES = 44,
    PANTS = 46,
    ACCESSORIES = 7,
    GEAR_EFFECTS = 32,
    PLACES = 99
};

/* The texts of everything the bros can carry lie in two tables in front of its own: *Texts has the name and
 * the description per language, *Names has for each thing where its two texts are in every language. */
#include "data/system/party/gItemTexts_refs.inc"

u8 *gItemTexts[LANGUAGES][ITEMS][2] = {
#include "data/system/party/gItemTexts.inc"
};

u8 **gItemNames[ITEMS][LANGUAGES] = {
#include "data/system/party/gItemNames.inc"
};

ItemEntry gItemTable[] = {
#include "data/system/party/gItemTable.inc"
};

#include "data/system/party/gKeyItemTexts_refs.inc"

u8 *gKeyItemTexts[LANGUAGES][KEY_ITEMS][2] = {
#include "data/system/party/gKeyItemTexts.inc"
};

u8 **gKeyItemNames[KEY_ITEMS][LANGUAGES] = {
#include "data/system/party/gKeyItemNames.inc"
};

KeyItemEntry gKeyItemTable[] = {
#include "data/system/party/gKeyItemTable.inc"
};

#include "data/system/party/gBeanTexts_refs.inc"

u8 *gBeanTexts[LANGUAGES][BEANS][2] = {
#include "data/system/party/gBeanTexts.inc"
};

u8 **gBeanNames[BEANS][LANGUAGES] = {
#include "data/system/party/gBeanNames.inc"
};

KeyItemEntry gBeanTable[] = {
#include "data/system/party/gBeanTable.inc"
};

#include "data/system/party/gBadgeTexts_refs.inc"

u8 *gBadgeTexts[LANGUAGES][BADGES][2] = {
#include "data/system/party/gBadgeTexts.inc"
};

u8 **gBadgeNames[BADGES][LANGUAGES] = {
#include "data/system/party/gBadgeNames.inc"
};

GearRow gBadgeTable[] = {
#include "data/system/party/gBadgeTable.inc"
};

#include "data/system/party/gPantsTexts_refs.inc"

u8 *gPantsTexts[LANGUAGES][PANTS][2] = {
#include "data/system/party/gPantsTexts.inc"
};

u8 **gPantsNames[PANTS][LANGUAGES] = {
#include "data/system/party/gPantsNames.inc"
};

GearRow gPantsTable[] = {
#include "data/system/party/gPantsTable.inc"
};

#include "data/system/party/gAccessoryTexts_refs.inc"

u8 *gAccessoryTexts[LANGUAGES][ACCESSORIES][2] = {
#include "data/system/party/gAccessoryTexts.inc"
};

u8 **gAccessoryNames[ACCESSORIES][LANGUAGES] = {
#include "data/system/party/gAccessoryNames.inc"
};

AccessoryRow gAccessoryTable[] = {
#include "data/system/party/gAccessoryTable.inc"
};

#include "data/system/party/gGearEffectLines_refs.inc"

u8 *gGearEffectLines[LANGUAGES][GEAR_EFFECTS][2] = {
#include "data/system/party/gGearEffectLines.inc"
};

u8 **gGearEffectNames[GEAR_EFFECTS][LANGUAGES] = {
#include "data/system/party/gGearEffectNames.inc"
};

GearEffectText gGearEffectTexts[] = {
#include "data/system/party/gGearEffectTexts.inc"
};

/* places only have a name */
#include "data/system/party/gPlaceTexts_refs.inc"

u8 *gPlaceTexts[LANGUAGES][PLACES] = {
#include "data/system/party/gPlaceTexts.inc"
};

u8 **gPlaceNames[PLACES][LANGUAGES] = {
#include "data/system/party/gPlaceNames.inc"
};

/* per area, and there per language */
u8 **const *gAreaNames[] = {
#include "data/system/party/gAreaNames.inc"
};

BroStats gBrosStartStats[] = {
#include "data/system/party/gBrosStartStats.inc"
};

s16 gCastleItemShopGoods[] = {
#include "data/system/party/gCastleItemShopGoods.inc"
};

s16 gCastleGearShopGoods[] = {
#include "data/system/party/gCastleGearShopGoods.inc"
};

s16 gFungitownItemShopGoods[] = {
#include "data/system/party/gFungitownItemShopGoods.inc"
};

s16 gFungitownGearShopGoods[] = {
#include "data/system/party/gFungitownGearShopGoods.inc"
};

u8 gPriceRateStache[] = {
#include "data/system/party/gPriceRateStache.inc"
};

u8 gPriceRateStart[] = {
#include "data/system/party/gPriceRateStart.inc"
};

s32 gPriceRateSteps[][5] = {
#include "data/system/party/gPriceRateSteps.inc"
};

s32 gPriceRateLimits[][5] = {
#include "data/system/party/gPriceRateLimits.inc"
};

/* A new game: the stats and pants the bros start with, and nothing else. */
void party_init(void)
{
    u8 i;

    /* Mario and Luigi start with their starting stats */
    for (i = 0; i < 2; i++)
        CpuCopy16(&gBrosStartStats[i], &gParty->bros[i], sizeof(BroStats));

    /* The stats that the pants change, for the menus */
    if ((gParty->bros[PARTY_MARIO].gear[WORN_PANTS] & 0x80) == 0)
    {
        const GearRow *pants = gPantsTable;

        gParty->bros[PARTY_MARIO].gearStat[WORN_PANTS_STAT] =
            pants[gParty->bros[PARTY_MARIO].gear[WORN_PANTS]].stat1;
        gParty->bros[PARTY_MARIO].gearStat[WORN_PANTS_EFFECT] =
            pants[gParty->bros[PARTY_MARIO].gear[WORN_PANTS]].stat2;
        party_update_stats(PARTY_MARIO);
    }

    /* The stats that the pants change, for the menus */
    if ((gParty->bros[PARTY_LUIGI].gear[WORN_PANTS] & 0x80) == 0)
    {
        const GearRow *pants = gPantsTable;

        gParty->bros[PARTY_LUIGI].gearStat[WORN_PANTS_STAT] =
            pants[gParty->bros[PARTY_LUIGI].gear[WORN_PANTS]].stat1;
        gParty->bros[PARTY_LUIGI].gearStat[WORN_PANTS_EFFECT] =
            pants[gParty->bros[PARTY_LUIGI].gear[WORN_PANTS]].stat2;
        party_update_stats(PARTY_LUIGI);
    }

    /* the party's sprites are cleared */
    CpuFill16(0, gParty->sprites, sizeof(gParty->sprites));
    gPartySpriteRecs = gParty->sprites;
    gParty->coins = 0;

    /* the goods start as never had */
    for (i = 0; i < ITEM_COUNT; i++)
        gParty->items[i] |= NEVER_HAD;

    /* no key items yet */
    for (i = 0; i < KEY_ITEM_BYTES; i++)
        gParty->keyItems[i] = 0;
    for (i = 0; i < BEAN_COUNT; i++)
        gParty->beans[i] |= NEVER_HAD;

    for (i = 0; i < BADGE_COUNT; i++)
        gParty->badgeCount[i] |= NEVER_HAD;
    for (i = 0; i < PANTS_COUNT; i++)
        gParty->pantsCount[i] |= NEVER_HAD;

    for (i = 0; i < ACCESSORY_COUNT; i++)
        gParty->accessoryCount[i] |= NEVER_HAD;
    for (i = 0; i < BADGE_COUNT; i++)
        gParty->badgeOrder[i] |= GEAR_NONE;

    for (i = 0; i < PANTS_COUNT; i++)
        gParty->pantsOrder[i] |= GEAR_NONE;
    for (i = 0; i < ACCESSORY_COUNT; i++)
        gParty->accessoryOrder[i] |= GEAR_NONE;

    /* the two starting pants are owned and put on */
    gParty->pantsCount[gParty->bros[PARTY_MARIO].gear[WORN_PANTS]] = 1;
    gParty->pantsCount[gParty->bros[PARTY_LUIGI].gear[WORN_PANTS]] = 1;
    gParty->pantsOrder[0] = gParty->bros[PARTY_MARIO].gear[WORN_PANTS];
    gParty->pantsOrder[1] = gParty->bros[PARTY_LUIGI].gear[WORN_PANTS];

    /* the play time starts at zero */
    start_play_time(0);
}

/* Gives `amount` of something (enum Goods, and its number); returns 0 when it does not fit. Because of `id
 * >> 8` every key item gets its bit in the first byte. */
u32 party_give(u8 kind, u8 id, u8 amount)
{
    u32 result = 0;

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
        /* Coins of a bigger kind; more than 9999 are lost. */
        gParty->coins += amount * 5;

        if (gParty->coins > MAX_COINS)
        {
            gParty->coins = MAX_COINS;
            break;
        }

        result = 1;
        break;

    case GOODS_10_COINS:
        /* Coins of a bigger kind; more than 9999 are lost. */
        gParty->coins += amount * 10;

        if (gParty->coins > MAX_COINS)
        {
            gParty->coins = MAX_COINS;
            break;
        }

        result = 1;
        break;

    case GOODS_PANTS:
        /* Gives gear: a new kind is listed after the others. */
        for (u8 i = 0; i < 46; i++)
        {
            u8 slot = gParty->pantsOrder[i];

            if (slot == GEAR_NONE || slot == id)
            {
                if (slot == GEAR_NONE)
                {
                    gParty->pantsOrder[i] = id;
                    gParty->pantsCount[id] = 0;
                }

                gParty->pantsCount[id] += amount;
                if (gParty->pantsCount[id] > MAX_GEAR)
                    gParty->pantsCount[id] = MAX_GEAR;

                result = 1;
                break;
            }
        }

        break;

    case GOODS_BADGE:
        /* Gives gear: a new kind is listed after the others. */
        for (u8 i = 0; i < 44; i++)
        {
            u8 slot = gParty->badgeOrder[i];

            if (slot == GEAR_NONE || slot == id)
            {
                if (slot == GEAR_NONE)
                {
                    gParty->badgeOrder[i] = id;
                    gParty->badgeCount[id] = 0;
                }

                gParty->badgeCount[id] += amount;
                if (gParty->badgeCount[id] > MAX_GEAR)
                    gParty->badgeCount[id] = MAX_GEAR;

                result = 1;
                break;
            }
        }

        break;

    case GOODS_ACCESSORY:
        /* Gives gear: a new kind is listed after the others. */
        for (u8 i = 0; i < 7; i++)
        {
            u8 slot = gParty->accessoryOrder[i];

            if (slot == GEAR_NONE || slot == id)
            {
                if (slot == GEAR_NONE)
                {
                    gParty->accessoryOrder[i] = id;
                    gParty->accessoryCount[id] = 0;
                }

                gParty->accessoryCount[id] += amount;
                if (gParty->accessoryCount[id] > MAX_GEAR)
                    gParty->accessoryCount[id] = MAX_GEAR;

                result = 1;
                break;
            }
        }

        break;

    case GOODS_ITEM:
        /* Gives items or beans; more than 99 are lost. */
        if (gParty->items[id] == NEVER_HAD)
            gParty->items[id] = 0;

        gParty->items[id] += amount;

        if (gParty->items[id] > MAX_ITEMS)
        {
            gParty->items[id] = MAX_ITEMS;
            break;
        }

        result = 1;
        break;

    case GOODS_KEY_ITEM:
        if (gParty->keyItems[id >> 8] >> MOD(id, 8))
            break;

        gParty->keyItems[id >> 8] |= 1 << MOD(id, 8);
        result = 1;
        break;

    case GOODS_BEAN:
        /* Gives items or beans; more than 99 are lost. */
        if (gParty->beans[id] == NEVER_HAD)
            gParty->beans[id] = 0;

        gParty->beans[id] += amount;

        if (gParty->beans[id] > MAX_ITEMS)
        {
            gParty->beans[id] = MAX_ITEMS;
            break;
        }

        result = 1;
        break;
    }

    return result;
}

/* Works out the stats of a bro from his own and the bonuses of his pants and his badge. */
void party_update_stats(u8 bro)
{
    u8 bonusKind[4];
    u16 bonusAmount[4];

    /* the pants give two bonuses, the badge two more */
    bonusKind[0] = gPantsTable[gParty->bros[bro].gear[WORN_PANTS]].stat1;
    bonusKind[1] = gPantsTable[gParty->bros[bro].gear[WORN_PANTS]].stat2;

    /* a badge is worn: its bonuses count; without one, there are none */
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

    /* the amounts of the same bonuses */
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

    /* the stats start from the bro's own base values */
    gParty->bros[bro].maxHp = gParty->bros[bro].maxHpBase;
    gParty->bros[bro].pow = gParty->bros[bro].powBase;
    gParty->bros[bro].speed = gParty->bros[bro].speedBase;
    gParty->bros[bro].def = gParty->bros[bro].defBase;
    gParty->bros[bro].stache = gParty->bros[bro].stacheBase;
    gParty->bros[bro].maxBp = gParty->bros[bro].maxBpBase;

    /* each bonus adds to its stat, up to STAT_MAX */
    for (s32 i = 0; i < 4; i++)
    {
        if (bonusKind[i] >= GEAR_STAT_MAX_HP && bonusKind[i] != GEAR_STAT_NONE)
        {
            switch (bonusKind[i])
            {
            case GEAR_STAT_MAX_HP:
                gParty->bros[bro].maxHp = gParty->bros[bro].maxHpBase + bonusAmount[i];
                if (gParty->bros[bro].maxHp > STAT_MAX)
                    gParty->bros[bro].maxHp = STAT_MAX;

                break;

            case GEAR_STAT_MAX_BP:
                gParty->bros[bro].maxBp = gParty->bros[bro].maxBpBase + bonusAmount[i];
                if (gParty->bros[bro].maxBp > STAT_MAX)
                    gParty->bros[bro].maxBp = STAT_MAX;

                break;

            case GEAR_STAT_POW:
                gParty->bros[bro].pow = gParty->bros[bro].powBase + bonusAmount[i];
                if (gParty->bros[bro].pow > STAT_MAX)
                    gParty->bros[bro].pow = STAT_MAX;

                break;

            case GEAR_STAT_DEF:
                gParty->bros[bro].def = gParty->bros[bro].defBase + bonusAmount[i];
                if (gParty->bros[bro].def > STAT_MAX)
                    gParty->bros[bro].def = STAT_MAX;

                break;
            }
        }
    }

    /* the HP and BP stay within the new maximum */
    if (gParty->bros[bro].maxHp < gParty->bros[bro].hp)
        gParty->bros[bro].hp = gParty->bros[bro].maxHp;
    if (gParty->bros[bro].maxBp < gParty->bros[bro].bp)
        gParty->bros[bro].bp = gParty->bros[bro].maxBp;
}

/* Loads the party for the selected save slot: allocates gParty and copies the
   slot's party block into it, then points gPartySpriteRecs at the party's sprite records. */
void party_load(void)
{
    SaveFile *save = gSaveFile;

    gParty = new (HEAP_EWRAM, "DBPD", false) Party;
    CpuCopy16(&save->slots[gSaveSlotCtl.bits.slot].data.party, gParty, sizeof(Party));
    gPartySpriteRecs = gParty->sprites;
}

/* Frees the party block (gParty) if it is allocated, and clears the pointer. */
void party_free(void)
{
    delete[] gParty;
    gParty = NULL;
}

/* The name of the area that room `entry` (an index into gAreaEntryTable) belongs to, in the current
 * language. */
u8 *room_area_name(u16 entry)
{
    return *gAreaNames[gAreaEntryTable[entry].area][gSys.lang];
}

/* The name of area idx in the current language. */
u8 *area_name(u16 idx)
{
    return *gAreaNames[idx][gSys.lang];
}

void clear_on_b_button(u8 *flag)
{
    if (gSys.keys[KEY_SLOT_PAD].pressed & B_BUTTON)
        *flag = 0;
}
