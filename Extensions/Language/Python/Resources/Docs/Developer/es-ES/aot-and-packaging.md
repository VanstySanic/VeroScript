# AOT y empaquetado de Python

## Emisor independiente

`VeroScriptPythonAot` emite un módulo Python legible que contiene su pequeño tiempo de ejecución de compatibilidad y no carga la VM de VeroScript, la biblioteca Interop ni la extensión de CPython. El contenedor de control puede localizar una CLI proporcionada por el usuario a partir de una ruta de ejecutable, una raíz de SDK, un directorio `bin`, variables de entorno o `PATH`.

Las llamadas del SDK con `FCodegenOptions` llevan las definiciones de anotaciones de `Bindings` al procesamiento, incluidas las políticas de nombres `CaseSensitive`. Los metadatos de solo anotaciones no agregan ninguna dependencia en tiempo de ejecución; las funciones y tipos del host en tiempo de ejecución no son compatibles.

## Contrato del paquete fuente

El modo paquete escribe `__main__.py`, `__init__.py`, `_veroscript_runtime.py`, `_veroscript_program.py` y `python-aot.manifest.json`. El grafo de importaciones completo se comprueba como un único programa. Los archivos se preparan antes de reemplazarlos, lo cual solo se permite en un directorio regular vacío o en uno que contenga un manifiesto de VeroScript estructuralmente válido sin contenido ajeno; los archivos `__pycache__` reconocidos del intérprete son contenido generado tolerado.

Se rechazan los enlaces simbólicos finales y los junctions de Windows. Durante la confirmación el directorio antiguo se aparta temporalmente, por lo que la ruta de salida puede estar brevemente ausente. Una confirmación fallida intenta restaurarlo.

## Contrato de distribución

El wheel y la distribución fuente incluyen la extensión nativa de la versión correspondiente, la biblioteca Interop, los archivos fuente Python, la información de tipos, la biblioteca estándar y los catálogos de configuración regional. `VeroScriptVersion.h`, los metadatos del paquete y la versión importada del tiempo de ejecución deben coincidir. La validación de la versión comprueba la matriz admitida de CPython y plataformas, la superficie de tipos del paquete instalado y la recompilación desde la distribución fuente.

El tiempo de ejecución independiente de Python asigna los casos de dominio y desbordamiento matemático a resultados de punto flotante de Core en lugar de dejar escapar `ValueError`/`OverflowError` de Python: los logaritmos de cero producen infinito negativo, el desbordamiento de potencias preserva el caso de signo entero impar y `floor`/`ceil`/`trunc` preservan el cero con signo. El texto NaN generado por Python y C# sigue la plataforma de destino, incluida la grafía de Darwin. Mantén estos detalles del emisor en las pruebas de regresión del backend; las comprobaciones públicas de resultados finitos pertenecen a [Matemáticas](../../../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/math.md#floating-results).

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/aot-and-packaging.md) · [de-DE](../de-DE/aot-and-packaging.md) · [es-ES](aot-and-packaging.md) · [fr-FR](../fr-FR/aot-and-packaging.md) · [it-IT](../it-IT/aot-and-packaging.md) · [ja-JP](../ja-JP/aot-and-packaging.md) · [ko-KR](../ko-KR/aot-and-packaging.md) · [pt-BR](../pt-BR/aot-and-packaging.md) · [ru-RU](../ru-RU/aot-and-packaging.md) · [zh-CN](../zh-CN/aot-and-packaging.md) · [zh-TW](../zh-TW/aot-and-packaging.md)
