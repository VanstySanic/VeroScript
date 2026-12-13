# Recursos de localización y despliegue

Esta página está dirigida a mantenedores de catálogos y autores de compilaciones y paquetes. Para la selección de idioma, catálogos personalizados y uso del SDK, consulte [Localización de diagnósticos](../../User/es-ES/localization.md).

## Propiedad del código fuente y despliegue

Los catálogos fuente pertenecen a cada módulo o área bajo `Resources/Localization/<culture>/`. Solo los mensajes utilizados por varias herramientas de Python pertenecen al área compartida de Python. Las compilaciones y paquetes ensamblan los catálogos requeridos por sus dependencias en el directorio desplegado `localization/`. Los paquetes de Runtime y Core SDK incluyen dependencias de CLI, Tooling, LSP, DAP e Interop; WebAssembly incluye los catálogos del núcleo y de integración C++; los paquetes de Python incluyen los catálogos del núcleo, C++, Interop y herramientas de Python. Los catálogos de interfaz de usuario del IDE y del instalador permanecen separados.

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

Cuando se ejecuta directamente desde una copia de trabajo del código fuente, el núcleo descubre sus propios catálogos y cada módulo de SDK o herramientas añade su propio directorio `Resources/Localization`. Los catálogos cargados explícitamente y los desplegados siguen teniendo autoridad; los recursos fuente no amplían una sustitución cargada correctamente.

## Descubrimiento en código fuente

`VERO_LOCALIZATION_DIR` selecciona una raíz de localización completa. Si no está definida o no puede cargarse, el núcleo prueba las siguientes ubicaciones en orden y se detiene en el primer árbol válido:

1. `localization` junto al ejecutable, luego `../assets/localization` respecto al directorio del ejecutable;
2. hasta ocho directorios ancestros del ejecutable: el directorio `localization` de cada ancestro y después los catálogos del núcleo de un módulo fuente descubierto en ese ancestro o entre sus hijos inmediatos del repositorio;
3. `localization` en el directorio de trabajo actual;
4. descubrimiento de módulo fuente en el directorio actual, su padre y su abuelo; un módulo descubierto aporta `VeroScript/Resources/Localization`.

El descubrimiento en código fuente acepta un módulo que contenga `VeroScript/Public/VeroScriptVersion.h`, o un repositorio que contenga `CMakeLists.txt` con exactamente un hijo inmediato de ese tipo. El directorio externo puede renombrarse; un módulo fuente ausente o ambiguo se ignora. `InitializeModuleFromEnvironment` añade un árbol `Resources/Localization` relativo al módulo únicamente después de que la inicialización haya seleccionado catálogos de origen. Los árboles explícitos o desplegados cargados correctamente conservan su propio conjunto de recursos.

## Comprobaciones de lanzamiento

- Toda distribución debe incluir un directorio `en-US` completo y válido;
- cada idioma adicional requerido por un lanzamiento debe copiarse, incrustarse o empaquetarse con el host de destino;
- las rutas de culturas traducidas y los identificadores de mensaje deben ser subconjuntos de la línea base en inglés;
- no utilice el antiguo diseño por dominio primero `en.json`/`zh-CN.json`; el formato actual es `<culture>/<component>.json`;
- los identificadores de diagnóstico son más estables que el texto mostrado, por lo que los hosts, LSP y DAP deben usar `MessageId` para su lógica;
- tras el empaquetado, verifique el conjunto de idiomas disponibles, el respaldo al inglés para claves ausentes y la sustitución de marcadores de posición en los diagnósticos.


## Recursos y localización móviles

El inventario compartido de catálogos móviles, las rutas de despliegue y el procedimiento de carga explícita se mantienen en [Móvil](../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/Developer/es-ES/index.md#mobile-localization).

La propiedad de los búferes de traducción, los errores y el mantenimiento de exportaciones se especifican en [Interop](../../../../../VeroScriptInterop/Resources/Docs/Developer/es-ES/abi-and-lifetime.md#localization-abi).

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/localization-and-resources.md) · [de-DE](../de-DE/localization-and-resources.md) · [es-ES](localization-and-resources.md) · [fr-FR](../fr-FR/localization-and-resources.md) · [it-IT](../it-IT/localization-and-resources.md) · [ja-JP](../ja-JP/localization-and-resources.md) · [ko-KR](../ko-KR/localization-and-resources.md) · [pt-BR](../pt-BR/localization-and-resources.md) · [ru-RU](../ru-RU/localization-and-resources.md) · [zh-CN](../zh-CN/localization-and-resources.md) · [zh-TW](../zh-TW/localization-and-resources.md)
