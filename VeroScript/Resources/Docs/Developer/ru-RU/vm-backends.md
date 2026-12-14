# Заменяемые бэкенды VM

<a id="vm-provider-assembly"></a>

Core владеет программами, значениями, логическими кадрами, языковыми операциями, управлением выполнением и диспетчеризацией. Полный интерпретатор байт-кода принадлежит `VeroScriptBytecodeVm` в `Modules/Execution/VeroScriptBytecodeVm`. Его идентификатор бэкенда — `vs-bytecode`; имя пакета — `vs-bytecode-vm`. Чистый Core не выбирает неявно ни VM, ни JIT. Runtime явно подключает официальную динамическую библиотеку в `Vm/`; статические продукты Interop, Web и мобильных платформ явно внедряют свою VM.

## Статическая сборка

```cmake
find_package(VeroScript 0.8.1 CONFIG REQUIRED)
find_package(VeroScriptBytecodeVm 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::VeroScript VeroScript::VeroScriptBytecodeVm)
```

```cpp
#include "VeroScriptBytecodeVm.h"
#include "VeroScriptVm.h"

auto factory = VeroScript::BytecodeVm::CreateFactory(VeroScript::GetVmHostServices());
VeroScript::VeroScriptVm vm(output);
std::string error;
if (!vm.SetVmBackendFactory(factory, error))
{
	throw std::runtime_error(error);
}
```

## Динамическая сборка

```cpp
if (!vm.SetVmBackendPath("./Vm", error))
{
	throw std::runtime_error(error);
}
```

```text
veroscript --vm-backend vs-bytecode app.vs
veroscript --vm-backend ./custom-vm app.vs
veroscript --vm-backend ./Vm/VeroScriptVmBytecode.dll app.vs
```

Выбор принадлежит домену выполнения и фиксируется в момент фиксации выполнения скрипта. `Session.Clear()` не снимает эту фиксацию. Каждый активный контекст имеет отдельный экземпляр; синхронный повторный вход использует тот же активный экземпляр. Официальный бэкенд может повторно использовать один полностью простаивающий экземпляр в том же домене и потоке. Неудачная настройка сохраняет предыдущий выбор; ошибку до входа в выполнение можно исправить.

Процессоры компиляции скриптов также требуют явного выбора выполнения: `FCompileOptions::ScriptCompileExtensions.VmBackendFactory` или `.VmBackendPath`. Разбор, обычная компиляция и анализ, не выполняющие процессоры, не требуют VM. Рабочие потоки и изолированные контексты завершения наследуют выбор и действующие правила управления выполнением.

## Автономная сборка и SDK

Контракт выполнения состоит только из заголовочных файлов и не линкует бинарник Core. Бэкенды вызывают языковые операции через службы, предоставляемые их фактическим владельцем Core. Хосты линкуют Core вместе со статической VM или линкуют Core и загружают динамическую VM. Объединённый SDK может содержать оба варианта; само по себе линкование не выполняет регистрацию.

```text
cmake --install <build> --component VeroScriptExecutionContract --prefix <sdk>
cmake --install <build> --component VeroScriptBytecodeVmSdk --prefix <sdk>
cmake -S Modules/Execution/VeroScriptBytecodeVm -B <vm-build> -DCMAKE_PREFIX_PATH=<sdk>
```

## Ограничения выполнения и публикации

`EExecutionBackend::Vm`/`Mixed`/`Jit` остаётся отдельной политикой. По умолчанию JIT не выбирается. Отсутствие VM или возможности возвращает ошибку без повторной подготовки аргументов и без скрытого отката. Ограничения, отмена, разрешения и общая ограниченная очистка сохраняют семантику Core. Незавершённая очистка или некорректное состояние бэкенда требуют сброса Session. Версия продукта — `0.8.1`; бинарные файлы также должны совпадать по отпечаткам публичных заголовков, компилятору, STL, CRT, платформе и раскладкам. В Windows используются совпадающие настройки `/MD`; на iOS и в Web используется статическая сборка. Настольные тесты не заменяют проверку мобильного инструментария и устройств.

Независимый дистрибутив поставляет переносимый архив ZIP/tar и устанавливаемый `.vspkg` с манифестом в корне архива. Устанавливайте последний командой `veroscript install ./vs-bytecode-vm-0.8.1-<target>.vspkg --path=<project>`. Установка регистрирует службу `vm` и идентификатор `vs-bytecode`; она не изменяет существующий домен выполнения. Переносимую распаковку можно выбрать напрямую по файлу или каталогу.

## Компиляция без VM

```cmake
find_package(VeroScript 0.8.1 CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::VeroScript)
```

```cpp
#include "VeroScriptCompile.h"

auto compiled = VeroScript::VeroScriptCompile::CompileSource(
	"int answer(){return 42;}", "answer.vs");
// compiled.bSuccess / compiled.Error / compiled.Module
```

GUI и другие хосты C++ SDK передают выбранную VM через `FEngineConfig`; скрипты разметки используют `Gui::FMarkupScriptOptions::Engine`. Адаптеры сохраняют этот выбор; чистый C++ SDK не выбирает бэкенд неявно. Автономные тесты модулей репозитория могут явно передавать `-DVEROSCRIPT_TEST_VM_LIBRARY=<matching dynamic backend file>`.
