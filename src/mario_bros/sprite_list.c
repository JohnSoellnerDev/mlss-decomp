/* Puts the sprites of a frame into gMb.oam. */

#include "mario_bros/sprite_list.h"
#include "mario_bros/main.h"

/* Sprites beyond these borders are left out: they are not larger than 32 pixels. */
#define SPRITE_MIN   -32
#define SPRITE_MAX_X 240
#define SPRITE_MAX_Y 160

/* The x on the screen of an x on the playing field (24.8). The field is closed to a ring: near its right end
 * the camera also shows its beginning. */
s32 mb_screen_x(s32 x)
{
    x >>= 8;
    if (gMb.scroll[1].x > 265 && x < 256)
        x += 512;
    return x - gMb.scroll[1].x;
}

/* One sprite of any size. mb_field_setup copies this function into RAM, MbGame.drawSprite is the copy.
 * Sprites behind the playing field fill the list from its end. */
void mb_sprite_add(struct MbSprite *sprite)
{
    struct MbOam *oam;

    /* sprites outside the screen are left out */
    if (sprite->y < SPRITE_MIN)
        return;
    if (sprite->y > SPRITE_MAX_Y)
        return;
    if (sprite->x < SPRITE_MIN)
        return;
    if (sprite->x > SPRITE_MAX_X)
        return;

    if (sprite->priority == 3)
        oam = &gMb.oam[gMb.oamTail--];
    else
        oam = &gMb.oam[gMb.oamCount++];

    oam->y = sprite->y;
    oam->shape = sprite->shape;
    oam->bpp = 0;
    oam->mosaic = 0;
    oam->objMode = sprite->objMode;
    oam->affineMode = 0;

    oam->x = sprite->x;
    oam->size = sprite->size;
    oam->vFlip = sprite->vFlip;
    oam->hFlip = sprite->hFlip;
    oam->matrixNum = 0;
    oam->tile = sprite->tile;
    oam->palette = sprite->palette;
    oam->priority = sprite->priority;
}

/* An actor of 16 x 16 pixels */
void mb_actor_draw(struct MbActor *actor)
{
    struct MbSprite sprite;
    s32 y = (actor->y >> 8) - gMb.scroll[1].y;

    sprite.x = mb_screen_x(actor->x) + actor->shakeX;
    sprite.y = y;
    sprite.hFlip = actor->hFlip;
    sprite.vFlip = actor->vFlip;

    sprite.palette = actor->palette;
    sprite.tile = actor->tile;
    sprite.priority = actor->priority;
    sprite.objMode = actor->objMode;
    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.size = 1;
    gMb.game->drawSprite(&sprite);
}

/* An actor of 32 x 16 pixels */
void mb_actor_draw_wide(struct MbActor *actor)
{
    struct MbSprite sprite;
    s32 y = (actor->y >> 8) - gMb.scroll[1].y;

    sprite.x = mb_screen_x(actor->x);
    sprite.y = y;
    sprite.hFlip = actor->hFlip;
    sprite.vFlip = actor->vFlip;

    sprite.palette = actor->palette;
    sprite.tile = actor->tile;
    sprite.priority = actor->priority;
    sprite.objMode = actor->objMode;
    sprite.shape = OAM_SHAPE_WIDE;
    sprite.size = 2;
    gMb.game->drawSprite(&sprite);
}

/* 16 x 24 pixels from two sprites: 16 x 16 and below it 16 x 8 */
void mb_sprite_add_tall(s32 x, s32 y, u8 hFlip, u8 vFlip, u8 palette, u16 tile, u8 priority)
{
    struct MbOam *upper;
    struct MbOam *lower;

    /* not on the screen: nothing is added */
    if (y < SPRITE_MIN)
        return;
    if (y > SPRITE_MAX_Y)
        return;

    if (x < SPRITE_MIN)
        return;
    if (x > SPRITE_MAX_X)
        return;

    /* two sprite slots: the square part and the wide part */
    upper = &gMb.oam[gMb.oamCount++];
    lower = &gMb.oam[gMb.oamCount++];

    /* flipped up and down, the wide part comes on top */
    if (vFlip)
    {
        upper->y = y + 8;
        lower->y = y;
    }
    else
    {
        upper->y = y;
        lower->y = y + 16;
    }

    /* the square above, 16 x 16; the wide part below, 16 x 8 */
    upper->shape = OAM_SHAPE_SQUARE;
    lower->shape = OAM_SHAPE_WIDE;

    /* both parts share the settings */
    upper->bpp = lower->bpp = 0;
    upper->mosaic = lower->mosaic = 0;
    upper->objMode = lower->objMode = 0;
    upper->affineMode = lower->affineMode = 0;
    upper->x = lower->x = x;
    upper->size = 1;

    lower->size = 0;
    upper->vFlip = lower->vFlip = vFlip;
    upper->hFlip = lower->hFlip = hFlip;
    upper->matrixNum = lower->matrixNum = 0;
    upper->tile = tile;

    /* the lower part takes the tiles that follow */
    lower->tile = tile + 0x40;
    upper->palette = lower->palette = palette;
    upper->priority = lower->priority = priority;
}

/* An actor of 16 x 24 pixels */
void mb_actor_draw_tall(struct MbActor *actor)
{
    s32 y = (actor->y >> 8) - gMb.scroll[1].y;

    mb_sprite_add_tall(mb_screen_x(actor->x), y, actor->hFlip, actor->vFlip, actor->palette, actor->tile,
                       actor->priority);
}

/* A picture of several sprites, relative to x and y. affineParam 0xFFFF ends the list. One entry of gMb.oam
 * behind the picture stays unused. */
void mb_sprite_add_list(const struct MbOam *list, s32 x, s32 y)
{
    struct MbOam *oam;

    /* a picture that starts below the screen is left out */
    if (y > 160)
        return;

    oam = &gMb.oam[gMb.oamCount++];

    while (list->affineParam != 0xFFFF)
    {
        /* each sprite is placed relative to the corner of the picture */
        oam->y = list->y + y;
        oam->affineMode = list->affineMode;
        oam->objMode = list->objMode;
        oam->mosaic = list->mosaic;
        oam->bpp = list->bpp;
        oam->shape = list->shape;
        oam->x = x + list->x;

        oam->matrixNum = list->matrixNum;
        oam->vFlip = list->vFlip;
        oam->hFlip = list->hFlip;
        oam->size = list->size;
        oam->tile = list->tile;
        oam->priority = list->priority;
        oam->palette = list->palette;

        oam++;
        gMb.oamCount++;
        list++;
    }
}

/* A sprite that is turned by one of the 32 matrices in gMb.oam. The upper bits of the matrix are where other
 * sprites are flipped. */
void mb_sprite_add_affine(struct MbSprite *sprite, u8 affineMode, u8 matrix)
{
    struct MbOam *oam = &gMb.oam[gMb.oamCount++];

    oam->y = sprite->y;
    oam->shape = sprite->shape;
    oam->bpp = 0;
    oam->mosaic = 0;
    oam->objMode = sprite->objMode;
    oam->affineMode = affineMode;

    oam->x = sprite->x;
    oam->size = sprite->size;
    oam->vFlip = (matrix >> 4) & 1;
    oam->hFlip = (matrix >> 3) & 1;
    oam->matrixNum = matrix;
    oam->tile = sprite->tile;
    oam->palette = sprite->palette;
    oam->priority = sprite->priority;
}
