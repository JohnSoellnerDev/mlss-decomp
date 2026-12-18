#ifndef GUARD_STRUCT_DIALOG_VOICE_H
#define GUARD_STRUCT_DIALOG_VOICE_H

#include "global.h"

/* text voice state embedded in the dialog object at +8 */
struct DialogVoice
{
    u8 flags;
    u8 filler1;
    u16 unk2;
    u32 unk4;
    s32 textId;
    s8 unkC;
    u8 unkD;
    u8 unkE;
    u8 unkF;
    u32 unk10;
};

#endif // GUARD_STRUCT_DIALOG_VOICE_H
