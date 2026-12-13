# Mapeo en C++

Incluye `VeroScriptJsonMapping.h` y enlaza `VeroScript::Json`; no se requiere Core. Registra campos y propiedades explícitamente con `TObjectMapping<T>` y llama a `TryEncode/TryDecode`. La salida solo cambia en caso de éxito. Decode prepara las conversiones antes de la construcción y asignación normales; un tipo sin constructor predeterminado puede proporcionar una fábrica `shared_ptr<T>`. Los efectos secundarios de constructores, propiedades o convertidores fuera del resultado no se revierten.

Los nombres de campo admiten UTF-8 válido y NUL; las rutas usan el escape de RFC 6901. Los campos desconocidos fallan salvo que `bIgnoreUnknownFields` esté activo; `FFieldOptions` controla required/ignore/serialize/deserialize. Un campo solo de salida en la entrada falla; los campos ignorados se omiten. Las direcciones duplicadas o en conflicto hacen fallar el registro. Añade los campos base explícitamente; los miembros estáticos y las propiedades no se reflejan automáticamente, y solo se ejecutan los descriptores de acceso Property registrados.

Los booleanos, enteros de hasta 64 bits, flotantes finitos y cadenas UTF-8 propias conservan su tipo JSON. Los enteros no pasan por double. `bExactFloatingPoint` rechaza el redondeo; en caso contrario se permite redondeo flotante comprobado. vector/list/deque/arrays fijos se mapean a arreglos y se comprueban los tamaños fijos. set rechaza duplicados y multiset los conserva; el orden de iteración corresponde al contrato del contenedor. Los mapas de claves de cadena únicas usan objetos por defecto; otros mapas y multimapas requieren `bMapAsPairs`. optional/shared_ptr/unique_ptr aceptan null, mientras que los valores ordinarios no. Las enumeraciones registradas usan nombres salvo que `bEnumsAsNumbers` esté activo, y siguen rechazando valores no registrados. Los tipos no compatibles sin registrar fallan en lugar de emitir objetos vacíos.

`RegisterConverter<T>` proporciona callbacks tipados de encode/decode/Schema. `FMappingContext::Encode/Decode/Schema` recursivo comparte ruta, presupuesto y cancelación. Cada llamada congela una instantánea del registro; las copias del registro comparten el estado de registro, pero un reemplazo no altera una llamada activa. El Owner del convertidor debe retener código, destructor y RTTI. Los shared_ptr mapeados devueltos y anidados retienen el conjunto de convertidores de la llamada, incluidas copias y alias, tras la destrucción del registro o del contenedor externo. Mover objetos por valor o usar otro bloque de control requiere tu propio propietario de código. El Owner de RTTI de la primera clave de tipo permanece hasta que desaparecen el registro y las instantáneas; los callbacks y fábricas se destruyen antes que los Owners, fuera del bloqueo del registro, incluida una inserción fallida.

Los ciclos en la ruta activa informan `json.cycle`; compartir en ramas separadas repite valores, sin restaurar la identidad del grafo. `TryMappingSchema<T>(Input/Output, ...)` usa los mismos campos y direcciones, `$defs/$ref`, rangos de enteros, longitudes y enumeraciones. Un Schema personalizado ausente es un error. Las invariantes de construcción, comparaciones personalizadas, unicidad de claves en mapas de pares y conversión flotante exacta siguen siendo comprobaciones del decodificador. `FMappingOptions::Limits` y FWork prestado acotan los bytes de JSON compacto, profundidad, nodos, texto y números. Los errores conservan el primer error y ruta; la cancelación no confirma ninguna salida.

```cpp
#include <VeroScriptJsonMapping.h>
using namespace VeroScript::Json;

struct Settings
{
	std::string Name;
	int Port = 8080;
};
FMappingRegistry registry;
FError error;
FFieldOptions required;
required.bRequired = true;
bool registered = TObjectMapping<Settings>("app::Settings")
	.Field("name", &Settings::Name, required)
	.Field("port", &Settings::Port)
	.Register(registry, error);

FJsonValue input;
std::shared_ptr<Settings> settings;
bool decoded = registered && TryParse("{\"name\":\"Vero\"}", input, error)
	&& TryDecode(input, settings, error, registry);
// Successful decoding preserves the constructed default port, 8080.
```

```cpp
FJsonValue input_schema, output_schema;
bool ok = TryMappingSchema<Settings>(EMappingDirection::Input, input_schema, error, registry)
	&& TryMappingSchema<Settings>(EMappingDirection::Output, output_schema, error, registry);
```

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/native-mapping.md) · [de-DE](../../de-DE/Reference/native-mapping.md) · [es-ES](native-mapping.md) · [fr-FR](../../fr-FR/Reference/native-mapping.md) · [it-IT](../../it-IT/Reference/native-mapping.md) · [ja-JP](../../ja-JP/Reference/native-mapping.md) · [ko-KR](../../ko-KR/Reference/native-mapping.md) · [pt-BR](../../pt-BR/Reference/native-mapping.md) · [ru-RU](../../ru-RU/Reference/native-mapping.md) · [zh-CN](../../zh-CN/Reference/native-mapping.md) · [zh-TW](../../zh-TW/Reference/native-mapping.md)
