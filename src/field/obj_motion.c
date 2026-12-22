/* Field object class: constructor, jumps and motion, sprite refresh, screen placement, contacts
 * and the step toward a goal. */

#include "global.h"
#include "struct/lo3_bits.h"
#include "struct/byte_bits.h"
#include "struct/sub_bits12.h"
#include "struct/field_data.h"
#include "struct/field_obj.h"
#include "struct/field_bits24.h"
#include "struct/sprite.h"
#include "struct/flags216_bits.h"
#include "struct/oam_node.h"
#include "struct/contact_bits.h"
#include "struct/tile.h"
#include "structs.h"
#include "field/obj_flags.h"
#include "field/obj_motion.h"
#include "gfx/sprite_parts.h"
#include "menu/menu_objects.h"
#include "scene/obj_blocks.h"
#include "scene/object_defs.h"
#include "system/agb_main.h"
#include "field/map_loader.h"
#include "field/obj_move.h"
#include "field/obj_settle_on_tiles.h"
#include "agb/libagbsyscall.h"
#include "globals.h"

struct SubBits28
{
    u8 filler0[0x28];
    u16 width : 9;
    u16 hi7 : 7;
};

struct Flags213Bits
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

struct Flags213Dirty
{
    u8 bit0 : 1;
    u8 dirty : 4;
    u8 hi3 : 3;
};

struct Flags298Bits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 f2 : 2;
    u8 f4 : 2;
    u8 f6 : 2;
};

struct Flags20EBits
{
    u8 lo3 : 3;
    u8 mid3 : 3;
    u8 hi2 : 2;
};

struct Word214Bits
{
    u32 lo3 : 3;
    u32 mid10 : 10;
    u32 f13 : 4;
    u32 hi15 : 15;
};

/* the sub sprite's state saved in its field object (obj_copy_sub_fields) so the sprite can
 * be rebuilt from it later; each comment names the Sprite field it is saved from */
struct SubSpriteSave
{
    u8 filler0[0x298];
    u8 valid : 1;  /* the fields below hold a saved state */
    u8 mirror : 1; /* 0x11 bit 6 */
    u8 lo1F : 2;   /* 0x1F bits 0-1 */
    u8 mid1F : 2;  /* 0x1F bits 2-3 */
    u8 pair12 : 2; /* 0x12 bits 1-2 */
    u8 bit12_3 : 1; /* 0x12 bit 3 */
    u8 still : 1;   /* 0x12 bit 4: the object stands still */
    u8 rest299 : 6;
    u8 filler29A;
    u8 anim;       /* 0x21: the record obj_load_record loaded */
    u8 frame;      /* 0x23 */
    u8 filler29D;
    u16 unk2A;     /* 0x2A */
    u16 unk2C;     /* 0x2C */
    u16 unk04;     /* 0x04 */
    u16 unk06;     /* 0x06 */
};

/* the word at flags20C: bits 15-17 pick the row of gMovementModeYOffsetTable */
struct Word20CBits
{
    u32 lo15 : 15;
    u32 moveMode : 3;
    u32 hi14 : 14;
};

extern const u8 gSpriteFacingTable[];

/* Constructor of a field object (0x33C bytes): installs the base class's vtable, sets the
 * default flags, ids and motion parameters, then loads entry `index` of object def `def`
 * into it unless `def` is -1. */
struct FieldObj *obj_init(struct FieldObj *obj, s32 def, u32 index)
{
    obj->klass = (struct FieldObjClass *)(struct FieldData *)gObjBaseClass;
    obj->standingOn = 0xFF;
    obj->prev.standingOn = -1;
    ((struct ByteBits *)&obj->flags.bytes.b20C)->b0 = 1;
    ((struct Flags20EBits *)&obj->flags.bytes.b20E)->mid3 = 1;
    ((struct ByteBits *)&obj->flags.bytes.b20F)->b1 = 1;
    obj->flags.bits.climbsInAir = 0;
    obj->flags.bits.unk210_1 = 1;
    obj->flags.bits.passesLedges = 1;
    obj->flags.bits.unk210_3 = 1;
    obj->flags.bits.usesUpperFloor = 1;
    ((struct Lo3Bits *)&obj->move.bytes.b2B5)->lo3 = 0;
    ((struct Lo3Bits *)&obj->move.bytes.b2B7)->rest = 0x1F;
    ((struct Lo3Bits *)&obj->flags2B8)->lo3 = 7;
    ((struct Word214Bits *)&obj->flags.bytes.b214)->lo3 = 3;
    ((struct Word214Bits *)&obj->flags.bytes.b214)->f13 = 0xE;
    ((struct Flags298Bits *)&obj->flags.bytes.b216)->bit1 = 1;
    ((struct Flags298Bits *)&obj->flags.bytes.b216)->f2 = 0;
    obj->cellX = -1;
    obj->cellY = -1;
    obj->linkIndex = -1;
    obj->animSpeed = 0x10;
    obj->icon = 0;
    obj->entrySprite = 0xFFFF;
    obj->entry = 0xFF;
    obj->savedGravity = -1;
    obj_set_motion_params(obj, 0x200, 0x200, 0x52C, 0x75);
    if (def != -1)
    {
        load_object_def(def, index, (struct DefObj *)obj);
    }
    return obj;
}

/* Unless flags216 bit 5 is set, copies the field object's sprite block with cpu_set, works out which
 * of its four tracked values changed (bit 0: tgtX/posX, bit 1: tgtY/posY, bit 2: unk3C/unk14,
 * bit 3: unk40/unk18) into flags213's dirty field, and copies the sub-object's position to unk50/unk52. */
void obj_refresh_dirty(struct FieldObj *obj)
{
    s32 dirty;

    if (!(obj->flags.bytes.b216 & 0x20))
    {
        cpu_set(obj, (u8 *)&obj->prev, 0x0400000A);
        dirty = obj->prev.posX != obj->posX;
        if (obj->prev.posY != obj->posY)
        {
            dirty |= 2;
        }
        if (obj->prev.posZ != obj->posZ)
        {
            dirty |= 4;
        }
        if (obj->prev.zOffset != obj->zOffset)
        {
            dirty |= 8;
        }
        ((struct Flags213Dirty *)&obj->flags.bytes.b213)->dirty = dirty & 0xF;
        obj->prevSpriteX = obj->sprite->x;
        obj->prevSpriteY = obj->sprite->y;
    }
}

/* Starts a jump: height is in pixels (-1: the default jump velocity, 0: none, 30: velocity 0x52C,
   otherwise the starting speed that just reaches that height at this gravity), gravity -1 takes the
   default gravity and airSpeed -1 the default air speed; the walking speed is saved for the landing. */
void motion_obj_set_move_target(struct FieldObj *obj, s32 height, s32 gravity, s32 airSpeed)
{
    s32 *pGravity;
    s16 *pSpeed;
    s32 vel;
    s32 dist;
    s32 rising;

    pGravity = &obj->gravity;
    if (gravity == -1)
    {
        *pGravity = obj->defaultGravity;
    }
    else
    {
        *pGravity = gravity;
    }
    if (height == -1)
    {
        obj->jumpSpeed = obj->speedZ = obj->defaultJumpSpeed;
    }
    else if (height == 0)
    {
        obj->jumpSpeed = obj->speedZ = 0;
    }
    else if (height == 30)
    {
        obj->jumpSpeed = obj->speedZ = 0x52C;
    }
    else
    {
        /* Add up the speeds of a fall from rest until it covers the height, then take off the
           part of the last frame that overshoots it. */
        height <<= 8;
        vel = 0;
        dist = 0;
        do
        {
            vel += obj->gravity;
            dist += vel;
        } while (dist < height);
        dist -= height;
        if (dist > 0)
        {
            dist <<= 8;
            dist /= vel;
            vel -= obj->gravity * dist / 0x100;
        }
        obj->jumpSpeed = vel;
        obj->speedZ = vel;
    }
    rising = 0;
    if (obj->speedZ > 0)
    {
        rising = 1;
    }
    ((struct Flags213Bits *)&obj->flags.bytes.b213)->bit5 = rising;
    obj->jumpFrame = 0;
    obj->jumpStartZ = obj->posZ + obj->zOffset;
    obj->jumpStartOffset = obj->zOffset;
    pSpeed = &obj->moveSpeed;
    obj->savedMoveSpeed = *pSpeed;
    if (airSpeed == -1)
    {
        *pSpeed = obj->airSpeed;
    }
    else
    {
        *pSpeed = airSpeed;
    }
}

/* Starts a jump with a given launch speed: sets gravity and jumpVelocity (-1 takes the object's
   defaults), starts velocityZ at jumpVelocity, records where the jump started, saves moveSpeed and
   switches it to airSpeed (-1: jumpMoveSpeed), and sets flags213 bit 5 while rising. */
void obj_init_motion(struct FieldObj *obj, u32 velocity, u32 gravity, s32 airSpeed)
{
    s32 *pGravity;
    s32 *pVelocity;
    s16 *pSpeed;
    s32 rising;

    pGravity = &obj->gravity;
    if (gravity == -1)
    {
        *pGravity = obj->defaultGravity;
    }
    else
    {
        *pGravity = gravity;
    }
    pVelocity = &obj->jumpSpeed;
    if (velocity == -1)
    {
        *pVelocity = obj->defaultJumpSpeed;
    }
    else
    {
        *pVelocity = velocity;
    }
    obj->speedZ = obj->jumpSpeed;
    obj->jumpFrame = 0;
    obj->jumpStartZ = obj->posZ + obj->zOffset;
    obj->jumpStartOffset = obj->zOffset;
    pSpeed = &obj->moveSpeed;
    obj->savedMoveSpeed = *pSpeed;
    if (airSpeed == -1)
    {
        *pSpeed = obj->airSpeed;
    }
    else
    {
        *pSpeed = airSpeed;
    }
    rising = 0;
    if (obj->speedZ > 0)
    {
        rising = 1;
    }
    ((struct Flags213Bits *)&obj->flags.bytes.b213)->bit5 = rising;
}

/* One frame of a jump (jumpFrame >= 0; -1 means not jumping): the height (unk18) rises by
   velocityZ and velocityZ drops by gravity. The jump ends when the height reaches the ground,
   or, with flag 0x20 set, when it is back at the height the jump started from (clamped so the
   object does not go below the ground); the move state is then reset. */
void motion_obj_step_motion(struct FieldObj *obj)
{
    s32 *frame;

    frame = &obj->jumpFrame;
    if (*frame >= 0)
    {
        obj->zOffset += obj->speedZ;
        obj->speedZ -= obj->gravity;
        if (!obj->flags.bits.airborne)
        {
            if (obj->zOffset <= 0)
            {
                obj_reset_move_state(obj);
                obj->zOffset = 0;
                return;
            }
        }
        else
        {
            if (obj->posZ + obj->zOffset <= obj->jumpStartZ)
            {
                obj_reset_move_state(obj);
                if (obj->posZ + obj->zOffset < 0)
                {
                    obj->zOffset = -obj->posZ;
                }
                return;
            }
        }
        *frame += 1;
    }
}

/* Picks the object's animation state (action) from its jump and movement:
 * 2 or 3 while jumping (rising or falling, by height against the landing level),
 * 1 while walking, and the stored value (0) when standing still. */
void obj_update_state(struct FieldObj *obj)
{
    s32 state;

    if ((obj->flags.bytes.b20C & 1) && !(obj->flags.bytes.b216 & 0x20))
    {
        if (obj->jumpFrame >= 0)
        {
            if (obj->posZ + obj->zOffset >= obj->prev.posZ + obj->prev.zOffset)
                obj->action = 2;
            else
                obj->action = 3;
        }
        else if (obj->speedX || (state = obj->speedY))
        {
            obj->action = 1;
        }
        else
        {
            obj->action = state;
        }
    }
}

void obj_create_sub(struct FieldObj *obj, const u16 *ids, const u16 *extras, void *table)
{
    struct Sprite *sub;
    u32 special;
    u32 *entry;
    u8 record;
    s32 frame;
    u32 flip;
    u8 attr;
    u32 kind;
    u16 bits;
    u32 flags;

    obj->spriteKinds = ids;
    obj->spriteExtras = extras;
    obj->spriteTable = table;
    if (((struct SubSpriteSave *)obj)->valid)
    {
        sub = create_obj_de4(0, obj->spriteKind, ((flags = obj->flags.bytes.b216) >> 1) & 1, -1, -1, -1,
                             obj->spriteExtra);
        obj->entrySprite = find_entry_code((u32)table, obj->spriteKind);
    }
    else if (obj->spriteKindIndex != 0xFF)
    {
        obj->spriteKind = ids[obj->spriteKindIndex];
        obj->spriteExtra = extras[obj->spriteExtraIndex];
        sub = create_obj_de4(0, obj->spriteKind, ((flags = obj->flags.bytes.b216) >> 1) & 1, -1, -1, -1,
                             obj->spriteExtra);
        obj->entrySprite = find_entry_code((u32)table, obj->spriteKind);
    }
    else
    {
        sub = create_obj_de4(0, 0x8006, ((flags = obj->flags.bytes.b216) >> 1) & 1, -1, -1, -1, -1);
        obj->spriteKind = 0x8006;
        obj->spriteExtra = (((sub->b1E.byte >> 4) + 1) << 12) | sub->unk1C;
    }
    special = 0;
    if ((u16)(obj->spriteKind - 0x1001) <= 1 || obj->spriteKind == 0x1028)
        special = 1;
    ((struct Flags216Bits *)obj)->bit7 = special;
    ((struct Flags216Bits *)obj)->bit6 = 0;
    entry = (u32 *)(gTableEntryRows[sub->b1E.bits.tileBank] + (sub->key16 << 2));
    ((struct Flags216Bits *)obj)->dirMode = (*entry << 1) >> 30;
    ((struct Flags216Bits *)obj)->allDirsDrawn = (*entry << 3) >> 31;
    frame = -1;
    if (((struct SubSpriteSave *)obj)->valid)
    {
        record = obj->spriteSave.anim;
        frame = obj->spriteSave.frame;
        flip = ((struct SubSpriteSave *)obj)->mirror;
    }
    else if ((((u8 *)entry)[3] & 0x60) && obj->defaultRecord <= 7)
    {
        u32 dir = obj->defaultRecord;

        ((struct Lo3Bits *)&obj->touch.bytes.b24)->lo3 = dir;
        obj->heading = obj->touch.bytes.b24 << 5;
        attr = gFrameAttrTable[(((struct Flags216Bits *)obj)->dirMode << 4) +
                               (((struct Flags216Bits *)obj)->allDirsDrawn << 3) +
                               (((u32)obj->touch.bytes.b24 << 29) >> 29)];
        record = attr & 0x7F;
        flip = attr >> 7;
    }
    else
    {
        record = obj->defaultRecord;
        flip = 0;
    }
    obj_load_record(sub, record, -1, NULL, 0);
    if (frame != -1)
        obj_load_record(sub, record, frame, NULL, 0);
    if (sub->block48 != NULL)
    {
        s32 width = read_varlen_plus1(*(void **)(sub->block48 + 1)) >> 5;

        if (width > ((struct SubBits28 *)sub)->width)
            ((struct SubBits28 *)sub)->width = width;
    }
    sub->mirror.bits.flip = flip;
    if (((struct SubSpriteSave *)obj)->valid)
    {
        bits = ((struct SubSpriteSave *)obj)->lo1F;
        sub->unk1F.bits.prio0 = bits;
        bits = ((struct SubSpriteSave *)obj)->mid1F;
        sub->unk1F.bits.prio1 = bits;
        bits = ((struct SubSpriteSave *)obj)->pair12;
        sub->flags.bits.mode = bits;
        bits = ((struct SubSpriteSave *)obj)->bit12_3;
        sub->flags.bits.animDone = bits;
        bits = ((struct SubSpriteSave *)obj)->still;
        sub->flags.bits.hold = bits;
        sub->unk2A = ((struct SubSpriteSave *)obj)->unk2A;
        sub->unk2C = ((struct SubSpriteSave *)obj)->unk2C;
        sub->unk04 = ((struct SubSpriteSave *)obj)->unk04;
        sub->scale = ((struct SubSpriteSave *)obj)->unk06;
    }
    else
    {
        sub->unk1F.bits.prio1 = 1;
        sub->unk1F.bits.prio0 = 1;
    }
    sub->animSpeed = obj->animSpeed;
    ((struct SubSpriteSave *)obj)->valid = 0;
    kind = obj->flags.bytes.b214 & 7;
    if (kind == 0 || kind == 2 || kind == 3 || kind == 5)
        sub->flags.bits.hold = 1;
    obj->sprite = sub;
    if (!(obj->flags.bytes.b212 & 0x20))
    {
        obj_load_part_shape(obj);
        ((struct ByteBits *)&obj->flags.bytes.b212)->b5 = 1;
    }
}

/* Sets flags216 bit 7 when the object's sprite id is one of the default sprites (0x1001, 0x1002,
 * 0x1028), then reloads the object's sub-sprite with that id, flags216 bit 1 and its extra value. */
void obj_update_special_flag(struct FieldObj *obj)
{
    u32 isDefault;
    u32 flags;
    u8 *pf;

    isDefault = 0;
    if ((u16)(obj->spriteKind - 0x1001) <= 1 || obj->spriteKind == 0x1028)
    {
        isDefault = 1;
    }
    pf = &obj->flags.bytes.b216;
    isDefault <<= 7;
    flags = (*pf & 0x7F) | isDefault;
    *pf = flags;
    setup_obj_10bc(obj->sprite, 0, obj->spriteKind, (flags >> 1) & 1, -1, -1, -1, obj->spriteExtra);
}

/* Reloads obj's sub-sprite animation: refreshes the sprite id (mode 0), the direction bits from the
   entry table, picks record and flip from gFrameAttrTable when they are -1, loads the record, widens
   the sub's width field to the graphics size (mode 1), then sets flip, the still bit (kinds 0, 2, 3,
   5) and unk20, requeues the sprite when flags20F bit 1 is set and reloads the part shape. */
void obj_refresh_anim_state(struct FieldObj *obj, u8 mode, s32 record, s32 flip)
{
    u32 kind;
    u8 attr;

    if (mode == 0)
    {
        obj->entrySprite = find_entry_code(
            (u32)obj->spriteTable,
            (u16)(((((u32)obj->sprite->b1E.byte << 28) >> 16) + 0x1000) | obj->sprite->key16));
        ((struct Flags216Bits *)obj)->bit6 = 0;
    }
    {
        u32 *entry = (u32 *)(gTableEntryRows[obj->sprite->b1E.bits.tileBank] + (obj->sprite->key16 << 2));

        ((struct Flags216Bits *)obj)->dirMode = (*entry << 1) >> 30;
        ((struct Flags216Bits *)obj)->allDirsDrawn = (*entry << 3) >> 31;
    }
    attr = gFrameAttrTable[(((struct Flags216Bits *)obj)->dirMode << 4) +
                           (((struct Flags216Bits *)obj)->allDirsDrawn << 3) +
                           (((u32)obj->touch.bytes.b24 << 29) >> 29)];
    if (record == -1)
        record = attr & 0x7F;
    if (flip == -1)
        flip = attr >> 7;
    obj_load_record(obj->sprite, record, mode == 1 ? -1 : 0, NULL, 0);
    if (mode == 1 && obj->sprite->block48 != NULL)
    {
        s32 width = read_varlen_plus1(*(void **)(obj->sprite->block48 + 1)) / 32;

        if (width > ((struct SubBits28 *)obj->sprite)->width)
            ((struct SubBits28 *)obj->sprite)->width = width;
    }
    obj->sprite->mirror.bits.flip = flip;
    kind = obj->flags.bytes.b214 & 7;
    if (kind == 0 || kind == 2 || kind == 3 || kind == 5)
        obj->sprite->flags.bits.hold = 1;
    obj->sprite->animSpeed = obj->animSpeed;
    if (obj->flags.bytes.b20F & 2)
    {
        u32 pair = obj->sprite->flags.bits.mode;

        obj_queue_update(obj->sprite);
        obj->sprite->flags.bits.mode = pair;
        if (mode != 0 && (obj->flags.bytes.b20E & 0x40))
            obj_alloc_entry(obj, 0xFF);
    }
    obj_load_part_shape(obj);
}

/* Saves the sub sprite's state (mirror and flag bits, animation, frame and fields) into the
 * object's SubSpriteSave at 0x298 and marks the save valid, so the sprite can be rebuilt later. */
void obj_copy_sub_fields(struct FieldObj *obj)
{
    struct SubSpriteSave *save;
    u32 bits;

    save = (struct SubSpriteSave *)obj;
    bits = obj->sprite->mirror.bits.flip;
    save->mirror = bits;
    bits = obj->sprite->unk1F.bits.prio0;
    save->lo1F = bits;
    bits = obj->sprite->unk1F.bits.prio1;
    save->mid1F = bits;
    bits = obj->sprite->flags.bits.mode;
    save->pair12 = bits;
    bits = obj->sprite->flags.bits.animDone;
    save->bit12_3 = bits;
    bits = obj->sprite->flags.bits.hold;
    save->still = bits;
    save->anim = obj->sprite->anim;
    save->frame = obj->sprite->frame;
    save->unk2A = obj->sprite->unk2A;
    save->unk2C = obj->sprite->unk2C;
    save->unk04 = obj->sprite->unk04;
    save->unk06 = obj->sprite->scale;
    save->valid = 1;
}

#define FIELD_FLAG216_NO_UPDATE 0x20 /* obj_update_state and obj_refresh_motion_state skip it */
#define FIELD_FLAG216_FACING_MODE 0xC

/*
 * Keeps a field object's animation in step with how it moves: picks its facing from its angle,
 * reloads the animation (through the vtable, keeping the sub's pair12 bits) when the facing or
 * the move state changed or `force` is set, and tells the sprite whether the object stands still.
 * Only for objects whose flags20C bit 0 and flags20F bit 1 are both set (mask 0x02000001).
 */
void obj_refresh_motion_state(struct FieldObj *obj, u32 force)
{
    s32 reload;
    s32 still;
    u32 savedPair;
    u32 dir;
    u32 facing;
    u32 flags216;
    u32 facingMode;
    struct FieldData *vt;
    u8 *facingTable;

    if ((*(u32 *)((u8 *)obj + 0x20C) & (u32)gDispCntHiShadow) == (u32)gDispCntHiShadow)
    {
        flags216 = obj->flags.bytes.b216;
        if (!(flags216 & FIELD_FLAG216_NO_UPDATE))
        {
            if ((((u32)obj->flags.bytes.b214 << 29) >> 29) > 2)
            {
                /* 16 directions from the angle's high nibble; the second half of the table is
                   for every facing mode but 4 */
                facingTable = (u8 *)gSpriteFacingTable;
                dir = obj->heading >> 4;
                facingMode = FIELD_FLAG216_FACING_MODE;
                facingMode &= flags216;
                if (facingMode != 4)
                {
                    dir += 0x10;
                }
                facing = facingTable[dir];
                ((struct Lo3Bits *)&obj->touch.bytes.b24)->lo3 = facing;
            }
            reload = force;
            still = 0;
            switch ((((u32)obj->flags.bytes.b214 << 29) >> 29))
            {
            case 0:
            case 1:
            case 4:
                if (((u32)(obj->touch.bytes.b24) << 29) != ((u32)(obj->prev.touch.bytes.b24) << 29))
                {
                    reload = 1;
                }
                if ((obj->flags.bytes.b214 & 7) == 0)
                {
                    still = 1;
                }
                break;
            case 2:
            case 3:
            case 5:
                /* action is the move state obj_update_state picks; unk2C the one last shown */
                if (((s16)obj->action) != obj->prev.action)
                {
                    reload = 1;
                }
                else if (((u32)(obj->touch.bytes.b24) << 29) != ((u32)(obj->prev.touch.bytes.b24) << 29))
                {
                    reload = 1;
                }
                if (obj->speedX == 0 && obj->speedY == 0)
                {
                    still = 1;
                }
                else if ((obj->flags.bytes.b214 & 7) == 5)
                {
                    still = 1;
                }
                break;
            }
            if (reload != 0)
            {
                savedPair = obj->sprite->flags.bits.mode;
                vt = ((struct FieldData *)obj->klass);
                vt->callback((u8 *)obj + vt->unk38, 1);
                obj->sprite->flags.bits.mode = savedPair;
            }
            obj->sprite->flags.bits.hold = still;
        }
    }
}

/* Points the field object's sub sprite at the record for its facing: with a facing mode in
 * flags216 (bits 2-3: directions, bit 4: every direction drawn, as in decode_coord_mode) the
 * record and flip come from gFrameAttrTable for the facing in unk24 bits 0-2, else the sub keeps
 * its record, unflipped. Reloads the record when it or the flip changed, or when `force` is set. */
void obj_sync_sub_state(struct FieldObj *obj, u8 force)
{
    u32 flags;
    u8 record;
    u32 flip;
    u8 attr;

    flags = obj->flags.bytes.b216;
    if (!(flags & FIELD_FLAG216_FACING_MODE))
    {
        record = obj->sprite->anim;
        flip = 0;
    }
    else
    {
        /* [dirMode][allDirsDrawn][facing] */
        attr = gFrameAttrTable[(((flags << 28) >> 30) << 4) + (((flags << 27) >> 31) << 3) +
                               (((u32)obj->touch.bytes.b24 << 29) >> 29)];
        record = attr & 0x7F;
        flip = attr >> 7;
    }
    if (obj->sprite->anim != record || obj->sprite->mirror.bits.flip != flip || force != 0)
    {
        obj_load_record(obj->sprite, record, 0, NULL, 0);
        obj->sprite->mirror.bits.flip = flip;
    }
}

extern const s8 gMovementModeYOffsetTable[];

/* Places an object on screen from its world position minus the camera (camX, camY), with a y offset
   for its movement mode, and puts that position and depth on its sub. An object linked to another
   (linkIndex) takes its height from that object. An object still in view is queued for the sub update
   while its sub is linked; one out of view is unlinked from its sub (and its slot marked). */
void obj_update_screen_pos(struct FieldObj *obj, s16 camX, s16 camY, struct FieldObj **objs)
{
    s16 subX;
    s16 subY;
    struct FieldObj *linked;
    u32 pair;
    u8 unlinked;

    if (obj->spriteKindIndex == 0xFF)
        return;
    obj->screenX = obj->posX / 256 - camX;
    obj->screenY = (obj->posY - obj->posZ) / 256 - camY -
                   gMovementModeYOffsetTable[((struct Word20CBits *)&obj->flags.bytes.b20C)->moveMode];
    subX = obj->screenX + obj->spriteOfsX;
    subY = obj->screenY - obj->zOffset / 256 +
           gMovementModeYOffsetTable[((struct Word20CBits *)&obj->flags.bytes.b20C)->moveMode] +
           (s16)(obj->spriteOfsY + 1);
    obj->sprite->x = subX;
    obj->sprite->y = subY;
    obj->sprite->unkE =
        (((struct Word214Bits *)&obj->flags.bytes.b214)->f13 << 12) | (0x800 - obj->posY / 256);
    if ((u32)((struct Word20CBits *)&obj->flags.bytes.b20C)->moveMode <= 2)
    {
        linked = obj->linkIndex >= 0 ? objs[obj->linkIndex] : NULL;
        if (linked != NULL)
            obj->screenZ = (linked->zOffset - (obj->posZ - linked->posZ) + linked->boxHeight) / 256;
        else
            obj->screenZ = 0;
    }
    else
    {
        obj->screenZ = 0;
    }

    if ((obj->flags.bytes.b20E & 0x38) == 0x38 && (obj->u.bro.contact.byte & 4))
        return;
    if (!(obj->flags.bytes.b211 & 1))
    {
        if (subX < -16 - obj->spriteWidth || subX > obj->spriteWidth + 0x100 ||
            subY > obj->spriteHeight + 0xD0 ||
            (obj->screenY > subY && obj->screenY < -16 - obj->spriteHeight))
            goto offscreen;
    }
    ((struct Flags216Bits *)obj)->bit5 = 0;
    if (obj->flags.bytes.b20F & 2)
    {
        if (obj->sprite->flags.bits.refresh)
        {
            ((struct ByteBits *)&obj->flags.bytes.b217)->b0 = 1;
            pair = obj->sprite->flags.bits.mode;
            obj_queue_update(obj->sprite);
            obj->sprite->flags.bits.mode = pair;
            if (obj->entry != 0xFF)
                menu_entry_mark_1(obj->spriteTable, obj->entry);
        }
    }
    return;

offscreen:
    ((struct Flags216Bits *)obj)->bit5 = (((u32)obj->flags.bytes.b20E << 29) >> 31) ^ 1;
    if (obj->flags.bytes.b20F & 2)
    {
        if ((unlinked = obj->sprite->flags.byte & 0x20) == 0)
        {
            if (obj->entry != 0xFF)
                menu_entry_mark_2(obj->spriteTable, obj->entry);
            obj->icon = unlinked;
            unlink_d54(obj->sprite);
        }
    }
}

struct PartShapeSrc
{
    u8 filler0[0x16];
    u16 row16;
    u8 filler18[0x1E - 0x18];
    u8 table1E : 4;
    u8 unk1E_4 : 4;
    u8 prio1F_0 : 2; /* the two OAM priority limits of a group's shape */
    u8 prio1F_2 : 2;
    u8 unk1F_4 : 4;
    u8 filler20[0x34 - 0x20];
    u32 *affine34; /* [2]: affine slot + 1 */
};

/* An overhead icon: offset from the object's screen position and its OAM attributes. */
struct OamTemplate
{
    s8 dx;
    u8 dy; /* signed, read as (s8) */
    u16 attr0;
    u16 attr1;
    u16 attr2;
};

extern const struct OamTemplate gOamEntryTemplateTable[];

extern const u8 *const gTablePartRows[];

/* FieldObj.unk25: the sides obj_step_toward_goal found blocked (1, 2, 4, 8). */
struct MoveBits25
{
    u8 b0 : 1;
    u8 contactLow : 1; /* bit 1: touches an object whose flags20E & 0x38 is clear (obj_resolve_contacts) */
    u8 contact : 1;    /* bit 2: touches another object */
    u8 sides : 4;
    u8 b7 : 1;
};

/* The height of the object's base: posZ, plus posZB when it is raised or sinking below a target that is
 * too */
static inline s32 contact_base_z(struct FieldObj *obj)
{
    s32 z = obj->posZ;

    if (obj->zOffset > 0 || (obj->zOffset < 0 && obj->prev.zOffset < 0))
        z += obj->zOffset;
    return z;
}

extern u8 gFieldObjFlagMask[];

void obj_update_cell_levels(struct FieldObj *obj)
{
    u16 w;
    s32 d;
    s32 px;
    s32 py;
    s32 x;
    s32 y;
    s32 i;
    s32 end;
    s32 yEnd;
    s32 hi;
    s32 lo;
    s32 v;
    u8 *tile;

    if ((*(u32 *)&obj->flags.bytes.b20C & (u32)gFieldObjFlagMask) != (u32)gFieldObjFlagMask)
        return;
    if (obj->flags.bytes.b216 & 0x20)
        return;
    if (!(obj->flags.bytes.b217 & 1) && obj->posX == obj->prev.posX && obj->posY == obj->prev.posY &&
        obj->posZ == obj->prev.posZ && obj->zOffset == obj->prev.zOffset)
        return;

    w = obj->tileBoxWidth >> 8;
    d = obj->tileBoxDepth >> 8;
    if (obj->flags.bits.unk210_7)
    {
        px = obj->posX / 0x100;
        py = obj->posY / 0x100;
        end = (px + ((w >> 1) - 1)) / 16;
        yEnd = (py - d) / 16;
        for (y = py / 16; y >= yEnd; y--)
        {
            for (x = (px - (w >> 1)) / 16; x <= end; x++)
            {
                tile = (u8 *)tile_ptr_at(obj->map, x, y);
                if (tile[3] & 0x10)
                {
                    obj->sprite->unk1F.bits.prio0 = obj->sprite->unk1F.bits.prio1 = obj->iconPriority =
                        (obj->touch.bytes.b26 & 2) ? (*(u32 *)tile << 4) >> 30 : (*(u32 *)tile << 6) >> 30;
                    return;
                }
            }
        }
    }

    if (obj->cellX >= 0)
    {
        x = obj->cellX;
        y = obj->cellY;
    }
    else
    {
        x = obj->posX;
        y = obj->posY;
    }
    x /= 0x1000;
    y /= 0x1000;
    tile = (u8 *)tile_ptr_at(obj->map, x, y);
    if (obj->touch.bytes.b26 & 2)
    {
        hi = (*(u32 *)tile << 4) >> 30;
        lo = hi;
        obj->iconPriority = hi;
    }
    else
    {
        hi = (*(u32 *)tile << 6) >> 30;
        lo = hi;
        i = (obj->posX - ((w >> 1) << 8)) / 0x1000;
        end = (obj->posX + (((w >> 1) - 1) << 8)) / 0x1000;
        for (; i <= end; i++)
        {
            tile = (u8 *)tile_ptr_at(obj->map, i, y);
            if (!(tile[2] & 0xF0) && (*(u32 *)tile << 6) >> 30 > lo)
            {
                hi = (*(u32 *)tile << 6) >> 30;
                lo = hi;
                x = i;
                if (tile[3] & 0x10)
                    break;
            }
        }
        obj->iconPriority = hi;
        y = obj->posY / 0x1000;
        end = (obj->posY - obj->zOffset) / 0x1000 - 1;
        for (;;)
        {
            y--;
            tile = (u8 *)tile_ptr_at(obj->map, x, y);
            v = (*(u32 *)tile << 6) >> 30;
            if (lo > v)
                lo = v;
            if (y <= end)
                break;
            if (hi > v)
                hi = v;
        }
    }
    obj->sprite->unk1F.bits.prio0 = lo > 0 ? lo : 2;
    obj->sprite->unk1F.bits.prio1 = hi > 0 ? hi : 2;
    if (obj->iconPriority < obj->sprite->unk1F.bits.prio1)
        obj->iconPriority = obj->sprite->unk1F.bits.prio1;
    ((struct Bit0Byte *)&obj->flags.bytes.b217)->bit0 = 0;
}

/*
 * Writes the OAM entry of an object's status icon (its icon23D kind: 1-3 for a height band, 4-6 for the
 * same bands in the other colour, 7 and 8 for the two special icons) at its screen position, if the
 * icon is on screen, and returns the next free OAM entry. The icon takes its priority from the shape of
 * the object it touches, if any.
 */
struct OamNode *obj_emit_entry(struct FieldObj *obj, struct OamNode *oam, struct FieldObj **list)
{
    u32 flags;
    s16 rise;
    s16 x;
    s16 y;
    struct PartShapeSrc *shape;
    s32 prio;

    flags = *(u32 *)&obj->flags.bytes.b20C;
    if ((flags & (u32)gDispCntHiShadow) != (u32)gDispCntHiShadow || (obj->flags.bytes.b216 & 0x20))
        return oam;

    if ((flags & 0x38000) && (obj->flags.bytes.b20F & 4) &&
        (((obj->flags.bytes.b212 & 0x40) && obj->zOffset >= 0) ||
         (obj->zOffset > 0 && (((flags << 14) >> 29) > 2 || (s8)((u8)obj->standingOn) == -1))))
    {
        switch ((*(u32 *)&obj->flags.bytes.b20C << 14) >> 29)
        {
        case 1:
        case 2:
            rise = obj->zOffset / 0x100 - obj->screenZ;
            if (rise <= 10)
                obj->icon = 1;
            else if (rise <= 20)
                obj->icon = 2;
            else
                obj->icon = 3;
            if ((*(u32 *)&obj->flags.bytes.b20C & 0x38000) == 0x10000)
                obj->icon += 3;
            break;
        case 3:
            obj->icon = 7;
            break;
        case 4:
            obj->icon = 8;
            break;
        }
    }
    else
    {
        obj->icon = 0;
    }

    if (obj->icon != 0)
    {
        x = (gOamEntryTemplateTable[obj->icon - 1].dx + obj->screenX);
        y = (obj->screenY - obj->screenZ + (s8)gOamEntryTemplateTable[obj->icon - 1].dy);
        if (x >= -16 && x <= 256 && y >= -16 && y <= 0xB0)
        {
            if (obj->linkIndex >= 0)
                shape = (struct PartShapeSrc *)list[obj->linkIndex]->sprite;
            else
                shape = NULL;
            prio = obj->iconPriority;
            if (shape != NULL)
            {
                if (prio > shape->prio1F_0)
                    prio = shape->prio1F_0;
                if (prio > shape->prio1F_2)
                    prio = shape->prio1F_2;
                oam->key = shape->affine34[2] - 1;
            }
            else
            {
                oam->key = (prio << 30) | 0x3FFFC000;
            }
            oam->attr0 = gOamEntryTemplateTable[obj->icon - 1].attr0 | (y & 0xFF);
            oam->attr1 = gOamEntryTemplateTable[obj->icon - 1].attr1 | (x & 0x1FF);
            oam->attr2 = (prio << 10) | 0xF000 | gOamEntryTemplateTable[obj->icon - 1].attr2;
            oam->attr3 = 0;
            oam = oam->next;
        }
    }
    return oam;
}

/*
 * Loads the object's two collision boxes from its row in gTablePartRows: 7 bytes
 * of packed 5- and 6-bit fields giving sizes in pixels, stored here as 8.8 fixed
 * point. Without a table, both boxes default to 16 x 32 x 8 px. The inner box is
 * the second box shrunk by 8 px in X and 2 px in Y unless flags20E & 0x38 is set.
 * (The sign extension of partOff270 tests the already scaled value, so it never
 * fires.)
 */
void obj_load_part_shape(struct FieldObj *obj)
{
    const u8 *row = gTablePartRows[obj->sprite->b1E.bits.tileBank];

    if (row != NULL)
    {
        row += obj->sprite->key16 * 7;
        obj->boxWidth = ((((row[0] >> 3) << 1) & 0x3F) + 2) * 0x100;
        obj->boxHeight = ((((row[0] << 3) | (row[1] >> 5)) & 0x3F) + 1) * 0x100;
        obj->boxDepth = ((((row[1] << 1) | (row[2] >> 7)) & 0x3F) + 1) * 0x100;
        obj->tileBoxWidth = ((((row[2] >> 2) << 1) & 0x3F) + 2) * 0x100;
        obj->tileBoxHeight = ((((row[2] << 4) | (row[3] >> 4)) & 0x3F) + 1) * 0x100;
        obj->tileBoxDepth = ((((row[3] << 2) | (row[4] >> 6)) & 0x3F) + 1) * 0x100;
        obj->boxOfsY = (row[4] & 0x3F) * 0x100;
        obj->spriteWidth = (((row[5] >> 3) << 1) & 0x3F) + 2;
        obj->spriteHeight = (((row[5] << 3) | (row[6] >> 5)) & 0x3F) + 1;
        if (obj->boxOfsY & 0x20)
            obj->boxOfsY |= 0xC0;
    }
    else
    {
        obj->boxWidth = 16 << 8;
        obj->boxHeight = 32 << 8;
        obj->boxDepth = 8 << 8;
        obj->tileBoxWidth = 16 << 8;
        obj->tileBoxHeight = 32 << 8;
        obj->tileBoxDepth = 8 << 8;
        obj->boxOfsY = 0;
        obj->spriteWidth = 16;
        obj->spriteHeight = 32;
    }
    obj->floorBoxWidth = obj->tileBoxWidth;
    obj->floorBoxDepth = obj->tileBoxDepth;
    if (!(obj->flags.bytes.b20E & 0x38))
    {
        obj->floorBoxWidth = obj->tileBoxWidth - (8 << 8);
        obj->floorBoxDepth = obj->tileBoxDepth - (2 << 8);
    }
}

/* Sets the size (8.8 fixed point) of the contact object's first box (boxNo 0) or its second. A nonzero width,
 * depth or height is in pixels; zero takes the size from the object's part shape row, or from the 16 x 32 x 8 px
 * default when the object has no table. */
void obj_set_part_sizes(struct FieldObj *obj, u32 boxNo, u8 width, u8 depth, u8 height)
{
    const u8 *sizeRow = gTablePartRows[obj->sprite->b1E.bits.tileBank];

    if (sizeRow != NULL)
    {
        sizeRow += obj->sprite->key16 * 7;
        if (boxNo == 0)
        {
            obj->boxWidth = width ? width << 8 : ((((sizeRow[0] >> 3) << 1) & 0x3F) + 2) * 0x100;
            obj->boxHeight =
                height ? height << 8 : ((((sizeRow[0] << 3) | (sizeRow[1] >> 5)) & 0x3F) + 1) * 0x100;
            obj->boxDepth =
                depth ? depth << 8 : ((((sizeRow[1] << 1) | (sizeRow[2] >> 7)) & 0x3F) + 1) * 0x100;
        }
        else
        {
            obj->tileBoxWidth = width ? width << 8 : ((((sizeRow[2] >> 2) << 1) & 0x3F) + 2) * 0x100;
            obj->tileBoxHeight =
                height ? height << 8 : ((((sizeRow[2] << 4) | (sizeRow[3] >> 4)) & 0x3F) + 1) * 0x100;
            obj->tileBoxDepth =
                depth ? depth << 8 : ((((sizeRow[3] << 2) | (sizeRow[4] >> 6)) & 0x3F) + 1) * 0x100;
        }
    }
    else
    {
        if (boxNo == 0)
        {
            obj->boxWidth = width ? width << 8 : 16 << 8;
            obj->boxHeight = height ? height << 8 : 32 << 8;
            obj->boxDepth = depth ? depth << 8 : 8 << 8;
        }
        else
        {
            obj->tileBoxWidth = width ? width << 8 : 16 << 8;
            obj->tileBoxHeight = height ? height << 8 : 32 << 8;
            obj->tileBoxDepth = depth ? depth << 8 : 8 << 8;
        }
    }
}

/*
 * Carries an object along with the platform it stands on (list[obj->listIndex29]): when the
 * object is enabled, may ride (flags20D & 0x40), is not rising and is no higher than its target
 * height, it moves by the platform's offset from its target position and is set on the
 * platform's top. If their collision boxes then overlap in X and Y and the object has no link
 * yet, the platform becomes its link (link1) and counter25C is set to -1.
 */
void obj_try_ride_platform(struct FieldObj *obj, struct FieldObj **list)
{
    struct FieldObj *platform;
    s32 objLeft;
    s32 platformLeft;
    s32 overlap;
    s32 objY;
    s32 platformY;
    u16 objWidth;
    u16 platformWidth;
    u16 objDepth;
    u16 platformDepth;

    if (!(obj->flags.bytes.b20C & 1))
        return;
    if (obj->flags.bytes.b216 & 0x20)
        return;
    if (obj->prev.standingOn == -1)
        return;
    if (!(obj->flags.bytes.b20D & 0x40))
        return;
    if (obj->jumpFrame > 0)
        return;
    if (obj->posZ + obj->zOffset > obj->prev.posZ + obj->prev.zOffset)
        return;
    if (obj->speedZ > 0)
        return;

    platform = list[obj->prev.standingOn];
    if (!(platform->flags.bytes.b20C & 1))
        return;

    obj->posX += platform->posX - platform->prev.posX;
    obj->posY += platform->posY - platform->prev.posY;
    obj->posZ = platform->posZ;
    obj->zOffset = platform->zOffset + platform->boxHeight;

    objWidth = obj->boxWidth;
    platformWidth = platform->boxWidth;
    objLeft = obj->posX - (objWidth >> 1);
    platformLeft = platform->posX - (platformWidth >> 1);
    if (platformLeft < objLeft)
        overlap = platformLeft + platformWidth - objLeft;
    else
        overlap = objLeft + objWidth - platformLeft;
    if (overlap <= 0)
        return;

    objDepth = obj->boxDepth;
    platformDepth = platform->boxDepth;
    objY = obj->posY + obj->boxOfsY;
    platformY = platform->posY + platform->boxOfsY;
    if (platformY > objY)
        overlap = objY - (platformY - platformDepth);
    else
        overlap = platformY - (objY - objDepth);
    if (overlap <= 0)
        return;

    if ((s8)((u8)obj->standingOn) == -1)
    {
        obj->standingOn = obj->prev.standingOn;
        obj->jumpFrame = -1;
    }
}

void obj_resolve_contacts(struct FieldObj *obj, struct FieldObj **list, u32 count, u8 flag)
{
    struct FieldObj *other;
    s32 objLeft;
    s32 objPosY;
    s32 objTopZ;
    s32 remain;
    if (!(obj->flags.bytes.b20C & 1))
    {
        return;
    }
    if (obj->flags.bytes.b216 & 0x20)
    {
        return;
    }
    if (!(((struct ContactBits *)obj)->blockedLow | ((struct ContactBits *)obj)->blocked))
    {
        return;
    }
    objLeft = obj->posX - (obj->boxWidth >> 1);
    objPosY = obj->posY;
    objTopZ = obj->posZ;
    if ((obj->zOffset > 0) || ((obj->zOffset < 0) && (obj->prev.zOffset < 0)))
    {
        objTopZ += obj->zOffset;
    }
    if (obj->flags.bytes.b20D & 1)
    {
        remain = count;
    }
    else
    {
        remain = 2;
    }
    for (; remain != 0; remain--, list++)
    {
        other = *list;
        if (((((obj->index != other->index) && ((flag == 0) || (other->flags.bytes.b210 & 0x20))) &&
              (other->flags.bytes.b20C & 1)) &&
             ((!(other->flags.bytes.b216 & 0x20)) || (other->index == obj->prev.standingOn))) &&
            (other->prev.standingOn != obj->index))
        {
            u8 touch;
            u16 otherW;
            u16 otherH;
            u16 objW;
            u16 objH;
            u32 sideOther;
            u32 kind;
            u32 kindOther;
            u8 ctact;
            u32 side;
            u32 dir;
            s32 otherLeft;
            s32 otherTopZ;
            s32 objY;
            s32 otherY;
            s32 objCoord; /* first the Y of the box (posY + partOff270), later tgtZ + tgtZB */
            s32 ov;
            s32 ovZ;
            s32 tgtX;
            s32 otherTgtX;
            s32 otherTgtY;
            s32 objPart;
            s32 otherPart;
            s32 v;
            if (!(other->flags.bytes.b20E & 0x38))
            {
                ctact = ((struct ContactBits *)obj)->blockedLow & ((struct ContactBits *)other)->pushes;
                touch = ((struct ContactBits *)other)->blocked & ((struct ContactBits *)obj)->pushesLow;
            }
            else
            {
                ctact = ((struct ContactBits *)obj)->blocked & ((struct ContactBits *)other)->pushes;
                touch = ((struct ContactBits *)other)->blocked & ((struct ContactBits *)obj)->pushes;
            }
            if (!ctact)
            {
                continue;
            }
            otherW = other->boxWidth;
            otherLeft = other->posX - (otherW >> 1);
            objW = obj->boxWidth;
            if (otherLeft < objLeft)
            {
                ov = (otherLeft + otherW) - objLeft;
            }
            else
            {
                ov = (objLeft + objW) - otherLeft;
            }
            if (ov <= 0)
            {
                break;
            }
            otherPart = other->boxOfsY;
            otherH = other->boxDepth;
            otherY = other->posY + otherPart;
            objPart = obj->boxOfsY;
            objH = obj->boxDepth;
            objCoord = objPosY + objPart;
            if (otherY > objCoord)
            {
                ov = objCoord - (otherY - otherH);
            }
            else
            {
                ov = otherY - (objCoord - objH);
            }
            if (ov <= 0)
            {
                break;
            }
            ovZ = objTopZ;
            otherTopZ = contact_base_z(other);
            if (otherTopZ <= ovZ)
            {
                ovZ = (otherTopZ + other->boxHeight) - ovZ;
            }
            else
            {
                ovZ = (ovZ + obj->boxHeight) - otherTopZ;
            }
            if (ovZ < 0)
            {
                break;
            }
            side = 0;
            sideOther = 0;
            kind = 0;
            kindOther = 0;
            if (obj->prev.standingOn == other->index)
            {
                kind = 2;
                kindOther = 1;
            }
            else
            {
                objCoord = obj->prev.posZ + obj->prev.zOffset;
                if ((objCoord + obj->boxHeight) <= otherTopZ)
                {
                    kind = 1;
                    kindOther = 2;
                }
                else if (objCoord >= (otherTopZ + other->boxHeight))
                {
                    kind = 2;
                    kindOther = 1;
                }
            }
            if (kind == 2)
            {
                if (obj->prev.standingOn != other->index)
                {
                    obj->zOffset = (obj->zOffset + ovZ) & 0xFFFFFF00;
                }
                obj->linkIndex = other->index;
                obj->standingOn = other->index;
                if (obj->move.bytes.b2B5 & 8)
                {
                    obj_stop_motion(obj);
                }
                else if (obj->jumpFrame >= 0)
                {
                    obj->jumpFrame = -1;
                    ((struct ContactBits *)obj)->change213_5 = 0;
                    obj->jumpStartZ = (obj->jumpStartOffset = -1);
                    obj->moveSpeed = obj->savedMoveSpeed;
                }
            }
            else if (kind == 1)
            {
                if ((((struct FieldBits4C *)&obj->prev.touch.bytes.b24)->b7 != 1) &&
                    (other->prev.standingOn != obj->index))
                {
                    obj->zOffset -= ovZ;
                    if ((obj->jumpFrame >= 0) && (obj->speedZ > 0))
                    {
                        obj->speedZ = -obj->speedZ;
                    }
                }
            }
            else
            {
                s32 y = obj->prev.posY;
                s32 oy = other->prev.posY;
                tgtX = obj->prev.posX;
                otherTgtX = other->prev.posX;
                ovZ = y;
                otherTgtY = oy;
                if ((tgtX == otherTgtX) && (ovZ == otherTgtY))
                {
                    dir = (u8)((struct ContactBits *)obj)->dir & 7;
                    if (dir <= 1)
                    {
                        side = 1;
                        sideOther = 4;
                    }
                    else if (dir <= 2)
                    {
                        side = 8;
                        sideOther = 2;
                    }
                    else if (dir <= 5)
                    {
                        side = 4;
                        sideOther = 1;
                    }
                    else if (dir <= 6)
                    {
                        side = 2;
                        sideOther = 8;
                    }
                    else
                    {
                        side = 1;
                        sideOther = 4;
                    }
                }
                else
                {
                    objY = y + objPart;
                    if (((objY - objH) < (oy += otherPart)) && (objY > (oy - otherH)))
                    {
                        if (tgtX < otherTgtX)
                        {
                            side = 2;
                            sideOther = 8;
                        }
                        else
                        {
                            side = 8;
                            sideOther = 2;
                        }
                    }
                    else if (ovZ > otherTgtY)
                    {
                        side = 1;
                        sideOther = 4;
                    }
                    else
                    {
                        side = 4;
                        sideOther = 1;
                    }
                }
                if (side == 8)
                {
                    if (obj->posX < tgtX)
                    {
                        v = other->posX + ((otherW + objW) >> 1);
                        if (v > tgtX)
                        {
                            v = tgtX;
                        }
                        if (v > obj->posX)
                        {
                            obj->posX = v;
                        }
                    }
                }
                else if (side == 2)
                {
                    if (obj->posX > tgtX)
                    {
                        v = other->posX - ((otherW + objW) >> 1);
                        if (v < tgtX)
                        {
                            v = tgtX;
                        }
                        if (v < obj->posX)
                        {
                            obj->posX = v;
                        }
                    }
                }
                else if (side == 1)
                {
                    if (obj->posY < ovZ)
                    {
                        v = other->posY + ((objH + otherPart) - objPart);
                        if (v > ovZ)
                        {
                            v = ovZ;
                        }
                        if (v > obj->posY)
                        {
                            obj->posY = v;
                        }
                    }
                }
                else if (obj->posY > ovZ)
                {
                    v = other->posY + ((otherPart - otherH) - objPart);
                    if (v < ovZ)
                    {
                        v = ovZ;
                    }
                    if (v < obj->posY)
                    {
                        obj->posY = v;
                    }
                }
            }
            if (ctact)
            {
                ((struct ContactBits *)obj)->sides |= side;
                ((struct ContactBits *)obj)->kind |= kind;
                if (((s8)((u8)obj->touchedIndex)) == (-1))
                {
                    obj->touchedIndex = other->index;
                }
                if (!(other->flags.bytes.b20E & 0x38))
                {
                    ((struct MoveBits25 *)&obj->touch.bytes.b25)->contactLow = 1;
                }
                else
                {
                    ((struct MoveBits25 *)&obj->touch.bytes.b25)->contact = 1;
                }
            }
            if (touch)
            {
                ((struct ContactBits *)other)->sides |= sideOther;
                ((struct ContactBits *)other)->kind |= kindOther;
                if (((s8)((u8)obj->touchedIndex)) == (-1))
                {
                    obj->touchedIndex = other->index;
                }
                ((struct MoveBits25 *)&other->touch.bytes.b25)->contact = 1;
            }
        }
    }

    if (((struct ContactBits *)obj)->sides)
    {
        if (obj->move.bytes.b2B5 & 7)
        {
            if (obj->move.bytes.b2B6 & 0x40)
            {
                obj_finish_move_step(obj);
                obj_stop_motion(obj);
            }
        }
    }
}

/* FieldObj.unk25 and flags26 as bit fields, laid over a FieldObj. */
struct StepBits
{
    u8 filler0[0x25];
    u8 b0 : 1;      /* unk25 */
    u8 contactLow : 1;
    u8 contact : 1;
    u8 sides : 4;   /* the sides obj_step_toward_goal found blocked: 1, 2, 4, 8 */
    u8 b7 : 1;
    u8 bit0 : 1;    /* flags26 */
    u8 onTile : 1;
    u8 side : 2;
    u8 art : 2;
    u8 hi : 2;
};

/* The same blocked-sides field as a 32-bit bit field, the way obj_step_toward_goal sets it. */
struct StepSides
{
    u8 filler0[0x25];
    u32 low : 3;
    u32 sides : 4;
    u32 b7 : 1;
};

extern const s8 gDirStepLists[][4];

/*
 * Moves obj from posX/posY toward tgtX/tgtY and stops it at blocking map cells: for each step of
 * the direction's list it probes the cells along the edge it crosses, keeps the nearest blocking
 * edge in newX/newY, slides along the slanted corner cells (kindC 12..15) and records the blocked
 * sides in unk25.
 */
u32 obj_step_toward_goal(struct FieldObj *obj)
{
    s32 hBase;
    s32 hLow;
    s32 hHigh;
    s32 dir;
    s32 tgtLeft;
    s32 tgtRight;
    s32 tgtFront;
    s32 tgtBack;
    s32 tgtTop;
    s32 curLeft;
    s32 curRight;
    s32 curFront;
    s32 curBack;
    s32 curBase;
    s32 curTop;
    u32 w;
    u32 halfW;
    u32 h;
    s32 x;
    s32 y;
    s32 z;
    s32 tx;
    s32 ty;
    s32 idx;
    u32 climb;
    s32 i;

    if (!(obj->flags.bytes.b20C & 1))
        goto done;
    if (obj->flags.bytes.b216 & 0x20)
        goto done;
    if (!(obj->flags.bytes.b20D & 8))
        goto done;
    x = obj->posX;
    tx = obj->prev.posX;
    y = obj->posY;
    ty = obj->prev.posY;
    if (x == tx && y == ty)
        goto done;
    if (y == ty && x == tx)
        dir = -1;
    else
        dir = (u16)arc_tan2((s16)(ty - y), (s16)(x - tx));
    if (dir == -1)
        goto done;

    w = obj->tileBoxWidth;
    halfW = w >> 1;
    tgtLeft = obj->prev.posX - halfW;
    tgtRight = tgtLeft + w;
    tgtFront = obj->prev.posY - (obj->tileBoxDepth - 0x100);
    tgtBack = obj->prev.posY + 0x100;
    z = obj->prev.posZ;
    climb = obj->flags.bytes.b20D & 0x20;
    h = obj->tileBoxHeight;
    tgtTop = z + obj->prev.zOffset + h;
    curLeft = obj->posX - halfW;
    curRight = curLeft + w;
    curFront = obj->posY - (obj->tileBoxDepth - 0x100);
    curBack = curFront + obj->tileBoxDepth;
    curBase = obj->posZ;
    if (!climb)
        curBase += obj->zOffset;
    curTop = curBase + h;
    obj->hitTile = NULL;
    idx = dir >> 13;
    if (dir & 0x3FFF)
        idx |= 1;
    dir = idx;

    {
        s32 pass;
        const s8 *list;
        s32 newX;
        s32 newY;
        u32 flags;
        s32 step;

        for (pass = 0; pass < 2; pass++)
        {
            list = gDirStepLists[dir];
            for (;;)
            {
                newX = obj->posX;
                newY = obj->posY;
                flags = 0;
                step = *list++;
                if (step > 3 && (pass == 0 || ((struct StepBits *)obj)->sides))
                    break;
                switch (step)
                {
                case 0:
                {
                    s32 row;
                    s32 end;
                    struct Tile *tile;
                    s32 sub;
                    s32 x0;
                    s32 x1;
                    s32 y1;
                    s32 ok;

                    i = tgtLeft / 0x1000;
                    row = tgtFront / 0x1000 - pass;
                    end = (tgtRight - 1) / 0x1000;
                    for (; i <= end; i++)
                    {
                        tile = (struct Tile *)obj_probe_tile_heights(obj, i, row, &hBase, &hLow, &hHigh);
                        if (pass != 0)
                        {
                            sub = 0;
                            if (tile->kindA > 3u)
                            {
                                if (obj->flags.bits.airborne && !obj->flags.bits.climbsInAir)
                                    hBase += 0x400;
                                else if (tile->mode & ((struct StepBits *)obj)->art)
                                    sub = 0x1000;
                                else if ((i << 12) <= obj->posX && ((i + 1) << 12) > obj->posX)
                                {
                                    if (tile->kindA == 4)
                                        hBase += obj->posX & 0xF00;
                                    else if (tile->kindA == 5)
                                        hBase += 0x1000 - (obj->posX & 0xF00);
                                }
                                else
                                    sub = obj->tileBoxWidth >> 1;
                            }
                            else if (tile->mode & ((struct StepBits *)obj)->art)
                                sub = 0x1000;
                            if ((hBase - sub > obj->prev.posZ && hBase - sub > curBase) ||
                                (!obj->flags.bits.unk210_1 && hBase == obj->prev.posZ && tile->kindA == 1 &&
                                 tile->shape == 1))
                            {
                                s32 edge;

                                edge = (row + 1) << 12;
                                if (edge > curFront)
                                {
                                    newY = edge + (obj->tileBoxDepth - 0x100);
                                    flags |= 2;
                                    obj->hitTile = (u8 *)tile;
                                    ((struct StepSides *)obj)->sides |= 1;
                                    break;
                                }
                            }
                        }
                        if (obj->flags.bits.usesUpperFloor)
                        {
                            sub = 0;
                            if (pass != 0)
                            {
                                if ((u32)tile->kindC - 4 <= 2)
                                {
                                    if (obj->flags.bits.airborne && !obj->flags.bits.climbsInAir)
                                        hHigh += 0x400;
                                    else if (tile->mode & ((struct StepBits *)obj)->art)
                                        sub = 0x1000;
                                    else if ((i << 12) <= obj->posX && ((i + 1) << 12) > obj->posX)
                                    {
                                        if (tile->kindC == 4)
                                            hHigh += obj->posX & 0xF00;
                                        else if (tile->kindC == 5)
                                            hHigh += 0x1000 - (obj->posX & 0xF00);
                                    }
                                    else
                                        sub = obj->tileBoxWidth >> 1;
                                }
                                else if (tile->mode & ((struct StepBits *)obj)->art)
                                    sub = 0x1000;
                            }
                            if ((pass != 0 || tile->kindC > 7) &&
                                ((hLow >= 0 && hLow < curTop && hHigh - sub > curBase && hLow < tgtTop &&
                                  hHigh - sub > obj->prev.posZ) ||
                                 (!obj->flags.bits.unk210_1 && hHigh == obj->prev.posZ && tile->shape == 1 &&
                                  tile->kindC == 1)))
                            {
                                x0 = i << 12;
                                x1 = (i + 1) << 12;
                                y1 = (row + 1) << 12;
                                if (tile->kindC == 14 && i == tgtLeft / 0x1000)
                                {
                                    if (y1 - curFront - (curLeft - x0) > 0)
                                    {
                                        s32 y0;
                                        s32 a;
                                        s32 b;

                                        a = curLeft - x0;
                                        y0 = y1 - 0x1000;
                                        b = curFront - y0;
                                        newX = a + (0x1000 - a - b) / 2 + x0 + (obj->tileBoxWidth >> 1);
                                        newY = b + (0x1000 - b - a) / 2 + y0 + (obj->tileBoxDepth - 0x100);
                                        flags = 3;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 1;
                                    }
                                }
                                else if (tile->kindC == 12 && i == end)
                                {
                                    if (y1 - curFront - (x1 - curRight) > 0)
                                    {
                                        s32 y0;
                                        s32 a;
                                        s32 b;

                                        y0 = y1 - 0x1000;
                                        a = curRight - x0;
                                        b = curFront - y0;
                                        newX = b + (a - b) / 2 + x0 - (obj->tileBoxWidth >> 1);
                                        newY = a + (b - a) / 2 + y0 + (obj->tileBoxDepth - 0x100);
                                        flags = 3;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 1;
                                    }
                                }
                                else if (obj->flags.bits.passesLedges ||
                                         (tile->shape != 5 && tile->shape != 7))
                                {
                                    ok = pass;
                                    switch ((u32)tile->kindC)
                                    {
                                    case 8:
                                        y1 -= 0x800;
                                        ok = 1;
                                        break;
                                    case 9:
                                        break;
                                    case 10:
                                        x0 += 0x800;
                                        ok = 1;
                                        break;
                                    case 11:
                                        x1 -= 0x800;
                                        ok = 1;
                                        break;
                                    }
                                    if (ok &&
                                        ((x0 < tgtRight && x1 > curLeft) ||
                                         (x1 > tgtLeft && x0 < curRight)) &&
                                        y1 <= tgtFront && y1 > curFront)
                                    {
                                        newY = y1 + (obj->tileBoxDepth - 0x100);
                                        flags |= 2;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 1;
                                    }
                                }
                            }
                        }
                        if (obj->flags.bits.airborne && hBase < obj->prev.posZ &&
                            !(obj->flags.bits.climbsInAir && tile->mode & ((struct StepBits *)obj)->art))
                        {
                            if (hLow == -1 || hHigh != obj->prev.posZ)
                            {
                                s32 edge;

                                edge = (row + 1) << 12;
                                if (edge > curFront)
                                {
                                    newY = edge + (obj->tileBoxDepth - 0x100);
                                    flags |= 2;
                                    obj->hitTile = (u8 *)tile;
                                    ((struct StepSides *)obj)->sides |= 1;
                                    break;
                                }
                            }
                            else if (obj->flags.bits.usesUpperFloor)
                            {
                                x0 = i << 12;
                                x1 = (i + 1) << 12;
                                y1 = (row + 1) << 12;
                                if (tile->kindC == 13 && i == tgtLeft / 0x1000)
                                {
                                    if (y1 - curFront - (curLeft - x0) > 0)
                                    {
                                        s32 y0;
                                        s32 a;
                                        s32 b;

                                        a = curLeft - x0;
                                        y0 = y1 - 0x1000;
                                        b = curFront - y0;
                                        newX = a + (0x1000 - a - b) / 2 + x0 + (obj->tileBoxWidth >> 1);
                                        newY = b + (0x1000 - b - a) / 2 + y0 + (obj->tileBoxDepth - 0x100);
                                        flags = 3;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 1;
                                    }
                                }
                                else if (tile->kindC == 15 && i == end)
                                {
                                    if (y1 - curFront - (x1 - curRight) > 0)
                                    {
                                        s32 y0;
                                        s32 a;
                                        s32 b;

                                        y0 = y1 - 0x1000;
                                        a = curRight - x0;
                                        b = curFront - y0;
                                        newX = b + (a - b) / 2 + x0 - (obj->tileBoxWidth >> 1);
                                        newY = a + (b - a) / 2 + y0 + (obj->tileBoxDepth - 0x100);
                                        flags = 3;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 1;
                                    }
                                }
                                else
                                {
                                    switch ((u32)tile->kindC)
                                    {
                                    case 9:
                                        y1 -= 0x800;
                                        break;
                                    case 10:
                                        x1 -= 0x800;
                                        break;
                                    case 11:
                                        x0 += 0x800;
                                        break;
                                    default:
                                        continue;
                                    }
                                    if (((x0 < tgtRight && x1 > curLeft) ||
                                         (x1 > tgtLeft && x0 < curRight)) &&
                                        y1 <= tgtFront && y1 > curFront)
                                    {
                                        newY = y1 + (obj->tileBoxDepth - 0x100);
                                        flags |= 2;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 1;
                                    }
                                }
                            }
                        }
                    }
                    break;
                }
                case 1:
                {
                    s32 row;
                    s32 end;
                    struct Tile *tile;
                    s32 sub;
                    s32 x0;
                    s32 x1;
                    s32 y0;
                    s32 ok;

                    i = tgtLeft / 0x1000;
                    row = (tgtBack - 1) / 0x1000 + pass;
                    end = (tgtRight - 1) / 0x1000;
                    for (; i <= end; i++)
                    {
                        tile = (struct Tile *)obj_probe_tile_heights(obj, i, row, &hBase, &hLow, &hHigh);
                        if (pass != 0)
                        {
                            sub = 0;
                            if (tile->kindA > 3u)
                            {
                                if (obj->flags.bits.airborne && !obj->flags.bits.climbsInAir)
                                    hBase += 0x400;
                                else if (tile->mode & ((struct StepBits *)obj)->art)
                                    sub = 0x1000;
                                else if ((i << 12) <= obj->posX && ((i + 1) << 12) > obj->posX)
                                {
                                    if (tile->kindA == 4)
                                        hBase += obj->posX & 0xF00;
                                    else if (tile->kindA == 5)
                                        hBase += 0x1000 - (obj->posX & 0xF00);
                                }
                                else
                                    sub = obj->tileBoxWidth >> 1;
                            }
                            else if (tile->mode & ((struct StepBits *)obj)->art)
                                sub = 0x1000;
                            if ((hBase - sub > obj->prev.posZ && hBase - sub > curBase) ||
                                (!obj->flags.bits.unk210_1 && hBase == obj->prev.posZ && tile->kindA == 1 &&
                                 tile->shape == 1))
                            {
                                s32 edge;

                                edge = row << 12;
                                if (edge < curBack)
                                {
                                    newY = edge - 0x100;
                                    flags |= 2;
                                    obj->hitTile = (u8 *)tile;
                                    ((struct StepSides *)obj)->sides |= 4;
                                    break;
                                }
                            }
                        }
                        if (obj->flags.bits.usesUpperFloor)
                        {
                            sub = 0;
                            if (pass != 0)
                            {
                                if ((u32)tile->kindC - 4 <= 2)
                                {
                                    if (obj->flags.bits.airborne && !obj->flags.bits.climbsInAir)
                                        hHigh += 0x400;
                                    else if (tile->mode & ((struct StepBits *)obj)->art)
                                        sub = 0x1000;
                                    else if ((i << 12) <= obj->posX && ((i + 1) << 12) > obj->posX)
                                    {
                                        if (tile->kindC == 4)
                                            hHigh += obj->posX & 0xF00;
                                        else if (tile->kindC == 5)
                                            hHigh += 0x1000 - (obj->posX & 0xF00);
                                    }
                                    else
                                        sub = obj->tileBoxWidth >> 1;
                                }
                                else if (tile->mode & ((struct StepBits *)obj)->art)
                                    sub = 0x1000;
                            }
                            if ((pass != 0 || tile->kindC > 7) &&
                                ((hLow >= 0 && hLow < curTop && hHigh - sub > curBase && hLow < tgtTop &&
                                  hHigh - sub > obj->prev.posZ) ||
                                 (!obj->flags.bits.unk210_1 && hHigh == obj->prev.posZ && tile->shape == 1 &&
                                  tile->kindC == 1)))
                            {
                                x0 = i << 12;
                                x1 = (i + 1) << 12;
                                y0 = row << 12;
                                if (tile->kindC == 15 && i == tgtLeft / 0x1000)
                                {
                                    if ((curBack - y0) - (curLeft - x0) > 0)
                                    {
                                        s32 a;
                                        s32 b;

                                        a = curBack - y0;
                                        b = curLeft - x0;
                                        newX = a + (b - a) / 2 + x0 + (obj->tileBoxWidth >> 1);
                                        newY = b + (a - b) / 2 + y0 - 0x100;
                                        flags = 3;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 4;
                                    }
                                }
                                else if (tile->kindC == 13 && i == end)
                                {
                                    if ((curBack - y0) - (x1 - curRight) > 0)
                                    {
                                        s32 a;
                                        s32 b;

                                        a = curBack - y0;
                                        b = curRight - x0;
                                        newX = b + (0x1000 - b - a) / 2 + x0 - (obj->tileBoxWidth >> 1);
                                        newY = a + (0x1000 - a - b) / 2 + y0 - 0x100;
                                        flags = 3;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 4;
                                    }
                                }
                                else if (obj->flags.bits.passesLedges ||
                                         (tile->shape != 5 && tile->shape != 7))
                                {
                                    ok = pass;
                                    switch ((u32)tile->kindC)
                                    {
                                    case 8:
                                        break;
                                    case 9:
                                        y0 += 0x800;
                                        ok = 1;
                                        break;
                                    case 10:
                                        x0 += 0x800;
                                        ok = 1;
                                        break;
                                    case 11:
                                        x1 -= 0x800;
                                        ok = 1;
                                        break;
                                    }
                                    if (ok &&
                                        ((x0 < tgtRight && x1 > curLeft) ||
                                         (x1 > tgtLeft && x0 < curRight)) &&
                                        y0 >= tgtBack && y0 < curBack)
                                    {
                                        newY = y0 - 0x100;
                                        flags |= 2;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 4;
                                    }
                                }
                            }
                        }
                        if (obj->flags.bits.airborne && hBase < obj->prev.posZ &&
                            !(obj->flags.bits.climbsInAir && tile->mode & ((struct StepBits *)obj)->art))
                        {
                            if (hLow == -1 || hHigh != obj->prev.posZ)
                            {
                                s32 edge;

                                edge = row << 12;
                                if (edge < curBack)
                                {
                                    newY = edge - 0x100;
                                    flags |= 2;
                                    obj->hitTile = (u8 *)tile;
                                    ((struct StepSides *)obj)->sides |= 4;
                                    break;
                                }
                            }
                            else if (obj->flags.bits.usesUpperFloor)
                            {
                                x0 = i << 12;
                                x1 = (i + 1) << 12;
                                y0 = row << 12;
                                if (tile->kindC == 12 && i == tgtLeft / 0x1000)
                                {
                                    if ((curBack - y0) - (curLeft - x0) > 0)
                                    {
                                        s32 a;
                                        s32 b;

                                        a = curBack - y0;
                                        b = curLeft - x0;
                                        newX = a + (b - a) / 2 + x0 + (obj->tileBoxWidth >> 1);
                                        newY = b + (a - b) / 2 + y0 - 0x100;
                                        flags = 3;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 4;
                                    }
                                }
                                else if (tile->kindC == 14 && i == end)
                                {
                                    if ((curBack - y0) - (x1 - curRight) > 0)
                                    {
                                        s32 a;
                                        s32 b;

                                        a = curBack - y0;
                                        b = curRight - x0;
                                        newX = b + (0x1000 - b - a) / 2 + x0 - (obj->tileBoxWidth >> 1);
                                        newY = a + (0x1000 - a - b) / 2 + y0 - 0x100;
                                        flags = 3;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 4;
                                    }
                                }
                                else
                                {
                                    switch ((u32)tile->kindC)
                                    {
                                    case 8:
                                        y0 += 0x800;
                                        break;
                                    case 10:
                                        x1 -= 0x800;
                                        break;
                                    case 11:
                                        x0 += 0x800;
                                        break;
                                    default:
                                        continue;
                                    }
                                    if (((x0 < tgtRight && x1 > curLeft) ||
                                         (x1 > tgtLeft && x0 < curRight)) &&
                                        y0 >= tgtBack && y0 < curBack)
                                    {
                                        newY = y0 - 0x100;
                                        flags |= 2;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 4;
                                    }
                                }
                            }
                        }
                    }
                    break;
                }
                case 2:
                {
                    s32 col;
                    s32 end;
                    struct Tile *tile;
                    s32 sub;
                    s32 x1;
                    s32 y0;
                    s32 y1;
                    s32 ok;

                    col = tgtLeft / 0x1000 - pass;
                    i = tgtFront / 0x1000;
                    end = (tgtBack - 1) / 0x1000;
                    for (; i <= end; i++)
                    {
                        tile = (struct Tile *)obj_probe_tile_heights(obj, col, i, &hBase, &hLow, &hHigh);
                        if (pass != 0)
                        {
                            sub = 0;
                            if (tile->kindA > 3u)
                            {
                                if (obj->flags.bits.airborne && !obj->flags.bits.climbsInAir)
                                    hBase += 0x400;
                                else if (tile->mode & ((struct StepBits *)obj)->art)
                                    sub = 0x1000;
                                else if ((i << 12) <= obj->posY && ((i + 1) << 12) >= (obj->posY & ~0xFF))
                                {
                                    if (tile->kindA == 6)
                                        hBase += 0x1000 - (obj->posY & 0xF00);
                                    else if (tile->kindA == 4)
                                        hBase += 0x1000;
                                }
                                else
                                    sub = obj->tileBoxDepth;
                            }
                            else if (tile->mode & ((struct StepBits *)obj)->art)
                                sub = 0x1000;
                            if ((hBase - sub > obj->prev.posZ && hBase - sub > curBase) ||
                                (!obj->flags.bits.unk210_1 && hBase == obj->prev.posZ && tile->kindA == 1 &&
                                 tile->shape == 1))
                            {
                                s32 edge;

                                edge = (col + 1) << 12;
                                if (edge > curLeft)
                                {
                                    newX = edge + (obj->tileBoxWidth >> 1);
                                    flags |= 1;
                                    obj->hitTile = (u8 *)tile;
                                    ((struct StepSides *)obj)->sides |= 8;
                                    break;
                                }
                            }
                        }
                        if (obj->flags.bits.usesUpperFloor)
                        {
                            sub = 0;
                            if (pass != 0)
                            {
                                if ((u32)tile->kindC - 4 <= 2)
                                {
                                    if (obj->flags.bits.airborne && !obj->flags.bits.climbsInAir)
                                        hHigh += 0x400;
                                    else if (tile->mode & ((struct StepBits *)obj)->art)
                                        sub = 0x1000;
                                    else if ((i << 12) <= obj->posY && ((i + 1) << 12) >= (obj->posY & ~0xFF))
                                    {
                                        if (tile->kindC == 6)
                                            hHigh += 0x1000 - (obj->posY & 0xF00);
                                        else if (tile->kindC == 4)
                                            hHigh += 0x1000;
                                    }
                                    else
                                        sub = obj->tileBoxDepth;
                                }
                                else if (tile->mode & ((struct StepBits *)obj)->art)
                                    sub = 0x1000;
                            }
                            if ((pass != 0 || tile->kindC > 7) &&
                                ((hLow >= 0 && hLow < curTop && hHigh - sub > curBase && hLow < tgtTop &&
                                  hHigh - sub > obj->prev.posZ) ||
                                 (!obj->flags.bits.unk210_1 && hHigh == obj->prev.posZ && tile->shape == 1 &&
                                  tile->kindC == 1)))
                            {
                                y0 = i << 12;
                                y1 = (i + 1) << 12;
                                x1 = (col + 1) << 12;
                                if (tile->kindC == 14 && i == tgtFront / 0x1000)
                                {
                                    if ((x1 - curLeft) - (curFront - y0) > 0)
                                    {
                                        s32 x0;
                                        s32 a;
                                        s32 b;

                                        a = curFront - y0;
                                        x0 = x1 - 0x1000;
                                        b = curLeft - x0;
                                        newX = b + (0x1000 - b - a) / 2 + (obj->tileBoxWidth >> 1) + x0;
                                        newY = a + (0x1000 - a - b) / 2 + (obj->tileBoxDepth - 0x100) + y0;
                                        flags = 3;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 8;
                                    }
                                }
                                else if (tile->kindC == 15 && i == end)
                                {
                                    if ((x1 - curLeft) - (y1 - curBack) > 0)
                                    {
                                        s32 x0;
                                        s32 a;
                                        s32 b;

                                        x0 = x1 - 0x1000;
                                        b = curLeft - x0;
                                        a = curBack - y0;
                                        newX = a + (b - a) / 2 + x0 + (obj->tileBoxWidth >> 1);
                                        newY = b + (a - b) / 2 + y0 - 0x100;
                                        flags = 3;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 8;
                                    }
                                }
                                else if (obj->flags.bits.passesLedges ||
                                         (tile->shape != 5 && tile->shape != 7))
                                {
                                    ok = pass;
                                    switch ((u32)tile->kindC)
                                    {
                                    case 8:
                                        y1 -= 0x800;
                                        ok = 1;
                                        break;
                                    case 9:
                                        y0 += 0x800;
                                        ok = 1;
                                        break;
                                    case 10:
                                        break;
                                    case 11:
                                        x1 -= 0x800;
                                        ok = 1;
                                        break;
                                    }
                                    if (ok &&
                                        ((y0 < tgtBack && y1 > curFront) ||
                                         (y1 > tgtFront && y0 < curBack)) &&
                                        x1 <= tgtLeft && x1 > curLeft)
                                    {
                                        newX = x1 + (obj->tileBoxWidth >> 1);
                                        flags |= 1;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 8;
                                    }
                                }
                            }
                        }
                        if (obj->flags.bits.airborne && hBase < obj->prev.posZ &&
                            !(obj->flags.bits.climbsInAir && tile->mode & ((struct StepBits *)obj)->art))
                        {
                            if (hLow == -1 || hHigh != obj->prev.posZ)
                            {
                                s32 edge;

                                edge = (col + 1) << 12;
                                if (edge > curLeft)
                                {
                                    newX = edge + (obj->tileBoxWidth >> 1);
                                    flags |= 1;
                                    obj->hitTile = (u8 *)tile;
                                    ((struct StepSides *)obj)->sides |= 8;
                                    break;
                                }
                            }
                            else if (obj->flags.bits.usesUpperFloor)
                            {
                                y0 = i << 12;
                                y1 = (i + 1) << 12;
                                x1 = (col + 1) << 12;
                                if (tile->kindC == 13 && i == tgtFront / 0x1000)
                                {
                                    if ((x1 - curLeft) - (curFront - y0) > 0)
                                    {
                                        s32 x0;
                                        s32 a;
                                        s32 b;

                                        a = curFront - y0;
                                        x0 = x1 - 0x1000;
                                        b = curLeft - x0;
                                        newX = b + (0x1000 - b - a) / 2 + (obj->tileBoxWidth >> 1) + x0;
                                        newY = a + (0x1000 - a - b) / 2 + (obj->tileBoxDepth - 0x100) + y0;
                                        flags = 3;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 8;
                                    }
                                }
                                else if (tile->kindC == 12 && i == end)
                                {
                                    if ((x1 - curLeft) - (y1 - curBack) > 0)
                                    {
                                        s32 x0;
                                        s32 a;
                                        s32 b;

                                        x0 = x1 - 0x1000;
                                        b = curLeft - x0;
                                        a = curBack - y0;
                                        newX = a + (b - a) / 2 + x0 + (obj->tileBoxWidth >> 1);
                                        newY = b + (a - b) / 2 + y0 - 0x100;
                                        flags = 3;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 8;
                                    }
                                }
                                else
                                {
                                    switch ((u32)tile->kindC)
                                    {
                                    case 8:
                                        y0 += 0x800;
                                        break;
                                    case 9:
                                        y1 -= 0x800;
                                        break;
                                    case 10:
                                        x1 -= 0x800;
                                        break;
                                    default:
                                        continue;
                                    }
                                    if (((y0 < tgtBack && y1 > curFront) ||
                                         (y1 > tgtFront && y0 < curBack)) &&
                                        x1 <= tgtLeft && x1 > curLeft)
                                    {
                                        newX = x1 + (obj->tileBoxWidth >> 1);
                                        flags |= 1;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 8;
                                    }
                                }
                            }
                        }
                    }
                    break;
                }
                case 3:
                {
                    s32 col;
                    s32 end;
                    struct Tile *tile;
                    s32 sub;
                    s32 x0;
                    s32 y0;
                    s32 y1;
                    s32 ok;

                    col = (tgtRight - 1) / 0x1000 + pass;
                    i = tgtFront / 0x1000;
                    end = (tgtBack - 1) / 0x1000;
                    for (; i <= end; i++)
                    {
                        tile = (struct Tile *)obj_probe_tile_heights(obj, col, i, &hBase, &hLow, &hHigh);
                        if (pass != 0)
                        {
                            sub = 0;
                            if ((u16)tile->kindA > 3u)
                            {
                                if (obj->flags.bits.airborne && !obj->flags.bits.climbsInAir)
                                    hBase += 0x400;
                                else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                                    sub = 0x1000;
                                else if ((i << 12) <= obj->posY && ((i + 1) << 12) >= (obj->posY & ~0xFF))
                                {
                                    if ((u16)tile->kindA == 6)
                                        hBase += 0x1000 - (obj->posY & 0xF00);
                                    else if ((u16)tile->kindA == 5)
                                        hBase += 0x1000;
                                }
                                else
                                    sub = obj->tileBoxDepth;
                            }
                            else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                                sub = 0x1000;
                            if ((hBase - sub > obj->prev.posZ && hBase - sub > curBase) ||
                                (!obj->flags.bits.unk210_1 && hBase == obj->prev.posZ && tile->kindA == 1 &&
                                 tile->shape == 1))
                            {
                                s32 edge;

                                edge = col << 12;
                                if (edge < curRight)
                                {
                                    newX = edge - (obj->tileBoxWidth >> 1);
                                    flags |= 1;
                                    obj->hitTile = (u8 *)tile;
                                    ((struct StepSides *)obj)->sides |= 2;
                                    break;
                                }
                            }
                        }
                        if (obj->flags.bits.usesUpperFloor)
                        {
                            sub = 0;
                            if (pass != 0)
                            {
                                if ((u32)tile->kindC - 4 <= 2)
                                {
                                    if (obj->flags.bits.airborne && !obj->flags.bits.climbsInAir)
                                        hHigh += 0x400;
                                    else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                                        sub = 0x1000;
                                    else if ((i << 12) <= obj->posY && ((i + 1) << 12) >= (obj->posY & ~0xFF))
                                    {
                                        if ((u16)tile->kindC == 6)
                                            hHigh += 0x1000 - (obj->posY & 0xF00);
                                        else if ((u16)tile->kindC == 5)
                                            hHigh += 0x1000;
                                    }
                                    else
                                        sub = obj->tileBoxDepth;
                                }
                                else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                                    sub = 0x1000;
                            }
                            if ((pass != 0 || tile->kindC > 7) &&
                                ((hLow >= 0 && hLow < curTop && hHigh - sub > curBase && hLow < tgtTop &&
                                  hHigh - sub > obj->prev.posZ) ||
                                 (!obj->flags.bits.unk210_1 && hHigh == obj->prev.posZ && tile->shape == 1 &&
                                  tile->kindC == 1)))
                            {
                                y0 = i << 12;
                                y1 = (i + 1) << 12;
                                x0 = col << 12;
                                if ((u16)tile->kindC == 12 && i == tgtFront / 0x1000)
                                {
                                    if ((curRight - x0) - (curFront - y0) > 0)
                                    {
                                        s32 a;
                                        s32 b;

                                        a = curRight - x0;
                                        b = curFront - y0;
                                        newX = b + (a - b) / 2 + x0 - (obj->tileBoxWidth >> 1);
                                        newY = a + (b - a) / 2 + y0 + (obj->tileBoxDepth - 0x100);
                                        flags = 3;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 2;
                                    }
                                }
                                else if ((u16)tile->kindC == 13 && i == end)
                                {
                                    if ((curRight - x0) - (y1 - curBack) > 0)
                                    {
                                        s32 a;
                                        s32 b;

                                        a = curRight - x0;
                                        b = curBack - y0;
                                        newX = a + (0x1000 - a - b) / 2 + x0 - (obj->tileBoxWidth >> 1);
                                        newY = b + (0x1000 - b - a) / 2 + y0 - 0x100;
                                        flags = 3;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 2;
                                    }
                                }
                                else if (obj->flags.bits.passesLedges ||
                                         (tile->shape != 5 && tile->shape != 7))
                                {
                                    ok = pass;
                                    switch ((u32)tile->kindC)
                                    {
                                    case 8:
                                        y1 -= 0x800;
                                        ok = 1;
                                        break;
                                    case 9:
                                        y0 += 0x800;
                                        ok = 1;
                                        break;
                                    case 10:
                                        x0 += 0x800;
                                        ok = 1;
                                        break;
                                    case 11:
                                        break;
                                    }
                                    if (ok &&
                                        ((y0 < tgtBack && y1 > curFront) ||
                                         (y1 > tgtFront && y0 < curBack)) &&
                                        x0 >= tgtRight && x0 < curRight)
                                    {
                                        newX = x0 - (obj->tileBoxWidth >> 1);
                                        flags |= 1;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 2;
                                    }
                                }
                            }
                        }
                        if (obj->flags.bits.airborne && hBase < obj->prev.posZ &&
                            !(obj->flags.bits.climbsInAir && tile->mode & ((struct StepBits *)obj)->art))
                        {
                            if (hLow == -1 || hHigh != obj->prev.posZ)
                            {
                                s32 edge;

                                edge = col << 12;
                                if (edge < curRight)
                                {
                                    newX = edge - (obj->tileBoxWidth >> 1);
                                    flags |= 1;
                                    obj->hitTile = (u8 *)tile;
                                    ((struct StepSides *)obj)->sides |= 2;
                                    break;
                                }
                            }
                            else if (obj->flags.bits.usesUpperFloor)
                            {
                                y0 = i << 12;
                                y1 = (i + 1) << 12;
                                x0 = col << 12;
                                if ((u16)tile->kindC == 15 && i == tgtFront / 0x1000)
                                {
                                    if ((curRight - x0) - (curFront - y0) > 0)
                                    {
                                        s32 a;
                                        s32 b;

                                        a = curRight - x0;
                                        b = curFront - y0;
                                        newX = b + (a - b) / 2 + x0 - (obj->tileBoxWidth >> 1);
                                        newY = a + (b - a) / 2 + y0 + (obj->tileBoxDepth - 0x100);
                                        flags = 3;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 2;
                                    }
                                }
                                else if ((u16)tile->kindC == 14 && i == end)
                                {
                                    if ((curRight - x0) - (y1 - curBack) > 0)
                                    {
                                        s32 a;
                                        s32 b;

                                        a = curRight - x0;
                                        b = curBack - y0;
                                        newX = a + (0x1000 - a - b) / 2 + x0 - (obj->tileBoxWidth >> 1);
                                        newY = b + (0x1000 - b - a) / 2 + y0 - 0x100;
                                        flags = 3;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 2;
                                    }
                                }
                                else
                                {
                                    switch ((u32)tile->kindC)
                                    {
                                    case 8:
                                        y0 += 0x800;
                                        break;
                                    case 9:
                                        y1 -= 0x800;
                                        break;
                                    case 11:
                                        x0 += 0x800;
                                        break;
                                    default:
                                        continue;
                                    }
                                    if (((y0 < tgtBack && y1 > curFront) ||
                                         (y1 > tgtFront && y0 < curBack)) &&
                                        x0 >= tgtRight && x0 < curRight)
                                    {
                                        newX = x0 - (obj->tileBoxWidth >> 1);
                                        flags |= 1;
                                        obj->hitTile = (u8 *)tile;
                                        ((struct StepSides *)obj)->sides |= 2;
                                    }
                                }
                            }
                        }
                    }
                    break;
                }
                case 4:
                {
                    s32 cx;
                    s32 cy;
                    struct Tile *tile;
                    s32 sub;

                    cx = tgtLeft / 0x1000 - 1;
                    cy = tgtFront / 0x1000 - 1;
                    if (((cx + 1) << 12) > curLeft && ((cy + 1) << 12) > curFront)
                    {
                        tile = (struct Tile *)obj_probe_tile_heights(obj, cx, cy, &hBase, &hLow, &hHigh);
                        sub = 0;
                        if ((u16)tile->kindA > 3u)
                        {
                            if (obj->flags.bits.airborne && !obj->flags.bits.climbsInAir)
                                hBase += 0x400;
                            else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                                sub = 0x1000;
                        }
                        else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                            sub = 0x1000;
                        if (hBase - sub > obj->prev.posZ && hBase - sub > curBase &&
                            ((cy + 1) << 12) > curFront)
                        {
                            newY = ((cy + 1) << 12) + (obj->tileBoxDepth - 0x100);
                            flags |= 2;
                            obj->hitTile = (u8 *)tile;
                            ((struct StepSides *)obj)->sides |= 1;
                            break;
                        }
                        if (obj->flags.bits.usesUpperFloor)
                        {
                            sub = 0;
                            if ((u32)tile->kindC - 4 <= 2)
                            {
                                if (obj->flags.bits.airborne && !obj->flags.bits.climbsInAir)
                                    hHigh += 0x400;
                                else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                                    sub = 0x1000;
                            }
                            else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                                sub = 0x1000;
                            if (hLow >= 0 && hLow < tgtTop && hHigh - sub > obj->prev.posZ && hLow < curTop &&
                                hHigh - sub > curBase && ((cy + 1) << 12) > curFront)
                            {
                                newY = ((cy + 1) << 12) + (obj->tileBoxDepth - 0x100);
                                flags |= 2;
                                obj->hitTile = (u8 *)tile;
                                ((struct StepSides *)obj)->sides |= 1;
                            }
                        }
                    }
                    break;
                }
                case 5:
                {
                    s32 cx;
                    s32 cy;
                    struct Tile *tile;
                    s32 sub;

                    cx = (tgtRight - 0x100) / 0x1000 + 1;
                    cy = tgtFront / 0x1000 - 1;
                    if ((cx << 12) < curRight && ((cy + 1) << 12) > curFront)
                    {
                        tile = (struct Tile *)obj_probe_tile_heights(obj, cx, cy, &hBase, &hLow, &hHigh);
                        sub = 0;
                        if ((u16)tile->kindA > 3u)
                        {
                            if (obj->flags.bits.airborne && !obj->flags.bits.climbsInAir)
                                hBase += 0x400;
                            else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                                sub = 0x1000;
                        }
                        else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                            sub = 0x1000;
                        if (hBase - sub > obj->prev.posZ && hBase - sub > curBase &&
                            ((cy + 1) << 12) > curFront)
                        {
                            newY = ((cy + 1) << 12) + (obj->tileBoxDepth - 0x100);
                            flags |= 2;
                            obj->hitTile = (u8 *)tile;
                            ((struct StepSides *)obj)->sides |= 1;
                            break;
                        }
                        if (obj->flags.bits.usesUpperFloor)
                        {
                            sub = 0;
                            if ((u32)tile->kindC - 4 <= 2)
                            {
                                if (obj->flags.bits.airborne && !obj->flags.bits.climbsInAir)
                                    hHigh += 0x400;
                                else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                                    sub = 0x1000;
                            }
                            else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                                sub = 0x1000;
                            if (hLow >= 0 && hLow < tgtTop && hHigh - sub > obj->prev.posZ && hLow < curTop &&
                                hHigh - sub > curBase && ((cy + 1) << 12) > curFront)
                            {
                                newY = ((cy + 1) << 12) + (obj->tileBoxDepth - 0x100);
                                flags |= 2;
                                obj->hitTile = (u8 *)tile;
                                ((struct StepSides *)obj)->sides |= 1;
                            }
                        }
                    }
                    break;
                }
                case 6:
                {
                    s32 cx;
                    s32 cy;
                    struct Tile *tile;
                    s32 sub;

                    cx = tgtLeft / 0x1000 - 1;
                    cy = (tgtBack - 0x100) / 0x1000 + 1;
                    if (((cx + 1) << 12) > curLeft && (cy << 12) < curBack)
                    {
                        tile = (struct Tile *)obj_probe_tile_heights(obj, cx, cy, &hBase, &hLow, &hHigh);
                        sub = 0;
                        if ((u16)tile->kindA > 3u)
                        {
                            if (obj->flags.bits.airborne && !obj->flags.bits.climbsInAir)
                                hBase += 0x400;
                            else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                                sub = 0x1000;
                        }
                        else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                            sub = 0x1000;
                        if (hBase - sub > obj->prev.posZ && hBase - sub > curBase && (cy << 12) < curBack)
                        {
                            newY = (cy << 12) - 0x100;
                            flags |= 2;
                            obj->hitTile = (u8 *)tile;
                            ((struct StepSides *)obj)->sides |= 4;
                            break;
                        }
                        if (obj->flags.bits.usesUpperFloor)
                        {
                            sub = 0;
                            if ((u32)tile->kindC - 4 <= 2)
                            {
                                if (obj->flags.bits.airborne && !obj->flags.bits.climbsInAir)
                                    hHigh += 0x400;
                                else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                                    sub = 0x1000;
                            }
                            else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                                sub = 0x1000;
                            if (hLow >= 0 && hLow < tgtTop && hHigh - sub > obj->prev.posZ && hLow < curTop &&
                                hHigh - sub > curBase && (cy << 12) < curBack)
                            {
                                newY = (cy << 12) - 0x100;
                                flags |= 2;
                                obj->hitTile = (u8 *)tile;
                                ((struct StepSides *)obj)->sides |= 4;
                            }
                        }
                    }
                    break;
                }
                case 7:
                {
                    s32 cx;
                    s32 cy;
                    struct Tile *tile;
                    s32 sub;

                    cx = (tgtRight - 0x100) / 0x1000 + 1;
                    cy = (tgtBack - 0x100) / 0x1000 + 1;
                    if ((cx << 12) < curRight && (cy << 12) < curBack)
                    {
                        tile = (struct Tile *)obj_probe_tile_heights(obj, cx, cy, &hBase, &hLow, &hHigh);
                        sub = 0;
                        if ((u16)tile->kindA > 3u)
                        {
                            if (obj->flags.bits.airborne && !obj->flags.bits.climbsInAir)
                                hBase += 0x400;
                            else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                                sub = 0x1000;
                        }
                        else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                            sub = 0x1000;
                        if (hBase - sub > obj->prev.posZ && hBase - sub > curBase && (cy << 12) < curBack)
                        {
                            newY = (cy << 12) - 0x100;
                            flags |= 2;
                            obj->hitTile = (u8 *)tile;
                            ((struct StepSides *)obj)->sides |= 4;
                            break;
                        }
                        if (obj->flags.bits.usesUpperFloor)
                        {
                            sub = 0;
                            if ((u32)tile->kindC - 4 <= 2)
                            {
                                if (obj->flags.bits.airborne && !obj->flags.bits.climbsInAir)
                                    hHigh += 0x400;
                                else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                                    sub = 0x1000;
                            }
                            else if ((u32)tile->mode & ((struct StepBits *)obj)->art)
                                sub = 0x1000;
                            if (hLow >= 0 && hLow < tgtTop && hHigh - sub > obj->prev.posZ && hLow < curTop &&
                                hHigh - sub > curBase && (cy << 12) < curBack)
                            {
                                newY = (cy << 12) - 0x100;
                                flags |= 2;
                                obj->hitTile = (u8 *)tile;
                                ((struct StepSides *)obj)->sides |= 4;
                            }
                        }
                    }
                    break;
                }
                }
                if (flags & 1)
                {
                    u32 width;

                    obj->posX = newX;
                    width = obj->tileBoxWidth;
                    curLeft = newX - (width >> 1);
                    curRight = curLeft + width;
                }
                if (flags & 2)
                {
                    obj->posY = newY;
                    curFront = newY - (obj->tileBoxDepth - 0x100);
                    curBack = curFront + obj->tileBoxDepth;
                }
                if (*list == -1)
                    break;
            }
        }
    }
    if (((struct StepBits *)obj)->sides && (obj->move.bytes.b2B5 & 7) && (obj->move.bytes.b2B6 & 0x80))
        obj_finish_move_step(obj);
done:
    return ((struct StepBits *)obj)->sides;
}
