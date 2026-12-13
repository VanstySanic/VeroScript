# Dateien und atomare Ausgabe

`MakeFileUploadFactory(files, readOptions)` erstellt pro Versuch bzw. Weiterleitung eine frische asynchrone Quelle ohne synchrones `stat`/Lesen und ohne Neustart der Frist. Eine nicht angegebene `Length` liest ab `Offset` bis zum Ende der geöffneten Datei; `Length=0` öffnet dennoch und prüft EOF, sodass eine fehlende Datei nicht ignoriert werden kann. Ein Abbruch beendet die aktive Quelle. Autorisieren Sie Wiederholungsversuche/Replay explizit. Im Skript löscht `set_upload_file` vorherige Body-Quellen/Framing; Multipart-`add_field_path`/`add_file_path` bewahren binäre und wiederholte Felder.

`DownloadFile(context, client, files, request, options)` erfordert denselben Kontext sowie `GET` ohne Upload-Body. Der Download besitzt `Range`/`If-Range` und `PrefixPath`/`PrefixLength`. Er fordert `identity`-Kodierung an, verwendet begrenzte Streams und committet nur verifizierten Inhalt. Anfrage-Body-/Gesamt-Body-Limits und Datei-`MaxBytes` gelten allesamt. Die Anfragefrist deckt Warteschlange, Netzwerk, Präfixkopie und Commit ab; die unabhängige Frist von `File.Operation` wird ignoriert.

Ein vollständiger Download erfordert Status 200 ohne `Content-Range` sowie verifizierte Länge/Vollständigkeit. Ein Fortsetzen (Resume) erfordert `PartialPath`/`Offset`, exakte Präfixlänge sowie einen starken `ETag` oder ein gültiges `Last-Modified` im IMF-fixdate-Format. Eine 206-Antwort muss zum Validator und zum `Content-Range`-Offset bis zum Ende der Repräsentation passen, mit konsistenter optionaler `Content-Length`. Ein Resume mit Status 200 schlägt fehl, statt einen vollständigen Body anzuhängen. Ein Status 416 committet ein bereits vollständiges Präfix nur dann, wenn die Gesamtlänge gleich `Offset` ist und der Validator übereinstimmt; sein Fehler-Body wird geleert/verworfen. Andere Status-, Kompressions- oder Bereichsabweichungen schlagen fehl und entfernen standardmäßig die temporäre Ausgabe, während Ziel und Präfix erhalten bleiben.

`Operation` ist der Endzustand; `ResponseHead` bleibt eine unveränderliche Momentaufnahme. Ein Erfolg enthält `Response` und `File`, einen leeren `Response.Body` und `BodyBytes` für die Netzwerk-Antwortbytes. Der Fortschritt enthält `File`/`ReceivedBytes`/optionales `RepresentationBytes`/`Resumed`/`AlreadyComplete`. `File.Bytes` umfasst das kopierte Präfix, `ReceivedBytes` nur die aktuelle Antwort (einschließlich verworfenem 416-Body). Netzwerk-EOF beweist keinen Commit; prüfen Sie den physischen Abschluss/Commit über Network-Dateien. Im Skript unterstützt `download_options` die Methoden `set_file_options`/`set_buffer_bytes`/`set_resume`/`clear_resume`; Dateioptionen setzen Bereiche, Limits, Zeit, erwartete Länge, Präfix und Commit. Zugriffsmethoden sind explizite Aufrufe, und `HostDriven` erfordert weiterhin Polling.

## Beispiele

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

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/files.md) · [de-DE](files.md) · [es-ES](../../es-ES/Reference/files.md) · [fr-FR](../../fr-FR/Reference/files.md) · [it-IT](../../it-IT/Reference/files.md) · [ja-JP](../../ja-JP/Reference/files.md) · [ko-KR](../../ko-KR/Reference/files.md) · [pt-BR](../../pt-BR/Reference/files.md) · [ru-RU](../../ru-RU/Reference/files.md) · [zh-CN](../../zh-CN/Reference/files.md) · [zh-TW](../../zh-TW/Reference/files.md)
