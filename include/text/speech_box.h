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

#endif /* GUARD_TEXT_SPEECH_BOX_H */
