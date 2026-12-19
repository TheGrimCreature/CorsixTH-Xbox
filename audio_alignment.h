#pragma once
#include <hal/audio.h>

// Force NXDK's two AC97 descriptor lists into one locked physical page.
// XAudioInit locks the pages but cannot guarantee adjacent physical pages.
// Include only when compiling the SDK's hal/audio.c for this executable.
_Static_assert(sizeof(AC97_DEVICE) <= 4096, "AC97 tables exceed one page");
extern AC97_DEVICE ac97Device __attribute__((aligned(4096)));
