#pragma once
#include "clinic.h"
#include "comfort.h"
#include "refreshment.h"

// ReceptionDesk uses the centre tile for the staffed desk and the two
// opposite approach tiles for the patient and receptionist respectively.
struct Reception {
  static constexpr int capacity = 20, maxDesks = 8;
  static int delta(int dir) {
    const int d[] = {-128, 1, 128, -1};
    return d[dir];
  }
  bool fastNeeds = false;
  Comfort comfort;
  Refreshment sodas[maxDesks + capacity]{};
  Uint8 sodaAt[16384]{};
  struct Desk {
    Needs needs[capacity];
    int tile = 0, dir = 0, count = 0, served = 0, elapsed = 0, shift = 0,
        staffWalk = 0;
    bool staffed = false, waiting = false, noSpace = false;
    int front() const { return tile + delta(dir); }
    int back() const { return tile - delta(dir); }
    Uint16 line[capacity]{};
    Uint8 illness[capacity]{}, patients[capacity]{};
  } desks[maxDesks];
  // Route storage is fixed so dispatch never allocates on the Xbox heap.
  static constexpr int firstWait = 256 + maxDesks,
                       endWait = firstWait + capacity;
  struct Trip {
    Needs needs;
    Consultation visit;
    int disease = 0, retry = 0, seatTime = 0;
    Uint32 order = 0;
    Uint16 path[512]{};
    int n = 0, index = 0, units = 0;
    bool active() const { return visit.active(); }
    bool moving() const { return active() && index + 1 < n; }
  } trips[endWait];
  // Homeward walkers no longer own a room or exclusively reserve a corridor.
  // Track remaining tiles separately to protect paths during construction.
  static constexpr int exitSlots = 256;
  struct Departure {
    Uint16 path[512], next;
    int index, n, units, bank;
  } departures[exitSlots]{};
  Uint16 homeAt[16384]{}, homePath[16384]{};
  Uint32 nextOrder = 0;
  int leaving = 0;
  void linkExit(int i) {
    auto& a = departures[i];
    auto& head = homeAt[a.path[a.index]];
    a.next = head;
    head = i + 1;
  }
  bool tickDepartures(int dt) {
    if (!leaving) return false;
    for (auto& a : departures)
      if (a.n) homeAt[a.path[a.index]] = 0;
    for (int i = 0; i < exitSlots; i++) {
      auto& a = departures[i];
      if (!a.n) continue;
      a.units += dt * animationFPS;
      if (a.units >= walkUnits) {
        a.units -= walkUnits;
        --homePath[a.path[a.index++]];
        if (a.index + 1 == a.n) {
          --homePath[a.path[a.index]];
          a.n = 0;
          --leaving;
          ++departed;
          continue;
        }
      }
      linkExit(i);
    }
    return true;
  }
  Uint16 standing[16384]{};
  static constexpr int entrance = -2, exitDoor = -1;
  static int arrivalId(int desk) { return 256 + desk; }
  Trip& inbound(Desk& d) { return trips[arrivalId(int(&d - desks))]; }
  bool approaching(const Desk& d) const {
    return trips[arrivalId(int(&d - desks))].active();
  }
  bool editing = false, arrivals = false, benching = false;
  static constexpr int seatGoal = 4, queueGoal = 5;
  Uint8 bench[16384]{}, approach[16384]{};
  int facing = 0, benches = 0;
  static int pose(const Trip& w, int dir, int phase) {
    return 108 + 6 * (w.disease == 3 ? 2 : w.visit.patient) + 2 * phase +
           Office::eastArt(dir);
  }
  template <class Map>
  bool benchValid(Map& m, int t) const {
    int front = t + delta(facing);
    return clear(m, t) && !approach[t] && clear(m, front) &&
           m.canStep(t, front) && m.valid({t % 128, t / 128, 1, 0});
  }
  template <class Map>
  void benchButton(Map& m, int b) {
    int t = m.x + 128 * m.y;
    if (b == SDL_CONTROLLER_BUTTON_B) benching = false;
    if (b == SDL_CONTROLLER_BUTTON_Y) facing = (facing + 1) % 4;
    if (b == SDL_CONTROLLER_BUTTON_A && benchValid(m, t)) {
      bench[t] = facing + 1;
      ++approach[t + delta(facing)];
      ++benches;
      doorAudio.play(7);
    }
    if (b == SDL_CONTROLLER_BUTTON_LEFTSHOULDER && bench[t] && !traffic[t] &&
        !standing[t]) {
      --approach[t + delta(bench[t] - 1)];
      bench[t] = 0;
      --benches;
    }
  }
  template <class Map>
  void benchHUD(Map& m) const {
    int t = m.x + 128 * m.y;
    bool ok = !bench[t] && benchValid(m, t);
    SDL_Rect box = {32, 390, 576, 64};
    SDL_FillRect(screen, &box, 0x102437);
    const char* names[] = {"NORTH", "EAST", "SOUTH", "WEST"};
    drawText(screen, 46, 401,
             bench[t] ? (traffic[t] || standing[t] ? "BENCH RESERVED"
                                                   : "WHITE REMOVE")
             : ok     ? "A PLACE BENCH"
                      : "BLOCKED",
             ok ? 0x68ffbe : 0xffcb78);
    drawText(screen, 400, 401, names[bench[t] ? bench[t] - 1 : facing],
             0xffffff);
    drawText(screen, 46, 428, "Y ROTATE    B DONE", 0xffffff);
  }
  int mode = 0, arrivalTime = 0, diagnosed = 0, cured = 0, departed = 0,
      last = 0;
  static const char* condition(int id) {
    const char* names[] = {"GP only", "Uncommon Cold", "Heaped Piles",
                           "Bloaty Head", "Mixed cases"};
    return names[id];
  }
  static int destination(int id) { return id == 3 ? 3 : 1; }
  int direction = 0, patient = 0, finished = 0;
  Uint8 centres[16384]{}, reserved[16384]{}, lineAt[16384]{};
  Uint16 traffic[16384]{};
  int selected(int t) const { return int(centres[t]) - 1; }
  bool occupied(int t) const {
    return sodaAt[t] || reserved[t] || lineAt[t] || traffic[t] || standing[t];
  }
  int freeSlot() const {
    for (int i = 0; i < maxDesks; i++)
      if (!desks[i].tile) return i;
    return -1;
  }
  template <class Map>
  bool clear(const Map& m, int t) const {
    if (t < 129 || t >= 16384 - 129 || t % 128 < 1 || t % 128 > 126 ||
        comfort.kind[t] || !m.corridor(t) || People::cell(t)[1] || occupied(t))
      return false;
    for (int i = 0; i < m.count; i++) {
      auto r = m.rooms[i];
      if (m.edge(r, r.door).outside == t) return false;
    }
    return true;
  }
  template <class Map>
  bool valid(const Map& m, int t, int dir) const {
    if (freeSlot() < 0 || approach[t] || !clear(m, t)) return false;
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
  Uint32 randomState = 0xa5b34321u;
  int randomCase() {
    randomState ^= randomState << 13;
    randomState ^= randomState >> 17;
    randomState ^= randomState << 5;
    return 1 + randomState % 3;
  }
  template <class Map>
  bool add(Map& m, Desk& d, bool automatic = false) {
    if (approaching(d) || traffic[d.front()] || d.shift || d.count == capacity)
      return false;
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

    int disease = automatic || mode == 4 ? randomCase() : mode;
    int sex = disease == 3 ? 0 : automatic ? int(randomState >> 31) : patient;
    if (disease &&
        !route(m, t, entrance, disease, sex, arrivalId(int(&d - desks)))) {
      d.noSpace = true;
      return false;
    }
    lineAt[t] = d.count + 1;
    d.line[d.count] = t;
    d.needs[d.count] = comfort.fresh();
    d.illness[d.count] = disease;
    d.patients[d.count++] = sex;
    return true;
  }
  void undo(Desk& d) {
    if (d.shift || sodas[&d - desks].machine) return;
    d.noSpace = false;
    if (approaching(d)) {
      auto& trip = inbound(d);
      for (int j = trip.index; j < trip.n; j++)
        if (traffic[trip.path[j]] == 1 + int(&trip - trips))
          traffic[trip.path[j]] = 0;
      trip.visit.cancel();
    }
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
  // A checked-in patient reserves a corridor path until each tile clears.
  template <class Map>
  bool route(Map& m, int start, int target, int disease, int sex,
             int source = -1, bool passLine = false) {
    static Uint16 parent[16384], queue[16384], goals[16384];
    memset(goals, 0, sizeof goals);
    bool available = target < 0;
    if (target == seatGoal) {
      if (!benches) return false;
      for (int t = 0; t < 16384; t++)
        if (bench[t] && !traffic[t] && !standing[t]) {
          goals[t] = source + 1;
          available = true;
        }
    }
    for (int i = 0; i < m.count; i++) {
      auto r = m.rooms[i];
      if (target == queueGoal && r.type == destination(disease) &&
          m.clinics[i].ready()) {
        // Leave the doorway clear for the patient coming out.
        int door = m.edge(r, r.door).outside;
        for (int k = 0; k < 4; k++) {
          int t = door + delta(k);
          if (t != start && clear(m, t) && m.canStep(door, t)) {
            goals[t] = source + 1;
            available = true;
          }
        }
      }
      if (r.type != target || trips[i].active() || i == m.edit ||
          i == m.furnish || i == m.placeRoom || m.busy == m.threshold(r))
        continue;
      if (target == 0 ? (m.staff[i].stage < 0 || !m.offices[i].ready())
                      : (!m.clinics[i].ready() || m.clinics[i].returning))
        continue;
      goals[m.edge(r, r.door).outside] = i + 1;
      available = true;
    }
    if (!available || (traffic[start] && target != exitDoor)) return false;
    memset(parent, 0xff, sizeof parent);
    int head = 0, tail = 1;
    queue[0] = parent[start] = start;
    while (head < tail) {
      int t = queue[head++];
      bool outside = People::cell(t)[7] & 16;
      if (goals[t] || (outside && target < 0)) {
        int i = target < 0 ? source : goals[t] - 1;
        auto& trip = trips[i];
        int n = 1;
        for (int u = t; u != start; u = parent[u]) n++;
        // Search from reception outwards and walk the path in reverse.
        if (target == entrance) {
          if (n < 2 || n > 512 - capacity) return false;
          trip.visit.state = Consultation::Waiting;
          trip.visit.patient = sex;
          trip.visit.enlarged = disease == 3;
          trip.disease = disease;
          trip.index = trip.units = 0;
          trip.n = n;
          for (int j = 0; j < n; j++) {
            trip.path[j] = t;
            traffic[t] = i + 1;
            t = parent[t];
          }
          return true;
        }
        if (n > 512) return false;
        if (target == exitDoor) {
          int slot = 0;
          while (slot < exitSlots && departures[slot].n) ++slot;
          if (slot == exitSlots || n < 2) return false;
          auto& a = departures[slot];
          a.index = a.units = 0;
          a.n = n;
          a.bank = 41 + 14 * sex;
          for (int j = n - 1; j >= 0; j--) {
            a.path[j] = t;
            ++homePath[t];
            t = parent[t];
          }
          ++leaving;
          linkExit(slot);
          return true;
        }
        trip.visit.patient = sex;
        trip.visit.enlarged = disease == 3 && target >= 0;
        trip.seatTime = bench[start] ? 2000 : 0;
        if (target == seatGoal || target == queueGoal) {
          trip.visit.state = Consultation::Depart;
        } else {
          auto r = m.rooms[i];
          auto e = m.edge(r, r.door);
          if (!target) {
            if (!trip.visit.admit(m.offices[i], r.size, m.entry(r, r.door),
                                  e.inside > e.outside, m.staff[i]))
              return false;
          } else if (target > 0) {
            auto& v = trip.visit;
            v.state = Consultation::Waiting;
            v.tile = v.entry = m.entry(r, r.door);
            v.reverse = e.inside > e.outside;
            v.frame = v.units = 0;
          }
        }
        if (source >= 0)
          trip.needs = trips[source].needs;
        else if (!target)
          for (auto& desk : desks)
            if (desk.tile && desk.front() == start) trip.needs = desk.needs[0];
        trip.disease = disease;

        trip.retry = 0;
        trip.index = trip.units = 0;
        trip.n = n;
        for (int j = n - 1; j >= 0; j--) {
          trip.path[j] = t;
          if (n > 1) traffic[t] = i + 1;
          t = parent[t];
        }
        return true;
      }
      for (int k = 0; k < 4; k++) {
        int u = t + delta(k);
        if (u < 0 || u >= 16384 || parent[u] != 65535 ||
            (occupied(u) && !(target == exitDoor && passLine) &&
             !(passLine && (lineAt[u] || standing[u]) && !traffic[u] &&
               !reserved[u])) ||
            !m.canStep(t, u))
          continue;
        if (bench[t] && u != t + delta(bench[t] - 1)) continue;
        if (bench[u]) {
          if (target != seatGoal || !goals[u] || t != u + delta(bench[u] - 1))
            continue;
        } else if (!(target < 0 && (People::cell(u)[7] & 16)) &&
                   (!m.corridor(u) || People::cell(u)[1]))
          continue;
        parent[u] = t;
        queue[tail++] = u;
      }
    }
    // A stationary reception line can span an entire corridor. Allow
    // referrals and departures to cross it only if there is no clear path.
    if (!passLine && target != entrance)
      return route(m, start, target, disease, sex, source, true);
    return false;
  }
  template <class Map>
  bool dispatch(Map& m, Desk& d) {
    return route(m, d.front(), 0, d.illness[0], d.patients[0]);
  }
  template <class Map>
  void followUp(Map& m, int i, int dt) {
    auto& trip = trips[i];
    if ((trip.retry -= dt) > 0) return;
    trip.retry = 500;
    auto r = m.rooms[i];
    int start = m.edge(r, r.door).outside;
    if (r.type) {
      if (route(m, start, exitDoor, trip.disease, trip.visit.patient, i)) {
        trip.visit.cancel();
        for (int j = firstWait; j < endWait; j++)
          if (trips[j].active() && destination(trips[j].disease) == r.type)
            trips[j].retry = 0;
      }
      return;
    }
    bool queued = false;
    for (int j = firstWait; j < endWait; j++)
      if (trips[j].active() &&
          destination(trips[j].disease) == destination(trip.disease) &&
          !trips[j].moving())
        queued = true;
    if (!queued && route(m, start, destination(trip.disease), trip.disease,
                         trip.visit.patient, i)) {
      trip.visit.cancel();
      return;
    }
    // Step off the threshold into a separate waiting slot. Keep the
    // diagnosis with the patient so a new consultation can start.
    if (traffic[start]) return;
    int slot = firstWait;
    while (slot < endWait && trips[slot].active()) ++slot;
    if (slot == endWait) return;
    trips[slot].needs = trip.needs;
    trips[slot].order = ++nextOrder;
    if (route(m, start, seatGoal, trip.disease, trip.visit.patient, slot) ||
        route(m, start, queueGoal, trip.disease, trip.visit.patient, slot)) {
      trip.visit.cancel();
      return;
    }
    for (int k = 0; k < 4; k++) {
      int u = start + delta(k);
      if (!clear(m, u) || !m.canStep(start, u)) continue;
      bool entranceTile = false;
      for (int side = 0; side < 4; side++) {
        int n = u + delta(side);
        if (m.canStep(u, n) && (People::cell(n)[7] & 16)) entranceTile = true;
      }
      if (entranceTile) continue;
      auto& w = trips[slot];
      w.visit = trip.visit;
      w.disease = trip.disease;
      w.retry = 0;
      w.index = w.units = 0;
      w.n = 2;
      w.path[0] = start;
      w.path[1] = u;
      traffic[start] = traffic[u] = slot + 1;
      trip.visit.cancel();
      return;
    }
  }
  template <class Map>
  bool tick(Map& m, int dt) {
    bool dirty = tickDepartures(dt);
    comfort.elapsed += dt;
    if (comfort.elapsed >= 100) {
      comfort.elapsed -= 100;
      comfort.diffuse(m);
      if ((comfort.hour += fastNeeds ? 10 : 1) >= 50) {
        comfort.hour = 0;
        dirty = true;
        const int monthDays[] = {31, 28, 31, 30, 31, 30,
                                 31, 31, 30, 31, 30, 31};
        if (++comfort.day > monthDays[comfort.month - 1]) {
          comfort.day = 1;
          comfort.month = comfort.month % 12 + 1;
        }
        for (auto& d : desks)
          for (int j = 0; j < d.count; j++)
            comfort.update(d.needs[j], d.line[j]);
        for (int i = 0; i < endWait; i++) {
          auto& a = trips[i];
          if (!a.active() || (i >= 256 && i < firstWait)) continue;
          int t = a.path[a.index];
          if (i < m.count && !a.moving()) {
            auto r = m.rooms[i];
            int p = a.visit.tile;
            t = r.x + p % 8 + 128 * (r.y + p / 8);
          }
          comfort.update(a.needs, t);
        }
      }
    }
    // Reused slots must not let a new arrival jump an older referral.
    int ready[capacity], count = 0;
    for (int i = firstWait; i < endWait; i++)
      if (trips[i].active()) {
        int j = count++;
        while (j && trips[ready[j - 1]].order > trips[i].order) {
          ready[j] = ready[j - 1];
          --j;
        }
        ready[j] = i;
      }
    for (int k = 0; k < count; k++) {
      int i = ready[k];
      auto& w = trips[i];
      if (!w.active()) continue;
      int t = w.path[w.n - 1];
      if (w.moving()) {
        walk(w, dt);
        dirty = true;
        if (!w.moving()) {
          standing[t] = i + 1;
          if (bench[t]) w.seatTime = 2000;
        }
      }
      if (w.seatTime) {
        w.seatTime = SDL_max(0, w.seatTime - dt * animationFPS);
        if (!w.seatTime && abs(People::worldX(t) - cx) < 340 &&
            abs(People::worldY(t) - cy) < 260)
          doorAudio.play(9);
        dirty = true;
        continue;
      }
      auto& soda = sodas[maxDesks + i - firstWait];
      if (soda.machine) {
        soda.tick(*this, w.needs, dt);
        dirty = true;
        continue;
      }
      if (w.moving() || (w.retry -= dt) > 0) continue;
      w.retry = 500;
      if (route(m, t, destination(w.disease), w.disease, w.visit.patient, i)) {
        standing[t] = 0;
        w.visit.cancel();
        dirty = true;
      } else if (soda.start(*this, m, t, w.disease, w.visit.patient, w.needs)) {
        dirty = true;
      } else if (!bench[t] &&
                 route(m, t, seatGoal, w.disease, w.visit.patient, i)) {
        standing[t] = 0;
        dirty = true;
      }
    }
    if (arrivals && (arrivalTime += dt) >= 8000) {
      arrivalTime = 0;
      Desk* shortest = nullptr;
      for (auto& d : desks)
        if (d.staffed && !approaching(d) && !d.shift && d.count < capacity &&
            (!shortest || d.count < shortest->count))
          shortest = &d;
      if (shortest && add(m, *shortest, true)) dirty = true;
    }
    for (auto& d : desks) {
      if (!d.tile || !d.staffed) continue;
      if (approaching(d)) {
        auto& a = inbound(d);
        dirty = true;
        if (a.moving()) walk(a, dt);
        if (!a.moving() && !d.shift) a.visit.cancel();
      }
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
      if (d.count <= int(approaching(d))) continue;
      auto& soda = sodas[&d - desks];
      if (soda.machine) {
        soda.tick(*this, d.needs[0], dt);
        dirty = true;
        continue;
      }
      if (soda.start(*this, m, d.front(), d.illness[0], d.patients[0],
                     d.needs[0])) {
        dirty = true;
        continue;
      }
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
      for (int i = 0; i < d.count; i++) {
        d.needs[i] = d.needs[i + 1];
        d.patients[i] = d.patients[i + 1];
        d.illness[i] = d.illness[i + 1];
      }
      if (approaching(d)) {
        // The queue shrank while the new patient was walking to its tail.
        // Follow the vacated tile once the queue takes its next step.
        auto& a = inbound(d);
        int tail = d.line[d.count - 1];
        a.path[a.n++] = tail;
        // The front tile is still occupied by the departing GP referral.
        if (d.count > 1) traffic[tail] = 1 + int(&a - trips);
      }
      if (d.count)
        d.shift = walkUnits;
      else
        lineAt[d.front()] = 0;
    }
    for (int i = 0; i < m.count; i++) {
      auto& trip = trips[i];
      if (!trip.moving()) continue;
      dirty = true;
      walk(trip, dt);
    }
    return dirty;
  }
  void walk(Trip& trip, int dt) {
    if (trip.seatTime) {
      trip.seatTime = SDL_max(0, trip.seatTime - dt * animationFPS);
      int t = trip.path[0];
      if (!trip.seatTime && abs(People::worldX(t) - cx) < 340 &&
          abs(People::worldY(t) - cy) < 260)
        doorAudio.play(10);
      return;
    }
    trip.units += dt * animationFPS;
    if (trip.units >= walkUnits) {
      traffic[trip.path[trip.index++]] = 0;
      trip.units -= walkUnits;
      if (!trip.moving() &&
          traffic[trip.path[trip.index]] == 1 + int(&trip - trips))
        traffic[trip.path[trip.index]] = 0;
    }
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
  static void paintDesk(SDL_Surface* dst, SDL_Rect clip, int px, int py,
                        int dir) {
    officeArt.paint(dst, clip, px, py, 59 + Office::eastArt(dir), 0, dir >= 2);
  }
  static void paintBench(SDL_Surface* dst, SDL_Rect clip, int px, int py,
                         int dir) {
    officeArt.paint(dst, clip, px, py, 106 + Office::eastArt(dir), 0, dir >= 2);
  }
  void paint(SDL_Surface* dst, SDL_Rect clip, int t, int px, int py) const {
    if (comfort.kind[t] && (!sodaAt[t] || sodas[sodaAt[t] - 1].phase != 1))
      Comfort::sprite(dst, clip, px, py, comfort.kind[t], comfort.face[t]);
    if (sodaAt[t]) {
      if (bench[t])
        officeArt.paint(dst, clip, px, py, 106 + Office::eastArt(bench[t] - 1),
                        0, bench[t] >= 3);
      sodas[sodaAt[t] - 1].paint(*this, dst, clip, t, px, py);
      return;
    }
    if (bench[t]) {
      int dir = bench[t] - 1;
      int id = standing[t] ? standing[t] : traffic[t];
      if (id) {
        const auto& w = trips[id - 1];
        if (standing[t] || (w.seatTime && w.path[0] == t)) {
          int phase = !standing[t] ? 2 : w.seatTime ? 0 : 1;
          officeArt.paint(dst, clip, px, py, pose(w, dir, phase),
                          w.seatTime && w.seatTime <= 1000 ? 1 : 0, dir >= 2);
          return;
        }
      }
      paintBench(dst, clip, px, py, dir);
    }
    if (centres[t]) {
      auto& d = desks[centres[t] - 1];
      bool behind = d.dir == 0 || d.dir == 3;
      if (behind) paintDesk(dst, clip, px, py, d.dir);
      if (d.staffed && !d.staffWalk)
        person(dst, clip, px, py, 59, delta(d.dir), -1);
      if (!behind) paintDesk(dst, clip, px, py, d.dir);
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
        if (j < 0 || j >= d.count - int(approaching(d)) || d.line[source] != t)
          continue;
        int dest = d.shift ? d.line[j] : j ? d.line[j - 1] : d.tile;
        person(dst, clip, px, py,
               d.illness[j] == 3 ? 94 : 41 + 14 * d.patients[j], dest - t,
               d.shift ? walkUnits - d.shift : -1);
        break;
      }
    }
    if (standing[t])
      person(dst, clip, px, py, trips[standing[t] - 1].visit.bank() + 10, 1,
             -1);
    for (int id = homeAt[t]; id;) {
      const auto& a = departures[id - 1];
      int d = a.path[a.index + 1] - t;
      person(dst, clip, px + (d > 0 ? 4 : -4), py, a.bank, d, a.units);
      id = a.next;
    }
    if (traffic[t]) {
      auto& trip = trips[traffic[t] - 1];
      if (trip.moving() && trip.path[trip.index] == t)
        person(dst, clip, px, py, trip.visit.bank() + 10,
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
                     mode == 3 ? "MALE"
                     : patient ? "FEMALE"
                               : "MALE",
                     d.count,
                     d.count == capacity ? "FULL"
                     : approaching(d)    ? "ARRIVING"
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
