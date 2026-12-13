# Алгоритмы

Файл модуля: `algorithm.vs`

Импортируйте модуль и используйте его API с указанием пространства имён:

```VeroScript
import "algorithm.vs";

array<int> values = {9, 2, 7, 2, 5};
std::algorithm::sort(values);
bool found = std::algorithm::binary_search(values, 7);
```

Модуль предоставляет обобщённые операции «на месте» (in-place) и не копирует элементы массива, если только API явно не возвращает новый массив. Операции упорядочивания требуют от типа элементов поддержки `<`; операции сравнения на равенство требуют `==`. `lower_bound` и `binary_search` требуют уже отсортированный массив. `find_index`, `min_index` и `max_index` возвращают `-1`, если результат отсутствует.
Упорядочивание требует строгого слабого порядка; значения NaN с плавающей запятой недопустимы для операций упорядочивания. `binary_search` сопоставляет значения, эквивалентные по `<`, поэтому операции упорядочивания не требуют `==`.

## API

| Функция | Поведение |
| --- | --- |
| `std::algorithm::sort<T>(array<T> values)` | Сортирует массив по возрастанию на месте. |
| `std::algorithm::reverse<T>(array<T> values)` | Переворачивает массив на месте. |
| `std::algorithm::find_index<T>(array<T> values, T value)` | Возвращает индекс первого совпадения или `-1`. |
| `std::algorithm::count<T>(array<T> values, T value)` | Подсчитывает количество совпадающих элементов. |
| `std::algorithm::lower_bound<T>(array<T> values, T value)` | Возвращает первую позицию, значение в которой не меньше `value`; входной массив должен быть отсортирован. |
| `std::algorithm::binary_search<T>(array<T> values, T value)` | Проверяет, содержит ли отсортированный массив значение `value`. |
| `std::algorithm::fill<T>(array<T> values, T value)` | Присваивает `value` каждому элементу на месте. |
| `std::algorithm::copy<T>(array<T> values)` | Возвращает новый массив с теми же элементами. |
| `std::algorithm::contains<T>(array<T> values, T value)` | Проверяет, равен ли какой-либо элемент значению `value`. |
| `std::algorithm::equal<T>(array<T> left, array<T> right)` | Проверяет равенство длин и поэлементное равенство. |
| `std::algorithm::is_sorted<T>(array<T> values)` | Проверяет упорядоченность по возрастанию. Пустые массивы считаются отсортированными. |
| `std::algorithm::min_index<T>(array<T> values)` | Возвращает индекс первого минимума или `-1` для пустого массива. |
| `std::algorithm::max_index<T>(array<T> values)` | Возвращает индекс первого максимума или `-1` для пустого массива. |
| `std::algorithm::rotate<T>(array<T> values, int64 middle)` | Выполняет циклический сдвиг на месте так, чтобы элемент с индексом `middle` стал первым; `middle` может быть равен `0` или `len(values)`. |
| `std::algorithm::shuffle<T>(array<T> values, array<unsigned int> engine)` | Выполняет перетасовку Фишера — Йетса на месте с использованием генератора случайных чисел, принадлежащего вызывающей стороне. |

Массивы являются разделяемыми контейнерными значениями, поэтому операции на месте изменяют массив вызывающей стороны без копирования его элементов.

`find_index`, `count`, `lower_bound`, `min_index` и `max_index` возвращают `int64`. `lower_bound` может вернуть `len(values)`; сигнальным значением при отсутствии результата для `find_index`, `min_index` и `max_index` является `-1`. Аргумент `middle` функции `rotate` также имеет тип `int64`.


- [Основы стандартной библиотеки](foundation.md)

<!-- docs-navigation -->

---

[Документация пользователя](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ru-RU/index.md)

Язык: [en-US](../../en-US/standard-library/algorithm.md) · [de-DE](../../de-DE/standard-library/algorithm.md) · [es-ES](../../es-ES/standard-library/algorithm.md) · [fr-FR](../../fr-FR/standard-library/algorithm.md) · [it-IT](../../it-IT/standard-library/algorithm.md) · [ja-JP](../../ja-JP/standard-library/algorithm.md) · [ko-KR](../../ko-KR/standard-library/algorithm.md) · [pt-BR](../../pt-BR/standard-library/algorithm.md) · [ru-RU](algorithm.md) · [zh-CN](../../zh-CN/standard-library/algorithm.md) · [zh-TW](../../zh-TW/standard-library/algorithm.md)
