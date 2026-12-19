#pragma once
// Retail animation 182 cues 17/18 at frames 1/11. Animation 184 uses 1/7.
// These CD tracks are mono 16-bit PCM. Resample to NXDK's 48 kHz stereo
// output with a fractional sample position and no allocation in the callback.
struct DoorAudio {
  struct Clip {
    Sint16* samples = nullptr;
    Uint32 count = 0;
    Uint32 position = 0, rate = 147;
  } clips[22];
  // Borrow sample buffers so repeated cues can ring out independently.
  Clip tails[16]{};
  Clip click{};

  int oldest = 0;
  Uint32 pitchSeed = 0x8a317e11;
  SDL_AudioDeviceID device = 0;

  static void SDLCALL mix(void* context, Uint8* stream, int bytes) {
    auto& self = *static_cast<DoorAudio*>(context);
    if (!stream || bytes <= 0) return;
    Clip* voices[39];
    int active = 0;
    auto collect = [&](Clip& c) {
      if (c.samples && c.count && c.rate && c.position / 320 < c.count)
        voices[active++] = &c;
    };
    for (auto& c : self.clips) collect(c);
    for (auto& c : self.tails) collect(c);
    collect(self.click);
    // Same silence path as Build 14. No reads from the DMA buffer.
    if (!active) {
      SDL_memset(stream, 0, bytes);
      return;
    }
    auto dst = reinterpret_cast<Sint16*>(stream);
    for (int i = 0; i < bytes / 4; ++i) {
      int sum = 0;
      for (int j = 0; j < active; ++j) {
        auto& c = *voices[j];
        Uint32 n = c.position / 320;
        if (n >= c.count) continue;
        int a = c.samples[n], b = n + 1 < c.count ? c.samples[n + 1] : a;
        sum += a + ((b - a) * int(c.position % 320)) / 320;
        c.position += c.rate;
      }
      // A quiet tail must not turn down an unrelated cue. Keep unity gain
      // through 75% of full scale, then compress only the combined peaks.
      int magnitude = sum < 0 ? -sum : sum;
      if (magnitude > 24576) {
        int limited = 32767 - (8191 * 8191) / (magnitude - 24576 + 8191);
        sum = sum < 0 ? -limited : limited;
      }
      Sint16 value = Sint16(sum);
      dst[2 * i] = dst[2 * i + 1] = value;
    }
    if (bytes % 4) SDL_memset(stream + bytes - bytes % 4, 0, bytes % 4);
  }
  // UI feedback never queues tails or interrupts a treatment sound.
  void menuClick(bool stop = false) {
    if (device) SDL_LockAudioDevice(device);
    if (stop)
      click = {};
    else if (click.position >= click.count * 320) {
      click = clips[11];
      click.position = 0;
    }
    if (device) SDL_UnlockAudioDevice(device);
  }
  bool load() {
    close();
    const char* paths[] = {
        ROOT "DOOROPE3.WAV", ROOT "DOORCLO2.WAV", ROOT "OCABSHRT.WAV",
        ROOT "CCABSHRT.WAV", ROOT "SQUEAK1.WAV",  ROOT "TYPING.WAV",
        ROOT "PLAC_ST2.WAV", ROOT "PLACE_R.WAV",  ROOT "SCRATCH.WAV",
        ROOT "SIT.WAV",      ROOT "GETUP.WAV",    ROOT "SCLICK.WAV",
        ROOT "POUR.WAV",     ROOT "PHCABO.WAV",   ROOT "PHCABCL.WAV",
        ROOT "PHTAP.WAV",    ROOT "SWALLOW.WAV",  ROOT "POP.WAV",
        ROOT "GETHEAD.WAV",  ROOT "HEADFILL.WAV", ROOT "COINSLT2.WAV",
        ROOT "CANDROP.WAV"};
    for (int i = 0; i < 22; ++i) {
      size_t size = readAsset(paths[i], packed, sizeof packed);
      if (!size) {
        close();
        return false;
      }
      SDL_AudioSpec format{};
      Uint8* buffer = nullptr;
      Uint32 bytes = 0;
      auto src = SDL_RWFromConstMem(packed, int(size));
      if (!src || !SDL_LoadWAV_RW(src, 1, &format, &buffer, &bytes)) {
        close();
        return false;
      }
      if (!buffer || format.freq != 22050 || format.channels != 1 ||
          format.format != AUDIO_S16LSB || bytes < 4 || bytes % 2 ||
          bytes / 2 > (0xffffffffu - 320) / 320) {
        if (buffer) SDL_FreeWAV(buffer);
        close();
        return false;
      }
      clips[i] = {reinterpret_cast<Sint16*>(buffer), bytes / 2,
                  (bytes / 2) * 320};
    }
    return true;
  }
  void silence() {
    for (auto& c : clips) c.position = c.count * 320;
    for (auto& tail : tails) tail = {};
    click = {};
    oldest = 0;
  }
  bool start() {
    if (device) return true;
    silence();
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
    if (sound < 0 || sound >= 22) return;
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
    device = 0;
    silence();
    for (auto& c : clips) {
      if (c.samples) SDL_FreeWAV(reinterpret_cast<Uint8*>(c.samples));
      c = {};
    }
  }
};
static DoorAudio doorAudio;
