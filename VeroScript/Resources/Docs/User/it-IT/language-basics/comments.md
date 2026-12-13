# Commenti

I commenti aggiungono note a un file sorgente. VeroScript supporta i commenti su una sola riga e i commenti a blocchi.

## Commenti su una sola riga

Un commento su una sola riga inizia con `//` e termina alla fine della riga corrente:

```VeroScript
// Explain the purpose of the variable below.
int retry_count = 3;

int value = 1; // A comment may follow a statement.
```

## Commenti a blocchi

Un commento a blocchi inizia con `/*` e termina con `*/`. Può estendersi su più righe:

```VeroScript
/*
	This note applies to the following code block.
*/
int result = 0;
```

I commenti non sono istruzioni eseguibili. Un commento a blocchi non terminato è un errore lessicale. L'host può conservare tutti i commenti, solo i commenti di documentazione oppure nessun commento; i metadati sorgente possono quindi esporre commenti e documentazione. Le estensioni di compilazione attivate possono utilizzare i metadati conservati durante la generazione del codice. I metadati delle annotazioni sono indipendenti dalla conservazione dei commenti.

## Documentazione sorgente per gli strumenti di editing

Il tooltip al passaggio del mouse (hover) di Tooling legge i commenti contigui immediatamente precedenti a una dichiarazione sorgente. Anche gli elementi di completamento delle macro del preprocessore definite nel sorgente possono includere i commenti che le precedono; la documentazione di completamento dell'host proviene invece dai metadati di binding. Usa `//` (incluso `///`) oppure un blocco `/* ... */`, senza righe vuote tra il commento e la dichiarazione. Questa è una convenzione di Tooling; per il compilatore i commenti restano normali commenti lessicali.

`@param name text` documenta un parametro. `@return text` e `@returns text` documentano il valore di ritorno. L'hover visualizza questi tag con le etichette del catalogo linguistico attivo. I tag sconosciuti rimangono visibili come normale testo di commento. La documentazione di completamento delle macro conserva il testo del commento così com'è stato scritto.

```VeroScript
// Adds two integers.
// @param left First addend.
// @param right Second addend.
// @return The sum.
int Add(int left, int right)
{
	return left + right;
}
```

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/comments.md) · [de-DE](../../de-DE/language-basics/comments.md) · [es-ES](../../es-ES/language-basics/comments.md) · [fr-FR](../../fr-FR/language-basics/comments.md) · [it-IT](comments.md) · [ja-JP](../../ja-JP/language-basics/comments.md) · [ko-KR](../../ko-KR/language-basics/comments.md) · [pt-BR](../../pt-BR/language-basics/comments.md) · [ru-RU](../../ru-RU/language-basics/comments.md) · [zh-CN](../../zh-CN/language-basics/comments.md) · [zh-TW](../../zh-TW/language-basics/comments.md)
