#pragma once
#include "people.h"
// Each office uses local tile numbers with stride 8. A desk is selected
// at its central tile, one diagonal behind the retail animation origin.
struct RoomSize {
  int w, h;
  constexpr RoomSize(int side = 0) : w(side), h(side) {}
  constexpr RoomSize(int width, int height) : w(width), h(height) {}
  int slots() const { return 2 * (w + h - 4); }
};
struct Office {
  struct Item {
    int pos = -1, dir = 0;
  };
  Item items[5];  // desk, filing cabinet, chair, plant, doctor (dir = profile)
  // Additional plants occupy whole cells and participate in routing.
  struct Plants {
    Uint8 rows[8]{};
    bool has(int p) const {
      return p >= 0 && p < 64 && (rows[p / 8] & (1u << (p % 8)));
    }
    void set(int p, bool on) {
      if (on)
        rows[p / 8] |= 1u << (p % 8);
      else
        rows[p / 8] &= ~(1u << (p % 8));
    }
  } plants;
  // CorsixTH mirrors north for west and east for south.
  static bool eastArt(int dir) { return dir == 1 || dir == 2; }
  static int step(int d) {
    const int delta[] = {-8, 1, 8, -1};
    return delta[d];
  }
  static int origin(int k, Item a) { return a.pos + (k == 0 ? 9 : 0); }
  static int use(int k, Item a) {
    const int desk[] = {9, 8, 1, 9};
    return k == 0 ? a.pos + desk[a.dir]
                  : a.pos + (k == 1 ? -1 : 1) * step(a.dir);
  }
  static int finish(Item a) {
    return a.dir == 1 ? a.pos - 8 : a.dir == 2 ? a.pos - 1 : use(0, a);
  }
  static int solid(int k, Item a, int n) {
    const int offsets[][3] = {{0, -1, 8}, {0, 1, 9}, {0, 8, 9}, {0, -8, 1}};
    return a.pos + (k == 0 ? offsets[a.dir][n] : 0);
  }
  int at(int t) const {
    if (plants.has(t)) return 3;
    for (int k = 4; k >= 0; k--)
      if (items[k].pos >= 0)
        for (int n = 0; n < (k ? 1 : 3); n++)
          if (solid(k, items[k], n) == t) return k;
    return -1;
  }
  bool ready() const {
    return items[0].pos >= 0 && items[1].pos >= 0 && items[2].pos >= 0;
  }
  static bool inside(int t, RoomSize size) {
    return t >= 0 && t / 8 < size.h && t % 8 < size.w;
  }
  // Flood from the threshold for validation, or from a target for walking.
  bool routes(RoomSize size, int start, int* parent) const {
    for (int i = 0; i < 64; i++) parent[i] = -1;
    int freeCount = size.w * size.h;
    for (int p = 0; p < 64; ++p)
      if (plants.has(p)) {
        parent[p] = -2;
        --freeCount;
      }
    for (int k = 0; k < 4; k++) {
      auto a = items[k];
      if (a.pos < 0) continue;
      for (int n = 0; n < (k ? 1 : 3); n++) {
        int t = solid(k, a, n);
        if (abs(t % 8 - a.pos % 8) > 1 || !inside(t, size) || parent[t] != -1)
          return false;
        parent[t] = -2;
        --freeCount;
      }
    }
    if (!inside(start, size) || parent[start] != -1) return false;
    int q[64] = {start}, head = 0, tail = 1;
    parent[start] = start;
    while (head < tail) {
      int t = q[head++];
      for (int d = 0; d < 4; d++) {
        int u = t + step(d);
        if (abs(u % 8 - t % 8) > 1 || !inside(u, size) || parent[u] != -1)
          continue;
        parent[u] = t;
        q[tail++] = u;
      }
    }
    return tail == freeCount;
  }
  bool valid(RoomSize size, int entry) const {
    int path[64];
    if (!routes(size, entry, path)) return false;
    auto clear = [&](int p) { return inside(p, size) && path[p] >= 0; };
    for (int i = 0; i < 3; i++) {
      auto a = items[i];
      if (a.pos < 0) continue;
      if (abs(use(i, a) % 8 - a.pos % 8) > 1 || !clear(use(i, a))) return false;
      if (i == 0) {
        const int side[] = {1, -7, 7, 8};
        if (abs((a.pos + side[a.dir]) % 8 - a.pos % 8) > 1 ||
            !inside(a.pos + side[a.dir], size) || !clear(finish(a)))
          return false;
      }
    }
    return items[4].pos < 0 || (items[4].pos != entry && clear(items[4].pos));
  }
};
struct OfficeArt {
  uint8_t bytes[6400001];
  const uint8_t* frames[264][100];
  int length[264];
  bool load() {
    size_t n = readAsset(ROOT "OFFICE.BIN", bytes, sizeof bytes), offset = 0;
    for (int k = 0; k < 264; k++) {
      if (offset >= n) return false;
      length[k] = bytes[offset++];
      if (!length[k] || length[k] > 100) return false;
      for (int f = 0; f < length[k]; f++) {
        if (offset + 5 > n) return false;
        auto a = frames[k][f] = bytes + offset;
        offset += 5 + a[2] * a[3];
      }
    }
    return offset == n;
  }
  void paint(SDL_Surface* dst, SDL_Rect clip, int x, int y, int id, int f,
             bool flip, bool ghost = false) const {
    auto a = frames[id][f];
    int w = a[2], h = a[3];
    x += flip ? 96 - a[0] - w : a[0] - 96;
    y += a[1] - 112;
    for (int j = SDL_max(0, clip.y - y); j < h && y + j < clip.y + clip.h;
         j++) {
      auto row = (Uint32*)((Uint8*)dst->pixels + (y + j) * dst->pitch);
      for (int i = SDL_max(0, clip.x - x); i < w && x + i < clip.x + clip.w;
           i++) {
        int c = a[5 + j * w + (flip ? w - 1 - i : i)];
        if (c == 255 || (ghost && ((i + j) & 1))) continue;
        auto& pixel = row[x + i];
        pixel = c == 254 ? (pixel & 0xfefefe) >> 1 : people.palette[c];
      }
    }
  }
};
static OfficeArt officeArt;

// GPRoom:doStaffUseCycle for a non-consultant with skill 0.5.
// Each office has its own clock, path and variable desk duration.
struct GPCycle {
  Uint32 seed = 1, cycles = 0;
  bool audible = true;
  int deskLoops = 0;
  int randomBelow(int n) {
    seed = seed * 1664525u + 1013904223u;
    return int((seed >> 8) % n);
  }
  int stage = -1, tile = 0, next = 0, units = 0, frame = 0, anim = 0, loops = 0,
      profile = 0;
  bool walking() const { return stage == 0 || stage == 2; }
  void cue() {
    int sound = officeArt.frames[anim][frame][4];
    // Both desk sequences mark key-down poses 0 and 2 with sound 9.
    // Animation 74 repeats them at 5 and 8 without tags. Frame 3 holds
    // pose 2, so it must not trigger a second press.
    if (stage == 4 && anim == 12 + 11 * profile && (frame == 5 || frame == 8))
      sound = 9;
    if (!audible) return;
    doorAudio.play(sound == 19   ? 2
                   : sound == 20 ? 3
                   : sound == 22 ? 4
                   : sound == 25 ? 8
                   : sound == 9  ? 5
                                 : -1);
  }
  void prepare(const Office& o, RoomSize size) {
    frame = 0;
    while (stage < 6) {
      if (walking()) {
        int goal = Office::use(stage == 0 ? 1 : 0, o.items[stage == 0 ? 1 : 0]);
        if (tile == goal) {
          stage++;
          continue;
        }
        int path[64];
        if (!o.routes(size, goal, path) || path[tile] < 0) break;
        next = path[tile];
        anim = 15 + profile * 11 + (next > tile);
        return;
      }
      int d = o.items[stage == 1 ? 1 : 0].dir;
      anim = (stage == 1 ? 7 : 9 + 2 * (stage - 3)) + profile * 11 +
             Office::eastArt(d);
      // North-facing desks occasionally use animation 718.
      if (stage == 4 && !Office::eastArt(d) && randomBelow(12) == 0)
        anim = 29 + profile;
      cue();
      return;
    }
    stage = -1;
  }
  void start(const Office& o, RoomSize size) {
    if (!o.ready() || o.items[4].pos < 0) return;
    tile = o.items[4].pos;
    profile = o.items[4].dir;
    consulting = false;
    stage = units = loops = 0;
    cycles = 0;
    seed += tile * 37 + 1;
    deskLoops = 5 + randomBelow(9);
    prepare(o, size);
  }
  // The retail consultation banks are separate from desk.lua's work cycle.
  // Run the diagnosis clock independently of the one/two-frame face poses.
  bool consulting = false;
  int conversation = 0;
  void discuss(const Office& o, int dt, bool listening) {
    if (!consulting) {
      consulting = true;
      conversation = units = frame = 0;
    }
    conversation += dt * animationFPS;
    while (conversation >= 10000) {
      conversation -= 10000;
      ++loops;
    }
    bool east = Office::eastArt(o.items[0].dir);
    bool speaking = !listening && conversation < 8000;
    anim = 98 + profile * 4 + east + 2 * speaking;
    frame = (conversation / 2000) % officeArt.length[anim];
  }
  void tick(const Office& o, RoomSize size, int dt, bool keepSeated = false) {
    if (consulting) {
      consulting = false;
      prepare(o, size);
    }
    units += dt * animationFPS;
    while (stage >= 0) {
      // Cabinet frames last 100 ms as in Build 11. Keep the same time
      // units across stage changes so leftover time carries into walking.
      int duration = walking()    ? walkUnits
                     : stage == 1 ? 100 * animationFPS
                                  : 1000;
      if (units < duration) return;
      units -= duration;
      if (walking()) {
        tile = next;
        prepare(o, size);
        continue;
      }
      if (++frame < officeArt.length[anim]) {
        cue();
        continue;
      }
      if (stage == 5) {
        tile = Office::finish(o.items[0]);
        ++cycles;
        loops = 0;
        stage = 0;
        deskLoops = 5 + randomBelow(9);
      } else if (stage != 4 || (++loops >= deskLoops && !keepSeated))
        stage++;
      prepare(o, size);
    }
  }
};
