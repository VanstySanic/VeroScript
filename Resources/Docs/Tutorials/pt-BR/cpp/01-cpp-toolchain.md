# 18: Escolher e usar os módulos da cadeia de ferramentas C++

Este tutorial conclui um fluxo de trabalho de integração nativa. Você decidirá se precisa de incorporação, geração de vinculações, conversão de C++ para VeroScript ou AOT e, em seguida, executará a menor ferramenta que conclui a tarefa.

Pré-requisitos: ferramentas `veroscript`, Cpp BindGen e Transpiler correspondentes no caminho de pesquisa de executáveis, além de um diretório de trabalho gravável. Os caminhos abaixo descrevem suas entradas: prepare declarações suportadas em `Include/Types.hpp` e `Include/Api.hpp`, definições de código-fonte em `Source/Types.cpp` e `Source/Game.cpp` e um `script.vs` válido, ou substitua cada caminho pelos seus arquivos existentes. Os comandos são executados a partir desse diretório de trabalho. Os resultados esperados são um `bindings.json` mesclado com referências de API e um manifesto, módulos VeroScript gerados com mapas de código-fonte e `generated.cpp` para a etapa AOT; gerar esses arquivos não registra callbacks nativos de runtime no host.

## Passo 1: escolha a fronteira

Use a [documentação do SDK C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/index.md) como mapa de referência:

- use `VeroScriptCpp` quando um aplicativo C++ possui uma sessão ativa ou chama funções de script;
- use `VeroScriptCppBindGen` quando declarações C++ são a origem de um catálogo de vinculação;
- use `VeroScriptCppTranspiler` quando um subconjunto suportado de código-fonte C++ deve se tornar módulos VeroScript;
- use `VeroScriptCppAot` ou `veroscript aot` quando VeroScript deve se tornar código-fonte C++17 para um build nativo.

Essas ferramentas têm direções diferentes. O BindGen descreve uma API nativa, o Transpiler converte comportamento de código-fonte e o AOT converte VeroScript para compilação nativa. Não use um como substituto do outro.

## Passo 2: gere um catálogo de vinculação

Comece pelas declarações C++ que fazem parte da interface do host:

```powershell
VeroScriptCppBindGen Include/Types.hpp Include/Api.hpp `
  --catalog build/bindings.json `
  --api-reference-dir build/api `
  --manifest build/bindings.manifest.json
```

Abra o catálogo e uma referência de API. Prepare `script.vs` para chamar uma função declarada no catálogo, depois valide o catálogo e verifique o script. O host precisa registrar os callbacks nativos correspondentes antes de executar o script.

```powershell
veroscript bindings validate build/bindings.json
veroscript --check --binding-catalog build/bindings.json script.vs
```

Se o BindGen relatar uma declaração não suportada, mantenha a fronteira explícita: adapte a API C++ ou registre um wrapper deliberado voltado ao host. Não enfraqueça o catálogo para fazer com que um ponteiro ou regra de propriedade não suportada pareça válida.

## Passo 3: converta um subconjunto suportado de código-fonte C++

Quando o próprio código-fonte deve se tornar VeroScript, execute o Transpiler e solicite um mapa de código-fonte:

```powershell
VeroScriptCppTranspiler Source/Types.cpp `
  -o build/Types.vs `
  --source-map build/Types.vs.map.json
```

Para vários arquivos, use o modo de projeto para que as declarações sejam analisadas e mescladas antes de confirmar a saída:

```powershell
VeroScriptCppTranspiler Source/Types.cpp Source/Game.cpp `
  --output-dir build/generated `
  --manifest build/generated/transpile.manifest.json
```

Abra o arquivo `.vs` gerado, execute `veroscript --check` e inspecione o mapa de código-fonte antes de integrá-lo a um workspace. A saída de projeto não é um linker; colisões de vinculação interna e semânticas não suportadas de propriedade, ponteiro, exceção, template ou armazenamento continuam sendo erros.

## Passo 4: gere código-fonte nativo a partir do VeroScript

Copie o exemplo autônomo [hello.vs](../../../../../VeroScript/Resources/Scripts/examples/hello.vs) para o diretório de trabalho como `aot_input.vs` para esta etapa.

```powershell
veroscript aot aot_input.vs -o build/generated.cpp
```

O resultado é código-fonte C++17, não um executável. Compile-o no projeto host de destino e verifique tempo de vida de callbacks, sincronização do host e vinculação de runtime. Para artefatos determinísticos de código-fonte em múltiplos arquivos, use a API programática `FCppAotSourceBundle` e mantenha juntos sua fonte de entrada, fragmentos gerados e manifesto.

Globais de nível superior e campos estáticos de classe gerados permanecem isolados por worker nativo. O AOT inicializa os acessadores globais de cada worker na ordem de declaração antes de `main`; não use globais geradas como mecanismo implícito de compartilhamento entre threads. Use channels ou estado sincronizado do host quando workers precisarem trocar dados.

Quando uma lambda membro usa seu receptor, o AOT preserva a semântica do tipo de origem: um receptor de classe permanece um objeto vivo retido, enquanto um receptor de struct é um snapshot de valor. Lambdas aninhadas preservam o receptor já capturado, e uma lambda sem captura não pode usar `this`. O AOT C++ também rejeita a captura de um receptor de classe a partir de um corpo de destrutor porque o receptor já está entrando em destruição.

## Exercícios

1. Gere um catálogo e compare uma entrada do catálogo com o registro no host.
2. Transpile duas entradas C++ em modo de projeto e inspecione os módulos gerados e mapas de código-fonte no manifesto.
3. Gere código-fonte AOT para um script que usa um channel e documente qual estado do host precisa ser sincronizado quando o código gerado executar em workers.

Em seguida, retorne a [Vinculações de host e integração de scripts](../advanced/12-host-bindings.md) para o fluxo passo a passo de sessão e catálogo. Use a [referência do SDK C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/index.md) quando precisar da fronteira completa da API.

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/cpp/01-cpp-toolchain.md) · [de-DE](../../de-DE/cpp/01-cpp-toolchain.md) · [es-ES](../../es-ES/cpp/01-cpp-toolchain.md) · [fr-FR](../../fr-FR/cpp/01-cpp-toolchain.md) · [it-IT](../../it-IT/cpp/01-cpp-toolchain.md) · [ja-JP](../../ja-JP/cpp/01-cpp-toolchain.md) · [ko-KR](../../ko-KR/cpp/01-cpp-toolchain.md) · [pt-BR](01-cpp-toolchain.md) · [ru-RU](../../ru-RU/cpp/01-cpp-toolchain.md) · [zh-CN](../../zh-CN/cpp/01-cpp-toolchain.md) · [zh-TW](../../zh-TW/cpp/01-cpp-toolchain.md)
