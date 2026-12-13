# Manutenzione di JSON

Il livello dati gestisce la semantica di DOM, testo e flussi. Schema utilizza jsoncons 1.10.0 con la patch privata registrata e la libreria standalone regex/Unicode di QuickJS-ng 0.17.0, senza alcun runtime JavaScript. Preserva gli adattatori numerici esatti. Il mapping C++ nativo rimane indipendente da Core; il mapping degli script appartiene al processore del modulo. I piccoli moduli con struct semplici utilizzano un supporto generato ridotto; importazioni, generici, ereditarietà, annotazioni, membri eseguibili o valori predefiniti complessi richiedono il set di supporto completo. Preserva l'ordine di dichiarazione, gli ambiti proprietari e le identità dei tipi chiusi.

Compila il livello dati dall'entry point CMake del modulo. L'integrazione root usa `VEROSCRIPT_BUILD_JSON`; `VEROSCRIPT_JSON_BUILD_BINDINGS` controlla la registrazione statica e le build di estensione dinamica, mentre `VEROSCRIPT_JSON_BUILD_SCHEMA` (`ON` per impostazione predefinita) controlla il supporto alla validazione JSON Schema ed esporta `VEROSCRIPT_JSON_HAS_SCHEMA=1/0` su `VeroScript::Json` (`JSON-02`). Un Core SDK installato corrispondente può fornire i binding senza ricompilare Core. I consumer usano `VeroScript::Json`, mentre `COMPONENTS Bindings` aggiunge `VeroScript::JsonBindings`. Il componente di installazione `Bindings` integra il componente dati e le relative licenze; i moduli dinamici si installano sotto `lib/veroscript/modules`. Registra il codice con un'identità di implementazione, non con la sola versione del prodotto.

Consulta [Network: Proprietà del codice sorgente — Build e registrazione dei moduli nativi](../../../../../VeroScriptNetwork/Resources/Docs/Developer/it-IT/index.md#network-execution-assembly).

Quando l'esecuzione è consentita, esegui separatamente i test per dati nativi, registrazione statica/dinamica, consumer di moduli sorgente e consumer di librerie binarie. `VEROSCRIPT_JSON_SCHEMA_CORPUS` seleziona la JSON Schema Test Suite fissata, incluse le asserzioni di formato; i casi con formato sconosciuto usano la modalità annotazione. `VEROSCRIPT_JSON_NORMALIZATION_CORPUS` seleziona Unicode 17 `NormalizationTest.txt`; `VEROSCRIPT_JSON_CORPUS` seleziona JSONTestSuite. Scarica i corpus esclusivamente tramite gli helper espliciti in `Resources/Tools/Tests`; le build normali non scaricano corpus. Registra le identità effettive di corpus, sorgenti e toolchain insieme ai risultati reali. I conteggi di test superati precedenti non certificano il codice attuale, JIT/AOT, host, target mobili o browser.

Mantieni i cataloghi `json.json` di tutte le lingue registrate, ID e conteggi di argomenti stabili e la directory installata `share/VeroScriptJson/Resources/Localization`. Il profilo di staging `json` sostituisce il profilo di destinazione invece di sovrapporvisi cumulativamente. Genera le tabelle Unicode con `Resources/Tools/Unicode/generate_schema_unicode.py` a partire dagli input fissati; nessun runtime Python diventa una dipendenza di prodotto. Preserva le note legali originali e gli inventari esatti dei sorgenti.

```sh
cmake -S Modules/Network/VeroScriptJson -B build/json -DCMAKE_BUILD_TYPE=Release
cmake --build build/json --config Release
ctest --test-dir build/json -C Release --output-on-failure
cmake --install build/json --config Release --prefix /absolute/sdk
```

[Utente](../../User/it-IT/index.md) · [Standard](../../../../../../../Resources/Docs/Standards/it-IT/GENERAL.md)
