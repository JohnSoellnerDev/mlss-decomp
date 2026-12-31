#ifndef GUARD_SYSTEM_SAVE_H
#define GUARD_SYSTEM_SAVE_H

#include "global.h"

struct ScoreRecord;

u8 *area_name(u16 idx);
u8 *room_area_name(u16 entry);
void party_free(void);
void party_load(void);
bool save_init(void);
bool save_slot_write_at_once(u32 mode, u8 songs, u8 *out);

/* What save_slot_update does with the current slot */
enum SaveSlotUpdate
{
    SAVE_SLOT_STORE, /* fills it with the game */
    SAVE_SLOT_ERASE,
    SAVE_SLOT_REFRESH /* only its header and checksum, after it was copied */
};

void save_slot_update(u32 mode);
u16 save_slot_write_blocks(u16 firstBlock, u16 sizeBytes);
void save_image_format(void);
u16 save_image_write_blocks(u16 firstBlock, u16 sizeBytes);
bool save_options_write(void);
bool save_record_write(struct ScoreRecord *record, u8 keepSound);

bool eeprom_fill(u32 mode, u8 fill);
void eeprom_write_end(void *buf, u16 offset);
u16 eeprom_clear_block(u32 unused0, u32 unused1, u16 block);
bool eeprom_read_all(void *buf);
bool eeprom_write_all(void *buf);

struct ScoreRecord *save_record_get(void);
bool save_slot_in_use(void);

void music_resume_players(u8 slotMask, u8 *songs, u8 volume);
u8 music_stop_players(u8 *songs);
u32 music_fade_out_players(u8 *savedSongs, u32 frames);

u32 byte_sum(const void *data, u16 len);

#endif /* GUARD_SYSTEM_SAVE_H */
