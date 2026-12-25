#ifndef GUARD_FIELD_ROOM_BUILD_H
#define GUARD_FIELD_ROOM_BUILD_H

#include "global.h"
#include "struct/stack_arg.h"

struct FieldObj;
struct Room;

/* What comes out of a block or the ground: 1 to 15 is also one more than the animation of the popup. */
enum DropKind
{
    DROP_NOTHING,
    DROP_COIN,
    DROP_COINS,
    DROP_MANY_COINS,

    DROP_MUSHROOM, /* from here on something with a name, see room_build_item_message */
    DROP_NUTS,
    DROP_SYRUP,
    DROP_1UP_MUSHROOM,
    DROP_GOLDEN_MUSHROOM,
    DROP_HERB,
    DROP_RED_PEPPER,
    DROP_GREEN_PEPPER,
    DROP_BEAN /* 12 to 15: the four beans */
};

/* The result of drop_roll */
#define DROP_KIND(drop)  ((drop) & 0xF)
#define DROP_GIVEN       0x10 /* there is something */
#define DROP_COUNT(drop) (((drop) >> 5) & 0x7F)

#define SPRITE_POPUPS 0x8009

void room_write_save(struct Room *room);
u32 room_find_bean_spot(struct Room *room, struct FieldObj *entry);
void room_show_popup(struct Room *room, s32 x, s32 y, s32 z, s32 h, s32 drop, BoolArg unused, BoolArg sound);
void room_build_item_message(struct Room *room, u32 unused, u32 kind, u32 id, u32 flag);
void room_load_palettes(struct Room *room, u16 id);
void room_create_sprites(struct Room *room, u16 def);

void room_build_entries(struct Room *room, u32 def);
void room_build_blocks(struct Room *room);

#endif /* GUARD_FIELD_ROOM_BUILD_H */
