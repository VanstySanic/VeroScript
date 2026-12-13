# Модуль путей

Файл модуля: `path.vs`

Импортируйте его следующим образом:

```VeroScript
import "path.vs";
```

## Функции

| Функция | Описание |
| --- | --- |
| `std::filesystem::basename(string path)` | Возвращает имя после последнего разделителя пути. |
| `std::filesystem::dirname(string path)` | Возвращает каталог перед последним разделителем; возвращает `"."`, если разделителя нет. |
| `std::filesystem::join_path(string left, string right)` | Объединяет два компонента пути с помощью разделителя. |
| `std::filesystem::extension(string path)` | Возвращает расширение вместе с точкой или пустую строку, если расширения нет. |
| `std::filesystem::change_extension(string path, string new_ext)` | Заменяет или добавляет расширение. |

Модуль путей распознаёт в качестве разделителей как `/`, так и `\`. `std::filesystem::join_path` корректно обрабатывает уже существующий разделитель в конце левого компонента и пустой компонент с любой стороны.
`std::filesystem::dirname` сохраняет разделитель корня диска Windows: `std::filesystem::dirname("C:\\foo.txt")` возвращает `C:\`.

`std::filesystem::change_extension` принимает новое расширение как с ведущей точкой, так и без неё; `"json"` и `".json"` дают одинаковый результат. Ведущая точка в имени файла сама по себе не считается расширением.
`std::filesystem::join_path` работает лексически: пустая сторона возвращает другую сторону; правая сторона, начинающаяся с `/` или `\\`, либо с ASCII-префикса диска вроде `C:`, заменяет левую сторону. В остальных случаях вставляется `/`, если левая сторона уже не заканчивается разделителем и не является ровно префиксом диска (`C:` + `file` даёт `C:file`). Функция не нормализует `.` и `..` и не обращается к файловой системе.


- [Основы стандартной библиотеки](foundation.md)

<!-- docs-navigation -->

---

[Документация пользователя](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ru-RU/index.md)

Язык: [en-US](../../en-US/standard-library/path.md) · [de-DE](../../de-DE/standard-library/path.md) · [es-ES](../../es-ES/standard-library/path.md) · [fr-FR](../../fr-FR/standard-library/path.md) · [it-IT](../../it-IT/standard-library/path.md) · [ja-JP](../../ja-JP/standard-library/path.md) · [ko-KR](../../ko-KR/standard-library/path.md) · [pt-BR](../../pt-BR/standard-library/path.md) · [ru-RU](path.md) · [zh-CN](../../zh-CN/standard-library/path.md) · [zh-TW](../../zh-TW/standard-library/path.md)
