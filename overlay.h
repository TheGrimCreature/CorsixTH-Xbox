#pragma once
#include "timing.h"

static void drawText(SDL_Surface* panel, int x, int y, const char* line,
                     Uint32 color) {
  static const char alphabet[] = "0123456789.CFPSDRAWOYHETLMUIVKNBXGZQ";
  static const unsigned glyph[] = {
      075557, 026227, 071747, 071717, 055711, 074717, 074757, 071111, 075757,
      075717, 000002, 074447, 074644, 075744, 074717, 065556, 065665, 025755,
      055577, 075557, 055222, 055755, 074647, 072222, 044447, 057755, 055557,
      072227, 055552, 055655, 057775, 065656, 055255, 074557, 071247, 025573};
  static_assert(sizeof alphabet - 1 == sizeof glyph / sizeof *glyph);
  for (int i = 0; line[i]; ++i) {
    const char* code = strchr(alphabet, line[i]);
    if (!code) continue;
    for (int j = 0; j < 15; ++j) {
      if (!(glyph[code - alphabet] & (1u << (14 - j)))) continue;
      SDL_Rect pixel = {x + i * 13 + j % 3 * 3, y + j / 3 * 3, 3, 3};
      SDL_FillRect(panel, &pixel, color);
    }
  }
}

// Three bits per row, top to bottom. Render a small opaque panel once per
// sample change and blit it after drawing the map.
static void drawCounter(SDL_Surface* screen, const Profile& profile,
                        bool cached, bool direct = false,
                        const Calendar* clock = nullptr) {
  static SDL_Surface* panel = nullptr;
  static int previous[6] = {-1};
  static bool lastMode, lastDirect, lastClock;
  if (!panel) {
    panel = SDL_CreateRGBSurfaceWithFormat(
        0, 156, 136, screen->format->BitsPerPixel, screen->format->format);
    if (!panel) return;
    SDL_SetSurfaceBlendMode(panel, SDL_BLENDMODE_NONE);
  }
  int values[] = {profile.fps,     profile.draw,  profile.copy,
                  profile.present, profile.other, profile.total};
  if (clock) {
    values[0] = clock->year * 100 + clock->month;
    values[1] = clock->day * 100 + clock->hour;
    values[2] = clock->heap;
    values[3] = clock->before;
    values[4] = clock->after;
    values[5] = clock->available;
  }
  if (bool(clock) != lastClock || direct != lastDirect || cached != lastMode ||
      memcmp(previous, values, sizeof values)) {
    SDL_FillRect(panel, nullptr, SDL_MapRGB(panel->format, 8, 18, 30));
    const char* names[] = {direct   ? "D FPS"
                           : cached ? "C FPS"
                                    : "F FPS",
                           "DRAW ",
                           "COPY ",
                           "SHOW ",
                           "OTHER",
                           "TOTAL"};
    for (int row = 0; row < 6; ++row) {
      char line[24];
      int n = SDL_min(9999, values[row]);
      if (clock) {
        const char* labels[] = {"", "", "LUA ", "PRE ", "POST", "FREE"};
        if (row == 0)
          SDL_snprintf(line, sizeof line, "Y%03d M%02d", clock->year,
                       clock->month);
        else if (row == 1)
          SDL_snprintf(line, sizeof line, "D%02d  H%02d", clock->day,
                       clock->hour);
        else
          SDL_snprintf(line, sizeof line, "%s %6d", labels[row], values[row]);
      } else if (!row)
        SDL_snprintf(line, sizeof line, "%s  %4d", names[row], n);
      else
        SDL_snprintf(line, sizeof line, "%s %3d.%d", names[row], n / 10,
                     n % 10);
      Uint32 color = row      ? SDL_MapRGB(panel->format, 225, 238, 250)
                     : cached ? SDL_MapRGB(panel->format, 100, 255, 176)
                              : SDL_MapRGB(panel->format, 255, 206, 90);
      drawText(panel, 8, 8 + row * 21, line, color);
    }
    lastClock = bool(clock);
    lastMode = cached;
    lastDirect = direct;
    memcpy(previous, values, sizeof values);
  }
  SDL_Rect dst = {32, 28, 156, 136};
  SDL_BlitSurface(panel, nullptr, screen, &dst);
}
