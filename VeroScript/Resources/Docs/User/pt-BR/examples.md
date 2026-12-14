# Índice de exemplos

Os arquivos de exemplo validam o comportamento da linguagem e do runtime e fornecem referências cruzadas executáveis para a documentação; eles não são a especificação da API. Para assinaturas, condições de erro e requisitos de compatibilidade, use as referências da linguagem, da biblioteca padrão e da cadeia de ferramentas. Os exemplos são distribuídos por meio de `Resources` ou estão disponíveis no repositório de código-fonte; substitua os nomes de arquivos abaixo por suas localizações reais ao executá-los.

Execute um exemplo:

```powershell
veroscript hello.vs
veroscript --check reflection.vs
```

## Backend de execução, recursos e permissões

Com um ambiente de módulos instalado, omitir `--jit-backend` herda a escolha de JIT desse ambiente; uma escolha não definida usa `auto` por padrão. Sem um backend utilizável selecionado automaticamente, a política padrão `mixed` usa a VM. Para fixar manualmente um arquivo ou diretório de backend compatível:

```powershell
veroscript --jit-backend="/absolute/path/to/backend" --backend=jit integer_aliases.vs
```

Substitua o caminho pela instalação do seu backend. Use `--stdlib-path` para um diretório da biblioteca padrão fora do layout de recursos do runtime. Hosts embarcados fornecem os módulos ou recursos de código-fonte virtuais e capturam a saída explicitamente.

Comece a integração embarcada/móvel com `portable_basics.vs`: ele importa `numeric.vs`, verifica uma lambda com captura por valor e imprime `portable basics: 42`. Ele precisa apenas de permissão de saída. `runtime_utilities.vs` precisa de permissão de leitura de arquivos para `std::filesystem::cwd()`, `script_tool.vs` precisa de permissão de leitura de variáveis de ambiente e `concurrent_demo.vs` precisa de permissão para criar tarefas e workers de VM isolados. Uma espera de tarefa com tempo zero pode retornar um resultado já concluído pelo worker; consuma-o uma única vez. `path_helpers.vs` e `windows_path_text.vs` manipulam texto e não acessam arquivos. Execute scripts em uma thread worker da aplicação sob o orçamento de execução configurado pelo host.

O guia móvel de C# contém um exemplo em MAUI; o guia móvel de Python contém um script de aceitação em CPython embarcado. A compilação móvel, a integração de aplicações e a aceitação em dispositivos permanecem separadas dos testes de script em desktop.

## Lendo os exemplos

Escolha um tópico, leia o comentário do arquivo e a referência vinculada, depois altere as entradas e execute o exemplo novamente. `int main()` relata um código de saída do processo; `int main(string[] args)` também recebe argumentos do script. `void main()` é suportado quando nenhum valor de retorno é necessário.

## Primeiros passos e recursos combinados

| Exemplo | Tópico principal |
| --- | --- |
| `hello.vs` | Script mínimo, `main` e saída. |
| `portable_basics.vs` | Importação numérica explícita, array, lambda com captura por valor e saída verificada, apenas com permissões de saída de script. |
| `argv_echo.vs` | `int main(string[] args)` e argumentos de linha de comando. |
| `object_basics.vs` | Métodos de struct, instância declarada com seu tipo e referências de classe anuláveis. |
| `language_features.vs` | Restrições, boxing, sobrecargas, padrões e variádicos. |
| `fib.vs` | Funções recursivas e fluxo de controle condicional. |
| `goto_demo.vs` | `goto` e rótulos. |
| `exceptions.vs` | Exceções tipadas, manipuladores catch-all, relançamento e `finally`. |

## Valores, arrays, contêineres e referências

| Exemplo | Tópico principal |
| --- | --- |
| `arrays.vs` | Arrays nativos e acesso a arrays. |
| `dynamic_array.vs` | Arrays dinâmicos. |
| `brace_initialization.vs` | Inicialização com chaves. |
| `integer_aliases.vs` | Aliases de inteiros e tipos explícitos. |
| `numeric_primitives.vs` | `float`/`double` distintos, sufixos numéricos, literais flutuantes com ponto inicial e inteiros de 8/16/32/64 bits. |
| `numerics.vs` | `std::bigint` de precisão arbitrária, `std::rational` exato, `std::numeric::pow`/`divmod` e análise segura. |
| `pair_map.vs` | `pair`, visualizações de entradas de mapa, desestruturação e primeiras escritas de valores struct e weak. |
| `multimap.vs` | Multimap. |
| `multiset.vs` | Multiset e elementos duplicados. |
| `priority_queue.vs` | Filas de prioridade. |
| `ref_foreach.vs` | Variáveis de referência e iteração por intervalo. |
| `reference_returns.vs` | Aliases de referência, retornos por referência e revinculação de slots de handle de classe. |

## Tipos, genéricos e valores chamáveis

| Exemplo | Tópico principal |
| --- | --- |
| `operators.vs` | Argumentos de referência de operadores, referências de índice graváveis/const, referências de atribuição e snapshots pós-fixados. |
| `definite_assignment.vs` | Inicialização local adiada entre ramificações, poda de condições constantes e primeira inicialização vs atribuição por cópia de struct. |
| `generic_type_aliases.vs` | `template<T> using` e `template<T> typedef Type Alias;` genéricos com padrões e dedução. |
| `two_level_const.vs` | Handles `const` em dois níveis, `null`, `shared<T>`/`handle<T>` explícitos, `get()`, encaminhamento, `weak<const C>::lock()` e `const_cast<T>`. |
| `parameter_annotations.vs` | Anotações de prefixo em membros de enum e parâmetros chamáveis com reflexão. |
| `static_members.vs` | Membros estáticos e inicialização. |
| `default_delete.vs` | Membros especiais padrão (`default`) e excluídos (`delete`). |
| `default_special_members.vs` | Construtor padrão explícito, construção por cópia, atribuição por cópia e igualdade `==`/`!=` opcional. |
| `nested_types.vs` | Structs aninhadas, tipos genéricos aninhados, enums aninhados, aliases de tipo e tipos de membros privados. |
| `local_types.vs` | Tipos locais de função e de bloco, parâmetros de tipo envolventes, sombreamento e `type<T>().is_local()`. |
| `constructor_initializers.vs` | Listas de inicializadores de construtor, campos `const` e ordem de inicialização. |
| `friend_access.vs` | Regras de acesso `friend`. |
| `handle_struct.vs` | Identidade compartilhada de struct com `shared<T>` / `handle<T>`, construção por cópia e expiração de `weak`. |
| `pure_virtual_out_of_class.vs` | Definições fora da classe e sintaxe virtual pura. |
| `template_prefix.vs` | Sintaxe de prefixo em definições de membros de template. |
| `method_templates.vs` | Parâmetros próprios de método e referências chamáveis. |
| `value_template_parameters.vs` | Parâmetros de valor verificados, políticas de enum e extensões fixas de array. |
| `constexpr.vs` | Valores escalares em tempo de compilação, funções puras e chamadas em tempo de execução. |
| `template_methods_main.vs` (com `template_methods_decl.vs`, `template_methods_impl.vs`) | Declarações e definições de métodos de template entre arquivos; os arquivos auxiliares são somente para importação. |
| `generic_constraints.vs` | Restrições genéricas e `where`. |
| `type_traits.vs` | [Traços de tipo em compilação](standard-library/traits.md) (`std::traits`), pacotes variádicos e expressões de dobra, inicializadores designados, `decltype`, lambdas genéricas, inicializadores `if` e vinculações estruturadas. |
| `lambda.vs` | Lambdas, capturas inicializadas por valor/referência, contadores mutáveis compartilhados e variáveis estáticas locais na primeira execução. |
| `delegates.vs` | `std::delegate` / `std::multicast_delegate`, membros em minúsculas, capturas, revinculação e snapshots de broadcast. |
| `delegate_functions.vs` | Delegates de funções nomeadas, de zero a três argumentos; VM e AOT C++/C#/Python. |
| `reflection.vs` | Reflexão de tipos, campos, métodos, metadados de declaração e campos `mutable`. |
| `reflection_executable.vs` | Leituras/escritas tipadas de campos, chamadas de instância/estáticas/de interface padrão, argumentos/retornos por referência e isolamento de argumentos por valor. |

## Módulos, pré-processamento e pacotes

| Exemplo | Tópico principal |
| --- | --- |
| `include_alias.vs` | Aliases de include/import. |
| `alias_exports.vs`, `alias_reexports.vs` (com `alias_exports_module.vs`, `alias_exports_facade.vs`) | `export using` / `export typedef` entre arquivos, busca em namespace e reexportação por fachada; os arquivos auxiliares de módulo/fachada são somente para importação. |
| `macro_scope.vs` e `macro_scope_module.vs` | Execute o script de entrada para verificar o isolamento de `#define` privado; o segundo arquivo é somente para importação. |
| `macro_exports.vs`, `macro_exports_module.vs`, `macro_exports_facade.vs` | Macros públicas de objeto/função/variádicas, reexportação por fachada e isolamento privado; execute `macro_exports.vs`. |
| `macro_implicit.vs` | Macros públicas implícitas sem importação no consumidor; execute `veroscript --implicit-import macro_exports_facade.vs macro_implicit.vs`. |
| `reexport_facade.vs` | Uma fachada de reexportação de módulo. |
| `reexport_main.vs` | Reexportação de declarações a partir de um módulo de entrada. |
| `preprocessor.vs` | Condições e macros do pré-processador. |
| `package/package_library.vs` | Código-fonte de biblioteca de pacote. |
| `package/package_app.vs` | Ponto de entrada de aplicação de pacote. |
| Notas dos exemplos de pacote | Layout e comandos dos exemplos de pacote. |

## Biblioteca padrão, runtime e ferramentas

| Exemplo | Tópico principal |
| --- | --- |
| `memory_operations.vs` | Identidade de referência, buffers binários, ordem de bytes, visualizações compartilhadas e cópias independentes. |
| `formatting.vs` | `print`, `printf`, `format` e `formatf`. |
| `path_helpers.vs` | Biblioteca padrão de caminhos. |
| `standard_library_algorithms.vs` | Algoritmos genéricos, intervalos aleatórios determinísticos e embaralhamento reproduzível. |
| `standard_namespace.vs` | Grafias recomendadas de `std::`, vinculações `const` em dois níveis e conversões explícitas. |
| `windows_path_text.vs` | Texto de caminho no estilo Windows em qualquer plataforma; sem acesso ao sistema de arquivos. |
| `runtime_utilities.vs` | `range`, diretório atual e utilitários de tempo. |
| `concurrent_demo.vs` | Canais, tarefas chamáveis com funções, métodos estáticos e lambdas, e cancelamento cooperativo. |
| `script_tool.vs` | Argumentos de ferramenta de script, variáveis de ambiente, strings, asserções e status de saída. |
| `attribute_demo.vs`, `attribute_functions.vs`, `attribute_methods.vs`, `attribute_weak.vs` | [Atributos e chamáveis de método](standard-library/attribute.md): `std::attribute<T>`, vinculações de função/método e referências fracas. |
| `console_demo.vs` | Controles de terminal `std::console`. |
| `i18n_demo.vs` | [Internacionalização de aplicações — std::i18n](standard-library/i18n.md) (com catálogos em `VeroScript/Resources/Examples/I18n/`). |
| `standard_library_foundation.vs` | [Base da biblioteca padrão](standard-library/foundation.md): auxiliares centrais de runtime e convenções. |
| `variant.vs` | [variant — Caixa de valor dinâmico](standard-library/variant.md): contêineres de valor dinâmico (`veroscript variant.vs`). |

## Amostras de configuração de host e vinculação

| Arquivo | Tópico principal |
| --- | --- |
| `workspace.analysis.sample.json` | Configuração de análise do servidor de linguagem. |
| `bindings.sample.json` | Catálogo mínimo de vinculação de host. |

Passe o conteúdo de `workspace.analysis.sample.json` como `initializationOptions.veroscript` ou `workspace/didChangeConfiguration.settings.veroscript`, ou aplique as configurações correspondentes na IDE. O servidor de linguagem não carrega este arquivo automaticamente. Defina `bindingCatalogPaths` para a localização real do catálogo; use caminhos absolutos ao encaminhar configurações diretamente.

Use as [notas do diretório de exemplos](../../../Scripts/examples/README.md) para convenções completas dos exemplos. Use a [referência da linguagem](language-reference/index.md) para regras da linguagem, a [referência da biblioteca padrão](standard-library/index.md) para assinaturas e a [referência da CLI](../../../../../VeroScriptCli/Resources/Docs/User/pt-BR/index.md) para opções.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/examples.md) · [de-DE](../de-DE/examples.md) · [es-ES](../es-ES/examples.md) · [fr-FR](../fr-FR/examples.md) · [it-IT](../it-IT/examples.md) · [ja-JP](../ja-JP/examples.md) · [ko-KR](../ko-KR/examples.md) · [pt-BR](examples.md) · [ru-RU](../ru-RU/examples.md) · [zh-CN](../zh-CN/examples.md) · [zh-TW](../zh-TW/examples.md)
