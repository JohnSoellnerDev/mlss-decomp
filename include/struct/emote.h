#ifndef GUARD_STRUCT_EMOTE_H
#define GUARD_STRUCT_EMOTE_H

#include "global.h"
#include "struct/sprite.h"

#define SPRITE_EMOTES 0x8004

/* The animations of SPRITE_EMOTES: what is shown in a bubble over somebody's head; gEmoteDurations has their
 * usual times */
enum EmoteKind
{
    EMOTE_ALERT,    /* ! */
    EMOTE_QUESTION, /* ? */
    EMOTE_HEART,
    EMOTE_THINKING, /* three dots */
    EMOTE_SWEAT,
    EMOTE_IDEA /* a light bulb */
};

/* One such bubble (Emotes::show, Emotes::place) */
struct Emote
{
    Sprite *sprite;
    u16 baseX; /* screen position the script asked for */
    u16 baseY;
    u16 offsetX; /* added to it: the followed object's position, or 0 */
    u16 offsetY;
    u8 object;   /* the slot object (0-11) the sprite follows while `follow` is set */
    u8 lifetime; /* frames left, 0: until cleared */
    u8 follow;
    u8 inUse;
};

#define EMOTE_COUNT 4

#define EMOTE_USUAL_TIME 0xFF /* emote commands: for gEmoteDurations frames */
#define NO_EMOTE         0xFF /* Emotes::show: all are in use */
#define NO_EMOTE_OBJECT  0xFF /* Emote.object of a free one */

/* The bubbles of a scene */
class Emotes
{
public:
    Emote *entries; /* EMOTE_COUNT of them */

    Emotes();
    ~Emotes();
    u8 show(u8 objIndex, u8 record, u8 follow, s16 x, s16 y, u8 lifetime);
    void hide(u8 index);
    bool countdown(u8 index);
    void place(u8 index);
};

/* The bubbles of a battle */
class BattleEmotes
{
public:
    Emote *entries; /* EMOTE_COUNT of them */

    BattleEmotes();
    ~BattleEmotes();
    u8 show(u8 objIndex, u8 record, u8 follow, s16 baseX, s16 baseY, u8 lifetime);
    void hide(u8 idx);
    bool countdown(u8 idx);
    void place(u8 idx);
};

#endif /* GUARD_STRUCT_EMOTE_H */
