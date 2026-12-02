# Licenças de Terceiros (Third-Party Licenses)

Este documento lista as licenças de todas as dependências de terceiros incluídas ou usadas pelo Box Emulator.

## Frontend (código próprio - `src/`, `tools/`, `assets/` exceto onde notado)

| Componente | Licença | Arquivo de licença |
|------------|---------|-------------------|
| Box Emulator (frontend) | **GPL-3.0-or-later** | `LICENSE` |

---

## Dependências vendored em `third_party/`

| Dependência | Versão/Commit | Licença | Arquivo de licença | Uso |
|-------------|---------------|---------|-------------------|-----|
| SDL2 | 2.28.x | **zlib** | `third_party/SDL2/` | Janela, áudio, entrada |
| Dear ImGui | 1.90.x (docking) | **MIT** | `third_party/imgui/LICENSE.txt` | Interface gráfica |
| nlohmann/json | 3.11.x | **MIT** | `licenses/nlohmann-json-MIT.txt` | Parsing JSON |
| miniz | 2.2.0 | **MIT** | `licenses/miniz.txt` | Compressão ZIP |
| stb_image | 2.28 | **MIT / Public Domain** | `licenses/stb_image-license.txt` | Carregamento de imagens |
| stb_image_write | 1.16 | **MIT / Public Domain** | `licenses/stb_image_write-license.txt` | Escrita de imagens |
| picosha2 | 2022 | **MIT** | `licenses/PicoSHA2-MIT.txt` | SHA-256 |
| libretro.h / libretro-common | 1.18.x | **MIT** | `licenses/libretro-license.txt` | API libretro |
| rcheevos | 0.9.x | **MIT** | `licenses/rcheevos-LICENSE.txt` | RetroAchievements |

---

## Núcleos libretro (cores) — **não incluídos no binário, carregados dinamicamente**

> **Importante:** Estes núcleos são projetos separados, mantidos por suas respectivas comunidades. O Box Emulator apenas os carrega via API libretro em tempo de execução. Cada núcleo tem sua própria licença, que **se aplica ao binário final quando vinculado/distribuído junto**.

| Núcleo | Sistema(s) | Licença | Repositório upstream | Status no Box Emulator |
|--------|------------|---------|---------------------|------------------------|
| **mGBA** | GBA, GB, GBC | **MPL-2.0** | https://github.com/mgba-emu/mgba | ✅ Integrado (cabeçalho 0.11) |
| **LRPS2 (pcsx2)** | PlayStation 2 | **GPL-3.0** | https://github.com/PCSX2/pcsx2 | ✅ Com correções 0.11.2+ |
| **melonDS** | DS, DSi, 3DS | **GPL-3.0** | https://github.com/melonDS-emu/melonDS | 🔄 Planejado |
| **Dolphin** | Wii, GameCube | **GPL-2.0** | https://github.com/dolphin-emu/dolphin | 🔄 Planejado |
| **PPSSPP** | PSP | **GPL-2.0** | https://github.com/hrydgard/ppsspp | 🔄 Planejado |
| **Citra** | 3DS | **GPL-2.0** | https://github.com/citra-emu/citra | 🔄 Planejado |
| **Snes9x** | SNES | **Licença própria (não-comercial)** | https://github.com/snes9xgit/snes9x | 🔄 Planejado |
| **mednafen_pce_fast** | PC Engine / TurboGrafx-16 | **GPL-2.0** | https://github.com/mednafen/mednafen | 🔄 Planejado |
| **mednafen_ngp** | Neo Geo Pocket | **GPL-2.0** | https://github.com/mednafen/mednafen | 🔄 Planejado |
| **PicoDrive** | Sega 32X, Mega Drive | **GPL-3.0** | https://github.com/notaz/picodrive | 🔄 Planejado |
| **Gearsystem** | SMS, GG, SG-1000 | **GPL-3.0** | https://github.com/drhelius/Gearsystem | 🔄 Planejado |
| **SameBoy** | GB, GBC | **MIT** | https://github.com/LIJI32/SameBoy | 🔄 Planejado |
| **FCEUmm** | NES, Famicom | **GPL-2.0** | https://github.com/libretro/fceu-next | 🔄 Planejado |
| **ProSystem** | Atari 7800 | **GPL-3.0** | https://github.com/libretro/prosystem-libretro | 🔄 Planejado |
| **Stella2014** | Atari 2600 | **GPL-2.0** | https://github.com/libretro/stella-libretro | 🔄 Planejado |
| **DeSmuME** | DS | **GPL-2.0** | https://github.com/TASEmulators/desmume | 🔄 Planejado |
| **DuckStation** | PlayStation 1 | **GPL-2.0** | https://github.com/stenzek/duckstation | 🔄 Planejado |
| **PCSX-ReARMed** | PlayStation 1 | **GPL-2.0** | https://github.com/libretro/pcsx_rearmed | 🔄 Planejado |
| **mupen64plus_next** | Nintendo 64 | **GPL-3.0** | https://github.com/mupen64plus/mupen64plus-next | 🔄 Planejado |
| **Handy** | Atari Lynx | **GPL-2.0** | https://github.com/libretro/handy-libretro | 🔄 Planejado |
| **Virtual Jaguar** | Atari Jaguar | **GPL-2.0** | https://github.com/libretro/virtualjaguar-libretro | 🔄 Planejado |

---

## Arquivos de licença completos em `licenses/`

Os textos completos das licenças acima estão disponíveis no diretório `licenses/` deste repositório:

```
licenses/
├── Dear-ImGui.txt                    # MIT (ImGui)
├── Dolphin-data-COPYING.txt          # GPL-2.0 (dados Dolphin)
├── FreeBIOS.txt                      # Licenças BIOS livres DS
├── Inter-OFL.txt                     # SIL Open Font License (Inter.ttf)
├── LRPS2-data-COPYING.txt            # GPL-3.0 (dados LRPS2)
├── PPSSPP.txt                        # GPL-2.0 (PPSSPP)
├── PicoSHA2-MIT.txt                  # MIT (picosha2)
├── SDL2.txt                          # zlib (SDL2)
├── THIRD_PARTY.md                    # Resumo anterior
├── citra-license.txt                 # GPL-2.0 (Citra)
├── core-sources/                     # Fontes dos núcleos legados (tar.gz)
├── dolphin-COPYING                   # GPL-2.0 (Dolphin)
├── fceumm-LICENSE.txt                # GPL-2.0 (FCEUmm)
├── gearsystem-LICENSE.txt            # GPL-3.0 (Gearsystem)
├── handy-LICENSE.txt                 # GPL-2.0 (Handy)
├── libretro-core-info-LICENSE.txt    # MIT (libretro-core-info)
├── libretro-license.txt              # MIT (libretro.h)
├── mGBA-7a12d6d-source.tar.gz        # Fonte mGBA (MPL-2.0)
├── mGBA-MPL-2.0.txt                  # MPL-2.0 (mGBA)
├── mednafen_ngp-LICENSE.txt          # GPL-2.0 (mednafen_ngp)
├── mednafen_pce_fast-LICENSE.txt     # GPL-2.0 (mednafen_pce_fast)
├── melondsds-LICENSE                 # GPL-3.0 (melonDS)
├── miniz.txt                         # MIT (miniz)
├── modern-sources/                   # Fontes dos núcleos modernos (tar.gz)
├── mupen64plus_next-LICENSE          # GPL-3.0 (mupen64plus_next)
├── nlohmann-json-MIT.txt             # MIT (nlohmann/json)
├── pcsx2-COPYING.GPLv3               # GPL-3.0 (pcsx2/LRPS2)
├── pcsx_rearmed-COPYING              # GPL-2.0 (PCSX-ReARMed)
├── picodrive-AUTHORS.txt             # Autores PicoDrive
├── picodrive-LICENSE.txt             # GPL-3.0 (PicoDrive)
├── prosystem-LICENSE.txt             # GPL-3.0 (ProSystem)
├── rcheevos-LICENSE.txt              # MIT (rcheevos)
├── snes9x-LICENSE.txt                # Licença própria Snes9x (não-comercial)
├── stb_image-license.txt             # MIT / Public Domain
├── stb_image_write-license.txt       # MIT / Public Domain
├── stella2014-LICENSE.txt            # GPL-2.0 (Stella2014)
```

---

## Implicações práticas para distribuição

### Se você distribuir o binário `BoxEml.exe` **junto com núcleos GPL** (ex.: `pcsx2_libretro.dll`, `dolphin_libretro.dll`):

1. **O binário combinado deve ser licenciado sob GPL-3.0** (a mais restritiva entre GPL-2.0 e GPL-3.0)
2. Você deve fornecer o **código-fonte correspondente** (frontend + núcleos) ou oferta escrita válida por 3 anos
3. A licença do frontend (agora GPL-3.0) é compatível

### Se você distribuir **apenas o frontend** (sem núcleos) e o usuário baixa núcleos separadamente:

- O frontend sozinho é GPL-3.0
- O usuário combina por conta própria — risco jurídico menor para você

### Snes9x (licença não-comercial)

- **Não use comercialmente** se incluir o núcleo Snes9x
- Seu projeto é não-comercial → OK por enquanto
- Se monetizar no futuro: remova Snes9x ou negocie licença

### MPL-2.0 (mGBA)

- Copyleft fraco: arquivos MPL devem permanecer MPL
- Compatível com GPL-3.0 (MPL-2.0 §3.3 permite upgrade para GPL)

---

## Como adicionar um novo núcleo

1. Verifique a licença do núcleo upstream
2. Adicione entrada na tabela acima
3. Coloque texto da licença em `licenses/`
4. Atualize `assets/engine/info/<core>_libretro.info` com metadados
5. Se GPL: certifique-se de que o build system não vincule estaticamente (use carregamento dinâmico `dlopen`/`LoadLibrary`)
5. Documente no README: status, requisitos, licença

---

## Referências

- [GNU GPL-3.0](https://www.gnu.org/licenses/gpl-3.0.html)
- [GNU GPL-2.0](https://www.gnu.org/licenses/old-licenses/gpl-2.0.html)
- [MPL-2.0](https://www.mozilla.org/en-US/MPL/2.0/)
- [Licença Snes9x](https://github.com/snes9xgit/snes9x/blob/master/LICENSE)
- [Licença zlib](https://www.zlib.net/zlib_license.html)
- [MIT License](https://opensource.org/licenses/MIT)

---

*Última atualização: 2026-12-02 — Box Emulator 0.13.0*