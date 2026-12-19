#pragma once
// Round trip from a reserved queue position. Keep the same queue index
// during the detour, including the walk back from the machine.
struct Refreshment {
  int machine = 0, id = 0, bank = 0, step = 0, length = 0, units = 0, phase = 0,
      frame = 0;
  Uint16 path[10]{};
  template <class R, class M>
  bool start(R& r, const M& m, int from, int disease, int sex, Needs& needs) {
    if (needs.thirst <= 70000 || needs.cooldown || r.traffic[from])
      return false;
    needs.cooldown = 2 + r.comfort.roll() % 3;
    if (r.comfort.roll() % 10 < 2) return false;
    int q[160] = {from}, prev[160] = {-1}, depth[160] = {}, tail = 1;
    for (int head = 0; head < tail; head++) {
      int t = q[head];
      for (int k = 0; k < 4; k++) {
        int u = t + R::delta(k);
        if (!m.canStep(t, u)) continue;
        if (r.comfort.kind[u] == Comfort::Machine &&
            u + R::delta(r.comfort.face[u]) == t && !r.sodaAt[u]) {
          machine = u;
          phase = step = units = frame = 0;
          length = depth[head];
          bank = disease == 3 ? 94 : 41 + 14 * sex;
          id = 134 + (disease == 3 ? 8 : 4 * sex) + r.comfort.face[u];
          int slot = 1 + int(this - r.sodas);
          r.sodaAt[u] = slot;
          for (int i = length, j = head; i >= 0; i--, j = prev[j]) {
            path[i] = q[j];
            r.sodaAt[q[j]] = slot;
          }
          if (!length) phase = 1;
          return true;
        }
        if (depth[head] >= 7 || !m.corridor(u) || r.occupied(u) ||
            People::cell(u)[1])
          continue;
        if (r.bench[t] && u != t + R::delta(r.bench[t] - 1)) continue;
        int j = 0;
        while (j < tail && q[j] != u) j++;
        if (j == tail && tail < 160) {
          q[tail] = u;
          prev[tail] = head;
          depth[tail++] = depth[head] + 1;
        }
      }
    }
    return false;
  }
  template <class R>
  void tick(R& r, Needs& p, int dt) {
    units += dt * animationFPS;
    if (phase == 1) {
      while (units >= 1000) {
        units -= 1000;
        if (++frame == officeArt.length[id]) {
          p.drink(r.comfort.roll());
          ++r.comfort.drinks;
          phase = 2;
          break;
        }
        int cue = officeArt.frames[id][frame][4];
        if (id == 139) cue = frame == 2 ? 38 : frame == 5 ? 39 : 0;
        if ((cue == 38 || cue == 39) &&
            abs(People::worldX(machine) - cx) < 340 &&
            abs(People::worldY(machine) - cy) < 270)
          doorAudio.play(cue - 18);
      }
    } else if (units >= walkUnits) {
      units -= walkUnits;
      step += phase == 0 ? 1 : -1;
      if (step == length) phase = 1;
    }
    if (phase == 2 && !step) {
      for (int i = 0; i <= length; i++) r.sodaAt[path[i]] = 0;
      r.sodaAt[machine] = 0;
      machine = 0;
    }
  }
  template <class R>
  void paint(const R& r, SDL_Surface* dst, SDL_Rect clip, int t, int x,
             int y) const {
    if (phase == 1) {
      if (t != machine) return;
      int dir = r.comfort.face[t];
      int a = dir == 0 || dir == 3 ? t : path[length];
      officeArt.paint(dst, clip, x + People::worldX(a) - People::worldX(t),
                      y + People::worldY(a) - People::worldY(t), id, frame,
                      dir == 0);
    } else if (t == path[step])
      R::person(dst, clip, x, y, bank, path[step + (phase == 0 ? 1 : -1)] - t,
                units);
  }
};
