# Enlaces, paquetes y compatibilidad de C#

## Modelo de enlaces del host

Las definiciones administradas representan funciones del host, tipos del host, miembros, operadores, anotaciones, valores de enumeración, documentación, parámetros de tipo y callbacks de protocolo. Los protocolos de tipos del host pueden incluir clonación, igualdad, cálculo de hash y fábricas de subclases. Las plantillas genéricas de tipos del host se instancian mediante el contrato de callbacks de Interop y deben conservar la identidad de tipo utilizada por el catálogo.

El catálogo generado es metadatos. Los callbacks de registro conectan objetos y funciones administrados en ejecución; un catálogo por sí solo no invoca un método de C#.

## Paquetes

Las opciones de compilación de paquetes incluyen el tipo de paquete, el nombre del paquete, la versión del paquete, los metadatos del host y la política de información de depuración. Un paquete se lee desde bytes, expone metadatos y bytes firmados canónicos, y se libera explícitamente. La carga consume el módulo compilado únicamente cuando la sesión acepta el paquete y su formato de tipo/entrada.

## Compatibilidad de la API

El contrato de API verificado constituye el límite de compatibilidad para los tipos públicos administrados, constructores, propiedades, valores de enumeración, firmas de callbacks y marcos de destino. Los cambios en el diseño nativo deben revisarse junto con `VeroScriptInterop.h`. Un cambio en el contenedor queda incompleto hasta que las pruebas administradas, el contrato de API pública, la verificación de paquetes y el consumidor de la ABI nativa sigan siendo coherentes.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/bindings-and-packages.md) · [de-DE](../de-DE/bindings-and-packages.md) · [es-ES](bindings-and-packages.md) · [fr-FR](../fr-FR/bindings-and-packages.md) · [it-IT](../it-IT/bindings-and-packages.md) · [ja-JP](../ja-JP/bindings-and-packages.md) · [ko-KR](../ko-KR/bindings-and-packages.md) · [pt-BR](../pt-BR/bindings-and-packages.md) · [ru-RU](../ru-RU/bindings-and-packages.md) · [zh-CN](../zh-CN/bindings-and-packages.md) · [zh-TW](../zh-TW/bindings-and-packages.md)
