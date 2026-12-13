# Android — Экспериментальное мобильное встраивание

Экспериментальный AAR ориентирован на `arm64-v8a` и `x86_64`, API 26+, с VM и NDK `c++_shared`. Добавьте поставляемый AAR в приложение и сохраняйте совместимые нативные зависимости. Он включает `assets/veroscript/stdlib`, заголовки Prefab C ABI и файлы лицензий; размещайте скрипты приложения в `src/main/assets/scripts`. `scripts/helper.vs` отображается в `/veroscript/scripts/helper.vs`. Создавайте, запускайте и закрывайте движок в рабочем потоке; храните ссылку на движок для `requestCancel()`. `executeAsset` читает точку входа, либо используйте `execute(source, absoluteLabel)`. Каждый запуск выполняется в свежем состоянии; параллельное выполнение завершается ошибкой. `close()` ожидает завершения и допускает повторный вызов; не вызывайте его синхронно из собственного обратного вызова движка. Байтовые массивы UTF-8 сохраняют символы NUL и дополнительные символы Unicode; проверяйте `outputTruncated`.

<a id="script-asset-labels"></a>

Стандартная библиотека SDK владеет виртуальными метками в `/veroscript/stdlib/`. Выбирайте отдельный корень ассетов приложения, например `scripts`. Ассет `assets/veroscript/scripts/helper.vs` отображается в `/veroscript/scripts/helper.vs`. Если разные пути ассетов отображаются в одну метку или ассет приложения пытается использовать зарезервированную метку, конструктор движка выбрасывает `IOException` с информацией о конфликтующей метке и пути ассета. Когда корень приложения пересекается с деревом ассетов SDK, ассеты SDK читаются только один раз.

Импортируйте тип [VeroScriptEngine](https://github.com/VanstySanic/VeroScript/blob/main/Extensions/Platform/Mobile/VeroScriptAndroid/src/main/java/com/vanstysanic/veroscript/android/VeroScriptEngine.java) из SDK. Следующий фрагмент метода выполняется в рабочем потоке и предполагает наличие Android `context`.

```java
try (VeroScriptEngine engine = new VeroScriptEngine(context.getAssets(), "scripts"))
{
	VeroScriptEngine.Result result = engine.executeAsset("scripts/main.vs");
	// Inspect result.success, output, diagnostics and outputTruncated.
}
```

[Экспериментальное мобильное встраивание](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/ru-RU/index.md)

## Явная мобильная локализация

[Явная мобильная локализация](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/ru-RU/index.md)

## Ограничения управляемого байтового хранилища

Android предоставляет эти бюджеты через последние аргументы `maxBufferBytes` / `maxRetainedBytes` полного конструктора `VeroScriptEngine`. Java `long` переносит битовое представление `uint64`; используйте положительные значения в байтах для обычных бюджетов. Значения по умолчанию — 16 MiB / 32 MiB; ноль означает без ограничений.

## Управляемое нативное выполнение и статический AOT

См. [Экспериментальное мобильное встраивание — Управляемое нативное выполнение и статический AOT](../../../../../VeroScriptMobile/Resources/Docs/User/ru-RU/index.md#mobile-jit-selection).

<a id="android-native-selection"></a>

Android принимает `ExecutionBackend`, `jitBackendPath`, созданный приложением каталог `AotPrograms` и `aotProgramId`; для сгенерированных приложений используйте `executePackage`. Нативная инициализация использует `VeroScriptAndroid.h`. Каталоги удерживают свои программы; сгенерированный код точки входа должен оставаться статически слинкованным, а идентификаторы никогда не содержат адресов функций.

## Опциональные SDK для P2P, DataChannel и мобильного GUI

- **P2P и DataChannel (`MOBILE-01`)**: Опциональный мобильный SDK Android P2P/DataChannel поставляет нативные срезы для 2 ABI (`arm64-v8a` / `x86_64`) с выравниванием 16 KiB, совместимые с базовым Android SDK и Bytecode VM.
- **Мобильный GUI / RmlUi / SDL3 App (`MOBILE-03`)**: Android GUI-приложения объединяют мобильные нативные срезы RmlUi/SDL3 с Java-исходниками хоста Android `SDLActivity` (`org.libsdl.app`) в APK с выравниванием страниц 16 KiB. Валидация кросс-сборки, выполнение на эмуляторе и выполнение на физическом устройстве отслеживаются раздельно (`MOBILE-02`).

<!-- docs-navigation -->

---

[Пользовательская документация](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
