#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_data.h"
#include "struct/hero_span.h"

struct HeroBody
{
    u8 filler0[0x08];
    struct HeroSprite *sprite;
    u8 filler0C[0x10 - 0x0C];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler1C[0x24 - 0x1C];
    u16 count;
    u8 filler26[0x28 - 0x26];
    struct HeroData *data;
    struct HeroBody *partner;
    struct HeroBody *next;
    u8 filler34[0x38 - 0x34];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x47 - 0x44];
    s8 unk47;
    u8 filler48[0x4C - 0x48];
    void (*state)(struct HeroBody *);
    u32 unk50;
    u8 filler54[0x6C - 0x54];
    void *anim;
    u8 filler70[0x76 - 0x70];
    u8 mode;
    u8 filler77[0x79 - 0x77];
    u8 flags;
    u16 rate;
    u16 frame;
    s16 progress;
    u8 filler80[0x84 - 0x80];
    struct HeroSpan span;
    u8 filler88[0x92 - 0x88];
    u16 height;
    u32 unk94;
    u32 unk98;
    s32 unk9C;
    u32 link;
    u8 filler0A4[0xAC - 0xA4];
    s16 step;
    u16 timer;
    s16 jitterY;
    u8 filler0B2[0xC3 - 0xB2];
    s8 ofsX;
    s8 ofsY;
    s8 ofsZ;
    u8 filler0C6[0xCA - 0xC6];
    u16 scale;
    u8 cc;
    u8 filler0CD[0xD0 - 0xCD];
};

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
    u8 filler0D8[0xE4 - 0xD8];
    struct HeroExt *ext;
    u8 filler0E8[0x110 - 0xE8];
    u8 flags110;
};

struct World
{
    u8 filler0[0x58];
    struct Hero *objList[6];
    struct Hero *heroA;
    struct Hero *heroB;
};

extern struct World *gWorld;

/* Which d-pad directions lead from the current target (body->partner) to another one: for
   each direction, the six world objects ahead of it are scored by distance² / distance ahead
   (smaller is better), and the direction's key bit is set when the best one isn't the
   current target. */
u32 partner_scan_flags(struct HeroBody *body)
{
    u32 dirs = 0;
    struct HeroBody *best;
    s32 originX;
    s32 originY;
    s32 bestScore;

    best = body->partner;
    originX = best->targetX / 0x100 + best->data->ext->ofsA;
    originY = best->targetY / 0x100 + best->data->ext->ofsB;

    bestScore = 0x7FFFFFFF;
    {
        s32 i;
        for (i = 0; i < 6; i++)
        {
            struct Hero *cand = gWorld->objList[i];
            s32 ahead = originY - (cand->body.targetY / 0x100 + cand->ext->ofsB);
            s32 side = (cand->body.targetX / 0x100 + cand->ext->ofsA) - originX;
            s32 score;

            if (cand->flags110 & 0x20)
                continue;
            if ((cand->body.mode & 6) != 4)
                continue;
            score = ahead * ahead + side * side;
            if (ahead <= 0)
                continue;
            score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(score, ahead);
            if (bestScore <= score)
                continue;
            bestScore = score;
            best = &cand->body;
        }
    }
    if (best != body->partner)
        dirs |= DPAD_UP;
    bestScore = 0x7FFFFFFF;
    best = body->partner;
    {
        s32 i;
        for (i = 0; i < 6; i++)
        {
            struct Hero *cand = gWorld->objList[i];
            s32 ahead = (cand->body.targetY / 0x100 + cand->ext->ofsB) - originY;
            s32 side = (cand->body.targetX / 0x100 + cand->ext->ofsA) - originX;
            s32 score;

            if (cand->flags110 & 0x20)
                continue;
            if ((cand->body.mode & 6) != 4)
                continue;
            score = ahead * ahead + side * side;
            if (ahead <= 0)
                continue;
            score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(score, ahead);
            if (bestScore <= score)
                continue;
            bestScore = score;
            best = &cand->body;
        }
    }
    if (best != body->partner)
        dirs |= DPAD_DOWN;
    bestScore = 0x7FFFFFFF;
    best = body->partner;
    {
        s32 i;
        for (i = 0; i < 6; i++)
        {
            struct Hero *cand = gWorld->objList[i];
            s32 ahead = originX - (cand->body.targetX / 0x100 + cand->ext->ofsA);
            s32 side = (cand->body.targetY / 0x100 + cand->ext->ofsB) - originY;
            s32 score;

            if (cand->flags110 & 0x20)
                continue;
            if ((cand->body.mode & 6) != 4)
                continue;
            score = ahead * ahead + side * side;
            if (ahead <= 0)
                continue;
            score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(score, ahead);
            if (bestScore <= score)
                continue;
            bestScore = score;
            best = &cand->body;
        }
    }
    if (best != body->partner)
        dirs |= DPAD_LEFT;
    bestScore = 0x7FFFFFFF;
    best = body->partner;
    {
        s32 i;
        for (i = 0; i < 6; i++)
        {
            struct Hero *cand = gWorld->objList[i];
            s32 ahead = (cand->body.targetX / 0x100 + cand->ext->ofsA) - originX;
            s32 side = (cand->body.targetY / 0x100 + cand->ext->ofsB) - originY;
            s32 score;

            if (cand->flags110 & 0x20)
                continue;
            if ((cand->body.mode & 6) != 4)
                continue;
            score = ahead * ahead + side * side;
            if (ahead <= 0)
                continue;
            score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(score, ahead);
            if (bestScore <= score)
                continue;
            bestScore = score;
            best = &cand->body;
        }
    }
    if (best != body->partner)
        dirs |= DPAD_RIGHT;

    return dirs;
}
