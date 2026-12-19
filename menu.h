#pragma once
#include "reception.h"

// Retail MPOINTER 1 has its hotspot at the needle tip. FONT01V uses
// printable ASCII less 31. Double the glyphs for a standard definition TV.
struct HospitalMenu {
  int x = 320000, y = 240000, row = 0;
  bool open = false;
  int px() const { return x / 1000; }
  int py() const { return y / 1000; }
  bool move(int u, int v, int dt) {
    if (!u && !v) return false;
    int a = px(), b = py();
    x = SDL_max(32000, SDL_min(590000, x + u * dt));
    y = SDL_max(24000, SDL_min(434000, y + v * dt));
    if (a == px() && b == py()) return false;
    if (open && px() >= 123 && px() < 517 && py() >= 99 && py() < 369)
      row = (py() - 99) / 30;
    return true;
  }
  template <class Map>
  void button(Map& m, int b) {
    auto& rec = m.reception;
    if (b == SDL_CONTROLLER_BUTTON_B ||
        b == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) {
      open = false;
      return;
    }
    if (b == SDL_CONTROLLER_BUTTON_DPAD_UP ||
        b == SDL_CONTROLLER_BUTTON_DPAD_DOWN) {
      row = (row + (b == SDL_CONTROLLER_BUTTON_DPAD_DOWN ? 1 : 8)) % 9;
      return;
    }
    if (b != SDL_CONTROLLER_BUTTON_A) return;
    doorAudio.menuClick();
    if (row < 4) {
      m.chooseRoom(row);
    } else if (row == 4)
      rec.editing = true;
    else if (row == 5) {
      int i = m.selected();
      if (i < 0 || rec.trips[i].active()) return;
      m.edit = i;
      m.slot = m.rooms[i].door;
    } else if (row == 6) {
      rec.mode = (rec.mode + 1) % 5;
      return;
    } else if (row == 8) {
      if (m.selected() >= 0)
        m.remove();
      else
        rec.benching = true;
    } else {
      rec.arrivals = !rec.arrivals;
      rec.arrivalTime = 0;
      return;
    }
    open = false;
  }
  static void box(int x, int y, int w, int h, Uint32 color) {
    SDL_Rect r = {x, y, w, h};
    SDL_FillRect(screen, &r, color);
  }
  static void label(int x, int y, const char* text, Uint32 ink, int scale = 2) {
    for (; *text; text++) {
      auto a = officeArt.frames[147 + *text - 31][0];
      for (int j = 0; j < a[3]; j++)
        for (int i = 0; i < a[2]; i++) {
          int c = a[5 + j * a[2] + i];
          if (c != 255)
            box(x + i * scale, y + j * scale, scale, scale,
                c == 21 ? 0x102437 : ink);
        }
      x += a[2] * scale;
    }
  }
  void draw(const Reception& rec, int selected, bool available) const {
    if (open) {
      box(109, 49, 430, 376, 0x0a2131);
      box(105, 45, 430, 376, 0x93dfd3);
      box(108, 48, 424, 370, 0x163953);
      label(131, 63, "ToxiCity", 0xffda72);
      label(342, 63, "Hospital", 0xccfff6);
      char manual[48];
      SDL_snprintf(manual, sizeof manual, "Manual: %s",
                   Reception::condition(rec.mode));
      const char* labels[] = {
          "GP's Office",
          "Pharmacy",
          "Ward",
          "Inflator Room",
          "Reception",
          "Doors and windows",
          manual,
          rec.arrivals ? "Hospital: Open" : "Hospital: Closed",
          available ? "Remove room" : "Benches"};
      for (int j = 0; j < 9; j++) {
        int top = 99 + 30 * j;
        bool on = j == row;
        box(123, top, 394, 28, on ? 0xffdb80 : 0x558798);
        box(125, top + 2, 390, 25, on ? 0x117365 : 0x23506a);
        label(140, top + 4, labels[j],
              j == 5 && !available ? 0x8eabb7
              : on                 ? 0xffedaa
                                   : 0xf2ffff);
        if (j < 4 && j == selected) label(482, top + 4, "+", 0xffda72);
      }
      label(133, 384, "A Select    B Close", 0xb9f7eb);
    }
    officeArt.paint(screen, {0, 0, 640, 480}, px(), py(), 146, 0, false);
  }
};
