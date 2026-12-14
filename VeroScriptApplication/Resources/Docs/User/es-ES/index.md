# Contenedores de aplicación y ejecución

Utilice `.vsapp` para distribuir una aplicación ejecutable como un contenedor ZIP estándar. Contiene `veroscript-app.json`, `veroscript-app.files.json` y normalmente la entrada compilada `program/entry.bin`; también se admiten entradas de código fuente. Un archivo `.vslib` contiene una biblioteca compilada. Las distribuciones instalables `.vspkg/.zip` utilizan un archivo raíz independiente `veroscript-package.json` y deben instalarse antes de su uso.

```sh
veroscript /absolute/application.vsapp
veroscript --check /absolute/application.vsapp
veroscript-runtime /absolute/application.vsapp -- argument1
veroscript-runtime /absolute/release-directory
veroscript --application-options /absolute/host-options.json /absolute/protected.vsapp
```

El mismo contenido de aplicación admite un contenedor, un directorio, un ZIP de publicación o un arranque opcional PE/ELF. Un archivo EXE es opcional. El tiempo de ejecución y las dependencias pueden ser externos o incluirse de forma independiente. Solo se utiliza un entorno proporcionado explícitamente; la carga no resuelve dependencias, no instala paquetes, no invoca ganchos de instalación ni explora PATH.

Para C++, utilice `CreateApplicationServices()`, configure opcionalmente una política congelada de entorno/confianza/destino y luego llame a `FApplication::Open`, `Prepare` o `VeroScriptSession::LoadApplication`. `VeroScriptSession::LoadFile` y `VeroScriptEngine::RunFile` reconocen contenedores y directorios. `ReadEntryPackage` inspecciona la imagen sin cargar fábricas nativas. La compilación de entradas de código fuente utiliza el mismo entorno de módulos de Core; las bibliotecas en memoria y las asignaciones de código fuente mantienen vivos a los propietarios inmutables de bytes.

Consulte [SDK de C++ — Orden de integración](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/index.md#explicit-vm-selection).

La ABI de C ofrece `vs_interop_application_services_create`, `vs_interop_session_load_application` y `vs_interop_application_read`; libere los identificadores opacos con la función de destrucción correspondiente. El JSON de opciones contiene las rutas absolutas `cacheRoot`, `stdlibSearchPaths`, `cryptoLibrary`, `keyring` y los campos de confianza `requireSignature`, `minimumSignatures`, `requiredKeys` y `policyIdentity`. Las API existentes de bytes de paquete aceptan archivos ZIP de aplicación simples. Los envoltorios de lenguaje que utilizan estas API de C comparten el mismo cargador en lugar de implementar ZIP o criptografía.

El inventario de contenido cubre cada archivo almacenado, incluidos los bytes de recursos/nativos/tiempo de ejecución/entorno, el descriptor y los modos ejecutables. Los archivos adicionales, el recorrido de directorios, las colisiones de mayúsculas y minúsculas, los archivos especiales, los encabezados ZIP locales no válidos, los límites de tamaño/expansión y los manifiestos no válidos provocan un error. Las rutas de contenido están en UTF-8, separadas por barras inclinadas y tienen como máximo 511 bytes (el límite de validación del encabezado de archivo). Los bytes almacenados se comprueban antes de usarse. Las cachés con permiso de escritura son distintas del contenido de la aplicación, contienen recibos de propiedad y utilizan concesiones cooperativas de procesos del mismo usuario. El contenido dañado de una caché propia se repara; los directorios ajenos se rechazan. Los publicadores no pueden reemplazar un directorio retenido por un consumidor cooperativo.

El cifrado opcional XChaCha20-Poly1305 IETF protege las imágenes de entrada compiladas, las bibliotecas y los blobs de recursos seleccionados explícitamente. El ZIP raíz y los metadatos siguen siendo legibles; no se admiten importaciones de código fuente cifradas ni archivos ZIP de instalación cifrados. El adaptador explícito de libsodium carga una biblioteca nativa absoluta y conserva la concesión de su módulo. Core lee únicamente texto plano autenticado tras la verificación. No se crea ninguna biblioteca temporal en texto plano.

Los registros Ed25519 son arreglos de 1 a 16 entradas con tipo, longitud exacta en bytes, SHA-256 e ID/versión de clave vinculados al mensaje de firma. Las firmas internas de contenido utilizan `veroscript-app.files.json.sig.json`; los registros de artefactos independientes utilizan `<filename>.sig.json`. Las claves públicas de confianza y los umbrales mínimos de claves independientes provienen del consumidor. Eliminar una firma no puede desactivar la política de firma obligatoria de un consumidor. Los alias de clave no cuentan como firmantes independientes. Los registros desconocidos o no confiables no pueden satisfacer la política. Los servicios requeridos ausentes o fallidos nunca provocan una vuelta a texto plano.

La firma de código de plataforma sigue siendo un paso de compilación de la plataforma. Adjunte el contenido de archivo único antes de la firma Authenticode; utilice un envoltorio de plataforma externo adecuado para los formatos que sellan el contenido del directorio. La delegación del tiempo de ejecución ocurre como máximo una vez y pasa la configuración explícita de archivos y los argumentos del script, no devoluciones de llamada nativas ni memoria secreta. Este servicio no proporciona GUI, ciclo de vida móvil, aprobación de tiendas de sistemas operativos ni firma específica de la plataforma.

`VeroScriptSession::ReloadApplication` prepara conjuntamente el estado del script y el entorno de contenido y revierte ambos si la inicialización falla. Un catálogo de enlaces nativos modificado requiere `LoadApplication` y un nuevo ciclo de vida de la aplicación. Libere las raíces externas de valores de script antes de reemplazar el código. Utilice el contrato existente del hilo propietario de Session; la cancelación no puede interrumpir una devolución de llamada bloqueante arbitraria del anfitrión.

Instale los destinos del SDK con `find_package(VeroScriptApplication 0.8.1 EXACT CONFIG REQUIRED)` y enlace `VeroScript::VeroScriptApplication`. Los servicios de tiempo de ejecución de paquetes y de compilación tienen paquetes CMake exportados independientes. El descriptor del componente en tiempo de ejecución identifica la compilación real de Core, el sistema operativo, la CPU, el entorno y la ABI; es independiente del descriptor de raíz de componente de la instalación de paquetes.

Las entradas de código fuente conservan los valores predeterminados propios de `compile` (definiciones, macros de función, rutas seguras de importación implícita y marcas de visibilidad). Utilice `FPreparedApplication::CompileSource` como punto de entrada común de compilación; `VeroScriptSession::LoadApplication` lo invoca automáticamente. Las firmas de aplicaciones en directorio y de archivo único utilizan el ámbito de contenido; la firma nativa de plataforma sigue siendo independiente.

Reensamblar una aplicación firmada requiere una política de firma explícita para el nuevo contenido.

Las aplicaciones GUI utilizan este mismo contenedor `.vsapp`. `gui-compile` suministra la imagen GUI compilada y los recursos; la comprobación/vista previa de GUI y la inspección/comprobación/ejecución ordinarias de la CLI consumen el mismo archivo. La ejecución requiere un anfitrión habilitado para GUI y los proveedores compatibles seleccionados explícitamente.

Las reglas unificadas de selección automática, explícita y desactivada están documentadas en [Selección de backend de servicio](../../../../../VeroScript/Resources/Docs/User/es-ES/introduction.md#backend-selection).

## Opciones de backend de ejecución del tiempo de ejecución independiente

Coloque las opciones del anfitrión antes de la ruta de la aplicación y los argumentos de la aplicación después de `--`. `--vm-backend` y `--jit-backend` eligen los servicios de ejecución, de forma independiente a los proveedores de plataforma/gráficos/GUI/imagen/fuente/diseño de texto. Aceptan `auto`, `none`, archivos/directorios compatibles o identificadores instalados cuando un entorno de paquetes suministra el resolutor. La selección automática de VM puede utilizar el respaldo de producto incluido; la desactivación explícita no se sobrescribe. Los comandos siguientes comprueban/preparan la aplicación sin invocar su punto de entrada y luego la ejecutan con JIT desactivado. Los contenedores GUI siguen requiriendo un anfitrión habilitado para GUI y sus proveedores compatibles.

```sh
veroscript-runtime --check --vm-backend auto --jit-backend none /absolute/application.vsapp
veroscript-runtime --vm-backend auto --jit-backend none /absolute/application.vsapp -- argument1
```

Las rutas de contenido y caché de la aplicación deben usar entradas físicas del sistema de archivos. En macOS, los alias del sistema propiedad de root `/tmp`, `/var` y `/etc` solo se aceptan cuando se resuelven respectivamente en `/private/tmp`, `/private/var` y `/private/etc`. Otros enlaces simbólicos y entradas especiales siguen siendo rechazados; esto no permite enlaces dentro del contenido o las cachés de la aplicación.

El campo `requirements.coreVersion` del descriptor de aplicación utiliza una cadena numérica `major.minor.patch`. El esquema comprueba su formato. El cargador de aplicaciones exige una coincidencia exacta con el Core instalado al validar el descriptor. Recompile una aplicación para el Core seleccionado en lugar de cambiar el campo de versión en un archivo existente.

Las aplicaciones de escritorio compiladas con `bundle.environment = {"mode": "external", "provision": "locked"}` admiten el aprovisionamiento bloqueado de dependencias externas en la primera ejecución mediante `VeroScriptApplication`: los inicios en caliente abren una instantánea de concesión de solo lectura sin tomar el bloqueo de aprovisionamiento, mientras que los inicios en frío o de recuperación adquieren un bloqueo exclusivo privado de la aplicación para instalar el entorno bloqueado exacto.

## Flujo de trabajo de dependencias externas bloqueadas

Las aplicaciones compiladas con `bundle.environment = {"mode": "external", "provision": "locked"}` vinculan su identidad de bloqueo a lo largo de la apertura, preparación, reapertura y transferencia de arranque a tiempo de ejecución (`APP-01`).

- `--check` y `--no-install` son estrictamente de solo lectura y nunca escriben en `--application-data-root`; en una aplicación bloqueada sin aprovisionar salen con un código distinto de cero sin crear la raíz de datos.
- El inicio en frío instala el entorno bloqueado exacto en `--application-data-root` con permiso de escritura (añada `--offline` cuando se incluyan archivos empaquetados localmente). Los inicios en caliente posteriores reutilizan la instantánea de concesión de solo lectura y `--check` devuelve `0`.
- Los anfitriones de tiempo de ejecución de solo consumo sin capacidad de instalador pueden exportar el proyecto bloqueado e instalarlo manualmente:

```sh
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp
veroscript-runtime --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --offline --no-install --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1

# Exportación manual e instalación bloqueada para un tiempo de ejecución de solo consumo:
veroscript-runtime --export-dependencies /absolute/export-dir /absolute/ext-locked.vsapp
veroscript install --path /absolute/export-dir --locked --offline
veroscript-runtime --path /absolute/export-dir /absolute/ext-locked.vsapp -- arg1
```

<!-- docs-navigation -->

---

[Documentación de usuario](../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
