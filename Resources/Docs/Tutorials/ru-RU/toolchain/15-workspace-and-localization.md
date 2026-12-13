# 15: Настройка параметров проекта и локализации диагностики

Используйте параметры CLI для выбора путей импорта, определений и аргументов скрипта. Эти настройки инструментария не меняют семантику языка VeroScript.

## Подготовьте файлы урока

Используйте совместимую среду выполнения с её встроенной VM и ресурсами локализации. Создайте доступный для записи каталог урока, содержащий `main.vs` и подкаталоги `src`/`shared`. Сохраните три файла ниже и выполняйте все команды из этого каталога урока. Пути импорта и определения действуют для одного вызова и повторяются в каждой команде проверки или запуска `main.vs`.

### main.vs

```VeroScript
import "score.vs";

int main(string[] args)
{
#ifdef FEATURE_SCORE
	print("score={}, argc={}", scoreValue(), len(args));
#else
	print("feature disabled");
#endif
	return 0;
}
```

### src/score.vs

```VeroScript
import "settings.vs";

export int scoreValue()
{
	return baseValue() + 2;
}
```

### shared/settings.vs

```VeroScript
export int baseValue()
{
	return 40;
}
```

При `FEATURE_SCORE=1` запуск с аргументами `demo 42` выводит `score=42, argc=2` и возвращает ноль. Удаление определения выбирает ветвь `feature disabled`. Успешная проверка возвращает ноль без вызова `main`.

## Шаг 1: настройте параметры компиляции

Передавайте пути импорта через `-I` и определения через `-D`; повторяйте эти параметры для нескольких значений. CLI читает свои параметры напрямую.

```powershell
veroscript --check -I src -I shared -D FEATURE_SCORE=1 main.vs
```

## Шаг 2: выберите бэкенд выполнения

В этом уроке используйте встроенную VM среды выполнения, чтобы не требовался опциональный пакет JIT. Команда ниже передаёт `demo` и `42` в `main.vs` и сохраняет обычный вывод и код возврата скрипта. Другие политики и выбор окружения модулей описаны в [справочнике политики бэкендов CLI](../../../../../VeroScriptCli/Resources/Docs/User/ru-RU/index.md#cli-backend-policy).

```powershell
veroscript --vm-backend=vs-bytecode --backend=vm -I src -I shared -D FEATURE_SCORE=1 main.vs demo 42
```

## Шаг 3: проверьте перед запуском

Проверьте точку входа перед выполнением:

```powershell
veroscript --check -I src -I shared -D FEATURE_SCORE=1 main.vs
veroscript -I src -I shared -D FEATURE_SCORE=1 main.vs demo 42
```

`main(string[] args)` получает аргументы после пути к скрипту; сам путь в `args` не входит. Код завершения процесса CLI определяется итоговым результатом `int main`, `void main` или `exit(n)`.

## Шаг 4: выберите язык диагностики

Используйте `--lang`, чтобы выбрать язык для одного вызова CLI:

```powershell
veroscript --lang zh-CN --check -I src -I shared -D FEATURE_SCORE=1 main.vs
veroscript --lang en-US --check -I src -I shared -D FEATURE_SCORE=1 main.vs
```

Вы также можете задать `VERO_LANG` для текущей сессии PowerShell.

Пример с переменной окружения восстанавливает прежнее значение `VERO_LANG` после проверки.

```powershell
$tutorialPreviousLanguage = $env:VERO_LANG
try
{
	$env:VERO_LANG = "zh-CN"
	veroscript --check -I src -I shared -D FEATURE_SCORE=1 main.vs
}
finally
{
	$env:VERO_LANG = $tutorialPreviousLanguage
}
```

Теги языков обнаруживаются по развёрнутым каталогам локализации. Отсутствующие переводы откатываются к английскому языку; неподдерживаемое явное значение `--lang` является ошибкой аргумента.
Диагностика объявлений парсера, включая недопустимые объявления `static class` и `static struct`, использует те же стабильные идентификаторы и каталоги в CLI и LSP. Используйте идентификатор диагностики для логики инструментов, а переведённое сообщение рассматривайте как отображаемый текст.

## Шаг 5: предоставьте каталог локализации проекта

Скопируйте полное дерево `localization/` из дистрибутива в проект и сохраните его полную базовую часть `en-US`. Ниже показана структура с каталогом языка; сохраните и остальные скопированные файлы каталогов.

```text
localization/
  en-US/
    language.json
    ...
  zh-CN/
    language.json
    ...
```

Выберите дерево проекта явно через `VERO_LOCALIZATION_DIR`: каталоги рядом с исполняемым файлом имеют приоритет над автоматическим обнаружением в рабочем каталоге. Пример восстанавливает прежнюю настройку после команды.

```powershell
$tutorialPreviousLocalization = $env:VERO_LOCALIZATION_DIR
try {
    $env:VERO_LOCALIZATION_DIR = (Resolve-Path ./localization).Path
    veroscript --lang zh-CN --check -I src -I shared -D FEATURE_SCORE=1 main.vs
}
finally
{
    $env:VERO_LOCALIZATION_DIR = $tutorialPreviousLocalization
}
```

`en-US` определяет полную базу. Прочие канонические каталоги BCP 47 могут содержать только файлы и идентификаторы сообщений, присутствующие в английском дереве. Отсутствующие переведённые файлы или ключи откатываются к английскому языку. Файлы должны быть плоскими JSON-объектами в UTF-8 со строковыми значениями, без повторяющихся ключей и без лишних данных в конце. Чтобы добавить язык, добавьте его канонический каталог и JSON-файлы в выбранное дерево.

## Упражнения

1. Уберите `-D FEATURE_SCORE=1` из одного запуска и убедитесь в выводе `feature disabled`; восстановите его и подтвердите `score=42, argc=2` с аргументами `demo 42`.
2. Передайте три аргумента точке входа и выведите их из `main(string[] args)`.
3. При выбранном дереве проекта удалите `diag.expected_expression` из `zh-CN/language.json`, выполните команду ниже и убедитесь, что «expected expression» отображается на английском языке.

```powershell
$tutorialPreviousLocalization = $env:VERO_LOCALIZATION_DIR
try {
    $env:VERO_LOCALIZATION_DIR = (Resolve-Path ./localization).Path
    veroscript --lang zh-CN -e 'int main() { return +; }'
}
finally
{
    $env:VERO_LOCALIZATION_DIR = $tutorialPreviousLocalization
}
```

[Справочник CLI](../../../../../VeroScriptCli/Resources/Docs/User/ru-RU/index.md) · [Локализация](../../../../../VeroScript/Resources/Docs/User/ru-RU/localization.md)

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/toolchain/15-workspace-and-localization.md) · [de-DE](../../de-DE/toolchain/15-workspace-and-localization.md) · [es-ES](../../es-ES/toolchain/15-workspace-and-localization.md) · [fr-FR](../../fr-FR/toolchain/15-workspace-and-localization.md) · [it-IT](../../it-IT/toolchain/15-workspace-and-localization.md) · [ja-JP](../../ja-JP/toolchain/15-workspace-and-localization.md) · [ko-KR](../../ko-KR/toolchain/15-workspace-and-localization.md) · [pt-BR](../../pt-BR/toolchain/15-workspace-and-localization.md) · [ru-RU](15-workspace-and-localization.md) · [zh-CN](../../zh-CN/toolchain/15-workspace-and-localization.md) · [zh-TW](../../zh-TW/toolchain/15-workspace-and-localization.md)
