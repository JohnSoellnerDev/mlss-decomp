#ifndef GUARD_TEXT_SPEECH_BOX_H
#define GUARD_TEXT_SPEECH_BOX_H

#include "global.h"
#include "text/text_box_tiles.h"
#include "text/text_layer.h"
#include "text/text_printer.h"

/* Steps of the script commands that put a text box next to its speaker. The speaker is at (x, y) on the
 * screen, `height` pixels tall. The box is `rows` x `cols` tiles and its tail points at tailX. All of them
 * work on the locals of the command, in pixels. */

/* Bits of the box's flags: 0-2 the frame style, the others: */
#define SPEECH_BOX_TAIL_SLANTED 0x40
#define SPEECH_BOX_TAIL_LEFT    0x80  /* it comes from the right part of the box */
#define SPEECH_BOX_BELOW        0x100 /* the speaker */
#define SPEECH_BOX_ABOVE        0x200
#define SPEECH_BOX_SIDE         0x300 /* BELOW or ABOVE; 0: the one with more room */

/* The flags from a command's argument */
#define SPEECH_BOX_FLAGS(arg) (u16)(((arg) & 0x1F) | (((arg) << 1) & 0x3C0) | (((arg) << 2) & 0x800))

/* Frame style 2 is made of larger parts: its rows are even and its columns a multiple of 3. */
#define SPEECH_BOX_BIG_FRAME(flags) ((flags & 3) == 2)

#define SPEECH_BOX_FIT_ROWS(rows, flags) \
    {                                    \
        if (SPEECH_BOX_BIG_FRAME(flags)) \
        {                                \
            if (rows <= 3)               \
                rows = 4;                \
            else                         \
                rows = (rows + 1) & ~1;  \
        }                                \
    }

/* Puts the box above the speaker, or below when there is no room. */
#define SPEECH_BOX_PICK_SIDE(y, rows, height, flags) \
    {                                                \
        s32 side = 2;                                \
                                                     \
        if (y - height - ((s16)(rows + 3) << 3) < 0) \
            side = 1;                                \
        flags |= (side << 8) & SPEECH_BOX_SIDE;      \
    }

/* Puts the box on the side of the speaker away from the leader at (leadX, leadY). When there is no room, it
 * is on the leader's side, and its tail slanted when it would be over the leader. */
#define SPEECH_BOX_AVOID_LEADER(x, y, rows, height, leadX, leadY, leadHeight, tailX, flags) \
    {                                                                                       \
        s32 side;                                                                           \
                                                                                            \
        if ((height >> 1) + 80 < y)                                                         \
        {                                                                                   \
            side = 2;                                                                       \
                                                                                            \
            if (y - height + leadHeight > leadY)                                            \
            {                                                                               \
                side = 0x82;                                                                \
                if (160 - y > (rows + 3) << 3)                                              \
                    side = 1;                                                               \
            }                                                                               \
        }                                                                                   \
        else                                                                                \
        {                                                                                   \
            side = 1;                                                                       \
                                                                                            \
            if (y < leadY)                                                                  \
            {                                                                               \
                side = 0x81;                                                                \
                if (y - height > (rows + 3) << 3)                                           \
                    side = 2;                                                               \
            }                                                                               \
        }                                                                                   \
                                                                                            \
        if (side & 0x80)                                                                    \
        {                                                                                   \
            s32 dx = leadX - x;                                                             \
                                                                                            \
            if (dx >= 0)                                                                    \
            {                                                                               \
                if (dx <= FIXED(0.06))                                                      \
                {                                                                           \
                    flags |= SPEECH_BOX_TAIL_SLANTED | SPEECH_BOX_TAIL_LEFT;                \
                    tailX -= 24;                                                            \
                }                                                                           \
            }                                                                               \
            else if (dx > -FIXED(0.0625))                                                   \
            {                                                                               \
                flags = (u16)(flags | SPEECH_BOX_TAIL_SLANTED);                             \
                tailX += 24;                                                                \
            }                                                                               \
        }                                                                                   \
                                                                                            \
        flags |= (u16)((side << 8) & SPEECH_BOX_SIDE);                                      \
    }

/* Moves the tail's root for a slanted tail. */
#define SPEECH_BOX_SLANT_TAIL(tailX, flags)                 \
    {                                                       \
        s16 dx = (flags & SPEECH_BOX_TAIL_LEFT) ? -24 : 24; \
                                                            \
        tailX += dx;                                        \
    }

/* The box's top, inside of the screen. `side` is flags & SPEECH_BOX_SIDE. */
#define SPEECH_BOX_PLACE_Y(y, rows, height, flags, side)        \
    {                                                           \
        if ((side) == SPEECH_BOX_ABOVE)                         \
            y = y - ((((rows + 2) << 3) + height) + 13);        \
        else                                                    \
            y -= 2;                                             \
                                                                \
        if (y < 0)                                              \
        {                                                       \
            y = 0;                                              \
            if (flags & SPEECH_BOX_BELOW)                       \
            {                                                   \
                y = 16;                                         \
                flags = (u16)(flags | SPEECH_BOX_TAIL_SLANTED); \
            }                                                   \
        }                                                       \
        else if (y + (rows << 3) + 20 >= SCREEN_HEIGHT)         \
        {                                                       \
            y = 144 - (rows << 3);                              \
            if (flags & SPEECH_BOX_ABOVE)                       \
            {                                                   \
                y -= 16;                                        \
                flags = (u16)(flags | SPEECH_BOX_TAIL_SLANTED); \
            }                                                   \
        }                                                       \
    }

/* The box's left edge x, so that the tail is on the box, and the tail inside of the screen (up to
 * tailMax). */
#define SPEECH_BOX_PLACE_X(x, tailX, cols, flags, tailMax)                               \
    {                                                                                    \
        if (x < 0)                                                                       \
        {                                                                                \
            tailX = 32;                                                                  \
            flags &= ALL_BUT(SPEECH_BOX_TAIL_LEFT);                                      \
            flags |= SPEECH_BOX_TAIL_SLANTED;                                            \
        }                                                                                \
        else if (x >= SCREEN_WIDTH)                                                      \
        {                                                                                \
            tailX = 208;                                                                 \
            flags |= SPEECH_BOX_TAIL_SLANTED | SPEECH_BOX_TAIL_LEFT;                     \
        }                                                                                \
                                                                                         \
        x = x - ((cols << 2) + 16);                                                      \
        if (x + 24 > tailX)                                                              \
            x = tailX - 24;                                                              \
        else if (x + (cols << 3) + 8 < tailX)                                            \
            x = tailX - ((cols << 3) + 8);                                               \
                                                                                         \
        if (tailX < 24)                                                                  \
        {                                                                                \
            if ((u16)(flags & 0xC0) == (SPEECH_BOX_TAIL_SLANTED | SPEECH_BOX_TAIL_LEFT)) \
                tailX = tailX + 48;                                                      \
            else                                                                         \
                tailX = 24;                                                              \
                                                                                         \
            x = 0;                                                                       \
            flags &= ALL_BUT(SPEECH_BOX_TAIL_LEFT);                                      \
            flags |= SPEECH_BOX_TAIL_SLANTED;                                            \
                                                                                         \
            if (x < tailX - (cols << 1) - 24)                                            \
                x = tailX - (cols << 1) - 24;                                            \
        }                                                                                \
        else if (tailX >= 216)                                                           \
        {                                                                                \
            if ((u16)(flags & 0xC0) == SPEECH_BOX_TAIL_SLANTED)                          \
                tailX = tailX - 48;                                                      \
            else                                                                         \
                tailX = tailMax;                                                         \
                                                                                         \
            x = 208 - (cols << 3);                                                       \
            flags |= SPEECH_BOX_TAIL_SLANTED | SPEECH_BOX_TAIL_LEFT;                     \
            if (x > tailX - 24)                                                          \
                x = tailX - 24;                                                          \
        }                                                                                \
    }

/* text_box_open with the flags passed as a full word: they are cut to 16 bits before the other arguments are
 * loaded */
#define TEXT_BOX_OPEN_WORD_FLAGS \
    ((void (*)(struct TextLayer *, u8, s16, s16, u8, u8, u16, u32, u8, u8 **))text_box_open)

/* Places the box of a command (args: slot, speaker, size, flags, sound, text table) and opens it. */
#define SPEECH_BOX_SHOW(text, args, x, y, tailX, rows, height, flags, tailMax)                              \
    {                                                                                                       \
        u16 cols;                                                                                           \
        u8 width;                                                                                           \
        s32 boxLeft;                                                                                        \
        s32 tailOfs;                                                                                        \
                                                                                                            \
        SPEECH_BOX_PLACE_Y(y, rows, height, flags, flags & SPEECH_BOX_SIDE);                                \
        cols = ((s32)args[2] >> 8) & 0xFF;                                                                  \
        if (cols == 0)                                                                                      \
            cols = TEXT_WIDTH(lang_text_size(text, (u8 **)args[5])) & 0xFF;                                 \
                                                                                                            \
        if (SPEECH_BOX_BIG_FRAME(flags))                                                                    \
        {                                                                                                   \
            cols = ((cols + 2) / 3) * 3;                                                                    \
            if (cols & 1)                                                                                   \
                x += 4;                                                                                     \
        }                                                                                                   \
                                                                                                            \
        width = cols;                                                                                       \
        if (width == 0)                                                                                     \
        {                                                                                                   \
            cols = 2;                                                                                       \
            width = 2;                                                                                      \
        }                                                                                                   \
                                                                                                            \
        SPEECH_BOX_PLACE_X(x, tailX, cols, flags, tailMax);                                                 \
        if (x < 0)                                                                                          \
        {                                                                                                   \
            if (SPEECH_BOX_BIG_FRAME(flags))                                                                \
                x = tailX % 8;                                                                              \
            else                                                                                            \
                x = 0;                                                                                      \
        }                                                                                                   \
        else                                                                                                \
        {                                                                                                   \
            s32 right = cols << 3;                                                                          \
            s32 maxX;                                                                                       \
                                                                                                            \
            if (x + right + 32 > 240)                                                                       \
            {                                                                                               \
                right = 208 - right;                                                                        \
                                                                                                            \
                if (SPEECH_BOX_BIG_FRAME(flags))                                                            \
                    maxX = right + ((tailX % 8) - 8);                                                       \
                else                                                                                        \
                    maxX = right;                                                                           \
                                                                                                            \
                x = maxX;                                                                                   \
            }                                                                                               \
        }                                                                                                   \
                                                                                                            \
        boxLeft = x;                                                                                        \
        tailOfs = tailX - boxLeft;                                                                          \
        flags = (u16)(flags - SPEECH_BOX_BELOW);                                                            \
        TEXT_BOX_OPEN_WORD_FLAGS(text, (u8)args[0], (s16)boxLeft, (s16)y, width, rows, (u16)tailOfs, flags, \
                                 (u8)args[4], (u8 **)args[5]);                                              \
    }

#endif /* GUARD_TEXT_SPEECH_BOX_H */
