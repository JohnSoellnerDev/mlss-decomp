/* Brother follow motion: room contacts, the follower step, facing and anchors, sub-object
 * states, pair ring movement and the test-level check. */

#include "global.h"
#include "struct/room.h"
#include "struct/obj_list_head.h"
#include "struct/follow_obj.h"
#include "struct/bits35_b.h"
#include "struct/bits20_a.h"
#include "struct/bits20_d.h"
#include "struct/bits33_c.h"
#include "struct/bits246.h"
#include "struct/bits24.h"
#include "struct/sys.h"
#include "struct/entry.h"
#include "struct/bit5_bits.h"
#include "struct/bit3_bits.h"
#include "struct/bit6_bits.h"
#include "struct/mid4_bits.h"
#include "struct/bit1_bits.h"
#include "struct/bit4_bits.h"
#include "struct/bit2_bits.h"
#include "field/obj_flags.h"
#include "hero/hero_follow.h"
#include "field/obj_boxes.h"
#include "field/obj_child_forward.h"
#include "structs.h"
#include "field/obj_motion.h"
#include "field/pair_moves.h"
#include "gfx/sprite_parts.h"
#include "scene/entity_update.h"
#include "scene/obj_blocks.h"
#include "field/obj_collision.h"
#include "field/pair_sub_actions.h"
#include "scene/scene_obj_state.h"
#include "system/agb_main.h"
#include "system/ram_routines.h"
#include "field/map_loader.h"
#include "field/obj_move.h"
#include "field/pair_ab_step.h"
#include "field/pair_frame4_step.h"
#include "field/pair_state_4d_64.h"
#include "field/pair_state_6c_76.h"
#include "field/pair_state_77_7f.h"
#include "field/pair_state_80_8f.h"
#include "field/pair_state_90_9f.h"
#include "field/pair_steps.h"
#include "scene/pair_frame.h"
#include "scene/scene_modes.h"
#include "text/text_window.h"
#include "field/obj_tile_collide.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "struct/pair_anim_src.h"
#include "struct/ct_link.h"
#include "struct/ct_mid.h"
#include "struct/ct_sprite.h"
#include "struct/ct_anim.h"
#include "struct/ct_aux.h"
#include "struct/ct_obj.h"
#include "struct/ct_list_method.h"
#include "struct/ct_method.h"
#include "struct/ct_vtable.h"
#include "struct/ct_pair.h"
#include "struct/pair_mode_bits.h"
#include "struct/sprite.h"

extern const u8 gDirMask[];

#define CT_NO_CONTACT -1

// CtObj.flags20C
#define CT_ACTIVE         0x01 // takes part in collisions
#define CT_BUMPS_PARTNER  0x40 // collides with the other brother (CtPair.entries[group ^ 1])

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

struct CtBit4
{
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 hi : 3;
} __attribute__((packed));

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


struct FollowFrame
{
    u8 first;
    u8 unk1;
    u8 kind;
    u8 filler3;
    u16 half4;
    u8 filler6[0x10 - 0x6];
    u8 slot10[2];
    u8 unk12;
    u8 filler13;
    u8 unk14;
    u8 unk15;
    u8 state16;
};

struct FollowSrc
{
    u8 filler0[8];
    u8 *tiles;
};

struct FollowAnim
{
    u8 filler0[0x10];
    struct FollowSrc *src10;
};

/* A point the pair's lead steers towards (FollowObj.anchors) */
struct AnchorPos
{
    s32 x;
    s32 y;
};

struct FollowVtSlot
{
    s16 offset;
    u16 filler2;
    void (*fn)();
};

struct FollowVtbl
{
    u8 filler0[0x38];
    struct FollowVtSlot step38;
};

struct Bits351
{
    u8 filler0[0x351];
    u8 low6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
} __attribute__((packed));

/* unk358 bits 4-11: the anchor's index into the owner's anchor table (+0x23C) */
struct Bits358
{
    u8 filler0[0x358];
    u16 lo4 : 4;
    u16 index : 8;
    u16 hi4 : 4;
};

extern u8 gRomFacingTable[];

/* A part's target position (+0x34; overlaps the end of FollowObj.subs) */
struct FollowTarget
{
    u8 filler0[0x34];
    s32 x;
    s32 y;
    s32 h;
};

struct Bits20B
{
    u8 filler0[0x20B];
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 mid2 : 2;
    u8 bit7 : 1;
} __attribute__((packed));

struct BitsFB
{
    u8 filler0[0xFB];
    u8 lo2 : 2;
    u8 bit2 : 1;
    u8 hi5 : 5;
} __attribute__((packed));

/* the low byte of unk358 */
struct Bits358Lo
{
    u8 filler0[0x358];
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 hi4 : 4;
} __attribute__((packed));

struct Bits20C
{
    u8 filler0[0x20C];
    u8 low6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
} __attribute__((packed));

u32 obj_follow_step(struct FollowObj *obj)
{
  u32 result;
  s32 dx;
  s32 dy;
  u32 wasHeld;
  u32 held;
  u8 *flags;
  s16 *limit;
  struct FollowObj *lead;
  struct FollowObj *partner;
  struct FollowFrame *frame;
  s32 count;
  u32 ok;
  u32 mode;
  result = 0;
  if (obj->unk208 & 0x10)
  {
    if ((obj->partA->posX != ((struct FollowTarget *) obj->partA)->x) || (obj->partA->posY != ((struct FollowTarget *) obj->partA)->y))
    {
      dx = obj->partA->posX - obj->partB->posX;
      dy = obj->partA->posY - obj->partB->posY;
      flags = ((u8 *) obj) + 0x20A;
      held = *flags;
      wasHeld = (held >> 2) & 1;
      {
        u32 cleared = ~4;

        cleared &= held;
        *flags = cleared;
      }
      do
      {
        limit = &obj->unk240;
      } while (0);
      if (dx > (*limit))
      {
        obj->partA->posX = obj->partB->posX + (*limit);
        *flags |= 4;
      }
      if (dx < (-(*limit)))
      {
        obj->partA->posX = obj->partB->posX - (*limit);
        *flags |= 4;
      }
      if (dy > (*limit))
      {
        obj->partA->posY = obj->partB->posY + (*limit);
        *flags |= 4;
      }
      if (dy < (-(*limit)))
      {
        obj->partA->posY = obj->partB->posY - (*limit);
        *flags |= 4;
      }
      if ((*flags) & 4)
      {
        pair_turn_and_sample((struct SceneObj *)obj, 0);
        if ((obj->partA->posX == ((struct FollowTarget *) obj->partA)->x) && (obj->partA->posY == ((struct FollowTarget *) obj->partA)->y))
        {
          if ((((obj->partA->unk14 == ((struct FollowTarget *) obj->partA)->h) && (obj->partA->unk18 == 0)) && (obj->partB->unk18 == 0)) && ((obj->partB->unk14 + 0x1000) >= obj->partA->unk14))
          {
            count = obj->unk26C + 1;
            obj->unk26C = count;
            ok = 0;
            mode = obj->flags246 & 0x1C;
            if ((((mode == 8) || (mode == 0xC)) && (((s8) count) == 10)) && anchor_tile_matches((struct SceneObj *)obj, mode != 8))
            {
              ok = 1;
            }
            if (ok)
            {
              struct FollowObj *sub;

              set_sub_pair_mode((struct SceneObj *)obj, 0, 1, 1);
              sub = obj->partB;
              sub->unk260 = obj->unk100;
              sub->speed = obj->unk100;
              obj->partB->ptr294->animSpeed = (obj->partB->unk239 = obj->flagsFB >> 3);
              obj->partB->offX = (obj->partB->offY = 0);
              lead = obj->partA;
              partner = obj->partB;
              ((struct Bits20C *) partner)->bit6 = 1;
              ((struct Bits20C *) partner)->bit7 = 1;
              ((struct Bits20C *) lead)->bit6 = 1;
              ((struct Bits20C *) lead)->bit7 = 1;
            }
          }
          else
          {
            obj->unk26C = 0;
          }
        }
        else
        {
          obj->unk26C = 0;
        }
      }
      else
      {
        obj->unk26C = result;
        if (wasHeld)
        {
          obj->partB->posX = ((struct FollowTarget *) obj->partB)->x;
          obj->partB->posY = ((struct FollowTarget *) obj->partB)->y;
          pair_turn_and_sample((struct SceneObj *)obj, 0);
        }
      }
    }
    else
    {
      obj->unk26C = count;
      obj->unk26C = result;
    }
    if (((s8) obj->unk26C) == 0)
    {
      frame = obj->partB->frame;
      if (((s8) frame->unk15) != (-1))
      {
        frame->slot10[1] = frame->unk15;
        obj->partB->frame->unk15 = 0xFF;
      }
    }
  }
  return result;
}

/*
 * Points obj's lead part (partA) in direction dir (0-255, 8 sectors) and sets its move
 * offsets: the sector's unit vector from gDirVectors times its speed (8.8 fixed point),
 * halved per step of the slow-down level in bits 2-3 of flags353, rounded away from 0
 * to a whole multiple of 0x40.
 */
void set_dir_and_offsets(struct FollowObj *obj, u8 dir)
{
    s16 *vec;
    s32 dx;
    s32 dy;
    u32 slowShift;

    obj->partA->dir2 = dir;
    vec = &gDirVectors[((dir >> 5) & 7) << 1];
    dx = (obj->partA->speed * vec[0]) / 0x100;
    slowShift = ((u32)obj->partA->flags353 << 26) >> 30;
    dx >>= slowShift;
    dy = (obj->partA->speed * vec[1]) / 0x100;
    dy >>= slowShift;
    if (dx > 0)
        dx = (dx + 0x3F) & -0x40;
    else if (dx < 0)
    {
        dx = -dx;
        dx = (dx + 0x3F) & -0x40;
        dx = -dx;
    }
    if (dy > 0)
        dy = (dy + 0x3F) & -0x40;
    else if (dy < 0)
    {
        dy = -dy;
        dy = (dy + 0x3F) & -0x40;
        dy = -dy;
    }
    obj->partA->offX = dx;
    obj->partA->offY = dy;
}

/* Steers obj's lead part (partA) from the held keys: a d-pad direction sets its move offsets.
 * With no direction held, a lead in rate 4 slides on with its saved offsets (unk362/unk364),
 * which shrink by 8 towards 0 each frame along with its speed (copied to partB); otherwise
 * it stops. */
void follow_obj_move_step(struct FollowObj *obj, u16 *keys)
{
    struct FollowObj *lead;
    u32 zero;
    u32 dpad;
    s32 dir;
    u16 old;

    if ((obj->flags2B8 & 0x10) != 0)
        return;
    lead = obj->partA;
    if ((lead->flags2B5 & 7) != 0)
        return;
    /* zero: bit 6 of flags351, which is clear inside this block */
    if (obj->unk12A == 2 && (zero = lead->flags351 & 0x40) == 0 && keys != 0)
    {
        dpad = (*keys & 0xF0) >> 4;
        dir = gNibbleDirTable[dpad];
        if (dir != 0xFF)
        {
            set_dir_and_offsets(obj, dir);
            return;
        }
        if (lead->rate4 == 4)
        {
            lead->offX = lead->unk362;
            obj->partA->offY = obj->partA->unk364;
            {
                s32 offX;

                old = obj->partA->offX;
                offX = obj->partA->offX;
                if (offX > 0)
                {
                    obj->partA->offX = old - 8;
                    if (obj->partA->offX < 0)
                        obj->partA->offX = zero;
                }
                else if (offX < 0)
                {
                    obj->partA->offX = old + 8;
                    if (obj->partA->offX > 0)
                        obj->partA->offX = zero;
                }
            }
            old = obj->partA->offY;
            dir = obj->partA->offY;
            if (dir > 0)
            {
                obj->partA->offY = old - 8;
                if (obj->partA->offY < 0)
                    obj->partA->offY = 0;
            }
            else if (dir < 0)
            {
                obj->partA->offY = old + 8;
                if (obj->partA->offY > 0)
                    obj->partA->offY = 0;
            }
            obj->partA->speed = (u16)obj->partA->speed - 8;
            if (obj->partA->speed < 0)
                obj->partA->speed = 0;
            obj->partB->speed = obj->partA->speed;
        }
        else
        {
            lead->offX = zero;
            obj->partA->offY = zero;
        }
        return;
    }
    obj->partA->offX = 0;
    obj->partA->offY = 0;
}

/* Turns the pair's moving part to face its anchor point: if the part can move (flags2B5 low bits
   clear) and the pair's flags allow it, its anchor index is advanced by its speed, and its offset
   and facing (8 directions, dir2) are set from the anchor's position on the path. Otherwise the
   pair's facing is updated instead. */
void anchor_frame_update(struct FollowObj *obj)
{
    struct FollowObj *moving;
    struct FollowObj *partner;
    u32 dir;
    u32 index;
    s32 dy;
    u32 angle;

    if ((((u8 *)obj)[0x20B] & 4) == 0)
    {
        moving = obj->partB;
        partner = obj->partA;
        dir = 0;
    }
    else
    {
        partner = obj->partB;
        moving = obj->partA;
        dir = 4;
    }
    if ((moving->flags2B5 & 7) != 0)
        return;
    if ((moving->flags351 & 0x40) == 0 && (obj->unk208 & 0x10) != 0
        && ((((u8 *)partner)[0x359] & 0x10) != 0 || (obj->unk208 & 0x20) != 0))
    {
        ((struct Bits358 *)moving)->index = (((u32)moving->unk358 << 20) >> 24)
            + (moving->speed >> (((u32)moving->flags353 << 26) >> 30)) / 0x40;
        index = ((struct Bits358 *)moving)->index;
        moving->offX = (*(struct AnchorPos **)((u8 *)obj + 0x23C))[index].x - moving->posX;
        dy = (*(struct AnchorPos **)((u8 *)obj + 0x23C))[((struct Bits358 *)moving)->index].y - moving->posY;
        moving->offY = dy;
        if (moving->offX != 0 || moving->offY != 0)
        {
            angle = arc_tan2((s16)-dy, moving->offX);
            dir += gRomFacingTable[(angle << 16) >> 28];
            dir &= 7;
            moving->dir2 = dir << 5;
            if (((u32)(moving->unk214 << 29) >> 29) > 2)
                ((struct Low3Bits *)&moving->state)->low3 = dir;
        }
    }
    else
    {
        update_pair_facing(obj, 0, 1);
    }
}

/* Slides obj's Y offset by 8 per frame: towards -0x38 while A, B, Left and Right are all disabled
 * in gSys (or unk20A bits 7-8 force it with 0x100), back towards 0 while any of them is enabled
 * (or forced with 0x80). */
void step_offset_244(struct FollowObj *obj)
{
    u32 force;
    u32 raw;
    s32 offY;
    u32 raw2;
    s32 offY2;

    force = obj->unk20A & 0x180;
    if (force == 0x100
        || (force == 0 && (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT)) == 0))
    {
        raw = (u16)obj->offY;
        offY = obj->offY;
        if (offY > -0x38)
            obj->offY = raw - 8;
    }
    else
    {
        force = obj->unk20A & 0x180;
        if (force == 0x80
            || (force == 0 && (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT)) != 0))
        {
            raw2 = (u16)obj->offY;
            offY2 = obj->offY;
            if (offY2 < 0)
                obj->offY = raw2 + 8;
        }
    }
}

/* Stores a frame count for part `idx` of obj (obj->subs[idx]) in its frame's slot10 (the slot of
 * the other bro: index !(flags352 bit 7)), one less than `count` if it is above 0 and that part is
 * bro 1 or the pair doesn't move together (unk208 bit 4), and one less anyway in action 0x0A.
 * Then queues a DMA of that frame kind's tiles (gRomTileOfsB[kind] tiles from tile
 * gRomTileOfsA[kind] of obj's animation) to OBJ VRAM 0x06010DC0 + the part's bank54 * 0x400. */
void obj_anim_tick_queue_tiles(struct FollowObj *obj, u32 idx, s32 count)
{
    struct FollowObj *part = obj->subs[idx];
    struct FollowFrame *frame = part->frame;
    const u8 *tileStart;
    u32 kind;
    u32 firstTile;
    struct FollowSrc *src;

    if ((part->flags352 & 0x80) != 0)
    {
        if (count > 0)
            count--;
    }
    else
    {
        if ((obj->unk208 & 0x10) == 0 && count > 0)
            count--;
        else if (frame->first == 0x0A)
            count--;
    }
    frame->slot10[((part->flags352 >> 7) ^ 1)] = count;
    src = obj->anim->src10;
    tileStart = gRomTileOfsA;
    kind = part->frame->kind;
    firstTile = tileStart[kind];
    /* 0x20 bytes per 4bpp tile */
    dma_copy_or_queue(src->tiles + (firstTile << 5), (void *)(0x06010DC0 + (part->bank54 << 10)),
        gRomTileOfsB[kind] << 5, 0x20, 0);
}

/* Stops the bros pair: clears the lead's (partA) move offsets when stopLead is set, and the
 * follower's (partB) when stopFollower is set. When the pair moves together (unk208 bit 4)
 * the follower is then turned to face the lead (one of 8 directions, via gRomFacingTable);
 * a follower in a mode above 2 (unk214 bits 0-2) gets that direction in unk24 too. */
void update_pair_facing(struct FollowObj *obj, u8 stopLead, u8 stopFollower)
{
    struct FollowObj *follower = obj->partB;
    struct FollowObj *lead = obj->partA;
    s32 dx = 0; /* also the 0 the offsets are cleared with */
    s32 dy;
    u32 angle;
    u8 dir;

    if (stopLead != 0)
    {
        lead->offX = dx;
        lead->offY = dx;
    }
    if (follower != NULL && stopFollower != 0)
    {
        follower->offX = dx;
        follower->offY = dx;
        if (obj->unk208 & 0x10)
        {
            dx = lead->posX - follower->posX;
            dy = lead->posY - follower->posY;
            if (dx != 0 || dy != 0)
            {
                angle = arc_tan2((s16)-dy, (s16)dx);
                /* the angle's top 4 bits (16 sectors) map to a direction 0-7 */
                dir = gRomFacingTable[(angle << 16) >> 28];
                follower->dir2 = (dir & 7) << 5;
                if (((u32)(follower->unk214 << 29) >> 29) > 2)
                    ((struct Low3Bits *)&follower->state)->low3 = dir;
            }
        }
    }
}

/* Per-frame state update for a follower: the sub-object's frame kind picks which entry routine runs (start the motion, the slot or aux stage, or the sub-object's own tick). Kind 0 plays the start sound unless the follower is already in its idle mode. */
void obj_state_tick(struct FollowObj *obj, struct FollowObj *sub)
{
    u32 moveMode;
    u32 sfxId;

    switch (sub->frame->kind)
    {
    case 0:
        moveMode = obj->flags246 & 0x1C;
        if ((moveMode == 0 || moveMode == 8) && (obj->flagsFB & 4))
        {
            sub->unk239 = sub->ptr294->animSpeed = obj->flagsFB >> 3;
            obj_enter_stage4((struct UnitObj *)sub);
        }
        else
        {
            sub->unk239 = sub->ptr294->animSpeed = obj->flagsFB >> 3;
            obj_init_motion((struct FieldObj *)sub, sub->unk264, sub->unk266, -1);
            sub->rate4 = 2;
            if (sub->bank54 == 0)
                sfxId = (sub->flags35B & 8) ? 0x2F : 0x2B;
            else
                sfxId = 0x2B;
            set_slot_value(sfxId, -1);
        }
        break;
    case 1:
        sub->unk239 = sub->ptr294->animSpeed = obj->flagsFB >> 3;
        obj_enter_stage4_slot((struct UnitObj *)sub, (obj->flagsFB >> 2) & 1);
        break;
    case 2:
        sub->unk239 = sub->ptr294->animSpeed = obj->flagsFB >> 3;
        obj_enter_stage4_aux((struct UnitObj *)sub);
        break;
    case 8:
        sub->unk239 = sub->ptr294->animSpeed = obj->flagsFB >> 3;
        if (sub->unk33E != -1 && (obj->subs[sub->unk33E]->unk20E & 0x38) == 0x20)
            pair_switch_active_part((struct Room *)obj, (struct PairSub *)sub);
        else
            pair_sub_jump_state_3e((struct Room *)obj, (struct PairSub *)sub);
        break;
    case 10:
        sub->unk239 = sub->ptr294->animSpeed = obj->flagsFB >> 3;
        pair_part_start_move((struct Room *)obj, (struct PairSub *)sub);
        break;
    case 13:
        reset_slot_50((struct Room *)obj);
        break;
    }
}

struct Bits214
{
    u8 filler0[0x214];
    u8 low3 : 3;
    u8 rest : 5;
} __attribute__((packed));

extern const struct CountRecord gSeqTable[];

void update_sub_state(struct FollowObj *obj, struct FollowObj *sub)
{
    switch (sub->rate4)
    {
    case 0x3A:
    {
        struct FollowObj *partner;

        if (--sub->count355 != 0)
            break;
        sub->frame->first = sub->ptr388->frame->first = 0;
        sub->rate4 = sub->ptr388->rate4 = 0;
        partner = sub->ptr388;
        partner->speed = obj->unk100;
        partner->unk260 = sub->speed = obj->unk100;
        sub->unk260 = obj->unk100;
        ((struct Bits358Lo *)sub->ptr388)->bit3 = 0;
        ((struct Bits358Lo *)sub)->bit3 = 0;
        ((struct Bits351 *)sub->ptr388)->bit6 = 0;
        ((struct Bits351 *)sub)->bit6 = 0;
        ((struct Bits246 *)obj)->mid3_2 = 0;
        ((u8 *)obj)[0x20B] &= 0x7F;
        obj->unk208 |= 1;
        ((struct Bits214 *)sub)->low3 = 3;
        obj_set_id((struct UnitObj *)sub, 0x1001);
        obj_release_oam(obj->oamA8);
        pair_turn_and_sample((struct SceneObj *)obj, 0);
        break;
    }
    case 5:
    {
        u8 contact;
        struct FollowObj *entry;
        u32 kind;
        u32 record;
        struct Sprite *sprite;

        contact = 0;
        if (!(sub->flags353 & 4))
            contact = find_obj_contact((struct TileObj *)sub, 0, (struct TileObj **)obj->subs, obj->range10B);
        if ((sub->flags353 & 4) || contact != 0 || probe_obj_cells((struct TileObj *)sub, 0) != 0)
        {
            if (sub->flags35B & 8)
            {
                if (sub->flags353 & 4)
                {
                    if (sub->ptr294->frame == 4)
                        sub->rate4 = 9;
                }
                else if (contact != 0)
                {
                    entry = obj->subs[((struct Bits33C *)sub)->index];
                    kind = entry->unk20E & 0x38;
                    if (kind == 0x20 || (kind == 0x28 && test_flag_stage(obj) > (entry->unk22C & 3)))
                    {
                        sub->flags353 |= 4;
                        if ((entry->unk20E & 0x38) == 0x28)
                        {
                            serial_schedule(0, 0xF, 0);
                            set_slot_value(0x46, -1);
                        }
                    }
                    else
                        sub->rate4 = (sub->ptr294->frame == 3) ? 8 : 9;
                }
                else
                    sub->rate4 = (sub->ptr294->frame == 3) ? 6 : 7;
            }
            else
            {
                if (sub->flags353 & 4)
                {
                    if (sub->ptr294->frame == 4)
                        sub->rate4 = 9;
                }
                else if (contact != 0)
                {
                    entry = obj->subs[((struct Bits33C *)sub)->index];
                    kind = entry->unk20E & 0x38;
                    if (kind == 0x20 || (kind == 0x28 && test_flag_stage(obj) > (entry->unk22C & 3)))
                    {
                        sub->flags353 |= 4;
                        if ((entry->unk20E & 0x38) == 0x28)
                        {
                            serial_schedule(0, 0xF, 0);
                            set_slot_value(0x46, -1);
                        }
                    }
                    else
                        sub->rate4 = (sub->ptr294->frame == 3) ? 8 : 9;
                }
                else
                    sub->rate4 = (sub->ptr294->frame == 3) ? 6 : 7;
            }
        }
        if (sub->ptr294->flags.byte & 8)
            sub->rate4 = 7;
        if (sub->rate4 == 5)
            break;
        sprite = sub->ptr294;
        record = sprite->anim;
        if (sub->flags35B & 8)
        {
            if (sprite->frame == 3)
                record += 10;
            else
                record += 5;
        }
        else
        {
            if (sprite->frame == 3)
                record += 10;
            else
                record += 5;
        }
        obj_load_record(sub->ptr294, record, 0, NULL, 0);
        sub->count355 = 20;
        break;
    }
    case 6:
    case 7:
    case 8:
    case 9:
        if (sub->rate4 > 7)
            sub->rate4 -= 2;
        if (sub->count355 != 0 && --sub->count355 == 0)
        {
            obj_start_state((struct Obj *)sub);
            ((struct Bits351 *)sub->ptr388)->bit6 = 0;
        }
        break;
    case 10:
        if (sub->count355 <= 0x3B)
        {
            const struct CountRecord *rec;
            u32 i;

            sub->count355++;
            for (rec = gSeqTable, i = 0; i < 4; i++, rec++)
            {
                if (rec->count == sub->count355)
                {
                    obj_load_record(sub->aux36C, rec->record, 0, NULL, 0);
                    if (sub->count355 == 0x3B)
                    {
                        sound_stop_song(sub->bank54 == 0 ? 0x157 : 0x87);
                        set_slot_value(sub->bank54 == 0 ? 0x158 : 0x156, -1);
                    }
                }
            }
        }
        motion_obj_step_motion((struct FieldObj *)sub);
        update_linked_pos((struct Obj *)sub, (struct Obj **)obj->subs, 0, 0);
        if ((*obj->keysD0 & sub->frame->half4) && sub->unk25C == -1)
            break;
        if (sub->unk25C != -1 || sub->count355 <= 0x3B)
        {
            obj_enter_stage3_unlink((struct UnitObj *)sub);
            ((struct Bits351 *)sub->ptr388)->bit6 = 0;
            break;
        }
        sound_stop_song(sub->bank54 == 0 ? 0x158 : 0x156);
        sub->rate4 = 0xB;
        sub->vt338->step38.fn((u8 *)sub + sub->vt338->step38.offset, 1);
        sub->ptr294->flags.bits.mode = 1;
        set_slot_value(sub->bank54 == 0 ? 0x9C : 0x9A, -1);
        break;
    case 11:
        if (!(sub->ptr294->flags.byte & 8))
            break;
        if (find_obj_contact((struct TileObj *)sub, 1, (struct TileObj **)obj->subs, obj->range10B) || probe_obj_cells((struct TileObj *)sub, 1))
            sub->count355 = 5;
        else
            sub->count355 = 0x28;
        ((struct Bits214 *)sub)->low3 = 0;
        sub->rate4 = 0xC;
        obj_load_record(sub->aux36C, 5, 0, NULL, 0);
        sub->aux36C->flags.bits.mode = 1;
        break;
    case 12:
        if (sub->aux36C->anim == 5 && (sub->aux36C->flags.byte & 8))
            obj_load_record(sub->aux36C, 6, 0, NULL, 0);
        if (sub->count355 != 0 && --sub->count355 == 0)
        {
            obj_enter_stage3_unlink((struct UnitObj *)sub);
            ((struct Bits351 *)sub->ptr388)->bit6 = 0;
        }
        break;
    case 0x3E:
        if (!(sub->ptr294->flags.byte & 8))
            break;
        ((struct Bits214 *)sub)->low3 = 2;
        ((struct Bits24 *)sub)->low3 = 5;
        motion_obj_set_move_target((struct FieldObj *)sub, 0xC, 0x75 >> ((struct BitsFB *)obj)->bit2, -1);
        obj_set_id((struct UnitObj *)sub, 0x1002);
        ((struct Bits20D *)sub)->bit5 = 0;
        sub->count355 = 0;
        sub->rate4 = 0x3F;
        break;
    case 0x3F:
    {
        struct FollowObj *partner;
        u32 zero;

        sub->count355++;
        zero = 0;
        if (sub->count355 & ((2 << ((struct BitsFB *)obj)->bit2) >> ((struct Bits20A *)obj)->bit1))
            ((struct Bits24 *)sub)->low3++;
        motion_obj_step_motion((struct FieldObj *)sub);
        if (((u8 *)obj)[0x20A] & 2)
            motion_obj_step_motion((struct FieldObj *)sub);
        update_linked_pos((struct Obj *)sub, (struct Obj **)obj->subs, 0, 0);
        if (sub->unk25C != -1)
            break;
        update_pair_facing(obj, 1, 1);
        ((struct Bits214 *)sub)->low3 = 3;
        ((u8 *)obj)[0x20B] &= 0x7F;
        obj->unk208 |= 1;
        ((struct Bits246 *)obj)->mid3_2 = 0;
        sub->frame->first = zero;
        sub->rate4 = zero;
        ((struct Bits351 *)sub)->bit6 = 0;
        sub->unk260 = sub->speed = obj->unk100;
        if ((u8)(sub->ptr388->frame->first - 1) <= 1)
            sub->ptr388->frame->unk1 = 0;
        else
            sub->ptr388->frame->first = 0;
        ((struct Bits351 *)sub->ptr388)->bit6 = 0;
        if (obj->unk208 & 0x10)
            sub->ptr388->rate4 = 0;
        partner = sub->ptr388;
        partner->speed = obj->unk100;
        partner->unk260 = obj->unk100;
        if (sub->ptr388->unk25C != -1)
            sub->ptr388->unk240 = obj->unk100;
        if (obj->unk208 & 0x10)
            pair_turn_and_sample((struct SceneObj *)obj, 0);
        ((struct Bits24 *)sub)->low3 = sub->dir2 >> 5;
        ((struct Bits20B *)obj)->bit4 = 0;
        sub->frame->slot10[0] = sub->frame->unk12;
        sub->frame->unk12 = 0xFF;
        advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)sub, 0, 0);
        if (!(obj->unk208 & 0x10) && !(sub->flags352 & 0x80))
        {
            sub->frame->unk14 = sub->frame->slot10[0];
            sub->frame->slot10[0] = 0;
            advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)sub, 0, 0);
        }
        break;
    }
    case 0x46:
        if (--sub->count355 != 0)
            break;
        obj_set_id((struct UnitObj *)sub, 0x1046);
        motion_obj_set_move_target((struct FieldObj *)sub, 0x10, 0x64, (s16)obj->unk100);
        sub->rate4 = 0x47;
        break;
    case 0x47:
        motion_obj_step_motion((struct FieldObj *)sub);
        update_linked_pos((struct Obj *)sub, (struct Obj **)obj->subs, 0, 0);
        if (sub->unk25C != -1)
            break;
        sub->rate4 = 0;
        ((struct Bits351 *)sub)->bit6 = 0;
        sub->unk260 = sub->speed = 0x100 >> ((struct BitsFB *)obj)->bit2;
        sub->ptr388->rate4 = 0;
        ((struct Bits351 *)sub->ptr388)->bit6 = 0;
        ((u8 *)obj)[0x20B] &= 0x7F;
        if (!(obj->unk208 & 0x10))
            break;
        sub->ptr388->unk260 = sub->ptr388->speed = 0x100 >> ((struct BitsFB *)obj)->bit2;
        pair_turn_and_sample((struct SceneObj *)obj, 0);
        break;
    case 0x48:
        motion_obj_step_motion((struct FieldObj *)sub);
        if (((u8 *)obj)[0x20A] & 2)
            motion_obj_step_motion((struct FieldObj *)sub);
        update_linked_pos((struct Obj *)sub, (struct Obj **)obj->subs, 0, 0);
        if ((obj->unk208 & 0x10) && (sub->flags352 & 0x80))
        {
            s32 dx = sub->posX - sub->ptr388->posX;
            s32 dy = sub->posY - sub->ptr388->posY;

            if (((s32 (*)(s32))gMathRoutines)(dx * dx + dy * dy) > 0x1000)
                ((struct Bits20B *)obj)->bit3 = 1;
        }
        if (sub->unk25C == -1)
        {
            sub->vt338->step38.fn((u8 *)sub + sub->vt338->step38.offset, 1);
            if (sub->ptr388->unk25C == -1)
            {
                reset_sub_object(obj, sub);
                ((struct Bits20B *)obj)->bit4 = 0;
            }
        }
        break;
    }
}

/* Puts one part of the pair (sub) back to its idle state: unlinks its aux control (aux36C), clears
 * its animation state and flags, ends its partner's (ptr388) action, restores its speed from the
 * owner's base speed (obj->unk100) and restarts its animation. When the pair moves together
 * (obj->unk208 bit 4) the partner is reset the same way and pair_turn_and_sample runs. */
void reset_sub_object(struct FollowObj *obj, struct FollowObj *sub)
{
    u16 baseSpeed;

    unlink_d54(sub->aux36C);
    ((u8 *)obj)[0x20B] &= 0x7F; /* unk20A bit 15 */
    ((u8 *)obj)[0x208] |= 1;
    ((struct Bits246 *)obj)->mid3_2 = 0;
    ((u8 *)sub)[0x351] &= 0x7F;
    sub->frame->first = 0;
    sub->rate4 = 0;
    ((struct Bits351 *)sub)->bit6 = 0;
    /* partner in action 1 or 2: clear its sub-step, else its action */
    if ((u8)(sub->ptr388->frame->first - 1) <= 1)
        sub->ptr388->frame->unk1 = 0;
    else
        sub->ptr388->frame->first = 0;
    ((struct Bits35B *)sub)->bit6 = 0;
    baseSpeed = obj->unk100;
    sub->speed = baseSpeed;
    sub->unk260 = baseSpeed;
    sub->frame->slot10[0] = sub->frame->unk12;
    sub->frame->unk12 = 0xFF;
    advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)sub, 0, 0);
    if ((obj->unk208 & 0x10) == 0 && (sub->flags352 & 0x80) == 0)
    {
        sub->frame->unk14 = sub->frame->slot10[0];
        sub->frame->slot10[0] = 0;
        advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)sub, 0, 0);
    }
    ((struct Bits351 *)sub->ptr388)->bit6 = 0;
    if ((obj->unk208 & 0x10) != 0)
    {
        struct FollowObj *partner;

        sub->ptr388->rate4 = 0;
        advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)sub->ptr388, sub->flags352 >> 7, 0);
        partner = sub->ptr388;
        partner->speed = obj->unk100;
        partner->unk260 = obj->unk100;
        pair_turn_and_sample((struct SceneObj *)obj, 0);
    }
}

/* Per-frame step of the bros pair: unless obj or its lead bro (partA) is blocked or animFlag is 0,
 * when the partner (partB) is nearly still and the lead too (rate4 <= 1, or <= 4 when flagsFB bit 2
 * is set and its frame is of kind 0) and the lead's action button was pressed (obj_test_mode 0),
 * runs the lead's action (obj_state_tick), or clears slot 0x50 when its frame's state16 bit 7 is
 * set. Always ends by advancing the lead's animation frame. */
void obj_step_if_ready(struct FollowObj *obj, u32 animFlag)
{
    struct FollowObj *lead;
    struct FollowObj *partner;
    struct FollowObj *leadAgain;
    struct FollowFrame *frame;
    u32 pressed;

    if ((obj->flags2B8 & 0x10) != 0)
        goto advance;
    if ((obj->flags291 & 1) != 0)
        goto advance;
    lead = obj->partA;
    if ((lead->flags2B5 & 8) != 0)
        goto advance;
    if (animFlag == 0)
        goto advance;
    partner = obj->partB;
    if (partner->rate4 > 4)
        goto advance;
    if ((obj->flagsFB & 4) == 0 || lead->frame->kind != 0 || lead->rate4 > 4)
    {
        leadAgain = obj->partA;
        if (leadAgain->rate4 > 1)
            goto advance;
    }
    pressed = obj_test_mode((struct Obj *)obj, 0);
    if (((u32)pressed << 24) == 0)
        goto advance;
    lead = obj->partA;
    frame = lead->frame;
    if ((frame->state16 & 0x80) == 0)
    {
        obj_state_tick(obj, lead);
        goto advance;
    }
    reset_slot_50((struct Room *)obj);
advance:
    advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->partA, 0, animFlag);
}

struct FrameTable
{
    u8 set;         /* which sequence of tables[part] plays */
    u8 filler1;
    u8 cur;
    u8 filler3[0x1];
    u16 unk4;
    u16 unk6;
    s8 **tables[2]; /* per part (0: A, 1: B): its frame sequences, each ending in -1 */
    u8 pos[2];      /* per part: its position in its sequence */
    u8 filler12[0x14 - 0x12];
    u8 unk14;
    u8 filler15;
    u8 flags16;     /* bit 7: the frame doesn't start a state change */
};

struct SubPart
{
    u8 filler0[0x2];
    u8 kind;
    u8 filler3[0x1];
    u16 unk4;
    u8 filler6[0x6];
    s32 targetX;
    s32 targetY;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x24 - 0x1C];
    u8 rate24 : 3;
    u8 rateHi24 : 5;
    u8 filler25[0x1];
    u8 flags26;
    u8 filler27[0xD];
    s32 curX;
    s32 curY;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x54 - 0x44];
    u8 unk54;
    u8 filler55[0x20C - 0x55];
    u8 flags20C;
    u8 flags20D;
    u8 filler20E[0x6];
    u8 flags214;
    u8 filler215[0x23];
    s8 unk238;
    u8 unk239;      /* copy of the pair's unkFA bits 11-15, also put in unk294[0x20] */
    u8 filler23A[0x4];
    u16 unk23E;
    u8 filler240[0x2];
    u16 unk242;
    u16 unk244;
    u8 filler246[0x16];
    s32 unk25C;
    u8 filler260[0x4];
    s16 unk264;
    s16 unk266;
    u8 filler268[0x10];
    u16 halfW278;
    u8 filler27A[0x2];
    u16 halfH27C;
    u8 filler27E[0x16];
    u8 *unk294;
    u8 filler298[0x1D];
    u8 flags2B5;
    u8 flags2B6;
    u8 filler2B7[0x9A];
    u8 flags351;
    u8 flags352;
    u8 flags353lo : 4;
    u8 slow353 : 2; /* unk23E is shifted right by this (queue_sub_motion) */
    u8 flags353hi : 2;
    u8 filler354[0x4];
    u8 flags358lo : 3;
    u8 bit358_3 : 1;
    u8 flags358hi : 4;
    u8 flags359;
    u8 filler35A;
    u8 flags35B;
    u8 filler35C[0xC];
    struct FrameTable *frames;
};

/* SubPart.unk4: the part's mode. */
#define SUB_MODE_FOLLOW 0xD /* moves along with the pair's entries (dispatch_sub_state) */

/* Bits 3-6 of a map tile's first byte (tile_ptr_at): the tile's kind. */
#define TILE_KIND_MASK 0x78

/* The same eight bits of a flag byte, declared as u16 bit fields: the stores still use ldrb/strb,
 * but the masks are built as words, so a store of 1 shares its register with the other masks. */
struct Bits8H
{
    u16 b0 : 1;
    u16 b1 : 1;
    u16 b2 : 1;
    u16 b3 : 1;
    u16 b4 : 1;
    u16 b5 : 1;
    u16 b6 : 1;
    u16 b7 : 1;
};

/* SceneObj's flag bytes 0xF8 and 0x208 as bits at their own offsets: reads through a 4-byte view
 * struct like Bits8 become word loads, through this one they stay byte loads. */
struct PairFlagBits
{
    u8 filler0[0xF8];
    u8 f8lo6 : 6;
    u8 f8bit6 : 1;
    u8 f8bit7 : 1;
    u8 fillerF9;
    u16 faLo5 : 5;  /* unkFA as bits: bits 5-9 are read with ldrh, bit 10 with ldrb (0xFB) */
    u16 faMid5 : 5;
    u16 faBit10 : 1;
    u16 faHi5 : 5;
    u8 fillerFC[0x208 - 0xFC];
    u8 b0 : 1;
    u8 b1 : 1;
    u8 lead : 1; /* which of entries[0], [1] is subA (the other is subB) */
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
};

struct PairFlagBits32
{
    u8 filler0[0xF8];
    u32 f8lo6 : 6;
    u32 f8bit6 : 1;
    u32 f8bit7 : 1;
    u8 fillerF9;
    u32 faLo5 : 5;
    u32 faMid5 : 5;
    u32 faBit10 : 1;
    u32 faHi5 : 5;
    u8 fillerFC[0x208 - 0xFC];
    u32 b0 : 1;
    u32 b1 : 1;
    u32 lead : 1;
    u32 b3 : 5;
};

/* SubPart's halfword at 0x358 as bits, at its own offset (so it is read with ldrh). */
struct SubPartBits358
{
    u8 filler0[0x358];
    u16 lo4 : 4;
    u16 mid8 : 8;
    u16 hi4 : 4;
};

/* What SubPart.unk294 points to, as far as this file uses it. */
struct SubSprite294
{
    u8 filler0[0x20];
    u8 level20;
};

struct RateVec
{
    s32 x;
    s32 y;
};


/* Steps the state slots and the animation of A (bit 0) and/or B (bit 1). */
static inline void pair_shift_advance(struct Room *obj, u32 which)
{
    if ((which & 1) != 0)
    {
        obj_shift_state_slots((struct Obj *)((struct SubPart *)obj->subA));
        advance_anim_frame((struct SceneObj *)obj, ((struct SubPart *)obj->subA), 0, 0);
    }
    if ((which & 2) != 0)
    {
        obj_shift_state_slots((struct Obj *)((struct SubPart *)obj->subB));
        advance_anim_frame((struct SceneObj *)obj, ((struct SubPart *)obj->subB), (((u32)obj->flags208 << 27) >> 31), 0);
    }
}

/* Per-frame stage update for a pair object: while the pair is active and subB's frame table allows
 * it, starts the stage routine for subB's current frame (the mode in flags246 picks the entry), then
 * advances the animation frame and clears the slot when the pair's mode is 3. */
void entity_update_obj_update_stage(struct SceneObj *obj, u32 active)
{
    struct FrameTable *frames;
    u32 stageMode;
    u32 spriteId;

    if (!(((struct Room *)obj)->flags2B8 & 0x10) && !(((struct Room *)obj)->flags291 & 1) && !(((struct SubPart *)((struct Room *)obj)->subB)->flags2B5 & 8) && active != 0
        && (((((struct Room *)obj)->flagsFB & 4) && ((struct SubPart *)((struct Room *)obj)->subB)->frames->cur == 0 && (s16)((struct SubPart *)((struct Room *)obj)->subB)->unk4 <= 4)
            || (s16)((struct SubPart *)((struct Room *)obj)->subB)->unk4 <= 1)
        && obj_test_mode((struct Obj *)obj, 1))
    {
        if (!(((struct Room *)obj)->flags208 & 0x10))
        {
            if ((gSys.keyMask & 8) && (((struct SubPart *)((struct Room *)obj)->subB)->flags20C & 1)
                && !(((struct SubPart *)((struct Room *)obj)->subB)->frames->flags16 & 0x80))
                obj_state_tick((struct FollowObj *)obj, (struct FollowObj *)((struct SubPart *)((struct Room *)obj)->subB));
            else
                reset_slot_50((struct Room *)obj);
        }
        else
        {
            frames = ((struct SubPart *)((struct Room *)obj)->subB)->frames;
            if ((frames->flags16 & 0x80) || frames->cur == 0)
            {
                stageMode = ((struct Room *)obj)->state246.byte & 0x1C;
                if ((stageMode == 0 || stageMode == 8 || stageMode == 0xC || stageMode == 0x10) && (((struct Room *)obj)->flagsFB & 4))
                {
                    ((struct SubPart *)((struct Room *)obj)->subB)->unk239 = ((struct SubSprite294 *)((struct SubPart *)((struct Room *)obj)->subB)->unk294)->level20 = ((struct Room *)obj)->flagsFB >> 3;
                    obj_enter_stage4((struct UnitObj *)((struct SubPart *)((struct Room *)obj)->subB));
                }
                else
                {
                    ((struct SubPart *)((struct Room *)obj)->subB)->unk239 = ((struct SubSprite294 *)((struct SubPart *)((struct Room *)obj)->subB)->unk294)->level20 = ((struct Room *)obj)->flagsFB >> 3;
                    obj_init_motion((struct FieldObj *)((struct SubPart *)((struct Room *)obj)->subB), ((struct SubPart *)((struct Room *)obj)->subB)->unk264, ((struct SubPart *)((struct Room *)obj)->subB)->unk266, (s16)((struct SubPart *)((struct Room *)obj)->subB)->unk23E);
                    ((struct SubPart *)((struct Room *)obj)->subB)->unk4 = 2;
                    if (((struct SubPart *)((struct Room *)obj)->subB)->unk54 == 0)
                        spriteId = (((struct SubPart *)((struct Room *)obj)->subB)->flags35B & 8) ? 0x2F : 0x2B;
                    else
                        spriteId = 0x2B;
                    set_slot_value(spriteId, -1);
                }
            }
            else if (((struct SubPart *)((struct Room *)obj)->subA)->unk4 <= 1)
            {
                switch (frames->cur)
                {
                case 0:
                    break;
                case 1:
                    ((struct SubPart *)((struct Room *)obj)->subB)->unk239 = ((struct SubSprite294 *)((struct SubPart *)((struct Room *)obj)->subB)->unk294)->level20 = ((struct Room *)obj)->flagsFB >> 3;
                    if ((((struct Room *)obj)->state246.byte & 0x1C) == 0xC)
                    {
                        obj_enter_stage4_slot((struct UnitObj *)((struct SubPart *)((struct Room *)obj)->subB), (((struct Room *)obj)->flagsFB >> 2) & 1);
                        ((struct Bit6Bits *)&((struct SubPart *)((struct Room *)obj)->subA)->flags351)->bit6 = 1;
                    }
                    else
                        setup_obj_rates(obj);
                    break;
                case 2:
                    ((struct SubPart *)((struct Room *)obj)->subB)->unk239 = ((struct SubSprite294 *)((struct SubPart *)((struct Room *)obj)->subB)->unk294)->level20 = ((struct Room *)obj)->flagsFB >> 3;
                    if ((((struct Room *)obj)->state246.byte & 0x1C) == 0xC)
                    {
                        obj_enter_stage4_aux((struct UnitObj *)((struct SubPart *)((struct Room *)obj)->subB));
                        ((struct Bit6Bits *)&((struct SubPart *)((struct Room *)obj)->subA)->flags351)->bit6 = 1;
                    }
                    else
                        setup_obj_rates(obj);
                    break;
                case 4:
                    ((struct SubPart *)((struct Room *)obj)->subB)->unk239 = ((struct SubSprite294 *)((struct SubPart *)((struct Room *)obj)->subB)->unk294)->level20 = ((struct Room *)obj)->flagsFB >> 3;
                    stageMode = ((struct Room *)obj)->state246.byte & 0x1C;
                    if (stageMode == 4)
                        pair_start_state_2e((struct Room *)obj);
                    else if (stageMode == 8)
                        pair_b_jump_to_a_65((struct Room *)obj);
                    else
                        pair_start_state_10((struct Room *)obj);
                    break;
                case 3:
                    ((struct SubPart *)((struct Room *)obj)->subB)->unk239 = ((struct SubSprite294 *)((struct SubPart *)((struct Room *)obj)->subB)->unk294)->level20 = ((struct Room *)obj)->flagsFB >> 3;
                    if ((((struct Room *)obj)->state246.byte & 0x1C) == 0xC)
                        pair_b_jump_onto_a_40((struct Room *)obj);
                    else
                        pair_start_state_1d((struct Room *)obj);
                    break;
                case 7:
                    ((struct SubPart *)((struct Room *)obj)->subB)->unk239 = ((struct SubSprite294 *)((struct SubPart *)((struct Room *)obj)->subB)->unk294)->level20 = ((struct Room *)obj)->flagsFB >> 3;
                    pair_b_jump_onto_a_51((struct Room *)obj);
                    break;
                }
            }
        }
    }
    advance_anim_frame(obj, ((struct SubPart *)((struct Room *)obj)->subB), ((struct PairFlagBits *)obj)->b4,
                       ((struct PairFlagBits *)obj)->b4 ? active : 0);
    if (!((struct PairFlagBits *)obj)->b4 && obj_test_mode((struct Obj *)obj, 3))
        reset_slot_50((struct Room *)obj);
}

/* Puts the pair into follow mode: unless flags209 bit 6 is set, with B on frame entry 1 the pair's
 * offset becomes B's target in pixels (the speed along A's direction is worked out but unused).
 * Then sets flags20B bit 7, flags209 bit 5, bit 3 of both parts' flags358 and both parts' mode
 * to SUB_MODE_FOLLOW. */
void setup_obj_rates(struct SceneObj *obj)
{
    u8 angle;
    s32 speed;
    s32 vx;
    s32 vy;

    if (!(((struct Room *)obj)->flags209 & 0x40) && ((struct SubPart *)((struct Room *)obj)->subB)->frames->cur == 1)
    {
        /* A's eight-way direction, turned around, as a 256-step angle */
        angle = (((struct SubPart *)((struct Room *)obj)->subA)->rate24 ^ 4) << 5;
        ((struct Room *)obj)->pixX = ((struct SubPart *)((struct Room *)obj)->subB)->targetX / 256;
        ((struct Room *)obj)->pixY = ((struct SubPart *)((struct Room *)obj)->subB)->targetY / 256;
        speed = ((struct Room *)obj)->speed240;
        vx = gSineTable[angle] * speed;
        if (vx < 0)
            vx = -vx;
        vy = gCosineTable[angle] * speed;
        if (vy < 0)
            vy = -vy;
    }
    ((struct Bit6Bits *)&((struct Room *)obj)->flags20B)->hi1 = 1;
    ((struct Bit5Bits *)&((struct Room *)obj)->flags209)->bit5 = 1;
    ((struct SubPart *)((struct Room *)obj)->subB)->bit358_3 = ((struct SubPart *)((struct Room *)obj)->subA)->bit358_3 = 1;
    ((struct SubPart *)((struct Room *)obj)->subB)->unk4 = ((struct SubPart *)((struct Room *)obj)->subA)->unk4 = SUB_MODE_FOLLOW;
}

/* Picks the pair's next state. While B is in mode 0xD it moves along with the pair's entries and
   keeps its unk14 + unk18 level equal to A's. Once flags209 bit 5 is clear, B's current frame
   entry (1 or 2) and the pair's mode (flags246 bits 2-4) choose the next state; in modes 0 and 8
   it also depends on which hero leads (B's unk54) and on that hero's story flag (0x206/0x207 for
   entry 1, 0x20A/0x20B for entry 2). Any state picked sets A's flags351 bit 6. */
void dispatch_sub_state(struct SceneObj *obj)
{
    struct SubPart *follower;
    u32 pair_mode;

    if ((s16)((struct SubPart *)((struct Room *)obj)->subB)->unk4 == SUB_MODE_FOLLOW)
    {
        advance_obj_motion((struct FieldObj *)((struct SubPart *)((struct Room *)obj)->subB), (struct ShapeRef **)((struct Room *)obj)->entries);
        if (!obj_flags_2b5_07_set((struct FieldObj *)((struct SubPart *)((struct Room *)obj)->subB)))
            ((struct Bit5Bits *)&((struct Room *)obj)->flags209)->bit5 = 0;
        obj_advance_motion((struct FieldObj *)((struct SubPart *)((struct Room *)obj)->subB));
        update_linked_pos((struct Obj *)((struct SubPart *)((struct Room *)obj)->subB), (struct Obj **)((struct Room *)obj)->entries, 0, 0);
        follower = ((struct SubPart *)((struct Room *)obj)->subB);
        if (follower->unk14 + follower->unk18 != ((struct SubPart *)((struct Room *)obj)->subA)->unk14 + ((struct SubPart *)((struct Room *)obj)->subA)->unk18)
            follower->unk18 = ((struct SubPart *)((struct Room *)obj)->subA)->unk14 + ((struct SubPart *)((struct Room *)obj)->subA)->unk18 - follower->unk14;
    }
    if (((struct Room *)obj)->flags209 & 0x20)
        return;
    switch (((struct SubPart *)((struct Room *)obj)->subB)->frames->cur)
    {
    case 1:
        pair_mode = ((struct Room *)obj)->state246.byte & 0x1C;
        if (pair_mode == 0 || pair_mode == 8)
        {
            if (((struct SubPart *)((struct Room *)obj)->subB)->unk54 == 0)
            {
                if (test_flag(gSaveData + 0x38C, 0, 0x206))
                {
                    pair_start_state_3b((struct Room *)obj);
                    break;
                }
            }
            else
            {
                if (test_flag(gSaveData + 0x38C, 0, 0x207))
                {
                    pair_ab_jump_start((struct Room *)obj);
                    break;
                }
            }
            pair_state_80_start((struct Room *)obj);
        }
        else if (pair_mode == 4)
            pair_start_state_37((struct Room *)obj);
        else if (pair_mode == 0x10)
            set_sub_pair_state_49((struct Room *)obj);
        else
            obj_enter_stage4_slot((struct UnitObj *)((struct SubPart *)((struct Room *)obj)->subB), (((struct Room *)obj)->flagsFB >> 2) & 1);
        break;
    case 2:
        pair_mode = ((struct Room *)obj)->state246.byte & 0x1C;
        if (pair_mode == 0)
        {
            if (((struct SubPart *)((struct Room *)obj)->subB)->unk54 == 0)
            {
                if (test_flag(gSaveData + 0x38C, 0, 0x20A))
                    pair_begin_state_6c((struct Room *)obj);
                else
                    pair_state_90_start((struct Room *)obj);
            }
            else
            {
                if (test_flag(gSaveData + 0x38C, 0, 0x20B))
                    pair_state_77_start((struct Room *)obj);
                else
                    pair_start_linked_parts((struct Room *)obj);
            }
        }
        else if (pair_mode == 8)
            init_sub_pair((struct Room *)obj);
        else if (pair_mode == 4)
            pair_start_state_3a((struct Room *)obj);
        else if (pair_mode == 0x10)
            init_sub_pair((struct Room *)obj);
        else
            obj_enter_stage4_aux((struct UnitObj *)((struct SubPart *)((struct Room *)obj)->subB));
        break;
    default:
        return;
    }
    ((struct Bit6Bits *)&((struct SubPart *)((struct Room *)obj)->subA)->flags351)->bit6 = 1;
}

/* SubPart + 0x358 bits 4-11: the next entry of the owner's motion queue (SceneObj.queue). */
struct SubQueueBits
{
    u8 filler0[0x358];
    u16 lo4 : 4;
    u16 index : 8;
    u16 hi4 : 4;
};

// Returns 1 if sub is blocked: by the map tiles at its corners, or by overlapping any entity in
// list A or in lists B1/B2 (which lie back to back in entries[]); 0 if it is free.
u8 overlaps_entry_lists(struct SceneObj *obj, struct SubPart *sub)
{
    struct Entry **entry;
    s32 countA;
    s32 countB;
    s32 startB;

    if (obj_tile_corners_check((struct TileObj *)sub))
        return 1;
    if (((struct Room *)obj)->listAStart != 0)
    {
        entry = (struct Entry **)&((struct Room *)obj)->entries[((struct Room *)obj)->listAStart];
        for (countA = ((struct Room *)obj)->listACount; countA != 0; countA--, entry++)
        {
            if (objects_overlap((struct BoxObj *)sub, (struct BoxObj *)(*entry)))
                return 1;
        }
    }
    if (((struct Room *)obj)->listB1Start != 0)
        startB = ((struct Room *)obj)->listB1Start;
    else if (((struct Room *)obj)->listB2Start != 0)
        startB = ((struct Room *)obj)->listB2Start;
    else
        startB = 0;
    if (startB > 0)
    {
        entry = (struct Entry **)&((struct Room *)obj)->entries[startB];
        for (countB = ((struct Room *)obj)->listB1Count + ((struct Room *)obj)->listB2Count; countB != 0; countB--, entry++)
        {
            if (objects_overlap((struct BoxObj *)sub, (struct BoxObj *)(*entry)))
                return 1;
        }
    }
    return 0;
}

extern const u16 gRomTestTable[];
extern const u16 gRomSlotTable[];
extern const u8 gRomSlotValue[];
// Advances part `part`'s animation one frame. When `animate` is set and the part has no busy flag, it
// steps past frames whose ROM slot test fails (the flag test in the sequence's table). A new frame
// copies its tiles into the part's OBJ VRAM bank and plays its sound; an unchanged frame that was
// stepped resets the slot.
void advance_anim_frame(struct SceneObj *obj, struct SubPart *sub, u32 part, u32 animate)
{
    struct FrameTable *frames;
    s8 *seq;
    s8 prevFrame;
    u8 advanced;
    u8 frameId;
    u16 slotFlag;
    u8 *gfx;
    const u8 *tileOfs;
    u32 frame;
    u8 sound;

    frames = sub->frames;
    seq = frames->tables[part][frames->set];
    if (seq[0] == -1)
        return;
    prevFrame = frames->cur;
    advanced = FALSE;
    if ((sub->flags2B5 & 0xF) == 0 && animate != 0 && obj_test_mode((struct Obj *)obj, ((sub->flags352 >> 7) ^ 1) + 2)
        && test_flag(gSaveData + 0x38C, 0, gRomTestTable[sub->unk54 * 2 + part]))
    {
        do
        {
            frames->pos[part]++;
            frameId = seq[(s8)frames->pos[part]];
            if (seq[(s8)frames->pos[part]] == -1)
            {
                frames->pos[part] = 0;
                frameId = seq[0];
            }
            slotFlag = gRomSlotTable[sub->unk54 * 28 + part * 14 + (s8)frameId];
        } while (slotFlag != 0 && !test_flag(gSaveData + 0x38C, 0, slotFlag));
        advanced = TRUE;
    }
    frames->cur = seq[(s8)frames->pos[part]];
    if (frames->cur != prevFrame)
    {
        gfx = *(u8 **)(*(u8 **)((u8 *)obj + 0x1C) + 0x10);
        tileOfs = gRomTileOfsA;
        frame = sub->frames->cur;
        dma_copy_or_queue(*(u8 **)(gfx + 8) + (tileOfs[frame] << 5), (void *)(0x06010DC0 + (sub->unk54 << 10)),
            gRomTileOfsB[frame] << 5, 0x20, 0);
        if (advanced)
        {
            sound = gRomSlotValue[sub->unk54 * 28 + part * 14 + frames->cur];
            if (sound != 0)
                set_slot_value(sound, -1);
        }
    }
    else if (advanced)
    {
        reset_slot_50((struct Room *)obj);
    }
}
/* Turns the follower part of a scene pair to face its leader, then fills the pair's motion queue with
   the leader's recent path: samples step back from the leader's target toward the follower, one per
   speed step (leadB picks which part leads). Does nothing unless flags208 bit 4 is set. */
void pair_turn_and_sample(struct SceneObj *pair, u32 leadB)
{
    struct SubPart *follower;
    struct SubPart *leader;
    s32 dx;
    s32 dy;
    s32 facing;
    s32 x;
    s32 y;
    s32 stepX;
    s32 stepY;
    s32 dist;
    s32 covered;
    s32 count;
    s32 shift;
    s32 i;

    if (!(((struct Room *)pair)->flags208 & 0x10))
        return;
    ((struct Room *)pair)->speed240 = (((struct Room *)pair)->state246.byte & 0x1C) == 0x10 ? 0x1400 : 0x1000;
    ((struct Bits8 *)&((struct Room *)pair)->flags20B)->b2 = leadB;
    if (leadB == 0)
    {
        follower = ((struct SubPart *)((struct Room *)pair)->subB);
        leader = ((struct SubPart *)((struct Room *)pair)->subA);
    }
    else
    {
        leader = ((struct SubPart *)((struct Room *)pair)->subB);
        follower = ((struct SubPart *)((struct Room *)pair)->subA);
    }
    dx = leader->targetX - follower->targetX;
    dy = leader->targetY - follower->targetY;
    if (dx != 0 || dy != 0)
    {
        facing = gRomFacingTable[(arc_tan2((s16)-dy, (s16)dx) << 16) >> 28];
        follower->kind = facing << 5;
        if (((u32)(follower->flags214 << 29) >> 29) > 2)
            follower->rate24 = facing;
    }
    ((struct SubQueueBits *)follower)->index = 0xFF;
    ((struct Bits8 *)&follower->flags359)->b4 = 0;
    ((struct SubQueueBits *)leader)->index = 0;
    ((struct Bits8 *)&leader->flags359)->b4 = 0;
    x = leader->targetX;
    y = leader->targetY;
    stepX = gDirVectors[(follower->kind >> 5) * 2] / 4;
    stepY = gDirVectors[(follower->kind >> 5) * 2 + 1] / 4;
    dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
    covered = 0;
    count = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((struct Room *)pair)->speed240, 0x40);
    shift = 0;
    if ((leader->flags26 & 0xC) == 0xC && (follower->flags26 & 0xC) == 0xC)
        shift = leader->slow353 != 0;
    ((struct SubQueueBits *)leader)->index = count >> shift;
    for (i = ((struct SubQueueBits *)leader)->index - 1; i >= 0; i--)
    {
        ((struct Room *)pair)->queue[i].x = x;
        ((struct Room *)pair)->queue[i].y = y;
        if (stepX != 0 || stepY != 0)
        {
            covered += 0x40;
            if (covered > dist)
                stepX = stepY = 0;
            x -= stepX;
            y -= stepY;
        }
    }
}

void queue_sub_motion(struct SceneObj *obj)
{
    struct SubPart *mover;
    struct SubPart *other;
    s32 dx;
    s32 dy;
    s32 stepX;
    s32 stepY;
    s32 x;
    s32 y;
    s32 count;

    if (!(((struct Room *)obj)->flags208 & 0x10))
        return;
    if (!(((struct Room *)obj)->flags20B & 4))
    {
        other = ((struct SubPart *)((struct Room *)obj)->subB);
        mover = ((struct SubPart *)((struct Room *)obj)->subA);
    }
    else
    {
        mover = ((struct SubPart *)((struct Room *)obj)->subB);
        other = ((struct SubPart *)((struct Room *)obj)->subA);
    }
    if (other->flags2B5 & 7)
        return;
    if ((((struct Room *)obj)->flags20B & 8) || mover->targetX != mover->curX || mover->targetY != mover->curY
        || obj_compare_depth((struct FieldObj *)mover, (struct FieldObj *)other) < 0)
    {
        dx = mover->targetX - mover->curX;
        dy = mover->targetY - mover->curY;
        if (dx <= 0)
        {
            stepX = 0;
            if (dx < 0)
                stepX = -0x40;
        }
        else
        {
            stepX = 0x40;
        }
        if (dy <= 0)
        {
            stepY = 0;
            if (dy < 0)
                stepY = -0x40;
        }
        else
        {
            stepY = 0x40;
        }
        x = mover->curX;
        y = mover->curY;
        for (count = ((s16)mover->unk23E >> mover->slow353) / 64; count != 0; count--)
        {
            x += stepX;
            y += stepY;
            if (stepX > 0)
            {
                if (x >= mover->targetX)
                    stepX = 0;
            }
            else if (stepX < 0)
            {
                if (x <= mover->targetX)
                    stepX = 0;
            }
            if (stepY > 0)
            {
                if (y >= mover->targetY)
                    stepY = 0;
            }
            else if (stepY < 0)
            {
                if (y <= mover->targetY)
                    stepY = 0;
            }
            ((struct Room *)obj)->queue[((struct SubQueueBits *)mover)->index].x = x;
            do
            {
                ((struct Room *)obj)->queue[((struct SubQueueBits *)mover)->index].y = y;
            } while (0);
            ((struct SubQueueBits *)mover)->index++;
        }
        ((struct Bits8 *)&mover->flags359)->b4 = 1;
        ((struct Bits8 *)&((struct Room *)obj)->flags20B)->b3 = 0;
    }
    else
    {
        ((struct Bits8 *)&mover->flags359)->b4 = 0;
    }
}

/* Keeps the follower (subB) at the spot one spacing behind the anchor (subA), in the direction the anchor
 * faces. With allowMove, a follower more than a pixel off that spot starts a move to it instead of
 * snapping there. */
void follow_anchor(struct SceneObj *obj, u32 allowMove)
{
    struct SubPart *follower;
    struct SubPart *anchor;
    s32 spotX;
    s32 spotY;
    u8 spotAngle;
    s32 spacing;

    if (((struct Room *)obj)->flags208 & 0x10)
        return;
    follower = ((struct SubPart *)((struct Room *)obj)->subB);
    anchor = ((struct SubPart *)((struct Room *)obj)->subA);
    {
        struct Bits8 *bits = (struct Bits8 *)&anchor->flags20C;

        bits->b5 = 0;
        bits->b7 = 0;
        bits->b6 = 0;
    }
    {
        struct Bits8 *bits = (struct Bits8 *)&follower->flags20C;

        bits->b5 = 0;
        bits->b7 = 0;
        bits->b6 = 0;
    }
    spotX = anchor->targetX;
    spotY = anchor->targetY;
    spotAngle = (anchor->rate24 ^ 4) << 5;
    spacing = ((struct Room *)obj)->speed240;
    spotX += gSineTable[spotAngle] * spacing / 0x4000;
    spotY -= gCosineTable[spotAngle] * spacing / 0x4000;
    if ((((struct Room *)obj)->state246.byte & 0x1C) == 0)
        ((struct Bits8 *)&((struct Room *)obj)->flags208)->b0 = 1;
    else
        ((struct Bits8 *)&((struct Room *)obj)->flags208)->b0 = 0;
    if (allowMove == 0
        && (spotX >= follower->targetX + 0x100 || spotX <= follower->targetX - 0x100
            || spotY >= follower->targetY + 0x100 || spotY <= follower->targetY - 0x100))
    {
        contacts_obj_start_move((struct MoveObj *)follower, 1, 0, spotX / 256, spotY / 256, 0, follower->unk23E);
        ((struct Bits8 *)&follower->flags2B6)->b7 = 1;
        ((struct Bits8 *)&follower->flags2B6)->b6 = 1;
        ((struct Bits8 *)&anchor->flags351)->b6 = 1;
        ((struct Room *)obj)->phase12A = 3;
    }
    else
    {
        follower->targetX = follower->curX = spotX;
        follower->targetY = follower->curY = spotY;
        follower->unk14 = follower->unk3C = anchor->unk14;
        follower->unk18 = follower->unk40 = anchor->unk18;
        anchor->unk242 = 0;
        anchor->unk244 = 0;
        ((struct Bits8 *)&((struct Room *)obj)->flags208)->b4 = 1;
        pair_turn_and_sample(obj, 0);
    }
}

/* Looks at the map tile at the edge of part A in the direction it faces (the top 3 bits of
 * SubPart.kind, 8 ways; diagonals never match): with mode 0 says whether that tile's kind is 0x18,
 * otherwise whether it is 0x28 or 0x38. Positions are 24.8 fixed point, tiles 16 px (0x1000). */
u8 anchor_tile_matches(struct SceneObj *obj, u32 mode)
{
    struct SubPart *anchor;
    s32 facing;
    s32 x;
    s32 y;
    s32 roundX;
    s32 roundY;
    u8 *map;
    u8 *tile;
    u32 tileKind;
    s32 tileX;
    s32 tileY;

    anchor = ((struct SubPart *)((struct Room *)obj)->subA);
    facing = anchor->kind >> 5;
    if (((u8)(facing ^ 1) & 1) == 0) {
        return 0;
    }
    x = anchor->curX;
    y = anchor->curY;
    switch (facing) {
    case 0:
        y += 0x100;
        break;
    case 2:
        x -= anchor->halfW278 >> 1;
        break;
    case 4:
        y -= anchor->halfH27C;
        break;
    case 6:
        x += -0x100;
        x += anchor->halfW278 >> 1;
        break;
    }
    map = ((struct Room *)obj)->map304;
    roundX = x;
    if (roundX < 0) {
        roundX += 0xFFF;
    }
    tileX = (roundX << 4) >> 16;
    roundY = y;
    if (roundY < 0) {
        roundY += 0xFFF;
    }
    tileY = (roundY << 4) >> 16;
    tile = (u8 *)tile_ptr_at(map, tileX, tileY);
    if (mode == 0) {
        if ((*tile & TILE_KIND_MASK) == 0x18) {
            return 1;
        }
    } else {
        tileKind = *tile & TILE_KIND_MASK;
        if (tileKind == 0x28) {
            return 1;
        }
        if (tileKind == 0x38) {
            return 1;
        }
    }
    return 0;
}

/* Only while flags208 bit 4 is set: leaves pair modes 0x14-0x1C first, stores the new mode flags, clears
   bits 5-7 of both parts' flags20C and restarts part B's animation. */
void set_sub_pair_mode(struct SceneObj *obj, u8 a, u8 b, u8 c)
{
    u32 pair_mode;

    if (((struct Room *)obj)->flags208 & 0x10)
    {
        pair_mode = ((struct Room *)obj)->state246.byte & 0x1C;
        if (pair_mode == 0x14 || pair_mode == 0x18 || pair_mode == 0x1C)
            pair_set_mode((struct Room *)obj, 0, 0);
        /* Clear bit 4, put a in bit 6 and c in bit 7, set bit 0; b goes to bit 1 of flags20B. */
        {
            struct Bits8H *f = (struct Bits8H *)&((struct Room *)obj)->flags208;

            f->b4 = 0;
            f->b6 = a;
            f->b7 = c;
            f->b0 = 1;
        }
        ((struct Bits8H *)&((struct Room *)obj)->flags20B)->b1 = b;
        {
            struct Bits8 *bits = (struct Bits8 *)&((struct SubPart *)((struct Room *)obj)->subA)->flags20C;

            bits->b5 = 0;
            bits->b7 = 0;
            bits->b6 = 0;
        }
        {
            struct Bits8 *bits = (struct Bits8 *)&((struct SubPart *)((struct Room *)obj)->subB)->flags20C;

            bits->b5 = 0;
            bits->b7 = 0;
            bits->b6 = 0;
        }
        ((struct SubSprite294 *)((struct SubPart *)((struct Room *)obj)->subB)->unk294)->level20 = 0x10;
        ((struct SubPart *)((struct Room *)obj)->subB)->frames->unk14 = ((struct SubPart *)((struct Room *)obj)->subB)->frames->pos[0];
        ((struct SubPart *)((struct Room *)obj)->subB)->frames->pos[0] = 0;
        advance_anim_frame(obj, ((struct SubPart *)((struct Room *)obj)->subB), 0, 0);
    }
}

/*
 * Swaps the pair's two parts. With mode 0 each part starts gliding to the other's target, at a speed
 * of 0x200 shifted by the pair's faBit10 bit; otherwise each part is set straight onto the other's
 * position. Then the pair's lead is updated, as the flags say.
 */
void swap_sub_pair(struct SceneObj *obj, s32 mode)
{
    u32 copyPos = 1;

    pair_shift_advance((struct Room *)obj, 1);
    ((struct Bit6Bits *)&((struct SubPart *)((struct Room *)obj)->subA)->flags351)->bit6 = 1;
    ((struct Bit6Bits *)&((struct SubPart *)((struct Room *)obj)->subB)->flags351)->bit6 = 1;
    {
        struct SubPart *a = ((struct SubPart *)((struct Room *)obj)->subA);
        struct SubPart *b = ((struct SubPart *)((struct Room *)obj)->subB);

        ((struct Bit6Bits *)&b->flags20D)->bit6 = 1;
        ((struct Bit6Bits *)&a->flags20D)->bit6 = 1;
    }
    if (mode == 0)
    {
        ((struct Bit3Bits *)&((struct SubPart *)((struct Room *)obj)->subA)->flags214)->lo3 = 2;
        ((struct Bit3Bits *)&((struct SubPart *)((struct Room *)obj)->subB)->flags214)->lo3 = 2;
        contacts_obj_start_move((struct MoveObj *)((struct SubPart *)((struct Room *)obj)->subA), 1, 0, ((struct SubPart *)((struct Room *)obj)->subB)->targetX / 256, ((struct SubPart *)((struct Room *)obj)->subB)->targetY / 256, 0, (u16)(0x200 >> ((struct PairFlagBits32 *)obj)->faBit10));
        ((struct Bits8 *)&((struct SubPart *)((struct Room *)obj)->subA)->flags2B6)->b6 = 1;
        ((struct Bits8 *)&((struct SubPart *)((struct Room *)obj)->subA)->flags2B6)->b7 = 1;
        contacts_obj_start_move((struct MoveObj *)((struct SubPart *)((struct Room *)obj)->subB), 1, 0, ((struct SubPart *)((struct Room *)obj)->subA)->targetX / 256, ((struct SubPart *)((struct Room *)obj)->subA)->targetY / 256, 0, (u16)(0x200 >> ((struct PairFlagBits32 *)obj)->faBit10));
        ((struct Bits8 *)&((struct SubPart *)((struct Room *)obj)->subB)->flags2B6)->b6 = 1;
        ((struct Bits8 *)&((struct SubPart *)((struct Room *)obj)->subB)->flags2B6)->b7 = 1;
        ((struct Mid4Bits *)&((struct Room *)obj)->flags209)->mid4 = 1;
    }
    else
    {
        s32 x = ((struct SubPart *)((struct Room *)obj)->subA)->targetX;
        s32 y = ((struct SubPart *)((struct Room *)obj)->subA)->targetY;
        s32 z = ((struct SubPart *)((struct Room *)obj)->subA)->unk14;

        obj_set_or_add_pos((struct FieldObj *)((struct SubPart *)((struct Room *)obj)->subA), ((struct SubPart *)((struct Room *)obj)->subB)->targetX, ((struct SubPart *)((struct Room *)obj)->subB)->targetY, ((struct SubPart *)((struct Room *)obj)->subB)->unk14, copyPos, 0);
        obj_set_or_add_pos((struct FieldObj *)((struct SubPart *)((struct Room *)obj)->subB), x, y, z, copyPos, 0);
    }
    ((struct PairFlagBits32 *)obj)->f8bit7 = ((struct PairFlagBits32 *)obj)->f8bit6;
    if ((((struct Room *)obj)->flagsF8 & 0x40) && ((struct PairFlagBits32 *)obj)->faMid5 == ((struct PairFlagBits *)obj)->lead)
    {
        ((struct PairFlagBits32 *)obj)->f8bit6 = 0;
        ((struct PairFlagBits32 *)obj)->faMid5 ^= 1;
    }
    ((struct PairFlagBits *)obj)->b4 = 0;
    ((struct PairFlagBits *)obj)->b6 = 1;
    ((struct Bits8 *)&((struct Room *)obj)->flags209)->b0 = 1;
}

/* Hands the lead of a pair of sub-parts over to the other one: flips the lead bit, points subA at
   the new leader and subB at the follower, swaps their mid8 fields, gives them their animation
   frames (1 for the leader, 2 for the follower) and snaps both to their targets. The lead is also
   published to the effect state. */
void select_sub_pair(struct SceneObj *obj)
{
    u32 savedMid8;
    u8 *effectState;

    ((struct PairFlagBits32 *)obj)->lead ^= 1;
    ((struct Bits8 *)&((struct Room *)obj)->flags209)->b0 = 0;
    ((struct PairFlagBits *)obj)->b4 = 1;
    ((struct PairFlagBits *)obj)->b6 = 0;
    ((struct PairFlagBits32 *)obj)->f8bit6 = ((struct PairFlagBits32 *)obj)->f8bit7;
    effectState = gEffectState;
    *(u32 *)(effectState + 0x528) = ((struct PairFlagBits32 *)obj)->lead;
    *(u32 *)(effectState + 0x530) = (u32)((*(u16 *)&((struct Room *)obj)->linkFA) << 22) >> 27;
    ((struct Room *)obj)->subA = ((struct Room *)obj)->entries[((struct PairFlagBits32 *)obj)->lead];
    ((struct Room *)obj)->subB = ((struct Room *)obj)->entries[((struct PairFlagBits32 *)obj)->lead ^ 1];
    ((struct SubPart *)((struct Room *)obj)->subA)->frames->unk4 = 1;
    ((struct SubPart *)((struct Room *)obj)->subA)->frames->unk6 = 0x100;
    ((struct SubPart *)((struct Room *)obj)->subB)->frames->unk4 = 2;
    ((struct SubPart *)((struct Room *)obj)->subB)->frames->unk6 = 0x200;
    savedMid8 = ((struct SubPartBits358 *)((struct SubPart *)((struct Room *)obj)->subA))->mid8;
    ((struct SubPartBits358 *)((struct SubPart *)((struct Room *)obj)->subA))->mid8 = ((struct SubPartBits358 *)((struct SubPart *)((struct Room *)obj)->subB))->mid8;
    ((struct SubPartBits358 *)((struct SubPart *)((struct Room *)obj)->subB))->mid8 = savedMid8;
    ((struct Bits8 *)&((struct SubPart *)((struct Room *)obj)->subA)->flags352)->b7 = 1;
    ((struct Bits8 *)&((struct SubPart *)((struct Room *)obj)->subB)->flags352)->b7 = 0;
    {
        struct SubPart *first = ((struct SubPart *)((struct Room *)obj)->subA);
        struct SubPart *second = ((struct SubPart *)((struct Room *)obj)->subB);

        ((struct Bits8 *)&second->flags2B6)->b7 = 0;
        ((struct Bits8 *)&second->flags2B6)->b6 = 0;
        ((struct Bits8 *)&first->flags2B6)->b7 = 0;
        ((struct Bits8 *)&first->flags2B6)->b6 = 0;
    }
    ((struct Bit3Bits *)&((struct SubPart *)((struct Room *)obj)->subA)->flags214)->lo3 = 3;
    ((struct Bit3Bits *)&((struct SubPart *)((struct Room *)obj)->subB)->flags214)->lo3 = 3;
    ((struct SubPart *)((struct Room *)obj)->subA)->curX = ((struct SubPart *)((struct Room *)obj)->subA)->targetX;
    ((struct SubPart *)((struct Room *)obj)->subA)->curY = ((struct SubPart *)((struct Room *)obj)->subA)->targetY;
    ((struct SubPart *)((struct Room *)obj)->subB)->curX = ((struct SubPart *)((struct Room *)obj)->subB)->targetX;
    ((struct SubPart *)((struct Room *)obj)->subB)->curY = ((struct SubPart *)((struct Room *)obj)->subB)->targetY;
    ((struct Bits8 *)&((struct SubPart *)((struct Room *)obj)->subA)->flags351)->b6 = 0;
    ((struct Bits8 *)&((struct SubPart *)((struct Room *)obj)->subB)->flags351)->b6 = 0;
    advance_anim_frame(obj, ((struct SubPart *)((struct Room *)obj)->subA), 0, 0);
    advance_anim_frame(obj, ((struct SubPart *)((struct Room *)obj)->subB), 1, 0);
    ((struct Room *)obj)->unkE8 = ((struct Room *)obj)->unkEC = 0;
}

// Steps A's state slots and animation and marks both members (flags351 bit 6). Once all of
// state2D8's low five bits are set it brings the camera onto the pair and goes to action 4:
// with mode 0 it pans the camera to centre on B, above the floor B stands on (entry
// B->unk238, or B's own unk14) less the sel28D/sel28F margin; otherwise the camera follows the
// other member (unkFA bits 5-9, ^ 1). Until then it sets object mode 2 (step 0x10 with mode 0,
// else 1), clears A's flags20D bits 3 and 6, sets flagsF9 bit 5 and goes to action 0x11.
void start_sub_pair_step(struct SceneObj *obj, s32 mode)
{
    s32 camX;
    s32 camY;

    pair_shift_advance((struct Room *)obj, 1);
    ((struct Bit6Bits *)&((struct SubPart *)((struct Room *)obj)->subA)->flags351)->bit6 = 1;
    ((struct Bit6Bits *)&((struct SubPart *)((struct Room *)obj)->subB)->flags351)->bit6 = 1;
    if ((((struct Room *)obj)->flags2D8 & 0x1F) == 0x1F)
    {
        if (mode == 0)
        {
            s32 floor;
            u8 *margin;

            if (((struct SubPart *)((struct Room *)obj)->subB)->unk238 != -1)
            {
                struct Entry *standOn = ((struct Entry *)((struct Room *)obj)->entries[((struct SubPart *)((struct Room *)obj)->subB)->unk238]);

                floor = standOn->e14 + standOn->e18;
            }
            else
            {
                floor = ((struct SubPart *)((struct Room *)obj)->subB)->unk14;
            }
            camX = ((struct SubPart *)((struct Room *)obj)->subB)->targetX / 256 - SCREEN_WIDTH / 2;
            camY = (((struct SubPart *)((struct Room *)obj)->subB)->targetY - floor) / 256;
            if (((struct SubPart *)((struct Room *)obj)->subB)->unk25C != -1)
                margin = &((struct Room *)obj)->byte28D;
            else
                margin = &((struct Room *)obj)->byte28F;
            sprites_obj_set_move_target((struct Room *)obj, 1, 0, camX, camY - *margin, 0xC00);
        }
        else
        {
            camera_track_entity((struct Room *)obj, ((u32)((*(u16 *)&((struct Room *)obj)->linkFA) << 22) >> 27) ^ 1, 0);
        }
        ((struct Room *)obj)->phase12A = 4;
    }
    else
    {
        u32 step = 1;

        if (mode == 0)
            step = 0x10;
        set_object_mode((struct Room *)obj, 2, step, 0, 0xFFFF, 0xFFFF);
        ((struct Bit3Bits *)&((struct SubPart *)((struct Room *)obj)->subA)->flags20D)->bit3 = 0;
        ((struct Bit6Bits *)&((struct SubPart *)((struct Room *)obj)->subA)->flags20D)->bit6 = 0;
        ((struct Bit5Bits *)&((struct Room *)obj)->flagsF9)->bit5 = 1;
        ((struct Room *)obj)->phase12A = 0x11;
    }
}
extern u16 gObjPalette0Color1Shadow; /* OBJ palette 0, colour 1 (palette shadow) */
extern u16 gObjPalette1Color1Shadow; /* OBJ palette 1, colour 1 (palette shadow) */
extern const u16 gRomLevelTable[];

extern const s8 gRomAmountTable[];

struct PairSub
{
    u8 filler0[1];
    s8 unk01;
    u8 filler02[2];
    u16 state04;
    u8 filler06[0x0C - 0x06];
    s32 posX;
    s32 posY;
    s32 unk14;      // height (posZ, 8.8 fixed point)
    s32 unk18;      // height above that (posZB: jump/offset)
    u8 filler1C[0x24 - 0x1C];
    u8 dir24;       // bits 0-2: facing (0-7)
    u8 filler25;
    u8 type26;      // bits 4-5: collision layers
    u8 filler27[0x34 - 0x27];
    s32 unk34;      // saved X
    s32 unk38;      // saved Y
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x4E - 0x44];
    u8 flags4E;
    u8 filler4F[0x54 - 0x4F];
    u8 byte54;
    u8 filler55[0x20C - 0x55];
    u8 flags20C;
    u8 flags20D;
    u8 filler20E[0x20F - 0x20E];
    u8 flags20F;
    u8 filler210[0x214 - 0x210];
    u8 byte214;
    u8 filler215[0x23E - 0x215];
    u16 unk23E;
    u8 filler240[0x260 - 0x240];
    u16 unk260;
    u8 filler262[0x2B5 - 0x262];
    u8 flags2B5;
    u8 filler2B6[0x338 - 0x2B6];
    u8 *routines;
    u8 filler33C[0x351 - 0x33C];
    u8 flags351;
    u8 mode352;
    u8 flags353;
    u8 filler354[0x358 - 0x354];
    u8 flags358;
    u8 filler359[0x35B - 0x359];
    u8 flags35B;
    u8 filler35C[0x368 - 0x35C];
    u8 *frames;
    u8 filler36C[0x388 - 0x36C];
    u32 ptr388;
};

struct Sub20DBits
{
    u8 filler0[0x20D];
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 hi1 : 1;
};

struct LayerBits
{
    u8 lo2 : 2;
    u8 b23 : 2;
    u8 b45 : 2;
    u8 hi2 : 2;
};

struct PairDirBits
{
    u8 lo1 : 1;
    u8 dir : 3;
    u8 hi4 : 4;
} __attribute__((packed));

/* Ring pair: the sprite a landing member switches to (0x1052 while byte54 is set). */
static inline void pair_sub_set_land_id(struct PairSub *sub)
{
    u16 id;

    if (sub->byte54 == 0)
    {
        if (sub->flags35B & 8)
            id = 0x103C;
        else
            id = 0x103B;
    }
    else
    {
        id = 0x1052;
    }
    obj_set_id((struct UnitObj *)sub, id);
}

/*
 * While the pair is in mode 1 or 2 (byte12A), not busy (flagF9 bits 4-5) and `other` isn't moving
 * (flags2B5 bits 0-2), looks up other's zone (kept in e4) and marks other as touched (flags353 bit 6).
 * If other isn't locked (flags353 bit 7), `engage` is set and the pair is in mode 2, the pair
 * engages: both subs shift their state slots, B is held back 60 frames (flags2B8 bit 5) when it is
 * along and other lies in front, the object enters mode 2 (step 0x10), both subs' flags351 bit 6
 * are set and the pair goes to mode 7. Returns 1 when it engaged, else 0.
 */
u32 try_engage_pair(struct Room *obj, struct PairSub *other, u8 engage, u8 zoneFlag, ByteArg zoneFlag2Arg)
{
    struct ZoneEntry *zone;
    u8 otherFlags;
    u8 zoneFlag2;
    u8 *flagsB;
    zoneFlag2 = zoneFlag2Arg.value;

    if ((u8)(obj->phase12A - 1) <= 1 && (obj->flagsF9 & 0x30) == 0 && (other->flags2B5 & 7) == 0)
    {
        zone = find_zone_offset((struct UnitObj *)other, obj->e0, &obj->zoneOffX, &obj->zoneOffY, zoneFlag, zoneFlag2);
        obj->e4 = zone;
        if (zone != 0)
        {
            otherFlags = other->flags353;
            otherFlags |= 0x40;
            other->flags353 = otherFlags;
            if ((otherFlags & 0x80) == 0 && engage != 0 && obj->phase12A == 2)
            {
                obj_shift_state_slots((struct Obj *)obj->subA);
                obj_shift_state_slots((struct Obj *)obj->subB);
                if ((obj->flags208 & 0x10) != 0)
                {
                    if (obj_compare_depth((struct FieldObj *)other, (void *)other->ptr388) != 0)
                    {
                        obj->flags2B8 |= 0x20;
                        obj->timer26E = 60;
                    }
                }

                set_object_mode((struct Room *)obj, 2, 0x10, 0, 0xFFFF, 0xFFFF);
                obj->subA->flags351 |= 0x40;
                flagsB = &obj->subB->flags351;
                *flagsB |= 0x40;
                obj->phase12A = 7;
                return 1;
            }
        }
    }
    return 0;
}

/* One frame of a paired object's movement: mode 7 is frozen while obj->field264 is set. Mode 5 ramps the speed up over 16 steps and sets both halves' timers; any other mode takes the speed from the terrain under the lead half or from the mode's table. The move is applied to the lead half (and to the partner too when it is linked), then the landing and slope checks run. */
void pair_ring_pair_step(struct Room *obj)
{
  s32 speed;
  s32 moveX;
  s32 moveY;
  s32 moveZ;
  if ((((struct PairModeBits *) (&obj->state246.byte))->mode == 7) && (obj->field264 != 0))
  {
    return;
  }
  moveZ = 0;
  {
    struct PairSub *subB = obj->subB;
    ((struct Bit2Bits *) (&obj->subA->flags20F))->bit2 = 0;
    ((struct Bit2Bits *) (&subB->flags20F))->bit2 = 0;
  }
  if (((struct PairModeBits *) (&obj->state246.byte))->mode == 5)
  {
    s32 step = 0x400 >> ((((u32) obj->flagsFB) << 29) >> 31);
    s32 count;
    s32 i;
    speed = 0;
    count = 0;
    for (i = 0; i < 16; i++)
    {
      speed += step;
      if ((++count) == 4)
      {
        if (step > 0)
        {
          step -= 0x100 >> ((((u32) obj->flagsFB) << 29) >> 31);
        }
        count = 0;
      }
    }

    speed /= 0x100;
    ((struct Bit6Bits *) (&obj->flags20B))->bit6 = 1;
    {
      struct PairSub *subB = obj->subB;
      struct PairSub *subA = obj->subA;
      s32 frames = 0x400 >> ((((u32) obj->flagsFB) << 29) >> (i = 31));
      subA->unk23E = frames;
      subB->unk23E = frames;
      subA->unk260 = frames;
      subB->unk260 = frames;
    }
  }
  else
  {
    if (obj->subA->flags35B & 8)
    {
      speed = 0x20;
    }
    else
      if (obj->subA->flags35B & 0x20)
    {
      speed = 0x10;
    }
    else
      if (obj->subA->flags35B & 0x10)
    {
      speed = 0x10;
    }
    else
      if (obj->subA->flags35B & 0x40)
    {
      speed = 0x10;
    }
    else
    {
      speed = gRomAmountTable[((struct PairModeBits *) (&obj->state246.byte))->mode];
    }
    if (obj->flagsFB & 4)
    {
      speed /= 2;
    }
    if (speed > 0x20)
    {
      speed = 0x20;
    }
  }
  switch (((struct PairDirBits *) (&obj->flags2B8))->dir)
  {
    case 0:
      moveX = 0;
      moveY = -speed;
      if ((obj->subA->type26 & 0xC) == 0xC)
    {
      moveZ = moveY;
    }
      break;

    case 4:
      moveX = 0;
      moveY = speed;
      if ((obj->subA->type26 & 0xC) == 0xC)
    {
      moveZ = moveY;
    }
      break;

    case 2:
      moveX = speed;
      moveY = 0;
      if ((obj->subA->type26 & 0xC) == 4)
    {
      moveZ = moveX;
    }
    else
      if ((obj->subA->type26 & 0xC) == 8)
    {
      moveZ = -moveX;
    }
      break;

    case 6:
      moveX = -speed;
      moveY = 0;
      if ((obj->subA->type26 & 0xC) == 4)
    {
      moveZ = moveX;
    }
    else
      if ((obj->subA->type26 & 0xC) == 8)
    {
      moveZ = -moveX;
    }
      break;

  }

  obj->subA->posX -= moveX * 0x100;
  obj->subA->posY -= moveY * 0x100;
  obj->subA->unk14 -= moveZ * 0x100;
  if (((struct PairModeBits *) (&obj->state246.byte))->mode != 7)
  {
    obj_step_tile_collide((struct FieldObj *)obj->subA, 1, 0);
  }
  obj->subA->unk34 = obj->subA->posX;
  obj->subA->unk38 = obj->subA->posY;
  obj->subA->unk3C = obj->subA->unk14;
  obj->subA->unk40 = obj->subA->unk18;
  {
    struct PairSub *sub = obj->subA;
    ((struct LayerBits *) (&sub->flags4E))->b45 = 0;
    ((struct LayerBits *) (&sub->flags4E))->b23 = 0;
    ((struct LayerBits *) (&sub->type26))->b45 = 0;
    ((struct LayerBits *) (&sub->type26))->b23 = 0;
  }
  if (obj->flags2B8)
  {
  }
  if (((struct PairModeBits *) (&obj->state246.byte))->mode == 5)
  {
    obj->timer26E = 4;
    {
      struct PairSub *subB = obj->subB;
      obj->subA->state04 = 0x71;
      subB->state04 = 0x71;
    }
  }
  else
  {
    ((struct Bit6Bits *) (&obj->subA->flags20D))->bit6 = 0;
    contacts_obj_start_move((struct MoveObj *)obj->subA, 2, 1, moveX, moveY, moveZ, 0x10);
  }
  if (((struct PairModeBits *) (&obj->state246.byte))->mode != 7)
  {
    if (obj->flags208 & 0x10)
    {
      obj->subB->posX -= moveX * 0x100;
      obj->subB->posY -= moveY * 0x100;
      obj->subB->unk14 -= moveZ * 0x100;
      obj_step_tile_collide((struct FieldObj *)obj->subB, 1, 0);
      obj->subB->unk34 = obj->subB->posX;
      obj->subB->unk38 = obj->subB->posY;
      obj->subB->unk3C = obj->subB->unk14;
      obj->subB->unk40 = obj->subB->unk18;
      {
        struct PairSub *sub = obj->subB;
        ((struct LayerBits *) (&sub->flags4E))->b45 = 0;
        ((struct LayerBits *) (&sub->flags4E))->b23 = 0;
        ((struct LayerBits *) (&sub->type26))->b45 = 0;
        ((struct LayerBits *) (&sub->type26))->b23 = 0;
      }
      if (((struct PairModeBits *) (&obj->state246.byte))->mode <= 4)
      {
        ((struct Bit6Bits *) (&obj->subB->flags20D))->bit6 = 0;
        contacts_obj_start_move((struct MoveObj *)obj->subB, 2, 1, moveX, moveY, moveZ, 0x10);
      }
    }
    pair_turn_and_sample((struct SceneObj *)obj, 0);
  }
  if ((((struct PairModeBits *) (&obj->state246.byte))->mode == 0) && (obj->flagsFB & 4))
  {
    if (obj->subA->unk18 > 0)
    {
      if (obj->subA->unk18 < 0x100)
      {
        if (obj->subA->flags20C & 1)
        {
          obj->subA->unk18 = 0;
        }
        if ((obj->flags208 & 0x10) && (obj->subB->flags20C & 1))
        {
          obj->subB->unk18 = 0;
        }
      }
      else
      {
        if (obj->subA->flags20C & 1)
        {
          pair_sub_set_land_id(obj->subA);
          ((struct Bit3Bits *) (&obj->subA->byte214))->lo3 = 5;
        }
        if ((obj->flags208 & 0x10) && (obj->subB->flags20C & 1))
        {
          pair_sub_set_land_id(obj->subB);
          ((struct Bit3Bits *) (&obj->subB->byte214))->lo3 = 5;
        }
      }
    }
  }
  if (obj->flags2B8 & 0x20)
  {
    ((struct Half20A *) (&obj->flags20A))->b78 = 2;
  }
}

/* Per-frame motion of a moving pair (flags2B8 bit 4): advances sub A along the pair's entries,
   and sub B too while it has one (flags208 bit 4) and B isn't held back (flags2B8 bit 5, which
   half26E counts down). Bit 4 stays set while the leading sub is still busy. When the motion
   ends, each sub's pending offsets (unk18, unk40) are folded into unk14/unk3C unless flagFB
   bit 2 keeps them, its flags are reset, and the pair turns to face (pair_turn_and_sample);
   otherwise the subs' screen bounds are checked. */
void update_sub_pair(struct Room *obj)
{
    u8 keepOffsets;

    if ((obj->flags2B8 & 0x10) == 0)
        return;
    ((struct Bit3Bits *)&obj->subA->flags20D)->bit3 = 0;
    advance_obj_motion((struct FieldObj *)obj->subA, (struct ShapeRef **)obj->entries);
    obj_advance_motion((struct FieldObj *)obj->subA);

    if (!(obj->flags2B8 & 0x20) && (obj->flags208 & 0x10))
    {
        ((struct Bit3Bits *)&obj->subB->flags20D)->bit3 = 0;
        advance_obj_motion((struct FieldObj *)obj->subB, (struct ShapeRef **)obj->entries);
        obj_advance_motion((struct FieldObj *)obj->subB);
    }

    /* still moving while the leading sub is busy */
    if (obj->flags208 & 0x10)
    {
        ((struct Bit4Bits *)&obj->flags2B8)->bit4 = obj_flags_2b5_07_set((struct FieldObj *)obj->subB);
        if (obj->flags2B8 & 0x20)
        {
            obj->timer26E--;
            if (obj->timer26E == 0)
                ((struct Bit5Bits *)&obj->flags2B8)->bit5 = 0;
        }
    }
    else
    {
        ((struct Bit4Bits *)&obj->flags2B8)->bit4 = obj_flags_2b5_07_set((struct FieldObj *)obj->subA);
    }

    if ((obj->flags2B8 & 0x10) == 0)
    {
        /* motion done: settle sub A */
        keepOffsets = obj->flagsFB & 4;
        if (keepOffsets == 0)
        {
            obj->subA->unk14 += obj->subA->unk18;
            obj->subA->unk18 = keepOffsets;
            obj->subA->unk3C += obj->subA->unk40;
            obj->subA->unk40 = keepOffsets;
        }
        ((struct Bit1Bits *)&obj->subA->flags353)->bit1 = 0;
        ((struct Bit3Bits *)&obj->subA->flags20D)->bit3 = 1;
        ((struct Bit6Bits *)&obj->subA->flags20D)->bit6 = 1;
        if (obj->flags208 & 0x10)
        {
            /* and sub B */
            keepOffsets = obj->flagsFB & 4;
            if (keepOffsets == 0)
            {
                obj->subB->unk14 += obj->subB->unk18;
                obj->subB->unk18 = keepOffsets;
                obj->subB->unk3C += obj->subB->unk40;
                obj->subB->unk40 = keepOffsets;
            }
            ((struct Bit1Bits *)&obj->subB->flags353)->bit1 = 0;
            ((struct Bit3Bits *)&obj->subB->flags20D)->bit3 = 1;
            ((struct Bit6Bits *)&obj->subB->flags20D)->bit6 = 1;
            pair_turn_and_sample((struct SceneObj *)obj, 0);
        }
        {
            struct PairSub *subB = obj->subB;
            struct PairSub *subA = obj->subA;
            ((struct Bit2Bits *)&subA->flags20F)->bit2 = 1;
            ((struct Bit2Bits *)&subB->flags20F)->bit2 = 1;
        }
        ((struct Half20A *)&obj->flags20A)->b78 = 0;
    }
    else
    {
        update_sub_bounds(obj);
    }
}

/* Checks whether each bro's ground point (A always, B while flags208 bit 4 is set) lies inside the
   map, in pixels (8.8 position minus height). Off the map sets the sub's flags353 bit 1; on the map
   clears it and sets flags20D bit 6 unless the pair's flagFB bit 2 is set. B's height uses A's
   pending offset (unk18). */
void update_sub_bounds(struct Room *obj)
{
    struct PairSub *sub;
    s32 x;
    s32 y;
    s32 pixelX;
    s32 pixelY;

    sub = obj->subA;
    x = sub->posX;
    if (x < 0)
        x += 0xFF;
    pixelX = x >> 8;
    y = sub->posY - sub->unk14 - sub->unk18;
    if (y < 0)
        y += 0xFF;
    pixelY = y >> 8;
    if (pixelX < 0 || pixelY < 0 || pixelX >= obj->mapWidth || pixelY >= obj->mapHeight)
    {
        ((struct Bit1Bits *)&obj->subA->flags353)->bit1 = 1;
    }
    else
    {
        ((struct Sub20DBits *)sub)->bit6 = (((u32)obj->flagsFB << 29) >> 31) ^ 1;
        ((struct Bit1Bits *)&obj->subA->flags353)->bit1 = 0;
    }
    if ((obj->flags208 & 0x10) != 0)
    {
        sub = obj->subB;
        x = sub->posX;
        if (x < 0)
            x += 0xFF;
        pixelX = x >> 8;
        y = sub->posY - sub->unk14 - obj->subA->unk18;
        if (y < 0)
            y += 0xFF;
        pixelY = y >> 8;
        if (pixelX < 0 || pixelY < 0 || pixelX >= obj->mapWidth || pixelY >= obj->mapHeight)
        {
            ((struct Bit1Bits *)&obj->subB->flags353)->bit1 = 1;
        }
        else
        {
            ((struct Sub20DBits *)sub)->bit6 = (((u32)obj->flagsFB << 29) >> 31) ^ 1;
            ((struct Bit1Bits *)&obj->subB->flags353)->bit1 = 0;
        }
    }
}

static inline u32 test_flag_level(void)
{
    u32 level;
    if (test_flag(gSaveData + 0x38C, 0, 0x205) == 0)
    {
        if (test_flag(gSaveData + 0x38C, 0, 0x204) == 0)
        {
            level = test_flag(gSaveData + 0x38C, 0, 0x203) != 0;
        }
        else
        {
            level = 2;
        }
    }
    else
    {
        level = 3;
    }
    return level;
}

/* Reads the level set by story flags 0x203-0x205 (1-3, 0 if none). For a level, when the entry at
 * gModelCtx->palSlots[0] is kind 1 (and palSlots[1] kind 2) with sub-value 0, sets colour 1 of OBJ palette 0
 * (palette 1) in the palette shadow from gRomLevelTable[link mode * 3 + level - 1] and marks that
 * OBJ palette for upload (bit 0 / bit 1 of the first halfword of gSys). The link mode is bits 1-2
 * of gSys + 0x888. */
void apply_test_level(struct SceneObj *obj)
{
    u32 level;
    s32 index;
    u16 entry;
    struct ObjListHead *ctx;
    s32 pal0Bit;
    s32 pal1Bit;

    pal0Bit = 1;
    pal1Bit = 2;
    level = test_flag_level();
    index = level;
    if (index > 0)
    {
        index = index - 1;
        ctx = gModelCtx;
        entry = ctx->palSlots[0];
        if ((entry & 0x1FF) == 1 && ((entry >> 9) & 0xF) == 0)
        {
            u16 *color = &gObjPalette0Color1Shadow; /* OBJ palette 0, colour 1 */
            *color = gRomLevelTable[(gSys.linkMode * 3) + index];
            gSys.objPalDirty = pal0Bit | gSys.objPalDirty;
        }
        entry = ctx->palSlots[1];
        if ((entry & 0x1FF) == 2 && ((entry >> 9) & 0xF) == 0)
        {
            u16 *color = &gObjPalette1Color1Shadow; /* OBJ palette 1, colour 1 */
            *color = gRomLevelTable[(gSys.linkMode * 3) + index];
            gSys.objPalDirty = pal1Bit | gSys.objPalDirty;
        }
    }
}
