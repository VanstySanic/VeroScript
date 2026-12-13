# 01: Eine Python-Quellwerkzeug-Pipeline erstellen

Voraussetzungen: Installieren Sie passende Pakete für Python Frontend, BindGen und Transpiler und stellen Sie `veroscript` bereit. Arbeiten Sie in einem beschreibbaren Verzeichnis mit Ihren unterstützten typisierten Dateien `host_api.py`, `app.py`, `package/models.py` und `package/service.py`. Ersetzen Sie Pfade durchgängig durch Ihre eigenen. Laufzeitbindungen erfordern außerdem eine konfigurierte Python-SDK-Session; siehe den [Python-SDK-Leitfaden](../../../../../Extensions/Language/Python/Resources/Docs/User/de-DE/index.md).

In diesem Tutorial führen Sie ein kleines typisiertes Python-Modul durch die drei Build-Zeit-Werkzeuge: Frontend, BindGen und Transpiler. Das Ergebnis sind ein Deklarations-AST zur Inspektion, ein Host-Bindungskatalog und validierter VeroScript-Quellcode.

## Schritt 1: Deklarationen parsen

Beginnen Sie mit einem typisierten Modul wie `host_api.py`. Parsen Sie es, ohne das Modul zu importieren oder auszuführen:

```powershell
python -m veroscript_python_frontend host_api.py -o generated/host.python-ast.json
```

Öffnen Sie das JSON und identifizieren Sie Modulname, öffentliche Funktionen, Klassen, Felder und Quellpositionen. Ein Parse-Fehler ist ein Quellmodell-Problem, kein Laufzeitfehler.

## Schritt 2: Einen Host-Vertrag generieren

Erstellen Sie aus derselben Eingabe einen Katalog und eine lesbare Referenz:

```powershell
python -m veroscript_python_bindgen host_api.py `
  --catalog generated/bindings.json `
  --api-reference generated/host.vs.txt `
  --validate --veroscript veroscript
```

Lesen Sie die generierte Referenz und vergleichen Sie eine Katalogfunktion mit dem Python-Callable, das der Host registrieren wird. Der Katalog führt das Callable nicht aus und ersetzt den Host-Registrierungscode nicht.

## Schritt 3: Python-Quellcode konvertieren

Konvertieren Sie ein typisiertes Anwendungsmodul nach VeroScript und behalten Sie die Source-Map bei:

```powershell
python -m veroscript_python_transpiler app.py `
  -o generated/app.vs `
  --source-map generated/app.vs.map.json `
  --veroscript veroscript
```

Führen Sie `veroscript --check generated/app.vs` aus, bevor Sie die Ausgabe integrieren. Der Transpiler lehnt absichtlich Python-Funktionen ab, deren Ganzzahl-, Import-, Property-, Async- oder Reflexionssemantik nicht erhalten werden kann.

## Schritt 4: Projektmodus verwenden

Wenn Module einander importieren, übergeben Sie alle Eingaben gemeinsam:

```powershell
python -m veroscript_python_bindgen package/models.py package/service.py `
  --project-root . --output-dir generated/bindings `
  --validate --veroscript veroscript

python -m veroscript_python_transpiler package/models.py package/service.py `
  --project-root . --output-dir generated/veroscript `
  --veroscript veroscript
```

Bewahren Sie das generierte Manifest und die Source-Maps zusammen mit den passenden Ausgaben auf. Vermischen Sie keine Artefakte aus verschiedenen Eingabesätzen.

Importieren Sie die Module zur Laufzeit unter Anwendungskontrolle und binden Sie den zusammengeführten Katalog in einem Schritt:

Der Bindungsausschnitt setzt voraus, dass `session` eine vorhandene konfigurierte Session ist, `models` und `service` explizit importierte Modulobjekte `package.models`/`package.service` sind und `project_bindings` das geparste Mapping aus `generated/bindings/bindings.json` oder das Ergebnis von `generate_binding_project` ist. Die Quellwerkzeuge importieren diese Module nicht automatisch für Sie.

```python
from veroscript_python_bindgen import bind_modules

bind_modules(session, (models, service), project_bindings)
```

Die Hilfsfunktion prüft die Modulabdeckung vor Änderungen an der Session und registriert alle Projekttypen, bevor Member angehängt werden, die über Modulgrenzen hinweg verweisen.

## Schritt 5: Laufzeitbindung und Werte prüfen

Verwenden Sie `IntEnum` oder `IntFlag` für ein Enum, das zur Laufzeit registriert wird; einfaches `enum.Enum` wird abgelehnt. Namen und Ganzzahlwerte der Laufzeit-Enum-Mitglieder müssen exakt mit dem generierten Katalog übereinstimmen. Ebenso muss eine Instanzmethode im Katalog beim Binden des Moduls weiterhin eine Instanzmethode sein, und ein `staticMethod`-Eintrag muss weiterhin statisch oder klassenbasiert sein.

Der Wertadapter stellt Skript-Null nun explizit dar:

```Python
from veroscript import Value

missing = Value(None)
urgent = Value.priority_queue("int", [3, 1, 2])
```

Das Zuweisen von `None` an einen nicht-nullfähigen typisierten Wert löst `TypeError` aus. Behalten Sie diese Prüfungen in der Host-Testsuite bei, damit Katalog und Laufzeitmodul nicht auseinanderdriften.

## Übungen

1. Fügen Sie `host_api.py` ein `IntEnum` hinzu. Wiederholen Sie Schritt 2 und prüfen Sie Mitgliedsnamen und -werte im Katalog.
2. Ergänzen Sie in `app.py` eine neue lokale Zuweisung wie `local_score = 1` innerhalb einer Funktion. Wiederholen Sie Schritt 3 und bestätigen Sie, dass der Transpiler eine fehlende Typannotation meldet. Ändern Sie sie zu `local_score: int = 1` und führen Sie denselben Befehl erneut aus.
3. Erstellen Sie einen modulübergreifenden Import, führen Sie den Projektmodus aus und untersuchen Sie beide Manifeste.
4. Laden Sie den generierten Katalog in einem Python-Host und prüfen Sie, dass die registrierte Implementierung der generierten Signatur entspricht.

Lesen Sie als Nächstes [Python-AOT](../../../../../Extensions/Language/Python/Resources/Docs/User/de-DE/aot.md), wenn das Endartefakt eigenständiges Python statt VeroScript-Quellcode sein soll.

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/python/01-python-source-tools.md) · [de-DE](01-python-source-tools.md) · [es-ES](../../es-ES/python/01-python-source-tools.md) · [fr-FR](../../fr-FR/python/01-python-source-tools.md) · [it-IT](../../it-IT/python/01-python-source-tools.md) · [ja-JP](../../ja-JP/python/01-python-source-tools.md) · [ko-KR](../../ko-KR/python/01-python-source-tools.md) · [pt-BR](../../pt-BR/python/01-python-source-tools.md) · [ru-RU](../../ru-RU/python/01-python-source-tools.md) · [zh-CN](../../zh-CN/python/01-python-source-tools.md) · [zh-TW](../../zh-TW/python/01-python-source-tools.md)
