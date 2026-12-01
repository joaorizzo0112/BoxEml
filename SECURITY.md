# Política de Segurança e Relatórios

## Versões Suportadas

| Versão | Suporte |
|--------|---------|
| 0.12.x | ✅ Atual (correções de segurança) |
| < 0.12 | ❌ Não suportado |

---

## Reportando Vulnerabilidades de Segurança

**Não abra issues públicas** para vulnerabilidades de segurança.

Envie um e-mail para: **security@boxemulator.dev** (ou abra um *Security Advisory* privado no GitHub)

Inclua:
- Descrição da vulnerabilidade
- Passos para reproduzir (PoC)
- Impacto estimado
- Versão/commit afetado
- Sugestão de correção (se houver)

Responderemos em até **7 dias úteis**.

---

## Política DMCA / Direitos Autorais

O Box Emulator é um projeto **open-source, não-comercial**, desenvolvido para fins de preservação, pesquisa e interoperabilidade.

### O que NÃO fazemos
- ❌ Não distribuímos ROMs, ISOs, jogos, BIOS, firmware, chaves criptográficas ou arquivos proprietários
- ❌ Não implementamos descriptografia de proteção de cópia (DRM, criptografia de disco, assinaturas)
- ❌ Não hospedamos links para download de material protegido por copyright

### O que FAZEMOS
- ✅ Carregamos núcleos libretro (código aberto, mantidos por terceiros) via API padrão
- ✅ Exigimos que o usuário forneça seus próprios arquivos (BIOS, firmware, NAND, ROMs obtidas legalmente)
- ✅ Fornecemos ferramentas de organização, saves, perfis gráficos e interface
- ✅ Respeitamos licenças de terceiros (GPL, MPL, MIT, zlib, etc.) — veja `LICENSES-THIRD-PARTY.md`

### Se você é detentor de direitos e acredita que algo no repo viola seus direitos:

1. **Verifique primeiro**: o arquivo está em `licenses/` (texto de licença), `third_party/` (código vendored com licença permissiva), ou é código próprio?
2. **Núcleos libretro**: são projetos separados (pcsx2, Dolphin, PPSSPP, Citra, mGBA, etc.). Contate os mantenedores upstream.
3. **Notificação formal**: envie para **dmca@boxemulator.dev** com:
   - Identificação da obra protegida
   - Localização no repo (caminho/URL)
   - Declaração de boa-fé
   - Seus dados de contato
   - Assinatura física/eletrônica

Responderemos prontamente e removeremos conteúdo infrator se confirmado.

---

## Anti-Circunvenção (DMCA 1201 / Lei 9.610 Art. 107)

Este projeto **não contorna medidas tecnológicas de proteção**.
- Não há descriptografia de discos Wii/PS2/3DS/PSP
- Não há extração de chaves de console
- Não há bypass de assinatura de código

Usuários devem fornecer arquivos já descriptografados (ISOs, ROMs, BIOS, firmware, NAND, AES keys).

---

## Divulgação Responsável de Bugs (Não-Segurança)

Para bugs gerais, crashes, problemas de compatibilidade:
- Abra uma **Issue** no GitHub com template *Bug Report*
- Inclua logs (`logs/nucleo-stderr.log`, `logs/interrupcao.log`)
- Versão, SO, núcleo usado, jogo afetado

---

## Contato

- **Segurança/DMCA**: security@boxemulator.dev
- **Issues gerais**: https://github.com/joaorizzo0112/BoxEml/issues
- **Autor**: João Rizzo (@joaorizzo0112)

---

*Esta política pode ser atualizada. Última revisão: 2026-12-01*