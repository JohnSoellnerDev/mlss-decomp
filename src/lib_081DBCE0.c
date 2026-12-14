/* agbcc: --old */
#include "global.h"

/* libgcc2.c: __pure_virtual, called through an empty vtable slot; ends in the terminate
   handler. */

void call_global_handler(void);

void sub_081DBCE0(void)
{
    call_global_handler();
}
