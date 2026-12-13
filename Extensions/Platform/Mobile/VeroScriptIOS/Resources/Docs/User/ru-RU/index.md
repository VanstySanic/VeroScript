# iOS — Экспериментальное мобильное встраивание

Экспериментальный статический XCFramework ориентирован на iOS 15+, устройства `arm64` и симулятор `arm64`/`x86_64`. Импортируйте `VeroScriptIOS` и линкуйте `Foundation`/`libc++`; не встраивайте его как динамический фреймворк. Сохраняйте иерархию `assets/stdlib` в бандле приложения и проверяйте URL ресурсов. `VSMConfiguration` копирует настройки и `sourceResources`; пересоздавайте движок для применения обновлений. Используйте абсолютные файловые метки, совпадающие с импортами, и принадлежащий приложению каталог кеша с правами записи — никогда не используйте доступный только для чтения бандл. Выполняйте скрипты в рабочей очереди; ARC должен удерживать движок живым на время выполнения и отмены. Каждый вызов создаёт свежее состояние; отмените и дождитесь завершения перед освобождением. `outputUTF8`/`diagnosticsUTF8` имеют тип `NSData`, сохраняют NUL и при усечении могут обрываться посреди символа. Этот SDK остаётся экспериментальным. Проверяйте интеграцию вашего приложения на целевых симуляторах и физических устройствах перед развёртыванием.

[Экспериментальное мобильное встраивание](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/ru-RU/index.md)

## Явная мобильная локализация

[Явная мобильная локализация](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/ru-RU/index.md)

## Ограничения управляемого байтового хранилища

`VSMConfiguration.maxBufferBytes` ограничивает один управляемый байтовый буфер; `VSMConfiguration.maxRetainedBytes` ограничивает удерживаемое резервное хранилище. Их значения по умолчанию составляют 16 MiB и 32 MiB соответственно; ноль отключает соответствующее ограничение. Задавайте их до создания `VSMEngine`; движок копирует свою конфигурацию.

## Управляемое нативное выполнение и статический AOT

См. [Экспериментальное мобильное встраивание — Управляемое нативное выполнение и статический AOT](../../../../../VeroScriptMobile/Resources/Docs/User/ru-RU/index.md#mobile-jit-selection).

См. [Экспериментальное мобильное встраивание — Управляемое нативное выполнение и статический AOT](../../../../../VeroScriptMobile/Resources/Docs/User/ru-RU/index.md#mobile-core-aot).

<a id="ios-native-selection"></a>

На iOS создавайте программу через `VSMAotProgram.programWithFactory:error:` и настраивайте `VSMConfiguration.aotPrograms` / `aotProgramId`; выполняйте сгенерированный пакет с помощью `executePackage`. Каталоги удерживают свои программы; код точки входа должен оставаться статически слинкованным, а идентификаторы никогда не содержат адресов функций. `VSMAotProgramFactory` получает ненулевые выходные указатели, значения которых (программа/ошибка) могут быть нулевыми. Фабрика возвращает `vs_interop_status`; метод Objective-C возвращает допускающую `nil` программу и может передать `NSError` через опциональный параметр ошибки. Проверяйте возвращённую программу перед использованием; если она равна `nil`, изучите `NSError`, если был передан выходной параметр ошибки.

## Ресурсы бандла и выполнение

<a id="ios-application-resources"></a>

Для скомпилированного приложения используйте соответствующий настольный CLI, чтобы создать публичный контейнер `.vsapp`. Включите его в бандл приложения и передайте его байты как `NSData` в `executePackage:fileLabel:error:` в рабочей очереди. Используйте абсолютную файловую метку. См. [Пакеты и распространение](../../../../../../../../VeroScriptCli/Resources/Docs/User/ru-RU/packages.md).

Линкуйте статический `VeroScriptIOS.xcframework` с `Foundation`/`libc++`; его модуль также предоставляет `VeroScriptInterop.h` для потребителей C ABI. Копируйте стандартную библиотеку без уплощения каталогов. В примере `stdlibURL` — проверенный URL этого развёрнутого каталога, а `cacheURL` — существующий доступный для записи каталог, принадлежащий приложению. Вызывайте в рабочей очереди хоста. Движок копирует конфигурацию, включая `sourceResources`; абсолютные виртуальные метки должны совпадать с импортами. Пересоздавайте движок при изменении ресурсов.

```objc
@import VeroScriptIOS;

// Call on a host worker queue after validating both URLs.
static VSMExecutionResult* RunExample(NSURL* stdlibURL, NSURL* cacheURL, NSError** error)
{
	VSMConfiguration* config = [VSMConfiguration new];
	config.stdlibDirectory = stdlibURL.path;
	config.cacheDirectory = cacheURL.path;
	VSMEngine* engine = [[VSMEngine alloc] initWithConfiguration:config error:error];
	if (!engine)
	{
		return nil;
	}
	NSData* source = [@"void main(){print(42);}" dataUsingEncoding:NSUTF8StringEncoding];
	return [engine executeSource:source fileLabel:@"/veroscript/scripts/main.vs" error:error];
}
```

Для этого исходного кода успешный результат имеет `success == YES`, код возврата `0` и байты `outputUTF8` `0x34 0x32 0x0A`. Результат `nil` означает ошибку API: проверьте `NSError`, если он был запрошен. Непустой результат с `success == NO` содержит диагностику скрипта или сведения об ошибке. Сохраняйте вывод в виде `NSData`, когда важно сохранить NUL или усечённый суффикс UTF-8. Эти примеры описывают ожидаемое поведение и не заменяют приёмку приложения.

## Опциональные SDK для P2P, DataChannel и мобильного GUI

- **P2P и DataChannel (`MOBILE-01`)**: Опциональный мобильный SDK iOS P2P/DataChannel поставляет статический XCFramework из 3 срезов (`arm64` устройство, `arm64` симулятор, `x86_64` симулятор), совместимый с `VeroScriptIOS` и Bytecode VM.
- **Мобильный GUI / RmlUi / SDL3 App (`MOBILE-03`)**: GUI-приложения iOS интегрируют мобильные срезы RmlUi/SDL3 через целевой хост `VeroScriptIOSGuiApp`. Валидация кросс-сборки, выполнение на iOS Simulator и выполнение на физическом устройстве отслеживаются раздельно (`MOBILE-02`).

<!-- docs-navigation -->

---

[Пользовательская документация](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
