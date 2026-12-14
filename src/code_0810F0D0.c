#include "global.h"

struct ActionRecord
{
    u8 filler0[0x11];
    u8 unk11;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 display;
};

struct ActionFlagBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 bit3 : 1;
    u8 high : 4;
};

struct MarkerFlagBits
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 mid : 2;
    u8 bit7 : 1;
};

struct ActionPart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler0E4[0xEC - 0xE4];
    s16 kind;
    u8 filler0EE[0xF6 - 0xEE];
    s16 hp;             /* 0 knocks it out */
    u8 filler0F8[0x102 - 0xF8];
    s16 attack;
    s16 defense;
    u8 filler106[0x10A - 0x106];
    u16 attackScale;    /* 8.8 */
    u16 defenseScale;   /* 8.8 */
    u8 filler10E[0x11E - 0x10E];
    u16 flags11E;
    u8 filler120;
    u8 bits121_lo : 4;
    u8 bits121_mid : 3;
    u8 bits121_hi : 1;
    u8 filler122[0x124 - 0x122];
    u16 damageScale;    /* 8.8, used once by attach_marker_to_part */
    u8 filler126[0x12B - 0x126];
    u8 unk12B;          /* 1: damage x1.75 in action_factor's 0x10 path */
};

struct ActionObj
{
    u8 filler0[0x08];
    struct ActionRecord *record;
    u8 filler0C[0x10 - 0x0C];
    s32 posX;
    s32 posY;
    s32 posZ;
    s16 unk1C;
    s16 unk1E;
    u8 filler20[0x24 - 0x20];
    s16 unk24;          /* count read by action_factor's kind 4/5 scales */
    u8 filler26[0x28 - 0x26];
    struct ActionPart *part;
    struct ActionObj *owner;
    struct ActionObj *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseZ;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct ActionObj *);
    u8 filler50[0x58 - 0x50];
    void *callback58;
    void *callback5C;
    void (*handler)(struct ActionObj *);
    u8 filler64[0x6C - 0x64];
    u16 **codes;
    u8 filler70[0x75 - 0x70];
    u8 timer;
    u8 ownerFlags;
    u8 markerFlags;
    u8 filler78;
    u8 childFlags;
    u8 filler7A[0x7C - 0x7A];
    s16 motionSpeed;
    u8 filler7E[0x80 - 0x7E];
    s32 link;
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler90[0x92 - 0x90];
    u16 effectCount;
    s32 accum;
    s32 effectTimer;
    s32 variant;
    s32 scale;
    s32 display;
    s32 level;
    s16 counter;
    s16 dirX;
    s16 dirY;
    s16 steps;
    struct ActionObj *attacker;
    u16 actionCode;
    s16 damage;
    u16 unkBC;
    s16 unkBE;
    u16 unkC0;
    u8 unkC2;
    u8 fillerC3[0xC8 - 0xC3];
    u16 animMode;
    u16 unkCA;
    u8 unkCC : 7;
    u8 unkCC_7 : 1;
};

struct ActionHero
{
    u8 filler0[0x34];
    u32 unk34;
};

struct MarkerWorld
{
    u8 filler0[0xC];
    u8 unkC;            /* bit 7: two heroes */
    u8 unkD;            /* bit 0: double damage */
    u8 fillerE[0x70 - 0xE];
    struct ActionHero *hero70;
    struct ActionHero *hero74;
    u8 filler78[0x2BF - 0x78];
    u8 level2BF;        /* bits 6-7: difficulty */
    u8 koMode : 2;
    u8 koHero : 1;
    u8 filler2C0 : 5;
    u8 unk2C1;
};

extern struct MarkerWorld *gWorld;
extern const u16 gActionCodes[][18];
extern u8 *gUnk_03000FC0; /* the save block: game flags at +0x38C */

u32 mt19937_next(void);
u32 rand_below(u32 range, u32 seed);
u8 test_flag(u8 *table, u8 *tableB, u16 id);

void place_targets(struct ActionObj *obj, s32 x, s32 y, s32 z, s32 extra);
void set_motion_start(struct ActionObj *obj, s32 speed);
void sprite_set_action(struct ActionObj *obj, s32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void wait_move_then_action_15(struct ActionObj *obj);
u8 step_motion(struct ActionObj *obj);
void obj_list_remove(struct ActionObj *obj);
void sound_stop_song(u32 song);
void wait_move_then_action_8(struct ActionObj *obj);
void wait_move_then_place(struct ActionObj *obj);
struct ActionObj *obj_spawn(struct ActionPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void wait_child_then_progress(struct ActionObj *obj);
void partner_link_update(struct ActionObj *obj, struct ActionObj *partner, u32 mode);
u8 candidates_advance_progress(struct ActionObj *obj);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActionObj *owner);
void obj_release(struct ActionObj *obj);
void wait_move_then_clear(struct ActionObj *obj);
void wait_move_then_start_progress(struct ActionObj *obj);

u8 anim_dispatch(struct ActionPart *part, u32 mode, u32 arg, u32 arg2);
void sprite_objects_obj_set_mode(struct ActionObj *obj, s32 mode);
void set_cur_flags_both(s32 flags);
/* Applies a marker's hit from obj to the part it touched: scales and subtracts the damage from the
   part's hp (knocking the hero out when it runs out), picks the marker's action code, and sets
   the hit's animation and flags. */
void attach_marker_to_part(struct ActionObj *obj, struct ActionObj *marker, s32 damage, s32 column, s32 arg5, s32 arg6, s32 arg7)
{
    struct ActionPart *part = marker->part;
    struct ActionPart *obj_part;
    s32 kind;
    u16 **codes;
    u16 part_flags;

    if (part == NULL)
        return;
    kind = part->kind;
    if (kind == -2)
        ((struct MarkerFlagBits *)&obj->markerFlags)->bit4 = 1;
    if (kind == -1)
        ((struct MarkerFlagBits *)&obj->markerFlags)->bit3 = 1;
    ((struct MarkerFlagBits *)&marker->ownerFlags)->bit7 = 1;
    obj_part = obj->part;
    if (obj_part->damageScale != 0)
    {
        damage = damage * obj_part->damageScale / 0x100;
        obj_part->damageScale = 0;
    }
    if (gWorld->unkD & 1)
        damage *= 2;
    if (part->hp <= damage)
    {
        part->hp = 0;
        gWorld->koMode = 1;
        gWorld->koHero = ~part->kind;
    }
    else
    {
        part->hp -= damage;
    }
    codes = obj->codes;
    marker->actionCode = codes != NULL ? gActionCodes[gWorld->unkC >> 7][**codes * 3 + column] : 0;
    if (codes != NULL && **codes != 0)
    {
        if (kind == -1)
            set_slot_value(0x73, -1);
        if (kind == -2)
            set_slot_value(0x73, -1);
    }
    else
    {
        if (kind == -1)
            set_slot_value(0x72, -1);
        else if (kind == -2)
            set_slot_value(0x72, -1);
    }
    part_flags = part->flags11E;
    if (part->hp != 0 && obj->animMode != 0 && anim_dispatch(part, obj->animMode, obj->unkCC, obj->unkCA))
    {
        switch (obj->animMode)
        {
        case 1:
        case 2:
            if ((part_flags & obj->animMode) == 0)
                sprite_objects_obj_set_mode(marker, obj->animMode);
            break;
        case 0x100:
        case 0x200:
            sprite_objects_obj_set_mode(marker, obj->animMode);
            break;
        }
    }
    if (part_flags & 0x200)
    {
        part->flags11E &= ~0x300;
        part->bits121_mid = 0;
    }
    marker->attacker = obj;
    marker->damage = damage;
    marker->unkC2 = arg7;
    marker->unkBC = arg5;
    marker->unkBE = marker->posY / 0x100;
    marker->unkC0 = arg6;
    gWorld->unk2C1 |= 1;
    set_cur_flags_both(0x10000);
}

/* Damage of a plain attack: attack minus defense (both 8.8-scaled), times mult (8.8), at least
   2.0 for mult above 0x99, 4.0 for mult above 0x1FF and always 1.0; returned in whole points. */
static inline s32 plain_damage(struct ActionObj *obj, struct ActionObj *target, s32 mult)
{
    s32 attack = obj->part->attack;
    s32 m = mult;
    u16 attackScale = obj->part->attackScale;
    s32 defense = target->part->defense;
    u16 defenseScale = target->part->defenseScale;
    s32 damage;

    damage = attack * 0x66;
    damage = damage * attackScale / 0x100;
    damage -= defenseScale * 0x33 * defense / 0x100;
    damage = damage * m / 0x100;
    if (m > 0x99 && damage <= 0x1FF)
        damage = 0x200;
    if (m > 0x1FF && damage <= 0x3FF)
        damage = 0x400;
    if (damage <= 0x100)
        damage = 0x100;
    damage /= 0x100;
    return damage;
}

s32 action_factor(struct ActionObj *obj, struct ActionObj *target, s32 action)
{
    s32 type;
    struct ActionPart *part;

    if ((obj->ownerFlags & 6) != 2)
        return 0;
    type = action & 0x18;
    part = obj->part;
    if (type == 8)
    {
        switch (action & 0x7F)
        {
        case 8:
        {
            s32 kind = (action >> 8) & 0xF;
            s32 attack = obj->part->attack;
            u16 attackScale = obj->part->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = target->part->defenseScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch ((gWorld->level2BF >> 6) + 1)
            {
            case 1:
                factor = 0xF5;
                break;
            case 2:
                factor = 0x133;
                break;
            case 3:
                factor = 0x170;
                break;
            default:
                factor = 1;
                break;
            }
            damage = attack * 0x66;
            damage = damage * attackScale / 0x100;
            damage -= defenseScale * 0x33 * defense / 0x100;
            if (damage <= 0x1FF)
                damage = 0x200;
            switch (kind)
            {
            case 0:
                scale = 0x80;
                break;
            case 1:
                scale = 0x100;
                break;
            case 2:
                scale = 0x100;
                break;
            case 3:
                scale = 0x180;
                break;
            case 4:
                scale = 0x200;
                break;
            case 5:
                scale = 0x280;
                break;
            case 6:
                scale = 0x100;
                break;
            case 7:
                scale = 0x180;
                break;
            case 8:
                scale = 0x233;
                break;
            default:
                scale = 0x100;
                break;
            }
            scale = damage * scale / 0x100;
            scale = scale * factor / 0x10000;
            if (scale <= 0)
                scale = 1;
            return scale;
        }
        case 0x28:
        {
            s32 kind = (action >> 8) & 0xF;
            s32 attack = obj->part->attack;
            u16 attackScale = obj->part->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = target->part->defenseScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch ((gWorld->level2BF >> 6) + 1)
            {
            case 1:
                factor = 0xF5;
                break;
            case 2:
                factor = 0x133;
                break;
            case 3:
                factor = 0x170;
                break;
            default:
                factor = 1;
                break;
            }
            damage = attack * 0x66;
            damage = damage * attackScale / 0x100;
            damage -= defenseScale * 0x33 * defense / 0x100;
            if (damage <= 0x1FF)
                damage = 0x200;
            switch (kind)
            {
            case 0:
                scale = 0x80;
                break;
            case 1:
                scale = 0x80;
                break;
            case 2:
                scale = gWorld->hero70->unk34 == gWorld->hero74->unk34 ? 0x180 : 0x100;
                break;
            case 3:
                scale = gWorld->hero70->unk34 == gWorld->hero74->unk34 ? 0x280 : 0x180;
                break;
            case 4:
                scale = gWorld->hero70->unk34 == gWorld->hero74->unk34 ? 0x180 : 0x100;
                break;
            case 5:
                scale = gWorld->hero70->unk34 == gWorld->hero74->unk34 ? 0x300 : 0x200;
                break;
            case 6:
                scale = gWorld->hero70->unk34 == gWorld->hero74->unk34 ? 0x180 : 0x100;
                break;
            case 7:
                scale = gWorld->hero70->unk34 == gWorld->hero74->unk34 ? 0x400 : 0x280;
                break;
            case 8:
                scale = 0x33;
                break;
            default:
                scale = 0x100;
                break;
            }
            scale = damage * scale / 0x100;
            scale = scale * factor / 0x10000;
            if (scale <= 0)
                scale = 1;
            return scale;
        }
        case 10:
        {
            s32 kind = (action >> 8) & 0xF;
            s32 attack = obj->part->attack;
            u16 attackScale = obj->part->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = target->part->defenseScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch ((gWorld->level2BF >> 6) + 1)
            {
            case 1:
                factor = 0xCC;
                break;
            case 2:
                factor = 0x100;
                break;
            case 3:
                factor = 0x133;
                break;
            default:
                factor = 1;
                break;
            }
            damage = attack * 0x66;
            damage = damage * attackScale / 0x100;
            damage -= defenseScale * 0x33 * defense / 0x100;
            if (damage <= 0x1FF)
                damage = 0x200;
            switch (kind)
            {
            case 0:
                scale = 0x80;
                break;
            case 1:
                scale = 0x100;
                break;
            case 2:
                scale = 0x180;
                break;
            case 3:
                scale = 0x1A6;
                break;
            case 4:
                if (obj->unk24 == 0)
                    scale = 0x180;
                else if (obj->unk24 <= 2)
                    scale = 0x66;
                else if (obj->unk24 <= 4)
                    scale = 0x33;
                else if (obj->unk24 <= 6)
                    scale = 0x19;
                else
                    scale = 0xC;
                break;
            case 5:
                if (obj->unk24 == 0)
                    scale = 0x200;
                else if (obj->unk24 <= 2)
                    scale = 0x99;
                else if (obj->unk24 <= 4)
                    scale = 0x4C;
                else if (obj->unk24 <= 6)
                    scale = 0x33;
                else
                    scale = 0x19;
                break;
            default:
                scale = 0x100;
                break;
            }
            scale = damage * scale / 0x100;
            scale = scale * factor / 0x10000;
            if (scale <= 0)
                scale = 1;
            return scale;
        }
        case 12:
        {
            s32 kind = (action >> 8) & 0xF;
            s32 attack = obj->part->attack;
            u16 attackScale = obj->part->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = target->part->defenseScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch ((gWorld->level2BF >> 6) + 1)
            {
            case 1:
                factor = 0xCC;
                break;
            case 2:
                factor = 0xE6;
                break;
            case 3:
                factor = 0x100;
                break;
            default:
                factor = 1;
                break;
            }
            damage = attack * 0x66;
            damage = damage * attackScale / 0x100;
            damage -= defenseScale * 0x33 * defense / 0x100;
            if (damage <= 0x1FF)
                damage = 0x200;
            switch (kind)
            {
            case 0:
                scale = 0x80;
                break;
            case 1:
                scale = 0x80;
                break;
            case 2:
                scale = 0x40;
                break;
            case 3:
                scale = obj->variant * 0.1 * 256.0;
                break;
            case 4:
                scale = obj->variant * 0.25 * 256.0;
                break;
            case 5:
                scale = obj->variant * 0.45 * 256.0;
                break;
            default:
                scale = 0x100;
                break;
            }
            scale = damage * scale / 0x100;
            scale = scale * factor / 0x10000;
            if (scale <= 0)
                scale = 1;
            return scale;
        }
        case 9:
        {
            s32 kind = (action >> 8) & 0xF;
            s32 attack = obj->part->attack;
            u16 attackScale = obj->part->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = target->part->defenseScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch ((gWorld->level2BF >> 6) + 1)
            {
            case 1:
                factor = 0xCC;
                break;
            case 2:
                factor = 0x100;
                break;
            case 3:
                factor = 0x133;
                break;
            default:
                factor = 1;
                break;
            }
            damage = attack * 0x66;
            damage = damage * attackScale / 0x100;
            damage -= defenseScale * 0x33 * defense / 0x100;
            if (damage <= 0x1FF)
                damage = 0x200;
            kind &= 0xF;
            switch (kind)
            {
            case 0:
                scale = 0x80;
                break;
            case 1:
                scale = 0x100;
                break;
            case 2:
                scale = 0x100;
                break;
            case 3:
                scale = 0x180;
                break;
            case 4:
                scale = 0x200;
                break;
            case 5:
                scale = 0x280;
                break;
            case 6:
                scale = 0x180;
                break;
            case 7:
                scale = 0x80;
                break;
            case 8:
                scale = 0x100;
                break;
            case 9:
                scale = 0x80;
                break;
            case 10:
                scale = 0x100;
                break;
            default:
                scale = 0x100;
                break;
            }
            scale = damage * scale / 0x100;
            scale = scale * factor / 0x10000;
            if (scale <= 0)
                scale = 1;
            return scale;
        }
        case 11:
        {
            s32 kind = (action >> 8) & 0xF;
            s32 attack = obj->part->attack;
            u16 attackScale = obj->part->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = target->part->defenseScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch ((gWorld->level2BF >> 6) + 1)
            {
            case 1:
                factor = 0xF5;
                break;
            case 2:
                factor = 0x133;
                break;
            case 3:
                factor = 0x170;
                break;
            default:
                factor = 1;
                break;
            }
            damage = attack * 0x66;
            damage = damage * attackScale / 0x100;
            damage -= defenseScale * 0x33 * defense / 0x100;
            if (damage <= 0x1FF)
                damage = 0x200;
            switch (kind)
            {
            case 0:
                scale = 0x80;
                break;
            case 1:
                scale = 0x100;
                break;
            case 2:
                scale = 0x180;
                break;
            case 3:
                scale = 0x200;
                break;
            case 4:
                if (obj->unk24 == 0)
                    scale = 0x180;
                else
                    scale = 7;
                break;
            case 5:
                if (obj->unk24 == 0)
                    scale = 0x233;
                else if (obj->unk24 <= 2)
                    scale = 0x66;
                else if (obj->unk24 <= 4)
                    scale = 0x33;
                else if (obj->unk24 <= 6)
                    scale = 0x19;
                else
                    scale = 0xC;
                break;
            default:
                scale = 0x100;
                break;
            }
            scale = damage * scale / 0x100;
            scale = scale * factor / 0x10000;
            if (scale <= 0)
                scale = 1;
            return scale;
        }
        case 0x2B:
        {
            s32 kind = (action >> 8) & 0xF;
            s32 attack = obj->part->attack;
            u16 attackScale = obj->part->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = target->part->defenseScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch ((gWorld->level2BF >> 6) + 1)
            {
            case 1:
                factor = 0xF5;
                break;
            case 2:
                factor = 0x133;
                break;
            case 3:
                factor = 0x170;
                break;
            default:
                factor = 1;
                break;
            }
            damage = attack * 0x66;
            damage = damage * attackScale / 0x100;
            damage -= defenseScale * 0x33 * defense / 0x100;
            if (damage <= 0x1FF)
                damage = 0x200;
            switch (kind)
            {
            case 0:
                scale = 0x80;
                break;
            case 1:
                scale = 0x4C;
                break;
            case 2:
                scale = (rand_below(4, mt19937_next()) + 1) * 0x40;
                break;
            case 3:
                scale = (rand_below(4, mt19937_next()) + 1) * 0x40;
                break;
            default:
                scale = 0x100;
                break;
            }
            scale = damage * scale / 0x100;
            scale = scale * factor / 0x10000;
            if (scale <= 0)
                scale = 1;
            return scale;
        }
        case 13:
        {
            s32 kind = (action >> 8) & 0xF;
            s32 attack = obj->part->attack;
            u16 attackScale = obj->part->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = target->part->defenseScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch ((gWorld->level2BF >> 6) + 1)
            {
            case 1:
                factor = 0xCC;
                break;
            case 2:
                factor = 0x100;
                break;
            case 3:
                factor = 0x133;
                break;
            default:
                factor = 1;
                break;
            }
            damage = attack * 0x66;
            damage = damage * attackScale / 0x100;
            damage -= defenseScale * 0x33 * defense / 0x100;
            if (damage <= 0x1FF)
                damage = 0x200;
            switch (kind)
            {
            case 0:
                scale = 0x80;
                break;
            case 1:
                scale = 0x100;
                break;
            case 2:
                scale = 0x33;
                break;
            case 3:
                scale = 0x80;
                break;
            case 4:
                scale = 0x100;
                break;
            case 5:
                scale = 0x133;
                break;
            case 6:
                scale = 0x1C0;
                break;
            default:
                scale = 0x100;
                break;
            }
            scale = damage * scale / 0x100;
            scale = scale * factor / 0x10000;
            if (scale <= 0)
                scale = 1;
            return scale;
        }
        case 0x29:
        case 0x2A:
        case 0x2C:
        case 0x2D:
        case 0x48:
        case 0x49:
        case 0x4A:
        case 0x4B:
        case 0x4C:
        case 0x4D:
            return 1;
        }
    }
    else if (type == 0x10)
    {
        s32 mult;
        s32 attack;
        u16 attackScale;
        s32 defense;
        u16 defenseScale;
        s32 damage;

        if (part->unk12B == 1)
            mult = 0x1C0;
        else
            mult = 0;
        attack = part->attack;
        attackScale = part->attackScale;
        defense = target->part->defense;
        defenseScale = target->part->defenseScale;
        damage = attack * 0x66;
        damage = damage * attackScale / 0x100;
        damage -= defenseScale * 0x33 * defense / 0x100;
        damage /= 2;
        if (mult > 0x100)
        {
            damage *= mult;
            damage /= 0x10000;
        }
        else
            damage /= 0x100;
        if (damage <= 1)
            damage = 1;
        return damage;
    }
    else if (type == 0)
    {
        s32 mult;

        switch (action & 0x307)
        {
        case 0:
            mult = 0x99;
            break;
        case 0x100:
            mult = 0x133;
            break;
        case 0x200:
            mult = 0x24C;
            break;
        case 1:
            mult = 0x99;
            break;
        case 0x101:
            mult = 0x100;
            break;
        case 0x201:
            mult = 0x200;
            break;
        case 2:
            mult = 0x66;
            break;
        case 0x102:
            mult = ((rand_below(3, mt19937_next()) * 0.1 + 0.9) * (1 - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x204))
                    + (rand_below(3, mt19937_next()) * 0.2 + 0.8)
                          * (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x204) - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x205))
                    + (rand_below(3, mt19937_next()) * 0.25 + 0.8) * test_flag(gUnk_03000FC0 + 0x38C, 0, 0x205))
                   * 256.0;
            break;
        case 0x202:
            mult = 0x219;
            break;
        case 3:
            mult = 0x66;
            break;
        case 0x103:
            mult = ((rand_below(3, mt19937_next()) * 0.15 + 1.0) * (1 - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x204))
                    + (rand_below(3, mt19937_next()) * 0.23 + 0.9)
                          * (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x204) - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x205))
                    + (rand_below(3, mt19937_next()) * 0.3 + 0.8) * test_flag(gUnk_03000FC0 + 0x38C, 0, 0x205))
                   * 256.0;
            break;
        case 0x203:
            mult = 0x280;
            break;
        case 4:
            mult = 0x4C;
            break;
        case 0x104:
            mult = 0x126;
            break;
        case 0x204:
            mult = 0x233;
            break;
        case 5:
            mult = 0x4C;
            break;
        case 0x105:
            mult = 0x126;
            break;
        case 0x205:
            mult = 0x233;
            break;
        default:
            return 0;
        }
        return plain_damage(obj, target, mult);
    }
    return 0;
}

void wait_move_then_place_base_b(struct ActionObj *obj);
/* State: once the record's animation ends, takes the owner's timer minus one and moves to the
 * owner's part target, 0x2A px right (variant set, then wait_move_then_place_base_b; its height
 * is divided by 0x1000, not 0x100) or 0x22 px right (wait_move_then_action_15), at speed `scale`.
 * Plays action 5, sets the record's display and plays sound 0x112. */
void start_part_place(struct ActionObj *obj)
{
    struct ActionRecord *rec = obj->record;
    if (rec->flags & 8)
    {
        struct ActionPart *ownerPart = obj->owner->part;
        struct ActionRecord *record;

        obj->timer = obj->owner->timer - 1;
        if (obj->variant != 0)
        {
            place_targets(obj, ownerPart->targetX / 0x100 + 0x2A, ownerPart->targetY / 0x100,
                          ownerPart->targetZ / 0x1000, 0x100);
            obj->state = wait_move_then_place_base_b;
        }
        else
        {
            place_targets(obj, ownerPart->targetX / 0x100 + 0x22, ownerPart->targetY / 0x100,
                          ownerPart->targetZ / 0x100, 0x100);
            obj->state = wait_move_then_action_15;
        }
        set_motion_start(obj, obj->scale);
        sprite_set_action(obj, 5, 0, 0);
        record = obj->record;
        record->display = obj->display;
        set_slot_value(0x112, -1);
    }
}

/* State: once the record's animation ends, moves to the owner's part target 0x22 px right, at speed
 * obj->scale (target pixels rounded toward zero). Plays action 5, sets the record's display, plays
 * sound 0x112 and waits in wait_move_then_action_15. */
void start_part_place_b(struct ActionObj *obj)
{
    struct ActionRecord *rec = obj->record;
    if (rec->flags & 8)
    {
        struct ActionPart *part = obj->owner->part;
        s32 fixed;
        s32 placeX;
        s32 placeY;
        s32 placeZ;
        struct ActionRecord *record;

        fixed = part->targetX;
        if (fixed < 0)
            fixed += 0xFF;
        placeX = (fixed >> 8) + 0x22;
        fixed = part->targetY;
        if (fixed < 0)
            fixed += 0xFF;
        placeY = fixed >> 8;
        fixed = part->targetZ;
        if (fixed < 0)
            fixed += 0xFF;
        placeZ = fixed >> 8;
        place_targets(obj, placeX, placeY, placeZ, 0x100);
        set_motion_start(obj, obj->scale);
        sprite_set_action(obj, 5, 0, 0);
        record = obj->record;
        record->display = obj->display;
        set_slot_value(0x112, -1);
        obj->state = wait_move_then_action_15;
    }
}

/* State: once the record's animation ends, plays action 0x11 and spawns a child of kind 0x40E1
 * (0x40E0 for part kind 0x3C) on the ground under the owner, facing the way the record's bit 6
 * says. The child plays action 2, gets childFlags bit 0 and the owner's timer minus one; this
 * object then waits in wait_child_then_progress. */
void action_part_states_spawn_part_child(struct ActionObj *obj)
{
    struct ActionRecord *rec = obj->record;
    if (rec->flags & 8)
    {
        struct ActionObj *owner;
        struct ActionObj *child;
        s32 partKind;
        u32 childKind;
        s32 x;
        s32 y;

        sprite_set_action(obj, 0x11, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        owner = obj->owner;
        partKind = obj->part->kind;
        childKind = 0x40E1;
        if (partKind == 0x3C)
            childKind--;
        /* the owner's position in pixels (8.8 fixed point, rounded toward zero) */
        x = owner->posX / 0x100;
        y = owner->posY / 0x100;
        child = obj_spawn(obj->part, childKind, x, y, 0, ((u32)obj->record->unk11 << 25) >> 31, 1);
        obj->child = child;
        sprite_set_action(child, 2, 0, 0);
        ((struct ActionFlagBits *)&child->record->flags)->mode = 1;
        ((struct ActionFlagBits *)&child->childFlags)->bit0 = 1;
        child->timer = owner->timer - 1;
        obj->state = wait_child_then_progress;
    }
}

/* State: keeps linked to the owner while it stands on the ground (owner flag 0x80 clear), and runs
 * the progress window. Once it ends, spawns effect 0x216E (0x2165 for part kind 0x3C) at the child's
 * base, releases the child, stops song 0x10F, moves to the part's target at speed 0x300, plays sound
 * 0x11B and waits in wait_move_then_clear. */
void wait_child_then_place(struct ActionObj *obj)
{
    struct ActionObj *owner = obj->owner;
    if ((owner->ownerFlags & 0x80) == 0)
    {
        if (owner->posZ == 0)
            partner_link_update(obj, owner, 0xFF);
    }
    if (candidates_advance_progress(obj) == 0)
    {
        struct ActionObj *child = obj->child;
        struct ActionPart *part;
        u32 effectId;
        s32 kind;
        s32 t;
        s32 x;
        s32 y;
        s32 z;

        kind = obj->part->kind;
        effectId = 0x216E;
        if (kind == 0x3C)
            effectId -= 9;
        /* child base in pixels (8.8 fixed point, rounded toward zero) */
        x = child->baseX;
        if (x < 0)
            x += 0xFF;
        x >>= 8;
        y = child->baseY;
        if (y < 0)
            y += 0xFF;
        y >>= 8;
        z = child->baseZ;
        if (z < 0)
            z += 0xFF;
        z >>= 8;
        effect_spawn_at(effectId, x, y, z, child);
        obj_release(child);
        sound_stop_song(0x10F);
        part = obj->part;
        t = part->targetX;
        if (t < 0)
            t += 0xFF;
        x = t >> 8;
        t = part->targetY;
        if (t < 0)
            t += 0xFF;
        y = t >> 8;
        t = part->targetZ;
        if (t < 0)
            t += 0xFF;
        z = t >> 8;
        place_targets(obj, x, y, z, 0x100);
        set_motion_start(obj, 0x300);
        set_slot_value(0x11B, -1);
        obj->state = wait_move_then_clear;
    }
}

void wait_move_then_place_base(struct ActionObj *obj);
void obj_list_push_default(struct ActionObj *obj);
void link_to_slot(struct ActionObj *obj);
/* State: once the record's animation ends, takes the owner's timer minus one and moves to the
 * owner's part target, 0x2A px right (variant set, then wait_move_then_place_base) or 0x22 px
 * right (wait_move_then_start_progress), at speed `scale`. Plays action 5, sets the record's
 * display, plays sound 0x112, joins the update list and runs link_to_slot as its handler. */
void start_part_place_list(struct ActionObj *obj)
{
    struct ActionRecord *rec = obj->record;
    if (rec->flags & 8)
    {
        struct ActionPart *ownerPart = obj->owner->part;
        struct ActionRecord *record;

        obj->timer = obj->owner->timer - 1;
        if (obj->variant != 0)
        {
            place_targets(obj, ownerPart->targetX / 0x100 + 0x2A, ownerPart->targetY / 0x100,
                          ownerPart->targetZ / 0x100, 0x100);
            obj->state = wait_move_then_place_base;
        }
        else
        {
            place_targets(obj, ownerPart->targetX / 0x100 + 0x22, ownerPart->targetY / 0x100,
                          ownerPart->targetZ / 0x100, 0x100);
            obj->state = wait_move_then_start_progress;
        }
        set_motion_start(obj, obj->scale);
        sprite_set_action(obj, 5, 0, 0);
        record = obj->record;
        record->display = obj->display;
        set_slot_value(0x112, -1);
        obj_list_push_default(obj);
        obj->handler = link_to_slot;
    }
}

/* If the record's flag 8 is set, places obj on its owner's part: the move goes to the owner part's
 * target position (x shifted by 0x22), and once it has arrived the progress starts. */
void start_part_place_c(struct ActionObj *obj)
{
    struct ActionRecord *rec = obj->record;

    if (rec->flags & 8)
    {
        struct ActionPart *ownerPart = obj->owner->part;
        s32 t;
        s32 x;
        s32 y;
        s32 z;
        struct ActionRecord *record;

        t = ownerPart->targetX;
        if (t < 0)
            t += 0xFF;
        x = (t >> 8) + 0x22;
        t = ownerPart->targetY;
        if (t < 0)
            t += 0xFF;
        y = t >> 8;
        t = ownerPart->targetZ;
        if (t < 0)
            t += 0xFF;
        z = t >> 8;
        place_targets(obj, x, y, z, 0x100);
        set_motion_start(obj, obj->scale);
        sprite_set_action(obj, 5, 0, 0);
        record = obj->record;
        record->display = obj->display;
        set_slot_value(0x112, -1);
        obj->state = wait_move_then_start_progress;
    }
}

static inline void place_left_targets(struct ActionObj *obj, s32 y, s32 z)
{
    place_targets(obj, -0x20, y, z, 0x100);
}

u32 effect_from_table_obj(struct ActionObj *obj, u32 id);
void action_handler_return_minus1(struct ActionObj *obj);

/*
 * When the record's flags have 0x08 set, the object starts its offset effect: its left targets
 * go to the owner part's target Y and Z (8.8 values, rounded to whole pixels), it moves at speed
 * 0x300 with action 0xC and a timer one less than the owner's, and effect 0x1830 plays. Then it
 * plays slot 0x86 and moves to wait_move_then_place.
 */
void start_part_offset_effect(struct ActionObj *obj)
{
    struct ActionRecord *rec = obj->record;
    if (rec->flags & 8)
    {
        struct ActionPart *part = obj->owner->part;
        s32 pos;
        s32 y;
        s32 z;

        pos = part->targetY;
        if (pos < 0)
            pos += 0xFF;
        y = pos >> 8;
        pos = part->targetZ;
        if (pos < 0)
            pos += 0xFF;
        z = pos >> 8;
        place_left_targets(obj, y, z);
        set_motion_start(obj, 0x300);
        sprite_set_action(obj, 0xC, 0, 0);
        obj->timer = obj->owner->timer - 1;
        effect_from_table_obj(obj, 0x1830);
        obj->handler = action_handler_return_minus1;
        set_slot_value(0x86, -1);
        obj->state = wait_move_then_place;
    }
}

/* State: once the move off the left edge ends, leaves the update list and stops song 0x86, jumps
 * to x = 256 px (just past the right edge) at the part's target height, then walks back to the
 * part's target at speed 0x200 playing action 5, and waits in wait_move_then_action_8. */
void wait_move_then_place(struct ActionObj *obj)
{
    if (!step_motion(obj))
    {
        struct ActionPart *part;
        s32 fixed;
        s32 x;
        s32 y;
        s32 z;
        struct ActionRecord *record;

        obj_list_remove(obj);
        sound_stop_song(0x86);
        part = obj->part;
        obj->posX = 256 << 8;
        obj->baseX = 256 << 8;
        fixed = part->targetY;
        obj->posY = fixed;
        obj->baseY = fixed;
        fixed = part->targetZ;
        obj->posZ = fixed;
        obj->baseZ = fixed;
        /* the part's target in pixels (8.8 fixed point, rounded toward zero) */
        fixed = part->targetX;
        if (fixed < 0)
            fixed += 0xFF;
        x = fixed >> 8;
        fixed = part->targetY;
        if (fixed < 0)
            fixed += 0xFF;
        y = fixed >> 8;
        fixed = part->targetZ;
        if (fixed < 0)
            fixed += 0xFF;
        z = fixed >> 8;
        place_targets(obj, x, y, z, 0x100);
        set_motion_start(obj, 0x200);
        sprite_set_action(obj, 5, 0, 0);
        record = obj->record;
        record->display = obj->display;
        obj->state = wait_move_then_action_8;
    }
}
