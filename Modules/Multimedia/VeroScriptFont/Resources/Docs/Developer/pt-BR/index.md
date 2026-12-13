# Manutenção do VeroScriptFont

## Propriedade do código-fonte e verificação

Este módulo é responsável pelos contratos de fonte, modelagem e layout de texto. Sua superfície pública é declarada em [`Public/VeroScriptFontLayout.h`](../../../../Public/VeroScriptFontLayout.h); suas entradas específicas do módulo estão em [`Resources/Tests`](../../../Tests).

Limites compartilhados de provedores, requisitos de recompilação, verificação e tratamento de recursos legais são mantidos em [Manutenção de Multimídia](../../../../../../../Resources/Docs/Developer/pt-BR/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Usuário](../../User/pt-BR/index.md)
- [Padrões](../../../../../../../Resources/Docs/Standards/pt-BR/GENERAL.md)

<a id="font-layout-maintenance"></a>

Layouts imutáveis retêm seu texto e o serviço selecionado. Seu cache sincronizado de trechos de linha mantém no máximo quatro análises imutáveis; fragmentos estilizados selecionam trechos lógicos que se intersectam. Ignore a validação UTF-8 somente quando um layout validado for proprietário do buffer e do comprimento exatos. Preserve a validação de intervalo de cluster e a ordem de glifos na modelagem de fallback. `VeroScriptFontContractTests` e `VeroScriptFontLayoutContractTests` usam mocks sem um provedor concreto; corpus de backend e testes de script pertencem ao FontBackend. Ligações devem selecionar uma VM explicitamente em vez de depender de cabeçalhos de teste privados do Core.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
