# JSON

`vs-json` · `VS::Json` · `VeroScript::Json`

- [Référence JSON](Reference/README.md)
- [Conversion C++](Reference/native-mapping.md)
- [Conversion des objets de script](Reference/script-mapping.md)
- [Conversion polymorphe fermée](Reference/polymorphic-mapping.md)
- [Rapports d’annotations Schema](Reference/schema-annotations.md)
- [Formats et dialectes Schema](Reference/schema-formats.md)
- [Diagnostics et localisation](Reference/diagnostics.md)

## Contrat du lecteur en flux et option de compilation Schema (0.6.1)

- **Rigueur du lecteur en flux `JsonReader` (`JSON-01`)** : Les lecteurs en flux publics `FReader` et de script acceptent `Reject` et `ReportAll`, et rejettent explicitement `KeepFirst` et `KeepLast` (réservés au DOM) avant le premier événement (le DOM conserve `Reject`, `KeepFirst` et `KeepLast`). Le budget `TokenBytes` couvre également le premier octet des nombres (`TokenBytes = 0` rejette `"0"`).
- **Option de compilation Schema (`JSON-02`)** : `VEROSCRIPT_JSON_BUILD_SCHEMA` vaut `ON` par défaut (les paquets `vs-json` et SDK officiels conservent la validation Schema complète). Les compilations embarquées peuvent définir `VEROSCRIPT_JSON_BUILD_SCHEMA=OFF` pour retirer la validation Schema (`compile_schema` et ses dépendances de validation) tout en conservant les valeurs JSON, l’analyse, la sérialisation, le flux, Pointer/Patch, le mappage C++/script ainsi que la génération de documents Schema (`TryMappingSchema` et `converter<T>::schema()`).

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
