# Compilar una biblioteca y una aplicación

Requisitos previos: una CLI coincidente con servicios de Build y Application, almacenamiento con permisos de escritura y el ejemplo `hello` incluido. Esta tarea usa únicamente contenido de scripts; no se necesita instalar proveedores nativos ni servicios de red.

Sustituye `/absolute/hello` por una ruta absoluta en tu sistema; en Windows, por ejemplo, `C:/work/hello`.

1. Usa el enlace del manifiesto para localizar el ejemplo `hello` y copia todo el directorio del ejemplo a la ruta absoluta con permisos de escritura que hayas elegido. Conserva `src` y `package`. Inspecciona primero el plan y después compila el objetivo `application` con el perfil `release`. La compilación incluye automáticamente la dependencia de biblioteca.

   [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)

```sh
veroscript build --path /absolute/hello --profile release --target application --plan --json
veroscript build --path /absolute/hello --profile release --target application
veroscript /absolute/hello/dist/release/portable/application/sample.vsapp
```

2. El plan informa el grafo de dependencias sin ejecutar pasos personalizados. Una compilación exitosa crea `dist/release/portable/application/sample.vsapp` y el artefacto de biblioteca. Ejecutar la aplicación imprime `result: 42` y devuelve `0`. Cualquier plan o compilación fallida debe corregirse antes de ejecutar; la generación por sí sola no garantiza una ejecución correcta.

3. Cambia la respuesta de la biblioteca a `43`, obtén un plan nuevo y vuelve a compilar. La salida esperada pasa a ser `result: 43`. No edites el contenedor generado; mantén el código fuente y la configuración de compilación como entradas.

[Build](../../../../../VeroScriptBuild/Resources/Docs/User/es-ES/index.md) · [Application](../../../../../VeroScriptApplication/Resources/Docs/User/es-ES/index.md)

## Entradas de código fuente

- [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)
- [src/main.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/main.vs)
- [src/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/library.vs)
- [package/veroscript-package.json](../../../../../VeroScriptBuild/Resources/Examples/hello/package/veroscript-package.json)
- [package/scripts/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/package/scripts/library.vs)

## Flujo de trabajo con dependencias externas bloqueadas

Para empaquetar una aplicación de escritorio cuyas dependencias se instalen en la primera ejecución desde un manifiesto bloqueado:

1. Usa un destino concreto no portátil (`"platform": "host"`) en `veroscript-build.json`, mantén `veroscript-project.json` y `veroscript.lock` en la raíz del proyecto y añade un destino de paquete con `"environment": {"mode": "external", "provision": "locked"}`.
2. Compila el paquete (`veroscript build --path /absolute/project`).
3. Verifica el comportamiento de solo lectura antes del primer lanzamiento (`--check` y `--no-install` terminan con código distinto de cero sin crear `--application-data-root`), y después ejecuta lanzamiento en frío, lanzamiento en caliente y exportación manual para Runtime de solo consumo:

```sh
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp
veroscript-runtime --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --offline --no-install --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp

# Pure-consumer Runtime manual export:
veroscript-runtime --export-dependencies /absolute/export-dir /absolute/ext-locked.vsapp
veroscript install --path /absolute/export-dir --locked --offline
veroscript-runtime --path /absolute/export-dir /absolute/ext-locked.vsapp -- arg1
```

Resultados esperados: el primer `--check` termina con código distinto de cero sin escribir en `/absolute/data-root`; el lanzamiento en frío aprovisiona el entorno bloqueado exacto y ejecuta la aplicación; el lanzamiento en caliente y el segundo `--check` tienen éxito sin reinstalar; `--export-dependencies` escribe `veroscript-project.json` y `veroscript.lock` para una instalación bloqueada sin conexión.

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/toolchain/23-application-build.md) · [de-DE](../../de-DE/toolchain/23-application-build.md) · [es-ES](23-application-build.md) · [fr-FR](../../fr-FR/toolchain/23-application-build.md) · [it-IT](../../it-IT/toolchain/23-application-build.md) · [ja-JP](../../ja-JP/toolchain/23-application-build.md) · [ko-KR](../../ko-KR/toolchain/23-application-build.md) · [pt-BR](../../pt-BR/toolchain/23-application-build.md) · [ru-RU](../../ru-RU/toolchain/23-application-build.md) · [zh-CN](../../zh-CN/toolchain/23-application-build.md) · [zh-TW](../../zh-TW/toolchain/23-application-build.md)
