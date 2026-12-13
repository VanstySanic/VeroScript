# Estensioni di compilazione degli script

## Interrogazioni delle dichiarazioni

`context.declarations(target, module, owner)` filtra le dichiarazioni per bersaglio, ID del modulo e ID del proprietario nel loro ordine originale. Una stringa vuota per modulo o proprietario lascia quella dimensione senza restrizioni. `context.has_top_level_function("::Example::run")` verifica le funzioni di primo livello nel modulo corrente. Un processore può sostituire un tipo e poi aggiungere dichiarazioni consentite nella stessa fase usando l'ID del proprietario originale.

<a id="source-extension-activation"></a>

Utilizzare un'estensione fornita dall'host o dall'applicazione per elaborare annotazioni o generare dichiarazioni prima del normale controllo. Attivare le estensioni sorgente con `import compiler` all'inizio del file di ingresso, dopo eventuali commenti e precedenti importazioni di compilatore. Un normale `import` non esegue la registrazione dell'estensione.

## Estensione descrittiva

Salvare il primo file come `notes.vs` e il secondo come `main.vs`. Questa estensione si limita a documentare `@Note`; non genera logica applicativa.

```VeroScript
import "compiler.vs";

export void register_extension(std::compiler::registration reg)
{
	std::compiler::annotation_definition note = std::compiler::annotation_definition();
	note.name = "@Note";
	std::compiler::configuration_value label = std::compiler::configuration("note.text");
	note.documentation = label.exists() ? label.value() : "A descriptive annotation.";
	note.targets = array<std::compiler::target>{std::compiler::target::class_type};
	reg.register_annotation(note);
}
```

```VeroScript
import compiler "notes.vs";

@Note class Message {};

int main()
{
	type<Message> info = type<Message>();
	print(info.annotation(0).definition().documentation());
	return 0;
}
```

```sh
veroscript --backend=vm --check main.vs
veroscript --backend=vm main.vs
```

Il programma stampa `A descriptive annotation.`. La libreria standard del runtime deve includere `compiler.vs`. `core.vs` non riesporta questo punto di ingresso riservato alla compilazione.

## Estensioni impacchettate e limiti

`compiler-package` produce un'estensione `.vslib` senza eseguire la registrazione. Per utilizzarla, salvare `consumer.vs` con lo stesso programma applicativo omettendo `import compiler`, quindi selezionare esplicitamente `notes.vslib`. Non attivare contemporaneamente la copia sorgente e la copia impacchettata.

```sh
veroscript compiler-package notes.vs notes.vslib
veroscript --backend=vm --compiler-extension notes.vslib consumer.vs
```

Vedere [Strumento a riga di comando — Estensioni di compilazione degli script](../../../../../../VeroScriptCli/Resources/Docs/User/it-IT/index.md#cli-compiler-options).

```sh
veroscript --backend=vm --compiler-extension notes.vslib --compiler-config "note.text=Configured annotation." consumer.vs
```

```text
Configured annotation.
```

[Annotazioni](../language-basics/annotations.md)

Il budget totale predefinito per le estensioni è di 1.000.000 di istruzioni VM e 2.000 ms. Il valore zero disabilita il budget corrispondente; i limiti non interrompono una callback nativa bloccante.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md) · [en-US](../../en-US/standard-library/compiler.md) · [de-DE](../../de-DE/standard-library/compiler.md) · [es-ES](../../es-ES/standard-library/compiler.md) · [fr-FR](../../fr-FR/standard-library/compiler.md) · [it-IT](compiler.md) · [ja-JP](../../ja-JP/standard-library/compiler.md) · [ko-KR](../../ko-KR/standard-library/compiler.md) · [pt-BR](../../pt-BR/standard-library/compiler.md) · [ru-RU](../../ru-RU/standard-library/compiler.md) · [zh-CN](../../zh-CN/standard-library/compiler.md) · [zh-TW](../../zh-TW/standard-library/compiler.md)
