# Bytecode VM

`VeroScriptBytecodeVm` — это интерпретатор байт-кода с идентификатором бэкенда `vs-bytecode` и именем дистрибутива `vs-bytecode-vm`. Выбор интерпретатора не зависит от выбора политики выполнения `Vm`, `Mixed` или `Jit`. У «сырого» Core/C++-хоста нет неявного интерпретатора.

## Использование установленного Runtime

Сохраняйте полный согласованный Runtime, включая каталог `Vm/`. Автоматический выбор сначала использует включённые кандидаты из выбранной установленной среды; поставляемый интерпретатор служит резервным вариантом продукта, когда нет подходящего автоматического кандидата VM. Явный выбор или отключение имеют приоритет и не заменяются этим резервным вариантом. Команды ниже выбирают поставляемый идентификатор или совместимый распакованный каталог. Установите `.vspkg` в выбранную среду перед выбором его идентификатора бэкенда. Сама по себе установка не заменяет замороженный домен выполнения; пользовательские идентификаторы требуют поддержки пакета и выбранной среды.

```sh
veroscript --vm-backend=vs-bytecode script.vs
veroscript --vm-backend=./custom-vm script.vs
```

## Встраивание статического SDK

В существующей цели CMake хоста с именем `app` найдите оба согласованных пакета SDK и слинкуйте обе цели. Затем явно настройте каждую «сырую» VM перед выполнением. Одной линковки библиотеки недостаточно для её выбора. Хосты C++ Session/Engine настраивают `FEngineConfig` или используют соответствующий API явного выбора.

```cmake
find_package(VeroScript 0.8.1 EXACT CONFIG REQUIRED)
find_package(VeroScriptBytecodeVm 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE
	VeroScript::VeroScript VeroScript::VeroScriptBytecodeVm)
```

```cpp
#include "VeroScriptVm.h"
#include "VeroScriptBytecodeVmAssembly.h"
#include <sstream>

std::ostringstream output;
VeroScript::VeroScriptVm vm(output);
VeroScript::BytecodeVm::Configure(vm);
```

## Выбор и совместимость

Домен замораживает свой интерпретатор в момент фиксации выполнения; `Clear()` и перезагрузка в Session сохраняют этот выбор. Неудачная конфигурация сохраняет предыдущий выбор. Используйте новую Session, чтобы сменить замороженный интерпретатор. Компиляция, выполняющая обработчики скриптов, также требует явной VM; обычный разбор и компиляция без этих обработчиков — нет. Согласовывайте заголовки SDK, Core, компилятор/runtime, архитектуру и идентификатор бэкенда; совпадение одних только строк версии не гарантирует бинарную совместимость. Статические продукты для Mobile/Web предоставляют собственную явную сборку вместо загрузки настольной библиотеки.

[C++](../../../../../../../Extensions/Language/Cpp/Resources/Docs/User/ru-RU/embedding.md) · [CLI](../../../../../../../VeroScriptCli/Resources/Docs/User/ru-RU/index.md)

Единые правила автоматического, явного и отключённого выбора документированы в разделе [Выбор сервисного бэкенда](../../../../../../../VeroScript/Resources/Docs/User/ru-RU/introduction.md#backend-selection).

`BytecodeVm::Configure(FEngineConfig&)` задаёт поля резервного варианта продукта. Перегрузка для Session использует `SetFallbackVmBackendFactory`, сохраняя явный выбор и кандидатов среды. Напротив, `Configure(vm)` на «сырой» `VeroScriptVm` напрямую вызывает `SetVmBackendFactory`; низкоуровневая VM сама не разрешает установленных кандидатов. Это различие относится и к приведённому выше примеру статического SDK.

<!-- docs-navigation -->

---

[Для пользователей](../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
