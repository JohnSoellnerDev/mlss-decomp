/* The tables of the sound driver (m4a.c, m4a_1.s) */

#include "mario_bros/m4a.h"

/* what is copied to gMPlayJumpTable */
void *const gMPlayJumpTableTemplate[MPLAY_FUNCTIONS] = {
#include "data/mario_bros/m4a_tables/gMPlayJumpTableTemplate.inc"
};

/* pitch of a key: how often to halve (high four bits) which of the twelve notes (low four) of the second table */
const u8 gScaleTable[] = {
#include "data/mario_bros/m4a_tables/gScaleTable.inc"
};

const u32 gFreqTable[] = {
#include "data/mario_bros/m4a_tables/gFreqTable.inc"
};

const u16 gPcmSamplesPerVBlankTable[] = {
#include "data/mario_bros/m4a_tables/gPcmSamplesPerVBlankTable.inc"
};

/* the same for the Game Boy channels */
const u8 gCgbScaleTable[] = {
#include "data/mario_bros/m4a_tables/gCgbScaleTable.inc"
};

const s16 gCgbFreqTable[] = {
#include "data/mario_bros/m4a_tables/gCgbFreqTable.inc"
};

const u8 gNoiseTable[] = {
#include "data/mario_bros/m4a_tables/gNoiseTable.inc"
};

/* register value for 16 volumes of channel 3 */
const u8 gCgb3Vol[] = {
#include "data/mario_bros/m4a_tables/gCgb3Vol.inc"
};

/* the lengths of the notes and pauses */
const u8 gClockTable[] = {
#include "data/mario_bros/m4a_tables/gClockTable.inc"
};

/* the commands behind XCMD */
const PlyFunc gXcmdTable[] = {
#include "data/mario_bros/m4a_tables/gXcmdTable.inc"
};
