# Pfadmodul

Moduldatei: `path.vs`

Importieren mit:

```VeroScript
import "path.vs";
```

## Funktionen

| Funktion | Beschreibung |
| --- | --- |
| `std::filesystem::basename(string path)` | Gibt den Namen nach dem letzten Pfadtrennzeichen zurück. |
| `std::filesystem::dirname(string path)` | Gibt das Verzeichnis vor dem letzten Trennzeichen zurück; liefert `"."`, wenn kein Trennzeichen vorhanden ist. |
| `std::filesystem::join_path(string left, string right)` | Verbindet zwei Pfadkomponenten mit einem Trennzeichen. |
| `std::filesystem::extension(string path)` | Gibt die Dateiendung einschließlich Punkt zurück, oder eine leere Zeichenkette, wenn keine vorhanden ist. |
| `std::filesystem::change_extension(string path, string new_ext)` | Ersetzt oder hängt eine Dateiendung an. |

Das Pfadmodul erkennt sowohl `/` als auch `\` als Trennzeichen. `std::filesystem::join_path` berücksichtigt ein bereits vorhandenes Trennzeichen am Ende der linken Komponente sowie eine leere Komponente auf einer der beiden Seiten.
`std::filesystem::dirname` bewahrt das Trennzeichen eines Windows-Laufwerksstamms: `std::filesystem::dirname("C:\\foo.txt")` gibt `C:\` zurück.

`std::filesystem::change_extension` akzeptiert eine neue Endung mit oder ohne führenden Punkt; `"json"` und `".json"` erzeugen dasselbe Ergebnis. Ein führender Punkt in einem Dateinamen wird für sich genommen nicht als Endung behandelt.
`std::filesystem::join_path` arbeitet rein lexikalisch: Bei einer leeren Seite wird die andere Seite zurückgegeben; eine rechte Seite, die mit `/` oder `\\` oder einem ASCII-Laufwerkspräfix wie `C:` beginnt, ersetzt die linke Seite. Andernfalls wird `/` eingefügt, sofern die linke Seite nicht bereits auf ein Trennzeichen endet oder genau ein Laufwerkspräfix ist (`C:` + `file` ergibt `C:file`). Es normalisiert weder `.` noch `..` und greift nicht auf das Dateisystem zu.


- [Grundlagen der Standardbibliothek](foundation.md)

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/standard-library/path.md) · [de-DE](path.md) · [es-ES](../../es-ES/standard-library/path.md) · [fr-FR](../../fr-FR/standard-library/path.md) · [it-IT](../../it-IT/standard-library/path.md) · [ja-JP](../../ja-JP/standard-library/path.md) · [ko-KR](../../ko-KR/standard-library/path.md) · [pt-BR](../../pt-BR/standard-library/path.md) · [ru-RU](../../ru-RU/standard-library/path.md) · [zh-CN](../../zh-CN/standard-library/path.md) · [zh-TW](../../zh-TW/standard-library/path.md)
