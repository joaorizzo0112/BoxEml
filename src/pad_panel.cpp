#include "app.hpp"
#include <cmath>
namespace ad {
namespace ui = ImGui;
namespace {

const char *imageFor(Family f) {
    const char *names[] = {"xbox", "ps2", "ps3", "ps4", "ps5", "switch", "generic"};
    return names[int(f)];
}
const ImVec4 violet(.73f, .62f, 1.f, 1.f);
} // namespace
SDL_Joystick *App::joystick() const {
    return controller ? SDL_GameControllerGetJoystick(controller) : raw;
}
Buttons App::readPad() const {
    auto j = joystick();
    if (!j || !SDL_JoystickGetAttached(j))
        return 0;
    Buttons result = 0;
    if (controller) {
        for (int n = 0; n < SDL_CONTROLLER_BUTTON_MAX && n < 21; n++)
            if (SDL_GameControllerGetButton(controller, SDL_GameControllerButton(n)))
                result |= bit(n);
        for (int n = 0; n < 2; n++)
            if (SDL_GameControllerGetAxis(
                    controller, SDL_GameControllerAxis(SDL_CONTROLLER_AXIS_TRIGGERLEFT + n)) > 16000)
                result |= bit(21 + n);
    } else {
        for (int n = 0; n < std::min(32, SDL_JoystickNumButtons(j)); n++)
            if (SDL_JoystickGetButton(j, n))
                result |= bit(n);
        if (SDL_JoystickNumHats(j)) {
            auto h = SDL_JoystickGetHat(j, 0);
            const int dirs[] = {SDL_HAT_UP, SDL_HAT_DOWN, SDL_HAT_LEFT, SDL_HAT_RIGHT};
            for (int i = 0; i < 4; i++)
                if (h & dirs[i])
                    result |= bit(32 + i);
        }
    }
    return result;
}
void App::openController() {
    if (joystick() && SDL_JoystickGetAttached(joystick()))
        return;
    if (controller)
        SDL_GameControllerClose(controller);
    if (raw)
        SDL_JoystickClose(raw);
    controller = nullptr;
    raw = nullptr;
    pad = {};
    chords = {};
    captureAction = -1;
    captured = 0;
    editPad = false;
    padState.clear();
    for (int i = 0; i < SDL_NumJoysticks() && !controller; i++)
        if (SDL_IsGameController(i))
            controller = SDL_GameControllerOpen(i);
    for (int i = 0; i < SDL_NumJoysticks() && !joystick(); i++)
        raw = SDL_JoystickOpen(i);
    auto j = joystick();
    if (!j)
        return;
    auto name = controller ? SDL_GameControllerName(controller) : SDL_JoystickName(j);
    pad.name = name && *name ? name : "Gamepad USB";
    pad.mapped = bool(controller);
    pad.family =
        classifyPad(controller ? SDL_GameControllerGetType(controller) : SDL_CONTROLLER_TYPE_UNKNOWN,
                    SDL_JoystickGetVendor(j), SDL_JoystickGetProduct(j), pad.name);
    auto deviceGuid = SDL_JoystickGetGUID(j);
    if (pad.family == Family::Generic && deviceGuid.data[14] == 'x')
        pad.family = Family::Xbox;
    char guid[33]{};
    SDL_JoystickGetGUIDString(deviceGuid, guid, sizeof guid);
    auto serial = SDL_JoystickGetSerial(j);
    auto identity = std::string(guid) + "|" + pad.name + "|" + (pad.mapped ? "mapped" : "raw") + "|" +
                    (serial ? serial : "");
    pad.key = sha256({identity.begin(), identity.end()});
    chords = initialChords(pad.mapped);
    try {
        auto saved = readJson(store.root / "gamepads" / (pad.key + ".json"), json::object());
        if (saved.contains("chords")) {
            auto items = saved.at("chords").get<std::vector<Buttons>>();
            if (items.size() == chords.size() || items.size()==12) {
                Chords restored{};
                for (size_t i = 0; i < items.size(); i++)
                    if (chordError(restored, int(i), items[i]).empty())
                        restored[i] = items[i];
                for(size_t i=items.size();i<chords.size();++i)
                    if(chordError(restored,int(i),chords[i]).empty())restored[i]=chords[i];
                chords = restored;
            }
        }
    } catch (const std::exception &) {
        notify("Perfil de atalhos ilegível. Os botões padrão estão ativos.", true);
    }
    padState.clear(readPad());
}
void App::bindPad(int action, Buttons combo) {
    auto error = chordError(chords, action, combo);
    if (!error.empty())
        throw Error(error);
    auto next = chords;
    next[action] = combo;
    writeJson(store.root / "gamepads" / (pad.key + ".json"), {{"version", 1}, {"chords", next}});
    chords = next;
    notify("Atalho salvo para este controle.");
}
void App::padInput(Buttons now) {
    if (!focus || dialogMode || confirmation || padWizard >= 0 || remap >= 0 ||
        remapPad >= 0 || remapShortcut >= 0) {
        padState.clear(now);
        return;
    }
    if (captureAction >= 0) {
        if (page != 13 || !editPad) {
            captureAction = -1;
            captured = 0;
            padState.clear(now);
            return;
        }
        padState.clear(now);
        if (!captureArmed) {
            if (!now)
                captureArmed = true;
            return;
        }
        if (now) {
            if (!captured || (captured & now))
                captured |= now;
            return;
        }
        if (captured) {
            int a = captureAction;
            auto combo = captured;
            captured = 0;
            auto err = chordError(chords, a, combo);
            if (!err.empty()) {
                notify(err, true);
                return;
            }
            guarded([&] {
                bindPad(a, combo);
                captureAction = -1;
            });
        }
        return;
    }
    if ((page == 13 && editPad) || ui::GetIO().WantTextInput) {
        padState.clear(now);
        return;
    }
    auto activeChords=chords;
    if(!core.loaded()||!core.dualScreen()){
        activeChords[size_t(ShortcutAction::ScreenSwap)]=0;
        activeChords[size_t(ShortcutAction::ScreenLayout)]=0;
    }
    int trigger = padState.feed(now, activeChords);
    if (trigger >= 0) {
        guarded([&] {
            auto a = ShortcutAction(trigger);
            dispatchShortcut(a);
        });
    }
}
void App::padEvent(const SDL_Event &e) {
    if (!joystick())
        return;
    int id = SDL_JoystickInstanceID(joystick());
    bool valid =
        controller
            ? ((e.type == SDL_CONTROLLERBUTTONDOWN || e.type == SDL_CONTROLLERBUTTONUP) &&
               e.cbutton.which == id)
            : ((e.type == SDL_JOYBUTTONDOWN || e.type == SDL_JOYBUTTONUP) && e.jbutton.which == id);
    if (valid) {
        int n = controller ? e.cbutton.button : e.jbutton.button;
        if (n < 32) {
            auto now = padState.down;
            bool down = e.type == SDL_CONTROLLERBUTTONDOWN || e.type == SDL_JOYBUTTONDOWN;
            padInput(down ? now | bit(n) : now & ~bit(n));
        }
    }
}
void App::padDrawing(float width, float height) {
    auto start = ui::GetCursorScreenPos();
    auto *d = ui::GetWindowDrawList();
    auto end = ImVec2(start.x + width, start.y + height);
    d->AddRectFilled(start, end, IM_COL32(21, 22, 30, 255), 12);
    d->AddRect(start, end, IM_COL32(54, 52, 68, 255), 12);
    float scale = std::min((width - 12) / 460.f, (height - 8) / 285.f);
    auto pt = [&](float x, float y) {
        return ImVec2((start.x + end.x) / 2 + (x - 230) * scale,
                      (start.y + end.y) / 2 + (y - 142.5f) * scale);
    };
    if (auto tex = thumbnail(base / "assets/pads" / (std::string(imageFor(pad.family)) + ".png")))
        d->AddImage((ImTextureID)(intptr_t)tex, pt(0, 0), pt(460, 285));
    auto circle = [&](float x, float y, float r, ImU32 color) {
        d->AddCircleFilled(pt(x, y), r * scale, color, 36);
    };
    auto ring = [&](float x, float y, float r, ImU32 color, float thick = 1) {
        d->AddCircle(pt(x, y), r * scale, color, 36, scale * thick);
    };
    auto lit = IM_COL32(178, 147, 255, 255), dark = IM_COL32(36, 37, 44, 255),
         edge = IM_COL32(90, 91, 100, 255);
    auto label = [&](float x, float y, const char *s, ImU32 color) {
        auto p = pt(x, y);
        float size = std::max(9.f, 15.f * scale);
        auto box = ui::GetFont()->CalcTextSizeA(size, 9999, 0, s);
        d->AddText(ui::GetFont(), size, {p.x - box.x / 2, p.y - box.y / 2}, color, s);
    };
    bool ps = pad.family >= Family::PS2 && pad.family <= Family::PS5,
         sym = ps || pad.family == Family::Generic;
    auto ax = [&](int n) {
        auto j = joystick();
        return controller ? SDL_GameControllerGetAxis(controller, SDL_GameControllerAxis(n)) / 32768.f
               : j && SDL_JoystickNumAxes(j) > n ? SDL_JoystickGetAxis(j, n) / 32768.f
                                                 : 0.f;
    };
    auto stick = [&](int n, float x, float y) {
        float xx = ax(n), yy = ax(n + 1);
        bool pressed = padState.down & bit(n ? 8 : 7);
        circle(x, y, 27, IM_COL32(13, 14, 18, 255));
        ring(x, y, 26, edge, 2);
        x += xx * 8;
        y += yy * 8;
        circle(x, y, 19, pressed ? lit : IM_COL32(57, 58, 66, 255));
        ring(x, y, 16, IM_COL32(100, 101, 110, 255));
    };
    stick(0, sym ? 171 : 125, sym ? 169 : 103);
    stick(2, 290, 169);
    float dx = sym ? 123 : 173, dy = sym ? 107 : 168;
    circle(dx, dy, 25, IM_COL32(22, 23, 28, 255));
    for (int i = 0; i < 4; i++) {
        float x = dx + (i == 2 ? -12 : i == 3 ? 12 : 0), y = dy + (i == 0 ? -12 : i == 1 ? 12 : 0);
        auto color =
            (padState.down & bit(pad.mapped ? 11 + i : 32 + i)) ? lit : IM_COL32(69, 70, 79, 255);
        d->AddRectFilled(pt(x - 6, y - 6), pt(x + 6, y + 6), color, 3 * scale);
    }
    circle(dx, dy, 7, IM_COL32(63, 64, 74, 255));
    const float fx[] = {342, 366, 318, 342}, fy[] = {133, 108, 108, 83};
    const ImU32 face[] = {IM_COL32(135, 214, 148, 255), IM_COL32(243, 137, 146, 255),
                          IM_COL32(133, 184, 241, 255), IM_COL32(242, 207, 123, 255)};
    for (int i = 0; i < 4; i++) {
        bool on = padState.down & bit(i);
        auto x = fx[i], y = fy[i];
        if (on) {
            circle(x, y, 18, IM_COL32(130, 75, 220, 65));
            circle(x, y, 15, IM_COL32(150, 86, 245, 110));
        }
        circle(x, y, 12, on ? lit : dark);
        ring(x, y, 12, on ? lit : edge);
        auto ink = on ? IM_COL32(21, 20, 27, 255) : face[i];
        if (ps) {
            if (i == 0) {
                d->AddLine(pt(x - 4, y - 4), pt(x + 4, y + 4), ink, 2 * scale);
                d->AddLine(pt(x - 4, y + 4), pt(x + 4, y - 4), ink, 2 * scale);
            } else if (i == 1)
                ring(x, y, 5, ink, 2);
            else if (i == 2)
                d->AddRect(pt(x - 5, y - 5), pt(x + 5, y + 5), ink, 0, 0, 2 * scale);
            else
                d->AddTriangle(pt(x, y - 6), pt(x - 6, y + 4), pt(x + 6, y + 4), ink, 2 * scale);
        } else
            label(x, y, buttonLabel(pad, i).c_str(), ink);
    }
    for (int n = 0; n < 2; n++) {
        float x = n ? 315 : 145;
        float pull = controller ? std::max(0.f, ax(4 + n)) : 0;
        d->AddRectFilled(pt(x - 24, 34), pt(x + 24, 44), dark, 4 * scale);
        if (pull > .01f)
            d->AddRectFilled(pt(x - 24, 34), pt(x - 24 + 48 * pull, 44), lit, 4 * scale);
        d->AddLine(pt(x - 24, 49), pt(x + 24, 49), padState.down & bit(9 + n) ? lit : edge, 4 * scale);
        auto mark = padState.down & bit(n ? 6 : 4) ? lit : IM_COL32(210, 210, 220, 255);
        if (n) {
            for (int k = -1; k < 2; ++k)
                d->AddLine(pt(246, 112 + 3 * k), pt(255, 112 + 3 * k), mark, scale);
        } else {
            d->AddRect(pt(203, 108), pt(211, 114), mark);
            d->AddRect(pt(206, 110), pt(214, 116), mark);
        }
    }
    if (padState.down & bit(5))
        circle(230, ps ? 133 : 75, 6, lit);
    if (ps && (padState.down & bit(20)))
        d->AddRect(pt(193, 62), pt(267, 89), lit, 4, 0, 2 * scale);
    ui::Dummy({width, height});
}
void App::padPanel() {
    bool present = joystick() != nullptr;
    
    if (!present) {
        ui::PushFont(heading);
        ui::TextUnformatted("Conecte um controle");
        ui::PopFont();
        ui::TextWrapped("Conecte o controle por USB ou Bluetooth. O modelo e as entradas aparecem aqui "
                        "automaticamente.");
        ui::Spacing();
        if (ui::Button("Mapeamento do jogo e zona morta"))
            page = 3;
        
        return;
    }
    ui::PushFont(heading);
    ui::TextUnformatted(familyTitle(pad.family));
    ui::PopFont();
    auto dot = ui::GetCursorScreenPos();
    ui::GetWindowDrawList()->AddCircleFilled({dot.x + 5, dot.y + 9}, 4, IM_COL32(107, 210, 126, 255));
    ui::Indent(16);
    ui::TextUnformatted("Conectado");
    ui::SameLine();
    ui::TextDisabled("%s", pad.name.c_str());
    ui::Unindent(16);
    ui::Spacing();
    if (ui::SmallButton("Mapeamento do jogo e zona morta")) {
        page = 3;
        captureAction = -1;
    }
    
    ui::Spacing();
    float w = ui::GetContentRegionAvail().x;
    bool split = w >= 640;
    if (split) {
        ui::BeginTable("pad-layout", 2, ImGuiTableFlags_SizingStretchProp);
        ui::TableSetupColumn("Entrada", ImGuiTableColumnFlags_WidthStretch, 1.17f);
        ui::TableSetupColumn("Comandos", ImGuiTableColumnFlags_WidthStretch, 1.f);
        ui::TableNextColumn();
    }
    auto title = [&](const char *text) {
        auto pos = ui::GetCursorScreenPos();
        ui::GetWindowDrawList()->AddRectFilled({pos.x, pos.y + 3}, {pos.x + 4, pos.y + 20},
                                               IM_COL32(178, 145, 250, 255), 2);
        ui::SetCursorPosX(ui::GetCursorPosX() + 13);
        ui::PushFont(large);
        ui::TextUnformatted(text);
        ui::PopFont();
        ui::Spacing();
    };
    float height = split ? std::clamp(ui::GetContentRegionAvail().y - 8.f, 340.f, 455.f) : 0.f;
    ui::PushStyleVar(ImGuiStyleVar_ChildRounding, 10);
    ui::PushStyleVar(ImGuiStyleVar_WindowPadding, {12, 12});
    ui::PushStyleColor(ImGuiCol_ChildBg, {.117f, .121f, .151f, 1.f});
    ui::BeginChild("live-card", {0, split ? height : std::min(380.f, w * .72f + 72)},
                   ImGuiChildFlags_AlwaysUseWindowPadding);
    title("Entrada ao vivo");
    float pane = ui::GetContentRegionAvail().x;
    padDrawing(pane, std::max(160.f, ui::GetContentRegionAvail().y - 49));
    std::string live;
    if (padState.down) {
        live = chordText(pad, padState.down);
        if (!(padState.down & (padState.down - 1)))
            live += " pressionado";
    }
    if (controller) {
        for (int n = 0; n < 2; ++n) {
            auto x = SDL_GameControllerGetAxis(controller, SDL_GameControllerAxis(n * 2)),
                 y = SDL_GameControllerGetAxis(controller, SDL_GameControllerAxis(n * 2 + 1));
            if (std::max(std::abs(int(x)), std::abs(int(y))) <= store.settings.deadZone)
                continue;
            if (!live.empty())
                live += " · ";
            live += n ? "Analógico direito " : "Analógico esquerdo ";
            live += std::abs(int(x)) > std::abs(int(y)) ? (x < 0 ? "←" : "→") : (y < 0 ? "↑" : "↓");
        }
    }
    ui::Spacing();
    ui::TextWrapped("%s", live.empty() ? "Nenhum botão pressionado" : live.c_str());
    ui::EndChild();
    if (split)
        ui::TableNextColumn();
    else
        ui::Spacing();
    ui::BeginChild("shortcut-card", {0, split ? height : 380.f}, ImGuiChildFlags_AlwaysUseWindowPadding);
    title("Atalhos do controle");
    if (editPad) {
        if (ui::Button("Concluir edição")) {
            editPad = false;
            captureAction = -1;
            captured = 0;
        }
        ui::TextWrapped("Segure dois botões juntos e solte para gravar. Esc cancela a captura.");
        ui::Spacing();
    }
    if (!editPad) {
        ui::PushStyleColor(ImGuiCol_Button, {.66f, .53f, .90f, 1.f});
        ui::PushStyleColor(ImGuiCol_Text, {.10f, .075f, .15f, 1.f});
        if (ui::Button("Editar atalhos", {-1, 36})) {
            editPad = true;
            captureAction = -1;
            captured = 0;
            ui::SetScrollY(0);
        }
        
        ui::PopStyleColor(2);
    }
    bool any = false;
    for (int i = 0; i < int(shortcutCount); ++i) {
        if (!editPad && !chords[i])
            continue;
        any = true;
        ui::PushID(i);
        ui::Separator();
        ui::Spacing();
        ui::AlignTextToFramePadding();
        ui::TextUnformatted(shortcutName(ShortcutAction(i)));
        auto combo = captureAction == i ? (captured ? chordText(pad, captured) : "Pressione dois botões")
                                        : chordText(pad, chords[i]);
        if (editPad) {
            if (ui::Button(combo.c_str())) {
                captureAction = i;
                captured = 0;
                captureArmed = !readPad();
            }
            
            if (chords[i]) {
                ui::SameLine();
                if (ui::SmallButton("Limpar"))
                    guarded([&] {
                        bindPad(i, 0);
                        captureAction = -1;
                    });
            }
        } else {
            float bw = ui::CalcTextSize(combo.c_str()).x + 20;
            float right = ui::GetWindowContentRegionMax().x;
            if (ui::GetItemRectMax().x - ui::GetWindowPos().x + bw + 8 < right)
                ui::SameLine(right - bw);
            auto r = ui::GetCursorScreenPos();
            ui::GetWindowDrawList()->AddRectFilled(r, {r.x + bw, r.y + 24}, IM_COL32(55, 54, 66, 255),
                                                   12);
            ui::GetWindowDrawList()->AddRect(r, {r.x + bw, r.y + 24}, IM_COL32(91, 88, 105, 255), 12);
            ui::GetWindowDrawList()->AddText({r.x + 10, r.y + 3}, IM_COL32(231, 226, 241, 255),
                                             combo.c_str());
            ui::Dummy({bw, 24});
        }
        ui::Spacing();
        ui::PopID();
    }
    if (!any)
        ui::TextWrapped("Defina a primeira combinação para este controle.");
    ui::EndChild();
    ui::PopStyleColor();
    ui::PopStyleVar(2);
    if (split)
        ui::EndTable();
}
} // namespace ad
