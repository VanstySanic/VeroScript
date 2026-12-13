# Publicaciones de negocio y versiones independientes

Esta página sigue el único [estándar de empaquetado y publicación](../../../../../Resources/Docs/Standards/es-ES/PACKAGING.md). No dé soporte ni convierta diseños antiguos. Elimine salidas Release antiguas y candidatos obsoletos, y vuelva a compilar bajo las nuevas reglas. Las versiones de producto se definen mediante el registro de publicaciones.

Utilice la estructura orientada a negocio `Release/<business-route>/<target>/<version>/`. Clasifique el contenido de la versión por propósito en `archives/`, `sdks/`, `packages/`, `installers/` y `symbols/`. Los paquetes compartidos usan `any`, los SDK de WebAssembly usan `wasm32` y los programas nativos conservan su sistema operativo/arquitectura real. El archivo raíz `release-index.json` apunta a `indexes/<target>.json`; un negocio de destino puede referenciar manifiestos compartidos y nativos juntos. El estándar define campos completos, propiedad, carga útil y limpieza de referencias.

El registro compartido y los scripts de publicación implementan rutas clasificadas, comprobaciones de formato y contabilidad de aceptación. La distribución requiere una compilación real correcta y auditorías aprobadas de carga útil e inventario. Registre por separado los resultados del tiempo de ejecución en el destino y del ciclo de vida del instalador, incluidos los fallos o comprobaciones no ejecutadas. La planificación pura y las comprobaciones estáticas por sí solas no aportan evidencia de aceptación de compilación ni de tiempo de ejecución.

Limpie únicamente salidas propias verificadas y datos temporales reproducibles sin usuarios activos, protegiendo código fuente, credenciales, cadenas de herramientas útiles y discos. Los cambios de formato no migran colecciones antiguas; las actualizaciones de colecciones nuevas válidas siguen requiriendo bloqueos, confirmaciones recuperables, cierre de referencias y hashes. El trabajo exclusivo de estándares ejecuta comprobaciones de documentación sin empaquetado real.

```text
Release/
  release-index.json
  indexes/<target>.json
  <business-route>/<target>/<version>/
    archives/
    sdks/
    packages/
    installers/
    symbols/
    release-manifest.json
    checksums.txt
```

```text
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
```

Registre los destinos reales de carga útil en `supportedTargets` y los destinos de publicación consumidores permitidos en `consumerTargets`. Un SDK de wasm32 puede ser referenciado por índices de anfitrión nativo. Los artefactos nativos/compartidos compuestos conservan versiones reales coincidentes del ecosistema.

Las publicaciones incrementales pueden conservar versiones anteriores en un índice de destino o como dependencias de otro producto. Los manifiestos del SDK de escritorio de las familias Json y Network registran el requisito de Core de sus enlaces opcionales como `bindingCoreVersion`. Para un manifiesto anterior sin ese campo, el verificador lee el requisito exacto de Core desde la exportación CMake instalada. La publicación y la poda preservan el CoreSDK requerido para el mismo destino. Cuando se registra un ID de compilación explícito, la verificación también comprueba esa compilación.

<a id="sdk-module-versions"></a>

## Versiones de producto de módulos del SDK

Las compilaciones completas desde código fuente de escritorio pasan las versiones configuradas de los módulos del SDK a CMake. Las compilaciones móviles desde código fuente pasan las versiones de los módulos del SDK seleccionados y sus dependencias de módulos incluidas.

`package-veroscript-modules.py --version` se aplica a los negocios pasados mediante `--business`, o a la selección predeterminada cuando se omite `--business`. Las dependencias añadidas automáticamente utilizan sus propias entradas en `ReleaseVersions.json` o el registro completo proporcionado con `--versions-file`.

Reutilice únicamente compilaciones producidas con las versiones seleccionadas al usar `--skip-build` o preparar un SDK de compilación cruzada. Para configurar una versión de módulo diferente, utilice `VS_VEROSCRIPT_<MODULE>_VERSION` con el ID de negocio registrado en mayúsculas, por ejemplo `VS_VEROSCRIPT_RMLUI_VERSION`. Consulte el [requisito de versión de Gui](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Developer/es-ES/index.md#gui-release-version).

## Puntos de entrada de planificación e implementación

Ejecute desde la raíz del repositorio. `configuration` lee versiones registradas, rutas, cobertura de productos y versiones de formato; el plan utiliza las mismas funciones de enrutamiento sin compilar, preparar ni publicar artefactos. Repita `--target` y `--business` para acotar el plan. Su campo `indexSelections` puede referenciar tanto manifiestos nativos como compartidos; las entradas opcionales y las etiquetas de wheels siguen necesitando salidas reales del productor.

Para entradas fuente y comandos de compilación, consulte [compilación y lotes](build-and-bundle.md). Para la verificación final del inventario y sus límites, consulte [validación de publicaciones](release-validation.md). Los comandos siguientes inspeccionan únicamente metadatos; los cambios exclusivos de estándares se detienen tras las comprobaciones de documentación anteriores.

```text
python Resources/Tools/Packaging/veroscript_business_release.py configuration
python Resources/Tools/Packaging/veroscript_release_plan.py --target win-x64 --business Python --business Resources
```

<a id="rebuild-local-resources"></a>

## Recompilar Resources local sin publicar

Ejecute `veroscript_business_release.py publish` con `--business Resources --rebuild-local-resources`. Utilice `--candidate` para seleccionar un candidato verificado y completo exclusivo de Resources. Pase `--shared-consumer` una vez por cada otro índice de escritorio que referencie la versión reemplazada. El candidato suministra el destino principal.

La transacción reemplaza la carga útil local y actualiza el índice `any` y los índices de escritorio consumidores con el nuevo hash del manifiesto. Utilice una nueva versión de Resources para cambios de contenido tras la distribución.

<a id="release-qualification"></a>

## Registros de inventario y aceptación

El campo `complete` del índice de destino describe el inventario de negocio requerido. `qualificationStatus` resume la aceptación registrada; `qualified` requiere además inventario completo y comprobaciones requeridas satisfechas. Los fallos en tiempo de ejecución o en dispositivos y las comprobaciones no ejecutadas no bloquean la distribución de cargas útiles compiladas y verificadas en integridad. Lea el estado registrado antes de afirmar que un destino está listo; la ausencia de registros significa `not-recorded`.

Cada entrada de negocio puede llevar `qualification` con schemaVersion 1, vinculada a sus rutas `manifests[]` y SHA-256. `--records` suministra un objeto JSON que asigna ID de negocio publicados a objetos con `checks`. Cada comprobación tiene un `status` real y un `reason` no vacío; `required` es `true` por defecto y `evidenceSha256` es opcional. Una comprobación `build` correcta y una comprobación `target-runtime` explícitamente requerida son obligatorias. Utilice resultados reales, incluidos `failed` o `not-run`; los cambios en la carga útil invalidan registros anteriores. El registrador actualiza el índice seleccionado y el resumen raíz bajo el bloqueo de colección.

```text
python Resources/Tools/Packaging/veroscript_qualification.py --repo-root . --release-directory Release --target win-x64 --records .tmp/acceptance-records.json
```

## Verificación previa de colecciones existentes

Antes de publicar, los índices de destino existentes deben registrar `requiredBusinesses` exactamente como lo define el registro actual de productos. Si ese conjunto ha cambiado, elija una nueva salida dedicada vacía bajo `.tmp` o `dist` y recompile la colección desde el código fuente. La salida predeterminada `Release` se comprueba con la misma verificación previa. Las vistas previas del plan incluyen todos los destinos de escritorio y móviles registrados, incluido `win-x86`, salvo que `--target` acote la selección.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/release-layout.md) · [de-DE](../de-DE/release-layout.md) · [es-ES](release-layout.md) · [fr-FR](../fr-FR/release-layout.md) · [it-IT](../it-IT/release-layout.md) · [ja-JP](../ja-JP/release-layout.md) · [ko-KR](../ko-KR/release-layout.md) · [pt-BR](../pt-BR/release-layout.md) · [ru-RU](../ru-RU/release-layout.md) · [zh-CN](../zh-CN/release-layout.md) · [zh-TW](../zh-TW/release-layout.md)
