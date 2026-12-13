# variant — Contenitore dinamico di valori

`variant` è un tipo Core; non è richiesta alcuna importazione. `std::variant` e `variant` indicano lo stesso tipo. Memorizza un singolo valore insieme al relativo tipo sorgente canonico, oppure uno stato vuoto.

Una destinazione `variant` nota incapsula implicitamente un valore concreto. La lettura richiede un `cast<T>` o `try_cast<T>` esplicito; `variant_is<T>` verifica il tipo esatto memorizzato e non esegue conversioni. Anche `optional<T>` e `try_cast` sono integrati e non richiedono alcuna importazione della libreria standard. `cast<T>` da un contenitore vuoto fallisce; `try_cast<T>` da un contenitore vuoto o in caso di mancata corrispondenza ordinaria di conversione restituisce un `optional` vuoto. Gli errori di clonazione, l'annullamento e i limiti rimangono errori.

Una copia di `variant` condivide un contenitore immutabile. Incapsulare o estrarre una struct di script acquisisce uno snapshot per valore; classi e contenitori mantengono la loro normale semantica a riferimenti. Viene preservato il tipo statico dichiarato, inclusi un tipo base e un `null` tipizzato. Un `null` tipizzato è presente e differisce da un `variant` vuoto. Un `nullptr` grezzo richiede prima una variabile tipizzata concreta.

È definita solo l'uguaglianza tra `variant`: devono corrispondere sia il tipo canonico sia la normale uguaglianza del payload. Non esistono aritmetica dinamica, ricerca di membri, chiamata, estrazione implicita, ordinamento o hashing. Le chiavi `variant`, il trasferimento tramite canali e gli argomenti/risultati/catture/globali dei worker contenenti `variant` vengono rifiutati; sono consentiti i valori locali al worker. `NativeArray` e gli ordinari `array`/`map` possono contenere `variant`.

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

La VM supporta l'intera semantica. Mixed/asmjit ricadono in sicurezza sulla VM per le istruzioni `variant` non supportate. Il bytecode portabile e i pacchetti preservano dichiarazioni e istruzioni. Gli esportatori AOT autonomi C++, C# e Python rifiutano esplicitamente le dipendenze da `variant` prima di generare l'output. Il debugger espone i figli in sola lettura `$present`, `$type` e `$value`; `type<variant>().kind()` restituisce `"variant"`.

## SDK

Vedere [SDK di interoperabilità — variant](../../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md#exported-value-lifetime).

Quando un oggetto esportato sopravvive a una chiamata host e i suoi metodi o il suo distruttore necessitano dei globali dello script, usare la modalità di sessione persistente esistente: in C++ `SetHotReloadEnabled(true)`, in C# `HotReloadEnabled` o in Python `hot_reload_enabled=True`. La normale esecuzione temporanea rilascia il proprio stato globale al termine della chiamata.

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

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/standard-library/variant.md) · [de-DE](../../de-DE/standard-library/variant.md) · [es-ES](../../es-ES/standard-library/variant.md) · [fr-FR](../../fr-FR/standard-library/variant.md) · [it-IT](variant.md) · [ja-JP](../../ja-JP/standard-library/variant.md) · [ko-KR](../../ko-KR/standard-library/variant.md) · [pt-BR](../../pt-BR/standard-library/variant.md) · [ru-RU](../../ru-RU/standard-library/variant.md) · [zh-CN](../../zh-CN/standard-library/variant.md) · [zh-TW](../../zh-TW/standard-library/variant.md)
