# Componentes de terceiros

| Componente | Versão / origem | Licença | Fonte e avisos |
| --- | --- | --- | --- |
| mGBA / libretro | `0.11-212-7a12d6d`; commit `7a12d6d4b9acb14c0ae62c9166b6a2f3d08007f6` | MPL-2.0 | [Fonte correspondente](https://github.com/libretro/mgba/tree/7a12d6d4b9acb14c0ae62c9166b6a2f3d08007f6); cópia em `mGBA-7a12d6d-source.tar.gz` no pacote de código-fonte; o link público fornece o mesmo código; licença em `mGBA-MPL-2.0.txt` |
| SDL2 | 2.32.10; DLL e cabeçalhos da distribuição MinGW oficial | zlib | [Projeto](https://github.com/libsdl-org/SDL/tree/release-2.32.10); `SDL2.txt` |
| Dear ImGui | 1.91.9b | MIT | [Projeto](https://github.com/ocornut/imgui/tree/v1.91.9b); fontes incluídos no pacote de código-fonte em `third_party/imgui`; `Dear-ImGui.txt` |
| nlohmann/json | 3.12.0 | MIT | [Projeto](https://github.com/nlohmann/json/tree/v3.12.0); `nlohmann-json-MIT.txt` |
| PicoSHA2 | Cabeçalho upstream incluído | MIT | [Projeto](https://github.com/okdshin/PicoSHA2); `PicoSHA2-MIT.txt` |
| miniz | 3.0.2 | MIT | [Projeto](https://github.com/richgel999/miniz/tree/3.0.2); fontes incluídos no pacote de código-fonte; `miniz.txt` |
| stb_image e stb_image_write | Cabeçalhos upstream incluídos | MIT / domínio público, conforme os cabeçalhos | [Projeto](https://github.com/nothings/stb); texto integral das licenças no fim de cada cabeçalho |
| rcheevos | 12.5; fontes upstream incluídas em `third_party/rcheevos` | MIT | [Projeto oficial](https://github.com/RetroAchievements/rcheevos); `rcheevos-LICENSE.txt` |
| Inter | Arquivo variável distribuído pelo Google Fonts | SIL Open Font License 1.1 | [Fonte](https://github.com/google/fonts/tree/main/ofl/inter); `Inter-OFL.txt` |
| libretro.h | API libretro v1 | MIT | [Cabeçalho](https://github.com/libretro/libretro-common/blob/master/include/libretro.h); licença no início do arquivo incluído |

Os binários mGBA foram obtidos do [buildbot oficial do projeto libretro](https://buildbot.libretro.com/) em 17/11/2026, sem modificações. Os hashes dos arquivos distribuídos estão em `cores/core-manifest.json`. O núcleo pode ser recompilado pelo fonte correspondente incluído; siga as instruções de construção do próprio projeto para a plataforma libretro.

A lógica de leitura do registro de SRAM no estado mGBA acompanha o formato do núcleo fixado. Ela evita que o atraso do mapeamento de SRAM após a restauração de estado descarte gravações recentes ao encerrar o aplicativo. Alterar a versão do núcleo requer rever essa integração e executar os testes novamente.

O nome Game Boy Advance identifica a plataforma emulada. Este aplicativo não contém código de jogos comerciais, uma BIOS proprietária nem materiais promocionais da Nintendo.

O tratamento visual de contornos foi implementado independentemente em `src/video.hpp`, a partir das regras publicadas em https://www.scale2x.it/algorithm. Nenhum codigo-fonte da distribuicao Scale2x foi incorporado.

O pacote Windows utiliza WinHTTP e DPAPI do próprio sistema. A compilação nativa Linux usa libcurl do sistema, sem redistribuir essa biblioteca no ZIP Windows.

A integração não é um cliente oficialmente aprovado para Hardcore e não oferece esse modo. As imagens buscadas pelo usuário no RetroAchievements e as capas locais mantêm seus direitos; nenhuma arte comercial é incluída nos pacotes.

## Núcleos acrescentados na 0.6.0

Os oito núcleos novos foram compilados dos commits fixados abaixo, para Linux x86_64 e Windows x86_64. Os fontes completos acompanham os dois pacotes, junto a `tools/build_cores.py` e `cores/source-lock.json`. Nenhuma BIOS proprietária ou ROM comercial está incorporada.

| Núcleo | Commit | Licença | Fonte e avisos |
| --- | --- | --- | --- |
| gearsystem | `1bd547250831` | GPL-3.0 | [Repositório e commit](https://github.com/drhelius/Gearsystem/tree/1bd547250831111b512f80b59d00c2f1b90ba03e); licença integral em `gearsystem-LICENSE.txt`; fonte em `core-sources/gearsystem-1bd547250831-source.tar.gz` |
| fceumm | `77468e568d9f` | GPL-2.0 | [Repositório e commit](https://github.com/libretro/libretro-fceumm/tree/77468e568d9fe9c48d684ca911f1a3fe7259fdf7); licença integral em `fceumm-LICENSE.txt`; fonte em `core-sources/fceumm-77468e568d9f-source.tar.gz` |
| snes9x | `204ea1c0b851` | Snes9x, uso não comercial | [Repositório e commit](https://github.com/libretro/snes9x/tree/204ea1c0b851f960cbf223075eb1c25641cb483c); licença integral em `snes9x-LICENSE.txt`; fonte em `core-sources/snes9x-204ea1c0b851-source.tar.gz` |
| stella2014 | `7d1361e407e6` | GPL-2.0 | [Repositório e commit](https://github.com/libretro/stella2014-libretro/tree/7d1361e407e63f29e52892655069e5fb4096e691); licença integral em `stella2014-LICENSE.txt`; fonte em `core-sources/stella2014-7d1361e407e6-source.tar.gz` |
| prosystem | `8a88014287c7` | GPL-2.0 | [Repositório e commit](https://github.com/libretro/prosystem-libretro/tree/8a88014287c7a01cd568067e5a557d0a2b2a051f); licença integral em `prosystem-LICENSE.txt`; fonte em `core-sources/prosystem-8a88014287c7-source.tar.gz` |
| handy | `bc55d462f0b2` | zlib | [Repositório e commit](https://github.com/libretro/libretro-handy/tree/bc55d462f0b2d6b073ea93dc552ebd73cec60fd1); licença integral em `handy-LICENSE.txt`; fonte em `core-sources/handy-bc55d462f0b2-source.tar.gz` |
| mednafen_ngp | `a50d5ac288a8` | GPL-2.0 | [Repositório e commit](https://github.com/libretro/beetle-ngp-libretro/tree/a50d5ac288a81f2104ddf43195a4efdd15c72227); licença integral em `mednafen_ngp-LICENSE.txt`; fonte em `core-sources/mednafen_ngp-a50d5ac288a8-source.tar.gz` |
| mednafen_pce_fast | `2de1ce1c3f23` | GPL-2.0 | [Repositório e commit](https://github.com/libretro/beetle-pce-fast-libretro/tree/2de1ce1c3f237b161c126c54ba407990bb86d1e9); licença integral em `mednafen_pce_fast-LICENSE.txt`; fonte em `core-sources/mednafen_pce_fast-2de1ce1c3f23-source.tar.gz` |

Os ajustes para a construção Windows/Zig estão implementados no script: includes POSIX não utilizados em Stella/ProSystem, atributos locais de intrínsecos do Snes9x e opções de ligação de DLL. As regras de emulação dos núcleos não foram reescritas. O mGBA permanece idêntico ao pacote 0.5.0.


## PicoDrive

PicoDrive 2.05, revisão 1890c29 de libretro/picodrive. Os binários oficiais x86_64 do Libretro Buildbot acompanham a versão Windows e o pacote de desenvolvimento. O código-fonte com submódulos está em core-sources. Consulte picodrive-LICENSE.txt, picodrive-AUTHORS.txt e as licenças dos componentes no arquivo de fontes. A licença do núcleo restringe distribuição e uso comerciais.


## Núcleos de N64, PlayStation, Wii, DS e 3DS

O Box Emulator usa diretamente a API libretro. As seis DLLs vêm do pacote oficial RetroArch_cores.7z para Windows x86-64, distribuição estável 1.22.2. Os arquivos .so do pacote de desenvolvimento vêm do buildbot para Linux. Os binários de cada plataforma têm versões e hashes próprios no manifesto da pasta cores.

| Núcleo | Fonte | Licença incluída |
|---|---|---|
| Mupen64Plus-Next | libretro/mupen64plus-libretro-nx | mupen64plus_next-LICENSE |
| PCSX ReARMed | notaz/pcsx_rearmed | pcsx_rearmed-COPYING |
| LRPS2 | libretro/parallel-ps2 | pcsx2-COPYING.GPLv3 |
| Dolphin | libretro/dolphin | dolphin-COPYING |
| melonDS DS | JesseTG/melonds-ds | melondsds-LICENSE |
| Citra | libretro/citra | citra-license.txt |

Acompanham o código as revisões utilizadas e um script para obter as árvores com seus submódulos. Consulte cores/modern-sources.json e tools/modern_sources.py. Para o Dolphin Windows, a identificação foi feita pela data do pacote. Os metadados de libretro-core-info, os dados públicos Dolphin/Sys e o banco GameIndex do LRPS2 preservam os avisos de licença nesta pasta.

A integração de conquistas inclui um ajuste local em rc_client.c. A notificação de conclusão usa a sessão que está sendo encerrada.

Distribuição original para Windows: https://buildbot.libretro.com/stable/1.22.2/windows/x86_64/RetroArch_cores.7z

## FreeBIOS

As implementações livres ARM7 e ARM9 de Gilead Kutnick acompanham o BoxEml para o modo de compatibilidade DS. Consulte FreeBIOS.txt.

## Box Emulator 0.9.4

PCSX-ReARMed usa a revisão 228c14e10e9a8fae0ead8adf30daad2cdd8655b9 com as modificações em modern-sources/pcsx_rearmed-box094.patch. A correção adapta o retorno de rfseek ao contrato de fseeko. Os outros ajustes permitem compilar com Zig/Clang para Windows x64, preservando a identificação de recursos da CPU. Os fontes originais e a licença GPL acompanham o código-fonte. A receita verificável fica em cores/ps1-build.json e tools/build_ps1.py.
