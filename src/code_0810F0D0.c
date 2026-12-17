#include "global.h"
#include "struct/action_record.h"
#include "struct/action_obj.h"
#include "struct/action_flag_bits.h"
#include "struct/action_part.h"
#include "struct/anim_obj.h"
#include "battle/action_part_states.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "script/slot_values.h"
#include "text/text_window.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "struct/world.h"

extern struct World *gWorld;

struct MarkerFlagBits
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 mid : 2;
    u8 bit7 : 1;
};

struct ActionHero
{
    u8 filler0[0x34];
    u32 unk34;
};

extern const u16 gActionCodes[][18];
extern u8 *gUnk_03000FC0; /* the save block: game flags at +0x38C */

u32 mt19937_next(void);
u32 rand_below(u32 range, u32 seed);


u8 anim_dispatch(struct AnimObj *obj, u32 mask, s32 value, u32 extra);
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
    if (gWorld->flags.byte & 1)
        damage *= 2;
    if (part->hp <= damage)
    {
        part->hp = 0;
        gWorld->figMode2C0.bits.mode = 1;
        gWorld->figMode2C0.bits.figLead2 = ~part->kind;
    }
    else
    {
        part->hp -= damage;
    }
    codes = obj->codes;
    marker->actionCode = codes != NULL ? gActionCodes[gWorld->flagsC.byte >> 7][**codes * 3 + column] : 0;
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
    if (part->hp != 0 && obj->animMode != 0 && anim_dispatch((struct AnimObj *)part, obj->animMode, obj->unkCC, obj->unkCA))
    {
        switch (obj->animMode)
        {
        case 1:
        case 2:
            if ((part_flags & obj->animMode) == 0)
                sprite_objects_obj_set_mode((struct SpriteObj *)marker, obj->animMode);
            break;
        case 0x100:
        case 0x200:
            sprite_objects_obj_set_mode((struct SpriteObj *)marker, obj->animMode);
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
    gWorld->flags2C1.byte |= 1;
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

            switch ((gWorld->flags2BF.byte >> 6) + 1)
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

            switch ((gWorld->flags2BF.byte >> 6) + 1)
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
                scale = ((struct ActionHero *)gWorld->slots[HERO_SLOT_A])->unk34 == ((struct ActionHero *)gWorld->slots[HERO_SLOT_B])->unk34 ? 0x180 : 0x100;
                break;
            case 3:
                scale = ((struct ActionHero *)gWorld->slots[HERO_SLOT_A])->unk34 == ((struct ActionHero *)gWorld->slots[HERO_SLOT_B])->unk34 ? 0x280 : 0x180;
                break;
            case 4:
                scale = ((struct ActionHero *)gWorld->slots[HERO_SLOT_A])->unk34 == ((struct ActionHero *)gWorld->slots[HERO_SLOT_B])->unk34 ? 0x180 : 0x100;
                break;
            case 5:
                scale = ((struct ActionHero *)gWorld->slots[HERO_SLOT_A])->unk34 == ((struct ActionHero *)gWorld->slots[HERO_SLOT_B])->unk34 ? 0x300 : 0x200;
                break;
            case 6:
                scale = ((struct ActionHero *)gWorld->slots[HERO_SLOT_A])->unk34 == ((struct ActionHero *)gWorld->slots[HERO_SLOT_B])->unk34 ? 0x180 : 0x100;
                break;
            case 7:
                scale = ((struct ActionHero *)gWorld->slots[HERO_SLOT_A])->unk34 == ((struct ActionHero *)gWorld->slots[HERO_SLOT_B])->unk34 ? 0x400 : 0x280;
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

            switch ((gWorld->flags2BF.byte >> 6) + 1)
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

            switch ((gWorld->flags2BF.byte >> 6) + 1)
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

            switch ((gWorld->flags2BF.byte >> 6) + 1)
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

            switch ((gWorld->flags2BF.byte >> 6) + 1)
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

            switch ((gWorld->flags2BF.byte >> 6) + 1)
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

            switch ((gWorld->flags2BF.byte >> 6) + 1)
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

static inline void place_left_targets(struct ActionObj *obj, s32 y, s32 z)
{
    place_targets((struct Actor *)obj, -0x20, y, z, 0x100);
}
