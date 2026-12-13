# Formati e dialetti Schema

In Draft 2020-12 `format` ha valore solo di annotazione per impostazione predefinita. Imposta `FSchemaOptions::bAssertFormats` o `schema_options.set_assert_formats(true)` per asserire i formati su tutte le risorse compilate; in tal caso un formato sconosciuto fa fallire la compilazione. Le asserzioni si applicano solo alle stringhe. Una mancata corrispondenza è una normale invalidità; annullamento, allocazione o limiti indicano una validazione incompleta. Non avviene alcun accesso DNS, di rete, di recapito o a risorse e le stringhe non vengono modificate.

Tutti i 19 formati sono implementati: `date-time`, `date` e `time` verificano sintassi RFC 3339, offset e secondi frazionari non vuoti, inclusa la posizione del secondo intercalare aggiustata per offset senza consultare bollettini; `duration` verifica settimane, ordine e componenti intermedi secondo l'appendice A di RFC 3339. `email` e `idn-email` verificano quoting SMTP, escape, lunghezza e letterali IP, con parti locali UTF-8 per la forma internazionale. `hostname` e `idn-hostname` verificano etichette, lunghezza, A-label, Punycode, NFC e contesto/bidi IDNA; la mappatura internazionale segue UTS #46 non transizionale. Gli hostname omettono il punto radice finale. `ipv4` e `ipv6` usano una sintassi rigorosa, e IPv4 rifiuta gli zeri iniziali. `uri` e `uri-reference` seguono RFC 3986; `iri` e `iri-reference` seguono gli intervalli Unicode di RFC 3987 e limitano le posizioni di uso privato. `uuid` accetta esadecimale con trattini senza distinzione tra maiuscole e minuscole, senza involucro URN; `uri-template` segue RFC 6570; `json-pointer` e `relative-json-pointer` sono forme stringa, senza decodifica di frammento; `regex` usa Unicode ECMAScript.

IDNA utilizza i dati di Unicode 17 / python-idna 3.12 compilati in C++; non è necessario alcun runtime Python. L'input della mappatura è limitato a 4096 byte, ciascuna etichetta mappata a 256 code point e lo spazio temporaneo di normalizzazione a 64 KiB; il superamento dei limiti di lavoro segnala `Limit`. I limiti DNS A-label restano di 63 byte per etichetta e 253 in totale. L'annullamento rimane attivo.

Un meta-Schema personalizzato può dichiarare il vocabolario `format-assertion` ed essere selezionato tramite `$schema`. Un vocabolario opzionale noto mantiene la semantica completa; i vocabolari richiesti sconosciuti causano un errore, mentre le parole chiave opzionali sconosciute restano annotazioni. Si applica solo il `$vocabulary` del meta-Schema selezionato direttamente: `$ref` non lo eredita e il `$vocabulary` proprio di uno Schema applicativo non seleziona un dialetto. Le risorse incorporate ereditano il dialetto a meno che il proprio `$schema` non lo modifichi; i documenti recuperati separatamente privi di `$schema` usano il valore predefinito Draft 2020-12 di questo modulo. I meta-Schema ricorsivi o ciclici restano soggetti a validazione e budget. `bAssertFormats` è una sovrascrittura esplicita. La risorsa integrata `meta/format-assertion` è inclusa. I formati sconosciuti restano ammessi nella modalità annotazione predefinita.

```VeroScript
VS::Json::schema_options options = VS::Json::schema_options();
options.set_assert_formats(true);
VS::Json::schema schema = VS::Json::compile_schema_with_options(
	VS::Json::parse("{\"format\":\"email\"}"), options, VS::Json::object());
bool valid = schema.is_valid(VS::Json::from_string("x@example.test"));
```

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/schema-formats.md) · [de-DE](../../de-DE/Reference/schema-formats.md) · [es-ES](../../es-ES/Reference/schema-formats.md) · [fr-FR](../../fr-FR/Reference/schema-formats.md) · [it-IT](schema-formats.md) · [ja-JP](../../ja-JP/Reference/schema-formats.md) · [ko-KR](../../ko-KR/Reference/schema-formats.md) · [pt-BR](../../pt-BR/Reference/schema-formats.md) · [ru-RU](../../ru-RU/Reference/schema-formats.md) · [zh-CN](../../zh-CN/Reference/schema-formats.md) · [zh-TW](../../zh-TW/Reference/schema-formats.md)
