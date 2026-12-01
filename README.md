# Box Emulator 0.12.0

BoxEml é um aplicativo C++17 para Windows x64. A biblioteca, a interface de jogo, os controles e o gerenciamento de salvamentos usam o mesmo aplicativo. Os núcleos são carregados pela API libretro.

## Abrir no Windows

Extraia o ZIP do aplicativo em uma pasta e abra `BoxEml.exe`. Mantenha `SDL2.dll`, `cores` e `assets` ao lado do executável. Os jogos continuam associados aos seus arquivos originais. As versões anteriores guardam a biblioteca e os salvamentos na pasta de dados do usuário, que esta versão reutiliza.

Em **Ferramentas → Sistemas e BIOS**, selecione **Reconhecer pasta de BIOS** ou escolha um arquivo na linha do console. O painel indica quais arquivos identificou. Passe o mouse sobre o status para consultar o caminho e o critério. O PS2 precisa de uma BIOS do seu console. O Dolphin já inclui os dados de sistema necessários para discos de Wii.

Jogar DS pelo perfil DSi usa a compatibilidade DS. Para o modo DSi, importe as BIOS ARM7i e ARM9i, o firmware e a NAND do seu DSi. O BoxEml fornece as duas BIOS livres de compatibilidade DS. A NAND precisa conservar os dados de identificação do aparelho.

Para PS1 com várias faixas, abra o CUE e mantenha os arquivos das faixas nos caminhos indicados. O BoxEml lê o setor de inicialização para distinguir discos de PS1 e PS2 e oferece uma escolha quando a imagem é ambígua. Nos detalhes do jogo você pode corrigir o console e escolher a renderização por software para PS2. Se um núcleo interromper o processo do jogo, o aplicativo reabre a biblioteca e apresenta o diagnóstico.

## Compilar o aplicativo

O código-fonte contém os cabeçalhos, as dependências de compilação e os recursos gráficos. Para compilar o executável Windows x64 em uma máquina com Python 3 e Zig 0.13, execute na raiz do código-fonte

```sh
python tools/build.py --target windows --zig zig
```

O resultado é `BoxEml.exe`. Para executá-lo, coloque-o na pasta extraída do aplicativo desta mesma versão, junto da SDL2 e dos núcleos. Para compilar o frontend Linux, use `python3 tools/build.py --target native` com um compilador C++17, SDL2 e libcurl. O frontend Linux carrega bibliotecas `*_libretro.so`.

As revisões e os hashes dos núcleos acompanham o código em `cores/`. As licenças e os pacotes de fontes dos núcleos ficam em `licenses/`. O catálogo de identificação utiliza as impressões digitais públicas de RetroBIOS. A licença e os créditos das implementações livres de compatibilidade DS estão em `licenses/FreeBIOS.txt`.

Para recompilar o núcleo de PS1 com a correção de leitura, use python tools/build_ps1.py --target windows --zig zig. O comando requer GNU Make e verifica o pacote-fonte e as modificações antes de compilar. O resultado substitui cores/pcsx_rearmed_libretro.dll.

O PS1 inicia em CPU compatível (interpretador). Nos detalhes do jogo, a opção CPU do PlayStation permite ativar o recompilador para a próxima abertura. O interpretador pode reduzir o desempenho. Em Windows, as mensagens fatais do núcleo são capturadas em logs/nucleo-stderr.log e acrescentadas ao diagnóstico de interrupção.

O Wii usa o backend Hardware com OpenGL no frontend libretro. Preferências antigas de vídeo por software são migradas ao abrir o jogo. Se o contexto OpenGL falhar, a biblioteca apresenta o erro.

A apresentação OpenGL preserva as ligações de framebuffer do núcleo entre quadros e conserva a última imagem válida se a leitura gráfica falhar. A apresentação normal utiliza uma textura de imagem e evita a cópia de ajuste de cores quando os valores são neutros. A comparação de filtros atualiza a textura original ao abrir Configurações ou Gráficos do jogo. O Wii limita a execução de recuperação de tempo por atualização da interface para manter a janela responsiva.

O núcleo de 3DS usa um contexto OpenGL 4.3, validado antes da inicialização. O painel de arquivos de sistema reconhece as entradas AES aceitas pelo Citra. A cópia usada na execução contém somente essas entradas, normalizadas a partir do arquivo selecionado pelo usuário.

## Gráficos por jogo

Abra os detalhes de um jogo de DS, DSi, PS1 ou PS2 para selecionar Original, Equilibrado, Alta qualidade ou Personalizado. Durante a partida, use Ferramentas → Gráficos do jogo. O painel inclui resolução interna, filtros de apresentação, escala e indicadores de desempenho. O PS2 inclui filtragem de texturas, filtragem anisotrópica e desentrelaçamento. Salvar ajustes aplica o filtro e guarda a renderização para a próxima abertura. Para títulos com suporte a estados, Reabrir e aplicar com estado salvo guarda o estado antes de reabrir. No modo DSi, use o salvamento interno do jogo antes de fechar. Restaurar configuração estável seleciona resolução nativa e pixels nítidos.

Os perfis Equilibrado usam resolução 2x. Alta qualidade usa 4x no DS/DSi, 2x no PS1 e 3x no PS2. A resolução ampliada melhora principalmente o 3D; sprites e fundos 2D conservam a definição dos arquivos originais. A prévia compara somente o filtro do quadro atual. Contornos 4x usa bilinear quando a saída ultrapassa 640 x 512, evitando uma segunda ampliação pela CPU em imagens já ampliadas pelo núcleo.

## Experiência, fluidez e backup

Em Ferramentas → Experiência, fluidez e backup, as abas Interface, Fluidez, Telas e discos, Efeitos e Backup concentram os novos recursos. O modo TV amplia cartões e textos, abre em tela cheia e permite navegar com controles reconhecidos pela SDL ou com um joystick genérico. A confirma e B volta. No jogo, o atalho de pausa do controle mostra os comandos de tela cheia para chegar à biblioteca e ao painel.

VSync é opcional e sua disponibilidade depende do renderizador e do driver. O painel de fluidez registra os tempos de emulação e apresentação. O assistente observa 30 segundos de jogo em velocidade normal e apresenta uma sugestão; o usuário decide se deseja salvar o perfil para a próxima abertura. Pausas e aceleração ficam fora da medição. O resultado representa apenas o trecho observado.

DS, DSi e 3DS aceitam disposição vertical, horizontal e tela principal com a secundária no canto. O toque é direcionado à tela inferior na disposição selecionada. Os atalhos de troca e tela única continuam disponíveis. A disposição fica no perfil de cada título.

Nos detalhes de um título de PS1, Discos do jogo permite acrescentar até sete discos ao principal. Jogos já cadastrados como discos secundários ficam agrupados na biblioteca. Edite o grupo com o jogo fechado e troque o disco durante a partida pela aba Telas e discos. Os estados desta versão registram o índice do disco. Listas M3U já existentes também continuam disponíveis.

LCD e CRT são efeitos de composição próprios desenhados pelo renderizador de apresentação. Utilizam aceleração da GPU quando esse renderizador está acelerado; também funcionam na alternativa por software. A intensidade é ajustável e fica no perfil do jogo. Não há dependência de RetroArch ou instalação de shaders externos.

O backup ZIP inclui dados da biblioteca, perfis, controles, saves, estados, capturas e arquivos de sistema. Arquivos de jogos externos continuam como referências: copie esses jogos separadamente e use Reassociar arquivo do jogo nos detalhes após a transferência. Credenciais do RetroAchievements, logs, downloads de motores e outros backups ficam fora do pacote. A restauração valida o ZIP em uma área temporária e gera uma cópia dos dados atuais antes de substituir arquivos correspondentes. O limite é de 16 GiB por backup; arquivos individuais de uma restauração podem ter até 4 GiB. A operação fecha a partida e mostra o progresso em uma tela própria.

## Compatibilidade PS2 na versão 0.11.2

A inicialização de PS2 por OpenGL prepara e valida um contexto 4.3 antes de abrir o núcleo. A renderização por software usa um contexto 3.3 para apresentação. Os logs incluem fabricante, renderizador e versão OpenGL.

Para PS2, a interface OpenGL fornecida ao núcleo informa zero formatos de programas binários. Isso faz o LRPS2 compilar os shaders a partir do código-fonte e evita a reutilização de gl_programs.idx/bin, sem remover esses arquivos, BIOS ou salvamentos. A política é restrita ao PS2 e pode aumentar o tempo de inicialização.

Tentar com vídeo por software grava o perfil gráfico efetivo do jogo, evitando que um preset OpenGL anterior sobrescreva a recuperação. No Windows, exceções finais não tratadas registram módulo, endereço e operação de memória em nucleo-falha.log; esse diagnóstico é anexado a interrupcao.log. As exceções de memória tratadas pelo próprio núcleo continuam com seu tratamento normal.

## Leitura de discos PS2 na versão 0.11.2

O LRPS2 14d19f8 utiliza rotinas FileSystem::FSeek64 e FSize64 que tratam zero como sucesso ao reposicionar arquivos. O frontend devolvia a posição resultante; qualquer posição diferente de zero podia ser interpretada como falha de leitura. Isso afetava a determinação do tamanho da ISO e as leituras de setores, levando a uma inicialização incompleta da máquina virtual.

A VFS entregue ao núcleo pcsx2 agora utiliza seek por status: zero em caso de sucesso e -1 em caso de erro. A posição e o tamanho continuam disponíveis separadamente por tell e size em 64 bits. As demais interfaces dos núcleos conservam seu contrato anterior, em instâncias separadas e imutáveis. Não há alteração do arquivo ISO nem da BIOS.

## Apresentação e fluidez na versão 0.11.3

A opção Apresentação leve vem ativada e pode ser ajustada por jogo em Ferramentas → Experiência, fluidez e backup → Fluidez, ou em Gráficos do jogo. Nos sistemas 3D e de duas telas, o filtro Contornos 4x passa a usar bilinear no renderizador de apresentação, com aceleração quando disponível. Isso evita criar, processar e enviar uma imagem 16 vezes maior pela CPU a cada quadro. Pixels nítidos e Linhas de tela conservam o comportamento. Desative a opção para voltar ao Contornos 4x original dentro do limite de resolução. O renderizador, a resolução interna, as BIOS e os salvamentos do núcleo são preservados.

Quando vários quadros de hardware são executados entre duas apresentações, a leitura OpenGL é feita somente para a última imagem necessária. Todos os quadros executados continuam processando comandos, áudio e conquistas. A recuperação de tempo tem um limite por atualização para evitar longos períodos sem redesenhar a janela. A interface acompanha a frequência do monitor, de 60 a 240 Hz, em vez de sempre tentar desenhar a 120 Hz.

Os contadores medem separadamente as chamadas de emulação, as apresentações da interface e as novas imagens enviadas à tela. O painel de fluidez também mostra o tempo de desenho/apresentação e a última transferência OpenGL. Esses valores ajudam a distinguir carga do núcleo e da interface; não substituem os FPS internos de cada jogo. O ganho depende do filtro anterior, resolução, jogo e computador. A correção de leitura de discos PS2 da versão 0.11.2 foi mantida.

## Encerramento do PS2 na versão 0.11.4

No LRPS2 incluído para Windows, context_destroy pausa a thread da CPU e congela o estado gráfico. retro_unload_game encerra e aguarda essa thread, além de liberar a memória da máquina virtual. A notificação gráfica enviada depois desse encerramento podia esperar indefinidamente por uma thread que já havia terminado.

Para o núcleo pcsx2, o frontend agora notifica a liberação gráfica antes de retro_unload_game, mantendo o contexto OpenGL disponível durante unload e deinit. A notificação ocorre uma única vez. A sequência é compartilhada pelo fechamento normal, troca de conteúdo, importação de save e limpeza após falha de carregamento. Os demais núcleos mantêm sua ordem anterior. O estado automático continua sendo salvo antes da liberação gráfica.

O diagnóstico passa a distinguir salvamento ao fechar de encerramento do núcleo e registra os passos de liberação da máquina virtual e da biblioteca. As correções de leitura PS2 e de apresentação das versões 0.11.2 e 0.11.3 permanecem nesta versão.

## PSP integrado na versão 0.12.0

Adicione o jogo por Arquivo → Abrir ROM ou importe uma pasta. O PSP aparece no filtro da biblioteca e em Sistemas e BIOS → Núcleos instalados. O núcleo PPSSPP e seus arquivos de suporte acompanham o aplicativo: não é necessário instalar PPSSPP ou RetroArch, nem selecionar uma BIOS de PSP. Na primeira abertura, os recursos da mesma revisão do núcleo são instalados automaticamente na pasta de dados do BoxEml.

ISOs com o diretório PSP_GAME e arquivos CSO v1 são identificados pelo conteúdo, sem confundir discos de PSP e PS2. A identificação de CSO lê apenas os setores necessários, sem criar uma ISO temporária. PBP diferencia programas de PSP e discos de PS1 pelo conteúdo dos blocos. Homebrews PRX são reconhecidos como PSP; para ELF, selecione PSP no filtro ou use uma pasta com esse nome, pois ELF MIPS também é usado no PS2. CHD precisa da seleção PSP quando não há identificação automática. Extraia ZIP/RAR de jogos de PSP antes de importar e conserve os arquivos auxiliares dos homebrews nas mesmas pastas.

O padrão usa resolução interna nativa, JIT e OpenGL em contexto próprio. Em Gráficos do jogo, Original usa 1x, Equilibrado 2x e Alta qualidade 4x; Software é uma alternativa mais lenta. A apresentação leve da versão anterior continua disponível. A geometria efetivamente apresentada também depende do recorte de duas linhas aplicado pelo núcleo para 16:9.

O analógico esquerdo, direcional, Cruz, Círculo, Quadrado, Triângulo, L, R, Start e Select usam o sistema de controles e remapeamento do BoxEml. Atalhos de pausa, captura e estados continuam disponíveis. Os saves internos ficam em engine-games/<id>/saves/PSP/SAVEDATA, incluídos no backup completo. Estados e estado automático usam os slots do BoxEml e só são acessados quando a inicialização terminou. Ao fechar durante a carga, o frontend aguarda o carregador antes de liberar a imagem gráfica.

O RetroAchievements usa o console PSP e a memória exposta pelo núcleo. ISO e CSO do mesmo disco produzem o mesmo hash, com leitura virtual dos setores do CSO. A disponibilidade de conquistas depende do conjunto e da versão exata do jogo reconhecida pelo serviço; traduções e modificações podem ter outro hash.

O núcleo usa a revisão 55d87956fcdd5a93b7e0d9129c357cbcf2089f96. Os hashes dos binários estão no manifesto. As fontes correspondentes, dependências e licenças estão em licenses/modern-sources/ppsspp-55d87956f-full-source.tar.gz; cores/ppsspp-source-lock.json registra as revisões e o hash do pacote. As correções de leitura e encerramento do PS2 permanecem. Compatibilidade e desempenho de cada jogo dependem do núcleo e do computador.
