# Test- und Erweiterungsregeln für Tooling

Diese Seite dokumentiert die Kompatibilitätsregeln für die Erweiterung der Tooling-Schicht.

## Feature- und Protokollabdeckung

Jedes öffentliche Feature benötigt einen Test auf Ergebnisebene. Ein Feature, das eine LSP- oder DAP-Grenze überschreitet, benötigt zusätzlich Serialisierungs- und Transportabdeckung. Die aktuelle LSP-Testfläche umfasst Framing, JSON-RPC-Korrelation, fehlerhafte Eingaben, Initialisierung, Lebenszyklusbenachrichtigungen, inkrementelle Synchronisation, Dokumentversionen, Abbruch, Diagnosen, Konfiguration, Vervollständigung, generierte Override- und Schnittstellenmitglieds-Implementierungen, Hover, Navigation, Symbole, semantische Tokens, Signaturhilfe, Referenzen, Hervorhebungen, Umbenennung, Formatierung, Workspace-Symbole, Shutdown, Exit sowie Fehler bei nicht unterstützten Methoden. Die Vervollständigungsabdeckung umfasst die Rangfolge nach Textübereinstimmung, `sortText` und die konservative `preselect`-Regel. Die Abdeckung semantischer Tokens umfasst Lexer-Fallback-Spannen, Wiederherstellung bei unvollständigen Puffern, primitive Typwörter als `keyword` sowie Container-Typwörter als `type`. Vervollständigungstests decken außerdem das Gruppieren von Überladungen nach sichtbarem Namen und das Erzeugen kompilierbarer Methodengerüste ab. Tests für eingebaute Typen decken zudem lokalisierten Hover-Text, fehlende Quelldefinition und die Ablehnung von Umbenennung ab.

Die Abdeckung qualifizierter Vervollständigung muss außerdem nachweisen, dass die Blattfelder `Label` und `InsertText` den Einfügevertrag bilden, `LabelDescription` als `labelDetails.description` serialisiert wird und optionales `$valencePresentation` korrekte UTF-16-Anzeigespannen besitzt, ohne Filterung oder Sortierung zu verändern.

Die Abdeckung von Namensraumsegmenten muss separat verifizieren, dass Vervollständigung an Ausdrucks-/Anweisungsstellen `::` nur dann anhängt, wenn auf den Ersetzungsbereich noch kein Trennzeichen folgt, und dass `using namespace`-Ziele nur den Blattnamen einfügen.

Workspace-Tests decken Overlays, Analyse importierter Dateien, Importpfade, Defines und vordefinierte Makros, zirkuläre Importe, projektweiten Zugriff, geordnete Binding-Kataloge, doppelte Katalogdefinitionen, Katalog-Neuladen und das Löschen veralteter Diagnosen ab. Lokalisierungstests verifizieren Schlüssel- und Platzhalterparität der Kataloge, Fallback-Verhalten, stabile Diagnosekennungen, lokalisierte Anzeigetexte eingebauter Typen sowie die Bewahrung nicht übersetzbarer Protokoll- und Sprachbezeichner. Die Lokalisierungsabdeckung prüft außerdem generierte Vervollständigungsbeschreibungen und `refactor.rewrite`-Titel samt ihrer Signaturplatzhalter.

Tests müssen verfügbare Katalogverzeichnisse zur Laufzeit ermitteln. Sie dürfen keine feste Anzahl an Locales voraussetzen.

## Erweiterungsgrenze

Fügen Sie Sprachsemantik zuerst im Core hinzu. Tooling darf ausschließlich öffentliche Quell-, AST-, Diagnose-, Modulmetadaten- und Debugger-APIs verwenden. Eine Tooling-Abfrage darf diese Grenze nicht umgehen, um privaten Compiler- oder VM-Zustand zu inspizieren.

Aktualisieren Sie für ein neues Feature diese Verträge gemeinsam:

1. öffentliche Ergebnis- und Optionstypen einschließlich Quell-, Bereichs-, Versions- und Fehlersemantik;
2. den direkten Dienst und sein Workspace-Verhalten;
3. Protokollserialisierung und Fähigkeitsankündigung erst dann, wenn das Verhalten sicher und vollständig ist;
4. Lokalisierung ausschließlich für echte benutzersichtbare Prosa; sowie
5. gezielte Feature-, Lokalisierungs- und Transporttests.

Die angekündigte LSP-Fähigkeitsfläche muss den tatsächlich sicheren Handlern entsprechen. Nicht unterstützte Operationen dürfen nicht als verfügbar beschrieben werden, und ein Handler darf keine Bearbeitung oder Position erfinden. Der aktuelle Server kündigt Completion Resolve, Typdefinition, Implementierung, Auswahlbereiche, Dokumentlinks, vollständige und Delta-Semantik-Tokens sowie Dokument-, Bereichs- und On-Type-Formatierung an. Seine angekündigten Code-Action-Arten sind `source.formatDocument`, `source.organizeImports` und `refactor.rewrite`; `organizeImports` erscheint, wenn exakt doppelte Importe sicher entfernt werden können, während Rewrite-Aktionen geeignete geerbte oder Schnittstellenmethoden-Implementierungen an einer leeren Cursorposition in einem Typrumpf generieren. Bereichsformatierung erweitert eine Auswahl auf vollständige physische Zeilen und liefert den tatsächlichen Ersetzungsbereich zurück.

## Fehler- und Wiederherstellungsverhalten

Fehlerhafte Dokumente, unvollständige Eingaben, ungültige Anfragen, Abbruch, doppelte Katalogdefinitionen, nicht unterstützte Locales und veralteter Workspace-Zustand sind erwartete Zustände. Die Wiederherstellung soll den Host reaktionsfähig halten, ohne Deklarationen, Bereiche, Diagnosen oder Bearbeitungen zu erfinden.

Ein leeres Feature-Ergebnis unterscheidet sich von einem Protokoll- oder Transportfehler. Eine Sprachdiagnose unterscheidet sich von einem Framing-Fehler oder einer ungültigen JSON-RPC-Anfrage. Bewahren Sie diese Unterscheidungen über direkten Dienst, Adapter und Host hinweg.

Ist eine Dokumentversion nicht neuer als die verfolgte Version, wird die Änderung ignoriert. Wird ein Dokument fehlerfrei, wird eine leere Diagnoseliste veröffentlicht. Verschwindet eine importierte Datei aus einem neuen Analyseergebnis, werden ihre früheren Diagnosen gelöscht. Dies sind Korrektheitsanforderungen.

## Prüfcheckliste

Bestätigen Sie vor der Veröffentlichung einer Tooling-Änderung:

- öffentliche Header und Implementierungen stimmen in Ergebnis- und Optionsformen überein;
- alle Quellbereiche und Bearbeitungen verwenden die gemeinsamen Koordinatenverträge;
- Dokumentidentität, Overlay-Lebensdauer und Versionsprüfungen bleiben erhalten;
- Diagnosen importierter Dateien und Bereinigung veralteter Ergebnisse sind abgedeckt;
- jede angekündigte Fähigkeit hat einen echten Handler und einen Test;
- lokalisierte Meldungen sind abgedeckt und behalten unveränderte Platzhalter;
- Vervollständigungsrang und LSP `sortText` stimmen überein, während `preselect` niemals bei Gleichstand oder schwachen Treffern erzwungen wird;
- Hover-Texte eingebauter Typen besitzen Katalogschlüssel in jeder Locale, während Typkennung, fehlende Definition und Umbenennungsablehnung invariant bleiben;
- Semantik-Token-Legenden und Lexer-Wiederherstellungsspannen sind dokumentiert und getestet;
- Protokoll-Tokens, Bezeichner, Pfade und Quellfragmente bleiben exakt; und
- die entsprechenden benutzerseitigen Tooling- und LSP-Seiten beschreiben den Vertrag.

## Debug- und DAP-Abdeckung

Debug-Tests müssen das Laden von Quelltext und Dateien, Overlays, bedingte Haltepunkte, Einstiegs- und Schritt-Stoppgründe, Standard- gegenüber Fehlerausgabe sowie die Unabhängigkeit des Erfolgs vom Skript-Exit-Code abdecken. Sie müssen außerdem lokale Variablen, Kindwerte, Ausdrucksauswertung, Änderungen an lokalen Variablen/Kindwerten, Aufruftiefenlimits, JIT-Richtlinien-Snapshots und die Regel abdecken, dass das Anhängen eines Debuggers `Vm` auswählt.

Haltepunkttests müssen mehrzeilige Deklarations-/Initialisierungs-Haltepunkte, Präprozessor-Zeilenzuordnungen, inaktive und außerhalb des Bereichs liegende Fehler, Importe mit gleichem Basisnamen sowie null Instruktionsbudgetkosten für Compiler-Haltemarken abdecken.

DAP-Adapter-Tests müssen den Lebenszyklus aus `initialize`, `launch`/`attach`, `setBreakpoints`, `configurationDone`, `stopped`, `output`, `exited`, `terminated` und `disconnect` prüfen. Anfragemethoden, die nur aus einem Stopped-Callback heraus zulässig sind, müssen aus diesem Callback heraus getestet werden. Während eines lokalen Laufs setzt ein Disconnect die Ausführung fort, falls sie angehalten ist. Nach Abschluss des Laufs leert `ConfigurationDone` die Session vor der Rückkehr. Live-Binding-Zeiger und serialisierte Katalogdaten erfordern separate In-Process- und Out-of-Process-Tests. Sie müssen außerdem ausstehende Vorab-Haltepunkte, stabile DAP-IDs, verschobene verifizierte Zeilen, lokalisierte nicht verifizierte Meldungen sowie `breakpoint`-Ereignisse nach dem Laden mit `reason: "changed"` abdecken.

Neue Protokolladapter sollten `VeroScriptDebugSession` und `VeroScriptDapAdapter` verwenden, statt Kompilierung, VM-Inspektion, Haltepunktauflösung oder Wertlebensdauerlogik zu duplizieren. Transporttests müssen JSON und Framing separat verifizieren und dürfen den prozessinternen DAP-förmigen Vertrag nicht verändern. Die TCP-Abdeckung prüft zusätzlich IPv4-Bindung, `Port == 0` und `OnListening`, sequenzielles `MaxSessions`, saubere Terminierungsabbildung und Client-Trennungsverhalten. Die DAP-Anfrageabdeckung umfasst Initialize-Metadaten, Locale-Auswahl, Skriptargumente, Standardbibliotheks-Wurzeln, Arbeitsverzeichnis, bereichsgebundene Umgebung, initiale Eingabe und Validierung von Sammlungslimits.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/testing-and-extension.md) · [de-DE](testing-and-extension.md) · [es-ES](../es-ES/testing-and-extension.md) · [fr-FR](../fr-FR/testing-and-extension.md) · [it-IT](../it-IT/testing-and-extension.md) · [ja-JP](../ja-JP/testing-and-extension.md) · [ko-KR](../ko-KR/testing-and-extension.md) · [pt-BR](../pt-BR/testing-and-extension.md) · [ru-RU](../ru-RU/testing-and-extension.md) · [zh-CN](../zh-CN/testing-and-extension.md) · [zh-TW](../zh-TW/testing-and-extension.md)
