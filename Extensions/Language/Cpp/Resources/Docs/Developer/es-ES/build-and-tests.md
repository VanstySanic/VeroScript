# Contrato de compilación y pruebas de C++

## Objetivos

El grupo C++ se compila mediante los objetivos de módulo `VeroScriptCpp`,
`VeroScriptCppAot`, `VeroScriptCppFrontend`, `VeroScriptCppBindGen` y
`VeroScriptCppTranspiler`. Cada objetivo de biblioteca excluye sus fuentes de pruebas específicas;
las pruebas enlazan el objetivo público que ejercitan.

## Categorías de pruebas

Las pruebas cubren la compilación de cabeceras públicas, la integración de motor/sesión, la integración
JIT, la salida de código fuente y paquetes AOT, el análisis/combinación/mapeo de tipos del frontend,
la generación de catálogos y referencias de BindGen, y la generación de código fuente y mapas de Transpiler.
Cuando un cambio altera un resultado público, artefacto generado, diagnóstico o
regla del subconjunto admitido, debe ampliarse la categoría correspondiente en lugar de
depender de una única prueba de extremo a extremo.

## Límite de instalación

Las cabeceras públicas y las bibliotecas generadas son entradas de instalación. Los archivos README y las
referencias de API generadas son artefactos de documentación, no cabeceras de implementación.
Un consumidor instalado no debe requerir ninguna ruta del árbol de compilación.

El paquete C++ distribuido de forma independiente proporciona
`VeroScriptCppConfig.cmake` bajo su módulo obligatorio `Runtime`. Los consumidores añaden
tanto la raíz del SDK Core coincidente como el directorio `Runtime` del paquete C++ a
`CMAKE_PREFIX_PATH`, llaman a `find_package(VeroScriptCpp <version> EXACT CONFIG
REQUIRED)` y enlazan `VeroScript::VeroScriptCpp`. Los componentes opcionales `Tools` y `Aot`
exponen sus objetivos importados únicamente cuando sus módulos hermanos están
instalados.

El paquete C++ registra la identidad SHA-256 de la biblioteca Core procedente de la misma
compilación de publicación. La configuración falla si se mezcla con un SDK Core de la misma versión procedente de otra
compilación. La canalización de publicación debe compilar y ejecutar
`Extensions/Language/Cpp/VeroScriptCpp/Resources/Examples/CppMinimal` utilizando únicamente rutas de paquetes preparados antes de crear el
archivo o instalador; no se permiten rutas de inclusión/biblioteca del repositorio.

## Puerta de integración de memoria

`VeroScriptCppMemoryIntegrationTests` cubre cuotas configuradas de Engine, llamadas sucesivas
a Session, servicios de memoria nativos, identidad en recarga en caliente y reversión de cuotas,
limpieza de scripts antes del cierre del dominio y liberación de concesiones tras la destrucción de Session.
`CppMinimal/memory.cpp` es el consumidor Runtime instalado. Ejecuta ambos junto con
`VeroScriptMemoryTests`, las pruebas de Session/depuración/JIT y las pruebas de rechazo AOT al
modificar el contrato de memoria. El argumento de backend opcional ejercita un módulo JIT real.
Consulta [reglas de memoria de host](../../User/es-ES/embedding.md).

## Puertas de regresión de limpieza y AOT

`VeroScriptCppSessionDebugTests` cubre la reentrada de callbacks de limpieza durante `Clear`, reemplazo, desactivación de recarga en caliente, liberación de invocables y destrucción, incluido el rechazo de nuevas raíces retenidas y la reutilización tras la limpieza. `VeroScriptCppJitContractTests` comprueba la invalidación de caché para registros nativos estructurados. Ejecuta `VeroScriptCppAotHelloTests` con `VEROSCRIPT_AOT_REQUIRE_NATIVE=1` como puerta de publicación: compila y ejecuta el C++ generado, compara los resultados con la VM y comprueba efectos secundarios de incremento/decremento, tiempos de vida, anchos escalares genéricos y fallos de desbordamiento. `VeroScriptCppAotEmitTests` también verifica el rechazo explícito de incremento/decremento no admitido en tipos de usuario, incluidas especializaciones genéricas.

## Puerta de integración de macros de módulo

`VeroScriptCppEngineIntegrationTests` cubre semillas de macros de host, superposiciones, visibilidad explícita/reexportada/implícita, cachés de código fuente y archivo, invalidación de dependencias, recarga en caliente, preservación tras dependencia fallida, diagnósticos de importación física e interfaces de macros de bibliotecas despojadas. `VeroScriptCppAotHelloTests` compara el código nativo generado con la VM para macros variádicas públicas y expansión en el llamador. `CppMinimal/main.cpp` consume los metadatos de macros exportados a través de cabeceras del SDK preparado. Ejecuta estas pruebas cuando cambien el preprocesamiento de módulos o las interfaces de bytecode.

## Puerta de integración de anotaciones

`VeroScriptCppAnnotationTests` comprueba la validación/ejecución de Engine, la carga de código fuente/archivo y recarga en caliente de Session, diagnósticos no fatales, cachés de dependencias y procesadores no almacenables en caché en VM/Mixed/JIT real. También comprueba el rechazo de reentrada de callbacks durante la carga de código fuente/archivo, compilación separada y recarga, además de la preservación de estado y reutilización tras cancelación. `VeroScriptCppAotEmitTests` garantiza que un presupuesto de generación elevado sobreviva sin una segunda preparación por defecto. `VeroScriptCppAotHelloTests` nativo compara cuerpos virtuales generados, cuerpos genéricos separados y ámbitos de declaración/implementación. El consumidor del SDK comprueba las cabeceras instaladas, el registro de procesadores y las APIs de Session/AOT.

## Transpilación de proyectos y transacciones de archivos

`VeroScriptCppTranspilerTests` comprueba los límites finales de módulos, ámbito de implementación, despacho virtual, valores por defecto y diagnósticos del archivo original. `VeroScriptCppTranspilerNativeTests` compila y ejecuta la canalización de proyecto C++ → VeroScript → C++. `VeroScriptCppFrontendTests` cubre el rechazo explícito de sintaxis no admitida, rutas normalizadas, identidades de enlaces duros y protección frente a colisiones antes de escribir. El análisis por lotes, la protección de entradas de la CLI y las transacciones de salida comparten `FFilePathSet`; las identidades físicas no disponibles conservan las comprobaciones de alias anteriores.

## Puertas de integración de consola del host

`VeroScriptCppConsoleTests` comprueba capacidades de terminal, salida de texto exacta y agrupación de `print`, denegación de permisos, fallos de callbacks de host, restauración de estilo/cursor tras errores en tiempo de ejecución y agotamiento de instrucciones, llamadas repetidas a Session y flujos de salida simples en VM, Mixed y un backend JIT real. Las comparaciones nativo/VM en `VeroScriptCppAotHelloTests` comprueban el orden de evaluación de argumentos de color y cursor, incluidos efectos secundarios antes de un fallo de validación. `CppMinimal/main.cpp` del SDK preparado verifica la interfaz pública del host y la restauración tras la ejecución. Ejecuta estas puertas cuando cambie el contrato de terminal.

La puerta nativa también comprueba entradas con y sin argumentos de línea de comandos: fallos de adaptador, excepciones estándar y no estándar, y flujos de diagnóstico fallidos deben devolver fallo y completar la limpieza.

Las puertas de workers también comprueban que las excepciones estándar y no estándar durante la construcción del protector de terminal hagan fallar la tarea, y que la restauración del terminal se complete antes de notificar la finalización de la tarea.

## Puertas de evaluación y referencias de AOT

Las comparaciones nativo/VM en `VeroScriptCppAotHelloTests` cubren orden de argumentos y conversiones para llamadas ordinarias, genéricas, de extensión y de constructor, instantáneas por valor, parámetros `ref`, operadores de cortocircuito, asignación compuesta e inicialización de invocables globales. Los valores de función se evalúan después de los argumentos, coincidiendo con la VM; los receptores de instancia se evalúan primero. Las referencias indexadas deben seguir siendo válidas cuando argumentos posteriores hagan crecer o reasignen un contenedor, y una conversión de índice inválida debe fallar antes de los efectos secundarios de argumentos posteriores. Las expresiones escalares puras siguen siendo directas; los argumentos capturados por valor se mueven a las llamadas para evitar una copia adicional.

Las pruebas de regresión de asignación también comprueban que el resultado siga siendo un valor después de destruir un receptor guardado. Las escrituras indexadas simples restauran el contenedor guardado a su variable o campo original; los índices lineales anidados y las globales cualificadas resuelven su ruta de almacenamiento actual. La reasignación del lado derecho debe preservar los mismos alias e identidad de objeto que la VM. Las comprobaciones de límites para asignación indexada simple ocurren después de los efectos secundarios del lado derecho, mientras que la conversión de índice de ruta de referencia ocurre antes de ellos. Las escrituras indexadas escalares sin conversiones siguen siendo directas para evitar copiar un array nativo.

El consumidor `CppMinimal` despliega la biblioteca estándar y los activos de localización del SDK Core coincidente junto al ejecutable en cada compilación, incluidas compilaciones que no vuelvan a enlazar. El despliegue debe reparar archivos faltantes y actualizar activos del SDK modificados tanto en generadores Visual Studio como Ninja/Make.

Consulta [AOT de C++ — Retornos por referencia y tiempo de vida de evaluación](../../User/es-ES/aot.md#reference-return-lifetime).

Los alias indexados persistentes y los retornos de referencia indexados requieren rutas de almacenamiento gestionado. Las referencias persistentes obtenidas de receptores de valor temporales también requieren propietarios gestionados. AOT rechaza explícitamente estos casos; utiliza el backend VM.

Los campos implícitos de estructura reciben sus valores por defecto de campo del script, incluidos tipos de campo genéricos y arrays fijos. La inicialización del almacenamiento no ejecuta el cuerpo del constructor de la estructura.

La puerta nativa comprueba alias locales de campo retenidos, tiempos de vida de receptores sin argumentos, evaluación única de destinos de asignación por referencia, y desbordamiento y estrechamiento de referencias numéricas. Las pruebas de emisión requieren el rechazo explícito de receptores con limpieza y de alias locales devueltos. Las definiciones de miembros, destructores, campos estáticos y plantillas abiertas siguen a los diseños de tipo completos y a las declaraciones de accesores globales; la puerta nativa cubre el acceso adelantado a globales y miembros y campos estáticos de plantillas con restricciones.

La puerta también comprueba alias de campo directos y anidados, referencias en inicializadores de `for`, receptores miembro y capturados, campos genéricos y almacenamiento de campos de estructura por defecto. Las pruebas de emisión rechazan almacenamiento indexado persistente y alias de receptores de valor temporales. Las comprobaciones recursivas de limpieza capturan instantáneas de nombres de tipo antes de búsquedas que puedan registrar especializaciones genéricas.

## Compilar, instalar y probar el host C++ compartido

<a id="shared-host-build"></a>

La compilación completa de escritorio desde código fuente puede activar `VeroScriptCppHost` en Windows, Linux o macOS. `VEROSCRIPT_BUILD_CPP_HOST_LIBRARY` tiene valor por defecto `OFF` y requiere el objetivo `VeroScriptBytecodeVm`. Compila desde la raíz del repositorio y utiliza un prefijo de instalación con permisos de escritura.

```sh
cmake -S . -B build/cpp-host -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DVEROSCRIPT_BUILD_VM_BACKEND=ON -DVEROSCRIPT_BUILD_CPP_HOST_LIBRARY=ON
cmake --build build/cpp-host --config Release --target VeroScriptCppHost
cmake --install build/cpp-host --config Release --prefix sdk/cpp-host --component VeroScriptExecutionContract
cmake --install build/cpp-host --config Release --prefix sdk/cpp-host --component VeroScriptCppHost
ctest --test-dir build/cpp-host -C Release -R '^VeroScriptCppHostInstalledTests$' --output-on-failure
```

`VeroScriptCppHostConfig.cmake` requiere la versión exacta del SDK de `VeroScriptExecutionContract`. La fábrica comprueba la ABI de extensiones nativas más el ID de diseño de host C++ antes de acceder al host. Mantén los componentes de host, proveedor y biblioteca de una misma compilación. En una compilación nativa con `BUILD_TESTING` habilitado, `VeroScriptCppHostInstalledTests` instala ambos componentes en su prefijo de prueba y compila un host separado y un proveedor solo de cabeceras. Comprueba el rechazo de ABI, el registro, la ejecución de scripts y el tiempo de vida del proveedor tras liberar la sesión.

El empaquetador de escritorio prepara las exportaciones del host compartido y el contrato de ejecución correspondiente en el componente `Runtime` de C++ cuando la compilación habilita la opción. El empaquetado nativo verifica un consumidor independiente frente a ese prefijo preparado. El ensamblador cruzado comprueba la imagen de destino y las importaciones CMake reubicables, registrando por separado la verificación en tiempo de ejecución en el destino. Los paquetes C++ móviles desactivan explícitamente el host compartido y omiten sus cabeceras y binarios.

<!-- docs-navigation -->

---

[Documentación de desarrollo](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/build-and-tests.md) · [de-DE](../de-DE/build-and-tests.md) · [es-ES](build-and-tests.md) · [fr-FR](../fr-FR/build-and-tests.md) · [it-IT](../it-IT/build-and-tests.md) · [ja-JP](../ja-JP/build-and-tests.md) · [ko-KR](../ko-KR/build-and-tests.md) · [pt-BR](../pt-BR/build-and-tests.md) · [ru-RU](../ru-RU/build-and-tests.md) · [zh-CN](../zh-CN/build-and-tests.md) · [zh-TW](../zh-TW/build-and-tests.md)
