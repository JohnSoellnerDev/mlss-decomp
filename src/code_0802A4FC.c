#include "global.h"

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

struct SysKeys78
{
    u8 filler0[0x78];
    u16 keyEnable : 10;
};

struct PartyMember
{
    u8 filler0[0xE];
    u16 unkE;
    u8 filler10[0x3C - 0x10];
};

struct Party
{
    struct PartyMember members[2];
};

extern u8 gSys[];
extern u8 *gParty;
void obj_update_stage3_id(struct SyncSub *sub);
void obj_start_state_4(struct SyncSub *sub);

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

/* Sets the second sub-object's sel (+0x353 bits 4-5) from the first one's. A first with sel 1-3
 * that isn't in pose 3 (+0x26 bits 2-3) passes its sel on unchanged. Otherwise, if the second is
 * in pose 3, it gets a base (0 for sel 0, or sel 1 with unk25C == -1; 1 for the rest) plus 1
 * unless it faces direction 2 or 6 (+2 bits 5-7, 8-way); if not, it gets 0 for sel 0-1 and 1
 * for sel 2-3. */
void sync_mode_353(struct SyncPair *pair)
{
    struct SyncSub *second;
    struct SyncSub *first;
    u16 sel;
    u8 facing;

    second = pair->subs[1];
    facing = ((struct SyncMode *)&second->modeBits)->mode;
    first = pair->subs[0];
    if (((struct SyncSel *)&first->selBits)->sel != 0)
    {
        if (((struct SyncPose *)&first->poseBits)->pose == 3)
        {
            if (((struct SyncSel *)&first->selBits)->sel == 1)
            {
                if (((struct SyncPose *)&second->poseBits)->pose == 3)
                {
                    if (first->unk25C == -1)
                    {
                        if (facing == 6 || facing == 2)
                            ((struct SyncSel *)&second->selBits)->sel = 0;
                        else
                            ((struct SyncSel *)&second->selBits)->sel = 1;
                    }
                    else
                    {
                        if (facing == 6 || facing == 2)
                        {
                            sel = ((struct SyncSel *)&first->selBits)->sel;
                            ((struct SyncSel *)&second->selBits)->sel = sel;
                        }
                        else
                            ((struct SyncSubSel *)second)->sel = ((struct SyncSel *)&first->selBits)->sel + 1;
                    }
                }
                else
                {
                    ((struct SyncSel *)&second->selBits)->sel = 0;
                }
            }
            else
            {
                if (((struct SyncPose *)&second->poseBits)->pose == 3)
                {
                    if (facing == 6 || facing == 2)
                        ((struct SyncSel *)&second->selBits)->sel = 1;
                    else
                        ((struct SyncSel *)&second->selBits)->sel = 2;
                }
                else
                {
                    ((struct SyncSel *)&second->selBits)->sel = 1;
                }
            }
        }
        else
        {
            sel = ((struct SyncSel *)&first->selBits)->sel;
            ((struct SyncSel *)&second->selBits)->sel = sel;
        }
    }
    else
    {
        if (((struct SyncPose *)&second->poseBits)->pose == 3)
        {
            if (facing == 6 || facing == 2)
            {
                sel = ((struct SyncSel *)&first->selBits)->sel;
                ((struct SyncSel *)&second->selBits)->sel = sel;
            }
            else
                ((struct SyncSubSel *)second)->sel = ((struct SyncSel *)&first->selBits)->sel + 1;
        }
        else
        {
            ((struct SyncSel *)&second->selBits)->sel = 0;
        }
    }
}

extern const u8 gDirMask[];
u8 obj_push_out(void *obj, void *entry);
void obj_set_slot_value(void *obj, s32 value);
void obj_shift_state_slots(void *sub);
void advance_anim_frame(void *obj, void *sub, u32 a, u32 b);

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
void update_linked_pos(struct CtObj *obj, struct CtObj **table, u8 a, u8 b);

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

// Per-frame step for the pair's two sub-objects. While flags358 bit 3 is clear and the A, B and
// D-pad keys are all enabled in gSys, a sub-object that is idle (flags35B bits 3-6 clear, unk4 0,
// party member unkE <= 1) is put into state 4. Any other sub-object with flags35A bit 2 set gets
// its stage-3 id update instead.
void update_sub_objects(struct SyncPair *pair)
{
    if ((pair->subs[0]->flags358 & 8)
        || (((struct SysKeys78 *)gSys)->keyEnable & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN))
               != (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN))
    {
        if (pair->subs[0]->flags35A & 4)
            obj_update_stage3_id(pair->subs[0]);
        if (pair->subs[1]->flags35A & 4)
            obj_update_stage3_id(pair->subs[1]);
    }
    else
    {
        if ((pair->subs[0]->flags35B & 0x78) == 0 && pair->subs[0]->unk4 == 0
            && ((struct Party *)gParty)->members[pair->subs[0]->group].unkE <= 1)
            obj_start_state_4(pair->subs[0]);
        else if (pair->subs[0]->flags35A & 4)
            obj_update_stage3_id(pair->subs[0]);
        if ((pair->subs[1]->flags35B & 0x78) == 0 && pair->subs[1]->unk4 == 0
            && ((struct Party *)gParty)->members[pair->subs[1]->group].unkE <= 1)
            obj_start_state_4(pair->subs[1]);
        else if (pair->subs[1]->flags35A & 4)
            obj_update_stage3_id(pair->subs[1]);
    }
}

extern u8 *gUnk_03000FC0;
u8 test_flag(u8 *table, u8 *tableB, u16 id);
void update_sub_pair(struct CtPair *room);
void obj_try_ride_platform(struct CtObj *obj, struct CtObj **list);
void obj_update_entities(struct CtPair *room);
void process_obj_entries(struct CtPair *room);
void update_sub_state(struct CtPair *room, struct CtObj *sub);
void follow_obj_move_step(struct CtPair *room, struct CtObj *target);
void child_forward_obj_step_motion(struct CtObj *sub, struct CtObj **entries);
void update_sub_frame(struct CtPair *room, struct CtObj *bro);
s32 obj_find_hit_entry(struct CtPair *room, struct CtObj *sub);
void obj_setup_aux_1054(struct CtObj *sub);
void serial_schedule(u32 a, u32 b, u32 c);
void unlink_d54(struct CtAux *aux);
void serial_enter_phase_1(void);
void mark_link_entry(struct CtPair *room, struct CtObj *sub);
void queue_sub_motion(struct CtPair *room);
void update_facing_bits(struct CtObj *sub);
void anchor_frame_update(struct CtPair *room);
void scan_ledge_contact(struct CtPair *room, struct CtObj *sub);
void obj_stop_motion(struct CtObj *sub);
u8 obj_follow_step(struct CtPair *room);
void pair_turn_and_sample(struct CtPair *room, u32 mode);
s32 obj_compare_depth(struct CtObj *a, struct CtObj *b);
void obj_update_contacts(struct CtPair *room, struct CtObj *bro, u8 skipEntities);
u8 obj_on_tile_18(struct CtObj *sub);
void update_pair_facing(struct CtPair *room, u32 a, u32 b);
void follow_anchor(struct CtPair *room, u32 n);
u8 try_engage_pair(struct CtPair *room, struct CtObj *sub, ByteArg engage, u8 zoneFlag, ByteArg flag2);
void flags_obj_update_stage(struct CtObj *sub, u8 flag);
void pair_frame_update(struct CtPair *room)
{
    s32 locked;
    s32 i;
    s32 first;
    s32 hit;
    u8 fell;
    s32 link;
    struct CtObj **entries;

    if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x2A2))
    {
        anim_set_lo7(room->subs[0]->anim368, 0x7F);
        anim_set_lo7(room->subs[1]->anim368, 0x7F);
    }
    else
    {
        anim_set_lo7(room->subs[0]->anim368, 0);
        anim_set_lo7(room->subs[1]->anim368, 0);
    }
    locked = room->flags2B8 >> 4;
    locked &= 1;
    if (room->action != 0)
    {
        if (room->flags2B8 & 0x10)
        {
            update_sub_pair(room);
            if (!(room->subs[0]->flags353 & 2))
                update_linked_pos(room->subs[0], room->entries, 0, ((room->flagsFB >> 2) ^ 1) & 1);
            if ((room->flags208 & 0x10) && !(room->subs[1]->flags353 & 2))
                update_linked_pos(room->subs[1], room->entries, 0, ((room->flagsFB >> 2) ^ 1) & 1);
            if (room->subs[1]->zVel < 0 && room->subs[1]->zStep == 0)
                room->subs[1]->zStep = room->subs[0]->zStep;
        }
        for (i = 2, entries = room->entries; i < room->count10B; i++)
            obj_try_ride_platform(room->entries[i], room->entries);
        obj_update_entities(room);
        process_obj_entries(room);
        obj_try_ride_platform(entries[0], entries);
        obj_try_ride_platform(entries[1], entries);
    }
    if (room->flagsFB & 4)
    {
        if (!(room->subs[0]->flags2B5 & 0xF) && !(room->subs[1]->flags2B5 & 0xF))
        {
            if (room->subs[0]->mode4 <= 1)
                room->subs[0]->unk35C = room->subs[0]->z + 0x1E00;
            if (room->subs[1]->mode4 <= 1)
                room->subs[1]->unk35C = room->subs[1]->z + 0x1E00;
            if (room->subs[0]->mode4 == 4 && room->subs[1]->mode4 == 4)
            {
                room->subs[0]->unk260 = 0x200;
                room->subs[1]->unk260 = 0x200;
            }
            else if (room->subs[0]->mode4 <= 1 || room->subs[1]->mode4 <= 1)
            {
                room->subs[0]->unk260 = 0x100;
                room->subs[1]->unk260 = 0x100;
            }
            if (room->subs[0]->unk23E < room->subs[0]->unk260)
            {
                room->subs[0]->unk23E += 0x10;
                if (room->subs[0]->unk23E > room->subs[0]->unk260)
                    room->subs[0]->unk23E = room->subs[0]->unk260;
            }
            else if (room->subs[0]->unk23E > room->subs[0]->unk260)
            {
                room->subs[0]->unk23E -= 8;
                if (room->subs[0]->unk23E < room->subs[0]->unk260)
                    room->subs[0]->unk23E = room->subs[0]->unk260;
            }
            room->subs[1]->unk23E = room->subs[0]->unk23E;
        }
    }
    if ((room->action >= 1 && room->action <= 5) || room->action == 10 || room->action == 11
        || room->action == 12 || room->action == 13 || room->action == 14)
    {
        switch (room->subs[0]->mode4)
        {
        case 5: case 6: case 7: case 8: case 9: case 10: case 11: case 12:
        case 58: case 62: case 63: case 70: case 71: case 72:
            update_sub_state(room, room->subs[0]);
            break;
        default:
            follow_obj_move_step(room, room->followD0);
            {
                struct CtObj *s = room->subs[0];

                if (s->mode4 == 3 || s->mode4 == 4)
                {
                    s32 floor = (room->flagsFB & 4) ? -0x200 : 0;

                    if (floor != 0 && s->unk258 < floor)
                        s->unk258 = floor;
                }
            }
            child_forward_obj_step_motion(room->subs[0], room->entries);
            if (room->subs[0]->mode4 == 4 && !(room->subs[0]->flags2B5 & 0xF))
            {
                if (((struct CtLo3 *)&room->subs[0]->bits214)->lo3 == 4 && (room->subs[0]->sprite294->flags12 & 8)
                    && --room->subs[0]->count355 == 0)
                    ((struct CtLo3 *)&room->subs[0]->bits214)->lo3 = 5;
                if (room->subs[0]->z + room->subs[0]->zStep > room->subs[0]->unk35C)
                    room->subs[0]->zStep = room->subs[0]->unk35C - room->subs[0]->z;
            }
            break;
        }
        if (!(room->flags2B8 & 0x10))
            update_sub_frame(room, room->subs[0]);
        if ((room->subs[0]->flags35B & 8) && room->subs[0]->mode4 <= 4)
        {
            hit = obj_find_hit_entry(room, room->subs[0]);
            if (hit != -1)
            {
                if ((room->subs[0]->aux36C->flags12 & 0x20) || room->subs[0]->aux36C->kind16 != 0x54)
                {
                    obj_setup_aux_1054(room->subs[0]);
                    serial_schedule(0, 0x1E, 0);
                }
                if (hit & 0x80)
                {
                    room->subs[0]->aux36C->unk4 = 0xB3;
                    room->subs[0]->aux36C->unk6 = 0xB3;
                }
                else
                {
                    room->subs[0]->aux36C->unk4 = 0x100;
                    room->subs[0]->aux36C->unk6 = 0x100;
                }
            }
            else
            {
                struct CtAux *aux = room->subs[0]->aux36C;

                if (!(aux->flags12 & 0x20) && aux->kind16 == 0x54)
                {
                    unlink_d54(aux);
                    serial_enter_phase_1();
                }
            }
        }
        mark_link_entry(room, room->subs[0]);
        if (!(room->flags2B8 & 0x10))
        {
            if (!locked)
                queue_sub_motion(room);
            if (!(room->flags2B8 & 0x10) && (room->subs[0]->flags353 & 8) && room->subs[0]->unk25C == -1
                && !(room->subs[0]->flags2B5 & 7))
                update_facing_bits(room->subs[0]);
        }
        if (room->flags208 & 0x10)
        {
            struct CtObj *s = room->subs[1];

            if (!(s->bits214 & 0x180))
            {
                struct CtSprite *spr = s->sprite294;

                s->unk239 = spr->frame20 = (s->mode4 == 1) ? (u8)(s->unk23E / 32) : (u8)(room->flagsFB >> 3);
            }
        }
        switch (room->subs[1]->mode4)
        {
        case 5: case 6: case 7: case 8: case 9: case 10: case 11: case 12:
        case 58: case 62: case 63: case 70: case 71: case 72:
            update_sub_state(room, room->subs[1]);
            break;
        default:
            anchor_frame_update(room);
            {
                struct CtObj *s = room->subs[1];

                if (s->mode4 == 3 || s->mode4 == 4)
                {
                    s32 floor = (room->flagsFB & 4) ? -0x200 : 0;

                    if (floor != 0 && s->unk258 < floor)
                        s->unk258 = floor;
                }
            }
            child_forward_obj_step_motion(room->subs[1], room->entries);
            if (room->subs[1]->mode4 == 4 && !(room->subs[1]->flags2B5 & 0xF))
            {
                if (((struct CtLo3 *)&room->subs[1]->bits214)->lo3 == 4 && (room->subs[1]->sprite294->flags12 & 8)
                    && --room->subs[1]->count355 == 0)
                    ((struct CtLo3 *)&room->subs[1]->bits214)->lo3 = 5;
                if (room->subs[1]->z + room->subs[1]->zStep > room->subs[1]->unk35C)
                    room->subs[1]->zStep = room->subs[1]->unk35C - room->subs[1]->z;
            }
            break;
        }
        if (!(room->flags208 & 0x10))
        {
            update_sub_frame(room, room->subs[1]);
            if (!(room->flags2B8 & 0x10) && (room->subs[1]->flags353 & 8))
                update_facing_bits(room->subs[1]);
            scan_ledge_contact(room, room->subs[0]);
            scan_ledge_contact(room, room->subs[1]);
        }
        else if (!(room->flags2B8 & 0x10))
        {
            if (room->subs[1]->flags20C & 0x60)
            {
                struct CtObj *s = room->subs[1];
                struct CtListMethod *m = &s->vt338->list60;
                m->fn((u8 *)s + m->thisOffset, &room->entries[((struct CtBit2 *)&room->flags208)->bit2], 1, 0);
            }
            if (((struct CtMid *)&room->state246)->mid == 3 && room->pStart != 0)
            {
                struct CtObj *s = room->subs[1];
                struct CtListMethod *m = &s->vt338->list60;
                m->fn((u8 *)s + m->thisOffset, &room->entries[room->pStart], room->pCount, 0);
            }
            if (room->aStart != 0)
            {
                struct CtObj *s = room->subs[1];
                struct CtListMethod *m = &s->vt338->list60;
                m->fn((u8 *)s + m->thisOffset, &room->entries[room->aStart], room->aCount, 0);
            }
            if (room->eStart != 0)
                first = room->eStart;
            else if (room->fStart != 0)
                first = room->fStart;
            else if (room->dStart != 0)
                first = room->dStart;
            else
                first = 0;
            if (first > 0)
            {
                struct CtObj *s = room->subs[1];
                struct CtListMethod *m = &s->vt338->list60;
                m->fn((u8 *)s + m->thisOffset, &room->entries[first], room->count10B - first, 0);
            }
            if ((room->subs[1]->flags2B5 & 8) && room->subs[1]->unk25C == -1)
            {
                obj_stop_motion(room->subs[1]);
                room->subs[1]->unk23E = room->subs[0]->unk23E;
            }
            {
                struct CtObj *s = room->subs[1];
                struct CtMethod *step = &s->vt338->step68;
                step->fn((u8 *)s + step->thisOffset);
            }
            fell = obj_follow_step(room);
            update_linked_pos(room->subs[1], room->entries, 0, 0);
            if (!(room->subs[0]->bits26 & 0xC) && !(room->subs[1]->bits26 & 0xC)
                && ((room->subs[0]->bits4E & 0xC) == 0xC || (room->subs[1]->bits4E & 0xC) == 0xC))
            {
                room->subs[1]->x = room->subs[1]->unk34;
                room->subs[1]->y = room->subs[1]->unk38;
                pair_turn_and_sample(room, 0);
            }
            sync_mode_353((struct SyncPair *)room);
            if (fell)
                room->subs[1]->zStep = 0;
            if ((room->flags208 & 0x20)
                && ((room->subs[1]->zVel == 0 && room->subs[1]->zStep > 0
                     && room->subs[1]->z + room->subs[1]->zStep <= room->subs[1]->unk3C)
                    || room->subs[0]->z == room->subs[1]->z))
                ((struct CtBit5 *)&room->flags208)->bit5 = 0;
            if ((room->flags208 & 0x10) && !(room->subs[0]->flags359 & 0x10) && room->subs[1]->unk25C == -1
                && room->subs[0]->z + room->subs[0]->zStep < room->subs[1]->z + room->subs[1]->zStep
                && obj_compare_depth(room->subs[0], room->subs[1]))
                ((struct CtBit5 *)&room->flags208)->bit5 = 1;
            scan_ledge_contact(room, room->subs[0]);
        }
        if (!(room->flagsF9 & 0x30))
        {
            obj_update_contacts(room, room->subs[0], room->flags209 & 1);
            obj_update_contacts(room, room->subs[1], room->flags209 & 1);
        }
        if (room->action == 2 && (room->flags208 & 0x18) == 8 && ((struct CtMid *)&room->state246)->mid != 3
            && !obj_on_tile_18(room->subs[1])
            && (room->subs[0]->zStep == 0 || room->subs[0]->unk1 != -1)
            && (room->subs[1]->zStep == 0 || room->subs[1]->unk1 != -1)
            && (room->subs[0]->z + room->subs[0]->zStep == room->subs[1]->z + room->subs[1]->zStep
                || (((struct SyncSel *)&room->subs[0]->bits26)->sel & ((struct SyncSel *)&room->subs[1]->bits26)->sel) != 0))
        {
            s32 other;

            link = ((struct CtLink *)&room->subs[0]->link)->idx;
            other = ((struct CtBit2 *)&room->flags208)->bit2;
            if (link == (other ^ 1)
                && ((struct CtLink *)&room->subs[0]->link33D)->idx == link && room->subs[0]->unk342 == -1)
            {
                obj_shift_state_slots(room->subs[0]);
                room->subs[1]->anim368->unk0 = room->subs[0]->anim368->unk0;
                if (room->subs[0]->anim368->unk14 != -1)
                {
                    room->subs[0]->anim368->unk10 = room->subs[0]->anim368->unk14;
                    room->subs[0]->anim368->unk14 = 0xFF;
                }
                if (room->subs[1]->anim368->unk14 != -1)
                {
                    room->subs[1]->anim368->unk10 = room->subs[1]->anim368->unk14;
                    room->subs[1]->anim368->unk14 = 0xFF;
                }
                update_pair_facing(room, 1, 1);
                follow_anchor(room, 0);
            }
        }
        if (!(room->flags209 & 1)
            && try_engage_pair(room, room->subs[0], (u8)1, ((room->flagsFB >> 2) ^ 1) & 1, (u8)0))
        {
            struct CtObj *a = room->subs[0];
            struct CtObj *b;

            a->unk244 = 0;
            a->unk242 = 0;
            b = room->subs[1];
            b->unk244 = 0;
            b->unk242 = 0;
        }
    }
    else
    {
        process_obj_entries(room);
        obj_shift_state_slots(room->subs[0]);
        obj_shift_state_slots(room->subs[1]);
    }
    if (room->subs[0]->mode4 <= 4)
        flags_obj_update_stage(room->subs[0], (room->flagsFB >> 2) & 1);
    if (room->subs[1]->mode4 <= 4)
        flags_obj_update_stage(room->subs[1], (room->flagsFB >> 2) & 1);
    if ((room->flagsFB & 4) && (room->flags208 & 0x10)
        && !(room->subs[0]->flags2B5 & 0xF) && !(room->subs[1]->flags2B5 & 0xF)
        && room->subs[0]->mode4 <= 1 && room->subs[1]->mode4 <= 1
        && (room->subs[0]->unk2C == 4 || room->subs[1]->unk2C == 4))
        pair_turn_and_sample(room, 0);
}

void obj_advance_motion(struct CtObj *obj);
s32 snap_to_tile_edge(struct CtObj *obj);
void update_linked_pos(struct CtObj *obj, struct CtObj **table, u8 a, u8 b);
/* Refreshes one sub-object of a room for the frame: hands it the room's entry lists to
 * process (the held object first, when it's holding one), advances its motion and step,
 * then snaps it to the tile edge and updates its linked position. */
void update_sub_frame(struct CtPair *room, struct CtObj *bro)
{
    s32 firstIndex;

    if (bro->flags35B & 0x10)
    {
        if (bro->held388 != NULL)
        {
            struct CtListMethod *m = &bro->vt338->list60;
            m->fn((u8 *)bro + m->thisOffset, &bro->held388, 1, 0);
        }
        {
            struct CtListMethod *m = &bro->vt338->list60;
            m->fn((u8 *)bro + m->thisOffset, room->entries, room->count10B, 1);
        }
    }
    else
    {
        if (!(room->flags209 & 1) && room->pStart != 0)
        {
            struct CtListMethod *m = &bro->vt338->list60;
            m->fn((u8 *)bro + m->thisOffset, &room->entries[room->pStart], room->pCount, 0);
        }
        if (room->aStart != 0)
        {
            struct CtListMethod *m = &bro->vt338->list60;
            m->fn((u8 *)bro + m->thisOffset, &room->entries[room->aStart], room->aCount, 0);
        }
        if (room->cStart != 0 && bro->group == 1 && ((struct CtMid *)&room->state246)->mid == 4)
            firstIndex = room->cStart;
        else if (room->eStart != 0)
            firstIndex = room->eStart;
        else if (room->fStart != 0)
            firstIndex = room->fStart;
        else if (room->dStart != 0)
            firstIndex = room->dStart;
        else
            firstIndex = 0;
        if (firstIndex > 0)
        {
            struct CtListMethod *m = &bro->vt338->list60;
            m->fn((u8 *)bro + m->thisOffset, &room->entries[firstIndex], room->count10B - firstIndex, 0);
        }
    }
    obj_advance_motion(bro);
    {
        struct CtMethod *step = &bro->vt338->step68;
        step->fn((u8 *)bro + step->thisOffset);
    }
    snap_to_tile_edge(bro);
    update_linked_pos(bro, room->entries, 0, 0);
}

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
        obj_push_out(bro, room->entries[bro->group ^ 1]);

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
            if (obj_push_out(bro, entity))
            {
                ((struct CtLink *)&bro->link)->contact = 0;
                break;
            }
            partner = entity->partner;
            if (partner != NULL && (partner->flags20C & CT_ACTIVE) && obj_push_out(bro, partner))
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
            if (obj_push_out(bro, *slot) && !(bro->flags358 & 8))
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
            if (obj_push_out(bro, *dSlot))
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
            obj_set_slot_value(bro, 1);
            advance_anim_frame(room, bro, (bro->mode352 & 0x80) ? 0 : ((struct CtBit4 *)&room->flags208)->bit4, 0);
        }
        else if ((bro->mode352 & 0x80) && state == 3)
        {
            obj_set_slot_value(bro, 2);
            advance_anim_frame(room, bro, (bro->mode352 & 0x80) ? 0 : ((struct CtBit4 *)&room->flags208)->bit4, 0);
        }
        else
        {
            if (bro->prevState == bro->state)
                return;
            obj_shift_state_slots(bro);
            advance_anim_frame(room, bro, (bro->mode352 & 0x80) ? 0 : ((struct CtBit4 *)&room->flags208)->bit4, 0);
        }
        return;
    }
    obj_shift_state_slots(bro);
}
