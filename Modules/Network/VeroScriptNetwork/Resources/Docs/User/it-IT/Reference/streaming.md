# Flussi di byte delimitati

`VeroScriptNetworkStream.h` fornisce un buffer circolare delimitato di proprietà con endpoint lettore/scrittore e nessuno stato VM preso in prestito. Le copie condividono un unico cursore per ciascun consumatore o produttore logico. `TryCreateBytePipe(context, capacity, ...)` contabilizza l'intera capacità del buffer circolare nei limiti del contesto; senza contesto i chiamanti nativi gestiscono i totali. Le quantità di `Read`/`Write` sono `int64` controllati; la capacità rientra anche in `size_t`.

Stati: `Progress=0` (richieste non vuote non dichiarano mai progresso con zero byte), `WouldBlock=1` (zero consumati; cedi il controllo), `End=2` (produttore terminato e buffer drenato), `Failed=3` (errore strutturato). Le richieste vuote non sondano EOF. `Write` può accettare parzialmente; `WriteAll` è tutto-o-niente, e un blocco più grande della capacità totale fallisce anziché attendere all'infinito. `Finish` termina la produzione; `Fail` drena i byte in coda prima di riportare l'errore. `Cancel` o il rilascio finale del lettore scarta i byte e notifica il produttore; il rilascio finale di uno scrittore non terminato porta il lettore in stato `Closed`. L'`Owner` resta vivo attraverso entrambi gli endpoint e lo storage.

Negli script, `VS::Network::create_byte_pipe(context, capacity)` consente da 1 byte a 16 MiB. `pipe.reader` e `pipe.writer` condividono gli endpoint. `read(count)` e `write(bytes)` trasferiscono al massimo 64 KiB per chiamata preservando i byte NUL; ispeziona `state`, `error_code` ed `error` anziché interpretare una stringa vuota come EOF. `buffered` e `capacity` sono `int64`. `writer.finish`/`fail` e `reader.close` controllano la terminazione. Su `WouldBlock` cedi il controllo e in modalità `HostDriven` guida `context.poll` sul suo proprietario.

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/streaming.md) · [de-DE](../../de-DE/Reference/streaming.md) · [es-ES](../../es-ES/Reference/streaming.md) · [fr-FR](../../fr-FR/Reference/streaming.md) · [it-IT](streaming.md) · [ja-JP](../../ja-JP/Reference/streaming.md) · [ko-KR](../../ko-KR/Reference/streaming.md) · [pt-BR](../../pt-BR/Reference/streaming.md) · [ru-RU](../../ru-RU/Reference/streaming.md) · [zh-CN](../../zh-CN/Reference/streaming.md) · [zh-TW](../../zh-TW/Reference/streaming.md)
