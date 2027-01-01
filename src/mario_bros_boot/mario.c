/* Mario walks over the screen as the battle comes in, and into a pipe at its end. If the transfer fails he is hurt and
 * bursts, and coins spell "ERROR!". */

#include "mario_bros_boot/mario.h"
#include "mario_bros_boot/graphics.h"
#include "mario_bros_boot/main.h"
#include "mario_bros_boot/receive.h"

#define WALK_DISTANCE 193 /* pixels, for the whole transfer */
#define GROUND_Y      0x6000

#define TILE_PLAYER_NUMBER 68 /* "1P" to "4P" */
#define TILE_COIN          58
#define TILE_LOADING       88 /* "LOADING." */
#define TILE_LOADING_DOT   103

#define MATRIX_PLAYER_NUMBER 31

u16 gBootErrorY;
u8 gBootMarioGone;
u16 gBootPipeScroll;
struct BootMario gBootMario;

const struct BootMario gBootMarioStart = {
#include "data/mario_bros_boot/mario/gBootMarioStart.inc"
};

const struct BootSpritePiece gBootMarioWalk1[] = {
#include "data/mario_bros_boot/mario/gBootMarioWalk1.inc"
};

const struct BootSpritePiece gBootMarioWalk2[] = {
#include "data/mario_bros_boot/mario/gBootMarioWalk2.inc"
};

const struct BootSpritePiece gBootMarioWalk3[] = {
#include "data/mario_bros_boot/mario/gBootMarioWalk3.inc"
};

const struct BootSpritePiece gBootMarioJump[] = {
#include "data/mario_bros_boot/mario/gBootMarioJump.inc"
};

const struct BootSpritePiece gBootMarioHurt[] = {
#include "data/mario_bros_boot/mario/gBootMarioHurt.inc"
};

const struct BootSpritePiece gBootBurst1[] = {
#include "data/mario_bros_boot/mario/gBootBurst1.inc"
};

const struct BootSpritePiece gBootBurst2[] = {
#include "data/mario_bros_boot/mario/gBootBurst2.inc"
};

const struct BootSpritePiece gBootBurst3[] = {
#include "data/mario_bros_boot/mario/gBootBurst3.inc"
};

const struct BootSpritePiece gBootBurst4[] = {
#include "data/mario_bros_boot/mario/gBootBurst4.inc"
};

/* enum BootMarioPose */
const struct BootSpritePiece *const gBootMarioSprites[] = {
#include "data/mario_bros_boot/mario/gBootMarioSprites.inc"
};

/* ==========================================================================
 * The states of Mario
 * ========================================================================== */

/* Mario goes on as far as the transfer has got. The road scrolls by what he runs faster than that, so he always runs. */
void boot_mario_walk(void)
{
    u32 pos;
    u32 oldX;
    u32 delta;
    u32 newX;
    u32 fraction;

    oldX = gBootMario.x & ~0xFF;
    fraction = gBootMario.x & 0xFF;
    pos = gBootBytesDone * (WALK_DISTANCE * 16) / gBootBytesTotal;
    newX = (pos << 4) & ~0xFF;
    delta = gBootMario.speedX - (newX - oldX) + fraction;
    gBootMario.x = (delta & 0xFF) | newX;
    gBootBg0Hofs += delta >> 8;
    newX >>= 8;
    gBootMario.speedX = newX * 2 + 128;
}

const u8 gBootWalkPoses[] = {
#include "data/mario_bros_boot/mario/gBootWalkPoses.inc"
};

void boot_mario_walk_anim(void)
{
    u8 frame = gBootMario.animFrame;
    u8 timer = gBootMario.animTimer;

    gBootMario.pose = gBootWalkPoses[frame];
    timer++;

    if (timer > 3)
    {
        timer = 0;
        frame++;

        if (frame > 2)
            frame = 0;
    }

    gBootMario.animFrame = frame;
    gBootMario.animTimer = timer;
}

#define MAP_COLUMN_MASK 0x3F  /* of an address in the map: the place in its row */
#define MAP_PAGE        0x800 /* the other page of the map follows */

/* Puts the pipe behind the right edge of the screen, three columns of the map wide. */
void boot_draw_pipe(void)
{
    u32 dst;
    u16 column;
    u16 page;

    column = gBootBg0Hofs + 248;
    page = (column & 0x100) * 8;
    column = (column & 0xF8) >> 2;
    dst = (page + (VRAM + 0x5000)) + column + 12 * 64;

    *(u16 *)dst = 0x1008;
    dst += 64;
    *(u16 *)dst = 0x100A;
    dst += 64;
    *(u16 *)dst = 0x180A;
    dst += 64;
    *(u16 *)dst = 0x1808;
    dst -= 190;

    if (!(dst & MAP_COLUMN_MASK))
    {
        dst -= 64;
        dst ^= MAP_PAGE;
    }

    *(u16 *)dst = 0x1009;
    dst += 64;
    *(u16 *)dst = 0x100B;
    dst += 64;
    *(u16 *)dst = 0x180B;
    dst += 64;
    *(u16 *)dst = 0x1809;
    dst -= 190;

    if (!(dst & MAP_COLUMN_MASK))
    {
        dst -= 64;
        dst ^= MAP_PAGE;
    }

    *(u16 *)dst = 0x1009;
    dst += 64;
    *(u16 *)dst = 0x100B;
    dst += 64;
    *(u16 *)dst = 0x180B;
    dst += 64;
    *(u16 *)dst = 0x1809;
}

void boot_mario_drop_in(void)
{
    s32 y = gBootMario.y;
    s32 speed = gBootMario.speedY;

    if (speed < 0x300)
        speed += 0x20;

    y += speed;

    if (y >= GROUND_Y)
    {
        y = GROUND_Y;
        speed = 0;
        gBootMario.state++;
    }

    gBootMario.y = y;
    gBootMario.speedY = speed;
    boot_mario_walk();
}

void boot_mario_walk_state(void)
{
    boot_mario_walk();
    boot_mario_walk_anim();

    if ((s32)gBootMario.x >= 0xC000)
    {
        boot_draw_pipe();
        gBootPipeScroll = (gBootBg0Hofs + 24) & ~7;
        gBootMario.state = BOOT_MARIO_ENTER_PIPE;
    }
}

/* The road scrolls on until the pipe is in the picture. */
void boot_mario_enter_pipe(void)
{
    u32 x;
    u32 delta;
    u32 fraction;

    boot_mario_walk_anim();
    x = gBootMario.x & ~0xFF;
    fraction = gBootMario.x & 0xFF;
    delta = gBootMario.speedX + fraction;
    gBootMario.x = (delta & 0xFF) | x;
    gBootBg0Hofs += delta >> 8;

    if (gBootBg0Hofs > gBootPipeScroll)
    {
        gBootMario.waitTimer = 16;
        gBootMario.state = BOOT_MARIO_IN_PIPE;
    }
}

void boot_mario_in_pipe(void)
{
    gBootMario.x += gBootMario.speedX;
    boot_mario_walk_anim();

    if (gBootMario.waitTimer)
    {
        gBootMario.waitTimer--;
    }
    else if (gBootComplete)
    {
        if (!gBootPlayer)
            gBoot.waitTimer = 4;
        else
            gBoot.waitTimer = 1;

        gBoot.phase++;
    }
}

void boot_mario_fall(void)
{
    s32 y = gBootMario.y;
    s32 speed;

    if (y < 0xA000)
    {
        speed = gBootMario.speedY;
        speed += 0x20;
        y += speed;
        gBootMario.y = y;
        gBootMario.speedY = speed;
    }
    else
    {
        gBootMario.y = 0x9000;
        gBootMario.pose = BOOT_POSE_BURST_1;
        gBootMario.palette = PALETTE_CLOUDS;
        gBootMario.hFlip = false;
        gBootMario.animFrame = 0;
        gBootMario.animTimer = 0;
        gBootMario.state = BOOT_MARIO_BURST;
    }
}

const u8 gBootBurstPoses[] = {
#include "data/mario_bros_boot/mario/gBootBurstPoses.inc"
};

void boot_mario_burst(void)
{
    u8 frame = gBootMario.animFrame;
    u8 timer = gBootMario.animTimer;

    timer++;

    if (timer > 7)
    {
        timer = 0;
        frame++;

        if (frame <= 3)
        {
            gBootMario.animFrame = frame;
            gBootMario.pose = gBootBurstPoses[frame];
        }
        else
        {
            gBootMarioGone = true;
        }
    }

    gBootMario.animTimer = timer;
}

/* BootMario.state */
BootFn *const gBootMarioStateTable[] = {
#include "data/mario_bros_boot/mario/gBootMarioStateTable.inc"
};

/* ==========================================================================
 * Drawing
 * ========================================================================== */

void boot_draw_mario(void)
{
    u32 x;
    u32 y;
    u32 hFlip;
    u32 unused1;
    u16 palette;
    u8 priority;
    const struct BootSpritePiece *piece;
    struct MbOam *oam;
    u32 unused2;

    x = gBootMario.x >> 8;
    y = gBootMario.y >> 8;
    priority = gBootMario.priority;
    palette = gBootMario.palette;
    hFlip = gBootMario.hFlip;
    piece = gBootMarioSprites[gBootMario.pose];

    while (piece->y != SPRITE_LIST_END)
    {
        oam = &gBootOam[gBoot.oamCount++];
        oam->y = y + piece->y;
        oam->affineMode = 0;
        oam->objMode = 0;
        oam->mosaic = 0;
        oam->bpp = 0;
        oam->shape = OAM_SHAPE_SQUARE;
        oam->x = x + piece->x;
        oam->matrixNum = 0;
        oam->vFlip = false;
        oam->hFlip = hFlip;
        oam->size = 1;
        oam->tile = piece->tile;
        oam->priority = priority;
        oam->palette = palette;
        piece++;
    }
}

/* "1P" to "4P" */
void boot_draw_player_number(void)
{
    u16 scale = 0x100;
    u16 step = -8;
    struct MbOam *oam;

    /* (The variables are not static, so it always has the same size.) */
    scale += step;
    if (scale <= 192 || scale >= 320)
        step = ~step + 1;

    oam = &gBootOam[gBoot.oamCount++];
    oam->y = 16;
    oam->affineMode = 3;
    oam->objMode = 0;
    oam->mosaic = 0;
    oam->bpp = 0;
    oam->shape = OAM_SHAPE_SQUARE;
    oam->x = 192;
    oam->matrixNum = MATRIX_PLAYER_NUMBER & 7;
    oam->vFlip = true;
    oam->hFlip = true;
    oam->size = 1;
    oam->tile = gBootMario.player * 4 + TILE_PLAYER_NUMBER;
    oam->priority = 0;
    oam->palette = PALETTE_TEXT;

    oam = &gBootOam[MATRIX_PLAYER_NUMBER * 4];
    oam->affineParam = scale;
    oam = &gBootOam[MATRIX_PLAYER_NUMBER * 4 + 3];
    oam->affineParam = scale;
}

/* "LOADING..." */
void boot_draw_loading(void)
{
    struct MbOam *oam;
    u8 i;
    u8 j;

    for (i = 0; i < 2; i++)
    {
        for (j = 0; j < 2; j++)
        {
            oam = &gBootOam[gBoot.oamCount++];
            oam->y = i * 8 + 64;
            oam->shape = OAM_SHAPE_WIDE;
            oam->x = j * 32 + 80;
            oam->size = 1;
            oam->palette = PALETTE_TEXT;
            oam->tile = (i * 2 + j) * 4 + TILE_LOADING;
        }
    }

    for (i = 0; i < 2; i++)
    {
        oam = &gBootOam[gBoot.oamCount++];
        oam->y = 72;
        oam->shape = OAM_SHAPE_SQUARE;
        oam->x = i * 8 + 144;
        oam->size = 0;
        oam->palette = PALETTE_TEXT;
        oam->tile = TILE_LOADING_DOT;
    }
}

#define ERROR_COINS_END 0xFFFF

/* The coins that spell "ERROR!": y and x of each */
const u16 gBootErrorCoins[][2] = {
#include "data/mario_bros_boot/mario/gBootErrorCoins.inc"
};

/* "ERROR!" comes up from below. */
void boot_draw_error(void)
{
    u16 x = 27;
    struct MbOam *oam;
    u8 i;

    if (gBootErrorY > 56)
        gBootErrorY -= 1;

    for (i = 0; gBootErrorCoins[i][0] != ERROR_COINS_END; i++)
    {
        if (gBoot.oamCount < 127)
        {
            oam = &gBootOam[gBoot.oamCount++];
            oam->y = gBootErrorY + gBootErrorCoins[i][0];
            oam->affineMode = 0;
            oam->objMode = 0;
            oam->mosaic = 0;
            oam->bpp = 0;
            oam->shape = OAM_SHAPE_SQUARE;
            oam->x = x + gBootErrorCoins[i][1];
            oam->matrixNum = 0;
            oam->vFlip = false;
            oam->hFlip = false;
            oam->size = 0;
            oam->tile = TILE_COIN;
            oam->priority = 0;
            oam->palette = PALETTE_CLOUDS;
        }
    }
}

void boot_mario_init(void)
{
    gBootMario = gBootMarioStart;

    /* (The code of the copy shows that a block begins behind it.) */
    {
        gBootMario.player = gBootPlayer;
        gBootMario.pose = BOOT_POSE_JUMP;
        gBootMario.palette = gBootMario.player;
        gBootMario.x = 0;
        gBootMario.y = -0x1800;
        gBootMario.speedX = 0xC0;
        gBootMario.speedY = 0;
    }

    gBootMarioGone = false;
    gBootErrorY = 160;
}

void boot_mario_step(void)
{
    if (!gBootMarioGone)
    {
        gBootMarioStateTable[gBootMario.state]();
        boot_draw_mario();
        boot_draw_loading();
    }
    else
    {
        boot_draw_error();
    }

    boot_draw_player_number();
}
