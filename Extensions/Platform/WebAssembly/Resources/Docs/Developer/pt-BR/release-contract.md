# ABI, artefatos e contrato de lançamento WebAssembly

## Três superfícies públicas

`VeroScriptWebAssembly.h` é a fachada C++, `VeroScriptWebAssemblyC.h` é a C ABI WebAssembly, e o wrapper e declarações TypeScript formam o SDK para navegador. Mantenha campos de resultado comuns, nomes de backend, tags de idioma e comportamento de entrada consistentes entre essas superfícies. A ABI nativa Interop separada não define a ABI WebAssembly.

## Nomes e compatibilidade

Use o módulo e alvo CMake `VeroScriptWebAssembly`, o namespace C++ `VeroScript::WebAssembly` e o ponto de entrada TypeScript `veroscript-webassembly.ts`. O arquivo do SDK é `VeroScriptWebAssemblySDK`; o instalador é `VeroScriptWebAssemblyInstaller`. Preserve os nomes da C ABI `vero_web_*`, `VeroWeb*` e `VERO_WEB_*` na versão de ABI `0.1.1`. O perfil de instalador `web`, o componente `web-sdk` e o ID de produto `dev.veroscript.web` identificam registros de instalação existentes.

## Artefatos e verificação de lançamento

Publique o conjunto completo de oito arquivos: pares `.mjs`/`.wasm` interativo e rápido, wrapper `.ts`/`.d.ts` e ambas as declarações `.d.mts` de motor. Arquivos da biblioteca padrão e de localização são incorporados no sistema de arquivos virtual. Faça verificação de tipos das vinculações e declarações, audite o inventário completo e exercite o SDK gerado em Chromium headless, incluindo entrada interativa, Web Workers e encerramento de Worker. A auditoria de artefatos impõe orçamentos de download em Release de 17 MiB para Wasm interativo e 11 MiB + 64 KiB para Wasm rápido. Esses são limites de lançamento, não limites de ABI; passar apenas em uma verificação de código-fonte não comprova aceitação no navegador.

A linha de base atual inclui tipos numéricos exatos e escopos de tipos aninhados, locais e genéricos.

O produto Web monta estaticamente `VeroScriptBytecodeVm`. Verificações de código-fonte, extensões de compilador, execuções diretas e programas reutilizáveis usam esse interpretador explicitamente selecionado.

Ambos os motores Wasm suportam capturas inicializadas, closures `mutable` e variáveis locais `static` por meio do Core. Capturas por valor são somente leitura por padrão; valores de função copiados compartilham seu ambiente, enquanto uma nova avaliação de lambda cria um novo ambiente. Variáveis estáticas locais inicializam no primeiro uso e tentam novamente após falha de inicialização. Cada execução de programa começa do zero, incluindo suas variáveis estáticas locais; isso também se aplica a execuções interativas. A ABI Web e a API TypeScript permanecem inalteradas.

## ABI e localização

Versão semântica do runtime, versão da ABI WebAssembly, versão do bytecode, sinalizadores de capacidade e idioma selecionado são valores separados. Descubra as tags de catálogo BCP 47 disponíveis em tempo de execução. Não traduza identificadores de API, campos de protocolo, IDs de diagnóstico ou versões, e não derive comportamento de uma contagem fixa de idiomas.

## Recursos de programa e entrada

Mantenha exportações da C ABI, declarações TypeScript e detecção de capacidades em concordância. O suporte a compilar uma vez exige exportações de compilação, execução e destruição; a execução interativa de programas exige adicionalmente a exportação interativa Asyncify. Uma exportação aditiva ausente significa que a capacidade está indisponível; nunca fabrique um handle de programa.

Arrays de contexto de código-fonte contêm quantidades correspondentes de caminhos e códigos-fonte UTF-8, emprestados apenas durante a chamada. Handles de programa pertencem ao runtime criador e não podem ser movidos entre instâncias de runtime. O JSON de resultado transporta diagnósticos, saída, política de backend solicitada, tempos e contadores JIT. A verificação de lançamento deve cobrir reutilização de handles, estado novo por execução, destruição, suspensão interativa e seleção de idioma.

<a id="web-execution-policy"></a>

Os módulos publicados não selecionam backend JIT. `vm` interpreta bytecode; `mixed` continua sendo o padrão e também executa pela VM. `jit` retorna o diagnóstico estruturado `diag.jit_execution_requires_an_explicitly_selected_backend_file_directory_or_factory` antes de executar inicializadores de aplicação ou `main`, ou solicitar entrada. Camadas de execução JIT nativas pertencem a `Modules/Execution/VeroScriptAsmJit`; módulos Web não incluem nem carregam dinamicamente esse backend JIT. Chamadores existentes que usavam `jit` devem selecionar `vm` ou `mixed`. Os nomes de política e IDs da C ABI permanecem estáveis; `result.backend` registra a política solicitada e todos os contadores JIT são zero.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/release-contract.md) · [de-DE](../de-DE/release-contract.md) · [es-ES](../es-ES/release-contract.md) · [fr-FR](../fr-FR/release-contract.md) · [it-IT](../it-IT/release-contract.md) · [ja-JP](../ja-JP/release-contract.md) · [ko-KR](../ko-KR/release-contract.md) · [pt-BR](release-contract.md) · [ru-RU](../ru-RU/release-contract.md) · [zh-CN](../zh-CN/release-contract.md) · [zh-TW](../zh-TW/release-contract.md)
