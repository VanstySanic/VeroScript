# 07: Moduli, importazioni e preprocessore

Quando un programma si estende su più di un file, i moduli organizzano dipendenze e API pubbliche. Il preprocessore seleziona il sorgente prima della compilazione. Questo tutorial parte da un'implementazione privata ed esporta solo la funzione necessaria agli altri file.

## Passaggio 1: creare un modulo

Creare `math_utils.vs`:

```VeroScript
export int square(int value)
{
	return value * value;
}

int hidden_value()
{
	return 99;
}
```

`export` rende `square` parte delle dichiarazioni pubbliche del modulo. `hidden_value` è privata del modulo e non è un'API di libreria pubblica.

Creare `main.vs`:

```VeroScript
import "math_utils.vs";

int main()
{
	print(square(7));
	return 0;
}
```

Eseguire entrambi i file dalla stessa directory:

```powershell
veroscript --check main.vs
veroscript main.vs
```

## Passaggio 2: riesportare un modulo

Creare `facade.vs`:

```VeroScript
export import "math_utils.vs";
```

Il punto di ingresso può ora importare solo la facciata:

```VeroScript
import "facade.vs";

int main()
{
	print(square(8));
	return 0;
}
```

La riesportazione continua a esporre le dichiarazioni esportate dal modulo originale; non rende pubblica `hidden_value`.

## Passaggio 3: aggiungere una condizione a tempo di compilazione

Il preprocessore seleziona il sorgente a tempo di compilazione; usare le normali istruzioni `if` per le decisioni a runtime:

```VeroScript
#define MESSAGE "development"

#ifdef RELEASE
#define MESSAGE "release"
#endif

int main()
{
	print(MESSAGE);
	return 0;
}
```

Definire `RELEASE` dalla riga di comando:

```powershell
veroscript --check main.vs
veroscript -D RELEASE main.vs
```

Le macro si espandono prima della compilazione. Evitare di dare alle macro gli stessi nomi delle funzioni e usare una vera funzione quando la logica diventa consistente.

## Passaggio 4: raggruppare dichiarazioni con un namespace anonimo

Un namespace anonimo usa `namespace { ... }`. Raggruppa dichiarazioni senza aggiungere un'ulteriore qualificazione. È trasparente in VeroScript: non crea un namespace sintetico né fornisce collegamento interno in stile C++.

```VeroScript
namespace
{
	int local_helper()
	{
		return 6;
	}
}

int main()
{
	print(local_helper());
	return 0;
}
```

All'interno di un namespace con nome, i membri mantengono il namespace contenitore:

```VeroScript
namespace Diagnostics
{
	namespace
	{
		int code()
		{
			return 200;
		}
	}
}

int main()
{
	print(Diagnostics::code());
	return 0;
}
```

Usare `export` sulle singole dichiarazioni quando un altro modulo deve vederle. Un namespace anonimo di per sé non viene esportato e non rende private le dichiarazioni da solo.

## Esercizi

1. Esportare una funzione `cube` e chiamarla dal modulo principale.
2. Creare una facciata che riesporti sia il modulo string sia il proprio modulo math.
3. Aggiungere un ramo `#if` che stampi informazioni extra in una build di debug.
4. Collocare un helper in un namespace anonimo dentro un namespace con nome e chiamarlo tramite la qualificazione contenitrice.

Vedere [Moduli](../../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/modules.md), [Preprocessore](../../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/preprocessor.md) e [Namespace](../../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/namespaces.md). Esempi distribuiti: [`examples/reexport_main.vs`](../../../../../VeroScript/Resources/Scripts/examples/reexport_main.vs) e [`examples/preprocessor.vs`](../../../../../VeroScript/Resources/Scripts/examples/preprocessor.vs).

Successivo: [Stringhe, file e percorsi](../standard-library/08-strings-files-and-paths.md).

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/language/07-modules-and-preprocessor.md) · [de-DE](../../de-DE/language/07-modules-and-preprocessor.md) · [es-ES](../../es-ES/language/07-modules-and-preprocessor.md) · [fr-FR](../../fr-FR/language/07-modules-and-preprocessor.md) · [it-IT](07-modules-and-preprocessor.md) · [ja-JP](../../ja-JP/language/07-modules-and-preprocessor.md) · [ko-KR](../../ko-KR/language/07-modules-and-preprocessor.md) · [pt-BR](../../pt-BR/language/07-modules-and-preprocessor.md) · [ru-RU](../../ru-RU/language/07-modules-and-preprocessor.md) · [zh-CN](../../zh-CN/language/07-modules-and-preprocessor.md) · [zh-TW](../../zh-TW/language/07-modules-and-preprocessor.md)
