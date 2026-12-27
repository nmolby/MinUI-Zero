#ifndef TREK_SOUND_H
#define TREK_SOUND_H

// Star Trek UI assets use stereo, 48 kHz, signed 16-bit PCM. SDL converts the
// hardware output as needed. Audio failure must never prevent menu navigation.
typedef enum {
	TREK_SOUND_BOOT,
	TREK_SOUND_MOVE,
	TREK_SOUND_OPEN,
	TREK_SOUND_BACK,
	TREK_SOUND_SCAN,
} TrekSoundCue;

typedef struct {
	SDL_AudioDeviceID device;
	Uint32 usedAt;
	Uint32 failedAt;
	int deviceFailed;
	struct { Uint8* data; Uint32 length; int checked; } clips[5];
} TrekSoundState;

#ifdef TREK_EMBEDDED
#ifdef TREK_SOUND_IMPL
TrekSoundState trekSound;
#else
extern TrekSoundState trekSound;
#endif
#else
static TrekSoundState trekSound;
#endif

static inline void TrekSound_close(void) {
	if (!trekSound.device) return;
	SDL_CloseAudioDevice(trekSound.device);
	trekSound.device = 0;
}

static inline void TrekSound_idle(void) {
	if (!trekSound.device) return;
	Uint32 now = SDL_GetTicks();
	if (SDL_GetQueuedAudioSize(trekSound.device)) trekSound.usedAt = now;
	else if (now - trekSound.usedAt > 1000) TrekSound_close();
}

static inline void TrekSound_quit(void) {
	TrekSound_close();
	for (size_t i = 0; i < sizeof(trekSound.clips) / sizeof(trekSound.clips[0]); i++) {
		if (trekSound.clips[i].data) SDL_FreeWAV(trekSound.clips[i].data);
	}
}

static inline void TrekSound_play(const char* artDir, TrekSoundCue cue) {
	if (trekSound.deviceFailed && SDL_GetTicks() - trekSound.failedAt < 1000) return;
	if (cue == TREK_SOUND_MOVE && trekSound.device && SDL_GetQueuedAudioSize(trekSound.device)) return;

	static const char* names[] = {"boot", "move", "open", "back", "scan"};
	if (!trekSound.clips[cue].checked) {
		char path[MAX_PATH];
		SDL_AudioSpec clip;
		trekSound.clips[cue].checked = 1;
		int length = snprintf(path, sizeof(path), "%s/sound/%s.wav", artDir, names[cue]);
		if (length < 0 || length >= (int)sizeof(path) ||
			!SDL_LoadWAV(path, &clip, &trekSound.clips[cue].data, &trekSound.clips[cue].length)) return;
		if (clip.freq != 48000 || clip.channels != 2 || clip.format != AUDIO_S16LSB) {
			SDL_FreeWAV(trekSound.clips[cue].data);
			trekSound.clips[cue].data = NULL;
		}
	}
	if (!trekSound.clips[cue].data) return;

	if (!trekSound.device) {
		SDL_AudioSpec spec = {.freq = 48000, .format = AUDIO_S16LSB, .channels = 2, .samples = 512};
		if ((SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO) || SDL_InitSubSystem(SDL_INIT_AUDIO) == 0)
			trekSound.device = SDL_OpenAudioDevice(NULL, 0, &spec, NULL, 0);
		if (!trekSound.device) {
			if (!trekSound.deviceFailed) fprintf(stderr, "Star Trek audio unavailable: %s\n", SDL_GetError());
			trekSound.deviceFailed = 1;
			trekSound.failedAt = SDL_GetTicks();
			return;
		}
		trekSound.deviceFailed = 0;
#ifndef TREK_MAC_PREVIEW
		// Opening the H700 PCM can reset the codec gain. Restore the user's level.
		if (!getenv("ZERO_H700_BASEOS")) SetVolume(GetVolume());
#endif
	}
	const Uint8* samples = trekSound.clips[cue].data;
	Uint32 length = trekSound.clips[cue].length;
	Uint8* adjusted = NULL;
#ifndef TREK_MAC_PREVIEW
	// BaseOS locks its default ALSA route at a fixed codec gain while PCM is open.
	// Apply the saved UI level to the cue before handing it to that route.
	if (getenv("ZERO_H700_BASEOS") && GetVolume() < 20) {
		adjusted = SDL_calloc(1, length);
		if (!adjusted) return;
		SDL_MixAudioFormat(adjusted, samples, AUDIO_S16LSB, length, GetVolume() * SDL_MIX_MAXVOLUME / 20);
		samples = adjusted;
	}
#endif
	SDL_ClearQueuedAudio(trekSound.device);
	int queued = SDL_QueueAudio(trekSound.device, samples, length);
	SDL_free(adjusted);
	if (queued < 0) {
		fprintf(stderr, "Could not queue Star Trek audio: %s\n", SDL_GetError());
		TrekSound_close();
		return;
	}
	trekSound.usedAt = SDL_GetTicks();
	SDL_PauseAudioDevice(trekSound.device, 0);
}

#endif
