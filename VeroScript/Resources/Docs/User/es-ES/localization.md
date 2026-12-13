# Localización de diagnósticos

Esta página cubre el idioma de los diagnósticos y la interfaz de usuario de las herramientas del host. Los catálogos cargados seleccionan el texto mostrado sin cambiar la semántica del script. El texto de la aplicación utiliza la API independiente [std::i18n](standard-library/i18n.md); cambiar el contexto de una aplicación no cambia el idioma de diagnóstico del proceso.

La selección de idioma se aplica a los diagnósticos representados en los catálogos cargados. La ayuda de la CLI y algunos mensajes de validación de argumentos permanecen actualmente en inglés; los mensajes ausentes de los catálogos conservan su texto original.

## Política de soporte

Los paquetes estándar incluyen los catálogos de diagnóstico publicados por el proyecto. Los idiomas disponibles para su aplicación dependen de los catálogos que cargue realmente; utilice `GetAvailableLanguageTags` (o la API del SDK correspondiente) para inspeccionarlos. Un directorio de cultura adicional válido puede proporcionar otro idioma. Incluya ese directorio con su aplicación o cargue explícitamente su raíz de catálogos.

Las aplicaciones deben usar etiquetas BCP 47 canónicas como `en-US`, `zh-CN` y `zh-TW`. El tiempo de ejecución también normaliza formas habituales del sistema operativo como `ja_JP.UTF-8`, etiquetas con `@modifier` y `C`/`POSIX`; la forma resuelta utiliza guiones, idioma en minúsculas, escritura con mayúscula inicial y subetiquetas alfabéticas de región en mayúsculas.

La normalización recorta los espacios en blanco circundantes y elimina los sufijos de codificación y modificadores antes de resolver `C`/`POSIX` a `en-US`; esto también cubre `C.UTF-8` y `POSIX.UTF-8@modifier`.

## Coincidencia y respaldo

La resolución de idioma procede del siguiente modo:

1. buscar una coincidencia exacta con una etiqueta canónica ya cargada;
2. eliminar repetidamente la última subetiqueta y probar etiquetas padre;
3. elegir un candidato determinista del mismo idioma principal;
4. si no existe ningún candidato, una API de selección explícita informa de fallo, mientras que la inicialización recurre a `en-US`.

Se conserva la escritura del chino: `zh-Hant-HK` puede coincidir con `zh-TW`, y `zh-Hans` puede coincidir con `zh-CN`. Una subetiqueta explícita `Hans` o `Hant` tiene prioridad sobre la inferencia por región; las subetiquetas de extensión y uso privado no seleccionan la escritura. Con los catálogos predeterminados, `zh-Hans-TW` coincide con `zh-CN` y `zh-Hant-CN` coincide con `zh-TW`. Una solicitud de chino simplificado o chino tradicional no se empareja silenciosamente con la escritura opuesta. Cuando falta un archivo traducido o una clave de mensaje, el tiempo de ejecución recurre al texto correspondiente en `en-US` siempre que la línea base en inglés contenga esa entrada.

Cuando `TrySetLanguageFromTag` tiene éxito, el idioma activo es la etiqueta canónica que realmente coincidió. Una selección fallida deja el idioma actual sin cambios. `GetAvailableLanguageTags` devuelve los idiomas cargados actualmente desde los catálogos.

Un diagnóstico ausente de la línea base en inglés conserva su texto original. Cargar un catálogo traducido no traduce la salida del script ni cadenas arbitrarias de la aplicación.

## Selección de idioma

La CLI utiliza `--lang`; la variable de entorno es `VERO_LANG`:

```powershell
veroscript --lang zh-CN --check script.vs
$env:VERO_LANG = "en-US"
veroscript --check script.vs
```

La CLI inicializa el entorno y los catálogos antes de analizar los argumentos de línea de comandos, por lo que `--lang` sobrescribe `VERO_LANG`. `VERO_LANG` sobrescribe el idioma del sistema operativo; si ninguno de los dos valores puede resolverse, la inicialización utiliza `en-US`. Un `--lang` explícitamente no compatible se informa como error de argumento.

Para una sesión del servidor de lenguaje gestionada por un editor, establezca la preferencia BCP 47 en `initialize.locale` antes de abrir documentos. `workspace/didChangeConfiguration` puede cambiar la configuración de análisis, pero la preferencia de idioma debe aplicarse en la siguiente inicialización para que todos los documentos abiertos comiencen con el mismo catálogo. `veroscript-lsp` utiliza los mismos catálogos `tooling.json` y del compilador que la CLI; los clientes deben usar identificadores de diagnóstico en lugar de mensajes traducidos para su lógica. Los diagnósticos de declaración del analizador sintáctico, incluidas las restricciones de `static class` y `static struct`, utilizan los mismos identificadores estables y la misma ruta de catálogo. Por lo tanto, la CLI y LSP seleccionan el mismo mensaje localizado para el mismo error de código fuente.

## Distribución de directorios

Una raíz de localización debe contener una línea base completa `en-US`. Todos los demás directorios inmediatos son directorios de cultura y su nombre debe ser una etiqueta BCP 47 canónica cualificada. Actualmente, VeroScript requiere un nombre de cultura cualificado con guion, por lo que un directorio simple como `zh`, `ja` o un nombre no canónico como `zh_cn` se rechaza.

La distribución predeterminada de catálogos es:

```text
localization/
  en-US/
    embedding.json
    host-binding.json
    interop.json
    i18n.json
    memory.json
    language.json
    runtime.json
    shared.json
    tooling.json
    lsp.json
    dap.json
  <culture>/
    embedding.json
    host-binding.json
    interop.json
    i18n.json
    memory.json
    language.json
    runtime.json
    shared.json
    tooling.json
    lsp.json
    dap.json
```

El árbol puede añadir más culturas o dividir los archivos JSON en subdirectorios manteniendo las mismas reglas:

```text
localization/
  en-US/
    runtime.json
    tooling/compiler.json
  <culture>/
    runtime.json
    tooling/compiler.json
```

El cargador descubre archivos `.json` de forma recursiva y los fusiona por ruta relativa. Para cada cultura traducida:

- cada archivo traducido debe tener la misma ruta bajo `en-US`;
- un archivo traducido no puede añadir un identificador de mensaje ausente de su equivalente en inglés;
- un archivo o clave traducida ausente utiliza el texto en inglés;
- los archivos dentro de una misma cultura no pueden definir identificadores de mensaje duplicados;
- un directorio de cultura no puede estar duplicado, vacío, ser no canónico ni carecer de cualificación.

Cada archivo JSON debe ser un objeto plano en UTF-8 cuyas claves y valores sean cadenas:

```json
{
	"diag.example": "Example message",
	"diag.with_argument": "Value: {0}"
}
```

El texto puede utilizar `{0}` hasta `{9}` para recibir argumentos de diagnóstico. El JSON debe ser un objeto completo sin claves duplicadas, secuencias de escape no válidas, UTF-8 no válido, contenido sobrante ni valores que no sean cadenas.

## Carga, sustitución y fusión

`VERO_LOCALIZATION_DIR` selecciona una raíz de localización completa. Establézcala antes de iniciar la herramienta o inicializar el SDK. Sin un árbol explícito válido, el tiempo de ejecución prueba los recursos empaquetados junto al ejecutable (`localization` y `../assets/localization`) antes que los recursos del directorio de trabajo. Para seleccionar sus propios catálogos de forma fiable, proporcione la variable de entorno o invoque `LoadCatalogDirectory` explícitamente. El descubrimiento automático se ejecuta únicamente mientras no se haya cargado ningún árbol de catálogos.

`LoadCatalogDirectory` valida y sustituye el árbol completo de catálogos de todo el proceso; si la carga falla, el árbol cargado previamente permanece activo. `MergeCatalogDirectory` requiere que su argumento sea un árbol de catálogos completo y válido, y luego fusiona cada cultura en el conjunto activo: los identificadores de mensaje existentes se conservan de forma predeterminada y solo se sustituyen cuando la sobrescritura está habilitada explícitamente. Ambas operaciones utilizan el estado de localización seguro para hilos de todo el proceso del núcleo.

Una raíz de biblioteca estándar, una raíz de paquete de biblioteca o un archivo hermano de módulo puede incluir un directorio `localization/`. El cargador de módulos fusiona estos árboles sin sobrescribir identificadores existentes, lo que permite que una biblioteca añada sus propios mensajes sin alterar inesperadamente el texto del host. Las superposiciones de código fuente conservan su ruta lógica de módulo, de modo que los catálogos hermanos siguen siendo detectables.

## Límites de los SDK

- Un host C++ utiliza directamente la API `VeroScript::Locale`; el estado de idioma y catálogos es de ámbito de proceso en el núcleo.
- Interop expone la misma política mediante `vs_interop_locale_set_language`, `vs_interop_locale_get_language`, `vs_interop_locale_get_available_languages`, `vs_interop_locale_load_catalog_directory` y `vs_interop_locale_merge_catalog_directory`.
- Una compilación WebAssembly/WASM incrusta el árbol `localization` completo del momento de compilación en su sistema de archivos virtual; `setLanguage` solo puede seleccionar culturas incluidas en esa compilación, mientras que `language` y `availableLanguages` informan del idioma actual canónico y de los catálogos disponibles.

Consulte [Herramienta de línea de comandos](../../../../../VeroScriptCli/Resources/Docs/User/es-ES/index.md) para opciones de CLI y variables de entorno, [Integración con el host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/embedding.md) para hosts C++, [SDK de Interop](../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md) para la ABI de C y [SDK de WebAssembly/WASM](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/es-ES/index.md) para el límite web.

Las herramientas independientes Python Frontend, BindGen, Transpiler y AOT seleccionan los mensajes `python_tools.*` de forma independiente del tiempo de ejecución nativo. Su opción `--lang` tiene prioridad sobre `VERO_LANG` y la configuración regional del sistema. Normalizan las etiquetas del sistema operativo, conservan la escritura del chino y resuelven catálogos exactos, padre y luego deterministas del mismo idioma con respaldo en inglés. Esto no cambia el idioma del SDK nativo de todo el proceso. Consulte [Frontend de Python](../../../../../Extensions/Language/Python/Resources/Docs/User/es-ES/frontend.md).


## Localización móvil explícita

El AAR nativo de Android y el SDK de ABI C de iOS suministran catálogos localizados y requieren carga explícita. Copie el árbol completo en un directorio real propiedad de la aplicación antes de ejecutar scripts; las rutas de recursos APK no son directorios del sistema de archivos. Los recursos del AAR de Android están bajo `veroscript/localization`; los recursos del SDK de iOS están bajo `assets/localization`. Android expone `VeroScriptEngine.loadCatalogDirectory(path)` y `setLanguage(tag)`; ambos devuelven éxito booleano. La ABI C de iOS expone `vs_interop_locale_load_catalog_directory` y `vs_interop_locale_set_language`; libere los búferes de error con `vs_interop_buffer_destroy`. Compruebe cada valor de retorno.

Las aplicaciones móviles C# instalan primero los recursos con `VeroScriptMobileResources.InstallAsync`, luego invocan `VeroScriptRuntime.LoadCatalogDirectory` y establecen `VeroScriptRuntime.CurrentLanguage`. Python carga el árbol adyacente `veroscript/localization` al importar `veroscript`; conserve ese árbol en el paquete desplegado y luego invoque `veroscript.set_language`. Consulte [Integración móvil en C#](../../../../../Extensions/Language/CSharp/Resources/Docs/User/es-ES/mobile.md) e [Integración móvil en Python](../../../../../Extensions/Language/Python/Resources/Docs/User/es-ES/mobile.md).

La selección de idioma es a nivel de proceso, no por motor. Una selección fallida conserva el idioma actual. La salida del script no cambia. Los mensajes ausentes de los catálogos conservan su texto original; los fallos de asignación de memoria también pueden conservar texto en inglés.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/localization.md) · [de-DE](../de-DE/localization.md) · [es-ES](localization.md) · [fr-FR](../fr-FR/localization.md) · [it-IT](../it-IT/localization.md) · [ja-JP](../ja-JP/localization.md) · [ko-KR](../ko-KR/localization.md) · [pt-BR](../pt-BR/localization.md) · [ru-RU](../ru-RU/localization.md) · [zh-CN](../zh-CN/localization.md) · [zh-TW](../zh-TW/localization.md)
