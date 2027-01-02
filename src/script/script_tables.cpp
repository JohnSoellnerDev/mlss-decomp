/* What the commands of the three script languages have for arguments; script_fetch_command reads each
 * command by it. */

#include "global.h"
#include "struct/script.h"
#include "struct/text_obj.h"

/* whether a command has an extra argument in front of the others */
u8 gFieldCommandHasExtra[] = {
#include "data/script/script_tables/gFieldCommandHasExtra.inc"
};

u8 gBattleCommandHasExtra[] = {
#include "data/script/script_tables/gBattleCommandHasExtra.inc"
};

u8 gMenuCommandHasExtra[] = {
#include "data/script/script_tables/gMenuCommandHasExtra.inc"
};

u8 *gScriptHasExtraArg[] = {
#include "data/script/script_tables/gScriptHasExtraArg.inc"
};

/* how many arguments each command has */
u8 gFieldCommandArgCounts[] = {
#include "data/script/script_tables/gFieldCommandArgCounts.inc"
};

u8 gBattleCommandArgCounts[] = {
#include "data/script/script_tables/gBattleCommandArgCounts.inc"
};

u8 gMenuCommandArgCounts[] = {
#include "data/script/script_tables/gMenuCommandArgCounts.inc"
};

u8 *gScriptArgCounts[] = {
#include "data/script/script_tables/gScriptArgCounts.inc"
};

/* the sizes of the arguments of all commands, one after the other */
u8 gFieldCommandArgWidths[] = {
#include "data/script/script_tables/gFieldCommandArgWidths.inc"
};

u8 gBattleCommandArgWidths[] = {
#include "data/script/script_tables/gBattleCommandArgWidths.inc"
};

u8 gMenuCommandArgWidths[] = {
#include "data/script/script_tables/gMenuCommandArgWidths.inc"
};

u8 *gScriptArgWidths[] = {
#include "data/script/script_tables/gScriptArgWidths.inc"
};

/* and whether they are signed */
u8 gFieldCommandArgSigned[] = {
#include "data/script/script_tables/gFieldCommandArgSigned.inc"
};

u8 gBattleCommandArgSigned[] = {
#include "data/script/script_tables/gBattleCommandArgSigned.inc"
};

u8 gMenuCommandArgSigned[] = {
#include "data/script/script_tables/gMenuCommandArgSigned.inc"
};

u8 *gScriptArgSigned[] = {
#include "data/script/script_tables/gScriptArgSigned.inc"
};

/* where the arguments of each command begin in the two lists above */
u16 gFieldCommandFirstArgs[] = {
#include "data/script/script_tables/gFieldCommandFirstArgs.inc"
};

u16 gBattleCommandFirstArgs[] = {
#include "data/script/script_tables/gBattleCommandFirstArgs.inc"
};

u16 gMenuCommandFirstArgs[] = {
#include "data/script/script_tables/gMenuCommandFirstArgs.inc"
};

u16 *gScriptFirstArgs[] = {
#include "data/script/script_tables/gScriptFirstArgs.inc"
};

u16 gTextBoxHeights[] = {
#include "data/script/script_tables/gTextBoxHeights.inc"
};
