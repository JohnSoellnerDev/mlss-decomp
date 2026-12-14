#include "global.h"
#include "ram_routines.h"
#include "tile_window.h"

struct PartObj
{
    u16 unk0;
    u16 unk2;
    u16 unk4;
    u16 unk6;
    u32 unk8;
    u8 filler0C[0x11 - 0x0C];
    u8 flags11;
    u8 flags12;
    u8 filler13[0x14 - 0x13];
    u16 unk14;
    u8 filler16[0x18 - 0x16];
    const u8 *descriptor;
    u8 filler1C[0x1F - 0x1C];
    u8 unk1F;
    u8 filler20[0x40 - 0x20];
    u8 *block;
    u8 filler44[0x4C - 0x44];
    u8 *sprite;
    u8 filler50[0x64 - 0x50];
    struct PartObj *prev;
    struct PartObj *next;
    u8 filler6C[0xE4 - 0x6C];
    u8 *state;
    u8 fillerE8[0xF0 - 0xE8];
    u8 *unkF0;
    u8 filler0F4[0x774 - 0xF4];
    u16 unk774;
    u16 unk776;
    u16 unk778;
    u16 unk77A;
};

struct Bits11
{
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 hi3 : 3;
};

struct Bits12
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

struct ActiveMgr
{
    u8 filler0;
    u8 count;
    u8 filler2[0xC - 2];
    u16 palSlots[12]; /* what each OBJ palette bank holds, 0xFFFF = free */
    u16 unk24; /* the default palette key (restored into unk26 by refresh_sprite_state) */
    u16 unk26; /* palette key the next free palSlots entry gets; 0xFFFF: none pending */
    u8 filler28[0x30 - 0x28];
    struct PartObj *head;
    struct PartObj *tail;
};

extern struct ActiveMgr *gModelCtx;
extern const s16 gOffsetRows[];
extern const u8 gMapObjDescriptor[];
extern u8 *gWorkBuf;
extern u8 *gWorld;
extern u8 gUnk_02000420[];
extern const u8 gUnk_083BA8A0[];
extern const u8 gUnk_083BA8AC[];
extern u8 gGlyphIndexTable[];
extern u32 gMapTable[];
extern u8 gSys[];
extern u8 gUnk_02000180[];
u32 table_085213b8(u32 index);
void queue_display_entry(u32 kind, void *text, void *dst, u32 size, u32 a, u32 b);
void psg_wave_setup(u8 *base, u32 width, u32 x, u32 y, u32 glyph, s32 ch, u32 pal, u32 zero);
void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag);
extern const u8 gSpriteObjectTag[];
void obj_setup_map_object(struct PartObj *obj, u32 prio, u32 arg, u32 cfg, s32 a, s32 b, u32 ptr);
void *create_obj_de4(u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void offset_three_words_camera(s32 *a, s32 *b, s32 *c, u32 d);
void unknown_code_08084032(struct PartObj *obj, s32 x, s32 y);

/* The pose an actor shows (obj->pose): its frame-box scale and which frame table it uses. */
struct FramePose
{
    u8 filler0[4];
    s16 scaleX;
    s16 scaleY;
    u8 filler8[0x16 - 0x8];
    u16 anim;       /* row block in gAnimIndexMode3 */
    u8 filler18[0x1E - 0x18];
    u8 mode1E;      /* low 4 bits: frame table mode (1 or 3) */
    u8 filler1F[0x23 - 0x1F];
    u8 key;         /* the row key to look for */
};

struct FrameObj
{
    u8 filler0[8];
    struct FramePose *pose;
    u8 fillerC[0x28 - 0xC];
    u8 *data;
    u8 filler2C[0x44 - 0x2C];
    s8 unk44;       /* frame box, scaled from the row */
    s8 unk45;
    s8 unk46;
    s8 unk47;
    s8 unk48;
    s8 unk49;
    u8 filler4A[0x76 - 0x4A];
    u8 flags76;
};

/* Frame rows: 9 bytes each (key, 6 box values, -, end flag); a key of -1 ends a block. */
extern const s16 gAnimIndexMode1[];
extern const s8 gRowsMode1[];
extern const s16 gAnimIndexMode3[];
extern const s8 gRowsMode3[];

struct Bits0
{
    u8 bit0 : 1;
    u8 hi7 : 7;
};

struct SysBase
{
    u16 unk0;      /* OBJ palette banks to upload, one bit per bank */
    u16 unk2;      /* palette banks to upload: one bit per 32-byte bank (bit 8 = BG bank 8) */
    u8 filler4[0x888 - 4];
    u8 flags888;   /* bits 1-2 set: use the alternate palettes */
};

struct PoseBits11
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 hi1 : 1;
};

struct PoseBits12
{
    u8 b0 : 1;
    u8 mid : 2;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 hi3 : 3;
};

/* Sets up a map object at (x, y) through obj_setup_map_object, points it at the shared map object
 * descriptor, and clears its four 16-bit fields at 0x774..0x77A. */
struct PartObj *create_map_object(struct PartObj *obj, u8 prio, u32 arg, u8 cfg, s16 x, s16 y, u32 ptr)
{
    obj_setup_map_object(obj, prio, arg, cfg, x, y, ptr);
    obj->descriptor = gMapObjDescriptor;
    obj->unk778 = 0;
    obj->unk774 = 0;
    obj->unk77A = 0;
    obj->unk776 = 0;
    return obj;
}

/* Like create_map_object at (0, 0): sets up a map object, points it at the shared map object
   descriptor and clears its four 16-bit fields at 0x774..0x77A. */
struct PartObj *map_object_init_default(struct PartObj *obj, u8 prio, u32 arg, u8 cfg, u32 ptr)
{
    obj_setup_map_object(obj, prio, arg, cfg, 0, 0, ptr);
    obj->descriptor = gMapObjDescriptor;
    obj->unk778 = 0;
    obj->unk774 = 0;
    obj->unk77A = 0;
    obj->unk776 = 0;
    return obj;
}

struct SpriteRec
{
    u8 filler0[0x04];
    s16 unk4;
    s16 unk6;
    s16 unk8;
    s16 unkA;
    s16 unkC;
    u16 partImage;
    u8 filler10;
    u8 flags11;
    u8 bits12;
    u8 filler13[0x16 - 0x13];
    u16 recImage;
    u8 filler18[0x1E - 0x18];
    u8 palette1E;
    u8 filler1F;
    u8 anim20;
};

struct SpriteObj
{
    u8 filler0[0x08];
    struct SpriteRec *pose;
    u8 filler0C[0x28 - 0x0C];
    struct SpriteNode *ring;
    u8 filler2C[0x30 - 0x2C];
    struct SpriteObj *nextChild;
    u8 filler34[0x76 - 0x34];
    u8 mode;
    u8 filler77[0x79 - 0x77];
    u8 flags;
    u8 filler7A[0xC6 - 0x7A];
    u8 defMode;
};

struct ImgEntry
{
    u16 image;
    u8 filler2[6];
    s8 mode8;
};

struct SpriteBlock
{
    u8 filler0[0x1C];
    u8 flags;
};

struct SpriteNode
{
    struct SpriteNode *next;
    u8 filler04[0x10 - 0x04];
    struct SpriteRec *part;
    u8 filler14[0x38 - 0x14];
    struct SpriteObj *children;
    u8 filler3C[0xE4 - 0x3C];
    struct ImgEntry *imgEntry;
    u8 fillerE8[0xEC - 0xE8];
    s16 anim;
    u8 fillerEE[0xF0 - 0xEE];
    struct SpriteBlock *block;
    u8 fillerF4[0xF6 - 0xF4];
    s16 speed;
    s16 size;
    u8 fillerFA[0x11E - 0xFA];
    u16 flags;
};

struct SpriteWorld
{
    u8 filler0[0x0C];
    u8 active;
    u8 filler0D[0x70 - 0x0D];
    struct SpriteNode *listHead;
    struct SpriteNode *listSecond;
};

struct ModeBits76
{
    u8 b0 : 1;
    u8 state : 2;
    u8 hold : 3;
    u8 hi : 2;
};

void obj_setup_load(struct SpriteRec *p, s32 image);
void sprite_entry_update(struct SpriteRec *p);

static inline void sprite_update_part(struct SpriteRec *p, s32 mode, u32 flags, s32 flip, s32 bit4, s32 anim)
{
    u16 img = p->partImage;
    obj_load_record(p, mode, flags, 0, 0);
    p->partImage = img;
    ((struct PoseBits12 *)&p->bits12)->b3 = 0;
    ((struct PoseBits11 *)&p->flags11)->bit6 = flip;
    sprite_entry_update(p);
    p->anim20 = anim;
    ((struct PoseBits12 *)&p->bits12)->b4 = bit4;
}

/* Sets the action of obj: mode and image (negative or 0 means the defaults of the ring head or
 * the pose). For a ring head in state 2 the bros' images are swapped for their alternatives,
 * and when both bros are active the partner's part is loaded with the matching image too. In
 * state 4 the mode comes from the head's image entry. Then the image is loaded and the part of
 * obj, or of every member of its ring, is updated. */
void sprite_set_action(struct SpriteObj *obj, s32 mode, s32 image, u32 flags)
{
    struct SpriteRec *part;
    struct SpriteNode *node;
    struct SpriteNode *scan;
    struct SpriteObj *child;
    s32 poseAnim;
    s32 defImage;
    s32 defMode;
    s32 bit4;
    s32 flip;
    s32 headImage;
    s32 altA;
    s32 altB;
    s32 state;
    struct SpriteNode *ring;

    if (obj->mode & 0x38) {
        if (obj->ring->anim < 0) {
            return;
        }
    }

    part = obj->pose;
    poseAnim = (s8)part->anim20;
    defImage = part->recImage | ((((u32)part->palette1E << 28) >> 16) + 0x1000);
    defMode = obj->defMode;
    bit4 = 0;
    flip = ((u32)part->flags11 << 25) >> 31;
    if (obj->ring == 0 || obj != (struct SpriteObj *)((u8 *)obj->ring + 8)) {
        headImage = 0;
    } else {
        headImage = obj->ring->imgEntry->image;
        if (headImage == 0) {
            scan = obj->ring->next;
            while (!(scan->block->flags & 0x80)) {
                scan = scan->next;
            }
            headImage = scan->imgEntry->image;
        }
    }

    if (image < 0) {
        image = headImage;
    }
    if (image == 0) {
        image = defImage;
    }
    if (mode < 0) {
        mode = defMode;
    }

    if (obj == (struct SpriteObj *)((u8 *)obj->ring + 8)) {
        state = obj->mode & 6;
        if (state == 2) {
            s16 anim;

            /* Looks up the ring head and its first child; both are set again before the ring
             * walk below, so this leaves no code. */
            if (obj->ring != 0) {
                node = obj->ring;
                child = node->children;
            } else {
                node = 0;
                child = 0;
            }
            anim = obj->ring->anim;
            if (anim == -1) {
                altA = 0x2029;
                altB = 0x2028;
            } else if (anim == -2) {
                altA = 0x2058;
                altB = 0x2057;
            }
            if (image == headImage) {
                if (mode == 0) {
                    if (obj->ring->flags & 0x200) {
                        image = altA;
                    } else if (obj->ring->flags & 0x100) {
                        image = altB;
                    }
                }
                if (image == headImage) {
                    if (obj->ring->speed * 100 < obj->ring->size * 15 && mode == 0) {
                        mode = 0xE;
                    }
                }
            }

            if (((struct SpriteWorld *)gWorld)->active & 0x80) {
                switch (image) {
                case 0x2000: image = 0x203A; break;
                case 0x204D: image = 0x2069; break;
                case 0x2025: image = 0x203C; break;
                case 0x2054: image = 0x206B; break;
                }
                if (image != 0 && image != defImage) {
                    obj_setup_load(part, image);
                }

                sprite_update_part(part, mode, flags, flip, bit4, poseAnim);

                if (obj != (struct SpriteObj *)((u8 *)((struct SpriteWorld *)gWorld)->listHead + 8)) {
                    part = ((struct SpriteWorld *)gWorld)->listHead->part;
                } else {
                    part = ((struct SpriteWorld *)gWorld)->listSecond->part;
                }

                defImage = part->recImage | ((((u32)part->palette1E << 28) >> 16) + 0x1000);
                switch (image) {
                case 0x203A: image = 0x206A; break;
                case 0x2069: image = 0x203B; break;
                case 0x203C:
                    if (mode == 6) {
                        return;
                    }
                    image = 0x206C;
                    break;
                case 0x206B:
                    if (mode == 6) {
                        return;
                    }
                    image = 0x203D;
                    break;
                case 0x2029: image = 0x206E; break;
                case 0x2058: image = 0x203F; break;
                case 0x2028: image = 0x206D; break;
                case 0x2057: image = 0x203E; break;
                case 0x2027: image = 0x2075; break;
                case 0x2056: image = 0x2046; break;
                case 0x2010: image = 0x206F; break;
                case 0x2011: image = 0x2040; break;
                case 0x2008: image = 0x2070; break;
                case 0x2009: image = 0x2041; break;
                case 0x200C: image = 0x2071; break;
                case 0x200D: image = 0x2042; break;
                case 0x2006: image = 0x2072; break;
                case 0x2007: image = 0x2043; break;
                case 0x200A: image = 0x2073; break;
                case 0x200B: image = 0x2044; break;
                case 0x200E: image = 0x2074; break;
                case 0x200F: image = 0x2045; break;
                case 0x2016: image = 0x2077; break;
                case 0x201A: image = 0x2078; break;
                case 0x2014: image = 0x2079; break;
                case 0x2018: image = 0x207A; break;
                case 0x201C: image = 0x207B; break;
                case 0x2012:
                case 0x201E: image = 0x2076; break;
                case 0x2017: image = 0x2048; break;
                case 0x201B: image = 0x2049; break;
                case 0x2015: image = 0x204A; break;
                case 0x2019: image = 0x204B; break;
                case 0x201D: image = 0x204C; break;
                case 0x2013:
                case 0x201F: image = 0x2047; break;
                default:
                    return;
                }
                if (image != defImage) {
                    obj_setup_load(part, image);
                }
                sprite_update_part(part, mode, flags, flip, bit4, poseAnim);
                return;
            }
        } else if (state == 4) {
            if (image == headImage && mode == 0) {
                if (obj->ring->flags & 0x100) {
                    mode = obj->ring->imgEntry->mode8;
                    if (mode == -1) {
                        mode = 1;
                    }
                    bit4 = 1;
                }
                ((struct ModeBits76 *)&obj->mode)->hold = 0;
            }
        }
    }

    if (image != defImage) {
        obj_setup_load(part, image);
    }
    ring = obj->ring;
    if (ring == 0) {
        goto update;
    }
    if ((struct SpriteObj *)((u8 *)ring + 8) != obj && !(obj->flags & 8)) {
        goto update;
    }

    sprite_update_part(ring->part, mode, flags, flip, bit4, poseAnim);
    for (child = ring->children; child != 0; child = child->nextChild) {
        if (child->flags & 8) {
            sprite_update_part(child->pose, mode, flags, flip, bit4, poseAnim);
        }
    }

    node = ring->next;
    if (node == 0) {
        return;
    }
    while (node != ring) {
        sprite_update_part(node->part, mode, flags, flip, bit4, poseAnim);
        for (child = node->children; child != 0; child = child->nextChild) {
            if (child->flags & 8) {
                sprite_update_part(child->pose, mode, flags, flip, bit4, poseAnim);
            }
        }
        node = node->next;
    }
    return;

update:
    sprite_update_part(part, mode, flags, flip, bit4, poseAnim);
}

/* Gives part p the pose values of another part (see apply_pose_to_parts). */
static inline void sprite_copy_pose(struct SpriteRec *p, s32 a, s32 b, s32 c, s32 d, s32 e, s32 flip, s32 mid, s32 bit4, s32 anim)
{
    p->unk4 = a;
    p->unk6 = b;
    p->unk8 = c;
    p->unkA = d;
    p->unkC = e;
    ((struct PoseBits11 *)&p->flags11)->bit6 = flip;
    ((struct PoseBits12 *)&p->bits12)->mid = mid;
    ((struct PoseBits12 *)&p->bits12)->b4 = bit4;
    p->anim20 = anim;
}


/* Copies the object's pose (its part values, flip, mid and bit4 flags and anim)
 * onto every part of its sprite ring: the ring's head part, then the children of each
 * ring member. Parts are only copied when their flag 0x08 is set. */
void apply_pose_to_parts(struct SpriteObj *obj)
{
    struct SpriteRec *part;
    struct SpriteNode *ring;
    struct SpriteNode *node;
    struct SpriteObj *child;
    s32 a;
    s32 b;
    s32 c;
    s32 d;
    s32 e;
    s32 flip;
    s32 mid;
    s32 bit4;
    s32 anim;

    part = obj->pose;
    a = part->unk4;
    b = part->unk6;
    c = part->unk8;
    d = part->unkA;
    e = part->unkC;
    flip = ((u32)part->flags11 << 25) >> 31;
    mid = ((u32)part->bits12 << 29) >> 30;
    bit4 = ((u32)part->bits12 << 27) >> 31;
    anim = (s8)part->anim20;
    ring = obj->ring;
    if (ring == 0)
        return;
    if ((struct SpriteObj *)((u8 *)ring + 8) != obj)
    {
        if (!(obj->flags & 8))
            return;
        sprite_copy_pose(ring->part, a, b, c, d, e, flip, mid, bit4, anim);
    }
    for (child = ring->children; child != 0; child = child->nextChild)
    {
        if (child->flags & 8)
            sprite_copy_pose(child->pose, a, b, c, d, e, flip, mid, bit4, anim);
    }

    node = ring->next;
    if (node == 0)
        return;
    while (node != ring)
    {
        sprite_copy_pose(node->part, a, b, c, d, e, flip, mid, bit4, anim);
        for (child = node->children; child != 0; child = child->nextChild)
        {
            if (child->flags & 8)
                sprite_copy_pose(child->pose, a, b, c, d, e, flip, mid, bit4, anim);
        }
        node = node->next;
    }
}

/* Sets the part's position to (x, y) on the 240x160 screen. The part's size comes from its size bits
 * (unk0 and unk2 bits 14-15) through the w and h tables. A point outside the screen, with the
 * part's half-size margin, sets obj->unk6 = 1 and leaves the position alone. Otherwise the 9-bit x
 * goes into unk2 and the 8-bit y into unk0, keeping the other bits of both. */
void unknown_code_08084032(struct PartObj *obj, s32 x, s32 y)
{
    s32 w;
    s32 h;
    s32 xMask;
    s32 yMask;

    w = gUnk_083BA8A0[(obj->unk2 >> 14) + ((obj->unk0 >> 14) << 2)];
    h = gUnk_083BA8AC[(obj->unk2 >> 14) + ((obj->unk0 >> 14) << 2)];
    if (x < -w || x > 0xEF || y < -h || y > 0x9F)
    {
        obj->unk6 = 1;
        return;
    }
    xMask = 0x1FF;
    obj->unk2 = (x & xMask) | (obj->unk2 & 0xFE00);
    yMask = 0xFF;
    obj->unk0 = (y & yMask) | (obj->unk0 & 0xFF00);
}

/*
 * Draws a string of font glyphs at tile (x, y) of a maxTiles-wide area, using palette. fonts[0] is the
 * main font, fonts[1] the second one; byte 0xFE selects the second font for the next glyph, 0xFF is skipped.
 * Each glyph's advance comes from its width nibble in the font's width table, row 0 of fonts[font] at
 * index 1 + glyph / 8. Stops when the next glyph would not fit.
 */
void draw_text(u8 *base, u8 maxTiles, u16 x, u16 y, u8 *text, u8 palette)
{
    u32 **fonts;
    s32 glyph;
    s32 fontIdx;
    s32 nextX;

    fonts = (u32 **)table_085213b8(3);
    y = ((fonts[0][0] & 0xF) << 2) + y;
    y++;
    palette &= 0xF;
    goto check;
next:
    if (x + 8 > maxTiles * 8)
        return;
    do
    {
        glyph = *text++;
    } while (glyph == 0xFF);
    fontIdx = 0xFF - glyph;
    if (fontIdx > 1)
        fontIdx = 0;
    else
    {
        if (fonts[fontIdx] == 0)
            goto check;
        glyph = *text++;
    }
    psg_wave_setup(base, maxTiles, x, y, (u32)fonts[fontIdx], glyph, palette, 0);
    nextX = x + 1;
    x = nextX + ((fonts[fontIdx][glyph / 8 + 1] >> ((glyph & 7) << 2)) & 0xF);
check:
    if (*text != 0)
        goto next;
}

// Draws value in decimal with the font's glyphs into the VRAM slots at base, from x and y: align 1
// right-aligns it on x, 2 centres it. Stops early when the next digit would pass maxTiles.
void vram_slots_draw_number(u8 *base, u8 maxTiles, u16 x, u16 y, s32 value, u8 palette, s32 align, u32 *font)
{
    s32 count;
    s32 place;
    s32 digit;
    s32 glyph;

    if (font == NULL)
        font = *(u32 **)table_085213b8(3);
    y = ((font[0] & 0xF) << 2) + y;
    y++;
    palette &= 0xF;
    count = 1;
    place = 10;
    while (place - 1 < value)
    {
        count++;
        place *= 10;
    }
    if (align != 0)
    {
        if (align == 1)
        {
            x -= count * 7;
            x--;
        }
        else if (align == 2)
            x = x - count * 7 / 2;
    }
    for (count--; count != -1; count--)
    {
        if (x + 7 > maxTiles * 8)
            return;
        value *= 10;
        digit = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(value, place);
        glyph = digit + '0';
        psg_wave_setup(base, maxTiles, x + ((6 - ((font[glyph / 8 + 1] >> ((glyph & 7) << 2)) & 0xF)) >> 1), y, (u32)font, (u8)glyph, palette, 0);
        x += 7;
        value -= digit * place;
    }
}

s32 find_frame_entry(struct FrameObj *obj, s32 index)
{
    struct FramePose *pose;
    const s8 *row;
    s32 sx;
    s32 sy;
    s32 anim;
    s16 state;

    if (obj->flags76 & 0x40)
        return -1;
    if (obj->data == NULL)
        return -1;
    pose = obj->pose;
    if (pose == NULL)
        return -1;
    if ((pose->mode1E & 0xF) == 1)
    {
        s32 offset;

        state = *(s16 *)(obj->data + 0xEC);
        if (state == -1)
            anim = 0;
        if (state == -2)
            anim = 0x4D;
        offset = gAnimIndexMode1[anim];
        if (offset < 0)
            return -1;
        row = gRowsMode1 + offset + index * 9;
        if (index == 0)
        {
            while (row[0] != pose->key && row[0] != -1)
            {
                index++;
                row = gRowsMode1 + offset + index * 9;
            }
        }
        sx = pose->scaleX;
        sy = pose->scaleY;
        obj->unk44 = (row[1] * sx) / 256;
        obj->unk45 = (row[2] * sx) / 256;
        obj->unk46 = (row[3] * sy) / 256;
        obj->unk47 = (row[4] * sy) / 256;
        obj->unk48 = (row[5] * sx) / 256;
        obj->unk49 = (row[6] * sx) / 256;
        if (row[8] == 0)
            return index + 1;
    }
    else if ((pose->mode1E & 0xF) == 3)
    {
        s32 offset;

        offset = gAnimIndexMode3[pose->anim];
        if (offset < 0)
            return -1;
        row = gRowsMode3 + offset + index * 9;
        if (index == 0)
        {
            while (row[0] != pose->key && row[0] != -1)
            {
                index++;
                row = gRowsMode3 + offset + index * 9;
            }
        }
        sx = pose->scaleX;
        sy = pose->scaleY;
        obj->unk44 = (row[1] * sx) / 256;
        obj->unk45 = (row[2] * sx) / 256;
        obj->unk46 = (row[3] * sy) / 256;
        obj->unk47 = (row[4] * sy) / 256;
        obj->unk48 = (row[5] * sx) / 256;
        obj->unk49 = (row[6] * sx) / 256;
        if (row[8] == 0)
            return index + 1;
    }
    return -1;
}

void menu_entry_refresh(void *menu, u32 idx, u32 zero);
extern u8 gUnk_02000280[];
void refresh_sprite_state(void)
{
    s32 i;
    struct PartObj *obj;
    u8 *table;
    u8 *entry;

    if (gWorld[0xC] & 1)
    {
        ((struct Bits0 *)&gWorld[0xC])->bit0 = 0;
        i = 13;
        while (gModelCtx->palSlots[i] != 0xFFFF)
        {
            i -= 1;
            if (gModelCtx->palSlots[i] == 0xFFFF || i == 0)
                break;
        }
        if (i >= 1 && i <= 12)
        {
            gModelCtx->palSlots[i] = gModelCtx->unk26;
            MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(gUnk_02000420, gUnk_02000280 + i * 0x20, 0x20);
            ((struct SysBase *)gSys)->unk0 |= 1 << i;
            for (obj = gModelCtx->head; obj != NULL; obj = obj->next)
                if (!(obj->flags12 & 0x20) && (obj->unk14 & 0x2000))
                    obj->unk14 = (obj->unk14 & 0xDFFF) | (1 << i);
            for (i = 0; i < 8; i++)
            {
                table = *(u8 **)(gWorld + 0x248);
                entry = (u8 *)(i * 0x1C + *(u32 *)(table + 0x2C));
                if ((entry[1] & 0xF) == 0xD && (entry[0] & 3) != 0)
                {
                    menu_entry_refresh(table, (u8)i, 0);
                    break;
                }
            }
        }
        gModelCtx->unk26 = gModelCtx->unk24;
        MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(gWorkBuf + 0x3C90, gUnk_02000280 + 13 * 0x20, 0x20);
        ((struct SysBase *)gSys)->unk0 |= 0x2000;
    }
}

/* Requests a palette refresh: restores the saved copy of the OBJ palette (gWorkBuf + 0x3C90) into
   gUnk_02000420, clears the pending palette key (unk26) and sets the refresh bit in gWorld[0xC], which
   refresh_sprite_state acts on. */
void sprite_refresh_display(void)
{
    MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(gUnk_02000420, gWorkBuf + 0x3C90, 0x20);
    gModelCtx->unk26 = 0xFFFF;
    gWorld[0xC] |= 1;
}

/* Head height of a sprite part in pixels: the signed byte at state[6] of its state block. */
s32 signed_byte_e4(struct PartObj *part)
{
    return (s8)part->state[6];
}

/* Moves a block of a sprite's graphics as set by a gOffsetRows row: row[0] is the size, row[1] the source
 * and row[2] the destination, each in 32-byte units. A negative source copies nothing and clears the
 * destination instead. Does nothing for a missing object or sprite. */
void apply_offset_row(struct PartObj *obj, u32 row)
{
    u8 *sprite;
    const s16 *entry;
    s32 size;
    s32 srcOfs;
    s32 dstOfs;

    if (obj == 0)
    {
        return;
    }
    sprite = obj->sprite;
    if (sprite == 0)
    {
        return;
    }
    entry = (const s16 *)((u8 *)gOffsetRows + (row << 1));
    size = entry[0] << 5;
    srcOfs = entry[1] << 5;
    dstOfs = entry[2] << 5;
    if (srcOfs < 0)
    {
        MEM_ROUTINE(void (*)(u32, u8 *, u32), iwram_fill)(0, sprite + dstOfs, size);
    }
    else
    {
        MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(sprite + srcOfs, sprite + dstOfs, size);
    }
}

/* Returns one 2-bit field of the state byte at obj->unkF0[0x1D]: kind 0 takes bits 6-7, kind 1 bits 4-5,
 * kind 2 bits 2-3. Any other kind returns -1. */
s32 state_bits(struct PartObj *obj, s32 kind)
{
    s32 stateByte = obj->unkF0[0x1D];

    switch (kind)
    {
    case 0:
        return (u32)stateByte >> 6;
    case 1:
        return (stateByte >> 4) & 3;
    case 2:
        return (stateByte >> 2) & 3;
    }
    return -1;
}

/* Returns the width in pixels of a text string in font `index`: each glyph's width from the font
   table plus spacing + 1. Byte 0xFF skips the byte after it, a byte above 0xFB switches to font
   0xFF - c for the next character, and 0 ends the text. */
s32 measure_text(u32 index, const u8 *text, s32 spacing)
{
    u32 *fontTable;
    s32 total;
    s32 c;

    total = 0;
    fontTable = *(u32 **)table_085213b8(index);
    for (;;)
    {
        c = *text++;
        if (c == 0xFF)
        {
            text++;
            continue;
        }
        if (c > 0xFB)
        {
            s32 fontIdx = 0xFF - c;
            u32 ch = *text;
            u32 v = ((fontTable + fontIdx)[(ch >> 3) + 1] >> ((ch & 7) << 2)) & 0xF;
            s32 w = spacing + 1;

            total += v + w;
        }
        else if (c != 0)
        {
            u32 v = (fontTable[c / 8 + 1] >> ((c & 7) << 2)) & 0xF;
            s32 w = spacing + 1;

            total += v + w;
        }
        else
        {
            return total;
        }
    }
}

/* Packed BCD of a decimal value: one nibble per decimal digit, most significant digit first
   (to_bcd(37) == 0x37). The digit loop divides through iwram_div from IWRAM. */
s32 to_bcd(s32 value)
{
    s32 digits = 1;
    s32 place = 10;
    s32 bcd;
    s32 digit;

    while (place - 1 < value)
    {
        digits++;
        place *= 10;
    }
    bcd = 0;
    while (--digits != -1)
    {
        value *= 10;
        digit = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(value, place);
        value -= digit * place;
        bcd = (bcd << 4) | digit;
    }
    return bcd;
}

/* Writes `value` (not negative) in decimal, most significant digit first: calls
   put_digit(position, digit, arg) for each digit, position counting down to 0 for the ones
   digit. Returns the number of digits. */
s32 unknown_code_08084840(s32 value, void (*put_digit)(s32, s32, u32), u32 arg)
{
    s32 count = 1;
    s32 place = 10;
    s32 digits;
    s32 digit;

    // count the digits; place ends at 10^digits
    if (value > 9)
    {
        do
        {
            count++;
            place *= 10;
        } while (place - 1 < value);
    }
    digits = count;
    while (count != 0)
    {
        value *= 10;
        digit = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(value, place);
        value -= digit * place;
        count--;
        put_digit(count, digit, arg);
    }
    return digits;
}

/* Moves (x, y, h) into camera space and places obj there. The height goes to unk8 with bit 30 set,
   and its top two bits go to unk4 bits 10-11. */
void sprite_set_camera_offset(struct PartObj *obj, s32 x, s32 y, s32 h)
{
    s32 pos[3];
    u32 packedH;

    pos[0] = x;
    pos[1] = y;
    pos[2] = h;
    offset_three_words_camera(&pos[0], &pos[1], &pos[2], 0);
    unknown_code_08084032(obj, pos[0], pos[1]);
    packedH = pos[2] | 0x40000000;
    obj->unk8 = packedH;
    obj->unk4 = (obj->unk4 & 0xF3FF) | ((packedH >> 30) << 10);
}

u8 filler0[0x40];
/* Returns a sprite block's first byte (block[0]): its row/piece count or attribute bits, as the
 * caller reads it. When bit 7 of block[0] is set, the value is block[7] instead. */
u32 block_flag_byte(struct PartObj *obj)
{
    u8 *block = obj->block;
    u8 value = block[0];

    if (value & 0x80)
    {
        value = block[7];
    }
    return value;
}

/* Puts replacement in node's place in the active part list (gModelCtx->head/tail) and clears node's
   links, so node is no longer on the list. */
void list_replace_active(struct PartObj *node, struct PartObj *replacement)
{
    struct PartObj *next = node->next;
    struct PartObj *prev = node->prev;

    node->next = 0;
    node->prev = 0;
    replacement->next = next;
    replacement->prev = prev;
    if (prev != 0)
    {
        prev->next = replacement;
    }
    else
    {
        gModelCtx->head = replacement;
    }
    if (next != 0)
    {
        next->prev = replacement;
    }
    else
    {
        gModelCtx->tail = replacement;
    }
}

/* Links node into the active list in front of other (or as the head when other is the head). Does
 * nothing for a null node, a node that is already linked (it has neighbours) or one that is the
 * head already. Bumps the count in gModelCtx. */
void list_insert_before_active(struct PartObj *node, struct PartObj *other)
{
    struct PartObj *prev;

    if (node == 0)
    {
        return;
    }
    if (node->next != node->prev)
    {
        return;
    }
    if (node == gModelCtx->head)
    {
        return;
    }
    prev = other->prev;
    if (prev != 0)
    {
        prev->next = node;
    }
    else
    {
        gModelCtx->head = node;
    }
    other->prev = node;
    node->prev = prev;
    node->next = other;
    gModelCtx->count++;
}

/* Appends an object to the end of the active list in gModelCtx (head, tail, count). Does nothing if the
 * object is already linked (its prev and next differ), is NULL, or is already the head. */
void list_append_active(struct PartObj *node)
{
    struct PartObj *tail;

    if (node == 0)
    {
        return;
    }
    if (node->next != node->prev)
    {
        return;
    }
    if (node == gModelCtx->head)
    {
        return;
    }
    tail = gModelCtx->tail;
    if (tail != 0)
    {
        tail->next = node;
    }
    else
    {
        gModelCtx->head = node;
    }
    node->prev = tail;
    gModelCtx->count++;
    gModelCtx->tail = node;
}

extern const u8 gUnk_083BA8A0[];
extern const u8 gUnk_083BA8AC[];
u32 table_085213b8(u32 index);
/* Puts node at the head of the active list in gModelCtx, unless node is NULL, is already the head, or
 * its next and prev links differ (it is already on a list). */
void list_push_active(struct PartObj *node)
{
    struct PartObj *head;

    if (node == 0)
    {
        return;
    }
    if (node->next != node->prev)
    {
        return;
    }
    if (node == gModelCtx->head)
    {
        return;
    }
    head = gModelCtx->head;
    if (head != 0)
    {
        head->prev = node;
    }
    else
    {
        gModelCtx->tail = node;
    }
    node->next = head;
    gModelCtx->count++;
    gModelCtx->head = node;
}

/* Unlinks an object from the active list in gModelCtx (head, tail, count) and clears its
 * list links. A node with no neighbours that isn't the head is already off the list, so it
 * is left alone. */
void list_remove_active(struct PartObj *node)
{
    struct PartObj *next;
    struct PartObj *prev;

    if (node == 0)
    {
        return;
    }
    ((struct Bits12 *)&node->flags12)->bit5 = 1;
    next = node->next;
    prev = node->prev;
    if (next == prev)
    {
        if (node != gModelCtx->head)
        {
            return;
        }
    }
    if (prev != 0)
    {
        prev->next = next;
    }
    else
    {
        gModelCtx->head = next;
    }
    if (next != 0)
    {
        next->prev = prev;
    }
    else
    {
        gModelCtx->tail = prev;
    }
    ((struct Bits11 *)&node->flags11)->bit4 = 0;
    node->prev = 0;
    node->next = 0;
    gModelCtx->count--;
}

/* Creates a part object of type id, loads its record variant, and sets all four 2-bit fields of its
 * byte 0x1F to attr & 3. When mode is 1 the new object is taken off the active list before it is returned. */
struct PartObj *spawn_obj_by_id(u16 id, u32 variant, u32 attr, u32 mode)
{
    struct PartObj *obj;
    s32 flags;
    u8 prio;
    u32 prioHigh;
    u32 prio2;
    u32 prio4;

    obj = create_obj_de4(0, id, mode, -1, -1, -1, -1);
    obj_load_record(obj, variant, -1, 0, 0);
    prio = attr & 3;
    flags = obj->unk1F;
    flags = (flags & -4) | prio;
    prio2 = prio << 2;
    flags = (flags & -13) | prio2;
    prio4 = prio << 4;
    flags = (flags & -49) | prio4;
    prioHigh = attr << 6;
    obj->unk1F = (flags & 0x3F) | prioHigh;
    if (mode == 1)
    {
        list_remove_active(obj);
    }
    return obj;
}



// Sets up a window tilemap manager: allocates and clears its RAM tilemap, clears the tile
// slots and threads the span and node pools onto their free lists.
struct PartObj *init_sprite_object(struct PartObj *obj)
{
    s32 i;
    u8 *tilemap;
    struct SpanNode *spans;
    struct TileWindow *win = (void *)obj;

    tilemap = heap_alloc_raw(1, TILE_WINDOW_MAP_SIZE, gSpriteObjectTag);
    win->tilemap = (u16 *)tilemap;
    MEM_ROUTINE(void (*)(u32, u8 *, u32), iwram_fill)(0, tilemap, TILE_WINDOW_MAP_SIZE);
    MEM_ROUTINE(void (*)(u32, u8 *, u32), iwram_fill)(0, (u8 *)win, sizeof(win->slots));
    win->dirtySpans = 0;
    spans = win->freeSpans = win->spanPool;
    for (i = TILE_WINDOW_SPAN_COUNT - 2; i >= 0; i--)
        win->spanPool[i].next = &win->spanPool[i + 1];
    spans[TILE_WINDOW_SPAN_COUNT - 1].next = 0;
    win->unk27C = 0;
    win->freeNodes = win->nodePool;
    for (i = TILE_WINDOW_NODE_COUNT - 2; i >= 0; i--)
        win->nodePool[i].next = &win->nodePool[i + 1];
    win->nodePool[TILE_WINDOW_NODE_COUNT - 1].next = 0;
    return (struct PartObj *)win;
}

/* Clears BG VRAM (0x06004000-0x0600CFFF and the tilemap at 0x0600F000), queues gMapTable
 * archive entry gGlyphIndexTable[0] (0x2C0 bytes of tiles) to 0x06008000, copies the six
 * palettes of entry [9] (or [10] when the alternate palettes are on) into BG palette banks
 * 8-13 (gUnk_02000180) and marks those banks for upload. */
void load_vram_tiles(void)
{
    u32 archiveIndex;
    u32 *entryOfs;
    void (*copy)(u8 *, u8 *, u32);
    u32 indexOfs;
    u32 flags;
    u32 altPalette;

    MEM_ROUTINE(void (*)(u32, u8 *, u32), iwram_fill)(0, (u8 *)0x06004000, 0x9000);
    MEM_ROUTINE(void (*)(u32, u8 *, u32), iwram_fill)(0, (u8 *)0x0600F000, 0x1000);
    archiveIndex = *(u16 *)gGlyphIndexTable;
    entryOfs = gMapTable + archiveIndex;
    queue_display_entry(2, (u8 *)gMapTable + *entryOfs, (u8 *)0x06008000, 0x2C0, 0, 0);

    copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
    flags = ((struct SysBase *)gSys)->flags888;
    altPalette = 6;
    altPalette &= flags;
    /* byte offset into gGlyphIndexTable: entry 9, or 10 for the alternate palettes */
    indexOfs = 0x12;
    if (altPalette != 0)
        indexOfs = 0x14;
    archiveIndex = *(u16 *)(gGlyphIndexTable + indexOfs);
    entryOfs = gMapTable + archiveIndex;
    copy((u8 *)gMapTable + *entryOfs, gUnk_02000180, 0xC0);
    ((struct SysBase *)gSys)->unk2 |= 0x3F00; /* BG palette banks 8-13 */
}

