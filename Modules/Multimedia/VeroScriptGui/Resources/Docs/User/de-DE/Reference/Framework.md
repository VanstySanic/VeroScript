# GUI-Framework-Verträge

## Funktionsumfang

Das Framework umfasst native und Skript-Widget-Bäume, Deklarations-Geltungsbereiche, Schema-Generierung, ML/CSS-Kompilierung, typisierte Factories, Bindings/Ereignisse, `Context`/`Application`, Themes, grundlegende Präsentationsanimationen, i18n-Frame-Snapshots sowie Offline-Anwendungs-Baking. Basis-, Sammlungs- und Navigations-Steuerelemente werden bereitgestellt, einschließlich modaler Dialoge. Optionale Editor-Begleiter sind separat dokumentiert.

Diese Referenz folgt dem aktuellen Gui-Quellcode. Wählen Sie bei Verwendung eines installierten SDK Provider aus, die zum GUI-Vertrag und Build dieses SDK passen.

## Skriptkompilierung

Registrieren Sie native GUI-Bindings und konfigurieren Sie die Engine vor der Kompilierung. Das Framework wird implizit importiert. Natives `VeroScript::Gui` und Skript-`VS::Gui` sind getrennte APIs.

Eine GUI-fähige CLI konfiguriert Skript-Framework-Abhängigkeiten automatisch, wenn reguläre Kompilierung oder `--check` GUI-Funktionen benötigt. Bestehende GUI-Programme erfordern keinen zusätzlichen Schalter. Explizite `gui-*`-Aufgaben und natives `ConfigureGuiScriptEngine` behalten ihren impliziten Framework-Import bei.

Eine Variable, ein Feld oder ein Parameter namens `Gui` allein importiert das Framework nicht. Namensraumverweise, GUI-Annotationen, Makros und nicht inspizierbare Importe behalten ihr erforderliches oder konservatives Importverhalten bei.

```cpp
@GuiWidget(Mark="frame")
export class Frame : public VS::Gui::Widget
{
public:
	Frame()
	{
		part = VS::Gui::Widget::Create();
		AddInternalChild(part);
	}
	@GuiMethod(Mark="advance")
	void Advance()
	{
		SetAmount(GetAmount() + 1);
	}
private:
	void OnAmountChanged()
	{
		part.SetGap(GetAmount());
	}

	@GuiProperty(Style, Mark="amount")
	std::attribute<double> Amount = std::attribute<double>(2);
	VS::Gui::Widget part;
};

void main()
{
	Frame frame = Frame::Create().Amount(4)[{
		VS::Gui::Widget::Create().Id("content")
	}];
}
```

GUI registriert Annotationsnamen für ASCII-Groß-/Kleinschreibungs-unabhängigen Abgleich; sein Kompilierungsprozessor erkennt auch Parameternamen ohne ASCII-Groß-/Kleinschreibungsunterscheidung. Core-Annotationsnamen unterscheiden standardmäßig zwischen Groß- und Kleinschreibung. Die Reflexion über `find_arguments(name)` gleicht weiterhin die gespeicherte Parameterschreibweise exakt ab, auch bei GUI-Annotationen. Mark-/Id-Werte, ML-Tags/-Attribute und CSS-Bezeichner unterscheiden weiterhin zwischen Groß- und Kleinschreibung. Ursprüngliche Deklarationsnamen und optionale Mark-Werte funktionieren beide. ML verwendet kleingeschriebenes `id` und `class`.

Builder halten unabhängige Konfigurationen und erstellen Snapshots von Kind-Arrays. Die Konvertierung erzeugt ein frisches Widget, wendet dessen Template an, danach die Aufruferkonfiguration und anschließend die initiale Synchronisierung. Konstruktoren dürfen interne Kinder anlegen. Getter-Auswertung und Änderungs-Hooks werden verzögert, bis die Konfiguration abgeschlossen ist. Externer Inhalt ersetzt nur externe Kinder.

Jeder deklarierende Widget-Typ besitzt seinen eigenen internen Namensbereich. `elements.Find` / `Require` lösen innerhalb dieses Bereichs auf. Bestehende verschachtelte Komponentenbereiche bleiben privat. Gewöhnliche Seiten besitzen einen separaten internen Skriptzustand und geben den tatsächlichen Wurzeltyp des Tags zurück. `elements.Find("part")` gibt `nullptr` zurück, wenn kein Widget gefunden wird; `elements.Require("part")` sichert zu, dass die Suche erfolgreich ist.

`AddInternalChildren(values)` fügt private Komponentenkinder als einen Batch in Eingabereihenfolge hinzu. Verwenden Sie es, wenn eine Komponente mehrere interne Widgets anlegt. `AddInternalChild` hängt ein Kind an und `PrependInternalChild` setzt eines vor die anderen internen Kinder. Das Ersetzen von erstelltem Inhalt mit `SetChildren` bewahrt die internen Kinder. Führen Sie strukturelle Änderungen außerhalb von Eigenschafts-Gettern durch.

## Kompiliertes ML und CSS

`page.vswml` kann den oben gezeigten Typ `Frame` importieren:

```xml
<Widget Layout="Vertical">
    <import src="frame.vs" />
    <style src="page.vswcss" />
    <script><![CDATA[
    public:
        double Counter = 3;
        @GuiMethod(Mark="read-amount")
        double ReadAmount() const { return Counter; }
        @GuiMethod void Increment() { Counter++; }
    ]]></script>
    <frame id="card" class="card"
           bind:amount="read-amount"
           on:pointer-down="Increment">
        <Widget id="extra" Height="20px" />
    </frame>
</Widget>
```

`page.vswcss`:

```css
:root { padding: 12px; gap: 8px; }
.card { amount: 5; }
.card:hover { background-color: #335577; }
```

Das Binding hat Vorrang vor dem `amount`-Wert des Stils. Kindelemente bleiben normaler Inhalt. Das Ereignis ändert den Seitenzustand; ein späteres GUI-Update wertet das Binding neu aus. `bind:` und `on:` sind integrierte Präfixe ohne `xmlns`-Deklarationen. Einfache Eigenschaften akzeptieren nur feste Literale; Attribut-Eigenschaften akzeptieren zusätzlich benannte Getter oder `{ expression }`-Bindings.

Benannte Handler verwenden `GuiMethod`; benutzerdefinierte Delegatenereignisse verwenden `GuiEvent`. Native geroutete Handler akzeptieren keine Argumente, `Event`, einen kompatiblen Sender oder Sender plus `Event`. Benutzerdefinierte Ereignisse bewahren ihre deklarierten Rückgabe- und Parametertypen. Inline-Ereignisblöcke verwenden `{ statements }`; nicht erkannte Attribute und nicht unterstütztes CSS werden diagnostiziert.

## Eigenschaften, Updates und Lebenszyklus

Quellen sind Typ-Standards, Stile, lokale Werte/Bindings sowie eine unabhängige Animationspräsentation. `SetX` ersetzt ein lokales Binding; `ClearX` entfernt die lokale Konfiguration und legt den aktuellen Stil/Standard frei. Ein optionaler Getter ohne Wert fällt durch; Ausnahmen lassen das Update fehlschlagen.

Getter werden in sicheren Synchronisierungsrunden ausgewertet und nach Runde/Revision zwischengespeichert. Außerhalb dieser Runden geben gebundene Eigenschaften den zuletzt übernommenen Wert zurück. Rekursion auf dieselbe Eigenschaft und Mutation aus einem Getter heraus schlagen fehl. Benutzerdefinierte Änderungs-Hooks übernehmen ihren Cache erst nach erfolgreichem Abschluss.

Die Initialisierung läuft für Kinder vor Eltern und wird einmal pro Instanz abgeschlossen; das Mounten läuft für Eltern vor Kindern; das Unmounten läuft für Kinder vor Eltern. Zustandsänderungen aus Mounted-Hooks werden vor dem Layout synchronisiert; Änderungen aus Layout-Hooks beim nächsten `Update`. Fehlgeschlagene und nicht zugestellte Layout-Benachrichtigungen bleiben für ein späteres Update ausstehend; erfolgreiche Benachrichtigungen werden ohne weitere Layout-Änderung nicht wiederholt. Layout-Callbacks können die vollständige aktuelle Geometrie lesen, während Eingabe und Rendering ein erfolgreiches Update voraussetzen.

`Context.Update` erwartet monoton steigende verstrichene Sekunden. `Post` ist threadsicher; akzeptierte Callbacks und ihre Bereinigung laufen auf dem Besitzer-Thread in stabilen Batches. Arbeit, die aus bereits geposteter Arbeit heraus gepostet wird, läuft bei einem späteren Update. Strukturelle Änderungen während Auswertung/Lebenszyklus müssen gepostet werden.

`Close` lehnt neue Operationen ab, auch wenn die Backend-Bereinigung einen erneuten Versuch benötigt. Endgültige Referenzen, die auf einem anderen Thread freigegeben werden, werden zurückgestellt; rufen Sie vor dem Herunterfahren des Hosts die Bereinigung von `Context`/`Application`/Adapter auf dem Erstellungs-Thread auf.

`Application` wandelt Ausnahmen bei der Provider-Bereinigung in Fehler um und behält unvollendete Ressourcen sowie sein Event-Pump-Lease bei. Ein explizites `Close` kann erneut versucht werden; fehlgeschlagene Bereinigung bei endgültiger Freigabe wird über `CollectRetired` auf dem Besitzer-Thread erneut versucht.

## Themes, Animation und Lokalisierung

`Context.SetTheme` akzeptiert typisiertes CSS; `ClearTheme` entfernt es. Themes sind die unterste Stilebene innerhalb jedes Deklarations-Geltungsbereichs, einschließlich Bereichen ohne lokale Stylesheets. Lokale Stile und Setter-Werte behalten Vorrang. Ungültige Stilkandidaten veröffentlichen keine unvollständige Stilrunde.

Natives `Animate`/`StopAnimation`/`GetPresentation` und Skript-`AnimateX`/`StopXAnimation`/`GetPresentedX` unterstützen `Width`, `Height`, `Padding`, `Gap`, `Opacity` und `Background`. Längen-Endpunkte müssen dieselbe Nicht-`auto`-Einheit teilen. `AnimationOptions` bietet `Duration`, `Delay`, `MaxStep`, `Easing` und `HoldEnd`. Die Zeit beginnt beim nächsten Sample; abgehängte Widgets pausieren. Nach Abschluss wird die aktuelle Basis sichtbar, sofern `HoldEnd` nicht gesetzt ist. `GetX` gibt weiterhin die Basiseigenschaft zurück.

`Context.SetLocalization` hängt einen Core-i18n-Kontext an. `GetLocalizationSnapshot` gibt die unveränderliche Sicht zurück, die einmal zu Beginn des GUI-Frames erfasst wurde. Sprach-/Provider-Änderungen werden im nächsten Frame sichtbar. Core-Textbeschreibungen und typisierte Argumente bleiben erhalten; Gui parst keine ICU-Syntax und behandelt Zeichenketten nicht als Lokalisierungsschlüssel.

## Factories und Ressourcen

Importieren Sie eine ML-Ressource, bevor Sie deren Factory laden:

```cpp
import "page.vswml";
using namespace VS::Gui;

void main()
{
	auto factory = VS::Gui::LoadFactory<VS::Gui::Widget>("page.vswml");
	VS::Gui::Widget page = factory.Create();
}
```

`LoadFactory` validiert den angeforderten Wurzeltyp vor der Konstruktion. Eine Seite hat keinen Kontext, einen automatischen externen Kontext oder einen erforderlichen bereitgestellten Kontext. Diese Modi lassen sich nicht kombinieren. Komponenten verwenden sich selbst als Kontext. Bereitgestellte Kontexte werden derzeit nach ihrem exakten statischen Typ geboxt; wandeln Sie ein abgeleitetes Objekt vor der Übergabe in den deklarierten Basistyp um (Upcast).

Ein Host kann erforderliche Geschäftskontexte und Wert-Codecs in `FGuiCompilationConfiguration` deklarieren. Literal-/Stil-Parser sind gewöhnliche sichtbare VS-Funktionen von `string` in den deklarierten Werttyp; das unveränderliche Profil fließt in die Kompilierungsidentität ein.

Dateisystemverweise sind relativ zum deklarierenden ML-/CSS-/VS-Modul. Opake Core-Ressourcenidentitäten behalten Provider/Modul/Gruppe/Pfad bei und nutzen `ReadResource`. Sie werden niemals als Dateisystempfade normalisiert. Fehlende Eingaben fließen in das Abhängigkeitsverzeichnis von Core ein.

`BakeGuiApplication` erzeugt ein inneres Core-Anwendungs-Image und bewahrt dabei GUI-Metadaten. Native Image-Konsumenten verwenden `ReadPackage`, `RegisterGuiArtifactBindings` und Session-`LoadPackage` mit diesem Image. Der Befehl `gui-compile` nutzt zusätzlich den Application-Dienst, um es in einen standardmäßigen ZIP-`.vsapp`-Container einzupacken; laden Sie diesen Container über `FApplication`/Session-`LoadApplication`. Container-Kompilierung und -Laden erfordern Application-Unterstützung. Quellprüfung und -Vorschau bleiben ohne diesen Container-Dienst verfügbar.

`CompileGuiSource`/`CompileGuiFile` nutzen den vollständigen Compiler, ohne Benutzerinitialisierer auszuführen oder Fenster/Geräte anzulegen. Rufen Sie beim direkten Laden nativer Images `RegisterGuiArtifactBindings` vor Session-`LoadPackage` auf. Das Ressourcenmanifest bewahrt aufruferrelative Suche auch nach dem Entfernen von Quellen/Debug-Daten; gebackene Skripte und Stile benötigen keine Quelldateien, während externe Assets weiterhin ihre Provider erfordern.

Die ältere native `FMarkupProgram`-API bleibt mit nativen Profilen und optionalem `IMarkupScriptContext` unterstützt. Verwenden Sie den Compiler-Pfad für exportierte VS-Komponententypen, generierte Builder und benutzerdefinierte Eigenschafts-/Ereignis-Schemas.

## Backends und Eingabe

`Application` akzeptiert separate Platform-, Graphics- und Gui-Factories. Ein Host mit bestehenden Fenstern verwendet `Context` direkt. Eine Ereignisquelle besitzt eine Event-Pump. `MakeRegisteredServiceFactories` kann diese Factories aus passenden nativen Core-Providern erzeugen; der GUI-Provider gibt `IBackendService` zurück.

Der RmlUi-Provider behält sein von Core gehaltenes Dienst-Lease, solange ein Backend oder eine verzögerte Bereinigung existiert. Der ladende Host besitzt Core. Backend-Ressourcen schließen niemals das ausgeliehene Gerät oder Ziel.

`Visibility` und `HitTest` sind unabhängig. `Hidden` behält das Layout bei und blendet den Teilbaum aus; `Collapsed` hat ein leeres Layout. Eingaben verwenden dieselbe übernommene Geometrie und Reihenfolge wie das Rendering. Das Routing erstellt einen Snapshot des Vorfahren-/Listener-Pfads; getrennte oder freigegebene Listener werden übersprungen. Ereignissteuerungsmethoden sind nur während des Dispatch gültig; beibehaltene Ereignisse behalten Eingabe-Snapshots.

Native Koordinaten verwenden GUI-Einheiten. `SetWindowMetrics` rechnet Fenstereingaben über Dichte/`DisplayScale` um; das Zeichnen verwendet `DisplayScale`. Aktualisieren Sie die Metriken nach Änderungen der Pixelgröße oder Anzeigeskalierung. Gehen Sie nicht davon aus, dass Dichte und Benutzeroberflächen-Skalierung identisch sind.

Eine Validierung unter Windows/Linux zertifiziert nicht die Ausführung unter macOS, Android, iOS oder im Browser. Diese Zielplattformen erfordern eigene Prüfungen für Laufzeit, Rendering, Schriftarten/Eingabe und Bereitstellung.

## CLI- und Host-Aufgaben

Verwenden Sie die passende Runtime in einem Projekt mit aktiviertem `vs-gui`. Die verfügbaren GUI-Befehle sind `gui-check INPUT`, `gui-compile INPUT --output app.vsapp` und `gui-preview INPUT [--frames N] [--inspect] [-- SCRIPT_ARGS]`. `check`/`compile` führen weder Initialisierer aus noch erstellen sie UI-Dienste. Eine Frame-Grenze ist nur für die generierte ML-Vorschauschleife verfügbar; VS-Einstiegspunkte steuern ihre eigene Lebensdauer.

`--platform-backend`, `--graphics-backend` und `--gui-backend` stehen vor dem Befehl/Skript und gelten auch für gewöhnliche Skriptanwendungen. Explizite Skriptoptionen überschreiben Aufruf-/Umgebungsauswahlen. Eine leere Option erbt; `auto` bittet die Factory, einen verfügbaren Provider zu wählen; `none` deaktiviert einen Dienst. Das Deaktivieren von Plattform, GUI oder Grafik bei aktiviertem Rendering ist ein Fehler. Native Hosts ohne Standardauswahl für einen Dienst behalten `sdl3`/`sdl3`/`rmlui` als konventionelle Fallbacks bei. `--backend` behält seine VM-/JIT-Bedeutung.

Platzieren Sie GUI-Backend-Optionen vor Optionen, die die Paketumgebung laden; die CLI lehnt eine spätere Backend-Auswahl ab, nachdem diese Umgebung vorbereitet wurde.

Einbettende Hosts verwenden `CreateCommandLineService` und behalten den Registrierungs-`Owner` bei, bis ausgeliehene Deskriptoren nicht mehr existieren. `SetEngineOptions`/`SetRuntimeServices` liefern Aufrufeingaben; `RegisterBindings`/`ConfigureEngine` bereiten die reguläre Ausführung vor, und `UseArtifact` installiert das gebackene Ressourcenmanifest. Vermeiden Sie es, eine Umgebung, die diese Registrierung besitzt, wieder in ihrem eigenen Zustand zu speichern.

Das optionale `VeroScriptGuiToolsModule` leitet lediglich an die Host-CLI und typisierte GUI-Aufgabendienste weiter; es linkt niemals ein weiteres Core. Seine statische Abfrage ist `veroscript_gui_tools_query`. Eine CLI mit integrierten GUI-Befehlen besitzt diese Registrierung bereits.

Das Schema unterscheidet direkte Delegaten von nativen gerouteten Definitionen, Phasen und Standardaktionen. `Style` verleiht keine Animationsunterstützung: Die sechs nativen Präsentationszuordnungen tragen Interpolationsidentitäten, während benutzerdefinierte Eigenschaften keine implizite Interpolation oder Präsentationszuordnung haben.

Backend-Auswahlen müssen ebenfalls vor Optionen stehen, die die Paketumgebung laden. Der Host übergibt sie vor der Veröffentlichung der Umgebung an die Paket-Provider-Auswahl. `check`/`preview` akzeptieren sowohl gebackene GUI-`.vsapp`-Eingaben als auch Quellen. Ein Adapter, der `HasHostRegistration` antrifft, verwendet die Befehlsregistrierung des Hosts wieder.

Gemeinsames Quellbeispiel: [main.vs](../../../../Examples/Framework/main.vs), [page.vswml](../../../../Examples/Framework/page.vswml), [page.vswcss](../../../../Examples/Framework/page.vswcss).

## Text, Schriftarten, Bilder und Zeichnen

Text und Schriftarten verwenden FreeType 2.13.3 und HarfBuzz 10.4.0. Die eingebettete, unveränderte Schriftart Lato Latin Regular steht als `Vero Sans` zur Verfügung; weitere Schriftsysteme erfordern von der Anwendung bereitgestellte Schriftarten und Fallback-Schriftschnitte. `Context.LoadFont(source, family)` lädt einen Schriftschnitt vor der Baumaktualisierung; die Überladung mit sechs Argumenten ergänzt Gewicht, Kursiv, Fallback und Collection-Face-Index. Schrift-Bytes bleiben im Besitz, bis der letzte RmlUi-Kontext herunterfährt.

`Text` ist literales UTF-8 und wird niemals als RML interpretiert. Verwenden Sie `Text="..."` oder ein Zeichenketten-Attribut-Binding; roher ML-Body-Text und gemischtes Inline-Markup bleiben nicht unterstützt. Schriftfamilie/-größe/-stärke/-stil, Textfarbe/-ausrichtung, Leerraum, Auslassungspunkte, Zeilenhöhe, Zeichenabstand, Richtung und Sprache erben vom Elternelement, sofern nicht lokal konfiguriert. `Direction` legt die Absatz-Basisrichtung fest: `auto`/`ltr`/`rtl`. `auto` ermittelt das erste starke Zeichen jedes Absatzes mit `LTR` als Fallback; `Language` wählt lediglich sprachabhängiges Shaping. Das RmlUi-Backend löst bidirektionale Unicode-Läufe vor dem Shaping auf und ordnet jede angezeigte Zeile neu an. Gespeicherter Text bleibt in seiner ursprünglichen logischen UTF-8-Reihenfolge; Links-/Rechtsausrichtung behält ihre physische Bedeutung.

<a id="image-resources"></a>

`Image` lädt ein Inhaltsbild. `BackgroundImage` akzeptiert `url(...)` sowie lineare/radiale/konische Verläufe, einschließlich wiederholender Verläufe. Relative Bilder werden relativ zu ihrer VS-/ML-/CSS-Quelle aufgelöst, einschließlich verzögerter Attribut-Getter. Native Hosts konfigurieren `FResourceReader` und optional `FImageDecoder`; dekodierte Pixel verwenden Straight-Alpha-sRGB-RGBA8. Unterstützte Formate hängen vom ausgewählten [Image-Dienst](../../../../../../VeroScriptImage/Resources/Docs/User/de-DE/index.md) ab; siehe [Stb](../../../../../../Backend/VeroScriptStb/Resources/Docs/User/de-DE/index.md) für `image/stb`. SVG und animierte Bilder erfordern einen geeigneten Host-Decoder/-Player.

Integrierte Bild- und Textinhalte gehen Kind-Widgets im Standardlayout voraus, in der Reihenfolge Bild/Text/Kinder; das Ändern von Eigenschaften oder Neuaufbauen des Baums bewahrt diese Reihenfolge.

Die Getter für `Image`, `BackgroundImage` und `MaskImage` geben sowohl für literale als auch für gebundene Werte aufgelöste Identitäten/URLs zurück, sodass das Weiterreichen an ein anderes Modul die Ressourcenherkunft bewahrt.

<a id="compositor-properties"></a>

`CornerRadius`, `ClipContent`, `Transform`, `Filter`, `BackdropFilter`, `MaskImage` und `BoxShadow` nutzen denselben Eigenschafts-/Binding-/Stilpfad. Das ausgewählte Backend bestimmt die unterstützten Kompositionsoperationen und Ressourcengrenzen; siehe [RmlUi-Komposition und Ressourcen](../../../../../../Backend/VeroScriptRmlUi/Resources/Docs/User/de-DE/index.md#composition-resources) für den RmlUi-Provider.

Überschreiben Sie `OnPaint(PaintContext canvas)` für inhaltslokales Zeichnen nach dem Elementhintergrund und vor dessen Kindern. `FillRect`, `DrawLine`, `DrawImage`, `PushClip`/`PopClip` und `GetWidth`/`GetHeight` stehen in VS zur Verfügung; natives `FPaintContext` akzeptiert zusätzlich indizierte Meshes und Transformationen. Clips verwenden feste Inhaltskoordinaten; Canvas-Transformationen wirken sich auf nachfolgende Geometrie aus. Der Canvas läuft bei Rückkehr aus dem Callback ab und darf weder behalten noch zur Mutation von GUI-Eigenschaften oder des Baums verwendet werden. Ausgeglichene Clips sind erforderlich. Aufgezeichnete GPU-Meshes werden wiederverwendet, solange die Befehle unverändert bleiben.

Für portable Assets verwenden Sie `FGuiAssetOptions` mit `BakeGuiApplication` oder wiederholen Sie `gui-compile main.vs --output app.vsapp --asset image.png --asset font.ttf`. Aufgeführte Pfade werden relativ zum Arbeitsverzeichnis des Befehls aufgelöst; Verweise innerhalb von VS/ML/CSS bleiben modulrelativ. Nicht aufgeführte dynamische Assets benötigen weiterhin ihren Host-Provider. Die SDK-Installation enthält Lizenzhinweise für FreeType, HarfBuzz, SheenBidi/Unicode, stb und Lato.

```cpp
@GuiWidget
export class CanvasView : public VS::Gui::Widget
{
protected:
	void OnPaint(VS::Gui::PaintContext canvas) override
	{
		canvas.FillRect(8, 8, 80, 24, VS::Gui::Color(0, 0.4, 1, 1));
		canvas.DrawLine(8, 40, 88, 40, 2, VS::Gui::Color(1, 1, 1, 1));
	}
};
// String attribute getters may call std::i18n using the frame's localization snapshot.
VS::Gui::Widget title = VS::Gui::Widget::Create().Text("Hello, VeroScript!").FontSize(24);
```

```xml
<Widget>
    <style>
        .title { font-size: 24px; color: #ffffff; }
        .surface { border-radius: 12px; clip-content: true;
                   background-image: linear-gradient(90deg, #173b70, #438bd0); }
    </style>
    <Widget class="title" Text="Hello, VeroScript!" />
    <Widget class="surface" Width="240px" Height="80px" />
    <Widget Image="assets/logo.png" />
</Widget>
```

<a id="native-resource-services"></a>

`VeroScriptImage` und `VeroScriptFont` definieren gemeinsame Ressourcenschnittstellen. `VeroScriptStb` liefert `image/stb`; `VeroScriptFontBackend` liefert `font/font-backend` sowie den separaten Dienst `text-layout/font-backend`. Native GUI-Hosts injizieren Bilder und Schriftarten über `FBackendOptions.Images` / `Fonts` / `TextLayouts`. Verwenden Sie einen Host und ein SDK-Paketset, die die gewählten Font- und `text-layout`-Verträge unterstützen; installieren Sie die erforderlichen Dienst-/Backend-Pakete samt ihrer Hinweise.

`ApplicationOptions.FontBackend` und `TextLayoutBackend` wählen die Dienste unabhängig aus. Leere Werte erben Host-/CLI-Auswahlen (`--font-backend`, `--text-layout-backend`); `auto` delegiert die Provider-Auswahl, und `none` deaktiviert den jeweiligen optionalen Dienst. Native Hosts ohne Standardauswahl für einen Dienst nutzen `font-backend` als konventionellen Fallback. Native Hosts stellen `FApplicationFactories.Font`/`TextLayout` oder `Fonts`/`TextLayouts`-Instanzen bereit. Wählen Sie Provider, die mit dem installierten Gui-Build kompatibel sind. Die Verträge für Font und `text-layout` in diesem Quellstand sind `0.1.2` bzw. `0.1.0`. Halten Sie die Schrift-/Layout-Dienste am Leben, solange ihre Kontexte existieren, und schließen Sie alle Kontexte, bevor Sie die gemeinsame Konfiguration ersetzen. Übergeben Sie den ausgewählten Layout-Dienst als erstes Argument an `FTextLayout::Create`.

## Basis-Steuerelemente

`ProgressBar`, `Slider` und `ScrollBar` begrenzen `GetActualValue` auf die zuletzt konfigurierten Grenzen, bevor `GetNormalizedValue` berechnet wird. Dies gilt auch für Bereichsänderungen, die noch nicht synchronisiert wurden; ungültige Bereiche lassen die Synchronisierung weiterhin fehlschlagen.

Die eingebettete Bibliothek `VS::Gui` umfasst `Text`, `Image`, `Border`, `Spacer`, `Separator`, `Stack`, `Overlay`, `Button`, `CheckBox`, `ToggleSwitch`, `ProgressBar`, `Slider`, `ScrollBar`, `ScrollView`, `TextBox` und `TextArea`. Jedes bleibt ein `Widget` mit externen Kindern. `Stack` verwendet `Layout=Vertical`/`Horizontal`; `Overlay` legt seine Kinder übereinander. `Border` ergänzt `BorderWidth` und `BorderColor`. `TextBox`/`TextArea` verwenden `Value` für bearbeitbaren Text; geerbtes `Text` bleibt optionaler Anzeigeinhalt.

Verwenden Sie dieselben generierten Builder, Attribute, Ereignisse und ML/CSS-Mechanismen wie für benutzerdefinierte Widgets. `Button` bietet `Clicked` und `Click`; `CheckBox`/`ToggleSwitch` bieten `Checked`, `CheckedChanged` und `Toggle`. Numerische Steuerelemente bieten `Value`, `Minimum`, `Maximum`, `Step`, `PageSize` und `Vertical`. `Step=0` ist stufenlos. Ungültige/nicht-endliche Bereiche lassen die Synchronisierung fehlschlagen. Ungebundene Werte werden in den Bereich normalisiert; gebundene Quellen bleiben unberührt, und `GetActualValue` gibt den gerenderten normalisierten Wert zurück. `ProgressBar` ist schreibgeschützt. `Slider`/`ScrollBar` melden `ValueChanged` nur bei Benutzereingaben.

Benutzereingaben aktualisieren eine ungebundene Eigenschaft und lösen ihr typisiertes Ereignis aus. Eine gebundene Eigenschaft behält ihren Getter und sendet den Kandidaten über dasselbe Ereignis; der Anwendungscode aktualisiert sein Modell, wenn er diesen Kandidaten akzeptiert. Programmatische Setter und reguläre Binding-Aktualisierungen lösen keine Benutzeränderungsereignisse aus. Attribut-Eigenschaften, die mit `@GuiProperty` deklariert sind, stellen `IsXBound()` bereit. Geerbte `ToggleSwitch`- und `TextArea`-Ereignisse behalten ihre `CheckBox`-/`TextBox`-Sender-Signaturen bei. Callbacks sollten andere Widgets bei Bedarf schwach referenzieren, um Besitzzyklen zu vermeiden.

Maus-/Touch-Aktivierung erfordert ein passendes Loslassen innerhalb des Steuerelements. Erfasste Gesten werden bei Reset, Entfernen, Ausblenden oder Deaktivieren abgebrochen. Schaltflächen unterstützen Leertaste/Enter; Tab/Umschalt+Tab folgen der berechtigten Baumreihenfolge. Bereichs-Steuerelemente unterstützen Pfeiltasten, Pos1/Ende und BildAuf/BildAb. Geroutetes `PreventDefault` unterdrückt die zugehörige Standardaktion des Steuerelements. Stile unterstützen `:checked` und `:read-only` zusätzlich zu `hover`/`active`/`focus`/`disabled`.

`ScrollView` unterstützt Mausrad, Touch-Verschieben und Tastatur-Scrollen. `ScrollX`/`ScrollY` sind angeforderte logische Offsets; `GetActualScrollX`/`Y` und `GetScrollWidth`/`Height` lesen die zuletzt abgeschlossene Geometrie. `ScrollTo` ersetzt lokale Bindings explizit. Clipping, Hit-Testing und Rendering verwenden dieselbe gescrollte Geometrie. `ScrollBar` kann über `ValueChanged` verbunden werden; eine automatische Scrollbar-Komposition wird nicht erzwungen.

Die Textbearbeitung verwendet den echten Texteditor des Backends mit Auswahl, Unicode-17.0.0-UAX-#29-Navigation/-Bearbeitung nach erweiterten Graphem-Clustern (abgeglichen mit SheenBidi 3.0.0), logischen UTF-8-Codepunkt-Offsets für `Select(start,end)`, Zwischenablage, begrenztem Rückgängig/Wiederherstellen (128 Snapshots, 8 MiB pro Verlauf), Ein-/Mehrzeilenbearbeitung, Schreibschutzmodus, Platzhalter sowie IME-Preedit/Commit. `TextChanged` meldet übernommenen Text; `Submitted` wird bei Enter in `TextBox` gesendet. `Select(start,end)` nutzt ein exklusives Ende und logische Codepunkt-Offsets, selbst wenn eine Auswahl mehrere visuelle Intervalle umfasst. Pfeilnavigation, Zeiger-Hit-Testing und IME-Caret-Platzierung nutzen dieselben layouteten visuellen Zeilen; Rücktaste/Entf behalten die logische Löschreihenfolge bei. Rückgängig, Fokuswechsel und Neuaufbau bewahren den aktiven Auswahl-Endpunkt und die visuelle Caret-Affinität. Jeder Textwert ist auf 1 MiB UTF-8 begrenzt. `Application` liefert seine Fenster-/Zwischenablagedienste; eingebettete `Context`-Hosts installieren `FTextInputServices`. Zwischenablagefehler werden gemeldet und die Bearbeitung wird zurückgerollt. Physische IME, Barrierefreiheit und zusätzliche Zielplattformen erfordern separate Validierung oder Implementierung.

Andere Backends müssen Scroll- und Textbearbeitungsfähigkeiten deklarieren und die entsprechenden Verträge implementieren, bevor sie diese Steuerelemente akzeptieren.

Ausführbare Beispiele: [ML/CSS](../../../../Examples/Controls/main.vs), [Seite](../../../../Examples/Controls/page.vswml), [Stile](../../../../Examples/Controls/page.vswcss), [Code-Konstruktion](../../../../Examples/Controls/code.vs).

`Checked`, `Value`, Bereichsgrenzen/-schritt, `ReadOnly` und Scroll-Offsets sind Daten-/Konfigurationseigenschaften, die in Code oder ML gesetzt werden. Stile konfigurieren Erscheinungsbild und Ausrichtung; Zustandsselektoren lesen nur den Steuerelementzustand. `TextBox` entfernt Zeilenumbrüche/Tabulatoren aus ungebundenen einzeiligen Werten; `GetActualValue` liest normalisierten Text, ohne eine gebundene Quelle zu ersetzen.

Bereichsendpunkte bleiben erreichbar, auch wenn `Step` das Intervall nicht exakt teilt. Touch-Ziehen auf `Slider`/`ScrollBar` hat Vorrang vor dem Scrollen übergeordneter Container. `Select` verwendet übernommene UTF-8-Codepunktindizes; eine nicht fokussierte Auswahl bleibt bis zur Fokussierung erhalten, und eine gültige Auswahl bricht Preedit ab. Das Ersetzen von Text oder Ändern des Editortyps löscht Rückgängig/Wiederherstellen auch während eines Baum-Neuaufbaus. Die vollständige Steuerelementbibliothek erhöht die Quellkompilierungskosten; verwenden Sie `gui-compile`-Baking, um Quellkompilierung beim Anwendungsstart zu vermeiden.

`ScrollWidth`/`Height` beschreiben Inhaltsausdehnungen ohne Padding, sodass die Subtraktion des Inhalts-Viewports den tatsächlichen Scrollbereich des Backends ergibt. Bei eingebetteter Skript-UI betreten Sie die Sitzung einmal pro Frame und rufen `Context.Update` oder `Application.Tick`/`Run` aus diesem Skripteinstieg auf. `FScriptServices.Invoke` ist ein Fallback für einzelne host-gesteuerte Callbacks und verursacht zusätzliche Kosten für den Sitzungseintritt. Der rein native `Context`-Pfad ist von dieser Skriptbrücke unabhängig.

```cpp
// Assign gui during application initialization.
VS::Gui::Context gui = nullptr;
void UpdateGui(double elapsedSeconds)
{
	gui.Update(elapsedSeconds);
}
```

```cpp
auto result = session.CallFunction("UpdateGui", {elapsedSeconds});
```

Aktivieren Sie für unabhängige `VeroScriptSession::CallFunction`-Einstiege vor der Initialisierung den persistenten Sitzungszustand mit `session.SetHotReloadEnabled(true)`. Andernfalls gibt die C++-Runtime jedem Einstieg frische globale Modulvariablen. Das Ausführen von `Application.Run`/`Tick` aus einem einzigen Skripteinstieg teilt den Zustand dieses Einstiegs bereits.

Überschreitet ein angeforderter Scroll-Offset den aktuellen Inhaltsbereich, starten Mausrad-, Tastatur- und Touch-Eingaben beim begrenzten Offset; mehrere Ereignisse vor dem nächsten Layout akkumulieren weiterhin. Das Entfernen des Maus- oder Touch-Geräts, dem ein Textauswahl-Drag gehört, beendet diesen Drag, ohne das aktive Drücken eines anderen Geräts abzubrechen. Mausradeingaben werden an einen scrollbaren Vorfahren weitergereicht, wenn sich der innere Container nicht bewegen kann; ein Delta von null löst keine Änderung aus. Die Bereinigung beim Entfernen von Geräten gibt die Erfassung auch dann frei, wenn der Host-Texteingabedienst einen Fehler zurückgibt oder eine Ausnahme auslöst, und meldet diesen Fehler.

## Layout-, Auswahl-, numerische Eingabe- und schwebende Steuerelemente

`Grid` ordnet Kinder in gleich breiten Spalten (`Columns`, `int64`, 1–4096) in Deklarationsreihenfolge an. `Gap` trennt Zeilen und Spalten. Die Kindbreite wird durch das Raster bestimmt; die Zeilenhöhe folgt dem höchsten Kind. Eingeklappte (`Collapsed`) Kinder belegen keine Zellen. `Wrap` nutzt standardmäßig horizontalen Fluss und bricht an der Inhaltsbreite um; verwenden Sie `Layout=Vertical` mit begrenzter `Height` für vertikalen Fluss. Diese Container verwenden `Widget`-Padding, Kindbesitz und Stile wieder. Zusätzlich zu gleich breiten Spalten (`Columns`) unterstützt `Grid` ab 0.6.1 responsive Tracks und Spans (`FGridTrack`, `FGridBreakpoint`, `column-tracks`/`row-tracks`, `breakpoints`, `ColumnSpan`/`RowSpan`).

`Splitter` akzeptiert bis zu zwei gewöhnliche Kinder. `Value` ist der Anteil des ersten Bereichs an der verfügbaren Ausdehnung nach Abzug von `DividerSize` (Standard 6). `Minimum`/`Maximum` begrenzen diesen Anteil innerhalb von [0,1]; `Step` hat den Standard 0,01. `Vertical=false` teilt links/rechts, `true` teilt oben/unten. Die Teilungsachse überschreibt die Bereichsgrößen, und die Querachse füllt den Inhalts-Viewport. Ziehen des Trenners per Zeiger/Touch sowie Bereichs-Tastatursteuerung lösen `ValueChanged(Splitter,double)` aus. `ReadOnly` verhindert Benutzeränderungen. Zusätzliche schwebende Kinder zählen nicht als Bereiche.

`RadioGroup.SelectedKey` verwaltet die Auswahl. Jeder nachfahrende `RadioButton` benötigt einen nicht-leeren `Key`, der innerhalb seiner nächsten `RadioGroup` eindeutig ist; verschachtelte Gruppen sind unabhängig. Ein leerer oder nicht passender `SelectedKey` wählt nichts aus. `RadioButton` bietet `IsChecked()`, `Select()`, `Focus()` und `Selected(RadioButton)`; die Gruppe löst `SelectionChanged(RadioGroup,string)` aus. Leertaste/Enter und Zeigeraktivierung wählen eine Option; Pfeiltasten bewegen Fokus und Auswahl zwischen berechtigten Optionen mit Umbruch an den Enden. Programmatische Konfiguration löst kein Benutzerereignis aus. Ein gebundener `SelectedKey` bleibt gebunden und empfängt Kandidatenereignisse.

`NumberBox` bietet `double` `Value`/`Minimum`/`Maximum`/`Step` (Standards 0/0/100/1), `ReadOnly`, `Placeholder`, `Focus()`, `Select()`, `GetActualValue()`, `ValueChanged(NumberBox,double)` und `Submitted(NumberBox,double)`. Beim Bearbeiten bleiben unvollständige Entwürfe erhalten. Enter oder ein Fokuswechsel übernimmt eine endliche Dezimal-/Exponentialzahl, begrenzt sie und wendet `Step` an; ein ungültiger Entwurf stellt den zuletzt akzeptierten Wert wieder her. Pfeil hoch/runter ändert den Wert um `Step` (oder 1 bei `Step=0`); Escape verwirft den Entwurf. Parsing und kanonische Anzeige verwenden einen gebietsschema-unabhängigen Dezimalpunkt. Formatieren Sie lokalisierte Anzeigebeschriftungen separat über die bestehenden Core-Formatierungsdienste. `PasswordBox` erbt von `TextBox` und bewahrt `Value`, Auswahl, IME sowie die Sender-Typen von `TextChanged`/`Submitted`, während das Backend angezeigte Zeichen maskiert. `GetValue`/`GetActualValue` geben weiterhin den tatsächlichen Text zurück.

`Popup` ist ein nicht-modales schwebendes Kind, das unterhalb seines logischen Elternelements verankert ist. Es behält logischen Besitz, Bindings und Ereignis-Routing bei, sein Backend-Element wird jedoch auf die Dokumentebene portaliert, oberhalb gewöhnlicher Inhalte und außerhalb des Clipping von Vorfahren. `OffsetX`/`OffsetY` passen die Position an; der verfügbare Viewport-Platz begrenzt sie und kann das Popup über dem Anker platzieren. `Width`/`Height`, Padding, Rahmen, Hintergrund und Kinder nutzen normale Stile. `Open` ist standardmäßig `false`. Escape schließt das oberste berechtigte Popup; `DismissOnOutside` ist standardmäßig `true` und verbraucht den schließenden Zeigerklick. `OpenChanged(Popup,bool)` meldet das Schließen durch den Benutzer; ein gebundenes `Open` behält seine Quelle. Fokus ist explizit; beim Schließen wird das zuvor fokussierte berechtigte Widget wiederhergestellt, sofern der Fokus innerhalb dieses Popups lag. Escape bricht zunächst eine aktive IME-Komposition ab. Modale Eingabe- und Fokusbegrenzung werden durch `Modal=true` aktiviert; `Dialog` liefert diesen Standard.

`ToolTip` verwendet die Popup-Positionierung wieder, bleibt nicht-interaktiv und folgt dem Hover über seinem Elternelement nach `Delay` (Standard 0,5 Sekunden). `AutoOpen` ist standardmäßig `true`; setzen Sie es auf `false`, um geerbtes `Open` explizit zu steuern. Das Verlassen des Elternelements oder ein Zurücksetzen des Mauszustands blendet einen automatischen Hinweis aus. Nachfahren eines Tooltips sind ebenfalls von Eingabe/Fokus ausgeschlossen. `IsActuallyOpen()` liest den jüngsten Framework-Zustand. Sichtbarkeit, Hit-Testing und schwebender Zustand werden konsistent kombiniert.

Dieselben `@GuiWidget`/`@GuiProperty`/`@GuiEvent`-Schemas generieren Builder und ML/CSS-Unterstützung. `Columns`, `DividerSize`, `Vertical`, `OffsetX`/`OffsetY` und `Delay` sind Stileigenschaften; Werte, Schlüssel, `Open` und Binding-Richtlinien werden in Code/ML konfiguriert. Backends, die diese Steuerelemente implementieren, deklarieren `bExtendedControls=true`.

Beispiele: [Einstieg](../../../../Examples/AdditionalControls/main.vs), [ML](../../../../Examples/AdditionalControls/page.vswml), [CSS](../../../../Examples/AdditionalControls/page.vswcss).

Literaler `Image`/`Text`-Inhalt nimmt als Zellen vor erstellten Kindern teil. `Splitter` hat standardmäßig eine Höhe von 120 Einheiten.

Der Trenner wird auf die verfügbare Teilungsausdehnung begrenzt, wenn der Container kleiner als `DividerSize` ist. `RadioGroup`-Callbacks sehen die vollständige aktualisierte Auswahl; ein Callback kann eine andere Option wählen, ohne dass ein veraltetes `Selected`-Ereignis der ursprünglichen Anfrage eintrifft. `NumberBox` übernimmt seinen Entwurf auch dann, wenn der Fensterfokus oder der Eingabezustand verloren geht. Eine fehlgeschlagene Übernahme behält ihren ursprünglichen Fehler bei, selbst wenn die Host-Eingabebereinigung ebenfalls fehlschlägt; die Bereinigung wird bei einem späteren `Update` erneut versucht, sobald sich der Host erholt. Numerische Eingaben akzeptieren höchstens ein führendes Vorzeichen.

Beim Ersetzen von `FTextInputServices` bewahrt ein Fehlschlag beim Stoppen des alten Dienstes diesen Dienst und den logischen Fokus für einen erneuten Versuch. Fokuswechsel validieren den Kontext und das Ziel nach numerischen Übernahme-Callbacks erneut, da diese Callbacks den Kontext schließen oder das Ziel entfernen können.

## Fokussichtbarkeit und Callback-Fehler

Nach dem Layout nutzen Tab/Umschalt+Tab und `Focus()` die zuletzt abgeschlossene Geometrie, um das Ziel in übergeordneten `ScrollView`-Containern mit der kleinstmöglichen Bewegung von innen nach außen sichtbar zu machen. Überdimensionierte Steuerelemente oszillieren nicht zwischen Rändern. Schwebender Inhalt scrollt seine logischen Vorfahren nicht. `Scrolled` wird nur ausgelöst, wenn sich ein Offset ändern muss; gebundene Scroll-Eigenschaften behalten ihren Getter, und die Anwendung akzeptiert Kandidaten-Offsets über das Ereignis. Die Geometrie spiegelt die Änderung beim nächsten `Update` wider. Zeigerfokus scrollt den Container nicht, sodass das gedrückte Steuerelement unter dem Zeiger stehen bleibt.

Direkte `Activate`/`Focus`-Aufrufe und Eingabe-Dispatch teilen dieselbe Callback-Ausnahmebehandlung. Standard- und sonstige Ausnahmen werden zu `gui.callback_exception`-Fehlern, statt aus einer fehlerzurückgebenden Schnittstelle zu entweichen. Bereits übernommene Werte und Seiteneffekte der Anwendung werden nicht zurückgerollt; behandeln Sie den Fehler vor einem erneuten Versuch.

Das Framework merkt sich die letzten Fensterkoordinaten jeder Maus und führt nach dem Layout erneut ein Hit-Testing durch. Hover-Stile und automatische ToolTips aktualisieren sich bei einem nachfolgenden `Update`, ohne Zeigereingabeereignisse zu synthetisieren. Abbruch, Geräteentfernung, Eingabe-Reset, Fokusverlust und Schließen verwerfen die entsprechenden Positionen und verhindern veraltetes Hover, wenn sich Steuerelemente unter einer ruhenden Maus bewegen.

## Mauscursor und Erfassung

`Cursor` ist eine geerbte, stilfähige Eigenschaft vom Typ `VS::Gui::Cursor`. Code-Builder und `SetCursor` akzeptieren einen Wert oder `std::attribute<VS::Gui::Cursor>`; ML akzeptiert `Cursor="pointer"`, und CSS akzeptiert `cursor: pointer`. `ClearCursor()` legt die geerbte/Stilquelle frei. Ein explizites `Auto` wählt wieder das Steuerelementverhalten aus.

`Auto` verwendet eine Hand für Schaltflächen, Kontrollkästchen, Umschalter, Optionsfelder, Schieberegler und Bildlaufleisten, einen Textcursor für Text-/Zahlen-/Passworteingaben und den passenden Größenänderungscursor ausschließlich über einem `Splitter`-Trenner. Gewöhnlicher Inhalt verwendet den Pfeil. Deaktivierte Steuerelemente verwenden den Pfeil, sofern nicht explizit gestylt, etwa `:disabled { cursor: not-allowed; }`. Kindinhalt verwendet seinen interaktiven Vorfahren; portalierter Inhalt übernimmt nicht den automatischen Cursor seines Ankers.

Werte: `Auto`, `Default`, `Text`, `Wait`, `Crosshair`, `Progress`, `ResizeNWSE`, `ResizeNESW`, `ResizeEW`, `ResizeNS`, `Move`, `NotAllowed`, `Pointer`, `None`. CSS-Marks sind `auto`, `default`, `text`, `wait`, `crosshair`, `progress`, `nwse-resize`, `nesw-resize`, `ew-resize`, `ns-resize`, `move`, `not-allowed`, `pointer`, `none`. `None` blendet den Cursor aus. Das Showcase-Diagramm demonstriert ein Fadenkreuz-Override.

`Application` verbindet Cursor und Mauserfassung über angekündigte Platform-Fähigkeiten. Eingebettete Hosts können `FContext::SetPointerServices(FPointerServices, Error)` bereitstellen; Callbacks laufen auf dem Besitzer-Thread und dürfen keinen GUI-Zustand mutieren. Ohne diese optionalen Dienste funktionieren Layout und internes Zeiger-Routing weiterhin. Cursor-Änderungen werden zwischengespeichert und beginnen erst nach Mauseingaben; Touch-Eingaben fordern niemals Mauserfassung an.

Maus-Ziehen behält seinen Cursor und die Fenstererfassung auch außerhalb des Clientbereichs bei. Loslassen, Abbruch, Geräteentfernung, Fokus-/Lebenszyklus-Reset und Schließen geben den jeweiligen Zustand frei. Layout-/Stilaktualisierungen erneuern auch einen ruhenden Cursor. Platform-`MouseEntered`/`MouseLeft` sind fensterweite Benachrichtigungen, die als Wurzelereignisse `mouse-entered`/`mouse-left` bereitgestellt werden; das Verlassen löscht Hover- und ToolTip-Zustand, ohne einen Drag oder Tastaturfokus abzubrechen. Externe Hosts leiten sowohl diese Benachrichtigungen als auch gewöhnliche Zeigerereignisse weiter.

Dienstfehler und Ausnahmen werden über die normale Fehler-API zurückgegeben. Eine fehlgeschlagene Erfassungsanforderung rollt die logische Erfassung zurück. Fehlgeschlagene Cursor-Aktualisierungen werden von `Update` erneut versucht; Dienstaustausch und `Close` bewahren unvollendete Bereinigung für einen erneuten Versuch. Beim Trennen wird ein sichtbarer Standardcursor wiederhergestellt und die von diesem Kontext gehaltene Erfassung freigegeben.

Die Erfassungssynchronisierung läuft vor der Cursor-Auswertung, sodass ein Cursor-Fehler die Freigabe der nativen Mauserfassung nicht verhindern kann. Ein Host, der nur `SetMouseCapture` bereitstellt, wertet `Cursor` für diesen Dienst nicht aus. Öffentliche Zeigeroperationen halten den Kontext über Host-Callbacks hinweg am Leben, auch wenn der Host seine letzte Referenz fallen lässt.

Wenn das native Fenster bereits geschlossen wurde, behandelt `Application` Eingabedeaktivierung, Freigabe der Erfassung und Wiederherstellung des sichtbaren Standardcursors als abgeschlossene Bereinigung. Anforderungen zur Aktivierung von Eingaben oder Anwendung eines anderen Cursors schlagen weiterhin fehl.

`Application.Run` behandelt `WaitMilliseconds` als maximales Leerlauf-Frame-Intervall (standardmäßig 16 ms) und zieht die vorherige Update- und Renderzeit vor dem Warten ab; ausstehende Ereignisse wecken es dennoch früher auf. `Tick` fügt keine Wartezeit hinzu und wird vom Host geplant. Unkonfigurierte native Eigenschaften überspringen das Skript-Polling; konfigurierte Attribute behalten ihre reguläre Synchronisierungssemantik bei. Direkte Werte und `Clear` trennen das entsprechende Binding.

`Run(beforeUpdate)` und `Tick(beforeUpdate)` rufen den Callback vor der GUI-Synchronisierung auf, normalerweise nach der Eingabezustellung. Wenn die Wurzel noch kein Layout besitzt, ruft ein Bootstrap-Update vor der Eingabezustellung ihn ebenfalls auf; der Callback kann daher im ersten Schritt zweimal laufen. Verwenden Sie die `Run`-Überladung für Animations-/Modellaktualisierungen im bestehenden Ereignis-Wartebudget; `Tick` bleibt ein ungetakteter Einzelschritt. Ausnahmen breiten sich normal aus, und die Aktualisierung der Wurzelansicht läuft weiterhin während der Bereinigung.

Gebundene Getter, einschließlich optionaler Leser ohne Wert, werden in jeder erforderlichen Synchronisierungsrunde ausgewertet. Direkte Setter und `Clear` ersetzen oder entfernen das lokale Binding. Änderungsbenachrichtigungen werden erst nach einem erfolgreichen Hook übernommen; fehlgeschlagene Hooks können bei einem späteren Update erneut versucht werden. Benutzerdefinierte Eigenschaftswerte behalten das normale Kopierverhalten der Sprache bei.

GUI erbt die Ausführungskonfiguration des Hosts. Verwenden Sie `--backend=vm` oder `--jit-backend="/path/to/Jit" --backend=jit` und platzieren Sie diese Optionen vor `gui-preview`. C++-Hosts setzen `FEngineConfig.ExecutionBackend` und `JitBackendFactory` (aus `LoadJitBackend`). Gemischte Ausführung ohne JIT-Factory, Debugging, beibehaltene Initialisierung und begrenzte Bereinigung nutzen die VM. Gewöhnliche Funktionen in einer persistenten Sitzung können das gewählte JIT-Backend verwenden. Prüfen Sie den Rückgabewert von `VeroScriptSession::ApplyConfig` und geben Sie dessen Ablehnungsgrund weiter, bevor Sie Quellen laden.

Die Release-Pakete sind `vs-gui` und `vs-rmlui`. Wählen Sie über deren Release-Manifeste einen zueinander passenden Satz Pakete für Ihre Zielplattform. Gui pinnt Platform/Graphics/Image/Font; RmlUi pinnt Gui. Backends bleiben auswählbar. Native Konsumenten nutzen `find_package(VeroScriptGui)`; Skript-Konsumenten ergänzen `COMPONENTS Bindings` und die passenden Core-/C++-Runtime-Präfixe. Der Kompatibilitätseinstieg `VeroScriptGuiFramework` bleibt verfügbar.

## Skript- und Host-Verträge

Geschlossene Eigenschafts- und Ereigniswerttypen bewahren die Typ- und skalaren Template-Argumente von Core, einschließlich `bool`, Ganzzahlen fester Breite und Enums. Generierter Quellcode behält den exakten Ganzzahltyp und Wertebereich bei, dekodiert verschachtelte Typen in integrierten Containern, Referenzen und Funktionssignaturen und bewahrt die native Array-Dimensionsreihenfolge. `GuiWidget` erfordert eine geschlossene, nicht-statische Klasse im Namensraumbereich; lokale und verschachtelte Widget-Deklarationen werden abgelehnt. `GuiMethod` und Eigenschafts-Änderungs-Hooks müssen ebenfalls Nicht-Template-Instanzmethoden sein; weder Typ- noch Wert-Template-Parameter werden akzeptiert.

`CompileGuiSource`/`File` bewahren `FCompileOptions.ConstantEvaluationLimits` und nutzen die `constexpr`-Auswertung von Core. Dynamische Attribute werden weiterhin in den regulären GUI-Synchronisierungsrunden abgetastet.

`Context.Post` hält gepostete Callbacks und ihre Captures bis zur Ausführung oder Verwerfung am Leben. Erfasste Objekte können am Leben bleiben, bis die verzögerte Bereinigung läuft. `Context.SetFocus` stellt Steuerelementbenachrichtigungen synchron zu.

`TextArea` behält logisches CR, LF, CRLF, NEL (U+0085), Zeilentrennzeichen (U+2028) und Absatztrennzeichen (U+2029) bei; jeder Begrenzer erzeugt einen angezeigten harten Umbruch, und CRLF wird von Rücktaste/Entf gemeinsam entfernt. Codepunkt-Auswahlen und Zwischenablagetext zählen bzw. bewahren weiterhin die ursprüngliche Sequenz. Einzeilige Steuerelemente entfernen diese Trennzeichen. Tabulatoren behalten ihr bestehendes Filterverhalten bei; Platzhalter-Leerraum wird für die Anzeige normalisiert, ohne den Wert zu ändern.

Die Caret-Affinität unterscheidet führende/nachgestellte visuelle Positionen an Richtungsgrenzen. Horizontale Navigation bewegt sich nach erweiterten Graphem-Clustern gemäß Unicode 17.0.0 UAX #29, überschreitet weiche Zeilenumbrüche in der Basisrichtung des Absatzes und tritt am entsprechenden visuellen Rand ein, auch bei Zeilen, die ausschließlich einen Lauf in Gegenrichtung enthalten. Diese Richtlinie garantiert kein identisches Verhalten zu jedem Systemeditor. Exakte interne Ligatur-Carets bleiben eine separate Fähigkeit.

Callbacks des Host-Texteingabedienstes dürfen den GUI-Zustand abfragen. Mutationen an Kontext und gemounteten Widgets, Dienstaustausch und `Close` werden abgelehnt, bis der Callback zurückkehrt.

Bauen Sie `GuiScript` und native Provider nach Änderungen an der öffentlichen Core-ABI oder am Bytecode-Layout mit den passenden Core- und C++-Runtime-SDKs neu. Übereinstimmende Produktversionszeichenketten allein begründen keine Binärkompatibilität; paketierter Bytecode muss für das passende Layout neu erzeugt werden.

Der Bedarfsimporter der CLI prüft kleine lokale `.vslib`-Makroschnittstellen, bevor er das GUI-Framework hinzufügt. Gewöhnliche Bibliotheksdeklarationen und Nicht-GUI-Makros erfordern keinen weiteren Framework-Import; GUI-Makros und opake Importe behalten den konservativen Pfad bei. Dies vermeidet das Wiederholen einer paketierten Standardbibliotheksdeklaration.

## Benachrichtigungs-Bindings und Batches

`Observable<T>.Get()/Set()` speichert beobachtbare Daten. `Set` benachrichtigt nur dann, wenn `==` einen geänderten Wert erkennt; rufen Sie geerbtes `Notify()` auf, nachdem Sie den Inhalt eines veränderlichen Objekts geändert haben. `ChangeSignal.Notify()` repräsentiert zudem Eingaben, die von einem anderen Dienst gepflegt werden. Verwenden Sie `AsBinding()` für ein einzelnes Observable oder `Binding<T>(getter, inputs)` für eine Berechnung mit einem expliziten Array aus Signalen. Signale sind keine automatische Verfolgung beliebiger Skriptfelder. Wiederholte `AsBinding`-Aufrufe verwenden ein aktives Binding über einen schwachen Cache wieder, ohne einen Quellen-/Binding-Zyklus aufrechtzuerhalten.

Benachrichtigungs-Getter müssen schreibgeschützt sein und jede sich ändernde Eingabe auflisten. Ergebnisse werden nach Eingaberevisionen zwischengespeichert, einschließlich leerer optionaler Ergebnisse, und eine gemeinsame `Binding`-Instanz berechnet einmal für alle ihre Konsumenten. `Binding<T>::FromAttribute(attribute, inputs)` bindet ein bestehendes Attribut explizit in diesen Benachrichtigungsvertrag ein; unbekannte Abhängigkeiten, Zeit und der Ablauf schwacher Besitzer erfordern weiterhin passende Signale. Direkte `std::attribute<T>`-Bindings behalten ihr bestehendes Polling- und Fallback-Verhalten bei.

Wiederholte Benachrichtigungen werden in einer nativen Dirty-Source-Warteschlange zusammengefasst; jedes betroffene Widget wird pro Veröffentlichung einmal geweckt. `BindingUpdates.Batch(work)` unterstützt Verschachtelung und verschiebt GUI-Arbeit auf das nächste sichere Update; die Daten selbst ändern sich sofort. Bei einer Ausnahme in `work` werden Zuweisungen nicht zurückgerollt. `Context.Update`, `Application.Tick` und `Application.Run` können nicht innerhalb eines Batches ausgeführt werden. Die Widget-Konstruktion behält die reguläre Initialisierungs- und Kind-/Eltern-Lebenszyklusreihenfolge bei.

Die Warteschlange veröffentlicht, nachdem jeder Frame-Dienst seinen Snapshot erfasst hat. Die bestehende Widget-Synchronisierung liest die betroffenen Attribute; unveränderte berechnete Werte lösen keine Änderungs-Hooks aus und invalidieren keine nativen Eigenschaften. Frame-Snapshot-Eingaben benötigen Signale, die nach der Erfassung ausgesendet werden; nicht beobachtbare Frame-Daten sollten gewöhnliche dynamische Attribute verwenden. Programmatische Aktualisierungen lösen keine Benutzereingabeereignisse aus. `SetX`/`ClearX` trennen das vorherige Abonnement, und `IsXBound` behält seine Attributsemantik bei. Freigabe oder endgültiges Loslassen trennen Abonnements; Unmounten behält die Konfiguration bei. Fehlgeschlagene Getter bewahren den zuletzt übernommenen Wert und nutzen den bestehenden Lebenszyklus-Wiederholungspfad. `FromAttribute` erfasst die übergebene Attributkonfiguration; ein späteres Ersetzen des ursprünglichen Attributs ersetzt dieses Binding nicht. `FromAttribute` behält Fallback-Polling bei, sodass sich Standardattribute und native Stile unabhängig ändern können; das Ergebnis des übergebenen Getters wird weiterhin anhand der Benachrichtigungsrevisionen zwischengespeichert.

Dieselben Setter stehen in VS, generierten Buildern und VS-Code innerhalb von `.vswml` zur Verfügung. Bestehende `bind:`-Ausdrücke behalten ihre Polling-Semantik bei; `.vswcss` bleibt eine Stilebene. Benachrichtigungen und das Leeren der Warteschlange gehören auf den GUI-Besitzer-Thread.

```cpp
auto amount = VS::Gui::Observable<double>(0.25);
VS::Gui::ProgressBar bar = VS::Gui::ProgressBar::Create().Value(amount.AsBinding());

// Setters need a mutable value capture; read-only getters do not.
VS::Gui::BindingUpdates::Batch([amount]() mutable -> void
{
	amount.Set(0.4);
	amount.Set(0.6);
});
// The next Context.Update/Application.Tick commits 0.6 once.

array<VS::Gui::ChangeSignal> inputs = {amount};
VS::Gui::Binding<string> caption = VS::Gui::Binding<string>([amount]() -> string
{
	return to_string(amount.Get());
}, inputs);
VS::Gui::Text label = VS::Gui::Text::Create().Text(caption);
```

## Sammlungen, Navigation und Dialoge

`ListView` akzeptiert `ListItem`; `TreeView` akzeptiert verschachtelte `TreeItem`. Beide bieten Einzelauswahl über die Zeichenkette `SelectedKey`, `GetActualSelectedKey()`, `FindItem(key)`, `Select(key)`, `Activate(key)` sowie typisierte Ereignisse `SelectionChanged` / `ItemActivated`. Der Element-`Key` fällt auf `Id` und dann auf seinen Ordinalindex zurück; verwenden Sie für veränderliche Daten explizite stabile Schlüssel. Leere oder nicht passende Modelle wählen nichts aus. `Select` fordert eine schlüsselbasierte Auswahl an; `Activate` erfordert zusätzlich ein interaktives Element. Zeiger-Loslassen oder Enter/Leertaste aktiviert; Pfeiltasten und Pos1/Ende navigieren. Im Baum klappen Links/Rechts einen Zweig ein/aus oder betreten/verlassen ihn. `Expanded` unterstützt Attribute, `IsActuallyExpanded()` liest den aktuellen Kandidaten, und `ExpandedChanged(TreeItem,bool)` meldet Anforderungen. Das Einklappen bewahrt Kindinstanzen und deren eigene `Visibility`-Eigenschaften.

`TableView` verwendet `TableColumn` und `TableRow`. Eine Spalte besitzt `Key`, `ColumnWidth` (positive Pixel) und `Sortable`; eine Zeile hat eine gewöhnliche Widget-Zelle pro Spalte und einen stabilen Schlüssel. Code kann `SetColumns(array<TableColumn>)`, `SetRows(array<array<string>>)`, `GetCellText` / `SetCellText` und `SortBy(columnKey,ascending)` verwenden. Die Sortierung ist stabil, erfolgt nach ordinaler UTF-8-Textreihenfolge und bewahrt Zeilenidentitäten/Auswahl; sie leitet keine numerischen oder gebietsschemaspezifischen Sortierregeln ab. `AutoSort` ist standardmäßig `true` für Klicks auf Spaltenköpfe. Zu den Ereignissen gehören `ColumnClicked`, `Sorted`, `SelectionChanged` und `ItemActivated`. Dies ist eine Widget-Tabelle mit Einzelauswahl, optionaler Datenquellen-Virtualisierung und ohne Tabellenkalkulations-Bearbeitung. Massenaufrufe über `SetChildren` / `SetRows` vermeiden den Neuaufbau des Index nach jedem einzelnen Einfügen.

`ComboBox` akzeptiert `ListItem`-Kinder und bietet `SelectedKey`, `Open`, `Placeholder`, `DropDownHeight`, `Select`, `SetItems`, `GetList`, `RequestOpen` sowie Auswahl-/Öffnungsereignisse. Sie besitzt ihren Anzeigetext (`Text`) und nutzt den Text des ausgewählten Elements oder `Placeholder`. `TabView` akzeptiert `TabItem`-Seiten mit `Key`/`Title`. Eine ungebundene Anfangsauswahl wählt die erste aktivierte Seite; `Select` ändert sie und löst `SelectionChanged(TabView,string)` aus. Seiten bleiben gemountet; inaktiver Inhalt wird getrennt von der erstellten `Visibility` unterdrückt. Kopfzeilen unterstützen Links/Rechts/Pos1/Ende.

`Menu` enthält `MenuItem`, deren Kinder Untermenüs bilden. `Command` identifiziert eine Aktion; `Checkable` / `Checked` unterstützen abhakbare Aktionen. `Invoked` meldet den Befehl am Element und am Menü. Untermenüs nutzen Portale unterhalb/rechts, Tastaturnavigation und Escape; ein einziger Zeigerklick außerhalb schließt die gesamte aktive Kette und wird verbraucht. `Invoke`, `OpenMenu` und `CloseMenu` nutzen denselben Interaktionspfad wieder. Native Betriebssystemmenüs und Tastenkürzel-Registrierung sind separate Host-Aufgaben.

`Popup` bleibt standardmäßig nicht-modal. `Placement` akzeptiert `below`, `right` oder `center`; `MatchAnchorWidth` ist optional. `DismissOnEscape` kann das Schließen per Escape deaktivieren. `GetDismissReason()` liest `escape`, `outside` oder eine leere Zeichenkette bei expliziten Anforderungen. `Dialog` hat standardmäßig `Modal=true`, zentrierte Platzierung und `DismissOnOutside=false`. Verwenden Sie `Show()` und `Close(result)` in der bestehenden Anwendungsschleife; `Closed(Dialog,string)` meldet eine Schließanforderung bzw. ein Ergebnis. Es blockiert Hintergrund-Zeiger-/Tastaturfokus, begrenzt die Tab-Navigation und stellt berechtigten vorherigen Fokus wieder her. Es startet keine verschachtelte Ereignisschleife. Kandidaten für gebundenes `Open` behalten ihre Quelle und werden bei der nachfolgenden Synchronisierung wiederhergestellt.

Alle Steuerelemente verwenden die bestehenden Builder, Attribute, Ereignisse und ML/CSS. Builder nutzen `.OnClicked(handler)`; Instanzen nutzen `.AddClicked(handler)` und die entsprechenden `AddXxx`-Methoden. `SetChildren` auf zusammengesetzten Widgets zielt auf erstellten Inhalt ab; `GetChildren` / Elternabfragen behalten den tatsächlichen Baum bei, und `GetContentChildren` gibt den Container für den erstellten Inhalt zurück. Strukturelle Änderungen werden außerhalb von Gettern/Update-Hooks oder über `Context.Post` durchgeführt. Siehe das [vollständige Beispiel](../../../../Examples/CompositeControls/main.vs), sein [ML](../../../../Examples/CompositeControls/page.vswml) und [CSS](../../../../Examples/CompositeControls/page.vswcss). `Grid` verwendet standardmäßig gleich breite Spalten über `Columns` und unterstützt ab 0.6.1 responsive Tracks und Spans (`FGridTrack`, `FGridBreakpoint`, `column-tracks`/`row-tracks`, `ColumnSpan`/`RowSpan`); unabhängige Tabellenbreiten nutzen `TableColumn.ColumnWidth`.

`MenuItem.IsActuallyChecked()` liest den aktuellen Eingabekandidaten; aufeinanderfolgende Anforderungen schalten ihn um, bis die Synchronisierung ein gebundenes `Checked`-Modell wiederherstellt. `Dialog.Closed` verwendet einen Ergebnis-Snapshot, der vor `OpenChanged`-Callbacks aufgenommen wurde, einschließlich Callbacks, die den Dialog erneut öffnen.

Datengestützte Listen und Tabellen unterstützen automatische Virtualisierung mit fester Höhe: `ListView.SetVirtualItems(labels, rowHeight=28, overscan=2)` und `TableView.SetVirtualRows(rows, rowHeight=28, overscan=2)` erstellen bzw. recyceln nur Zeilen im Viewport. `SetVirtualItemText(index,text)` und `SetCellText(key,column,text)` aktualisieren gespeicherte Daten, einschließlich Zeilen außerhalb des sichtbaren Bereichs. `SetVirtualSource(keys,rowHeight,factory,overscan=2)` unterstützt benutzerdefinierte schlüsselbasierte Zeilen: Die Factory erhält `(string key, CollectionItem recycled)` und gibt dieselbe Zeile oder einen nicht angehängten Ersatz zurück (`TableView` erfordert `TableRow`). Sie muss den zum alten Schlüssel gehörenden Zustand vollständig zurücksetzen. `RefreshVirtualItems()` bindet sichtbare Zeilen neu; `SetVirtualOrder(keys)` bewahrt alle Schlüssel für externe Sortierung. Integrierte virtuelle Tabellen behalten stabile Textsortierung bei; benutzerdefinierte Quellen behandeln `ColumnClicked` und liefern ihre Reihenfolge.

`GetItemCount()` zählt logische Zeilen; `GetItems()`, `GetRealizedItemCount()` und `FindItem()` beschreiben realisierte Zeilen. Die Auswahl überdauert das Recycling; verwenden Sie `ScrollToItem(key)`, um einen Schlüssel außerhalb des sichtbaren Bereichs einzublenden. Fokussierte, gedrückte oder erfasste Zeilen bleiben realisiert, bis der Eingabebesitz endet. Die Realisierung läuft in der sicheren verzögerten Phase von `Context.Update`; Änderungen, die erstmals beim Layout entdeckt werden, werden beim nächsten Update realisiert. Zeilen haben eine feste Border-Box-Höhe und schneiden ihren Inhalt ab; benutzerdefiniertes Zeilen-Padding muss in diese Ausdehnung passen. Schlüssel sind nicht-leer/eindeutig, `overscan` liegt in `0..256`, und die gesamte Zeilenausdehnung ist auf 16.777.216 logische Pixel begrenzt. Quellenersatz/-sortierung darf nicht innerhalb der Factory oder eines Getters erfolgen. Factory-Fehler breiten sich aus und können bei einem späteren Update erneut versucht werden; zurückgegebene Zeilen übertragen ihren Besitz an die Ansicht. Bestehende erstellte Kinder, `SetItems` und `SetRows` behalten ihr ursprüngliches Widget-Lebensdauerverhalten bei. Virtuelle Zeilen mit variabler Höhe und `TreeView`-Virtualisierung (`SetVirtualTree`) werden ebenfalls unterstützt.

Eine `ScrollToItem`-Anforderung vor dem ersten Layout wird korrigiert, sobald der tatsächliche Viewport bekannt ist; ein späteres explizites Scrollen hat Vorrang.

## Kontext-Backend-Standards

Bei `VS::Gui::Context("", width, height)` über die standardmäßige Anwendungs-Factory-Brücke gewinnt ein explizites Konstruktor-Backend; andernfalls wird die Aufrufauswahl verwendet, gefolgt vom Anwendungs-/Umgebungs-Factory-Standard. Liefert keines von beiden eine Auswahl, fällt GUI auf `rmlui` zurück. Ein Host-Callback zur Backend-Abfrage, der eine leere Zeichenkette zurückgibt, lässt diese Ebene unspezifiziert; er deaktiviert den Dienst nicht. Explizites `auto` oder `none` bleibt explizit und wird nicht durch `rmlui` ersetzt. Eine Umgebungskonfiguration, die einen leeren Backend-Wert speichert, wird gemäß den allgemeinen Auswahlregeln zu `none` normalisiert. Eine benutzerdefinierte Host-Context-Factory verantwortet ihre eigene Behandlung von Backend-Namen.

<a id="context-callback-reentrancy"></a>

## Einschränkungen für Kontext-Callbacks

Halten Sie Änderungen an der `Context`-Konfiguration außerhalb von Callbacks, die beim Ersetzen von Themes, Frame-Diensten, Zeigerdiensten oder Texteingabediensten aufgerufen werden. Rekursive Konfiguration desselben `Context` wird abgelehnt. Verwenden Sie `Post`, um spätere Arbeit auf dem Besitzer-Thread einzuplanen.

## Desktop-Interaktionen, Steuerelemente, Multi-Window & Erweiterbarkeit (0.6.1)

- **Öffentliche Einstiegspunkte, Ressourcen-Snapshots & Plattformdienste (`GUI-01..06`, `PLAT-01..12`)**:
  - **C++ & Host**: `FContext::SwitchResourceSnapshot` und `FContext::SwitchResourceSnapshotAtomic` validieren erforderliche Ressourcen und Stylesheet-Ersetzungen vorab, bevor sie atomar übernommen werden (mit vollständigem Rollback im Fehlerfall), und ermöglichen so Hot-Reload externer `.vswcss`-Dateien ohne Skript-Neukompilierung (`GUI-27`). `FContext::SetFileDialogServices` routet asynchrone Öffnen-/Speichern-/Ordner-Dialoge nach Provider-Generation, Fenster-ID, Dialogtyp und `RequestId` und behandelt Abbruch, Fensterschließung sowie nicht verfügbare Provider sauber. `MakeRegisteredServiceFactories` leitet `ServiceConfiguration`/`ServiceResources` weiter und berücksichtigt die `ReadResource`-Priorität. `FContext::RegisterCommand` erzwingt die Lebensdauer von Befehls-Callbacks und stellt sicher, dass ein abgelaufener schwacher `Scope` niemals zu einem fensterweiten Geltungsbereich herabgestuft wird.
  - **Skript (`VS::Gui`)**: `Context::ShowFileDialog(FileDialogOptions, callback)` liefert `FileDialogResult` (`RequestId`, `Kind`, `Status`, `Paths`, `FilterIndex`, `Error`); Widgets empfangen Mehrfachdatei-`DropFiles` (mit optionalen logischen Koordinaten, Fenster-Fallback und Modal-Scoping). `Context` bietet außerdem `RegisterCommand`, `UnregisterCommand`, `ExecuteCommand`, `OpenContextMenu`, `GetContextMenuTarget` sowie Desktop-Plattformabfragen/-aktionen (`HasClipboardFormat`, `SetClipboardFiles`/`GetClipboardFiles`, `GetWindowState`, `MaximizeWindow`, `RestoreWindow`, `SetWindowFullscreen`, `GetDisplayScale`, `GetSystemTheme`, `IsReducedMotionEnabled`/`IsHighContrastEnabled`, `OpenLocalFile`, `RevealLocalFile`, `GetSupportedPrintFormats`, `PrintFile`, `ShowNotification`, `DismissNotification`, `StartFileDragOut`, `CaptureInspectorSnapshotJson`).
- **Verifizierte Mehrfachauswahl, Fokus, Animationen & Formular-Steuerelemente (`GUI-07..12`)**:
  - `ListView`, `TableView` und `TreeView` bieten alle verifizierte virtualisierte Mehrfachauswahl (`SelectionMode` = `"single"`/`"multiple"`, `SelectedKeys`, `GetActualSelectedKeys()`, `SelectedKeysChanged`), gestützt durch das logisch schlüsselbasierte `FMultiSelectionModel` unter Wahrung der `SelectedKey`-Kompatibilität für Einzelauswahl.
  - Widgets unterstützen `label-for` (`LabelFor`), lokales `tab-index` (`TabIndex`), modales `initial-focus`/`default-action`/`cancel-action`, `ResolveDescription` und tastaturfokus-gesteuerten `ToolTip` (`OpenOnFocus`). Zu den Steuerelementen zählen dreistufige `CheckBox` (`ThreeState`, `Indeterminate`, `IndeterminateChanged`), unbestimmte `ProgressBar` (`Indeterminate`), durchsuchbare `ComboBox` (`Searchable`) und `FormField`. Animationen unterstützen `OnComplete` (`AnimationOutcome::Completed` / `Cancelled` / `Replaced`).
- **Tabellen, Virtualisierung, responsives Raster, Gesten & Workbench (`GUI-13..21`)**:
  - `TableView` ergänzt Spaltengrößenänderung/-Neuanordnung, Inline-Zellenbearbeitung (`Editable`, `TableCellEditEvent`), typisierte Sortierung, Filterung (`SetFilterText`, `SetRowFilter`, `ClearFilter`, `GetFilteredRowCount`), Gruppierung (`GroupBy`, `TableGroupHeader`) und fixierte Spalten (`Pinned`, `PinColumn`, `IsColumnPinned`, `GetPinnedColumns`).
  - Virtualisierung ergänzt Zeilen mit variabler Höhe, `TreeView`-Virtualisierung (`SetVirtualTree`, `VirtualTreeNode`, `VirtualTreeData`) und deklarative ML-Sammlungsattribute (`bind:items`, `item-template`, `row-height`, `overscan`).
  - `Grid` ergänzt responsive Tracks und Spans (`FGridTrack`, `FGridBreakpoint`, `ColumnTracks`, `RowTracks`, `Breakpoints`, `ColumnSpan`/`RowSpan`).
  - 2D-Transformationsanimationen (`FTransform2D`) beinhalten inverses Hit-Testing; `ImagePreview` unterstützt Touch-Pinch/Drehen (`PinchGesture`); VSWCSS unterstützt deklaratives `transition` (`FStyleTransition`). Weitere Steuerelemente sind `DatePicker`, `TimePicker`, `ColorPicker`, `RichText` (`TextSpan`), `ToolBar`, `StatusBar`, `DockPanel` und `DockWorkspace` (`SerializeLayout`/`RestoreLayout`).
- **Multi-Window, Drag-and-Drop, Barrierefreiheit, Tooling, Bilder & Erweiterungen (`GUI-22..29`, `PLAT-03/05`, `IMG-01/02`)**:
  - Multi-Window-`Gui::FApplication` (`CreateWindow`, `CloseWindow`, `GetContext(windowId)`, `GetWindowCount`, `CreateTrayIcon`) und Skript-`Application::CreateWindow`/`CloseWindow`/`GetContextByWindowId`.
  - Fensterinternes Zeiger-/Tastatur-Drag-and-Drop (`FInWindowDragDropSession`, `MoveItemByKey`) und fensterübergreifende Panel-Migration (`FCrossWindowPanelMigrator`).
  - Barrierefreiheits-Semantik-Snapshot (`FContext::CaptureAccessibilitySnapshot`, `PerformAccessibilityAction`) und Win64-COM-UI-Automation-Brücke (`FWin32UiaBridge`, gibt auf Nicht-Windows `gui.uia_unavailable` zurück).
  - Schreibgeschützte Inspektor-Snapshots (`FContext::CaptureInspectorSnapshot`, `gui-preview --inspect`) sowie deterministische Regressionsaufzeichnung/-wiedergabe (`FGuiRecorder`, `FGuiReplayer`).
  - Dynamische `vs-gui-*`-Erweiterungsbrücke (`VeroScriptGuiExtensionBridge.h`: `FGuiExtensionHostBridge`, `FGuiExtensionRegistry`, `veroscript_gui_extension_query`), gemeinsames Zeichnen externer Texturen (`VeroScriptGuiExternalTexture.h`: `FExternalTextureSurface`, `FPaintContext::DrawTexture`), Aufwecken schlafender Host-Schleifen (`FContext::SetWakeupCallback`), statische Host-SVG-Dekodierung (`IMG-01`), Wiedergabeuhr für animierte GIFs (`FAnimatedImagePlayer`, `IMG-02`) sowie Unicode-17.0.0-UAX-#29-O(1)-Graphem-Cluster-Bearbeitung (`FONT-01`).

<!-- docs-navigation -->

---

[GUI](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/Framework.md) · [de-DE](Framework.md) · [es-ES](../../es-ES/Reference/Framework.md) · [fr-FR](../../fr-FR/Reference/Framework.md) · [it-IT](../../it-IT/Reference/Framework.md) · [ja-JP](../../ja-JP/Reference/Framework.md) · [ko-KR](../../ko-KR/Reference/Framework.md) · [pt-BR](../../pt-BR/Reference/Framework.md) · [ru-RU](../../ru-RU/Reference/Framework.md) · [zh-CN](../../zh-CN/Reference/Framework.md) · [zh-TW](../../zh-TW/Reference/Framework.md)
