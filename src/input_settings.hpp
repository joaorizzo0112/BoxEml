#pragma once
#include <SDL.h>
#include <algorithm>
#include <array>
#include <string>
namespace ad {
enum class ShortcutAction {Pause,SaveState,LoadState,FastForward,Rewind,Fullscreen,Screenshot,Controls,OpenRom,Library,Gallery,Statistics,ScreenLayout,ScreenSwap,Count};
constexpr size_t shortcutCount=static_cast<size_t>(ShortcutAction::Count);
struct Hotkey {int key=0;unsigned modifiers=0;}; // Ctrl=1, Shift=2, Alt=4
inline unsigned shortcutModifiers(unsigned sdl){return ((sdl&KMOD_CTRL)?1u:0u)|((sdl&KMOD_SHIFT)?2u:0u)|((sdl&KMOD_ALT)?4u:0u);}
inline const char* shortcutName(ShortcutAction a){static const char* names[]={"Pausar / retomar","Salvar estado","Carregar estado","Acelerar (segurar)","Rebobinar (segurar)","Tela cheia","Capturar imagem","Controles","Abrir ROM","Biblioteca","Galeria de capturas","Estatísticas","Duas telas / tela única","Alternar tela superior / inferior"};return names[static_cast<size_t>(a)];}
inline std::array<Hotkey,shortcutCount> defaultHotkeys(){return {{{SDL_SCANCODE_SPACE,0},{SDL_SCANCODE_F5,0},{SDL_SCANCODE_F8,0},{SDL_SCANCODE_TAB,0},{SDL_SCANCODE_BACKSPACE,0},{SDL_SCANCODE_F11,0},{SDL_SCANCODE_F12,0},{SDL_SCANCODE_F1,0},{SDL_SCANCODE_O,1},{SDL_SCANCODE_L,1},{SDL_SCANCODE_G,1},{SDL_SCANCODE_T,1},{SDL_SCANCODE_F6,0},{SDL_SCANCODE_F7,0}}};}
inline bool validHotkey(Hotkey h){return h.key>0&&h.key<SDL_NUM_SCANCODES&&h.key!=SDL_SCANCODE_ESCAPE&&!(h.key>=SDL_SCANCODE_LCTRL&&h.key<=SDL_SCANCODE_RGUI)&&h.modifiers<=7;}
inline bool matches(Hotkey h,int key,unsigned modifiers){return h.key==key&&h.modifiers==modifiers;}
inline std::string hotkeyText(Hotkey h){std::string out;if(h.modifiers&1)out+="Ctrl+";if(h.modifiers&2)out+="Shift+";if(h.modifiers&4)out+="Alt+";out+=h.key==SDL_SCANCODE_SPACE?"Espaço":SDL_GetScancodeName(static_cast<SDL_Scancode>(h.key));return out;}
inline uint16_t analogDirections(int x,int y,int deadZone){uint16_t result=0;deadZone=std::clamp(deadZone,1000,30000);if(x < -deadZone)result|=1u<<6;if(x>deadZone)result|=1u<<7;if(y < -deadZone)result|=1u<<4;if(y>deadZone)result|=1u<<5;return result;}
}
