#ifndef GUARD_STRUCT_SPRITE_H
#define GUARD_STRUCT_SPRITE_H

#include "global.h"
#include "struct/anim_set.h"
#include "struct/unpack_job.h"

enum ObjMode
{
    OBJ_MODE_NORMAL,
    OBJ_MODE_BLEND /* blended with what is behind it */
};

/* Sprite.oam: bits 10-13 go into attribute 0 of every part as they are */
struct SpriteOam
{
    u16 sizeFixed   : 1; /* the tiles take vramSize bytes, not gfx.tileCount tiles */
    u16 affineSlot  : 5; /* first affine matrix used this frame */
    u16 affineCount : 4; /* affine matrices used this frame */
    u16 objMode     : 2; /* enum ObjMode */
    u16 mosaic      : 1;
    u16 colors256   : 1;
    u16 flipX       : 1; /* flipped horizontally */
    u16 flipY       : 1; /* flipped vertically */
} __attribute__((packed, aligned(2)));

/* Sprite.oam: the same two flip bits, read as a byte */
struct SpriteFlip
{
    u8 filler0;
    u32 unused0 : 6;
    u32 x       : 1;
    u32 y       : 1;
} __attribute__((packed));

#define SPRITE_FLIP(sprite) ((struct SpriteFlip *)&(sprite)->oam)

/* The OBJ mode, mosaic and colour bits of Sprite.oam, where attribute 0 has them */
#define OAM_ATTR0_BITS(sprite) (*(u16 *)&(sprite)->oam & 0x3C00)

enum AnimEnd
{
    ANIM_LOOP,      /* starts over */
    ANIM_HOLD_LAST, /* stays on the last frame */
    ANIM_VANISH,    /* the sprite is hidden */
    ANIM_DELETE     /* the sprite is freed */
};

struct SpriteFlags
{
    u8 unused0    : 1;
    u8 mode       : 2; /* what happens at the animation's end: ANIM_LOOP, ... */
    u8 animDone   : 1; /* set when the animation has reached its end */
    u8 hold       : 1; /* freezes the animation on its current frame */
    u8 hidden     : 1; /* not drawn; sprite_show and sprite_enlist bring it back */
    u8 tilesReady : 2; /* 0, or gSys.oamSwap + 1 once the tile data is in place (sprite_set_anim) */
} __attribute__((packed));

struct SpriteLoadFlags
{
    u8 palReady     : 2; /* 0, or gSys.oamSwap + 1 when the palette slots were filled */
    u8 ownsTiles    : 1; /* the sprite allocated tileJob itself and frees it */
    u8 ownsTileMap  : 1; /* the same for tileMap */
    u8 paletteCount : 4;
} __attribute__((packed));

/* The four 2-bit OAM priorities; each part picks one of them. */
struct SpritePriorities
{
    u8 prio0 : 2;
    u8 prio1 : 2;
    u8 prio2 : 2;
    u8 prio3 : 2;
} __attribute__((packed));

/* Sprite.priority: the first one, read through an int field as SPRITE_FLIP does */
struct FirstPriority
{
    u32 value : 2;
} __attribute__((packed));

#define FIRST_PRIORITY(sprite) (((struct FirstPriority *)&(sprite)->priority)->value)

struct SpriteBanks
{
    u8 bank        : 4; /* of spriteId, tilesId and animSetId */
    u8 paletteBank : 4; /* of paletteId */
} __attribute__((packed));

struct SpriteGfxFlags
{
    u32 tileCount    : 9;
    u16 callAlways   : 1; /* run callback every step, not only at the animation's end */
    u16 sharesTiles  : 1; /* uses the VRAM tiles of another sprite with the same cell */
    u16 sharesAffine : 1; /* uses the affine matrices of another sprite */
    u16 ownPalette   : 1; /* never shares its palette slots */
    u16 unpackNow    : 1; /* unpack the tiles at once, not in the frame task */
    u16 loaded       : 1; /* has an animation (sprite_set_anim): it is drawn */
    u16 noDoubleSize : 1; /* a rotation alone does not need the double-size affine mode */
} __attribute__((packed, aligned(2)));

struct Sprite;

/* Called by sprite_step_anim at the end of an animation, or every step (Sprite.gfx.callAlways) */
typedef void (*SpriteCallback)(struct Sprite *sprite, s32 arg);

#define TILE_MAP_FILLED 1 /* the first byte of Sprite.tileMap once it is made */

/* A sprite (made by sprite_new, listed in gObjLists): its screen position and affine values, tiles and
 * palette slots, animation, OAM nodes and list links. Scales are 8.8 fixed point, 0x100 = normal size. */
struct Sprite
{
    s16 x; /* on the screen, in pixels */
    s16 y;
    s16 scaleX; /* applied before the rotation */
    s16 scaleY;
    s16 stretchX; /* applied after the rotation */
    s16 stretchY;
    s16 rotation; /* 0x10000 = a full turn */

    u16 depth; /* draw order among sprites of the same priority: lower is in front */
    struct SpriteOam oam;
    struct SpriteFlags flags;
    struct SpriteLoadFlags loadFlags;
    u16 palMask; /* bit n: uses OBJ palette n */

    u16 spriteId; /* entry of the bank's sprite table, which names the next three; SPRITE_ID_NONE */
    u16 tilesId;
    u16 animSetId;
    u16 paletteId;
    struct SpriteBanks banks;
    struct SpritePriorities priority;

    s8 animSpeed;  /* 0x10 = normal, negative = backwards */
    u8 anim;       /* current animation of the set (sprite_set_anim) */
    u8 cell;       /* the picture the current frame shows */
    u8 frame;      /* current frame of the animation */
    u8 animCount;  /* animations in the set */
    u8 frameCount; /* frames of the current animation */
    u8 maxParts;   /* most parts any cell has */
    u8 cellTiles;  /* most tiles any cell has */
    struct SpriteGfxFlags gfx;

    s16 frameTime;  /* time left on the frame, 0x10 per screen frame at normal speed */
    s16 animTime;   /* time since the animation started */
    u16 vramOffset; /* of its tiles in OBJ VRAM */
    u16 vramSize;
    u8 filler32[0x34 - 0x32];

    struct OamNode *oamNodes; /* its first entry in the frame's OAM list */
    const struct AnimSet *animSet;
    u8 *animData; /* the current animation (see ANIM_FRAME) */
    u8 *cellData; /* the parts of the current cell */
    u8 *tileMap;  /* where each cell's tiles went (sprite_make_tile_map), after TILE_MAP_FILLED */
    struct UnpackJob *tileJob; /* the unpacking of packedTiles to tiles */
    u8 *tiles;
    const u8 *packedTiles; /* NULL once they are unpacked */

    u16 *palettes;
    u8 *dmaList;             /* the tiles the last frame asked to copy */
    SpriteCallback callback; /* called by sprite_step_anim with the sprite and callbackArg */
    s32 callbackArg;
    struct Sprite *prev;
    struct Sprite *next;
};

/* The game mirrors a sprite through functions where it needs the old value as a number. */
static inline u32 sprite_flip_x(struct Sprite *sprite)
{
    return sprite->oam.flipX;
}

static inline void sprite_set_flip_x(struct Sprite *sprite, u32 flip)
{
    sprite->oam.flipX = flip;
}

static inline void sprite_toggle_flip_x(struct Sprite *sprite)
{
    sprite_set_flip_x(sprite, sprite_flip_x(sprite) ^ 1);
}

static inline u8 sprite_frame(struct Sprite *sprite)
{
    return sprite->frame;
}

/* Both give all four priorities the same value; the macro starts with the first, the inline with the
 * last. */
#define SPRITE_SET_PRIORITIES(sprite, prio) \
    {                                       \
        (sprite)->priority.prio0 = (prio);  \
        (sprite)->priority.prio1 = (prio);  \
        (sprite)->priority.prio2 = (prio);  \
        (sprite)->priority.prio3 = (prio);  \
    }

#define SPRITE_SET_POS(sprite, px, py) \
    do                                 \
    {                                  \
        (sprite)->x = (px);            \
        (sprite)->y = (py);            \
    } while (0)

/* No affine matrix yet, no callback before the end of an animation, tiles unpacked by the frame task */
#define SPRITE_PLAIN(sprite)          \
    {                                 \
        (sprite)->oam.affineSlot = 0; \
        (sprite)->gfx.callAlways = 0; \
        (sprite)->gfx.unpackNow = 0;  \
    }

static inline void sprite_set_priorities(struct Sprite *sprite, u32 prio)
{
    sprite->priority.prio3 = prio;
    sprite->priority.prio2 = prio;
    sprite->priority.prio1 = prio;
    sprite->priority.prio0 = prio;
}

#define SPRITE_ID_NONE 0xFFFF

/* The id that sprite_new takes: the bank + 1 in the top 4 bits, then the entry of its sprite table */
#define SPRITE_ID(sprite) ((sprite)->spriteId | (((sprite)->banks.bank + 1) << 12))

/* Sprite.depth: behind all the others, and the depth for a place on the screen: what is lower is in front */
#define DEPTH_LAST    0xFFFF
#define DEPTH_BY_Y(y) (0x7FFF - (y))

/* What is left of the frame (Sprite.frameTime) after the next step of the animation, and whether it ends
 * with it */
#define FRAME_TIME_LEFT(sprite) ((sprite)->frameTime - (sprite)->animSpeed)
#define FRAME_ENDS(sprite)      ((sprite)->frameTime <= (sprite)->animSpeed)

/* Sprite.animSpeed is 1/16 of the normal speed, Sprite.scaleX and scaleY are 8.8. */
#define ANIM_SPEED(n) ((s32)((n) * 16))

#endif /* GUARD_STRUCT_SPRITE_H */
