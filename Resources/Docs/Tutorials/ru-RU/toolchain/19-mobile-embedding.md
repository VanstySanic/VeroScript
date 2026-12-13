# 19: Запуск скрипта в мобильном приложении

Используйте совместимый SDK с поддержкой мобильных платформ в приложении Android/iOS. Приложение уже должно содержать целевой CPython или использовать .NET 10 MAUI; настольные пакеты не поставляют мобильные нативные бинарники. Эти интеграции являются экспериментальными.

[Python](../../../../../Extensions/Language/Python/Resources/Docs/User/ru-RU/mobile.md) · [C#](../../../../../Extensions/Language/CSharp/Resources/Docs/User/ru-RU/mobile.md)

1. Следуйте руководству выбранной привязки, чтобы развернуть нативные библиотеки и установить ресурсы стандартной библиотеки и локализации. Завершите установку ресурсов до создания `Session`.

2. В одном рабочем потоке загрузите каталоги, выберите язык, создайте и настройте сессию VM, загрузите `import "core.vs"; void main() { print(42); }`, проверьте результаты загрузки и выполнения, соберите вывод обратного вызова `print` и закройте сессию. Верните собранное значение `42` в поток UI.

3. Повторите с `void main() { int x = ; }` и неанглийским языком. Отобразите диагностику и убедитесь, что UI остаётся отзывчивым. Восстановите корректный скрипт, примените ограничения выполнения и проверьте итоговое подписанное приложение на каждой поддерживаемой цели.

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/toolchain/19-mobile-embedding.md) · [de-DE](../../de-DE/toolchain/19-mobile-embedding.md) · [es-ES](../../es-ES/toolchain/19-mobile-embedding.md) · [fr-FR](../../fr-FR/toolchain/19-mobile-embedding.md) · [it-IT](../../it-IT/toolchain/19-mobile-embedding.md) · [ja-JP](../../ja-JP/toolchain/19-mobile-embedding.md) · [ko-KR](../../ko-KR/toolchain/19-mobile-embedding.md) · [pt-BR](../../pt-BR/toolchain/19-mobile-embedding.md) · [ru-RU](19-mobile-embedding.md) · [zh-CN](../../zh-CN/toolchain/19-mobile-embedding.md) · [zh-TW](../../zh-TW/toolchain/19-mobile-embedding.md)
