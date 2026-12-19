#pragma once
#include "menu.h"
#include "people.h"
#include "reception.h"

// Room minimums and floor IDs follow Lua/rooms/{gp,pharmacy,ward}.lua.
// Wall sprites follow Lua/walls/{white,blue}.lua. The retail level stays
// immutable.
struct FreeBuild {
  struct Room {
    int x, y, size, type;
    int door = -1;
    Uint32 windows = 0;
  };
  Room rooms[256]{};
  int count = 0, x = 0, y = 0, type = 0, extra = 0;
  bool active = false, started = false;
  uint8_t tiles[128 * 128][3]{};
  Camera mapView;
  int repeatX = 0, repeatY = 0;
  Uint32 nextMove = 0;
  static constexpr int doorCode = 255, frameBytes = 144 * 104;
  uint8_t doors[23 * frameBytes + 1];
  int busy = -1, visitor = -1, phase = 0;
  Uint32 elapsed = 0;
  int edit = -1, slot = 0;
  struct Edge {
    int inside, outside;
    int tile() const { return SDL_max(inside, outside); }
    int layer() const { return abs(inside - outside) == 128 ? 1 : 2; }
  };
  // Walk the perimeter in order, excluding corners.
  static Edge edge(Room r, int pos) {
    int n = r.size - 2, s = pos / n, i = 1 + pos % n;
    int first = r.y * 128 + r.x, last = first + (r.size - 1) * 129;
    switch (s) {
      case 0:
        return {first + 128 * (r.size - 1) + i, first + 128 * r.size + i};
      case 1:
        return {last - i * 128, last - i * 128 + 1};
      case 2:
        return {first + r.size - 1 - i, first + r.size - 1 - i - 128};
      default:
        return {first + i * 128, first + i * 128 - 1};
    }
  }
  // GP editor state. Room indices are stable while the editor is active.
  Office offices[256];
  Uint16 owner[16384]{};
  int furnish = -1, choice = 0, rotation = 0;
  GPCycle staff[256];
  Consultation consult;
  HospitalMenu menu;
  Reception reception;
  bool equip(int i) {
    if (i < 0 || i >= count || reception.trips[i].active() || clinics[i].origin)
      return false;
    auto r = rooms[i];
    if (r.type != 1 && r.type != 3) return false;
    if (!clinics[i].setup(r.type, r.size, entry(r, r.door))) return false;
    doorAudio.play(7);
    return true;
  }
  HospitalMenu officePointer;
  void alignPointer() {
    officePointer.x = (320 + 32 * (x - y) - cx) * 1000;
    officePointer.y = (240 + 16 * (x + y) - cy) * 1000;
  }
  bool point(int u, int v, int dt) {
    if (furnish >= 0) {
      if (hall.mode != Hall::Idle || staff[furnish].stage >= 0 ||
          !officePointer.move(u, v, dt))
        return false;
      int a = cx + officePointer.px() - 320, b = cy + officePointer.py() - 240;
      auto r = rooms[furnish];
      x = SDL_max(r.x, SDL_min(r.x + r.size - 1, (2 * b + a + 32) / 64));
      y = SDL_max(r.y, SDL_min(r.y + r.size - 1, (2 * b - a + 32) / 64));
      return true;
    }
    if (!menu.move(u, v, dt)) return false;
    if (!menu.open) mapFocus();
    return true;
  }
  Clinic clinics[256];
  // Route within the office view so the entire walk stays on screen.
  struct Hall {
    enum Mode { Idle, Placing, Arriving, Inside, Leaving };
    Mode mode = Idle;
    int cursor = 0, length = 0, index = 0, units = 0;
    Uint16 path[512]{};
    bool walking() const { return mode == Arriving || mode == Leaving; }
    bool visible(int t) const {
      int x = People::worldX(t) - cx, y = People::worldY(t) - cy;
      return abs(x) <= 272 && y >= -94 && y <= 124;
    }
    int step() const { return mode == Leaving ? -1 : 1; }
    bool tick(int dt) {
      units += dt * animationFPS;
      if (units < walkUnits) return false;
      units -= walkUnits;
      index += step();
      return mode == Arriving ? index == length - 1 : index == 0;
    }
    void paint(const Consultation& c, SDL_Surface* dst, SDL_Rect clip, int t,
               int px, int py) const {
      if (mode == Placing && cursor == t && length)
        officeArt.paint(dst, clip, px, py, c.bank() + 12, 0, false, true);
      if (!walking() || t != path[index]) return;
      int d = path[index + step()] - t;
      bool flip = d == -1 || d == 128;
      officeArt.paint(dst, clip, px + (flip ? -32 : 32) * units / walkUnits,
                      py + (d > 0 ? 16 : -16) * units / walkUnits,
                      c.bank() + 10 + (d > 0), units / 1000, flip);
    }
  } hall;
  void routeToOffice() {
    auto r = rooms[furnish];
    int goal = edge(r, r.door).outside;
    hall.length = 0;
    if (!corridor(hall.cursor) || reception.occupied(hall.cursor) ||
        People::cell(hall.cursor)[1])
      return;
    static Uint16 parent[16384];
    memset(parent, 0xff, sizeof parent);
    int head = 0, tail = 1;
    parent[goal] = goal;
    hall.path[0] = goal;
    const int directions[] = {1, -1, 128, -128};
    while (head < tail && parent[hall.cursor] == 65535) {
      int t = hall.path[head++];
      for (int d : directions) {
        int n = t + d;
        if (n < 0 || n >= 16384 || parent[n] != 65535 || !hall.visible(n) ||
            reception.occupied(n) || !corridor(n) || People::cell(n)[1] ||
            !canStep(t, n))
          continue;
        if (tail >= 512) return;
        hall.path[tail++] = n;
        parent[n] = t;
      }
    }
    if (parent[hall.cursor] == 65535) return;
    for (int t = hall.cursor;; t = parent[t]) {
      hall.path[hall.length++] = t;
      if (t == goal) break;
    }
  }
  bool patientDoor(int t, int layer) const {
    if (furnish < 0 || hall.walking() || !consult.atDoor()) return false;
    auto r = rooms[furnish];
    auto e = edge(r, r.door);
    return t == e.tile() && layer == e.layer();
  }
  bool tickOffices(int dt) {
    bool redraw = reception.tick(*this, dt);
    for (int i = 0; i < count; i++) {
      auto& gp = staff[i];
      auto& trip = reception.trips[i];
      redraw |= clinics[i].resetDoctor(trip.visit, dt);
      if (trip.active() && !trip.moving() && trip.disease &&
          trip.visit.state == Consultation::Depart) {
        // Referral retries must not pause the doctor's work cycle.
        if (!rooms[i].type) gp.tick(offices[i], rooms[i].size, dt);
        reception.followUp(*this, i, dt);
        redraw = true;
        continue;
      }
      if (gp.stage < 0 && !clinics[i].origin) continue;
      auto r = rooms[i];
      gp.audible = abs((r.x - r.y) * 32 - cx) < 320 + r.size * 32 &&
                   abs((r.x + r.y + r.size - 1) * 16 - cy) < 300 + r.size * 16;
      int before = gp.stage, frame = gp.frame;
      bool visiting = i == furnish && consult.active() && !hall.walking();
      if (i == furnish && hall.walking()) {
        if (hall.tick(dt))
          hall.mode = hall.mode == Hall::Arriving ? Hall::Inside : Hall::Idle;
        redraw = true;
      }
      if (r.type) {
        auto& clinic = clinics[i];
        if (!trip.active() || trip.visit.state == Consultation::Waiting) {
          bool called = trip.active() && !trip.moving();
          if (clinic.meander(r.size, entry(r, r.door), dt, called) &&
              gp.audible)
            redraw = true;
          if (called &&
              (clinic.tile != clinic.worker() || clinic.tile != clinic.next))
            continue;
        }
        if (trip.active() && !trip.moving()) {
          trip.visit.audible = gp.audible;
          clinics[i].tick(trip.visit, r.size, dt);
          if (trip.visit.state == Consultation::Depart) ++reception.cured;
          redraw = true;
        }
        continue;
      }
      bool automatic = trip.active() && !trip.moving();
      auto& listener = visiting ? consult : trip.visit;
      if ((visiting || automatic) && listener.seated())
        gp.discuss(offices[i], dt, listener.talking());
      else
        gp.tick(offices[i], r.size, dt, visiting || automatic);
      if (automatic) {
        trip.visit.audible = gp.audible;
        trip.visit.tick(offices[i], r.size, gp, dt);
        if (!trip.active()) ++reception.finished;
        if (trip.disease && trip.visit.state == Consultation::Depart) {
          ++reception.finished;
          ++reception.diagnosed;
          reception.last = trip.disease;
        }
        redraw |= gp.audible;
      }
      if (visiting) {
        consult.tick(offices[i], r.size, gp, dt);
        if (hall.mode == Hall::Inside &&
            consult.state == Consultation::Depart) {
          hall.mode = Hall::Leaving;
          hall.units = 0;
          consult.cancel();
          ++consult.completed;
        }
        redraw = true;
      }
      if (gp.audible && (gp.walking() || before != gp.stage ||
                         frame != gp.frame || gp.consulting))
        redraw = true;
    }
    return redraw;
  }
  static int local(Room r, int x, int y) { return x - r.x + 8 * (y - r.y); }
  static int entry(Room r, int p) {
    int t = edge(r, p).inside;
    return local(r, t % 128, t / 128);
  }
  int cursor() const { return local(rooms[furnish], x, y); }
  int kind() const { return SDL_min(choice, 4); }
  Office::Item candidate() const {
    return {cursor(), choice >= 4 ? choice - 4 : rotation};
  }
  bool allowed() const {
    Office test = offices[furnish];
    auto r = rooms[furnish];
    if (test.items[kind()].pos >= 0) return false;
    test.items[kind()] = candidate();
    return test.valid(r.size, entry(r, r.door));
  }
  void enterOffice() {
    int i = selected();
    if (i < 0 || rooms[i].type || reception.trips[i].active()) return;
    furnish = i;
    focus();
    alignPointer();
    choice = rotation = 0;
    repeatX = repeatY = 0;
  }
  void officeButton(int button) {
    auto& gp = staff[furnish];
    if (consult.active() || hall.walking()) {
      if (button == SDL_CONTROLLER_BUTTON_B) {
        consult.cancel();
        hall.mode = Hall::Idle;
      }
      return;
    }
    if (gp.stage >= 0) {
      if (button == SDL_CONTROLLER_BUTTON_X) consult.patient ^= 1;
      if (hall.mode == Hall::Placing) {
        if (button == SDL_CONTROLLER_BUTTON_B) hall.mode = Hall::Idle;
        if (button != SDL_CONTROLLER_BUTTON_A || !hall.length) return;
      }
      if (button == SDL_CONTROLLER_BUTTON_Y) {
        auto r = rooms[furnish];
        hall.cursor = edge(r, r.door).outside;
        hall.mode = Hall::Placing;
        routeToOffice();
        repeatX = repeatY = 0;
        return;
      }
      if (button == SDL_CONTROLLER_BUTTON_A) {
        auto r = rooms[furnish];
        auto e = edge(r, r.door);
        if (canStep(e.outside, e.inside))
          consult.admit(offices[furnish], r.size, entry(r, r.door),
                        e.inside > e.outside, gp);
        if (consult.active() && hall.mode == Hall::Placing) {
          hall.mode = hall.length > 1 ? Hall::Arriving : Hall::Idle;
          hall.units = hall.index = 0;
        }
      }
      if (button == SDL_CONTROLLER_BUTTON_B)
        furnish = -1;
      else if (button == SDL_CONTROLLER_BUTTON_START)
        gp.stage = -1;
      return;
    }
    auto& o = offices[furnish];
    switch (button) {
      case SDL_CONTROLLER_BUTTON_X:
        choice = (choice + 1) % 6;
        rotation = 0;
        break;
      case SDL_CONTROLLER_BUTTON_Y:
        if (int k = o.at(cursor()); k >= 0 && k < 3) {
          auto r = rooms[furnish];
          Office test = o;
          // Cycle past wall-facing or obstructed approaches.
          for (int n = 1; n <= 3; n++) {
            test.items[k].dir = (o.items[k].dir + n) % 4;
            if (test.valid(r.size, entry(r, r.door))) {
              o = test;
              choice = k;
              rotation = o.items[k].dir;
              doorAudio.play(7);
              break;
            }
          }
        } else if (choice < 3)
          rotation = (rotation + 1) % 4;
        break;
      case SDL_CONTROLLER_BUTTON_A:
        if (allowed()) {
          o.items[kind()] = candidate();
          doorAudio.play(kind() == 4 ? 6 : 7);
          gp.start(o, rooms[furnish].size);
        }
        break;
      case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: {
        int k = o.at(cursor());
        if (k >= 0) o.items[k] = Office::Item{};
        break;
      }
      case SDL_CONTROLLER_BUTTON_START:
        gp.start(o, rooms[furnish].size);
        break;
      case SDL_CONTROLLER_BUTTON_B:
        gp.start(o, rooms[furnish].size);
        furnish = -1;
        break;
    }
  }
  void paintOffice(SDL_Surface* dst, SDL_Rect clip, int t, int px,
                   int py) const {
    hall.paint(consult, dst, clip, t, px, py);
    reception.paint(dst, clip, t, px, py);
    int i = owner[t] - 1;
    if (i < 0) return;
    const auto& o = offices[i];
    const auto& guest = i == furnish ? consult : reception.trips[i].visit;
    auto r = rooms[i];
    int p = local(r, t % 128, t / 128);
    if (r.type) {
      clinics[i].paint(dst, clip, p, px, py, guest);
      return;
    }
    auto& gp = staff[i];
    bool running = gp.stage >= 0;
    for (int k = 0; k <= 4; k++) {
      auto a = o.items[k];
      bool ghost =
          i == furnish && !running && k == kind() && a.pos < 0 && allowed();
      if (ghost) a = candidate();
      if (a.pos < 0) continue;
      int id = k == 4   ? 17 + 11 * a.dir
               : k == 3 ? 6
                        : k * 2 + Office::eastArt(a.dir);
      int anchor = a.pos, f = 0;
      bool flip = k < 3 && a.dir >= 2;
      int dx = 0, dy = 0;
      if (k == 0) {
        // Sort the desk at render_attach_position from desk.lua.
        const int attach[] = {1, 1, 7, 8};
        anchor += attach[a.dir];
        dx = a.dir < 2 ? -32 : a.dir == 2 ? 64 : 32;
        dy = a.dir == 2 ? 32 : 16;
      }
      if (k == 2 && guest.seated()) {
        id = guest.anim;
        f = guest.frame;
      }
      if (running) {
        if (k == 4) {
          if (!gp.walking() || p != gp.tile) continue;
          int d = gp.next - gp.tile;
          flip = d == -1 || d == 8;
          id = gp.anim;
          f = gp.units / 1000;
          dx = (flip ? -32 : 32) * gp.units / walkUnits;
          dy = (d > 0 ? 16 : -16) * gp.units / walkUnits;
          anchor = gp.tile;
        } else if (!gp.walking() && k == (gp.stage == 1 ? 1 : 0)) {
          id = gp.anim;
          f = gp.frame;
          if (k == 1) {
            int use = Office::use(k, a);
            int origin = (a.dir == 0 || a.dir == 3) ? use : a.pos;
            anchor = origin;
            // East/west use sprites span two tiles. On the last row the
            // south wall is drawn between those tiles in diagonal order.
            // Sort at the earlier tile, keeping the retail pixel origin.
            if (a.pos / 8 == r.size - 1 && (a.dir == 1 || a.dir == 3)) {
              anchor = SDL_min(a.pos, use);
              dx = 32 * (origin - anchor);
              dy = 16 * (origin - anchor);
            }
          }
        }
      }
      if (p == anchor)
        officeArt.paint(dst, clip, px + dx, py + dy, id, f, flip, ghost);
    }
    if (guest.walking() && p == guest.tile) guest.paintWalk(dst, clip, px, py);
  }
  void officeHUD() const {
    auto& gp = staff[furnish];
    auto white = SDL_MapRGB(screen->format, 233, 246, 255),
         green = SDL_MapRGB(screen->format, 100, 255, 176);
    auto red = SDL_MapRGB(screen->format, 255, 115, 114),
         navy = SDL_MapRGB(screen->format, 9, 27, 42);
    SDL_Rect top = {32, 24, 576, 60}, bottom = {32, 390, 576, 64};
    SDL_FillRect(screen, &top, navy);
    SDL_FillRect(screen, &bottom, navy);
    auto& o = offices[furnish];
    const char* names[] = {"DESK",  "CABINET",  "CHAIR",
                           "PLANT", "DOCTOR 1", "DOCTOR 2"};
    for (int i = 0; i < 3; i++)
      drawText(screen, 48 + i * 150, 60, names[i],
               o.items[i].pos >= 0 ? green : red);
    drawText(screen, 482, 60, o.items[4].dir ? "DOC 2" : "DOC 1",
             o.items[4].pos >= 0 ? green : red);
    if (gp.stage >= 0) {
      char title[43];
      SDL_snprintf(title, sizeof title, "GP OFFICE    VISITS %d",
                   consult.completed);
      drawText(screen, 48, 34, title, white);
      if (hall.mode == Hall::Placing) {
        int x = 320 + People::worldX(hall.cursor) - cx,
            y = 240 + People::worldY(hall.cursor) - cy;
        for (int j = 0; j < 16; j++)
          for (int sign = -1; sign <= 1; sign += 2) {
            SDL_Rect mark = {x + sign * 2 * j - 1, y - 16 + j, 3, 2};
            SDL_FillRect(screen, &mark, hall.length ? green : red);
            mark.y = y + 16 - j;
            SDL_FillRect(screen, &mark, hall.length ? green : red);
          }
        drawText(screen, 48, 402,
                 hall.length ? "A PLACE IN CORRIDOR" : "NO CLEAR ROUTE",
                 hall.length ? green : red);
        drawText(screen, 48, 428, "DPAD MOVE    X PATIENT   B BACK", white);
      } else if (hall.walking()) {
        drawText(screen, 48, 402,
                 hall.mode == Hall::Arriving ? "WALKING TO OFFICE"
                                             : "LEAVING OFFICE",
                 green);
        drawText(screen, 48, 428, "B CANCEL WALK", white);
      } else if (consult.active()) {
        drawText(screen, 48, 402, consult.label(), green);
        drawText(screen, 48, 428, "B CANCEL VISIT", white);
      } else {
        drawText(screen, 48, 402,
                 consult.patient ? "FEMALE PATIENT    A ADMIT"
                                 : "MALE PATIENT      A ADMIT",
                 green);
        drawText(screen, 48, 428, "X PATIENT   Y PLACE   START EDIT   B DONE",
                 white);
      }
      return;
    }
    bool ok = allowed();
    drawText(screen, 48, 34, names[choice], white);
    const char* dirs[] = {"NORTH", "EAST", "SOUTH", "WEST"};
    int selectedItem = o.at(cursor());
    if (selectedItem >= 0 && selectedItem < 3)
      drawText(screen, 200, 34, dirs[o.items[selectedItem].dir], white);
    else if (choice < 3)
      drawText(screen, 200, 34, dirs[rotation], white);
    drawText(screen, 353, 34,
             selectedItem >= 0
                 ? names[selectedItem == 4 ? 4 + o.items[4].dir : selectedItem]
             : ok                       ? "A PLACE"
             : o.items[kind()].pos >= 0 ? "ALREADY PLACED"
                                        : "BLOCKED",
             ok ? green : red);
    drawText(screen, 48, 402, "X ITEM   Y ROTATE   WHITE REMOVE", white);
    drawText(screen, 48, 428,
             o.ready() && o.items[4].pos >= 0
                 ? "START RESUME            B DONE"
                 : "A PLACE                 B DONE",
             white);
    auto a = candidate();
    for (int j = 0; j < (kind() ? 1 : 3); j++) {
      int u = Office::solid(kind(), a, j) - a.pos;
      int h = u == 9 || u == 8 ? 1 : u == -8 ? -1 : 0, w = u - h * 8;
      int px = 320 + 32 * (x + w - y - h) - cx,
          py = 240 + 16 * (x + w + y + h) - cy;
      for (int m = 0; m < 16; m++)
        for (int sign = -1; sign <= 1; sign += 2) {
          SDL_Rect line = {px + sign * 2 * m - 1, py - 16 + m, 3, 2};
          SDL_FillRect(screen, &line, ok ? green : red);
          line.y = py + 16 - m;
          SDL_FillRect(screen, &line, ok ? green : red);
        }
      if (selectedItem >= 0 || o.items[kind()].pos >= 0) break;
    }
  }

  int threshold(Room r) const { return edge(r, r.door).tile(); }
  Edge crossing{};
  int sequence(int frame) const {
    return crossing.inside > crossing.outside ? (frame + 20) % 39 : frame;
  }
  bool canStep(int from, int to) const {
    if (from < 0 || to < 0 || from >= 16384 || to >= 16384) return false;
    int d = abs(from - to);
    if (d != 128 && (d != 1 || from / 128 != to / 128)) return false;
    int edge = SDL_max(from, to);
    if ((People::cell(from)[5] & 1) || (People::cell(to)[5] & 1) ||
        !People::linked(from, to - from))
      return false;
    int barrier = tiles[edge][d == 128 ? 1 : 2];
    return !barrier ||
           (barrier == doorCode &&
            (edge != busy || crossing.layer() != (d == 128 ? 1 : 2)));
  }
  bool visit() {
    int i = selected();
    if (i < 0 || busy >= 0 || reception.trips[i].active()) return false;
    crossing = edge(rooms[i], rooms[i].door);
    if (!canStep(crossing.outside, crossing.inside)) return false;
    busy = crossing.tile();
    visitor = crossing.outside;
    elapsed = phase = 0;
    cacheValid = false;
    return true;
  }
  bool advance(Uint32 ms) {
    if (busy < 0) return false;
    elapsed += ms;
    int next = elapsed * animationFPS / 1000;
    if (next == phase) return false;
    phase = next;
    // The doorway is reserved from approach to the end of the exit.
    bool reverse = crossing.inside > crossing.outside;
    if (phase >= (reverse ? 14 : 16)) visitor = crossing.inside;
    if (phase >= (reverse ? 35 : 34)) visitor = crossing.outside;
    if (phase >= 39) busy = visitor = -1;
    cacheValid = false;
    return true;
  }
  void paintDoor(SDL_Surface* target, SDL_Rect clip, int tile, int px, int py,
                 bool mirror) const {
    bool patient = patientDoor(tile, mirror ? 2 : 1);
    int i =
        owner[tile] ? owner[tile] - 1 : owner[tile - (mirror ? 1 : 128)] - 1;
    auto& guest = patient || i < 0 ? consult : reception.trips[i].visit;
    patient |= i >= 0 && !reception.trips[i].moving() && guest.atDoor();
    if (patient && (guest.state == Consultation::Entering ||
                    guest.state == Consultation::Leaving)) {
      officeArt.paint(target, clip, px, py, guest.anim, guest.frame,
                      mirror != guest.flippedDoor());
      return;
    }
    auto blit = [&](const uint8_t* pixels, int w, int h, int left, int top,
                    bool flip) {
      if (mirror) {
        left = 2 * px - left - w;
        flip = !flip;
      }
      for (int j = SDL_max(0, clip.y - top); j < h && top + j < clip.y + clip.h;
           ++j) {
        auto row =
            (uint32_t*)((uint8_t*)target->pixels + (top + j) * target->pitch);
        for (int i = SDL_max(0, clip.x - left);
             i < w && left + i < clip.x + clip.w; ++i) {
          int c = pixels[j * w + (flip ? w - 1 - i : i)];
          if (c == 255) continue;
          auto& dst = row[left + i];
          dst = c == 254 ? (dst & 0xfefefe) >> 1 : people.palette[c];
        }
      }
    };
    int frame = 0;
    int step = sequence(phase);
    if (patient && guest.reverse)
      officeArt.paint(
          target, clip, px + (mirror ? -32 : 32), py - 16,
          guest.bank() + 12 + (guest.state == Consultation::Waiting), 0,
          !mirror);
    if (tile == busy && mirror == (crossing.layer() == 2)) {
      // CorsixTH walk.lua uses the leaving sequence for north and the
      // horizontally flipped entering sequence for south.
      if (step >= 4 && step < 16) frame = 1 + step - 4;
      if (step >= 24 && step < 34) frame = 13 + step - 24;
      if (!frame && visitor != tile)
        blit(people.art + 13 * People::frameSize, 64, 80, px, py - 68, true);
    }
    blit(doors + frame * frameBytes, 144, 104, px - 72, py - 64, frame >= 13);
    if (patient && !guest.reverse)
      officeArt.paint(target, clip, px, py,
                      guest.bank() + 12 + (guest.state == Consultation::Depart),
                      0, mirror);
    if (tile == busy && mirror == (crossing.layer() == 2) && !frame &&
        visitor == tile)
      blit(people.art + (step < 4 ? 12 : 13) * People::frameSize, 64, 80,
           px - 32, py - 52, step >= 34);
  }

  int size() const { return (type == 2 ? 6 : 4) + extra; }
  Room plan() const {
    int half = (size() - 1) / 2;
    return {x - half, y - half, size(), type};
  }
  int selected() const {
    for (int i = 0; i < count; ++i) {
      auto r = rooms[i];
      if (x >= r.x && x < r.x + r.size && y >= r.y && y < r.y + r.size)
        return i;
    }
    return -1;
  }
  static bool contains(Room r, int t) {
    return t % 128 >= r.x && t % 128 < r.x + r.size && t / 128 >= r.y &&
           t / 128 < r.y + r.size;
  }
  bool corridor(int t) const {
    auto c = People::cell(t);
    return !(c[5] & 1) && !(c[7] & 16) && !tiles[t][0] &&
           !reception.centres[t] && !reception.bench[t];
  }
  bool usable(Edge e) const {
    return !reception.occupied(e.outside) && corridor(e.outside) &&
           !People::cell(e.outside)[1] &&
           People::linked(e.inside, e.outside - e.inside);
  }
  int pickDoor(Room r) const {
    int n = 4 * (r.size - 2);
    for (int j = 0; j < n; j++) {
      int p = (j + r.size / 2 - 1) % n;
      if (usable(edge(r, p))) return p;
    }
    return -1;
  }
  bool valid(Room r) const {
    if (count >= 256 || r.x < 1 || r.y < 1 || r.x + r.size >= 127 ||
        r.y + r.size >= 127)
      return false;
    const int dirs[] = {1, -1, 128, -128};
    int adjacent[32], length = 0;
    for (int j = 0; j < r.size; ++j)
      for (int i = 0; i < r.size; ++i) {
        int t = (r.y + j) * 128 + r.x + i;
        auto c = People::cell(t);
        if (reception.homePath[t] || reception.approach[t] ||
            reception.occupied(t) || !corridor(t) || (c[5] & 2) || c[1])
          return false;
        for (int d : dirs) {
          int next = t + d;
          bool linked = People::linked(t, d);
          if (contains(r, next)) {
            if (!linked) return false;
            continue;
          }
          if (!linked) continue;  // existing outer wall
          auto other = People::cell(next);
          if ((other[7] & 16) && !(other[5] & 1)) return false;  // entrance
          if (corridor(next)) adjacent[length++] = next;
        }
      }
    for (int i = 0; i < count; ++i)
      if (contains(r, edge(rooms[i], rooms[i].door).outside)) return false;
    if (!length || (r.size > 1 && pickDoor(r) < 0)) return false;
    // A room can replace floor only if every remaining approach that was
    // connected through that floor can still reach every other approach.
    static uint8_t seen[16384];
    static uint16_t queue[16384];
    memset(seen, 0, sizeof seen);
    int head = 0, tail = 1;
    queue[0] = adjacent[0];
    seen[queue[0]] = 1;
    while (head < tail) {
      int t = queue[head++];
      for (int d : dirs) {
        int n = t + d;
        if (n < 0 || n >= 16384 || (abs(d) == 1 && t / 128 != n / 128) ||
            seen[n] || contains(r, n) || !corridor(n) || !People::linked(t, d))
          continue;
        seen[n] = 1;
        queue[tail++] = n;
      }
    }
    for (int i = 0; i < length; ++i)
      if (!seen[adjacent[i]]) return false;
    return true;
  }
  bool editWall(bool door) {
    if (edit < 0 || busy >= 0) return false;
    auto& r = rooms[edit];
    auto e = edge(r, slot);
    Uint32 bit = 1u << slot;
    if ((!usable(e) && !(r.windows & bit)) || slot == r.door) return false;
    if (door) {
      if ((clinics[edit].origin &&
           !clinics[edit].fits(r.size, entry(r, slot))) ||
          (r.windows & bit) || !offices[edit].valid(r.size, entry(r, slot)))
        return false;
      r.door = slot;
    } else
      r.windows ^= bit;
    rebuild();
    return true;
  }
  void rebuild() {
    memset(owner, 0, sizeof owner);
    memset(tiles, 0, sizeof tiles);
    for (int k = 0; k < count; ++k) {
      auto r = rooms[k];
      int first = r.y * 128 + r.x;
      for (int i = 0; i < r.size; ++i) {
        for (int j = 0; j < r.size; ++j) {
          if (r.type != 2) owner[first + i + 128 * j] = k + 1;
          tiles[first + i + 128 * j][0] = r.type == 2   ? 21
                                          : r.type == 3 ? 17
                                                        : 18 + r.type;
        }
        int wall = r.type == 3 ? 86 : 82;
        tiles[first + i][1] = wall;
        tiles[first + 128 * i][2] = wall + 1;
        // The visible face belongs to the room on the near side.
        // Never cover its interior with a neighbour's exterior.
        if (!tiles[first + 128 * r.size + i][1])
          tiles[first + 128 * r.size + i][1] = wall + 8;
        if (!tiles[first + r.size + 128 * i][2])
          tiles[first + r.size + 128 * i][2] = wall + 9;
      }
    }
    for (int k = 0; k < count; ++k) {
      auto r = rooms[k];
      for (int p = 0; p < 4 * (r.size - 2); ++p) {
        auto e = edge(r, p);
        if (p == r.door)
          tiles[e.tile()][e.layer()] = doorCode;
        else if ((r.windows & (1u << p)) && !tiles[e.outside][0])
          tiles[e.tile()][e.layer()] = (r.type == 3 ? 135 : 127) + e.layer();
      }
    }
    cacheValid = false;
  }
  bool place() {
    Room r = plan();
    if (!valid(r)) return false;
    r.door = pickDoor(r);
    clinics[count] = Clinic{};
    staff[count] = GPCycle{};
    staff[count].seed += count * 91;
    offices[count] = Office{};
    rooms[count++] = r;
    rebuild();
    return true;
  }
  bool remove() {
    int index = selected();
    if (index < 0 || busy >= 0 || reception.trips[index].active()) return false;
    rooms[index] = rooms[--count];
    offices[index] = offices[count];
    staff[index] = staff[count];
    clinics[index] = clinics[count];
    if (index != count) {
      reception.trips[index] = reception.trips[count];
      for (auto& id : reception.traffic)
        if (id == count + 1) id = index + 1;
    }
    reception.trips[count] = Reception::Trip{};
    rebuild();
    return true;
  }
  void findSite() {
    int tile = level[163876] + level[163877] * 256;
    x = tile % 128;
    y = tile / 128;
    int ox = x + 3, oy = y - 4;
    for (int i = 0; i <= 24; ++i)
      for (int a = -i; a <= i; ++a)
        for (int b = -i; b <= i; ++b) {
          if (abs(a) + abs(b) != i) continue;
          x = ox + a;
          y = oy + b;
          if (valid(plan())) return;
        }
    x = ox;
    y = oy;
  }
  void home() {
    menu.x = 320000;
    menu.y = 240000;
    findSite();
    mapView.reset((x - y) * 32, (x + y) * 16);
  }
  // The camera keeps fractional pixels. Only the construction cursor snaps.
  void mapFocus() {
    cx = mapView.x();
    cy = mapView.y();
    int dx = menu.px() - 320, dy = menu.py() - 240;
    x = SDL_max(
        1, SDL_min(126, (mapView.u + 32000 + (2 * dy + dx) * 1000) / 64000));
    y = SDL_max(
        1, SDL_min(126, (mapView.v + 32000 + (2 * dy - dx) * 1000) / 64000));
  }
  bool pan(int vx, int vy, Uint32 dt) {
    if ((!vx && !vy) || busy >= 0 || furnish >= 0 || edit >= 0) return false;
    int oldX = cx, oldY = cy, oldTileX = x, oldTileY = y;
    mapView.advance(vx, vy, dt);
    mapView.u = SDL_max(64000, SDL_min(126 * 64000, mapView.u));
    mapView.v = SDL_max(64000, SDL_min(126 * 64000, mapView.v));
    mapFocus();
    return oldX != cx || oldY != cy || oldTileX != x || oldTileY != y;
  }
  void focus() {
    if (furnish < 0 && edit < 0) {
      mapFocus();
      return;
    }
    Room r = rooms[furnish >= 0 ? furnish : edit];
    cx = (r.x - r.y) * 32;
    cy = (r.x + r.y + r.size - 1) * 16 - 10;
  }
  void begin() {
    active = true;
    if (!started) {
      home();
      started = true;
    }
    repeatX = repeatY = 0;
    focus();
    cacheValid = false;
  }
  bool move(int u, int v, Uint32 now) {
    if (furnish < 0) return false;
    bool first = u != repeatX || v != repeatY;
    repeatX = u;
    repeatY = v;
    if (!u && !v) return false;
    if (!first && Sint32(now - nextMove) < 0) return false;
    nextMove = now + (first ? 290 : 105);
    if (hall.mode == Hall::Placing) {
      int next = hall.cursor + u + 128 * v;
      if (next >= 0 && next < 16384 && hall.visible(next)) {
        hall.cursor = next;
        routeToOffice();
      }
      return true;
    }
    x = SDL_min(126, SDL_max(1, x + u));
    y = SDL_min(126, SDL_max(1, y + v));
    if (furnish >= 0) {
      auto r = rooms[furnish];
      x = SDL_max(r.x, SDL_min(x, r.x + r.size - 1));
      y = SDL_max(r.y, SDL_min(y, r.y + r.size - 1));
    }
    focus();
    alignPointer();
    return true;
  }
  void draw() const {
    if (!menu.open) drawLayout();
    int i = selected();
    if (furnish >= 0 && staff[furnish].stage < 0)
      officePointer.draw(reception, type, false);
    if (edit < 0 && furnish < 0 && busy < 0)
      menu.draw(reception, type, i >= 0 && !reception.trips[i].active());
  }
  void drawLayout() const {
    if (reception.benching) {
      reception.benchHUD(*this);
      return;
    }
    if (reception.editing) {
      reception.draw(*this);
      return;
    }
    if (furnish >= 0) {
      officeHUD();
      return;
    }
    int index = selected();
    Room r = index >= 0 ? rooms[index] : plan();
    bool ready = index < 0 && valid(r);
    Uint32 green = SDL_MapRGB(screen->format, 100, 255, 176);
    Uint32 gold = SDL_MapRGB(screen->format, 255, 202, 92);
    Uint32 white = SDL_MapRGB(screen->format, 233, 246, 255);
    Uint32 ink = ready        ? green
                 : index >= 0 ? gold
                              : SDL_MapRGB(screen->format, 255, 115, 114);
    Uint32 navy = SDL_MapRGB(screen->format, 9, 27, 42);
    // Diamond outlines use the same world projection as renderRegion.
    if (busy < 0 && edit < 0 && (index < 0 || !reception.trips[index].active()))
      for (int i = 0; i < r.size; ++i)
        for (int j = 0; j < r.size; ++j) {
          int px = 320 + 32 * (r.x + i - r.y - j) - cx,
              py = 240 + 16 * (r.x + i + r.y + j) - cy;
          for (int s = 0; s < 16; ++s) {
            SDL_Rect edges[] = {{px - 2 * s - 2, py - 16 + s, 4, 2},
                                {px + 2 * s, py - 16 + s, 4, 2},
                                {px - 32 + 2 * s, py + s, 4, 2},
                                {px + 30 - 2 * s, py + s, 4, 2}};
            bool border[] = {i == 0, j == 0, j == r.size - 1, i == r.size - 1};
            for (int e = 0; e < 4; ++e)
              if (border[e] || (index < 0 && s % 4 == 0))
                SDL_FillRect(screen, &edges[e], ink);
          }
        }
    SDL_Rect bar = {32, 24, 576, 40}, footer = {32, 390, 576, 64};
    SDL_FillRect(screen, &bar, navy);
    SDL_FillRect(screen, &footer, navy);
    char stats[96];
    SDL_snprintf(stats, sizeof stats, "Dx %d   Cured %d   Left %d",
                 reception.diagnosed, reception.cured, reception.departed);
    HospitalMenu::label(43, 34, stats, green);
    char line[42];
    SDL_snprintf(line, sizeof line, "Rooms %d", count);
    HospitalMenu::label(475, 34, line, white);
    int waiting[4] = {};
    for (int i = 0; i < count; ++i) {
      auto& job = reception.trips[i];
      if (!rooms[i].type && job.visit.state == Consultation::Depart &&
          job.disease)
        ++waiting[Reception::destination(job.disease)];
    }
    for (int i = Reception::firstWait; i < Reception::endWait; i++) {
      auto& job = reception.trips[i];
      if (job.active()) ++waiting[Reception::destination(job.disease)];
    }
    if (reception.last) {
      HospitalMenu::box(32, 64, 576, 26, navy);
      SDL_snprintf(stats, sizeof stats, "%s   Rx %d   Inflator %d",
                   Reception::condition(reception.last), waiting[1],
                   waiting[3]);
      HospitalMenu::label(43, 65, stats, gold);
    }
    if (index >= 0 && reception.trips[index].active()) {
      const auto& trip = reception.trips[index];
      drawText(screen, 46, 402,
               r.type == 1   ? "PHARMACY"
               : r.type == 3 ? "INFLATOR"
                             : "GP OFFICE",
               white);
      drawText(screen, 266, 402,
               trip.moving() ? "PATIENT ON WAY"
               : trip.visit.state == Consultation::Depart
                   ? (r.type              ? "WAIT FOR EXIT"
                      : trip.disease == 3 ? "NEED INFLATOR"
                                          : "NEED PHARMACY")
               : r.type ? "TREATING"
                        : trip.visit.label(),
               green);
      HospitalMenu::label(46, 426,
                          (r.type || trip.visit.state == Consultation::Depart)
                              ? Reception::condition(trip.disease)
                              : "Consulting",
                          white);
      return;
    }
    if (edit >= 0) {
      auto e = edge(r, slot);
      bool window = r.windows & (1u << slot), door = r.door == slot;
      int t = e.tile(), px = 320 + 32 * (t % 128 - t / 128) - cx,
          py = 224 + 16 * (t % 128 + t / 128) - cy;
      int sign = e.layer() == 1 ? 1 : -1;
      ink = door        ? gold
            : window    ? white
            : usable(e) ? green
                        : SDL_MapRGB(screen->format, 255, 115, 114);
      for (int i = 0; i <= 16; i++) {
        SDL_Rect a = {px + sign * 2 * i - 1, py + i - 1, 3, 3};
        SDL_FillRect(screen, &a, ink);
        a.y -= 50;
        SDL_FillRect(screen, &a, ink);
      }
      SDL_Rect side = {px - 1, py - 50, 3, 50};
      SDL_FillRect(screen, &side, ink);
      side.x += sign * 32;
      side.y += 16;
      SDL_FillRect(screen, &side, ink);
      drawText(screen, 46, 402, "DPAD SELECT WALL", white);
      drawText(screen, 333, 402,
               door        ? "DOOR"
               : window    ? "WINDOW"
               : usable(e) ? (offices[edit].valid(r.size, entry(r, slot))
                                  ? "WALL"
                                  : "WINDOW ONLY")
                           : "BLOCKED",
               ink);
      drawText(screen, 46, 428, "A MOVE DOOR   X WINDOW   B DONE", white);
      return;
    }
    const char* names[] = {"GP OFFICE", "PHARMACY", "WARD", "INFLATOR"};
    SDL_snprintf(line, sizeof line, "%s  %dX%d", names[r.type], r.size, r.size);
    drawText(screen, 46, 402, line, white);
    drawText(screen, 333, 402,
             busy >= 0 ? "DOOR IN USE"
             : index >= 0 && clinics[index].origin
                 ? (r.type == 1 ? "NURSE READY" : "DOCTOR READY")
             : index >= 0 && (r.type == 1 || r.type == 3)
                 ? (r.type == 1 ? "Y EQUIP AND NURSE" : "Y EQUIP AND DOCTOR")
             : index >= 0 ? "A  TEST DOOR"
             : ready      ? "A  BUILD"
                          : "BLOCKED",
             ink);
    drawText(screen, 46, 428,
             index >= 0 && !r.type ? "Y FURNISH  BLACK MENU  WHITE REMOVE"
             : index >= 0          ? "BLACK MENU   WHITE REMOVE   B TITLE"
                                   : "X TYPE  Y SIZE  BLACK MENU  L3 DESK",
             white);
  }
};
static FreeBuild sandbox;
