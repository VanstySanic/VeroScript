# Moduli

I moduli organizzano le dichiarazioni attorno ai confini dei file sorgente e controllano la visibilità. Un modulo è normalmente rappresentato da un file `.vs`, importato con `import` e reso disponibile ad altri moduli con `export`.

## Importare un modulo

Usa `import` per importare un modulo sorgente o un pacchetto libreria:

```VeroScript
import "string.vs";

int main()
{
	print(std::strings::join(std::strings::split("a,b,c", ","), "-"));
}
```

Quando un modulo viene importato più di una volta, la sua identità di modulo impedisce il caricamento duplicato. L'importazione di un modulo non espone tutte le sue dichiarazioni private; solo le dichiarazioni esportate sono disponibili ai moduli esterni.

## Esportare dichiarazioni

Posiziona `export` prima di una dichiarazione per renderla disponibile ai moduli che effettuano l'importazione:

```VeroScript
export struct Box<T>
{
	T value;

	Box(T initial)
	{
		value = initial;
	}

	T get() const
	{
		return value;
	}
};

int hidden_value()
{
	return 99;
}
```

`Box` è disponibile come parte dell'API pubblica del modulo, mentre `hidden_value` è privato perché non è esportato. Funzioni, variabili, struct, classi, interfacce, enum e dichiarazioni generiche possono essere esportati.

## Riesportare un modulo

`export import` importa un modulo e rende disponibili le dichiarazioni esportate da quel modulo attraverso il modulo corrente:

```VeroScript
export import "string.vs";
```

Un altro modulo può importare la facciata e usare le dichiarazioni da essa riesportate:

```VeroScript
import "string_facade.vs";

string text = std::strings::join(std::strings::split("a,b", ","), "-");
```

La riesportazione non trasforma le dichiarazioni private in pubbliche e non copia il testo sorgente.

## Moduli e namespace

I moduli gestiscono le dipendenze tra file sorgente e la visibilità. I namespace organizzano i nomi all'interno di un modulo. Un modulo può dichiarare più namespace e può importare dichiarazioni pubbliche da namespace definiti in un altro modulo.

## Importare un pacchetto libreria

I moduli sorgente e i pacchetti libreria binari usano la stessa sintassi `import`:

```VeroScript
import "DemoLibrary.vslib";
```

Un pacchetto libreria può esporre solo le dichiarazioni che sono state esportate al momento della compilazione. Vedi [Pacchetti e distribuzione](../../../../../../VeroScriptCli/Resources/Docs/User/it-IT/packages.md) per la creazione, la verifica e la distribuzione dei pacchetti.

## Macro pubbliche

Vedi [Preprocessore — Macro pubbliche](preprocessor.md#exported-macro-contract).

I tipi annidati, le dichiarazioni locali, le regole di accesso e gli argomenti generici segmentati sono descritti in [Scope dei tipi](scope.md).

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/modules.md) · [de-DE](../../de-DE/language-basics/modules.md) · [es-ES](../../es-ES/language-basics/modules.md) · [fr-FR](../../fr-FR/language-basics/modules.md) · [it-IT](modules.md) · [ja-JP](../../ja-JP/language-basics/modules.md) · [ko-KR](../../ko-KR/language-basics/modules.md) · [pt-BR](../../pt-BR/language-basics/modules.md) · [ru-RU](../../ru-RU/language-basics/modules.md) · [zh-CN](../../zh-CN/language-basics/modules.md) · [zh-TW](../../zh-TW/language-basics/modules.md)
