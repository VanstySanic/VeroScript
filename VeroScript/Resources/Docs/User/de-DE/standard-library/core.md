# Kern-Einstiegsmodul

Moduldatei: `core.vs`

`core.vs` ist der zentrale Einstiegspunkt der Standardbibliothek. Es re-exportiert die folgenden Module über `export import`:

- `i18n.vs`
- `traits.vs`
- `memory.vs`
- `math.vs`
- `algorithm.vs`
- `numeric.vs`
- `bigint.vs`
- `rational.vs`
- `random.vs`
- `io.vs`
- `string.vs`
- `path.vs`
- `concurrent.vs`
- `attribute.vs`
- `callable.vs`
- `delegate.vs`

Importieren Sie die oben aufgeführten Laufzeitmodule mit:

```VeroScript
import "core.vs";
```

Einzelne Module können auch direkt importiert werden, um Abhängigkeiten und Namensräume explizit zu halten. `core.vs` führt keine eigene API ein, sondern stellt die öffentlichen Deklarationen der übrigen Standardbibliotheksmodule bereit.

Die Signaturen für Formatierungs-, Datei-, Nebenläufigkeits- und Ereignisoperationen finden Sie auf den jeweiligen Modulseiten.

- [Anwendungs-Internationalisierung — std::i18n](i18n.md): `std::i18n`
- [Kompilierzeit-Typ-Traits — std::traits](traits.md): `std::traits`

Importieren Sie `compiler.vs` explizit in einer Kompiliererweiterung. Es wird nicht von `core.vs` re-exportiert, und ein Import in gewöhnlichem Laufzeitcode verleiht keine Kompilierberechtigung.

[Kompiliererweiterungen](compiler.md)

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/standard-library/core.md) · [de-DE](core.md) · [es-ES](../../es-ES/standard-library/core.md) · [fr-FR](../../fr-FR/standard-library/core.md) · [it-IT](../../it-IT/standard-library/core.md) · [ja-JP](../../ja-JP/standard-library/core.md) · [ko-KR](../../ko-KR/standard-library/core.md) · [pt-BR](../../pt-BR/standard-library/core.md) · [ru-RU](../../ru-RU/standard-library/core.md) · [zh-CN](../../zh-CN/standard-library/core.md) · [zh-TW](../../zh-TW/standard-library/core.md)
