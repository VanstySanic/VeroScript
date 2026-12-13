# Python-SDK

`VeroScriptPython` ist der CPython-Adapter für die VeroScript-Interop-ABI. Er
ermöglicht einer Python-Anwendung, VeroScript zu laden und auszuführen,
Skriptfunktionen aufzurufen, typisierte Python-Callbacks und -Klassen
bereitzustellen, Metadaten zu inspizieren sowie mit Paketen und Werten zu
arbeiten, ohne private C++-Laufzeittypen zu verwenden.

Das Paket unterstützt VM-, Mixed- und JIT-Ausführung, strukturierte Diagnosen,
typisierte Skalar- und Containerwerte, Host-Funktionen und -Klassen,
Quell-Overlays, Hot Reload, JIT-Richtlinien und -Statistiken, Reflection,
Paketoperationen, beibehaltene Callables, externe Serialisierung,
Mutationsereignisse sowie Lokalisierung.

## Installation und Laufzeitgrenze

Installieren Sie das veröffentlichte Wheel mit:

```text
python -m pip install veroscript
```

Die Erweiterung verlangt eine exakte Übereinstimmung mit der nativen
Interop-ABI: `0x00000102` (0.1.2). Eine Abweichung löst beim Import von
`veroscript` einen `ImportError` aus. Belassen Sie die nativen Bibliotheken des
Wheels zusammen; ersetzen Sie dessen Interop-Bibliothek nicht durch eine aus
einem anderen Release. Nach einem erfolgreichen Import meldet
`veroscript.ABI_VERSION` die ABI und `veroscript.RUNTIME_VERSION` die
Laufzeitversion.

Das Wheel enthält die Python-Erweiterung, die passende Interop-Bibliothek,
Laufzeitkataloge, Typinformationen und Dateien der Standardbibliothek. Die
Python-Laufzeit wird von der Host-Anwendung bereitgestellt. Die native
Erweiterung ist spezifisch für die CPython-Minor-Version; installieren Sie
daher ein Wheel, das zur verwendeten Python-Version und Architektur passt.

Das Paket ist typisiert: `py.typed` und der native `_veroscript.pyi`-Vertrag
sind für statische Typprüfer enthalten. Python-Host-Callbacks fordern den GIL
erneut an; Callback-Ausnahmen werden als `CallbackError` gemeldet, statt über
die C-ABI abgewickelt zu werden.

Veröffentlichte Wheels unterstützen Standard-CPython 3.11–3.15 mit aktiviertem
GIL; Debug- und Free-Threaded-Interpreter werden nicht unterstützt. Wählen Sie
ein Wheel passend zu Ihrem Betriebssystem, Ihrer Prozessarchitektur und Ihrer
CPython-Minor-Version. Linux-Wheels behalten ihre native Plattformkompatibilität
bei; gehen Sie nicht davon aus, dass ein auf einer anderen Linux-Distribution
erstelltes Wheel auf Ihrer Distribution funktioniert.

Das native Modul in einem Python-SDK-Archiv oder -Installer passt nur zu der
CPython-Minor-Version, die für dieses Paket verwendet wurde. Um eine andere
unterstützte Minor-Version zu verwenden, installieren Sie das passende Wheel in
der Umgebung dieses Interpreters.

## Minimale Ausführung

```Python
from veroscript import Backend, Session

source = """
int main(string[] args)
{
	print("arguments={}", len(args));
	return 0;
}
"""

with Session(backend=Backend.MIXED, script_args=("one", "two")) as session:
	result = session.load_source(source, "main.vs")
	if not result.success:
		raise RuntimeError(result.diagnostics)
	result = session.run()
	if not result.success:
		raise RuntimeError(result.diagnostics)
```

## Dokumentationsübersicht

- [Sessions und Ausführung](session.md): Konfiguration, Laden, Aufrufe, Ergebnisse, Backends, JIT-Richtlinie, Hot Reload und Threading.
- [Werte und Container](values.md): Skalarwerte, typisierte Container, Kanäle, Eigentümerschaft und beibehaltene Callables.
- [Host-Bindings](host-bindings.md): typisierte Funktionen, Dekoratoren, Python-Klassen, Callbacks und Mutationsbehandlung.
- [Pakete, Reflection und Lokalisierung](packages.md): Pakete, Metadaten, Reflection, Serialisierung, Referenzen und Sprachkataloge.
- [Python AOT](aot.md): eigenständige Python-Generierung, Quell-Bundles, unterstützte Semantik und bewusste Ausschlüsse.
- [Python-Frontend](frontend.md): statische Analyse von typisiertem Python und der Deklarations-AST.
- [Python BindGen](bindgen.md): typisierte Python-Deklarationen zu Binding Catalog v1 und Projektartefakten.
- [Python-Transpiler](transpiler.md): strenge Konvertierung von typisiertem Python-Quelltext in validiertes VeroScript.

Die Sprachreferenz bleibt die maßgebliche Quelle für Syntax und Semantik von
VeroScript. Dieses Modul dokumentiert die Python-Grenze und macht Python-Syntax
nicht zu VeroScript-Syntax.

[Python unter Android und iOS](mobile.md)

## Verwalteter Speicher

Host-API: `session.memory` / `current_memory()` / `set_memory_limits`. Siehe
die Referenz zu [`std::memory`](../../../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/memory.md)
für Eigentümerschaft, Kontingente, Ablauf von Views und Leases.

- [Verwalteter Speicher vom Host aus](memory.md)

## variant

Siehe [Interop-SDK — variant](../../../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md#exported-value-lifetime).

```python
from veroscript import Session, Value
with Session() as session:
	payload = Value(42, kind="int32")
	box = session.variant("int", payload)
	assert box.variant_has_value()
	assert box.variant_type_name() == "int"
	extracted = box.variant_get()
	assert extracted.value == 42
```

Laden Sie eine Anwendung mit `Session.load_application(absolute_path, options=...)`
und prüfen Sie das Ergebnis, bevor Sie `run()` aufrufen. Pfade in den
Host-Optionen müssen absolut sein. Folgen Sie dem
[Anwendungsladevertrag](../../../../../../../VeroScriptApplication/Resources/Docs/User/de-DE/index.md)
für Umgebungs-, Signatur- und Vertrauenskonfiguration.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
