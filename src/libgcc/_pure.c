/* agbcc: --old */
#include "global.h"

/* libgcc2.c: __pure_virtual, called through an empty vtable slot; ends in the terminate
   handler. */

void __terminate(void);

void __pure_virtual(void)
{
    __terminate();
}
