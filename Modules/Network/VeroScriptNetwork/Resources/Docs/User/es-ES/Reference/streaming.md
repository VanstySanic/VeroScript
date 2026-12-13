# Flujos de bytes acotados

VeroScriptNetworkStream.h proporciona un búfer circular acotado propio con extremos lector y escritor y sin estado prestado de la VM. Las copias comparten un único cursor por consumidor o productor lógico. TryCreateBytePipe(context,capacity,...) contabiliza toda la capacidad del anillo contra los límites del contexto; sin contexto, los llamadores nativos gestionan los totales. Las cantidades de lectura/escritura son int64 comprobados; la capacidad también debe caber en size_t.

Estados: Progress=0 (las peticiones no vacías nunca declaran progreso con cero bytes), WouldBlock=1 (cero consumidos; ceder el control), End=2 (productor finalizado y búfer drenado), Failed=3 (error estructurado). Las peticiones vacías no sondean EOF. Write puede aceptar parcialmente; WriteAll es todo o nada, y un bloque mayor que la capacidad total falla en lugar de esperar indefinidamente. Finish finaliza la producción; Fail drena los bytes en cola antes del error. Cancel o la liberación final del lector descarta bytes y notifica al productor; la liberación final de un escritor sin finalizar deja al lector en Closed. El Owner permanece vigente a través de ambos extremos y el almacenamiento.

En script, VS::Network::create_byte_pipe(context,capacity) permite de 1 byte a 16 MiB. pipe.reader y pipe.writer comparten extremos. read(count)/write(bytes) transfieren como máximo 64 KiB por llamada, conservando NUL; inspecciona state/error_code/error en lugar de tratar una cadena vacía como EOF. buffered y capacity son int64. writer.finish/fail y reader.close controlan la terminación. Ante WouldBlock cede el control, y en HostDriven impulsa context.poll en su propietario.

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/streaming.md) · [de-DE](../../de-DE/Reference/streaming.md) · [es-ES](streaming.md) · [fr-FR](../../fr-FR/Reference/streaming.md) · [it-IT](../../it-IT/Reference/streaming.md) · [ja-JP](../../ja-JP/Reference/streaming.md) · [ko-KR](../../ko-KR/Reference/streaming.md) · [pt-BR](../../pt-BR/Reference/streaming.md) · [ru-RU](../../ru-RU/Reference/streaming.md) · [zh-CN](../../zh-CN/Reference/streaming.md) · [zh-TW](../../zh-TW/Reference/streaming.md)
