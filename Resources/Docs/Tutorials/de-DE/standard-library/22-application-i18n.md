# 22: Anwendungstext formatieren und einen Schnappschuss behalten

Diese Übung verwendet das Standardmodul `i18n.vs` mit VM-Ausführung. Die Anwendungssprache ist unabhängig von Compiler-Diagnosen. Für wörtlichen Text und benannte Ersetzungen wird kein externer Ressourcenanbieter benötigt.

## 1. Speichern und ausführen

Speichern Sie die Datei als `application-text.vs` und führen Sie `veroscript --backend=vm application-text.vs` aus. Die Ausgabe folgt unten.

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

## 2. Beobachten und experimentieren

Der `uint64`-Wert wird exakt ausgegeben. Wörtliche geschweifte Klammern bleiben erhalten. Eine Änderung von `app.language` ändert die Version von `app`, nicht jedoch den erfassten Schnappschuss. Ersetzen Sie den wörtlichen Text erst durch einen Ressourcenschlüssel, wenn der Host einen Resolver bereitstellt. Das bloße Auswählen einer Sprache übersetzt keine fest einkodierten Zeichenketten.

[Referenz](../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/i18n.md)

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/standard-library/22-application-i18n.md) · [de-DE](22-application-i18n.md) · [es-ES](../../es-ES/standard-library/22-application-i18n.md) · [fr-FR](../../fr-FR/standard-library/22-application-i18n.md) · [it-IT](../../it-IT/standard-library/22-application-i18n.md) · [ja-JP](../../ja-JP/standard-library/22-application-i18n.md) · [ko-KR](../../ko-KR/standard-library/22-application-i18n.md) · [pt-BR](../../pt-BR/standard-library/22-application-i18n.md) · [ru-RU](../../ru-RU/standard-library/22-application-i18n.md) · [zh-CN](../../zh-CN/standard-library/22-application-i18n.md) · [zh-TW](../../zh-TW/standard-library/22-application-i18n.md)
