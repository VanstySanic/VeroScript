# Documentación para desarrolladores — JetBrains

Las responsabilidades compartidas de editor/nativo y el mantenimiento localizado se mantienen en [Integración común de editores](../../../../../../../../Resources/Docs/Developer/es-ES/editors.md).

Utiliza `VeroScriptBundle` / `DynamicBundle` con recursos `.properties` localizados. Valida los marcadores de posición `MessageFormat` y los apóstrofos escapados, incluida la sustitución real de argumentos cuando se permita la ejecución.

Utiliza JDK/JVM 21, Gradle 9.5.0, Kotlin 2.4.0 e IntelliJ Platform plugin 2.19.0. Compila contra Rider 2026.1.2 para la integración opcional de autocompletado de Rider. Tanto IntelliJ IDEA como Rider usan el mismo archivo, con compilación mínima `261.24374.151` y rama superior `262.*`. Establece `VEROSCRIPT_TEST_RUNTIME` en las herramientas extraídas actuales para pruebas nativas; dejarlo sin establecer implica omisiones explícitas. El valor opcional `VEROSCRIPT_TEST_JIT_BACKEND` habilita pruebas reales de selección de módulos. Las comprobaciones de estructura del SDK y un ZIP empaquetado no sustituyen la aceptación de la interfaz de Rider.

```sh
./gradlew test verifyPluginProjectConfiguration verifyPluginStructure buildPlugin
./gradlew verifyPlugin
```

`gradlew.bat` (Windows) · `bash ./gradlew` (Linux) · `-PlocalIdePath=/absolute/path/to/Rider`

[Estándares](../../../../../../../../Resources/Docs/Standards/es-ES/GENERAL.md)

Las regresiones nativas cubren autocompletado de espacios de nombres/miembros de `std::memory`, grafía fuente, hover, diagnósticos y delta de tokens semánticos sin cambios. Las pruebas DAP usan el transporte LSP4J del complemento para expandir búferes/vistas y relojes, rechazar escrituras en campos de inspección y verificar la preservación de identidad con invalidación de referencias tras avanzar paso a paso. Los números de metadatos siguen siendo cadenas de protocolo; `variablesReference` es un manejador opaco, no una dirección de memoria.

Para variables con conteo de hijos, solicita páginas DAP acotadas y finaliza la expansión en una respuesta corta. Sin conteos, obtén una instantánea completa y pagínala localmente; una respuesta de 100 elementos por sí sola no demuestra compatibilidad con paginación. Condiciona tanto las respuestas asíncronas como los callbacks de páginas en caché a la generación de pausa actual y al tiempo de vida del nodo. Las pruebas de regresión cubren listas vacías, 99/100/101/250 hijos, respuestas cortas, instantáneas reanudadas y una matriz real de 100 elementos del Runtime.

Los cuadros emergentes pasivos del depurador solo rastrean editores en el proyecto de la sesión. Los fallos de continuar, avanzar paso a paso y pausar se aplican únicamente a la generación del comando; los fallos expirados no afectan a detenciones más recientes. Un fallo de pausa actual se informa sin desconectar, mientras que la pérdida de transporte sigue finalizando la sesión de forma independiente. Los entornos de prueba de protocolo y ventanas emergentes cubren estos límites, incluidos ambos órdenes de llegada de una respuesta de fallo de pausa y una notificación de detención.

Las regresiones de alias exportados cubren `export using` y `export typedef` mediante una fachada fuente, incluidos autocompletado, exclusión de alias privados, hover y navegación a definición. Run/Check de CLI también ejercitan una fachada que importa un `.vslib` compilado por el mismo Runtime. Estas son pruebas nativas de protocolo/proceso, no aceptación de la interfaz de Rider.

El analizador léxico local sigue la palabra clave `constexpr` del núcleo. Las variables DAP cuyos `presentationHint.attributes` contienen `readOnly` no ofrecen modificador; otros atributos de presentación no cambian la capacidad de escritura, y las capacidades del host/dominio siguen gobernando la edición. Los casos de regresión cubren límites de palabras clave e hijos de variables de solo lectura, escribibles y con otras anotaciones.

## Extensiones de compilación y fuentes generadas

Los valores `column` de marco `stackTrace` de DAP ya usan UTF-16 basado en uno, incluidos archivos locales, instantáneas con `sourceReference` positivo y dominios activos. Cuando el texto de línea del editor está disponible, el cliente solo cambia la base a cero, acota la posición a esa línea y evita dividir pares sustitutos; no debe volver a convertir desde bytes UTF-8. Los casos de regresión de coordenadas y controlador cubren texto CJK, caracteres suplementarios y CRLF.

Las referencias de código fuente de depuración se resuelven asíncronamente antes de presentar marcos de pila iniciales o paginados. Almacena en caché archivos inmutables de solo lectura por referencia positiva dentro de una conexión, incluso cuando también se proporciona una ruta local. Mantén las instantáneas fuera de las operaciones de proyecto y de LSP. Los fallos de código fuente preservan la detención; las comprobaciones de generación rechazan detenciones retrasadas, y la eliminación libera la caché. Las regresiones nativas cubren importaciones fuente del compilador, autocompletado/hover/navegación generados y entrada paso a paso en cuerpos generados, además de macros públicas importadas. Las herramientas independientes descubren importaciones fuente del compilador; los registros de procesamiento nativo y `ModuleEnvironment` son opciones de API de host, no ajustes JSON de inicialización de LSP. Las solicitudes de código fuente fallidas se eliminan de la caché para que cargas posteriores de la pila puedan reintentarlo; las referencias duplicadas dentro de una página de pila se obtienen una sola vez.

El complemento inicia un LSP independiente con las raíces de proyecto de Rider. Para destinos de navegación `veroscript-module:` negociados, solicita `veroscript/moduleSource` con el URI original en la conexión propietaria. El cliente valida la instantánea antes de mostrar un archivo de solo lectura y la excluye de la sincronización de documentos. Los destinos expirados requieren navegar de nuevo.

La coincidencia de anotaciones permanece en Tooling/Core; el cliente conserva la grafía fuente y las etiquetas del servidor. Las regresiones nativas cubren cambiar la política `caseSensitive` de una definición de catálogo sin reiniciar, anotaciones del compilador con mayúsculas y minúsculas mixtas en LSP/DAP, autocompletado de `matches_name`/`case_sensitive` y etiquetas de parámetros invocables. Un entorno de pruebas de protocolo de dominio también cubre un evento de detención que llega antes de la respuesta de conexión, incluida la disponibilidad de capacidades y la reanudación posterior.

## Presentación del editor

El analizador léxico sin procesar del editor sigue la continuación de comentarios de línea de preprocesador usando fronteras inmediatas barra invertida-LF/CRLF; los espacios horizontales finales no continúan una línea. Las pruebas de regresión cubren reinicio de tokens, rangos truncados, conteos lineales de lectura de caracteres, resaltado GUI en línea y Enter en bloques vacíos tras comentarios y directivas completadas. Las regresiones nativas de LSP cubren cadenas anidadas invocables, genéricas, alias, matriz/mapa y receptor implícito, incluido el sombreado privado. Las regresiones DAP conservan la inspección de variantes de solo lectura e hijos de relojes mientras mantienen editables las variables locales no relacionadas.

El destino de documentación usa el transporte LSP público de forma asíncrona, adapta únicamente los encabezados Markdown reconocidos y conserva las firmas y descripciones del servidor. El destino hover nativo está deshabilitado para este descriptor a fin de evitar destinos duplicados. Las marcas de documento, la validez de archivos y el estado del cliente rechazan resultados obsoletos; la cancelación se propaga. El renderizador Markdown del IDE proporciona bloques de código con tema. Las ventanas emergentes de valores de depuración permanecen separadas. Solo se fusionan los metadatos localizados reconocidos de tipos integrados adjuntos a categorías de tipos nativos en todas las secciones de resultado del servidor; los alias fuente y los ejemplos cercados conservan su contenido.

El delegado de Enter realiza un único reemplazo dentro del comando del IDE, preservando deshacer y usando la sangría del proyecto. Las comprobaciones léxicas excluyen comentarios y cadenas; las directivas, encabezados continuados, selecciones, múltiples cursores y el análisis más allá del primer 1 MiB, incluido el sufijo de la línea actual, recurren al Enter ordinario. La preferencia de llaves del proyecto no reinicia LSP. El formateo completo/por rango y los diagnósticos siguen siendo propiedad del servidor. Las pruebas cubren renderizado, invalidación de resultados asíncronos, ubicación del cursor, deshacer y diagnósticos nativos desde funciones incompletas hasta completadas. La aceptación de la interfaz de Rider sigue siendo un paso independiente.

## Configuración contextual

Los productores contextuales aceptan archivos locales guardados y normalizan su plantilla heredada
a Run/Check. Limpian campos exclusivos de conexión y, para Check, argumentos de script,
entrada y rutas JIT, conservando la configuración compatible de directorio de trabajo/entorno/compilador.
Check siempre pasa `--backend=vm` sin cambiar la preferencia de backend de Run
guardada. La validación de configuración propaga la cancelación del IDE sin cambios en lugar
de mostrarla como error de configuración.

<a id="rider-platform-sdk"></a>

Cuando `localIdePath` está ausente, ambos proyectos Rider resuelven el archivo SDK multi-SO con `rider(platformVersion) { useInstaller = false }`; un instalador de plataforma no es el SDK de desarrollo. `-PlocalIdePath=<directory>` selecciona en su lugar un IDE local existente. Mantén los requisitos fijados de Rider/rama de compilación, dependencia de complemento y JDK anteriores, y cualifica cada SO de destino por separado.

## Protocolo de host preparado

Los modos adicionales de configuración `preparedLaunch` y `preparedProgramAttach` conservan los valores y predeterminados heredados de `run`/`check`/`attach`. Ambos usan propiedad de host TCP. Después de que initialize devuelva explícitamente la capacidad booleana correspondiente, envía únicamente `launchMode: "prepared"` o `attachMode: "program"`, más el `ownerId` y `programId` exactos. No heredes semántica de proyecto, no resuelvas herramientas locales ni guardes documentos para estos destinos. Una capacidad preparada ausente/falsa/no booleana o distinta rechaza la operación antes de cualquier solicitud al destino. No se permite ningún respaldo de carga ordinaria.

Analiza los metadatos nativos para ambas respuestas de destino. `veroscriptHostId` debe coincidir con el propietario solicitado, `veroscriptProgramId` debe coincidir con el programa y se requiere un ID de dominio no vacío. Preserva las revisiones opacas. Las operaciones controladas por capacidades, detenciones tempranas, cancelación y cierre siguen las sesiones de dominio; la desconexión establece `terminateDebuggee=false` por defecto. Registra `veroscriptCoroutine` una sola vez, consumiendo notificaciones de actividad sin cambiar la generación de pausa ni la selección de marco. Las regresiones de protocolo cubren la matriz de capacidades, fallos de identidad, argumentos restringidos, cancelación y comportamiento heredado. Los entornos de prueba de protocolo sin procesar no ejecutan una VM. Cualifica el complemento distribuido y el Runtime real por separado; cambia la línea base verificada de Runtime solo después de que pase el candidato formal correspondiente.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](../../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
