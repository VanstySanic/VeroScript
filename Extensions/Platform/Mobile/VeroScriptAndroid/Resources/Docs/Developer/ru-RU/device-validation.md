# Валидация Android AAR на целевом устройстве

## Предварительные требования и сборка

Этот автономный тестовый стенд использует собранный базовый AAR через Java/JNI и C11/C++17 Prefab; он не компилирует вторую копию Core. Его релизный APK по умолчанию включает R8 и использует отладочный ключ подписи только для стенда. Используйте Python 3.11+ и зафиксированные версии JDK, Gradle, SDK, NDK и CMake из [руководства по сборке Android](index.md). Сначала соберите соответствующие артефакты SDK в новый выходной каталог. Флаг `--with-asmjit` дополнительно подготавливает опциональный JIT AAR.

```text
python Resources/Tools/Packaging/package-veroscript-mobile.py android --with-asmjit --out-root dist/mobile/android-acceptance --gradle <Gradle-8.11.1-executable>
```

## Запуск на явной целевой системе

Запустите эмулятор или подключите устройство с включённой отладкой, затем выберите его точный серийный номер из вывода `adb devices`. Укажите соответствующий базовый AAR; в примере явно запрашивается ABI установки `x86_64`.

```text
python Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Tests/Device/run.py --aar <absolute-base.aar> --sdk <Android-Sdk> --gradle <Gradle-8.11.1-executable> --java-home <JDK-17> --serial <adb-serial> --abi x86_64 --out <report-directory>
```

Добавьте `--jit-aar <absolute-jit.aar>` для опционального бэкенда и счётчиков управляемого нативного выполнения. Используйте `--abi arm64-v8a` для среза ARM64. `--page-size 4096` или `--page-size 16384` проверяет размер страницы нативного Bionic `sysconf`; `--debug` выбирает неминифицированный вариант. Покройте API 26 и более поздние версии, а также оба размера страниц. Используйте отдельный выходной каталог для каждой конфигурации. При квалификации JNI дополнительно включайте CheckJNI на тестовом эмуляторе.

## Результаты и область приёмки

Скрипт запуска удаляет или заменяет только тестовое приложение, объявленное в [его конфигурации сборки](../../../../Resources/Tests/Device/build.gradle.kts), и его данные, оставляя выбранное устройство или эмулятор запущенным. Он сохраняет APK, журналы команд, `commands.json` и `device-smoke.json`. Проверяются 16-килобайтное ZIP-выравнивание итогового APK, возвращённые результаты тестов и `INSTRUMENTATION_CODE: -1`; одного кода завершения процесса `adb` недостаточно. Каждая попытка сначала устанавливает `acceptancePassed` в `false`. Оно становится `true` только после прохождения всех проверок, включая запрошенный ABI и размер страницы.

Тестовые сценарии охватывают импорты ассетов и имена Unicode, вывод UTF-8/NUL, округление float32, бюджеты памяти/выполнения/вывода, повторное использование кеша, отклонение возможностей, восстановление, явный выбор бэкенда, отмену, отклонение параллельного выполнения, закрытие, локализацию и время жизни JNI-каталога AOT. Сценарий каталога не запускает сгенерированный бизнес-код AOT. Библиотека ARM64 под нативной трансляцией эмулятора не заменяет квалификацию на физическом оборудовании ARM64; сохраняйте фактическую идентификацию устройства/эмулятора и хеши артефактов вместе с отчётом. Этот стенд не заменяет приёмку Python, C#, графики или финального приложения.

Приведённый ниже регрессионный тест обработки отчётов на чистом Python имитирует нативные команды. Он проверяет логику скрипта запуска, а не среду выполнения Android. Наличие стенда, проверка только на хосте или одна лишь сборка не являются приёмкой целевой платформы.

```text
python -m unittest discover -s Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Tests/Device -p test_run.py
```

<!-- docs-navigation -->

---

[Android](index.md) · [VeroScript](../../../../../../../../Resources/Docs/Developer/ru-RU/index.md)

Язык: [en-US](../en-US/device-validation.md) · [de-DE](../de-DE/device-validation.md) · [es-ES](../es-ES/device-validation.md) · [fr-FR](../fr-FR/device-validation.md) · [it-IT](../it-IT/device-validation.md) · [ja-JP](../ja-JP/device-validation.md) · [ko-KR](../ko-KR/device-validation.md) · [pt-BR](../pt-BR/device-validation.md) · [ru-RU](device-validation.md) · [zh-CN](../zh-CN/device-validation.md) · [zh-TW](../zh-TW/device-validation.md)
