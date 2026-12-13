# Mantenimiento del gestor de paquetes

El cliente es responsable de la adquisición, el manejo de ZIP, la resolución, los recibos, las transacciones, la publicación y la composición de entornos. Core es propietario de los contratos resueltos de módulos, recursos y extensiones nativas, y se mantiene independiente de HTTP, archivos comprimidos y resolución de dependencias. Los servidores son responsables de las cuentas, la autorización, el almacenamiento inmutable de artefactos, las políticas y la indexación.

## Compilación y propiedad

En escritorio el valor predeterminado es `VEROSCRIPT_BUILD_PACKAGE_MANAGER=ON`; las compilaciones embebidas, móviles, Wasm o solo Python lo desactivan por defecto. Mantenga locales la propiedad y las licencias de las versiones fijadas estáticas de curl, miniz, nlohmann/json y PicoSHA2. `VEROSCRIPT_PACKAGE_MANAGER_USE_SYSTEM_CURL` o un objetivo CURL existente requiere CURL 7.85+ y dependencias de despliegue coincidentes. El código fuente incluido de curl está fijado mediante SHA-256.

El componente de instalación `VeroScriptPackageManager` exporta encabezados, bibliotecas, esquemas, identidades de dependencia y avisos legales. Los ejemplos y README no se instalan; publique la documentación localizada a través de `Resources`. Con curl incluido, instale también su componente de compilación; el empaquetado del SDK de Core realiza ambos pasos. El empaquetado oficial finaliza entonces la dependencia sobre la versión publicada del SDK de Core y el SHA-256 de la biblioteca Core realmente preparada, incluso después de eliminar símbolos; comprobar solo la versión nativa del producto o un hash de compilación anterior es insuficiente. El consumidor externo del SDK de Core también crea el transporte HTTP para ejercitar las dependencias de enlace ZIP/HTTP del gestor de paquetes. Conserve el mensaje de diagnóstico en inglés de la API fuente y el contrato de código estructurado de forma independiente de las instantáneas de visualización de los paquetes.

<a id="native-module-compatibility"></a>

## Compatibilidad de módulos nativos

Un paquete nativo dinámico puede declarar `target.abis["native-extension-compat"]` y `requires.core`. El campo `coreBuild` de la entrada registra la compilación de Core utilizada para producir el binario. El cargador comprueba la ABI real del host y la entrada verificada del paquete. Un `target.coreBuild` declarado fija la compilación del host. Las cargas directas de bibliotecas y los registros estáticos requieren la compilación de Core coincidente.

Declare las versiones admitidas de cada dependencia en `dependencies.<name>.version`. Para un destino que necesite una dependencia nativa específica, registre el SHA-256 del archivo de la dependencia directa en `extensions["veroscript.native-dependencies"]`. La instalación, la composición del entorno y el despliegue validan la identidad del archivo seleccionado.

Tras actualizar Core en la misma plataforma, `install` revalida el grafo y confirma un archivo de bloqueo actualizado. Los archivos compatibles conservan sus versiones y resúmenes. `--locked` requiere el destino registrado en el bloqueo original.

## Transacciones y ciclo de vida

Prepare las instantáneas de código fuente y los datos generados, luego publique contenido inmutable y confirme requisitos, bloqueo, estado y propiedad con diarios recuperables. La preconfirmación revalida todas las entradas de planificación y la identidad del almacenamiento; conserve las ediciones externas y rechace los planes obsoletos. La recuperación y la reversión no deben heredar un token ya cancelado. Un lector debe rechazar una transacción incompleta.

Cada generación mantiene una concesión de archivo entre procesos. `clean` comprueba recibos, todas las configuraciones de destino, propiedad, contenidos y concesiones activas; conserva archivos modificados o ajenos. La recuperación puede recolectar generaciones huérfanas publicadas solo con recibos propios completos y metadatos de concesión. Los hosts gestionan por separado las áreas de preparación abandonadas. Los callbacks ofrecen acceso prestado síncrono; evite la reentrada en el mismo entorno. Las implementaciones nativas retienen concesiones de instantánea y módulo hasta sus destructores finales.

La reproducción de transacciones valida todo el diario (destinos permitidos únicos, datos de cadena o nulos y presupuestos por registro) y los bytes actuales de los archivos antes de escribir. Cada archivo debe coincidir con el valor `old` o `new` de su diario; cualquier otro contenido devuelve `recovery-conflict` y conserva el diario y la edición externa. La reproducción vuelve a comprobar en cada escritura y omite los valores ya restaurados. Si la reversión no puede continuar, `recovery-required` conserva la transacción pendiente. Haga una copia de seguridad de las ediciones externas, restaure un valor registrado coincidente, complete la recuperación y luego vuelva a aplicar las ediciones. `JournalRecoveryTests` cubre confirmaciones parciales, reversiones, archivos ausentes, registros mal formados, rutas duplicadas y ediciones durante la aplicación.

## Compilación de ganchos

`PackageInstallProcessing.cpp` utiliza los servicios públicos de compilación, control de análisis y VM de Core. `FLimits.HookConstantEvaluationLimits` se pasa a `FCompileOptions.ConstantEvaluationLimits` para cada compilación previa y de ejecución; es una política del host, no un campo JSON de paquete ni de archivo de bloqueo. Los límites de trabajo, profundidad de llamada, profundidad de expresión y memoria deben ser positivos; se admite caché cero. Mantenga la compilación bajo el plazo límite y la cancelación de la operación de paquete conservando el observador de análisis del llamador y el diagnóstico de cancelación. Las políticas en tiempo de ejecución de instrucciones, tiempo, memoria y valores numéricos siguen siendo independientes. `ConstantHookTests` cubre importaciones de código fuente y bibliotecas binarias, ramas genéricas descartadas, constantes `uint64` exactas, límites, cancelación única, reintento sin caché y desinstalación transaccional.

## Verificación

Compile `VeroScriptPackageManagerTests` y ejecute `VeroScriptPackageManagerCliTests` junto con `VeroScriptPackageManagerSdkTests`. Cubra orígenes inmutables, cachés sin conexión, resolución de destinos, uso opcional, archivos y nombres, credenciales acotadas, validación de idioma y formato, entradas tipadas y secretas, presupuestos de ganchos, transacciones interrumpidas, ediciones concurrentes, concesiones de limpieza, análisis nativo y registro estático/dinámico, JIT explícito y cierres desplegados. Ejecute el consumidor del SDK instalado contra un Core no coincidente como caso negativo; la aceptación por plataforma o dispositivo permanece separada.

```sh
cmake -S . -B build/package-manager -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DVEROSCRIPT_BUILD_PACKAGE_MANAGER=ON
cmake --build build/package-manager --config Release --target VeroScriptPackageManagerTests VeroScriptCli
ctest --test-dir build/package-manager -C Release --output-on-failure -R VeroScriptPackageManager
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
```

[Protocolo de registro](registry-protocol.md) · [Usuario](../../User/es-ES/index.md) · [Esquemas](../../../Schemas) · [Ejemplos](../../../Examples)

## Archivos de lista de dependencias

`PackageRequirements.cpp` expande los argumentos posicionales de instalación y `FRequest.RequirementFiles` antes de mutar el entorno. Conserve la validación UTF-8, la detección de ciclos de inclusión, los diagnósticos con origen y línea inicial y los presupuestos `MaxManifestBytes`/`MaxMetadataBytes`/`MaxFiles`/`MaxDependencyDepth`/`MaxEdges`. Fusione restricciones repetidas solo con orígenes y ajustes compatibles. Retenga los hashes de entrada y vuelva a comprobarlos antes de confirmar; una edición concurrente devuelve `requirements-changed`. El contenido de los archivos no puede habilitar ganchos ni alterar la política de registro. Cubra opciones cortas y largas de la CLI, solicitudes en C++, rutas locales anidadas y entrecomilladas, resolución restringida en registro y reproducción bloqueada o sin conexión. Los campos de protocolo y los valores de códigos de diagnóstico permanecen estables; las entradas de archivo son entrada de usuario y no catálogos de localización.

## Servicio de lista de dependencias

`FRequest.RequirementFiles` expone el mismo servicio solo de instalación que `-r` / `--requirement` de la CLI. Las rutas relativas de nivel superior requieren `Environment.WorkingDirectory`; las rutas anidadas usan su archivo contenedor. `Private/PackageRequirements.cpp` analiza las entradas antes de las escrituras de gestión y acota las lecturas UTF-8, inclusiones, entradas y metadatos agregados mediante `FLimits` / `FWork`. Los hashes de origen se comprueban antes de confirmar la instalación; no es necesario distribuir listas sin cambios junto a un proyecto bloqueado porque las dependencias y orígenes canónicos se almacenan en `veroscript-project.json` / `veroscript.lock`. Volver a usar `-r` explícitamente requiere que las listas seleccionadas y los orígenes de archivos locales sigan disponibles. No se requiere ningún cambio en Core, en los puntos finales del registro ni en la versión de formato. Incluya los [casos de lista de dependencias](../../User/es-ES/index.md) en la aceptación de biblioteca, CLI y SDK instalado.

## Integridad del entorno y de las salidas

La selección de solo lectura rechaza una primera instalación interrumpida incluso cuando no existe ningún registro de proyecto o estado. Un diario `committed` residual es legible solo después de validar su identidad, sus destinos y cada archivo actual frente a `new`; los lectores nunca lo eliminan. Calcule el presupuesto de la fase de diario más larga antes de la primera escritura.

La actualización en línea trata `signatures` del artefacto como metadatos de bloqueo inmutables. `pack` y `deploy` publican la salida preparada de forma atómica sin reemplazar un destino existente. Los archivos pueden usar un respaldo seguro mediante enlace duro; los directorios requieren soporte nativo de renombrado sin reemplazo. Las operaciones no admitidas fallan sin recurrir a sobrescritura.

La composición utiliza las aristas de dependencia verificadas de la instantánea, incluidos los grafos de despliegue con dependencias solo de compilación omitidas. Los paquetes procesados requieren configuración coincidente y el contexto de dependencias seleccionado completo. Los cargadores nativos sin procesamiento de instalación requieren identidades inmutables coincidentes únicamente para los proveedores de bibliotecas externas a los que realmente hacen referencia. En caso contrario, devuelva `combine-processing` e instale el grafo deseado conjuntamente. Las dependencias de script no relacionadas no invalidan un cargador.

Los despliegues conservan la configuración de cada paquete tanto en el valor del paquete como en la instantánea del proyecto, incluso cuando se reutilizan como superposición. Los directorios de salida de despliegue aceptan un separador final. `list` y `show` rechazan una primera instalación interrumpida incluso antes de crear el estado. Antes de confirmar, verifique cada registro de gestión escrito y retenido sin más callbacks del host, manteniendo el plazo límite original. La reversión conserva las ediciones externas; los conflictos con registros escritos conservan el diario de recuperación.

## Integración de aplicaciones y compilación

`VeroScriptPackageRuntime` exporta la carga de entornos congelados, el registro de recursos/extensiones nativas y el consumo de despliegues sin curl, resolución, instalación, ganchos ni publicación. El gestor completo lo enlaza. El decodificador de artefactos opcional de Core puede suministrarse mediante `FClientOptions.ArtifactDecoder` para la confianza de archivos y mediante `FCoreEnvironmentOptions.ArtifactDecoder` para importaciones de bibliotecas protegidas. Las claves nativas y los callbacks nunca se serializan en archivos de bloqueo. El consumo de archivos firmados sin un servicio de confianza coincidente falla. Una política configurada de firma obligatoria también rechaza entradas sin firmar. Los aciertos en caché están sujetos a esa misma verificación antes de la extracción.

El despliegue exporta el uso en tiempo de ejecución de forma predeterminada; las aplicaciones de código fuente conservan explícitamente el uso en tiempo de ejecución y de compilación. La publicación de despliegues y los consumidores cooperan mediante `AcquireDeploymentDirectoryLease`; los publicadores deben mantener una concesión exclusiva para el reemplazo y los consumidores retienen concesiones compartidas. Los enlaces y recursos nativos retienen sus propietarios de entorno inmutables. `Build::FServices` suministra tanto el callback `Deploy` como `LeaseDeployment` y nunca invoca `install` como respaldo.

### Cambios en el backend del registro para distribuciones firmadas

Los puntos finales existentes permanecen sin cambios: búsqueda, detalles de paquete/versión, descarga de artefactos, asignación/PUT de carga y publicación por adición. Añada el campo opcional `signatures` del artefacto con la matriz común no vacía de hasta 16 registros. Cada registro vincula el tipo `distribution`, el SHA-256 final del archivo, la longitud decimal canónica en bytes, el algoritmo y el ID/versión de clave pública. La misma matriz se envía en la asignación de carga y en la publicación, se devuelve en los registros de artefacto de versión, se persiste en registros de recuperación y bloqueo y se conserva a través de réplicas. No se envían claves privadas. Las firmas omitidas difieren de una matriz nula o vacía no válida.

El servidor debe calcular por sí mismo la longitud y el resumen del archivo, validar la estructura del registro y la vinculación del sujeto, conservar los registros exactamente y mantener inmutables el resumen, la longitud, el manifiesto, el destino, los requisitos y las firmas de un artefacto existente. La adición a la misma versión sigue requiriendo metadatos de paquete idénticos y destinos disjuntos, rechaza atómicamente cualquier solapamiento y utiliza la clave de idempotencia existente. La confirmación de recuperación incluye las firmas; omitirlas o reemplazarlas no constituye una confirmación exitosa. La autenticación y autorización del publicador siguen siendo independientes de la confianza de firma del cliente. Los backends no compatibles deben rechazar claramente el campo opcional en lugar de descartarlo en silencio. Los contenedores de distribución de instalación siguen siendo ZIP estándar; el registro no acepta implícitamente contenedores de aplicación.

CLI: `veroscript install name --application-options /absolute/trust-options.json` configura el servicio nativo opcional. Las opciones del host usan el esquema de Application y rutas absolutas; `requireSignature` es una política del consumidor. Los archivos locales usan `<archive>.sig.json`. Las instalaciones por URL directa no adivinan una segunda URL de descarga para firmas; use metadatos de artefacto del registro o descargue localmente el archivo y su archivo adjunto suministrado explícitamente. Los ganchos de instalación siguen autorizándose por separado.

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md) · [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
