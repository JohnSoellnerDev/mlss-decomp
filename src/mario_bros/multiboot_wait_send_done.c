/* The end of the MultiBoot library, behind its delay loop in assembly (multiboot_wait_cycles.s) */

#include "mario_bros/multiboot.h"

/* Waits until the transfer is over, but not longer than a frame, and then until the children have taken the
 * data. */
void multi_boot_wait_send_done(void)
{
    s32 i;

    for (i = 0; i < 31069; i++)
    {
        if (!(REG_SIOCNT & SIO_START))
            break;
    }

    multi_boot_wait_cycles(600);
}
