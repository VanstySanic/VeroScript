# Языковые адаптеры

Используйте коллекцию выпуска для вашей версии VeroScript, чтобы выбрать загрузки для вашей операционной системы и архитектуры хоста. Для нативного встраивания получите совместимый [Interop SDK](../../../../../VeroScriptInterop/Resources/Docs/User/ru-RU/index.md) и [Bytecode VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/ru-RU/index.md), если этого требует адаптер. [WebAssembly SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/ru-RU/index.md) доступен отдельно.

<a id="javascript"></a>

## JavaScript

Используйте Node.js 18 или новее. Выберите npm-архив `veroscript` для вашего процесса Node.js и установите загруженный файл через `npm install`. Пакет включает аддон Node-API 8 и совместимую нативную библиотеку Interop. Импортируйте `veroscript` для использования `Session`, включая `loadSource`, `run` и `close`.

Используйте точку входа `veroscript/tools` или `veroscript-js` для анализа, транспиляции и генерации привязок. Эти три инструмента используют TypeScript 5.9.x в качестве парсера. Для AOT используйте хостовый компилятор `veroscript-js-aot` или передайте путь к нему в `veroscript-js aot` через `--compiler`.

Команда `veroscript-js transpile` по умолчанию проверяет свой вывод с помощью нативного SDK. Используйте `--no-check` только для преобразования исходного кода. `bindgen --catalog` также требует нативного SDK.

Для мобильного встраивания на Android (API 26+, `arm64-v8a` / `x86_64`, выравнивание страниц 16 КиБ) и iOS (15.1+, устройство `arm64` и симулятор `arm64` / `x86_64`) установите общий npm-архив `veroscript-react-native` (`VeroScriptJavaScriptMobile`) — Turbo Native Module (JSI) для React Native 0.76+ — с бэкендом Bytecode VM. Архив содержит `dist/index.cjs`, `dist/index.mjs` и объявления TypeScript `dist/index.d.ts`, сохраняет различие `bytes` (`Uint8Array`) и `string` при передаче туда и обратно (включая NUL/старшие байты и текст, похожий на Base64) и очищает нативные сессии при аннулировании/перезагрузке экземпляра React Native (`SDK-01`). На Android укажите свойство Gradle `veroscriptInteropSdkDir` или переменную окружения `VEROSCRIPT_MOBILE_SDK_DIR` на совместимый мобильный Interop SDK; на iOS зарегистрируйте и скомпонуйте совместимый мобильный Interop SDK через `VeroScriptReactNative.podspec`. Мобильные цели остаются экспериментальными; проверяйте их на целевых симуляторах/эмуляторах и физических устройствах.

<a id="typescript"></a>

## TypeScript

Используйте Node.js 18.3 или новее. Установите переносимый npm-архив `veroscript-typescript`. Для настольного встраивания также установите совместимый нативный архив `veroscript` того же выпуска и для того же хоста. Для мобильного встраивания на Android и iOS используйте объявления TypeScript, встроенные непосредственно в `veroscript-react-native` (`dist/index.d.ts`); настольные инструменты Node `veroscript-typescript` остаются опциональным хостовым пакетом. Точки входа фронтенда, транспилятора и генератора привязок работают независимо от нативной среды выполнения. Используйте разрешение модулей NodeNext для проектов Node.js.

`vs-typescript aot` принимает входной файл `.vs` и хостовый исполняемый файл `VeroScriptTypeScriptAot`, переданный через `--generator`. Используйте совместимый архив TypeScript Tools, если он указан для вашего хоста.

Объявления хоста используют синтаксис TypeScript 5.0.

<a id="lua"></a>

## Lua

Распакуйте архив Lua SDK для вашего хоста и используйте PUC Lua 5.4 со знаковыми 64-битными целыми числами и числами двойной точности. Добавьте его путь `share/lua/5.4/?.lua` в `LUA_PATH`, а шаблон нативного модуля (например, `lib/lua/5.4/?.dll` или `lib/lua/5.4/?.so`) в `LUA_CPATH`, затем загрузите `require("veroscript")`. В Windows используйте `bin/VeroScriptLuaInterpreter.exe` из SDK, чтобы интерпретатор и модуль использовали одну и ту же DLL Lua.

Для мобильного встраивания на Android (API 26+, `arm64-v8a` / `x86_64`, выравнивание ELF-страниц 16 КиБ через `-Wl,-z,max-page-size=16384`) и iOS (15.0+, устройство `arm64` и симулятор `arm64` / `x86_64`) подключайте зарегистрированный платформенный архив `VeroScriptLuaMobileSDK` через `find_package(VeroScriptLua CONFIG REQUIRED)` (поддерживаются как встроенный Lua 5.4, так и переносимые внешние установки PUC Lua 5.4, `SDK-03`), компонуйте `VeroScript::VeroScriptLua` и регистрируйте модуль в каждом `lua_State*` через `luaL_requiref(L, "veroscript", luaopen_veroscript, 0)` или `veroscript_lua_register_module(L, stdlib_dir, localization_dir)`. Сборка из исходников (`-DVEROSCRIPT_LUA_STATIC=ON`) описана в руководстве разработчика.

Запускайте `lua "<sdk>/share/lua/5.4/vs-lua.lua"` с командами `check`, `transpile` или `bindgen` для исходников Lua. Эти инструменты используют Lua 5.4. Помощнику CMake для AOT дополнительно требуется совместимый CLI VeroScript, а для нативного вывода нужен компилятор C++.

<a id="rust"></a>

## Rust

Используйте Rust 1.85 или новее. Распакуйте переносимый Cargo SDK и подключите `VeroScriptRust` как зависимость по пути. Добавьте совместимый нативный Interop SDK и укажите `VEROSCRIPT_INTEROP_LIB_DIR` на его каталог библиотек. Явная переменная `VEROSCRIPT_INTEROP_STATIC_ARCHIVE` выбирает конкретный статический архив. Отдельные файлы `.crate` используют формат архивов реестра Cargo.

Для мобильного встраивания на Android (`aarch64-linux-android` / `arm64-v8a`, `x86_64-linux-android` / `x86_64`, API 26+) и iOS (`aarch64-apple-ios`, `aarch64-apple-ios-sim`, `x86_64-apple-ios`, iOS 15.0+) с бэкендом Bytecode VM укажите `VEROSCRIPT_MOBILE_SDK_DIR` на распакованный каталог мобильного Interop SDK. `veroscript-sys` выберет подходящий срез и скомпонует статическое замыкание (`VeroScriptInterop`, `VeroScriptCpp`, `VeroScriptBytecodeVm`, `VeroScript`) вместе с целевой средой выполнения C++ (`c++_shared` на Android, `c++` на iOS). На Android упакуйте совместимую `libc++_shared.so`, передайте `-Wl,-z,max-page-size=16384` и соблюдайте выравнивание ELF/ZIP 16 КиБ. Пример крейта `MobileEmbedding` находится в дереве исходников по пути `Extensions/Language/Rust/Resources/Examples/MobileEmbedding/Cargo.toml` (не внутри переносимого архива выпуска `.crate`).

Из распакованной рабочей области Cargo выполните `cargo --config .cargo/config.toml install --offline --locked --path VeroScriptRustTools`, чтобы установить `veroscript-rust`. Он может анализировать код Rust, генерировать привязки или транспилировать поддерживаемый код Rust. Команде `aot` также требуются хостовый `--generator` и целевой `--target`.

<a id="visual-basic"></a>

## Visual Basic

Добавьте `VeroScript.VisualBasic` из NuGet-пакетов выпуска вместе с совместимым единым 4-TFM пакетом `VeroScript.CSharp` (`net8.0`, `net9.0`, `net10.0-android`, `net10.0-ios`) в источнике пакетов. Упакованная библиотека нацелена как на настольные платформы (`.NET 8` и `.NET 9`), так и на мобильные (`net10.0-android` для Android API 26+ `arm64-v8a` / `x86_64` и `net10.0-ios` для iOS 15.0+ устройство `arm64` и симулятор) с Interop ABI `0x00000102`; см. пример проекта `MobileLibrary` в `Extensions/Language/VisualBasic/Resources/Examples/MobileLibrary/MobileLibrary.vbproj`. На настольных платформах используйте совместимый нативный Interop SDK и при необходимости укажите `VEROSCRIPT_INTEROP_LIBRARY` на его абсолютный путь к библиотеке. Пример встраивания из исходников принимает совместимую библиотеку VM в качестве первого аргумента.

Установите NuGet-пакет `VeroScript.VisualBasicTools` как инструмент .NET, чтобы получить `vs-vb` с командами `analyze`, `bind`, `transpile` и `aot`. Для AOT требуется совместимый исполняемый файл среды выполнения через `--runtime`. Сгенерированный проект по умолчанию нацелен на `net8.0`. Используйте `--target-framework`, если проектам хоста требуется другая совместимая платформа.

<a id="java"></a>

## Java

Используйте JDK 17 или новее (`--release 17`). Распакуйте архив настольного Java SDK для вашего хоста (`win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`) и разверните общий JAR вместе с соответствующим нативным JAR-классификатором (или явными нативными библиотеками Interop `0x00000102` и Bytecode VM). Сопутствующий хостовый архив `VeroScriptJavaTools` предоставляет фронтенд, BindGen, транспилятор и генератор AOT. Этот настольный Java SDK не является мобильным дистрибутивом: для Android используйте специализированный [Android SDK](../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/ru-RU/index.md); на iOS отсутствует среда выполнения JVM. См. [руководство по Java SDK](../../../../../Extensions/Language/Java/Resources/Docs/User/ru-RU/index.md).

<!-- docs-navigation -->

---

[en-US](../../en-US/toolchain/source-adapters.md) · [de-DE](../../de-DE/toolchain/source-adapters.md) · [es-ES](../../es-ES/toolchain/source-adapters.md) · [fr-FR](../../fr-FR/toolchain/source-adapters.md) · [it-IT](../../it-IT/toolchain/source-adapters.md) · [ja-JP](../../ja-JP/toolchain/source-adapters.md) · [ko-KR](../../ko-KR/toolchain/source-adapters.md) · [pt-BR](../../pt-BR/toolchain/source-adapters.md) · [ru-RU](source-adapters.md) · [zh-CN](../../zh-CN/toolchain/source-adapters.md) · [zh-TW](../../zh-TW/toolchain/source-adapters.md)
