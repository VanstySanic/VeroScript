# Procedimiento de validación de publicaciones

Esta página sigue el único [estándar de empaquetado y publicación](../../../../../Resources/Docs/Standards/es-ES/PACKAGING.md). No dé soporte ni convierta diseños antiguos. Elimine salidas Release antiguas y candidatos obsoletos, y vuelva a compilar bajo las nuevas reglas. Las versiones de producto se definen mediante el registro de publicaciones.

<a id="release-source-preparation"></a>

## Preparación del código fuente de publicación

Antes de publicar, revise `git status --short` y `git diff --cached --stat`. Compruebe que la revisión del código fuente contiene el código requerido, los encabezados públicos, recursos, pruebas, ejemplos, documentación, scripts de compilación y empaquetado, flujos de trabajo de CI, archivos de bloqueo de dependencias, fuentes incluidas localmente y avisos de licencia. El inventario del repositorio se describe en [Diseño de código fuente](../../../../../Resources/Docs/source-layout.md).

Utilice `.tmp/` para experimentos locales, `build/` para salidas de compilación y `Release/` para colecciones de publicación. Revise [.gitignore](../../../../../.gitignore) y el inventario rastreado porque las reglas de exclusión dejan en Git los archivos que ya estaban rastreados. Revise las interfaces compartidas junto con sus consumidores.

Compile y valide la publicación desde la misma revisión de código fuente confirmada. El Runtime, los SDK, los módulos y los productos del editor tienen versiones registradas independientes. Utilice el [registro de versiones](../../../../../Resources/Tools/Packaging/ReleaseVersions.json), el [diseño de publicación](release-layout.md) y las [herramientas de empaquetado](../../../../../Resources/Tools/Packaging/README.md) para preparar el candidato. Distribuya paquetes verificados a través de GitHub Releases o los registros de paquetes correspondientes.

## Etapas de validación

Parta del código fuente y la configuración previstos y del perfil de destino seleccionado. Utilice [compilación y lotes](build-and-bundle.md) para los requisitos previos del productor. Valide el inventario del candidato y luego ejecute las comprobaciones requeridas de consumidores, aplicaciones y ciclo de vida del instalador del destino. La compilación cruzada por sí sola no constituye una aprobación en tiempo de ejecución. Vincule los resultados a los hashes finales exactos de los artefactos después de la firma u otros pasos que modifiquen bytes.

## Comprobaciones de inventario y código fuente actual

Los siguientes ejemplos auditan una colección existente desde la raíz del repositorio. Sustituya `win-x64` por el destino consumidor real. Un índice compartido `any`/`wasm32` por sí solo no puede establecer la integridad de una publicación nativa o móvil.

```text
python Resources/Tools/Packaging/verify-veroscript-release.py --release-directory Release --target win-x64 --require-complete --check-source
```

`--require-complete` comprueba el conjunto de negocios requerido del destino y rechaza negocios parciales; no ejecuta ni certifica la aceptación de tiempo de ejecución/dispositivo, gráfica, ciclo de vida del instalador, firma o notarización. `--check-source` compara además las cargas útiles públicas propiedad del código fuente cubiertas por el verificador con los originales actuales; no demuestra que los binarios se hayan recompilado desde ese código fuente. Omítalo únicamente al auditar el contrato registrado de una colección anterior válida de formato nuevo. `--version` exige que cada referencia de negocio seleccionada tenga esa versión real; no es una versión común de colección.

```powershell
./Resources/Tools/Packaging/verify-veroscript-release.ps1 -ReleaseDirectory Release -Target win-x64 -RequireComplete -CheckSource
```

## Evidencia de aceptación y revisión final

Registre `passed`, `failed`, `not-run` o `not-applicable` con motivos, identidad de código fuente, herramientas, configuración, identidad de destino/dispositivo y resúmenes finales. Mantenga separados los resultados de enlace cruzado, emulador/simulador, dispositivos físicos, AOT/recorte de C#, aplicaciones de Python e instalación/reparación/desinstalación del instalador. Los entornos ausentes y los artefactos sin firmar siguen siendo brechas explícitas. El envoltorio de Windows puede exigir además Authenticode con `-RequireSignedInstallers`; no firma instaladores ni sustituye las comprobaciones de ciclo de vida.

Antes de distribuir cargas útiles, exija una compilación real correcta y comprobaciones aprobadas de carga útil, identidad de destino, dependencias, manifiestos y hashes. Ejecute la aceptación de tiempo de ejecución en el destino y del ciclo de vida del instalador cuando esté disponible y registre los fallos o las comprobaciones no ejecutadas como tales; esas brechas no excluyen de la distribución los artefactos válidos ya compilados. Inspeccione los [registros de inventario y aceptación](release-layout.md#release-qualification) para distinguir `complete` de `qualified`. Después de la distribución, vuelva a comprobar el inventario y los resúmenes finales; las entradas modificadas invalidan la evidencia afectada. Las ediciones exclusivas de estándares ejecutan únicamente las comprobaciones de documentación siguientes, sin compilaciones ni empaquetado de productos.

```text
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
```

<a id="installer-download-validation"></a>

## Validación estática de descargas de instaladores

`veroscript_installer.py` verifica el nombre de descarga seleccionado y la arquitectura de destino, lee el lote de archivo único de .NET y compara sus partes de contenido incrustadas con el SHA-256 del lote y el número de partes del ensamblado. El ensamblaje cruzado de destinos también compara ese resumen con el ZIP verificado durante la preparación. La validación de Linux comprueba el ejecutable y sus permisos dentro del `.tar.gz`. La validación de macOS comprueba la aplicación y la carga útil incrustada dentro del `.dmg`. La inspección de DMG en Windows o Linux requiere 7-Zip mediante `VEROSCRIPT_7ZIP` o PATH. Registre por separado las comprobaciones de tiempo de ejecución en el destino y del ciclo de vida de instalación. Para el diseño externo de Linux, también exige un miembro regular `VeroScriptInstaller.Payload.zip` con modo `0644`, comprueba su SHA-256 contra el ensamblado y verifica su manifiesto e inventario.

La comprobación estática de descarga también verifica el esquema del `manifest.json` incrustado y hace coincidir su perfil, ID de producto, versión de producto, plataforma y arquitectura con la descarga seleccionada.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/release-validation.md) · [de-DE](../de-DE/release-validation.md) · [es-ES](release-validation.md) · [fr-FR](../fr-FR/release-validation.md) · [it-IT](../it-IT/release-validation.md) · [ja-JP](../ja-JP/release-validation.md) · [ko-KR](../ko-KR/release-validation.md) · [pt-BR](../pt-BR/release-validation.md) · [ru-RU](../ru-RU/release-validation.md) · [zh-CN](../zh-CN/release-validation.md) · [zh-TW](../zh-TW/release-validation.md)
