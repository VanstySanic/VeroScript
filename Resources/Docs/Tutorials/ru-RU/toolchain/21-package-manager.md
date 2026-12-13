# 21: Установка локального пакета расширения

Используйте настольную среду выполнения с включённым управлением пакетами. Работайте в пустой папке урока. Это упражнение выполняется офлайн и не требует реестра.

## 1. Создайте файлы

Сохраните манифест пакета как `library/veroscript-package.json`, его модуль как `library/scripts/math.vs`, манифест проекта как `app/veroscript-project.json`, а точку входа как `app/main.vs`. Сохраните структуру каталогов, указанную в архивной зависимости.

### library/veroscript-package.json

```json
{
	"format": "veroscript-package",
	"formatVersion": "0.2.1",
	"name": "demo-math",
	"version": "0.1.1",
	"entries": {
		"modules": {
			"demo/math.vs": "scripts/math.vs"
		}
	}
}
```

### library/scripts/math.vs

```VeroScript
export int answer()
{
	return 42;
}
```

### app/veroscript-project.json

```json
{
	"format": "veroscript-project",
	"formatVersion": "0.1.1",
	"name": "demo-app",
	"version": "0.1.1",
	"dependencies": {
		"demo-math": {
			"version": "0.1.1",
			"archive": "../demo-math-0.1.1.vspkg"
		}
	}
}
```

### app/main.vs

```VeroScript
import "demo/math.vs";
int main()
{
	print(answer());
	return 0;
}
```

## 2. Упакуйте, установите и запустите

Выполните эти команды из папки урока. Итоговый скрипт выводит `42`; команды `install`/`list`/`verify` выводят свои результаты перед ним. Суффикс архива обозначает установочный ZIP-дистрибутив, а не `.vslib`.

```sh
veroscript pack ./library --output ./demo-math-0.1.1.vspkg
veroscript install --path ./app --offline
veroscript list --path ./app --json
veroscript verify --path ./app
veroscript --backend=vm --path ./app ./app/main.vs
```

## 3. Проверьте и измените

`pack` никогда не перезаписывает существующий выходной файл. Переместите старый архив урока под другое имя перед повторной упаковкой по исходному пути.

Измените `answer()` на `43` и упакуйте снова. Уже установленный неизменяемый снимок по-прежнему возвращает `42`, пока вы снова не запустите `install`. Флаг `--locked` обнаруживает изменённый архив вместо молчаливого принятия новых байтов. Восстановите или перегенерируйте нужный lock-файл при изменении исходников.

## 4. Продолжайте

Успешная установка не импортирует модули автоматически: `main.vs` явно импортирует `demo/math.vs`. Зависимости только времени компиляции не включаются в развёртывание времени выполнения. Не удаляйте файлы квитанций/блокировок и не редактируйте установленное содержимое для обновления пакета.

[Справочник](../../../../../VeroScriptPackageManager/Resources/Docs/User/ru-RU/index.md)

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/toolchain/21-package-manager.md) · [de-DE](../../de-DE/toolchain/21-package-manager.md) · [es-ES](../../es-ES/toolchain/21-package-manager.md) · [fr-FR](../../fr-FR/toolchain/21-package-manager.md) · [it-IT](../../it-IT/toolchain/21-package-manager.md) · [ja-JP](../../ja-JP/toolchain/21-package-manager.md) · [ko-KR](../../ko-KR/toolchain/21-package-manager.md) · [pt-BR](../../pt-BR/toolchain/21-package-manager.md) · [ru-RU](21-package-manager.md) · [zh-CN](../../zh-CN/toolchain/21-package-manager.md) · [zh-TW](../../zh-TW/toolchain/21-package-manager.md)
