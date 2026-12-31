#ifndef GUARD_FIELD_BROS_BROS_H
#define GUARD_FIELD_BROS_BROS_H

#include "global.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bro_class.h"
#include "field/bros/bros_pair_move.h"
#include "field/bros/bros_walk.h"
#include "field/field_map_anim.h"
#include "field/obj.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "gfx/sprite.h"
#include "struct/map_units.h"
#include "system/sound.h"
#include "struct/bro_action.h"
#include "struct/bro_button.h"
#include "struct/bro_sprite.h"
#include "struct/field_obj.h"
#include "struct/room.h"
#include "struct/sprite.h"

/* What the techniques of the two bros have in common. */

/* The gravity of a bro who jumps over to the other one; half of it under water */
#define BRO_JUMP_GRAVITY FIXED(0.93)

/* How long the hand is charged until it can be used */
#define HAND_CHARGE_FRAMES 60

/* From frame `frame` of the charging on the glow at the hand has animation `anim`. */
struct GlowStep
{
    u16 frame;
    u16 anim;
};

/* The same, and the one in front fidgets faster. */
struct ComboGlowStep
{
    u16 frame;
    u16 anim;
    u16 frontAnimSpeed;
} __attribute__((packed, aligned(2)));

/* The further animations of the glow */
enum GlowAnim
{
    GLOW_THROWN = 5,
    GLOW_OUT = 6,
    GLOW_DASH = 7
};

/* How far above the one who carries him the one behind is in the high jump */
#define CARRY_HEIGHT PIXELS(28)

extern s16 gDirVectors[];
extern const u8 gDpadHeadingTable[];
extern const u8 gButtonIconTiles[];
extern const u8 gButtonIconSizes[];
extern const s16 gTileCodeOffsets[];

#endif /* GUARD_FIELD_BROS_BROS_H */
