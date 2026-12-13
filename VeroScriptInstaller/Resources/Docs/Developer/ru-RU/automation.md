# Автоматизация установщика

Для сопровождающих и авторов инструментов развёртывания. Запускайте команды Tool из рабочей копии исходного кода с установленным .NET 10 SDK. Пакет установщика (bundle) не является переносимым архивом среды выполнения. Операции графического установщика для конечных пользователей описаны в [руководстве по установке](../../User/ru-RU/index.md).

## Точка входа для разработки и автоматизации

Инструмент Tool работает с распакованным пакетом установщика, содержащим `manifest.json` и `payload/`, а не с обычным ZIP-архивом Runtime. Следующий пример ориентирован на профиль `runtime`; `--root` — это корневой каталог продукта:

Этот пример демонстрирует полный жизненный цикл: проверку, первоначальную установку, перенос, восстановление и удаление. Выполняйте только нужные вам шаги. В нём выбран только компонент `runtime`, поэтому он подходит и для пакета, подготовленного только с флагом `--source-runtime`. Добавляйте `examples` в `--components` только в том случае, если манифест пакета включает этот компонент; при обновлении пропущенные необязательные компоненты удаляются. `--root` — это корневой каталог продукта, а компонент Runtime устанавливается в его подкаталог `Runtime`.

```powershell
$tool = '.\VeroScriptInstaller\Tool\VeroScriptInstaller.Tool.csproj'
$bundle = 'D:\Bundles\runtime-installer-bundle'
dotnet run --project $tool -c Release -- verify --bundle $bundle
dotnet run --project $tool -c Release -- install --bundle $bundle --root 'D:\Apps\VeroScript' --components runtime
dotnet run --project $tool -c Release -- install --bundle $bundle --root 'D:\Apps\VeroScriptMoved' --existing-record 'D:\Apps\VeroScript\Runtime\0.7.1\.veroscript-install.json' --components runtime
dotnet run --project $tool -c Release -- repair --bundle $bundle --record 'D:\Apps\VeroScriptMoved\Runtime\0.7.1\.veroscript-install.json'
dotnet run --project $tool -c Release -- uninstall --record 'D:\Apps\VeroScriptMoved\Runtime\0.7.1\.veroscript-install.json'
```

`--add-to-path` — это переключатель Tool без значения, который необходимо указывать явно при необходимости. Его отсутствие при обновлении или переносе удаляет запись `PATH`, принадлежащую предыдущей установке. Понижение версии по умолчанию отклоняется; добавляйте `--allow-downgrade` только когда это действительно необходимо.

<!-- docs-navigation -->

---

[Документация разработчика](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/ru-RU/index.md)

Язык: [en-US](../en-US/automation.md) · [de-DE](../de-DE/automation.md) · [es-ES](../es-ES/automation.md) · [fr-FR](../fr-FR/automation.md) · [it-IT](../it-IT/automation.md) · [ja-JP](../ja-JP/automation.md) · [ko-KR](../ko-KR/automation.md) · [pt-BR](../pt-BR/automation.md) · [ru-RU](automation.md) · [zh-CN](../zh-CN/automation.md) · [zh-TW](../zh-TW/automation.md)
