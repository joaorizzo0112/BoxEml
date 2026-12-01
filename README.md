<div align="center">
  <img src="https://github.com/user-attachments/assets/bfd08729-60c8-4068-910e-d1179e7e0485" alt="Box Emulator" width="160" />

  <h1>Box Emulator</h1>

  <p><strong>Emulador multisistema para desktop em C++17 com foco em biblioteca organizada, desempenho e praticidade.</strong></p>

  <p>
    <img src="https://img.shields.io/badge/VERS%C3%83O-0.12.0-00bcd4?style=for-the-badge" alt="Versão 0.12.0" />
    <img src="https://img.shields.io/badge/STATUS-EM%20DESENVOLVIMENTO-e67e22?style=for-the-badge" alt="Em desenvolvimento" />
  </p>

  <p>
    <img src="https://img.shields.io/badge/C%2B%2B-17-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" alt="C++17" />
    <img src="https://img.shields.io/badge/INTERFACE-SDL2%20%2B%20DEAR%20IMGUI-2b3e50?style=for-the-badge" alt="SDL2 e Dear ImGui" />
    <img src="https://img.shields.io/badge/ARQUITETURA-LIBRETRO-7a12d6?style=for-the-badge" alt="Arquitetura baseada em libretro" />
  </p>

  <h3>Plataformas</h3>

  <p>
    <img src="https://img.shields.io/badge/Windows-Suportado-0078D4?style=for-the-badge&logo=windows&logoColor=white" alt="Windows suportado" />
    <img src="https://img.shields.io/badge/Linux-Suportado-FCC624?style=for-the-badge&logo=linux&logoColor=black" alt="Linux suportado" />
    <img src="https://img.shields.io/badge/macOS-Planejado-777777?style=for-the-badge&logo=apple&logoColor=white" alt="macOS planejado" />
  </p>
</div>

---

## 📋 Sumário

- [Visão geral](#visão-geral)
- [Tecnologias e arquitetura](#tecnologias-e-arquitetura)
- [Sistemas e formatos](#sistemas-e-formatos)
- [Biblioteca, saves e apresentação](#biblioteca-saves-e-apresentação)
- [RetroAchievements e arquivos de sistema](#retroachievements-e-arquivos-de-sistema)
- [Compilação](#compilação)
- [Instalação e uso](#instalação-e-uso)
- [Estado do projeto e contribuições](#estado-do-projeto-e-contribuições)
- [Licença](#licença)
- [Segurança e DMCA](#segurança-e-dmca)
- [Autor](#autor)

---

## 🎯 Visão geral

O **Box Emulator** centraliza diferentes sistemas de videogame em um único ambiente para desktop, permitindo gerenciar coleções, organizar backups e manter ajustes independentes por jogo sem interferir no restante da biblioteca.

### Principais recursos

- **Biblioteca e organização:** importação, busca, agrupamento por sistema/categoria, metadados e capas locais
- **Perfis por jogo:** configurações individuais aplicadas por título (gráficos, controles, BIOS, etc.)
- **Entrada e vídeo:** detecção automática de controles (via SDL2), mapeamento de atalhos, controle de aspecto/escala, filtros de suavização e layout de telas múltiplas (Nintendo DS/DSi/3DS)
- **Saves e estados:** separação de saves por console/jogo, cópias de segurança e *save states* (conforme suporte do núcleo)
- **Recursos extras:** integração com **RetroAchievements** e indicação de requisitos de BIOS/firmware nos núcleos compatíveis

---

## ⚙️ Tecnologias e arquitetura

| Componente | Tecnologia / Detalhe |
| :--- | :--- |
| **Linguagem** | C++17 |
| **Janela, áudio e entrada** | SDL2 |
| **Interface gráfica** | Dear ImGui |
| **Núcleos de emulação** | API libretro (`.dll` / `.so`) |
| **Build system** | Python + Zig (cross-compilation Windows) / CMake (Linux) |
| **Renderização** | OpenGL (hardware) + fallback software |
| **Compressão/Arquivos** | miniz (ZIP), stb_image |

**Arquitetura:** O emulador carrega núcleos libretro dinamicamente. Cada núcleo define seus próprios formatos aceitos, dependências, requisitos de sistema e nível de maturidade. O frontend gerencia a biblioteca, saves, configs e apresentação, enquanto os núcleos cuidam da emulação pura.

---

## 🎮 Sistemas e formatos

As tabelas abaixo listam os sistemas previstos no escopo do projeto e suas extensões habituais.

> **⚠️ Importante:** Reconhecer uma extensão de arquivo **não significa** que o sistema ou o jogo esteja totalmente funcional na versão `0.12.0`. Verifique sempre a disponibilidade e os requisitos exibidos no próprio aplicativo ou nos núcleos ativos da sua compilação.

### Portáteis

| Sistema | Extensões comuns | Núcleo libretro | Status |
| :--- | :--- | :--- | :--- |
| Game Boy / Color | `.gb`, `.gbc` | mGBA, SameBoy | Planejado / Em integração |
| Game Boy Advance | `.gba` | **mGBA 0.11** | ✅ No cabeçalho atual |
| Nintendo DS / DSi | `.nds`, `.dsi` | melonDS, DeSmuME | Planejado / Em integração |
| Nintendo 3DS / 2DS | `.3ds`, `.cia` | Citra | Planejado / Em integração |
| Sega Game Gear | `.gg` | Gearsystem | Planejado / Em integração |
| Atari Lynx | `.lnx` | Handy | Planejado / Em integração |
| Neo Geo Pocket | `.ngp`, `.ngc` | mednafen_ngp | Planejado / Em integração |
| PlayStation Portable (PSP) | `.iso`, `.cso` | PPSSPP | Planejado / Em integração |

### Consoles de mesa

| Sistema | Extensões comuns | Núcleo libretro | Status |
| :--- | :--- | :--- | :--- |
| NES / Famicom | `.nes`, `.fds` | mGBA, FCEUmm | Planejado / Em integração |
| Super Nintendo (SNES) | `.sfc`, `.smc` | Snes9x | Planejado / Em integração |
| Nintendo 64 | `.n64`, `.z64`, `.v64` | mupen64plus_next | Planejado / Em integração |
| Nintendo Wii | `.iso`, `.wbfs`, `.rvz` | Dolphin | Planejado / Em integração |
| Sega Master System / SG-1000 | `.sms`, `.sg` | Gearsystem | Planejado / Em integração |
| Sega 32X | `.32x` | PicoDrive | Planejado / Em integração |
| Atari 2600 / 7800 | `.a26`, `.a78`, `.bin` | Stella2014, ProSystem | Planejado / Em integração |
| PC Engine / TurboGrafx-16 | `.pce` | mednafen_pce_fast | Planejado / Em integração |
| PlayStation | `.bin`, `.cue`, `.chd` | PCSX-ReARMed, DuckStation | Planejado / Em integração |
| PlayStation 2 | `.iso`, `.chd` | **LRPS2 (pcsx2)** | ✅ Com correções 0.11.2+ |

### Notas sobre sistemas específicos

- **PlayStation 2:** Requer BIOS do console. A versão 0.11.2+ corrige leitura de discos (VFS com seek por status) e inicialização OpenGL 4.3. Renderização software usa contexto 3.3.
- **Nintendo DS/DSi/3DS:** Suporta disposição vertical, horizontal e tela principal com secundária no canto. Toque direcionado à tela inferior.
- **PlayStation 1:** Suporte a multi-discos (até 7 + principal via CUE/M3U). Estados salvam índice do disco.
- **Wii:** Backend Hardware com OpenGL. VSync opcional.

---

## 📚 Biblioteca, saves e apresentação

- **Organização da coleção:** jogos agrupados por sistema e categoria, com identificação legível por título e armazenamento local de capas
- **Saves e backups:** arquivos de save isolados por console e jogo, com histórico e cópias de segurança previstas
- **Portabilidade de saves:** saves de outros emuladores podem exigir conversão ou não ser totalmente compatíveis
- **Imagem e controles:** proporção original sem distorção, modos de escala/suavização, adaptação de telas secundárias, atalhos de controle

### Perfis gráficos por jogo (DS, DSi, PS1, PS2)
- **Original:** resolução nativa, pixels nítidos
- **Equilibrado:** 2× (DS/DSi/PS1/PS2)
- **Alta qualidade:** 4× (DS/DSi), 2× (PS1), 3× (PS2)
- **Personalizado:** resolução interna, filtros, escala, anisotrópico, desentrelaçamento (PS2)

### Efeitos de composição (LCD/CRT)
- Desenhados pelo renderizador de apresentação (GPU quando acelerado, fallback software)
- Intensidade ajustável por perfil do jogo
- Sem dependência de RetroArch ou shaders externos

---

## 🏆 RetroAchievements e arquivos de sistema

### RetroAchievements
Integração prevista para sistemas e núcleos compatíveis. Requer conta no serviço e configuração de credenciais no emulador. Disponibilidade varia conforme jogo, núcleo e estágio de implementação.

### BIOS, firmware e arquivos adicionais
Alguns consoles exigem BIOS, firmware, NAND ou arquivos de sistema específicos. Esses arquivos **não acompanham** o Box Emulator e devem ser fornecidos pelo usuário no caminho indicado pelo aplicativo.

| Sistema | Arquivos típicos necessários |
| :--- | :--- |
| PlayStation 2 | `SCPH-XXXXX.bin` (BIOS do console) |
| PlayStation 1 | `scph5500.bin`, `scph5501.bin`, `scph5502.bin` |
| Nintendo DS/DSi | `bios7.bin`, `bios9.bin`, `firmware.bin`, `nand.bin` (DSi) |
| Nintendo 3DS | `aes_keys.txt`, BIOS, NAND (Citra) |
| PSP | `flash0/`, `flash1/`, `flash2/`, `flash3/` (PPSSPP) |
| Game Boy Advance | `gba_bios.bin` (opcional, mGBA tem BIOS livre) |

> O Box Emulator **não distribui** ROMs, jogos, BIOS, firmware ou arquivos proprietários. Utilize apenas cópias obtidas legalmente e em conformidade com a legislação da sua região.

---

## 🔨 Compilação

### Pré-requisitos

**Windows (cross-compile via Zig):**
- Python 3.x
- Zig 0.13
- (Opcional) GNU Make para recompilar núcleos específicos

**Linux / macOS (nativo):**
- Compilador C++17 (GCC ≥ 11, Clang ≥ 14, MSVC ≥ 19.3)
- CMake 3.16+
- Bibliotecas de desenvolvimento: SDL2, libcurl (Linux), OpenGL
- `pkg-config` (Linux)

### Windows (x64)

```bash
# Na raiz do código-fonte
python tools/build.py --target windows --zig zig
```
- Gera `BoxEml.exe` na raiz
- Para executar: coloque `BoxEml.exe` na pasta extraída da aplicação (junto de `SDL2.dll`, `cores/`, `assets/`)
- Recompilar núcleo PS1: `python tools/build_ps1.py --target windows --zig zig` (requer GNU Make)

### Linux (x64)

```bash
# Opção 1: Script Python (usa compilador nativo)
python3 tools/build.py --target native

# Opção 2: CMake (recomendado para desenvolvimento)
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```
- Gera `BoxEml-Linux` (ou `BoxEml` com CMake)
- Carrega bibliotecas `*_libretro.so`

### Estrutura de saída esperada
```
BoxEml.exe (ou BoxEml-Linux)
├── SDL2.dll / libSDL2-2.0.so.0
├── cores/
│   ├── mGBA_libretro.dll/.so
│   ├── pcsx2_libretro.dll/.so
│   ├── ...outros núcleos...
├── assets/
│   ├── engine/ (Dolphin.zip, PPSSPP.zip, info/, freebios/)
│   ├── pads/ (imagens de controles)
│   ├── BoxEml.ico, BoxEml.png, Inter.ttf, app.manifest, app.rc
└── licenses/ (textos de licença dos núcleos e dependências)
```

---

## 📦 Instalação e uso

### Windows (usuário final)
1. Baixe o **Release** mais recente em [Releases](https://github.com/joaorizzo0112/BoxEml/releases)
2. Baixe `BoxEml-windows-x64.zip` e extraia em uma pasta (o pacote inclui `BoxEml.exe` e `SDL2.dll`)
3. Execute `BoxEml.exe`
4. Mantenha `SDL2.dll`, `cores/` e `assets/` ao lado do executável
5. Configure BIOS/firmware em **Ferramentas → Sistemas e BIOS**

### Linux
```bash
# Via Release (pacote pré-compilado, inclui libSDL2-2.0.so.0)
wget https://github.com/joaorizzo0112/BoxEml/releases/latest/download/BoxEml-linux-x64.tar.gz
tar -xzf BoxEml-linux-x64.tar.gz
chmod +x BoxEml-Linux
./BoxEml-Linux

# Ou compile do fonte (ver seção Compilação)
```

### Primeira execução
1. Abra **Ferramentas → Sistemas e BIOS** → **Reconhecer pasta de BIOS**
2. Importe seus jogos (arraste pastas/arquivos ou use **Importar** na biblioteca)
3. Configure controles em **Ferramentas → Controles**
4. Ajuste gráficos por jogo em **Detalhes do jogo → Gráficos**

---

## 📊 Estado do projeto e contribuições

| Área | Status |
| :--- | :--- |
| **Core / Frontend** | ✅ Funcional (biblioteca, saves, perfis, UI) |
| **Build system** | ✅ Windows (Zig) + Linux (CMake/Python) |
| **Núcleo mGBA (GBA/GB/GBC)** | ✅ Integrado no cabeçalho |
| **Núcleo LRPS2 (PS2)** | ✅ Com correções 0.11.2+ |
| **Outros núcleos libretro** | 🔄 Em integração contínua |
| **Linux frontend** | ✅ Funcional |
| **macOS** | 📋 Planejado |
| **RetroAchievements** | 🔄 Parcial / Em desenvolvimento |

### Contribuindo

1. **Issues:** Reporte bugs, sugira melhorias ou peça sistemas/núcleos
2. **Pull Requests:**
   - Fork → branch `feature/nome` → commits atômicos → PR contra `main`
   - Siga o estilo do código existente (C++17, headers em `src/*.hpp`)
   - Teste build local (`python tools/build.py --target windows|native`)
3. **Núcleos libretro:** Adições de núcleos devem seguir a estrutura em `cores/` e `assets/engine/info/`

> Veja [CONTRIBUTING.md](CONTRIBUTING.md) e [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md) para detalhes.

---

## 📄 Licença

Este projeto está licenciado sob a **GNU General Public License v3.0 (ou posterior)** — veja o arquivo [LICENSE](LICENSE) para detalhes.

> **Por que GPL-3.0?** O frontend carrega dinamicamente núcleos libretro licenciados sob GPL-2.0/3.0 (LRPS2, Dolphin, PPSSPP, Citra, melonDS, mupen64plus_next, etc.). Para distribuição combinada em conformidade, o frontend adota GPL-3.0 (compatível com GPL-2.0 via cláusula "ou posterior" e MPL-2.0 via upgrade §3.3).

### Licenças de terceiros (detalhadas)

Consulte **[LICENSES-THIRD-PARTY.md](LICENSES-THIRD-PARTY.md)** para a lista completa com versões, repositórios upstream e textos das licenças.

Resumo rápido:

| Dependência | Licença | Uso |
| :--- | :--- | :--- |
| SDL2 | zlib | Janela, áudio, entrada |
| Dear ImGui | MIT | Interface gráfica |
| mGBA | MPL-2.0 | Núcleo GBA/GB/GBC |
| LRPS2 (pcsx2) | GPL-3.0 | Núcleo PS2 |
| melonDS | GPL-3.0 | Núcleo DS/DSi/3DS |
| Dolphin | GPL-2.0 | Núcleo Wii/GC |
| PPSSPP | GPL-2.0 | Núcleo PSP |
| Citra | GPL-2.0 | Núcleo 3DS |
| Snes9x | Própria (não-comercial) | Núcleo SNES |
| mednafen_* | GPL-2.0 | Núcleos PCE, NGP, etc. |
| miniz | MIT | Compressão ZIP |
| stb_image / stb_image_write | MIT / Public Domain | Imagens |
| nlohmann/json | MIT | JSON |
| rcheevos | MIT | RetroAchievements |
| libretro.h / libretro-common | MIT | API libretro |
| picosha2 | MIT | SHA-256 |
| zlib (via miniz) | zlib | Compressão |

> **Nota sobre Snes9x:** licença proíbe uso comercial. Este projeto é não-comercial. Se houver monetização futura, remova o núcleo Snes9x ou negocie licença.

---

## 🛡️ Segurança e DMCA

- **Vulnerabilidades**: veja [SECURITY.md](SECURITY.md) — use **GitHub Security Advisories** (aba *Security* → *Report a vulnerability*)
- **Direitos autorais / DMCA**: política em [SECURITY.md](SECURITY.md#política-dmca--direitos-autorais) — siga o **processo DMCA do GitHub**
- **Anti-circunvenção**: este projeto não implementa descriptografia de proteção de cópia

---

## 👤 Autor

**João Rizzo** — [@joaorizzo0112](https://github.com/joaorizzo0112)

- GitHub: https://github.com/joaorizzo0112/BoxEml
- Issues: https://github.com/joaorizzo0112/BoxEml/issues
- Perfil GitHub (e-mail público): https://github.com/joaorizzo0112

---

<div align="center">
  <sub>Box Emulator © 2026 João Rizzo. Licenciado sob GPL-3.0-or-later.</sub>
  <br>
  <sub>Veja <a href="LICENSES-THIRD-PARTY.md">LICENSES-THIRD-PARTY.md</a> para licenças de terceiros.</sub>
</div>