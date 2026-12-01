#include "pad.hpp"
#include <cctype>
namespace ad {
Family classifyPad(SDL_GameControllerType t, uint16_t vendor, uint16_t product, std::string name) {
    switch (t) {
    case SDL_CONTROLLER_TYPE_XBOX360:
    case SDL_CONTROLLER_TYPE_XBOXONE:
        return Family::Xbox;
    case SDL_CONTROLLER_TYPE_PS3:
        return Family::PS3;
    case SDL_CONTROLLER_TYPE_PS4:
        return Family::PS4;
    case SDL_CONTROLLER_TYPE_PS5:
        return Family::PS5;
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:
        return Family::Switch;
    default:
        break;
    }
    if (vendor == 0x054c) {
        if (product == 0x0268)
            return Family::PS3;
        if (product == 0x05c4 || product == 0x09cc || product == 0x0ba0)
            return Family::PS4;
        if (product == 0x0ce6 || product == 0x0df2)
            return Family::PS5;
    }
    for (char &c : name)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    auto has = [&](const char *s) { return name.find(s) != name.npos; };
    if (has("xinput") || has("xbox") || has("x-box"))
        return Family::Xbox;
    if (has("dualsense"))
        return Family::PS5;
    if (has("dualshock 4"))
        return Family::PS4;
    if (has("dualshock 3"))
        return Family::PS3;
    if (has("dualshock 2"))
        return Family::PS2;
    return Family::Generic;
}
const char *familyTitle(Family f) {
    static const char *a[] = {"Controle Xbox", "DualShock 2",           "DualShock 3", "DualShock 4",
                              "DualSense",     "Switch Pro Controller", "Controle USB"};
    return a[int(f)];
}
std::string buttonLabel(const Pad &p, int b) {
    static const char *labels[] = {"A",  "B",  "X",  "Y",    "Back",     "Guia",     "Start",   "L3",
                                   "R3", "LB", "RB", "Cima", "Baixo",    "Esquerda", "Direita", "Extra",
                                   "P1", "P2", "P3", "P4",   "Touchpad", "LT",       "RT"};
    if (b >= 32 && b < 36)
        return labels[11 + b - 32];
    if (!p.mapped || b > 22)
        return "B" + std::to_string(b + 1);
    if (p.family >= Family::PS2 && p.family <= Family::PS5) {
        static const char *face[] = {"Cruz", "Círculo", "Quadrado", "Triângulo"};
        if (b < 4)
            return face[b];
        if (b == 4)
            return p.family == Family::PS5 ? "Create" : p.family == Family::PS4 ? "Share" : "Select";
        if (b == 6 && p.family >= Family::PS4)
            return "Options";
        if (b == 9 || b == 10)
            return b == 9 ? "L1" : "R1";
        if (b >= 21)
            return b == 21 ? "L2" : "R2";
    }
    if (p.family == Family::Switch) {
        static const char *face[] = {"B", "A", "Y", "X"};
        if (b < 4)
            return face[b];
        if (b == 4)
            return "−";
        if (b == 6)
            return "+";
    }
    return labels[b];
}
std::string chordText(const Pad &p, Buttons m) {
    if (!m)
        return "Sem atalho";
    std::string out;
    auto add = [&](int n) {
        if (m & bit(n)) {
            if (!out.empty())
                out += " + ";
            out += buttonLabel(p, n);
            m &= ~bit(n);
        }
    };
    if (p.mapped) {
        add(4);
        add(5);
        add(6);
    }
    for (int n = 0; n < 36; ++n)
        add(n);
    return out;
}
Chords initialChords(bool mapped) {
    Chords b{};
    if (mapped) {
        auto set = [&](ShortcutAction a, int n) { b[size_t(a)] = bit(4) | bit(n); };
        set(ShortcutAction::Pause, 6);
        set(ShortcutAction::SaveState, 10);
        set(ShortcutAction::LoadState, 9);
        set(ShortcutAction::Fullscreen, 3);
        set(ShortcutAction::ScreenLayout, 2);
        set(ShortcutAction::ScreenSwap, 0);
    }
    return b;
}
std::string chordError(const Chords &b, int a, Buttons m) {
    if (a < 0 || a >= int(b.size()))
        return "Ação inválida.";
    if (!m)
        return {};
    auto rest = m & (m - 1);
    if ((m >> 36) || !rest || (rest & (rest - 1)))
        return "Pressione exatamente dois botões juntos.";
    for (int i = 0; i < int(b.size()); ++i)
        if (i != a && b[i] == m)
            return "Esta combinação já está em " + std::string(shortcutName(ShortcutAction(i))) + ".";
    return {};
}
int PadState::feed(Buttons now, const Chords &bindings) {
    auto added = now & ~down;
    down = now;
    if (blocked) {
        if (!(now & blocked)) {
            blocked = 0;
            held = -1;
        } else {
            if ((now & blocked) != blocked)
                held = -1;
            return -1;
        }
    }
    if (added)
        for (int i = 0; i < int(bindings.size()); ++i) {
            auto c = bindings[i];
            if ((c & added) && (now & c) == c) {
                blocked = c;
                return held = i;
            }
        }
    return -1;
}
} // namespace ad
