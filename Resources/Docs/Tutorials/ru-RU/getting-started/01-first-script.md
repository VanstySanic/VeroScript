# 01: Ваш первый скрипт

У этого пособия одна цель: создать скрипт, запустить его и увидеть строку вывода.

## Чему вы научитесь

- Из чего состоит минимальная программа на VeroScript.
- Как запустить скрипт.
- Как проверить скрипт без его выполнения.
- Что делают `main` и `print`.

## Шаг 1: создайте файл

Создайте `hello.vs` в рабочем каталоге:

```VeroScript
int main()
{
	print("Hello, World!");
	return 0;
}
```

Здесь есть две важные части: `main` — точка входа скрипта, а `int` возвращает код завершения процесса. `print` записывает строку в стандартный вывод. `void main` по-прежнему поддерживается, но полные программы обычно используют `int main` и явно возвращают `0` при успехе.

## Шаг 2: проверьте, затем запустите

Выполните следующие команды в каталоге, содержащем `hello.vs`:

```powershell
veroscript --check hello.vs
veroscript hello.vs
```

Вывод должен выглядеть так:

```text
Hello, World!
```

`--check` компилирует файл и сообщает о проблемах, не выполняя `main`. Используйте его первым во время разработки, а затем запускайте скрипт после успешной проверки.

## Шаг 3: сделайте вывод полезнее

Измените скрипт следующим образом:

```VeroScript
int main()
{
	string name = "Ada";
	print("Hello, " + name + "!");
	return 0;
}
```

Теперь вы должны увидеть:

```text
Hello, Ada!
```

`string name` объявляет строковую переменную. Оператор `+` объединяет две строки.

## Если что-то пошло не так

- Если `veroscript` не найден, убедитесь, что CLI установлен и добавлен в `PATH`.
- Если `hello.vs` не найден, проверьте текущий каталог терминала или передайте абсолютный путь.
- Выполните `veroscript --lang en-US --check hello.vs`, чтобы запросить диагностику на английском языке.

## Упражнения

1. Замените имя на своё собственное.
2. Добавьте `string language = "VeroScript";` и выведите фразу с использованием обеих переменных.
3. Удалите точку с запятой, запустите `--check`, прочитайте диагностику и исправьте файл.

Далее: [Проверка, запуск и чтение аргументов](02-cli-and-arguments.md).

Полный минимальный пример: [`examples/hello.vs`](../../../../../VeroScript/Resources/Scripts/examples/hello.vs). Подробнее о синтаксисе см. [Базовый синтаксис](../../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/basic-syntax.md).

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/getting-started/01-first-script.md) · [de-DE](../../de-DE/getting-started/01-first-script.md) · [es-ES](../../es-ES/getting-started/01-first-script.md) · [fr-FR](../../fr-FR/getting-started/01-first-script.md) · [it-IT](../../it-IT/getting-started/01-first-script.md) · [ja-JP](../../ja-JP/getting-started/01-first-script.md) · [ko-KR](../../ko-KR/getting-started/01-first-script.md) · [pt-BR](../../pt-BR/getting-started/01-first-script.md) · [ru-RU](01-first-script.md) · [zh-CN](../../zh-CN/getting-started/01-first-script.md) · [zh-TW](../../zh-TW/getting-started/01-first-script.md)
