# 24: Sammlungen, Navigation und Dialoge verwenden

Öffnen Sie das mitgelieferte GUI-Beispiel, wählen Sie Einträge aus, sortieren Sie eine virtuelle Tabelle und geben Sie ein Ergebnis aus einem modalen Dialog zurück. Das Beispiel enthält 10.000 Listeneinträge und Tabellenzeilen, realisiert jedoch nur die sichtbaren Zeilen im Viewport.

## 1. Vorbereiten

Verwenden Sie eine passende Desktop-Runtime und behalten Sie das mitgelieferte Verzeichnis `Vm/` bei. Installieren und aktivieren Sie im Übungsprojekt `vs-gui` sowie die Pakete, die die ausgewählten Anbieter bereitstellen. Diese Übung nutzt `sdl3` für Plattform und Grafik, `rmlui` für GUI, `stb` für Bilder sowie `font-backend` für Schriftarten und Textlayout. Behalten Sie die Anbieterressourcen im Projekt.

Kopieren Sie alle drei verlinkten Dateien in dasselbe beschreibbare Projektverzeichnis: [main.vs](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Examples/CompositeControls/main.vs), [page.vswml](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Examples/CompositeControls/page.vswml) und [page.vswcss](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Examples/CompositeControls/page.vswcss). Behalten Sie deren Namen und relatives Layout bei. Öffnen Sie ein Terminal in diesem Verzeichnis.

## 2. Prüfen

Die folgenden Befehle setzen das Zeitlimit des Kompilierungsprozessors auf 20 Sekunden; Anweisungslimits und andere Host-Richtlinien gelten weiterhin. Passen Sie diese Budgets an Projekt und Host an. Eine erfolgreiche Prüfung liefert Null zurück, ohne ein Fenster zu öffnen oder `main` auszuführen.

```sh
veroscript --compiler-timeout 20000 --platform-backend sdl3 --graphics-backend sdl3 --gui-backend rmlui --image-backend stb --font-backend font-backend --text-layout-backend font-backend gui-check main.vs
```

## 3. Ausführen und interagieren

Zeigen Sie den Skript-Einstiegspunkt mit denselben Optionen in der Vorschau an. Er ruft `Application.Run()` auf; schließen Sie das Fenster zum Beenden. `--frames` wird nur für ML-Vorschau-Einstiegspunkte akzeptiert; bei diesem `.vs`-Einstiegspunkt führt es zu einem Aufruffehler.

```sh
veroscript --compiler-timeout 20000 --platform-backend sdl3 --graphics-backend sdl3 --gui-backend rmlui --image-backend stb --font-backend font-backend --text-layout-backend font-backend gui-preview main.vs
```

Wählen Sie in `ListView` und `TreeView` eine Zeile aus und navigieren Sie mit den Pfeiltasten. Ändern Sie die `ComboBox`-Auswahl und wechseln Sie die `TabView`-Seiten. Klicken Sie auf eine Tabellenüberschrift, um deren Text zu sortieren; die Sortierung erfolgt ordinal nach UTF-8, sodass numerisch aussehender Text nicht numerisch sortiert wird. Öffnen Sie das Menü „File“ und dessen Dialog, wählen Sie anschließend Akzeptieren/Abbrechen oder drücken Sie Escape; der Statustext zeigt das Ergebnis an. Solange der Dialog geöffnet ist, erhalten Hintergrundsteuerelemente keine normalen Zeiger- oder Tastatureingaben.

## 4. Virtualisierung beobachten

Scrollen Sie durch die beiden Ansichten mit 10.000 Zeilen. Logische Zeilen verbleiben in der Datenquelle, während Widgets wiederverwendet werden. Die Auswahl gehört zum Schlüssel, nicht zur wiederverwendeten Widget-Instanz. Das Beispiel verwendet eine feste Zeilenhöhe von 28 Einheiten; benutzerdefinierter Inhalt muss hineinpassen. Zeilen variabler Höhe und virtualisierte Bäume liegen außerhalb dieser Funktion.

## 5. Übung

Ändern Sie die Beschriftungen oder Statuszeichenketten und wiederholen Sie die Prüfung. Erhöhen Sie die Zeilenanzahl der Quelle unter Einhaltung von `count × rowHeight ≤ 16,777,216` und beobachten Sie das Scrollen erneut. Setzen Sie bei benutzerdefinierten Zeilen-Fabriken wiederverwendeten Zustand vollständig zurück und nutzen Sie stabile, nicht leere, eindeutige Schlüssel. Siehe [Sammlungen, Navigation und Dialoge](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/de-DE/Reference/Framework.md) für `SetVirtualSource`, Overscan, Eigentümerschaft und Auswahl-APIs.

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/toolchain/24-gui-collections.md) · [de-DE](24-gui-collections.md) · [es-ES](../../es-ES/toolchain/24-gui-collections.md) · [fr-FR](../../fr-FR/toolchain/24-gui-collections.md) · [it-IT](../../it-IT/toolchain/24-gui-collections.md) · [ja-JP](../../ja-JP/toolchain/24-gui-collections.md) · [ko-KR](../../ko-KR/toolchain/24-gui-collections.md) · [pt-BR](../../pt-BR/toolchain/24-gui-collections.md) · [ru-RU](../../ru-RU/toolchain/24-gui-collections.md) · [zh-CN](../../zh-CN/toolchain/24-gui-collections.md) · [zh-TW](../../zh-TW/toolchain/24-gui-collections.md)
