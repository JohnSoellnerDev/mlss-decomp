#ifndef GUARD_MODEL_OAM_H
#define GUARD_MODEL_OAM_H

/* An OAM entry in the model context's list of free entries (gModelCtx + 0x38) */
struct OamOut
{
    u16 a0;
    s16 a1;
    u16 a2;
    u16 a6;
    u32 a8;
    u8 filler0C[4];
    struct OamOut *next;
};

extern u8 *gModelCtx;
extern u8 gModelOamMatrices[];
extern u8 gObjPaletteShadow[];
void offset_three_words_camera(s32 *a, s32 *b, s32 *c, u32 d);

#endif // GUARD_MODEL_OAM_H
