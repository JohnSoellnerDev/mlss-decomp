#ifndef GUARD_STRUCT_SIO_MULTI_CNT_H
#define GUARD_STRUCT_SIO_MULTI_CNT_H

#include "global.h"

/* REG_SIOCNT in multiplayer mode, with REG_SIOMLT_SEND after it */
struct SioMultiCnt
{
    u16 baudRate : 2;
    u16 si       : 1; /* 0 on the parent GBA */
    u16 sd       : 1; /* 1 once every GBA is ready */
    u16 id       : 2; /* this GBA's multiplayer ID */
    u16 error    : 1;
    u16 busy     : 1; /* SIO_START: a transfer is running */
    u16 unused8  : 4;

    u16 mode      : 2;
    u16 irqEnable : 1;
    u16 unused15  : 1;
    u16 send; /* REG_SIOMLT_SEND */
};

#define REG_SIO_MULTI ((struct SioMultiCnt *)REG_ADDR_SIOCNT)

/* REG_RCNT: the levels of the lines of the cable */
struct SioLines
{
    u16 sc : 1;
    u16 sd : 1;
    u16 si : 1;
    u16 so : 1;
};

#define REG_SIO_LINES ((struct SioLines *)REG_ADDR_RCNT)

#define SIO_MULTI_SI 4 /* the same bits in the register */
#define SIO_MULTI_SD 8

/* The halfword that GBA number i has sent, and those of all four at once */
#define SIO_MULTI_RECV(i)  (*(vu16 *)(REG_ADDR_SIOMULTI0 + (i) * 2))
#define SIO_MULTI_RECV_ALL (*(u64 *)REG_ADDR_SIOMULTI0)

#endif /* GUARD_STRUCT_SIO_MULTI_CNT_H */
