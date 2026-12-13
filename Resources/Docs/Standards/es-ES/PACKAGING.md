# Normas de empaquetado y publicación

Ámbito de aplicación: [desarrollo y contribución al proyecto VeroScript](README.md). Esta norma define las colecciones oficiales de publicación, las compilaciones candidatas y la aceptación de publicación; no altera las licencias ni los métodos de empaquetado de proyectos externos.

## Estado de la norma y de la implementación

El diseño de directorios, las categorías y los nuevos formatos ya están implementados mediante el registro unificado de productos y los scripts de publicación; la planificación pura y las regresiones estáticas no sustituyen una compilación real exitosa ni la verificación de integridad de la carga útil; la aceptación de ejecución en destino y del ciclo de vida de instalación registra por separado los resultados reales, incluidos fallos y pruebas no ejecutadas. Solo se acepta el nuevo contrato; no se ofrece compatibilidad con formatos antiguos, conversión, doble escritura ni migración; se limpian los artefactos antiguos y se reconstruye todo desde el código fuente.

La implementación debe mantener sincronizados el registro de productos, la resolución de versiones, la planificación estática, los productores, las cargas de instalación, los manifiestos, la validación, las transacciones de publicación, la limpieza y la CI. Los formatos utilizan un `schemaVersion` explícito y los nuevos lectores solo aceptan el nuevo contrato; los formatos antiguos se rechazan de forma segura sin conservar ramas de compatibilidad. Las versiones de producto y las versiones de formato son independientes; las versiones de producto se rigen por el registro de publicación. Consulta el punto de entrada de implementación en [diseño de publicación](../../../../VeroScriptInstaller/Resources/Docs/Developer/es-ES/release-layout.md). El antiguo `migrate-layout` no forma parte del nuevo flujo.

## Directorios y responsabilidades

La raíz oficial es `Release/` bajo la raíz del código fuente y no depende de que el directorio contenedor se llame `Script` o `VeroScript`. Al mover o renombrar el directorio de trabajo basta con conservar las rutas relativas internas; las cachés de compilación se reconstruyen según sus dependencias de ruta. Los candidatos, cachés de compilación y registros de aceptación se ubican en un directorio temporal dedicado fuera de `Release/`.

```text
Release/
  release-index.json
  indexes/<target>.json
  Runtime/<target>/<version>/
  CoreSDK/<target>/<version>/
  Interop/<target>/<version>/
  Resources/any/<version>/Resources/
  Modules/
    Execution/{Jit,Vm}/<target>/<version>/
    Network/{Json,Network,Http,WebSocket,P2P}/<target>/<version>/
    Network/Backend/{Boost,Curl,DataChannel}/<target>/<version>/
    Multimedia/{Platform,Graphics,Audio,Image,Font,Gui,Media,CEF,WebView,GuiMedia,GuiCEF,GuiWebView}/<target>/<version>/
    Multimedia/Backend/{Sdl3,Stb,FontBackend,RmlUi,MediaGStreamer,WebViewBackend}/<target>/<version>/
  Extensions/
    Language/{Cpp,CSharp,Python,JavaScript,TypeScript,Lua,Rust,VisualBasic,Java}/<target>/<version>/
    Editor/VSCode/{VSCode,GuiVSCode}/<target>/<version>/
    Editor/JetBrains/{JetBrains,GuiJetBrains}/<target>/<version>/
    Platform/Mobile/{Android,iOS}/<target>/<version>/
    Platform/WebAssembly/<target>/<version>/
```

`<business-route>` incluye la ruta de categoría registrada y el nombre del producto/área; `<target>` indica el alcance de distribución, que puede ser un destino nativo/móvil, `any` o `wasm32`, no el equipo de compilación. `{A,B}` indica directorios separados.

Cada directorio de versión de producto crea solo las categorías realmente necesarias, con el manifiesto y el resumen en la raíz del directorio de versión:

| Ruta | Uso |
| --- | --- |
| `archives/` | Archivos de distribución de tiempo de ejecución para despliegue directo tras descomprimir |
| `sdks/` | Archivos de SDK con interfaces de desarrollo, exportaciones de compilación y dependencias necesarias |
| `packages/` | Paquetes de ecosistema como `.vspkg`, `.vsix`, ZIP de complementos, `.nupkg`, wheel, sdist o AAR |
| `installers/` | Instaladores de productos compatibles y su envoltorio de descarga elegido |
| `symbols/` | Paquetes de símbolos del producto correspondiente, incluido `.snupkg` |
| `Resources/` | Árbol suelto de `Assets`, `Docs`, `Scripts` y `Examples` usado exclusivamente por el producto `Resources` |
| `release-manifest.json`, `checksums.txt` | Manifiesto y sumas de verificación de ese producto, alcance y versión |

La categoría se determina por el propósito y el rol en el manifiesto, no solo adivinando por la extensión de archivo. Los paquetes de ecosistema no se vuelven a envolver mecánicamente en un ZIP con el mismo contenido; los SDK que requieran encabezados o recursos de compilación adicionales pueden conservar archivos empaquetados. Los envoltorios de descarga Unix conservan permisos de ejecución y los enlaces de bibliotecas necesarios; de forma predeterminada se mantiene una única forma de descarga por instalador, y solo se publican a la vez el archivo sin comprimir y el comprimido cuando existe una necesidad independiente real. Las rutas internas de instalación dentro del instalador no cambian automáticamente por la clasificación de directorios de publicación.

`Runtime`, `CoreSDK`, `Interop` y `Resources` se sitúan directamente en la raíz de la colección; `Cpp`, `CSharp`, `Python`, `JavaScript`, `TypeScript`, `Lua`, `Rust`, `VisualBasic`, `Java`, `WebAssembly`, los cuatro productos de editores y `Android`/`iOS` se sitúan en `Extensions`; los backends de ejecución, red y multimedia se sitúan en `Modules`. El cliente gestor de paquetes se distribuye con `Runtime`/`CoreSDK` y no crea un producto independiente. El registro debe cubrir nuevos productos, dependencias, roles, capacidades de destino y motivos de exclusión; la integridad se evalúa según el destino y perfil de publicación seleccionados, sin exigir que todas las plataformas incluyan todos los productos.

Los nombres de directorio son fijos: `archives`, `sdks`, `packages`, `installers`, `symbols` e `indexes` van siempre en plural. `Modules`, `Extensions` y las categorías `Execution`, `Network`, `Multimedia`, `Language`, `Editor`, `Platform` y `Backend` conservan la ortografía del código fuente; los ID de producto y nombres de paquete permanecen estables.

## Alcance de destino y artefactos compartidos

Los artefactos nativos se distinguen por sistema operativo y arquitectura, como `win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64` y `macos-arm64`. Otras arquitecturas registradas deben declarar igualmente su perfil real de publicación admitido; no puede inferirse que toda la publicación esté disponible solo por figurar en el registro. `android` es una distribución multi-ABI; `ios` abarca dispositivo físico y simulador, e iPadOS utiliza el mismo SDK; el SDK de WebAssembly usa `wasm32`, mientras que su instalador anfitrión sigue perteneciendo al destino anfitrión.

`any` indica una ubicación de distribución compartida no dividida por un único destino nativo. Puede utilizarse tanto para archivos puramente independientes de plataforma como para un mismo paquete de ecosistema que cubre múltiples destinos, pero debe declarar con precisión `supportedTargets`, ABI, TFM, dependencias de ejecución y limitaciones. `any` no significa que cualquier plataforma sea compatible; el AAR multi-ABI de Android y el XCFramework de iOS siguen perteneciendo a sus respectivas plataformas.

Las distribuciones compartidas se almacenan una sola vez por producto y versión, y cada destino las reutiliza mediante referencias en el manifiesto. Los cuatro complementos de editores actuales, los `Resources` independientes de plataforma, el sdist limpio de Python, las distribuciones de ecosistema de lenguajes de escritorio (`JavaScript`, `TypeScript`, `Lua`, `Rust`, `VisualBasic`, `Java`) y el mismo paquete NuGet de C# que cubre Android/iOS usan la ubicación compartida `any`; las distribuciones móviles de lenguajes distintas de `Rust` usan su respectivo alcance móvil de sistema operativo (`android` o `ios`). El SDK JS/WASM de WebAssembly se genera una vez y se reutiliza; no se debe marcar un instalador nativo como paquete genérico. Los productos mixtos pueden tener a la vez directorio `any` y directorios de destino nativo; por ejemplo, el sdist de Python está en `any` y los wheels se distribuyen por plataforma y ABI reales.

Solo se fusionan artefactos duplicados cuando coinciden producto, versión, propósito, alcance admitido, dependencias, contrato ABI y el resumen final del archivo. Compartir nombre o extensión no justifica la deduplicación. Los archivos compartidos generan primero bytes canónicos únicos según un contrato de generación explícito y después producen el manifiesto, firmas y resúmenes; los archivos de texto propios usan UTF-8/LF conservando el BOM necesario y las excepciones de scripts batch. Los binarios, archivos firmados, originales de terceros y datos de prueba sensibles a bytes no se reescriben mecánicamente. La distribución oficial no depende de enlaces simbólicos ni duros entre directorios para referenciar paquetes compartidos.

Los instaladores independientes, wheels y SDK sin conexión siguen incluyendo sus dependencias de ejecución declaradas. La capacidad de uso autónomo dentro de cada archivo prevalece sobre la deduplicación en disco; no se deben mover bibliotecas necesarias a un directorio vecino de `Release` suponiendo que quien descarga dispone de ese directorio.

Los alcances admitidos se registran por separado: `supportedTargets` describe los destinos reales de la carga útil y `consumerTargets` describe los destinos de publicación autorizados a referenciarla; por ejemplo, un SDK `wasm32` puede ser referenciado por índices de publicación nativos anfitriones. Al combinar productos nativos y distribuciones compartidas, se conservan las versiones reales del ecosistema y no se mezclan versiones incompatibles.

## Versiones independientes y dependencias

Cada producto y cada destino pueden tener versiones independientes; `ReleaseVersions.json` proporciona la configuración predeterminada, no una versión única obligatoria para toda la colección. Las distribuciones compartidas también tienen su propia versión explícita y las actualizaciones de una plataforma no deben sobrescribir silenciosamente contenido compartido que aún referencien otros destinos. Los índices fijan la versión realmente seleccionada y el resumen del manifiesto, sin resolver implícitamente «latest». NuGet, wheel, sdist, complementos y binarios conservan su versión real; se prohíbe renombrar archivos o falsificar etiquetas de plataforma.

La versión nativa, la versión de producto, la ABI pública, la identidad de compilación y la versión de formato de paquete se registran por separado. Las dependencias entre `Cpp`/`Core`, complementos adicionales de GUI/complemento base y módulos se verifican según versión real, ABI, identidad de compilación o resumen de biblioteca. Una misma identidad de paquete ya publicada externamente no debe sustituirse silenciosamente por contenido diferente; reconstruir candidatos locales no publicados exige actualizar resúmenes y repetir la aceptación afectada, manteniéndose la necesidad de una estrategia clara de versionado de productos.

Cuando las nuevas series de formatos de datos de VeroScript adopten `major.minor.patch`, el número de parche comienza en `1`. Las ABI existentes y los protocolos de servicio continúan siguiendo sus propias reglas de versionado.

Una misma identidad de paquete de ecosistema debe corresponder a un contenido único; no se deben colocar paquetes NuGet o sdist distintos con el mismo ID/versión en varios directorios de plataforma confiando en el nombre del directorio para distinguirlos. Las diferencias multiobjetivo se expresan con TFM, RID, ABI o etiquetas de plataforma propias del ecosistema; si no pueden combinarse, debe definirse explícitamente una identidad de distribución distinta sin romper el contrato de ID y versión existente.

Antes de sellar un manifiesto compartido `any` o `wasm32`, deben reunirse todos los artefactos compartidos. Cuando cambie el contenido de una combinación gestionada de producto, alcance y versión, debe usarse una nueva versión de producto. Esto también se aplica al añadir o eliminar símbolos opcionales y al modificar el alcance de compatibilidad declarado.

Para artefactos locales aún no distribuidos, tras limpiar explícitamente las salidas locales antiguas se puede reconstruir de forma limpia con la versión registrada. Las entradas locales no distribuidas de `Resources/any` también pueden sustituirse en el sitio mediante `--rebuild-local-resources`, usando un candidato completo exclusivo de `Resources` y actualizando en la misma transacción todos los índices que la referencien, para luego verificar los nuevos resúmenes y revalidar la aceptación afectada. Los paquetes ya distribuidos a usuarios conservan su contenido original bajo esa versión.

Los manifiestos `any`/`wasm32` no registran la versión nativa del equipo anfitrión que publica. El contexto de versión nativa de C# se registra en la entrada de producto de cada índice de destino, y la identidad del paquete compartido queda determinada por su propio contenido y contrato.

## Índices, manifiestos y referencias

`release-index.json` usa la versión de formato **1** con identificador de producto `VeroScript Release Set`; `indexes/<target>.json` usa la versión **5** y el `release-manifest.json` de cada producto usa la versión **3**. Los manifiestos de candidatos temporales usan la versión **2** y el identificador `VeroScript Release Candidate`. `checksums.txt` se genera por producto, alcance y versión. El array `manifests[]` de cada producto en el índice registra alcance, versión real, ruta relativa y SHA-256 elemento por elemento; las categorías y roles de artefacto proceden del registro unificado de productos.

El archivo raíz `release-index.json` es el punto de entrada de la colección y registra la versión de diseño/formato, el identificador de generación y las rutas relativas y SHA-256 de cada `indexes/<target>.json`, sin afirmar que todos los productos compartan una única versión. Cada índice de destino registra de forma independiente su selección actual; los índices compartidos gestionan las distribuciones compartidas.

Un mismo producto dentro de un índice de destino puede referenciar varios manifiestos de producto, por ejemplo el manifiesto de wheel del destino y el manifiesto `any` de sdist para Python. Cada referencia debe incluir explícitamente `target`, `version`, la ruta relativa del manifiesto y el SHA-256; no debe mantenerse la antigua suposición de «un producto solo tiene un manifiesto del mismo destino». Distintos productos y destinos pueden seleccionar versiones de forma independiente; los componentes compartidos y nativos combinados para un mismo producto en un mismo índice de destino deben mantener coherencia de versión de ecosistema/producto y superar conjuntamente las validaciones de compatibilidad e integridad.

El manifiesto de producto debe registrar producto, alcance de distribución, versión real, identidad de compilación/código fuente, `supportedTargets`, dependencias, roles e inventario completo de archivos. Cada archivo incluye al menos ruta relativa clasificada, tamaño y SHA-256; los artefactos nativos registran sistema operativo, arquitectura, ABI, versión mínima de sistema/API, cadena de herramientas y segmentos (*slices*) incluidos, mientras que los paquetes de ecosistema añaden condiciones de selección necesarias como ABI de Python o TFM. `checksums.txt` se genera a partir del mismo inventario. La selección de destino, rutas de archivo, metadatos de ecosistema e identidad binaria deben ser coherentes.

Todas las rutas se resuelven respecto a su raíz establecida: los archivos del manifiesto respecto a la raíz de versión del producto y las rutas de manifiesto en el índice respecto a la raíz de `Release`. Se rechazan recorridos de ruta (`..`), rutas absolutas, escapes por enlaces, alias por mayúsculas/minúsculas o nombres reservados, entradas duplicadas, archivos desconocidos y ciclos de referencia. Las referencias entre alcances solo pueden apuntar a manifiestos gestionados que admitan ese destino; la validación completa de publicación cubre todo el cierre de dependencias y referencias sin adivinar contenidos por el nombre del directorio.

El inventario cubre los artefactos reales y recursos sueltos, excluyendo el propio manifiesto y `checksums.txt` para evitar autorreferencias de resumen; el índice superior fija el resumen del manifiesto y la entrada raíz fija el resumen del índice. Los archivos sueltos y archivos comprimidos deben registrar o verificar según su formato el tipo de archivo, los permisos de ejecución y los enlaces relativos seguros de bibliotecas; no basta comparar contenido de archivo ordinario perdiendo la ejecutabilidad. La verificación de resúmenes no sustituye la identidad del publicador ni una política real de firma.

El índice debe distinguir entre componentes seleccionados publicados y una publicación completa de toda la plataforma. Registra el conjunto de productos requerido por el perfil, elementos faltantes, estados parciales y elementos no aceptados; el éxito de un solo componente no certifica toda la plataforma. Los destinos sin artefactos oficiales no deben fabricar índices exitosos; sus carencias de compilación o aceptación permanecen en el informe del candidato.

## Carga útil funcional y paquetes fuente

`Runtime`, `SDK`, `Extensions`, `Modules` y los instaladores incluyen de forma predeterminada únicamente funcionalidad, recursos de ejecución, metadatos y avisos legales; no incluyen README, manuales, tutoriales, ejemplos, pruebas, pruebas de rendimiento ni registros históricos. `Resources` centraliza la documentación integrada `User` y los recursos asociados; `Standards` es solo para desarrollo y contribución y se entrega mediante la documentación `All`, sin entrar en `User` ni en paquetes funcionales. Se conservan licencias, `NOTICE`, localización necesaria, iconos, gramáticas, fragmentos de código y datos de ejecución. Las herramientas de generación de iconos en desarrollo como Node.js/Sharp no pasan a ser dependencias de ejecución de Runtime/SDK.

El archivo `extension/readme.md` en la raíz del VSIX de VS Code forma parte de los metadatos de la ficha de la extensión. Este archivo de presentación específico puede incluirse en el paquete, debe coincidir con el texto canónico del README del módulo y enlazar a recursos del paquete o guías en línea. Otros README, manuales y directorios `Developer`/`Tutorials` siguen fuera de los paquetes funcionales.

Ningún módulo bajo `Modules` —incluido `Jit` y futuros módulos— genera un instalador de producto independiente; los símbolos de depuración se distribuyen en su paquete de símbolos por producto. El instalador no ofrece opciones para instalar documentación o ejemplos, y siguen vigentes el asistente paginado fijo y las reglas de propiedad; desmarcar o desinstalar asociaciones de archivos opcionales, iconos o `PATH` limpia únicamente los ajustes propiedad de esa instalación.

`sdist` es una excepción explícita de distribución de código fuente compilable: debe incluir el código fuente mínimo, encabezados, scripts de compilación, metadatos y avisos legales necesarios para compilar desde un directorio descomprimido independiente, sin notas ni ejemplos ajenos a la compilación. El empaquetado debe excluir y comprobar `.cxx`, `.gradle`, `.externalNativeBuild`, cachés de CMake, archivos objeto, artefactos compilados y rutas locales; no debe depender únicamente de `.gitignore` ni de que el espacio de trabajo actual esté limpio por casualidad. Deben verificarse los miembros reales del archivo y, cuando proceda, recompilar consumidores desde el paquete fuente independiente.

Instalar un módulo, habilitar un paquete y seleccionar un backend de ejecución o proveedor de servicios son operaciones distintas. La configuración del anfitrión sigue las reglas unificadas de omisión/`auto`/`none`/selección explícita; `auto` puede elegir automáticamente entre candidatos compatibles instalados y habilitados. La publicación o instalación debe preservar la configuración de backends y las desactivaciones del anfitrión, sin introducir silenciosamente `Jit` ni proveedores opcionales en la carga útil base de `Runtime`/`CoreSDK`.

Los iconos proceden del directorio oficial `Assets` y del manifiesto automático de recursos; los nuevos archivos se incorporan al control de versiones y a las entradas de CI sin fijar un recuento histórico de archivos. Los recursos binarios u originales como SVG/PNG/ICO/ICNS se verifican archivo por archivo respecto al origen; los iconos referenciados en instalación deben estar en rutas estables de la carga útil del producto. Tras modificar iconos incrustados, recompila el ejecutable o instalador que los referencia en lugar de sustituir un ICO externo; las asociaciones de archivos, el refresco y la desinstalación siguen el contrato de propiedad del instalador.

La validación del código fuente también comprueba fotograma a fotograma los iconos incrustados en los ejecutables Windows de CLI, Runtime, lanzador, LSP, DAP e instalador, incluso al reutilizar compilaciones. Los PNG de producto declarados en VS Code se validan directamente frente a los recursos oficiales.

## Android, iOS y SDK de módulos

El SDK principal de Android integra núcleo/Interop, adaptación común Mobile, JNI, AAR, biblioteca estándar, recursos necesarios y licencias; el SDK principal de iOS integra las adaptaciones estáticas correspondientes y XCFramework. La capa común Mobile no constituye un producto independiente que el usuario deba instalar aparte. El SDK principal no incluye automáticamente todos los módulos opcionales por ese motivo.

`Modules/<category-route>/<business>/<android|ios>/<version>/sdks/` es la distribución opcional de desarrollo nativo CMake de ese módulo; no es otro SDK principal de Android/iOS ni equivale a un `.vspkg` de escritorio. Conserva los encabezados necesarios, exportaciones CMake y el cierre de dependencias declarado, registrando por separado las dependencias integradas y externas para evitar conflictos o enlaces duplicados dentro de la misma aplicación. La existencia del AAR principal no justifica eliminar la API C++ ni el soporte de desarrollo del módulo que deban ofrecerse de forma independiente.

Una publicación móvil completa debe cubrir los contratos de adaptación de plataforma, `CoreSDK`, `Cpp`, `Interop`, `Vm`, `CSharp`, `Python` y los módulos opcionales o distribuciones móviles de lenguajes seleccionadas (`JavaScript`, `TypeScript`, `Lua`, `Rust`, `VisualBasic`, donde los paquetes móviles distintos de `Rust` usan su respectivo alcance `android`/`ios`). Las aplicaciones normales consumen el SDK principal y los módulos que realmente necesitan sin tener que descargar todas las distribuciones de desarrollo. Android incluye actualmente `arm64-v8a`/`x86_64`; iOS incluye `device-arm64`, `simulator-arm64` y `simulator-x86_64`. Verifica binarios reales y enlace de consumidores segmento por segmento; una misma CPU no implica el mismo sistema operativo ni la misma ABI de dispositivo físico/simulador. iOS excluye el JIT nativo no disponible sin simular compatibilidad renombrando archivos.

Los paquetes multiobjetivo de C# se seleccionan realmente según TFM, bibliotecas nativas y recursos; Python se selecciona según la matriz CPython declarada y los segmentos móviles. Utiliza versiones compatibles de .NET, Xcode, NDK y dependencias de destino; registra por separado la versión de compilación del SDK y la versión mínima de sistema ejecutable.

## Compilación cruzada y aceptación

La canalización debe distinguir entre comprobación previa de código fuente/configuración, compilación real, ensamblado de candidatos, validación estática, aceptación de ejecución en destino, publicación y verificación final. Los destinos que admitan compilación cruzada deben generar artefactos reales para ese destino; carecer de entorno nativo de ejecución no impide compilar. Los paquetes compilados correctamente cuya verificación de integridad sea válida pueden incorporarse a `Release`, incluso si aún no han pasado aceptación o si falló la aceptación en ejecución, pero deben conservar su estado explícito de aceptación sin equiparar compilación exitosa con aceptación superada.

La identidad del equipo de compilación y la del destino se registran por separado. La compilación cruzada usa compilador, sysroot, encabezados y dependencias completas del destino; los generadores que deban ejecutarse usan la versión del equipo de compilación. Los programas nativos, C# AOT, wheels de Python, instaladores y bibliotecas de terceros confirman su soporte por separado, sin limitarse a cambiar un `RuntimeIdentifier`, nombre de archivo o etiqueta. Windows/macOS/Linux ARM64 no comparten los resultados de aceptación de ARM64 móvil.

Los registros de aceptación distinguen `passed`, `failed`, `not-run` y `not-applicable`, indicando motivo, entorno de ejecución, cadena de herramientas, configuración y resumen de evidencias. Se contabilizan por separado compilación/enlace cruzado, simulador, dispositivo físico, escritorio gráfico, ciclo de vida de instalación, firma/notarización, C# AOT/recorte y aplicaciones Python. La compilación real y las validaciones de contenido, arquitectura, origen, dependencias, manifiestos y SHA-256 son obligatorias antes de distribuir; las carencias de ejecución o aceptación en dispositivo ya no bloquean distribuir conjuntamente artefactos ya compilados. Las comprobaciones no ejecutadas, fallidas, sin firmar o sin cadena de herramientas nunca se marcan como aprobadas. El campo `qualification` de cada producto en el índice registra las comprobaciones con versión 1 y las vincula a las rutas y resúmenes de `manifests[]`; cualquier cambio en la carga útil invalida los registros anteriores. El campo `complete` del índice de destino solo indica que el inventario de artefactos requeridos está completo, y `qualificationStatus` resume el estado de aceptación; `qualified` solo es `true` cuando el inventario está completo y todas las comprobaciones obligatorias han pasado. La ausencia de registro es `not-recorded` y nunca debe inferirse como éxito.

El instalador de macOS usa un `.dmg` con una `.app` estándar que incluye ICNS oficial, `Info.plist` y carga ejecutable; el instalador de Linux usa `.tar.gz` conservando permisos de ejecución, y Windows usa `.exe`. El formato de los archivos comprimidos de SDK es independiente del formato del instalador. Completa primero la firma de código antes de empaquetar la imagen de disco y verificarla; la firma *ad-hoc* no equivale a Developer ID ni a notarización. Auditar un DMG desde un equipo que no sea macOS requiere la herramienta de compilación 7-Zip (`VEROSCRIPT_7ZIP` o `PATH`), sin añadir dependencias de ejecución al producto.

El punto de entrada para empaquetado cruzado de escritorio es `Resources/Tools/Packaging/package-veroscript-desktop-cross.py`. La cadena ABI se evalúa con el compilador de destino sobre expresiones oficiales de encabezados y no se copia del anfitrión. Cuando no se puede ejecutar el destino, solo se reutiliza un catálogo declarativo neutral si las fuentes declarativas coinciden archivo por archivo y coinciden los catálogos exportados por al menos dos plataformas nativas; los destinos de 32 bits deben exportar su propio catálogo. Una herramienta de destino ejecutable o emulador puede conectarse mediante `--target-tool`, pero consultar el catálogo no equivale a una aceptación completa de ejecución. La herramienta instaladora del anfitrión permite compilación cruzada, verificación de resúmenes y empaquetado, pero la instalación real sigue exigiendo coincidencia de plataforma y arquitectura.

La firma, notarización y cualquier otro posprocesamiento que modifique bytes de archivos deben completarse antes de registrar el resumen final de distribución y vincular las evidencias de aceptación; el inventario interno de la carga útil sigue verificándose por separado. No se debe reutilizar un resumen previo a la firma para certificar archivos firmados. Tras publicar, vuelve a verificar el directorio final, los archivos comprimidos, las rutas referenciadas y las cargas incrustadas; cualquier cambio de byte invalida la evidencia correspondiente.

## Publicación, cancelación y limpieza

Toda publicación y limpieza comparte el bloqueo de colección. Primero se validan el candidato, el alcance admitido, el cierre de referencias y el origen; después se preparan archivos, manifiestos e índices en un área temporal gestionada y se confirman mediante una transacción recuperable el contenido del producto, los índices de destino y la entrada raíz, confirmando la entrada raíz en último lugar. Si se produce un fallo, se restauran los contenidos y referencias modificados en esa operación. Los lectores usan el bloqueo de colección o revalidan generación/resúmenes y reintentan si detectan inconsistencia durante una actualización; no se afirma un intercambio atómico único de toda la colección.

La cancelación debe detener los subprocesos de compilación y servicios de transferencia de la tarea en curso, no publicar candidatos incompletos ni sobrescribir artefactos oficiales existentes, conservar los diagnósticos necesarios y restaurar las variables temporales de entorno. Antes de reiniciar, verifica código fuente, configuración, cadena de herramientas y resumen del candidato; no reutilices aceptaciones caducadas.

La limpieza se basa en el cierre de referencias de todos los índices de destino y dependencias de manifiestos. Por defecto no se conservan versiones antiguas sin referencias, pero deben conservarse las versiones aún referenciadas por otras plataformas, `Cpp` o complementos adicionales de GUI. Un paquete compartido solo puede limpiarse cuando desaparece su última referencia; si aparecen archivos desconocidos o no gestionados o falla la validación de rutas, la limpieza se detiene sin adivinar la propiedad por antigüedad o nombre. Solo se limpian directorios temporales dedicados y verificados, sin borrar código fuente, archivos de usuario ni directorios de dependencias externas.

Al limpiar el formato antiguo, verifica primero la propiedad, el ámbito de protección del código fuente, los procesos en ejecución y las cadenas de herramientas reutilizables antes de eliminar artefactos antiguos de `Release` y candidatos/cachés sin uso. Conserva los diagnósticos necesarios, no guardes copias de recuperación de paquetes antiguos ni sigas analizando índices antiguos para mantener la colección vieja. Después realiza una compilación, aceptación y publicación completas desde un área temporal limpia conforme a las nuevas reglas, usando las versiones de producto del registro de publicación. Dentro de la colección en formato nuevo, las versiones válidas aún referenciadas por destinos o dependencias actuales siguen protegidas por cierre de referencias; esto no constituye compatibilidad con la norma antigua.

## Puertas de implementación

La nueva implementación debe ofrecer: planificación pura con las mismas reglas que los productores reales; referencias a paquetes compartidos y selección de versiones; validación de categorías y metadatos de ecosistema; pruebas de dependencias entre alcances, bloqueos, reversión de transacciones y limpieza por referencias; rechazo de paquetes fuente contaminados y formatos antiguos; registros de capacidades y aceptación por destino; y verificación de reconstrucción limpia y recuperación ante fallos. Mientras los productores y validadores no cumplan estos requisitos, no se publican nuevos artefactos ni se certifica el nuevo diseño con salidas del planificador antiguo.

Cuando solo se actualizan estas normas, no se inician compilaciones, generación de instaladores ni empaquetado de publicación. Sincroniza todos los idiomas registrados, la navegación y las descripciones de implementación existentes, y ejecuta las siguientes comprobaciones de documentación; estas solo realizan verificaciones de integración temporales y no publican artefactos en `Release`:

```text
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
```
