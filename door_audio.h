#pragma once
// Retail animation 182 cues 17/18 at frames 1/11. Animation 184 uses 1/7.
// These CD tracks are mono 16-bit PCM. Resample to NXDK's 48 kHz stereo
// output with a fractional sample position and no allocation in the callback.
struct DoorAudio {
  struct Clip {
    Sint16* samples = nullptr;
    Uint32 count = 0;
    Uint32 position = 0, rate = 147;
  } clips[20];
  // Borrow sample buffers so repeated cues can ring out independently.
  Clip tails[16]{};
  int oldest = 0;
  Uint32 pitchSeed = 0x8a317e11;
  SDL_AudioDeviceID device = 0;

  static void SDLCALL mix(void* context, Uint8* stream, int bytes) {
    auto& self = *static_cast<DoorAudio*>(context);
    SDL_memset(stream, 0, bytes);
    auto dst = reinterpret_cast<Sint16*>(stream);
    // At 15 FPS the exit close overlaps the tail of the opening clip.
    auto blend = [&](Clip& clip) {
      for (int i = 0; i < bytes / 4 && clip.position < clip.count * 320; ++i) {
        Uint32 n = clip.position / 320, fraction = clip.position % 320;
        int a = clip.samples[n],
            b = clip.samples[SDL_min(n + 1, clip.count - 1)];
        int sum = dst[i * 2] + a + ((b - a) * int(fraction)) / 320;
        dst[i * 2] = dst[i * 2 + 1] =
            Sint16(SDL_max(-32768, SDL_min(sum, 32767)));
        clip.position += clip.rate;
      }
    };
    for (auto& clip : self.clips) blend(clip);
    for (auto& tail : self.tails) blend(tail);
  }
  bool load() {
    const char* paths[] = {
        ROOT "DOOROPE3.WAV", ROOT "DOORCLO2.WAV", ROOT "OCABSHRT.WAV",
        ROOT "CCABSHRT.WAV", ROOT "SQUEAK1.WAV",  ROOT "TYPING.WAV",
        ROOT "PLAC_ST2.WAV", ROOT "PLACE_R.WAV",  ROOT "SCRATCH.WAV",
        ROOT "SIT.WAV",      ROOT "GETUP.WAV",    ROOT "SCLICK.WAV",
        ROOT "POUR.WAV",     ROOT "PHCABO.WAV",   ROOT "PHCABCL.WAV",
        ROOT "PHTAP.WAV",    ROOT "SWALLOW.WAV",  ROOT "POP.WAV",
        ROOT "GETHEAD.WAV",  ROOT "HEADFILL.WAV"};
    for (int i = 0; i < 20; ++i) {
      size_t size = readAsset(paths[i], packed, sizeof packed);
      if (!size) return false;
      SDL_AudioSpec format{};
      Uint8* buffer = nullptr;
      Uint32 bytes = 0;
      auto src = SDL_RWFromConstMem(packed, int(size));
      if (!src || !SDL_LoadWAV_RW(src, 1, &format, &buffer, &bytes))
        return false;
      clips[i] = {reinterpret_cast<Sint16*>(buffer), bytes / 2,
                  (bytes / 2) * 320};
      if (format.freq != 22050 || format.channels != 1 ||
          format.format != AUDIO_S16LSB || bytes < 4)
        return false;
    }
    return true;
  }
  bool start() {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) return false;
    SDL_AudioSpec spec{};
    spec.freq = 48000;
    spec.channels = 2;
    spec.format = AUDIO_S16LSB;
    spec.samples = 1024;
    spec.callback = mix;
    spec.userdata = this;
    device = SDL_OpenAudioDevice(nullptr, 0, &spec, nullptr, 0);
    if (device) SDL_PauseAudioDevice(device, 0);
    return device != 0;
  }
  void cue(int phase) {
    int sound = (phase == 5 || phase == 25)    ? 0
                : (phase == 15 || phase == 31) ? 1
                                               : -1;
    play(sound);
  }
  void play(int sound) {
    if (sound < 0) return;
    if (device) SDL_LockAudioDevice(device);
    auto& clip = clips[sound];
    if (clip.position < clip.count * 320) {
      int index = oldest;
      for (int i = 0; i < 16; i++) {
        int candidate = (oldest + i) % 16;
        auto& tail = tails[candidate];
        if (tail.position >= tail.count * 320) {
          index = candidate;
          break;
        }
      }
      tails[index] = clip;
      oldest = (index + 1) % 16;
    }
    if (sound == 5) {
      // win_letter.lua allows +/-10%. Keep this RNG separate from GP decisions.
      Uint32 rate;
      do {
        pitchSeed = 1664525u * pitchSeed + 1013904223u;
        rate = 133 + (pitchSeed >> 16) % 29;
      } while (rate == clip.rate);
      clip.rate = rate;
    }
    clip.position = 0;
    if (device) SDL_UnlockAudioDevice(device);
  }
  void close() {
    if (device) SDL_CloseAudioDevice(device);
    for (auto& c : clips)
      if (c.samples) SDL_FreeWAV(reinterpret_cast<Uint8*>(c.samples));
  }
};
static DoorAudio doorAudio;
