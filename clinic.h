#pragma once
#include "consultation.h"

// North orientations from pharmacy_cabinet.lua and machines/inflator.lua.
// Use the same local grid, door animations and walking clock as the GP.
struct Clinic {
  using V = Consultation;
  Office::Plants plants;
  bool staffed = false;
  bool ready() const { return staffed && origin != 0; }
  static int idleArt(bool inflation) { return inflation ? 83 : 82; }
  int origin = 0, step = 0;
  bool inflation = false;
  int returning = 0, progress = 0;
  int tile = 0, next = 0, goal = 0, units = 0, pause = 0;
  Uint32 seed = 1;
  // MeanderAction between visits. Finish the current stride before
  // returning to the staff use tile when a patient reaches the door.
  bool meander(RoomSize size, int entry, int dt, bool called) {
    if (!ready() || returning) return false;
    if (tile != next) {
      units += dt * animationFPS;
      if (units < walkUnits) return true;
      units -= walkUnits;
      tile = next;
      if (tile == goal) pause = 750 + int(seed % 1450);
    }
    if (called)
      goal = worker();
    else if ((pause -= dt) > 0)
      return false;
    Office floor = layout();
    floor.items[2] = Office::Item{};
    int path[64];
    if (!called && tile == goal) {
      floor.routes(size, tile, path);
      seed = seed * 1664525u + 1013904223u;
      for (int j = 0; j < 64; j++) {
        int candidate = ((seed >> 16) + j) % 64;
        if (path[candidate] >= 0 && candidate != entry && candidate != tile) {
          goal = candidate;
          break;
        }
      }
    }
    if (tile == goal) {
      units = 0;
      return false;
    }
    floor.routes(size, goal, path);
    next = path[tile];
    return true;
  }
  void paintStaff(SDL_Surface* dst, SDL_Rect clip, int p, int x, int y) const {
    if (tile != p) return;
    int d = next - tile;
    if (!d) {
      officeArt.paint(dst, clip, x, y, idleArt(inflation), 0, false);
      return;
    }
    bool flip = d == -1 || d == 8;
    officeArt.paint(dst, clip, x + (flip ? -32 : 32) * units / walkUnits,
                    y + (d > 0 ? 16 : -16) * units / walkUnits,
                    (inflation ? 15 : 126) + (d > 0), units / 1000, flip);
  }
  // The doctor finishes on the far side of the machine. Wait until
  // the patient reaches the door before walking back around the front.
  bool resetDoctor(const V& v, int dt) {
    if (!returning || v.state == V::Return) return false;
    progress += dt * animationFPS;
    if (progress >= walkUnits) {
      progress -= walkUnits;
      if (++returning == 5) returning = progress = 0;
    }
    return true;
  }
  void paintDoctor(SDL_Surface* dst, SDL_Rect clip, int p, int x, int y,
                   const V& v) const {
    int route[] = {-7, 1, 9, 8, 7};
    if (p != origin + route[returning - 1]) return;
    if (v.state == V::Return) {
      officeArt.paint(dst, clip, x, y, 83, 0, true);
      return;
    }
    int d = route[returning] - route[returning - 1];
    officeArt.paint(dst, clip, x - 32 * progress / walkUnits,
                    y + (d > 0 ? 16 : -16) * progress / walkUnits, 15 + (d > 0),
                    progress / 1000, true);
  }
  int customer() const { return origin + (inflation ? 8 : 7); }
  int worker() const { return origin + (inflation ? 7 : 8); }
  Office layout() const {
    Office o;
    o.plants = plants;
    if (!origin) return o;
    if (inflation) o.items[0] = {origin - 9, 1};
    o.items[1] = {origin - int(inflation), 0};
    o.items[2] = {worker(), 0};
    return o;
  }
  bool fits(RoomSize size, int entry) const {
    int path[64];
    auto floor = layout();
    if (!origin)
      return floor.routes(size, entry, path) &&
             (!staffed || (tile != entry && path[tile] >= 0));
    // machines/inflator.lua needs a 3x3 footprint. The north Pharmacy
    // cabinet only needs the tile on its left at the patient's row.
    int x = origin % 8, y = origin / 8;
    if (x < 1 || (inflation ? (x + 1 >= size.w || y < 1 || y + 1 >= size.h)
                            : y + 2 >= size.h))
      return false;
    if (entry == customer() || (inflation && entry == origin + 1) ||
        !floor.routes(size, entry, path) || path[customer()] < 0)
      return false;
    if (inflation) {
      const int route[] = {-7, 1, 9, 8};
      for (int d : route)
        if (path[origin + d] < 0) return false;
    } else if (path[origin + 16] < 0)
      return false;
    // Remove the reserved worker position when checking the staff route.
    floor.items[2] = {};
    return floor.routes(size, entry, path) && path[worker()] >= 0 &&
           (!staffed ||
            (path[tile] >= 0 && path[next] >= 0 && path[goal] >= 0));
  }
  int sequence(int sex) const {
    const int pharmacy[] = {66, 67, 68 + sex, 70, 73 + sex, 75};
    return inflation ? 77 + step : pharmacy[step];
  }
  void sound(const V& v) const {
    if (!v.audible) return;
    if (v.state != V::Seated) {
      v.cue();
      return;
    }
    int id = officeArt.frames[!inflation && step == 3 ? 71 + v.patient : v.anim]
                             [v.frame][4];
    const int ids[] = {21, 26, 27, 28, 29, 33, 51, 55, 56};
    for (int j = 0; j < 9; j++)
      if (ids[j] == id) doorAudio.play(11 + j);
  }
  void advance(V& v, RoomSize size) {
    v.frame = 0;
    if (v.state == V::Waiting)
      v.state = V::Entering;
    else if (v.state == V::Entering)
      v.state = V::Approach;
    else if (v.state == V::Leaving) {
      v.state = V::Depart;
      return;
    } else if (v.state == V::Seated) {
      if (++step == (inflation ? 5 : 6)) {
        if (inflation) returning = 1;
        v.enlarged = false;
        v.state = V::Return;
        v.tile = inflation ? origin + 1 : customer();
      }
    } else if (v.walking())
      v.tile = v.next;
    if (v.walking()) {
      int target = v.state == V::Approach ? customer() : v.entry;
      if (v.tile != target) {
        int path[64];
        layout().routes(size, target, path);
        v.next = path[v.tile];
        v.anim = v.bank() + 10 + (v.next > v.tile);
        return;
      }
      step = 0;
      v.state = v.state == V::Approach ? V::Seated : V::Leaving;
    }
    v.anim = v.state == V::Seated ? sequence(v.patient)
                                  : v.bank() + 8 + v.flippedDoor();
    sound(v);
  }
  void tick(V& v, RoomSize size, int dt) {
    if (v.state == V::Waiting) advance(v, size);
    v.units += dt * animationFPS;
    while (v.state != V::Depart) {
      int duration = v.walking() ? walkUnits : 1000;
      if (v.units < duration) return;
      v.units -= duration;
      int length = (!inflation && v.state == V::Seated && step == 3)
                       ? officeArt.length[71 + v.patient]
                       : officeArt.length[v.anim];
      if (v.walking() || ++v.frame >= length)
        advance(v, size);
      else
        sound(v);
    }
  }
  static void paintMachine(SDL_Surface* dst, SDL_Rect clip, int x, int y,
                           bool inflation) {
    officeArt.paint(dst, clip, x, y, inflation ? 76 : 65, 0, false);
  }
  void paint(SDL_Surface* dst, SDL_Rect clip, int p, int x, int y,
             const V& v) const {
    if (!origin) {
      if (staffed) paintStaff(dst, clip, p, x, y);
      return;
    }
    if (!staffed) {
      if (p == origin) paintMachine(dst, clip, x, y, inflation);
      return;
    }
    auto draw = [&](int tile, int id, int f = 0) {
      if (p == tile) officeArt.paint(dst, clip, x, y, id, f, false);
    };
    if (v.state != V::Seated) {
      if (p == origin) paintMachine(dst, clip, x, y, inflation);
      if (returning)
        paintDoctor(dst, clip, p, x, y, v);
      else
        paintStaff(dst, clip, p, x, y);
      if (v.walking() && p == v.tile) v.paintWalk(dst, clip, x, y);
    } else if (inflation)
      draw(origin, v.anim, v.frame);
    else {
      draw(worker(), v.anim, step == 3 ? 0 : v.frame);
      if (step == 3)
        draw(customer(), 71 + v.patient, v.frame);
      else if (step != 2 && step != 4)
        draw(customer(), v.bank() + 13);
    }
  }
};
