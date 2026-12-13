# Recursos de localização e implantação

Esta página destina-se a mantenedores de catálogos e autores de build/pacotes. Para seleção de idioma, catálogos personalizados e uso do SDK, consulte [Localização de diagnósticos](../../User/pt-BR/localization.md).

## Propriedade de código-fonte e implantação

Catálogos de código-fonte pertencem a cada módulo ou área sob `Resources/Localization/<culture>/`. Apenas mensagens usadas por várias ferramentas Python pertencem à área compartilhada de Python. Builds e pacotes reúnem os catálogos exigidos por suas dependências no diretório `localization/` implantado. Pacotes de Runtime/Core SDK incluem dependências de CLI, Tooling, LSP, DAP e Interop; WebAssembly inclui catálogos do núcleo e de embarque C++; pacotes Python incluem catálogos do núcleo, C++, Interop e ferramentas Python. Catálogos de UI de IDE e instalador permanecem separados.

```text
VeroScript/Resources/Localization/<culture>/
  language.json, runtime.json, shared.json, host-binding.json, memory.json, i18n.json
Extensions/Language/Cpp/VeroScriptCpp/Resources/Localization/<culture>/embedding.json
VeroScriptInterop/Resources/Localization/<culture>/interop.json
VeroScriptTooling/Resources/Localization/<culture>/
  tooling.json, lsp.json, dap.json
Extensions/Language/Python/Resources/Localization/<culture>/python-tools.json
Extensions/Language/Python/VeroScriptPythonFrontend/Resources/Localization/<culture>/python-frontend.json
Extensions/Language/Python/VeroScriptPythonBindGen/Resources/Localization/<culture>/python-bindgen.json
Extensions/Language/Python/VeroScriptPythonTranspiler/Resources/Localization/<culture>/python-transpiler.json
Extensions/Language/Python/VeroScriptPythonAot/Resources/Localization/<culture>/python-aot.json
VeroScriptInstaller/App/Resources/Localization/<culture>/
```

Ao executar diretamente de um checkout de código-fonte, o núcleo descobre seus próprios catálogos e cada módulo de SDK ou de ferramentas adiciona seu próprio diretório `Resources/Localization`. Catálogos carregados explicitamente e implantados permanecem autoritativos; recursos de código-fonte não aumentam uma substituição carregada com sucesso.

## Descoberta de código-fonte

`VERO_LOCALIZATION_DIR` seleciona uma raiz de localização completa. Se não estiver definida ou não puder ser carregada, o núcleo tenta os seguintes locais em ordem e para na primeira árvore válida:

1. `localization` ao lado do executável, depois `../assets/localization` relativo ao diretório do executável;
2. até oito ancestrais do diretório do executável: o `localization` de cada ancestral e, em seguida, os catálogos do núcleo de um módulo de código-fonte descoberto nesse ancestral ou entre seus filhos imediatos de repositório;
3. `localization` no diretório de trabalho atual;
4. descoberta de módulo de código-fonte no diretório atual, seu pai e seu avô; um módulo descoberto contribui com `VeroScript/Resources/Localization`.

A descoberta de código-fonte aceita um módulo contendo `VeroScript/Public/VeroScriptVersion.h`, ou um repositório contendo `CMakeLists.txt` com exatamente um filho imediato desse tipo. O diretório externo pode ser renomeado; um módulo de código-fonte ausente ou ambíguo é ignorado. `InitializeModuleFromEnvironment` adiciona uma árvore `Resources/Localization` relativa ao módulo somente após a inicialização ter selecionado catálogos de código-fonte. Árvores explícitas ou implantadas carregadas com sucesso mantêm seu próprio conjunto de recursos.

## Verificações de lançamento

- Toda distribuição deve incluir um diretório `en-US` completo e válido;
- todo idioma adicional exigido por um lançamento deve ser copiado, incorporado ou empacotado com o host de destino;
- caminhos de cultura traduzidos e IDs de mensagem devem ser subconjuntos da linha de base em inglês;
- não use o antigo layout com domínio primeiro `en.json`/`zh-CN.json`; o formato atual é `<culture>/<component>.json`;
- IDs de diagnóstico são mais estáveis que texto de exibição, portanto hosts, LSP e DAP devem usar `MessageId` para lógica;
- após o empacotamento, verifique o conjunto de idiomas disponíveis, o fallback para inglês em chaves ausentes e a substituição de placeholders de diagnóstico.


## Recursos móveis e localização

O inventário compartilhado de catálogos móveis, caminhos de implantação e procedimento de carregamento explícito são mantidos em [Mobile](../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/Developer/pt-BR/index.md#mobile-localization).

A propriedade de buffers de tradução, erros e manutenção de exportação são especificados em [Interop](../../../../../VeroScriptInterop/Resources/Docs/Developer/pt-BR/abi-and-lifetime.md#localization-abi).

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/localization-and-resources.md) · [de-DE](../de-DE/localization-and-resources.md) · [es-ES](../es-ES/localization-and-resources.md) · [fr-FR](../fr-FR/localization-and-resources.md) · [it-IT](../it-IT/localization-and-resources.md) · [ja-JP](../ja-JP/localization-and-resources.md) · [ko-KR](../ko-KR/localization-and-resources.md) · [pt-BR](localization-and-resources.md) · [ru-RU](../ru-RU/localization-and-resources.md) · [zh-CN](../zh-CN/localization-and-resources.md) · [zh-TW](../zh-TW/localization-and-resources.md)
