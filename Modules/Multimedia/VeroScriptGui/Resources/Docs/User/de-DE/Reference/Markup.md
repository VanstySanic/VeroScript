# VSWML und VSWCSS

> Diese Seite beschreibt den nativen Loader `FMarkupProgram`. Informationen zu gewöhnlichen VS-Importen, Annotations-Schema, generierten Buildern, benutzerdefinierten Eigenschaften/Ereignissen und typisierten Factories finden Sie im [Framework-Leitfaden](Framework.md). Die nachfolgenden Einschränkungen des nativen Adapters gelten für diese Lade-API.

Verwenden Sie die öffentliche API in `VeroScriptGuiMarkup.h`, um Markup in einen `FWidget`-Baum mit typisierten Eigenschaften und gerouteten Ereignissen zu laden und diesen anschließend an einen bestehenden Kontext anzuhängen. Text, Schriftarten, Bilder, benutzerdefiniertes Zeichnen und Basis-Steuerelemente werden unterstützt. Der native Loader registriert standardmäßig nur `Widget`; nutzen Sie den Schema-fähigen VS-Kompilierungspfad für die integrierte Steuerelementbibliothek und ihre typisierten Eigenschaften/Ereignisse oder stellen Sie explizit native Typ-Factories bereit. Das Markup-Format erfordert kein bestimmtes Layout- oder Grafik-Backend.

## Laden

```cpp
#include "VeroScriptGuiMarkup.h"
#include <utility>

bool LoadMarkupUi(const std::string& Entry,
				  std::shared_ptr<VeroScript::Gui::FWidget>& OutRoot,
				  std::string& Error)
{
	using namespace VeroScript;
	Gui::FMarkupSource Source;
	Gui::FMarkupDiagnostic Diagnostic;
	if (!Gui::ReadMarkupFile({}, Entry, Source, Error))
	{
		return false;
	}
	Gui::FMarkupCompileOptions Options;
	Options.Read = Gui::ReadMarkupFile;
	auto Program = Gui::FMarkupProgram::Compile(Source, Options, Diagnostic);
	if (!Program)
	{
		Error = Diagnostic.Format();
		return false;
	}
	auto Root = Program->Create({}, Diagnostic);
	if (!Root)
	{
		Error = Diagnostic.Format();
		return false;
	}
	OutRoot = std::move(Root);
	Error.clear();
	return true;
}
```

Hängen Sie die zurückgegebene Wurzel mit `SetRoot` an einen bestehenden `FContext` an und schließen Sie ein erfolgreiches `Update` ab, bevor Sie rendern. Die Ladefunktion selbst erstellt weder Fenster noch Gerät oder Backend.

Der Host wählt den Einstiegspfad. Interne `src`-Verweise werden relativ zur deklarierenden Datei aufgelöst, unabhängig vom Arbeitsverzeichnis. Ein benutzerdefinierter `FMarkupReader` kann stattdessen opake Modul-/Ressourcenidentitäten verwenden. `GetDependencies` liefert unveränderliche Quell-Snapshots, die vom Frontend gelesen wurden; transitive VS-Importe bleiben in der Verantwortung von Core. Die Kompilierung benötigt weder Fenster noch GPU. Jeder `Create`-Aufruf erzeugt unabhängige Widgets und Skriptzustände. Instanzen überleben das kompilierte `Program`. Das Neuladen bzw. Neukompilieren über `FMarkupProgram::Create` erfolgt explizit und bietet weder automatisches Hot-Reload noch Zustandsmigration; für Hot-Reload externer `.vswcss`-Dateien über Kontexte hinweg ohne Neukompilierung von Skripten verwenden Sie `FContext::SwitchResourceSnapshotAtomic`.

Als Zeichenketten übergebene Dateisystempfade sind UTF-8. Wenn MSVC-Quellen oder generierte Makrodefinitionen Nicht-ASCII-Pfade enthalten, kompilieren Sie diese Quellen mit `/utf-8`.

## Markup und Komponenten

- UTF-8, genau eine Wurzel, groß-/kleinschreibungssensitive XML-artige Syntax, Attribute in Anführungszeichen, Kommentare, CDATA, fünf benannte XML-Entitäten sowie numerische Entitäten. `bind:` und `on:` sind integriert; deklarieren Sie kein `xmlns`.
- Jedes registrierte Widget kann die reguläre Instanzwurzel sein. Jedes Widget kann mehrere Kinder enthalten; gepaarte und selbstschließende Tags sind gleichwertig.
- Wurzeldirektiven: mehrere `import`/`style`, höchstens ein `script`. `.vswml`-Importe müssen Komponenten enthalten; `.vs`-Importe enthalten Skripte. Stile akzeptieren `src` oder Inline-Inhalt. Direktiven innerhalb von Widgets werden abgelehnt.
- Ursprüngliche Eigenschaftsnamen und Marks funktionieren gleichermaßen, etwa `Width`/`width`, `HitTest`/`hit-test`; doppelte Schreibweisen für dieselbe Eigenschaft werden abgelehnt. ML reserviert kleingeschriebenes `id` und `class`; Werte unterscheiden zwischen Groß- und Kleinschreibung.
- Gewöhnliche Attribute sind feste Literale. `bind:gap="ReadGap"` oder `bind:gap="{ Count + 1 }"` installiert einen Getter. `on:pointer-down="Increment"` oder `on:pointer-down="{ Count = Count + 1; }"` installiert einen Handler. Code in geschweiften Klammern nutzt normale VS-Ausdrücke/-Anweisungen.

```xml
<Widget id="root">
    <import src="card.vswml" />
    <style src="page.vswcss" />
    <preview-card id="first"><Widget Height="20px" /></preview-card>
    <PreviewCard id="second" />
</Widget>
```

```xml
<!-- card.vswml -->
<component type="Demo::PreviewCard" mark="preview-card" base="Widget">
	<template><Widget id="content" Height="40px" /></template>
	<style>:root { padding: 8px; } #content { background-color: #4080c0; }</style>
</component>
```

`type` ist der qualifizierte VS-Typname; dessen Kurzname und das optionale `mark` dienen als Tags. Eine Komponente besitzt genau ein `template`. `base` darf auf eine importierte ML-Komponente oder eine registrierte native Factory verweisen. Templates/Stile werden von der Basis- zur abgeleiteten Komponente erweitert; rekursive Templates/Vererbungen werden abgelehnt. Hierbei handelt es sich um Frontend-Template-Vererbung, nicht um das vollständige beliebige VS/ML-Klassenexport-/-Vererbungsprotokoll.

Komponenten-Templates besitzen private ID-, Stil- und Skript-Geltungsbereiche. Seiten sehen Komponentenwurzeln, nicht deren Interna. `FMarkupProgram::Find(componentRoot, "content")` fragt den Geltungsbereich der Komponente ab. Kinder, die an einer Verwendungsstelle angehängt werden, behalten ihren deklarierenden Geltungsbereich bei. Bereits vorhandene interne Kinder nativer Factories sind ebenfalls privat. Beliebige native `AddChild`-Aufrufe nach der Erstellung fügen nicht automatisch eine ML-Geltungsbereichsmitgliedschaft hinzu. Doppelte IDs schlagen fehl, einschließlich atomarer ID-Änderungen.

## Stile und Eigenschaften

```css
:root { --space: 8px; layout: vertical; padding: 12px; gap: var(--space); }
preview-card { height: 80px; background-color: #203040; }
#first { padding: 10px 12px; }
Widget > .accent { width: 50%; }
preview-card:hover { background-color: #4080c0; }
```

Selektoren: ursprünglicher Typ/Mark, `*`, `.class`, `#id`, zusammengesetzte Selektoren, Nachfahren, `>`, Kommalisten; Zustände: `:root`, `:hover`, `:active`, `:focus`, `:focus-within`, `:disabled`, `:checked`, `:read-only`. Zustände werden bei `Update` nach dem Eingabe-Dispatch aktualisiert. Leiten Sie normalisierte Platform-Abbruch-, Fokus-/Lebenszyklus- und Reset-Ereignisse weiter; ein Eingabe-Reset löscht den GUI-Zustand.

Priorität: Standard → Theme → Template-Stile → Verwendungsstile → lokales Literal/Getter. Innerhalb eines Geltungsbereichs werden ID-, Klassen-/Zustands- und Typspezifität und danach die Quellreihenfolge verglichen. Die Geltungsbereichspriorität hat Vorrang vor der bereichsübergreifenden Spezifität. `FMarkupProgram::SetTheme` setzt bzw. entfernt das Theme der Instanzlaufzeit. `SetClasses`/`SetId` wirken beim nächsten Update. In CSS werden nur stilfähige Eigenschaften akzeptiert. Basiseigenschaften bieten Getter-Bindings. Der Compiler verwendet `GuiProperty`-Schemas, um einfache Werte von bindbaren Attribut-Eigenschaften konkreter Steuerelemente zu unterscheiden.

| Ursprüngliche Namen | CSS-Marks | CSS erlaubt |
| --- | --- | --- |
| Width, Height, Padding, Gap | width, height, padding, gap | Ja |
| Layout, Visibility, Opacity, Background | layout, visibility, opacity, background-color | Ja |
| HitTest, Enabled, Focusable | hit-test, enabled, focusable | Nein; nur ML-/lokale Konfiguration |

Längen akzeptieren Zahlen, `px`/`dp`, Prozentwerte und `auto`, vorbehaltlich der Validierung der jeweiligen Eigenschaft. Padding akzeptiert ein bis vier nicht-negative Pixellängen. Background akzeptiert hexadezimales RGB/RGBA, `rgb`/`rgba` sowie grundlegende benannte Farben und konvertiert codiertes sRGB in natives lineares RGBA. Das Parsing ändert nicht das Prozessgebietsschema. Benutzerdefinierte Eigenschaften erben die berechneten Werte ihres Elternelements und unterstützen `var(--name, fallback)` mit verschachteltem Fallback. Fehlende Variablen, Zyklen und ungültige Ergebnistypen melden Quellpositionen. Die Variablenvererbung gilt innerhalb einer ML-Laufzeit; getrennt erstellte Bäume teilen Variablen nicht implizit. Typografie vererbt sich wie unten beschrieben; andere gewöhnliche Eigenschaften übernehmen keine HTML-Vererbungsregeln.

Nicht unterstützte Selektoren, beliebiges RCSS, `!important`, `@`-Regeln und `@keyframes`/Keyframe-CSS-Animationen werden diagnostiziert (deklaratives VSWCSS-`transition` wird ab 0.6.1 unterstützt). Unbekannte Steuerelemente/Eigenschaften/Ereignisse und rohe Textknoten sind Fehler. `Set` ersetzt einen lokalen Getter; `Clear` entfernt die lokale Quelle und legt den aktuellen Stil/Standard frei, ohne einen alten Getter wiederherzustellen. Getter-Fehler lassen das Update fehlschlagen.

## Optionale VS-Skripte

Bauen Sie mit `-DVEROSCRIPT_GUI_SCRIPTING=ON` und linken Sie `VeroScript::GuiScript`. Es verwendet das `VeroScriptCpp`-Ziel eines Hosts wieder oder findet das passende C++-Runtime-SDK über `CMAKE_PREFIX_PATH`. Statisches Markup und Stile benötigen keine Core-Abhängigkeit. Konfigurieren Sie `FMarkupScriptOptions.Engine` wie für gewöhnliche VS-Einbettung und übergeben Sie dann `MakeMarkupScriptFactory(options)` an `Program->Create`.

```xml
<Widget>
    <script><![CDATA[
    public:
        int64 Count = 0;
        @GuiMethod(Mark = "increment")
        void Increment()
        {
            Count = Count + 1;
        }
    ]]></script>
    <Widget id="bar" Height="32px"
            bind:width="{ VS::Gui::Length::Percent(20 + cast&lt;double&gt;(Count % 8) * 10) }"
            on:pointer-down="increment" />
</Widget>
```

Ein Inline-Skript enthält Klassenmember. Seiten erhalten ein unabhängiges Zustandsobjekt; Komponentenzustand leitet von `VS::Gui::Widget` ab und verweist auf die bestehende native Komponentenwurzel. Zuerst wird der gesamte Baum aufgebaut, dann der Skriptzustand konstruiert und anschließend werden Getter/Ereignisse installiert. Konstruktoren können initialisierte `elements` abfragen, aber Layout und Mount sind noch nicht abgeschlossen. Bindings aktualisieren sich bei jedem `Update` gemäß den regulären Cache-/Abhängigkeits-/Schreibschutzregeln von Gui.

Eine gewöhnliche Seite kann stattdessen `<script src="logic.vs" type="App::Logic" />` verwenden. Der generierte `context` ist eine Instanz dieser Klasse. Öffentliche unqualifizierte Member werden darauf aufgelöst, lokale Variablen verdecken normal, und die VS-Zugriffsregeln gelten weiterhin. Zustandslose Ausdrücke funktionieren ohne Skriptblock. Hosts können als drittes Argument von `Create` einen `IMarkupScriptContext` anstelle eines Skriptblocks übergeben; beides zusammen ist nicht zulässig. Komponenten verwenden ihren eigenen Kontext.

Integrierte Namen sind `self`, `context`, `elements`; Handler erhalten zusätzlich `sender`, `event`, `arg0`/`arg1`. Der Inline-Kontext ist der aktuelle Zustand; das `this` einer Komponente stellt die Basis-Methoden `GetX`/`SetX`/`ClearX` bereit. `elements.Find(id)` kann `null` zurückgeben; `Require(id)` schlägt fehl, wenn die ID fehlt. Views halten Widgets schwach. Benannte Getter-/Handler-Methoden erfordern `@GuiMethod`; ursprünglicher Name und optionales Mark funktionieren beide. GUI-Annotationsnamen und ihre Optionsnamen ignorieren ASCII-Groß-/Kleinschreibung. Core-Annotationsnamen unterscheiden standardmäßig zwischen Groß- und Kleinschreibung; die Reflexion `find_arguments(name)` nutzt weiterhin die exakte gespeicherte Schreibweise. Mark-Werte unterscheiden weiterhin zwischen Groß- und Kleinschreibung. Geroutete Handler akzeptieren keine Argumente, `Event`, einen `Widget`-Sender oder Sender plus `Event`; inkompatible/mehrdeutige Signaturen schlagen fehl. Geroutete Handler geben `void` zurück. Benutzerdefinierte `GuiEvent`-Delegaten bewahren über den Compiler-Pfad ihre deklarierten Parameter- und Rückgabetypen.

`Event` stellt `Target`/`CurrentTarget`, `X`/`Y`/`DeltaX`/`DeltaY`/`Pressure`, `Type`/`Key`/`ScanCode`/`Button`/`Modifiers`/`Buttons`, `PointerId`/`DeviceId`/`WindowId`/`TimestampNanoseconds`, `Text`/`SelectionStart`/`SelectionLength` sowie `Repeat`/`Synthetic` bereit. Numerische Werte folgen den Platform-Verträgen. `StopPropagation`, `StopImmediatePropagation` und `PreventDefault` sind nur während des synchronen Dispatch gültig. Ein beibehaltenes Ereignis hält Eingabedaten und schwache Widget-Referenzen, keinen ausgeliehenen nativen Stack-Frame.

Normale Ausdrücke der Standardbibliothek funktionieren: Nach dem Import von `attribute.vs` liest `{ Value.get() }` ein `std::attribute<double>`, und ein Ereignis kann `Value.set(...)` für das nächste Update aufrufen. Lokalisierung/Formatierung verwendet gewöhnliche VS-Aufrufe und die Core-Dienste des Hosts; `Text` und bearbeitbare Steuerelemente stehen zur Verfügung; es gibt keine implizite ML-Lokalisierungsschlüssel-Syntax. Binden Sie Text an normale Core-Lokalisierungs-/-Formatierungsaufrufe.

ML-Importdirektiven nutzen den übergebenen Reader; `ReadMarkupFile` löst nur dateisystemrelative Verweise auf. Um eine Standardbibliothek über ML zu importieren, stellen Sie einen Reader bereit, der sie auflöst, oder führen Sie den normalen Core-Import in einer externen VS-Datei durch. Core-Importsuch-Einstellungen ändern den ML-Reader nicht implizit.

Die Engine-Konfiguration behält ihre regulären Lebensdaueranforderungen für die Einbettung bei. Bestehende `ModuleEnvironment`-Kataloge werden mit den Bindings von Gui kombiniert, ohne die veröffentlichte Umgebung zu verändern; Identitäts-/Namenskonflikte sind Fehler. Kompilierung, Erstellung, Aufrufe und Zerstörung sind Operationen des Besitzer-Threads. Wird Skriptzustand endgültig auf einem anderen Thread freigegeben, rufen Sie vor dem Herunterfahren des Hosts `CollectMarkupScripts` auf seinem Erstellungs-Thread auf.

Native Factories müssen auf dem Besitzer-Thread frische Widgets zurückgeben, einschließlich aller Nachfahren; bereits initialisierte oder bereits im ML-Besitz befindliche Knoten werden abgelehnt. In Binding-Ausdrücken/-Blöcken sind `self`, `context`, `elements`, `sender`, `event`, `arg0` und `arg1` reserviert. Lokale Variablen, Lambda-Parameter, `foreach`/`catch`-Bindings und lokale Typaliase dürfen sie nicht neu deklarieren.

## Unterstützter Funktionsumfang

`GuiWidget`/`GuiProperty`/`GuiEvent`-Schemas, Builder, gebackene Artefakte, direkte ML-Importe und CLI-Vorschau sind verfügbar. Basis-, Sammlungs- und Navigations-Steuerelemente werden bereitgestellt, einschließlich modaler Dialoge. Optionale Editor-Begleiter sind separat dokumentiert. Die GUI-fähige CLI registriert `gui-check`/`gui-compile`/`gui-preview`; Befehle und typisierte Factories sind im [Framework-Leitfaden](Framework.md) beschrieben. Nicht unterstützte Funktionalität fällt nicht stillschweigend auf HTML/RML zurück.

Verwenden Sie [Zähler-Markup](../../../../Examples/Markup/counter.vswml), [Komponenten-Markup](../../../../Examples/Markup/card.vswml) und [gemeinsames Stylesheet](../../../../Examples/Markup/layout.vswcss) als Eingaben. Diese Beispiele sind in der integrierten Resources-Dokumentation enthalten; gehen Sie nicht davon aus, dass ein funktionales SDK-Archiv ein Beispielverzeichnis enthält.

## Einen Kandidaten validieren oder ein Stylesheet aus C++ ersetzen

<a id="native-gui-validation"></a>

Verwenden Sie ein GUI SDK, dessen `VeroScriptGuiContext.h` `ValidateCandidate` und `ReplaceStyleSheet` deklariert. Rufen Sie auf dem inaktiven GUI-Besitzer-Thread `ValidateCandidate` am aktiven `FContext` auf. Bereiten Sie Ihren Kandidaten in einem separaten Kontext vor und rufen Sie auf diesem Kontext `Update` auf, um sein Layout zu prüfen. Der aktuelle Baum und seine Abonnements sind während des Callbacks schreibgeschützt. Eigenschaftslesevorgänge am aktiven Baum liefern übernommene Werte, einschließlich geerbter Eigenschaften. Eine Eigenschaft ohne übernommenen Wert meldet `gui.binding_uninitialized`. Die Rückgabe von `false` lehnt den Kandidaten ab. Wechseln Sie nach erfolgreicher Validierung selbst zum neuen Kontext.

Für eine reine Stilaktualisierung kompilieren Sie den Ersatz je nach Bedarf mit `FStyleSheet::Compile` oder `CompileTyped` unter Verwendung der ursprünglichen Quellidentität. Rufen Sie `FContext::ReplaceStyleSheet(scope, sourceIdentity, replacement, error)` mit dem Deklarations-Geltungsbereich der Zuordnung auf. Für einen Markup-Geltungsbereich erhalten Sie diesen von dessen Wurzel über `GetDeclarationScope()`. Geltungsbereich und Identität müssen genau ein angehängtes Stylesheet eindeutig bezeichnen. Die Methode validiert die Ersatzkaskade, bevor sie sie akzeptiert, sodass ein abgelehntes Stylesheet das aktuelle unverändert lässt. Rufen Sie nach Erfolg `Update` vor dem Rendern auf. Die bestehenden Widgets werden wiederverwendet, und es gelten die regulären Layout- und Fokusregeln.

## Text, Schriftarten, Bilder und Zeichnen

`Text` ist literales UTF-8 und wird niemals als RML interpretiert. Verwenden Sie `Text="..."` oder ein Zeichenketten-Attribut-Binding; roher ML-Body-Text und gemischtes Inline-Markup bleiben nicht unterstützt. Schriftfamilie/-größe/-stärke/-stil, Textfarbe/-ausrichtung, Leerraum, Auslassungspunkte, Zeilenhöhe, Zeichenabstand, Richtung und Sprache erben vom Elternelement, sofern nicht lokal konfiguriert. `Direction` legt die Absatz-Basisrichtung fest: `auto`/`ltr`/`rtl`. `auto` verwendet das erste starke Zeichen jedes Absatzes mit `LTR` als Fallback; `Language` wählt die Shaping-Sprache und überschreibt die automatische Richtung nicht. RmlUi ordnet gemischtrichtungsabhängige Läufe an und bewahrt dabei logische UTF-8-Werte und Codepunkt-Auswahl-Offsets. ML `Direction="auto" Language="ar"` und CSS `direction: auto; language: ar;` nutzen dieselben Eigenschaften; Links-/Rechtsausrichtung bleibt physisch.

Siehe [GUI-Framework-Verträge — Text, Schriftarten, Bilder und Zeichnen](Framework.md#image-resources).

Integrierte Bild- und Textinhalte gehen Kind-Widgets im Standardlayout voraus, in der Reihenfolge Bild/Text/Kinder; das Ändern von Eigenschaften oder Neuaufbauen des Baums bewahrt diese Reihenfolge.

Die Getter für `Image`, `BackgroundImage` und `MaskImage` geben sowohl für literale als auch für gebundene Werte aufgelöste Identitäten/URLs zurück, sodass das Weiterreichen an ein anderes Modul die Ressourcenherkunft bewahrt.

Siehe [GUI-Framework-Verträge — Text, Schriftarten, Bilder und Zeichnen](Framework.md#compositor-properties).

[Framework](Framework.md)

| Eigenschaft | CSS-Mark | Stil |
| --- | --- | --- |
| Text, Image | text, image | Nein |
| FontFamily, FontSize, FontWeight, FontStyle | font-family, font-size, font-weight, font-style | Ja |
| TextColor, TextAlign, WhiteSpace, TextOverflow | color, text-align, white-space, text-overflow | Ja |
| LineHeight, LetterSpacing, Direction, Language | line-height, letter-spacing, direction, language | Ja |
| CornerRadius, ClipContent | border-radius, clip-content | Ja |
| BorderWidth, BorderColor | border-width, border-color | Ja |
| Cursor | cursor | Ja |
| BackgroundImage, MaskImage, BoxShadow | background-image, mask-image, box-shadow | Ja |
| Transform, Filter, BackdropFilter | transform, filter, backdrop-filter | Ja |

Siehe [GUI-Framework-Verträge — Text, Schriftarten, Bilder und Zeichnen](Framework.md#native-resource-services).

Cursor: `VS::Gui::Cursor`; ML `Cursor="pointer"`; CSS `cursor: pointer`. Er wird vererbt und unterstützt Attribut-Bindings. `Auto` wählt das Steuerelementverhalten, `None` blendet den Cursor aus. Siehe [Framework](Framework.md) für Zeigerdienste und Fenstergrenzbenachrichtigungen.

## Deklarative Sammlungen, Übergänge und Hot-Reload externer CSS-Dateien (0.6.1)

- **Deklarative virtualisierte Sammlungen**: `ListView`, `TableView` und `TreeView` unterstützen die deklarativen ML-Sammlungsattribute `bind:items`, `item-template`, `row-height` und `overscan` zusammen mit Mehrfachauswahl-Attributen (`selection-mode`, `selected-keys`, `on:selected-keys-changed`).
- **Fokus, Beschriftungen und modale Attribute**: Widgets akzeptieren `label-for`, lokales `tab-index` sowie modales `initial-focus`, `default-action` und `cancel-action`. `Grid` akzeptiert `column-tracks`, `row-tracks` und `breakpoints` in ML und VSWCSS.
- **Deklarative VSWCSS-Übergänge und Hot-Reload externer CSS-Dateien**: VSWCSS unterstützt `transition` (`FStyleTransition`) für animierbare Präsentationseigenschaften (einschließlich 2D-`transform`). Externe `.vswcss`-Stylesheets, die über `<style src="..." />` referenziert werden, können über `FContext::SwitchResourceSnapshot` / `FContext::SwitchResourceSnapshotAtomic` neu kompiliert und über einen oder mehrere Kontexte hinweg ausgetauscht werden, ohne Skripte neu zu kompilieren.

<!-- docs-navigation -->

---

[GUI](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/Markup.md) · [de-DE](Markup.md) · [es-ES](../../es-ES/Reference/Markup.md) · [fr-FR](../../fr-FR/Reference/Markup.md) · [it-IT](../../it-IT/Reference/Markup.md) · [ja-JP](../../ja-JP/Reference/Markup.md) · [ko-KR](../../ko-KR/Reference/Markup.md) · [pt-BR](../../pt-BR/Reference/Markup.md) · [ru-RU](../../ru-RU/Reference/Markup.md) · [zh-CN](../../zh-CN/Reference/Markup.md) · [zh-TW](../../zh-TW/Reference/Markup.md)
