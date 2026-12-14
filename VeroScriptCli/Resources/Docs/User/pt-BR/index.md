# Ferramenta de linha de comando

O programa de linha de comando chama-se `veroscript`. Ele pode executar scripts, verificar compilação sem executar, avaliar texto-fonte, abrir um REPL, iniciar um depurador DAP, compilar pacotes, validar catálogos de vínculos e gerar código-fonte AOT.

## Inicializar um projeto

```sh
veroscript project init
veroscript project init --path "./MyProject"
veroscript build --path "./MyProject"
```

A inicialização cria os arquivos ausentes `veroscript-project.json` e `veroscript-build.json`
com versão `0.1.1`, dependências vazias e um alvo de aplicação portável que
produz `app.vsapp`. Uma nova configuração de compilação também fornece um `main.vs` mínimo
se ausente. Arquivos regulares existentes são relatados como `Kept` e nunca são sobrescritos;
uma configuração de compilação existente mantém sua própria política de entrada. Conflitos de diretório e
link simbólico em destinos de arquivo retornam erro. Executar o comando novamente
preenche configurações ausentes. `project --help` e `project init --help`
mostram o uso sem gravar arquivos.

Sem `--path`, o projeto é o diretório de trabalho atual. Caminhos relativos
usam o diretório inicial do comando; caminhos absolutos e `--path=<directory>` são
suportados, e diretórios ausentes são criados. O nome do diretório é normalizado
para um nome de projeto ASCII em minúsculas válido, recuando para `my-project` se necessário;
o diretório em si não é renomeado. A inicialização é local e não realiza
instalação de dependências nem execução de scripts. `veroscript.lock` é gerado por uma
instalação bem-sucedida, e `.veroscript/` é criado conforme necessário pelo gerenciamento
de pacotes. A execução de compilação exige uma CLI com serviços de compilação. Veja o
[exemplo mínimo de projeto](../../../Examples/Project/README.md).

## Formas de comando

```powershell
# Executar um script-fonte ou pacote de aplicação
veroscript [options] hello.vs [args...]
veroscript [options] DemoApp.vsapp [args...]

# Verificar sem executar
veroscript --check hello.vs

# Executar texto-fonte
veroscript -e 'print(1 + 2);'

# Entrar no REPL
veroscript -i

# Gerar código-fonte AOT C++17 (alvo padrão)
veroscript aot hello.vs -o generated.cpp

# Gerar código-fonte Python autônomo
veroscript aot --target=python hello.vs -o generated.py

# Gerar um pacote de código-fonte C# determinístico
veroscript aot --target=csharp hello.vs --output-dir generated --bundle-name App

# Validar ou formatar um catálogo de vínculos
veroscript bindings validate catalog.json
veroscript bindings format catalog.json -o formatted.json

# Inspecionar um pacote
veroscript package inspect DemoApp.vsapp
```

Um `main` com `string[] args` recebe os argumentos após o caminho do script; o caminho em si não é incluído em `args`. Um `main` sem parâmetros ignora argumentos extras. Um valor de retorno de `int main` torna-se o código de saída do processo; um `void main` concluído normalmente retorna sucesso.

O código de saída do processo da CLI é o resultado final do script: o valor de `int main` é retornado, `exit(n)` tem precedência, e `void main` ou um `int main` que atinge sua chave de fechamento produz `0`. Isso difere da semântica de `FRunResult` da API de incorporação; um host de incorporação deve usar `bSuccess` para decidir se o motor concluiu normalmente e então inspecionar `ExitCode` separadamente.

## Opções comuns

| Opção | Finalidade |
| --- | --- |
| `-e <source>` / `--eval <source>` | Executa texto-fonte; não pode ser combinado com `-i`, `--check` ou modo watch. |
| `-i` / `--interactive` | Entra no REPL. |
| `--repl-strict` | Exige `-i`; sai com código diferente de zero quando a última entrada do REPL falhou. |
| `-I <path>` / `--import-path <path>` | Acrescenta um caminho de pesquisa de módulos; repetível. |
| `--stdlib-path <path>` | Adiciona uma raiz de pesquisa da biblioteca padrão. |
| `--implicit-import <file>` | Importa um arquivo em todo código-fonte compilado; repetível. Não edita o código-fonte nem reexporta declarações automaticamente. |
| `--no-circular-imports` | Rejeita dependências cíclicas de módulos; ciclos são permitidos por padrão. |
| `--allow-circular-imports` | Restaura explicitamente o comportamento padrão de permitir dependências cíclicas de módulos. |
| `--allow-project-wide-access` | Permite acesso em todo o projeto a declarações não exportadas; use com moderação. |
| `--binding-catalog <file>` | Carrega catálogos de vínculos do host; repetível e mesclado. Disponível para modos comuns de verificação/execução, mas não com `-e`, `-i` ou modo watch. |
| `-D name[=value]` / `--define name[=value]` | Define uma macro semelhante a objeto ou símbolo de compilação condicional. |
| `--macro NAME(params)=body` | Define uma macro de função estruturada no estilo host; `--predefined-macro` é um alias de compatibilidade. |
| `--check` | Compila e relata diagnósticos sem executar; não pode ser combinado com `-e`, `-i` ou modo watch. |
| `--lang <tag>` | Seleciona um idioma de diagnóstico resolúvel nos diretórios de cultura carregados. Os recursos padrão são determinados pelos diretórios de cultura empacotados com a distribuição; raízes de catálogo personalizadas podem fornecer mais idiomas. |
| `-o <path>` / `--output <path>` | Caminho de saída para AOT ou formatação de catálogo de vínculos. |
| `--output-dir <path>` | Diretório de pacote multiarquivo AOT C# ou Python. |
| `--bundle-name <name>` | Nome base portável do pacote de código-fonte; o nome base da entrada é usado quando omitido. |
| `--manifest <path>` | Caminho do manifesto do pacote C#; o diretório de saída é usado quando omitido. |
| `--target <name>` | Alvo AOT: `cpp` (padrão), `csharp` ou `python`. |
| `-h` / `--help` / `-?` | Mostra a ajuda. |
| `--version` | Mostra informações de versão, plataforma e capacidade JIT. |

## Backends de execução e cache

| Opção | Finalidade |
| --- | --- |
| `--backend=vm` ou `--backend vm` | Usa apenas a máquina virtual de bytecode. |
| `--backend=mixed` ou `--backend mixed` | Usa JIT quando suportado e recua para a VM; este é o padrão. |
| `--backend=jit` ou `--backend jit` | Exige um módulo JIT compatível, selecionado explicitamente ou automaticamente pelo ambiente do módulo; código elegível é compilado ansiosamente, com fallback para VM para corpos não suportados antes da entrada. |
| `--bc-cache=off` / `--bc-cache=on` | Desativa ou ativa o cache de bytecode `.vsbc`; ativado por padrão. |
| `--bc-cache-dir <path>` | Seleciona um diretório de cache de bytecode compartilhado; o cache de usuário da plataforma é usado quando omitido. |
| `--vm-backend <id\|file\|directory>` / `--vm-backend=<id\|file\|directory>` | Seleciona o interpretador: `vs-bytecode` distribuído, um arquivo/diretório compatível ou um ID de backend instalado quando o suporte a pacotes estiver disponível. Independente da política de execução. |

Um Runtime completo fornece seu interpretador correspondente em `Vm/`; mantenha esse diretório ao implantar a CLI. `--vm-backend=vs-bytecode` seleciona esse backend distribuído. Outros IDs simples são resolvidos apenas no ambiente instalado explicitamente selecionado quando o suporte a pacotes está habilitado; a instalação por si só não os seleciona. Caminhos de arquivo/diretório são resolvidos a partir do diretório de inicialização e devem corresponder ao Runtime. `--vm-backend` seleciona o interpretador, enquanto `--backend=vm|mixed|jit` seleciona a política de execução e `--jit-backend` seleciona uma implementação JIT. A compilação que executa processadores de script também precisa do interpretador selecionado; verificação comum sem tais processadores não executa o script de entrada.

As ferramentas autônomas `veroscript-dap` e `veroscript-lsp` fornecem um backend correspondente em `Vm/` ao lado de seu executável. Use `--vm-backend=<file-or-directory>` para um backend compatível em outro lugar, ou `vs-bytecode` para selecionar o backend fornecido. Com `auto`, uma inicialização local autônoma do DAP pode herdar a seleção de VM do ambiente instalado. Caminhos relativos começam no diretório de inicialização da ferramenta. O DAP o carrega ao iniciar um alvo de depuração. O LSP o carrega ao executar uma extensão de compilação de script. Use `--vm-backend=none` para desativar o backend. A análise comum do LSP permanece disponível. Use `./none` para um arquivo ou diretório com esse nome.

```sh
veroscript --vm-backend=vs-bytecode script.vs
veroscript --vm-backend=./custom-vm script.vs
```

A depuração usa a VM. `--watch` inicia uma nova execução com a política de execução selecionada sempre que um arquivo observado é alterado.

## Escolhendo um backend para trabalho de desempenho

Os backends VM, mixed e JIT preferencial implementam a mesma semântica da linguagem. O backend mixed permite que código quente elegível use a camada otimizada mantendo o fallback para VM; o backend JIT preferencial solicita compilação de forma mais ansiosa, mas não garante que todas as funções serão compiladas.

Use uma execução normal, sem depuração, ao medir desempenho. A depuração usa a VM. Um cache de bytecode afeta o tempo de compilação e não o custo em regime permanente do script. Para uma comparação útil, mantenha consistentes a carga de trabalho, o tempo de vida do processo, o estado do cache e o backend selecionado, e considere o aquecimento antes de registrar resultados.

## Modo watch

`--watch` executa novamente o script quando um arquivo-fonte ou módulo relacionado muda. `--watch-once` ativa o modo watch e sai após o primeiro resultado de execução diferente de zero. Modo de verificação, avaliação, REPL, depuração e arquivos de pacote não podem ser combinados com o modo watch; um pacote compilado não suporta `--watch`.

## Depuração

DAP por entrada e saída padrão:

```powershell
veroscript --debug hello.vs
```

DAP por TCP:

```powershell
veroscript --debug --dap-port=4711 hello.vs
veroscript --debug --dap-port=4711 --dap-bind=127.0.0.1 hello.vs
```

`--dap-port` aceita um valor de `1` a `65535`; `--dap-bind` seleciona o endereço de escuta, usa `127.0.0.1` por padrão e exige `--debug --dap-port`. No modo de depuração, `launch` ou `attach` do DAP fornece o programa e seus argumentos; um caminho de script na linha de comando pré-preenche o programa, e quaisquer argumentos finais da linha de comando tornam-se os argumentos padrão do script para essa solicitação. Use o `veroscript-dap` autônomo por entrada e saída padrão para uma inicialização local de arquivo que carrega dependências de projeto instaladas. Veja [Depuração](../../../../../VeroScriptTooling/Resources/Docs/User/pt-BR/debugging.md) para a fronteira completa do protocolo.

## Pacotes, AOT e catálogos

Compile pacotes de aplicação e biblioteca com `--emit-package`. `--package-file` pode adicionar módulos-fonte repetidamente, `--package-version` define uma versão de pacote sem sinal e `--strip-package-debug` remove informações de arquivo-fonte e tabela de linhas. Essas opções não podem ser combinadas com `-e`, `-i`, `--check`, modo watch ou depuração. Veja [Pacotes e distribuição](packages.md).

O subcomando `aot` exige um script-fonte. O alvo padrão é C++17 e
usa `-o`/`--output` para emitir uma unidade de tradução. Use `--target=python` para emitir
código-fonte Python 3.11-3.15 autônomo, ou `--target=csharp` para emitir código-fonte C# para
.NET 8/9. Python e C# suportam `--output-dir` e `--bundle-name` para pacotes de
código-fonte; `--manifest` está disponível para saída de pacote C#. O resultado é código-fonte,
não um executável vinculado. Veja [AOT C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/aot.md), [AOT Python](../../../../../Extensions/Language/Python/Resources/Docs/User/pt-BR/aot.md)
e [AOT C#](../../../../../Extensions/Language/CSharp/Resources/Docs/User/pt-BR/aot.md).

`bindings validate` verifica um catálogo, enquanto `bindings format` o normaliza; este último pode usar `-o`/`--output` para gravar um novo arquivo. Veja [Vínculos de host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/bindings.md).

## Diagnósticos e variáveis de ambiente

```powershell
veroscript --lang en-US --check script.vs
veroscript --version
```

Variáveis de ambiente comuns incluem:

| Variável | Finalidade |
| --- | --- |
| `VERO_PATH` | Caminhos de pesquisa de módulos; `;` no Windows e `:` no Unix. |
| `VERO_STDLIB_PATH` | Raízes de pesquisa da biblioteca padrão. |
| `VERO_CACHE_DIR` | Diretório de cache de bytecode. |
| `VERO_LANG` | Idioma de diagnóstico, como qualquer tag BCP 47 canônica carregada da raiz de catálogo atual. |
| `VERO_LOCALIZATION_DIR` | Raiz do catálogo de localização. |
| `VERO_MAX_CALL_DEPTH` | Limite total de profundidade de chamadas recursivas. |

Opções de linha de comando substituem as configurações de ambiente correspondentes. Uma localidade de sistema ou `VERO_LANG` não suportada recua para inglês; um valor `--lang` explicitamente não suportado é rejeitado como erro de argumento. Use `veroscript --version` para inspecionar a versão instalada.

Raízes de localização usam o layout `localization/<culture>/<component>.json`. Veja [Localização de diagnósticos](../../../../../VeroScript/Resources/Docs/User/pt-BR/localization.md) para validação, ordem de pesquisa e catálogos em nível de módulo.

## Caminhos e argumentos Unicode

No Windows, a CLI recebe argumentos de processo Unicode e os converte para UTF-8 antes do despacho. Caminhos de script não ASCII, caminhos de módulos importados e argumentos passados para `main(string[] args)` portanto preservam seu texto. Arquivos-fonte e JSON de localização usam UTF-8; ferramentas que leem stdout ou stderr redirecionados devem decodificar esses fluxos como UTF-8.

## Seleção de backend

<a id="cli-backend-policy"></a>

`vm`, `mixed` e `jit` selecionam a política de execução, independentemente da seleção de backend JIT. O Runtime não empacota JIT. Com um ambiente de módulos instalado, omitir `--jit-backend` herda `services.jit.backend`; uma escolha não definida usa `auto` por padrão, que tenta candidatos habilitados em ordem crescente de ID de backend e seleciona o primeiro backend utilizável compatível. `--jit-backend=auto` substitui a configuração; `--jit-backend=none` desativa JIT. Um ID de backend, arquivo de biblioteca ou diretório também pode ser selecionado explicitamente; uma seleção explícita inválida relata um erro. `auto` também relata IDs de candidatos inválidos ou provedores ativos conflitantes para o mesmo ID de backend. A seleção automática exige um ambiente de módulos. Se JIT estiver desativado ou a seleção automática não encontrar nenhum backend utilizável, `mixed` usa VM e `jit` forçado falha antes da execução. Coloque opções da CLI antes do caminho do script. A depuração usa a VM. Código não suportado pode recuar antes da entrada; uma falha após a entrada nunca repete efeitos colaterais.

Regras unificadas de seleção automática, explícita e desativada estão documentadas em [Seleção de backend de serviço](../../../../../VeroScript/Resources/Docs/User/pt-BR/introduction.md#backend-selection).

```sh
veroscript --vm-backend=auto --jit-backend=auto main.vs
veroscript --jit-backend=none --backend=mixed main.vs
```

```text
veroscript --jit-backend="/path/to/Jit" --backend=mixed main.vs
```

## Extensões de compilação de script

Veja [Extensões de compilação de script](../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/compiler.md#source-extension-activation).

<a id="cli-compiler-options"></a>

`--compiler-config <key=value>` adiciona uma entrada de configuração em string; repita para chaves diferentes. Valores não são analisados como JSON e chaves duplicadas são rejeitadas; `--compiler-instructions` e `--compiler-timeout` limitam o trabalho da extensão; `--no-compiler-imports` desativa a ativação em código-fonte enquanto extensões configuradas permanecem disponíveis. Extensões usam a VM de compilação, com cancelamento cooperativo e serviços restritos; importações comuns de tempo de execução não concedem autoridade de compilação. Código gerado ainda obedece às regras normais da linguagem. Exportações autônomas executam código de negócio gerado em vez de reter uma VM de extensão. Veja o guia do desenvolvedor para criar processadores.

[Extensões de compilação de script](../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/compiler.md)

O orçamento total padrão de extensão é de 1.000.000 de instruções da VM e 2.000 ms. Um valor zero desativa o orçamento correspondente; os limites não interrompem um callback nativo bloqueante.

`install -r <file>` / `install --requirement=<file>`: [Arquivos de lista de dependências](../../../../../VeroScriptPackageManager/Resources/Docs/User/pt-BR/index.md).

## Comandos de módulos nativos

Comandos fornecidos por um pacote instalado e habilitado com a função nativa `cli` estão disponíveis diretamente em seu projeto ou ambiente de componente selecionado. Use os nomes reais de comando e opção fornecidos por esse pacote. Selecione outro projeto com `--path <directory>` antes das opções do módulo.

Para uma biblioteca local, repita `--cli-module <file>` conforme necessário. Caminhos relativos de biblioteca usam o diretório de inicialização; o carregador aceita arquivos de biblioteca, não pesquisas de diretório ou `PATH`. Use `.dll` no Windows e o correspondente `.so`/`.dylib` no Linux/macOS. Coloque opções de ambiente/backend e seletores de biblioteca antes das opções do módulo e, em seguida, o comando ou script; argumentos subsequentes são encaminhados inalterados.

Nomes de comandos de módulo têm precedência sobre arquivos de mesmo nome; use `./name` para executar esse arquivo. Comandos/opções integrados e nomes registrados duplicados não podem ser substituídos. Comandos de módulo não podem ser combinados com modos de verificação, avaliação, REPL, watch, debug/DAP ou saída de bytecode. `--help` lista comandos/opções registrados; `<command> --help` mostra seu uso sem configurá-lo ou executá-lo. O registro ainda carrega o módulo nativo. Saída e descrições de comando vêm do módulo; `--lang` fornece a seus callbacks o idioma selecionado, mas não traduz automaticamente seu texto. A ajuda da CLI principal e algumas mensagens de validação permanecem em inglês.

```text
veroscript my-command arg
veroscript --path ./project --my-option=value my-command arg
veroscript --cli-module ./my-cli-module.dll --my-option=value my-command arg
veroscript --cli-module ./my-cli-module.dll my-command --help
```

## Compilação paralela e cache incremental em disco (`CORE-09`, `CORE-11`)

Essas opções se aplicam a `--check` em arquivos-fonte que não são pacotes:

- `--compile-threads <n>`: Controla o paralelismo de compilação multicore (`0` seleciona o limite automático `<= min(75% dos núcleos, 8)`, `1` força compilação explícita em thread única e WebAssembly é sempre em thread única). Execuções em thread única e multithread produzem bytecode determinístico idêntico byte a byte e a mesma ordenação de diagnósticos.
- `--incremental-cache <dir>`: Habilita o cache incremental local em disco `VSIC v3` (`mod_<sha256_24>.vsic`, cota padrão de 64 MiB com remoção por mtime, gravações atômicas por renomeação temporária) para reutilização entre processos, como `veroscript --check --incremental-cache <dir> main.vs`. Shards legados `VSIC v1`/`v2` e qualquer incompatibilidade de contrato/versão, corrupção de fragmento, processadores com `Cacheable = false`, avisos de compilação ou diretórios não graváveis invalidam automaticamente ou recuam silenciosamente para compilação em memória sem alterar `VSBC`, `.vsapp`/`.vslib` ou a ABI C de Interop `0x102`.

```sh
veroscript --check --compile-threads 4 --incremental-cache /absolute/vsic-cache main.vs
```

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
