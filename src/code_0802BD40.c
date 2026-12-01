#include "global.h"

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

/* A part's sprite record (FollowObj.ptr294 / aux36C) */
struct FollowSprite
{
    u8 filler0[0x12];
    u8 flags12;
    u8 filler13[0x20 - 0x13];
    u8 unk20;
    u8 unk21;
    u8 filler22;
    u8 unk23;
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

struct FollowObj
{
    u8 filler0[2];
    u8 dir2;
    s16 rate4;
    u8 filler6[0x0C - 0x6];
    s32 posX;
    s32 posY;
    s32 unk14;
    s32 unk18;
    struct FollowAnim *anim;
    u8 unk20;
    u8 filler21[0x24 - 0x21];
    u8 unk24;
    u8 filler25[0x28 - 0x25];
    struct FollowObj *subs[4];
    u8 filler38[0x54 - 0x38];
    u8 bank54;
    u8 filler55[0xA8 - 0x55];
    void *oamA8;
    u8 fillerAC[0xD0 - 0xAC];
    u16 *keysD0;
    u8 fillerD4[0xFB - 0xD4];
    u8 flagsFB;
    u8 filler0FC[0x100 - 0xFC];
    u16 unk100;
    u8 filler102[0x10B - 0x102];
    u8 range10B;
    u8 filler10C[0x12A - 0x10C];
    u8 unk12A;
    u8 filler12B[0x200 - 0x12B];
    struct FollowObj *partA;
    struct FollowObj *partB;
    u8 unk208;
    u8 filler209;
    u16 unk20A;
    u8 filler20C;
    u8 flags20D;
    u8 unk20E;
    u8 filler20F[0x214 - 0x20F];
    u8 unk214;
    u8 filler215[0x22C - 0x215];
    u32 unk22C;
    u8 filler230[0x239 - 0x230];
    u8 unk239;
    u8 filler23A[0x23E - 0x23A];
    s16 speed;
    s16 unk240;
    s16 offX;
    s16 offY;
    u8 flags246;
    u8 filler247[0x25C - 0x247];
    s32 unk25C;
    u16 unk260;
    u8 filler262[0x264 - 0x262];
    s16 unk264;
    s16 unk266;
    u8 filler268[0x26C - 0x268];
    u8 unk26C;
    u8 filler26D[0x291 - 0x26D];
    u8 flags291;
    u8 filler292[0x294 - 0x292];
    struct FollowSprite *ptr294;
    u8 filler298[0x2B5 - 0x298];
    u8 flags2B5;
    u8 filler2B6[0x2B8 - 0x2B6];
    u8 flags2B8;
    u8 filler2B9[0x338 - 0x2B9];
    struct FollowVtbl *vt338;
    u8 unk33C;
    u8 filler33D;
    s8 unk33E;
    u8 filler33F[0x351 - 0x33F];
    u8 flags351;
    u8 flags352;
    u8 flags353;
    u8 filler354;
    s8 count355;
    u8 filler356[0x358 - 0x356];
    u16 unk358;
    u8 filler35A[0x35B - 0x35A];
    u8 flags35B;
    u8 filler35C[0x362 - 0x35C];
    u16 unk362;
    u16 unk364;
    u8 filler366[0x368 - 0x366];
    struct FollowFrame *frame;
    struct FollowSprite *aux36C;
    u8 filler370[0x388 - 0x370];
    struct FollowObj *ptr388;
};

struct SysKeys78
{
    u8 filler0[0x78];
    u16 keyEnable : 10;
};

struct Bits246
{
    u8 filler0[0x246];
    u8 lo2 : 2;
    u8 mid3 : 3;
    u8 hi3 : 3;
} __attribute__((packed));

struct Low3Bits
{
    u8 low3 : 3;
    u8 rest : 5;
};

struct Bits351
{
    u8 filler0[0x351];
    u8 low6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
} __attribute__((packed));

struct Bits35B
{
    u8 filler0[0x35B];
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

extern u8 gSys[];
extern u8 gRomTileOfsA[];
extern u8 gRomTileOfsB[];
extern u8 gRomFacingTable[];
extern s16 gDirVectors[];
extern u8 gNibbleDirTable[];
u32 arc_tan2(s32 x, s32 y);
void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
u32 obj_test_mode(struct FollowObj *obj, u32 mode);
void reset_slot_50(struct FollowObj *obj);
void advance_anim_frame(void *obj, void *sub, u32 a, u32 b);
void obj_state_tick(struct FollowObj *obj, struct FollowObj *sub);
void unlink_d54(void *ctl);
void pair_turn_and_sample(void *obj, u32 mode);
void update_pair_facing(struct FollowObj *obj, u8 reset, u8 enable);
u8 anchor_tile_matches(struct FollowObj *obj, u32 mode);
void set_sub_pair_mode(struct FollowObj *obj, u8 a, u8 b, u8 c);

/* A part's target position (+0x34; overlaps the end of FollowObj.subs) */
struct FollowTarget
{
    u8 filler0[0x34];
    s32 x;
    s32 y;
    s32 h;
};

struct Bits20A
{
    u8 filler0[0x20A];
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 hi5 : 5;
} __attribute__((packed));

struct Bits20B
{
    u8 filler0[0x20B];
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 mid2 : 2;
    u8 bit7 : 1;
} __attribute__((packed));

struct Bits20D
{
    u8 filler0[0x20D];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
} __attribute__((packed));

struct Bits24
{
    u8 filler0[0x24];
    u8 low3 : 3;
    u8 rest : 5;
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

NONMATCH("asm/code_0802BD40/obj_follow_step.s", u32 obj_follow_step(struct FollowObj *obj))
{
  u32 result;
  s32 dx;
  s32 dy;
  u32 wasHeld;
  unsigned short new_var2;
  struct FollowObj *new_var;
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
      held &= ~4;
      *flags = held;
      limit = &obj->unk240;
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
        new_var2 = obj->partB->posY;
        obj->partA->posY = new_var2 - (*limit);
        *flags |= 4;
      }
      if ((*flags) & 4)
      {
        pair_turn_and_sample(obj, 0);
        ;
        if ((obj->partA->posX == ((struct FollowTarget *) obj->partA)->x) && (obj->partA->posY == ((struct FollowTarget *) obj->partA)->y))
        {
          if ((((obj->partA->unk14 == ((struct FollowTarget *) obj->partA)->h) && (obj->partA->unk18 == 0)) && (obj->partB->unk18 == 0)) && ((obj->partB->unk14 + 0x1000) >= obj->partA->unk14))
          {
            count = obj->unk26C + 1;
            obj->unk26C = count;
            ok = 0;
            mode = obj->flags246 & 0x1C;
            if ((((mode == 8) || (mode == 0xC)) && (((s8) count) == 10)) && anchor_tile_matches(obj, mode != 8))
            {
              ok = 1;
            }
            if (ok)
            {
              set_sub_pair_mode(obj, 0, 1, 1);
              partner = obj->partB;
              partner->unk260 = obj->unk100;
              partner->speed = obj->unk100;
              obj->partB->ptr294->unk20 = (obj->partB->unk239 = obj->flagsFB >> 3);
              new_var = obj->partB;
              obj->partB->offX = (obj->partB->offY = 0);
              lead = obj->partA;
              partner = new_var;
              ((struct Bits20C *) partner)->bit7 = 1;
              ((struct Bits20C *) partner)->bit6 = 1;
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
          pair_turn_and_sample(obj, 0);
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
END_NONMATCH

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
                ((struct Low3Bits *)&moving->unk24)->low3 = dir;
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
        || (force == 0 && (((struct SysKeys78 *)gSys)->keyEnable & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT)) == 0))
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
            || (force == 0 && (((struct SysKeys78 *)gSys)->keyEnable & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT)) != 0))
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
                    ((struct Low3Bits *)&follower->unk24)->low3 = dir;
            }
        }
    }
}

void obj_enter_stage4(struct FollowObj *obj);
void obj_enter_stage4_slot(struct FollowObj *obj, u8 flag);
void obj_enter_stage4_aux(struct FollowObj *obj);
void obj_init_motion(struct FollowObj *obj, s32 x, s32 y, s32 z);
void set_slot_value(u32 id, s32 value);
void sub_08034710(struct FollowObj *obj, struct FollowObj *sub);
void sub_08033BAC(struct FollowObj *obj, struct FollowObj *sub);
void sub_08034884(struct FollowObj *obj, struct FollowObj *sub);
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
            sub->unk239 = sub->ptr294->unk20 = obj->flagsFB >> 3;
            obj_enter_stage4(sub);
        }
        else
        {
            sub->unk239 = sub->ptr294->unk20 = obj->flagsFB >> 3;
            obj_init_motion(sub, sub->unk264, sub->unk266, -1);
            sub->rate4 = 2;
            if (sub->bank54 == 0)
                sfxId = (sub->flags35B & 8) ? 0x2F : 0x2B;
            else
                sfxId = 0x2B;
            set_slot_value(sfxId, -1);
        }
        break;
    case 1:
        sub->unk239 = sub->ptr294->unk20 = obj->flagsFB >> 3;
        obj_enter_stage4_slot(sub, (obj->flagsFB >> 2) & 1);
        break;
    case 2:
        sub->unk239 = sub->ptr294->unk20 = obj->flagsFB >> 3;
        obj_enter_stage4_aux(sub);
        break;
    case 8:
        sub->unk239 = sub->ptr294->unk20 = obj->flagsFB >> 3;
        if (sub->unk33E != -1 && (obj->subs[sub->unk33E]->unk20E & 0x38) == 0x20)
            sub_08034710(obj, sub);
        else
            sub_08033BAC(obj, sub);
        break;
    case 10:
        sub->unk239 = sub->ptr294->unk20 = obj->flagsFB >> 3;
        sub_08034884(obj, sub);
        break;
    case 13:
        reset_slot_50(obj);
        break;
    }
}

/* a count355 value and the record to load when the counter reaches it */
struct CountRecord
{
    u16 count;
    u16 record;
};

/* unk33C bits 0-6: the index of the entry (obj->subs) the part touches */
struct Bits33C
{
    u8 filler0[0x33C];
    s8 index : 7;
    u8 bit7 : 1;
} __attribute__((packed));

struct Bits214
{
    u8 filler0[0x214];
    u8 low3 : 3;
    u8 rest : 5;
} __attribute__((packed));

/* ptr294 / aux36C flags12 bits 1-2 */
struct SpriteMode12
{
    u8 filler0[0x12];
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
} __attribute__((packed));

extern const struct CountRecord gSeqTable[];
extern u8 *gMathRoutines;
u8 find_obj_contact(void *sub, u32 mode, void *entries, u32 range);
u8 probe_obj_cells(void *sub, u32 mode);
u32 test_flag_stage(void *obj);
void serial_schedule(u32 a, u32 b, u32 c);
void obj_load_record(void *rec, u32 a, s32 b, u32 c, u32 d);
void obj_start_state(void *sub);
void obj_enter_stage3_unlink(void *sub);
void sound_stop_song(u32 song);
void obj_set_id(void *sub, u32 id);
void obj_release_oam(void *oam);
void motion_obj_step_motion(void *obj);
void motion_obj_set_move_target(void *obj, u32 height, s32 gravity, s32 speed);
void update_linked_pos(void *sub, void *entries, u8 a, u8 b);
void reset_sub_object(struct FollowObj *obj, struct FollowObj *sub);

NONMATCH("asm/code_0802BD40/update_sub_state.s", void update_sub_state(struct FollowObj *obj, struct FollowObj *sub))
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
        ((struct Bits246 *)obj)->mid3 = 0;
        ((u8 *)obj)[0x20B] &= 0x7F;
        obj->unk208 |= 1;
        ((struct Bits214 *)sub)->low3 = 3;
        obj_set_id(sub, 0x1001);
        obj_release_oam(obj->oamA8);
        pair_turn_and_sample(obj, 0);
        break;
    }
    case 5:
    {
        u8 contact;
        struct FollowObj *entry;
        u32 kind;
        u32 record;
        struct FollowSprite *sprite;

        contact = 0;
        if (!(sub->flags353 & 4))
            contact = find_obj_contact(sub, 0, obj->subs, obj->range10B);
        if ((sub->flags353 & 4) || contact != 0 || probe_obj_cells(sub, 0) != 0)
        {
            if (sub->flags35B & 8)
            {
                if (sub->flags353 & 4)
                {
                    if (sub->ptr294->unk23 == 4)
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
                        sub->rate4 = (sub->ptr294->unk23 == 3) ? 8 : 9;
                }
                else
                    sub->rate4 = (sub->ptr294->unk23 == 3) ? 6 : 7;
            }
            else
            {
                if (sub->flags353 & 4)
                {
                    if (sub->ptr294->unk23 == 4)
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
                        sub->rate4 = (sub->ptr294->unk23 == 3) ? 8 : 9;
                }
                else
                    sub->rate4 = (sub->ptr294->unk23 == 3) ? 6 : 7;
            }
        }
        if (sub->ptr294->flags12 & 8)
            sub->rate4 = 7;
        if (sub->rate4 == 5)
            break;
        sprite = sub->ptr294;
        record = sprite->unk21;
        if (sub->flags35B & 8)
        {
            if (sprite->unk23 == 3)
                record += 10;
            else
                record += 5;
        }
        else
        {
            if (sprite->unk23 == 3)
                record += 10;
            else
                record += 5;
        }
        obj_load_record(sub->ptr294, record, 0, 0, 0);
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
            obj_start_state(sub);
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
                    obj_load_record(sub->aux36C, rec->record, 0, 0, 0);
                    if (sub->count355 == 0x3B)
                    {
                        sound_stop_song(sub->bank54 == 0 ? 0x157 : 0x87);
                        set_slot_value(sub->bank54 == 0 ? 0x158 : 0x156, -1);
                    }
                }
            }
        }
        motion_obj_step_motion(sub);
        update_linked_pos(sub, obj->subs, 0, 0);
        if ((*obj->keysD0 & sub->frame->half4) && sub->unk25C == -1)
            break;
        if (sub->unk25C != -1 || sub->count355 <= 0x3B)
        {
            obj_enter_stage3_unlink(sub);
            ((struct Bits351 *)sub->ptr388)->bit6 = 0;
            break;
        }
        sound_stop_song(sub->bank54 == 0 ? 0x158 : 0x156);
        sub->rate4 = 0xB;
        sub->vt338->step38.fn((u8 *)sub + sub->vt338->step38.offset, 1);
        ((struct SpriteMode12 *)sub->ptr294)->mode = 1;
        set_slot_value(sub->bank54 == 0 ? 0x9C : 0x9A, -1);
        break;
    case 11:
        if (!(sub->ptr294->flags12 & 8))
            break;
        if (find_obj_contact(sub, 1, obj->subs, obj->range10B) || probe_obj_cells(sub, 1))
            sub->count355 = 5;
        else
            sub->count355 = 0x28;
        ((struct Bits214 *)sub)->low3 = 0;
        sub->rate4 = 0xC;
        obj_load_record(sub->aux36C, 5, 0, 0, 0);
        ((struct SpriteMode12 *)sub->aux36C)->mode = 1;
        break;
    case 12:
        if (sub->aux36C->unk21 == 5 && (sub->aux36C->flags12 & 8))
            obj_load_record(sub->aux36C, 6, 0, 0, 0);
        if (sub->count355 != 0 && --sub->count355 == 0)
        {
            obj_enter_stage3_unlink(sub);
            ((struct Bits351 *)sub->ptr388)->bit6 = 0;
        }
        break;
    case 0x3E:
        if (!(sub->ptr294->flags12 & 8))
            break;
        ((struct Bits214 *)sub)->low3 = 2;
        ((struct Bits24 *)sub)->low3 = 5;
        motion_obj_set_move_target(sub, 0xC, 0x75 >> ((struct BitsFB *)obj)->bit2, -1);
        obj_set_id(sub, 0x1002);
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
        motion_obj_step_motion(sub);
        if (((u8 *)obj)[0x20A] & 2)
            motion_obj_step_motion(sub);
        update_linked_pos(sub, obj->subs, 0, 0);
        if (sub->unk25C != -1)
            break;
        update_pair_facing(obj, 1, 1);
        ((struct Bits214 *)sub)->low3 = 3;
        ((u8 *)obj)[0x20B] &= 0x7F;
        obj->unk208 |= 1;
        ((struct Bits246 *)obj)->mid3 = 0;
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
            pair_turn_and_sample(obj, 0);
        ((struct Bits24 *)sub)->low3 = sub->dir2 >> 5;
        ((struct Bits20B *)obj)->bit4 = 0;
        sub->frame->slot10[0] = sub->frame->unk12;
        sub->frame->unk12 = 0xFF;
        advance_anim_frame(obj, sub, 0, 0);
        if (!(obj->unk208 & 0x10) && !(sub->flags352 & 0x80))
        {
            sub->frame->unk14 = sub->frame->slot10[0];
            sub->frame->slot10[0] = 0;
            advance_anim_frame(obj, sub, 0, 0);
        }
        break;
    }
    case 0x46:
        if (--sub->count355 != 0)
            break;
        obj_set_id(sub, 0x1046);
        motion_obj_set_move_target(sub, 0x10, 0x64, (s16)obj->unk100);
        sub->rate4 = 0x47;
        break;
    case 0x47:
        motion_obj_step_motion(sub);
        update_linked_pos(sub, obj->subs, 0, 0);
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
        pair_turn_and_sample(obj, 0);
        break;
    case 0x48:
        motion_obj_step_motion(sub);
        if (((u8 *)obj)[0x20A] & 2)
            motion_obj_step_motion(sub);
        update_linked_pos(sub, obj->subs, 0, 0);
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
END_NONMATCH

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
    ((struct Bits246 *)obj)->mid3 = 0;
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
    advance_anim_frame(obj, sub, 0, 0);
    if ((obj->unk208 & 0x10) == 0 && (sub->flags352 & 0x80) == 0)
    {
        sub->frame->unk14 = sub->frame->slot10[0];
        sub->frame->slot10[0] = 0;
        advance_anim_frame(obj, sub, 0, 0);
    }
    ((struct Bits351 *)sub->ptr388)->bit6 = 0;
    if ((obj->unk208 & 0x10) != 0)
    {
        struct FollowObj *partner;

        sub->ptr388->rate4 = 0;
        advance_anim_frame(obj, sub->ptr388, sub->flags352 >> 7, 0);
        partner = sub->ptr388;
        partner->speed = obj->unk100;
        partner->unk260 = obj->unk100;
        pair_turn_and_sample(obj, 0);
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
    pressed = obj_test_mode(obj, 0);
    if (((u32)pressed << 24) == 0)
        goto advance;
    lead = obj->partA;
    frame = lead->frame;
    if ((frame->state16 & 0x80) == 0)
    {
        obj_state_tick(obj, lead);
        goto advance;
    }
    reset_slot_50(obj);
advance:
    advance_anim_frame(obj, obj->partA, 0, animFlag);
}
