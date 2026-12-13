# Technische Dokumentation zu VeroScript C++

Dieses Verzeichnis dokumentiert die C++-Module als quellcodegebundene Entwicklerdokumentation. Es beschreibt Verträge, die durch die öffentlichen Header, CMake-Targets, Tests und generierten Artefakte implementiert werden. Es handelt sich nicht um ein Benutzerhandbuch, und API-Namen, Befehlszeilenoptionen, JSON-Schlüssel, Diagnosen oder Codebeispiele werden hier nicht in übersetzter Form wiedergegeben.

## Modulzuständigkeiten

Die C++-Gruppe umfasst fünf Module:

- `VeroScriptCpp` ist die High-Level-C++-Einbettungs- und Session-Oberfläche über dem Sprachkern.
- `VeroScriptCppAot` gibt ein kompilierfähiges, geprüftes VeroScript-Programm als C++-Quellcode-Bundle aus. Das Bundle behält eine einzelne Übersetzungseinheit bei, damit Template-Instanziierung, interne Bindung und Initialisierungsreihenfolge explizit bleiben.
- `VeroScriptCppFrontend` parst die unterstützte C++17-Teilmenge in den stabilen AST, der von den Quellcode-Tools verwendet wird.
- `VeroScriptCppBindGen` wandelt darstellbare C++-Deklarationen in einen Binding Catalog um. Der Katalog enthält Metadaten; er ist kein nativer Aufruf-Thunk.
- `VeroScriptCppTranspiler` senkt die unterstützte, semantikerhaltende C++17-Teilmenge in VeroScript-Quellcode ab und validiert die generierte Ausgabe mit dem echten Compiler.

Der sprachneutrale Kern ist `VeroScript/`. Die C++-Module dürfen vom Kern abhängen, der Kern jedoch nicht von den C++-Tools. Das Frontend wird gemeinsam von BindGen und Transpiler genutzt; diese Konsumenten wenden nach dem Parsen unterschiedliche Semantikrichtlinien an.

## Semantische Grenze

Die C++-Tools akzeptieren bewusst eine begrenzte Teilmenge, anstatt vorzugeben, ein allgemeiner C++-Compiler zu sein. Nicht unterstützte Besitz-, Linkage-, Zeiger-, Template-, Präprozessor- und Kontrollflusskonstrukte müssen Diagnosen erzeugen. Eine Änderung, die eines dieser Konstrukte stillschweigend annähert, stellt eine ABI- oder Quellcode-Korrektheitsregression dar.

Das Frontend bewahrt qualifizierte Namen, Aliase, Attribute, Deklarationsbereiche, Konstruktoren, Destruktoren, Friend-Deklarationen, Typ-Parameter-Templates sowie Out-of-Class-Definitionen innerhalb derselben Datei, sofern der AST sie darstellen kann. BindGen darf strukturierte Metadaten behalten, die der Transpiler ablehnen muss, wenn VeroScript kein gleichwertiges Quellcodekonstrukt besitzt. Dies sind getrennte Richtlinien und dürfen nicht aus Bequemlichkeit zusammengeführt werden.

## Ausgabe- und Transaktionsregeln

Multi-Input-Tools parsen und führen den gesamten Eingabesatz zusammen, bevor eine Ausgabe ersetzt wird. Kataloge, API-Referenzen, Source Maps und Manifeste müssen atomar als ein einziges logisches Ergebnis ersetzt werden. Doppelte Basisnamen erhalten eine deterministische, pfadabgeleitete Disambiguierung. Ein fehlgeschlagener Parse-, Merge-, Validierungs- oder abschließender VeroScript-Kompilierungsschritt darf keinen unvollständigen Ausgabebaum hinterlassen.

Generierte API-Referenzen sind Dokumentationsartefakte. Sie dürfen niemals als Implementierungsquellen kompiliert werden, und der JSON-Binding-Catalog bleibt die maschinenlesbare Eingabe für Compiler- und IDE-Werkzeuge.

## Nebenläufigkeit und Host-Verträge

Einbettungs- und AOT-Hosts müssen den Callback-Zustand während des gesamten Laufs am Leben halten und Zustände synchronisieren, die von Worker-Threads erreicht werden können. Skript-Globale und statische Klassenfelder sind pro nativem Worker isoliert; `channel<T>` ist die explizite synchronisierte Worker-übergreifende Fähigkeit. Native Callbacks, Interzeptoren, Mutationsbeobachter und erreichbare AOT-Host-Symbole können nebenläufig ausgeführt werden.

## Engine- und Session-Vertrag

`VeroScriptEngine` stellt die zustandslosen Einstiegspunkte `CheckSource`, `CheckFile`, `RunSource` und `RunFile` bereit. Dateiprüfungen und -ausführungen können einen Bytecode-Cache nutzen; Quellcode-Labels, Eingabe-/Ausgabe-/Fehler-Streams, Richtlinien für zirkuläre Importe sowie Richtlinien für projektweiten Zugriff sind explizite Eingaben.

`VeroScriptSession` ist die zustandsbehaftete Oberfläche. Konfiguration, Eingabe-Streams, Native-/Host-Registrierung, Laden, Kompilieren, Committen, Neuladen, Zurücksetzen und ausführungswirksame Änderungen werden abgelehnt, solange ein Lauf aktiv ist. `LoadFile` legt den dateibasierten Reload-Pfad fest; rein quellbasierte Module können nicht über einen Pfad neu geladen werden. `Reload`, `ReloadCompiledModule` und `ReloadPackage` bereiten einen Ersatz vor und validieren ihn, bevor er übernommen wird. Pakettyp und Einstiegspunktform müssen übereinstimmen, und ein Reload-Paket muss außerdem zum geladenen Modultyp passen.

`Run(ERunMode::Eval)` führt die Modulinitialisierung aus, ohne `main` aufzurufen. Aufrufübergreifende globale Variablen bleiben nur bei aktiviertem `SetHotReloadEnabled(true)` erhalten; `Clear()` entfernt den geladenen Zustand, die JIT-Statistiken des letzten Aufrufs sowie wiederverwendbaren Session-JIT-Code. `SetJitPolicy` gilt für nachfolgende Ausführungen. Berechtigte Session-Aufrufe können kompilierten Code über neue VMs hinweg wiederverwenden, während `SetJitCacheLimits` und `GetJitCacheStats` begrenzte vorgehaltene Ressourcen und kumulierte Kompilierungen für die aktuelle Generation/Konfiguration offenlegen. Host-Aufrufe, Instanz-Interzeptoren, Mutations-Callbacks, Feld-/Globalzugriffe, Objekterstellung, Aufbewahrung/Aufruf von Callables, externe Serialisierung und Reflection sind separate Session-Operationen und müssen ihre dokumentierten Leerlauf- und Lebensdauerregeln einhalten.

## Öffentliche C++-AOT- und Tool-Ausgaben

Die AOT-API liefert entweder einen einzelnen generierten `.cpp`-String oder ein `FCppAotSourceBundle` mit relativen Quelldateien und einem Manifest zurück. BindGen liefert einen zusammengeführten Katalog, optionale API-Referenzen und Projektmanifeste zurück. Der Transpiler liefert generierten Quellcode und Source Maps zurück, während der Projektmodus zusätzlich einen Dateieintrag pro Eingabe und ein Manifest ausgibt. Der gemeinsame Ausgabe-Writer arbeitet atomar; Ausgabedateien werden nach einem fehlgeschlagenen Parsen, Zusammenführen, Absenken, Validieren oder bei Pfadkollisionen nicht ersetzt.

Der Frontend-AST erfasst Quellcodebereiche, Deklarationsattribute, Aliase, Templates, C-Linkage, Speicher-/Semantikqualifizierer, Funktionsrümpfe und Out-of-Class-Definitionen. `FTypeMapOptions` steuert explizit rohe Host-Zeiger, Rvalue-Referenzen, bekannte Host-Typen, bekannte Enum-Typen, bekannte Typparameter und bekannte Aliase.

## Detailseiten

- [Architektur der C++-Gruppe](architecture.md)
- [C++-Einbettung und Session](session.md)
- [C++-Frontend, BindGen und Transpiler](frontend-and-tools.md)
- [C++-AOT-Emitter](aot.md)
- [C++-Build- und Testvertrag](build-and-tests.md)

## Ausführungssteuerung und Session-Beobachtbarkeit

`VeroScriptSession` stellt neben dem angeforderten `EExecutionBackend` die Methoden `SetExecutionLimits`, `SetExecutionControl`, `RequestCancel` und `SetCapabilities` bereit. Grenzwerte verwenden Null für unbegrenzte Felder, Abbruch erfolgt kooperativ, und Fähigkeitsbeschränkungen werden über den VM-Pfad durchgesetzt, sodass JIT-Code sie nicht umgehen kann. `SetJitPolicy` und `GetLastJitStats` legen den adaptiven Kompilierungsvertrag offen, ohne Statistiken in einen Versionswert zu verwandeln. Die berechtigte Wiederverwendung bei Aufrufen richtet sich nach der aktuellen Generation und Ausführungskonfiguration.

Die Aufrufoberfläche der Session umfasst Aufrufe freier Funktionen und von Instanzmethoden, Konstruktoraufrufe, Feld-/Globalzugriffe, Aufbewahrung/Aufruf von Callables, Reflection-Aufzählung, externe Serialisierung sowie `CallMethodBypassingInterceptor`. Diese Umgehung betrifft nur den ausgewählten Einstiegspunkt; verschachtelte Aufrufe aus dem Rumpf folgen weiterhin dem Interzeptor-Dispatch. `RequestCancel` darf während eines aktiven Laufs aufgerufen werden, die Synchronisation des Host-Callback-Zustands bleibt jedoch in der Verantwortung des Hosts.

## Maßgebliche Quelle

Die öffentlichen Header unter `Public/`, die Implementierung im jeweiligen `Private*`-Verzeichnisbaum jedes Moduls, die CMake-Datei des Moduls sowie die fokussierten Tests sind die maßgebliche Quelle. Dieses Dokument muss in derselben Änderung aktualisiert werden wie jede Änderung an einem öffentlichen Vertrag, Ausgabeformat, Regeln der unterstützten Teilmenge, Besitzregeln oder Nebenläufigkeitsgarantien. Bezeichner, Pfade, Target-Namen, Diagnosen und Versionswerte werden exakt aus dem Quellcode übernommen und niemals lokalisiert.

## Session-JIT-Wiederverwendung

Berechtigung zur Session-Code-Wiederverwendung, gesteuerte Ausführung, Aufbewahrungsgrenzen und Abrechnung werden in [C++-Session](session.md#session-jit-cache) gepflegt.

## Kontingente für vorgehaltene Bytes

Ein Wert von Null für `MaxNativeBytes` oder `MaxRetainedPayloadBytes` erlaubt keine vorgehaltenen Bytes in der jeweiligen Kategorie; diese Byte-Grenzwerte unterscheiden sich von den unbegrenzten Null-Richtlinienbudgets.

## Abbruch und Auslieferung an den Host

Siehe [C++-Einbettung und Session — Abbruch und Auslieferung an den Host](session.md#session-control-and-streams).

Sessions, die dasselbe `FExecutionControl`-Token teilen, teilen auch dessen Abbruchzustand. Warten Sie den Abschluss früherer Abbruchaufrufe ab, bevor Sie `Reset()` aufrufen und das Token wiederverwenden, damit eine alte Anforderung nicht die nächste Ausführung abbricht, die dieses Token wiederverwendet.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
