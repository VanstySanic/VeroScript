# Valores e contêineres Python

`Value` é o limite Python para um valor VeroScript explicitamente tipado. Use-o
quando uma API de script exigir uma largura numérica fixa, um tipo de contêiner,
um argumento de referência mutável, um handle de objeto ou um valor que não deva
ser inferido a partir do tipo de tempo de execução do Python.

Cada `Value` possui seu handle nativo. Operações de sessão e chamáveis retidos
também dependem do tempo de vida da sessão. Valores próprios de objetos de host
e seus protocolos permanecem utilizáveis após o fechamento da sessão de origem;
consulte [vinculações de host](host-bindings.md).

## Escalares

```Python
from veroscript import Value

count = Value(4, "int32")
count.value = 5
assert count.value == 5

wide = Value(2.5, "double")
text = Value("hello", "string")
```

As propriedades `kind`, `type_name` e `value` expõem a representação atual do
valor. Use `clone()` para obter outro handle próprio de `Value`. Ele segue a
semântica de clonagem do runtime e não promete uma cópia profunda. Tipos
numéricos como `int8`, `uint16`, `int64`, `float` e `double` permanecem
distintos no limite do Interop.

`Value(None)` cria um valor `null` do VeroScript, e atribuir `None` a um valor
cujo tipo declarado não é anulável gera `TypeError`. Um valor nulo não é o mesmo
que um handle inválido ou vazio.

## Contêineres tipados

Fábricas de contêineres exigem tipos de elemento ou de chave/valor. Isso torna
contêineres vazios inequívocos e evita inferência de tipo no lado Python:

```Python
numbers = Value.array("int", [1, 2, 3])
lookup = Value.map("string", "int", {"one": 1})
ordered = Value.map("string", "int", {"first": 1}, ordered=True)
unique = Value.set("int", [1, 1, 2])
pending = Value.queue("string", ["a"])
urgent = Value.priority_queue("int", [3, 1, 2])
history = Value.stack("int", [1, 2])
window = Value.deque("double", [1.0, 2.0])
channel = Value.channel("int")
```

As fábricas suportadas são `array`, `map`, `set`, `queue`, `priority_queue`,
`stack`, `deque` e `channel`. `len`, iteração, indexação, `get`, `contains`,
`keys`, `values` e `items` expõem comportamento de contêiner Python somente
leitura. As fábricas comuns `map` e `set` usam semântica de chave única e
elemento único; use o runtime do VeroScript ou uma vinculação de host quando um
multimapa ou multiconjunto for necessário. `to_python()` converte um valor em
dados Python comuns onde o tipo suportar essa conversão.

A iteração de mapa e conjunto retorna snapshots próprios. Escalares tornam-se
valores Python comuns; outros elementos têm handles `Value` próprios
independentes. A ordem de um mapa ou conjunto comum não é especificada; um mapa
ordenado preserva a ordem da primeira inserção. A superfície atual de valores do
Python intencionalmente não fornece mutação direta (write-through) de elementos
de contêineres; faça a mutação por meio de uma função VeroScript ou de um
callback de host.

Canais usam `send(value)`, `try_send(value)`, `send_for(value, timeout_ms)`,
`receive()`, `try_receive()`, `receive_for(timeout_ms)` e `close_channel()`.
`try_send` e `send_for` retornam `bool`; os métodos de recebimento não
bloqueante e temporizado retornam um valor ou `None`. `count` informa a contagem
atual de elementos pendentes, `channel_capacity` informa a capacidade
configurada e `channel_closed` informa se o canal está fechado. Um recebimento
bloqueante libera o GIL. O tipo de elemento deve ser suportado pelo contrato de
canal do runtime.

## Referências mutáveis

Declare um parâmetro de host com `HostParameter`:

```Python
from veroscript import HostParameter, Session, Value

with Session() as session:
	session.register_function(
		"bump",
		lambda value: setattr(value, "value", value.value + 1),
		parameters=(HostParameter("int", by_ref=True),),
	)
	session.load_source("int main() { int x = 4; bump(x); print(x); return 0; }", "ref.vs")
	value = Value(4, "int32")
	session.call("bump", value)
	assert value.value == 5
```

`by_ref=True` marca uma referência de script mutável; `const_ref=True` marca uma
referência somente leitura. Um parâmetro não pode definir ambas as flags. A
gravação de volta de referências segue o contrato do runtime do núcleo e não
ocorre após uma chamada com falha ou uma saída explícita.

## Objetos e chamáveis

`Session.construct` retorna um `Value` contendo um objeto de script ou de host.
`get_field`, `set_field` e `call_method` operam nesse valor. Um valor de função
de script pode ser retido enquanto sua sessão proprietária permanecer aberta:

```Python
from veroscript import Session

with Session() as session:
	session.load_source("""
int add(int left, int right) { return left + right; }
function(int, int)->int make_callback() { return add; }
void main() {}
""", "callback.vs")
	function_value = session.call("make_callback")
	with session.retain_callable(function_value) as callback:
		result = callback(20, 22)
		assert result == 42
```

Chamáveis retidos expõem `closed` e `is_valid` para que um host possa distinguir
um wrapper fechado explicitamente de um chamável cujo alvo de script não é mais
válido. Eles são confinados à thread criadora por padrão. `weak_this=True` evita
reter o receptor quando o chamável é um método, mas o chamador deve então lidar
com um receptor expirado conforme o resultado do runtime.

## Tempo de vida e erros

Instâncias de `Value` possuem seus handles nativos de valor, que são liberados
quando os objetos Python são destruídos. O gerenciador de contexto está
disponível para sessões e chamáveis retidos; um `Value` não possui um método
público `close()` separado. Um valor retornado por uma operação de sessão
pertence ao chamador. `TypeMismatchError` indica que o valor Python ou o tipo
declarado não corresponde ao contrato de valor do VeroScript.

Valores próprios de host Python retêm seus callbacks de clonagem/igualdade/hash
enquanto permanecem vivos, mesmo que os callbacks formem um ciclo de referência
ou a sessão de origem seja fechada. A limpeza automática de sessão em sua thread
criadora preserva esses protocolos ativos. Use um gerenciador de contexto de
sessão para limpeza determinística; feche a sessão em sua thread criadora antes
de entregar o valor final a outra thread.

`count`, `channel_capacity` e `channel_closed` são propriedades somente leitura,
sem parênteses. O exemplo completo a seguir é concluído sem saída.

```Python
from veroscript import Value

channel = Value.channel("int", 1)
assert channel.channel_capacity == 1 and not channel.channel_closed
assert channel.try_send(42)
assert channel.count == 1
assert channel.receive() == 42
channel.close_channel()
assert channel.channel_closed
```

## Numéricos exatos

`RuntimeCapabilities.NUMERICS` identifica o suporte do Core a bigint/rational.
Esses valores permanecem instâncias opacas de `Value` com
`kind == "host_object"`; `NumericKind(value.numeric_kind)` verifica `BIGINT`,
`RATIONAL` ou `NONE`. Eles são passados a scripts e callbacks de host como
`Value`, sem conversão automática para inteiros ou floats do Python.

`session.numerics.bigint(text)`, `rational(text)` e
`parse(text, NumericKind.BIGINT)` analisam texto explícito. `to_text(value)`
retorna texto canônico. `convert(value, type_name, exact_float=False)` retorna
um `Value` preservando o tipo inteiro fixo, `float` ou `double` solicitado;
estouro e uma conversão inexata com `exact_float=True` geram erro.

```Python
from veroscript import Backend, NumericKind, Session

with Session(backend=Backend.VM) as session:
	numerics = session.numerics
	integer = numerics.bigint("18446744073709551615")
	assert integer.numeric_kind == NumericKind.BIGINT
	assert numerics.convert(integer, "uint64").value == 18446744073709551615
	assert numerics.to_text(numerics.rational("6/18")) == "1/3"
```

`Session.set_numeric_limits` aceita argumentos nomeados `max_value_bits`,
`max_input_bytes`, `max_output_bytes`, `max_scratch_bytes` e `max_work_units`.
Zero seleciona padrões finitos do Core. Esses orçamentos de operação não limitam
a memória total do processo. Operações numéricas de sessão exigem uma sessão
ociosa em sua thread criadora. Dentro de um callback de host, use
`current_numerics()` para o contexto ativo emprestado; seus métodos falham fora
de um callback ativo. Operações numéricas nativas liberam o GIL. A saída Python
AOT autônoma não suporta bigint/rational.

## Propriedade de valor dependente de módulo

Consulte [SDK Interop — Propriedade de valor dependente de módulo](../../../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md#value-domain-confinement).

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/values.md) · [de-DE](../de-DE/values.md) · [es-ES](../es-ES/values.md) · [fr-FR](../fr-FR/values.md) · [it-IT](../it-IT/values.md) · [ja-JP](../ja-JP/values.md) · [ko-KR](../ko-KR/values.md) · [pt-BR](values.md) · [ru-RU](../ru-RU/values.md) · [zh-CN](../zh-CN/values.md) · [zh-TW](../zh-TW/values.md)
