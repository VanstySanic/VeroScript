# Namespace

I namespace organizzano i nomi ed evitano collisioni tra aree distinte di uno script. Un namespace può contenere variabili, funzioni, struct, classi, interfacce, enum e altre dichiarazioni.

## Dichiarare e qualificare i nomi

Dichiara un namespace con `namespace` e accedi ai suoi membri con `::`:

```VeroScript
namespace Util
{
	int Seed = 10;

	int next_seed()
	{
		Seed = Seed + 1;
		return Seed;
	}
}

int current = Util::Seed;
int next = Util::next_seed();
```

I nomi qualificati rendono esplicito il namespace di appartenenza. Usa `::` per membri di namespace, membri di tipo, membri di enum e membri statici (`.` è riservato all'accesso a valori e istanze):

```VeroScript
enum class State
{
	Ready,
	Running
};

State state = State::Running;
```

## Qualificazione globale

Un `::` iniziale avvia esplicitamente la ricerca del nome dallo scope globale/radice:

```VeroScript
int GlobalValue = 3;

namespace Feature
{
	int GlobalValue = 9;

	int read_root_value()
	{
		return ::GlobalValue;
	}
}
```

Il qualificatore radice ignora il namespace corrente, gli alias locali e il fallback di `using namespace`. Usa `::Name` quando intendi riferirti a una dichiarazione a livello radice anziché a una trovata tramite la normale ricerca lessicale. Può qualificare anche un tipo o un namespace di livello radice ed è accettato in `using namespace ::Name`.

## Namespace anonimi

`namespace { ... }` dichiara un namespace anonimo. In VeroScript è un gruppo di dichiarazioni trasparente: non crea un namespace sintetico e non fornisce un linkage a livello di unità di traduzione in stile C++. I suoi membri rimangono nel namespace contenitore.

Nello scope globale, i membri di un namespace anonimo possono essere usati senza alcuna qualificazione aggiuntiva:

```VeroScript
namespace
{
	int transparent_helper()
	{
		return 40;
	}
}

int main()
{
	print(transparent_helper() + 2);
	return 0;
}
```

La stessa regola si applica all'interno di un namespace con nome. I membri mantengono la qualificazione del namespace contenitore:

```VeroScript
namespace Outer
{
	namespace
	{
		int nested_helper()
		{
			return 9;
		}
	}
}

int main()
{
	print(Outer::nested_helper());
	return 0;
}
```

Un namespace anonimo non modifica l'esportazione né la visibilità del modulo. Esporta le singole dichiarazioni quando un altro modulo deve usarle; usa un namespace anonimo quando un raggruppamento trasparente migliora l'organizzazione del sorgente.

## Il namespace standard

I contenitori incorporati, i tipi valore di utilità e le funzioni di runtime pubbliche hanno una grafia consigliata sotto il namespace riservato `std`:

```VeroScript
import "string.vs";

std::array<int> values = {1, 2, 3};
std::optional<int> selected = std::optional<int>(values[0]);
std::print(std::format("selected: {}", selected.get()));
```

Le grafie globali esistenti come `array`, `optional`, `print` e `format` rimangono alias di compatibilità. `std::` viene risolto a tempo di compilazione e non introduce alcun dispatch VM o JIT. Le funzioni della libreria sorgente come `std::sqrt` richiedono comunque la normale importazione del proprio modulo; la qualificazione non aggira `import`/`export`.
Il namespace globale `std` è riservato e non può essere esteso dagli script. Le forme esplicite `std::` e `::std::` risolvono direttamente le dichiarazioni standard e restano isolate da tipi o funzioni utente con lo stesso nome breve.

Un namespace organizza i nomi ma non ne modifica automaticamente lo stato di esportazione. La visibilità di una dichiarazione all'esterno del proprio modulo resta controllata dalle regole di `export` del modulo.

Vedi [Il namespace `std`](standard-namespace.md) per le tabelle complete degli alias di tipi e funzioni.

## Usare un namespace

`using namespace` rende i membri diretti di un namespace disponibili nello scope contenitore:

```VeroScript
namespace MathTools
{
	int base = 2;
}

using namespace MathTools;

int value = base + 3;
```

La direttiva influisce sullo scope contenitore e sul codice che la segue. Non riesporta i nomi né influisce su namespace fratelli. Mantieni la qualificazione completa quando i nomi potrebbero entrare in collisione:

```VeroScript
int value = MathTools::base + 3;
```

Usa i namespace per confini stabili tra nomi. Usa un'istruzione `import` di modulo quando l'obiettivo è importare dichiarazioni da un altro file sorgente.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/namespaces.md) · [de-DE](../../de-DE/language-basics/namespaces.md) · [es-ES](../../es-ES/language-basics/namespaces.md) · [fr-FR](../../fr-FR/language-basics/namespaces.md) · [it-IT](namespaces.md) · [ja-JP](../../ja-JP/language-basics/namespaces.md) · [ko-KR](../../ko-KR/language-basics/namespaces.md) · [pt-BR](../../pt-BR/language-basics/namespaces.md) · [ru-RU](../../ru-RU/language-basics/namespaces.md) · [zh-CN](../../zh-CN/language-basics/namespaces.md) · [zh-TW](../../zh-TW/language-basics/namespaces.md)
