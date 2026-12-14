# Базовый входной модуль

Файл модуля: `core.vs`

`core.vs` — это агрегирующая точка входа стандартной библиотеки. Он реэкспортирует следующие модули с помощью `export import`:

- `i18n.vs`
- `traits.vs`
- `memory.vs`
- `math.vs`
- `algorithm.vs`
- `numeric.vs`
- `bigint.vs`
- `rational.vs`
- `random.vs`
- `io.vs`
- `string.vs`
- `path.vs`
- `concurrent.vs`
- `attribute.vs`
- `callable.vs`
- `delegate.vs`

Импортируйте перечисленные выше модули среды выполнения с помощью:

```VeroScript
import "core.vs";
```

Отдельные модули также можно импортировать напрямую, чтобы сделать зависимости и область видимости имён явными. `core.vs` не вводит отдельного API; он открывает публичные объявления остальных модулей стандартной библиотеки.

Сигнатуры операций форматирования, работы с файлами, многопоточности и событий приведены на страницах соответствующих модулей.

- [Интернационализация приложений — std::i18n](i18n.md): `std::i18n`
- [Характеристики типов времени компиляции — std::traits](traits.md): `std::traits`

Импортируйте `compiler.vs` явно в расширении компиляции. Он не реэкспортируется модулем `core.vs`, а его импорт в обычном коде времени выполнения не предоставляет полномочий компиляции.

[Расширения компиляции](compiler.md)

<!-- docs-navigation -->

---

[Документация пользователя](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ru-RU/index.md)

Язык: [en-US](../../en-US/standard-library/core.md) · [de-DE](../../de-DE/standard-library/core.md) · [es-ES](../../es-ES/standard-library/core.md) · [fr-FR](../../fr-FR/standard-library/core.md) · [it-IT](../../it-IT/standard-library/core.md) · [ja-JP](../../ja-JP/standard-library/core.md) · [ko-KR](../../ko-KR/standard-library/core.md) · [pt-BR](../../pt-BR/standard-library/core.md) · [ru-RU](core.md) · [zh-CN](../../zh-CN/standard-library/core.md) · [zh-TW](../../zh-TW/standard-library/core.md)
