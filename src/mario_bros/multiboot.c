/* Nintendo's library that boots up to three consoles over the link cable (MultiBoot): looks for them, sends the
 * header of the program, lets the BIOS send the rest and checks the result. The jumps between the steps are the
 * library's own. */

#include "mario_bros/multiboot.h"
#include "agb/libagbsyscall.h"
#include "struct/sio_multi_cnt.h"

static u16 sRequiredData[MULTIBOOT_NCHILD];

void multi_boot_init(struct MultiBootParam *mp)
{
    mp->clientBit = 0;
    mp->probeCount = 0;
    mp->responseBit = 0;
    mp->checkWait = MULTIBOOT_CONNECTION_CHECK_WAIT;
    mp->sendFlag = 0;
    mp->handshakeTimeout = 0;

    REG_RCNT = 0;
    REG_SIOCNT = SIO_MULTI_MODE | SIO_IRQ_ENABLE | SIO_115200_BPS;
    REG_SIOMLT_SEND = 0;
    REG_IE |= IRQ_SERIAL;
}

/* One frame of the library. Returns 0 or MULTIBOOT_ERROR_*. */
s32 multi_boot_main(struct MultiBootParam *mp)
{
    s32 i;
    s32 j;
    s32 k;

    /* the transfer is complete: this frame does nothing */
    if (multi_boot_check_complete(mp))
        return 0;

    /* the check of the children waits a while before the next one */
    if (mp->checkWait > MULTIBOOT_CONNECTION_CHECK_WAIT)
    {
        mp->checkWait--;
        return 0;
    }

output_burst:
    /* after a send: if the hardware has left send mode, start over */
    if (mp->sendFlag)
    {
        mp->sendFlag = 0;

        i = REG_SIOCNT & 0xFC;
        if (i != SIO_MULTI_SD)
        {
            multi_boot_init(mp);
            return i ^ SIO_MULTI_SD;
        }
    }

    /* the probing is over: the hand shake runs */
    if (mp->probeCount >= MULTIBOOT_PROBE_HAND_SHAKE)
    {
        i = multi_boot_hand_shake(mp);
        if (i)
            return i;

        /* the quick server sends the next part as soon as the last one is done */
        if (mp->serverType == MULTIBOOT_SERVER_TYPE_QUICK && mp->probeCount > 0xE1 &&
            !multi_boot_check_complete(mp))
        {
            multi_boot_wait_send_done();
            goto output_burst;
        }

        /* the hand shake runs out of time: the transfer is given up */
        if (!multi_boot_check_complete(mp))
        {
            if (mp->handshakeTimeout == 0)
            {
                multi_boot_init(mp);
                return MULTIBOOT_ERROR_HANDSHAKE_FAILURE;
            }

            mp->handshakeTimeout--;
        }

        return 0;
    }

    /* one case for each step of the probe */
    switch (mp->probeCount)
    {
    case 0:
        k = 0xE;
        for (i = MULTIBOOT_NCHILD; i != 0; k >>= 1, i--)
        {
            if (REG_SIOMULTI(i) != 0xFFFF)
                break;
        }

        k &= 0xE;
        mp->responseBit = k;

        /* a child that was connected must still send its client info */
        for (i = MULTIBOOT_NCHILD; i != 0; i--)
        {
            j = REG_SIOMULTI(i);

            if (mp->clientBit & (1 << i))
            {
                if (j != ((MULTIBOOT_CLIENT_INFO << 8) | (1 << i)))
                {
                    k = 0;
                    break;
                }
            }
        }

        /* children that are gone are dropped from the set */
        mp->clientBit &= k;
        if (k == 0)
            mp->checkWait = MULTIBOOT_CONNECTION_CHECK_WAIT;

        /* once the wait is over, a changed set of children starts the probe */
        if (mp->checkWait == 0)
        {
            if (mp->responseBit != mp->clientBit)
            {
                multi_boot_start_probe(mp);
                goto case_1;
            }
        }
        else
        {
            mp->checkWait--;
        }

    output_master_info:
        return multi_boot_send(mp, (MULTIBOOT_MASTER_INFO << 8) | mp->clientBit);

    case_1:
    case 1:
        mp->probeTargetBit = 0;

        /* the children that send the client info are the targets */
        for (i = MULTIBOOT_NCHILD; i != 0; i--)
        {
            j = REG_SIOMULTI(i);
            if ((j >> 8) == MULTIBOOT_CLIENT_INFO)
            {
                sRequiredData[i - 1] = j;
                j &= 0xFF;
                if (j == (1 << i))
                    mp->probeTargetBit |= j;
            }
        }

        /* not every child answers yet: the master sends its info again */
        if (mp->responseBit != mp->probeTargetBit)
            goto output_master_info;

        /* all answered: the master asks the children to start the probe */
        mp->probeCount = 2;
        return multi_boot_send(mp, (MULTIBOOT_MASTER_START_PROBE << 8) | mp->probeTargetBit);

    case 2:
        /* a child whose data differs from the required data is dropped */
        for (i = MULTIBOOT_NCHILD; i != 0; i--)
        {
            if (mp->probeTargetBit & (1 << i))
            {
                j = REG_SIOMULTI(i);
                if (j != sRequiredData[i - 1])
                    mp->probeTargetBit ^= 1 << i;
            }
        }

        break;

    case MULTIBOOT_PROBE_START_MASTER:
        k = 1;

        /* a target that is not ready for the download stops the transfer */
        for (i = MULTIBOOT_NCHILD; i != 0; i--)
        {
            j = REG_SIOMULTI(i);
            mp->clientData[i - 1] = j;

            if (mp->probeTargetBit & (1 << i))
            {
                if ((j >> 8) != MULTIBOOT_CLIENT_INFO && (j >> 8) != MULTIBOOT_CLIENT_DLREADY)
                {
                    multi_boot_init(mp);
                    return MULTIBOOT_ERROR_NO_DLREADY;
                }

                if (j == sRequiredData[i - 1])
                    k = 0;
            }
        }

        /* not all children are ready yet: the master asks again */
        if (k == 0)
            return multi_boot_send(mp, (MULTIBOOT_MASTER_REQUEST_DLREADY << 8) | mp->paletteData);

        /* all are ready: the checksum is summed and the download starts */
        mp->probeCount = MULTIBOOT_PROBE_DLREADY;
        k = 0x11;
        for (i = MULTIBOOT_NCHILD; i != 0; i--)
            k += mp->clientData[i - 1];

        mp->handshakeData = k;
        return multi_boot_send(mp, (MULTIBOOT_MASTER_START_DL << 8) | (k & 0xFF));

    case MULTIBOOT_PROBE_DLREADY:
        /* every target must still be ready before the program is sent */
        for (i = MULTIBOOT_NCHILD; i != 0; i--)
        {
            j = REG_SIOMULTI(i);

            if (mp->probeTargetBit & (1 << i))
            {
                if ((j >> 8) != MULTIBOOT_CLIENT_DLREADY)
                {
                    multi_boot_init(mp);
                    return MULTIBOOT_ERROR_NO_DLREADY;
                }
            }
        }

        /* the program is sent; on success the hand shake follows */
        i = multi_boot(mp);
        if (i == 0)
        {
            mp->probeCount = MULTIBOOT_PROBE_HAND_SHAKE;
            mp->handshakeTimeout = MULTIBOOT_HANDSHAKE_TIMEOUT;
            return 0;
        }

        /* the transfer failed: start over, with a longer wait */
        multi_boot_init(mp);
        mp->checkWait = MULTIBOOT_CONNECTION_CHECK_WAIT * 2;
        return MULTIBOOT_ERROR_BOOT_FAILURE;

    default:
        /* a target whose answer does not fit the step is dropped */
        for (i = MULTIBOOT_NCHILD; i != 0; i--)
        {
            if (mp->probeTargetBit & (1 << i))
            {
                j = REG_SIOMULTI(i);
                if ((j >> 8) != (MULTIBOOT_MASTER_INFO - (mp->probeCount >> 1)) || (j & 0xFF) != (1 << i))
                    mp->probeTargetBit ^= 1 << i;
            }
        }

        /* the probe is over: back to the master info with the targets left */
        if (mp->probeCount == 0xC4)
        {
            mp->clientBit = mp->probeTargetBit & 0xE;
            mp->probeCount = 0;
            goto output_master_info;
        }

        break;
    }

    /* no target is left: the transfer is given up */
    if (mp->probeTargetBit == 0)
    {
        multi_boot_init(mp);
        return MULTIBOOT_ERROR_NO_PROBE_TARGET;
    }

    /* the next two bytes of the program go out */
    mp->probeCount += 2;
    if (mp->probeCount == 0xC4)
        goto output_master_info;

    i = multi_boot_send(mp, (mp->master[mp->probeCount - 4 + 1] << 8) | mp->master[mp->probeCount - 4]);
    if (i)
        return i;

    /* the quick server waits until the send is done, then sends the next part */
    if (mp->serverType == MULTIBOOT_SERVER_TYPE_QUICK)
    {
        multi_boot_wait_send_done();
        goto output_burst;
    }

    return 0;
}

s32 multi_boot_send(struct MultiBootParam *mp, u16 data)
{
    s32 i = REG_SIOCNT & (SIO_START | SIO_MULTI_SD | SIO_MULTI_SI);

    if (i != SIO_MULTI_SD)
    {
        multi_boot_init(mp);
        return i ^ SIO_MULTI_SD;
    }

    REG_SIOMLT_SEND = data;
    REG_SIOCNT = SIO_MULTI_MODE | SIO_IRQ_ENABLE | SIO_START | SIO_115200_BPS;
    mp->sendFlag = 1;
    return 0;
}

/* Begins to send the header, without waiting for more consoles. */
void multi_boot_start_probe(struct MultiBootParam *mp)
{
    if (mp->probeCount != 0)
    {
        multi_boot_init(mp);
        return;
    }

    mp->checkWait = 0;
    mp->clientBit = 0;
    mp->probeCount = 1;
}

/* Begins to send the program, the length bytes from src on. The colour of the logo on the children fades with
 * paletteSpeed (-4 to 4). */
void multi_boot_start_master(struct MultiBootParam *mp, const u8 *src, s32 length, u8 paletteColor,
                             s8 paletteSpeed)
{
    s32 i = 0;

    /* nothing is sent while a probe runs, or without a child, or with a check waiting */
    if (mp->probeCount != 0 || mp->clientBit == 0 || mp->checkWait != 0)
    {
        multi_boot_init(mp);
        return;
    }

    mp->bootSrc = src;

    /* the length is rounded up to whole blocks of 16 bytes */
    length = (length + 15) & ~15;
    if (length < MULTIBOOT_SEND_SIZE_MIN || length > MULTIBOOT_SEND_SIZE_MAX)
    {
        multi_boot_init(mp);
        return;
    }

    mp->bootEnd = src + length;

    /* the fade speed is packed into the palette value with the colour */
    switch (paletteSpeed)
    {
    case -4:
    case -3:
    case -2:
    case -1:
        i = (paletteColor << 3) | (3 - paletteSpeed);
        break;

    case 0:
        i = 0x38 | paletteColor;
        break;

    case 1:
    case 2:
    case 3:
    case 4:
        i = (paletteColor << 3) | (paletteSpeed - 1);
        break;
    }

    mp->paletteData = ((i & 0x3F) << 1) | 0x81;
    mp->probeCount = MULTIBOOT_PROBE_START_MASTER;
}

s32 multi_boot_check_complete(struct MultiBootParam *mp)
{
    if (mp->probeCount == MULTIBOOT_PROBE_COMPLETE)
        return 1;

    return 0;
}

/* The checksum of the program goes over the cable bit by bit until all children have answered with it. */
s32 multi_boot_hand_shake(struct MultiBootParam *mp)
{
    s32 i;
    s32 j;

    switch (mp->probeCount)
    {
    case_0xe0:
    case 0xE0:
        /* the hand shake starts: zero goes out first */
        mp->probeCount = 0xE1;
        mp->handShakeExpected = 0;
        mp->handShakeSend = 0x100000;
        return multi_boot_send(mp, 0);

    default: /* 0xE1 to 0xE6 */

        /* the children must answer the value that was expected, or it starts again */
        for (i = MULTIBOOT_NCHILD; i != 0; i--)
        {
            j = REG_SIOMULTI(i);
            if ((mp->clientBit & (1 << i)) && j != mp->handShakeExpected)
                goto case_0xe0;
        }

        /* all answered: the next value goes out */
        mp->probeCount++;
        mp->handShakeExpected = (u16)mp->handShakeSend;

        /* after the last step the values come from the program itself */
        if (mp->handShakeSend == 0)
        {
            mp->handShakeExpected = mp->master[0xAC] | (mp->master[0xAD] << 8);
            mp->handShakeSend = mp->handShakeExpected << 5;
        }

        mp->handShakeSend >>= 5;

    output_common:
        return multi_boot_send(mp, mp->handShakeSend);

    case 0xE7:
    case 0xE8:
        /* the last steps: a child with another answer stops the transfer */
        for (i = MULTIBOOT_NCHILD; i != 0; i--)
        {
            j = REG_SIOMULTI(i);
            if ((mp->clientBit & (1 << i)) && j != mp->handShakeExpected)
            {
                multi_boot_init(mp);
                return MULTIBOOT_ERROR_HANDSHAKE_FAILURE;
            }
        }

        mp->probeCount++;
        if (mp->probeCount == MULTIBOOT_PROBE_COMPLETE)
            return 0;

        /* the next pair of bytes goes out, and the same check follows */
        mp->handShakeSend = mp->master[0xAE] | (mp->master[0xAF] << 8);
        mp->handShakeExpected = mp->handShakeSend;
        goto output_common;
    }
}
