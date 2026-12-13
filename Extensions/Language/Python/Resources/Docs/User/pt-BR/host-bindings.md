# Vinculações de host Python

Instâncias próprias de `Value` de objetos de host e suas verificações de subtipo permanecem seguras após o fechamento da `Session` de origem. A pesquisa de tipo usa referências fracas a classes Python. Valores com protocolos de clonagem/igualdade/hash retêm o grafo de callbacks necessário para usar esses protocolos, inclusive como chaves de mapa/conjunto, até que o último valor relacionado seja liberado. Valores sem esses protocolos não retêm classes não relacionadas nem o grafo de callbacks da sessão.

Registre funções e classes de host antes de carregar código-fonte que faça
referência a elas. O adaptador Python sempre fornece uma assinatura VeroScript
explícita; anotações do callback por si só não definem o tipo visível ao script.

## Funções tipadas

```Python
from veroscript import HostParameter, Session, Value

with Session() as session:
	session.register_function(
		"py_add",
		lambda left, right: left + right,
		return_type="int",
		parameters=("int", "int"),
		documentation="Adds two integers.",
	)

	@session.host_function(
		"py_bump",
		parameters=(HostParameter("int", by_ref=True),),
	)
	def py_bump(value: Value) -> None:
		value.value += 1
```

Parâmetros escalares são convertidos em valores Python comuns. Um parâmetro
`ref` mutável é entregue como `Value`, e atribuir a seu `.value` grava de volta
no script. `HostParameter` também carrega nome e documentação opcionais;
`const_ref` expõe uma referência somente leitura.

Os nomes de tipos declarados devem ser nomes válidos do VeroScript/Interop. Use
assinaturas recursivas de contêiner ou função quando necessário, por exemplo
`array<int>`, `map<string, int>` ou `fn(int)->int`, conforme o contrato de
vinculação. Um callback de host deve retornar um valor compatível com seu tipo
de retorno declarado.

## Classes apoiadas em Python

```Python
class Counter:
	def __init__(self, initial: int) -> None:
		self.value = initial

	def add(self, delta: int) -> int:
		self.value += delta
		return self.value

with Session() as session:
	counter = session.register_class("Counter", Counter)
	counter.constructor(parameters=("int",))
	counter.method("Add", "add", return_type="int", parameters=("int",))
```

`register_class` cria uma descrição de classe de host. `HostClass` expõe
`constructor(...)`, `method(...)`, `static_method(...)`, `property(...)` e
`field(...)` para construtores, métodos de instância/estáticos, descritores de
propriedade Python e atributos comuns. Membros de classes de host atualmente
usam assinaturas descritas explicitamente. Assinaturas de funções e membros de
host podem usar escalares, objetos de host registrados, `enum<Name>` e grafias
de contêineres aninhados como `array<int>` e `map<string,PythonObject>`; valores
não escalares de callback são representados por `Value`. Membros de classes de
host atualmente aceitam parâmetros por valor, enquanto funções livres suportam
adicionalmente parâmetros escalares `ref` mutáveis e parâmetros `const_ref`
somente leitura.

`field(...)` expõe um atributo de instância comum por meio de um getter ativo e
um setter gravável por padrão. Passe `writable=False` para acesso somente
leitura. `property(...)` destina-se a descritores `property` do Python e segue o
contrato de getter/setter do descritor.

`register_struct(...)` descreve um tipo com semântica de valor apoiado em
Python. Registre um callback de clonagem com `protocol(...)` sempre que o
VeroScript puder copiar o valor; um valor usado como chave de mapa ou conjunto
também precisa de callbacks de igualdade e hash. Use `register_enum(...)` para
um enum de host `IntEnum` ou `IntFlag`; um `enum.Enum` comum é rejeitado.
Modelos genéricos de classe e struct de host são registrados com
`register_generic_class(...)` ou `register_generic_struct(...)` e devem ser
instanciados explicitamente com `instantiate(...)` antes de carregar código-fonte
dependente. Para uma classe de host herdável, passe `inheritable=True` para
`register_class(...)` e forneça um `subclass_factory` por meio de
`protocol(...)` quando subclasses de script precisarem criar instâncias
gerenciadas.

Objetos de host são contados por referência por meio do contrato de valor do
Interop. O objeto Python permanece enraizado enquanto um valor nativo retiver
sua carga útil de host.

Quando um tipo de host base registrado é usado em uma assinatura, uma instância
gerenciada de um subtipo compatível registrado pode ser passada pelo mesmo
limite de objeto de host. O runtime usa a relação de subtipo registrada durante
a validação de tipos; ele não infere compatibilidade a partir de uma classe
Python não relacionada.

## Serialização e callbacks de mutação

A serialização externa é registrada antes de carregar código-fonte:

```Python
session.register_serializer(
	"Counter",
	1,
	lambda type_name, version, fields: str(fields["value"]).encode(),
	lambda data, version: {"value": int(data)},
)
```

O serializador recebe o nome de tipo qualificado pelo módulo, a versão de
mutação e o mapeamento de campos. O desserializador retorna nomes de campos
mapeados para valores escalares Python ou objetos `Value` explícitos.
`serialize_object` e `deserialize_object` executam as operações correspondentes
em uma instância.

`apply_class_defaults(instance)` aplica padrões de classe registrados após a
criação ou carregamento de um objeto. `set_mutation_callback` observa gravações
de campos e mutações de contêineres. Uma exceção de callback é relatada após o
retorno da operação nativa; ela não reverte uma mutação que já ocorreu.

## Metadados e interceptação de instância

`register_annotation(...)` registra um vocabulário de anotações e seus
argumentos permitidos. `register_type_alias(...)` registra um alias de tipo
concreto ou genérico. Essas declarações afetam o contrato de host e os metadados
de reflexão; elas não inferem uma assinatura de callback a partir de uma
anotação de tipo Python.

Nomes de anotações correspondem exatamente por padrão. Use
`register_annotation("@GuiWidget", case_sensitive=False)` para ignorar maiúsculas
e minúsculas de letras ASCII em inscrições de processadores e reflexão de script,
mantendo a grafia original. Nomes de argumentos e chaves de metadados permanecem
exatos. Políticas de nome sobrepostas geram `Error` e deixam o registro
existente intacto. Esse registro não instala um processador em tempo de
compilação.

`set_instance_call_interceptor(...)` recebe uma chamada de instância resolvida
por meio de um `InterceptContext`. Retorne `InterceptResult.UNHANDLED` para usar
a implementação normal, chame `context.proceed()` no máximo uma vez e retorne
`InterceptResult.HANDLED` para continuar com esse resultado, ou retorne
`(InterceptResult.HANDLED, replacement)` para substituir o resultado. Retorne
`InterceptResult.FAILED` quando a chamada precisar falhar. O contexto é válido
somente enquanto o callback interceptor estiver em execução. Código confiável do
lado do host pode usar `call_method_bypassing_interceptor(...)` quando a
interceptação precisar ser ignorada.

## Limites de vinculação e callbacks

A sessão retém callbacks registrados até ser fechada. Exceções de callback são
traduzidas para `CallbackError` e não desenrolam pela ABI nativa. Callbacks de
script podem executar em threads de worker; proteja estado Python compartilhado.
Um callback de worker não deve chamar métodos de `Session` ou de chamáveis
retidos confinados à thread criadora. Tipos genéricos de host devem ser
instanciados antes de carregar código-fonte que os mencione, e structs de host
devem fornecer os protocolos exigidos por sua semântica de valor e de chave.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/host-bindings.md) · [de-DE](../de-DE/host-bindings.md) · [es-ES](../es-ES/host-bindings.md) · [fr-FR](../fr-FR/host-bindings.md) · [it-IT](../it-IT/host-bindings.md) · [ja-JP](../ja-JP/host-bindings.md) · [ko-KR](../ko-KR/host-bindings.md) · [pt-BR](host-bindings.md) · [ru-RU](../ru-RU/host-bindings.md) · [zh-CN](../zh-CN/host-bindings.md) · [zh-TW](../zh-TW/host-bindings.md)
