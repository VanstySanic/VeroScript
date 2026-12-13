# 21: Ein lokales Erweiterungspaket installieren

Verwenden Sie eine Desktop-Runtime mit aktivierter Paketverwaltung. Arbeiten Sie in einem leeren Übungsordner. Diese Übung bleibt offline und erfordert keine Registry.

## 1. Dateien erstellen

Speichern Sie das Paketmanifest als `library/veroscript-package.json`, sein Modul als `library/scripts/math.vs`, das Projektmanifest als `app/veroscript-project.json` und den Einstiegspunkt als `app/main.vs`. Behalten Sie die Verzeichnisbeziehung bei, die durch die Archivabhängigkeit vorgegeben ist.

### library/veroscript-package.json

```json
{
	"format": "veroscript-package",
	"formatVersion": "0.2.1",
	"name": "demo-math",
	"version": "0.1.1",
	"entries": {
		"modules": {
			"demo/math.vs": "scripts/math.vs"
		}
	}
}
```

### library/scripts/math.vs

```VeroScript
export int answer()
{
	return 42;
}
```

### app/veroscript-project.json

```json
{
	"format": "veroscript-project",
	"formatVersion": "0.1.1",
	"name": "demo-app",
	"version": "0.1.1",
	"dependencies": {
		"demo-math": {
			"version": "0.1.1",
			"archive": "../demo-math-0.1.1.vspkg"
		}
	}
}
```

### app/main.vs

```VeroScript
import "demo/math.vs";
int main()
{
	print(answer());
	return 0;
}
```

## 2. Packen, installieren und ausführen

Führen Sie diese Befehle im Übungsordner aus. Das endgültige Skript gibt `42` aus; `install`, `list` und `verify` geben zuvor ihre eigenen Ergebnisse aus. Die Archivendung kennzeichnet eine ZIP-Installationsdistribution, keine `.vslib`.

```sh
veroscript pack ./library --output ./demo-math-0.1.1.vspkg
veroscript install --path ./app --offline
veroscript list --path ./app --json
veroscript verify --path ./app
veroscript --backend=vm --path ./app ./app/main.vs
```

## 3. Prüfen und ändern

`pack` überschreibt niemals eine vorhandene Ausgabe. Verschieben Sie das alte Übungsarchiv unter einen anderen Dateinamen, bevor Sie erneut an den ursprünglichen Pfad packen.

Ändern Sie `answer()` auf `43` und packen Sie erneut. Der bereits installierte unveränderliche Schnappschuss liefert weiterhin `42`, bis Sie `install` erneut ausführen. `--locked` erkennt ein geändertes Archiv, statt stillschweigend neue Bytes zu akzeptieren. Stellen Sie die vorgesehene Lockfile wieder her oder generieren Sie sie neu, wenn Sie Quellen ändern.

## 4. Weiterarbeiten

Eine erfolgreiche Installation importiert Module nicht automatisch: `main.vs` importiert `demo/math.vs` explizit. Reine Kompilierzeit-Abhängigkeiten gehören nicht in die Laufzeitbereitstellung. Löschen Sie keine Receipt-/Lock-Dateien und bearbeiten Sie keine installierten Inhalte, um ein Paket zu aktualisieren.

[Referenz](../../../../../VeroScriptPackageManager/Resources/Docs/User/de-DE/index.md)

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/toolchain/21-package-manager.md) · [de-DE](21-package-manager.md) · [es-ES](../../es-ES/toolchain/21-package-manager.md) · [fr-FR](../../fr-FR/toolchain/21-package-manager.md) · [it-IT](../../it-IT/toolchain/21-package-manager.md) · [ja-JP](../../ja-JP/toolchain/21-package-manager.md) · [ko-KR](../../ko-KR/toolchain/21-package-manager.md) · [pt-BR](../../pt-BR/toolchain/21-package-manager.md) · [ru-RU](../../ru-RU/toolchain/21-package-manager.md) · [zh-CN](../../zh-CN/toolchain/21-package-manager.md) · [zh-TW](../../zh-TW/toolchain/21-package-manager.md)
