# Lambdas y valores de función

Una lambda es un valor de función que puede almacenarse, pasarse e invocarse. Los tipos de función utilizan la escritura `function`; `fn` es su alias compacto.

## Tipos de función

Un tipo de función combina su lista de parámetros y su tipo de retorno. Mantén espacios alrededor de la flecha en código público para que las declaraciones más largas sigan siendo legibles:

```VeroScript
function(int) -> int increment = function(int value) -> int => value + 1;
function() -> string get_name = function() -> string => "VeroScript";
function(int&, int) -> void mutate = function(int& value, int amount) -> void
{
	value += amount;
};
```

Los valores de función pueden ser parámetros, valores de retorno o variables locales:

```VeroScript
int apply(function(int) -> int operation, int value)
{
	return operation(value);
}

function(int) -> int double_value = function(int x) -> int => x * 2;
int result = apply(double_value, 21);
```

`fn(int) -> int` y `function(int) -> int` son equivalentes. La documentación pública y las declaraciones largas generalmente utilizan la escritura completa `function`.

## Expresiones lambda

Una lambda puede usar un cuerpo de expresión o un cuerpo de bloque:

```VeroScript
function(int) -> int increment = function(int x) -> int => x + 1;

function(int) -> int square = function(int x) -> int
{
	return x * x;
};
```

Invoca un valor de función con la misma sintaxis de paréntesis utilizada para una función ordinaria:

```VeroScript
int a = increment(41);
int b = square(5);
```

Cuando un tipo de función tiene un parámetro por referencia, las llamadas vinculan la referencia automáticamente (o aceptan un marcador explícito `&expression` para desambiguación):

```VeroScript
void add_to(int& value, int amount)
{
	value = value + amount;
}

function(int&, int) -> void mutate = add_to;
int value = 40;
mutate(value, 2);
```

## Capturas por valor

Una lambda puede capturar variables locales de un ámbito envolvente. Una lambda ordinaria y `[=]` solicitan captura por valor; una lista explícita captura únicamente los nombres enumerados:

```VeroScript
int base = 40;

function(int) -> int add = function(int x) -> int => x + base;
function(int) -> int add_explicit = [base](int x) -> int => x + base;
```

Las capturas por valor se inicializan cuando se crea la clausura y son de solo lectura de forma predeterminada. Coloca `mutable` después de la lista de parámetros para modificar capturas propias y conservar los cambios entre llamadas. Copiar un valor de función comparte su entorno; evaluar de nuevo la expresión de creación crea un entorno independiente. Un origen `const` sigue siendo `const` para una captura ordinaria.

VM, Mixed, JIT y AOT respaldado por Core utilizan los mismos servicios del entorno de ejecución. La exportación independiente de código fuente a C++/C# admite sus capturas por valor y estáticas locales escalares; las capturas por referencia inicializadas, los objetos estáticos complejos y las referencias a estáticas envolventes requieren una ruta Core. La exportación de código fuente a Python sigue rechazando lambdas y estáticas locales.

La exportación independiente a C++ también requiere Core AOT cuando una lambda devuelve una referencia y posee capturas o un receptor: su referencia nativa no puede retener el almacenamiento de la clausura después de liberarse el valor de función.

Una lista de captura vacía `[]` no captura ninguna variable local envolvente, mientras que los nombres globales siguen estando disponibles mediante la búsqueda de nombres normal:

```VeroScript
function(int) -> int increment = [](int x) -> int => x + 1;
```

## Capturas por referencia

VeroScript admite capturas por referencia. `[&]` captura por referencia las variables locales envolventes que utiliza, y `[&name]` captura por referencia únicamente la variable nombrada. Una captura predeterminada puede combinarse con capturas explícitas por valor:

```VeroScript
int running = 40;
function() -> int next = [&]() -> int
{
	running++;
	return running;
};

print(next());
print(running);

int step = 2;
function() -> int advance = [=, &running]() -> int
{
	running += step;
	return running;
};
```

Las formas de captura disponibles son:

- `[&]`: captura por referencia las variables locales envolventes utilizadas.
- `[&name]`: captura `name` por referencia.
- `[=]` o una lambda `function(...)` ordinaria: captura por valor las variables locales envolventes utilizadas.
- `[=, &name]`: captura por valor de forma predeterminada, excepto `name`.
- `[&, name]`: captura por referencia de forma predeterminada, excepto `name`.
- `[]`: no captura variables locales envolventes.

Una variable local capturada por referencia se promueve a almacenamiento compartido seguro. Por lo tanto, una clausura puede sobrevivir a la función que la creó sin retener una ranura de pila colgante; el ámbito envolvente, otra clausura sobre el mismo enlace y la clausura actual observan el mismo estado mutable. Si el enlace envolvente es `const`, la captura por referencia conserva su naturaleza de solo lectura.

Los nombres en una lista de captura explícita deben referirse a enlaces envolventes permitidos. Una captura no puede repetir redundantemente una forma ya cubierta por una captura predeterminada. Una lista de captura vacía no puede acceder a una variable local envolvente; las globales y los miembros de objeto siguen sujetos a su propia búsqueda de nombres y semántica de identificador.

## Devolver una lambda desde una función miembro

Una función miembro puede devolver un valor de función que captura el estado del objeto actual:

```VeroScript
class Counter
{
public:
	int value;

	Counter(int initial)
	{
		value = initial;
	}

	function() -> int getter()
	{
		return function() -> int => value;
	}
};

Counter counter = Counter(42);
function() -> int get = counter.getter();
int current = get();
```

Aquí `value` es un miembro de objeto en lugar de una variable local ordinaria que ha salido de ámbito. La clausura sigue la semántica de identificador de clase y tiempo de vida del objeto; la captura por referencia cambia cómo se accede a un enlace, no si un objeto arbitrario se copia automáticamente como valor.

Si una lambda utiliza el propio receptor, este sigue la semántica del tipo envolvente. Un receptor de clase se retiene como un identificador compartido, por lo que la clausura puede observar mutaciones posteriores de sus campos. Un receptor de estructura se captura como una instantánea de valor, por lo que las mutaciones posteriores en la estructura original no cambian el receptor capturado. Las lambdas anidadas retienen o copian el receptor ya capturado según la misma regla. Una lambda sin capturas no puede usar `this`.

## Relación con las referencias

Las reglas de llamada para parámetros por referencia, retornos por referencia y orígenes de referencia seguros se tratan en [Referencias y semántica de referencias](references.md). La captura por referencia es una regla de clausura y no puede sustituirse por una captura ordinaria por valor.

Consulta la entrada de Lambda en el [Índice de ejemplos](../examples.md) para ver un ejemplo completo.

## Deducción de retorno, lambdas genéricas y lambdas de plantilla explícita

Las lambdas pueden omitir el `-> ReturnType` explícito tanto en la forma de cuerpo de expresión como en la de cuerpo de bloque, incluso sin un tipo destino `function` esperado:

- **Deducción de retorno**: Sin un tipo de función destino, el tipo de retorno se deduce por valor a partir del cuerpo (por ejemplo `auto inc = [](int x) { return x + 1; };`, o `void` cuando no se devuelve ningún valor). Usa `-> T&` o `-> decltype(auto)` explícito cuando se requiera un retorno por referencia; `-> auto` se rechaza.
- **Lambdas variádicas tipadas**: Las lambdas aceptan un parámetro variádico homogéneo final como `auto count = [](int... xs) { return len(xs); };`, y también pueden convertirse a `fn(array<int>) -> int`.
- **Lambdas genéricas**: Usa parámetros `auto` (`[](auto x, auto y) { return x + y; }`) para aceptar diferentes tipos de argumentos en cada llamada.
- **Lambdas de plantilla explícita**: Las lambdas con corchetes admiten un encabezado de plantilla explícito `[]<typename T>(T a, T b) { return a + b; }` (así como `[]<class T>`, `[]<T>`, parámetros de valor, `requires` y paquetes de parámetros con expresiones de plegado). Las lambdas `fn(...)` y `function(...)` no aceptan encabezados de plantilla `<...>`.

```VeroScript
int main()
{
	auto inc = [](int x) { return x + 1; };
	auto same_add = []<typename T>(T a, T b) { return a + b; };
	auto sum_all = []<typename... Ts>(Ts... xs) { return (0 + ... + xs); };
	auto count_ints = [](int... xs) { return len(xs); };

	assert(inc(2) == 3);
	assert(same_add(1, 2) == 3);
	assert(sum_all(1, 2, 3) == 6);
	assert(count_ints(4, 5) == 2);
	return 0;
}
```

## Capturas inicializadas, `mutable` y estáticas locales

`mutable` permite modificar el estado capturado por valor entre llamadas y funciona tanto con tipos de retorno deducidos como explícitos (por ejemplo `[count = 0]() mutable { return ++count; }` o `[count = 0]() mutable -> int { return ++count; }`).

Para constantes estáticas locales, `static const int value = 42;` y `const static int value = 42;` son equivalentes. Prefiere `static const` para mantener una escritura coherente.

```VeroScript
function() -> int make_counter()
{
	return [count = 0]() mutable -> int { return ++count; };
}

int remember_first(int seed)
{
	static int value = seed;
	return ++value;
}

void capture_example()
{
	auto next = make_counter();
	auto alias = next;
	assert(next() == 1 && alias() == 2);
	int total = 0;
	auto advance = [&target = total, step = 2]() -> int { target += step;
		return target; };
	assert(advance() == 2 && total == 2);
	assert(remember_first(10) == 11 && remember_first(99) == 12);
}
```

Los inicializadores de captura se evalúan una vez, de izquierda a derecha, en el ámbito envolvente. Los nombres nuevos son visibles únicamente en el cuerpo. `[&name = expression]` requiere un lvalue retenible y conserva la constancia del origen. Las globales, los campos estáticos de tipo y las estáticas locales siguen siendo búsquedas directas por nombre; usa una captura inicializada para tomar una instantánea de ellos.

Una estática local se inicializa la primera vez que se alcanza y se comparte entre llamadas posteriores. Las clausuras creadas por la misma expresión lambda comparten sus estáticas de función. Una inicialización fallida puede reintentarse tras una limpieza correcta; la inicialización recursiva informa un error. Los estados de programa, sesiones y trabajadores están aislados. Limpiar el estado vuelve a empezar. No se admiten variables de referencia estáticas.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/lambdas.md) · [de-DE](../../de-DE/language-basics/lambdas.md) · [es-ES](lambdas.md) · [fr-FR](../../fr-FR/language-basics/lambdas.md) · [it-IT](../../it-IT/language-basics/lambdas.md) · [ja-JP](../../ja-JP/language-basics/lambdas.md) · [ko-KR](../../ko-KR/language-basics/lambdas.md) · [pt-BR](../../pt-BR/language-basics/lambdas.md) · [ru-RU](../../ru-RU/language-basics/lambdas.md) · [zh-CN](../../zh-CN/language-basics/lambdas.md) · [zh-TW](../../zh-TW/language-basics/lambdas.md)
