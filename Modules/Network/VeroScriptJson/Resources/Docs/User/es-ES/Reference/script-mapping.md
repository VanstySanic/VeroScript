# Mapeo en script

`VS::Json::converter<T>` convierte objetos de script en una VM activa y genera Schema de entrada/salida. Registra la extensión nativa y luego pasa sus enlaces, procesadores, dependencias y Owners al entorno del módulo antes de compilar. El propietario del proyecto declara la dependencia del proveedor `json`. Un catálogo por sí solo no puede instalar el procesador de compilación. El mapeo nativo en C++ es independiente.

`write(value)` recibe una referencia de solo lectura (`const T&`). `write_with_options/read_with_options/try_write/try_read` y sus variantes con opciones comparten el contrato: un fallo ordinario devuelve false con VS::Json::error y la salida sin cambios; el éxito limpia el error. La cancelación, el tiempo de espera agotado y los fallos irrecuperables de la VM siguen terminando la ejecución.

Los valores escalares bool/entero/flotante finito/cadena conservan los tipos JSON y rangos comprobados sin conversión de entero a double. Las enumeraciones usan nombres de miembro, opcionalmente con JsonName. Los arreglos, colas dobles (*deques*), colas, pilas y colas de prioridad usan el orden de values(), las pilas de abajo arriba. Los conjuntos (*sets*) rechazan duplicados; los multiconjuntos (*multisets*) conservan la multiplicidad. map y ordered_map con claves de cadena usan objetos; otros mapas y todos los multimapas requieren arreglos key_value_pairs. Los campos públicos de instancia de struct/class se mapean, las clases pueden ser nulas y VS::Json::value permanece sin cambios. El orden de contenedores hash sigue su contrato; usa contenedores ordenados para el orden de inserción. Los tipos especiales de host o función necesitan convertidores explícitos.

Anotaciones: JsonName(value) renombra campos o miembros de enumeración; JsonIgnore omite entrada y salida; JsonRequired exige presencia, decidiéndose la nulabilidad por separado; JsonSerializeOnly rechaza la entrada; JsonDeserializeOnly omite la salida; JsonProperty(name,setter) añade un getter const explícito sin parámetros (sin setter implica solo salida); JsonFactory(type) usa create(value,context); JsonConverter(type) selecciona un adaptador. Los campos públicos heredados accesibles se incluyen, los estáticos o inaccesibles se excluyen y los campos const son solo de salida. Los campos opcionales ausentes conservan los valores predeterminados construidos normalmente. Los nombres duplicados y reglas en conflicto fallan. Los campos desconocidos fallan salvo que se use set_ignore_unknown(true).

mapping_options expone ignore_unknown/numeric_enums/key_value_pairs/exact_floating y sus establecedores, además de set_limits(depth,nodes): profundidad 1–256 y nodos positivos. Cada configuración copiada por valor crea un contexto de conversión independiente. instance_pointer usa escape JSON Pointer. Los ciclos de clases fallan; las referencias compartidas en ramas separadas repiten valores. Decode confirma un valor recién construido solo en caso de éxito; las fábricas, propiedades y convertidores aún pueden modificar estado externo.

Los adaptadores implementan static encode(const Target&,VS::Json::value&,mapping_context), decode(VS::Json::value,Target&,mapping_context) y schema(mapping_context). custom_converter<Target,Adapter> requiere además create(value,context) -> Target. Las estructuras sin constructor predeterminado necesitan una fábrica o create; las clases pueden comenzar en null. Usa context.fail/fail_range/adopt(error); false sin diagnóstico se convierte en Callback. converter::encode/decode/schema_nested anidado comparte el contexto. Un Schema personalizado debe describir la conversión real.

schema() devuelve el Schema de entrada; schema_with_options(options,false) devuelve el Schema de salida. Los campos obligatorios, ignorados, desconocidos o prohibidos, los rangos de enteros, los elementos, las enumeraciones y la nulabilidad siguen la dirección seleccionada. Los tipos recursivos usan $defs sin ejecutar constructores. schema_nested almacena en caché por tipo Y dirección; cambiar set_schema_input no puede reutilizar definiciones incorrectas.

Los mapeos automáticos se aplican a tipos declarados directamente en un módulo o espacio de nombres. Los tipos de datos locales o anidados no reciben auxiliares de módulo; JsonFactory/JsonConverter allí informan la restricción de ámbito. Usa custom_converter en un ámbito visible válido. JsonPolymorphic genera en cambio métodos estáticos en una clase de tabla sin plantilla, que sí puede ser local o anidada. Las declaraciones generadas obedecen las reglas de propiedad, visibilidad, construcción y acceso. Resuelve campos, alias, bases y adaptadores en su módulo de declaración; sigue importaciones directas y reexportaciones, aridad y valores predeterminados de plantillas y precedencia de módulos. Conserva parámetros de plantilla de tipo y valor, incluidos valores enteros/bool/enum y expresiones constexpr cualificadas. Los tipos cerrados distintos tienen cachés de Schema distintas; los campos static constexpr siguen excluidos.

Las bibliotecas compiladas con el procesador JSON conservan los métodos de conversión generados. Las bibliotecas .vslib ordinarias pueden recibir mapeos del consumidor para campos públicos accesibles, sujetos a las reglas de construcción y acceso. Toda la generación sigue sujeta a las operaciones del procesador, bytes de código fuente y presupuestos de trabajo. AOT independiente y otros hosts deben declarar su ruta de conversión real admitida; la cobertura de VM no es una garantía multiplataforma.

```cpp
Description.Bindings = Registry.GetBindings();
Description.CompileProcessing.Registry = Registry.GetProcessors();
Description.AvailableDependencies = Registry.GetDependencies();
Description.Owners = Registry.GetOwners();
```

```VeroScript
struct Record
{
public:
	@JsonName(value="record_id") @JsonRequired int64 id = 7;
	string name = "default";
	@JsonIgnore int transient = 0;
};

int main()
{
	Record source = Record();
	VS::Json::value document = VS::Json::converter<Record>::write(source);
	Record result = VS::Json::converter<Record>::read(document);
	VS::Json::schema shape = VS::Json::compile_schema(VS::Json::converter<Record>::schema());
	assert(result.id == 7 && shape.is_valid(document));
	return 0;
}
```

```cpp
static bool encode(const Target& input, VS::Json::value& output, VS::Json::mapping_context context);
static bool decode(VS::Json::value input, Target& output, VS::Json::mapping_context context);
static VS::Json::value schema(VS::Json::mapping_context context);
```

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/script-mapping.md) · [de-DE](../../de-DE/Reference/script-mapping.md) · [es-ES](script-mapping.md) · [fr-FR](../../fr-FR/Reference/script-mapping.md) · [it-IT](../../it-IT/Reference/script-mapping.md) · [ja-JP](../../ja-JP/Reference/script-mapping.md) · [ko-KR](../../ko-KR/Reference/script-mapping.md) · [pt-BR](../../pt-BR/Reference/script-mapping.md) · [ru-RU](../../ru-RU/Reference/script-mapping.md) · [zh-CN](../../zh-CN/Reference/script-mapping.md) · [zh-TW](../../zh-TW/Reference/script-mapping.md)
