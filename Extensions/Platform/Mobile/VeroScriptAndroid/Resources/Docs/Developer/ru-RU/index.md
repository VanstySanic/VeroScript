# Android — Документация для разработчиков

Android владеет адаптером Java/JNI и интеграцией AAR/Prefab. Диспетчеризацию UI и жизненный цикл приложения оставляйте в адаптере/хосте. JNI использует стандартные байтовые массивы UTF-8 и явную загрузку каталогов / выбор языка; переведённые исключения не должны использовать модифицированный UTF-8 JNI. Настольный дымовой тест JNI использует настоящую JVM и тестовый `AssetManager` и не заменяет приёмку на устройствах Android.

Общие обязанности по встроенной сборке, времени жизни, выходным пакетам и локализации поддерживаются в [Mobile](../../../../../VeroScriptMobile/Resources/Docs/Developer/ru-RU/index.md).

```text
python Resources/Tools/Packaging/package-veroscript-mobile.py android --out-root dist/mobile/android
```

Для сборки Android требуются JDK 17, Gradle 8.11.1, AGP 8.9.2, SDK 35, NDK 28.2.13676358 и CMake 3.31.6. Проверяйте файлы JNI/Interop/libc++ обоих ABI, идентификацию Android/API и 16-килобайтное выравнивание ELF LOAD. Проверки на устройстве/эмуляторе, R8 и выравнивание ZIP итогового APK остаются обязательными.

[Пользовательская документация](../../User/ru-RU/index.md)

## Мобильные ресурсы и локализация

Общий перечень мобильных каталогов, пути развёртывания и процедура явной загрузки поддерживаются в [Mobile](../../../../../VeroScriptMobile/Resources/Docs/Developer/ru-RU/index.md#mobile-localization).

Владение буферами переводов, ошибки и сопровождение экспортов описаны в [Interop](../../../../../../../../VeroScriptInterop/Resources/Docs/Developer/ru-RU/abi-and-lifetime.md#localization-abi).

[Валидация Android AAR на целевом устройстве](device-validation.md)

Базовый Android AAR явно собирает поддержку Application (`VEROSCRIPT_BUILD_APPLICATION=ON`), в том числе во встроенных (embedded-only) сборках. Сохраняйте `assets/veroscript/licenses/MINIZ-LICENSE.txt`, `JSON-LICENSE.txt` и `SHA256-LICENSE.txt` наряду с `LICENSE` и уведомлениями NDK. Мобильный верификатор требует их наличия; включение контейнеров приложений не включает клиент установки пакетов и настольные инструменты.

<a id="jni-host-fixture"></a>

Для опционального настольного JNI-стенда настройте `VEROSCRIPT_TEST_ANDROID_JNI_HOST=ON`, `BUILD_TESTING=ON` и настоящий JDK через `JAVA_HOME`. Соберите `VeroScriptAndroidHostSmoke` и запустите запись CTest `VeroScriptAndroidJniHostSmoke`. Она использует настоящий JNI-адаптер и тестовый `AssetManager` для проверки UTF-8/NUL, импортов, исключений, отмены и освобождения ресурсов под `-Xcheck:jni`; это не подтверждает результаты Android ABI/API, APK или устройства. Целевая приёмка поддерживается в [руководстве по валидации на устройстве](device-validation.md).

<!-- docs-navigation -->

---

[Документация для разработчиков](../../../../../../../../Resources/Docs/Developer/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
