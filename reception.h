#pragma once
#include "consultation.h"

// ReceptionDesk uses the centre tile for the staffed desk and the two
// opposite approach tiles for the patient and receptionist respectively.
struct Reception {
  static constexpr int capacity = 20, maxDesks = 8;
  static int delta(int dir) {
    const int d[] = {-128, 1, 128, -1};
    return d[dir];
  }
  struct Desk {
    int tile = 0, dir = 0, count = 0, served = 0, elapsed = 0, shift = 0,
        staffWalk = 0;
    bool staffed = false, waiting = false, noSpace = false;
    int front() const { return tile + delta(dir); }
    int back() const { return tile - delta(dir); }
    Uint16 line[capacity]{};
    Uint8 patients[capacity]{};
  } desks[maxDesks];
  // Route storage is fixed so dispatch never allocates on the Xbox heap.
  struct Trip {
    Consultation visit;
    Uint16 path[512]{};
    int n = 0, index = 0, units = 0;
    bool active() const { return visit.active(); }
    bool moving() const { return active() && index + 1 < n; }
  } trips[256];
  bool editing = false;
  int direction = 0, patient = 0, finished = 0;
  Uint8 centres[16384]{}, reserved[16384]{}, lineAt[16384]{};
  Uint16 traffic[16384]{};
  int selected(int t) const { return int(centres[t]) - 1; }
  bool occupied(int t) const { return reserved[t] || lineAt[t] || traffic[t]; }
  int freeSlot() const {
    for (int i = 0; i < maxDesks; i++)
      if (!desks[i].tile) return i;
    return -1;
  }
  template <class Map>
  bool clear(const Map& m, int t) const {
    if (t < 129 || t >= 16384 - 129 || t % 128 < 1 || t % 128 > 126 ||
        !m.corridor(t) || People::cell(t)[1] || occupied(t))
      return false;
    for (int i = 0; i < m.count; i++) {
      auto r = m.rooms[i];
      if (m.edge(r, r.door).outside == t) return false;
    }
    return true;
  }
  template <class Map>
  bool valid(const Map& m, int t, int dir) const {
    if (freeSlot() < 0 || !clear(m, t)) return false;
    for (int i = 0; i < 4; i++) {
      int n = t + delta((dir + i) % 4);
      if (!clear(m, n) || !m.canStep(t, n)) return false;
    }
    return m.valid({t % 128, t / 128, 1, 0});
  }
  template <class Map>
  bool place(Map& m, int t) {
    if (!valid(m, t, direction)) return false;
    int slot = freeSlot();
    auto& d = desks[slot];
    d = Desk{};
    d.tile = t;
    d.dir = direction;
    centres[t] = slot + 1;
    reserved[t] = reserved[d.front()] = reserved[d.back()] = 1;
    doorAudio.play(7);
    return true;
  }
  template <class Map>
  bool add(Map& m, Desk& d) {
    if (traffic[d.front()] || d.shift || d.count == capacity) return false;
    int t = d.front();
    // Prefer a straight line. Bend around walls and other occupied tiles.
    if (d.count) {
      int last = d.line[d.count - 1];
      t = 0;
      for (int j = 0; j < 4; j++) {
        int dir = (d.dir + (j == 2 ? 3 : j == 3 ? 2 : j)) % 4;
        int n = last + delta(dir);
        if (clear(m, n) && m.canStep(last, n)) {
          t = n;
          break;
        }
      }
      if (!t) {
        d.noSpace = true;
        return false;
      }
    }
    d.noSpace = false;
    lineAt[t] = d.count + 1;
    d.line[d.count] = t;
    d.patients[d.count++] = patient;
    return true;
  }
  void undo(Desk& d) {
    if (d.shift) return;
    d.noSpace = false;
    if (d.count) {
      lineAt[d.line[--d.count]] = 0;
      if (!d.count) {
        d.elapsed = 0;
        d.waiting = false;
      }
    } else if (d.staffed) {
      d.staffed = false;
      d.staffWalk = 0;
    } else {
      centres[d.tile] = reserved[d.tile] = reserved[d.front()] =
          reserved[d.back()] = 0;
      d = Desk{};
    }
  }
  template <class Map>
  void button(Map& m, int button) {
    int t = m.y * 128 + m.x, slot = selected(t);
    if (button == SDL_CONTROLLER_BUTTON_B ||
        button == SDL_CONTROLLER_BUTTON_LEFTSTICK)
      editing = false;
    else if (button == SDL_CONTROLLER_BUTTON_X)
      patient ^= 1;
    else if (button == SDL_CONTROLLER_BUTTON_Y && slot < 0)
      direction = (direction + 1) % 4;
    else if (button == SDL_CONTROLLER_BUTTON_LEFTSHOULDER && slot >= 0)
      undo(desks[slot]);
    else if (button == SDL_CONTROLLER_BUTTON_A) {
      if (slot < 0) {
        place(m, t);
        return;
      }
      auto& d = desks[slot];
      if (!d.staffed) {
        d.staffed = true;
        d.staffWalk = walkUnits;
        doorAudio.play(6);
      } else
        add(m, d);
    }
  }
  template <class Map>
  bool dispatch(Map& m, Desk& d) {
    static Uint16 parent[16384], queue[16384], goals[16384];
    memset(goals, 0, sizeof goals);
    bool available = false;
    for (int i = 0; i < m.count; i++) {
      auto r = m.rooms[i];
      if (r.type || m.staff[i].stage < 0 || !m.offices[i].ready() ||
          trips[i].active() || i == m.edit || i == m.furnish ||
          m.busy == m.threshold(r))
        continue;
      goals[m.edge(r, r.door).outside] = i + 1;
      available = true;
    }
    if (!available) return false;
    memset(parent, 0xff, sizeof parent);
    int head = 0, tail = 1;
    queue[0] = d.front();
    parent[d.front()] = d.front();
    while (head < tail) {
      int t = queue[head++];
      if (goals[t]) {
        int i = goals[t] - 1;
        auto& trip = trips[i];
        auto r = m.rooms[i];
        auto e = m.edge(r, r.door);
        int n = 1;
        for (int u = t; u != d.front(); u = parent[u]) n++;
        if (n > 512) return false;
        trip.visit.patient = d.patients[0];
        if (!trip.visit.admit(m.offices[i], r.size, m.entry(r, r.door),
                              e.inside > e.outside, m.staff[i]))
          return false;
        trip.index = trip.units = 0;
        trip.n = n;
        for (int j = n - 1; j >= 0; j--) {
          trip.path[j] = t;
          traffic[t] = i + 1;
          t = parent[t];
        }
        return true;
      }
      for (int k = 0; k < 4; k++) {
        int u = t + delta(k);
        if (u < 0 || u >= 16384 || parent[u] != 65535 || occupied(u) ||
            !m.corridor(u) || People::cell(u)[1] || !m.canStep(t, u))
          continue;
        parent[u] = t;
        queue[tail++] = u;
      }
    }
    return false;
  }
  template <class Map>
  bool tick(Map& m, int dt) {
    bool dirty = false;
    for (auto& d : desks) {
      if (!d.tile || !d.staffed) continue;
      if (d.staffWalk) {
        d.staffWalk = SDL_max(0, d.staffWalk - dt * animationFPS);
        dirty = true;
        continue;
      }
      if (d.shift) {
        dirty = true;
        d.shift -= dt * animationFPS;
        if (d.shift <= 0) {
          d.shift = 0;
          lineAt[d.line[d.count]] = 0;
        }
        continue;
      }
      if (!d.count) continue;
      d.elapsed += dt;
      // reception_desk.lua: 4 + 50 * (1 - skill) ticks at skill 0.5.
      if (d.elapsed < 2900) continue;
      dirty = true;
      if (!dispatch(m, d)) {
        d.waiting = true;
        d.elapsed = 2400;
        continue;
      }
      d.waiting = d.noSpace = false;
      d.elapsed = 0;
      d.served++;
      --d.count;
      for (int i = 0; i < d.count; i++) d.patients[i] = d.patients[i + 1];
      if (d.count)
        d.shift = walkUnits;
      else
        lineAt[d.front()] = 0;
    }
    for (int i = 0; i < m.count; i++) {
      auto& trip = trips[i];
      if (!trip.moving()) continue;
      dirty = true;
      trip.units += dt * animationFPS;
      if (trip.units >= walkUnits) {
        traffic[trip.path[trip.index++]] = 0;
        trip.units -= walkUnits;
        if (!trip.moving()) traffic[trip.path[trip.index]] = 0;
      }
    }
    return dirty;
  }
  static void person(SDL_Surface* dst, SDL_Rect clip, int px, int py, int bank,
                     int d, int progress) {
    bool flip = d == -1 || d == 128;
    int id = bank + (d > 0) + (progress < 0 ? 2 : 0);
    if (progress >= 0) {
      px += (flip ? -32 : 32) * progress / walkUnits;
      py += (d > 0 ? 16 : -16) * progress / walkUnits;
    }
    officeArt.paint(dst, clip, px, py, id, progress < 0 ? 0 : progress / 1000,
                    flip);
  }
  void paint(SDL_Surface* dst, SDL_Rect clip, int t, int px, int py) const {
    if (centres[t]) {
      auto& d = desks[centres[t] - 1];
      bool behind = d.dir == 0 || d.dir == 3;
      int id = 59 + Office::eastArt(d.dir);
      if (behind) officeArt.paint(dst, clip, px, py, id, 0, d.dir >= 2);
      if (d.staffed && !d.staffWalk)
        person(dst, clip, px, py, 59, delta(d.dir), -1);
      if (!behind) officeArt.paint(dst, clip, px, py, id, 0, d.dir >= 2);
    }
    if (lineAt[t] || reserved[t]) {
      for (auto& d : desks) {
        if (!d.tile) continue;
        if (d.staffWalk && t == d.back())
          person(dst, clip, px, py, 63, delta(d.dir), walkUnits - d.staffWalk);
        // While advancing, each patient is still drawn from their old tile.
        // The departing patient has the front tile to themselves.
        int source = int(lineAt[t]) - 1;
        int j = source - (d.shift ? 1 : 0);
        if (j < 0 || j >= d.count || d.line[source] != t) continue;
        int dest = d.shift ? d.line[j] : j ? d.line[j - 1] : d.tile;
        person(dst, clip, px, py, 41 + 14 * d.patients[j], dest - t,
               d.shift ? walkUnits - d.shift : -1);
        break;
      }
    }
    if (traffic[t]) {
      auto& trip = trips[traffic[t] - 1];
      if (trip.moving() && trip.path[trip.index] == t)
        person(dst, clip, px, py, 41 + 14 * trip.visit.patient,
               trip.path[trip.index + 1] - t, trip.units);
    }
  }
  template <class Map>
  void draw(const Map& m) const {
    auto white = SDL_MapRGB(screen->format, 233, 246, 255),
         green = SDL_MapRGB(screen->format, 100, 255, 176);
    auto red = SDL_MapRGB(screen->format, 255, 115, 114),
         navy = SDL_MapRGB(screen->format, 9, 27, 42);
    auto gold = SDL_MapRGB(screen->format, 255, 202, 92);
    int t = m.y * 128 + m.x, i = selected(t);
    bool ok = i >= 0 || valid(m, t, direction);
    int dir = i >= 0 ? desks[i].dir : direction;
    int x = 320 + People::worldX(t) - cx, y = 240 + People::worldY(t) - cy;
    if (i < 0 && ok)
      officeArt.paint(screen, {0, 0, 640, 480}, x, y - 16,
                      59 + Office::eastArt(dir), 0, dir >= 2, true);
    for (int a = -1; a <= 1; a++) {
      int u = t + a * delta(dir), left = 320 + People::worldX(u) - cx,
          top = 240 + People::worldY(u) - cy;
      Uint32 color = !ok ? red : a < 0 ? white : a == 0 ? gold : green;
      for (int j = 0; j < 16; j++)
        for (int sign = -1; sign <= 1; sign += 2) {
          SDL_Rect mark = {left + sign * 2 * j - 1, top - 16 + j, 3, 2};
          SDL_FillRect(screen, &mark, color);
          mark.y = top + 16 - j;
          SDL_FillRect(screen, &mark, color);
        }
    }
    SDL_Rect top = {32, 24, 576, 40}, bottom = {32, 390, 576, 64};
    SDL_FillRect(screen, &top, navy);
    SDL_FillRect(screen, &bottom, navy);
    char text[44];
    int total = 0;
    for (auto& d : desks) total += d.count;
    SDL_snprintf(text, sizeof text, "RECEPTION    WAITING %d    VISITS %d",
                 total, finished);
    drawText(screen, 46, 36, text, green);
    if (i < 0) {
      const char* names[] = {"NORTH", "EAST", "SOUTH", "WEST"};
      SDL_snprintf(text, sizeof text, "%s   %s", names[dir],
                   ok               ? "A PLACE DESK"
                   : freeSlot() < 0 ? "DESK LIMIT"
                                    : "BLOCKED");
      drawText(screen, 46, 402, text, ok ? green : red);
      drawText(screen, 46, 428, "Y ROTATE    GREEN FRONT    B DONE", white);
    } else {
      auto& d = desks[i];
      if (!d.staffed)
        drawText(screen, 46, 402, "A ASSIGN RECEPTIONIST", green);
      else {
        SDL_snprintf(text, sizeof text, "A ADD %s   LINE %d   %s",
                     patient ? "FEMALE" : "MALE", d.count,
                     d.count == capacity ? "FULL"
                     : d.noSpace         ? "NO SPACE"
                     : d.shift           ? "MOVING"
                     : d.waiting         ? "WAIT FOR GP"
                     : d.staffWalk       ? "STARTING"
                     : d.count           ? "CHECKING IN"
                                         : "READY");
        drawText(screen, 46, 402, text, d.waiting ? gold : green);
      }
      drawText(screen, 46, 428,
               d.count     ? "X PATIENT   WHITE UNDO   B DONE"
               : d.staffed ? "X PATIENT   WHITE UNSTAFF   B DONE"
                           : "WHITE REMOVE    B DONE",
               white);
    }
  }
};
