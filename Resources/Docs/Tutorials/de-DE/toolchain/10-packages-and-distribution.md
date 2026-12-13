# 10: Pakete erstellen und eine Anwendung verteilen

Sobald ein Skript zu einem auslieferbaren Programm wird, paketieren Sie es als Anwendung oder Bibliothek. `.vsapp` ist zum Ausführen gedacht, während `.vslib` zum Importieren durch ein anderes Skript gedacht ist.

## Schritt 1: Ein Bibliotheksmodul erstellen

Erstellen Sie `package_library.vs`:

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

Nur exportierte Deklarationen werden Teil der Bibliotheks-API. Erstellen und prüfen Sie die Bibliothek:

```powershell
veroscript --emit-package DemoLibrary.vslib package_library.vs
veroscript package inspect DemoLibrary.vslib
```

## Schritt 2: Den Anwendungseinstiegspunkt erstellen

Erstellen Sie `package_app.vs`:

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

Erstellen und starten Sie die Anwendung:

```powershell
veroscript -D VERO_USE_BINARY_PACKAGE --emit-package DemoApp.vsapp package_app.vs
veroscript package inspect DemoApp.vsapp
veroscript DemoApp.vsapp
```

Der letzte Befehl gibt `42` aus. Wenn Sie die Runtime-Version wechseln, erstellen Sie `DemoLibrary.vslib` und `DemoApp.vsapp` mit der ausgewählten Runtime neu, bevor Sie die Anwendung erneut ausführen.

Das Anwendungspaket enthält seinen Einstiegspunkt und seine Abhängigkeiten, sodass das Quell-Bibliothekspaket zur Laufzeit nicht daneben liegen muss. `package_app.vs` importiert standardmäßig das Quellmodul; `-D VERO_USE_BINARY_PACKAGE` schaltet auf die generierte `DemoLibrary.vslib` um, die daher beim Kompilieren der Anwendung verfügbar sein muss.

## Schritt 3: Die öffentliche Grenze prüfen

Eine nicht exportierte Funktion kann innerhalb ihres eigenen Bibliotheksquellcodes verwendet werden, nachgelagerte Skripte können sie jedoch nicht aufrufen. Prüfen Sie vor dem Veröffentlichen eines Pakets:

1. Nur die vorgesehenen Typen und Funktionen sind exportiert.
2. Parametertypen, Rückgabetypen und Enum-Werte sind stabil.
3. Die Paketversion ist mit der Ziel-Runtime und den Bindungen kompatibel.
4. `package inspect` wurde auf den generierten Dateien ausgeführt.

Die verteilten Beispiele enthalten einen vollständigen Paket-Workflow in [`examples/package/README.md`](../../../../../VeroScript/Resources/Scripts/examples/package/README.md), [`package_library.vs`](../../../../../VeroScript/Resources/Scripts/examples/package/package_library.vs) und [`package_app.vs`](../../../../../VeroScript/Resources/Scripts/examples/package/package_app.vs).

## Übungen

1. Fügen Sie eine exportierte Funktion `subtract` hinzu.
2. Entfernen Sie `export` und beobachten Sie den Kompilierungsfehler der Anwendung.
3. Legen Sie eine Paketversion fest und dokumentieren Sie den genauen Build-Befehl für das Release.

Siehe [Pakete und Verteilung](../../../../../VeroScriptCli/Resources/Docs/User/de-DE/packages.md). Weiter: [Debugging und AOT-Generierung](11-debugging-and-aot.md).

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/toolchain/10-packages-and-distribution.md) · [de-DE](10-packages-and-distribution.md) · [es-ES](../../es-ES/toolchain/10-packages-and-distribution.md) · [fr-FR](../../fr-FR/toolchain/10-packages-and-distribution.md) · [it-IT](../../it-IT/toolchain/10-packages-and-distribution.md) · [ja-JP](../../ja-JP/toolchain/10-packages-and-distribution.md) · [ko-KR](../../ko-KR/toolchain/10-packages-and-distribution.md) · [pt-BR](../../pt-BR/toolchain/10-packages-and-distribution.md) · [ru-RU](../../ru-RU/toolchain/10-packages-and-distribution.md) · [zh-CN](../../zh-CN/toolchain/10-packages-and-distribution.md) · [zh-TW](../../zh-TW/toolchain/10-packages-and-distribution.md)
