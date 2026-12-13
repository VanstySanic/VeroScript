# variant — Contenedor de valor dinámico

`variant` es un tipo de Core; no se requiere ninguna importación. `std::variant` y `variant` nombran el mismo tipo. Almacena un valor con su tipo fuente canónico, o un estado vacío.

Un destino `variant` conocido envuelve implícitamente un valor concreto. La lectura requiere un `cast<T>` o `try_cast<T>` explícito; `variant_is<T>` comprueba el tipo exacto almacenado y no realiza conversiones. `optional<T>` y `try_cast` también están integrados y no requieren importación de la biblioteca estándar. `cast<T>` desde un contenedor vacío falla; `try_cast<T>` desde un contenedor vacío o ante una discrepancia ordinaria de conversión devuelve un opcional vacío. Los fallos de clonación, la cancelación y los límites siguen siendo errores.

Una copia de `variant` comparte un contenedor inmutable. Envolver o extraer una estructura de script toma una instantánea por valor; las clases y contenedores conservan su semántica normal por referencia. Se preserva el tipo estático declarado, incluido un tipo base y un nulo tipado. Un nulo tipado está presente y difiere de un `variant` vacío. Un `nullptr` sin tipo requiere primero una variable tipada concreta.

Solo se define la igualdad entre `variant` y `variant`: tanto el tipo canónico como la igualdad normal de la carga útil deben coincidir. No hay aritmética dinámica, búsqueda de miembros, llamadas, desempaquetado implícito, ordenación ni hash. Las claves `variant`, la transferencia por canal y los argumentos/resultados/capturas/globales de trabajadores que contengan `variant` se rechazan; los valores locales de trabajador están permitidos. `NativeArray` y los valores ordinarios de `array`/`map` pueden contener `variant`.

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

La VM admite la semántica completa. Mixed/asmjit recurren de forma segura a la VM para las instrucciones de `variant` no compatibles. El bytecode portable y los paquetes preservan declaraciones e instrucciones. AOT independiente de C++, C# y Python rechaza explícitamente las dependencias de `variant` antes de generar salida. El depurador expone los hijos de solo lectura `$present`, `$type` y `$value`; `type<variant>().kind()` devuelve `"variant"`.

## SDK

Consulte [Interop SDK — variant](../../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md#exported-value-lifetime).

Cuando un objeto exportado sobrevive a una llamada del anfitrión y sus métodos o destructor necesitan variables globales del script, utilice el modo de sesión persistente existente: `SetHotReloadEnabled(true)` en C++, `HotReloadEnabled` en C# o `hot_reload_enabled=True` en Python. La ejecución temporal ordinaria libera su estado global al finalizar la llamada.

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

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/standard-library/variant.md) · [de-DE](../../de-DE/standard-library/variant.md) · [es-ES](variant.md) · [fr-FR](../../fr-FR/standard-library/variant.md) · [it-IT](../../it-IT/standard-library/variant.md) · [ja-JP](../../ja-JP/standard-library/variant.md) · [ko-KR](../../ko-KR/standard-library/variant.md) · [pt-BR](../../pt-BR/standard-library/variant.md) · [ru-RU](../../ru-RU/standard-library/variant.md) · [zh-CN](../../zh-CN/standard-library/variant.md) · [zh-TW](../../zh-TW/standard-library/variant.md)
