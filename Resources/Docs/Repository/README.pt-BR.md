# VeroScript

<!-- locale-navigation -->

[English](../../../README.md) · [Deutsch](README.de-DE.md) · [Español](README.es-ES.md) · [Français](README.fr-FR.md) · [Italiano](README.it-IT.md) · [日本語](README.ja-JP.md) · [한국어](README.ko-KR.md) · **Português** · [Русский](README.ru-RU.md) · [简体中文](README.zh-CN.md) · [繁體中文](README.zh-TW.md)

VeroScript é uma linguagem de script multiplataforma e incorporável com compilador, biblioteca padrão, VM de bytecode independente, JIT nativo opcional e ferramentas de linha de comando. Ela oferece incorporação em C++, uma ABI de processo C11, SDKs para Python, C# e Java para desktop, integrações multilíngues para desktop e dispositivos móveis, além de um SDK WebAssembly.

[Site oficial](https://veroscript.org/) · [Código-fonte](https://github.com/VanstySanic/VeroScript)

<a id="releases"></a>

## Início rápido

O VeroScript está em desenvolvimento inicial. Novas versões podem introduzir mudanças incompatíveis. Antes de atualizar, consulte as [notas de versão](../Releases/pt-BR/index.md) para verificar alterações de compatibilidade e eventuais etapas de migração obrigatórias.

1. Verifique os [downloads do Runtime](https://github.com/VanstySanic/VeroScript/releases) para o seu sistema operacional e arquitetura de CPU. Se nenhum pacote correspondente estiver listado, consulte o [guia de compilação a partir do código-fonte](../../../VeroScriptInstaller/Resources/Docs/Developer/pt-BR/build-and-bundle.md).
2. [Instale ou extraia o Runtime](../../../VeroScriptInstaller/Resources/Docs/User/pt-BR/index.md) e disponibilize `veroscript` no `PATH`.
3. [Execute seu primeiro script](../Tutorials/pt-BR/getting-started/01-first-script.md) e procure `Hello, World!` no seu terminal.

## Plataformas

| Implantação | Configurações de destino |
| --- | --- |
| Runtime de desktop e Core SDKs | Windows (x86, x64, ARM64); Linux (x64, ARM64); macOS (x64, ARM64) |
| SDKs e adaptadores de linguagens host | C++, C (Interop), Python, C#, Java (JVM de desktop), além de [JavaScript, TypeScript, Lua, Rust e Visual Basic](../User/pt-BR/toolchain/source-adapters.md) |
| Incorporação móvel | Adaptadores nativos para Android e iOS, além de incorporação móvel em C#, Visual Basic, Python, JavaScript/TypeScript (React Native), Lua e Rust (experimental) |
| Navegadores e hosts WebAssembly | WebAssembly SDK |

A disponibilidade de pacotes e o status de validação variam conforme o produto e a versão. Consulte a [visão geral de plataformas](../Overview/pt-BR/index.md#cross-platform-deployment) para obter os guias, dependências e capacidades de backend correspondentes.

## Documentação

[Visão geral](../Overview/pt-BR/index.md) · [Guia do usuário](../User/pt-BR/index.md) · [Tutoriais](../Tutorials/pt-BR/index.md) · [Exemplos](../../../VeroScript/Resources/Scripts/examples/README.md) · [Guia do desenvolvedor](../Developer/pt-BR/index.md) · [Índice da documentação](../README.md) · [Notas de versão](../Releases/pt-BR/index.md) · [VeroScript 0.8.1](../Releases/pt-BR/0.8.1.md)

## Repositório

O runtime, as ferramentas, os serviços opcionais e as integrações de linguagem/plataforma/editor são mantidos juntos. Cada módulo usado de forma independente possui um README no código-fonte; guias detalhados são mantidos pelo módulo proprietário em `Resources/Docs`.

[Estrutura do código-fonte](../source-layout.md) · [Padrões de contribuição](../Standards/pt-BR/README.md) · [Manutenção de versões](../../../VeroScriptInstaller/Resources/Docs/Developer/pt-BR/release-validation.md#release-source-preparation)

## Abordagem de desenvolvimento

A grande maioria do código deste projeto foi desenvolvida com assistência de IA. O mantenedor é responsável pela manutenção do projeto, tratamento de issues e decisões de lançamento.

O VeroScript também tem como objetivo ser uma linguagem de script adequada para autoria assistida por IA e iteração rápida, incentivando a experimentação com vibe coding.

## Licença

O código próprio do VeroScript é disponibilizado sob a [Licença MIT](../../../LICENSE). Uso comercial,
modificação e redistribuição são permitidos. Cópias ou porções substanciais
do software, incluindo distribuições binárias, devem manter o aviso de direitos autorais e
de licença. Código-fonte modificado não exige um rótulo separado de alteração.

Pacotes de lançamento contêm o aviso completo em `LICENSE`. Um aplicativo de arquivo único
pode incorporar o aviso e expô-lo por meio de uma visualização ou comando de licença;
um identificador SPDX ou um link da web por si só não substitui o aviso.

Componentes de terceiros mantêm suas próprias licenças. Consulte os
[avisos de terceiros](../../Licenses/README.md).
