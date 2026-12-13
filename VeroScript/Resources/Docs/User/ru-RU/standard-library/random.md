# Детерминированные потоки случайных чисел

Файл модуля: `random.vs`

```VeroScript
import "random.vs";

array<unsigned int> engine = std::random::make_engine(123u);
unsigned int bits = std::random::next_uint(engine);
double unit = std::random::next_double(engine); // [0, 1)
bool coin = std::random::next_bool(engine);
```

Каждый генератор (`engine`) представляет собой явное независимое состояние. В модуле нет глобального для процесса генератора, поэтому тесты остаются воспроизводимыми, а отдельные сессии не конкурируют за общее состояние. `std::random::seed` сбрасывает существующий генератор. Нулевое начальное значение (`seed`) заменяется на фиксированное ненулевое состояние, поскольку полностью нулевое состояние алгоритма xorshift32 не может изменяться.

Рассматривайте возвращаемый одноэлементный массив `array<unsigned int>` как непрозрачное состояние и передавайте тот же массив в последующие вызовы. Такое представление сохраняет одинаковое поведение стандартной библиотеки во всех бэкендах: VM, C++ AOT, C# AOT и Python AOT.
Не изменяйте элемент массива напрямую: `std::random::next_uint` отклоняет нулевое состояние, которое можно восстановить с помощью `std::random::seed`. Этот генератор не подходит для криптографии.

## API

| Функция | Поведение |
| --- | --- |
| `std::random::make_engine(unsigned int seed)` | Создаёт независимое состояние генератора. Нулевой `seed` заменяется документированным ненулевым начальным состоянием. |
| `std::random::seed(array<unsigned int> engine, unsigned int seed)` | Сбрасывает переданное состояние, создавая элемент, если массив пуст. |
| `std::random::next_uint(array<unsigned int> engine)` | Продвигает состояние и возвращает беззнаковое 32-битное значение. |
| `std::random::next_bounded_uint(array<unsigned int> engine, unsigned int upper_exclusive)` | Возвращает несмещённое беззнаковое значение в диапазоне `[0, upper_exclusive)`; граница должна быть положительной. |
| `std::random::next_int(array<unsigned int> engine, int minimum, int maximum_exclusive)` | Возвращает несмещённое целое значение в диапазоне `[minimum, maximum_exclusive)`; диапазон должен быть непустым. |
| `std::random::next_double(array<unsigned int> engine)` | Возвращает значение в диапазоне `[0, 1)`. |
| `std::random::next_double_range(array<unsigned int> engine, double minimum, double maximum_exclusive)` | Возвращает значение в диапазоне `[minimum, maximum_exclusive)`; диапазон должен быть непустым. |
| `std::random::next_bool(array<unsigned int> engine)` | Возвращает псевдослучайное логическое значение. |

Операция получения ограниченного целого числа использует выборку с отклонением (rejection sampling) вместо прямого остатка от деления, поэтому границы, не являющиеся степенями двойки, не вносят смещения по модулю.
Выборка производится из `2^32-1` ненулевых значений, которые фактически может выдавать xorshift32. `std::random::next_double_range` требует конечных, строго возрастающих границ и выполняет повторную выборку, если округление с плавающей запятой достигает исключённой верхней границы.

<!-- docs-navigation -->

---

[Документация пользователя](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ru-RU/index.md)

Язык: [en-US](../../en-US/standard-library/random.md) · [de-DE](../../de-DE/standard-library/random.md) · [es-ES](../../es-ES/standard-library/random.md) · [fr-FR](../../fr-FR/standard-library/random.md) · [it-IT](../../it-IT/standard-library/random.md) · [ja-JP](../../ja-JP/standard-library/random.md) · [ko-KR](../../ko-KR/standard-library/random.md) · [pt-BR](../../pt-BR/standard-library/random.md) · [ru-RU](random.md) · [zh-CN](../../zh-CN/standard-library/random.md) · [zh-TW](../../zh-TW/standard-library/random.md)
