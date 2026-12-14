# Control de versiones y compatibilidad


La información de versión afecta a los archivos de código fuente, cachés de bytecode, paquetes de aplicación, paquetes de biblioteca y enlaces con el host. Un despliegue debe utilizar versiones del lenguaje y del tiempo de ejecución mutuamente compatibles para todos estos componentes.

Inspeccione la versión instalada con:

```powershell
veroscript --version
```

## Compatibilidad de formatos de archivo

El formato de bytecode de Core tiene su propia versión. `veroscript --version` la muestra junto con la versión nativa. La ABI de C de Interop es `0.1.2` (`0x102`). WebAssembly utiliza su ABI independiente `0.1.1`. Los cargadores de bytecode requieren una coincidencia exacta de versión de formato y marca mágica. Recompile desde el código fuente los archivos `.vsbc`, `.vsapp` y `.vslib` creados con compilaciones de desarrollo anteriores; no se ofrece compatibilidad con dichos binarios.

- `.vs` es código fuente y normalmente debe volver a comprobarse con el compilador correspondiente;
- `.vsbc` es una caché de bytecode y no debe tratarse como un formato de distribución entre versiones;
- `.vsapp` es un paquete de aplicación ejecutable y debe coincidir con su tiempo de ejecución y versión de paquete;
- `.vslib` es un paquete de biblioteca cuyas declaraciones públicas, versión de paquete y tiempo de ejecución deben seguir siendo compatibles.

Tras una actualización de versión, vuelva a ejecutar `--check`, recompile los paquetes y regenere o valide los artefactos nativos cuando utilice AOT o enlaces con el host.

Las API actuales de longitud e índice lineal utilizan `int64`. Recompile los paquetes binarios y las cachés de bytecode producidos antes de este cambio, incluso si `--version` informa la misma versión de producto. Utilice la biblioteca estándar correspondiente y regenere las salidas AOT al actualizar.

## Límites del lenguaje

La implementación actual no proporciona semántica de punteros en script; las cláusulas finales `requires (...)`, las declaraciones `concept`, las abreviaturas `template<Concept T>` (dentro del alcance v1 documentado), `__VA_OPT__` para macros variádicas, las capturas por referencia en lambdas, los retornos por referencia y la reflexión en tiempo de ejecución son capacidades públicas. Las interfaces gráficas de usuario quedan fuera del tiempo de ejecución del núcleo. Considere la lista de capacidades implementadas y las notas de versión como referencia autorizada en lugar de asumir que la sintaxis de C++ está disponible automáticamente.

## Compatibilidad de enlaces con el host

Utilice la versión del paquete SDK instalado en `find_package(VeroScript ...)`. Los enlaces precompilados pueden requerir la versión exacta del SDK y la compilación con la que se generaron. Para paquetes nativos instalables, `requires.core` comprueba la versión nativa del tiempo de ejecución. La reutilización también depende de la ABI registrada, del destino y de las dependencias. [Requisitos de destino para paquetes nativos](../../../../../../VeroScriptPackageManager/Resources/Docs/User/es-ES/authoring.md#native-package-targets)

Los enlaces con el host dependen no solo de los nombres de las funciones, sino también de los tipos de parámetros, los tipos de retorno, los tipos de elementos de contenedores, los tipos de clave/valor y el ciclo de vida de los objetos del host. Cuando cambien estos límites, actualice conjuntamente el catálogo de enlaces, el código del host y los invocadores de script, y luego repita la comprobación y la validación en tiempo de ejecución.

## Límites de formatos de artefactos, imágenes y cachés

Distinga cuatro capas independientes al actualizar o desplegar artefactos:

- **Contenedor ZIP externo `.vsapp`**: Validado por `veroscript-app.json` y `veroscript-app.files.json`, incluida la coincidencia exacta de `requirements.coreVersion` con el Core de destino y la identidad del bloqueo de dependencias. Una entrada `source` se compila bajo ese Core de destino; una entrada `compiled-image` (`program/entry.bin`) valida además la imagen `VSPK` incrustada.
- **Imagen de paquete binario `VSPK` incrustada**: Marca mágica `VSPK` permanentemente fija (`1.1`) utilizada por bibliotecas `.vslib` e imágenes de entrada compiladas `.vsapp`. Los artefactos `.vslib` y `.vsapp` compilados anteriores e incompatibles se rechazan antes de la carga y deben recompilarse desde el código fuente.
- **Caché de arranque gestionada `.vsbc`**: Marca mágica `VSBC` permanentemente fija con versión de bytecode independiente (`0.7.1`). Las cachés de arranque `.vsbc` obsoletas se invalidan automáticamente y se recompilan desde el código fuente.
- **Caché incremental local en disco `VSIC v3`**: Caché opcional del compilador por módulo (`mod_<sha256_24>.vsic`, `FormatVersion = 3`, indexada por `VEROSCRIPT_CORE_IMPLEMENTATION_ID` y el resumen SHA-256 de la carga útil; distinta de la versión de prueba de entrada de compilación `CompileInputProofVersion = 3`). Los fragmentos heredados `VSIC v1`/`v2` y cualquier discrepancia, corrupción, advertencia o directorio sin permisos de escritura recurren silenciosamente a la compilación en memoria sin afectar a `VSBC`, `VSPK` ni a la ABI C Interop `0x102`.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-reference/versioning.md) · [de-DE](../../de-DE/language-reference/versioning.md) · [es-ES](versioning.md) · [fr-FR](../../fr-FR/language-reference/versioning.md) · [it-IT](../../it-IT/language-reference/versioning.md) · [ja-JP](../../ja-JP/language-reference/versioning.md) · [ko-KR](../../ko-KR/language-reference/versioning.md) · [pt-BR](../../pt-BR/language-reference/versioning.md) · [ru-RU](../../ru-RU/language-reference/versioning.md) · [zh-CN](../../zh-CN/language-reference/versioning.md) · [zh-TW](../../zh-TW/language-reference/versioning.md)
