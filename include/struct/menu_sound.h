#ifndef GUARD_STRUCT_MENU_SOUND_H
#define GUARD_STRUCT_MENU_SOUND_H

/* The sounds of the menus (play_sound) */
enum MenuSound
{
    SE_MENU_REFUSE = 0x47,
    SE_CHOICE_MOVE = 0x4E, /* in a text box */
    SE_MENU_MOVE = 0x5F,
    SE_MENU_CONFIRM = 0x60,
    SE_MENU_BACK = 0x61,
    SE_MENU_PICK = 0x77,
    SE_KEY_BLOCKED = 0x15F /* the buzzer for a button that does nothing now */
};

#endif // GUARD_STRUCT_MENU_SOUND_H
