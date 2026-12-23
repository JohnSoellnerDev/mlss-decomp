#ifndef GUARD_STRUCT_MENU_SOUND_H
#define GUARD_STRUCT_MENU_SOUND_H

/* The sounds of the menus (play_sound) */
enum MenuSound
{
    /* voices when the menu turns from one bro to the other */
    SE_MARIO_MISSES_LUIGI = 3,
    SE_MARIO_HERE = 6,
    SE_LUIGI_MISSES_MARIO = 0x15,
    SE_LUIGI_HERE = 0x19,
    SE_MENU_REFUSE = 0x47,
    SE_CHOICE_MOVE = 0x4E, /* in a text box */
    SE_MENU_INVALID = 0x50, /* what was chosen has no effect */
    SE_MENU_MOVE = 0x5F,
    SE_MENU_CONFIRM = 0x60,
    SE_MENU_BACK = 0x61,
    SE_MENU_OPEN = 0x64,
    SE_ITEM_USED = 0x67, /* or a gear put on */
    SE_MENU_PICK = 0x77,
    SE_KEY_BLOCKED = 0x15F /* the buzzer for a button that does nothing now */
};

#endif /* GUARD_STRUCT_MENU_SOUND_H */
