/* Nintendo's library that boots up to three consoles over the link cable (MultiBoot): looks for them, sends the
 * header of the program, lets the BIOS send the rest and checks the result. The jumps between the steps are the
 * library's own. */

#include "mario_bros/multiboot.h"
#include "agb/libagbsyscall.h"
#include "struct/sio_multi_cnt.h"

#define SIO_MULTI_RECV(i) (*(vu16 *)(REG_ADDR_SIOMULTI0 + (i) * 2))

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

    if (multi_boot_check_complete(mp))
        return 0;
    if (mp->checkWait > MULTIBOOT_CONNECTION_CHECK_WAIT)
    {
        mp->checkWait--;
        return 0;
    }

output_burst:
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
    if (mp->probeCount >= MULTIBOOT_PROBE_HAND_SHAKE)
    {
        i = multi_boot_hand_shake(mp);
        if (i)
            return i;
        if (mp->serverType == MULTIBOOT_SERVER_TYPE_QUICK && mp->probeCount > 0xE1 &&
            !multi_boot_check_complete(mp))
        {
            multi_boot_wait_send_done();
            goto output_burst;
        }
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

    switch (mp->probeCount)
    {
    case 0:
        k = 0xE;
        for (i = MULTIBOOT_NCHILD; i != 0; k >>= 1, i--)
        {
            if (SIO_MULTI_RECV(i) != 0xFFFF)
                break;
        }
        k &= 0xE;
        mp->responseBit = k;
        for (i = MULTIBOOT_NCHILD; i != 0; i--)
        {
            j = SIO_MULTI_RECV(i);
            if (mp->clientBit & (1 << i))
            {
                if (j != ((MULTIBOOT_CLIENT_INFO << 8) | (1 << i)))
                {
                    k = 0;
                    break;
                }
            }
        }
        mp->clientBit &= k;
        if (k == 0)
            mp->checkWait = MULTIBOOT_CONNECTION_CHECK_WAIT;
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
        for (i = MULTIBOOT_NCHILD; i != 0; i--)
        {
            j = SIO_MULTI_RECV(i);
            if ((j >> 8) == MULTIBOOT_CLIENT_INFO)
            {
                gMultiBootRequiredData[i - 1] = j;
                j &= 0xFF;
                if (j == (1 << i))
                    mp->probeTargetBit |= j;
            }
        }
        if (mp->responseBit != mp->probeTargetBit)
            goto output_master_info;
        mp->probeCount = 2;
        return multi_boot_send(mp, (MULTIBOOT_MASTER_START_PROBE << 8) | mp->probeTargetBit);

    case 2:
        for (i = MULTIBOOT_NCHILD; i != 0; i--)
        {
            if (mp->probeTargetBit & (1 << i))
            {
                j = SIO_MULTI_RECV(i);
                if (j != gMultiBootRequiredData[i - 1])
                    mp->probeTargetBit ^= 1 << i;
            }
        }
        break;

    case MULTIBOOT_PROBE_START_MASTER:
        k = 1;
        for (i = MULTIBOOT_NCHILD; i != 0; i--)
        {
            j = SIO_MULTI_RECV(i);
            mp->clientData[i - 1] = j;
            if (mp->probeTargetBit & (1 << i))
            {
                if ((j >> 8) != MULTIBOOT_CLIENT_INFO && (j >> 8) != MULTIBOOT_CLIENT_DLREADY)
                {
                    multi_boot_init(mp);
                    return MULTIBOOT_ERROR_NO_DLREADY;
                }
                if (j == gMultiBootRequiredData[i - 1])
                    k = 0;
            }
        }
        if (k == 0)
            return multi_boot_send(mp, (MULTIBOOT_MASTER_REQUEST_DLREADY << 8) | mp->paletteData);
        mp->probeCount = MULTIBOOT_PROBE_DLREADY;
        k = 0x11;
        for (i = MULTIBOOT_NCHILD; i != 0; i--)
            k += mp->clientData[i - 1];
        mp->handshakeData = k;
        return multi_boot_send(mp, (MULTIBOOT_MASTER_START_DL << 8) | (k & 0xFF));

    case MULTIBOOT_PROBE_DLREADY:
        for (i = MULTIBOOT_NCHILD; i != 0; i--)
        {
            j = SIO_MULTI_RECV(i);
            if (mp->probeTargetBit & (1 << i))
            {
                if ((j >> 8) != MULTIBOOT_CLIENT_DLREADY)
                {
                    multi_boot_init(mp);
                    return MULTIBOOT_ERROR_NO_DLREADY;
                }
            }
        }
        i = multi_boot(mp);
        if (i == 0)
        {
            mp->probeCount = MULTIBOOT_PROBE_HAND_SHAKE;
            mp->handshakeTimeout = MULTIBOOT_HANDSHAKE_TIMEOUT;
            return 0;
        }
        multi_boot_init(mp);
        mp->checkWait = MULTIBOOT_CONNECTION_CHECK_WAIT * 2;
        return MULTIBOOT_ERROR_BOOT_FAILURE;

    default:
        for (i = MULTIBOOT_NCHILD; i != 0; i--)
        {
            if (mp->probeTargetBit & (1 << i))
            {
                j = SIO_MULTI_RECV(i);
                if ((j >> 8) != (MULTIBOOT_MASTER_INFO - (mp->probeCount >> 1)) || (j & 0xFF) != (1 << i))
                    mp->probeTargetBit ^= 1 << i;
            }
        }
        if (mp->probeCount == 0xC4)
        {
            mp->clientBit = mp->probeTargetBit & 0xE;
            mp->probeCount = 0;
            goto output_master_info;
        }
        break;
    }

    if (mp->probeTargetBit == 0)
    {
        multi_boot_init(mp);
        return MULTIBOOT_ERROR_NO_PROBE_TARGET;
    }
    mp->probeCount += 2;
    if (mp->probeCount == 0xC4)
        goto output_master_info;
    i = multi_boot_send(mp, (mp->master[mp->probeCount - 4 + 1] << 8) | mp->master[mp->probeCount - 4]);
    if (i)
        return i;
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

    if (mp->probeCount != 0 || mp->clientBit == 0 || mp->checkWait != 0)
    {
        multi_boot_init(mp);
        return;
    }
    mp->bootSrc = src;
    length = (length + 15) & ~15;
    if (length < MULTIBOOT_SEND_SIZE_MIN || length > MULTIBOOT_SEND_SIZE_MAX)
    {
        multi_boot_init(mp);
        return;
    }
    mp->bootEnd = src + length;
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
        mp->probeCount = 0xE1;
        mp->handShakeExpected = 0;
        mp->handShakeSend = 0x100000;
        return multi_boot_send(mp, 0);

    default: /* 0xE1 to 0xE6 */
        for (i = MULTIBOOT_NCHILD; i != 0; i--)
        {
            j = SIO_MULTI_RECV(i);
            if ((mp->clientBit & (1 << i)) && j != mp->handShakeExpected)
                goto case_0xe0;
        }
        mp->probeCount++;
        mp->handShakeExpected = (u16)mp->handShakeSend;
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
        for (i = MULTIBOOT_NCHILD; i != 0; i--)
        {
            j = SIO_MULTI_RECV(i);
            if ((mp->clientBit & (1 << i)) && j != mp->handShakeExpected)
            {
                multi_boot_init(mp);
                return MULTIBOOT_ERROR_HANDSHAKE_FAILURE;
            }
        }
        mp->probeCount++;
        if (mp->probeCount == MULTIBOOT_PROBE_COMPLETE)
            return 0;
        mp->handShakeSend = mp->master[0xAE] | (mp->master[0xAF] << 8);
        mp->handShakeExpected = mp->handShakeSend;
        goto output_common;
    }
}
