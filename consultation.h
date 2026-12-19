#pragma once
#include "office.h"

// One controller-directed visit at the selected GP's office. The doctor
// stays seated while the patient crosses the room, keeping the aisle clear.
struct Consultation {
  enum Phase {
    Ready,
    Waiting,
    Entering,
    Approach,
    StepIn,
    Sit,
    Seated,
    Stand,
    StepOut,
    Return,
    Leaving,
    Depart
  };
  Phase state = Ready;
  int patient = 0, tile = 0, next = 0, entry = 0, units = 0, frame = 0,
      anim = 0;
  int completed = 0, retries = 0;
  bool reverse = false, audible = true;
  bool enlarged = false;
  int bank() const { return enlarged ? 84 : 31 + patient * 14; }
  bool active() const { return state != Ready; }
  int rearNod() const { return 258 + (enlarged ? 4 : 2 * patient); }
  bool talking() const {
    return state == Seated && (anim == bank() + 7 || anim == rearNod() + 1);
  }
  bool nodding() const {
    return state == Seated && (anim == bank() + 6 || anim == rearNod());
  }
  int exchange = 0;
  bool seated() const { return state >= Sit && state <= Stand; }
  bool walking() const {
    return state == Approach || state == StepIn || state == StepOut ||
           state == Return;
  }
  bool atDoor() const {
    return state == Entering || state == Leaving || state == Waiting ||
           state == Depart;
  }
  bool flippedDoor() const { return (state == Entering) == reverse; }
  void cue() const {
    if (!audible) return;
    int id = officeArt.frames[anim][frame][4];
    if (id == 17 || id == 18) doorAudio.play(id - 17);
    if (id == 31 || id == 32) doorAudio.play(id - 22);
  }
  bool admit(const Office& o, RoomSize size, int threshold, bool backwards,
             const GPCycle& gp) {
    if (active() || gp.stage < 0 || !o.ready() || !o.valid(size, threshold))
      return false;
    state = Waiting;
    entry = tile = threshold;
    reverse = backwards;
    frame = units = retries = 0;
    return true;
  }
  void cancel() { state = Ready; }
  void begin(Phase phase, const Office& o, RoomSize size, GPCycle& gp) {
    state = phase;
    frame = 0;
    auto chair = o.items[2];
    int use = Office::use(2, chair);
    bool east = Office::eastArt(chair.dir);
    if (state == Approach || state == Return) {
      int target = state == Approach ? use : entry;
      if (tile == target)
        state = state == Approach ? StepIn : Leaving;
      else {
        int path[64];
        if (!o.routes(size, target, path) || path[tile] < 0) {
          cancel();
          return;
        }
        next = path[tile];
      }
    }
    switch (state) {
      case StepIn:
        next = chair.pos;
        break;
      case StepOut:
        next = use;
        break;
      case Entering:
      case Leaving:
        anim = bank() + 8 + flippedDoor();
        break;
      case Sit:
        anim = bank() + east;
        break;
      case Stand:
        anim = bank() + 4 + east;
        break;
      case Seated: {
        // chair.lua weights the east/south idle, nod and talk animations
        // 16:3:1.
        // Give each visible consultation one spoken exchange and a nod,
        // then return to the chair.lua weighting for subsequent loops.
        int roll = exchange == 0 ? 19 : exchange == 1 ? 16 : gp.randomBelow(20);
        ++exchange;
        anim = roll < 16 ? bank() + 2 + east
                         : (east ? bank() + 6 : rearNod()) + (roll >= 19);
        break;
      }
      case Depart:
        return;
      default:
        break;
    }
    if (walking())
      anim = bank() + 10 + (next > tile);
    else
      cue();
  }
  void tick(const Office& o, RoomSize size, GPCycle& gp, int dt) {
    if (!active()) return;
    if (state == Waiting) {
      if (gp.stage == 4) begin(Entering, o, size, gp);
      return;
    }
    units += dt * animationFPS;
    while (active()) {
      int duration = walking() ? walkUnits : 1000;
      if (units < duration) return;
      units -= duration;
      if (state == Depart) {
        if (++frame >= 6) {
          ++completed;
          state = Ready;
        }
        continue;
      }
      if (walking()) {
        tile = next;
        begin(state == StepIn    ? Sit
              : state == StepOut ? Return
                                 : state,
              o, size, gp);
        continue;
      }
      if (++frame < officeArt.length[anim]) {
        cue();
        continue;
      }
      switch (state) {
        case Entering:
          begin(Approach, o, size, gp);
          break;
        case Sit:
          exchange = 0;
          gp.loops = 0;
          begin(Seated, o, size, gp);
          break;
        case Seated:
          // gp.lua gives a skill-0.5 GP an 85% chance per desk cycle,
          // allowing up to three extra cycles before discharging the patient.
          if (exchange >= 2 && gp.loops >= gp.deskLoops) {
            if (retries >= 3 || gp.randomBelow(100) < 85) {
              begin(Stand, o, size, gp);
              break;
            }
            ++retries;
            gp.loops = 0;
            gp.deskLoops = 5 + gp.randomBelow(9);
          }
          begin(Seated, o, size, gp);
          break;
        case Stand:
          begin(StepOut, o, size, gp);
          break;
        case Leaving:
          begin(Depart, o, size, gp);
          break;
        default:
          break;
      }
    }
  }
  void paintWalk(SDL_Surface* dst, SDL_Rect clip, int px, int py) const {
    int d = next - tile;
    bool flip = d == -1 || d == 8;
    int dx = (flip ? -32 : 32) * units / walkUnits;
    int dy = (d > 0 ? 16 : -16) * units / walkUnits;
    officeArt.paint(dst, clip, px + dx, py + dy, anim, units / 1000, flip);
  }
  const char* label() const {
    switch (state) {
      case Waiting:
        return "WAITING FOR GP";
      case Entering:
        return "ENTERING";
      case Approach:
      case StepIn:
        return "WALKING TO CHAIR";
      case Sit:
        return "SITTING DOWN";
      case Seated:
        return "CONSULTATION";
      case Stand:
        return "STANDING UP";
      default:
        return "LEAVING";
    }
  }
};
