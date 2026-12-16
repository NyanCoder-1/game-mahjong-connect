
#include "music.h"

#include <SDL3/SDL.h>
#include <miniaudio.h>

#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* Compile implementations in this translation unit only. */
#define TSF_IMPLEMENTATION
#include <tsf.h>

#define TML_IMPLEMENTATION
#include <tml.h>

enum {
    MusicChannels = 2,
    MusicSampleRate = 44100,
    MusicMaxVoices = 256,
    MusicMaxRenderBlock = 1024,
    MusicMidiChannels = 16,
    MusicVolumeScale = 10000,
    MusicEventQueueSize = 32,
    MusicStopFlushFrames = 1024
};

struct MusicPlayer {
    tsf *synth;

    tml_message **tracks;
    size_t trackCount;
    tml_message *nextMessage;

    ma_device device;
    bool deviceInitialized;
    bool deviceStarted;

    uint32_t sampleRate;
    uint64_t framePosition;

    /* Audio thread only. */
    size_t currentTrack;
    bool endingTrack;
    int appliedResetGeneration;

    SDL_AtomicInt state;
    SDL_AtomicInt resetGeneration;
    SDL_AtomicInt volume;
    SDL_AtomicInt muted;
    SDL_AtomicInt publishedTrack;

    SDL_AtomicInt eventRead;
    SDL_AtomicInt eventWrite;
    size_t eventQueue[MusicEventQueueSize];

    MusicTrackEndCallback onTrackEnd;
    void *userdata;
};

/* ------------------------------------------------------------------------- */
/* Internal helpers                                                          */
/* ------------------------------------------------------------------------- */

static void musicAudioCallback(ma_device *device, void *output,
                               const void *input, ma_uint32 frameCount);

static void musicApplyChannelDefaults(MusicPlayer *player) {
    for (int channel = 0; channel < MusicMidiChannels; ++channel) {
        tsf_channel_set_sustain(player->synth, channel, 0);

        tsf_channel_midi_control(player->synth, channel, 121, 0);

        tsf_channel_set_pitchwheel(player->synth, channel, 8192);

        tsf_channel_set_presetindex(player->synth, channel, 0);
    }

    /* Restore General MIDI percussion channel. */
    tsf_channel_set_presetnumber(player->synth, 9, 0, 1);
}

static bool musicInitializeChannels(MusicPlayer *player) {
    for (int channel = 0; channel < MusicMidiChannels; ++channel) {
        if (!tsf_channel_set_presetindex(player->synth, channel, 0)) {
            return false;
        }
    }

    tsf_channel_set_presetnumber(player->synth, 9, 0, 1);

    return true;
}

static void musicResetPlayback(MusicPlayer *player) {
    /*
     * Stop voices with TinySoundFont's short release to avoid
     * clicks, then render the release into a discarded buffer.
     */
    for (int channel = 0; channel < MusicMidiChannels; ++channel) {
        tsf_channel_sounds_off_all(player->synth, channel);
    }

    float discarded[MusicStopFlushFrames * MusicChannels];

    tsf_render_float(player->synth, discarded, MusicStopFlushFrames, 0);

    musicApplyChannelDefaults(player);

    player->currentTrack = 0;
    player->nextMessage = player->tracks[0];
    player->framePosition = 0;
    player->endingTrack = false;

    SDL_SetAtomicInt(&player->publishedTrack, 0);
}

static uint64_t musicEventFrame(const MusicPlayer *player,
                                const tml_message *event) {
    return (uint64_t)event->time * player->sampleRate / 1000;
}

static void musicQueueTrackEnd(MusicPlayer *player, size_t trackIndex) {
    int write = SDL_GetAtomicInt(&player->eventWrite);
    int read = SDL_GetAtomicInt(&player->eventRead);

    int next = (write + 1) % MusicEventQueueSize;

    /* Don't block the real-time audio thread if the queue is full. */
    if (next == read) {
        return;
    }

    player->eventQueue[write] = trackIndex;

    SDL_SetAtomicInt(&player->eventWrite, next);
}

static void musicDispatchEvent(MusicPlayer *player, const tml_message *event) {
    tsf *synth = player->synth;
    int channel = event->channel;

    switch (event->type) {
    case TML_NOTE_ON: {
        unsigned int velocity = (unsigned char)event->velocity;
        int key = (unsigned char)event->key;

        if (velocity == 0) {
            tsf_channel_note_off(synth, channel, key);
        } else {
            float normalized = (float)velocity / 127.0f;
            float curved = normalized * normalized * normalized;

            tsf_channel_note_on(synth, channel, key, curved);
        }
        break;
    }

    case TML_NOTE_OFF:
        tsf_channel_note_off(synth, channel, (unsigned char)event->key);
        break;

    case TML_CONTROL_CHANGE:
        tsf_channel_midi_control(synth, channel, (unsigned char)event->control,
                                 (unsigned char)event->control_value);
        break;

    case TML_PROGRAM_CHANGE:
        tsf_channel_set_presetnumber(
            synth, channel, (unsigned char)event->program, channel == 9);
        break;

    case TML_PITCH_BEND:
        tsf_channel_set_pitchwheel(synth, channel, event->pitch_bend);
        break;

    case TML_CHANNEL_PRESSURE:
    case TML_KEY_PRESSURE:
    case TML_SET_TEMPO:
    default:
        /*
         * TinyMidiLoader has already converted event times to
         * milliseconds, including tempo changes.
         */
        break;
    }
}

static void musicAdvanceTrack(MusicPlayer *player) {
    unsigned int completed = player->currentTrack;

    musicQueueTrackEnd(player, completed);

    ++player->currentTrack;

    if (player->currentTrack >= player->trackCount) {
        player->currentTrack = 0;
    }

    musicApplyChannelDefaults(player);

    player->nextMessage = player->tracks[player->currentTrack];
    player->framePosition = 0;
    player->endingTrack = false;

    SDL_SetAtomicInt(&player->publishedTrack, (int)player->currentTrack);
}

static float musicGetOutputGain(MusicPlayer *player) {
    if (SDL_GetAtomicInt(&player->muted)) {
        return 0.0f;
    }

    return (float)SDL_GetAtomicInt(&player->volume) / (float)MusicVolumeScale;
}

static void musicRenderBlock(MusicPlayer *player, float *output,
                             ma_uint32 frames, float gain) {
    tsf_render_float(player->synth, output, (int)frames, 0);

    size_t sampleCount = (size_t)frames * MusicChannels;

    for (size_t i = 0; i < sampleCount; ++i) {
        output[i] *= gain;
    }
}

/* ------------------------------------------------------------------------- */
/* Public API                                                                */
/* ------------------------------------------------------------------------- */

static MusicPlayer *
musicCreateInternal(const char *soundfontPath, const MusicData *soundfontMemory,
                    const char *const midiPaths[], const MusicData midiMemory[],
                    size_t trackCount, MusicTrackEndCallback onTrackEnd,
                    void *userdata) {
    bool soundfontFromMemory = soundfontMemory != NULL;
    bool midiFromMemory = midiMemory != NULL;

    if ((!soundfontPath && !soundfontFromMemory) ||
        (!midiPaths && !midiFromMemory) || trackCount == 0 ||
        trackCount > (size_t)INT_MAX) {
        return NULL;
    }

    if (soundfontFromMemory &&
        (!soundfontMemory->data || soundfontMemory->size == 0 ||
         soundfontMemory->size > (size_t)INT_MAX)) {
        return NULL;
    }

    MusicPlayer *player = calloc(1, sizeof(*player));
    if (!player) {
        return NULL;
    }

    player->trackCount = trackCount;
    player->onTrackEnd = onTrackEnd;
    player->userdata = userdata;

    player->tracks = calloc(trackCount, sizeof(*player->tracks));
    if (!player->tracks) {
        goto fail;
    }

    /* Load every MIDI file. */
    for (size_t i = 0; i < trackCount; ++i) {
        if (midiFromMemory) {
            if (!midiMemory[i].data || midiMemory[i].size == 0 ||
                midiMemory[i].size > (size_t)INT_MAX) {
                goto fail;
            }

            player->tracks[i] =
                tml_load_memory(midiMemory[i].data, (int)midiMemory[i].size);
        } else {
            if (!midiPaths[i]) {
                goto fail;
            }

            player->tracks[i] = tml_load_filename(midiPaths[i]);
        }

        if (!player->tracks[i]) {
            if (midiFromMemory)
                SDL_LogError(SDL_LOG_CATEGORY_AUDIO,
                             "Failed to load MIDI track %zu", i);
            else
                SDL_LogError(SDL_LOG_CATEGORY_AUDIO, "Failed to load MIDI: %s",
                             midiPaths[i]);
            goto fail;
        }
    }

    player->nextMessage = player->tracks[0];

    /* Load SoundFont. */
    player->synth =
        soundfontFromMemory
            ? tsf_load_memory(soundfontMemory->data, (int)soundfontMemory->size)
            : tsf_load_filename(soundfontPath);
    if (!player->synth) {
        SDL_LogError(SDL_LOG_CATEGORY_AUDIO, "Failed to load SoundFont: %s",
                     soundfontPath);
        goto fail;
    }

    if (!tsf_set_max_voices(player->synth, MusicMaxVoices)) {
        goto fail;
    }

    /* Configure miniaudio. */
    ma_device_config deviceConfig =
        ma_device_config_init(ma_device_type_playback);

    deviceConfig.playback.format = ma_format_f32;
    deviceConfig.playback.channels = MusicChannels;
    deviceConfig.sampleRate = MusicSampleRate;
    deviceConfig.dataCallback = musicAudioCallback;
    deviceConfig.pUserData = player;

    if (ma_device_init(NULL, &deviceConfig, &player->device) != MA_SUCCESS) {
        SDL_LogError(SDL_LOG_CATEGORY_AUDIO,
                     "Failed to initialize audio device");
        goto fail;
    }

    player->deviceInitialized = true;
    player->sampleRate = player->device.sampleRate;

    tsf_set_output(player->synth, TSF_STEREO_INTERLEAVED,
                   (int)player->sampleRate, 0.0f);

    tsf_set_volume(player->synth, 0.8f);

    if (!musicInitializeChannels(player)) {
        goto fail;
    }

    player->nextMessage = player->tracks[0];

    SDL_SetAtomicInt(&player->state, MUSIC_PAUSED);
    SDL_SetAtomicInt(&player->volume, MusicVolumeScale);
    SDL_SetAtomicInt(&player->muted, 0);
    SDL_SetAtomicInt(&player->publishedTrack, 0);
    SDL_SetAtomicInt(&player->resetGeneration, 0);

    return player;

fail:
    musicDestroy(player);
    return NULL;
}

MusicPlayer *musicCreate(const char *soundfontPath,
                         const char *const midiPaths[], size_t trackCount,
                         MusicTrackEndCallback onTrackEnd, void *userdata) {
    return musicCreateInternal(soundfontPath, NULL, midiPaths, NULL, trackCount,
                               onTrackEnd, userdata);
}

MusicPlayer *musicCreateFromMemory(MusicData soundfont,
                                   const MusicData midiTracks[],
                                   size_t trackCount,
                                   MusicTrackEndCallback onTrackEnd,
                                   void *userdata) {
    return musicCreateInternal(NULL, &soundfont, NULL, midiTracks, trackCount,
                               onTrackEnd, userdata);
}

bool musicPlay(MusicPlayer *player) {
    if (!player) {
        return false;
    }

    if (!player->deviceStarted) {
        if (ma_device_start(&player->device) != MA_SUCCESS) {
            SDL_LogError(SDL_LOG_CATEGORY_AUDIO,
                         "Failed to start audio device");
            return false;
        }

        player->deviceStarted = true;
    }

    SDL_SetAtomicInt(&player->state, MUSIC_PLAYING);

    return true;
}

void musicPause(MusicPlayer *player) {
    if (player) {
        SDL_SetAtomicInt(&player->state, MUSIC_PAUSED);
    }
}

void musicStop(MusicPlayer *player) {
    if (!player) {
        return;
    }

    SDL_SetAtomicInt(&player->state, MUSIC_STOPPED);

    /*
     * The audio thread notices this generation change and resets
     * the synthesizer and playlist. This also handles Stop followed
     * immediately by Play.
     */
    SDL_AddAtomicInt(&player->resetGeneration, 1);
}

void musicSetVolume(MusicPlayer *player, float volume) {
    if (!player) {
        return;
    }

    if (!(volume >= 0.0f)) {
        volume = 0.0f;
    }

    if (volume > 1.0f) {
        volume = 1.0f;
    }

    SDL_SetAtomicInt(&player->volume, (int)(volume * MusicVolumeScale + 0.5f));
}

float musicGetVolume(const MusicPlayer *player) {
    if (!player) {
        return 0.0f;
    }

    return (float)SDL_GetAtomicInt((SDL_AtomicInt *)&player->volume) /
           (float)MusicVolumeScale;
}

void musicSetMuted(MusicPlayer *player, bool muted) {
    if (player) {
        SDL_SetAtomicInt(&player->muted, muted ? 1 : 0);
    }
}

void musicToggleMute(MusicPlayer *player) {
    if (!player) {
        return;
    }

    int oldValue = SDL_GetAtomicInt(&player->muted);

    while (!SDL_CompareAndSwapAtomicInt(&player->muted, oldValue, !oldValue)) {
        oldValue = SDL_GetAtomicInt(&player->muted);
    }
}

bool musicIsMuted(const MusicPlayer *player) {
    if (!player) {
        return false;
    }

    return SDL_GetAtomicInt((SDL_AtomicInt *)&player->muted) != 0;
}

MusicState musicGetState(const MusicPlayer *player) {
    if (!player) {
        return MUSIC_STOPPED;
    }

    return (MusicState)SDL_GetAtomicInt((SDL_AtomicInt *)&player->state);
}

size_t musicGetCurrentTrack(const MusicPlayer *player) {
    if (!player) {
        return 0;
    }

    return (size_t)SDL_GetAtomicInt((SDL_AtomicInt *)&player->publishedTrack);
}

/* ------------------------------------------------------------------------- */
/* Audio callback                                                            */
/* ------------------------------------------------------------------------- */

static void musicAudioCallback(ma_device *device, void *output,
                               const void *input, ma_uint32 frameCount) {
    MusicPlayer *player = device->pUserData;
    float *out = output;

    (void)input;

    /*
     * Apply pending Stop commands. This is the only place where
     * the synthesizer and its playback position are reset.
     */
    int generation = SDL_GetAtomicInt(&player->resetGeneration);

    if (generation != player->appliedResetGeneration) {
        musicResetPlayback(player);
        player->appliedResetGeneration = generation;
    }

    if (SDL_GetAtomicInt(&player->state) != MUSIC_PLAYING) {
        memset(out, 0, (size_t)frameCount * MusicChannels * sizeof(float));
        return;
    }

    float gain = musicGetOutputGain(player);
    ma_uint32 remaining = frameCount;

    while (remaining > 0) {
        /*
         * Handle commands that arrived during this audio callback.
         */
        generation = SDL_GetAtomicInt(&player->resetGeneration);

        if (generation != player->appliedResetGeneration) {
            musicResetPlayback(player);
            player->appliedResetGeneration = generation;
            gain = musicGetOutputGain(player);
        }

        if (SDL_GetAtomicInt(&player->state) != MUSIC_PLAYING) {
            memset(out, 0, (size_t)remaining * MusicChannels * sizeof(float));
            return;
        }

        /*
         * Dispatch all MIDI events due at the current sample position.
         */
        while (player->nextMessage &&
               musicEventFrame(player, player->nextMessage) <=
                   player->framePosition) {

            musicDispatchEvent(player, player->nextMessage);
            player->nextMessage = player->nextMessage->next;
        }

        /*
         * End of MIDI events: release all remaining notes and
         * wait for their SoundFont envelopes to finish.
         */
        if (!player->nextMessage && !player->endingTrack) {
            tsf_note_off_all(player->synth);
            player->endingTrack = true;
        }

        /*
         * Current song is completely finished.
         * Select the next song and continue within this callback.
         */
        if (player->endingTrack && tsf_active_voice_count(player->synth) == 0) {

            musicAdvanceTrack(player);
            continue;
        }

        ma_uint32 block = remaining;

        if (block > MusicMaxRenderBlock) {
            block = MusicMaxRenderBlock;
        }

        /* Do not render across the next MIDI event. */
        if (player->nextMessage) {
            uint64_t untilEvent = musicEventFrame(player, player->nextMessage) -
                                  player->framePosition;

            if (untilEvent < block) {
                block = (ma_uint32)untilEvent;
            }
        }

        if (block == 0) {
            continue;
        }

        musicRenderBlock(player, out, block, gain);

        out += block * MusicChannels;
        remaining -= block;
        player->framePosition += block;
    }
}

/* ------------------------------------------------------------------------- */
/* Main-thread update / cleanup                                              */
/* ------------------------------------------------------------------------- */

void musicUpdate(MusicPlayer *player) {
    if (!player) {
        return;
    }

    int read = SDL_GetAtomicInt(&player->eventRead);

    while (read != SDL_GetAtomicInt(&player->eventWrite)) {
        unsigned int endedTrack = player->eventQueue[read];

        read = (read + 1) % MusicEventQueueSize;
        SDL_SetAtomicInt(&player->eventRead, read);

        if (player->onTrackEnd) {
            player->onTrackEnd(player->userdata, endedTrack);
        }
    }
}

void musicDestroy(MusicPlayer *player) {
    if (player == NULL) {
        return;
    }

    if (player->deviceInitialized) {
        if (player->deviceStarted) {
            ma_device_stop(&player->device);
        }

        ma_device_uninit(&player->device);
    }

    if (player->synth) {
        tsf_close(player->synth);
    }

    if (player->tracks) {
        for (size_t i = 0; i < player->trackCount; ++i)
            if (player->tracks[i])
                tml_free(player->tracks[i]);
    }
    free(player->tracks);

    free(player);
}
