/* The link of the title screen, over which other consoles can load Mario Bros. or join it */

#include "global.h"
#include "system/hardware.h"
#include "system/mario_bros_link.h"

#define SIO_IDLE 0xFEFE /* sent when there is nothing to send */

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

/* Serial interrupt: sends that this console has nothing to say. */
void sio_irq_send_idle(void)
{
    REG_SIOMLT_SEND = SIO_IDLE;
}
