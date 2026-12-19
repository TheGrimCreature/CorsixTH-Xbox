#pragma once
#include "menu.h"
struct Picker {
  enum Page {
    Closed,
    Corridor,
    OfficeList,
    ClinicList,
    Rooms,
    Pause,
    Ward,
    Dimensions
  };
  Page page = Closed;
  HospitalMenu cursor;
  int row = 0, room = -1;
  int rows() const {
    const int sizes[] = {0, 5, 7, 4, 4, 3, 2, 0};
    return sizes[page];
  }
  void show(Page p, int index = -1) {
    page = p;
    room = index;
    row = 0;
    cursor.x = 463000;
    cursor.y = 119000;
    doorAudio.menuClick();
  }
  bool move(int u, int v, int dt) {
    if (page == Dimensions) return false;
    if (!cursor.move(u, v, dt)) return false;
    int y = cursor.py() - 102;
    if (cursor.px() >= 99 && cursor.px() < 541 && y >= 0 && y < rows() * 42)
      row = y / 42;
    return true;
  }
  template <class M>
  void draw(const M& m) const {
    auto box = HospitalMenu::box;
    auto label = HospitalMenu::label;
    const char* rooms[] = {"GP's Office", "Pharmacy", "Ward", "Inflator Room"};
    if (page == Dimensions) {
      box(84, 80, 472, 320, 0x93dfd3);
      box(87, 83, 466, 314, 0x163953);
      label(111, 102, rooms[m.type], 0xffda72, 2);
      char line[52];
      SDL_snprintf(line, sizeof line, "Width %d     Height %d", m.dimensions.w,
                   m.dimensions.h);
      label(111, 145, line, 0xffffff, 2);
      box(111, 190, 418, 102, 0x102437);
      for (int y = 0; y < m.dimensions.h; ++y)
        for (int x = 0; x < m.dimensions.w; ++x)
          box(320 - 10 * m.dimensions.w + 20 * x,
              241 - 6 * m.dimensions.h + 12 * y, 18, 10, 0x84ffbc);
      label(110, 308, "D-pad left/right width   up/down height", 0xffffff, 1);
      label(110, 347, "A Position    B Cancel", 0xbff8e7, 2);
      return;
    }
    const char* titles[] = {
        "",           "Corridor objects", "GP's Office", "Treatment room",
        "Build room", "Paused",           "Ward"};
    const char* corridor[] = {"Reception desk", "Bench", "Drinks machine",
                              "Plant", "Radiator"};
    const char* gp[] = {"Desk",     "Filing cabinet", "Patient chair", "Plant",
                        "Doctor 1", "Doctor 2",       "Radiator"};
    bool pharmacy = page == ClinicList && m.rooms[room].type == 1;
    const char* clinic[] = {pharmacy ? "Pharmacy cabinet" : "Inflator",
                            pharmacy ? "Nurse" : "Doctor", "Plant", "Radiator"};
    const int clinicIcons[] = {pharmacy ? 65 : 76, pharmacy ? 82 : 83, 6, 128};
    const char* pause[] = {
        "Resume", "Centre camera",
        m.reception.fastNeeds ? "Needs speed   10x" : "Needs speed   1x"};
    const char* ward[] = {"Plant", "Radiator"};
    const char** names[] = {nullptr, corridor, gp, clinic, rooms, pause, ward};
    int height = rows() * 42 + 94;
    box(88, 60, 474, height, 0x0a2131);
    box(82, 54, 474, height, 0x93dfd3);
    box(85, 57, 468, height - 6, 0x163953);
    label(105, 70, titles[page], 0xffda72, 2);
    const int icons[] = {59, 107, 132, 6, 128};
    const int office[] = {0, 2, 4, 6, 17, 28, 128};
    for (int i = 0; i < rows(); i++) {
      int y = 102 + i * 42;
      bool on = i == row;
      box(99, y, 440, 40, on ? 0xffde8c : 0x568894);
      box(101, y + 2, 436, 36, on ? 0x146858 : 0x234f69);
      int icon = page == Corridor     ? icons[i]
                 : page == OfficeList ? office[i]
                 : page == ClinicList ? clinicIcons[i]
                 : page == Ward       ? (i ? 128 : 6)
                                      : -1;
      if (icon >= 0) {
        auto a = officeArt.frames[icon][0];
        int w = a[2], h = a[3], scale = SDL_max(1, (SDL_max(w, h) + 33) / 34);
        for (int v = 0; v < h; v += scale)
          for (int u = 0; u < w; u += scale) {
            int c = a[5 + v * w + u];
            if (c < 254)
              box(126 + (u - w / 2) / scale, y + 19 + (v - h / 2) / scale, 1, 1,
                  people.palette[c]);
          }
      }
      label(icon >= 0 ? 152 : 119, y + 10, names[page][i],
            on ? 0xffe9a8 : 0xf5ffff, 2);
      const char* status = "";
      if (page == OfficeList) {
        auto& o = m.offices[room];
        if (i < 4)
          status = o.items[i].pos >= 0 ? "Placed"
                   : i < 3             ? "Required"
                                       : "Optional";
        else if (i < 6)
          status = o.items[4].pos < 0        ? "Choose one"
                   : o.items[4].dir == i - 4 ? "Placed"
                                             : "Occupied";
        else
          status = "Optional";
      } else if (page == ClinicList) {
        const auto& c = m.clinics[room];
        status = i >= 2                            ? "Optional"
                 : (i ? c.staffed : c.origin != 0) ? "Placed"
                                                   : "Required";
      }
      label(451, y + 15, status, 0xffefa8, 1);
    }
    label(106, 112 + rows() * 42, "A Select    B Back", 0xbff8e7, 2);
    cursor.draw(m.reception, m.type, false);
  }
};
