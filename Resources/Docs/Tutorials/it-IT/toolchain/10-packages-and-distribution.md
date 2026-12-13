# 10: Compilare pacchetti e distribuire un'applicazione

Quando uno script diventa un programma distribuibile, impacchettarlo come applicazione o libreria. `.vsapp` è pensato per essere eseguito, mentre `.vslib` è pensato per essere importato da un altro script.

## Passaggio 1: creare un modulo libreria

Creare `package_library.vs`:

```VeroScript
export enum class OperationKind
{
	Add
};

export int calculate(int left, int right)
{
	return left + right;
}
```

Solo le dichiarazioni esportate entrano a far parte dell'API della libreria. Compilare e ispezionare la libreria:

```powershell
veroscript --emit-package DemoLibrary.vslib package_library.vs
veroscript package inspect DemoLibrary.vslib
```

## Passaggio 2: creare il punto di ingresso dell'applicazione

Creare `package_app.vs`:

```VeroScript
#ifdef VERO_USE_BINARY_PACKAGE
import "DemoLibrary.vslib";
#else
import "package_library.vs";
#endif

int main()
{
	print(calculate(20, 22));
	return 0;
}
```

Compilare ed eseguire l'applicazione:

```powershell
veroscript -D VERO_USE_BINARY_PACKAGE --emit-package DemoApp.vsapp package_app.vs
veroscript package inspect DemoApp.vsapp
veroscript DemoApp.vsapp
```

Il comando finale stampa `42`. Se si cambia versione del Runtime, ricompilare `DemoLibrary.vslib` e `DemoApp.vsapp` con il Runtime selezionato prima di eseguire nuovamente l'applicazione.

Il pacchetto applicazione contiene il proprio punto di ingresso e le dipendenze, quindi il pacchetto libreria sorgente non deve trovarsi accanto a esso a runtime. `package_app.vs` importa il modulo sorgente per impostazione predefinita; `-D VERO_USE_BINARY_PACKAGE` lo commuta sul file `DemoLibrary.vslib` generato, che deve quindi essere disponibile durante la compilazione dell'applicazione.

## Passaggio 3: rivedere il confine pubblico

Una funzione non esportata può essere usata all'interno del sorgente della propria libreria, ma gli script a valle non possono chiamarla. Prima di pubblicare un pacchetto, verificare:

1. Solo i tipi e le funzioni previsti sono esportati.
2. Tipi di parametri, tipi di ritorno e valori enum sono stabili.
3. La versione del pacchetto è compatibile con il runtime e i binding target.
4. `package inspect` è stato eseguito sui file generati.

Gli esempi distribuiti includono un flusso completo sui pacchetti in [`examples/package/README.md`](../../../../../VeroScript/Resources/Scripts/examples/package/README.md), [`package_library.vs`](../../../../../VeroScript/Resources/Scripts/examples/package/package_library.vs) e [`package_app.vs`](../../../../../VeroScript/Resources/Scripts/examples/package/package_app.vs).

## Esercizi

1. Aggiungere una funzione `subtract` esportata.
2. Rimuovere `export` e osservare l'errore di compilazione dell'applicazione.
3. Impostare una versione del pacchetto e registrare il comando esatto di build usato per il rilascio.

Vedere [Pacchetti e distribuzione](../../../../../VeroScriptCli/Resources/Docs/User/it-IT/packages.md). Successivo: [Debug e generazione AOT](11-debugging-and-aot.md).

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/toolchain/10-packages-and-distribution.md) · [de-DE](../../de-DE/toolchain/10-packages-and-distribution.md) · [es-ES](../../es-ES/toolchain/10-packages-and-distribution.md) · [fr-FR](../../fr-FR/toolchain/10-packages-and-distribution.md) · [it-IT](10-packages-and-distribution.md) · [ja-JP](../../ja-JP/toolchain/10-packages-and-distribution.md) · [ko-KR](../../ko-KR/toolchain/10-packages-and-distribution.md) · [pt-BR](../../pt-BR/toolchain/10-packages-and-distribution.md) · [ru-RU](../../ru-RU/toolchain/10-packages-and-distribution.md) · [zh-CN](../../zh-CN/toolchain/10-packages-and-distribution.md) · [zh-TW](../../zh-TW/toolchain/10-packages-and-distribution.md)
