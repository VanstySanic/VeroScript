# 11: Debugging und AOT-Generierung

Dieses Tutorial behandelt zwei Aufgaben rund um die Auslieferung: den Debugger zur Untersuchung eines Skripts nutzen und ein AOT-Ziel für einen eigenständigen oder nativen Build auswählen.

## Schritt 1: Ein beobachtbares Skript vorbereiten

```VeroScript
int calculate(int value)
{
	int result = value * 2;
	return result + 1;
}

int main()
{
	int input = 20;
	int output = calculate(input);
	print(output);
	return 0;
}
```

Speichern Sie es als `debug_demo.vs` und prüfen Sie es wie gewohnt:

```powershell
veroscript --check debug_demo.vs
```

## Schritt 2: Eine DAP-Debug-Sitzung starten

Der Standardeingabe/-ausgabe-Modus eignet sich für einen Editor oder anderen Debug-Client zum Starten und Verwalten:

```powershell
veroscript --debug debug_demo.vs
```

Für einen Client, der sich über TCP verbindet:

```powershell
veroscript --debug --dap-port=4711 --dap-bind=127.0.0.1 debug_demo.vs
```

Konfigurieren Sie Haltepunkte, schrittweise Ausführung und Variableninspektion im Client. Debugging verwendet den VM-Debugpfad; verwenden Sie das Verhalten während des Debuggens daher nicht als Leistungsmessung für die gewöhnliche Ausführung.

Setzen Sie Quell-Haltepunkte auf aktiven Code. In einem DAP-Client senden Sie diese mit `setBreakpoints`. Ein vor dem Start gesetzter Haltepunkt ist ausstehend; nach dem Laden des Programms erhält der Client ein `breakpoint`-Ereignis mit `reason: "changed"` und derselben Haltepunkt-ID. Verwenden Sie stets den zurückgegebenen Verifizierungsstatus und die zurückgegebene Zeile. Eine durch `#if` entfernte Zeile, eine Zeile außerhalb der Quelle oder eine Zeile ohne ausführbare Anweisung bleibt unverifiziert.

## Schritt 3: AOT-Quellcode generieren

Wenn ein Skript kein dynamisches Laden benötigt, wählen Sie das generierte Quellziel passend zum Ziel-Host. C++17 ist der Standard:

```powershell
veroscript aot debug_demo.vs -o generated.cpp
```

`generated.cpp` ist keine gelinkte ausführbare Datei. Das Hostprojekt benötigt weiterhin einen kompatiblen C++17-Compiler und die VeroScript-Laufzeitunterstützung. Prüfen Sie die generierte Datei und bauen Sie sie im Zielprojekt, statt zu versuchen, sie direkt auszuführen.

Für ein eigenständiges Python-Programm wählen Sie Python explizit aus. Das generierte Programm erfordert CPython 3.11–3.15 und lädt die VeroScript-VM nicht:

```powershell
veroscript aot --target=python debug_demo.vs -o generated.py
python generated.py
```

Für ein generiertes C#-Projekt oder eine NativeAOT-Bereitstellung wählen Sie C# und geben ein Bündel aus:

```powershell
veroscript aot --target=csharp debug_demo.vs --output-dir generated-csharp --bundle-name Demo
dotnet publish generated-csharp/Demo.csproj -c Release
```

Lesen Sie [Python-AOT](../../../../../Extensions/Language/Python/Resources/Docs/User/de-DE/aot.md) und [C#-AOT](../../../../../Extensions/Language/CSharp/Resources/Docs/User/de-DE/aot.md) zu unterstützten Teilmengen und bewussten Ausschlüssen. Die AOT-Konvertierung schlägt mit einer Diagnose fehl, wenn das gewählte Ziel die Semantik eines Konstrukts nicht bewahren kann.

## Einen Modus wählen

- Schnelle Iteration, Hot-Reload und interaktives Debugging: VM oder das Standard-Mixed-Backend.
- Haltepunkte und Variableninspektion: `--debug`.
- Integration in einen nativen Build: C++-AOT verwenden und Host-Bindungen sowie Nebenläufigkeitsverhalten im Zielprojekt prüfen.
- Eigenständiger Python-Quellcode: `--target=python` verwenden und mit der Ziel-Python-Version testen.
- Generierter .NET-Quellcode oder NativeAOT: `--target=csharp` verwenden und das generierte Bündel bauen.

## Übungen

1. Setzen Sie einen Haltepunkt innerhalb von `calculate` und untersuchen Sie `input` und `result`.
2. Ändern Sie die Eingabe und vergleichen Sie normale Ausgabe und Debug-Ausgabe.
3. Generieren Sie C++-AOT-Quellcode für ein Skript mit Arrays und bestätigen Sie, dass das Zielprojekt ihn kompilieren kann.
4. Generieren Sie Python- oder C#-Ausgabe für dasselbe Skript und vergleichen Sie die Grenzdiagnosen der jeweiligen Ziele.

Siehe [Debugging](../../../../../VeroScriptTooling/Resources/Docs/User/de-DE/debugging.md), [C++-AOT](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/aot.md), [Python-AOT](../../../../../Extensions/Language/Python/Resources/Docs/User/de-DE/aot.md) und [C#-AOT](../../../../../Extensions/Language/CSharp/Resources/Docs/User/de-DE/aot.md). Weiter: [Host-Bindungen und Skriptintegration](../advanced/12-host-bindings.md).

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/toolchain/11-debugging-and-aot.md) · [de-DE](11-debugging-and-aot.md) · [es-ES](../../es-ES/toolchain/11-debugging-and-aot.md) · [fr-FR](../../fr-FR/toolchain/11-debugging-and-aot.md) · [it-IT](../../it-IT/toolchain/11-debugging-and-aot.md) · [ja-JP](../../ja-JP/toolchain/11-debugging-and-aot.md) · [ko-KR](../../ko-KR/toolchain/11-debugging-and-aot.md) · [pt-BR](../../pt-BR/toolchain/11-debugging-and-aot.md) · [ru-RU](../../ru-RU/toolchain/11-debugging-and-aot.md) · [zh-CN](../../zh-CN/toolchain/11-debugging-and-aot.md) · [zh-TW](../../zh-TW/toolchain/11-debugging-and-aot.md)
