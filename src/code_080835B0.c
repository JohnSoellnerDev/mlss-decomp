#include "global.h"
#include "ram_routines.h"
#include "tile_window.h"
#include "struct/bits12.h"
#include "struct/sprite_rec.h"
#include "struct/part_obj.h"
#include "struct/pose_bits12.h"
#include "struct/pose_bits11.h"
#include "struct/bits11.h"
#include "struct/frame_obj.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_parts.h"
#include "gfx/tile_slots.h"
#include "menu/menu_objects.h"
#include "scene/obj_blocks.h"
#include "system/agb_main.h"
#include "system/driver_params.h"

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
void psg_wave_setup(u8 *base, u32 width, u32 x, u32 y, u32 glyph, s32 ch, u32 pal, u32 zero);
extern const u8 gSpriteObjectTag[];
void obj_setup_map_object(struct PartObj *obj, u32 prio, u8 *arg, u32 cfg, s32 a, s32 b, u32 ptr);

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

/* Sets up a map object at (x, y) through obj_setup_map_object, points it at the shared map object
 * descriptor, and clears its four 16-bit fields at 0x774..0x77A. */
struct PartObj *create_map_object(struct PartObj *obj, u8 prio, u32 arg, u8 cfg, s16 x, s16 y, u32 ptr)
{
    obj_setup_map_object(obj, prio, (u8 *)arg, cfg, x, y, ptr);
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
    obj_setup_map_object(obj, prio, (u8 *)arg, cfg, 0, 0, ptr);
    obj->descriptor = gMapObjDescriptor;
    obj->unk778 = 0;
    obj->unk774 = 0;
    obj->unk77A = 0;
    obj->unk776 = 0;
    return obj;
}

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


static inline void sprite_update_part(struct SpriteRec *p, s32 mode, u32 flags, s32 flip, s32 bit4, s32 anim)
{
    u16 img = p->partImage;
    obj_load_record((struct RecObj *)p, mode, flags, (void (*)(void *, s32))0, 0);
    p->partImage = img;
    ((struct PoseBits12 *)&p->bits12)->b3 = 0;
    ((struct PoseBits11 *)&p->flags11)->bit6 = flip;
    sprite_entry_update((struct SpriteEnt *)p);
    p->anim20 = anim;
    ((struct PoseBits12 *)&p->bits12)->b4 = bit4;
}

/* Sets the action of obj: mode and image (negative or 0 means the defaults of the ring head or
 * the pose). For a ring head in state 2 the bros' images are swapped for their alternatives,
 * and when both bros are active the partner's part is loaded with the matching image too. In
 * state 4 the mode comes from the head's image entry. Then the image is loaded and the part of
 * obj, or of every member of its ring, is updated. */
void sprite_set_action(struct SpriteObj *obj, s32 mode, s32 image, s32 flags)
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
                    obj_setup_load((struct SpriteObj *)part, image);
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
                    obj_setup_load((struct SpriteObj *)part, image);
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
        obj_setup_load((struct SpriteObj *)part, image);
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
    ((struct PoseBits12 *)&p->bits12)->mode = mid;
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

extern u8 gUnk_02000280[];

u8 filler0[0x40];

extern const u8 gUnk_083BA8A0[];
extern const u8 gUnk_083BA8AC[];

