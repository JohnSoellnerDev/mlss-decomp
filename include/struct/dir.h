#ifndef GUARD_STRUCT_DIR_H
#define GUARD_STRUCT_DIR_H

/* FieldObj.dir, clockwise; the map is seen from the south, so down is towards the player. */
enum Dir8
{
    DIR8_UP,
    DIR8_UP_RIGHT,
    DIR8_RIGHT,
    DIR8_DOWN_RIGHT,
    DIR8_DOWN,
    DIR8_DOWN_LEFT,
    DIR8_LEFT,
    DIR8_UP_LEFT
};

/* The four sides that the sprites have pictures for: dir / 2 */
enum Dir4
{
    DIR4_UP,
    DIR4_RIGHT,
    DIR4_DOWN,
    DIR4_LEFT
};

/* vector_angle turned into one of the eight directions (0-7, clockwise from up) is (angle + 0x1000) >> 13, and
 * into a heading, 256ths of a turn, (angle + 16) >> 8. A zero vector has no direction (-1) and no heading. */
#define NO_HEADING 0xFF

#endif /* GUARD_STRUCT_DIR_H */
