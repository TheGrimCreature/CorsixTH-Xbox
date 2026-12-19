#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
#include <string.h>

#include "blocks.h"
#include "rnc.h"

#ifdef NXDK
#include <hal/debug.h>
#include <hal/video.h>
#define ROOT "D:\\"
#else
#define ROOT "build/disc/"
#endif

#include "asset_io.h"
#include "calendar.h"
#include "overlay.h"
static Camera camera;
static Calendar calendar;

// Fixed budgets for the supplied CD edition.
static uint8_t packed[80000], level[163948], tab[1356], data[266978];
static uint8_t title[640 * 480], titlePal[768], mapPal[768];
static SDL_Surface *blocks[226], *screen, *splash;
static int cx, cy;
static bool cacheValid;
static SDL_Surface* cache;
static const char* problem;
#include "door_audio.h"
#include "freebuild.h"

template <size_t N>
static bool unpackAsset(const uint8_t* bytes, size_t n, uint8_t (&out)[N]) {
  return n >= rnc_header_size && !memcmp(bytes, "RNC\1", 4) &&
         rnc_input_size(bytes) == n && rnc_output_size(bytes) == N &&
         rnc_unpack(bytes, out) == rnc_status::ok;
}

template <size_t N>
static bool load(const char* name, uint8_t (&out)[N]) {
  problem = name;
  size_t n = readAsset(name, packed, sizeof packed);
  return unpackAsset(packed, n, out);
}

static SDL_Surface* image(int w, int h, uint8_t* pixels, uint8_t* pal,
                          bool key) {
  SDL_Surface* indexed =
      SDL_CreateRGBSurfaceFrom(pixels, w, h, 8, w, 0, 0, 0, 0);
  if (!indexed) return nullptr;
  SDL_Color colors[256];
  for (auto& c : colors) {
    c.r = pal[0] * 255 / 63;
    c.g = pal[1] * 255 / 63;
    c.b = pal[2] * 255 / 63;
    c.a = 255;
    pal += 3;
  }
  SDL_SetPaletteColors(indexed->format->palette, colors, 0, 256);
  if (key) SDL_SetColorKey(indexed, SDL_TRUE, 255);
  SDL_Surface* result = SDL_ConvertSurface(indexed, screen->format, 0);
  SDL_FreeSurface(indexed);
  return result;
}

// Simple chunk format from CorsixTH's chunk_renderer. A full row may
// still have a zero terminator. Consecutive zeros encode blank rows.
static bool decode(int id) {
  const uint8_t* entry = tab + id * 6;
  int w = entry[4], h = entry[5];
  if (!w || !h) return true;
  size_t p =
      entry[0] | (entry[1] << 8) | (entry[2] << 16) | (size_t(entry[3]) << 24);
  static uint8_t pixels[256 * 256];
  memset(pixels, 255, w * h);
  int pos = 0;
  bool full = false;
  while (pos < w * h) {
    if (p >= sizeof data) return false;
    int b = data[p++];
    if (!b) {
      if (!full) pos += w - pos % w;
      full = false;
      continue;
    }
    int count = b < 128 ? b : 256 - b;
    if (pos + count > w * h) return false;
    if (b < 128) {
      if (p + count > sizeof data) return false;
      memcpy(pixels + pos, data + p, count);
      p += count;
    }
    pos += count;
    full = pos % w == 0;
  }
  blocks[id] = image(w, h, pixels, mapPal, true);
  return blocks[id] != nullptr;
}

// Once graphics have loaded, keep compressed maps in the startup buffer.
struct MapFile {
  char path[48];
  const uint8_t* bytes;
  size_t size;
};
static MapFile maps[12];
static bool initAssets() {
  if (!load(ROOT "TITLE01V.DAT", title) ||
      !load(ROOT "TITLE01V.PAL", titlePal) ||
      !load(ROOT "MPALETTE.DAT", mapPal) || !load(ROOT "VBLK-0.TAB", tab) ||
      !load(ROOT "VBLK-0.DAT", data))
    return false;
  problem = "Surface conversion";
  splash = image(640, 480, title, titlePal, false);
  if (!splash) return false;
  problem = "Tile decoding";
  for (int i = 1; i < 226; ++i)
    if (!decode(i)) return false;
  problem = ROOT "PEOPLE.BIN";
  if (!people.loadArt()) return false;
  problem = ROOT "DOORS.BIN";
  if (readAsset(problem, sandbox.doors, sizeof sandbox.doors) !=
      sizeof sandbox.doors - 1)
    return false;
  problem = ROOT "OFFICE.BIN";
  if (!officeArt.load()) return false;
  problem = "Sound effects";
  if (!doorAudio.load()) return false;
  size_t used = 0;
  for (int i = 0; i < 12; ++i) {
    auto& m = maps[i];
    SDL_snprintf(m.path, sizeof m.path, ROOT "LEVEL.L%d", i + 1);
    problem = m.path;
    m.bytes = packed + used;
    m.size = readAsset(m.path, packed + used, sizeof packed - used);
    if (!m.size) return false;
    used += m.size;
  }
  return true;
}

static void center() {
  int index = level[163876] + 256 * level[163877];
  int x = index % 128, y = index / 128;
  cx = (x - y) * 32;
  cy = (x + y) * 16;
  camera.reset(cx, cy);
}

static bool changeMap(int number, bool disk = false) {
  cacheValid = false;
  auto& m = maps[number - 1];
  problem = m.path;
  const uint8_t* bytes = m.bytes;
  if (disk) {
    // Tile decoding has finished. Use a separate scratch area for comparison.
    if (readAsset(m.path, data, sizeof data) != m.size) return false;
    bytes = data;
  }
  if (!unpackAsset(bytes, m.size, level) || level[163877] >= 64) return false;
  center();
  return true;
}

static void renderRegion(SDL_Surface* target, SDL_Rect area, int cameraX,
                         int cameraY, bool walls) {
  SDL_SetClipRect(target, &area);
  SDL_FillRect(target, &area, 0);
  // Draw the ground first, then depth-sort walls along diagonals.
  for (int pass = 0; pass <= int(walls); ++pass) {
    for (int d = 0; d <= 254; ++d) {
      int bottom = 256 + d * 16 - cameraY;
      if (bottom <= area.y || bottom >= area.y + area.h + 255) continue;
      for (int x = d > 127 ? d - 127 : 0; x <= d && x < 128; ++x) {
        int y = d - x, left = 288 + (x - y) * 32 - cameraX;
        if (left >= area.x + area.w || left + 255 <= area.x) continue;
        const uint8_t* tile = level + 34 + 8 * (128 * y + x);
        int floor = gs_iTHMapBlockLUT[tile[2]];
        bool pond = floor >= 71 && floor <= 73;
        for (int layer = pass; layer <= (pass ? 2 : 0); ++layer) {
          int code = tile[2 + layer];
          int id = gs_iTHMapBlockLUT[code];
          if (!layer && pond) id = 69;
          if (layer && (!code || code / 2 == 70))
            id = (layer == 1 && pond) ? floor : 0;
          bool translucent = false;
          if (sandbox.active) {
            int replacement = sandbox.tiles[y * 128 + x][layer];
            // Visits never change wall visibility. Fade only the foreground
            // of the office being furnished, keeping doors and shared walls.
            if (layer && sandbox.furnish >= 0 && !id && replacement &&
                !sandbox.tiles[y * 128 + x][0]) {
              auto r = sandbox.rooms[sandbox.furnish];
              translucent =
                  layer == 1
                      ? (y == r.y + r.size && x >= r.x && x < r.x + r.size)
                      : (x == r.x + r.size && y >= r.y && y < r.y + r.size);
            }
            if (replacement == FreeBuild::doorCode) {
              sandbox.paintDoor(target, area, 128 * y + x, left + 32,
                                bottom - 32, layer == 2);
              continue;
            }
            if (replacement && (!layer || !id)) id = replacement;
          }
          SDL_Surface* s = blocks[id];
          if (!s || left + s->w <= area.x || bottom - s->h >= area.y + area.h)
            continue;
          SDL_Rect dst = {left, bottom - s->h, s->w, s->h};
          if (translucent) {
            SDL_SetSurfaceBlendMode(s, SDL_BLENDMODE_BLEND);
            SDL_SetSurfaceAlphaMod(s, 96);
          }
          SDL_BlitSurface(s, nullptr, target, &dst);
          if (translucent) {
            SDL_SetSurfaceAlphaMod(s, 255);
            SDL_SetSurfaceBlendMode(s, SDL_BLENDMODE_NONE);
          }
        }
        if (pass && sandbox.active)
          sandbox.paintOffice(target, area, 128 * y + x, left + 32,
                              bottom - 32);
      }
    }
  }
  SDL_SetClipRect(target, nullptr);
}

// A circular viewport keeps unchanged scenery in place. Split at the
// horizontal and vertical wrap points for both rendering and presentation.
static void visitViewport(SDL_Rect area, bool walls, bool present) {
  for (int y = area.y; y < area.y + area.h;) {
    int sy = ((cy + y) % 480 + 480) % 480;
    int h = SDL_min(480 - sy, area.y + area.h - y);
    for (int x = area.x; x < area.x + area.w;) {
      int sx = ((cx + x) % 640 + 640) % 640;
      int w = SDL_min(640 - sx, area.x + area.w - x);
      SDL_Rect part = {sx, sy, w, h};
      if (present) {
        SDL_Rect dst = {x, y, w, h};
        SDL_BlitSurface(cache, &part, screen, &dst);
      } else {
        renderRegion(cache, part, cx + x - sx, cy + y - sy, walls);
      }
      x += w;
    }
    y += h;
  }
}

// Sequential writes to the write-combined framebuffer. Never read it back.
// Explicit 16-byte chunks allow unaligned source and destination at wraps.
static void writePixels(uint8_t* dst, const uint8_t* src, int pixels) {
  while (pixels >= 16) {
    typedef float Block __attribute__((vector_size(16), aligned(1), may_alias));
    for (int i = 0; i < 64; i += 16)
      *reinterpret_cast<Block*>(dst + i) =
          *reinterpret_cast<const Block*>(src + i);
    src += 64;
    dst += 64;
    pixels -= 16;
  }
  while (pixels-- > 0) {
    __builtin_memcpy(dst, src, 4);
    src += 4;
    dst += 4;
  }
}

static void streamCache(uint8_t* fb, int pitch, bool overlay,
                        bool actors = false) {
  int sx = (cx % 640 + 640) % 640;
  int sy = (cy % 480 + 480) % 480;
  for (int y = 0; y < 480; ++y) {
    auto row = (const uint8_t*)cache->pixels + sy * cache->pitch;
    static uint32_t line[640];
    bool composite = false;
    if (actors)
      for (int i = 0; i < people.visible; ++i)
        if (unsigned(y - people.poses[i].y) < 80) {
          composite = true;
          break;
        }
    uint8_t* dst = composite ? (uint8_t*)line : fb;
    writePixels(dst, row + 4 * sx, 640 - sx);
    writePixels(dst + 4 * (640 - sx), row, sx);
    if (composite) {
      people.row(line, y);
      writePixels(fb, dst, 640);
    }
    if (overlay && y >= 28 && y < 28 + 136)
      writePixels(fb + 32 * 4,
                  (const uint8_t*)screen->pixels + y * screen->pitch + 32 * 4,
                  156);
    fb += pitch;
    if (++sy == 480) sy = 0;
  }
}

static void drawMap(bool walls, Uint64* copyStart = nullptr,
                    bool direct = false) {
  static int oldX, oldY;
  static bool oldWalls;
  const SDL_Rect full = {0, 0, 640, 480};
  if (!cache) {
    cache = SDL_CreateRGBSurfaceWithFormat(
        0, 640, 480, screen->format->BitsPerPixel, screen->format->format);
    if (!cache) {
      renderRegion(screen, full, cx, cy, walls);
      return;
    }
    SDL_SetSurfaceBlendMode(cache, SDL_BLENDMODE_NONE);
  }
  int dx = cx - oldX, dy = cy - oldY;
  if (!cacheValid || walls != oldWalls || abs(dx) >= 640 || abs(dy) >= 480) {
    visitViewport(full, walls, false);
  } else {
    if (dx)
      visitViewport({dx > 0 ? 640 - dx : 0, 0, abs(dx), 480}, walls, false);
    if (dy)
      visitViewport(
          {dx < 0 ? -dx : 0, dy > 0 ? 480 - dy : 0, 640 - abs(dx), abs(dy)},
          walls, false);
  }
  oldX = cx;
  oldY = cy;
  oldWalls = walls;
  cacheValid = true;
  if (direct) return;
  if (copyStart) *copyStart = SDL_GetPerformanceCounter();
  visitViewport(full, walls, true);
}

// Each block ends on the same map. Keep the results on screen until B.
struct MemoryRun {
  struct Reading {
    int freeKB, pool, cacheKB, vm, lua;
  };
  Reading rows[6] = {};
  int count = -1;
  bool active = false;

  bool step() {
    if (count == 600) return true;
    ++count;
    bool disk = count > 240 && count <= 480;
    if (!changeMap(1 + count % 12, disk)) return false;
    problem = calendar.message;
    if (!calendar.tick(0, true)) return false;
    drawMap(true, nullptr, true);
    if (count % 120 == 0) {
      lua_gc(calendar.vm, LUA_GCCOLLECT);
      auto& r = rows[count / 120];
      r.lua = lua_gc(calendar.vm, LUA_GCCOUNT);
#ifdef NXDK
      MM_STATISTICS stats = {};
      stats.Length = sizeof stats;
      problem = "Memory query failed";
      if (MmQueryStatistics(&stats) != 0) return false;
      r.freeKB = stats.AvailablePages * 4;
      r.pool = stats.PoolPagesCommitted * 4;
      r.cacheKB = stats.CachePagesCommitted * 4;
      r.vm = stats.VirtualMemoryBytesCommitted / 1024;
#endif
    }
    return true;
  }
  void show() const {
    Uint32 accent = SDL_MapRGB(screen->format, 100, 255, 176);
    Uint32 white = SDL_MapRGB(screen->format, 225, 238, 250);
    SDL_FillRect(screen, nullptr, SDL_MapRGB(screen->format, 8, 18, 30));
    char line[64];
    SDL_snprintf(line, sizeof line, "MAP MEMORY TEST    %3d OF 600", count);
    drawText(screen, 56, 52, line, accent);
    drawText(screen, 56, 94, "KIB      FREE   POOL  CACHE     VM   LUA", white);
    const char* names[] = {"START", "RAM 1", "RAM 2",
                           "DISK1", "DISK2", "RAM 3"};
    for (int i = 0; i <= count / 120; ++i) {
      auto& r = rows[i];
      SDL_snprintf(line, sizeof line, "%s  %6d %6d %6d %6d %5d", names[i],
                   r.freeKB, r.pool, r.cacheKB, r.vm, r.lua);
      drawText(
          screen, 56, 133 + i * 38, line,
          i == 3 || i == 4 ? SDL_MapRGB(screen->format, 255, 206, 90) : white);
    }
    drawText(screen, 56, 398,
             count == 600 ? "DONE    B TO RETURN" : "RUNNING    B TO STOP",
             accent);
  }
};

#ifndef NXDK
static bool testCabinets() {
  auto& room = sandbox.rooms[0];
  auto saved = room;
  auto& o = sandbox.offices[0];
  auto& gp = sandbox.staff[0];
  auto sheet = SDL_CreateRGBSurfaceWithFormat(0, 6 * 144, 4 * 128, 32,
                                              screen->format->format);
  if (!sheet) return false;
  int positions[] = {2, 19, 26, 16};
  // Render an empty office with and without near walls. Every opaque
  // foreground pixel must stay intact throughout both doctors' animations.
  static Uint32 background[2][480][640];
  int checked = 0, bad = 0;
  auto pixel = [](int x, int y) {
    return ((Uint32*)((Uint8*)screen->pixels + y * screen->pitch))[x];
  };
  int cameraX = (room.x - room.y) * 32, cameraY = (room.x + room.y + 3) * 16;
  for (int windows = 0; windows <= 1; windows++) {
    room.windows = windows ? 255 : 0;
    for (int door = 0; door <= 4; door += 4) {
      room.door = door;
      sandbox.rebuild();
      gp.stage = 1;
      o.items[1] = {};
      for (int mode = 0; mode < 2; mode++) {
        sandbox.furnish = mode ? 0 : -1;
        renderRegion(screen, {0, 0, 640, 480}, cameraX, cameraY, true);
        for (int y = 0; y < 480; y++)
          memcpy(background[mode][y],
                 (Uint8*)screen->pixels + y * screen->pitch, 640 * 4);
      }
      sandbox.furnish = -1;
      for (int y = 0; y < 4; y++)
        for (int x = 0; x < 4; x++) {
          if (x && x != 3 && y && y != 3) continue;
          for (int d = 0; d < 4; d++) {
            o.items[1] = {8 * y + x, d};
            if (!o.valid(4, sandbox.entry(room, door))) continue;
            for (int doctor = 0; doctor < 2; doctor++) {
              gp.anim = 7 + 11 * doctor + Office::eastArt(d);
              for (gp.frame = 0; gp.frame < officeArt.length[gp.anim];
                   gp.frame++) {
                SDL_Rect region = {320 + (x - y) * 32 - 80,
                                   240 + (x + y - 3) * 16 - 90, 160, 144};
                renderRegion(screen, region, cameraX, cameraY, true);
                ++checked;
                int errors = 0;
                for (int j = region.y; j < region.y + region.h; j++)
                  for (int i = region.x; i < region.x + region.w; i++)
                    if (background[0][j][i] != background[1][j][i] &&
                        pixel(i, j) != background[0][j][i])
                      errors++;
                if (errors && ++bad <= 4)
                  printf(
                      "Cabinet leak %d,%d direction %d frame %d: %d pixels\n",
                      x, y, d, gp.frame, errors);
              }
            }
          }
        }
    }
  }
  printf("Cabinet render test: %d of %d frames clipped\n", bad, checked);
  room = saved;
  int savedChoice = sandbox.choice;
  sandbox.choice = 1;
  for (int mode = 0; mode < 2; mode++) {
    sandbox.furnish = mode ? 0 : -1;
    for (int wall = 0; wall < 4; wall++) {
      room.door = wall == 2 ? 4 : 0;
      sandbox.rebuild();
      int pos = positions[wall],
          t = (room.y + pos / 8) * 128 + room.x + pos % 8;
      for (int j = 0; j < 3; j++) {
        int dir = (wall + j + 3) % 4;
        o.items[1] = {pos, dir};
        for (int active = 0; active <= 1; active++) {
          gp.stage = active ? 1 : -1;
          gp.anim = 7 + Office::eastArt(dir);
          gp.frame = officeArt.length[gp.anim] / 2;
          renderRegion(screen, {0, 0, 640, 480}, People::worldX(t),
                       People::worldY(t), true);
          SDL_Rect src = {248, 144, 144, 128},
                   dst = {(2 * j + active) * 144, wall * 128, 144, 128};
          SDL_BlitSurface(screen, &src, sheet, &dst);
        }
      }
    }
    if (SDL_SaveBMP(sheet, mode ? "build/cab-cut.bmp" : "build/cab-full.bmp"))
      return false;
  }
  room = saved;
  sandbox.rebuild();
  o = Office{};
  gp = GPCycle{};
  sandbox.furnish = -1;
  sandbox.choice = savedChoice;
  SDL_FreeSurface(sheet);
  return checked > 0 && !bad;
}
static bool testTiming() {
  if (speed(-8000, 0, 0) || speed(8000, 0, 0) || speed(-32768, 0, 0) != -414 ||
      speed(32767, 0, 0) != 414 || speed(0, 1, 0) != -276)
    return false;
  const int rates[] = {15, 24, 25, 28, 29, 34, 35, 60, 120};
  for (int hz : rates) {
    Camera c;
    c.reset(-416, 2192);
    for (int i = 1; i <= 2 * hz; ++i) {
      int ms = i * 1000 / hz - (i - 1) * 1000 / hz;
      c.advance(speed(0, 0, 1), speed(-32768, 0, 0), ms);
    }
    if (c.x() != 136 || c.y() != 1364) return false;
    c.advance(0, 0, 80);
    if (c.x() != 136 || c.y() != 1364) return false;
  }
  Camera c;
  c.reset(0, 2000);
  c.advance(276, 0, 900);
  if (c.x() != 28) return false;
  c.reset(0, 0);
  c.advance(0, -414, 50);
  if (c.x() || c.y()) return false;
  c.reset(0, 4064);
  c.advance(0, 414, 50);
  if (c.x() || c.y() != 4064) return false;
  Profile sample;
  for (int i = 0; i < 20; ++i) sample.add({3000, 5000, 15000, 25000}, 1000000);
  if (sample.fps != 40 || sample.draw != 30 || sample.copy != 50 ||
      sample.present != 150 || sample.other != 20 || sample.total != 250)
    return false;
  drawCounter(screen, sample, true);
  if (SDL_SaveBMP(screen, "build/profile.bmp")) return false;
  printf("Camera tests passed at nine rates. Synthetic profile passed.\n");
  return true;
}
int main() {
  screen =
      SDL_CreateRGBSurfaceWithFormat(0, 640, 480, 32, SDL_PIXELFORMAT_RGB888);
  if (!screen || !initAssets()) {
    printf("Failed %s %s\n", problem, SDL_GetError());
    return 1;
  }
  if (!testTiming()) return 9;
  if (!calendar.init()) {
    printf("%s\n", calendar.message);
    return 13;
  }
  bool changed = false;
  if (!calendar.advance(4999, false, changed) || calendar.hour != 49 ||
      calendar.day != 1 || !calendar.advance(1, false, changed) ||
      calendar.day != 2 || calendar.hour != 0 || !calendar.tick(0, true) ||
      !calendar.advance(15500, true, changed) || calendar.month != 2 ||
      calendar.day != 1)
    return 14;
  for (int i = 0; i < 18250; ++i)
    if (!calendar.tick(1) || lua_gettop(calendar.vm) != 1) return 15;
  if (calendar.year != 2 || calendar.month != 2 || calendar.day != 1) return 16;
  printf("Lua calendar passed a full year, heap %d KiB\n", calendar.heap);
  if (SDL_SaveBMP(splash, "build/title.bmp")) return 2;
  for (int n = 1; n <= 12; ++n) {
    if (!changeMap(n)) {
      printf("Failed %s\n", problem);
      return 3;
    }
    if (!calendar.tick(0, true) || calendar.day != 1 || calendar.year != 1 ||
        calendar.month != 1 || calendar.hour != 0)
      return 17;
    drawMap(true);
    if (SDL_LockSurface(screen)) return 5;
    int visible = 0;
    for (int y = 0; y < 480; ++y) {
      auto row = (uint32_t*)((uint8_t*)screen->pixels + y * screen->pitch);
      for (int x = 0; x < 640; ++x)
        if (row[x] & 0xffffff) ++visible;
    }
    SDL_UnlockSurface(screen);
    if (visible < 640 * 480 / 2) return 6;
    char path[40];
    snprintf(path, sizeof path, "build/map%d.bmp", n);
    if (SDL_SaveBMP(screen, path)) return 4;
    int placed = people.reset();
    printf("Map %d actors %d\n", n, placed);
    if (placed != People::count) return 27;
    if (n == 3) {
      // Recreate the upper-right wall overlap from the first retail preview.
      int t = 82 * 128 + 46;
      int x = People::worldX(t) + 17, y = People::worldY(t) + 8;
      cx = x;
      cy = y;
      drawMap(true);
      people.visible = 1;
      auto& p = people.poses[0];
      p = {288, 172, people.art + 20 * People::frameSize, false,
           people.masks[0]};
      people.occlude(p, t, x, y);
      int covered = 0;
      for (int i = 0; i < People::frameSize; ++i)
        if (p.hidden[i] && p.pixels[i] != 255) ++covered;
      printf("Wall masks %d pixels\n", covered);
      if (covered != 319) return 29;
      for (int j = 0; j < 480; ++j)
        people.row((uint32_t*)((uint8_t*)screen->pixels + j * screen->pitch),
                   j);
      if (SDL_SaveBMP(screen, "build/wall.bmp")) return 28;
      center();
    }
    for (int j = 0; j < 12; ++j) {
      people.animate(100);
      drawMap(true);
      for (int y = 0; y < 480; ++y)
        people.row((uint32_t*)((uint8_t*)screen->pixels + y * screen->pitch),
                   y);
      static uint8_t scene[640 * 480 * 4];
      streamCache(scene, 640 * 4, false, true);
      if (memcmp(scene, screen->pixels, sizeof scene)) return 25;
      if (j == 0 || (n == 1 && j == 11)) {
        char file[64];
        snprintf(file, sizeof file, "build/people%d-%d.bmp", n, j);
        if (SDL_SaveBMP(screen, file)) return 26;
      }
    }
    if (n == 1) {
      drawCounter(screen, Profile{}, true, true, &calendar);
      if (SDL_SaveBMP(screen, "build/calendar.bmp")) return 18;
    }
    printf("Map %d camera %d %d\n", n, cx, cy);
    const int moves[][2] = {{8, 0},   {0, -8},  {-11, 9},   {1, 1},
                            {-1, -1}, {-8, 0},  {639, 479}, {-640, -480},
                            {0, 0},   {-7, -3}, {12, 12}};
    for (int i = 0; i < 11; ++i) {
      cx += moves[i][0];
      cy += moves[i][1];
      bool walls = i < 8;
      drawMap(walls);
      if (!cache) return 7;
      static uint8_t actual[640 * 480 * 4];
      memcpy(actual, screen->pixels, sizeof actual);
      static uint8_t streamed[640 * 480 * 4];
      streamCache(streamed, 640 * 4, false);
      if (memcmp(actual, streamed, sizeof actual)) return 10;
      if (i == 3) {
        static uint8_t padded[480][720 * 4];
        memset(padded, 0xa5, sizeof padded);
        drawCounter(screen, Profile{}, true, true);
        streamCache(&padded[0][0], 720 * 4, true);
        for (int y = 0; y < 480; ++y) {
          if (memcmp(padded[y], (uint8_t*)screen->pixels + y * screen->pitch,
                     640 * 4))
            return 11;
          for (int x = 640 * 4; x < 720 * 4; ++x)
            if (padded[y][x] != 0xa5) return 12;
        }
      }
      renderRegion(screen, {0, 0, 640, 480}, cx, cy, walls);
      if (memcmp(actual, screen->pixels, sizeof actual)) {
        printf("Map %d mismatch at step %d\n", n, i);
        return 8;
      }
    }
  }
  if (!changeMap(1) || !calendar.freeBuild(true)) return 30;
  sandbox.begin();
  const Camera startView = sandbox.mapView;
  int originX = cx, originY = cy;
  // Partial-tile movement, no drift, and no snap when an editor closes.
  if (!sandbox.pan(276, 0, 16) || cx != originX + 4 || cy != originY) return 93;
  if (sandbox.pan(0, 0, 100) || cx != originX + 4) return 94;
  sandbox.focus();
  if (cx != originX + 4) return 95;
  for (int hz = 20; hz <= 100; hz += 20) {
    sandbox.mapView = startView;
    sandbox.focus();
    for (int i = 1; i <= hz; i++)
      sandbox.pan(276, -138, i * 1000 / hz - (i - 1) * 1000 / hz);
    if (cx != originX + 276 || cy != originY - 138) return 96;
    if (abs((sandbox.x - sandbox.y) * 32 - cx) > 32 ||
        abs((sandbox.x + sandbox.y) * 16 - cy) > 16)
      return 97;
  }
  for (int sign = -1; sign <= 1; sign += 2) {
    for (int i = 0; i < 100; i++) sandbox.pan(0, sign * 414, 100);
    if (sandbox.x != (sign < 0 ? 1 : 126) || sandbox.y != sandbox.x) return 98;
  }
  sandbox.home();
  sandbox.focus();
  if (cx != originX || cy != originY) return 99;
  printf(
      "Free Build smooth pan, release, limits and cursor alignment passed\n");
  drawMap(true);
  sandbox.draw();
  if (SDL_SaveBMP(screen, "build/plan.bmp") || !sandbox.place() ||
      sandbox.place())
    return 31;
  drawMap(true);
  sandbox.draw();
  if (SDL_SaveBMP(screen, "build/office.bmp")) return 32;
  int door = sandbox.threshold(sandbox.rooms[0]);
  if (sandbox.canStep(door - 1, door - 129) || !sandbox.visit() ||
      sandbox.canStep(door, door - 128) || sandbox.remove() || sandbox.visit())
    return 37;
  int cues = 0;
  for (int i = 1; i <= 39; ++i) {
    Uint32 target = (i * 1000 + 14) / 15;
    if (!sandbox.advance(target - sandbox.elapsed) || sandbox.phase != i)
      return 44;
    doorAudio.cue(sandbox.phase);
    if (i == 5 || i == 15 || i == 25 || i == 31) ++cues;
    // Render exactly one animation interval, including overlapping cues.
    Sint16 audio[6400];
    DoorAudio::mix(&doorAudio, (Uint8*)audio, sizeof audio);
    int loud = 0;
    for (int j = 0; j < 6400; j += 2) {
      if (audio[j] != audio[j + 1]) return 42;
      loud += audio[j] != 0;
    }
    if ((i == 5 || i == 15 || i == 25 || i == 31) && !loud) return 43;
    if (i == 31 && (doorAudio.clips[0].position != 7 * 3200 * 147 ||
                    doorAudio.clips[1].position != 3200 * 147))
      return 50;
    if (i == 16 && sandbox.visitor != door - 128) return 38;
    if (i == 34 && sandbox.visitor != door) return 39;
    renderRegion(screen, {0, 0, 640, 480}, cx, cy, true);
    sandbox.draw();
    if (i == 8 || i == 19 || i == 29) {
      char path[50];
      snprintf(path, sizeof path, "build/door%d.bmp", i);
      if (SDL_SaveBMP(screen, path)) return 40;
    }
  }
  if (sandbox.elapsed != 2600 || !sandbox.canStep(door, door - 128) ||
      sandbox.busy >= 0 || cues != 4)
    return 41;
  for (auto& clip : doorAudio.clips)
    if (clip.position < clip.count * 320) return 51;
  printf("Door entry, exit and overlapping stereo cues passed\n");
  sandbox.enterOffice();
  sandbox.focus();
  auto testRoom = sandbox.rooms[0];
  auto& office = sandbox.offices[0];
  auto put = [&](int type, int pos, int dir) {
    sandbox.x = testRoom.x + pos % 8;
    sandbox.y = testRoom.y + pos / 8;
    sandbox.choice = type;
    sandbox.rotation = dir;
    if (!sandbox.allowed()) return false;
    sandbox.officeButton(SDL_CONTROLLER_BUTTON_A);
    return true;
  };
  for (int k = 0; k < 3; k++) {
    if (!put(k, 9, 0)) return 58;
    for (int dir = 1; dir <= 4; dir++) {
      sandbox.officeButton(SDL_CONTROLLER_BUTTON_Y);
      if (office.items[k].dir != dir % 4) return 59;
    }
    sandbox.officeButton(SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
  }
  if (put(1, 26, 2) || !put(0, 1, 0) || put(1, 1, 0) || !put(1, 3, 0) ||
      !put(2, 24, 0) || put(3, 11, 0))
    return 52;
  sandbox.x = testRoom.x + 1;
  sandbox.y = testRoom.y;
  sandbox.officeButton(SDL_CONTROLLER_BUTTON_Y);
  if (office.items[0].dir != 0) return 60;
  for (int profile = 0; profile < 2; profile++) {
    if (!put(4 + profile, 17, 0) || put(5 - profile, 16, 0) ||
        office.items[4].dir != profile)
      return 53;
    int seen = 0;
    for (int i = 0;
         i < 1200 && sandbox.staff[0].stage >= 0 && sandbox.staff[0].cycles < 2;
         i++) {
      auto& gp = sandbox.staff[0];
      seen |= 1 << gp.stage;
      if ((gp.stage == 1 && gp.frame == 5) ||
          (gp.stage == 4 && gp.frame == 1)) {
        renderRegion(screen, {0, 0, 640, 480}, cx, cy, true);
        sandbox.draw();
        char path[64];
        snprintf(path, sizeof path, "build/gp%d-%d.bmp", profile + 1, gp.stage);
        if (SDL_SaveBMP(screen, path)) return 54;
      }
      sandbox.tickOffices(50);
    }
    if (seen != 63 || sandbox.staff[0].cycles != 2) return 55;
    auto& visit = sandbox.consult;
    office.items[2].dir = profile;
    if (!office.valid(4, 26)) return 78;
    sandbox.officeButton(SDL_CONTROLLER_BUTTON_A);
    sandbox.officeButton(SDL_CONTROLLER_BUTTON_B);
    if (visit.active() || sandbox.furnish != 0) return 79;
    for (int n = 0; n < 2; n++) {
      int completed = visit.completed;
      if (visit.patient != n) sandbox.officeButton(SDL_CONTROLLER_BUTTON_X);
      for (int id = 9; id <= 10; id++) doorAudio.clips[id].position = 1;
      sandbox.officeButton(SDL_CONTROLLER_BUTTON_A);
      if (visit.state != Consultation::Waiting || visit.patient != n) return 80;
      bool spoke = false, responded = false;
      int phases = 0;
      for (int j = 0; j < 2000 && visit.active(); j++) {
        int bit = 1 << visit.state;
        if (!(phases & bit)) {
          sandbox.officeButton(SDL_CONTROLLER_BUTTON_A);
          sandbox.officeButton(SDL_CONTROLLER_BUTTON_X);
          if (visit.patient != n || !visit.active()) return 81;
          if (visit.state == Consultation::Seated &&
              visit.tile != office.items[2].pos)
            return 82;
          if (visit.state == Consultation::Leaving && visit.tile != 26)
            return 83;
          if (profile == n) {
            renderRegion(screen, {0, 0, 640, 480}, cx, cy, true);
            sandbox.draw();
            char path[64];
            snprintf(path, sizeof path, "build/visit%d-%d.bmp", n,
                     int(visit.state));
            if (SDL_SaveBMP(screen, path)) return 84;
          }
        }
        if (visit.state == Consultation::Seated) {
          auto& gp = sandbox.staff[0];
          if (!gp.consulting || gp.anim < 98 || gp.anim > 105) return 131;
          spoke |= visit.talking();
          responded |= (gp.anim - 98) % 4 >= 2;
        }
        phases |= bit;
        sandbox.tickOffices(33);
      }
      if (!responded || (profile && !spoke)) return 132;
      if (phases != 4094 || visit.active() ||
          visit.completed != completed + 1 || doorAudio.clips[9].position ||
          doorAudio.clips[10].position)
        return 85;
    }
    sandbox.officeButton(SDL_CONTROLLER_BUTTON_Y);
    auto& hall = sandbox.hall;
    auto doorEdge = sandbox.edge(testRoom, testRoom.door);
    if (hall.mode != FreeBuild::Hall::Placing || hall.length != 1) return 86;
    sandbox.move(0, -1, 1000);
    sandbox.officeButton(SDL_CONTROLLER_BUTTON_A);
    if (hall.length || visit.active()) return 87;
    for (int t = 0; t < 16384 && hall.length < 4; t++) {
      if (!hall.visible(t)) continue;
      hall.cursor = t;
      sandbox.routeToOffice();
    }
    if (hall.length < 4 || hall.path[hall.length - 1] != doorEdge.outside)
      return 88;
    for (int k = 1; k < hall.length; k++)
      if (!sandbox.canStep(hall.path[k - 1], hall.path[k])) return 89;
    sandbox.officeButton(SDL_CONTROLLER_BUTTON_A);
    int before = visit.completed;
    bool walkedOut = false;
    for (int j = 0; j < 2000 && hall.mode != FreeBuild::Hall::Idle; j++) {
      if (hall.mode == FreeBuild::Hall::Leaving) walkedOut = true;
      sandbox.tickOffices(50);
    }
    if (!walkedOut || visit.active() || visit.completed != before + 1 ||
        hall.index != 0)
      return 90;
    if (profile == 1) {
      auto& rec = sandbox.reception;
      sandbox.furnish = -1;
      rec.editing = true;
      // Find an accessible desk site near the entrance to this office.
      int site = 0;
      for (int dy = -4; dy <= 4 && !site; dy++)
        for (int dx = -4; dx <= 4 && !site; dx++) {
          int t = doorEdge.outside + 128 * dy + dx;
          if (rec.valid(sandbox, t, 0) && rec.clear(sandbox, t - 256) &&
              rec.clear(sandbox, t - 384))
            site = t;
        }
      if (!site || rec.valid(sandbox, doorEdge.outside, 0)) return 100;
      sandbox.x = site % 128;
      sandbox.y = site / 128;
      sandbox.mapView.reset(People::worldX(site), People::worldY(site));
      sandbox.focus();
      for (int dir = 0; dir < 4; dir++) {
        rec.button(sandbox, SDL_CONTROLLER_BUTTON_A);
        auto& d = rec.desks[0];
        if (d.tile != site || d.dir != dir || rec.valid(sandbox, site, dir))
          return 101;
        rec.button(sandbox, SDL_CONTROLLER_BUTTON_A);
        for (int j = 0; j < 10; j++) sandbox.tickOffices(50);
        renderRegion(screen, {0, 0, 640, 480}, cx, cy, true);
        sandbox.draw();
        char path[64];
        snprintf(path, sizeof path, "build/desk%d.bmp", dir);
        if (SDL_SaveBMP(screen, path)) return 102;
        rec.undo(d);
        rec.undo(d);
        rec.button(sandbox, SDL_CONTROLLER_BUTTON_Y);
      }
      rec.button(sandbox, SDL_CONTROLLER_BUTTON_A);
      rec.button(sandbox, SDL_CONTROLLER_BUTTON_A);
      auto& d = rec.desks[0];
      for (int j = 0; j < 3; j++) {
        rec.button(sandbox, SDL_CONTROLLER_BUTTON_A);
        rec.button(sandbox, SDL_CONTROLLER_BUTTON_X);
      }
      if (d.count != 3) return 103;
      for (int j = 0; j < 10; j++) sandbox.tickOffices(50);
      renderRegion(screen, {0, 0, 640, 480}, cx, cy, true);
      sandbox.draw();
      if (SDL_SaveBMP(screen, "build/checkin.bmp")) return 116;
      // An unstaffed office cannot receive patients.
      int savedStage = sandbox.staff[0].stage;
      sandbox.staff[0].stage = -1;
      for (int j = 0; j < 80; j++) sandbox.tickOffices(50);
      if (!d.waiting || d.served) return 104;
      renderRegion(screen, {0, 0, 640, 480}, cx, cy, true);
      sandbox.draw();
      if (SDL_SaveBMP(screen, "build/reception.bmp")) return 105;
      sandbox.staff[0].stage = savedStage;
      int served = 0;
      for (int j = 0; j < 6000 && rec.finished < 3; j++) {
        sandbox.tickOffices(50);
        if (served != d.served) {
          if (rec.trips[0].visit.patient != served % 2) return 106;
          if (served == 0) {
            renderRegion(screen, {0, 0, 640, 480}, cx, cy, true);
            sandbox.draw();
            if (SDL_SaveBMP(screen, "build/referral.bmp")) return 117;
          }
          served++;
        }
      }
      if (rec.finished != 3 || d.count || served != 3) return 107;
      for (auto id : rec.traffic)
        if (id) return 108;
      rec.undo(d);
      rec.undo(d);
      // A full queue rejects patient 21. White removes the tail first.
      bool full = false;
      for (int t = 129; t < 16255 && !full; t++) {
        if (!rec.valid(sandbox, t, 0) || !rec.place(sandbox, t)) continue;
        d.staffed = true;
        while (rec.add(sandbox, d)) {
        }
        full = d.count == 20;
        if (full && rec.add(sandbox, d)) return 109;
        while (d.count) rec.undo(d);
        rec.undo(d);
        rec.undo(d);
      }
      if (!full) return 110;
      // Two offices should accept independent referrals concurrently.
      sandbox.type = 0;
      sandbox.home();
      if (!sandbox.place()) return 111;
      auto& second = sandbox.rooms[1];
      auto& copy = sandbox.offices[1];
      copy = office;
      if (!copy.valid(second.size, sandbox.entry(second, second.door)))
        return 112;
      sandbox.staff[1].start(copy, second.size);
      bool placed = false;
      for (int t = 0; t < 16384 && !placed; t++) {
        if (!rec.valid(sandbox, t, 0) || !rec.clear(sandbox, t - 256) ||
            !rec.place(sandbox, t))
          continue;
        d.staffed = true;
        if (rec.add(sandbox, d) && rec.add(sandbox, d))
          placed = true;
        else {
          while (d.count) rec.undo(d);
          rec.undo(d);
          rec.undo(d);
        }
      }
      if (!placed) return 113;
      bool together = false;
      for (int j = 0; j < 3000 && rec.finished < 5; j++) {
        sandbox.tickOffices(50);
        if (rec.trips[0].active() && rec.trips[1].active()) together = true;
      }
      if (!together || rec.finished != 5) return 114;
      if (!sandbox.remove()) return 115;
      // The manual selector must never constrain automatic arrivals.
      rec.mode = 3;
      int seen = 0, previous = 0;
      bool repeat = false;
      for (int k = 0; k < 120; k++) {
        rec.arrivals = true;
        rec.arrivalTime = 7999;
        sandbox.tickOffices(1);
        rec.arrivals = false;
        if (!rec.approaching(d) ||
            !(People::cell(rec.inbound(d).path[0])[7] & 16) || d.count != 1 ||
            d.illness[0] < 1 || d.illness[0] > 3 ||
            (d.illness[0] == 3 && d.patients[0]))
          return 120;
        seen |= 1 << d.illness[0];
        repeat |= previous == d.illness[0];
        previous = d.illness[0];
        rec.undo(d);
      }
      if (seen != 14 || !repeat) return 121;
      rec.editing = false;
      SDL_FillRect(screen, nullptr, 0x406070);
      for (int id = 0; id < 15; id++) {
        const int poses[] = {77, 78, 78, 79,  80,  80, 80, 81,
                             84, 94, 98, 100, 100, 99, 101};
        const int frames[] = {0, 13, 20, 25, 0, 19, 37, 13,
                              0, 2,  0,  0,  1, 0,  0};
        officeArt.paint(screen, {0, 0, 640, 480}, 64 + (id % 5) * 128,
                        110 + (id / 5) * 155, poses[id], frames[id], false);
      }
      if (SDL_SaveBMP(screen, "build/poses14.bmp")) return 135;
      sandbox.menu.open = true;
      sandbox.point(100, -100, 100);
      renderRegion(screen, {0, 0, 640, 480}, cx, cy, true);
      sandbox.draw();
      if (SDL_SaveBMP(screen, "build/menu14.bmp")) return 122;
      sandbox.menu.open = false;
      // Shared north and west faces must be independent of build order.
      auto savedRoom = sandbox.rooms[0];
      for (int axis = 1; axis <= 2; axis++)
        for (int reverse = 0; reverse < 2; reverse++)
          for (int blue = 0; blue < 2; blue++) {
            sandbox.count = 2;
            sandbox.rooms[reverse] = {40, 40, 4, blue ? 3 : 0, 0};
            sandbox.rooms[1 - reverse] = {40 - (axis == 2 ? 4 : 0),
                                          40 - (axis == 1 ? 4 : 0), 4,
                                          blue ? 0 : 3, 4};
            sandbox.rebuild();
            for (int offset = 0; offset < 4; offset++) {
              int t = 40 * 129 + offset * (axis == 1 ? 1 : 128);
              if (sandbox.tiles[t][axis] != (blue ? 86 : 82) + axis - 1)
                return 140;
            }
          }
      sandbox.count = 1;
      sandbox.rooms[0] = savedRoom;
      sandbox.rebuild();
      printf("Shared walls passed in both build orders and orientations\n");
      for (int k = 1; k <= 2; k++) {
        sandbox.type = k == 1 ? 1 : 3;
        sandbox.home();
        if (!sandbox.place()) return 123;
        auto room = sandbox.rooms[k];
        int base = room.y * 128 + room.x;
        if (sandbox.tiles[base][1] != (k == 1 ? 82 : 86) ||
            sandbox.tiles[base][2] != (k == 1 ? 83 : 87))
          return 133;
        if (k == 2) {
          sandbox.rooms[k].windows = 255u & ~(1u << room.door);
          sandbox.rebuild();
          for (int pos = 0; pos < 8; pos++)
            if (pos != room.door) {
              auto edge = sandbox.edge(room, pos);
              if (!sandbox.tiles[edge.outside][0] &&
                  sandbox.tiles[edge.tile()][edge.layer()] !=
                      135 + edge.layer())
                return 134;
            }
          sandbox.rooms[k].windows = 0;
          sandbox.rebuild();
        }
      }
      // A reserved visit must not cut holes in a wall. Compare before
      // the actor arrives, so there are no moving sprites in the images.
      static Uint32 idleView[480][640];
      for (int i = 0; i < 3; i++) {
        auto& room = sandbox.rooms[i];
        int original = room.door;
        for (int slot = 0; slot < 8; slot++) {
          room.door = slot;
          sandbox.rebuild();
          int vx = (room.x - room.y) * 32, vy = (room.x + room.y + 3) * 16;
          renderRegion(screen, {0, 0, 640, 480}, vx, vy, true);
          for (int y = 0; y < 480; y++)
            memcpy(idleView[y], (Uint8*)screen->pixels + y * screen->pitch,
                   640 * 4);
          auto& trip = rec.trips[i];
          auto saved = trip;
          trip.visit.state = Consultation::Waiting;
          trip.index = 0;
          trip.n = 2;
          renderRegion(screen, {0, 0, 640, 480}, vx, vy, true);
          for (int y = 0; y < 480; y++)
            if (memcmp(idleView[y], (Uint8*)screen->pixels + y * screen->pitch,
                       640 * 4))
              return 156;
          trip = saved;
        }
        room.door = original;
        sandbox.rebuild();
      }
      printf("24 door placements retained the same walls during referrals\n");
      rec.editing = false;
      int seat = 0;
      for (int disease = 1; disease <= 3; disease++) {
        if (disease == 3) {
          int outside =
              sandbox.edge(sandbox.rooms[0], sandbox.rooms[0].door).outside;
          for (int radius = 2; radius < 10 && !seat; radius++)
            for (int dy = -radius; dy <= radius && !seat; dy++)
              for (int dx = -radius; dx <= radius && !seat; dx++) {
                int t = outside + 128 * dy + dx;
                rec.facing = 1;
                if (!rec.benchValid(sandbox, t)) continue;
                sandbox.x = t % 128;
                sandbox.y = t / 128;
                rec.benchButton(sandbox, SDL_CONTROLLER_BUTTON_A);
                seat = t;
              }
          if (!seat || !rec.bench[seat]) return 142;
        }
        rec.mode = disease;
        rec.patient = disease == 1 ? 0 : 1;
        if (!rec.add(sandbox, d) || (disease == 3 && d.patients[0])) return 124;
        auto& incoming = rec.inbound(d);
        if (!incoming.moving() || incoming.path[incoming.n - 1] != d.front() ||
            incoming.visit.enlarged != (disease == 3))
          return 138;
        if (disease == 3) {
          int t = incoming.path[0];
          cx = People::worldX(t);
          cy = People::worldY(t);
          renderRegion(screen, {0, 0, 640, 480}, cx, cy, true);
          if (SDL_SaveBMP(screen, "build/arrival14.bmp")) return 139;
        }
        int id = disease == 3 ? 2 : 1;
        auto r = sandbox.rooms[id];
        sandbox.x = r.x + 1;
        sandbox.y = r.y + 1;
        cx = (r.x - r.y) * 32;
        cy = (r.x + r.y + r.size - 1) * 16;
        sandbox.menu.x = 530000;
        sandbox.menu.y = 340000;
        bool shot = false;
        for (int j = 0; j < 7000 && rec.departed < disease; j++) {
          sandbox.tickOffices(50);
          if (rec.diagnosed == disease && !sandbox.clinics[id].origin) {
            auto& gp = sandbox.staff[0];
            Uint32 oldCycles = gp.cycles;
            for (int delay = 0; delay < 800; delay++) sandbox.tickOffices(50);
            if (rec.trips[0].active() || gp.cycles == oldCycles ||
                !rec.trips[Reception::firstWait].active())
              return 141;
            if (seat) {
              if (!rec.standing[seat]) return 143;
              sandbox.x = seat % 128;
              sandbox.y = seat / 128;
              rec.benchButton(sandbox, SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
              if (!rec.bench[seat]) return 144;
              int oldX = cx, oldY = cy;
              cx = People::worldX(seat);
              cy = People::worldY(seat);
              renderRegion(screen, {0, 0, 640, 480}, cx, cy, true);
              if (SDL_SaveBMP(screen, "build/bench14a.bmp")) return 145;
              cx = oldX;
              cy = oldY;
              sandbox.x = r.x + 1;
              sandbox.y = r.y + 1;
            }
            if (!sandbox.equip(id)) return 125;
            auto& clinic = sandbox.clinics[id];
            for (int f = 0; f < 11; f++)
              clinic.meander(r.size, sandbox.entry(r, r.door), 50, false);
            if (clinic.tile == clinic.worker()) return 147;
          }
          auto& v = rec.trips[id].visit;
          if (v.state == Consultation::Seated && !shot &&
              sandbox.clinics[id].step == (id == 2 ? 1 : 3)) {
            if (sandbox.clinics[id].tile != sandbox.clinics[id].worker())
              return 148;
            if (v.enlarged != (id == 2)) return 126;
            renderRegion(screen, {0, 0, 640, 480}, cx, cy, true);
            sandbox.draw();
            char file[64];
            snprintf(file, sizeof file, "build/clinic%d.bmp", disease);
            if (SDL_SaveBMP(screen, file)) return 127;
            shot = true;
          }
          if (v.state == Consultation::Return && v.enlarged) return 128;
        }
        printf("Case %d diagnosed %d cured %d departed %d\n", disease,
               rec.diagnosed, rec.cured, rec.departed);
        if (!shot || rec.departed != disease || rec.diagnosed != disease ||
            rec.cured != disease)
          return 129;
      }
      sandbox.x = seat % 128;
      sandbox.y = seat / 128;
      rec.benchButton(sandbox, SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
      if (rec.benches || rec.standing[seat]) return 146;
      printf(
          "GP activity, standing wait, bench reservation and treatment "
          "transfer passed\n");
      // Queue a second Pharmacy patient before the first has left.
      // A long walk to the map exit must not reserve the treatment room.
      auto& rx = rec.trips[1];
      int doorTile =
          sandbox.edge(sandbox.rooms[1], sandbox.rooms[1].door).outside;
      rx.visit.state = Consultation::Depart;
      rx.visit.patient = 0;
      rx.disease = 1;
      rx.index = rx.units = rx.retry = 0;
      rx.n = 1;
      int wait = Reception::firstWait;
      int start = sandbox.edge(sandbox.rooms[0], sandbox.rooms[0].door).outside;
      if (!rec.route(sandbox, start, Reception::queueGoal, 2, 1, wait))
        return 149;
      for (int f = 0; f < 5000 && rec.trips[wait].moving(); f++)
        rec.tick(sandbox, 50);
      if (!rec.trips[wait].active()) return 150;
      rec.followUp(sandbox, 1, 50);
      if (rx.active() || !rec.leaving || !rec.homePath[doorTile]) return 151;
      rec.tick(sandbox, 50);
      if (!rx.active() || rx.disease != 2 || !rec.leaving) return 152;
      for (int f = 0; f < 5000 && (rx.active() || rec.leaving); f++)
        sandbox.tickOffices(50);
      if (rec.leaving || rx.active() || rec.departed != 5) return 153;
      for (auto n : rec.homePath)
        if (n) return 154;
      for (auto n : rec.homeAt)
        if (n) return 155;
      rec.departed = rec.cured = 3;
      printf(
          "Pharmacy accepted next referral during previous patient's walk "
          "home\n");
      // Overlapping traffic with repeated random diseases must drain cleanly.
      rec.arrivals = true;
      int admitted = d.served;
      for (int j = 0; j < 24000; j++) {
        sandbox.tickOffices(50);
        if (d.served + d.count >= admitted + 12) rec.arrivals = false;
        if (rec.departed >= 15) break;
      }
      printf("Mixed run: served %d diagnosed %d cured %d departed %d\n",
             d.served - admitted, rec.diagnosed, rec.cured, rec.departed);
      if (rec.departed != 15 || rec.diagnosed != 15 || rec.cured != 15 ||
          d.count)
        return 136;
      for (auto t : rec.traffic)
        if (t) return 137;
      for (int i = 2; i >= 1; i--) {
        sandbox.x = sandbox.rooms[i].x;
        sandbox.y = sandbox.rooms[i].y;
        if (!sandbox.remove()) return 130;
      }
      sandbox.menu.x = 320000;
      sandbox.menu.y = 240000;
      sandbox.type = rec.mode = rec.patient = 0;
      rec.undo(d);
      rec.undo(d);
      printf("20-person limit and parallel GP visits passed\n");
      rec.editing = false;
      sandbox.x = testRoom.x + 1;
      sandbox.y = testRoom.y + 2;
      sandbox.mapView.reset(People::worldX(128 * sandbox.y + sandbox.x),
                            People::worldY(128 * sandbox.y + sandbox.x));
      sandbox.furnish = 0;
      printf(
          "Reception rotation, staffing, waiting, FIFO and three GP referrals "
          "passed\n");
    }
    office.items[2].dir = 0;
    sandbox.officeButton(SDL_CONTROLLER_BUTTON_B);
    if (sandbox.furnish != -1 || sandbox.staff[0].stage < 0) return 61;
    sandbox.enterOffice();
    sandbox.officeButton(SDL_CONTROLLER_BUTTON_START);
    sandbox.x = testRoom.x + 1;
    sandbox.y = testRoom.y + 2;
    sandbox.officeButton(SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
    if (office.items[4].pos >= 0) return 56;
  }
  printf(
      "GP consultations, chair cues, repeat admission and cancellation "
      "passed\n");
  // Exercise both mirrored and unmirrored work animations in a larger office.
  for (int d = 0; d < 4; d++) {
    Office rotated{};
    rotated.items[0] = {18, d};
    rotated.items[1] = {36, d};
    rotated.items[2] = {0, 1};
    rotated.items[4] = {32, d % 2};
    if (!rotated.valid(6, 43)) return 62;
    GPCycle worker{};
    worker.start(rotated, 6);
    for (int n = 0; n < 5000 && worker.cycles < 12; n++) {
      if (worker.stage < 0) return 63;
      if (worker.stage == 1 &&
          worker.anim != 7 + 11 * (d % 2) + (d == 1 || d == 2))
        return 64;
      worker.tick(rotated, 6, 100);
    }
    if (worker.cycles != 12) return 65;
    // Exercise all chair orientations, including the mirrored animations.
    rotated.items[2] = {12, d};
    for (int patient = 0; patient < 2; patient++) {
      Consultation visit{};
      visit.patient = patient;
      if (!visit.admit(rotated, 6, 43, d >= 2, worker)) return 91;
      for (int j = 0; j < 1600 && visit.active(); j++) {
        worker.tick(rotated, 6, 50, true);
        visit.tick(rotated, 6, worker, 50);
      }
      if (visit.completed != 1 || visit.tile != 43) return 92;
    }
  }
  for (int i = 2; i < 9; i++)
    if (doorAudio.clips[i].position != 0) return 57;
  // Exercise three desk loops per orientation with 60 Hz updates and stereo
  // audio.
  for (auto& clip : doorAudio.clips) clip.position = clip.count * 320;
  for (int profile = 0; profile < 2; profile++)
    for (int east = 0; east < 2; east++) {
      for (auto& tail : doorAudio.tails) tail = {};
      Office room{};
      room.items[0] = {9, east};
      GPCycle typing{};
      typing.stage = 4;
      typing.profile = profile;
      typing.deskLoops = 100;
      typing.anim = 11 + east + profile * 11;
      auto& key = doorAudio.clips[5];
      key.position = key.count * 320;
      static Sint16 samples[1600];
      int presses = 0;
      int frames = officeArt.length[typing.anim];
      for (int i = 0; i < 3 * frames * 4; i++) {
        Uint32 oldRate = key.rate;
        // Isolate the typing rhythm from the occasional scratch animation.
        if (typing.frame + 1 == officeArt.length[typing.anim]) typing.seed = 1;
        if (i == 0)
          typing.cue();
        else
          typing.tick(room, 4,
                      (i * 1000 + 59) / 60 - ((i - 1) * 1000 + 59) / 60);
        if (typing.frame != (i / 4) % officeArt.length[typing.anim]) return 66;
        int pose = typing.frame;
        bool strike = i % 4 == 0 && (pose == 0 || pose == 2 ||
                                     (east && (pose == 5 || pose == 8)));
        if (strike) {
          if (key.position != 0 || key.rate == oldRate || key.rate < 133 ||
              key.rate > 161)
            return 67;
          if (east && i > 0 && pose == 0) {
            bool retained = false;
            for (auto& tail : doorAudio.tails)
              if (tail.samples == key.samples &&
                  tail.position == 3200 * oldRate)
                retained = true;
            if (!retained) return 68;
          }
          presses++;
        } else if (key.rate != oldRate)
          return 69;
        DoorAudio::mix(&doorAudio, (Uint8*)samples, sizeof samples);
        bool heard = false;
        for (int j = 0; j < 1600; j += 2) {
          if (samples[j] != samples[j + 1]) return 70;
          heard |= samples[j] != 0;
        }
        if (strike && !heard) return 71;
      }
      if (presses != (east ? 12 : 6)) return 72;
      typing.anim = 29 + profile;
      for (int f = 0; f < officeArt.length[typing.anim]; f++) {
        typing.frame = f;
        typing.cue();
        if (!key.position) return 73;
      }
    }
  // Check cabinet frame boundaries and sound events for both doctor sprites.
  for (int profile = 0; profile < 2; profile++)
    for (int east = 0; east < 2; east++) {
      Office room{};
      room.items[0] = {9, 0};
      room.items[1] = {3, east};
      GPCycle worker{};
      worker.profile = profile;
      worker.tile = Office::use(1, room.items[1]);
      worker.stage = 0;
      worker.prepare(room, 4);
      int count = east ? 14 : 10;
      for (int f = 0; f < count; f++) {
        if (worker.stage != 1 || worker.frame != f) return 74;
        doorAudio.clips[2].position = doorAudio.clips[3].position = 1;
        worker.tick(room, 4, 99);
        if (worker.frame != f || doorAudio.clips[2].position != 1 ||
            doorAudio.clips[3].position != 1)
          return 75;
        worker.tick(room, 4, 1);
        if ((doorAudio.clips[2].position == 0) != (f + 1 == (east ? 4 : 3)) ||
            (doorAudio.clips[3].position == 0) != (f + 1 == (east ? 13 : 8)))
          return 76;
      }
      if (worker.stage != 2 || worker.units != 0) return 77;
    }
  printf(
      "15 FPS desk hand poses, varied pitch, 10 FPS cabinet and sound cues "
      "passed\n");
  sandbox.officeButton(SDL_CONTROLLER_BUTTON_B);
  printf(
      "GP furniture, both doctor profiles, occupancy, routes and audio cues "
      "passed\n");
  doorAudio.close();
  if (!sandbox.remove() || sandbox.count || sandbox.valid({0, 0, 4, 0}))
    return 33;
  // Find both a fully open site and one against a hospital wall.
  bool open = false, flush = false;
  for (int y = 2; y < 123 && !(open && flush); ++y)
    for (int x = 2; x < 123; ++x) {
      sandbox.x = x;
      sandbox.y = y;
      auto r = sandbox.plan();
      int blocked = -1;
      for (int p = 0; p < 8; ++p) {
        auto e = sandbox.edge(r, p);
        if (!People::linked(e.inside, e.outside - e.inside)) blocked = p;
      }
      if ((blocked >= 0 ? flush : open) || !sandbox.place()) continue;
      sandbox.edit = 0;
      auto& room = sandbox.rooms[0];
      int start = room.door;
      sandbox.slot = start;
      if (sandbox.editWall(false)) return 41;
      if (blocked >= 0) {
        sandbox.slot = blocked;
        if (sandbox.editWall(true) || sandbox.editWall(false) ||
            room.door != start)
          return 42;
        flush = true;
      } else {
        if (!testCabinets()) return 118;
        for (int i = 1; i <= 8; ++i) {
          sandbox.slot = (start + i) % 8;
          auto e = sandbox.edge(room, sandbox.slot);
          if (!sandbox.editWall(false) || sandbox.editWall(true) ||
              sandbox.canStep(e.inside, e.outside) ||
              !sandbox.editWall(false) || !sandbox.editWall(true) ||
              !sandbox.visit())
            return 43;
          sandbox.advance(1100);
          if (sandbox.visitor != e.inside) return 44;
          sandbox.advance(1500);
          if (!sandbox.canStep(e.inside, e.outside)) return 45;
        }
        sandbox.slot = 2;
        if (!sandbox.editWall(false)) return 46;
        sandbox.focus();
        drawMap(true);
        sandbox.draw();
        if (SDL_SaveBMP(screen, "build/walls.bmp")) return 47;
        open = true;
      }
      sandbox.edit = -1;
      if (!sandbox.remove()) return 48;
    }
  if (!open || !flush) return 49;
  printf("Wall and door tests passed\n");
  for (int i = 0; i < 3; ++i) {
    sandbox.type = i;
    sandbox.home();
    if (!sandbox.place()) return 34;
  }
  sandbox.active = false;
  if (!calendar.freeBuild(false) || !changeMap(1) ||
      lua_gettop(calendar.vm) != 1)
    return 35;
  drawMap(true);
  if (SDL_SaveBMP(screen, "build/restored.bmp")) return 36;
  printf("Free Build placement, removal and return passed\n");
  MemoryRun run;
  while (run.count < 600)
    if (!run.step()) return 23;
  run.show();
  if (SDL_SaveBMP(screen, "build/memory.bmp")) return 24;
  DWORD initial = 0, finalCount = 0;
  if (!GetProcessHandleCount(GetCurrentProcess(), &initial)) return 19;
  for (int i = 0; i < 1200; ++i) {
    if (!changeMap(1 + i % 12, i >= 600) || !calendar.tick(0, true)) return 20;
    drawMap(true);
  }
  if (readAsset(ROOT "LEVEL.L3", packed, 1) ||
      !GetProcessHandleCount(GetCurrentProcess(), &finalCount))
    return 21;
  printf("1200 switches, Windows handles %lu -> %lu\n", initial, finalCount);
  if (finalCount > initial) return 22;
  calendar.close();
  return 0;
}
#endif
#ifdef NXDK
static int fail() {
  debugPrint("CorsixTH test failed\n%s\n%s\n", problem, SDL_GetError());
  SDL_Delay(15000);
  return 1;
}

extern "C" int main() {
  XVideoSetMode(640, 480, 32, REFRESH_DEFAULT);
  problem = "SDL startup";
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER)) return fail();
  SDL_Window* window =
      SDL_CreateWindow("CorsixTH", 0, 0, 640, 480, SDL_WINDOW_SHOWN);
  if (!window || !(screen = SDL_GetWindowSurface(window))) return fail();
  int number = 1;
  if (!initAssets() || !changeMap(number)) return fail();
  sandbox.reception.mode = 4;
  sandbox.reception.randomState = SDL_GetTicks() | 1u;
  people.reset();
  int pointerX = 320000, pointerY = 240000;
  bool actors = true;
  problem = calendar.message;
  if (!calendar.init()) return fail();
  // A missing audio device must not disable the viewer.
  if (!doorAudio.start()) debugPrint("Audio unavailable: %s\n", SDL_GetError());
  SDL_GameController* pad = nullptr;
  bool titleMode = true, dirty = true, walls = true, running = true;
  bool counter = false, showClock = true, cached = true;
  bool direct = true;
  MemoryRun run;
  Profile profile;
  Uint64 frequency = SDL_GetPerformanceFrequency();
  Uint32 previous = SDL_GetTicks();
  while (running) {
    Uint64 frameStart = SDL_GetPerformanceCounter();
    Uint32 start = SDL_GetTicks();
    Uint32 dt = start - previous;
    previous = start;
    FrameTimes times;
    bool sampling = false;
    bool wasTitle = titleMode;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_QUIT) running = false;
      if (event.type == SDL_CONTROLLERDEVICEADDED && !pad)
        pad = SDL_GameControllerOpen(event.cdevice.which);
      if (event.type == SDL_CONTROLLERDEVICEREMOVED && pad &&
          !SDL_GameControllerGetAttached(pad)) {
        SDL_GameControllerClose(pad);
        pad = nullptr;
      }
      if (event.type != SDL_CONTROLLERBUTTONDOWN) continue;
      dirty = true;
      profile = {};
      int button = event.cbutton.button;
      if (sandbox.active) {
        if (sandbox.busy >= 0 && button != SDL_CONTROLLER_BUTTON_B) continue;
        if (sandbox.menu.open) {
          sandbox.menu.button(sandbox, button);
          if (!sandbox.menu.open) {
            sandbox.menu.x = pointerX;
            sandbox.menu.y = pointerY;
            sandbox.focus();
          }
          continue;
        }
        if (sandbox.furnish >= 0) {
          sandbox.officeButton(button);
          sandbox.focus();
          continue;
        }
        if (sandbox.edit >= 0) {
          int n = 4 * (sandbox.rooms[sandbox.edit].size - 2);
          switch (button) {
            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
            case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
              sandbox.slot = (sandbox.slot + 1) % n;
              break;
            case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
            case SDL_CONTROLLER_BUTTON_DPAD_UP:
              sandbox.slot = (sandbox.slot + n - 1) % n;
              break;
            case SDL_CONTROLLER_BUTTON_A:
              sandbox.editWall(true);
              break;
            case SDL_CONTROLLER_BUTTON_X:
              sandbox.editWall(false);
              break;
            case SDL_CONTROLLER_BUTTON_B:
              sandbox.edit = -1;
              break;
          }
          sandbox.focus();
          continue;
        }
        if (sandbox.reception.benching) {
          sandbox.reception.benchButton(sandbox, button);
          continue;
        }
        if (sandbox.reception.editing) {
          sandbox.reception.button(sandbox, button);
          continue;
        }
        switch (button) {
          case SDL_CONTROLLER_BUTTON_LEFTSTICK:
            sandbox.reception.editing = true;
            break;
          case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
            pointerX = sandbox.menu.x;
            pointerY = sandbox.menu.y;
            sandbox.menu.open = true;
            doorAudio.play(11);
            break;
          case SDL_CONTROLLER_BUTTON_A:
            if (sandbox.selected() >= 0)
              sandbox.visit();
            else
              sandbox.place();
            break;
          case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
            sandbox.remove();
            break;
          case SDL_CONTROLLER_BUTTON_X:
            sandbox.type = (sandbox.type + 1) % 4;
            sandbox.extra = 0;
            break;
          case SDL_CONTROLLER_BUTTON_Y:
            if (sandbox.selected() >= 0 &&
                !sandbox.rooms[sandbox.selected()].type) {
              sandbox.enterOffice();
              break;
            }
            if (sandbox.selected() >= 0) {
              sandbox.equip(sandbox.selected());
              break;
            }
            sandbox.extra = (sandbox.extra + 1) % 3;
            break;
          case SDL_CONTROLLER_BUTTON_START:
            sandbox.home();
            break;
          case SDL_CONTROLLER_BUTTON_B:
            sandbox.active = false;
            titleMode = true;
            problem = calendar.message;
            if (!calendar.freeBuild(false) || !changeMap(number)) return fail();
            break;
        }
        if (sandbox.active) sandbox.focus();
        continue;
      }
      if (run.active) {
        if (button == SDL_CONTROLLER_BUTTON_B) {
          run.active = false;
          if (!changeMap(number)) return fail();
          people.reset();
          problem = calendar.message;
          if (!calendar.tick(0, true)) return fail();
          dt = 0;
        }
        continue;
      }
      if (!titleMode && button == SDL_CONTROLLER_BUTTON_START && pad &&
          SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) >
              16000) {
        run = MemoryRun{};
        run.active = true;
        continue;
      }
      if (titleMode) {
        if (button == SDL_CONTROLLER_BUTTON_X) {
          if (!changeMap(1)) return fail();
          problem = calendar.message;
          if (!calendar.freeBuild(true)) return fail();
          sandbox.begin();
          titleMode = false;
        } else if (button == SDL_CONTROLLER_BUTTON_A ||
                   button == SDL_CONTROLLER_BUTTON_START)
          titleMode = false;
        else if (button == SDL_CONTROLLER_BUTTON_BACK)
          running = false;
      } else if (button == SDL_CONTROLLER_BUTTON_B)
        titleMode = true;
      else if (button == SDL_CONTROLLER_BUTTON_START)
        center();
      else if (button == SDL_CONTROLLER_BUTTON_LEFTSHOULDER)
        actors = !actors;
      else if (button == SDL_CONTROLLER_BUTTON_Y)
        walls = !walls;
      else if (button == SDL_CONTROLLER_BUTTON_BACK) {
        showClock = false;
        direct = !direct;
        cached = true;
        counter = true;
        cacheValid = false;
      } else if (button == SDL_CONTROLLER_BUTTON_RIGHTSTICK) {
        bool off = !counter && !showClock;
        counter = showClock;
        showClock = off;
      } else if (button == SDL_CONTROLLER_BUTTON_LEFTSTICK) {
        showClock = false;
        cached = !cached;
        counter = true;
        cacheValid = false;
      } else if (button == SDL_CONTROLLER_BUTTON_A ||
                 button == SDL_CONTROLLER_BUTTON_X) {
        number =
            (number + (button == SDL_CONTROLLER_BUTTON_A ? 0 : 10)) % 12 + 1;
        if (!changeMap(number)) return fail();
        people.reset();
        problem = calendar.message;
        if (!calendar.tick(0, true)) return fail();
        dt = 0;
      }
    }
    if (run.active) {
      if (run.count < 600) {
        if (!run.step()) return fail();
        if (run.count % 12 == 0) {
          run.show();
          if (SDL_UpdateWindowSurface(window)) return fail();
        }
      } else
        SDL_Delay(16);
      continue;
    }
    if (sandbox.active) {
      int previousPhase = sandbox.phase;
      if (sandbox.advance(SDL_min(dt, 100u))) {
        for (int frame = previousPhase + 1; frame <= sandbox.phase; ++frame)
          doorAudio.cue(sandbox.sequence(frame));
        dirty = true;
      }
      dirty |= sandbox.tickOffices(SDL_min(dt, 100u));
      if ((sandbox.furnish < 0 ||
           sandbox.hall.mode == FreeBuild::Hall::Placing ||
           sandbox.staff[sandbox.furnish].stage < 0) &&
          pad && sandbox.busy < 0 && sandbox.edit < 0) {
        dirty |= sandbox.point(
            speed(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTX), 0,
                  0),
            speed(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTY), 0,
                  0),
            SDL_min(dt, 100u));
        int u = speed(
            SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX),
            SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT),
            SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT));
        int v = speed(
            SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY),
            SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_UP),
            SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN));
        if (!sandbox.menu.open && sandbox.furnish < 0)
          dirty |= sandbox.pan(u, v, wasTitle ? 0 : dt);
        else if (!sandbox.menu.open)
          dirty |= sandbox.move((u > 0) - (u < 0), (v > 0) - (v < 0), start);
      }
      if (dirty) {
        renderRegion(screen, {0, 0, 640, 480}, cx, cy, true);
        sandbox.draw();
        problem = "Free Build display";
        VIDEO_MODE mode = XVideoGetMode();
        uint8_t* fb = XVideoGetFB();
        if (direct && fb && mode.bpp == 32 && mode.width >= 640 &&
            mode.height >= 480 && screen->format->BytesPerPixel == 4) {
          for (int row = 0; row < 480; row++)
            writePixels(fb + row * mode.width * 4,
                        (const Uint8*)screen->pixels + row * screen->pitch,
                        640);
          XVideoFlushFB();
        } else if (SDL_UpdateWindowSurface(window))
          return fail();
        dirty = false;
      }
      Uint32 spent = SDL_GetTicks() - start;
      if (spent < 16) SDL_Delay(16 - spent);
      continue;
    }
    if (!titleMode && !wasTitle) {
      bool changed = false;
      bool fast = pad && SDL_GameControllerGetAxis(
                             pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16000;
      problem = calendar.message;
      if (!calendar.advance(dt, fast, changed)) return fail();
      dirty |= changed && showClock;
    }
    if (pad && !titleMode) {
      int dx = speed(
          SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX),
          SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT),
          SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT));
      int dy = speed(
          SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY),
          SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_UP),
          SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN));
      if (dx || dy) {
        camera.advance(dx, dy, dt);
        dirty |= cx != camera.x() || cy != camera.y();
        cx = camera.x();
        cy = camera.y();
      }
    }
    if (!titleMode && actors) {
      people.animate(wasTitle ? 0 : SDL_min(dt, 100u), walls);
      dirty = true;
    }
    if (dirty) {
      problem = "Presenting frame";
      VIDEO_MODE mode = XVideoGetMode();
      uint8_t* fb = XVideoGetFB();
      bool stream = direct && cached && !titleMode && fb && mode.bpp == 32 &&
                    mode.width >= 640 && mode.height >= 480 &&
                    screen->format->BytesPerPixel == 4;
      if (titleMode) {
        SDL_BlitSurface(splash, nullptr, screen, nullptr);
        SDL_Rect strip = {48, 406, 544, 44};
        SDL_FillRect(screen, &strip, SDL_MapRGB(screen->format, 9, 27, 42));
        drawText(screen, 63, 420, "A  VIEW MAPS",
                 SDL_MapRGB(screen->format, 233, 246, 255));
        drawText(screen, 254, 420, "X  TOXICITY FREE BUILD",
                 SDL_MapRGB(screen->format, 100, 255, 176));
      } else {
        sampling = counter;
        Uint64 begin = SDL_GetPerformanceCounter(), copyStart = 0;
        if (cached)
          drawMap(walls, sampling ? &copyStart : nullptr, stream);
        else
          renderRegion(screen, {0, 0, 640, 480}, cx, cy, walls);
        if (actors && !(stream && cache))
          for (int y = 0; y < 480; ++y)
            people.row(
                (uint32_t*)((uint8_t*)screen->pixels + y * screen->pitch), y);
        if (sampling) {
          Uint64 end = SDL_GetPerformanceCounter();
          times.draw = (copyStart ? copyStart : end) - begin;
          times.copy = copyStart ? end - copyStart : 0;
          drawCounter(screen, profile, cached && cache, stream && cache);
        } else if (showClock)
          drawCounter(screen, profile, cached && cache, stream && cache,
                      &calendar);
      }
      Uint64 present = SDL_GetPerformanceCounter();
      if (stream && cache) {
        streamCache(fb, mode.width * 4, counter || showClock, actors);
        XVideoFlushFB();
      } else if (SDL_UpdateWindowSurface(window))
        return fail();
      if (sampling) times.present = SDL_GetPerformanceCounter() - present;
      dirty = false;
    }
    Uint32 elapsed = SDL_GetTicks() - start;
    if (elapsed < 16) SDL_Delay(16 - elapsed);
    if (sampling) {
      times.total = SDL_GetPerformanceCounter() - frameStart;
      profile.add(times, frequency);
    } else
      profile.clearWindow();
  }
  if (pad) SDL_GameControllerClose(pad);
  doorAudio.close();
  calendar.close();
  SDL_DestroyWindow(window);
  SDL_Quit();
  return 0;
}
#endif
