#ifndef GUARD_BATTLE_SHADOW_SPRITE_H
#define GUARD_BATTLE_SHADOW_SPRITE_H

#include "global.h"
#include "struct/sprite.h"

/* An animated picture with a shadow below it. */
class ShadowSprite
{
public:
    struct ShadowSprite *prev;
    struct ShadowSprite *next;
    struct Sprite *sprite;
    struct Sprite *shadow;

    const u8 *frames;      /* per frame: the record within the mode, bit 7 mirrors it */
    const u8 *recordBases; /* first record of each mode */
    void *script;          /* never set */
    s8 mode;
    s8 shownMode; /* the mode and frame the sprite shows */
    u16 framePos; /* 8.8 */
    u16 shownFramePos;
    u8 running;  /* the script */
    u8 standing; /* it shows mode 0 */
    u8 baseDepth;
    u8 filler25[0x28 - 0x25];

    s32 x; /* 24.8 */
    s32 y;
    s32 z;
    s32 height; /* the sprite's offset from its shadow */

    SpriteCallback callback; /* given to the records it loads */
    s32 callbackArg;

    ShadowSprite();
    ShadowSprite(u32 bank, u32 index, u32 with_size, u32 anim, u32 prio);
    virtual ~ShadowSprite();
    virtual u32 update_virtual();
    void clear();
    void create_sprite(u32 bank, u32 index, u32 with_size, u32 anim, u32 prio);
    void create_shadow(u32 bank, u32 index, u32 withSize, u32 recordId, u32 flags);
    void release_sprite();
    void release_shadow();
    void set_record_bases(const u8 *recordBases);
    void set_frames(const u8 *frames);
    void set_frame(u32 value);
    void set_frame_pos(u16 value);
    u32 get_frame();
    u16 get_frame_pos();
    void set_pos(u32 x, u32 y, u32 z);
    void get_pos(u32 *out);
    u32 get_x();
    u32 get_y();
    u32 get_z();
    u32 get_screen_y();
    void set_mode(u8 value);
    void set_callback(SpriteCallback callback, s32 callbackArg);
    u8 get_mode();
    u32 update();
    void update_shadow();
    bool is_idle();
    void update_frame();
    void place(s32 off_x, s32 off_y);
};

/* The shadow sprites that are updated and drawn together */
class ShadowSpriteList
{
public:
    struct ShadowSprite *head;
    struct ShadowSprite *tail;
    u32 count;

    ShadowSpriteList();
    virtual ~ShadowSpriteList();
    void append(struct ShadowSprite *node);
    void remove(struct ShadowSprite *node);
    void clear();
    u32 contains(struct ShadowSprite *node);
    struct ShadowSprite *first();
    struct ShadowSprite *last();
    u32 size();
    void update_all();
};

#endif /* GUARD_BATTLE_SHADOW_SPRITE_H */
