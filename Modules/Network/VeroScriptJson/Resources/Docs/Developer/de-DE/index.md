# JSON-Wartung

Die Datenschicht besitzt die DOM-, Text- und Stream-Semantik. Schema verwendet `jsoncons 1.10.0` mit dem dokumentierten privaten Patch sowie die eigenständige Regex-/Unicode-Bibliothek von `QuickJS-ng 0.17.0` ohne JavaScript-Laufzeitumgebung. Bewahren Sie exakte numerische Adapter. Das native C++-Mapping bleibt unabhängig von Core; das Skript-Mapping gehört zum Modulprozessor. Kleine Module mit reinen Structs nutzen reduzierte generierte Unterstützung; Importe, Generics, Vererbung, Annotationen, ausführbare Member oder komplexe Standardwerte erfordern den vollständigen Unterstützungssatz. Bewahren Sie Deklarationsreihenfolge, Eigentümer-Scopes und geschlossene Typidentitäten.

Bauen Sie die Datenschicht über den CMake-Einstiegspunkt des Moduls. Die Root-Integration nutzt `VEROSCRIPT_BUILD_JSON`; `VEROSCRIPT_JSON_BUILD_BINDINGS` steuert statische Registrierung bzw. dynamische Erweiterungs-Builds, und `VEROSCRIPT_JSON_BUILD_SCHEMA` (standardmäßig `ON`) steuert die JSON-Schema-Validierungsunterstützung und exportiert gleichzeitig `VEROSCRIPT_JSON_HAS_SCHEMA=1/0` auf `VeroScript::Json` (`JSON-02`). Ein installiertes passendes Core-SDK kann Bindings bereitstellen, ohne Core neu zu bauen. Konsumenten nutzen `VeroScript::Json`, und `COMPONENTS Bindings` ergänzt `VeroScript::JsonBindings`. Die Installationskomponente `Bindings` ergänzt die Datenkomponente und deren Lizenzen; dynamische Module werden unter `lib/veroscript/modules` installiert. Registrieren Sie Code mit einer Implementierungsidentität, nicht allein mit der Produktversion.

Siehe [Network: Quellcode-Verantwortlichkeit — Build und Registrierung nativer Module](../../../../../VeroScriptNetwork/Resources/Docs/Developer/de-DE/index.md#network-execution-assembly).

Wenn die Ausführung zulässig ist, führen Sie native Daten-, statische/dynamische Registrierungs-, Quellmodul- und Binärbibliotheks-Konsumenten getrennt aus. `VEROSCRIPT_JSON_SCHEMA_CORPUS` wählt die gepinnte JSON Schema Test Suite einschließlich Format-Assertions; Fälle mit unbekanntem Format verwenden den Annotationsmodus. `VEROSCRIPT_JSON_NORMALIZATION_CORPUS` wählt Unicode 17 `NormalizationTest.txt`; `VEROSCRIPT_JSON_CORPUS` wählt JSONTestSuite. Laden Sie Korpora ausschließlich über die expliziten Hilfsskripte unter `Resources/Tools/Tests`; normale Builds laden keine Korpora herunter. Dokumentieren Sie tatsächliche Korpus-, Quell- und Toolchain-Identitäten sowie reale Ergebnisse. Frühere Durchlaufzahlen zertifizieren weder aktuellen Code noch JIT/AOT, Hosts, Mobile- oder Browser-Targets.

Pflegen Sie die `json.json`-Kataloge aller registrierten Sprachen, stabile IDs und Argumentanzahlen sowie das installierte Verzeichnis `share/VeroScriptJson/Resources/Localization`. Das Staging-Profil `json` ersetzt das Zielprofil, statt es kumulativ zu überlagern. Erzeugen Sie Unicode-Tabellen mit `Resources/Tools/Unicode/generate_schema_unicode.py` aus gepinnten Eingaben; eine Python-Laufzeit wird keine Produktabhängigkeit. Bewahren Sie Originalhinweise und exakte Quellverzeichnisse.

```sh
cmake -S Modules/Network/VeroScriptJson -B build/json -DCMAKE_BUILD_TYPE=Release
cmake --build build/json --config Release
ctest --test-dir build/json -C Release --output-on-failure
cmake --install build/json --config Release --prefix /absolute/sdk
```

[Benutzer](../../User/de-DE/index.md) · [Standards](../../../../../../../Resources/Docs/Standards/de-DE/GENERAL.md)
