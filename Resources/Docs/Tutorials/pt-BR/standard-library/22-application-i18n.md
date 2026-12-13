# 22: Formatar texto de aplicativo e reter um snapshot

Este exercício usa o módulo padrão `i18n.vs` com execução na VM. O idioma do aplicativo é independente dos diagnósticos do compilador. Nenhum provedor de recursos externo é necessário para texto literal e substituição nomeada.

## 1. Salve e execute

Salve como `application-text.vs` e execute `veroscript --backend=vm application-text.vs`. A saída aparece a seguir.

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

## 2. Observe e experimente

O valor `uint64` é renderizado exatamente. Chaves literais são preservadas. Alterar `app.language` muda sua versão, mas não o snapshot capturado. Substitua o texto literal por uma chave de recurso apenas depois que o host fornecer um resolvedor. Apenas selecionar um idioma não traduz strings fixadas no código.

[Referência](../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/i18n.md)

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/standard-library/22-application-i18n.md) · [de-DE](../../de-DE/standard-library/22-application-i18n.md) · [es-ES](../../es-ES/standard-library/22-application-i18n.md) · [fr-FR](../../fr-FR/standard-library/22-application-i18n.md) · [it-IT](../../it-IT/standard-library/22-application-i18n.md) · [ja-JP](../../ja-JP/standard-library/22-application-i18n.md) · [ko-KR](../../ko-KR/standard-library/22-application-i18n.md) · [pt-BR](22-application-i18n.md) · [ru-RU](../../ru-RU/standard-library/22-application-i18n.md) · [zh-CN](../../zh-CN/standard-library/22-application-i18n.md) · [zh-TW](../../zh-TW/standard-library/22-application-i18n.md)
