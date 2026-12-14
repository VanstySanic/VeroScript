# Operadores

Los operadores calculan, comparan, combinan o modifican valores de expresiones. VeroScript admite operadores aritméticos, de comparación, lógicos, a nivel de bits, de asignación, de indexación, de acceso a miembros y condicionales.

## Categorías de operadores

| Categoría | Operadores |
| --- | --- |
| Aritméticos | `+`, `-`, `*`, `/`, `%` |
| Comparación | `==`, `!=`, `<`, `>`, `<=`, `>=`, `in` |
| Lógicos | `!`, `&&`, `||` |
| A nivel de bits | `&`, `|`, `^`, `<<`, `>>` |
| Asignación | `=`, `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`, `>>=` |
| Incremento/decremento | `++`, `--` |
| Condicional | `condition ? when_true : when_false` |
| Acceso | `.`, `::`, `[]`, `()` |

## Precedencia y asociatividad

Los siguientes niveles están ordenados de menor a mayor precedencia:

| Nivel | Operadores | Asociatividad |
| --- | --- | --- |
| Asignación | `=`, `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`, `>>=` | derecha |
| Condicional | `?:` | derecha |
| O lógico | `||` | izquierda |
| Y lógico | `&&` | izquierda |
| O a nivel de bits | `|` | izquierda |
| XOR a nivel de bits | `^` | izquierda |
| Y a nivel de bits | `&` | izquierda |
| Comparación | `==`, `!=`, `<`, `>`, `<=`, `>=`, `in` | izquierda |
| Desplazamiento | `<<`, `>>` | izquierda |
| Aditivos | `+`, `-` | izquierda |
| Multiplicativos | `*`, `/`, `%` | izquierda |
| Prefijo | `!`, `~`, `+`/`-` unarios, `++`/`--` prefijo, `new`, `delete`, conversiones (`cast`) y `&` (marcador explícito de argumento por referencia) | derecha |
| Sufijo/acceso | llamadas `()`, indexación `[]`, `.`, `::`, `++`/`--` sufijo | izquierda |

`&&` y `||` evalúan primero su operando izquierdo y aplican cortocircuito. `?:` evalúa primero su condición y después exactamente una rama. Fuera de estas garantías, no dependas del orden relativo de evaluación de operandos o argumentos de función cuando los efectos secundarios importen; divide ese trabajo en sentencias separadas. La sobrecarga de operadores nunca cambia la precedencia ni la asociatividad. VeroScript no tiene un operador coma general; las expresiones separadas por comas solo se admiten en las cláusulas de inicialización e iteración de un `for` clásico.

Los operadores tienen precedencia y asociatividad definidas por el lenguaje. Usa paréntesis para hacer explícito el orden de cálculo:

```VeroScript
int result = (a + b) * c;
bool valid = (value >= minimum) && (value <= maximum);
```

## Operadores aritméticos

`+`, `-`, `*`, `/` y `%` realizan operaciones numéricas. `+` también puede concatenar valores del mismo tipo de texto:

```VeroScript
int total = 10 + 2;
int remainder = total % 3;
string message = "value: " + to_string(total);
```

`string` y `wstring` no pueden concatenarse directamente entre sí.

## Operadores de comparación y lógicos

Los operadores de comparación producen resultados booleanos. El operador de pertenencia `in` comprueba si un valor está presente en un conjunto (`set`, `multiset`, `ordered_multiset`) o si una clave existe en un mapa (`map`, `multimap`, `ordered_map`, `ordered_multimap`). Los arreglos ordinarios (`array<T>` y arreglos fijos) son rechazados por `in`. Los operadores lógicos combinan expresiones booleanas:

```VeroScript
bool in_range = value >= 0 && value <= 100;
bool invalid = value < 0 || value > 100;
bool enabled = !disabled;
bool has_key = "timeout" in settings;
```

Dado que los operadores de igualdad (`==`, `!=`) y relacionales (`<`, `>`, `<=`, `>=`) comparten el mismo nivel de precedencia asociativo por la izquierda, agrupa explícitamente con paréntesis las comparaciones mixtas: `1 < 2 == true` se evalúa como `(1 < 2) == true` (`true`, y los editores emiten una sugerencia de agrupación), mientras que `true == 1 < 2` se analiza como `(true == 1) < 2` y produce un error de tipo en tiempo de compilación; escribe `true == (1 < 2)` en su lugar.

## Operadores de asignación

`=` realiza una asignación ordinaria. La asignación compuesta combina una operación con la asignación:

```VeroScript
value = 10;
value += 2;
value *= 3;
```

Ambos lados de una asignación deben cumplir las reglas de conversión del lenguaje. La asignación no cambia el tipo estático de la variable del lado izquierdo. Las asignaciones compuestas (`+=`, `-=`, etc.) y los `++`/`--` prefijo/sufijo convierten y escriben de vuelta el valor actualizado en el tipo declarado de la ranura de destino (por ejemplo, las ranuras `int8` o `uint16` conservan su ancho escalar y signo declarados en lugar de ensanchar la ranura).

## Operadores de acceso

El operador de indexación `[]` accede a un elemento de arreglo o contenedor. `.` y `::` están estrictamente separados según la entidad situada a la izquierda:

- Usa `.` para expresiones de valor e instancia: campos de instancia, métodos de instancia y miembros estáticos accedidos a través de una instancia (`obj.static_member`).
- Usa `::` para entidades de ámbito y tipo: espacios de nombres (`std::print`, `Math::add`), miembros estáticos en un tipo (`Counter::total`), tipos anidados, valores de enumeración (`Color::Red`), `Super::member` y llamadas explícitas a métodos de ancestros (`obj.Base::value()`).

```VeroScript
int first = values[0];
point.x = 10;
Color color = Color::Red;
```

Usar `.` en un espacio de nombres, tipo, enumeración o `Super` (como `std.print`, `Color.Red`, `Counter.total` o `Super.value()`), o usar `::` en una expresión de instancia ordinaria (como `point::x`), es un error en tiempo de compilación. Un `::` inicial comienza la búsqueda en el ámbito global o raíz (por ejemplo `::std::print` o `::Math::add`) y no recurre al espacio de nombres actual, a alias locales ni a directivas `using namespace`.

## Sobrecarga de operadores

Los tipos definidos por el usuario pueden declarar métodos de operador para que el tipo participe en operaciones seleccionadas. Una sobrecarga debe cumplir las reglas de parámetros y tipo de retorno del compilador; no sobrecargues un operador con un significado sorprendente para el tipo.

Un operador miembro utiliza el objeto actual como operando izquierdo implícito. Una función de operador no miembro puede declarar sus operandos explícitamente:

```VeroScript
class Vec
{
public:
	int x;

	Vec(int value)
	{
		x = value;
	}

	Vec operator+(Vec other)
	{
		return Vec(x + other.x);
	}

	void operator+=(Vec other)
	{
		x = x + other.x;
	}

	bool operator==(Vec other)
	{
		return x == other.x;
	}

	int operator[](int index)
	{
		return x + index;
	}
};

Vec operator+(int value, Vec vector)
{
	return Vec(value + vector.x);
}

Vec sum = Vec(3) + Vec(4);
Vec shifted = 1 + Vec(2);
int item = sum[0];
```

Las sobrecargas de operadores pueden abarcar operaciones binarias y unarias, asignación compuesta, indexación y sintaxis de llamada a función. Un tipo también puede declarar un operador de conversión como `bool operator bool()` para que un objeto pueda convertirse explícitamente a un valor booleano:

```VeroScript
class Token
{
public:
	int value = 42;
	bool operator bool()
	{
		return value != 0;
	}
};

int main()
{
	Token token = Token();
	bool available = token;
	print(available);
	return 0;
}
```

Los operadores booleanos integrados `&&` y `||` siempre conservan el cortocircuito; las sobrecargas definidas por el usuario no los reemplazan. Un candidato de operador definido por el usuario solo se considera cuando al menos un operando pertenece a un tipo de usuario o de anfitrión sobrecargable, por lo que no se selecciona un operador que requeriría convertir dos operandos primitivos.

Algunas formas de comparación pueden obtener comportamiento reflejado a partir de un operador base declarado, como usar `operator<` para admitir la dirección inversa. Prefiere declarar operadores que expresen directamente la semántica del tipo y mantén los operadores sobrecargados coherentes con su significado habitual.

## Referencias en sobrecargas de operadores

Tanto los operandos de operadores como las llamadas ordinarias vinculan parámetros por referencia automáticamente: `a + b` y `a[i]` no utilizan el marcador de argumento de llamada `&x` (que solo se aplica a llamadas a funciones, métodos y constructores, no a expresiones de operadores). `T&` acepta almacenamiento escribible del mismo tipo canónico (tras la normalización de alias); rechaza objetos `const`, temporales y conversiones numéricas. `const T&` acepta almacenamiento de solo lectura y temporales convertidos.

Cuando las sobrecargas candidatas tienen exactamente el mismo tipo de operando en una única posición de parámetro/operando, se prefiere un candidato por valor frente a un candidato por referencia (y entre `T&` y `const T&` únicamente, un lvalue mutable prefiere `T&` mientras que un lvalue de solo lectura prefiere `const T&`). Cuando varios operandos favorecen cada uno a un candidato diferente (por ejemplo, un candidato es mejor en el operando izquierdo y otro es mejor en el operando derecho), ningún candidato domina y el compilador rechaza la expresión como genuinamente ambigua.

Un operador que devuelve `T&` puede usarse como destino de asignación o como alias local. Un resultado `const T&` es de solo lectura. La constancia del receptor y las restricciones de acceso a miembros también se aplican a los operadores sobrecargados. Las comprobaciones de tiempo de vida de los retornos por referencia siguen aplicándose; `return this` hace referencia al identificador del objeto actual.

El incremento/decremento prefijo no utiliza parámetros de miembro explícitos; el sufijo utiliza una etiqueta `int` por valor. Una sobrecarga libre prefijo toma el operando, y una sobrecarga libre sufijo toma el operando más la etiqueta. Una sobrecarga explícita determina su valor de retorno: una asignación compuesta `void` no puede usarse como valor de objeto, y un resultado no `void` no se asigna automáticamente de vuelta al destino.

`operator()` acepta argumentos predeterminados y parámetros variádicos tipados del lenguaje. Otros operadores no pueden usar ninguno de los dos. El `operator=` miembro toma un parámetro; el `operator=` libre se rechaza. La inicialización de declaración mantiene su comportamiento de inicialización existente.

Solo `operator()` y `operator[]` pueden declararse `static`. Los operadores heredados usan los argumentos genéricos de su tipo declarante. Los campos estáticos y las variables globales de espacio de nombres pueden vincular parámetros por referencia; un campo de una estructura temporal no puede vincular una referencia mutable.

Estas reglas amplían el modelo de operadores existente de VeroScript. Los operadores libres `operator[]`/`operator()`, las comparaciones reflejadas y la asignación compuesta sintetizada siguen siendo extensiones del lenguaje. Los identificadores de clase y los valores de estructura conservan la semántica de VeroScript; esto no constituye soporte completo de punteros, referencias rvalue o movimiento de C++.

Los ejemplos de esta sección apuntan a los backends de ejecución VM, mixto y JIT. Los exportadores AOT de código fuente tienen límites de capacidad separados: las nuevas combinaciones de operadores con referencias, sobrecargas de asignación, etiquetas sufijo y valores predeterminados/variádicos de invocables aún no se exportan y se rechazan explícitamente.

```VeroScript
class Cell
{
public:
	int value = 0;
	int& operator[](int index)
	{
		return value;
	}
	const int& operator[](int index) const { return value; }
	void operator()(int& target, const int& delta = 1) const { target += delta; }
	Cell& operator=(const int& next)
	{
		value = next;
		return this;
	}
	Cell& operator++()
	{
		value++;
		return this;
	}
	Cell operator++(int tag)
	{
		Cell old = Cell();
		old.value = value;
		value++;
		return old;
	}
};

void main()
{
	Cell cell = Cell();
	cell[0] = 3;
	cell[0] += 2;
	int number = 4;
	cell(number);             // number == 5
	cell(number, 2);          // number == 7
	print((cell++).value);    // 5
	print((++cell).value);    // 7
	(cell = 9)[0] = 10;
	const Cell view = cell;
	print(view[0]);           // 10
}
```

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/operators.md) · [de-DE](../../de-DE/language-basics/operators.md) · [es-ES](operators.md) · [fr-FR](../../fr-FR/language-basics/operators.md) · [it-IT](../../it-IT/language-basics/operators.md) · [ja-JP](../../ja-JP/language-basics/operators.md) · [ko-KR](../../ko-KR/language-basics/operators.md) · [pt-BR](../../pt-BR/language-basics/operators.md) · [ru-RU](../../ru-RU/language-basics/operators.md) · [zh-CN](../../zh-CN/language-basics/operators.md) · [zh-TW](../../zh-TW/language-basics/operators.md)
