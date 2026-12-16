#ifndef MUSIC_H
#define MUSIC_H

#include <stdbool.h>
#include <stddef.h>

typedef struct MusicPlayer MusicPlayer;

typedef struct MusicData {
    const void *data;
    size_t size;
} MusicData;

typedef enum MusicState {
    MUSIC_STOPPED,
    MUSIC_PAUSED,
    MUSIC_PLAYING
} MusicState;

typedef void (*MusicTrackEndCallback)(void *userdata, size_t trackIndex);

MusicPlayer *musicCreate(const char *soundfontPath,
                         const char *const midiPaths[], size_t trackCount,
                         MusicTrackEndCallback onTrackEnd, void *userdata);

MusicPlayer *musicCreateFromMemory(MusicData soundfont,
                                   const MusicData midiTracks[],
                                   size_t trackCount,
                                   MusicTrackEndCallback onTrackEnd,
                                   void *userdata);

bool musicPlay(MusicPlayer *player);
void musicPause(MusicPlayer *player);
void musicStop(MusicPlayer *player);

void musicSetVolume(MusicPlayer *player, float volume);
float musicGetVolume(const MusicPlayer *player);

void musicSetMuted(MusicPlayer *player, bool muted);
void musicToggleMute(MusicPlayer *player);
bool musicIsMuted(const MusicPlayer *player);

MusicState musicGetState(const MusicPlayer *player);
size_t musicGetCurrentTrack(const MusicPlayer *player);

void musicUpdate(MusicPlayer *player);
void musicDestroy(MusicPlayer *player);

#endif