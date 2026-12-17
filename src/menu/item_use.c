/* agbcc: -fno-builtin */
/* Item drops and item lists, and choosing the bro an item is used on and applying it. */

#include "global.h"
#include "struct/bro_stats.h"
#include "structs.h"
#include "ram_routines.h"
#include "menu/item_use.h"

extern u8 *gParty;
struct ItemRec
{
    u8 unk0;
    u8 unk1;
    u8 filler2[14];
};

extern const u8 gDropRollTable[];
extern struct ItemRec gItemTable[];
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);
void give_reward(u32 item, u32 amount, u32 flag);

/* One hero's record in gParty (Mario, then Luigi), as in code_080E9020. */
struct PartyHero
{
    u8 filler0[0xE];
    u16 hp;
    u16 hpMaxBase;  /* the bro's own value; hpMax is the one in effect (BroStats.maxHpBase) */
    u16 hpMax;
    u16 bp;
    u16 bpMaxBase;
    u16 bpMax;
    u16 powBase;
    u8 filler1C[2];
    u16 defBase;
    u8 filler20[2];
    u16 speedBase;
    u8 filler24[2];
    u16 stacheBase;
    u8 filler28[0x3C - 0x28];
};

#define PARTY_MARIO 0
#define PARTY_LUIGI 1

/* Rolls what a hit block drops and gives it. The block's gDropRollTable entry (struct DropRoll
 * layout) holds two drops (reward kind, amount). Blocks of kind 0x10 and 0x20 give the first
 * drop when bro is 0 and the second otherwise; other blocks give the first one when a roll of
 * 0-3 is at most the entry's chance, the second one else. Kinds above 7 are given without an
 * amount. Returns what the block shows in bits 0-3 (mapped from the reward kind), bit 4 set and
 * the amount in bits 5-11. */
u32 drop_roll(u16 index, u8 blockKind, u8 bro)
{
    const u8 *entry;
    struct ItemRec *items;
    u32 drop;
    u32 amount;
    u32 count;
    u32 packed;
    u8 roll;

    if (blockKind == 0x10 || blockKind == 0x20)
    {
        if (bro == 0)
        {
            u32 tab = (u32)gDropRollTable;
            const u8 *look = (const u8 *)(index * 4 + tab);
            drop = ((u32)look[0] << 26) >> 28;
            amount = ((u32)*(u16 *)look << 19) >> 25;
        }
        else
        {
            u32 tab = (u32)gDropRollTable;
            const u8 *look = (const u8 *)(index * 4 + tab);
            drop = (*(u32 *)look << 15) >> 28;
            amount = look[2] >> 1;
        }
    }
    else
    {
        u32 tab;
        roll = rand_below(4, mt19937_next());
        tab = (u32)gDropRollTable;
        entry = (const u8 *)(index * 4 + tab);
        /* DropRoll.chance */
        if (roll <= ((u32)entry[0] << 30) >> 30)
        {
            /* DropRoll.item1, amount1 */
            drop = ((u32)entry[0] << 26) >> 28;
            amount = ((u32)*(u16 *)entry << 19) >> 25;
        }
        else
        {
            /* DropRoll.item2, amount2 */
            drop = (*(u32 *)entry << 15) >> 28;
            amount = entry[2] >> 1;
        }
    }
    count = amount;
    if (drop > 7)
        amount = 0;
    if (drop != 0)
        give_reward(drop, amount, 1);
    /* from here on, drop is what the block shows */
    switch (drop)
    {
    case 0:
        drop = 0;
        break;
    case 2:
        drop = 4;
        break;
    case 4:
        items = gItemTable;
        drop = items[amount].unk1;
        break;
    case 5:
        drop = 5;
        break;
    case 3:
        drop = amount + 0xC;
        break;
    case 8:
        drop = 1;
        break;
    case 9:
        drop = 2;
        break;
    case 1:
    case 12:
        drop = 3;
        break;
    default:
        break;
    }
    packed = (count << 5) | 0x10;
    drop &= 0xF;
    return drop | packed;
}

void *memcpy(void *dst, const void *src, unsigned long n);
extern const u16 gMenuListModeCounts[];
/* Collects the ids of list `mode` that are present: modes 0 and 2 read one byte per id (gParty+0x8A
 * and +0xAA) and take ids whose byte is neither 0 nor 0xFF, mode 1 takes ids whose bit is set at
 * gParty+0xB2. Mode 0 also needs a bit of `mask` in byte 4 of the item's gItemTable entry. Writes the
 * ids to `out` unless it is NULL, pads up to the list's length with 0xFF and returns the count. */
u8 build_menu_list(u8 *out, u8 mask, u8 mode)
{
    u8 count = 0;
    u16 counts[3];
    s32 i;

    memcpy(counts, gMenuListModeCounts, sizeof(counts));
    {
        u8 *lists[3] = { gParty + 0x8A, gParty + 0xB2, gParty + 0xAA };
        u8 *end = out + counts[mode];

        for (i = 0; i < counts[mode]; i++)
        {
            if (mode == 1 ? (lists[mode][i >> 3] >> (i & 7)) & 1
                          : (lists[mode][i] != 0 && lists[mode][i] != 0xFF))
            {
                if (mode != 0 || (gItemTable[i].filler2[2] & mask))
                {
                    count++;
                    if (out != NULL)
                        *out++ = i;
                }
            }
        }
        while (out < end)
            *out++ = 0xFF;
    }
    return count;
}

/* Picks the hero who needs HP most: of the heroes who are hurt but not knocked out (0 < hp < hpMax),
   returns the one with the lower share of HP left (PARTY_LUIGI only when his is strictly lower),
   or 0xFF when neither is. */
u32 text_block_state(void)
{
    struct PartyHero *heroes;
    s32 marioPercent;
    s32 luigiScaled;
    s32 luigiPercent;

    heroes = (struct PartyHero *)gParty;
    if (heroes[PARTY_MARIO].hp == 0 || heroes[PARTY_MARIO].hp == heroes[PARTY_MARIO].hpMax)
    {
        if (heroes[PARTY_LUIGI].hp == 0 || heroes[PARTY_LUIGI].hp == heroes[PARTY_LUIGI].hpMax)
        {
            return 0xFF;
        }
        return PARTY_LUIGI;
    }
    if (heroes[PARTY_LUIGI].hp == 0 || heroes[PARTY_LUIGI].hp == heroes[PARTY_LUIGI].hpMax)
    {
        return PARTY_MARIO;
    }
    marioPercent = heroes[PARTY_MARIO].hp * 100;
    marioPercent = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(marioPercent, heroes[PARTY_MARIO].hpMax);
    heroes = (struct PartyHero *)gParty;
    luigiScaled = heroes[PARTY_LUIGI].hp * 100;
    luigiPercent = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(luigiScaled, heroes[PARTY_LUIGI].hpMax);
    return marioPercent > luigiPercent;
}

u32 text_block_busy(void)
{
    u8 **party = &gParty;
    struct PartyHero *heroes;
    struct PartyHero *luigiSide;
    s32 marioPercent;
    s32 luigiScaled;
    s32 luigiPercent;
    u16 marioBp;
    u16 marioBpMax;
    u16 marioHp;
    u32 result;

    heroes = (struct PartyHero *)*party;
    marioBp = heroes[PARTY_MARIO].bp;
    marioBpMax = heroes[PARTY_MARIO].bpMax;
    if (marioBp == marioBpMax && heroes[PARTY_LUIGI].bp == heroes[PARTY_LUIGI].bpMax)
        return 0xFF;
    marioHp = heroes[PARTY_MARIO].hp;
    if (marioHp == 0 && (heroes[PARTY_LUIGI].hp == 0 || heroes[PARTY_LUIGI].bp == heroes[PARTY_LUIGI].bpMax))
        return 0xFF;
    luigiSide = heroes;
    if (luigiSide[PARTY_LUIGI].hp == 0)
    {
        if (marioBp == marioBpMax)
            return 0xFF;
        return PARTY_MARIO;
    }
    if (luigiSide[PARTY_LUIGI].bp == luigiSide[PARTY_LUIGI].bpMax)
        return PARTY_MARIO;
    if (marioHp == 0 || marioBp == marioBpMax)
        return PARTY_LUIGI;
    marioPercent = heroes[PARTY_MARIO].bp * 100;
    marioPercent = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(marioPercent, heroes[PARTY_MARIO].bpMax);
    luigiSide = (struct PartyHero *)*party;
    luigiScaled = luigiSide[PARTY_LUIGI].bp * 100;
    luigiPercent = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(luigiScaled, luigiSide[PARTY_LUIGI].bpMax);
    if (marioPercent == 0 && luigiPercent == 0)
        result = ((struct PartyHero *)*party)[PARTY_MARIO].bpMax > ((struct PartyHero *)*party)[PARTY_LUIGI].bpMax;
    else
        result = marioPercent > luigiPercent;
    return result;
}

/* Which bro an owned item can be used on, by item kind (item[0]): 0 or 1, 0xFD or 0xFE when either
 * bro can take it, 0xFF when it is not owned or would have no effect. Case 10 picks the first bro whose
 * six base stats are not all at 999. */
u32 text_slot_status(u8 id)
{
    u8 *item = (u8 *)gItemTable + (id << 4);
    u32 result = 0xFF;
    u8 *counts;
    struct PartyHero *heroes;
    s32 i;
    u32 hp;
    u32 bp;

    counts = gParty + 0x8A;
    if (counts[id] == 0xFF || counts[id] == 0)
        return 0xFF;

    switch (item[0])
    {
    case 1:
        if (id >= 4 && id <= 7)
        {
            heroes = (struct PartyHero *)gParty;
            if ((heroes[0].hp == heroes[0].hpMax && heroes[1].hp == heroes[1].hpMax)
                || (heroes[0].hp == 0 && heroes[1].hp == 0)
                || (heroes[0].hp == heroes[0].hpMax && heroes[1].hp == 0)
                || (heroes[0].hp == 0 && heroes[1].hp == heroes[1].hpMax))
                result = 0xFF;
            else
                result = 0xFD;
        }
        else
        {
            result = text_block_state();
        }
        break;
    case 11:
        result = text_block_busy();
        break;
    case 12:
        hp = text_block_state();
        bp = text_block_busy();
        if (hp == 0xFF && bp == 0xFF)
            result = 0xFF;
        else if (hp != 0xFF)
            result = hp;
        else if (bp != 0xFF)
            result = bp;
        else
            result = 0;
        break;
    case 2:
        heroes = (struct PartyHero *)gParty;
        if (heroes[0].hp == 0)
        {
            if (heroes[1].hp == 0)
                return 0xFF;
            result = 1;
        }
        else if (heroes[1].hp == 0)
            result = 0;
        else
            result = 0xFE;
        break;
    case 3:
        for (i = 0; i < 2; i++)
        {
            struct PartyHero *hero = (struct PartyHero *)gParty;

            hero += i;
            if (hero->hp == 0)
            {
                result = i;
                break;
            }
        }
        if (i == 2)
            result = 0xFF;
        break;
    case 4:
        heroes = (struct PartyHero *)gParty;
        if (heroes[0].hp == 0 || heroes[0].hpMaxBase == 999)
        {
            if (heroes[1].hp == 0 || heroes[1].hpMaxBase == 999)
                result = 0xFF;
            else
                result = 1;
        }
        else if (heroes[1].hp == 0 || heroes[1].hpMaxBase == 999)
            result = 0;
        else
            result = heroes[0].hpMaxBase > heroes[1].hpMaxBase;
        break;
    case 5:
        heroes = (struct PartyHero *)gParty;
        if (heroes[0].hp == 0 || heroes[0].defBase == 999)
        {
            if (heroes[1].hp == 0 || heroes[1].defBase == 999)
                result = 0xFF;
            else
                result = 1;
        }
        else if (heroes[1].hp == 0 || heroes[1].defBase == 999)
            result = 0;
        else
            result = heroes[0].defBase > heroes[1].defBase;
        break;
    case 6:
        heroes = (struct PartyHero *)gParty;
        if (heroes[0].hp == 0 || heroes[0].stacheBase == 999)
        {
            if (heroes[1].hp == 0 || heroes[1].stacheBase == 999)
                result = 0xFF;
            else
                result = 1;
        }
        else if (heroes[1].hp == 0 || heroes[1].stacheBase == 999)
            result = 0;
        else
            result = heroes[0].stacheBase > heroes[1].stacheBase;
        break;
    case 7:
        heroes = (struct PartyHero *)gParty;
        if (heroes[0].hp == 0 || heroes[0].bpMaxBase == 999)
        {
            if (heroes[1].hp == 0 || heroes[1].bpMaxBase == 999)
                result = 0xFF;
            else
                result = 1;
        }
        else if (heroes[1].hp == 0 || heroes[1].bpMaxBase == 999)
            result = 0;
        else
            result = heroes[0].bpMaxBase > heroes[1].bpMaxBase;
        break;
    case 8:
        heroes = (struct PartyHero *)gParty;
        if (heroes[0].hp == 0 || heroes[0].powBase == 999)
        {
            if (heroes[1].hp == 0 || heroes[1].powBase == 999)
                result = 0xFF;
            else
                result = 1;
        }
        else if (heroes[1].hp == 0 || heroes[1].powBase == 999)
            result = 0;
        else
            result = heroes[0].powBase > heroes[1].powBase;
        break;
    case 9:
        heroes = (struct PartyHero *)gParty;
        if (heroes[0].hp == 0 || heroes[0].speedBase == 999)
        {
            if (heroes[1].hp == 0 || heroes[1].speedBase == 999)
                result = 0xFF;
            else
                result = 1;
        }
        else if (heroes[1].hp == 0 || heroes[1].speedBase == 999)
            result = 0;
        else
            result = heroes[0].speedBase > heroes[1].speedBase;
        break;
    case 10:
    {
        u32 which = 0;
        s32 stat = 0;

        for (which = 0; which <= 1; which++)
        {
            struct PartyHero *hero = &((struct PartyHero *)gParty)[which];
            u16 stats[6] = { hero->hpMaxBase, hero->defBase, hero->stacheBase,
                             hero->bpMaxBase, hero->powBase, hero->speedBase };

            for (stat = 0; stat <= 5; stat++)
                if (stats[stat] != 999)
                    break;
            if (stat != 6)
                break;
        }
        result = which;
        if (which == 2 && stat == 6)
            result = 0xFF;
        break;
    }
    }
    return result;
}

// The same, reading the current value through a pointer.
static inline s32 text_raise(u16 *p, s32 range, s32 step)
{
    s32 cur = *p;

    switch (step)
    {
    case 0xFFFD:
        cur = range >> 2;
        if (range & 3)
            cur++;
        break;
    case 0xFFFE:
        cur = range >> 1;
        if (range & 1)
            cur++;
        break;
    default:
        cur += step;
        if (range >= cur)
            break;
    case 0xFFFF:
        cur = range;
        break;
    }
    return cur;
}

struct BroStatsBlock
{
    struct BroStats bro[3];
};

#define BRO(i) (((struct BroStatsBlock *)gParty)->bro[i])

#define STAT_MAX 999

// An entry of gItemTable (16 bytes per item id).
struct ItemDef
{
    u8 kind; // enum ItemKind
    u8 filler1[7];
    u16 amount; // or ITEM_AMOUNT_QUARTER/HALF/FULL for restoring items
    u8 fillerA[6];
};

#define ITEM_TARGET_BOTH 0xFD // text_slot_set target: both bros
#define ITEM_STAT_NONE 0xFF   // text_slot_set stat: none chosen

// What an item does when used (text_slot_set).
enum ItemKind
{
    ITEM_KIND_HEAL_HP = 1,
    ITEM_KIND_REVIVE = 3,          // only on a bro with 0 HP
    ITEM_KIND_RAISE_MAX_HP = 4,
    ITEM_KIND_RAISE_DEF = 5,
    ITEM_KIND_RAISE_STACHE = 6,
    ITEM_KIND_RAISE_MAX_BP = 7,
    ITEM_KIND_RAISE_POW = 8,
    ITEM_KIND_RAISE_SPEED = 9,
    ITEM_KIND_RAISE_CHOSEN = 0xA,  // raises the stat the player picks (kind 4 + stat)
    ITEM_KIND_HEAL_BP = 11,
    ITEM_KIND_HEAL_HP_BP = 12,
};

// Uses one of item `id` on bro `target` (or both, ITEM_TARGET_BOTH): restores HP/BP,
// revives, or raises a stat (by amount, up to STAT_MAX), `stat` picking the stat for
// ITEM_KIND_RAISE_CHOSEN. Returns 1 and takes the item if it was used, 0 if not.
// Note: raising max BP clamps maxBpBase twice and never maxBp (original behaviour).
u32 text_slot_set(u8 id, u8 target, u8 stat)
{
    struct ItemDef *item = (struct ItemDef *)((u8 *)gItemTable + (id << 4));
    u8 kind;

    if (((struct ItemCounts *)gParty)->count[id] == 0xFF)
        return 0;
    if (((struct ItemCounts *)gParty)->count[id] == 0)
        return 0;

    if (item->kind == ITEM_KIND_RAISE_CHOSEN)
    {
        if (stat != ITEM_STAT_NONE)
            kind = stat + ITEM_KIND_RAISE_MAX_HP;
        else
            return 0;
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
            if (BRO(0).hp != 0 && BRO(0).maxHp > BRO(0).hp)
                BRO(0).hp = text_raise(&BRO(0).hp, BRO(0).maxHp, item->amount);
            if (BRO(1).hp == 0)
                break;
            if (BRO(1).hp == 1)
                kind = 0;
            if (!(BRO(1).maxHp > BRO(1).hp))
                break;
            BRO(1).hp = text_raise(&BRO(1).hp, BRO(1).maxHp, item->amount);
            break;
        }
        if (BRO(target).hp == 0)
            return 0;
        if (!(BRO(target).maxHp > BRO(target).hp))
            return 0;
        BRO(target).hp = text_raise(&BRO(target).hp, BRO(target).maxHp, item->amount);
        break;
    case ITEM_KIND_HEAL_BP:
        if (!(BRO(target).maxBp > BRO(target).bp))
            return 0;
        BRO(target).bp = text_raise(&BRO(target).bp, BRO(target).maxBp, item->amount);
        break;
    case ITEM_KIND_HEAL_HP_BP:
        if (BRO(target).hp == 0
            || (BRO(target).maxHp <= BRO(target).hp && BRO(target).maxBp <= BRO(target).bp))
            return 0;
        if (BRO(target).maxHp > BRO(target).hp)
            BRO(target).hp = text_raise(&BRO(target).hp, BRO(target).maxHp, item->amount);
        if (BRO(target).maxBp > BRO(target).bp)
            BRO(target).bp = text_raise(&BRO(target).bp, BRO(target).maxBp, item->amount);
        break;
    case ITEM_KIND_REVIVE:
        if (BRO(target).hp != 0)
            return 0;
        BRO(target).hp = text_raise(&BRO(target).hp, BRO(target).maxHp, item->amount);
        break;
    case ITEM_KIND_RAISE_MAX_HP:
        if (BRO(target).maxHpBase >= STAT_MAX)
            return 0;
        BRO(target).maxHpBase += item->amount;
        if (BRO(target).maxHpBase >= STAT_MAX)
            BRO(target).maxHpBase = STAT_MAX;
        BRO(target).maxHp += item->amount;
        if (BRO(target).maxHp >= STAT_MAX)
            BRO(target).maxHp = STAT_MAX;
        break;
    case ITEM_KIND_RAISE_DEF:
        if (BRO(target).defBase >= STAT_MAX)
            return 0;
        BRO(target).defBase += item->amount;
        if (BRO(target).defBase >= STAT_MAX)
            BRO(target).defBase = STAT_MAX;
        BRO(target).def += item->amount;
        if (BRO(target).def >= STAT_MAX)
            BRO(target).def = STAT_MAX;
        break;
    case ITEM_KIND_RAISE_STACHE:
        if (BRO(target).stacheBase >= STAT_MAX)
            return 0;
        BRO(target).stacheBase += item->amount;
        if (BRO(target).stacheBase >= STAT_MAX)
            BRO(target).stacheBase = STAT_MAX;
        BRO(target).stache += item->amount;
        if (BRO(target).stache >= STAT_MAX)
            BRO(target).stache = STAT_MAX;
        break;
    case ITEM_KIND_RAISE_MAX_BP:
        if (BRO(target).maxBpBase >= STAT_MAX)
            return 0;
        BRO(target).maxBpBase += item->amount;
        if (BRO(target).maxBpBase >= STAT_MAX)
            BRO(target).maxBpBase = STAT_MAX;
        BRO(target).maxBp += item->amount;
        if (BRO(target).maxBpBase >= STAT_MAX)
            BRO(target).maxBpBase = STAT_MAX;
        break;
    case ITEM_KIND_RAISE_POW:
        if (BRO(target).powBase >= STAT_MAX)
            return 0;
        BRO(target).powBase += item->amount;
        if (BRO(target).powBase >= STAT_MAX)
            BRO(target).powBase = STAT_MAX;
        BRO(target).pow += item->amount;
        if (BRO(target).pow >= STAT_MAX)
            BRO(target).pow = STAT_MAX;
        break;
    case ITEM_KIND_RAISE_SPEED:
        if (BRO(target).speedBase >= STAT_MAX)
            return 0;
        BRO(target).speedBase += item->amount;
        if (BRO(target).speedBase >= STAT_MAX)
            BRO(target).speedBase = STAT_MAX;
        BRO(target).speed += item->amount;
        if (BRO(target).speed >= STAT_MAX)
            BRO(target).speed = STAT_MAX;
        break;
    }
    ((struct ItemCounts *)gParty)->count[id]--;
    return 1;
}
