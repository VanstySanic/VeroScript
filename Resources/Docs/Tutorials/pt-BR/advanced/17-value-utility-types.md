# 17: Valores opcionais, referências fracas e handles compartilhados de struct

Este tutorial constrói um pequeno exemplo de compartilhamento de estado com os tipos utilitários fornecidos pelo compilador do VeroScript. Você aprenderá quando usar `optional<T>`, `weak<T>`, `handle<T>` e `pair<T, U>`, e como diferem suas regras de valor e propriedade.

`shared<T>` é a grafia recomendada de `handle<T>`; ambos os nomes denotam exatamente o mesmo tipo, inclusive dentro de contêineres, funções genéricas e `weak<T>`. `std::shared<T>` e `std::handle<T>` usam essa mesma identidade. `shared<T>()` explícito constrói um wrapper não nulo; atribuir `nullptr` limpa um handle. Para uma carga útil struct, a construção copia o valor para o wrapper, enquanto copiar um handle compartilhado preserva a identidade. `weak<shared<T>>` observa o wrapper; `lock()` retorna um handle forte para esse mesmo objeto ou `nullptr` após a expiração. Verifique o resultado de `lock()` antes de acessar `.value`. A grafia `shared` é um alias de tipo integrado reservado, não uma palavra-chave sintática. Assim como nas regras de genéricos flexíveis existentes, um `handle<T>` declarado pelo usuário com aridade correspondente fornece o tipo por trás de ambas as grafias.

## Objetivo

Ao final, você deverá ser capaz de:

- representar um resultado que pode estar ausente sem usar um valor sentinela;
- observar uma classe sem mantê-la viva;
- compartilhar uma carga útil struct por meio de um handle de classe;
- distinguir snapshots de entradas de map de visualizações graváveis de entrada.

A referência completa é [Tipos utilitários de valor](../../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/value-utility-types.md). Execute cada exemplo com `--check` antes de executá-lo.

## Passo 1: represente um resultado opcional

Use `optional<T>()` para um resultado vazio e `optional<T>(value)` para um resultado que contém um valor. Verifique `has_value()` antes de chamar `get()`:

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

`value_or` é útil quando um valor padrão é suficiente. `get()` é útil após uma verificação explícita de estado; chamá-lo em um optional vazio falha por meio de `assert`. `try_cast<T>` usa o mesmo padrão de resultado para conversões falíveis.

## Passo 2: observe uma classe sem possuí-la

Uma variável de classe é um handle forte. Um valor `weak<T>` observa esse objeto, mas não o mantém vivo:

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

`lock()` retorna um handle forte quando o objeto ainda está vivo e um handle nulo caso contrário. Sempre verifique `expired()` ou verifique o resultado de `lock()` antes de acessar membros. Copiar um valor weak cria outra observação; redefinir uma cópia não redefine outra.

## Passo 3: compartilhe uma carga útil struct

A atribuição de struct normalmente copia um valor. Quando várias partes de um programa precisam modificar uma mesma carga útil struct compartilhada, coloque-a em `handle<T>`:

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

Atribuir um `handle<T>` a outro copia o handle de classe, de modo que ambas as variáveis veem o mesmo `value`. `handle<T>(source)` em vez disso copia a carga útil para um novo objeto compartilhado. Atribuir `nullptr` limpa o handle. O exemplo completo é [examples/handle_struct.vs](../../../../../VeroScript/Resources/Scripts/examples/handle_struct.vs).

## Passo 4: escolha uma visualização `pair`

APIs de map usam `pair<K, V>`. O resultado de `entries()` é um array de snapshots de valor, portanto alterar um snapshot não altera o map. Iterar o map diretamente com `pair<K, V>&` fornece uma visualização gravável de entrada:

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

Use `m.entries()` quando precisar de uma coleção de valores de entrada independentes. Use iteração direta no map quando precisar gravar diretamente em uma entrada. O exemplo completo é [examples/pair_map.vs](../../../../../VeroScript/Resources/Scripts/examples/pair_map.vs).

## Exercícios

1. Altere `find_score` para retornar uma mensagem `optional<string>` em vez de um inteiro.
2. Adicione um segundo observador `weak<Session>` e verifique se redefinir um observador não redefine o outro.
3. Adicione uma função de movimento em `y` ao exemplo `handle<Point>` e chame-a por meio do segundo handle.
4. Adicione um `map<string, Point>` e atualize um campo aninhado por meio de `pair<string, Point>&`.

## O que lembrar

- `optional<T>` representa um valor vazio ou presente e é um tipo de valor.
- `weak<T>` observa uma classe sem estender seu tempo de vida.
- `handle<T>` compartilha um objeto de classe cujo campo público `value` contém a carga útil.
- `pair<K, V>` de `entries()` é um snapshot de valor; uma referência pair obtida por iteração direta no map grava de volta.

Próximo: [Usar o namespace padrão std](14-standard-namespace.md).

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/advanced/17-value-utility-types.md) · [de-DE](../../de-DE/advanced/17-value-utility-types.md) · [es-ES](../../es-ES/advanced/17-value-utility-types.md) · [fr-FR](../../fr-FR/advanced/17-value-utility-types.md) · [it-IT](../../it-IT/advanced/17-value-utility-types.md) · [ja-JP](../../ja-JP/advanced/17-value-utility-types.md) · [ko-KR](../../ko-KR/advanced/17-value-utility-types.md) · [pt-BR](17-value-utility-types.md) · [ru-RU](../../ru-RU/advanced/17-value-utility-types.md) · [zh-CN](../../zh-CN/advanced/17-value-utility-types.md) · [zh-TW](../../zh-TW/advanced/17-value-utility-types.md)
