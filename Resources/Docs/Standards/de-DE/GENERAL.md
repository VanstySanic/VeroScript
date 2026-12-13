# Allgemeine Codestandards

Geltungsbereich: [Entwicklung und Beiträge zum VeroScript-Projekt](README.md).

Diese Datei dokumentiert ausschließlich Regeln, die für alle Sprachen gemeinsam gelten. Sprachspezifische Details zu Einrückung, geschweiften Klammern, Typlayout und Syntax richten sich nach dem jeweiligen Sprachstandard.

## Struktur und Hierarchie

- Code wird nach Verantwortlichkeiten in Blöcke gegliedert; ein Block drückt genau ein leicht benennbares Konzept aus, etwa geerbte Schnittstellen, innere Typen, öffentliche Methoden, private Hilfsmethoden oder Memberdaten.
- Zwischen Blöcken steht eine einzelne Leerzeile. Verwenden Sie keine aufeinanderfolgenden Leerzeilen, langen Trennlinien oder bedeutungslosen Bereichsüberschriften anstelle einer klaren Struktur.
- Verschachtelte Gültigkeitsbereiche, Namensräume, Typen, Methoden, Bedingungen und Schleifen müssen die tatsächliche Hierarchie widerspiegeln; die Hierarchie darf nicht geopfert werden, um Zeilen einzusparen.
- Ist eine Regel nicht definiert, wählen Sie die nächstliegende bereits konsistente Schreibweise im umgebenden Code, statt innerhalb einer Änderung einen neuen Stil einzuführen.

## Einrückung

- Eigener, manuell gepflegter Quellcode, Tests, Beispiele sowie Build- und Werkzeugskripte verwenden einheitlich einen echten Tabulator pro logischer Ebene bei einer Standard-Anzeigebreite von vier Spalten; reine Leerzeichen ersetzen keine Ebeneneinrückung.
- Tabulatoren drücken logische Ebenen aus; ist bei Folgezeilen eine Spaltenausrichtung erforderlich, dürfen an syntaktisch zulässigen Stellen Ausrichtungsleerzeichen verwendet werden, ohne beides als Ebeneneinrückung von Codeblöcken zu vermischen.
- Syntaktische Anforderungen einer Sprache oder eines Dateiformats haben Vorrang. [Die Ebeneneinrückung in YAML muss Leerzeichen verwenden](https://yaml.org/spec/1.2.2/#61-indentation-spaces) und bildet eine ausdrückliche Ausnahme von dieser Regel; zu den Parser-Regeln von Python siehe [PYTHON.md](PYTHON.md).
- Die Dokumentstruktur von Markdown bleibt erhalten; innerhalb von Codeblöcken gilt die Einrückung der jeweiligen Sprache. Zeichenketten, Testeingaben, Originaltexte Dritter und generierte Ausgaben werden nicht mechanisch umgewandelt; das Format generierten Quellcodes wird bei Bedarf über die zugehörige Vorlage angepasst.

## Dateizeilenumbrüche

- Eigene Textdateien dieses Repositorys verwenden einheitlich LF (`\n`), einschließlich Quellcode, Testcode, Beispielen, Dokumentation, Konfiguration sowie Build- und Werkzeugskripten; unter Windows, Linux und macOS gelten beim Auschecken und Bearbeiten dieselben Regeln. Die Tabulator-Einrückungsregel bleibt unverändert.
- `.editorconfig` und `.gitattributes` müssen übereinstimmen; Generierungswerkzeuge, die Dateien dieses Repositorys pflegen, müssen explizit LF verwenden. Es werden nur tatsächliche Zeilenenden konvertiert, Kodierung und BOM bleiben erhalten; insbesondere bleibt das für Windows PowerShell 5.1 erforderliche UTF-8-BOM erhalten. `\r\n`-Escapes in Zeichenketten, Protokolltrennzeichen, Benutzereingaben oder Literaldaten werden nicht umgeschrieben, und die Sprach- und Werkzeugunterstützung für CRLF-Eingaben wird nicht eingeschränkt.
- Originaltexte Dritter, extern importierte Lizenz-/Build-Werkzeugdateien, binäre Ressourcen und bytesensitive Fixtures unterliegen keiner mechanischen Konvertierung und behalten ihren Inhalt sowie ihre eigene oder bestehende Git-Zeilenumbruchrichtlinie; selbst verfasste Lizenznavigation und -hinweise verwenden weiterhin LF. Gewöhnlicher Testcode wird nicht allein deshalb übersprungen, weil der Verzeichnisname `Tests` enthält.
- Windows-Startskripte `.bat` und `.cmd` verwenden CRLF. Andere mehrzeilige Literale oder Fixtures, die von physischen Zeilenumbrüchen abhängen, müssen ihre bestehenden Bytes pfadbezogen beibehalten und eine begründete Ausnahme in Git- und Editor-Konfiguration deklarieren; sobald nachweislich keine Abhängigkeit mehr besteht, ist die Ausnahme zu entfernen. Testeingaben, Ausgaben oder Laufzeitverhalten dürfen nicht geändert werden, um die LF-Regel zu erfüllen.

## Benennung

- Namen müssen Verantwortung, Zustand oder Wert des Objekts klar ausdrücken; Übergangsnamen wie `New`, `Old`, `Temp`, `Final` oder `v2` werden nicht verwendet.
- Dasselbe Konzept darf innerhalb desselben Moduls nur einen stabilen Namen haben; Protokollnamen über Sprachgrenzen hinweg behalten ihre ursprüngliche Vertragsschreibweise.
- Boolesche Namen sollen positive Semantik ausdrücken, sodass Bedingungen direkt lesbar sind.
- Neue Abkürzungen müssen im lokalen Kontext leicht verständlich sein; Groß-/Kleinschreibung und Schreibweise bestehender öffentlicher Abkürzungen bleiben konsistent.

## Kommentare

- Alle Kommentare in eigenem, manuell gepflegtem Quellcode müssen auf Englisch verfasst sein, einschließlich einzeiliger Kommentare, Blockkommentare, Dokumentationskommentare und Bereichskommentare. Externe Protokolloriginale, Drittanbieterlizenzen oder automatisch generierte Inhalte werden nicht nach dieser Regel übersetzt.
- Kommentare erklären das **Warum**, Invarianten, Grenzen, Eigentümerschaft, Threading-Anforderungen, Kompatibilität oder nicht offensichtliche Entscheidungen; sie übersetzen nicht Zeile für Zeile offensichtlichen Code.
- Typen, Membermethoden und Membervariablen erhalten bei Bedarf notwendige Kommentare. Öffentliche Schnittstellen, komplexe Zustände, Ressourceneigentum und fehleranfällige Schnittstellen haben Vorrang; einfache Member, deren Name bereits alles aussagt, erhalten keine redundanten Kommentare.
- Einzeilige Hinweise verwenden die sprachübliche Zeilenkommentarsyntax (z. B. `//` in C-ähnlichen Sprachen, `#` in Python). Zusammenhängende Erläuterungen, Parameter-/Rückgabesemantik oder formatierte Dokumentation verwenden die sprachüblichen Dokumentationskommentare.
- Mehrzeilige Blockkommentare werden nur für Erläuterungen, Lizenzen oder eingebettete Texte verwendet, die tatsächlich als Ganzes gelesen werden sollen; sie dürfen keinen gewöhnlichen Code umschließen.
- Kommentare bleiben unmittelbar bei dem beschriebenen Code; bei Codeänderungen sind veraltete Kommentare synchron anzupassen oder zu entfernen.

## Urheberrechtshinweis im Dateikopf

Die folgenden Vorlagen gelten ausschließlich für Code dieses Projekts mit entsprechender Rechteinhaberschaft; maßgeblich für den konkreten Rechteinhaber ist die Datei `LICENSE` im Stammverzeichnis. Externe Projekte müssen ihren eigenen Hinweis entsprechend dem tatsächlichen Rechteinhaber formulieren. Beim Kopieren oder Weiterverbreiten von Code dieses Projekts bleiben bestehende Urheberrechts- und Lizenztexte gemäß der anwendbaren Lizenz erhalten.

- Eigener, manuell gepflegter und unter der MIT-Lizenz stehender Quellcode, Tests, Beispiele sowie Build- und Werkzeugskripte verwenden einheitlich die folgende zweizeilige SPDX-Angabe. Neue Dateien müssen sie enthalten; ältere eigene Hinweise werden bei einheitlicher Migration oder zugehörigen Änderungen durch das neue Format ersetzt.
- Ersetzen Sie vor der Verwendung `<copyright-holder>` durch die exakte Schreibweise des Rechteinhabers aus der Datei `LICENSE` im Stammverzeichnis; im Dateikopf stehen weder Jahreszahlen noch URLs. Die Reihenfolge der beiden Zeilen ist fest; Feldnamen, Rechteinhaber und Lizenzkennung werden nicht übersetzt.
- C-ähnliche Sprachen, C#, VeroScript, TypeScript/JavaScript, Java und Kotlin verwenden `//`:

```cpp
// SPDX-FileCopyrightText: <copyright-holder>
// SPDX-License-Identifier: MIT
```

- Python, CMake, PowerShell und Shell-Skripte verwenden `#`:

```python
# SPDX-FileCopyrightText: <copyright-holder>
# SPDX-License-Identifier: MIT
```

- XML-, XAML- und Avalonia-`.axaml`-Quellcode verwenden zwei XML-Kommentarzeilen:

```xml
<!-- SPDX-FileCopyrightText: <copyright-holder> -->
<!-- SPDX-License-Identifier: MIT -->
```

- Die Angabe steht vor der ersten normalen Quellcodezeile, gefolgt von einer Leerzeile. Positionsgebundene Direktiven wie Shebang, Kodierungsangabe, PowerShell `#requires` oder XML-Deklaration bleiben davor, unmittelbar gefolgt von diesen beiden Zeilen.
- Generierter Quellcode und Typdeklarationen geben die Angabe bei Bedarf über ihre jeweilige Vorlage aus; generierte Ergebnisse werden nicht manuell bearbeitet, um das Dateikopfformat zu erfüllen.
- Code von Drittanbietern oder extern eingebundener Code behält seine ursprünglichen Urheberrechts- und Lizenzhinweise und wird nicht einheitlich durch den Projektnamen oder die MIT-Kennung ersetzt.
- Für Markdown-Dokumente, JSON-/YAML-Konfigurationen, Bilder und andere Ressourcen ist kein dateiweiser Code-Dateikopf erforderlich.
- Die zweizeilige SPDX-Angabe ersetzt nicht den vollständigen Lizenztext. Die Datei `LICENSE` im Stammverzeichnis bewahrt die Urheberrechtsjahre, den vollständigen MIT-Text und den ursprünglichen Rechteinhaber; Distributionen behalten den vollständigen Urheberrechts- und Lizenzhinweis gemäß Lizenz bei.

## Zeilenumbrüche und Lesbarkeit

- Zeilenumbrüche dienen der semantischen Hierarchie, der Parametergruppierung und der Leserichtung, nicht einem mechanischen Auffüllen der Zeilenbreite.
- Sind Parameter, Template-Parameter, Initialisierer oder Bedingungen zu lang, werden sie nach logischen Einheiten umgebrochen, sodass Folgezeilen klar zum selben Ausdruck gehören.
- Nach jeder öffnenden oder vor jeder schließenden geschweiften Klammer ist keine Leerzeile vorgeschrieben; ob eine Leerzeile steht, hängt vom ersten bzw. letzten logischen Block ab.
- Eine Zeile trägt nur eine Hauptabsicht. Ob einfache Guard-Clauses, leere Funktionen oder sprachübliche Kurzformen als Ausnahme zulässig sind, bestimmt ausdrücklich der jeweilige Sprachstandard; ohne Regelung werden keine Kurzformen verwendet.
- Soweit die Sprache die jeweilige Syntax unterstützt, müssen `else`, `else if` (in PowerShell `elseif`), `catch`, `finally` sowie das abschließende `while` von `do…while` in einer neuen Zeile beginnen und an der schließenden geschweiften Klammer des vorherigen Blocks ausgerichtet sein; einzeilige Formen wie `} else` sind unzulässig.
  Besitzt die Klausel einen Blockrumpf, steht auch dessen öffnende geschweifte Klammer in einer eigenen Zeile auf Höhe der Klausel; Anweisungen im Block und die schließende geschweifte Klammer stehen jeweils in eigenen Zeilen.
  Zeichenketten, Testeingaben oder Originaltexte Dritter dürfen nicht mechanisch umgeschrieben werden; Zeilenumbrüche in Makros müssen die Fortsetzungssemantik bewahren.

- Formatierer, Codegenerierungsvorlagen für ausgegebenen Quellcode und aktuelle Dokumentationsbeispiele müssen ebenfalls dieser Klauselanordnung folgen; Testeingaben behalten ihren ursprünglichen Abdeckungszweck.

```cpp
if (bPrimary)
{
	HandlePrimary();
}
else
{
	HandleFallback();
}
```

## Änderungsgrundsätze

- Ändern Sie nur das für die aktuelle Aufgabe Erforderliche; löschen, überschreiben oder ordnen Sie keine unabhängigen Benutzeränderungen um.
- Ändern sich Verhalten, öffentliche Schnittstellen, Serialisierungsformate oder sprachübergreifende Grenzen, müssen Deklarationen, Implementierungen, Aufrufer und Tests synchron gepflegt werden.
- Ablehnungs-, Wiederherstellungs- oder Rückfallfälle müssen für Aufrufer beobachtbar sein; Fehlschläge dürfen nicht als Erfolg getarnt werden.
- Externe Eingaben, Dateipfade, Prozessargumente und Ressourcenlebenszyklen müssen an ihrer zuständigen Grenze geprüft und bereinigt werden.

## Editoren und eingebettete Plattformen

Core verwaltet Sprachsemantik, Ausführungsdienste sowie gemeinsame VM-/JIT-Verträge. Die Bytecode-Interpretationsschleife gehört zu `Modules/Execution/VeroScriptBytecodeVm`; konkrete JIT-Kompilierung, IR, native Codeerzeugung und Abhängigkeiten von Drittanbieter-Backends gehören zu `Modules/Execution`. Backends nutzen öffentliche Verträge und bewahren die Moduleigentümerschaft während der Lebensdauer von Instanzen, Worker-Threads und beibehaltenem Code. Dynamische Auswahl prüft zuerst die ABI, bevor die Factory aufgerufen wird; bei Fehlschlag bleibt das vorherige Backend erhalten, und während der Ausführung darf weder das Backend gewechselt noch dessen Konfiguration geändert werden.

Editor-Clients verwalten Einstellungen und Protokolldarstellung. Mobile-/Android-/iOS-Adapter verwenden die öffentliche C-ABI, stellen Ressourcen explizit bereit und protokollieren tatsächliche Plattformabnahmen. Eigentümerschaft des Erstellerthreads, Callback-Lebensdauer sowie Abbruch-/Reset-Verträge sind einzuhalten; Kontingente dürfen nicht als vollständige Sandbox dargestellt werden. Benennung und Struktur in Kotlin/Java folgen den Modulkonventionen, Einrückung den einheitlichen Regeln dieser Datei; Objective-C/Objective-C++ folgen den Eigentumskonventionen der Plattform und den Regeln nativer Grenzen. Protokollbezeichner bleiben stabil.

User richtet sich an Aufgaben, beobachtbares Verhalten und Nutzung öffentlicher APIs; Developer richtet sich an Quellarchitektur, Builds, Test-Gates und Veröffentlichung; historische Versionen und Umgebungs-Abnahmeprotokolle verbleiben in der Versionskontrolle oder in ignorierten Nachweisen und gehören nicht zur veröffentlichten Dokumentation. Schnittstellenänderungen werden in der aktuellen Dokumentation aller registrierten Sprachen synchronisiert; UI-Validierungen und Diagnosen werden über die zugehörigen Kataloge unter Beibehaltung von IDs, Optionsschlüsseln und Platzhaltern übersetzt. Prüfen Sie Quell-Links sowie All-/User-Veröffentlichungen; übersprungene Plattform- oder IDE-Tests stützen keine Release-Freigabe.
