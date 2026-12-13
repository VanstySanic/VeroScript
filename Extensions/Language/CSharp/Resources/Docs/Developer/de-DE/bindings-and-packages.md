# C#-Bindungen, Pakete und Kompatibilität

## Host-Bindungsmodell

Verwaltete Definitionen repräsentieren Host-Funktionen, Host-Typen, Member, Operatoren, Annotationen, Enum-Werte, Dokumentation, Typparameter und Protokoll-Callbacks. Host-Typ-Protokolle können Klonen, Gleichheit, Hashing und Unterklassen-Factories umfassen. Generische Host-Typ-Vorlagen werden über den Interop-Callback-Vertrag instanziiert und müssen die vom Katalog verwendete Typidentität beibehalten.

Der generierte Katalog besteht aus Metadaten. Registrierungs-Callbacks verbinden lebende verwaltete Objekte und Funktionen; ein Katalog allein ruft keine C#-Methode auf.

## Pakete

Paket-Build-Optionen umfassen Pakettyp, Paketname, Paketversion, Host-Metadaten und Debug-Info-Richtlinie. Ein Paket wird aus Bytes gelesen, stellt Metadaten sowie kanonische signierte Bytes bereit und wird explizit freigegeben. Das Laden konsumiert das kompilierte Modul nur dann, wenn die Sitzung das Paket sowie dessen Typ- und Einstiegsform akzeptiert.

## API-Kompatibilität

Der geprüfte API-Vertrag bildet die Kompatibilitätsgrenze für öffentliche verwaltete Typen, Konstruktoren, Eigenschaften, Enum-Werte, Callback-Signaturen und Zielframeworks. Änderungen am nativen Layout müssen gemeinsam mit `VeroScriptInterop.h` geprüft werden. Eine Wrapper-Änderung ist erst vollständig, wenn die verwalteten Tests, der öffentliche API-Vertrag, die Paketprüfung und der native ABI-Konsument konsistent bleiben.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/bindings-and-packages.md) · [de-DE](bindings-and-packages.md) · [es-ES](../es-ES/bindings-and-packages.md) · [fr-FR](../fr-FR/bindings-and-packages.md) · [it-IT](../it-IT/bindings-and-packages.md) · [ja-JP](../ja-JP/bindings-and-packages.md) · [ko-KR](../ko-KR/bindings-and-packages.md) · [pt-BR](../pt-BR/bindings-and-packages.md) · [ru-RU](../ru-RU/bindings-and-packages.md) · [zh-CN](../zh-CN/bindings-and-packages.md) · [zh-TW](../zh-TW/bindings-and-packages.md)
