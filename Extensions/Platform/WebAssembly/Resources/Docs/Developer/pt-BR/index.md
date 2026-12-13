# Documentação técnica do VeroScript WebAssembly

Este diretório documenta o SDK WebAssembly sem interface gráfica. Ele é vinculado a
`VeroScriptWebAssembly.h`, `VeroScriptWebAssemblyC.h`, às vinculações TypeScript, à compilação
Emscripten e aos testes de navegador. Não documenta um editor, aplicação HTML, framework CSS
ou produto de frontend.

## Superfícies públicas

O módulo WebAssembly possui três superfícies relacionadas:

- A API C++ `VeroScript::WebAssembly::FRuntime` é o wrapper voltado à implementação.
- A C ABI WebAssembly expõe handles opacos de runtime, estruturas de resultado, entradas de
  arquivos virtuais, seleção de idioma, descoberta de catálogos disponíveis e operações de execução.
- O módulo TypeScript e os arquivos de declaração gerados são a superfície do SDK voltada ao
  navegador e devem permanecer em paridade com os contratos C e C++.

O runtime WebAssembly depende do core da linguagem, da API de host C++ e dos recursos
compartilhados de biblioteca padrão e localização. Ele não deve introduzir um segundo
contrato de versão de linguagem ou bytecode.

## Políticas de execução

Consulte [ABI, artefatos e contrato de lançamento WebAssembly — Recursos de programa e entrada](release-contract.md#web-execution-policy).

A linha de base publicada não anuncia threads worker em nível de script. Um
script ilimitado é interrompido encerrando seu Web Worker proprietário. A entrada
interativa suspende o runtime enquanto o provedor aguarda entrada; apenas uma
execução interativa pode estar ativa em um módulo Wasm.

## Regras de artefatos e vinculações

A biblioteca padrão e os catálogos de localização são incorporados no sistema de arquivos
virtual gerado. O conjunto de artefatos de lançamento, as declarações geradas e as
verificações de paridade de vinculações formam um único contrato. Uma alteração em `VeroScriptWebAssemblyC.h`,
nas vinculações TypeScript, nos campos de resultado, nomes de backend, tags de idioma ou nomes de
arquivos gerados exige atualizar juntos os testes de paridade e de navegador.

A seleção de idioma usa tags BCP 47 canônicas descobertas a partir dos catálogos
incorporados. A implementação não deve fixar no código o número de idiomas
suportados. Chaves de catálogo, identificadores de API, nomes de backend, diagnósticos e
valores de versão nunca são traduzidos.

## Detalhes da API de runtime

`createVeroScriptRuntime()` cria o runtime com suporte a Asyncify para entrada
interativa, enquanto `createFastVeroScriptRuntime()` é a fábrica preferida de baixa latência
quando toda a entrada é fornecida antecipadamente. `runSource` é síncrono após a
criação do módulo; `runSourceInteractive` retorna uma promise e mantém o estado da VM/script
suspenso enquanto o provedor aguarda entrada. Apenas uma execução interativa pode
estar ativa em um módulo Wasm. Exceções do provedor rejeitam a promise após o
runtime sair com segurança da espera por entrada.

`runSource` aceita um rótulo de arquivo, sobreposições opcionais de código-fonte, entrada padrão,
argumentos de script e um backend selecionado. Os pontos de entrada `void main(string[]
args)` e `int main(string[] args)` são suportados; um resultado inteiro diferente de zero
continua sendo uma execução bem-sucedida e é retornado como `exitCode`. Entrada com NUL
embutido é rejeitada. `spawn` não faz parte da linha de base publicada para navegadores, portanto
uma tentativa de worker de script relata o diagnóstico estruturado de falha em vez de travar o
módulo Wasm.

Quando o artefato anuncia `supportsCompiledPrograms`, `compileSource` analisa
e compila um grafo de código-fonte uma vez e retorna um `VeroScriptProgram` de propriedade do chamador.
Chamadas repetidas a `run` usam estado de execução novo enquanto reutilizam o programa
compilado; `runInteractive` está disponível apenas no artefato com suporte a Asyncify.
Programas devem ser descartados antes do seu runtime, e o descarte do runtime libera
quaisquer handles de programa restantes. O suporte a programas compilados é uma capacidade do
artefato, não uma nova versão de bytecode ou linguagem.

## Páginas detalhadas

- [Runtime e vinculações WebAssembly](runtime-and-bindings.md)
- [ABI, artefatos e contrato de lançamento WebAssembly](release-contract.md)
- [Contrato de compilação e artefatos WebAssembly](build-and-artifacts.md)

## Handles de runtime e programa da C ABI

O handle de runtime da C ABI é controlado por um chamador por vez. O ponteiro
retornado por uma chamada que produz resultado pertence ao runtime até a próxima
operação que substitui esse resultado ou até a destruição do runtime. Durante uma
espera de entrada Asyncify, getters com estado e operações de texto ficam indisponíveis;
hosts devem tentar novamente após a conclusão da chamada interativa.

`vero_web_supports_threads` informa se o artefato foi compilado com
concorrência de scripts baseada em pthread. O artefato padrão de navegador usa, em vez disso,
Web Workers independentes para programas concorrentes. Essa capacidade é separada
dos sinalizadores `supportsInteractiveInput` e `supportsCompiledPrograms` do SDK.

Os pontos de entrada de contexto aceitam pares emprestados de caminho/código-fonte de arquivo virtual. O
ponto de entrada de compilação cria um handle de programa pertencente ao runtime; `run_program` e
`run_program_interactive` reutilizam seu módulo compilado com estado de execução novo.
`vero_web_destroy_program` libera esse handle e deve ser chamado antes de descartar um
runtime proprietário de programa quando a limpeza determinística for necessária.

## Fonte da verdade

Use os cabeçalhos públicos WebAssembly, `Bindings/`, a implementação nativa WebAssembly, os
scripts de build Emscripten, a auditoria de artefatos, as verificações de paridade de declarações,
os testes smoke e os testes de navegador como fonte da verdade. Este documento deve mudar com qualquer
alteração na ABI WebAssembly, nos artefatos gerados, na política de execução, no provedor de entrada,
no cancelamento ou no empacotamento de recursos.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
