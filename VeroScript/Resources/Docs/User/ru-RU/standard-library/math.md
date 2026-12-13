# Математический модуль

Файл модуля: `math.vs`

Импортируйте его следующим образом:

```VeroScript
import "math.vs";
```

## Функции

| Функция | Описание |
| --- | --- |
| `std::sqrt(double x)` | Возвращает квадратный корень. |
| `std::sin(double x)` | Возвращает синус. Аргумент задаётся в радианах. |
| `std::cos(double x)` | Возвращает косинус. Аргумент задаётся в радианах. |
| `std::tan(double x)` | Возвращает тангенс. Аргумент задаётся в радианах. |
| `std::floor(double x)` | Округляет в сторону минус бесконечности. |
| `std::ceil(double x)` | Округляет в сторону плюс бесконечности. |
| `std::round(double x)` | Округляет до ближайшего целого значения; половинные значения округляются от нуля. |
| `std::trunc(double x)` | Отбрасывает дробную часть, округляя к нулю. |
| `std::pow(double base, double exponent)` | Возводит `base` в степень `exponent`. |
| `std::exp(double x)` | Возвращает экспоненту `x`. |
| `std::log(double x)` | Возвращает натуральный логарифм `x`. |
| `std::log2(double x)` | Возвращает двоичный логарифм `x`. |
| `std::asin(double x)` / `std::acos(double x)` | Возвращает арксинус или арккосинус в радианах. |
| `std::atan2(double y, double x)` | Возвращает угол вектора `(x, y)` в радианах. |
| `std::isfinite(double x)` / `std::isnan(double x)` | Проверяет, является ли значение конечным или NaN. |
| `std::pi()` / `std::e()` | Возвращает математические константы π или e. |
| `std::clamp<T>(T x, T lo, T hi)` | Ограничивает значение числового типа `T` диапазоном `[lo, hi]`. |
| `std::clamp_int(int x, int lo, int hi)` | Ограничивает целое число диапазоном `[lo, hi]`. |

`std::clamp<T>` поддерживает примитивные числовые типы, отличные от `bool`; при совпадении типов аргументов `T` может выводиться автоматически. Перевёрнутые или NaN-границы отклоняются. Входное значение NaN сохраняется. `std::clamp_int` выполняет ту же операцию для `int`. Полные правила преобразования приведены в [справочнике основ стандартной библиотеки](foundation.md).

Абсолютное значение, минимум и максимум являются глобальными встроенными функциями среды выполнения, а не экспортами из `math.vs`.


- [Основы стандартной библиотеки](foundation.md)

<a id="floating-results"></a>

Ошибки области определения или переполнение чисел с плавающей запятой могут давать NaN или бесконечности; проверяйте `std::isnan` / `std::isfinite`, когда требуется конечный результат. Текстовое представление и отображение знака NaN зависят от целевой платформы; не используйте этот текст как переносимый идентификатор.

<!-- docs-navigation -->

---

[Документация пользователя](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ru-RU/index.md)

Язык: [en-US](../../en-US/standard-library/math.md) · [de-DE](../../de-DE/standard-library/math.md) · [es-ES](../../es-ES/standard-library/math.md) · [fr-FR](../../fr-FR/standard-library/math.md) · [it-IT](../../it-IT/standard-library/math.md) · [ja-JP](../../ja-JP/standard-library/math.md) · [ko-KR](../../ko-KR/standard-library/math.md) · [pt-BR](../../pt-BR/standard-library/math.md) · [ru-RU](math.md) · [zh-CN](../../zh-CN/standard-library/math.md) · [zh-TW](../../zh-TW/standard-library/math.md)
