# constexpr

`constexpr` requiere un valor escalar en tiempo de compilación. Implica `const` y admite variables locales, de módulo y de espacio de nombres, además de campos explícitamente `static constexpr`.

Las funciones libres, las funciones de espacio de nombres y los métodos estáticos pueden ser `constexpr`, incluidas las plantillas admitidas. Los parámetros y el valor de retorno no `void` deben ser `bool`, enteros de ancho fijo, `char` o enumeraciones. Las funciones admiten variables locales escalares inicializadas, asignaciones, ramificaciones, bucles, `switch` y recursión acotada. Una llamada ordinaria con argumentos en tiempo de ejecución sigue siendo una llamada ordinaria.

Todas las ramas de las instrucciones `if` ordinarias se comprueban; `if constexpr` comprueba solo la rama seleccionada. La ejecución en tiempo de compilación no puede invocar devoluciones de llamada nativas, acceder a estado global mutable, construir objetos ni utilizar referencias, valores de punto flotante, cadenas, contenedores, excepciones o tareas asíncronas. Los parámetros de función ordinarios no pueden inicializar una variable local explícitamente `constexpr`.

Los inicializadores constantes, los argumentos y valores predeterminados de plantilla de valor, las longitudes de arreglos fijos, las etiquetas `case` enteras o de enumeración y los valores de enumeración utilizan el mismo evaluador exacto. El desbordamiento, las conversiones no válidas, la división por cero y el agotamiento de presupuestos son errores; no recurren a la inicialización en tiempo de ejecución. La evaluación en cortocircuito omite la aritmética en las ramas no seleccionadas.

Las declaraciones `constexpr` exportadas utilizan importaciones normales. Compile archivos `.vslib` sin código fuente mediante los servicios de compilación y empaquetado del núcleo para conservar el contexto de definición original y las dependencias auxiliares privadas. Cargar una biblioteca de este tipo no vuelve a ejecutar los procesadores de compilación.

Los hosts configuran `FCompileOptions::ConstantEvaluationLimits`; los usuarios directos del compilador pueden usar `SetConstantEvaluationLimits`. Los valores predeterminados son 1.000.000 unidades de trabajo, 64 llamadas, profundidad de expresión/nativa de 256, 16 MiB de almacenamiento temporal y 8 MiB de caché. Se requieren límites positivos; un tamaño de caché de cero desactiva el almacenamiento en caché. La cancelación del análisis y los plazos límite siguen activos. Los límites de la VM en tiempo de ejecución son independientes.

`is_constexpr()` en los descriptores de reflexión de campos, métodos, funciones y variables globales consulta el calificador compilado. Las vistas de declaración de `std::compiler` exponen `is_constexpr`. Las consultas no ejecutan funciones constantes. Core AOT utiliza el mismo bytecode; los exportadores independientes reducen las constantes aceptadas a literales tipados y mantienen sus restricciones de plantillas existentes.

```VeroScript
constexpr int square(int value)
{
	return value * value;
}
constexpr int capacity = square(8);

int main()
{
	constexpr int count = capacity + 1;
	int input = 3;
	print(count);         // 65
	print(square(input)); // 9
	return 0;
}
```

[constexpr.vs](../../../../Scripts/examples/constexpr.vs)

Los exportadores independientes mantienen sus límites de características existentes. C++ recibe las dimensiones cerradas resueltas de los arreglos; los arreglos fijos rechazados por C# o Python y las constantes genéricas dependientes de la instancia utilizan Core AOT. Los valores predeterminados de función mantienen las restricciones existentes de literales y valores de plantilla.

## Ramas if constexpr

La condición debe ser una constante de tipo `bool`, entero, `char` o enumeración sin ámbito; las enumeraciones con ámbito requieren una conversión explícita. Se admiten llamadas `constexpr` y valores de plantilla; los parámetros ordinarios en tiempo de ejecución no son condiciones constantes. Cada instancia de plantilla selecciona de forma independiente. Ambas ramas deben analizarse sintácticamente, pero solo la rama seleccionada se somete a comprobación de tipos, instanciación posterior, análisis de rutas de retorno y análisis de capturas de lambda. Mantiene su propio ámbito de bloque. Las funciones ordinarias usan la misma regla; un `if` ordinario sigue comprobando ambas ramas.

```VeroScript
template<int N>
int sum()
{
	if constexpr (N == 0)
		return 0;
	else
		return N + sum<N - 1>();
}
```

Las funciones `constexpr` también admiten esta instrucción, pero los parámetros ordinarios no pueden convertirse en su condición ni siquiera durante una llamada constante. La VM, JIT y Core AOT consumen el mismo resultado seleccionado. Las exportaciones de código fuente genéricas dependientes de la instancia mantienen el requisito existente de Core AOT.

Los miembros sin calificar de enumeraciones locales sin ámbito también son condiciones constantes y siguen el sombreado léxico ordinario. Un inicializador `const` evaluado de forma diferida conserva su entorno de declaración, sin verse afectado por declaraciones posteriores. Las expresiones lambda pueden usar constantes de enumeración del entorno envolvente sin capturar almacenamiento en tiempo de ejecución; las enumeraciones locales en plantillas se evalúan por cada instancia concreta.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-reference/constexpr.md) · [de-DE](../../de-DE/language-reference/constexpr.md) · [es-ES](constexpr.md) · [fr-FR](../../fr-FR/language-reference/constexpr.md) · [it-IT](../../it-IT/language-reference/constexpr.md) · [ja-JP](../../ja-JP/language-reference/constexpr.md) · [ko-KR](../../ko-KR/language-reference/constexpr.md) · [pt-BR](../../pt-BR/language-reference/constexpr.md) · [ru-RU](../../ru-RU/language-reference/constexpr.md) · [zh-CN](../../zh-CN/language-reference/constexpr.md) · [zh-TW](../../zh-TW/language-reference/constexpr.md)
