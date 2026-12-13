# 24: Использование коллекций, навигации и диалогов

Откройте поставляемый пример GUI, выберите элементы, отсортируйте виртуальную таблицу и получите результат модального диалога. Пример содержит 10 000 элементов списка и строк таблицы, создавая виджеты только для видимой области.

## 1. Подготовка

Используйте совместимую настольную среду выполнения и сохраните её каталог `Vm/`. В проекте урока установите и включите `vs-gui` и пакеты, предоставляющие выбранные провайдеры. В этом уроке используются `sdl3` для платформы и графики, `rmlui` для GUI, `stb` для изображений и `font-backend` для шрифтов и вёрстки текста. Храните ресурсы провайдеров вместе с проектом.

Скопируйте все три связанных файла в один доступный для записи каталог проекта: [main.vs](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Examples/CompositeControls/main.vs), [page.vswml](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Examples/CompositeControls/page.vswml) и [page.vswcss](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Examples/CompositeControls/page.vswcss). Сохраните их имена и относительное расположение. Откройте терминал в этом каталоге.

## 2. Проверка

Команды ниже задают тайм-аут процессора компиляции 20 секунд; лимиты инструкций и прочие политики хоста продолжают действовать. Подберите эти бюджеты под проект и хост. Успешная проверка возвращает ноль без открытия окна и выполнения `main`.

```sh
veroscript --compiler-timeout 20000 --platform-backend sdl3 --graphics-backend sdl3 --gui-backend rmlui --image-backend stb --font-backend font-backend --text-layout-backend font-backend gui-check main.vs
```

## 3. Запуск и взаимодействие

Выполните предпросмотр точки входа скрипта с теми же параметрами. Он вызывает `Application.Run()`; закройте окно для выхода. `--frames` принимается только для точек входа предпросмотра ML; использование его с этой точкой входа `.vs` возвращает ошибку использования.

```sh
veroscript --compiler-timeout 20000 --platform-backend sdl3 --graphics-backend sdl3 --gui-backend rmlui --image-backend stb --font-backend font-backend --text-layout-backend font-backend gui-preview main.vs
```

В `ListView` и `TreeView` выберите строку и перемещайтесь стрелками. Измените выбор в `ComboBox` и переключите страницы `TabView`. Нажмите на заголовок таблицы для сортировки текста; сортировка выполняется по кодовым значениям UTF-8, поэтому текст с числами сортируется лексикографически, а не численно. Откройте меню File и его диалог, затем выберите подтверждение/отмену или нажмите Escape; строка состояния покажет результат. Пока диалог открыт, фоновые элементы управления не получают обычного ввода мыши и клавиатуры.

## 4. Наблюдение за виртуализацией

Прокрутите оба представления по 10 000 строк. Логические строки остаются в источнике данных, а виджеты переиспользуются. Выделение привязано к ключу, а не к переиспользуемому экземпляру виджета. В примере используется фиксированная высота строки 28 единиц; пользовательское содержимое должно в неё помещаться. Строки переменной высоты и виртуализированные деревья не входят в рамки этого примера.

## 5. Упражнение

Измените метки или строки состояния и повторите проверку. Увеличьте число исходных строк, соблюдая `count × rowHeight ≤ 16,777,216`; снова проверьте прокрутку. Для пользовательских фабрик строк полностью сбрасывайте переиспользуемое состояние и используйте стабильные непустые уникальные ключи. См. [Коллекции, навигация и диалоги](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/ru-RU/Reference/Framework.md) для `SetVirtualSource`, overscan, владения и API выделения.

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/toolchain/24-gui-collections.md) · [de-DE](../../de-DE/toolchain/24-gui-collections.md) · [es-ES](../../es-ES/toolchain/24-gui-collections.md) · [fr-FR](../../fr-FR/toolchain/24-gui-collections.md) · [it-IT](../../it-IT/toolchain/24-gui-collections.md) · [ja-JP](../../ja-JP/toolchain/24-gui-collections.md) · [ko-KR](../../ko-KR/toolchain/24-gui-collections.md) · [pt-BR](../../pt-BR/toolchain/24-gui-collections.md) · [ru-RU](24-gui-collections.md) · [zh-CN](../../zh-CN/toolchain/24-gui-collections.md) · [zh-TW](../../zh-TW/toolchain/24-gui-collections.md)
