# Entwicklungs- und Beitragsstandards für das VeroScript-Projekt

Diese Standards sind öffentlich einsehbar und **gelten ausschließlich für die Entwicklung von und Beiträge zum VeroScript-Projekt selbst**. Sie stellen keine Sprachspezifikation, keine SDK-Nutzungsanforderung und keine Zusatzbedingung zur MIT-Lizenz dar. Die Nutzung, Integration oder Änderung von VeroScript in anderen Projekten erfordert weder die Übernahme des Codierstils dieses Projekts noch die Nennung des Rechteinhabers dieses Projekts als Urheberrechtsinhaber eigenen Codes. Bestehende Urheberrechts- und Lizenzhinweise bleiben gemäß der [MIT-Lizenz](../../../../LICENSE) und anwendbaren Drittanbieterlizenzen erhalten.

Standards verbleiben im Quellcode-Repository und werden als Entwicklermaterial zusammen mit der vollständigen Dokumentation `All` veröffentlicht. Die Benutzerdokumentation `User`, Benutzerdokumentation in Resources sowie Runtime-, SDK-, Erweiterungs-Releasepakete und Installer enthalten keine Standards.

Diese Dokumentgruppe bewahrt die **manuell gepflegten Code- und Release-Standards** dieses Projekts. Die Coderegeln gelten für eigenen, manuell gepflegten Quellcode des Repositorys, einschließlich VeroScript-Kern, Werkzeugen, Spracherweiterungen sowie weiterer nativer und Anwendungsmodule; [PACKAGING.md](PACKAGING.md) gilt für offizielle Release-Sammlungen und deren Abnahme.

Die einzige Pflegequelle der Standards ist `Resources/Docs/Standards/`. `zh-CN` ist das maßgebliche Original für die Festlegung der Regeln, die übrigen Sprachen sind inhaltlich gleichwertige Übersetzungen; Übersetzungen fügen keine Regeln hinzu und ändern keine Regeln.
Maßgeblich sind die vom Projekt-Maintainer ausdrücklich getroffenen Entscheidungen, nicht Rückschlüsse aus bestehendem Code, Gewohnheiten Dritter oder dem Standardverhalten von Werkzeugen.
Frühere Stände der Standards bleiben in der Versionskontrolle zum Vergleich erhalten; neuer oder wesentlich geänderter Code richtet sich ausschließlich nach den aktuell bestätigten Standards.

Die Standards befinden sich im laufenden Aufbau: bereits bestätigte Regeln sind unmittelbar einzuhalten; noch nicht festgelegte Punkte dürfen nicht eigenmächtig zu verbindlichen Anforderungen erweitert werden. Neue Regeln sind in der Datei zu ergänzen, die der jeweiligen Sprache oder dem jeweiligen Thema am nächsten steht.

## Normative Begriffe

- **Muss**: muss von neuem Code und wesentlich geändertem Code erfüllt werden.
- **Empfohlen**: standardmäßig anzuwenden; bei Abweichungen aus Gründen der Sprachbeschränkung, Kompatibilität oder Lesbarkeit ist lokale Konsistenz zu wahren und der Grund zu erläutern.
- **Nach Bedarf**: nur verwenden, wenn es Strukturverständnis, Wartbarkeit oder das Verständnis für Aufrufer verbessert; darf keine mechanische, sich wiederholende Vorlage bilden.
- **Vorläufig**: derzeit empfohlener Standardwert, den der Maintainer jederzeit ergänzen oder ersetzen kann.

## Inhaltsverzeichnis

| Datei | Inhalt | Status |
|---|---|---|
| [GENERAL.md](GENERAL.md) | Gemeinsame Grundsätze für Struktur, Kommentare, Zeilenumbrüche und Änderungen über alle Sprachen hinweg | Etabliert |
| [CPP.md](CPP.md) | Formatierung, Typlayout, Deklarations-/Implementierungsreihenfolge, Makros und `switch` für C++ | Bestätigt |
| [CSHARP.md](CSHARP.md) | Abbildung der C++-Strukturprinzipien auf C# sowie vorläufige Formatierung | Vorläufig, geprüft |
| [PYTHON.md](PYTHON.md) | Modul-, Typ- und Kommentarlayout für Python | Vorläufig, geprüft |
| [WEB.md](WEB.md) | Modul- und Typlayout für TypeScript/JavaScript | Vorläufig, geprüft |
| [VEROSCRIPT.md](VEROSCRIPT.md) | Quellcode- und Typlayout für VeroScript | Vorläufig, geprüft |
| [PACKAGING.md](PACKAGING.md) | Paketierung, gemeinsame Artefakte, Zielkonfigurationen, Abnahme und sauberer Neuaufbau | Übernommen; Verzeichnis- und statische Verträge umgesetzt |

## Geltungsbereich und Migration

- Coderegeln gelten für eigenen, manuell gepflegten Quellcode und Codekommentare des Repositorys; Paketierung und Veröffentlichung folgen [PACKAGING.md](PACKAGING.md).
- `ThirdParty/`, generierte Verzeichnisse, automatisch generierte Dateien sowie rohe Eingabe-Fixtures für Parser-Tests unterliegen keiner Migrationspflicht.
- Neue Dateien müssen die jeweiligen Standards vollständig einhalten; beim Ändern älterer Dateien ist vorrangig sicherzustellen, dass neuer und zugehöriger Code den Standards entspricht, ohne im Zuge einer funktionalen Änderung unrelated Code großflächig umzuordnen.
- Gültige Sprach-, ABI-, Protokoll- oder Build-Verträge haben Vorrang vor Formatierungsregeln. Bei Konflikten bleibt der Vertrag erhalten und die Ausnahme wird im jeweiligen Standard dokumentiert.

## Pflegeweise

Änderungen an den Standards sollten kleine, klare Dokumentationsänderungen sein: Regel, Geltungsbereich, notwendige Beispiele und Ausnahmen sind explizit festzuhalten. Zufällige Schreibweisen aus einer einzelnen historischen Datei dürfen nicht automatisch zu globalen Standards erhoben werden.

- Zuerst wird das Original in `zh-CN` geändert, und im selben Änderungsschritt werden die Übersetzungen der übrigen registrierten Sprachen synchronisiert. Regelstufen, Geltungsbereiche, Ausnahmen und der Status „Vorläufig“ müssen übereinstimmen.
- Der Text wird in der jeweiligen Sprache dieses Verzeichnisses gepflegt; bei Regeländerungen sind Beispiele zu prüfen, ohne aus bestehendem Code neue Regeln rückzuleiten.
- Die Standards werden in `Resources/Docs/Standards/<locale>` gepflegt: `zh-CN` definiert die Regeln, die Übersetzungen der registrierten Sprachen bleiben gleichwertig. Führen Sie nach Änderungen `python Resources/Tools/Packaging/veroscript_docs.py check` und `check-collection` aus. Die Originale der Standards gehen ausschließlich als Entwicklermaterial in `All` ein, nicht in `User` oder Funktions-Releasepakete.
- Code, APIs, Protokollfelder, Befehle und die zweizeiligen SPDX-Hinweise werden nicht übersetzt; Kommentare in Codebeispielen bleiben auf Englisch.
