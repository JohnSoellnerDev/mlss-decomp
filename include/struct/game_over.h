#ifndef GUARD_STRUCT_GAME_OVER_H
#define GUARD_STRUCT_GAME_OVER_H

#include "global.h"
#include "struct/room.h"
#include "struct/task.h"

class GameOverDrawTask;
struct SaveData;
struct Sprite;
struct TextPrinter;

/* The Game Over screen: the first choice loads the save, the others go on in a room. */
class GameOver : public Task
{
public:
    u16 timer; /* fades */
    u8 filler1E[0x20 - 0x1E];
    void *canvasBuf;
    void *canvas; /* canvasBuf, aligned to 32 bytes */
    void *textDriver;
    TextPrinter *printer;
    GameOverDrawTask *drawTask;

    u8 hasSave    : 1;
    u8 showsParty : 1; /* the bros as they are, not as they were saved */
    u8 rest       : 6;

    u8 style;
    s8 cursor;
    u8 firstChoice; /* 1 without a save */
    u8 lastChoice;
    u8 otherFaces[4]; /* PartySpriteRec.otherFace of the bros in the save, then of those in the party */
    u8 filler3D[0x40 - 0x3D];
    SaveData *save; /* of the slot in use, or NULL */
    Sprite *cursorSprite;
    Sprite *broSprites[4]; /* like hud */
    Sprite *signs[4];

    GameOver(u8 prio, const char *tag, u8 style);
    ~GameOver();
    virtual void run();
};

/* GameOver.task.state */
enum GameOverState
{
    GAME_OVER_START,
    GAME_OVER_FADE_IN,
    GAME_OVER_CHOOSE,
    GAME_OVER_LOAD_SAVE, /* after a fade out */
    GAME_OVER_GO_ON
};

/* One choice of a Game Over screen (gGameOverChoices[style]). */
struct GameOverChoice
{
    RoomExit exit; /* where it goes on */
    u8 **text;     /* one per language */
};

extern GameOverChoice *gGameOverChoices[];

#endif /* GUARD_STRUCT_GAME_OVER_H */
