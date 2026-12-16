#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace iching {

constexpr int LineCount = 6;
using Lines = std::array<uint8_t, LineCount>;

constexpr uint8_t tossValue(uint8_t faces) {
  return 6 + (faces & 1) + ((faces >> 1) & 1) + ((faces >> 2) & 1);
}

constexpr bool yang(uint8_t value) { return value & 1; }
constexpr bool moving(uint8_t value) { return value == 6 || value == 9; }

struct Outcome {
  uint8_t original = 0;
  uint8_t moved = 0;
  uint8_t moves = 0;

  uint8_t changed() const { return original ^ moved; }
};

inline Outcome outcome(const Lines& lines) {
  Outcome result;
  for (int i = 0; i < LineCount; ++i) {
    if (yang(lines[i])) result.original |= 1 << i;
    if (moving(lines[i])) {
      result.moved |= 1 << i;
      ++result.moves;
    }
  }
  return result;
}

enum class Text { Judgment, Line, Special, Brief };
enum class Role { Only, Primary, Secondary };

struct Reading {
  uint8_t mask;
  Text text;
  uint8_t line = 0;
  Role role = Role::Only;
};

struct Readings {
  std::array<Reading, 4> pages{};
  std::size_t size = 0;

  void add(Reading reading) { pages[size++] = reading; }
};

// The main passage comes first. For two moves the higher line leads, for
// four moves the lower of the two unchanged lines in the changed hexagram leads.
inline Readings readings(Outcome result) {
  Readings list;
  const uint8_t base = result.original;
  const uint8_t next = result.changed();

  switch (result.moves) {
    case 0:
      list.add({base, Text::Judgment});
      break;
    case 1:
    case 2:
      for (int i = LineCount - 1; i >= 0; --i) {
        if (result.moved & (1 << i)) {
          const Role role = result.moves == 1 ? Role::Only
                            : list.size == 0 ? Role::Primary : Role::Secondary;
          list.add({base, Text::Line, uint8_t(i), role});
        }
      }
      break;
    case 3: {
      // Hu Fangping counts the ten combinations that change the first line first.
      const bool firstMoves = result.moved & 1;
      list.add({firstMoves ? base : next, Text::Judgment, 0, Role::Primary});
      list.add({firstMoves ? next : base, Text::Judgment, 0, Role::Secondary});
      break;
    }
    case 4:
    case 5:
      for (int i = 0; i < LineCount; ++i) {
        if (!(result.moved & (1 << i))) {
          const Role role = result.moves == 5 ? Role::Only
                            : list.size == 0 ? Role::Primary : Role::Secondary;
          list.add({next, Text::Line, uint8_t(i), role});
        }
      }
      break;
    case 6:
      if (base == 0 || base == 0x3f) list.add({base, Text::Special});
      else list.add({next, Text::Judgment});
      break;
  }

  list.add({base, Text::Brief});
  if (result.moves) list.add({next, Text::Brief});
  return list;
}

}  // namespace iching
