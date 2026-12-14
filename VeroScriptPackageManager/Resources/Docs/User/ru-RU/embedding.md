# Использование установленных окружений из C++

Подключайте соответствующий SDK и используйте абсолютные корневые пути. `Load` возвращает неизменяемый снимок установленного окружения с арендами; `BuildCoreEnvironment` подготавливает модули, сервисы и резолверы выполнения. Передавайте одно и то же окружение в компиляцию и выполнение. Сама по себе установка не импортирует объявления и не запускает выполнение. Когда `Engine`/`Session` использует окружение, неуказанные выборы бэкендов следуют его значениям по умолчанию и автоматическим кандидатам; явный выбор имеет приоритет.

Сохраните приведённые ниже файлы как `CMakeLists.txt` и `main.cpp` в одном каталоге. При конфигурации задайте `CMAKE_PREFIX_PATH` на соответствующий установленный Core SDK, затем соберите цель `package-manager-embed`.

Перед конфигурацией в Linux проверьте [предварительные требования PackageManager](../../../../../VeroScriptInstaller/Resources/Docs/User/ru-RU/index.md#linux-package-manager-prerequisites).

```cmake
cmake_minimum_required(VERSION 3.25)
project(PackageManagerEmbed LANGUAGES CXX)
find_package(VeroScript 0.8.1 EXACT CONFIG REQUIRED)
find_package(VeroScriptPackageManager 0.8.1 EXACT CONFIG REQUIRED)
find_package(VeroScriptBytecodeVm 0.8.1 EXACT CONFIG REQUIRED)
add_executable(package-manager-embed main.cpp)
target_link_libraries(package-manager-embed PRIVATE
	VeroScript::VeroScriptPackageManager VeroScript::VeroScriptBytecodeVm)
```

```cpp
#include "VeroScriptPackageManager.h"
#include "VeroScriptCompile.h"
#include "VeroScriptVm.h"
#include "VeroScriptBytecodeVmAssembly.h"
#include <iostream>
int main(int argc, char** argv)
{
	if (argc < 3 || argc > 4)
	{
		std::cerr << "Use absolute project root, entry script and optional stdlib directory paths\n";
		return 2;
	}
	using namespace VeroScript::Packages;
	FPackageManager Manager;
	FEnvironmentInput Input;
	Input.Root = argv[1];
	FDiagnostic Error;
	std::shared_ptr<const FInstalledEnvironment> Installed;
	if (!Manager.Load(Input, Installed, Error))
	{
		std::cerr << Error.Code << ": " << Error.Message;
		return 1;
	}
	FCoreEnvironmentOptions Options;
	Options.EntryRoot = argv[1];
	if (argc == 4)
	{
		Options.StdlibSearchPaths = {argv[3]};
	}
	std::shared_ptr<const VeroScript::FModuleEnvironment> Environment;
	if (!Installed->BuildCoreEnvironment(Options, Environment, Error))
	{
		std::cerr << Error.Code << ": " << Error.Message;
		return 1;
	}
	VeroScript::FCompileOptions Compile;
	Compile.ScriptCompileExtensions.VmBackendFactory = VeroScript::BytecodeVm::CreateFactory(VeroScript::GetVmHostServices());
	Compile.ModuleEnvironment = Environment;
	auto Code = VeroScript::VeroScriptCompile::CompileFile(argv[2], Compile);
	if (!Code.bSuccess)
	{
		std::cerr << Code.Error.Message;
		return 1;
	}
	VeroScript::VeroScriptVm Vm(std::cout);
	VeroScript::BytecodeVm::Configure(Vm);
	std::string Failure;
	if (!Vm.SetModuleEnvironment(Environment, Failure))
	{
		std::cerr << Failure;
		return 1;
	}
	if (!Vm.Execute(*Code.Module, VeroScript::ERunMode::Script))
	{
		std::cerr << Vm.GetError().Message;
		return 1;
	}
	return Vm.GetProcessExitCode();
}
```

Пример принимает абсолютные пути к корню проекта и входному скрипту, а также необязательный абсолютный путь к каталогу стандартной библиотеки третьим аргументом. Для импортов вроде `core.vs` или `compiler.vs` передавайте соответствующий каталог `assets/stdlib` из Core SDK; добавляйте его в `FCoreEnvironmentOptions.StdlibSearchPaths` до вызова `BuildCoreEnvironment`, чтобы окружение авторизовало его. Установка расширения не развёртывает стандартную библиотеку автоматически.

`Combine(base, overlay)` является явной операцией и не скачивает файлы, не перезаписывает lockfile и не запускает процессоры. Объединяйте существующие нативные привязки и процессоры через `BaseBindings`/`BaseProcessors` до публикации; `PrepareBindings` предоставляет необходимые конкретные нативные обобщённые типы. Не добавляйте после этого отдельный приватный реестр `Session`. Очистите или замените `Session` перед применением другого окружения.

`entries.native` объявляет `id/path/linkage/roles`; для анализа также требуются `catalog` и `componentVersion`. `AnalysisOnly` не запускает фабрики целевой платформы. Статические модули требуют запрос хоста `StaticExtensions` и согласованный `ContentIdentity`. Объекты, обратные вызовы и провайдеры сохраняют своих владельцев. Нативные и GUI-реализации сервисов остаются доверенными интеграциями хоста.

`LoadDeployment` читает проверенное автономное замыкание без SDK, кэша и сети. Компиляция исходников с `entries.compiler` требует окружения компиляции; `RuntimeOnly` не регистрирует эти процессоры, но сгенерированный переносимый байткод может выполняться. Перезагрузка в хосте создаёт новый снимок и переключает простаивающего потребителя, не изменяя работающие сеансы.

[Пример SDK](../../../Examples/Embed/main.cpp) · [C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/ru-RU/embedding.md)

## Установка по списку из C++

Внутри существующей функции хоста задайте `FRequest.RequirementFiles` и вызовите `Execute`. Пути разрешаются относительно `Environment.WorkingDirectory`, а не выбранного корня проекта; вложенные файлы и локальные дистрибутивы разрешаются относительно содержащего их файла. Используйте это поле только с `Install`. Фрагмент ниже предполагает тот же корректный локальный пример и `requirements.txt`, что и в руководстве по спискам зависимостей. Замените оба абсолютных пути рабочей области.

```cpp
using namespace VeroScript::Packages;
FRequest Request;
Request.Operation = EOperation::Install;
Request.Environment.WorkingDirectory = "/absolute/workspace";
Request.Environment.Root = "/absolute/workspace/app";
Request.Options.Offline = true;
Request.RequirementFiles = {"requirements.txt"};
FResult Result;
FDiagnostic Error;
if (!FPackageManager{}.Execute(Request, Result, Error))
{
	std::cerr << Error.Code << ": " << Error.Message << " " << Error.Field;
}
```

## Политика VM и установленных компиляторов

Этот пример явно компонует и выбирает статический SDK `VeroScriptBytecodeVm`. Чтобы вместо этого использовать установленный интерпретатор, вызовите `FInstalledEnvironment::LoadVmBackend(id, factory, error)` и после успеха передайте эту фабрику исполняющему хосту. Установка бэкенда не выбирает его автоматически для сырой `Core VM`. Удерживайте владельцев фабрики и окружения живыми во время выполнения.

`FCoreEnvironmentOptions.ScriptCompileExtensions` задаёт доверенную политику для установленных расширений компиляции. Их корни поступают из `entries.compiler`; корни, переданные вызывающей стороной, не заменяют эти записи. Ядро объединяет эту политику с каждым запросом компиляции, сохраняя более строгие конечные бюджеты и пересекая разрешённые корни исходников. Передавайте фабрику VM или путь для скриптов компиляции, но никогда не оба сразу. Хуки установки используют отдельный управляемый домен. Настольные хосты SDK выбирают бэкенд через `FClientOptions.VmBackendFactory` или `VmBackendPath`. Настольные команды пакетов по умолчанию используют бэкенд из `Vm/` рядом с исполняемым файлом. Переопределить его можно флагом `--vm-backend=<file-or-directory>`. Относительные пути отсчитываются от каталога запуска. Мобильные и веб-хосты, собранные со статической VM, могут продолжать использовать это значение по умолчанию. Используйте `auto` или `vs-bytecode` для поставляемого бэкенда. Используйте `none`, чтобы отключить VM хуков. Если транзакции требуется хук, выберите доступный бэкенд и повторите попытку. Для пути с таким именем используйте `./none`.

Единые правила автоматического, явного и отключённого выбора описаны в разделе [Выбор бэкенда сервиса](../../../../../VeroScript/Resources/Docs/User/ru-RU/introduction.md#backend-selection).

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/User/ru-RU/index.md) · [en-US](../en-US/embedding.md) · [de-DE](../de-DE/embedding.md) · [es-ES](../es-ES/embedding.md) · [fr-FR](../fr-FR/embedding.md) · [it-IT](../it-IT/embedding.md) · [ja-JP](../ja-JP/embedding.md) · [ko-KR](../ko-KR/embedding.md) · [pt-BR](../pt-BR/embedding.md) · [ru-RU](embedding.md) · [zh-CN](../zh-CN/embedding.md) · [zh-TW](../zh-TW/embedding.md)
