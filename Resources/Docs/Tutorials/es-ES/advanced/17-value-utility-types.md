# 17: Valores opcionales, referencias débiles e identificadores compartidos de struct

Este tutorial construye un pequeño ejemplo de compartición de estado con los tipos utilitarios proporcionados por el compilador de VeroScript. Aprenderás cuándo usar `optional<T>`, `weak<T>`, `handle<T>` y `pair<T, U>`, y en qué se diferencian sus reglas de valor y propiedad.

`shared<T>` es la forma recomendada de `handle<T>`; ambos nombres designan exactamente el mismo tipo, incluso dentro de contenedores, funciones genéricas y `weak<T>`. `std::shared<T>` y `std::handle<T>` comparten esa misma identidad. Un `shared<T>()` explícito construye un envoltorio no nulo; asignar `nullptr` limpia un identificador. Para una carga útil `struct`, la construcción copia el valor dentro del envoltorio, mientras que copiar un identificador compartido conserva la identidad. `weak<shared<T>>` observa el envoltorio; `lock()` devuelve un identificador fuerte hacia ese mismo objeto o `nullptr` tras caducar. Comprueba el resultado de `lock()` antes de acceder a `.value`. La grafía `shared` es un alias de tipo integrado reservado, no una palabra clave de sintaxis. Al igual que las reglas genéricas blandas existentes, un `handle<T>` declarado por el usuario con la misma aridad proporciona el tipo detrás de ambas formas.

## Objetivo

Al terminar deberías ser capaz de:

- representar un resultado que puede estar ausente sin recurrir a un valor centinela;
- observar una clase sin mantenerla viva;
- compartir una carga útil `struct` mediante un identificador de clase;
- distinguir entre instantáneas de entradas de mapa y vistas escribibles de entradas.

La referencia completa es [Tipos utilitarios de valor](../../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/value-utility-types.md). Ejecuta cada ejemplo con `--check` antes de ejecutarlo.

## Paso 1: representar un resultado opcional

Usa `optional<T>()` para un resultado vacío y `optional<T>(value)` para un resultado con valor. Comprueba `has_value()` antes de llamar a `get()`:

```VeroScript
optional<int> find_score(bool available)
{
	if (available)
	{
		return optional<int>(95);
	}
	return optional<int>();
}

int main()
{
	optional<int> missing = find_score(false);
	print(missing.value_or(0));

	optional<int> found = find_score(true);
	if (found.has_value())
	{
		print(found.get());
	}

	return 0;
}
```

`value_or` es útil cuando basta un valor predeterminado. `get()` es útil tras una comprobación explícita de estado; invocarlo sobre un opcional vacío falla mediante `assert`. `try_cast<T>` usa el mismo patrón de resultado para conversiones que pueden fallar.

## Paso 2: observar una clase sin poseerla

Una variable de clase es un identificador fuerte. Un valor `weak<T>` observa ese objeto pero no lo mantiene vivo:

```VeroScript
class Session
{
public:
	int id = 0;
};

int main()
{
	Session owner = Session();
	owner.id = 42;

	weak<Session> watcher = weak<Session>(owner);
	if (!watcher.expired())
	{
		Session locked = watcher.lock();
		print(locked.id);
	}

	owner = nullptr;
	print(watcher.expired());
	return 0;
}
```

`lock()` devuelve un identificador fuerte cuando el objeto sigue vivo y un identificador nulo en caso contrario. Comprueba siempre `expired()` o el resultado de `lock()` antes de acceder a los miembros. Copiar un valor débil crea otra observación; restablecer una copia no restablece la otra.

## Paso 3: compartir una carga útil struct

La asignación de `struct` normalmente copia un valor. Cuando varias partes de un programa deban mutar una misma carga útil `struct` compartida, colócala en `handle<T>`:

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;
};

void move_right(handle<Point> point)
{
	point.value.x += 1;
}

int main()
{
	shared<Point> first = shared<Point>(Point());
	handle<Point> second = first;

	first.value.x = 10;
	move_right(second);
	print(first.value.x);
	print(second.value.x);

	return 0;
}
```

Asignar un `handle<T>` a otro copia el identificador de clase, por lo que ambas variables ven el mismo `value`. En cambio, `handle<T>(source)` copia la carga útil en un nuevo objeto compartido. Asignar `nullptr` limpia el identificador. El ejemplo completo es [examples/handle_struct.vs](../../../../../VeroScript/Resources/Scripts/examples/handle_struct.vs).

## Paso 4: elegir una vista de `pair`

Las API de mapas usan `pair<K, V>`. El resultado de `entries()` es un array de instantáneas de valor, así que modificar una instantánea no modifica el mapa. Iterar directamente el mapa con `pair<K, V>&` ofrece una vista escribible de la entrada:

```VeroScript
int main()
{
	ordered_map<string, int> scores = ordered_map<string, int>();
	scores["alice"] = 95;
	scores["bob"] = 88;

	for (pair<string, int> snapshot : scores.entries())
	{
		print("{} -> {}", snapshot.first, snapshot.second);
	}

	for (pair<string, int>& entry : scores)
	{
		entry.second += 1;
	}

	for (auto& [key, value] : scores)
	{
		print("{} -> {}", key, value);
	}

	return 0;
}
```

Usa `m.entries()` cuando necesites una colección de valores de entrada independientes. Usa iteración directa sobre el mapa cuando necesites escribir directamente en una entrada. El ejemplo completo es [examples/pair_map.vs](../../../../../VeroScript/Resources/Scripts/examples/pair_map.vs).

## Ejercicios

1. Cambia `find_score` para que devuelva un mensaje `optional<string>` en lugar de un entero.
2. Añade un segundo observador `weak<Session>` y verifica que restablecer uno no restablece el otro.
3. Añade una función de desplazamiento en `y` al ejemplo de `handle<Point>` y llámala a través del segundo identificador.
4. Añade un `map<string, Point>` y actualiza un campo anidado mediante `pair<string, Point>&`.

## Qué recordar

- `optional<T>` representa un valor ausente o presente y es un tipo de valor.
- `weak<T>` observa una clase sin prolongar su tiempo de vida.
- `handle<T>` comparte un objeto de clase cuyo campo público `value` contiene la carga útil.
- `pair<K, V>` obtenido de `entries()` es una instantánea por valor; una referencia `pair` de iteración directa sobre el mapa escribe en el mapa.

Siguiente: [Usar el espacio de nombres estándar std](14-standard-namespace.md).

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/advanced/17-value-utility-types.md) · [de-DE](../../de-DE/advanced/17-value-utility-types.md) · [es-ES](17-value-utility-types.md) · [fr-FR](../../fr-FR/advanced/17-value-utility-types.md) · [it-IT](../../it-IT/advanced/17-value-utility-types.md) · [ja-JP](../../ja-JP/advanced/17-value-utility-types.md) · [ko-KR](../../ko-KR/advanced/17-value-utility-types.md) · [pt-BR](../../pt-BR/advanced/17-value-utility-types.md) · [ru-RU](../../ru-RU/advanced/17-value-utility-types.md) · [zh-CN](../../zh-CN/advanced/17-value-utility-types.md) · [zh-TW](../../zh-TW/advanced/17-value-utility-types.md)
