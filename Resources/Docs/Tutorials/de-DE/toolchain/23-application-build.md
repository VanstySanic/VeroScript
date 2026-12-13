# Eine Bibliothek und Anwendung erstellen

Voraussetzungen: eine passende CLI mit Build- und Application-Diensten, beschreibbarer Speicher und das mitgelieferte `hello`-Beispiel. Diese Aufgabe verwendet ausschließlich Skriptinhalte; es werden weder native Anbieterinstallationen noch Netzwerkdienste benötigt.

Ersetzen Sie `/absolute/hello` durch einen absoluten Pfad auf Ihrem System, unter Windows beispielsweise `C:/work/hello`.

1. Suchen Sie mithilfe des Manifestlinks das `hello`-Beispiel und kopieren Sie das gesamte Beispielverzeichnis an den gewählten beschreibbaren absoluten Pfad. Behalten Sie `src` und `package` bei. Prüfen Sie zuerst den Plan und bauen Sie dann das Ziel `application` mit dem Profil `release`. Der Build bezieht die Bibliotheksabhängigkeit automatisch ein.

   [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)

```sh
veroscript build --path /absolute/hello --profile release --target application --plan --json
veroscript build --path /absolute/hello --profile release --target application
veroscript /absolute/hello/dist/release/portable/application/sample.vsapp
```

2. Der Plan meldet den Abhängigkeitsgraphen, ohne benutzerdefinierte Schritte auszuführen. Ein erfolgreicher Build erstellt `dist/release/portable/application/sample.vsapp` und das Bibliotheksartefakt. Das Ausführen der App gibt `result: 42` aus und liefert `0` zurück. Ein fehlgeschlagener Plan oder Build muss vor der Ausführung behoben werden; bloße Generierung belegt keinen Ausführungserfolg.

3. Ändern Sie die Bibliotheksantwort auf `43`, erstellen Sie einen neuen Plan und bauen Sie neu. Die erwartete Ausgabe wird `result: 43`. Bearbeiten Sie nicht den generierten Container; behalten Sie Quellcode und Build-Konfiguration als Eingaben bei.

[Build](../../../../../VeroScriptBuild/Resources/Docs/User/de-DE/index.md) · [Application](../../../../../VeroScriptApplication/Resources/Docs/User/de-DE/index.md)

## Quelleingaben

- [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)
- [src/main.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/main.vs)
- [src/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/library.vs)
- [package/veroscript-package.json](../../../../../VeroScriptBuild/Resources/Examples/hello/package/veroscript-package.json)
- [package/scripts/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/package/scripts/library.vs)

## Workflow für gesperrte externe Abhängigkeiten

Um eine Desktop-Anwendung zu paketieren, deren Abhängigkeiten beim ersten Start aus einem gesperrten Manifest installiert werden:

1. Verwenden Sie ein konkretes, nicht portables Ziel (`"platform": "host"`) in `veroscript-build.json`, behalten Sie `veroscript-project.json` und `veroscript.lock` im Projektstammverzeichnis und fügen Sie ein Bundle-Ziel mit `"environment": {"mode": "external", "provision": "locked"}` hinzu.
2. Bauen Sie das Bundle (`veroscript build --path /absolute/project`).
3. Prüfen Sie das schreibgeschützte Verhalten vor dem ersten Start (`--check` und `--no-install` enden mit Code ungleich Null, ohne `--application-data-root` anzulegen), und führen Sie anschließend Kaltstart, Warmstart und manuellen Export für eine reine Verbraucher-Runtime aus:

```sh
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp
veroscript-runtime --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --offline --no-install --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp

# Pure-consumer Runtime manual export:
veroscript-runtime --export-dependencies /absolute/export-dir /absolute/ext-locked.vsapp
veroscript install --path /absolute/export-dir --locked --offline
veroscript-runtime --path /absolute/export-dir /absolute/ext-locked.vsapp -- arg1
```

Erwartete Ergebnisse: Das erste `--check` endet mit Code ungleich Null, ohne `/absolute/data-root` zu schreiben; der Kaltstart stellt exakt die gesperrte Umgebung bereit und startet die App; der Warmstart und das zweite `--check` gelingen ohne erneute Installation; `--export-dependencies` schreibt `veroscript-project.json` und `veroscript.lock` für die gesperrte Offline-Installation.

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/toolchain/23-application-build.md) · [de-DE](23-application-build.md) · [es-ES](../../es-ES/toolchain/23-application-build.md) · [fr-FR](../../fr-FR/toolchain/23-application-build.md) · [it-IT](../../it-IT/toolchain/23-application-build.md) · [ja-JP](../../ja-JP/toolchain/23-application-build.md) · [ko-KR](../../ko-KR/toolchain/23-application-build.md) · [pt-BR](../../pt-BR/toolchain/23-application-build.md) · [ru-RU](../../ru-RU/toolchain/23-application-build.md) · [zh-CN](../../zh-CN/toolchain/23-application-build.md) · [zh-TW](../../zh-TW/toolchain/23-application-build.md)
