# Lambdas e valores de função

Uma lambda é um valor de função que pode ser armazenado, passado e invocado. Tipos de função usam a grafia `function`; `fn` é seu alias compacto.

## Tipos de função

Um tipo de função combina sua lista de parâmetros e seu tipo de retorno. Mantenha espaços ao redor da seta em código público para que declarações mais longas permaneçam legíveis:

```VeroScript
function(int) -> int increment = function(int value) -> int => value + 1;
function() -> string get_name = function() -> string => "VeroScript";
function(int&, int) -> void mutate = function(int& value, int amount) -> void
{
	value += amount;
};
```

Valores de função podem ser parâmetros, valores de retorno ou variáveis locais:

```VeroScript
int apply(function(int) -> int operation, int value)
{
	return operation(value);
}

function(int) -> int double_value = function(int x) -> int => x * 2;
int result = apply(double_value, 21);
```

`fn(int) -> int` e `function(int) -> int` são equivalentes. A documentação pública e declarações mais longas geralmente usam a grafia completa `function`.

## Expressões lambda

Uma lambda pode usar tanto um corpo de expressão quanto um corpo de bloco:

```VeroScript
function(int) -> int increment = function(int x) -> int => x + 1;

function(int) -> int square = function(int x) -> int
{
	return x * x;
};
```

Invoque um valor de função com a mesma sintaxe de parênteses usada para uma função comum:

```VeroScript
int a = increment(41);
int b = square(5);
```

Quando um tipo de função possui um parâmetro de referência, as chamadas vinculam a referência automaticamente (ou aceitam um marcador explícito `&expression` para desambiguação):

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

Uma lambda pode capturar variáveis locais de um escopo envolvente. Uma lambda comum e `[=]` solicitam captura por valor; uma lista explícita captura apenas os nomes listados:

```VeroScript
int base = 40;

function(int) -> int add = function(int x) -> int => x + base;
function(int) -> int add_explicit = [base](int x) -> int => x + base;
```

Capturas por valor são inicializadas quando a closure é criada e são somente leitura por padrão. Coloque `mutable` após a lista de parâmetros para modificar capturas próprias e manter as alterações entre chamadas. Copiar um valor de função compartilha seu ambiente; avaliar a expressão de criação novamente cria um ambiente independente. Uma origem `const` permanece `const` em uma captura comum.

VM, Mixed, JIT e Core-backed AOT usam os mesmos serviços de runtime. A exportação autônoma de código-fonte C++/C# oferece suporte às suas capturas por valor e variáveis estáticas locais escalares; capturas por referência inicializadas, objetos estáticos complexos e referências a estáticas envolventes exigem um caminho Core. A exportação de código-fonte Python ainda rejeita lambdas e variáveis estáticas locais.

A exportação autônoma de C++ também exige Core AOT quando uma lambda retorna uma referência e possui capturas ou um receptor: sua referência nativa não pode reter o armazenamento da closure depois que o valor de função é liberado.

Uma lista de captura vazia `[]` não captura nenhuma variável local envolvente, enquanto nomes globais permanecem disponíveis por meio da busca de nomes normal:

```VeroScript
function(int) -> int increment = [](int x) -> int => x + 1;
```

## Capturas por referência

O VeroScript oferece suporte a capturas por referência. `[&]` captura por referência as variáveis locais envolventes que utiliza, e `[&name]` captura apenas a variável nomeada por referência. Uma captura padrão pode ser combinada com capturas explícitas por valor:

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

As formas de captura disponíveis são:

- `[&]`: captura por referência as variáveis locais envolventes utilizadas.
- `[&name]`: captura `name` por referência.
- `[=]` ou uma lambda `function(...)` comum: captura por valor as variáveis locais envolventes utilizadas.
- `[=, &name]`: captura por valor por padrão, exceto `name`.
- `[&, name]`: captura por referência por padrão, exceto `name`.
- `[]`: não captura nenhuma variável local envolvente.

Uma variável local capturada por referência é promovida para armazenamento compartilhado seguro. Uma closure pode, portanto, sobreviver à função que a criou sem reter um slot de pilha pendente; o escopo envolvente, outra closure sobre a mesma vinculação e a closure atual observam o mesmo estado mutável. Se a vinculação envolvente for `const`, a captura por referência preserva sua natureza somente leitura.

Nomes em uma lista de captura explícita devem referir-se a vinculações envolventes permitidas. Uma captura não pode repetir redundantemente uma forma já coberta por uma captura padrão. Uma lista de captura vazia não pode acessar uma variável local envolvente; globais e membros de objeto permanecem sujeitos à sua própria busca de nomes e semântica de handle.

## Retornando uma lambda de uma função-membro

Uma função-membro pode retornar um valor de função que captura o estado do objeto atual:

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

Aqui `value` é um membro de objeto, e não uma variável local comum que saiu de escopo. A closure ainda segue a semântica de handle de classe e de tempo de vida do objeto; a captura por referência altera como uma vinculação é acessada, não se um objeto arbitrário é copiado automaticamente como valor.

Se uma lambda usar o próprio receptor, o receptor segue a semântica do tipo envolvente. Um receptor de classe é retido como um handle compartilhado, de modo que a closure pode observar mutações posteriores nos campos. Um receptor de struct é capturado como um instantâneo de valor, de modo que mutações posteriores na struct original não alteram o receptor capturado. Lambdas aninhadas retêm ou copiam o receptor já capturado de acordo com a mesma regra. Uma lambda sem capturas não pode usar `this`.

## Relação com referências

As regras de chamada para parâmetros de referência, retornos por referência e origens seguras de referência são abordadas em [Referências e semântica de referência](references.md). A captura por referência é uma regra de closure e não pode ser substituída por uma captura por valor comum.

Consulte a entrada sobre Lambda no [Índice de exemplos](../examples.md) para um exemplo completo.

## Dedução de retorno, lambdas genéricas e lambdas com template explícito

Lambdas podem omitir o `-> ReturnType` explícito tanto na forma de expressão quanto na forma de bloco, mesmo sem um tipo de destino `function` esperado:

- **Dedução de retorno**: Sem um tipo de função de destino, o tipo de retorno é deduzido por valor a partir do corpo (por exemplo, `auto inc = [](int x) { return x + 1; };`, ou `void` quando nenhum valor é retornado). Use `-> T&` ou `-> decltype(auto)` explícito quando for necessário retorno por referência; `-> auto` é rejeitado.
- **Lambdas variádicas tipadas**: Lambdas aceitam um parâmetro variádico homogêneo final, como `auto count = [](int... xs) { return len(xs); };`, e também podem converter para `fn(array<int>) -> int`.
- **Lambdas genéricas**: Use parâmetros `auto` (`[](auto x, auto y) { return x + y; }`) para aceitar tipos de argumento diferentes em cada chamada.
- **Lambdas com template explícito**: Lambdas com colchetes oferecem suporte a um cabeçalho de template explícito `[]<typename T>(T a, T b) { return a + b; }` (e `[]<class T>`, `[]<T>`, parâmetros de valor, `requires` e pacotes de parâmetros com expressões fold). Lambdas `fn(...)` e `function(...)` não aceitam cabeçalhos de template `<...>`.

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

## Capturas inicializadas, `mutable` e variáveis estáticas locais

`mutable` permite modificar estado capturado por valor entre chamadas e funciona tanto com tipos de retorno deduzidos quanto explícitos (por exemplo, `[count = 0]() mutable { return ++count; }` ou `[count = 0]() mutable -> int { return ++count; }`).

Para constantes estáticas locais, `static const int value = 42;` e `const static int value = 42;` são equivalentes. Prefira `static const` para manter a grafia consistente.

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

Inicializadores de captura são avaliados uma vez, da esquerda para a direita, no escopo envolvente. Novos nomes são visíveis apenas no corpo. `[&name = expression]` exige um lvalue retível e preserva o `const` da origem. Globais, campos estáticos de tipo e estáticas locais permanecem buscas diretas de nome; use uma captura inicializada para obter um instantâneo deles.

Uma variável estática local é inicializada na primeira vez em que é alcançada e é compartilhada por chamadas posteriores. Closures da mesma expressão lambda compartilham suas variáveis estáticas de função. Uma inicialização que falha pode tentar novamente após limpeza bem-sucedida; inicialização recursiva reporta um erro. Estados de programa, sessões e workers são isolados. Limpar o estado recomeça a inicialização. Variáveis de referência estáticas não são suportadas.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/lambdas.md) · [de-DE](../../de-DE/language-basics/lambdas.md) · [es-ES](../../es-ES/language-basics/lambdas.md) · [fr-FR](../../fr-FR/language-basics/lambdas.md) · [it-IT](../../it-IT/language-basics/lambdas.md) · [ja-JP](../../ja-JP/language-basics/lambdas.md) · [ko-KR](../../ko-KR/language-basics/lambdas.md) · [pt-BR](lambdas.md) · [ru-RU](../../ru-RU/language-basics/lambdas.md) · [zh-CN](../../zh-CN/language-basics/lambdas.md) · [zh-TW](../../zh-TW/language-basics/lambdas.md)
