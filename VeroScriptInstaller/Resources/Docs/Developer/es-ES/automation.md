# Automatización del instalador

Para mantenedores y autores de herramientas de despliegue. Ejecute los comandos de Tool desde una copia de código fuente con el SDK de .NET 10. Un lote del instalador no es un archivo portable de tiempo de ejecución. Las operaciones de usuario final del instalador gráfico están documentadas en la [guía de instalación](../../User/es-ES/index.md).

## Punto de entrada de desarrollo y automatización

La herramienta Tool utiliza un lote del instalador expandido que contiene `manifest.json` y `payload/`, no un archivo ZIP ordinario de Runtime. El siguiente ejemplo apunta al perfil de tiempo de ejecución; `--root` es la raíz del producto:

Este ejemplo demuestra un ciclo de vida completo: verificación, instalación inicial, reubicación, reparación y desinstalación. Ejecute solo los pasos que necesite. Selecciona únicamente `runtime`, por lo que también funciona con un lote preparado usando solo `--source-runtime`. Añada `examples` a `--components` únicamente si el manifiesto del lote incluye ese componente; durante una actualización, los componentes opcionales omitidos se eliminan. `--root` es la raíz del producto, y el componente Runtime se instala en su subdirectorio `Runtime`.

```powershell
$tool = '.\VeroScriptInstaller\Tool\VeroScriptInstaller.Tool.csproj'
$bundle = 'D:\Bundles\runtime-installer-bundle'
dotnet run --project $tool -c Release -- verify --bundle $bundle
dotnet run --project $tool -c Release -- install --bundle $bundle --root 'D:\Apps\VeroScript' --components runtime
dotnet run --project $tool -c Release -- install --bundle $bundle --root 'D:\Apps\VeroScriptMoved' --existing-record 'D:\Apps\VeroScript\Runtime\0.8.1\.veroscript-install.json' --components runtime
dotnet run --project $tool -c Release -- repair --bundle $bundle --record 'D:\Apps\VeroScriptMoved\Runtime\0.8.1\.veroscript-install.json'
dotnet run --project $tool -c Release -- uninstall --record 'D:\Apps\VeroScriptMoved\Runtime\0.8.1\.veroscript-install.json'
```

`--add-to-path` es un modificador sin valor de Tool y debe proporcionarse explícitamente cuando se desee. Omitirlo durante una actualización o reubicación elimina la entrada de PATH perteneciente a la instalación anterior. Las degradaciones de versión se rechazan por defecto; añada `--allow-downgrade` únicamente cuando sea realmente necesario.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/automation.md) · [de-DE](../de-DE/automation.md) · [es-ES](automation.md) · [fr-FR](../fr-FR/automation.md) · [it-IT](../it-IT/automation.md) · [ja-JP](../ja-JP/automation.md) · [ko-KR](../ko-KR/automation.md) · [pt-BR](../pt-BR/automation.md) · [ru-RU](../ru-RU/automation.md) · [zh-CN](../zh-CN/automation.md) · [zh-TW](../zh-TW/automation.md)
