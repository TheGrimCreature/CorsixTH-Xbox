#pragma once
// Values in hundred-thousandths. See humanoid.lua, patient.lua and th_map.cpp.
struct Needs {
  int thirst = 0, loo = 0, warmth = 29000, happy = 100000, cooldown = 0;
  void day(int heat, bool green, Uint32 roll) {
    warmth = (3 * warmth + heat) / 4;
    int penalty = SDL_max(22000 - warmth, warmth - 36000);
    happy += penalty > 0 ? -penalty / 10 : 500;
    if (green) happy += 20;
    thirst = SDL_min(100000, thirst + warmth / 50 + 400 + int(roll % 401));
    loo = SDL_min(100000, loo + 200 + int((roll >> 10) % 601));
    if (thirst > 70000) happy -= 200;
    happy = SDL_min(100000, SDL_max(0, happy));
    if (cooldown) --cooldown;
  }
  void drink(Uint32 roll) {
    thirst = SDL_max(0, thirst - 70000 - int(roll % 30001));
    loo = SDL_min(100000, loo + 5000 + int((roll >> 12) % 5001));
  }
};
struct Comfort {
  enum { None, Machine, Plant, Radiator };
  Uint8 kind[16384]{}, face[16384]{}, green[16384]{};
  Uint16 heat[2][16384]{};
  int buffer = 0, elapsed = 0, hour = 0, day = 1, month = 1, drinks = 0;
  Uint32 seed = 93571;
  Uint32 roll() { return seed = 1664525u * seed + 1013904223u; }
  Needs fresh() {
    Needs p;
    p.thirst = roll() % 20001;
    p.loo = roll() % 20001;
    return p;
  }
  static int art(int k, int d) {
    return k == Machine ? 130 + d : k == Plant ? 6 : 128 + Office::eastArt(d);
  }
  static void sprite(SDL_Surface* dst, SDL_Rect clip, int x, int y, int k,
                     int d, bool ghost = false) {
    officeArt.paint(dst, clip, x, y, art(k, d), 0,
                    k == Radiator ? d >= 2 : false, ghost);
  }
  void plant(int t, int amount) {
    for (int y = SDL_max(0, t / 128 - 2); y <= SDL_min(127, t / 128 + 2); y++)
      for (int x = SDL_max(0, t % 128 - 2); x <= SDL_min(127, t % 128 + 2); x++)
        green[y * 128 + x] += amount;
  }
  void init() {
    for (auto& layer : heat)
      for (auto& v : layer) v = 16000;
  }
  template <class Map>
  void diffuse(const Map& m) {
    const int weather[] = {8200,  8800,  12600, 17300, 23900, 30000,
                           33900, 33100, 28300, 21000, 13600, 9500};
    auto src = heat[buffer], dst = heat[1 - buffer];
    for (int t = 129; t < 16255; t++) {
      if (!(t % 128) || t % 128 == 127) continue;
      bool outside = People::cell(t)[7] & 16;
      int sum = 0, weight = 0;
      const int dirs[] = {-128, 1, 128, -1};
      for (int d : dirs) {
        int u = t + d;
        bool border = outside != bool(People::cell(u)[7] & 16) ||
                      bool(m.tiles[t][0]) != bool(m.tiles[u][0]);
        int w = border && !m.canStep(t, u) ? 1 : 4;
        sum += src[u] * w;
        weight += w;
      }
      int h = (3 * src[t] + sum / weight + 2) / 4;
      dst[t] = kind[t] == Radiator ? (h + 40000) / 2
               : outside           ? (99 * h + weather[month - 1] + 50) / 100
                                   : h - h / 1000;
    }
    buffer ^= 1;
  }
  void update(Needs& p, int t) { p.day(heat[buffer][t], green[t], roll()); }
};
