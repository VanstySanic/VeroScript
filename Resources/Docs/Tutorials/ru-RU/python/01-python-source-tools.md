# 01: Построение конвейера инструментов исходников Python

Предварительные требования: установите совместимые пакеты Python Frontend, BindGen и Transpiler и сделайте `veroscript` доступным. Работайте в доступном для записи каталоге, содержащем поддерживаемые типизированные файлы `host_api.py`, `app.py`, `package/models.py` и `package/service.py`. Последовательно подставляйте собственные пути. Привязка времени выполнения также требует настроенной сессии Python SDK; см. [руководство по Python SDK](../../../../../Extensions/Language/Python/Resources/Docs/User/ru-RU/index.md).

В этом пособии вы проведёте небольшой типизированный модуль Python через три инструмента времени сборки: фронтенд, BindGen и транспилятор. Результатом станут AST объявлений для инспекции, каталог привязок хоста и проверенный исходный код VeroScript.

## Шаг 1: разберите объявления

Начните с типизированного модуля, например `host_api.py`. Разберите его без импорта и выполнения модуля:

```powershell
python -m veroscript_python_frontend host_api.py -o generated/host.python-ast.json
```

Откройте JSON и найдите имя модуля, публичные функции, классы, поля и позиции в исходном коде. Ошибка разбора — это проблема модели исходников, а не сбой времени выполнения.

## Шаг 2: сгенерируйте контракт хоста

Создайте каталог и читаемый справочник из того же входного файла:

```powershell
python -m veroscript_python_bindgen host_api.py `
  --catalog generated/bindings.json `
  --api-reference generated/host.vs.txt `
  --validate --veroscript veroscript
```

Прочитайте сгенерированный справочник, затем сравните одну функцию из каталога с вызываемым объектом Python, который зарегистрирует хост. Каталог не выполняет вызываемый объект и не заменяет код регистрации хоста.

## Шаг 3: преобразуйте исходный код Python

Преобразуйте типизированный модуль приложения в VeroScript и сохраните карту исходников:

```powershell
python -m veroscript_python_transpiler app.py `
  -o generated/app.vs `
  --source-map generated/app.vs.map.json `
  --veroscript veroscript
```

Выполните `veroscript --check generated/app.vs` перед интеграцией вывода. Транспилятор намеренно отклоняет возможности Python, семантику целых чисел, импортов, свойств, асинхронности или отражения которых нельзя сохранить.

## Шаг 4: используйте режим проекта

Когда модули импортируют друг друга, передавайте все входные файлы вместе:

```powershell
python -m veroscript_python_bindgen package/models.py package/service.py `
  --project-root . --output-dir generated/bindings `
  --validate --veroscript veroscript

python -m veroscript_python_transpiler package/models.py package/service.py `
  --project-root . --output-dir generated/veroscript `
  --veroscript veroscript
```

Храните сгенерированный манифест и карты исходников вместе с соответствующим выводом. Не смешивайте артефакты из разных наборов входных файлов.

Во время выполнения импортируйте модули под управлением приложения и привяжите объединённый каталог одной операцией:

Фрагмент привязки предполагает, что `session` — существующая настроенная `Session`, `models` и `service` — явно импортированные объекты модулей `package.models`/`package.service`, а `project_bindings` — разобранный словарь из `generated/bindings/bindings.json` или результат `generate_binding_project`. Инструменты исходников не импортируют эти модули за вас.

```python
from veroscript_python_bindgen import bind_modules

bind_modules(session, (models, service), project_bindings)
```

Вспомогательная функция проверяет покрытие модулей до изменения сессии и регистрирует все типы проекта до присоединения членов, ссылающихся через границы модулей.

## Шаг 5: проверьте привязку времени выполнения и значения

Используйте `IntEnum` или `IntFlag` для перечисления, регистрируемого во время выполнения; обычный `enum.Enum` отклоняется. Имена и целочисленные значения элементов перечисления во время выполнения должны точно совпадать со сгенерированным каталогом. Аналогично, метод экземпляра в каталоге должен оставаться методом экземпляра при привязке модуля, а запись `staticMethod` — статическим методом или методом класса.

Адаптер значений теперь явно представляет скриптовый `null`:

```Python
from veroscript import Value

missing = Value(None)
urgent = Value.priority_queue("int", [3, 1, 2])
```

Присваивание `None` не допускающему null типизированному значению вызывает `TypeError`. Храните эти проверки в наборе тестов хоста, чтобы каталог и его модуль времени выполнения не расходились.

## Упражнения

1. Добавьте `IntEnum` в `host_api.py`. Повторите шаг 2 и проверьте имена и значения элементов в каталоге.
2. Добавьте новое локальное присваивание, например `local_score = 1`, внутри функции в `app.py`. Повторите шаг 3 и убедитесь, что транспилятор сообщает об отсутствии аннотации типа. Измените на `local_score: int = 1` и снова выполните команду.
3. Сделайте межмодульный импорт, запустите режим проекта и изучите оба манифеста.
4. Загрузите сгенерированный каталог в хосте Python и убедитесь, что зарегистрированная реализация соответствует сгенерированной сигнатуре.

Далее прочитайте [Python AOT](../../../../../Extensions/Language/Python/Resources/Docs/User/ru-RU/aot.md), если итоговым артефактом должен быть автономный код Python, а не исходный код VeroScript.

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/python/01-python-source-tools.md) · [de-DE](../../de-DE/python/01-python-source-tools.md) · [es-ES](../../es-ES/python/01-python-source-tools.md) · [fr-FR](../../fr-FR/python/01-python-source-tools.md) · [it-IT](../../it-IT/python/01-python-source-tools.md) · [ja-JP](../../ja-JP/python/01-python-source-tools.md) · [ko-KR](../../ko-KR/python/01-python-source-tools.md) · [pt-BR](../../pt-BR/python/01-python-source-tools.md) · [ru-RU](01-python-source-tools.md) · [zh-CN](../../zh-CN/python/01-python-source-tools.md) · [zh-TW](../../zh-TW/python/01-python-source-tools.md)
