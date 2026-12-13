# Mantenimiento del backend

Consulta [Servicios JIT de Core y concurrencia](../../../../../../../VeroScript/Resources/Docs/Developer/es-ES/jit-and-concurrency.md#native-abi-version).

Core es propietario del contrato de ejecución, los contratos JIT públicos, los servicios en tiempo de ejecución, la validación, la planificación y la contabilidad de generaciones. La IR concreta, el lowering, la emisión nativa, la ejecución portable Linear y el almacenamiento ejecutable pertenecen a `Modules/Execution/VeroScriptAsmJit`, no a Core. `Private/JitSupport` implementa la caché genérica y el cargador de módulos. Las huellas de los encabezados públicos y el handshake de compilador/STL/runtime/plataforma —y no solo la versión del producto— determinan la compatibilidad binaria del backend. El intérprete de bytecode pertenece al módulo independiente `VeroScriptBytecodeVm`.

## Compilación y ABI

`VEROSCRIPT_BUILD_ASMJIT_BACKEND=OFF` compila Core sin el backend concreto. Establécelo en `ON`; `VEROSCRIPT_ENABLE_ASMJIT=ON` habilita la emisión nativa y `OFF` conserva la ejecución portable Linear. Los hosts desde código fuente enlazan `VeroScriptAsmJit` e inyectan `CreateAsmJitBackendFactory()`. `VeroScriptAsmJitBackend` compila un módulo compartido independiente sin una copia de Core. Los destinos emisores importados requieren PIC compatible cuando corresponda, y su propietario despliega las dependencias compartidas. La carga dinámica en Windows requiere `/MD` o `/MDd`.

```cmake
target_link_libraries(MyHost PRIVATE VeroScriptAsmJit)
```

## Contratos en tiempo de ejecución

Mantén diferenciadas la compilación `Ready / Unsupported / Deferred / Failed` y la invocación `NotEntered / Returned / ControlTransfer / Failed`. Solo `NotEntered` permite la repetición en VM. Core valida la propiedad, los servicios y los presupuestos antes de la publicación. Los ejecutables conservan la propiedad del código/módulo; los contextos de invocación, los marcos y los valores solo se toman prestados mientras están activos. Vuelve a adquirir las vistas tras llamadas anidadas. Los indicadores activos de error/control/callback deben volver a leerse en cada decisión de ruta rápida.

La elegibilidad de reutilización de código de Session, la ejecución gobernada, los límites de retención y la contabilidad se mantienen en [Session de C++](../../../../../../../Extensions/Language/Cpp/Resources/Docs/Developer/es-ES/session.md#session-jit-cache).

## Comprobaciones de publicación

El handshake POD `veroscript_jit_query` verifica la API, la huella de encabezados públicos, el compilador/STL, el modo C++, el runtime y la plataforma antes de crear una fábrica de C++. Preserva el tiempo de vida de la biblioteca a través de fábricas, workers y artefactos ejecutables. Prueba Core sin backend, contratos personalizados inyectados, bibliotecas incompatibles, selección explícita de archivo/directorio, respaldo sin repetición, recuperación de recursos e invalidación de caché de Session. Empaqueta usando `package-veroscript-jit.py`; las versiones independientes del backend no relajan la coincidencia de ABI. Los dispositivos y simuladores iOS prohíben la carga dinámica y la emisión nativa; los backends portables inyectados estáticamente requieren su propia validación.

La compilación Gradle del AAR de Android lee `businesses.Jit` desde [ReleaseVersions.json](../../../../../../../Resources/Tools/Packaging/ReleaseVersions.json). `-PveroscriptAsmJitVersion=<version>` selecciona una versión explícita del producto AsmJit.

[Core](../../../../../../../VeroScript/Resources/Docs/Developer/es-ES/jit-and-concurrency.md)

## Cuotas de bytes retenidos

Un valor cero en `MaxNativeBytes` o `MaxRetainedPayloadBytes` no permite ningún byte retenido en esa categoría; estos límites de bytes difieren de los presupuestos de política ilimitados con valor cero.

Los archivos oficiales del backend se publican en `Release/Modules/Execution/Jit/<target>/<version>/archives/`. Los módulos no tienen nuevos instaladores independientes. La carga útil funcional conserva las dependencias en tiempo de ejecución y los avisos legales, y excluye documentación, ejemplos, pruebas, benchmarks y símbolos. Mantén la documentación fuente en Resources/Docs y publícala mediante la colección integrada de documentación de Resources.

## Mantenimiento de dependencias integradas

AsmJit pertenece a este módulo. Mantén su código fuente en `ThirdParty/asmjit`, conserva la [licencia](../../../../ThirdParty/asmjit/LICENSE.md) original y registra la revisión de origen en [VERSION.txt](../../../../ThirdParty/asmjit/VERSION.txt). No muevas el código fuente integrado a Resources/Docs ni lo copies en Core. `VEROSCRIPT_ENABLE_ASMJIT=OFF` selecciona la implementación portable de un backend compilado; `VEROSCRIPT_BUILD_ASMJIT_BACKEND=OFF` omite este módulo backend.

Al actualizar la dependencia, sustituye la revisión integrada, conserva sus avisos y las licencias de las bases de datos de generación de código, actualiza VERSION.txt y la reproducción exacta de la licencia en [el aviso del módulo](../../../Licenses/NOTICES.md), y después reconfigura y ejecuta las pruebas de JIT y empaquetado. Preserva la compatibilidad de compilador/STL/runtime y valida tanto la configuración de emisión nativa como la portable. El componente de instalación del backend exporta LICENSE.md y VERSION.txt a `licenses/asmjit/`; verifica sus bytes frente a los archivos fuente propietarios. El índice compartido de avisos es Resources/Licenses/README.md; los avisos de dependencias pertenecen a su módulo consumidor.

## Bloques escalares controlados y cobertura parcial de bucles

Los bucles enteros cortos controlados pueden usar un CFG nativo con bloques de operandos primitivos de Core. Cada instrucción de bytecode sigue comprobando y contabilizando límites, cancelación y tiempo de espera; los conteos no se prepagan en lotes. EnableScalarBlocks rechaza comprobaciones de ejecución personalizadas del host y observadores de mutación antes de la entrada. Las representaciones escalares no compatibles reanudan los servicios ordinarios en la instrucción actual sin comprobaciones/conteos duplicados ni repetición de función. Los bucles complejos conservan la selección de coste de la VM.

El operador `+=` de cadenas compatible en tipo participa en la validación CFG ordinaria. Un bucle de texto no optimizado no oculta otro bucle con implementación nativa en la misma función. Controlled Mixed sigue siendo estrictamente opcional.

Las expresiones receptoras enteras pequeñas y lineales pueden preferir el plan de llamada acotado de Core frente a un puente de llamada nativo. Esta es una elección de coste tras la compilación y validación ordinarias del backend; los fallos, los observadores de mutación y la gobernanza de ejecución conservan sus rutas ordinarias de VM. Los cuerpos, llamadas y bucles más grandes siguen siendo elegibles para sus planes independientes de backend.

`bPreferVmForNestedExecution` se aplica únicamente a un llamador de intérprete no gobernado; las llamadas independientes del host y los llamadores nativos conservan su entrada nativa.

Consulta [Servicios JIT de Core y concurrencia — Validación](../../../../../../../VeroScript/Resources/Docs/Developer/es-ES/jit-and-concurrency.md#construction-dispatch).

<!-- docs-navigation -->

---

[Documentación para desarrolladores](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
