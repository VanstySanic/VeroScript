# FontBackend

## Usar o serviço

`FontBackend::CreateFontService()` fornece `font/font-backend`. O FreeType carrega fontes, métricas e glifos A8/coloridos; o HarfBuzz modela formas contextuais, ligaduras, escrita, idioma e direção. Cada face é proprietária de seus bytes e sincroniza mutações. Os objetos públicos do serviço não expõem tipos de FreeType/HarfBuzz.

Use as fábricas nativas ou a API de script de Font registrada com o backend `font-backend` em um host compatível. O provedor mantém uma concessão de módulo por meio das faces retidas. Instale Font e FontBackend, além do provedor opcional e dos componentes Bindings de Font quando necessário. A fonte padrão e sua licença separada pertencem a Font. A análise bidirecional de parágrafo pertence a `FTextLayout`; o suporte à modelagem também depende das fontes selecionadas.

## SDK e integração

```cmake
find_package(VeroScriptFontBackend 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::FontBackend)
```

O SDK nativo pode ser usado sem o Core. Ligações de script e provedores nativos são opcionais e devem corresponder à compilação real do Core, à sua ABI pública e ao conjunto de ferramentas; apenas a correspondência da versão do produto não é suficiente. Instale as dependências nativas, bem como quaisquer componentes Bindings solicitados.

- [Image](../../../../../../VeroScriptImage/Resources/Docs/User/pt-BR/index.md) · [Font](../../../../../../VeroScriptFont/Resources/Docs/User/pt-BR/index.md)
- [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/pt-BR/index.md)

FontBackend é responsável por FreeType, HarfBuzz e SheenBidi, incluindo a implementação de análise de parágrafos e os avisos originais. As fábricas nativas CreateFontService() e CreateTextLayoutService() fornecem serviços separados de fonte e de layout de texto; ambos são registrados sob o backend font-backend quando o provedor nativo opcional é compilado.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
