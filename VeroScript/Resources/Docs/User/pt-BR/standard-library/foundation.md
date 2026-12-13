# Fundação da biblioteca padrão

<a id="foundation-imports"></a>

Importe `core.vs` ou os módulos individuais para strings, E/S, caminhos, agregados numéricos e concorrência. `std::io::read_*` exige `io.vs`; funções de ambiente, relógio e console continuam sendo fornecidas pelo runtime. Nomes qualificados não substituem importações.

A análise (`parse`) aceita inteiros primitivos de largura fixa, `float`, `double` e `bool`, incluindo aliases. Remove espaços em branco ASCII externos e corresponde à string inteira. Apenas um sinal é permitido; valores sem sinal rejeitam o sinal de menos, incluindo `-0`. Uma base explícita (apenas inteiros, `2..36`) não remove prefixos. Floats decimais rejeitam `NaN`, `Infinity`, texto hexadecimal e valores fora do intervalo. `bool` aceita apenas `true`/`false`. Uma falha normal de análise faz `try_parse` retornar `false` sem alterar sua saída. Argumentos inválidos, limites e cancelamento são erros.

As posições de string continuam sendo deslocamentos de bytes UTF-8. `replace` usa correspondências não sobrepostas; um padrão vazio retorna a entrada. `split` preserva partes vazias. `trim` e conversão de maiúsculas/minúsculas usam regras ASCII. A validação UTF-8 rejeita codificações malformadas; `encode`/`decode` preservam NUL, BOM e novas linhas e não realizam substituições. `region` abaixo significa uma sobrecarga real para `buffer`, `view` ou `readonly_view`.

<a id="io-contract"></a>

Apenas EOF normal produz um opcional vazio. Uma linha em branco é uma string vazia preenchida; uma última linha sem terminador ainda é retornada. LF e um CR final são removidos. `MaxTextBytes` conta o conteúdo restante da linha; um CR interno ainda conta. Leituras de token deixam o delimitador terminador. O `read_line` legado retorna uma string vazia em EOF; leituras estritas de token relatam EOF como erro. `read_bytes` com um máximo explícito rejeita estouro, em vez de truncar; zero permite apenas um arquivo vazio. E/S de bytes usa concessões de memória verificadas. Gravações de arquivo já podem ter alterado o arquivo quando ocorre um erro; `flush` não é garantia de durabilidade.

Consultas de caminho são léxicas e não acessam o sistema de arquivos. `native` usa a sintaxe do host; `posix`/`windows` selecionam sintaxe explícita portável. `C:a` e `/a` não são caminhos absolutos do Windows; caminhos UNC completos são absolutos. A saída do Windows usa `/`. Rejeite NUL, UNC incompleto e prefixos de dispositivo/literais. A normalização não comprova contenção em sandbox. `sum_as` converte cada elemento para `R` antes da adição verificada. `sum_as` rejeita arrays vazios; `accumulate_as` retorna seu valor inicial. `R` deve ser um tipo numérico primitivo não booleano explícito. `clamp` infere um tipo comum, rejeita tipos implícitos mistos, limites invertidos ou `NaN`, e preserva uma entrada `NaN`.

Fábricas de sincronização criam funções privadas de canal. Alterações genéricas de envio/recebimento/capacidade as rejeitam; fechamento e consultas somente leitura permanecem disponíveis. Mutexes são não recursivos e pertencem ao executor lógico; desbloqueio estrangeiro é um erro, bloqueio próprio `try`/com tempo limite retorna `false`, e a saída do proprietário fecha os bloqueios retidos. Semáforos armazenam uma contagem de permissões e rejeitam liberação excedente. Operações sincronizadas `load`/`store`/`exchange`/`fetch_add` usam instantâneos preparados e confirmações; aritmética com falha não esvazia a célula. Essas operações não prometem ausência de bloqueio em hardware.

Aliases de tarefa compartilham estado do Core. `await` consome exatamente um resultado após a conclusão do worker; falha do worker ou resultados ausentes/extras são um erro, não um recebimento infinito. `await_for` retorna um opcional vazio apenas em tempo limite e mantém a tarefa ativa. Falha de preparação ou de limite antes do consumo preserva o resultado. Um grupo pré-valida capacidades nulas, inválidas e duplicadas. Tarefas previamente consumidas permanecem consumidas após falha parcial; `size` relata o intervalo restante e um item terminal com falha é removido desse intervalo. `when_all` deixa o array de entrada inalterado enquanto consome o estado da tarefa. `cancel_all` solicita cada cancelamento antes da limpeza; os workers permanecem sob propriedade até realmente saírem. O cancelamento não pode forçar a parada de uma chamada bloqueada do host.

Limites do host são por operação: `MaxTextBytes`, `MaxReadBytes` e `MaxSplitParts` são `uint64`; zero não adiciona limite. Limites da plataforma e da VM continuam se aplicando. Workers herdam essa configuração. Trabalho nativo em blocos usa o orçamento de execução atual e o cancelamento. `reverse`/`rotate`/`shuffle` preservam o multiconjunto de elementos em caso de interrupção; caminhos observadores preparam uma reordenação privada e publicam uma vez sem invocar `clone`. `shuffle` rejeita um array usado como seu próprio motor aleatório e não reverte a aleatoriedade consumida. O AOT autônomo rejeita explicitamente operações que exigem esses serviços do Core antes de produzir saída; importações não usadas da biblioteca padrão continuam permitidas.

Veja [Módulo de strings — Campos de `format`](string.md#integer-formatting).

`setenv(name, "")` armazena um valor vazio existente. Use `unsetenv` para excluir; excluir uma variável ausente tem êxito. `try_getenv` distingue ausente de vazio. Nomes devem ser não vazios, sem `=` ou NUL; valores não devem conter NUL. Nomes de ambiente no Windows mantêm a semântica sem diferenciação de maiúsculas/minúsculas da plataforma; nomes POSIX permanecem sensíveis a maiúsculas/minúsculas.

## API

```text
// string.vs
T std::strings::parse<T>(string text);
T std::strings::parse<T>(string text, int base);
bool std::strings::try_parse<T>(string text, T& output);
bool std::strings::try_parse<T>(string text, T& output, int base);
std::memory::buffer std::strings::encode_utf8(string text);
string std::strings::decode_utf8(region bytes);
bool std::strings::is_valid_utf8(string text);
bool std::strings::is_valid_utf8(region bytes);
// io.vs
optional<string> std::io::try_read_line();
optional<string> std::io::try_read_token();
std::memory::buffer std::io::read_bytes(string path);
std::memory::buffer std::io::read_bytes(string path, int64 max_bytes);
void std::io::write_bytes(string path, region source);
void std::io::append_bytes(string path, region source);
// path.vs: each query has both one- and two-argument overloads
bool std::filesystem::is_absolute(string path);
bool std::filesystem::is_absolute(string path, std::filesystem::path_style style);
string std::filesystem::root_path(string path);
string std::filesystem::root_path(string path, std::filesystem::path_style style);
string std::filesystem::lexically_normal(string path);
string std::filesystem::lexically_normal(string path, std::filesystem::path_style style);
// path_style: native, posix, windows
// numeric.vs / math.vs: R explicit, T inferred
R std::numeric::accumulate_as<R, T>(array<T> values, R initial);
R std::numeric::sum_as<R, T>(array<T> values);
T std::clamp<T>(T value, T low, T high);
// runtime-provided
optional<string> std::environment::try_getenv(string name);
void std::environment::unsetenv(string name);
```

## SDK

```text
C++: FEngineConfig.StandardLibraryLimits;
     VeroScriptSession::SetStandardLibraryLimits(FStandardLibraryLimits);
     VeroScriptVm::SetStandardLibraryLimits(FStandardLibraryLimits);
C:   vs_interop_session_set_stdlib_limits(session, &limits);
     vs_interop_stdlib_limits { struct_size, reserved=0, max_text_bytes,
                                max_read_bytes, max_split_parts };
C#:  VeroScriptSession.SetStandardLibraryLimits(VeroScriptStandardLibraryLimits);
Python: Session.set_stdlib_limits(max_text_bytes=0, max_read_bytes=0, max_split_parts=0);
WebAssembly: runtime.setStandardLibraryLimits(maxTextBytes, maxReadBytes, maxSplitParts);
```

Veja [Módulo de concorrência — Solicitações de cancelamento de tarefa](concurrent.md#concurrency-aot-boundary).

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/standard-library/foundation.md) · [de-DE](../../de-DE/standard-library/foundation.md) · [es-ES](../../es-ES/standard-library/foundation.md) · [fr-FR](../../fr-FR/standard-library/foundation.md) · [it-IT](../../it-IT/standard-library/foundation.md) · [ja-JP](../../ja-JP/standard-library/foundation.md) · [ko-KR](../../ko-KR/standard-library/foundation.md) · [pt-BR](foundation.md) · [ru-RU](../../ru-RU/standard-library/foundation.md) · [zh-CN](../../zh-CN/standard-library/foundation.md) · [zh-TW](../../zh-TW/standard-library/foundation.md)
