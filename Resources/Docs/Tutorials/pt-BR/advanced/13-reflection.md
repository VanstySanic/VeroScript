# 13: Reflexão em tempo de execução

Este tutorial constrói um pequeno inspetor de tipos para explicar a API de reflexão do VeroScript. A reflexão expõe metadados do sistema de tipos do script atual e operações tipadas para campos e métodos públicos de script. Ela é útil para ferramentas, editores e adaptadores de serialização; não transforma membros arbitrários em uma interface dinâmica de chamada por string nem contorna o controle de acesso.

## Passo 1: adicione metadados às declarações

Anotações podem ser anexadas a tipos, campos, métodos, funções livres, globais e membros de enum:

```VeroScript
@setting(primary)
export const int ReflectionVersion = 1;

@utility(sample)
export int echo_value(const int& value)
{
	return value;
}

enum class RecordState
{
	@display(primary)
	Ready,
	Archived
};

struct BaseRecord
{
	int id;

	int read_id() const
	{
		return id;
	}
};

@entity(sample)
struct Record : BaseRecord
{
	@data(display)
	mutable string label;

	@call(sample)
	virtual int add(const int& value) const
	{
		return id + value;
	}

	static int identity(int value)
	{
		return value;
	}

	int score;

	int add_score(int amount)
	{
		score += amount;
		return score;
	}
};
```

A linguagem armazena nomes, chaves e valores de anotações, mas não interpreta seu significado específico de aplicativo. Aqui `entity`, `data` e `call` são convenções de metadados definidas pelo usuário, não palavras-chave que geram comportamento automaticamente.

Os passos seguintes continuam no mesmo arquivo. Mantenha esta declaração `Record` e substitua ou estenda `main` à medida que avançar.

## Passo 2: obtenha informações de tipo

`type<Record>` descreve o próprio `Record`:

```VeroScript
int main()
{
	type<Record> info = type<Record>();
	print("name={}, qualified={}", info.name, info.qualified_name);
	print("kind={}, abstract={}", info.kind(), info.is_abstract());
	print("fields={}, methods={}", info.field_count(), info.method_count());
	return 0;
}
```

`name` é o nome curto e `qualified_name` é o nome qualificado. Objetos de informação de campo e método são construídos com esse nome qualificado e um índice baseado em zero, portanto é comum manter primeiro um objeto `type<T>`.

## Passo 3: enumere campos

Leia cada campo com `field_info<Record>(info.qualified_name, i)`:

```VeroScript
int main()
{
	type<Record> info = type<Record>();

	for (int i = 0; i < info.field_count(); i++)
	{
		field_info<Record> field = field_info<Record>(info.qualified_name, i);
		print("field {}: declared={}, runtime={}, static={}, mutable={}",
			field.name(), field.declared_type(), field.runtime_type(),
			field.is_static(), field.is_mutable());

		for (int j = 0; j < field.metadata_count(); j++)
		{
			print("  metadata {}={}", field.metadata_key(j), field.metadata_value(j));
		}
	}

	return 0;
}
```

As informações de campo também relatam se um campo é declarado diretamente no tipo atual e se usa o modificador contextual `mutable`. `declared_type()` é útil para exibir a declaração no código-fonte, enquanto `runtime_type()` exibe o tipo registrado pelo runtime.

## Passo 4: enumere métodos e parâmetros

`method_info<T>` fornece modificadores de método e informações de parâmetros:

```VeroScript
int main()
{
	type<Record> info = type<Record>();

	for (int i = 0; i < info.method_count(); i++)
	{
		method_info<Record> method = method_info<Record>(info.qualified_name, i);
		print("method {}: returns={}, static={}, virtual={}, const={}",
			method.name(), method.return_type(), method.is_static(),
			method.is_virtual(), method.is_const());

		for (int j = 0; j < method.parameter_count(); j++)
		{
			print("  param {}: name={}, type={}, ref={}, const={}",
				j, method.parameter_name(j), method.parameter_type(j),
				method.parameter_is_ref(j), method.parameter_is_const(j));
		}
	}

	return 0;
}
```

`parameter_type(j)` retorna o tipo subjacente após remover `ref` ou `const ref`. Verifique `parameter_is_ref(j)` e `parameter_is_const(j)` separadamente quando uma ferramenta precisar reconstruir a semântica completa do parâmetro.

## Passo 5: inspecione a superfície do módulo

`module_info` enumera as funções livres, globais de nível superior e tipos de script visíveis a partir do módulo de entrada. Construa `function_info(i)` e `global_info(i)` com índices limitados pelas suas contagens:

```VeroScript
module_info module = module_info();
print("module={}, globals={}, types={}",
	module.path(), module.global_count(), module.type_count());

for (int i = 0; i < module.function_count(); i++)
{
	function_info function_meta = function_info(i);
	print("{} -> {}", function_meta.name(), function_meta.return_type());
}

for (int i = 0; i < module.global_count(); i++)
{
	global_info global_meta = global_info(i);
	print("global {}: declared={}, const={}",
		global_meta.name(), global_meta.declared_type(), global_meta.is_const());
}
```

Todos os descritores de declaração fornecem `has_metadata(key)`, `metadata(key)` e `has_annotation(name)`. Para anotações de membros de enum, construa `enum_member_info<E>(type<E>().qualified_name, i)`.

Por exemplo, leia o primeiro membro de `RecordState`:

```VeroScript
type<RecordState> state_type = type<RecordState>();
enum_member_info<RecordState> state =
	enum_member_info<RecordState>(state_type.qualified_name, 0);

print("{}={}, annotated={}",
	state.name(), state.value(), state.has_annotation("display"));
```

## Passo 6: trate contagens e erros

Consultas de reflexão usam contagens e índices em vez de retornar um objeto dinâmico possivelmente vazio. Verifique contagens de campos, métodos, funções, globais, tipos ou membros de enum antes de indexar. Índices fora do intervalo, informações de tipo ausentes e consultas inaplicáveis são erros em tempo de execução.

A reflexão executável tipada é limitada a campos de instância públicos de script e métodos de instância ou estáticos públicos de script. Ela não contorna o controle de acesso nem fornece busca e invocação irrestritas baseadas em string. Nomes no formato `__reflection_*` são símbolos auxiliares internos, não uma API de script, e não devem ser usados diretamente.

## Passo 7: leia, grave e invoque membros selecionados

Selecione descritores pelos seus metadados e forneça o tipo exato do campo ou retorno para a operação tipada. Argumentos de método são posicionais:

```VeroScript
int main()
{
	type<Record> info = type<Record>();
	int score_index = -1;
	int add_index = -1;
	int identity_index = -1;
	for (int i = 0; i < info.field_count(); i++)
	{
		field_info<Record> candidate = field_info<Record>(info.qualified_name, i);
		if (candidate.name() == "score")
		{
			score_index = i;
		}
	}
	for (int i = 0; i < info.method_count(); i++)
	{
		method_info<Record> candidate = method_info<Record>(info.qualified_name, i);
		if (candidate.name() == "add_score")
		{
			add_index = i;
		}
		if (candidate.name() == "identity")
		{
			identity_index = i;
		}
	}
	if (score_index < 0 || add_index < 0 || identity_index < 0) return 1;

	field_info<Record> score = field_info<Record>(info.qualified_name, score_index);
	method_info<Record> add = method_info<Record>(info.qualified_name, add_index);
	method_info<Record> identity = method_info<Record>(info.qualified_name, identity_index);
	Record record = Record();
	score.set<int>(record, 10);
	print("score={}", score.get<int>(record));
	print("add_score={}", add.invoke<int>(record, 5));
	print("identity={}", identity.invoke_static<int>(21));
	return 0;
}
```

`get<V>` e `set<V>` operam em um campo de instância; `invoke<R>` chama um método de instância e `invoke_static<R>` chama um método estático. O tipo de valor ou retorno do membro selecionado deve corresponder exatamente a `V` ou `R`. A referência completa documenta assinaturas não suportadas e limites específicos de backend.

## Exercícios

1. Adicione um método estático a `Record` e localize-o com `is_static()`.
2. Exiba as bases diretas de `Record` com `base_count()` e `base_name(i)`.
3. Exiba os membros de `RecordState` com `enum_member_count()`, `enum_member_name(i)` e `enum_member_value(i)`.
4. Escreva uma ferramenta que imprima apenas campos que carregam metadados `@data`.

Consulte [Reflexão](../../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/reflection.md) para as regras completas. O exemplo de inspeção é [`examples/reflection.vs`](../../../../../VeroScript/Resources/Scripts/examples/reflection.vs), e as operações executáveis são mostradas em [`examples/reflection_executable.vs`](../../../../../VeroScript/Resources/Scripts/examples/reflection_executable.vs). Descrições de interface do host e reflexão de script são camadas separadas; catálogos do host são cobertos em [Catálogos de vinculação](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/bindings.md).

Isto conclui o caminho principal de tutoriais. Use a [referência da cadeia de ferramentas](../../../User/pt-BR/toolchain/index.md) ou a [referência da biblioteca padrão](../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/index.md) sempre que precisar.

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/advanced/13-reflection.md) · [de-DE](../../de-DE/advanced/13-reflection.md) · [es-ES](../../es-ES/advanced/13-reflection.md) · [fr-FR](../../fr-FR/advanced/13-reflection.md) · [it-IT](../../it-IT/advanced/13-reflection.md) · [ja-JP](../../ja-JP/advanced/13-reflection.md) · [ko-KR](../../ko-KR/advanced/13-reflection.md) · [pt-BR](13-reflection.md) · [ru-RU](../../ru-RU/advanced/13-reflection.md) · [zh-CN](../../zh-CN/advanced/13-reflection.md) · [zh-TW](../../zh-TW/advanced/13-reflection.md)
