#include "global.h"

struct PartShapeSrc
{
    u8 filler0[0x16];
    u16 row16;
    u8 filler18[0x1E - 0x18];
    u8 table1E:4;
    u8 unk1E_4:4;
    u8 prio1F_0:2; /* the two OAM priority limits of a group's shape */
    u8 prio1F_2:2;
    u8 unk1F_4:4;
    u8 filler20[0x34 - 0x20];
    u32 *affine34; /* [2]: affine slot + 1 */
};

/* One sprite of an object's OAM list. */
struct OamNode
{
    u16 attr0;
    u16 attr1;
    u16 attr2;
    u16 pad6;
    u32 attr8;
    u8 fillerC[0x10 - 0xC];
    struct OamNode *next;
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
extern u8 gUnk_02000001[];

extern const u8 *const gTablePartRows[];

struct ContactObj
{
    u8 id0;
    u8 link1;
    u8 filler2[0x06 - 0x02];
    u16 scrX;  /* screen position in pixels */
    u16 scrY;
    u16 scrH;  /* height above the ground in pixels */
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 posZB;
    u8 filler1C[0x24 - 0x1C];
    u8 dir24;
    u8 moveBits25;
    u8 flags26;         /* bit 1: on the upper level (obj_update_cell_levels reads LevelTile.lvlB) */
    u8 filler27[0x29 - 0x27];
    s8 listIndex29;
    u8 filler2A[0x34 - 0x2A];
    s32 tgtX;
    s32 tgtY;
    s32 tgtZ;
    s32 tgtZB;
    u8 filler44[0x4C - 0x44];
    u16 h4C;
    u8 filler4E[0x54 - 0x4E];
    u8 group54;
    u8 filler55[0x20C - 0x55];
    u8 flags20C;
    u8 flags20D;
    u8 flags20E;
    u8 flags20F;
    u8 flags210;
    u8 flags211;
    u8 flags212;
    u8 change213;
    u8 filler214[0x216 - 0x214];
    u8 flags216;
    u8 flags217;        /* bit 0: recompute the cell levels even when not moving */
    u8 filler218[0x230 - 0x218];
    s32 cellX230;       /* the position obj_update_cell_levels reads the cell at (unused when < 0) */
    s32 cellY234;
    u8 touchGroup238;
    u8 filler239[0x23C - 0x239];
    u8 prio23C;  /* OAM priority of the overhead icon */
    u8 icon23D;  /* overhead icon: 0 none, else gOamEntryTemplateTable index + 1 */
    u16 h23E;
    u16 h240;
    u8 filler242[0x24C - 0x242];
    s32 v24C;
    s32 v250;
    u8 filler254[0x258 - 0x254];
    s32 speed258;
    s32 counter25C;
    u8 filler260[0x270 - 0x260];
    s16 partOff270;    /* collision box Y offset from posY (8.8 fixed point px) */
    u16 size272;       /* collision box (8.8 fixed point px): X width */
    u16 zExt274;       /* collision box: Z height */
    u16 size276;       /* collision box: Y depth */
    u16 box2W278;      /* second box (8.8 fixed point px): X width */
    u16 box2H27A;      /* second box: Z height */
    u16 box2D27C;      /* second box: Y depth */
    u16 box2InnerW27E; /* second box width, 8 px narrower unless flags20E & 0x38 */
    u16 box2InnerD280; /* second box depth, 2 px shallower unless flags20E & 0x38 */
    u8 pxW282;         /* width in whole pixels */
    u8 pxH283;         /* height in whole pixels */
    u8 filler284[0x290 - 0x284];
    u8 *layer290;       /* the map its cells are read from (tile_ptr_at) */
    struct PartShapeSrc *shape294;
    u8 filler298[0x2B5 - 0x298];
    u8 moveFlags2B5;
    u8 axisFlags2B6;
};


/* The bit fields obj_resolve_contacts uses, laid over a ContactObj. */
struct ContactBits
{
    u8 filler0[0x24];
    u16 dir : 3;   /* dir24: facing, 0-7 */
    u16 sides : 4; /* sides blocked this frame: 1, 2, 4, 8 */
    u16 kind : 2;  /* 1 stands under, 2 stands on another object */
    u16 rest24 : 7;
    u8 filler26[0x20C - 0x26];
    u32 active : 1;     /* flags20C bit 0 */
    u32 unk20C_1 : 4;
    u32 pushesLow : 1;  /* bit 5: pushes objects whose flags20E & 0x38 is clear */
    u32 blockedLow : 1; /* bit 6 */
    u32 unk20C_7 : 1;
    u32 blocked : 1;    /* flags20D bit 0 */
    u32 pushes : 1;     /* flags20D bit 1 */
    u32 unk20D_2 : 22;
    u32 unk210 : 29;
    u32 change213_5 : 1; /* change213 bit 5, cleared when it lands on another object */
    u32 unk213_6 : 2;
};

#define CONTACT_BITS(obj) ((struct ContactBits *)(obj))

/* The height of the object's base: posZ, plus posZB when it is raised or sinking below a target that is too */
static inline s32 contact_base_z(struct ContactObj *obj)
{
    s32 z = obj->posZ;

    if (obj->posZB > 0 || (obj->posZB < 0 && obj->tgtZB < 0))
        z += obj->posZB;
    return z;
}

void obj_stop_motion(void *obj);
void obj_finish_move_step(void *obj);

/* A map cell as obj_update_cell_levels reads it: the OAM priority levels of its two floors. */
struct LevelTile
{
    u32 lo20 : 20;
    u32 top : 4;   /* the cell is open above when 0 */
    u32 lvlA : 2;  /* priority level, lower floor */
    u32 lvlB : 2;  /* priority level, upper floor (flags26 bit 1) */
    u32 stop : 1;  /* a level boundary: the search stops here */
    u32 rest : 3;
};

struct LevelTile *tile_ptr_at(u8 *map, s16 x, s16 y);

struct Bit0Byte
{
    u8 bit0 : 1;
    u8 rest : 7;
};
extern u8 gUnk_02001000[];

NONMATCH("asm/code_08040FB4/obj_update_cell_levels.s", void obj_update_cell_levels(struct ContactObj *obj))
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

    if ((*(u32 *)&obj->flags20C & (u32)gUnk_02001000) != (u32)gUnk_02001000)
        return;
    if (obj->flags216 & 0x20)
        return;
    if (!(obj->flags217 & 1) && obj->posX == obj->tgtX && obj->posY == obj->tgtY && obj->posZ == obj->tgtZ
        && obj->posZB == obj->tgtZB)
        return;

    w = obj->box2W278 >> 8;
    d = obj->box2D27C >> 8;
    if (obj->flags210 & 0x80)
    {
        px = obj->posX / 0x100;
        py = obj->posY / 0x100;
        end = (px + ((w >> 1) - 1)) / 16;
        yEnd = (py - d) / 16;
        for (y = py / 16; y >= yEnd; y--)
        {
            for (x = (px - (w >> 1)) / 16; x <= end; x++)
            {
                tile = (u8 *)tile_ptr_at(obj->layer290, x, y);
                if (tile[3] & 0x10)
                {
                    obj->shape294->prio1F_0 = obj->shape294->prio1F_2 = obj->prio23C
                        = (obj->flags26 & 2) ? (*(u32 *)tile << 4) >> 30 : (*(u32 *)tile << 6) >> 30;
                    return;
                }
            }
        }
    }

    if (obj->cellX230 >= 0)
    {
        x = obj->cellX230;
        y = obj->cellY234;
    }
    else
    {
        x = obj->posX;
        y = obj->posY;
    }
    x /= 0x1000;
    y /= 0x1000;
    tile = (u8 *)tile_ptr_at(obj->layer290, x, y);
    if (obj->flags26 & 2)
    {
        hi = (*(u32 *)tile << 4) >> 30;
        lo = hi;
        obj->prio23C = hi;
    }
    else
    {
        hi = (*(u32 *)tile << 6) >> 30;
        lo = hi;
        i = (obj->posX - ((w >> 1) << 8)) / 0x1000;
        end = (obj->posX + (((w >> 1) - 1) << 8)) / 0x1000;
        for (; i <= end; i++)
        {
            tile = (u8 *)tile_ptr_at(obj->layer290, i, y);
            if (!(tile[2] & 0xF0) && (*(u32 *)tile << 6) >> 30 > lo)
            {
                hi = (*(u32 *)tile << 6) >> 30;
                lo = hi;
                x = i;
                if (tile[3] & 0x10)
                    break;
            }
        }
        obj->prio23C = hi;
        i = obj->posY / 0x1000;
        end = (obj->posY - obj->posZB) / 0x1000 - 1;
        for (;;)
        {
            i--;
            tile = (u8 *)tile_ptr_at(obj->layer290, x, i);
            v = (*(u32 *)tile << 6) >> 30;
            if (lo > v)
                lo = v;
            if (i <= end)
                break;
            if (hi > v)
                hi = v;
        }
    }
    obj->shape294->prio1F_0 = lo > 0 ? lo : 2;
    obj->shape294->prio1F_2 = hi > 0 ? hi : 2;
    if (obj->prio23C < obj->shape294->prio1F_2)
        obj->prio23C = obj->shape294->prio1F_2;
    ((struct Bit0Byte *)&obj->flags217)->bit0 = 0;
}
END_NONMATCH

/*
 * Writes the OAM entry of an object's status icon (its icon23D kind: 1-3 for a height band, 4-6 for the
 * same bands in the other colour, 7 and 8 for the two special icons) at its screen position, if the
 * icon is on screen, and returns the next free OAM entry. The icon takes its priority from the shape of
 * the object it touches, if any.
 */
struct OamNode *obj_emit_entry(struct ContactObj *obj, struct OamNode *oam, struct ContactObj **list)
{
    u32 flags;
    s16 rise;
    s16 x;
    s16 y;
    struct PartShapeSrc *shape;
    s32 prio;

    flags = *(u32 *)&obj->flags20C;
    if ((flags & (u32)gUnk_02000001) != (u32)gUnk_02000001 || (obj->flags216 & 0x20))
        return oam;

    if ((flags & 0x38000) && (obj->flags20F & 4)
        && (((obj->flags212 & 0x40) && obj->posZB >= 0)
            || (obj->posZB > 0 && (((flags << 14) >> 29) > 2 || (s8)obj->link1 == -1))))
    {
        switch ((*(u32 *)&obj->flags20C << 14) >> 29)
        {
        case 1:
        case 2:
            rise = obj->posZB / 0x100 - obj->scrH;
            if (rise <= 10)
                obj->icon23D = 1;
            else if (rise <= 20)
                obj->icon23D = 2;
            else
                obj->icon23D = 3;
            if ((*(u32 *)&obj->flags20C & 0x38000) == 0x10000)
                obj->icon23D += 3;
            break;
        case 3:
            obj->icon23D = 7;
            break;
        case 4:
            obj->icon23D = 8;
            break;
        }
    }
    else
    {
        obj->icon23D = 0;
    }

    if (obj->icon23D != 0)
    {
        x = (u16)(gOamEntryTemplateTable[obj->icon23D - 1].dx + obj->scrX);
        y = (u16)(obj->scrY - obj->scrH + (s8)gOamEntryTemplateTable[obj->icon23D - 1].dy);
        if (x >= -16 && x <= 256 && y >= -16 && y <= 0xB0)
        {
            if ((s8)obj->touchGroup238 >= 0)
                shape = list[(s8)obj->touchGroup238]->shape294;
            else
                shape = NULL;
            prio = obj->prio23C;
            if (shape != NULL)
            {
                if (prio > shape->prio1F_0)
                    prio = shape->prio1F_0;
                if (prio > shape->prio1F_2)
                    prio = shape->prio1F_2;
                oam->attr8 = shape->affine34[2] - 1;
            }
            else
            {
                oam->attr8 = (prio << 30) | 0x3FFFC000;
            }
            oam->attr0 = gOamEntryTemplateTable[obj->icon23D - 1].attr0 | (y & 0xFF);
            oam->attr1 = gOamEntryTemplateTable[obj->icon23D - 1].attr1 | (x & 0x1FF);
            oam->attr2 = (prio << 10) | 0xF000 | gOamEntryTemplateTable[obj->icon23D - 1].attr2;
            oam->pad6 = 0;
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
void obj_load_part_shape(struct ContactObj *obj)
{
    const u8 *row = gTablePartRows[obj->shape294->table1E];

    if (row != NULL)
    {
        row += obj->shape294->row16 * 7;
        obj->size272 = ((((row[0] >> 3) << 1) & 0x3F) + 2) * 0x100;
        obj->zExt274 = ((((row[0] << 3) | (row[1] >> 5)) & 0x3F) + 1) * 0x100;
        obj->size276 = ((((row[1] << 1) | (row[2] >> 7)) & 0x3F) + 1) * 0x100;
        obj->box2W278 = ((((row[2] >> 2) << 1) & 0x3F) + 2) * 0x100;
        obj->box2H27A = ((((row[2] << 4) | (row[3] >> 4)) & 0x3F) + 1) * 0x100;
        obj->box2D27C = ((((row[3] << 2) | (row[4] >> 6)) & 0x3F) + 1) * 0x100;
        obj->partOff270 = (row[4] & 0x3F) * 0x100;
        obj->pxW282 = (((row[5] >> 3) << 1) & 0x3F) + 2;
        obj->pxH283 = (((row[5] << 3) | (row[6] >> 5)) & 0x3F) + 1;
        if (obj->partOff270 & 0x20)
            obj->partOff270 |= 0xC0;
    }
    else
    {
        obj->size272 = 16 << 8;
        obj->zExt274 = 32 << 8;
        obj->size276 = 8 << 8;
        obj->box2W278 = 16 << 8;
        obj->box2H27A = 32 << 8;
        obj->box2D27C = 8 << 8;
        obj->partOff270 = 0;
        obj->pxW282 = 16;
        obj->pxH283 = 32;
    }
    obj->box2InnerW27E = obj->box2W278;
    obj->box2InnerD280 = obj->box2D27C;
    if (!(obj->flags20E & 0x38))
    {
        obj->box2InnerW27E = obj->box2W278 - (8 << 8);
        obj->box2InnerD280 = obj->box2D27C - (2 << 8);
    }
}

/* Sets the size (8.8 fixed point) of the contact object's first box (boxNo 0) or its second. A nonzero width,
 * depth or height is in pixels; zero takes the size from the object's part shape row, or from the 16 x 32 x 8 px
 * default when the object has no table. */
void obj_set_part_sizes(struct ContactObj *obj, u32 boxNo, u8 width, u8 depth, u8 height)
{
    const u8 *sizeRow = gTablePartRows[obj->shape294->table1E];

    if (sizeRow != NULL)
    {
        sizeRow += obj->shape294->row16 * 7;
        if (boxNo == 0)
        {
            obj->size272 = width ? width << 8 : ((((sizeRow[0] >> 3) << 1) & 0x3F) + 2) * 0x100;
            obj->zExt274 = height ? height << 8 : ((((sizeRow[0] << 3) | (sizeRow[1] >> 5)) & 0x3F) + 1) * 0x100;
            obj->size276 = depth ? depth << 8 : ((((sizeRow[1] << 1) | (sizeRow[2] >> 7)) & 0x3F) + 1) * 0x100;
        }
        else
        {
            obj->box2W278 = width ? width << 8 : ((((sizeRow[2] >> 2) << 1) & 0x3F) + 2) * 0x100;
            obj->box2H27A = height ? height << 8 : ((((sizeRow[2] << 4) | (sizeRow[3] >> 4)) & 0x3F) + 1) * 0x100;
            obj->box2D27C = depth ? depth << 8 : ((((sizeRow[3] << 2) | (sizeRow[4] >> 6)) & 0x3F) + 1) * 0x100;
        }
    }
    else
    {
        if (boxNo == 0)
        {
            obj->size272 = width ? width << 8 : 16 << 8;
            obj->zExt274 = height ? height << 8 : 32 << 8;
            obj->size276 = depth ? depth << 8 : 8 << 8;
        }
        else
        {
            obj->box2W278 = width ? width << 8 : 16 << 8;
            obj->box2H27A = height ? height << 8 : 32 << 8;
            obj->box2D27C = depth ? depth << 8 : 8 << 8;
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
void obj_try_ride_platform(struct ContactObj *obj, struct ContactObj **list)
{
    struct ContactObj *platform;
    s32 objLeft;
    s32 platformLeft;
    s32 overlap;
    s32 objY;
    s32 platformY;
    u16 objWidth;
    u16 platformWidth;
    u16 objDepth;
    u16 platformDepth;

    if (!(obj->flags20C & 1))
        return;
    if (obj->flags216 & 0x20)
        return;
    if (obj->listIndex29 == -1)
        return;
    if (!(obj->flags20D & 0x40))
        return;
    if (obj->counter25C > 0)
        return;
    if (obj->posZ + obj->posZB > obj->tgtZ + obj->tgtZB)
        return;
    if (obj->speed258 > 0)
        return;

    platform = list[obj->listIndex29];
    if (!(platform->flags20C & 1))
        return;

    obj->posX += platform->posX - platform->tgtX;
    obj->posY += platform->posY - platform->tgtY;
    obj->posZ = platform->posZ;
    obj->posZB = platform->posZB + platform->zExt274;

    objWidth = obj->size272;
    platformWidth = platform->size272;
    objLeft = obj->posX - (objWidth >> 1);
    platformLeft = platform->posX - (platformWidth >> 1);
    if (platformLeft < objLeft)
        overlap = platformLeft + platformWidth - objLeft;
    else
        overlap = objLeft + objWidth - platformLeft;
    if (overlap <= 0)
        return;

    objDepth = obj->size276;
    platformDepth = platform->size276;
    objY = obj->posY + obj->partOff270;
    platformY = platform->posY + platform->partOff270;
    if (platformY > objY)
        overlap = objY - (platformY - platformDepth);
    else
        overlap = platformY - (objY - objDepth);
    if (overlap <= 0)
        return;

    if ((s8)obj->link1 == -1)
    {
        obj->link1 = obj->listIndex29;
        obj->counter25C = -1;
    }
}

NONMATCH("asm/code_08040FB4/obj_resolve_contacts.s", void obj_resolve_contacts(struct ContactObj *obj, struct ContactObj **list, u32 count, u8 flag))
{
  struct ContactObj *other;
  s32 objLeft;
  s32 objPosY;
  s32 objTopZ;
  s32 remain;
  if (!(obj->flags20C & 1))
  {
    return;
  }
  if (obj->flags216 & 0x20)
  {
    return;
  }
  if (!(CONTACT_BITS(obj)->blockedLow | CONTACT_BITS(obj)->blocked))
  {
    return;
  }
  objLeft = obj->posX - (obj->size272 >> 1);
  objPosY = obj->posY;
  objTopZ = obj->posZ;
  if ((obj->posZB > 0) || ((obj->posZB < 0) && (obj->tgtZB < 0)))
  {
    objTopZ += obj->posZB;
  }
  if (obj->flags20D & 1)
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
    if (((((obj->group54 != other->group54) && ((flag == 0) || (other->flags210 & 0x20))) && (other->flags20C & 1)) && ((!(other->flags216 & 0x20)) || (other->group54 == obj->listIndex29))) && (other->listIndex29 != obj->group54))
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
      s32 objTz;
      s32 ov;
      s32 ovZ;
      s32 tgtX;
      s32 tgtY;
      s32 otherTgtX;
      s32 otherTgtY;
      s32 objPart;
      s32 otherPart;
      s32 v;
      if (!(other->flags20E & 0x38))
      {
        ctact = CONTACT_BITS(obj)->blockedLow & CONTACT_BITS(other)->pushes;
        touch = CONTACT_BITS(other)->blocked & CONTACT_BITS(obj)->pushesLow;
      }
      else
      {
        ctact = CONTACT_BITS(obj)->blocked & CONTACT_BITS(other)->pushes;
        touch = CONTACT_BITS(other)->blocked & CONTACT_BITS(obj)->pushes;
      }
      if (!ctact)
      {
        continue;
      }
      otherW = other->size272;
      otherLeft = other->posX - (otherW >> 1);
      objW = obj->size272;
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
      otherPart = other->partOff270;
      otherH = other->size276;
      otherY = other->posY + otherPart;
      objPart = obj->partOff270;
      objH = obj->size276;
      objY = objPosY + objPart;
      if (otherY > objY)
      {
        ov = objY - (otherY - otherH);
      }
      else
      {
        ov = otherY - (objY - objH);
      }
      if (ov <= 0)
      {
        break;
      }
      ovZ = objTopZ;
      otherTopZ = contact_base_z(other);
      if (otherTopZ <= ovZ)
      {
        ovZ = (otherTopZ + other->zExt274) - ovZ;
      }
      else
      {
        ovZ = (ovZ + obj->zExt274) - otherTopZ;
      }
      if (ovZ < 0)
      {
        break;
      }
      side = 0;
      sideOther = 0;
      kind = 0;
      kindOther = 0;
      if (obj->listIndex29 == other->group54)
      {
        kind = 2;
        kindOther = 1;
      }
      else
      {
        objTz = obj->tgtZ + obj->tgtZB;
        if ((objTz + obj->zExt274) <= otherTopZ)
        {
          kind = 1;
          kindOther = 2;
        }
        else
          if (objTz >= (otherTopZ + other->zExt274))
        {
          kind = 2;
          kindOther = 1;
        }
      }
      if (kind == 2)
      {
        if (obj->listIndex29 != other->group54)
        {
          obj->posZB = (obj->posZB + ovZ) & 0xFFFFFF00;
        }
        obj->touchGroup238 = other->group54;
        obj->link1 = other->group54;
        if (obj->moveFlags2B5 & 8)
        {
          obj_stop_motion(obj);
        }
        else
          if (obj->counter25C >= 0)
        {
          obj->counter25C = -1;
          CONTACT_BITS(obj)->change213_5 = 0;
          obj->v24C = (obj->v250 = -1);
          obj->h23E = obj->h240;
        }
      }
      else
        if (kind == 1)
      {
        if (((obj->h4C & 0x180) != 0x80) && (other->listIndex29 != obj->group54))
        {
          obj->posZB -= ovZ;
          if ((obj->counter25C >= 0) && (obj->speed258 > 0))
          {
            obj->speed258 = -obj->speed258;
          }
        }
      }
      else
      {
        tgtY = obj->tgtY;
        otherTgtY = other->tgtY;
        tgtX = obj->tgtX;
        otherTgtX = other->tgtX;
        objLeft = objPart;
        if ((tgtX == otherTgtX) && (tgtY == otherTgtY))
        {
          dir = CONTACT_BITS(obj)->dir;
          if (dir <= 1)
          {
            side = 1;
            sideOther = 4;
          }
          else
            if (dir <= 2)
          {
            side = 8;
            sideOther = 2;
          }
          else
            if (dir <= 5)
          {
            side = 4;
            sideOther = 1;
          }
          else
            if (dir <= 6)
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
          objY = tgtY + objPart;
          ovZ = otherTgtY + otherPart;
          if (((objY - objH) < (otherTgtY + otherPart)) && (objY > (ovZ - otherH)))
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
          else
            if (tgtY > otherTgtY)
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
        else
          if (side == 2)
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
        else
          if (side == 1)
        {
          if (obj->posY < tgtY)
          {
            v = other->posY + ((objH + otherPart) - objLeft);
            if (v > tgtY)
            {
              v = tgtY;
            }
            if (v > obj->posY)
            {
              obj->posY = v;
            }
          }
        }
        else
          if (obj->posY > tgtY)
        {
          v = other->posY + ((otherPart - otherH) - objPart);
          if (v < obj->tgtY)
          {
            v = tgtY;
          }
          if (v < obj->posY)
          {
            obj->posY = v;
          }
        }
      }
      if (ctact)
      {
        CONTACT_BITS(obj)->sides |= side;
        CONTACT_BITS(obj)->kind |= kind;
        if (((s8) obj->id0) == (-1))
        {
          obj->id0 = other->group54;
        }
        if (!(other->flags20E & 0x38))
        {
          obj->moveBits25 |= 2;
        }
        else
        {
          obj->moveBits25 |= 4;
        }
      }
      if (touch)
      {
        CONTACT_BITS(other)->sides |= sideOther;
        CONTACT_BITS(other)->kind |= kindOther;
        if (((s8) obj->id0) == (-1))
        {
          obj->id0 = other->group54;
        }
        other->moveBits25 |= 4;
      }
    }
  }

  if (CONTACT_BITS(obj)->sides)
  {
    if (obj->moveFlags2B5 & 7)
    {
      if (obj->axisFlags2B6 & 0x40)
      {
        obj_finish_move_step(obj);
        obj_stop_motion(obj);
      }
    }
  }
}
END_NONMATCH

NONMATCH("asm/code_08040FB4/obj_step_toward_goal.s", u32 obj_step_toward_goal(struct ContactObj *obj))
{
    u32 moved = 0;

    if (obj->posX != obj->tgtX)
    {
        obj->posX += (obj->posX < obj->tgtX) ? 0x100 : -0x100;
        moved = 1;
    }
    if (obj->posY != obj->tgtY)
    {
        obj->posY += (obj->posY < obj->tgtY) ? 0x100 : -0x100;
        moved = 1;
    }
    return moved;
}
END_NONMATCH
