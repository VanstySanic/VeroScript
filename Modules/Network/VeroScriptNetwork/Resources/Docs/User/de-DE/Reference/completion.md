# Abschluss und Programmlebensdauer

Wert-Captures in Skripten folgen den schreibgeschützten Bindungsregeln von Core. Um eine mutierende native Methode auf einem erfassten Host-Wert aufzurufen, verwenden Sie ein `mutable`-Lambda oder ein Referenz-Capture einer beschreibbaren Bindung. Initialisierungs-Captures und lokale Statics nutzen die reguläre Core-Semantik. Ein in einem lokalen Static gehaltener Kontext gehört weiterhin zu seiner Programmgeneration und schließt, wenn diese Generation ausläuft.

`VS::Network::operation`, `VS::Http::operation` und `VS::WebSocket::operation` akzeptieren ein `on_complete(fn(operation)->void)` über Delegaten, Lambdas oder gebundene Methoden. Core-Generationswurzeln halten Funktionen und Captures am Leben. Eine Registrierung nach Abschluss wartet dennoch auf expliziten Dispatch und ruft niemals inline auf. Der Callback erhält eine eigenständig besessene Operation, die aufbewahrt werden kann.

`context.poll` treibt nur `HostDriven`-E/A an; beide Modi benötigen `context.dispatch(max_callbacks)` auf dem erstellenden Skript-Thread. Der Rückgabewert ist die Anzahl der in diesem Batch verarbeiteten Abschlussdatensätze; `0` führt keine aus, und das Maximum ist 1.048.576. Eine beendete Operation beweist noch nicht, dass ihr Abschlussdatensatz bereits in der Warteschlange steht. Neue Datensätze aus Callbacks warten auf den nächsten Batch; Rekursion auf demselben Kontext schlägt fehl. Ein Callback-Fehler lässt den aktuellen Skriptaufruf fehlschlagen, ohne Netzwerkergebnisse zu verändern oder ihn erneut auszuführen; spätere Skript-Callbacks in diesem Batch werden übersprungen, einschließlich Argument-, Allokations- und nativer Fehler. Der Dispatch-Zustand wird für spätere Batches zurückgesetzt. VM-Limits für Arbeit, Instruktionen, Abbruch und Fristen bleiben kooperativ und können beliebige blockierende C++-Callbacks nicht unterbrechen.

Native E/A behält keine entliehene VM, keinen `ScriptInvoker`, keine `Args` und keine Referenzadressen bei. Der Dispatch auf dem Eigentümer-Thread entleiht nur die aktuell gültigen Aufrufdienste; threadübergreifende Bereinigung zieht Wurzeln bis zu einem Safe-Point des Eigentümers zurück. Rückkehren aus persistenten Session-Funktionen bewahren Kontexte und Callbacks derselben Generation. Das reguläre Top-Level-Ende einer VM, das Schließen einer Session oder der Eintritt in Ersetzung/Reload macht Wurzeln ungültig, schließt Kontexte und bricht ausstehende Arbeit ab. Eine fehlgeschlagene Kompilierung vor der Ersetzung bewahrt alte Callbacks; ein späterer Migrations-Rollback belebt ungültig gewordene Netzwerkarbeit nicht wieder, daher müssen Kontexte neu erstellt werden. Externe native Referenzen beleben Skript-Callbacks nicht wieder, und Registrierung oder Dispatch zurückgezogener Callbacks meldet Generationsfehler.

Callbacks dürfen ihren Kontext herunterfahren, ohne auf sich selbst zu warten. `Shutdown` verwirft eingereihte Callbacks, behält bereits besessene Ergebnisse bei und bricht Capture-Zyklen durch Wurzelbereinigung auf. Gewöhnliche exportierte Host-Wurzeln blockieren eine Ersetzung weiterhin bis zu ihrer Freigabe; interne Abschlusswurzeln werden aktiv ungültig gemacht. Eine fehlgeschlagene Initialisierung persistenten Zustands widerruft neue Wurzeln, bevor temporäre Frames/Globals verschwinden. Bereinigungsfehler bleiben sichtbar, und Bereinigung/Zerstörung kann keine neuen asynchronen Wurzeln registrieren. Andere Hosts oder AOT benötigen ihren eigenen Adapter; ein sprachliches `await` ist nicht impliziert.

## Beispiele

```VeroScript
class CompletionFlag
{
public:
	bool done = false;
};
VS::Network::context context = VS::Network::create_context(false);
CompletionFlag flag = CompletionFlag();
VS::Network::operation operation = VS::Network::resolve(context, "localhost", 80, 5000);
operation.on_complete([flag](VS::Network::operation completed) mutable -> void
{
	assert(completed.done());
	print(completed.message_id());
	flag.done = true;
});
for (int round = 0; round < 10000 && !flag.done; ++round)
{
	context.dispatch(64);
	if (!flag.done)
	{
		std::this_thread::sleep(1);
	}
}
assert(flag.done);
context.shutdown();
```

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/completion.md) · [de-DE](completion.md) · [es-ES](../../es-ES/Reference/completion.md) · [fr-FR](../../fr-FR/Reference/completion.md) · [it-IT](../../it-IT/Reference/completion.md) · [ja-JP](../../ja-JP/Reference/completion.md) · [ko-KR](../../ko-KR/Reference/completion.md) · [pt-BR](../../pt-BR/Reference/completion.md) · [ru-RU](../../ru-RU/Reference/completion.md) · [zh-CN](../../zh-CN/Reference/completion.md) · [zh-TW](../../zh-TW/Reference/completion.md)
