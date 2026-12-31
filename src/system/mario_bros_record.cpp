/* The record of Mario Bros. in the saved data. */

#include "global.h"
#include "struct/reset_info.h"
#include "struct/save_file.h"
#include "system/hardware.h"
#include "system/main.h"
#include "system/mario_bros_link.h"
#include "system/save.h"

/* Saves the record that Mario Bros. left in gResetInfo if it is a new one; if that fails, both go back to the
 * default. Returns whether all is well. */
bool save_mario_bros_record(void)
{
    struct ScoreRecord *record;
    struct ScoreRecord *fresh;
    u32 score;
    u8 phase;
    u32 changed;
    bool result;

    record = save_record_get();
    score = record->score;
    phase = record->phase.bytes.reached;
    changed = 0;

    if (gResetInfo.score > score)
    {
        changed = 1;
        record->score = gResetInfo.score;
    }

    if (gResetInfo.phase > phase)
    {
        changed = 1;
        record->phase.bytes.reached = gResetInfo.phase;
    }

    if (changed != 0)
    {
        result = save_record_write(record, 0);
        if (result == 0)
        {
            fresh = save_record_get();
            fresh->score = DEFAULT_RECORD_SCORE;
            fresh->phase.bytes.reached = DEFAULT_RECORD_PHASE;
            gResetInfo.score = DEFAULT_RECORD_SCORE;

            gResetInfo.phase = fresh->phase.bytes.reached;
        }

        return result;
    }

    return true;
}
