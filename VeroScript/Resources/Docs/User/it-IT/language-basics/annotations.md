# Annotazioni e metadati sorgente

Posiziona `@Name` o `@Name(arguments)` prima di una dichiarazione. Un'annotazione è un metadato descrittivo finché un'estensione caricata non le assegna un comportamento. È distinta dal contenitore di valori `std::attribute<T>`.

Gli argomenti mantengono flag, tipi scalari, valori con nome e gruppi annidati nell'ordine presente nel sorgente, inclusi i nomi ripetuti. Non sono espressioni eseguibili arbitrarie. Usa l'accesso per indice per preservare i duplicati; `find_annotations` segue la policy sul nome dell'annotazione registrata; `find_arguments` usa esattamente il nome dell'argomento memorizzato. I nomi delle annotazioni includono `@`.

```VeroScript
/// Example metadata.
@Tag(data=(size=4, enabled=true), label="Example")
class Value
{
};

int main()
{
	type<Value> info = type<Value>();
	assert(info.has_annotation("@Tag"));
	annotation_info tag = info.annotation(0);
	assert(tag.name() == "@Tag");
	assert(tag.argument(0).argument(1).bool_value());
	print(tag.argument(0).argument(0).int64_value());
	return 0;
}
```

## Riflessione strutturata

Vedi [Riflessione — Riflessione strutturata](reflection.md#reflection-metadata-contract).

[Riflessione](reflection.md) · [Commenti](comments.md) · [std::compiler](../standard-library/compiler.md)

## Corrispondenza dei nomi delle annotazioni

Per impostazione predefinita, i nomi distinguono tra maiuscole e minuscole (case-sensitive). Un'estensione può impostare `annotation_definition.case_sensitive = false` prima della registrazione in modo che `@GuiWidget`, `@guiWidget`, `@guiwidget` e `@GUIWIDGET` vengano risolti nella stessa definizione. Le sottoscrizioni dei processori, `has_annotation`, `find_annotations` e `annotation_info.matches_name(name)` utilizzano tale policy di definizione. `name()` e `raw_text()` conservano la grafia del sorgente; `definition().name()` restituisce il nome registrato e `definition().case_sensitive()` indica la policy. I nomi degli argomenti e le chiavi dei metadati rimangono case-sensitive. Le annotazioni non registrate rimangono case-sensitive.

I criteri relativi al prefisso iniziale `@` variano in base al metodo di interrogazione:

- `has_annotation(name)` accetta un prefisso iniziale `@` facoltativo (ad esempio, sia `has_annotation("@Note")` sia `has_annotation("Note")` corrispondono a `@Note`).
- `find_annotations(name)` e `annotation_info.matches_name(name)` richiedono che la query corrisponda alla forma del prefisso `@` memorizzata: per `@Note` (memorizzato con `@`), `find_annotations("@Note")` corrisponde mentre `find_annotations("Note")` restituisce un array vuoto. Con `case_sensitive = false`, `find_annotations("@guiwidget")` e `matches_name("@gUIwIDGET")` corrispondono a `@GuiWidget`, mentre `find_annotations("guiwidget")` restituisce un array vuoto. Le annotazioni in stile macro registrate senza `@` (come `guimeta(...)`) vengono confrontate senza `@`.

```VeroScript
@Note(text="example")
class Marked
{
};

int main()
{
	type<Marked> info = type<Marked>();
	assert(info.has_annotation("@Note"));
	assert(info.has_annotation("Note"));
	assert(len(info.find_annotations("@Note")) == 1);
	assert(len(info.find_annotations("Note")) == 0);
	return 0;
}
```

## Annotazioni su membri di enum e parametri

Le annotazioni possono anche essere applicate ai membri di un enum (`@Display Ready`) e come annotazioni prefisse ai parametri di funzioni libere, metodi, interfacce, costruttori, operatori e dichiarazioni generiche (`@Tag`, `@Tag()`, `@Tag(...)` o `Tag(...)`).

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md) · [en-US](../../en-US/language-basics/annotations.md) · [de-DE](../../de-DE/language-basics/annotations.md) · [es-ES](../../es-ES/language-basics/annotations.md) · [fr-FR](../../fr-FR/language-basics/annotations.md) · [it-IT](annotations.md) · [ja-JP](../../ja-JP/language-basics/annotations.md) · [ko-KR](../../ko-KR/language-basics/annotations.md) · [pt-BR](../../pt-BR/language-basics/annotations.md) · [ru-RU](../../ru-RU/language-basics/annotations.md) · [zh-CN](../../zh-CN/language-basics/annotations.md) · [zh-TW](../../zh-TW/language-basics/annotations.md)
