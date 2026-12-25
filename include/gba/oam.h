#ifndef GUARD_GBA_OAM_H
#define GUARD_GBA_OAM_H

/* The attributes of an entry of the OAM, one sprite. An entry is four halfwords: attributes 0 to 2 and one of
 * the four numbers of an affine matrix. */

enum OamShape
{
    OAM_SHAPE_SQUARE,
    OAM_SHAPE_WIDE,
    OAM_SHAPE_TALL
};

/* Attribute 0 */
#define OAM_Y(y)             ((y) & 0xFF)
#define OAM_WITHOUT_Y(attr0) ((attr0) & 0xFF00)
#define OAM_AFFINE_ON        0x100
#define OAM_AFFINE_DOUBLE    0x300 /* affine, in an area twice as wide and high */
#define OAM_HIDDEN           0x200
#define OAM_BLEND            0x400
#define OAM_WINDOW           0x800
#define OAM_WIDE             (OAM_SHAPE_WIDE << 14)
#define OAM_TALL             (OAM_SHAPE_TALL << 14)

/* Attribute 1 */
#define OAM_X(x)             ((x) & 0x1FF)
#define OAM_WITHOUT_X(attr1) ((attr1) & 0xFE00)
#define OAM_MATRIX(n)        ((n) << 9)
#define OAM_HFLIP            0x1000
#define OAM_VFLIP            0x2000

/* square: 8, 16, 32, 64; wide: 16x8, 32x8, 32x16, 64x32; tall: 8x16 and so on */
#define OAM_SIZE(n) ((n) << 14)

/* Attribute 2; the lowest 10 bits are the tile */
#define OAM_PRIORITY(n) ((n) << 10)
#define OAM_PALETTE(n)  ((n) << 12)

#endif /* GUARD_GBA_OAM_H */
