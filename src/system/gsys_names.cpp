/* The names of the system numbers 0x200-0x23F (moves, menus, shops, battles), which only the developers needed. */

#include "global.h"

u8 gGsysFlags1[] = {
#include "data/system/gsys_names/gGsysFlags1.inc"
};

const char *gGsysNames[] = {
#include "data/system/gsys_names/gGsysNames.inc"
};

u8 gGsysFlags2[] = {
#include "data/system/gsys_names/gGsysFlags2.inc"
};
