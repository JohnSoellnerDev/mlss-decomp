#include "global.h"
#include "struct/party_member.h"
#include "struct/sys_keys78.h"
#include "field/obj_flags.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "field/pair_sub_actions.h"
#include "hero/hero_follow.h"
#include "scene/entity_update.h"
#include "scene/obj_blocks.h"
#include "scene/pair_frame.h"
#include "scene/scene_sprites.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "field/obj_boxes.h"
#include "field/obj_child_forward.h"
#include "field/obj_tile_collide.h"

struct SyncSub
{
    u8 filler0[2];
    u8 modeBits;
    u8 filler3;
    s16 unk4;
    u8 filler6[0x26 - 6];
    u8 poseBits;
    u8 filler27[0x54 - 0x27];
    u8 group;
    u8 filler55[0x25C - 0x55];
    s32 unk25C;
    u8 filler260[0x353 - 0x260];
    u8 selBits;
    u8 filler354[0x358 - 0x354];
    u8 flags358;
    u8 filler359;
    u8 flags35A;
    u8 flags35B;
};

struct Party
{
    struct PartyMember members[2];
};

extern u8 gSys[];
extern u8 *gParty;

struct SyncPair
{
    u8 filler0[0x200];
    struct SyncSub *subs[2];
};

struct SyncMode
{
    u8 lo5 : 5;
    u8 mode : 3;
} __attribute__((packed));

struct SyncPose
{
    u8 lo2 : 2;
    u8 pose : 2;
    u8 hi4 : 4;
} __attribute__((packed));

struct SyncSel
{
    u8 lo4 : 4;
    u8 sel : 2;
    u8 hi2 : 2;
} __attribute__((packed));

struct SyncSubSel
{
    u8 filler0[0x353];
    u8 lo4 : 4;
    u8 sel : 2;
    u8 hi2 : 2;
} __attribute__((packed));

extern const u8 gDirMask[];

// CtObj.link: which of the room's entities the object touches (obj_push_out records it).
struct CtLink
{
    s8 idx : 7;     // the entity's index in CtPair.entries, CT_NO_CONTACT for none
    u8 contact : 1; // 1: it is that entity's partner that is touched
} __attribute__((packed));

#define CT_NO_CONTACT -1

// CtObj.flags20C
#define CT_ACTIVE         0x01 // takes part in collisions
#define CT_BUMPS_PARTNER  0x40 // collides with the other brother (CtPair.entries[group ^ 1])
#define CT_SOLID          0x80 // others are stopped by it (obj_push_out)

// CtObj.type20E & CT_TYPE_MASK: which brothers' moves an entity reacts to (CtObj.mode352 & 1, & 2)
#define CT_TYPE_MASK      0x38
#define CT_TYPE_A         0x08
#define CT_TYPE_B         0x10

// CtObj.flags216
#define CT_DISABLED       0x20

struct CtKind
{
    u8 b0 : 1;
    u8 kind : 3;
    u8 hi : 4;
} __attribute__((packed));

struct CtLo4
{
    u8 lo4 : 4;
    u8 hi4 : 4;
} __attribute__((packed));

struct CtDir
{
    u8 lo5 : 5;
    u8 dir : 3;
} __attribute__((packed));

struct CtMid
{
    u8 lo2 : 2;
    u8 mid : 3;
    u8 hi : 3;
} __attribute__((packed));

struct CtBit4
{
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 hi : 3;
} __attribute__((packed));

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));

struct CtObj;

struct CtLo7
{
    u8 lo7 : 7;
    u8 bit7 : 1;
} __attribute__((packed));

struct CtAnim;

struct CtBit2
{
    u8 lo2 : 2;
    u8 bit2 : 1;
    u8 hi5 : 5;
} __attribute__((packed));

struct CtBit5
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
} __attribute__((packed));

struct CtLo3
{
    u8 lo3 : 3;
    u8 hi5 : 5;
} __attribute__((packed));

struct CtSprite
{
    u8 filler0[0x12];
    u8 flags12;
    u8 filler13[0x20 - 0x13];
    u8 frame20;
};

struct CtAnim
{
    u8 unk0;
    u8 filler1[0x10 - 1];
    u8 unk10;
    u8 filler11[0x14 - 0x11];
    s8 unk14;
    u8 filler15;
    u8 bits16;  // bits 0-6: 0x7F or 0
};

struct CtAux
{
    u8 filler0[4];
    u16 unk4;
    u16 unk6;
    u8 filler8[0x12 - 8];
    u8 flags12;
    u8 filler13[0x16 - 0x13];
    u16 kind16;
};

static inline void anim_set_lo7(struct CtAnim *anim, u8 value)
{
    struct CtLo7 bits = *(struct CtLo7 *)&anim->bits16;

    bits.lo7 = value;
    *(struct CtLo7 *)&anim->bits16 = bits;
}

struct CtObj
{
    u8 filler0;
    s8 unk1;
    u8 unk2;
    u8 filler3;
    s16 mode4;
    u8 filler6[0xC - 6];
    s32 x;
    s32 y;
    s32 z;
    s32 zStep;
    u8 filler1C[0x26 - 0x1C];
    u8 bits26;
    u8 filler27[0x2C - 0x27];
    s16 unk2C;
    u8 filler2E[0x34 - 0x2E];
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    s32 zVel;
    u8 filler44[0x4E - 0x44];
    u8 bits4E;
    u8 filler4F[0x54 - 0x4F];
    u8 group;
    u8 filler55[0x20C - 0x55];
    u8 flags20C;
    u8 flags20D;
    u8 type20E;
    u8 flags20F;
    u8 filler210[0x214 - 0x210];
    u16 bits214;
    u8 flags216;
    u8 filler217[0x239 - 0x217];
    u8 unk239;
    u8 filler23A[0x23E - 0x23A];
    s16 unk23E;
    u8 filler240[0x242 - 0x240];
    u16 unk242;
    u16 unk244;
    u8 filler246[0x258 - 0x246];
    s32 unk258;
    s32 unk25C;
    s16 unk260;
    u8 filler262[0x270 - 0x262];
    s16 offsetY;
    u16 width;
    u8 filler274[2];
    u16 height;
    u8 filler278[0x284 - 0x278];
    s32 boxX;
    s32 boxY;
    s32 boxZ;
    u8 filler290[0x294 - 0x290];
    struct CtSprite *sprite294;
    u8 filler298[0x2B5 - 0x298];
    u8 flags2B5;
    u8 filler2B6[0x338 - 0x2B6];
    struct CtVtable *vt338;
    u8 link;
    u8 link33D;
    u8 filler33E[2];
    u8 state;
    u8 prevState;
    s8 unk342;
    u8 filler343;
    struct CtObj *partner;
    u8 filler348[0x350 - 0x348];
    u8 mask350;
    u8 filler351;
    u8 mode352;
    u8 flags353;
    u8 filler354;
    u8 count355;
    u8 filler356[0x358 - 0x356];
    u8 flags358;
    u8 flags359;
    u8 filler35A;
    u8 flags35B;
    s32 unk35C;
    u8 filler360[0x368 - 0x360];
    struct CtAnim *anim368;
    struct CtAux *aux36C;
    u8 filler370[0x388 - 0x370];
    struct CtObj *held388;
};

// A method slot of CtObj.vt338: the adjustment for `this`, then the function.
struct CtListMethod
{
    s16 thisOffset;
    u8 filler2[2];
    void (*fn)(void *self, struct CtObj **list, s32 count, s32 flag);
};

struct CtMethod
{
    s16 thisOffset;
    u8 filler2[2];
    void (*fn)(void *self);
};

struct CtVtable
{
    u8 filler0[0x60];
    struct CtListMethod list60;
    struct CtMethod step68;
};

struct CtPair
{
    u8 filler0[0x28];
    struct CtObj *entries[42];
    struct CtObj *followD0;
    u8 fillerD4[0xF9 - 0xD4];
    u8 flagsF9;
    u8 fillerFA;
    u8 flagsFB;
    u8 fillerFC[0x10B - 0xFC];
    u8 count10B;
    u8 filler10C[2];
    u8 pStart;
    u8 pCount;
    u8 aStart;
    u8 aCount;
    u8 cStart;
    u8 cCount;
    u8 eStart;
    u8 eCount;
    u8 fStart;
    u8 fCount;
    u8 filler118[0x11A - 0x118];
    u8 dStart;
    u8 dCount;
    u8 filler11C[0x12A - 0x11C];
    u8 action;
    u8 filler12B[0x200 - 0x12B];
    struct CtObj *subs[2];
    u8 flags208;
    u8 flags209;
    u8 filler20A[0x246 - 0x20A];
    u8 state246;
    u8 filler247[0x2B8 - 0x247];
    u8 flags2B8;
};

extern u8 *gUnk_03000FC0;
u8 try_engage_pair(struct CtPair *room, struct CtObj *sub, ByteArg engage, u8 zoneFlag, ByteArg flag2);

/* One brother's collisions in the room, each frame: sets his collision box, bumps him against
   the other brother, then looks for the first entity he touches in list C (or an entity's
   partner), in the entity list (where an entity of a CtKind > 1 he walks into head-on, or
   faces, becomes his state) and in list D. Then moves his state history on and advances his
   animation for the new state. */
void obj_update_contacts(struct CtPair *room, struct CtObj *bro, u8 skipEntities)
{
    struct CtObj **slot;
    struct CtObj *entity;
    struct CtObj *partner;
    struct CtObj *touched;
    u32 left;
    s32 first;
    s32 broX, broY, touchedX, touchedY, halfWidths;
    u32 type, sides, state;
    s32 against;

    if (bro == NULL)
        goto update_state;
    if (((struct CtLink *)&bro->link)->idx != CT_NO_CONTACT)
        goto update_state;
    if (!(bro->flags20C & CT_ACTIVE))
        goto update_state;
    if (bro->flags216 & CT_DISABLED)
        goto update_state;
    if (!(bro->flags20F & 1))
        goto update_state;

    bro->boxX = bro->x - (bro->width >> 1);
    bro->boxY = bro->y + bro->offsetY;
    bro->boxZ = (bro->zStep > 0 || (bro->zStep < 0 && bro->zVel < 0)) ? bro->z + bro->zStep : bro->z;

    if (!(room->flags208 & 0x10) && (bro->flags20C & CT_BUMPS_PARTNER))
        obj_push_out((struct BoxObj *)bro, (struct BoxObj *)room->entries[bro->group ^ 1]);

    if (!(bro->flags20D & 1))
        goto update_state;
    if (bro->flags35B & 0x10)
        goto update_state;

    // list C: an entity, or its partner
    if (((struct CtLink *)&bro->link)->idx == CT_NO_CONTACT && room->cStart != 0)
    {
        slot = &room->entries[room->cStart];
        for (left = room->cCount; left != 0; left--, slot++)
        {
            entity = *slot;
            if (obj_push_out((struct BoxObj *)bro, (struct BoxObj *)entity))
            {
                ((struct CtLink *)&bro->link)->contact = 0;
                break;
            }
            partner = entity->partner;
            if (partner != NULL && (partner->flags20C & CT_ACTIVE) && obj_push_out((struct BoxObj *)bro, (struct BoxObj *)partner))
            {
                ((struct CtLink *)&bro->link)->contact = 1;
                break;
            }
        }
    }

    if (skipEntities != 0)
        goto update_state;
    if (((struct CtLink *)&bro->link)->idx != CT_NO_CONTACT)
        goto update_state;

    // the entity list: from list P on, or only list A
    if ((!(room->flags208 & 0x10) || (bro->mode352 & 0x80)
         || ((struct CtMid *)&room->state246)->mid == 3 || ((struct CtMid *)&room->state246)->mid == 6)
        && room->pStart != 0)
        first = room->pStart;
    else if (room->aStart != 0)
        first = room->aStart;
    else
        first = 0;

    if (first > 0)
    {
        slot = &room->entries[first];
        for (left = room->pCount + room->aCount - first + 2; left != 0; left--, slot++)
        {
            if (obj_push_out((struct BoxObj *)bro, (struct BoxObj *)(*slot)) && !(bro->flags358 & 8))
            {
                touched = room->entries[((struct CtLink *)&bro->link)->idx];
                type = touched->type20E & CT_TYPE_MASK;
                if ((type == CT_TYPE_A && (bro->mode352 & 1)) || (type == CT_TYPE_B && (bro->mode352 & 2)))
                {
                    if ((touched->type20E & CT_TYPE_MASK) == CT_TYPE_A
                        && ((struct CtKind *)&touched->flags20C)->kind > 1 && bro->zStep == 0)
                    {
                        broX = bro->x;
                        broY = bro->y + bro->offsetY;
                        touchedX = touched->x;
                        touchedY = touched->y + touched->offsetY;
                        halfWidths = (bro->width + touched->width) >> 1;
                        against = 0;
                        if (broX - halfWidths < touchedX && broX + halfWidths > touchedX
                            && broY - bro->height < touchedY && broY + touched->height > touchedY)
                        {
                            against = 1;
                        }
                        else
                        {
                            // touched on the side he faces: does he overlap it along that side?
                            if (gDirMask[((struct CtDir *)&bro->unk2)->dir] & (sides = ((struct CtLo4 *)&bro->mask350)->lo4))
                            {
                                switch (sides)
                                {
                                case 1:
                                case 4:
                                    if (broX + (bro->width >> 1) > touchedX - (touched->width >> 1)
                                        && broX - (bro->width >> 1) < touchedX + (touched->width >> 1))
                                        against = 1;
                                    break;
                                case 2:
                                case 8:
                                    if (broY > touchedY - touched->height && broY - bro->height < touchedY)
                                        against = 1;
                                    break;
                                }
                            }
                        }
                        if (against)
                            bro->state = ((struct CtKind *)&touched->flags20C)->kind;
                    }
                    break;
                }
            }
        }
    }

    // list D: the first entity touched
    if (((struct CtLink *)&bro->link)->idx == CT_NO_CONTACT && room->dStart != 0)
    {
        struct CtObj **dSlot = &room->entries[room->dStart];
        u32 dLeft;

        for (dLeft = room->dCount; dLeft != 0; dLeft--, dSlot++)
        {
            if (obj_push_out((struct BoxObj *)bro, (struct BoxObj *)(*dSlot)))
                break;
        }
    }

update_state:
    if (!(room->flags209 & 1) && room->action != 0 && room->action <= 2
        && ((room->flags208 & 0x10) || (bro->mode352 & 0x80)))
    {
        state = bro->state;
        if (state == 2)
        {
            obj_set_slot_value((struct UnitObj *)bro, 1);
            advance_anim_frame((struct SceneObj *)room, (struct SubPart *)bro, (bro->mode352 & 0x80) ? 0 : ((struct CtBit4 *)&room->flags208)->bit4, 0);
        }
        else if ((bro->mode352 & 0x80) && state == 3)
        {
            obj_set_slot_value((struct UnitObj *)bro, 2);
            advance_anim_frame((struct SceneObj *)room, (struct SubPart *)bro, (bro->mode352 & 0x80) ? 0 : ((struct CtBit4 *)&room->flags208)->bit4, 0);
        }
        else
        {
            if (bro->prevState == bro->state)
                return;
            obj_shift_state_slots((struct Obj *)bro);
            advance_anim_frame((struct SceneObj *)room, (struct SubPart *)bro, (bro->mode352 & 0x80) ? 0 : ((struct CtBit4 *)&room->flags208)->bit4, 0);
        }
        return;
    }
    obj_shift_state_slots((struct Obj *)bro);
}
