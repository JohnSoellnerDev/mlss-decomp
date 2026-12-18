/* agbcc: -fno-builtin */
/* New-game party setup and reward grants to the party, with a small input helper. */

#include "global.h"
#include "struct/bro_stats.h"
#include "struct/party_state.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "script/party_rewards.h"
#include "system/agb_main.h"
#include "struct/sys.h"
#include "agb/libagbsyscall.h"
#include "struct/gear_row.h"
#include "globals.h"


#define PARTY ((struct PartyState *)gParty)

extern u8 *gParty;
extern const struct BroStats gPartyDefaultRecords[];


/* gRowTableC kinds of a gear bonus: 101 adds to the member's max BP, 102 to its unk1A stat. */
#define KEY_B 2

/*
 * Resets the party block for a new game: copies both members' default
 * records (0x1E halfwords each), and for each member whose id (unk32) is set
 * (bit 7 clear) takes two bytes from that id's gRowTable row and recalculates
 * the member's stats. Then clears the 8 halfwords at unk78 (and points
 * gPartySpriteRecs at them), marks every slot of the party's tables empty
 * (0xFF, unkB2 zero), flags both member ids in unkF2 and lists them first in
 * unk172.
 */
void init_party_state(void)
{
    u8 i;
    vu16 zero;

    for (i = 0; i < 2; i++)
        cpu_set(&gPartyDefaultRecords[i], &PARTY->members[i], 0x1E);
    if (!(PARTY->members[0].gear[1] & 0x80))
    {
        const struct GearRow *rowTable = gRowTable;

        PARTY->members[0].gearStat[2] = rowTable[PARTY->members[0].gear[1]].stat1;
        PARTY->members[0].gearStat[3] = rowTable[PARTY->members[0].gear[1]].stat2;
        recalc_char_stats(0);
    }
    if (!(PARTY->members[1].gear[1] & 0x80))
    {
        const struct GearRow *rowTable = gRowTable;

        PARTY->members[1].gearStat[2] = rowTable[PARTY->members[1].gear[1]].stat1;
        PARTY->members[1].gearStat[3] = rowTable[PARTY->members[1].gear[1]].stat2;
        recalc_char_stats(1);
    }

    /* fill mode (bit 24), 8 halfwords */
    zero = 0;
    cpu_set((void *)&zero, PARTY->unk78, 0x1000008);
    gPartySpriteRecs = (struct PartySpriteRec *)PARTY->unk78;
    PARTY->unk88 = 0;

    /* every table entry starts empty */
    for (i = 0; i < 0x20; i++)
        PARTY->unk8A[i] |= 0xFF;
    for (i = 0; i < 8; i++)
        PARTY->unkB2[i] = 0;
    for (i = 0; i < 8; i++)
        PARTY->unkAA[i] |= 0xFF;
    for (i = 0; i < 0x38; i++)
        PARTY->unkBA[i] |= 0xFF;
    for (i = 0; i < 0x38; i++)
        PARTY->unkF2[i] |= 0xFF;
    for (i = 0; i < 0x10; i++)
        PARTY->unk12A[i] |= 0xFF;
    for (i = 0; i < 0x38; i++)
        PARTY->unk13A[i] |= 0xFF;
    for (i = 0; i < 0x38; i++)
        PARTY->unk172[i] |= 0xFF;
    for (i = 0; i < 0x10; i++)
        PARTY->unk1AA[i] |= 0xFF;

    /* the members' own ids are flagged and listed first */
    PARTY->unkF2[PARTY->members[0].gear[1]] = 1;
    PARTY->unkF2[PARTY->members[1].gear[1]] = 1;
    PARTY->unk172[0] = PARTY->members[0].gear[1];
    PARTY->unk172[1] = PARTY->members[1].gear[1];
    set_sys24_request(0);
}

/* Grants a reward of the given kind to the party: kinds 8, 9 and 12 add to the party's money (x1, x5, x10
   of amount, capped at 9999); kinds 2, 1 and 6 put item id into the first free slot of their list and add
   amount to its count (max 9); kinds 4 and 3 add to a counter capped at 99; kind 5 sets a flag bit.
   Returns 1 if the reward was granted, 0 if it did not fit. */
u32 give_reward(u8 kind, u8 id, u8 amount)
{
    u32 result = 0;
    u8 idx;
    u8 slot;

    switch (kind)
    {
    case 8:
        PARTY->unk88 += amount;
        if (PARTY->unk88 > 9999)
        {
            PARTY->unk88 -= amount;
            break;
        }
        result = 1;
        break;
    case 9:
        PARTY->unk88 += amount * 5;
        if (PARTY->unk88 > 9999)
        {
            PARTY->unk88 = 9999;
            break;
        }
        result = 1;
        break;
    case 12:
        PARTY->unk88 += amount * 10;
        if (PARTY->unk88 > 9999)
        {
            PARTY->unk88 = 9999;
            break;
        }
        result = 1;
        break;
    case 2:
        for (idx = 0; idx < 0x2E; idx++)
        {
            slot = PARTY->unk172[idx];
            if (slot == 0xFF || slot == id)
            {
                if (slot == 0xFF)
                {
                    PARTY->unk172[idx] = id;
                    PARTY->unkF2[id] = 0;
                }
                PARTY->unkF2[id] += amount;
                if (PARTY->unkF2[id] > 9)
                    PARTY->unkF2[id] = 9;
                result = 1;
                break;
            }
        }
        break;
    case 1:
        for (idx = 0; idx < 0x2C; idx++)
        {
            slot = PARTY->unk13A[idx];
            if (slot == 0xFF || slot == id)
            {
                if (slot == 0xFF)
                {
                    PARTY->unk13A[idx] = id;
                    PARTY->unkBA[id] = 0;
                }
                PARTY->unkBA[id] += amount;
                if (PARTY->unkBA[id] > 9)
                    PARTY->unkBA[id] = 9;
                result = 1;
                break;
            }
        }
        break;
    case 6:
        for (idx = 0; idx < 7; idx++)
        {
            slot = PARTY->unk1AA[idx];
            if (slot == 0xFF || slot == id)
            {
                if (slot == 0xFF)
                {
                    PARTY->unk1AA[idx] = id;
                    PARTY->unk12A[id] = 0;
                }
                PARTY->unk12A[id] += amount;
                if (PARTY->unk12A[id] > 9)
                    PARTY->unk12A[id] = 9;
                result = 1;
                break;
            }
        }
        break;
    case 4:
        if (PARTY->unk8A[id] == 0xFF)
            PARTY->unk8A[id] = 0;
        PARTY->unk8A[id] += amount;
        if (PARTY->unk8A[id] > 99)
        {
            PARTY->unk8A[id] = 99;
            break;
        }
        result = 1;
        break;
    case 5:
        if (PARTY->unkB2[id >> 8] >> MATH_ROUTINE(u32 (*)(u32, u32), iwram_math_08199424)(id, 8))
            break;
        PARTY->unkB2[id >> 8] |= 1 << MATH_ROUTINE(u32 (*)(u32, u32), iwram_math_08199424)(id, 8);
        result = 1;
        break;
    case 3:
        if (PARTY->unkAA[id] == 0xFF)
            PARTY->unkAA[id] = 0;
        PARTY->unkAA[id] += amount;
        if (PARTY->unkAA[id] > 99)
        {
            PARTY->unkAA[id] = 99;
            break;
        }
        result = 1;
        break;
    }
    return result;
}

/* Recomputes one hero's stats from their base values plus the stat bonuses of the two worn gear rows
   (gRowTable and gRowTableC; 0xFF means none). Bonus kinds 0x64-0x67 raise max HP, max BP and the
   unk1C and unk24 stats, each capped at 999; current HP and BP are then clamped to the new maxima. */
void recalc_char_stats(u8 heroIdx)
{
    u8 bonusKind[4];
    u16 bonusAmount[4];
    s32 i;

    bonusKind[0] = gRowTable[PARTY->members[heroIdx].gear[1]].stat1;
    bonusKind[1] = gRowTable[PARTY->members[heroIdx].gear[1]].stat2;
    if (PARTY->members[heroIdx].gear[0] != 0xFF)
    {
        bonusKind[2] = gRowTableC[PARTY->members[heroIdx].gear[0]].stat1;
        bonusKind[3] = gRowTableC[PARTY->members[heroIdx].gear[0]].stat2;
    }
    else
    {
        bonusKind[2] = 0xFF;
        bonusKind[3] = 0xFF;
    }
    bonusAmount[0] = gRowTable[PARTY->members[heroIdx].gear[1]].amount1;
    bonusAmount[1] = gRowTable[PARTY->members[heroIdx].gear[1]].amount2;
    if (PARTY->members[heroIdx].gear[0] != 0xFF)
    {
        bonusAmount[2] = gRowTableC[PARTY->members[heroIdx].gear[0]].amount1;
        bonusAmount[3] = gRowTableC[PARTY->members[heroIdx].gear[0]].amount2;
    }
    else
    {
        bonusAmount[2] = 0xFF;
        bonusAmount[3] = 0xFF;
    }
    PARTY->members[heroIdx].maxHp = PARTY->members[heroIdx].maxHpBase;
    PARTY->members[heroIdx].pow = PARTY->members[heroIdx].powBase;
    PARTY->members[heroIdx].def = PARTY->members[heroIdx].defBase;
    PARTY->members[heroIdx].speed = PARTY->members[heroIdx].speedBase;
    PARTY->members[heroIdx].stache = PARTY->members[heroIdx].stacheBase;
    PARTY->members[heroIdx].maxBp = PARTY->members[heroIdx].maxBpBase;
    for (i = 0; i < 4; i++)
    {
        if (bonusKind[i] > 0x63 && bonusKind[i] != 0xFF)
        {
            switch (bonusKind[i])
            {
            case 0x64:
                PARTY->members[heroIdx].maxHp = PARTY->members[heroIdx].maxHpBase + bonusAmount[i];
                if (PARTY->members[heroIdx].maxHp > 999)
                    PARTY->members[heroIdx].maxHp = 999;
                break;
            case 0x65:
                PARTY->members[heroIdx].maxBp = PARTY->members[heroIdx].maxBpBase + bonusAmount[i];
                if (PARTY->members[heroIdx].maxBp > 999)
                    PARTY->members[heroIdx].maxBp = 999;
                break;
            case 0x66:
                PARTY->members[heroIdx].pow = PARTY->members[heroIdx].powBase + bonusAmount[i];
                if (PARTY->members[heroIdx].pow > 999)
                    PARTY->members[heroIdx].pow = 999;
                break;
            case 0x67:
                PARTY->members[heroIdx].speed = PARTY->members[heroIdx].speedBase + bonusAmount[i];
                if (PARTY->members[heroIdx].speed > 999)
                    PARTY->members[heroIdx].speed = 999;
                break;
            }
        }
    }
    if (PARTY->members[heroIdx].maxHp < PARTY->members[heroIdx].hp)
        PARTY->members[heroIdx].hp = PARTY->members[heroIdx].maxHp;
    if (PARTY->members[heroIdx].maxBp < PARTY->members[heroIdx].bp)
        PARTY->members[heroIdx].bp = PARTY->members[heroIdx].maxBp;
}

/* Clears the byte at flag when the B key bit is set in gSys.keys2A; otherwise leaves it alone. */
void clear_byte_if_sys_flag(u8 *flag)
{
    if ((gSys.keys[0].pressed & KEY_B) != 0)
    {
        *flag = 0;
    }
}
