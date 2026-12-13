# Python на Android и iOS

Используйте мобильный SDK встраивания, соответствующий целевой минорной версии CPython. Android поддерживает релизные сборки CPython 3.13/3.14/3.15 с GIL, arm64-v8a/x86_64 и API 26+. iOS поддерживает ту же единую матрицу версий 3.13/3.14/3.15, iOS 15+, устройства arm64 и симуляторы arm64/x86_64 (`MOBILE-04`). Настольные wheel не могут заменить этот SDK. CPython и его зависимости предоставляются встраивающим приложением. Проверка кросс-сборки/упаковки, запуски на симуляторе/эмуляторе и запуски на физических устройствах отслеживаются отдельно (`MOBILE-02`/`MOBILE-04`); эти интеграции остаются экспериментальными и требуют проверки на целевом симуляторе/эмуляторе и физических устройствах перед развёртыванием.

На Android разверните `jniLibs/<abi>/` соответствующего среза и целевые библиотеки CPython. Используйте одну совместимую библиотеку `libc++_shared.so` для всех нативных зависимостей. Сохраните `python/veroscript/`, включая `stdlib/`, `localization/` и `py.typed`, в извлечённом каталоге, принадлежащем приложению. До первого импорта установите `VEROSCRIPT_ANDROID_NATIVE_LIB_DIR` на абсолютный путь `ApplicationInfo.nativeLibraryDir` установленного приложения и добавьте каталог, содержащий `veroscript/`, в `sys.path`. Приложение должно извлекать свои JNI-библиотеки (`useLegacyPackaging = true`); имя актива APK не является путём к нативной библиотеке.

На iOS встройте и подпишите соответствующие `Python.xcframework` и `VeroScriptPython.xcframework`. Сохраните `python/veroscript/` в пакете приложения, `_veroscript.fwork` и маркер `.origin` фреймворка. Добавьте `<app-bundle>/python` в `sys.path` и отключите запись байт-кода в пакет, доступный только для чтения. Загрузчик фреймворков Apple целевого интерпретатора разрешает подготовленное расширение; не подменяйте его настольным `.so` и не перемещайте ресурсы без обновления `.origin`.

Импорт фасада загружает его упакованные каталоги; вызывайте `set_language(tag)` после этого. Выбор языка действует на уровне всего процесса. Держите упакованную стандартную библиотеку рядом с фасадом, а опциональные кэши байт-кода размещайте в реальном доступном приложению для записи каталоге. Создавайте, настраивайте, выполняйте и закрывайте каждый `Session` в одном рабочем потоке. Возвращайте результаты в UI после выполнения; обратные вызовы хоста должны самостоятельно обеспечивать свои права доступа и отмену. Мобильные SDK не включают нативный JIT; запрашивайте ВМ для предсказуемого управляемого выполнения.

```python
import threading
from concurrent.futures import ThreadPoolExecutor
from veroscript import Backend, ScriptCapabilities, Session, set_language

threading.stack_size(8 * 1024 * 1024)

def run_script():
	set_language("zh-CN")
	output = []
	with Session(backend=Backend.VM, print_callback=output.append,
		max_instructions=100_000, timeout_milliseconds=5_000,
		max_call_depth=256, enable_execution_control=True,
		capability_policy_enabled=True,
		allowed_script_capabilities=ScriptCapabilities.CONSOLE_OUTPUT) as session:
		session.set_memory_limits(16 * 1024 * 1024, 32 * 1024 * 1024)
		loaded = session.load_source('import "core.vs"; void main() { print(42); }')
		if not loaded.success:
			raise RuntimeError(loaded.diagnostics)
		result = session.run()
		if not result.success:
			raise RuntimeError(result.diagnostics)
	return output

with ThreadPoolExecutor(max_workers=1) as worker:
	output = worker.submit(run_script).result()
```

[Сеансы и выполнение](session.md) · [Локализация](packages.md)

<a id="mobile-compiler-thread"></a>

Для этого профиля мобильного встраивания обеспечьте стек нативного компилятора размером не менее 8 MiB. Настройте `threading.stack_size` до создания рабочих потоков Python приложения; это влияет на новые потоки Python, а не на уже существующий нативный/JNI/dispatch-поток. Если хост предоставляет рабочий поток напрямую, настройте его нативный стек там. Создавайте, используйте и закрывайте каждый `Session` в этом же рабочем потоке; существующие сеансы не мигрируются автоматически. Пример ожидает свой результат и должен запускаться вне потока UI. Его вывод — `["42"]`. Размер нативного стека не зависит от квот буферов байтов и выполнения ВМ.

<!-- docs-navigation -->

---

[Документация пользователя](../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../en-US/mobile.md) · [de-DE](../de-DE/mobile.md) · [es-ES](../es-ES/mobile.md) · [fr-FR](../fr-FR/mobile.md) · [it-IT](../it-IT/mobile.md) · [ja-JP](../ja-JP/mobile.md) · [ko-KR](../ko-KR/mobile.md) · [pt-BR](../pt-BR/mobile.md) · [ru-RU](mobile.md) · [zh-CN](../zh-CN/mobile.md) · [zh-TW](../zh-TW/mobile.md)
