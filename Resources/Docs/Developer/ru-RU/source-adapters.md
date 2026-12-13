# Сопровождение адаптеров исходных языков

Используйте эти точки входа для сборок из `Extensions/Language`. Поддерживайте [руководство пользователя](../../User/ru-RU/toolchain/source-adapters.md) согласованным с экспортируемыми интерфейсами пакетов и CLI. Регистрация продукта не зависит от версий исходного проекта и пакетов экосистемы.

<a id="javascript"></a>

## JavaScript

Настройте [аддон](../../../../Extensions/Language/JavaScript/VeroScriptJavaScript/CMakeLists.txt) с помощью CMake 3.25 или новее, C++17, совместимого Interop SDK и переменной `VEROSCRIPT_NODE_INCLUDE_DIR`, указывающей на заголовки Node.js. В Windows также требуется библиотека импорта в `VEROSCRIPT_NODE_LIBRARY` для целевой архитектуры Node. Аддон проверяет Interop ABI и минимальную версию среды выполнения при загрузке. Соберите хостовый компилятор AOT из соседнего проекта [VeroScriptJavaScriptAot](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptAot/CMakeLists.txt) против Core. Укажите его через `VEROSCRIPT_JAVASCRIPT_AOT_COMPILER`, чтобы упаковать вместе с аддоном.

Для мобильных сборок React Native 0.76+ (`veroscript-react-native`, общий для JavaScript и TypeScript на Android API 26+ `arm64-v8a` / `x86_64` с выравниванием страниц 16 КиБ и iOS 15.1+ `arm64` устройство / симулятор `arm64` и `x86_64`) соберите и проверьте чистый C++ Turbo Native Module (JSI) в [VeroScriptJavaScriptMobile](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptMobile/README.md) против совместимого мобильного Interop SDK и бэкенда Bytecode VM.

<a id="typescript"></a>

## TypeScript

[Манифест пакета](../../../../Extensions/Language/TypeScript/package.json) отвечает за раздельные экспорты хоста, фронтенда, транспиляции, генерации привязок и AOT. Объявленная в нём зависимость TypeScript обеспечивает инструментарий исходников. Импорт нативного хоста проверяет версию и возможности JavaScript SDK. Соберите [генератор AOT](../../../../Extensions/Language/TypeScript/VeroScriptTypeScriptAot/CMakeLists.txt) на хосте с CMake 3.25 или новее, C++17 и Core SDK 0.7.1 или новее. Исходники AOT находятся в каталоге `Private` генератора.

<a id="lua"></a>

## Lua

Настройте [VeroScriptLua](../../../../Extensions/Language/Lua/VeroScriptLua/CMakeLists.txt) с CMake 3.25 или новее, C++17, файлами разработки PUC Lua 5.4 и совместимым Interop SDK в `CMAKE_PREFIX_PATH`. В Windows укажите `VEROSCRIPT_LUA_SOURCE_DIR` на каталог `src` PUC Lua 5.4, чтобы собрать и установить совместимый интерпретатор и DLL Lua вместе в компоненте `VeroScriptLua`. Сохраняйте публичную структуру `vs-lua.lua` и `veroscript_tools` при установке инструментов исходников и помощника CMake для AOT.

Компонент устанавливает уведомление о лицензии Lua в `share/licenses/VeroScriptLua`.

Для мобильных сборок Android (API 26+, `arm64-v8a` / `x86_64`) и iOS (15.0+, `arm64` / симулятор `arm64` и `x86_64`) настройте `VeroScriptLua` с `-DVEROSCRIPT_LUA_STATIC=ON`, `-DVEROSCRIPT_LUA_SOURCE_DIR=<lua-5.4-src>` (или совместимой целевой библиотекой Lua 5.4) и `-DCMAKE_PREFIX_PATH=<VeroScriptInteropMobileSDK>`. Проверьте мобильную статическую интеграцию и выравнивание ELF-страниц Android 16 КиБ (`-Wl,-z,max-page-size=16384`) на `Extensions/Language/Lua/Resources/Examples/MobileEmbedding`.

<a id="rust"></a>

## Rust

[Рабочая область Cargo](../../../../Extensions/Language/Rust/Cargo.toml) использует редакцию 2024 и Rust 1.85 или новее. Её точка входа CMake требует CMake 3.26 или новее и динамического Interop SDK. Используйте `cargo build -p veroscript-rust-tools` для автономных инструментов исходников. Хостовый [проект AOT](../../../../Extensions/Language/Rust/VeroScriptRustAot/CMakeLists.txt) использует `VEROSCRIPT_RUST_BUILD_AOT_GENERATOR=ON`. Для автономной конфигурации передайте `VeroScript_DIR`, `VEROSCRIPT_RUST_CPP_AOT_LIBRARY` и `VEROSCRIPT_RUST_CPP_AOT_INCLUDE_DIR` из совместимых хостовых сборок. Установите компонент `VeroScriptRustAot`. Компилируйте сгенерированный код с помощью установленного помощника CMake `veroscript_add_rust_aot_archive`, соблюдая соответствие целевого Interop, компилятора, стандарта C++, библиотеки времени выполнения и идентификатора сборки.

Установите `VEROSCRIPT_RUST_TEST_CLI`, `VEROSCRIPT_RUST_STDLIB`, `VEROSCRIPT_RUST_TEST_VM` и `VEROSCRIPT_RUST_TEST_JIT` для проверки соответствующих опциональных путей интеграции.

Для мобильных сборок Android (`aarch64-linux-android`, `x86_64-linux-android`) и iOS (`aarch64-apple-ios`, `aarch64-apple-ios-sim`, `x86_64-apple-ios`) укажите `VEROSCRIPT_MOBILE_SDK_DIR` на распакованный мобильный Interop SDK, чтобы `veroscript-sys` проверил метаданные среза и скомпоновал статическое замыкание (`VeroScriptInterop`, `VeroScriptCpp`, `VeroScriptBytecodeVm`, `VeroScript`) плюс целевую среду выполнения C++ (`c++_shared` на Android с `-Wl,-z,max-page-size=16384`, `c++` на iOS). Проверьте мобильную компоновку на `Extensions/Language/Rust/Resources/Examples/MobileEmbedding`.

<a id="visual-basic"></a>

## Visual Basic

Используйте [решение](../../../../Extensions/Language/VisualBasic/VeroScript.VisualBasic.slnx) и .NET SDK с необходимыми пакетами целевых платформ. Настольные проекты нацелены на `net8.0` и `net9.0`. Командный проект нацелен на `net8.0`. Настройте `VeroScriptSourceRoot` для ссылок проекта на C# в том же дереве. В противном случае восстановите совместимые пакеты C#, выбранные через `VeroScriptSdkVersion`. `VeroScriptIncludeMobile=true` добавляет мобильные цели .NET 10 в хостовый проект. Для этих целей требуются установленные рабочие нагрузки и совместимые нативные входные файлы C#. Используйте пример встраивания из исходников и `Tests/Aot/VerifyHostFrameworks.ps1` при изменении зависимостей хоста или выбора генерируемых целевых платформ.

<a id="java"></a>

## Java

Настройте [VeroScriptJava](../../../../Extensions/Language/Java/CMakeLists.txt) с CMake 3.25 или новее, C++17, JDK 17+ (`--release 17`) и совместимыми целями Core и Interop (`0x00000102`). Запускайте тестовые цели JNI и AOT с флагом `-Xcheck:jni`. `Java` зарегистрирован как 40-й бизнес в `LANGUAGE_DISTRIBUTIONS` и исключён из мобильных сборок в `MOBILE_EXCLUSIONS`. См. [Сопровождение VeroScript Java](../../../../Extensions/Language/Java/Resources/Docs/Developer/ru-RU/index.md).

<!-- docs-navigation -->

---

[en-US](../en-US/source-adapters.md) · [de-DE](../de-DE/source-adapters.md) · [es-ES](../es-ES/source-adapters.md) · [fr-FR](../fr-FR/source-adapters.md) · [it-IT](../it-IT/source-adapters.md) · [ja-JP](../ja-JP/source-adapters.md) · [ko-KR](../ko-KR/source-adapters.md) · [pt-BR](../pt-BR/source-adapters.md) · [ru-RU](source-adapters.md) · [zh-CN](../zh-CN/source-adapters.md) · [zh-TW](../zh-TW/source-adapters.md)
