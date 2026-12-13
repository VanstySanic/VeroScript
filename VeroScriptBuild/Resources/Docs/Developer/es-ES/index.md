# Mantenimiento del servicio de compilación

## Planificación y ejecución

`FBuilder::Plan` congela el grafo, las identidades de fuentes/artefactos, los proveedores y la plantilla del lanzador sin ejecutar procesadores, fábricas ni subprocesos. Las rutas límite en `FBuildRequest` son absolutas; las rutas de configuración se resuelven respecto a la raíz del proyecto seleccionada sin cambiar el directorio del proceso. `FServices` conserva los catálogos del anfitrión, las devoluciones de llamada y la identidad explícita de la cadena de herramientas y el entorno. `Plan` del proveedor debe permanecer libre de efectos secundarios de ejecución.

`FBuilder::Execute` vuelve a comprobar las entradas congeladas; las entradas modificadas requieren un nuevo plan. Registre entradas adicionales del proveedor mediante `FStepContext::TrackInput` sin reemplazar un resumen existente. Las referencias de artefactos se interpretan únicamente en los campos de entrada declarados; `options` del proveedor sigue siendo JSON opaco. Las identidades de caché incluyen la configuración, el contenido ascendente, la identidad del proveedor y los hashes de salida. El almacenamiento en caché personalizado requiere una identidad determinista explícita del proveedor/cadena de herramientas; los procesadores dinámicos y la compilación sensible a criptografía o confianza se ejecutan de forma conservadora.

## Análisis e inspección de código fuente

Consulte [Incrustación del servicio de compilación](../../User/es-ES/index.md#embedding-build-service) para la interfaz pública. Verifique por separado el enrutamiento de declaraciones y el de compilación estándar. Cubra entradas protegidas o generadas, resoluciones de importación obsoletas, pruebas de entrada no reutilizables y salidas no válidas del escritor de paquetes.

## Publicación y política de destino

Publique cada destino de forma atómica en su volumen con recibos de propiedad. Nunca sobrescriba salidas ajenas o modificadas. Un fallo en un destino posterior no deshace los destinos independientes ya publicados. Mantenga vivos a los propietarios de artefactos y las concesiones de despliegue mientras los consumidores utilicen el contenido. `Deploy` y `LeaseDeployment` consumen entornos congelados instalados sin respaldo de instalación.

Valide el contenido de la aplicación frente a la plataforma/ABI de destino seleccionada, no frente al anfitrión de compilación; la ejecución nativa real sigue necesitando validación en el destino. Las aplicaciones de código fuente conservan valores predeterminados portables de compilación y el uso de entorno de tiempo de ejecución+compilación, y rechazan rutas de búsqueda exclusivas de desarrollo. Los componentes en tiempo de ejecución y las plantillas de arranque son entradas verificadas explícitas; modificar los bytes de la plantilla invalida un plan o caché. Mantenga los envoltorios nativos de plataforma y la firma separados del ensamblaje de contenido.

Los procesos reciben arreglos de ejecutable y argumentos sin un shell. Los scripts restringidos exponen auxiliares declarados de entrada/salida y aplican límites; los proveedores y procesos nativos de confianza no constituyen un entorno aislado del sistema operativo. La protección de recursos verifica las firmas existentes de artefactos antes de la transformación. El recifrado decodifica una envoltura existente una sola vez; modificar contenido firmado requiere una nueva política, mientras que las copias sin cambios conservan sus firmas. Falle antes de la publicación cuando falle la verificación y nunca serialice claves secretas en la configuración ni en los artefactos.

## Integración y verificación

Mantenga coherentes `Public/VeroScriptBuild.h`, la planificación y ejecución de grafos, `Resources/Schemas/veroscript-build.schema.json`, el análisis de la CLI y los adaptadores de Application/paquetes. La compilación raíz habilita `VeroScriptBuildTests`; `Resources/Examples/hello` y `Resources/Examples/generated` ejercitan salidas de aplicación/biblioteca/distribución y generadores de scripts. Las comprobaciones de mantenimiento deben cubrir planes obsoletos, invalidación de caché, concesiones de propietarios, selección de destinos, fallos de firma y publicación atómica. Los flujos de trabajo de la CLI y los ejemplos ejecutables se encuentran en la guía de usuario; la ejecución y firma de plataforma requieren una validación registrada independiente.

<!-- docs-navigation -->

---

[Guía de usuario](../../User/es-ES/index.md) · [Documentación para desarrolladores](../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
