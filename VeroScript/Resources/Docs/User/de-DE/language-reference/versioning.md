# Versionierung und Kompatibilität


Versionsinformationen betreffen Quelldateien, Bytecode-Caches, Anwendungspakete, Bibliothekspakete und Host-Bindings. Eine Bereitstellung sollte für all diese Komponenten untereinander kompatible Sprach- und Laufzeitversionen verwenden.

Prüfen Sie die installierte Version mit:

```powershell
veroscript --version
```

## Dateiformat-Kompatibilität

Das Core-Bytecode-Format besitzt eine eigene Version. `veroscript --version` meldet sie zusammen mit der nativen Version. Die Interop-C-ABI lautet `0.1.2` (`0x102`). WebAssembly verwendet die unabhängige ABI `0.1.1`. Bytecode-Lader verlangen eine exakte Übereinstimmung von Formatversion und Magic-Wert. Erstellen Sie `.vsbc`-, `.vsapp`- und `.vslib`-Dateien, die mit älteren Entwicklungs-Builds erzeugt wurden, aus dem Quelltext neu; Kompatibilität mit solchen Binärdateien wird nicht geboten.

- `.vs` ist Quelltext und sollte normalerweise mit dem passenden Compiler erneut geprüft werden;
- `.vsbc` ist ein Bytecode-Cache und sollte nicht als versionsübergreifendes Distributionsformat behandelt werden;
- `.vsapp` ist ein ausführbares Anwendungspaket und muss zu seiner Laufzeit- und Paketversion passen;
- `.vslib` ist ein Bibliothekspaket, dessen öffentliche Deklarationen, Paketversion und Laufzeit kompatibel bleiben müssen.

Führen Sie nach einem Versions-Upgrade erneut `--check` aus, erstellen Sie Pakete neu und generieren oder validieren Sie native Artefakte neu, sofern AOT oder Host-Bindings verwendet werden.

Die aktuellen Längen- und Linearindex-APIs verwenden `int64`. Erstellen Sie Binärpakete und Bytecode-Caches neu, die vor dieser Änderung erzeugt wurden, selbst wenn `--version` dieselbe Produktversion meldet. Verwenden Sie beim Upgrade die passende Standardbibliothek und generieren Sie AOT-Ausgaben neu.

## Sprachgrenzen

Die aktuelle Implementierung bietet keine Skriptzeiger-Semantik; nachgestellte `requires (...)`-Klauseln, `concept`-Deklarationen, `template<Concept T>`-Kurzformen (im dokumentierten v1-Umfang), `__VA_OPT__` für variadische Makros, Lambda-Referenz-Captures, Referenzrückgaben und Laufzeitreflexion sind öffentliche Funktionen. Grafische Benutzeroberflächen liegen außerhalb der Kernlaufzeit. Betrachten Sie die implementierte Funktionsliste und die Versionshinweise als maßgeblich, statt anzunehmen, dass beliebige C++-Syntax automatisch verfügbar ist.

## Kompatibilität von Host-Bindings

Verwenden Sie die installierte SDK-Paketversion in `find_package(VeroScript ...)`. Vorkompilierte Bindings können exakt die SDK-Version und den Build verlangen, mit denen sie erstellt wurden. Bei installierbaren nativen Paketen prüft `requires.core` die native Laufzeitversion. Die Wiederverwendung hängt außerdem von der aufgezeichneten ABI, dem Ziel und den Abhängigkeiten ab. [Zielanforderungen nativer Pakete](../../../../../../VeroScriptPackageManager/Resources/Docs/User/de-DE/authoring.md#native-package-targets)

Host-Bindings hängen nicht nur von Funktionsnamen ab, sondern auch von Parametertypen, Rückgabetypen, Container-Elementtypen, Schlüssel-/Werttypen und der Lebensdauer von Host-Objekten. Ändern sich diese Grenzen, aktualisieren Sie Binding-Katalog, Host-Code und Skriptaufrufer gemeinsam und wiederholen Sie anschließend Prüfung und Laufzeitvalidierung.

## Grenzen von Artefakt-, Image- und Cache-Formaten

Unterscheiden Sie beim Upgrade oder bei der Bereitstellung von Artefakten vier getrennte Schichten:

- **Äußerer `.vsapp`-ZIP-Container**: Wird über `veroscript-app.json` und `veroscript-app.files.json` validiert, einschließlich exakter Übereinstimmung von `requirements.coreVersion` mit der Ziel-Core-Version und der Abhängigkeits-Lock-Identität. Ein `source`-Einstieg wird unter diesem Ziel-Core kompiliert; ein `compiled-image`-Einstieg (`program/entry.bin`) validiert zusätzlich das eingebettete `VSPK`-Image.
- **Eingebettetes binäres `VSPK`-Paket-Image**: Dauerhaft festgelegtes `VSPK`-Magic (`1.1`), genutzt von `.vslib`-Bibliotheken und kompilierten `.vsapp`-Einstiegs-Images. Ältere inkompatible `.vslib`- und kompilierte `.vsapp`-Artefakte werden vor dem Laden abgewiesen und müssen aus dem Quelltext neu erstellt werden.
- **Verwalteter `.vsbc`-Start-Cache**: Dauerhaft festgelegtes `VSBC`-Magic mit unabhängiger Bytecode-Version (`0.7.1`). Veraltete `.vsbc`-Start-Caches werden automatisch ungültig und aus dem Quelltext neu aufgebaut.
- **Lokaler inkrementeller Festplatten-Cache `VSIC v3`**: Optionaler Compiler-Cache pro Modul (`mod_<sha256_24>.vsic`, `FormatVersion = 3`, geschlüsselt über `VEROSCRIPT_CORE_IMPLEMENTATION_ID` und SHA-256-Payload-Digest; getrennt von der Kompilierungseingabe-Nachweisversion `CompileInputProofVersion = 3`). Ältere `VSIC v1`/`v2`-Shards sowie jede Abweichung, Beschädigung, Warnung oder ein nicht beschreibbares Verzeichnis fallen stillschweigend auf In-Memory-Kompilierung zurück, ohne `VSBC`, `VSPK` oder die C-Interop-ABI `0x102` zu beeinflussen.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-reference/versioning.md) · [de-DE](versioning.md) · [es-ES](../../es-ES/language-reference/versioning.md) · [fr-FR](../../fr-FR/language-reference/versioning.md) · [it-IT](../../it-IT/language-reference/versioning.md) · [ja-JP](../../ja-JP/language-reference/versioning.md) · [ko-KR](../../ko-KR/language-reference/versioning.md) · [pt-BR](../../pt-BR/language-reference/versioning.md) · [ru-RU](../../ru-RU/language-reference/versioning.md) · [zh-CN](../../zh-CN/language-reference/versioning.md) · [zh-TW](../../zh-TW/language-reference/versioning.md)
