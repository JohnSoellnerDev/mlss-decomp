/* What can be chosen on the Game Over screen, by the kind of battle that was lost */

#include "global.h"
#include "struct/game_over.h"

#include "data/menu/game_over_choices/gGameOverChoices_refs.inc"

GameOverChoice *gGameOverChoices[] = {
#include "data/menu/game_over_choices/gGameOverChoices.inc"
};

/* nothing reads it */
u32 gGameOverStyleCount[] = {
#include "data/menu/game_over_choices/gGameOverStyleCount.inc"
};
