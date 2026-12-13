# Contrato de compilação e artefatos WebAssembly

## Ferramentas de compilação e verificação

Compile o motor com Emscripten e CMake. A versão verificada do Emscripten SDK é `4.0.23`.
A verificação exige Node.js 20 ou posterior com npm e um navegador Chromium. A versão verificada do Node.js é `24.19.0`.

## Módulos Emscripten

O alvo CMake WebAssembly vincula `VeroScriptWebAssembly` ao core e cria dois executáveis
a partir do ponto de entrada compartilhado do módulo: `veroscript-engine` com suporte a entrada
interativa e `veroscript-engine-fast` sem ele. Ambos incorporam `stdlib/` e
`localization/` no sistema de arquivos virtual.

Os módulos gerados exportam funções de alocação, consultas de versão da ABI WebAssembly e capacidade
de threads, criação/destruição, seleção de idioma, descoberta de catálogos,
execução/verificação de código-fonte, opções de código-fonte e pontos de entrada de contexto interativo. A
lista de exportações faz parte do contrato gerado do SDK.

## Geração de código-fonte do SDK

A compilação copia o código-fonte e as declarações TypeScript para o diretório de saída
WebAssembly. Cabeçalhos públicos nativos, declarações TypeScript geradas e testes de
paridade devem concordar. Um arquivo gerado não deve ser editado manualmente para ocultar uma divergência.

A partir da raiz do repositório, regenere as declarações com o aviso SPDX e indentação por Tab usando o comando abaixo. Em seguida, execute `npm --prefix Extensions/Platform/WebAssembly/VeroScriptWebAssembly run typecheck` para verificar a paridade.

```sh
npm --prefix Extensions/Platform/WebAssembly/VeroScriptWebAssembly run generate:declarations
```

## Verificações de lançamento

A auditoria de artefatos exige o conjunto completo de módulos interativo/rápido, declarações
geradas e código-fonte do SDK. Testes smoke no navegador exercitam execução headless,
entrada interativa, comportamento do event loop, execução em Web Worker e encerramento
de worker. Orçamentos de tamanho são limites de revisão de lançamento, não limites de ABI.

## Paridade de exportações e declarações

A lista de exportações gerada do Emscripten deve incluir a consulta de capacidade de threads,
consultas de idioma e catálogo, chamadas de opções/contexto de código-fonte, criação/execução/destruição
de programa compilado, execução interativa de programa e verificação de contexto. A vinculação TypeScript
deve detectar por recurso as exportações aditivas de programas compilados para que artefatos anteriores
a essa capacidade continuem utilizáveis sem inventar operações sem suporte.

Testes no navegador devem cobrir arrays emprestados de arquivos virtuais, reutilização e
limpeza de handles de programa, estado novo por execução de programa, entrada interativa enquanto
um programa está suspenso, descoberta e seleção de idioma, tempo de vida de ponteiros de resultado
e o ramo de capacidade de threads. Nenhuma dessas verificações altera o contrato de versão da
linguagem ou do bytecode.

## Área de trabalho de pilha interativa

O motor interativo aloca uma pilha de salvamento Asyncify de 1 MiB do heap Wasm quando a execução suspende e a libera após restaurar a execução. Isso suporta esperas de entrada dentro de chamadas aninhadas de métodos vinculados. Reentrada nativa profunda continua sujeita à pilha de chamadas do host. O motor rápido não possui área de trabalho Asyncify.

A pilha de salvamento é separada da pilha C/C++ de 16 MiB e retém quadros nativos quando métodos vinculados reentram na VM. As etapas de lançamento suspendem e restauram 32 chamadas aninhadas de métodos vinculados duas vezes na execução de código-fonte e de programa compilado com `vm` e `mixed`. Elas também verificam que o core rejeita 128 reentradas nativas aninhadas com `diag.call_stack_overflow` antes de solicitar entrada e, em seguida, executam novamente com sucesso o mesmo programa com aninhamento menor em Node e Chromium.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/build-and-artifacts.md) · [de-DE](../de-DE/build-and-artifacts.md) · [es-ES](../es-ES/build-and-artifacts.md) · [fr-FR](../fr-FR/build-and-artifacts.md) · [it-IT](../it-IT/build-and-artifacts.md) · [ja-JP](../ja-JP/build-and-artifacts.md) · [ko-KR](../ko-KR/build-and-artifacts.md) · [pt-BR](build-and-artifacts.md) · [ru-RU](../ru-RU/build-and-artifacts.md) · [zh-CN](../zh-CN/build-and-artifacts.md) · [zh-TW](../zh-TW/build-and-artifacts.md)
