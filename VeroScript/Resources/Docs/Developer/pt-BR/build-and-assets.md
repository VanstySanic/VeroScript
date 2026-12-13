# Build e assets de runtime do núcleo

[Backends de VM substituíveis](vm-backends.md)

## Alvo de build

Consulte [Backends de VM substituíveis](vm-backends.md#vm-provider-assembly).

## Dependência de assets

O alvo depende de `VeroScriptRuntimeAssets`. Ele prepara catálogos com o perfil compartilhado de implantação `Resources/Tools/CMake/VeroScriptLocalization.cmake`, remove arquivos JSON de catálogo obsoletos, copia catálogos alterados e copia arquivos da biblioteca padrão para o diretório de saída de runtime. A dependência explícita também se aplica a alvos de teste individuais para que seus recursos de catálogo reflitam o código-fonte atual.

O carregador de locale aceita `VERO_LOCALIZATION_DIR` e, em seguida, pesquisa raízes implantadas e de checkout de código-fonte; consulte [Localização de diagnósticos](localization-and-resources.md) para a ordem exata. Uma árvore válida exige uma linha de base `en-US`, diretórios de cultura BCP 47 canônicos qualificados e IDs de mensagem únicos. Arquivos e chaves traduzidos podem ser subconjuntos do inglês e fazer fallback para essa linha de base. Módulos e raízes da biblioteca padrão podem mesclar catálogos válidos sem sobrescrever IDs existentes. Os idiomas disponíveis são descobertos a partir dos catálogos carregados.

## Compatibilidade

O comportamento público de bytecode, pacotes, diagnósticos, vinculação de host e locale independe de o `asmjit` estar habilitado. Folhas nativas específicas de arquitetura devem ser descritas como capacidades de execução, não como uma nova versão de linguagem ou bytecode.

## Infraestrutura de build e extensão de catálogos de código-fonte

O repositório independente detém os auxiliares em `Resources/Tools/CMake`; use esses caminhos diretamente a partir da raiz do repositório, sem um prefixo `Script/`. `InitializeModuleFromEnvironment` é declarado na API pública de locale e usa um caminho relativo ao módulo de código-fonte descoberto, por exemplo `VeroScriptTooling` ou `Extensions/Language/Cpp/VeroScriptCpp`. Ele mescla sem sobrescrever IDs existentes somente quando o núcleo selecionou catálogos de código-fonte. Uma substituição explícita de catálogo limpa esse estado de descoberta de código-fonte. `VeroScriptLocaleSourceTests` verifica a descoberta de módulo renomeado e a extensão de catálogo de módulo.

- [Recursos de localização e implantação](localization-and-resources.md)

<a id="source-core-sdk-selection"></a>

## Seleção do Core SDK para compilações de código-fonte de adaptadores

Json e a família Network usam `vs_select_source_core` para vinculações de script. O auxiliar também atende às integrações com o Core em Image, Font, Stb, FontBackend, Gui e RmlUi. Sem um requisito explícito, o auxiliar usa a versão nativa declarada em `VeroScriptVersion.h` como mínimo. Ele verifica primeiro um alvo Core existente. Se o build não tiver um alvo Core, ele procura um SDK instalado usando a versão nativa registrada por esse SDK.

Para compilações a partir do código-fonte das vinculações Json, Network, Http, WebSocket, P2P, Boost, Curl e DataChannel, um `VEROSCRIPT_<MODULE>_CORE_REQUIREMENT` não definido ou vazio exige exatamente a versão nativa do Core de `VeroScriptVersion.h` (`0.7.1` neste código-fonte). Para uma compilação de desenvolvimento separada, use o nome do módulo em maiúsculas, como `VEROSCRIPT_JSON_CORE_REQUIREMENT`, para definir uma versão exata (`0.7.1`), um mínimo (`>=0.7.1`) ou um intervalo (`>=0.7.1 <0.8.0`). O limite superior é exclusivo. Limpe o valor em cache ou defina-o como uma string vazia para restaurar o padrão exato. O alvo Core selecionado deve fornecer seu contrato nativo e identidades de implementação.

Exportações de Bindings instaladas fixam a versão de produto do Core SDK selecionado. As exportações de Json e da família Network também verificam a identidade de implementação do Core. O scripting de GUI também usa o C++ Runtime SDK compilado com esse Core e registra a própria versão de produto do SDK C++. A reutilização em tempo de execução de um pacote dinâmico compatível é verificada separadamente em relação ao seu `requires.core`, ABI de destino e dependências. Módulos instaláveis oficiais usam a versão exata do Core de lançamento em `requires.core` e fixam a compilação correspondente do Core em `target.coreBuild`.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/build-and-assets.md) · [de-DE](../de-DE/build-and-assets.md) · [es-ES](../es-ES/build-and-assets.md) · [fr-FR](../fr-FR/build-and-assets.md) · [it-IT](../it-IT/build-and-assets.md) · [ja-JP](../ja-JP/build-and-assets.md) · [ko-KR](../ko-KR/build-and-assets.md) · [pt-BR](build-and-assets.md) · [ru-RU](../ru-RU/build-and-assets.md) · [zh-CN](../zh-CN/build-and-assets.md) · [zh-TW](../zh-TW/build-and-assets.md)
