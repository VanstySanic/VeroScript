# Installer-Automatisierung

Für Maintainer und Autoren von Deployment-Tools. Führen Sie Tool-Befehle aus einem Quellcode-Checkout mit dem .NET 10 SDK aus. Ein Installer-Bundle ist kein portables Runtime-Archiv. Die Endbenutzer-Operationen des grafischen Installers sind im [Installationshandbuch](../../User/de-DE/index.md) dokumentiert.

## Einstiegspunkt für Entwicklung und Automatisierung

Das Tool verwendet ein entpacktes Installer-Bundle mit `manifest.json` und `payload/`, kein reguläres Runtime-ZIP. Das folgende Beispiel zielt auf das Runtime-Profil ab; `--root` ist das Produkt-Stammverzeichnis:

Dieses Beispiel zeigt einen vollständigen Lebenszyklus: Überprüfung, Erstinstallation, Verschiebung, Reparatur und Deinstallation. Führen Sie nur die Schritte aus, die Sie benötigen. Es wählt nur `runtime` aus und funktioniert daher auch mit einem Bundle, das ausschließlich mit `--source-runtime` erstellt wurde. Fügen Sie `examples` nur dann zu `--components` hinzu, wenn das Bundle-Manifest diese Komponente enthält; bei einem Update werden ausgelassene optionale Komponenten entfernt. `--root` ist das Produkt-Stammverzeichnis, und die Runtime-Komponente wird im Unterverzeichnis `Runtime` installiert.

```powershell
$tool = '.\VeroScriptInstaller\Tool\VeroScriptInstaller.Tool.csproj'
$bundle = 'D:\Bundles\runtime-installer-bundle'
dotnet run --project $tool -c Release -- verify --bundle $bundle
dotnet run --project $tool -c Release -- install --bundle $bundle --root 'D:\Apps\VeroScript' --components runtime
dotnet run --project $tool -c Release -- install --bundle $bundle --root 'D:\Apps\VeroScriptMoved' --existing-record 'D:\Apps\VeroScript\Runtime\0.8.1\.veroscript-install.json' --components runtime
dotnet run --project $tool -c Release -- repair --bundle $bundle --record 'D:\Apps\VeroScriptMoved\Runtime\0.8.1\.veroscript-install.json'
dotnet run --project $tool -c Release -- uninstall --record 'D:\Apps\VeroScriptMoved\Runtime\0.8.1\.veroscript-install.json'
```

`--add-to-path` ist ein wertloser Tool-Schalter und muss bei Bedarf explizit angegeben werden. Wird er bei einem Update oder einer Verschiebung weggelassen, wird der PATH-Eintrag der vorherigen Installation entfernt. Downgrades werden standardmäßig abgelehnt; fügen Sie `--allow-downgrade` nur hinzu, wenn dies wirklich erforderlich ist.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/automation.md) · [de-DE](automation.md) · [es-ES](../es-ES/automation.md) · [fr-FR](../fr-FR/automation.md) · [it-IT](../it-IT/automation.md) · [ja-JP](../ja-JP/automation.md) · [ko-KR](../ko-KR/automation.md) · [pt-BR](../pt-BR/automation.md) · [ru-RU](../ru-RU/automation.md) · [zh-CN](../zh-CN/automation.md) · [zh-TW](../zh-TW/automation.md)
