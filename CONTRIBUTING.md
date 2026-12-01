# Contribuindo para Box Emulator

Obrigado por considerar contribuir! Este documento orienta como participar.

## Como contribuir

### Reportando bugs
- Use **Issues** no GitHub
- Inclua: versão do emulador, SO, passos para reproduzir, logs (`logs/nucleo-stderr.log`), comportamento esperado vs real

### Sugerindo melhorias
- Abra uma Issue com a tag `enhancement`
- Descreva o problema que resolve e a solução proposta

### Pull Requests
1. Fork o repositório
2. Crie branch: `git checkout -b minha-melhoria`
3. Faça commits claros e atômicos
4. Teste localmente (build + execução)
5. Abra PR contra `main`

## Requisitos de build

- **Windows:** Python 3 + Zig 0.13
- **Linux:** Python 3 + g++ + SDL2 dev + libcurl dev
- Comando: `python tools/build.py --target windows|native --zig zig`

## Padrões de código

- C++17
- Estilo consistente com o existente (ver `src/`)
- Headers em `src/*.hpp`, implementação em `src/*.cpp`
- Dependências vendored em `third_party/`

## Licença

Ao contribuir, você concorda que suas contribuições serão licenciadas sob a mesma licença do projeto (MIT).

## Dúvidas?

Abra uma Issue ou inicie uma Discussion.