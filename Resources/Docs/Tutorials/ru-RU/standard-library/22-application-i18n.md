# 22: Форматирование текста приложения и удержание снимка

В этом упражнении используется стандартный модуль `i18n.vs` с выполнением в VM. Язык приложения не зависит от языка диагностики компилятора. Для литерального текста и именованной подстановки внешний провайдер ресурсов не требуется.

## 1. Сохраните и запустите

Сохраните код как `application-text.vs` и выполните `veroscript --backend=vm application-text.vs`. Ниже показан ожидаемый вывод.

```VeroScript
import "i18n.vs";

void main()
{
	std::i18n::context app = std::i18n::context();
	std::i18n::arguments args = std::i18n::arguments();
	args.set("name", std::i18n::argument("Ada"));
	args.set("count", std::i18n::argument(18446744073709551615u64));
	auto captured = app.snapshot();
	print(captured.format("Hello {name}: {count}", args));
	print(captured.resolve(std::i18n::text("{literal}")));
	app.set_language("fr-FR");
	assert(app.version() != captured.version());
}
```

```text
Hello Ada: 18446744073709551615
{literal}
```

## 2. Наблюдайте и экспериментируйте

Значение `uint64` отображается точно. Литеральные фигурные скобки сохраняются. Изменение `app.language` меняет его версию, но не влияет на захваченный снимок. Заменяйте литеральный текст на ключ ресурса только после того, как хост предоставит резолвер. Один лишь выбор языка не переводит жёстко заданные строки.

[Справочник](../../../../../VeroScript/Resources/Docs/User/ru-RU/standard-library/i18n.md)

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/standard-library/22-application-i18n.md) · [de-DE](../../de-DE/standard-library/22-application-i18n.md) · [es-ES](../../es-ES/standard-library/22-application-i18n.md) · [fr-FR](../../fr-FR/standard-library/22-application-i18n.md) · [it-IT](../../it-IT/standard-library/22-application-i18n.md) · [ja-JP](../../ja-JP/standard-library/22-application-i18n.md) · [ko-KR](../../ko-KR/standard-library/22-application-i18n.md) · [pt-BR](../../pt-BR/standard-library/22-application-i18n.md) · [ru-RU](22-application-i18n.md) · [zh-CN](../../zh-CN/standard-library/22-application-i18n.md) · [zh-TW](../../zh-TW/standard-library/22-application-i18n.md)
