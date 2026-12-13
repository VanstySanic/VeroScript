# 22: Formattare il testo dell'applicazione e conservare uno snapshot

Questo esercizio usa il modulo standard `i18n.vs` con esecuzione VM. La lingua dell'applicazione è indipendente dalla diagnostica del compilatore. Non è richiesto alcun provider di risorse esterno per testo letterale e sostituzione denominata.

## 1. Salvare ed eseguire

Salvare come `application-text.vs` ed eseguire `veroscript --backend=vm application-text.vs`. L'output è il seguente.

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

## 2. Osservare e sperimentare

Il valore `uint64` viene reso esattamente. Le parentesi graffe letterali vengono preservate. Cambiare `app.language` cambia la sua versione ma non lo snapshot acquisito. Sostituire il testo letterale con una chiave di risorsa solo dopo che l'host ha fornito un risolutore. Selezionare semplicemente una lingua non traduce le stringhe codificate nel sorgente.

[Riferimento](../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/i18n.md)

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/standard-library/22-application-i18n.md) · [de-DE](../../de-DE/standard-library/22-application-i18n.md) · [es-ES](../../es-ES/standard-library/22-application-i18n.md) · [fr-FR](../../fr-FR/standard-library/22-application-i18n.md) · [it-IT](22-application-i18n.md) · [ja-JP](../../ja-JP/standard-library/22-application-i18n.md) · [ko-KR](../../ko-KR/standard-library/22-application-i18n.md) · [pt-BR](../../pt-BR/standard-library/22-application-i18n.md) · [ru-RU](../../ru-RU/standard-library/22-application-i18n.md) · [zh-CN](../../zh-CN/standard-library/22-application-i18n.md) · [zh-TW](../../zh-TW/standard-library/22-application-i18n.md)
