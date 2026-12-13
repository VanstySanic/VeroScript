# variant — Dynamische Wertbox

`variant` ist ein Kerntyp; es ist kein Import erforderlich. `std::variant` und `variant` bezeichnen denselben Typ. Er speichert einen Wert zusammen mit seinem kanonischen Quelltyp oder einen leeren Zustand.

Ein bekanntes `variant`-Ziel verpackt einen konkreten Wert implizit. Das Auslesen erfordert ein explizites `cast<T>` oder `try_cast<T>`; `variant_is<T>` prüft den exakt gespeicherten Typ und konvertiert nicht. `optional<T>` und `try_cast` sind ebenfalls integriert und erfordern keinen Import aus der Standardbibliothek. `cast<T>` auf einer leeren Box schlägt fehl; `try_cast<T>` auf einer leeren Box oder bei einer regulären Typabweichung gibt ein leeres `optional` zurück. Klonfehler, Abbrüche und Limits bleiben Fehler.

Eine Kopie von `variant` teilt sich eine unveränderliche Box. Das Verpacken/Entpacken eines Skript-Structs erstellt einen Wert-Snapshot; Klassen und Container behalten ihre normale Referenzsemantik. Der statisch deklarierte Typ bleibt erhalten, einschließlich eines Basistyps und eines typisierten `null`. Ein typisiertes `null` gilt als vorhanden und unterscheidet sich von einem leeren `variant`. Ein rohes `nullptr` erfordert zunächst eine konkret typisierte Variable.

Nur die Gleichheit zwischen zwei `variant`-Werten ist definiert: Sowohl der kanonische Typ als auch die reguläre Nutzdatengleichheit müssen übereinstimmen. Es gibt keine dynamische Arithmetik, keine Member-Suche, keinen Aufruf, kein implizites Entpacken, keine Ordnung und kein Hashing. `variant`-Schlüssel, Kanalübertragungen sowie Worker-Argumente, -Ergebnisse, -Captures und -Globals mit `variant` werden abgelehnt; Worker-lokale Werte sind zulässig. `NativeArray` sowie gewöhnliche `array`- und `map`-Werte können `variant` enthalten.

```vero
import "core.vs";
variant empty;
variant answer = 42;
assert(!variant_has_value(empty));
assert(variant_is<int>(answer));
int exact = cast<int>(answer);
optional<double> converted = try_cast<double>(answer);
map<string, variant> properties = map<string, variant>();
properties["width"] = answer;
properties["text"] = "Save";
assert(cast<int>(properties["width"]) == exact);
```

Die VM unterstützt die vollständige Semantik. Mixed/asmjit fallen bei nicht unterstützten `variant`-Instruktionen sicher auf die VM zurück. Portabler Bytecode und Pakete bewahren Deklarationen und Instruktionen. Eigenständiges C++-, C#- und Python-AOT lehnen `variant`-Abhängigkeiten vor der Ausgabeerzeugung explizit ab. Der Debugger stellt die schreibgeschützten Kindelemente `$present`, `$type` und `$value` bereit; `type<variant>().kind()` gibt `"variant"` zurück.

## SDK

Siehe [Interop SDK — variant](../../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md#exported-value-lifetime).

Wenn ein exportiertes Objekt einen Host-Aufruf überlebt und seine Methoden oder sein Destruktor globale Skriptvariablen benötigen, verwenden Sie den bestehenden persistenten Sitzungsmodus: in C++ `SetHotReloadEnabled(true)`, in C# `HotReloadEnabled` oder in Python `hot_reload_enabled=True`. Gewöhnliche temporäre Ausführungen geben ihren globalen Zustand am Ende des Aufrufs frei.

```text
C:      vs_interop_value_set_variant_empty / vs_interop_value_set_variant
        vs_interop_variant_has_value / vs_interop_variant_get_type_name / vs_interop_variant_get
C#:     value.SetVariantEmpty(); session.CreateVariant(typeName, payload);
        value.VariantHasValue; value.VariantTypeName; value.GetVariantValue();
Python: Value.empty_variant(); session.variant(type_name, payload_value);
        value.set_variant_empty(); value.assign_variant(other_box);
        value.variant_has_value(); value.variant_type_name(); value.variant_get();
C++:    VeroScriptVariant.h, VeroScriptValueRoot.h
        session.MakeVariant(typeName, payload, output, error);
        session.RetainValue(output, root, error); root.Read(); root.Reset();
```

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/standard-library/variant.md) · [de-DE](variant.md) · [es-ES](../../es-ES/standard-library/variant.md) · [fr-FR](../../fr-FR/standard-library/variant.md) · [it-IT](../../it-IT/standard-library/variant.md) · [ja-JP](../../ja-JP/standard-library/variant.md) · [ko-KR](../../ko-KR/standard-library/variant.md) · [pt-BR](../../pt-BR/standard-library/variant.md) · [ru-RU](../../ru-RU/standard-library/variant.md) · [zh-CN](../../zh-CN/standard-library/variant.md) · [zh-TW](../../zh-TW/standard-library/variant.md)
