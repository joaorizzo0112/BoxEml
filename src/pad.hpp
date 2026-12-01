#pragma once
#include "input_settings.hpp"
#include <cstdint>
namespace ad {
using Buttons = uint64_t;
using Chords = std::array<Buttons, shortcutCount>;
constexpr Buttons bit(int n) { return n >= 0 && n < 36 ? (Buttons(1) << n) : 0; }
enum class Family { Xbox, PS2, PS3, PS4, PS5, Switch, Generic };
struct Pad {
    Family family = Family::Generic;
    bool mapped = false;
    std::string name, key;
};
Family classifyPad(SDL_GameControllerType, uint16_t, uint16_t, std::string);
const char *familyTitle(Family);
std::string buttonLabel(const Pad &, int);
std::string chordText(const Pad &, Buttons);
Chords initialChords(bool);
std::string chordError(const Chords &, int, Buttons);
struct PadState {
    Buttons down = 0, blocked = 0;
    int held = -1;
    void clear(Buttons now = 0) {
        down = blocked = now;
        held = -1;
    }
    int feed(Buttons, const Chords &);
};
} // namespace ad
