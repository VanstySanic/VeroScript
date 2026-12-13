# Mantenimiento del servicio de aplicaciones

## Arquitectura y límites

`VeroScriptApplication` se sitúa por encima de Core. Core codifica imágenes compiladas y bibliotecas `.vslib`; Application gestiona contenedores ZIP estándar `.vsapp`, descriptores, inventarios, preparación y ciclos de vida de contenido. Mantenga ZIP, los adaptadores criptográficos nativos y la integración de GUI fuera de Core. `VeroScriptApplicationPackages` adapta `VeroScriptPackageRuntime` sin HTTP a entornos congelados explícitos; abrir una aplicación no debe resolver ni instalar paquetes.

`BuildApplication` devuelve archivos de contenido sellados; `WriteArchive` serializa el ZIP externo. Su sobrecarga para imágenes sin procesar debe preservar los bytes y metadatos de la imagen compilada. `FApplication::Open` valida el contenido almacenado. `ReadEntryPackage` inspecciona los metadatos compilados sin cargar proveedores ni ejecutar fábricas de entorno. `Prepare` conserva el entorno y los propietarios de bytes; `FPreparedApplication::CompileSource` aplica los valores predeterminados portables propios del código fuente. La carga y recarga de sesiones deben usar esa ruta común.

## Integridad, propiedad y política

Mantenga coherentes las comprobaciones de inventario, la normalización de rutas, los encabezados ZIP locales, los modos de archivo, los límites de tamaño/expansión y los hashes de contenido en las formas de directorio, ZIP y archivo único. Rechace archivos adicionales, recorridos de directorio, colisiones de mayúsculas y minúsculas y archivos especiales. Las cachés con permiso de escritura conservan recibos de propiedad y concesiones cooperativas de procesos; los directorios ajenos fallan y los consumidores conservan concesiones para el contenido nativo materializado. La recarga prepara el código y el entorno juntos y revierte ambos en caso de error; los catálogos nativos modificados requieren un nuevo ciclo de vida de la aplicación.

Los servicios de protección autentican el contenido almacenado antes de que Core reciba el texto plano. La verificación de firmas utiliza la confianza del consumidor y umbrales de claves independientes; la ausencia de servicios requeridos debe fallar sin volver a texto plano. El reensamblaje de contenido firmado requiere una nueva política de firma explícita. Conserve los propietarios de módulos criptográficos nativos, nunca serialice devoluciones de llamada ni claves secretas y mantenga la firma de contenido separada de la firma de plataforma. Las entradas de código fuente conservan los valores predeterminados de compilación sin importar rutas del sistema de archivos exclusivas de desarrollo.

## Integración y verificación

La compilación raíz controla el módulo opcional; `CMakeLists.txt` exporta Application y su adaptador de paquetes por separado. Mantenga sincronizados las identidades de Core, las exportaciones del SDK, los esquemas en `Resources/Schemas`, los adaptadores de interoperabilidad/lenguaje, la CLI y la delegación del tiempo de ejecución. `VeroScriptApplicationTests` habilitado desde la raíz y el conjunto opcional `VeroScriptApplicationPackageServicesTests` cubren la integración de contenedores/preparación y entornos. Revise corrupción, fallos de confianza, ciclos de vida de propietarios, reversión, compilación de código fuente, reubicación y equivalencia entre directorio/ZIP/archivo único al modificar estas rutas. El arranque/firma de plataforma y la ejecución real en dispositivos necesitan su propia validación registrada; las comprobaciones estáticas de documentos no establecen esos resultados.

`BuildApplication` también acepta una imagen de aplicación Core ya compilada, preservando sus bytes y metadatos del anfitrión. `FApplicationServices::PreparePackage` configura los servicios de anfitrión de la entrada compilada después de que el entorno esté listo y antes de cargar la sesión; la inspección de imágenes no lo invoca. La devolución de llamada opcional `ProvidersReady` en `ConfigurePackageApplicationServices` proporciona los proveedores registrados, su entorno retenido y un selector de backend propietario a los adaptadores de incrustación. El selector preserva la precedencia entre opciones del anfitrión, servicio de aplicación y valores predeterminados del proyecto, incluidos los valores predeterminados de despliegue empaquetados y las selecciones desactivadas explícitamente. GUI utiliza estos ganchos para preparar el contenedor `.vsapp` estándar sin añadir dependencias de GUI ni ZIP a Core. `PreparePackage` prepara únicamente enlaces y recursos; no debe ejecutar el programa de entrada.

<!-- docs-navigation -->

---

[Guía de usuario](../../User/es-ES/index.md) · [Documentación para desarrolladores](../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
