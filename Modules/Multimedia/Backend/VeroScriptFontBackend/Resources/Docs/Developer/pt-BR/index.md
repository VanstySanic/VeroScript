# Manutenção do VeroScriptFontBackend

## Propriedade do código-fonte e verificação

Este módulo é responsável pelos provedores de modelagem de fontes, rasterização e análise de texto bidirecional. Sua superfície pública é declarada em [`Public/VeroScriptFontBackend.h`](../../../../Public/VeroScriptFontBackend.h); suas entradas específicas do módulo estão em [`Resources/Tests`](../../../Tests).

Limites compartilhados de provedores, requisitos de recompilação, verificação e tratamento de recursos legais são mantidos em [Manutenção de Multimídia](../../../../../../../../Resources/Docs/Developer/pt-BR/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Usuário](../../User/pt-BR/index.md)
- [Padrões](../../../../../../../../Resources/Docs/Standards/pt-BR/GENERAL.md)

<a id="native-provider-maintenance"></a>

O `VeroScriptFontBackendModule` opcional registra separadamente os serviços de fonte e de layout de texto. Hosts estáticos usam `veroscript_font_backend_query`; hosts de extensão dinâmica usam `veroscript_extension_query`. Valide cada serviço solicitado em relação ao contrato próprio de Font antes de fazer a conversão de tipo. Faces e objetos de análise retidos devem manter a concessão do provedor ativa independentemente do identificador de registro original. Mantenha as entradas de FreeType/HarfBuzz/SheenBidi, os avisos legais e a compilação do provedor nativo aqui; Font é responsável pelos contratos públicos, pela fonte padrão e pelos testes independentes de contrato com mock.

## Compilação e ciclo de vida do provedor

`VEROSCRIPT_BUILD_FONT_BACKEND` seleciona este módulo. `VEROSCRIPT_FONT_BACKEND_NATIVE_EXTENSION` compila seu provedor compatível com o Core; `VEROSCRIPT_FONT_BACKEND_STATIC_PROVIDER` seleciona seu ponto de entrada estático nomeado. Font é responsável pelas interfaces genéricas e nunca descobre um backend concreto. Mantenha as faces de FreeType/HarfBuzz e a análise de SheenBidi, entradas fixadas e recursos legais aqui. Fonte e layout de texto permanecem descritores de serviço independentes, mesmo quando seus IDs de backend coincidem.

Testes de regressão de script vinculam explicitamente a `VeroScriptBytecodeVm` correspondente e usam sua fábrica pública. Retenha faces, objetos de análise e snapshots de layout separadamente após liberar os identificadores de registro ao verificar concessões de módulo. Verifique compilações somente nativas e compatíveis com o Core, isolamento de dependências e consumidores de SDK realocados quando a execução for permitida; registre falhas reais e alvos ignorados.

[Contratos públicos de fonte/layout](../../../../../../VeroScriptFont/Resources/Docs/User/pt-BR/index.md) · [Manutenção do consumidor de GUI](../../../../../../VeroScriptGui/Resources/Docs/Developer/pt-BR/index.md#gui-text-layout-maintenance)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
