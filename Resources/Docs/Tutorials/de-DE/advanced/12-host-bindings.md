# 12: Host-Bindungen und Skriptintegration

Ein wichtiger Anwendungsfall von VeroScript ist die Einbettung in einen C++-Host. Der Host erstellt eine Engine oder Session und registriert Funktionen und Typen; das Skript ruft die stabile öffentliche Oberfläche auf. Dieses Tutorial nutzt zunächst einen Bindungskatalog, um diese Grenze greifbar zu machen, und beschreibt anschließend die Integrationsreihenfolge.

## Schritt 1: Einen Bindungskatalog prüfen

Ein Bindungskatalog beschreibt die Host-API in JSON. Kopieren Sie [bindings.sample.json](../../../../../VeroScript/Resources/Scripts/examples/bindings.sample.json) aus diesen Dokumentationsressourcen oder der separaten Resources-Distribution als `bindings.sample.json` in ein beschreibbares Übungsverzeichnis. SDK-Archive enthalten keine Beispiele. Führen Sie die folgenden Befehle in diesem Übungsverzeichnis aus:

```powershell
veroscript bindings validate bindings.sample.json
veroscript bindings format bindings.sample.json -o formatted-bindings.json
```

Ein Katalog enthält Top-Level-Felder wie `version`, `functions`, `genericTypeTemplates`, `types`, `typeAliases` und `annotations`. Er beschreibt eine Schnittstelle; er ersetzt keinen C++-Registrierungscode und liefert für sich genommen keine Laufzeitimplementierung.

Behandeln Sie den Katalog als die für den Compiler sichtbare Schnittstellenliste: Eine Funktion benötigt mindestens `name`, `returnType` und `paramTypes`; Host-Objekte und Container benötigen zusätzlich die jeweiligen Host-Typ-, Element- oder Schlüssel-/Wert-Metadaten. Referenzparameter verwenden `paramFlags` parallel zu `paramTypes`, und Parameterannotationen verwenden parallel `paramAnnotations`. Diese Felder müssen mit der C++-Registrierungssignatur übereinstimmen.

Beispielsweise verwendet der Funktionseintrag `host_add` im Beispielkatalog zwei `int`-Parameter und annotiert den ersten Parameter:

```json
{
	"name": "host_add",
	"returnType": "int",
	"paramTypes": [
		"int",
		"int"
	],
	"paramFlags": [
		0,
		0
	],
	"paramAnnotations": [
		[
			{
				"name": "HOST_PARAM",
				"arguments": [
					{
						"name": "DisplayName",
						"value": "Left"
					}
				]
			}
		],
		[]
	]
}
```

Behandeln Sie Metadaten-Arrays im Katalog nicht als Laufzeitimplementierungen; sie beschreiben ausschließlich die Schnittstelle und Tooling-Oberfläche. Siehe [Referenz für Host-Bindungen](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/bindings.md) für jedes Feld, unterstützte Typnamen, generische Templates, Aliase und JSON-Grenzen.

## Schritt 2: Host-Fähigkeiten aus einem Skript aufrufen

Nachdem der Host eine Funktion registriert hat, kann ein Skript sie wie eine gewöhnliche Deklaration aufrufen. Angenommen, der Host hat `HostLog` registriert:

```VeroScript
int main()
{
	HostLog("script started");
	return 0;
}
```

Für einen Typ mit statischen Membern verwendet das Skript üblicherweise den Typnamen:

```VeroScript
int main()
{
	int value = HostMath::clamp(120, 0, 100);
	print(value);
	return 0;
}
```

Diese Namen veranschaulichen lediglich die Aufrufform; die tatsächlichen Namen stammen aus der Host-Registrierung und dem Katalog.

## Schritt 3: In der richtigen Reihenfolge integrieren

Verwenden Sie im C++-Host diese Reihenfolge:

Wählen Sie vor der Ausführung eine kompatible VM über `FEngineConfig::VmBackendFactory`/`VmBackendPath` oder die Session-Auswahl-API aus. Das bloße Linken des C++-SDKs wählt keinen Interpreter aus. Skript-Kompilierungsprozessoren benötigen ebenfalls eine VM. Folgen Sie [VeroScriptBytecodeVm](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/de-DE/index.md) für die erforderlichen SDK-Ziele und die Einrichtung.

1. Erstellen Sie eine `VeroScriptEngine` oder eine langlebige `VeroScriptSession`.
2. Registrieren Sie native Funktionen, Host-Typen, Member und Operatoren.
3. Ergänzen Sie Dokumentation und Parametermetadaten für APIs, die Tooling anzeigen soll.
4. Exportieren oder laden Sie den Bindungskatalog und führen Sie `bindings validate` aus.
5. Rufen Sie zuerst `CheckSource`/`CheckFile` auf und erst nach erfolgreicher Prüfung `RunSource`/`RunFile`.
6. Bewahren Sie Diagnosen bei Prüf- und Ausführungsfehlern auf, statt nur einen Wahrheitswert zurückzugeben.

Editoren, Spiele und Host-Werkzeuge mit langer Skriptlebensdauer nutzen für Module, Bindungen, Ausführungszustand und Hot-Reload üblicherweise `VeroScriptSession`. Einmalige Ausführungen können die Quell- und Datei-Einstiegspunkte von `VeroScriptEngine` verwenden.

### Optionale Übung für einen Host mit Anwendungs-Reload

Beginnen Sie mit einer geladenen Anwendung und einem Session-SDK, das `ValidatePreparedReload` bereitstellt. Bereiten Sie im inaktiven Eigentümerthread einen Austausch mit `PrepareReloadApplication` vor. Prüfen Sie im Validierungs-Callback mit `VisitGlobal` einen bekannten Wert und geben Sie einmal `false` zurück, um eine Ablehnung zu testen. Erwarten Sie, dass die vorherige Anwendung aktiv bleibt und `GetReloadStatus()` bei erfolgreicher Wiederherstellung `RolledBack` meldet. Bereiten Sie anschließend einen gültigen Austausch vor und akzeptieren Sie ihn. Erwarten Sie den Zustand `Prepared`, bis Sie `CommitReload` aufrufen. Zu Visitor-Lebensdauern und Fehlerbehandlung siehe [Validierung vorbereiteter Reloads](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/embedding.md#prepared-reload-validation).

## Schritt 4: Die Schnittstelle stabil halten

Behandeln Sie Bindungen als versionierte API. Das Hinzufügen einer Funktion ist normalerweise eine kompatible Erweiterung; das Entfernen von Membern, das Ändern von Parametertypen, Enum-Werten oder Eigentumssemantik kann Skripte brechen. Prüfen Sie vor der Auslieferung einer Host-Version:

- Der Bindungskatalog besteht die Validierung.
- Skripte bestehen `--check`.
- Die Registrierungstabelle stimmt mit dem Katalog überein.
- Lebensdauern von Objekten, Structs und Handles sind dokumentiert.

Wenn ein registriertes statisches Host-Member einen expliziten `HostObject`-Parameter besitzt, können Sie auch die Null-Grenze mit `nullptr` testen. Der Callback erhält ein leeres Host-Objekt-Handle; prüfen Sie es vor dem Dereferenzieren der Nutzdaten. Ein leerer Instanzempfänger bleibt ungültig.

## Übungen

1. Entwerfen Sie einen stabilen Namen, eine Parameterliste und einen Rückgabetyp für eine Host-Funktion.
2. Ergänzen Sie kurze Dokumentation und Parameterbeschreibungen in der Bindung.
3. Ändern Sie einen Katalogeintrag und führen Sie sowohl die Katalogvalidierung als auch die Skriptprüfung aus.

Vollständige Grenzen finden Sie unter [Host-Integration](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/embedding.md) und [Host-Bindungen](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/bindings.md).

Weiter: [Laufzeitreflexion](13-reflection.md).

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/advanced/12-host-bindings.md) · [de-DE](12-host-bindings.md) · [es-ES](../../es-ES/advanced/12-host-bindings.md) · [fr-FR](../../fr-FR/advanced/12-host-bindings.md) · [it-IT](../../it-IT/advanced/12-host-bindings.md) · [ja-JP](../../ja-JP/advanced/12-host-bindings.md) · [ko-KR](../../ko-KR/advanced/12-host-bindings.md) · [pt-BR](../../pt-BR/advanced/12-host-bindings.md) · [ru-RU](../../ru-RU/advanced/12-host-bindings.md) · [zh-CN](../../zh-CN/advanced/12-host-bindings.md) · [zh-TW](../../zh-TW/advanced/12-host-bindings.md)
