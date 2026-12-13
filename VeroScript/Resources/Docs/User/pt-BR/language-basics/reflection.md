# Reflexão

O VeroScript fornece reflexão em tempo de execução para consultar módulos, tipos, herança, globais, funções livres, campos, métodos, membros de enum e metadados de declaração. Operações tipadas também podem acessar campos públicos de instância de script e chamar métodos públicos declarados em classes ou interfaces de script. A reflexão não ignora o controle de acesso normal.

## Objetos de reflexão

A linguagem fornece estes tipos públicos de informação:

- `type<T>` descreve o próprio tipo `T`.
- `field_info<T>` descreve um campo de `T`.
- `method_info<T>` descreve um método de `T`.
- `enum_member_info<T>` descreve um enumerador do tipo enum `T`.
- `module_info` descreve a visão do módulo atual.
- `function_info` descreve uma função livre visível.
- `global_info` descreve uma variável global visível de nível superior.

Esses tipos são fornecidos pelo compilador e não exigem `import`. As consultas usam um nome qualificado de proprietário e um índice baseado em zero. Um índice inválido é relatado como erro de tempo de execução.

## Informações de tipo

Os membros públicos de `type<T>` são:

| Membro | Finalidade |
| --- | --- |
| `name` | Nome curto do tipo. |
| `qualified_name` | Nome qualificado do tipo, adequado para construir `field_info<T>` e `method_info<T>`. |
| `kind()` | Retorna a categoria do tipo. |
| `is_abstract()` | Informa se o tipo é abstrato. |
| `base_count()` / `base_name(i)` | Consulta o número e os nomes dos tipos base diretos. |
| `field_count()` | Retorna o número de campos refletíveis. |
| `method_count()` | Retorna o número de métodos refletíveis. |
| `metadata_count()`, `metadata_key(i)`, `metadata_value(i)` | Consulta metadados na declaração do tipo. |
| `has_metadata(key)`, `metadata(key)` | Busca metadados sem enumerá-los manualmente. |
| `has_annotation(name)` | Testa um nome de anotação; tanto `name` quanto `@name` são aceitos. |
| `enum_member_count()`, `enum_member_name(i)`, `enum_member_value(i)` | Consulta membros de enum. |
| `enum_underlying_type()` | Retorna o tipo subjacente do enum. |
| `is_scoped_enum()` | Informa se o enum possui escopo. |

Consultas específicas de enum fazem sentido apenas para tipos enum. Verifique `kind()` antes de usá-las.

## Informações de campo

Construa uma consulta de campo com `field_info<T>(owner, index)`:

```VeroScript
type<Record> info = type<Record>();
field_info<Record> field = field_info<Record>(info.qualified_name, 0);

print(field.name());
print(field.declared_type());
print(field.runtime_type());
print(field.is_static());
print(field.is_mutable());
```

As informações de campo fornecem:

| Membro | Finalidade |
| --- | --- |
| `name()` | Nome do campo. |
| `declared_type()` | Tipo do campo conforme declarado no código-fonte. |
| `runtime_type()` | Tipo registrado pelo runtime. |
| `is_static()` | Informa se o campo é estático. |
| `is_mutable()` | Informa se o campo usa o modificador contextual `mutable`. |
| `is_declared_on_type()` | Informa se o campo é declarado diretamente no tipo consultado. |
| `metadata_count()`, `metadata_key(i)`, `metadata_value(i)` | Consulta metadados na declaração do campo. |
| `has_metadata(key)`, `metadata(key)`, `has_annotation(name)` | Busca metadados e anotações de campo pelo nome. |

## Informações de método

Construa uma consulta de método com `method_info<T>(owner, index)`:

```VeroScript
method_info<Record> method = method_info<Record>(info.qualified_name, 0);

print(method.name());
print(method.return_type());
print(method.parameter_count());
print(method.parameter_type(0));
print(method.parameter_is_ref(0));
print(method.parameter_is_const(0));
```

As informações de método fornecem:

| Membro | Finalidade |
| --- | --- |
| `name()` | Nome do método. |
| `return_type()` | Tipo de retorno. |
| `parameter_count()` | Número de parâmetros. |
| `parameter_type(i)` | Tipo base do parâmetro `i`. |
| `parameter_name(i)` | Nome do parâmetro `i`. |
| `parameter_is_ref(i)` | Informa se o parâmetro `i` é uma referência. |
| `parameter_is_const(i)` | Informa se o parâmetro `i` é `const` ou uma referência somente leitura. |
| `is_static()` | Informa se o método é estático. |
| `is_virtual()` | Informa se o método é virtual. |
| `is_abstract()` | Informa se o método é abstrato. |
| `is_const()` | Informa se o método-membro é `const`. |
| `is_deleted()` | Informa se o método foi excluído com `= delete`. |
| `is_constructor()` / `is_destructor()` | Informa se o método é um construtor ou destrutor. |
| `metadata_count()`, `metadata_key(i)`, `metadata_value(i)` | Consulta metadados na declaração do método. |
| `has_metadata(key)`, `metadata(key)`, `has_annotation(name)` | Busca metadados e anotações de método pelo nome. |

`parameter_type(i)` retorna o tipo de destino após remover o `&` final (por exemplo, `C&`, `C const&`, `const C&` e `const C const&` informam `parameter_is_ref(i)` como `true`, `parameter_type(i)` como `C`, `C`, `const C`, `const C`, e `parameter_is_const(i)` como `false`, `true`, `false`, `true`). Observe que `parameter_is_const(i)` informa se o slot é `const`; inspecione também `parameter_type(i)` para determinar se um alvo de classe é somente leitura.

## Reflexão executável

`set<V>` não pode gravar em um campo declarado como `const`, mesmo por meio de um receptor gravável. Para um receptor `const`, apenas um campo `mutable` pode ser gravado. `get<V>` ainda pode ler esses campos.

Após selecionar descritores para `Counter::value`, `Counter::add` e `Counter::twice` e criar uma instância chamada `counter`, use um tipo de valor ou de retorno explícito:

```VeroScript
field.set<int>(counter, 10);
int before = field.get<int>(counter);
int after = add.invoke<int>(counter, 5);
int doubled = twice.invoke_static<int>(21);
```

`get<V>` lê um campo público de instância; `set<V>` o grava e atualiza o objeto struct ou classe original. `invoke<R>` chama um método público de instância, incluindo métodos declarados em interfaces, e `invoke_static<R>` chama um método público estático. Um método abstrato de interface resolve para a implementação concreta do receptor; métodos públicos de interface com corpo também são executáveis. `R` pode ser `void`. `V` ou `R` deve corresponder exatamente ao tipo de tempo de execução do membro selecionado. Os argumentos de método são posicionais, avaliados uma vez e verificados em relação à assinatura fixa do descritor antes da invocação. Use `parameter_count()` e `parameter_type(i)` para distinguir sobrecargas. Descritores inválidos, forjados, obsoletos, estrangeiros ou inacessíveis falham em tempo de execução. Membros privados ou protegidos, membros de host, campos estáticos, construtores, destrutores e métodos excluídos continuam consultáveis, mas não podem ser executados por meio dessas APIs. AOT de C++, Python e C# atualmente rejeitam reflexão executável em tempo de compilação. Pacotes de bytecode de compilações de desenvolvimento mais antigas não são suportados. Recompile-os a partir do código-fonte com o compilador atual. Consulte o [exemplo executável completo](../../../../Scripts/examples/reflection_executable.vs).

`invoke` e `invoke_static` oferecem suporte a parâmetros de referência e retornos por referência. Passe argumentos de referência explicitamente como `&value`; seus tipos devem corresponder exatamente, e referências graváveis não podem vincular armazenamento somente leitura. Use `invoke<int&>(receiver, ...)` ou `invoke<const int&>(receiver, ...)` para retornos por referência, e os mesmos argumentos de tipo com `invoke_static`. Referências retornadas preservam aliasing e `const`; leituras de valor comuns as desreferenciam. O armazenamento usa as mesmas células de referência gerenciadas que chamadas comuns, sem copiar argumentos para simular gravação de volta. Todos os argumentos são validados antes de entrar no método. Alterações feitas antes de um método lançar uma exceção seguem a semântica de chamada comum.

Para passar uma referência retornada como outro argumento de referência, primeiro vincule-a a uma referência local e depois passe `&alias`.

Argumentos de objeto também são validados usando seus tipos estáticos no ponto de chamada: upcasts válidos e handles nulos são aceitos, enquanto downcasts implícitos são rejeitados antes de entrar no corpo do método. Use um `cast<T>` explícito antes de passar um valor com downcast. `set<V>` verifica a atribuibilidade do tipo de origem a `V` em tempo de compilação. Expressões `void` não podem ser argumentos.

`set<V>` aplica a conversão verificada de atribuição comum ao seu valor, de modo que um valor `int` pode ser gravado em um campo `int64` com `set<int64>`. Estouro numérico é rejeitado antes de alterar o campo; `V` ainda deve corresponder exatamente ao tipo declarado do campo.

Argumentos de struct e array fixo passados por valor são copiados em cada avaliação de argumento, antes que argumentos posteriores possam modificar a origem. Usar um retorno por referência para inicializar uma variável de valor, passar um argumento por valor ou produzir um retorno por valor também copia o valor. Handles de classe e de interface mantêm sua semântica comum. Recompile pacotes de bytecode antigos a partir do código-fonte para obter essas correções do compilador.

## Informações de módulo, funções livres, globais e membros de enum

`module_info()` expõe as declarações visíveis a partir do módulo de entrada. Use `function_count()`, `global_count()` e `type_count()` como limites e, em seguida, construa `function_info(i)` ou `global_info(i)`. `type_name(i)` retorna cada nome de tipo de script visível. Declarações privadas importadas não são expostas; declarações privadas do módulo de entrada e declarações importadas exportadas permanecem visíveis de acordo com as regras normais de importação/exportação.

`function_info` informa o nome, nome de ligação estável, caminho do módulo, assinatura de retorno e parâmetros, flags de referência/`const`, flags de excluído/exportado e metadados de declaração. `global_info` informa o nome, nome de ligação, caminho do módulo, tipos declarado/de tempo de execução, flags de `const`/exportado e metadados de declaração. Membros de dados estáticos permanecem como campos e não são duplicados em `global_info`.

Para um enum `E`, construa `enum_member_info<E>(type<E>().qualified_name, i)` para inspecionar o nome de um enumerador, seu valor `int64` completo e seus metadados de declaração. Isso complementa as consultas compactas de enum já disponíveis em `type<E>`.

## Metadados de declaração

Declarações podem carregar anotações. A linguagem armazena nomes, chaves e valores de anotação, mas não lhes atribui significado específico de aplicação:

```VeroScript
@entity(sample)
struct BaseRecord
{
	int id;
};

struct Record : BaseRecord
{
	@data(display)
	mutable string label;

	@call(sample)
	virtual int add(const int& value) const
	{
		return id + value;
	}
};
```

Um host, editor ou outra ferramenta pode enumerar essas informações por meio de `metadata_count()`, `metadata_key(i)` e `metadata_value(i)`, ou usar `has_metadata(key)`, `metadata(key)` e `has_annotation(name)` para busca direta. Uma chave ausente retorna uma string vazia em `metadata(key)`; use `has_metadata(key)` quando um valor vazio e uma chave ausente precisarem ser distinguidos. Neste exemplo, `@entity`, `@data` e `@call` são nomes de metadados consultáveis, e não comportamentos de negócio embutidos; um script ou integração de host pode definir suas próprias convenções.

Anotações em um catálogo de vinculação do host e reflexão de script em tempo de execução são duas camadas separadas. Um catálogo de vinculação descreve APIs do host, enquanto os tipos de informação de reflexão consultam o módulo de script compilado atual.

## Exemplo completo

O exemplo a seguir consulta herança, campos, métodos, métodos estáticos, globais de nível superior, membros de enum e metadados de declaração:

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
};

int main()
{
	type<Record> info = type<Record>();
	print("{} ({})", info.name, info.kind());
	print("bases={}, fields={}, methods={}",
		info.base_count(), info.field_count(), info.method_count());

	for (int i = 0; i < info.field_count(); i++)
	{
		field_info<Record> field = field_info<Record>(info.qualified_name, i);
		print("field {}: declared={}, runtime={}, static={}",
			field.name(), field.declared_type(), field.runtime_type(), field.is_static());
	}

	for (int i = 0; i < info.method_count(); i++)
	{
		method_info<Record> method = method_info<Record>(info.qualified_name, i);
		print("method {}: returns={}, params={}, static={}, virtual={}",
			method.name(), method.return_type(), method.parameter_count(),
			method.is_static(), method.is_virtual());
	}

	module_info module = module_info();
	print("module={}, functions={}, globals={}, types={}",
		module.path(), module.function_count(), module.global_count(), module.type_count());

	for (int i = 0; i < module.function_count(); i++)
	{
		function_info function_meta = function_info(i);
		print("function {}: returns={}, exported={}",
			function_meta.name(), function_meta.return_type(), function_meta.is_exported());
	}

	for (int i = 0; i < module.global_count(); i++)
	{
		global_info global_meta = global_info(i);
		print("global {}: declared={}, runtime={}, const={}",
			global_meta.name(), global_meta.declared_type(),
			global_meta.runtime_type(), global_meta.is_const());
	}

	type<RecordState> state_type = type<RecordState>();
	enum_member_info<RecordState> state =
		enum_member_info<RecordState>(state_type.qualified_name, 0);
	print("enum member {}={} annotated={}",
		state.name(), state.value(), state.has_annotation("display"));
	return 0;
}
```

Consulte a entrada sobre reflexão no [Índice de exemplos](../examples.md) para uma versão executável. A API de reflexão é independente do tipo de retorno do ponto de entrada; o exemplo usa `int main` e retorna um código de status explícito do processo.

## Limites e erros

- A reflexão oferece suporte à inspeção e às operações executáveis tipadas mostradas acima; ela não fornece acesso dinâmico irrestrito a membros arbitrários.
- `field_count()`, `method_count()` e as contagens de membros de enum descrevem as informações de tipo atuais em tempo de execução; verifique os limites antes de indexar.
- Informações de tipo ausentes, índices inválidos e consultas inaplicáveis são erros de tempo de execução. Não trate um índice inválido como um resultado vazio.

Para as regras subjacentes de tipos, consulte [Tipos de dados](data-types.md), [Structs](structs.md), [Classes](classes.md) e [Enums](enums.md). Descrições de interface do lado do host são abordadas em [Catálogos de vinculação](../../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/bindings.md).

## Reflexão estruturada

<a id="reflection-metadata-contract"></a>

`type<T>`, `field_info`, `method_info`, `module_info`, `function_info`, `global_info` e `enum_member_info` expõem `annotation_count`/`annotation`/`annotations`, `comment_count`/`comment`/`comments`, `documentation`, `comments_available`, `comments_retention`, `declaration` e `source_metadata`. Verifique as contagens antes de indexar. `annotation_info` e `annotation_argument_info` expõem `argument_count`/`argument`/`arguments`; o acesso tipado ao valor deve corresponder ao tipo escalar. `definition()` retorna informações descritivas registradas; use `is_valid()` quando nenhuma definição puder estar registrada.

A disponibilidade de comentários é selecionada pelo host: `Full`, `Documentation` ou `NoComments`; `Unavailable` significa que as informações de código-fonte estão ausentes. `NoComments` não remove anotações nem documentação registrada separadamente. Objetos de metadados retêm um instantâneo imutável, de modo que o hot reload não redireciona silenciosamente um objeto antigo. Consultas de metadados não ignoram verificações de acesso nem tornam chamável um membro privado.

[Anotações e metadados de código-fonte](annotations.md)

## Reflexão de tipos aninhados

Use `display_name()`, `is_nested()`, `is_local()`, `declaring_type_name()`, `declaring_function_name()` e `access()` para informações de propriedade. `access()` retorna `none` para uma declaração fora de um tipo. `qualified_name` continua sendo a identidade concreta de tempo de execução; nomes de exibição não são chaves de busca.

`nested_type_count()`, `nested_type_name(i)`, `nested_type_parameter_count(i)` e `nested_type_declaration(i)` enumeram declarações de tipo diretamente possuídas e acessíveis, incluindo templates não materializados. As contagens de parâmetros excluem parâmetros externos capturados. Aliases não são tipos adicionais em tempo de execução. O contexto de acesso é fixado ao criar a consulta. Nomes locais/privados não são adicionados à descoberta global.

## Metadados de template

`module_info.template_declaration_count()` enumera declarações abertas sem instanciá-las. Consultas indexadas `template_declaration_id/name/kind/owner` identificam cada registro. `template_parameter_count`, `template_own_parameter_count` e `template_enclosing_parameter_count` separam os ambientes. Consultas de parâmetro recebem `(declaration_index, parameter_index)` e expõem `template_parameter_id/name/kind/value_type/default/is_enclosing`; a lista combinada de parâmetros coloca os parâmetros envolventes primeiro.

`type<T>`, `method_info<T>` e `function_info` expõem `template_declaration_id()`, `template_argument_count()` e as consultas indexadas `template_argument_encoding/name/kind/value_type`. Consultas separadas `template_enclosing_argument_count/encoding/name` descrevem os argumentos envolventes. Declarações comuns têm identidades vazias e contagens zero. As codificações preservam largura inteira, sinal e identidade de enum; nomes de exibição não são chaves de identidade. Consultas abertas não criam métodos executáveis. Contagens existentes de parâmetros somente de tipo mantêm seu significado.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/reflection.md) · [de-DE](../../de-DE/language-basics/reflection.md) · [es-ES](../../es-ES/language-basics/reflection.md) · [fr-FR](../../fr-FR/language-basics/reflection.md) · [it-IT](../../it-IT/language-basics/reflection.md) · [ja-JP](../../ja-JP/language-basics/reflection.md) · [ko-KR](../../ko-KR/language-basics/reflection.md) · [pt-BR](reflection.md) · [ru-RU](../../ru-RU/language-basics/reflection.md) · [zh-CN](../../zh-CN/language-basics/reflection.md) · [zh-TW](../../zh-TW/language-basics/reflection.md)
