# variant — динамический контейнер значений

`variant` — это тип Core; импорт не требуется. `std::variant` и `variant` обозначают один и тот же тип. Он хранит одно значение вместе с его каноническим исходным типом либо пустое состояние.

Известный целевой тип `variant` неявно упаковывает конкретное значение. Для чтения требуется явный `cast<T>` или `try_cast<T>`; `variant_is<T>` проверяет точный сохранённый тип и не выполняет преобразований. `optional<T>` и `try_cast` также являются встроенными и не требуют импорта стандартной библиотеки. `cast<T>` из пустого контейнера завершается ошибкой; `try_cast<T>` из пустого контейнера или при обычном несовпадении преобразования возвращает пустой `optional`. Ошибки клонирования, отмена и превышение лимитов по-прежнему являются ошибками.

Копия `variant` разделяет неизменяемый контейнер. Упаковка и извлечение структуры скрипта создают снимок значения; классы и контейнеры сохраняют свою обычную ссылочную семантику. Статический объявленный тип сохраняется, включая базовый тип и типизированный `null`. Типизированный `null` считается присутствующим значением и отличается от пустого `variant`. Нетипизированный `nullptr` сначала требует конкретной типизированной переменной.

Определено только сравнение на равенство между двумя `variant`: должны совпадать и канонический тип, и обычное равенство полезной нагрузки. Динамическая арифметика, поиск членов, вызов, неявная распаковка, упорядочивание и хеширование не поддерживаются. Ключи типа `variant`, передача по каналам, а также аргументы, результаты, захваты и глобальные переменные рабочих задач, содержащие `variant`, отклоняются; локальные значения внутри рабочей задачи разрешены. `NativeArray`, а также обычные `array` и `map` могут содержать `variant`.

```vero
import "core.vs";
variant empty;
variant answer = 42;
assert(!variant_has_value(empty));
assert(variant_is<int>(answer));
int exact = cast<int>(answer);
optional<double> converted = try_cast<double>(answer);
map<string, variant> properties = map<string, variant>();
properties["width"] = answer;
properties["text"] = "Save";
assert(cast<int>(properties["width"]) == exact);
```

VM поддерживает полную семантику. Режимы Mixed и asmjit безопасно откатываются к VM для неподдерживаемых инструкций `variant`. Переносимый байт-код и пакеты сохраняют объявления и инструкции. Автономный AOT для C++, C# и Python явно отклоняет зависимости от `variant` до генерации вывода. Отладчик отображает доступные только для чтения дочерние поля `$present`, `$type` и `$value`; `type<variant>().kind()` возвращает `"variant"`.

## SDK

См. [Interop SDK — variant](../../../../../../VeroScriptInterop/Resources/Docs/User/ru-RU/index.md#exported-value-lifetime).

Когда экспортированный объект переживает вызов хоста и его методам или деструктору требуются глобальные переменные скрипта, используйте существующий постоянный режим сессии: `SetHotReloadEnabled(true)` в C++, `HotReloadEnabled` в C# или `hot_reload_enabled=True` в Python. Обычное временное выполнение освобождает глобальное состояние в конце вызова.

```text
C:      vs_interop_value_set_variant_empty / vs_interop_value_set_variant
        vs_interop_variant_has_value / vs_interop_variant_get_type_name / vs_interop_variant_get
C#:     value.SetVariantEmpty(); session.CreateVariant(typeName, payload);
        value.VariantHasValue; value.VariantTypeName; value.GetVariantValue();
Python: Value.empty_variant(); session.variant(type_name, payload_value);
        value.set_variant_empty(); value.assign_variant(other_box);
        value.variant_has_value(); value.variant_type_name(); value.variant_get();
C++:    VeroScriptVariant.h, VeroScriptValueRoot.h
        session.MakeVariant(typeName, payload, output, error);
        session.RetainValue(output, root, error); root.Read(); root.Reset();
```

<!-- docs-navigation -->

---

[Документация пользователя](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ru-RU/index.md)

Язык: [en-US](../../en-US/standard-library/variant.md) · [de-DE](../../de-DE/standard-library/variant.md) · [es-ES](../../es-ES/standard-library/variant.md) · [fr-FR](../../fr-FR/standard-library/variant.md) · [it-IT](../../it-IT/standard-library/variant.md) · [ja-JP](../../ja-JP/standard-library/variant.md) · [ko-KR](../../ko-KR/standard-library/variant.md) · [pt-BR](../../pt-BR/standard-library/variant.md) · [ru-RU](variant.md) · [zh-CN](../../zh-CN/standard-library/variant.md) · [zh-TW](../../zh-TW/standard-library/variant.md)
