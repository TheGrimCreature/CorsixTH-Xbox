#pragma once
// Five roles, each with six north and six east walk frames plus two idle poses.
struct People {
  static constexpr int count = 5, frameSize = 64 * 80;
  uint8_t art[count * 14 * frameSize + 1];
  uint32_t palette[256];
  struct Route {
    int tile[7], steps;
  } routes[count];
  struct Pose {
    int x, y;
    const uint8_t* pixels;
    bool flip;
    uint8_t* hidden;
  } poses[count];
  uint8_t masks[count][frameSize];
  int visible = 0;
  Uint32 time = 0;

  bool loadArt() {
    if (readAsset(ROOT "PEOPLE.BIN", art, sizeof art) != sizeof art - 1)
      return false;
    for (int i = 0; i < 256; ++i) {
      auto c = mapPal + 3 * i;
      palette[i] = SDL_MapRGB(screen->format, c[0] * 255 / 63, c[1] * 255 / 63,
                              c[2] * 255 / 63);
    }
    return screen->format->BytesPerPixel == 4;
  }
  static int worldX(int t) { return (t % 128 - t / 128) * 32; }
  static int worldY(int t) { return (t % 128 + t / 128) * 16; }
  static const uint8_t* cell(int t) { return level + 34 + t * 8; }
  static bool wall(int code) { return code && code / 2 != 70; }
  static bool clear(int t) {
    auto c = cell(t);
    if ((c[5] & 1) || (c[7] & 16)) return false;
    // Keep patrols back from foreground walls until the object layer exists.
    return !wall(cell(t + 1)[4]) && !wall(cell(t + 128)[3]) &&
           !wall(cell(t + 129)[4]) && !wall(cell(t + 129)[3]);
  }
  static bool linked(int t, int d) {
    return !wall(cell(d > 0 ? t + d : t)[abs(d) == 1 ? 4 : 3]);
  }

  // Reserve disjoint routes near the initial camera. Breadth-first search
  // uses the same cardinal steps and wall bytes as the map loader.
  int reset() {
    static uint8_t open[16384];
    memset(open, 0, sizeof open);
    for (int y = 1; y < 127; ++y)
      for (int x = 1; x < 127; ++x) {
        int t = y * 128 + x;
        if (abs(worldX(t) - cx) <= 480 && abs(worldY(t) - cy) <= 340)
          open[t] = clear(t);
      }
    time = 0;
    int placed = 0;
    const int anchors[count][2] = {
        {-100, -115}, {145, -130}, {10, -72}, {200, 0}, {-65, -10}};
    for (int k = 0; k < count; ++k) {
      Route& r = routes[k];
      r.steps = 0;
      for (;;) {
        int start = -1, best = 100000;
        for (int t = 0; t < 16384; ++t)
          if (open[t]) {
            int score = abs(worldX(t) - cx - anchors[k][0]) +
                        2 * abs(worldY(t) - cy - anchors[k][1]);
            if (score < best) {
              start = t;
              best = score;
            }
          }
        if (start < 0) break;
        static int16_t parent[16384], queue[16384];
        static uint8_t depth[16384];
        memset(parent, -1, sizeof parent);
        int head = 0, tail = 1, end = start;
        queue[0] = start;
        parent[start] = start;
        depth[start] = 0;
        const int dirs[] = {1, 128, -1, -128};
        while (head < tail) {
          int t = queue[head++];
          if (depth[t] >= 6) continue;
          for (int j = 0; j < 4; ++j) {
            int d = dirs[(j + k) % 4], n = t + d;
            if (open[n] && parent[n] < 0 && linked(t, d)) {
              parent[n] = t;
              depth[n] = depth[t] + 1;
              queue[tail++] = n;
            }
          }
        }
        int top = -100000;
        for (int i = 1; i < tail; ++i) {
          int t = queue[i];
          if (depth[t] < 2) continue;
          int score =
              depth[t] * 55 - abs(worldX(t) - cx) - abs(worldY(t) - cy + 60);
          score -= 10 * SDL_max(0, abs(worldX(t) - cx) - 245);
          score -= 10 * SDL_max(0, abs(worldY(t) - cy) - 142);
          if (score > top) {
            end = t;
            top = score;
          }
        }
        if (depth[end] < 2) {
          open[start] = 0;
          continue;
        }
        r.steps = depth[end];
        for (int i = r.steps; i >= 0; --i) {
          r.tile[i] = end;
          open[end] = 0;
          end = parent[end];
        }
        ++placed;
        break;
      }
    }
    return placed;
  }

  // Project nearby foreground wall pixels into the character's local mask.
  // The same colour key as SDL's map blit leaves windows transparent.
  void occlude(Pose& pose, int tile, int footX, int footY) {
    memset(pose.hidden, 0, frameSize);
    for (int a = -1; a <= 6; ++a)
      for (int b = -1; b <= 6; ++b) {
        int x = tile % 128 + a, y = tile / 128 + b;
        if (x < 0 || x >= 128 || y < 0 || y >= 128) continue;
        int t = y * 128 + x;
        int left = worldX(t) - footX, bottom = worldY(t) - footY + 84;
        if (abs(left) >= 64 || bottom <= 84) continue;
        for (int i = 3; i <= 4; ++i) {
          int code = cell(t)[i];
          if (!wall(code)) continue;
          auto s = blocks[gs_iTHMapBlockLUT[code]];
          if (!s || bottom - s->h >= 80) continue;
          Uint32 key;
          if (SDL_GetColorKey(s, &key)) continue;
          for (int j = SDL_max(0, bottom - s->h); j < 80; ++j) {
            auto src = (const uint32_t*)((uint8_t*)s->pixels +
                                         (j - bottom + s->h) * s->pitch);
            for (int u = SDL_max(0, left); u < 64 && u < left + s->w; ++u)
              if (src[u - left] != key) pose.hidden[j * 64 + u] = 1;
          }
        }
      }
  }
  void animate(Uint32 ms, bool walls = true) {
    time += ms;
    visible = 0;
    for (int k = 0; k < count; ++k) {
      auto& r = routes[k];
      if (!r.steps) continue;
      int stepMs = 560 + 40 * k, walk = r.steps * stepMs, half = walk + 950;
      int phase = (time + k * 523) % (2 * half);
      bool reverse = phase >= half;
      int elapsed = phase % half;
      bool idle = elapsed >= walk;
      int step = idle ? r.steps - 1 : elapsed / stepMs;
      int a = reverse ? r.steps - step : step;
      int t = r.tile[a], n = r.tile[a + (reverse ? -1 : 1)], d = n - t;
      int part = idle ? stepMs : elapsed % stepMs;
      int x = worldX(t) + (worldX(n) - worldX(t)) * part / stepMs - cx + 320;
      int y = worldY(t) + (worldY(n) - worldY(t)) * part / stepMs - cy + 240;
      bool east = d > 0;
      int frame =
          idle ? 12 + int(east)
               : int(east) * 6 + (elapsed * animationFPS / 1000) % walkFrames;
      if (x < -32 || x >= 672 || y < -12 || y >= 548) continue;
      int i = visible++;
      while (i && poses[i - 1].y > y - 68) {
        poses[i] = poses[i - 1];
        --i;
      }
      poses[i] = {x - 32, y - 68, art + (k * 14 + frame) * frameSize,
                  d == -1 || d == 128, walls ? masks[k] : nullptr};
      if (walls) occlude(poses[i], t, x + cx - 320, y + cy - 240);
    }
  }
  void row(uint32_t* out, int y) const {
    for (int i = 0; i < visible; ++i) {
      const auto& p = poses[i];
      if (y < p.y || y >= p.y + 80) continue;
      auto src = p.pixels + (y - p.y) * 64;
      for (int j = SDL_max(-p.x, 0); j < 64 && p.x + j < 640; ++j) {
        int c = src[p.flip ? 63 - j : j];
        if (c == 255 || (p.hidden && p.hidden[(y - p.y) * 64 + j])) continue;
        auto& pixel = out[p.x + j];
        pixel = c == 254 ? (pixel & 0xfefefe) >> 1 : palette[c];
      }
    }
  }
};
static People people;
