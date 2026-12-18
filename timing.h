#pragma once
#include <SDL.h>

// Count elapsed milliseconds in thousandths of an animation frame.
constexpr int animationFPS = 15;
constexpr int walkFrames = 6;
constexpr int walkUnits = 1000 * walkFrames;

// Keep the old per-axis response and dead zone, calibrated to 34.5 FPS.
inline int speed(int axis, int negative, int positive) {
  if (negative || positive) return 276 * (positive - negative);
  int magnitude = axis < 0 ? -axis : axis;
  if (magnitude <= 8000) return 0;
  int rate = ((1 + (magnitude - 8000) / 2200) * 69 + 1) / 2;
  return axis < 0 ? -rate : rate;
}

// Diamond coordinates in thousandths of a pixel, with no rounding feedback.
struct Camera {
  int u = 0, v = 0;
  void reset(int x, int y) {
    u = (2 * y + x) * 1000;
    v = (2 * y - x) * 1000;
  }
  void advance(int vx, int vy, Uint32 ms) {
    // Discard excess time after a stall instead of jumping across the map.
    int dt = ms > 100 ? 100 : int(ms);
    u = bound(u + (2 * vy + vx) * dt);
    v = bound(v + (2 * vy - vx) * dt);
  }
  int x() const { return (u - v + (u >= v ? 1000 : -1000)) / 2000; }
  int y() const { return (u + v + 2000) / 4000; }
  static int bound(int n) { return n < 0 ? 0 : n > 8128000 ? 8128000 : n; }
};

struct FrameTimes {
  Uint64 draw = 0, copy = 0, present = 0, total = 0;
};

struct Profile {
  FrameTimes sum;
  unsigned count = 0;
  int fps = 0, draw = 0, copy = 0, present = 0, other = 0, total = 0;
  void add(FrameTimes t, Uint64 frequency) {
    sum.draw += t.draw;
    sum.copy += t.copy;
    sum.present += t.present;
    sum.total += t.total;
    ++count;
    if (!frequency || sum.total < (frequency + 1) / 2) return;
    fps = int((frequency * count + sum.total / 2) / sum.total);
    // Round mean milliseconds to one decimal place.
    Uint64 divisor = frequency * count;
    auto tenths = [divisor](Uint64 ticks) {
      return int((ticks * 10000 + divisor / 2) / divisor);
    };
    draw = tenths(sum.draw);
    copy = tenths(sum.copy);
    present = tenths(sum.present);
    other = tenths(sum.total - sum.draw - sum.copy - sum.present);
    total = tenths(sum.total);
    clearWindow();
  }
  void clearWindow() {
    sum = {};
    count = 0;
  }
};
