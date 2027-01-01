/* The players of Mario Bros.'s songs (sound driver: m4a.c). Every sound effect has the player that the song table
 * names, so that up to 17 effects can play next to the music. */

#include "mario_bros/m4a.h"

static struct MusicTrack sEffect0Tracks[1];
static struct MusicTrack sEffect1Tracks[1];
static struct MusicTrack sEffect2Tracks[1];
static struct MusicTrack sEffect3Tracks[1];
static struct MusicTrack sEffect4Tracks[1];
static struct MusicTrack sEffect5Tracks[1];
static struct MusicTrack sEffect6Tracks[1];
static struct MusicTrack sEffect7Tracks[1];
static struct MusicTrack sEffect8Tracks[1];
static struct MusicTrack sEffect9Tracks[6];
static struct MusicTrack sEffect10Tracks[1];
static struct MusicTrack sEffect11Tracks[1];
static struct MusicTrack sEffect12Tracks[1];
static struct MusicTrack sEffect13Tracks[1];
static struct MusicTrack sEffect14Tracks[1];
static struct MusicTrack sEffect15Tracks[1];
static struct MusicTrack sEffect16Tracks[1];
static struct MusicTrack sMusicTracks[6];
static struct MusicTrack sJingleTracks[8];

struct MusicPlayer gMPlayEffect0;
struct MusicPlayer gMPlayEffect1;
struct MusicPlayer gMPlayEffect2;
struct MusicPlayer gMPlayEffect3;
struct MusicPlayer gMPlayEffect4;
struct MusicPlayer gMPlayEffect5;
struct MusicPlayer gMPlayEffect6;
struct MusicPlayer gMPlayEffect7;
struct MusicPlayer gMPlayEffect8;
struct MusicPlayer gMPlayEffect9;
struct MusicPlayer gMPlayEffect10;
struct MusicPlayer gMPlayEffect11;
struct MusicPlayer gMPlayEffect12;
struct MusicPlayer gMPlayEffect13;
struct MusicPlayer gMPlayEffect14;
struct MusicPlayer gMPlayEffect15;
struct MusicPlayer gMPlayEffect16;
struct MusicPlayer gMPlayMusic;
struct MusicPlayer gMPlayJingle;

const struct MusicPlayerEntry gMPlayTable[] = {
    { &gMPlayEffect0, sEffect0Tracks, 1, 0 },
    { &gMPlayEffect1, sEffect1Tracks, 1, 0 },
    { &gMPlayEffect2, sEffect2Tracks, 1, 0 },
    { &gMPlayEffect3, sEffect3Tracks, 1, 0 },
    { &gMPlayEffect4, sEffect4Tracks, 1, 0 },
    { &gMPlayEffect5, sEffect5Tracks, 1, 0 },
    { &gMPlayEffect6, sEffect6Tracks, 1, 0 },
    { &gMPlayEffect7, sEffect7Tracks, 1, 0 },
    { &gMPlayEffect8, sEffect8Tracks, 1, 0 },
    { &gMPlayEffect9, sEffect9Tracks, 6, 0 },
    { &gMPlayEffect10, sEffect10Tracks, 1, 0 },
    { &gMPlayEffect11, sEffect11Tracks, 1, 0 },
    { &gMPlayEffect12, sEffect12Tracks, 1, 0 },
    { &gMPlayEffect13, sEffect13Tracks, 1, 0 },
    { &gMPlayEffect14, sEffect14Tracks, 1, 0 },
    { &gMPlayEffect15, sEffect15Tracks, 1, 0 },
    { &gMPlayEffect16, sEffect16Tracks, 1, 0 },
    { NULL, NULL, 0, 0 },
    { NULL, NULL, 0, 0 },
    { NULL, NULL, 0, 0 },
    { NULL, NULL, 0, 0 },
    { NULL, NULL, 0, 0 },
    { NULL, NULL, 0, 0 },
    { NULL, NULL, 0, 0 },
    { NULL, NULL, 0, 0 },
    { NULL, NULL, 0, 0 },
    { NULL, NULL, 0, 0 },
    { NULL, NULL, 0, 0 },
    { NULL, NULL, 0, 0 },
    { NULL, NULL, 0, 0 },
    { &gMPlayMusic, sMusicTracks, 6, 0 },
    { &gMPlayJingle, sJingleTracks, 8, 0 },
};
