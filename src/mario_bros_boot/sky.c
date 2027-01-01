/* The sky over Mario: clouds, and with the evening and the night stars */

#include "mario_bros_boot/sky.h"
#include "agb/libagbsyscall.h"
#include "mario_bros_boot/graphics.h"
#include "mario_bros_boot/main.h"
#include "mario_bros_boot/mario.h"
#include "mario_bros_boot/receive.h"

#define CLOUD_COUNT 6 /* in the last objects: two of each size */

enum SkyPhase
{
    SKY_DAY,
    SKY_EVENING,
    SKY_NIGHT
};

static u8 sStarCount;
static u32 sUnused3000004;
static u8 sSkyPhase;     /* enum SkyPhase */
static u8 sFadingClouds; /* 1 to 3: the pair of clouds that fades out */
static u8 sSkyTimer;

u16 gSkyObjectTimers[SKY_OBJECT_COUNT];
struct SkyObject gSkyObjects[SKY_OBJECT_COUNT];

const struct BootSpritePiece gBootCloudsSmall[] = {
#include "data/mario_bros_boot/sky/gBootCloudsSmall.inc"
};

const struct BootSpritePiece gBootCloudsMedium[] = {
#include "data/mario_bros_boot/sky/gBootCloudsMedium.inc"
};

const struct BootSpritePiece gBootCloudsLarge[] = {
#include "data/mario_bros_boot/sky/gBootCloudsLarge.inc"
};

const struct BootSpritePiece *const gBootCloudSprites[] = {
#include "data/mario_bros_boot/sky/gBootCloudSprites.inc"
};

const struct BootSpritePiece gBootStarSmall[] = {
#include "data/mario_bros_boot/sky/gBootStarSmall.inc"
};

const struct BootSpritePiece gBootStarLarge[] = {
#include "data/mario_bros_boot/sky/gBootStarLarge.inc"
};

const struct BootSpritePiece *const gBootStarSprites[] = {
#include "data/mario_bros_boot/sky/gBootStarSprites.inc"
};

/* SkyObject.kind - 1 */
const struct BootSpritePiece *const *const gSkyObjectSprites[] = {
#include "data/mario_bros_boot/sky/gSkyObjectSprites.inc"
};

const struct SkyObject gEmptySkyObject = {
#include "data/mario_bros_boot/sky/gEmptySkyObject.inc"
};

void boot_sky_draw_object(u8 index)
{
    u32 x = gSkyObjects[index].x >> 8;
    u32 y = gSkyObjects[index].y >> 8;
    u32 pieceX;
    struct MbOam *oam;
    const struct BootSpritePiece *piece;
    const struct BootSpritePiece *const *sprites;

    sprites = gSkyObjectSprites[gSkyObjects[index].kind - 1];
    piece = sprites[gSkyObjects[index].frame];

    while (piece->y != SPRITE_LIST_END)
    {
        if (gBoot.oamCount > 127)
            break;

        pieceX = (x + piece->x) & 0x1FF;

        if (pieceX < SCREEN_WIDTH || pieceX >= 512 - 16)
        {
            oam = &gBootOam[gBoot.oamCount++];
            oam->y = y + piece->y;
            oam->affineMode = gSkyObjects[index].affineMode;
            oam->objMode = gSkyObjects[index].objMode;
            oam->mosaic = 0;
            oam->bpp = 0;
            oam->shape = piece->shape;
            oam->x = pieceX;
            oam->matrixNum = gSkyObjects[index].matrix;
            oam->vFlip = piece->vFlip;
            oam->hFlip = piece->hFlip;
            oam->size = piece->size;
            oam->tile = piece->tile;
            oam->priority = 1;
            oam->palette = piece->palette;
        }

        piece++;
    }
}

/* in 1/256 pixels a frame: from the small to the large clouds */
const s32 gBootCloudSpeeds[] = {
#include "data/mario_bros_boot/sky/gBootCloudSpeeds.inc"
};

/* Two clouds of each size, one behind the other */
void boot_sky_init_clouds(void)
{
    u8 index = SKY_OBJECT_COUNT - 1;
    u8 size;

    for (size = 0; size < 3; size++)
    {
        gSkyObjects[index].kind = SKY_OBJECT_CLOUD;
        gSkyObjects[index].frame = size;
        gSkyObjects[index].affineMode = 0;
        gSkyObjects[index].matrix = 0;
        gSkyObjects[index].x = 256 << 8;
        gSkyObjects[index].speed = gBootCloudSpeeds[size];
        gSkyObjects[index].y = 0;
        gSkyObjects[index].objMode = 0;
        index--;

        gSkyObjects[index].kind = SKY_OBJECT_CLOUD;
        gSkyObjects[index].frame = size;
        gSkyObjects[index].affineMode = 0;
        gSkyObjects[index].matrix = 0;
        gSkyObjects[index].x = 0;
        gSkyObjects[index].speed = gBootCloudSpeeds[size];
        gSkyObjects[index].y = 0;
        gSkyObjects[index].objMode = 0;
        index--;
    }
}

/* x and y of each star */
const u32 gBootStarPositions[SKY_OBJECT_COUNT][2] = {
#include "data/mario_bros_boot/sky/gBootStarPositions.inc"
};

void boot_sky_add_star(u8 frame)
{
    if (sStarCount < SKY_OBJECT_COUNT)
    {
        gSkyObjects[sStarCount].kind = SKY_OBJECT_STAR;
        gSkyObjects[sStarCount].frame = frame;
        gSkyObjects[sStarCount].affineMode = 0;
        gSkyObjects[sStarCount].matrix = sStarCount;
        gSkyObjects[sStarCount].x = gBootStarPositions[sStarCount][0];
        gSkyObjects[sStarCount].y = gBootStarPositions[sStarCount][1];
        gSkyObjects[sStarCount].speed = 0;
        gSkyObjects[sStarCount].objMode = 0;
        sStarCount++;
    }
}

void boot_sky_move_cloud(u8 index)
{
    gSkyObjects[index].x += gSkyObjects[index].speed;
}

void boot_sky_twinkle(u8 index)
{
    u32 unused;

    gSkyObjectTimers[index]++;
    gSkyObjects[index].frame = (gSkyObjectTimers[index] & 4) >> 2;
}

/* SkyObject.kind - 1 */
typedef void SkyObjectFn(u8 index);

SkyObjectFn *const gSkyObjectSteps[] = {
#include "data/mario_bros_boot/sky/gSkyObjectSteps.inc"
};

void boot_sky_init(void)
{
    u8 i;

    for (i = 0; i < SKY_OBJECT_COUNT; i++)
        gSkyObjects[i] = gEmptySkyObject;

    for (i = 0; i < SKY_OBJECT_COUNT; i++)
        gSkyObjectTimers[i] = (i & 1) << 2;

    boot_sky_init_clouds();
}

/* The further Mario is, the darker it gets: first the evening, then the night. */
void boot_sky_step(void)
{
    u32 unused;
    u32 marioX = gBootMario.x >> 8;
    u8 i;

    if (sSkyPhase == SKY_DAY && marioX == 64)
    {
        CpuCopy16(&gBootBgPalette[PALETTE_SKY_EVENING * 16], gBoot.bgTarget, sizeof(gBoot.bgTarget));
        gBoot.objTarget[1] = gBootObjPalette[PALETTE_CLOUDS_EVENING * 16 + 1];
        gBoot.objTarget[7] = gBootObjPalette[PALETTE_CLOUDS_EVENING * 16 + 7];
        gBoot.objTarget[8] = gBootObjPalette[PALETTE_CLOUDS_EVENING * 16 + 8];
        gBoot.objTarget[9] = gBootObjPalette[PALETTE_CLOUDS_EVENING * 16 + 9];

        sUnused3000004 = 14;
        sSkyPhase++;
        boot_sky_add_star(0);

        /* the small clouds fade out first */
        gSkyObjects[SKY_OBJECT_COUNT - 1].objMode = 1;
        gSkyObjects[SKY_OBJECT_COUNT - 2].objMode = 1;
        sFadingClouds = 1;
    }
    else if (sSkyPhase == SKY_EVENING && marioX == 128)
    {
        CpuCopy16(&gBootBgPalette[PALETTE_SKY_NIGHT * 16], gBoot.bgTarget, sizeof(gBoot.bgTarget));
        sUnused3000004 = 103;
        sSkyPhase++;
        boot_sky_add_star(1);

        for (i = 0; i < SKY_OBJECT_COUNT; i++)
        {
            if (gSkyObjects[i].kind == SKY_OBJECT_STAR)
                gSkyObjects[i].frame = 1;
        }
    }

    if (!(sSkyTimer % 4))
    {
        boot_fade_palette((u16 *)(BG_PLTT + PALETTE_SKY_DAY * PALETTE_SIZE), gBoot.bgTarget);
        boot_fade_palette((u16 *)(OBJ_PLTT + PALETTE_CLOUDS * PALETTE_SIZE), gBoot.objTarget);
    }

    if (gBootReceiving)
    {
        for (i = 0; i < SKY_OBJECT_COUNT; i++)
        {
            if (gSkyObjects[i].kind)
            {
                gSkyObjectSteps[gSkyObjects[i].kind - 1](i);
                boot_sky_draw_object(i);
            }
        }

        /* more and more stars */
        if (sSkyPhase == SKY_EVENING && !(sSkyTimer % 128))
            boot_sky_add_star(0);
        else if (sSkyPhase == SKY_NIGHT && !(sSkyTimer % 16))
            boot_sky_add_star(1);

        if (sFadingClouds && !(sSkyTimer % 4))
        {
            if (boot_blend_step())
            {
                sFadingClouds++;

                if (sFadingClouds > 3)
                {
                    gSkyObjects[27 - sFadingClouds * 2].kind = SKY_OBJECT_NONE;
                    gSkyObjects[26 - sFadingClouds * 2].kind = SKY_OBJECT_NONE;
                    sFadingClouds = 0;
                }
                else
                {
                    gSkyObjects[27 - sFadingClouds * 2].kind = SKY_OBJECT_NONE;
                    gSkyObjects[26 - sFadingClouds * 2].kind = SKY_OBJECT_NONE;
                    gSkyObjects[25 - sFadingClouds * 2].objMode = 1;
                    gSkyObjects[24 - sFadingClouds * 2].objMode = 1;
                    gBootBldalpha = BLDALPHA_BLEND(16, 0);
                }
            }

            gBootBlendChanged = true;
        }
    }

    sSkyTimer++;
}
