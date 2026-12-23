/* What the title screen leaves to the game Mario Bros.: the serial port, and its record in the saved data. */

#include "global.h"
#include "struct/reset_info.h"
#include "struct/save_file.h"
#include "system/hardware.h"
#include "system/main.h"
#include "system/mario_bros_link.h"
#include "system/save.h"

#define SIO_IDLE 0xFEFE /* sent when there is nothing to send */

/* Serial interrupt: sends that this console has nothing to say. */
void sio_irq_send_idle(void)
{
    REG_SIOMLT_SEND = SIO_IDLE;
}

/* Turns the serial interrupt off, and clears it where it is pending. */
void sio_stop(void)
{
    REG_IME = 0;
    REG_IE &= ~IRQ_SERIAL;
    REG_IF = REG_IF | IRQ_SERIAL;
    REG_IME = 1;
    REG_IME = 0;
    REG_SIOCNT = SIO_MULTI_MODE | SIO_115200_BPS;
    REG_IME = 1;
}

/* Starts a link of several consoles, over which others can load Mario Bros. or join it. */
void sio_start_multi(void)
{
    set_irq_callback(IRQ_SLOT_SERIAL, sio_irq_send_idle);
    REG_IME = 0;
    REG_RCNT = 0;
    REG_SIOCNT = SIO_MULTI_MODE;
    REG_SIOCNT = REG_SIOCNT | SIO_IRQ_ENABLE | SIO_115200_BPS;
    REG_SIOMLT_SEND = SIO_IDLE;
    REG_IME = 1;
    REG_IME = 0;
    REG_IE |= IRQ_SERIAL;
    REG_IF = REG_IF | IRQ_SERIAL;
    REG_IME = 1;
}

/* Saves the record that Mario Bros. left in gResetInfo if it is a new one; then both go back to the default.
 * Returns 1 when there was nothing to save, else the result of saving. */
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
    phase = record->phase;
    changed = 0;
    if (gResetInfo.score > score)
    {
        changed = 1;
        record->score = gResetInfo.score;
    }
    if (gResetInfo.phase > phase)
    {
        changed = 1;
        record->phase = gResetInfo.phase;
    }
    if (changed != 0)
    {
        result = save_record_write(record, 0);
        if (result == 0)
        {
            fresh = save_record_get();
            fresh->score = DEFAULT_RECORD_SCORE;
            fresh->phase = DEFAULT_RECORD_PHASE;
            gResetInfo.score = DEFAULT_RECORD_SCORE;
            gResetInfo.phase = fresh->phase;
        }
        return result;
    }
    return true;
}
