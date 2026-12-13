# File e output atomico

`MakeFileUploadFactory(files, readOptions)` crea una nuova sorgente asincrona per ciascun tentativo o reindirizzamento senza eseguire `stat` o letture sincrone e senza riavviare la scadenza. Se `Length` non è specificato, la lettura procede da `Offset` fino alla fine del file aperto; `Length=0` apre e verifica comunque EOF, quindi un file mancante non può essere ignorato. L'annullamento termina la sorgente attiva. Autorizza esplicitamente tentativi di ripetizione e replay. Negli script, `set_upload_file` azzera le sorgenti e il framing del corpo precedenti; nei multipart, `add_field_path` e `add_file_path` preservano i dati binari e i campi ripetuti.

`DownloadFile(context, client, files, request, options)` richiede lo stesso contesto e una richiesta `GET` senza corpo di upload. Il download gestisce direttamente `Range`/`If-Range` e `PrefixPath`/`PrefixLength`, richiede la codifica `identity`, usa flussi delimitati ed esegue il commit solo di contenuto verificato. Si applicano tutti i limiti: corpo/corpo totale della richiesta e `MaxBytes` del file. La scadenza della richiesta copre coda, rete, copia del prefisso e commit; la scadenza indipendente di `File.Operation` viene ignorata.

Il download completo richiede stato `200` senza `Content-Range` e lunghezza/completezza verificate. La ripresa richiede `PartialPath`/`Offset`, lunghezza esatta del prefisso e un `ETag` forte oppure un `Last-Modified` in formato IMF-fixdate valido. Uno stato `206` deve corrispondere al validatore e all'offset `Content-Range` fino alla fine della rappresentazione, con un `Content-Length` opzionale coerente. Una risposta `200` durante una ripresa fallisce invece di accodare un corpo completo. Uno stato `416` esegue il commit di un prefisso già completo solo quando la lunghezza totale coincide con `Offset` e il validatore corrisponde, drenando e scartando il relativo corpo di errore. Altri stati, compressioni o discrepanze di intervallo causano un errore, rimuovendo per impostazione predefinita l'output temporaneo e preservando il target e il prefisso.

`Operation` rappresenta lo stato terminale; `ResponseHead` rimane uno snapshot immutabile. Il successo contiene `Response` e `File`, un `Response.Body` vuoto e `BodyBytes` per i byte della risposta di rete. Lo stato di avanzamento include `File`, `ReceivedBytes`, `RepresentationBytes` (opzionale), `Resumed` e `AlreadyComplete`. `File.Bytes` include il prefisso copiato, mentre `ReceivedBytes` conta solo la risposta corrente (incluso il corpo `416` scartato). L'EOF di rete non dimostra l'avvenuto commit; verifica il completamento fisico e il commit tramite i file di Network. Negli script, `download_options` supporta `set_file_options`, `set_buffer_bytes`, `set_resume` e `clear_resume`; le opzioni file impostano intervalli, limiti, tempo, lunghezza attesa, prefisso e commit. Gli accessor sono chiamate esplicite e la modalità `HostDriven` richiede comunque il polling.

## Esempi

```VeroScript
VS::Network::file_executor files = VS::Network::create_file_executor(context);
VS::Network::file_read_options input = VS::Network::make_file_read_options("payload.bin", absolute_base);
input.set_range(0, -1);
VS::Http::request request = VS::Http::create_request("POST", url);
request.set_upload_file(files, input);

VS::Http::download_options output = VS::Http::make_download_options("received.bin", absolute_base);
VS::Http::download_operation task = client.download_file(files, get_request, output);
VS::Http::operation operation = task.operation();
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/files.md) · [de-DE](../../de-DE/Reference/files.md) · [es-ES](../../es-ES/Reference/files.md) · [fr-FR](../../fr-FR/Reference/files.md) · [it-IT](files.md) · [ja-JP](../../ja-JP/Reference/files.md) · [ko-KR](../../ko-KR/Reference/files.md) · [pt-BR](../../pt-BR/Reference/files.md) · [ru-RU](../../ru-RU/Reference/files.md) · [zh-CN](../../zh-CN/Reference/files.md) · [zh-TW](../../zh-TW/Reference/files.md)
