// Desktop-only conversion of the supplied CD animation tables.
// Layout and layer selection follow CorsixTH th_gfx.cpp (MIT, see blocks.h).
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <vector>

#include "rnc.h"
using Bytes = std::vector<uint8_t>;
static Bytes read(const char* name) {
  FILE* f = fopen(name, "rb");
  if (!f) throw std::runtime_error(name);
  Bytes p(1024 * 1024);
  size_t n = fread(p.data(), 1, p.size(), f);
  fclose(f);
  if (n < 18 || n != rnc_input_size(p.data()) ||
      rnc_output_size(p.data()) > 3000000)
    throw std::runtime_error(name);
  Bytes out(rnc_output_size(p.data()));
  if (rnc_unpack(p.data(), out.data()) != rnc_status::ok)
    throw std::runtime_error(name);
  return out;
}
static unsigned word(const Bytes& b, unsigned i) {
  return b.at(i) + 256u * b.at(i + 1);
}
static unsigned dword(const Bytes& b, unsigned i) {
  return word(b, i) + 65536u * word(b, i + 2);
}
int main() {
  auto starts = read("../game_files/DATA/VSTART-1.ANI"),
       frames = read("../game_files/DATA/VFRA-1.ANI"),
       list = read("../game_files/DATA/VLIST-1.ANI"),
       elements = read("../game_files/DATA/VELE-1.ANI"),
       tab = read("../game_files/DATA/VSPR-0.TAB"),
       sprites = read("../game_files/DATA/VSPR-0.DAT");
  // North/east walk and idle IDs from Lua/entities/humanoid.lua.
  const int ids[] = {
      16, 18, 24, 26, 0, 2, 8, 10, 32, 34, 40, 42, 1206, 1208, 1650, 1652, 1858,
      1860, 1866, 1868, 104, 182, 184, 48, 50, 80, 82, 686, 688, 1950, 88, 90,
      56, 58, 72, 74, 64, 66, 32, 34, 42, 88, 90, 56, 58, 72, 74, 64, 66, 32,
      34, 42, 718, 718,
      // Patient banks: chair (north/east pairs), nod/talk, doors, walk and
      // idle.
      678, 680, 702, 704, 694, 696, 736, 744, 182, 184, 16, 18, 24, 26, 2824,
      2826, 2814, 2818, 2832, 2834, 3002, 2994, 258, 260, 0, 2, 8, 10,
      // Reception desk, receptionist idle and walk from staff_reception.lua.
      2062, 2064, 3676, 3678, 3668, 3670, 1578, 1590, 1594, 1630, 3104, 1666,
      1662, 3108, 1638, 3112, 1598, 572, 464, 478, 482, 496, 576, 1650, 42,
      // Bloaty Head male, same chair, door and motion banks as the GP patient.
      678, 680, 702, 704, 694, 696, 736, 744, 182, 184, 16, 18, 24, 26,
      // Retail seated idle and talking poses for both doctors.
      710, 712, 726, 728, 710, 712, 726, 728,
      // bench.lua idle, male, female and Bloaty Head pairs.
      112, 114, 96, 98, 146, 148, 216, 218, 232, 234, 224, 226, 240, 242, 96,
      98, 146, 148, 216, 218, 1206, 1208,
      // Radiators, vending machines and patient use in N/E/S/W order.
      750, 752, 174, 176, 170, 172, 194, 196, 190, 192, 254, 256, 250, 252, 194,
      196, 190, 192,
      // North/west counterparts to chair.lua's east/south nod and talk.
      // Append these after the UI banks so glyph IDs stay stable.
      734, 742, 3000, 2992, 734, 742};
  const int variants[5][6] = {{2, 4, 0, 0, 0, 0},
                              {4, 6, 0, 0, 0, 0},
                              {0, 0, 0, 0, 0, 2},
                              {0, 0, 0, 0, 0, 2},
                              {0, 0, 0, 0, 0, 2}};
  Bytes output, doors, mainArt, rearArt;
  for (int k = 0; k < int(sizeof(ids) / sizeof(ids[0])); k++) {
    bool rear = k >= 169;
    auto& office = rear ? rearArt : mainArt;
    bool item = k >= 23;
    bool door = k >= 20;
    int width = item   ? 192
                : door ? 144
                       : 64,
        height = item   ? 160
                 : door ? 104
                        : 80;
    unsigned first = word(starts, ids[k] * 4), f = first, count = 0;
    size_t base = office.size();
    do {
      Bytes canvas(width * height, 255);
      unsigned i = dword(frames, f * 10);
      for (;; i++) {
        unsigned e = word(list, i * 2) * 6;
        if (e >= elements.size()) break;
        int layer = elements.at(e + 4) >> 4, variant = elements.at(e + 5);
        int actor =
            rear       ? int(k == 171 || k == 172)
            : k >= 157 ? (k >= 161 && k < 165 ? 1 : 0)
            : k >= 149 ? 3
            : k >= 88
                ? (k == 92 || k == 95 || k == 97 || (k >= 137 && k <= 142) ? 1
                                                                           : 0)
            : k >= 54 ? (k - 54) / 14
            : item    ? 2
            : door    ? 0
                      : k / 4;
        bool secondDoctor = k >= 41 && k < 54 && k != 52;
        if (variant &&
            (layer >= 6 ||
             variant != (((k >= 173 || (k >= 165 && k < 169) ||
                           (k >= 143 && k < 149) || (k >= 107 && k < 121) ||
                           (k >= 100 && k <= 104)) &&
                          layer == 0)
                             ? 12
                         : k >= 88 && layer == 5 ? (k >= 125 && k < 129 ? 4 : 2)
                         : secondDoctor && layer == 5
                             ? 4
                             : variants[actor][layer])))
          continue;
        unsigned t = word(elements, e);
        int x = elements[e + 2] - 141 + width / 2,
            y = elements[e + 3] - 186 +
                (item   ? 112
                 : door ? 64
                        : 52),
            flags = elements[e + 4] & 15;
        int w = tab.at(t + 4), h = tab.at(t + 5);
        if (!w || !h) continue;
        if (x < 0 || x + w > width || y < 0 || y + h > height) {
          fprintf(stderr, "%d %d %d %d %d\n", k, x, y, w, h);
          throw std::runtime_error("actor bounds");
        }
        unsigned p = dword(tab, t);
        int pos = 0;
        bool full = false;
        while (pos < w * h) {
          int b = sprites.at(p++);
          if (!b) {
            if (!full) pos += w - pos % w;
            full = false;
            continue;
          }
          int n = b < 128 ? b : 256 - b;
          for (int j = 0; j < n; ++j, ++pos) {
            if (b >= 128) continue;
            int color = sprites.at(p++);
            if (color == 255) continue;
            int col = pos % w, row = pos / w;
            if (flags & 1) col = w - 1 - col;
            if (flags & 2) row = h - 1 - row;
            canvas.at((y + row) * width + x + col) = (flags & 4) ? 254 : color;
          }
          full = pos % w == 0;
        }
      }
      if (item) {
        int l = width, r = 0, u = height, b = 0;
        for (int y = 0; y < height; y++)
          for (int x = 0; x < width; x++)
            if (canvas[y * width + x] != 255) {
              l = std::min(l, x);
              r = std::max(r, x);
              u = std::min(u, y);
              b = std::max(b, y);
            }
        if (l > r) throw std::runtime_error("empty office sprite");
        if (!count) office.push_back(0);
        office.push_back(l);
        office.push_back(u);
        office.push_back(r - l + 1);
        office.push_back(b - u + 1);
        office.push_back(frames.at(f * 10 + 6));
        for (int y = u; y <= b; y++)
          office.insert(office.end(), canvas.begin() + y * width + l,
                        canvas.begin() + y * width + r + 1);
      } else {
        auto& dest = door ? doors : output;
        dest.insert(dest.end(), canvas.begin(), canvas.end());
      }
      f = word(frames, f * 10 + 8);
    } while (++count < 100 && (k < 23 || k >= 30) && f != first);
    // Some rear views in the CD data are static (728 is identical to
    // 712). Give those poses a slight head dip without moving furniture.
    if (count == 1 && (rear || k == 124 || k == 128)) {
      Bytes pose(office.begin() + base + 1, office.end());
      int w = pose[2], h = pose[3];
      int depth = rear ? (k >= 173 ? 20 : 13) : 12;
      int drop = rear && !(k % 2) ? 1 : 2;
      for (int y = std::min(depth, h) - 1; y >= 0; --y)
        for (int x = 0; x < w; ++x) {
          int col = x + pose[0] - 96;
          if (!rear && (col < -6 || col > 20)) continue;
          pose[5 + y * w + x] = y < drop ? 255 : pose[5 + (y - drop) * w + x];
        }
      office.insert(office.end(), pose.begin(), pose.end());
      ++count;
    }
    if (item) office[base] = count;
    if (!item && count != (k == 21     ? 12
                           : k == 22   ? 10
                           : k == 20   ? 1
                           : k % 4 < 2 ? 6
                                       : 1))
      throw std::runtime_error("unexpected animation length");
  }
  auto& office = mainArt;
  // Append a single-frame bank for the pointer and each printable character.
  auto sheet = [&](const char* data, const char* index, int first, int last,
                   bool complex = false) {
    auto raw = read(data), entries = read(index);
    for (int j = first; j <= last; j++) {
      unsigned off = dword(entries, j * 6);
      int w = entries.at(j * 6 + 4), h = entries.at(j * 6 + 5);
      office.insert(office.end(), {1, 96, 112, uint8_t(w), uint8_t(h), 0});
      Bytes glyph(w * h, 255);
      int pos = 0;
      bool full = false;
      while (pos < w * h) {
        int run = raw.at(off++);
        if (!run) {
          if (!full) pos += w - pos % w;
          full = false;
          continue;
        }
        if (complex && run >= 64) {
          // PANEL02V uses th_gfx.cpp complex chunk encoding.
          if ((run & 192) == 128)
            pos += run - 128;
          else {
            int n = run == 255 ? raw.at(off++) : run - 60 - (run & 128) / 2;
            auto c = raw.at(off++);
            while (n--) glyph.at(pos++) = c;
          }
        } else if (run >= 128)
          pos += 256 - run;
        else
          while (run--) glyph.at(pos++) = raw.at(off++);
        full = pos % w == 0;
      }
      office.insert(office.end(), glyph.begin(), glyph.end());
    }
  };
  sheet("../game_files/DATA/MPOINTER.DAT", "../game_files/DATA/MPOINTER.TAB", 1,
        1);
  sheet("../game_files/QDATA/FONT01V.DAT", "../game_files/QDATA/FONT01V.TAB", 0,
        96);
  sheet("../game_files/DATA/PANEL02V.DAT", "../game_files/DATA/PANEL02V.TAB", 1,
        14, true);
  office.insert(office.end(), rearArt.begin(), rearArt.end());
  auto out = fopen("build/disc/PEOPLE.BIN", "wb");
  if (!out || fwrite(output.data(), 1, output.size(), out) != output.size() ||
      fclose(out))
    return 1;
  printf("Packed %zu character bytes\n", output.size());
  out = fopen("build/disc/OFFICE.BIN", "wb");
  if (!out || fwrite(office.data(), 1, office.size(), out) != office.size() ||
      fclose(out))
    return 1;
  out = fopen("build/disc/DOORS.BIN", "wb");
  if (!out || fwrite(doors.data(), 1, doors.size(), out) != doors.size() ||
      fclose(out))
    return 1;
}
