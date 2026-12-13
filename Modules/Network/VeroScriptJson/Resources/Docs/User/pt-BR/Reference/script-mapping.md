# Mapeamento em script

`VS::Json::converter<T>` converte objetos de script em uma VM ativa e gera Schema de entrada e saída. Registre a extensão nativa e passe seus bindings, processadores, dependências e Owners para o ambiente do módulo antes de compilar. O proprietário do projeto declara a dependência do provedor `json`. Um catálogo por si só não consegue instalar o processador de compilação. O mapeamento nativo em C++ é independente.

`write(value)` recebe uma referência somente leitura (`const T&`). `write_with_options/read_with_options/try_write/try_read` e suas formas com opções compartilham o contrato: falha comum retorna false com VS::Json::error e saída inalterada; sucesso limpa o erro. Cancelamento, tempo limite e falhas irrecuperáveis da VM ainda encerram a execução.

Valores escalares bool/inteiro/ponto-flutuante-finito/string retêm tipos JSON e intervalos verificados sem conversão de inteiro para double. Enums usam nomes de membros, opcionalmente JsonName. Arrays/deques/queues/stacks/priority queues usam a ordem de values(), pilhas de baixo para cima. Conjuntos (sets) rejeitam duplicatas; multiconjuntos (multisets) retêm multiplicidade. map/ordered_map com chave string usam objetos; outros mapas e todos os multimapas exigem arrays key_value_pairs. Campos de instância públicos de struct/class são mapeados, classes podem ser null e VS::Json::value permanece inalterado. A ordem de contêineres hash segue seu contrato; use contêineres ordenados para ordem de inserção. Tipos especiais de host/função precisam de conversores explícitos.

Anotações: JsonName(value) renomeia campos/membros de enum; JsonIgnore ignora entrada/saída; JsonRequired exige presença, com nulabilidade decidida separadamente; JsonSerializeOnly rejeita entrada; JsonDeserializeOnly omite saída; JsonProperty(name,setter) adiciona um getter const explícito sem parâmetros (sem setter significa somente saída); JsonFactory(type) usa create(value,context); JsonConverter(type) seleciona um adaptador. Campos públicos herdados acessíveis são incluídos, campos estáticos/inacessíveis são excluídos e campos const são somente saída. Campos opcionais ausentes mantêm os valores padrão normais da construção. Nomes duplicados e regras conflitantes falham. Campos desconhecidos falham, a menos que set_ignore_unknown(true) seja definido.

mapping_options expõe ignore_unknown/numeric_enums/key_value_pairs/exact_floating e setters, além de set_limits(depth,nodes): profundidade 1–256, nós positivos. Cada configuração por cópia de valor cria um contexto de conversão independente. instance_pointer usa escape de JSON Pointer. Ciclos de classe falham; referências compartilhadas em ramos separados repetem valores. Decode confirma um valor recém-construído somente em caso de sucesso; fábricas, propriedades e conversores ainda podem alterar estado externo.

Adaptadores implementam static encode(const Target&,VS::Json::value&,mapping_context), decode(VS::Json::value,Target&,mapping_context) e schema(mapping_context). custom_converter<Target,Adapter> também exige create(value,context) -> Target. Structs sem construtor padrão precisam de fábrica/create; classes podem iniciar com null. Use context.fail/fail_range/adopt(error); false sem diagnóstico torna-se Callback. Chamadas aninhadas converter::encode/decode/schema_nested compartilham o contexto. O Schema personalizado deve descrever a conversão real.

schema() retorna o Schema de entrada; schema_with_options(options,false) retorna o Schema de saída. Campos obrigatórios, ignorados, desconhecidos, proibidos, intervalos inteiros, elementos, enums e nulabilidade seguem a direção selecionada. Tipos recursivos usam $defs sem executar construtores. schema_nested faz cache por tipo E direção; alternar set_schema_input não pode reutilizar definições erradas.

Mapeamentos automáticos têm como alvo tipos declarados diretamente em um módulo ou namespace. Tipos de dados locais ou aninhados não recebem utilitários de módulo; JsonFactory/JsonConverter nesses locais relatam a restrição de escopo. Use custom_converter em um escopo visível legal. JsonPolymorphic, por sua vez, gera métodos estáticos em uma classe de tabela não template, que pode ser local ou aninhada. Declarações geradas obedecem às regras de propriedade, visibilidade, construção e acesso. Resolva campos, aliases, bases e adaptadores no módulo declarante; siga imports/reexportações diretas, aridade/padrões de template e precedência de módulos. Preserve parâmetros de tipo e valor de template, incluindo valores inteiros/bool/enum e expressões constexpr qualificadas. Tipos fechados distintos têm caches de Schema distintos; campos static constexpr permanecem excluídos.

Bibliotecas compiladas com o processador JSON retêm métodos de conversão gerados. Bibliotecas .vslib comuns podem receber mapeamentos de consumidor para campos públicos acessíveis, sujeitos às regras de construção e acesso. Toda geração permanece sujeita a operações do processador, bytes de código-fonte e orçamentos de trabalho. AOT autônomo e outros hosts devem declarar seu caminho de conversão efetivamente suportado; a cobertura de VM não é garantia multiplataforma.

```cpp
Description.Bindings = Registry.GetBindings();
Description.CompileProcessing.Registry = Registry.GetProcessors();
Description.AvailableDependencies = Registry.GetDependencies();
Description.Owners = Registry.GetOwners();
```

```VeroScript
struct Record
{
public:
	@JsonName(value="record_id") @JsonRequired int64 id = 7;
	string name = "default";
	@JsonIgnore int transient = 0;
};

int main()
{
	Record source = Record();
	VS::Json::value document = VS::Json::converter<Record>::write(source);
	Record result = VS::Json::converter<Record>::read(document);
	VS::Json::schema shape = VS::Json::compile_schema(VS::Json::converter<Record>::schema());
	assert(result.id == 7 && shape.is_valid(document));
	return 0;
}
```

```cpp
static bool encode(const Target& input, VS::Json::value& output, VS::Json::mapping_context context);
static bool decode(VS::Json::value input, Target& output, VS::Json::mapping_context context);
static VS::Json::value schema(VS::Json::mapping_context context);
```

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/script-mapping.md) · [de-DE](../../de-DE/Reference/script-mapping.md) · [es-ES](../../es-ES/Reference/script-mapping.md) · [fr-FR](../../fr-FR/Reference/script-mapping.md) · [it-IT](../../it-IT/Reference/script-mapping.md) · [ja-JP](../../ja-JP/Reference/script-mapping.md) · [ko-KR](../../ko-KR/Reference/script-mapping.md) · [pt-BR](script-mapping.md) · [ru-RU](../../ru-RU/Reference/script-mapping.md) · [zh-CN](../../zh-CN/Reference/script-mapping.md) · [zh-TW](../../zh-TW/Reference/script-mapping.md)
