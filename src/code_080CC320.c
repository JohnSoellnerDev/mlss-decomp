#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_data.h"
#include "struct/hero_span.h"
#include "struct/world.h"
#include "struct/hero_body.h"

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
    u8 filler0D8[0xE4 - 0xD8];
    struct HeroExt *ext;
    u8 filler0E8[0x110 - 0xE8];
    u8 flags110;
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
            struct Hero *cand = gWorld->slots[i];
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
            struct Hero *cand = gWorld->slots[i];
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
            struct Hero *cand = gWorld->slots[i];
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
            struct Hero *cand = gWorld->slots[i];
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
