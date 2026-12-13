# 18: Elegir y usar los módulos de la cadena de herramientas C++

Este tutorial recorre un flujo completo de integración nativa. Decidirás si necesitas integración (*embedding*), generación de enlaces, conversión de C++ a VeroScript o AOT, y luego ejecutarás la herramienta mínima necesaria para completar la tarea.

Requisitos previos: herramientas coincidentes `veroscript`, Cpp BindGen y Transpiler en la ruta de búsqueda de ejecutables, además de un directorio de trabajo con permisos de escritura. Las rutas indicadas abajo describen tus entradas: prepara declaraciones admitidas en `Include/Types.hpp` e `Include/Api.hpp`, definiciones fuente en `Source/Types.cpp` y `Source/Game.cpp`, y un `script.vs` válido, o sustituye cada ruta por tus archivos existentes. Los comandos se ejecutan desde ese directorio de trabajo. Los resultados esperados son un archivo `bindings.json` combinado con referencias de API y un manifiesto, módulos VeroScript generados con mapas de código fuente y `generated.cpp` para el paso AOT; generar estos archivos no registra callbacks del anfitrión en tiempo de ejecución.

## Paso 1: elegir el límite adecuado

Usa la [documentación del SDK de C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/index.md) como mapa de referencia:

- usa `VeroScriptCpp` cuando una aplicación C++ gestiona una sesión activa o invoca funciones de script;
- usa `VeroScriptCppBindGen` cuando las declaraciones C++ son la fuente de un catálogo de enlaces;
- usa `VeroScriptCppTranspiler` cuando un subconjunto admitido de código fuente C++ deba convertirse en módulos VeroScript;
- usa `VeroScriptCppAot` o `veroscript aot` cuando VeroScript deba convertirse en código fuente C++17 para una compilación nativa.

Estas herramientas tienen direcciones distintas. BindGen describe una API nativa, Transpiler convierte comportamiento de código fuente y AOT convierte VeroScript para compilación nativa. No utilices una como sustituto de otra.

## Paso 2: generar un catálogo de enlaces

Empieza por las declaraciones C++ que forman parte de la interfaz del anfitrión:

```powershell
VeroScriptCppBindGen Include/Types.hpp Include/Api.hpp `
  --catalog build/bindings.json `
  --api-reference-dir build/api `
  --manifest build/bindings.manifest.json
```

Abre el catálogo y una referencia de API. Prepara `script.vs` para llamar a una función declarada en el catálogo, luego valida el catálogo y comprueba el script. El anfitrión debe registrar los callbacks nativos correspondientes antes de ejecutar el script.

```powershell
veroscript bindings validate build/bindings.json
veroscript --check --binding-catalog build/bindings.json script.vs
```

Si BindGen informa de una declaración no admitida, mantén explícita la frontera: adapta la API de C++ o registra un envoltorio deliberado orientado al anfitrión. No debilites el catálogo para hacer que una regla de puntero o propiedad no admitida parezca válida.

## Paso 3: convertir un subconjunto de código fuente C++ admitido

Cuando el propio código fuente deba convertirse en VeroScript, ejecuta el Transpiler y solicita un mapa de código fuente:

```powershell
VeroScriptCppTranspiler Source/Types.cpp `
  -o build/Types.vs `
  --source-map build/Types.vs.map.json
```

Para varios archivos, usa el modo proyecto para que las declaraciones se analicen y combinen antes de escribir la salida:

```powershell
VeroScriptCppTranspiler Source/Types.cpp Source/Game.cpp `
  --output-dir build/generated `
  --manifest build/generated/transpile.manifest.json
```

Abre el archivo `.vs` generado, ejecuta `veroscript --check` e inspecciona el mapa de código fuente antes de integrarlo en un espacio de trabajo. La salida de proyecto no es un enlazador; las colisiones de enlace interno y las semánticas no admitidas de propiedad, punteros, excepciones, plantillas o almacenamiento siguen siendo errores.

## Paso 4: generar código fuente nativo desde VeroScript

Copia el ejemplo autónomo [hello.vs](../../../../../VeroScript/Resources/Scripts/examples/hello.vs) al directorio de trabajo como `aot_input.vs` para este paso.

```powershell
veroscript aot aot_input.vs -o build/generated.cpp
```

El resultado es código fuente C++17, no un ejecutable. Compílalo en el proyecto anfitrión de destino y verifica el ciclo de vida de callbacks, la sincronización del anfitrión y el enlace con el runtime. Para artefactos fuente multiarchivo deterministas, usa la API programática `FCppAotSourceBundle` y mantén juntos su código fuente de entrada, fragmentos generados y manifiesto.

Las variables globales de nivel superior y los campos estáticos de clase generados permanecen aislados por cada worker nativo. AOT inicializa los descriptores de acceso globales de cada worker en orden de declaración antes de `main`; no utilices variables globales generadas como mecanismo implícito para compartir datos entre hilos. Usa canales o estado sincronizado del anfitrión cuando los workers deban intercambiar datos.

Cuando una lambda miembro utiliza su receptor, AOT conserva la semántica del tipo origen: un receptor de clase permanece como objeto vivo retenido, mientras que un receptor `struct` es una instantánea por valor. Las lambdas anidadas preservan el receptor ya capturado, y una lambda sin capturas no puede usar `this`. C++ AOT también rechaza capturar un receptor de clase desde el cuerpo de un destructor porque el receptor ya está entrando en destrucción.

## Ejercicios

1. Genera un catálogo y compara una entrada del catálogo con el registro en el anfitrión.
2. Transpila dos entradas C++ en modo proyecto e inspecciona los módulos generados y mapas de código fuente en el manifiesto.
3. Genera código fuente AOT para un script que use un canal y documenta qué estado del anfitrión debe sincronizarse cuando el código generado se ejecute en workers.

A continuación, vuelve a [Enlaces del anfitrión e integración de scripts](../advanced/12-host-bindings.md) para ver el flujo paso a paso de sesiones y catálogos. Consulta la [referencia del SDK de C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/index.md) cuando necesites la frontera completa de la API.

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/cpp/01-cpp-toolchain.md) · [de-DE](../../de-DE/cpp/01-cpp-toolchain.md) · [es-ES](01-cpp-toolchain.md) · [fr-FR](../../fr-FR/cpp/01-cpp-toolchain.md) · [it-IT](../../it-IT/cpp/01-cpp-toolchain.md) · [ja-JP](../../ja-JP/cpp/01-cpp-toolchain.md) · [ko-KR](../../ko-KR/cpp/01-cpp-toolchain.md) · [pt-BR](../../pt-BR/cpp/01-cpp-toolchain.md) · [ru-RU](../../ru-RU/cpp/01-cpp-toolchain.md) · [zh-CN](../../zh-CN/cpp/01-cpp-toolchain.md) · [zh-TW](../../zh-TW/cpp/01-cpp-toolchain.md)
