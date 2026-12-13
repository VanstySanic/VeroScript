# Begrenzte Byte-Streams

`VeroScriptNetworkStream.h` stellt einen besessenen begrenzten Ringpuffer mit Reader- und Writer-Endpunkten ohne entliehenen VM-Zustand bereit. Kopien teilen sich einen Cursor pro logischem Konsumenten bzw. Erzeuger. `TryCreateBytePipe(context, capacity, ...)` rechnet die volle Ringkapazität gegen Kontextlimits an; ohne Kontext verwalten native Aufrufer die Gesamtsummen selbst. Lese- und Schreibmengen sind geprüfte `int64`; die Kapazität passt zudem in `size_t`.

Zustände: `Progress=0` (nicht-leere Anfragen melden niemals Fortschritt mit null Bytes), `WouldBlock=1` (null verbraucht; Kontrolle abgeben), `End=2` (Erzeuger fertig und Puffer geleert), `Failed=3` (strukturierter Fehler). Leere Anfragen prüfen kein EOF. `Write` kann teilweise annehmen; `WriteAll` gilt nach dem Alles-oder-Nichts-Prinzip, und ein Block größer als die Gesamtkapazität schlägt fehl, statt unendlich zu warten. `Finish` beendet die Erzeugung; `Fail` leert gepufferte Bytes vor dem Fehler. Abbruch oder letzte Freigabe des Readers verwirft Bytes und benachrichtigt den Erzeuger; die letzte Freigabe eines unvollendeten Writers setzt den Reader auf `Closed`. Der Owner bleibt über beide Endpunkte und den Speicher hinweg erhalten.

Im Skript erlaubt `VS::Network::create_byte_pipe(context, capacity)` 1 Byte bis 16 MiB. `pipe.reader`/`writer` teilen sich Endpunkte. `read(count)`/`write(bytes)` übertragen höchstens 64 KiB pro Aufruf und bewahren NUL; prüfen Sie `state`/`error_code`/`error`, statt eine leere Zeichenkette als EOF zu behandeln. `buffered`/`capacity` sind `int64`. `writer.finish`/`fail` und `reader.close` steuern die Beendigung. Geben Sie bei `WouldBlock` die Kontrolle ab und treiben Sie im `HostDriven`-Modus `context.poll` auf dem Eigentümer an.

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/streaming.md) · [de-DE](streaming.md) · [es-ES](../../es-ES/Reference/streaming.md) · [fr-FR](../../fr-FR/Reference/streaming.md) · [it-IT](../../it-IT/Reference/streaming.md) · [ja-JP](../../ja-JP/Reference/streaming.md) · [ko-KR](../../ko-KR/Reference/streaming.md) · [pt-BR](../../pt-BR/Reference/streaming.md) · [ru-RU](../../ru-RU/Reference/streaming.md) · [zh-CN](../../zh-CN/Reference/streaming.md) · [zh-TW](../../zh-TW/Reference/streaming.md)
