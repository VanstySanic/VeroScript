# Python AOT

`veroscript aot --target=python` converte um programa VeroScript verificado na
compilação em um programa Python legível. O programa gerado contém seu pequeno
runtime de compatibilidade e não carrega a VM do VeroScript,
`VeroScriptInterop` nem a extensão `veroscript`.

## Limite de tempo de execução

O programa gerado requer um CPython 3.11–3.15 fornecido pelo usuário. Ele
executa com o interpretador do usuário e não empacota SDK Python, vinculações de
host nem biblioteca nativa do VeroScript. Esse backend é, portanto, adequado para
entrega de código-fonte quando o ambiente de destino tem permissão para executar
Python, e não para incorporar o runtime do VeroScript em um processo Python
existente.

O programa gerado preserva aritmética verificada, conversões, fluxo de controle,
importações, módulos-fonte da biblioteca padrão, exceções e o modelo de
concorrência suportado do VeroScript. Workers gerados usam threads do sistema
operacional; globais de script e campos estáticos são inicializados a partir de
snapshots por worker, enquanto canais são o recurso explícito e sincronizado
compartilhado entre workers. Identificadores de tarefa pertencem a um worker e
não podem ser aguardados (joined) nem cancelados a partir de outro worker.

## Saída em arquivo único

```powershell
veroscript aot --target=python app.vs -o app.py
python app.py
```

`-I`/`--import-path` pode ser repetido quando importações do aplicativo estão
fora do diretório do arquivo de entrada:

```powershell
veroscript aot --target=python -I modules app.vs -o app.py
```

O comando substitui o arquivo de saída somente após a geração ser bem-sucedida.
Uma conversão com falha não deixa um programa Python parcial.

## Pacote de código-fonte

Use `--output-dir` quando o código-fonte gerado deve permanecer dividido em um
pequeno módulo de runtime e um módulo de programa:

```powershell
veroscript aot --target=python app.vs --output-dir app_python --bundle-name app
python app_python
python -m app_python
```

O pacote contém `__main__.py`, `__init__.py`, `_veroscript_runtime.py`,
`_veroscript_program.py` e `python-aot.manifest.json`. O grafo completo de
importações é verificado antes de o pacote ser gravado. Os arquivos do pacote
são preparados antes da substituição, que só é permitida para um diretório
regular vazio ou que contenha um manifesto AOT Python do VeroScript válido e
nenhum conteúdo não relacionado.

Links simbólicos finais e junções do Windows são rejeitados. Durante a
confirmação, o diretório antigo é movido de lado, de modo que o caminho de saída
pode ficar brevemente ausente. Uma confirmação com falha tenta restaurá-lo.

## Limite suportado e exclusões deliberadas

O backend suporta valores escalares e de string, arrays, mapas, mapas ordenados,
conjuntos, filas, pilhas, deques, funções, padrões, variádicos, namespaces,
importações, enums, classes, structs, interfaces, herança suportada, conversões
verificadas, valores opcionais, exceções, switches sem fallthrough, os módulos-fonte
de algoritmo, numérico e aleatório determinístico, e os wrappers padrão de
tarefas concorrentes.

Os recursos a seguir são rejeitados porque a forma gerada não consegue preservar
seu contrato em tempo de execução: parâmetros `ref`/`out`, tipos genéricos de
usuário abertos (exceto os wrappers concorrentes padrão), conjuntos de
sobrecarga, destrutores de usuário, múltiplas bases de classe concretas, blocos
de padrões de classe, nomes de tipos privados duplicados achatados,
`goto`/rótulos, fallthrough em switch, vinculações de host, lambdas de
código-fonte e declarações `static` locais. Uma construção não suportada produz
um diagnóstico e nenhuma saída parcial.

Declare valores de função com um tipo `fn(...) -> T` explícito; inferência `auto`
para valores de função não é suportada. Valores de função de namespace
qualificados são suportados. Receptores `Super` e valores de função variádicos
são rejeitados; chamadas variádicas diretas continuam suportadas.

Wrappers `shared<T>` / `handle<T>`, entradas de tarefa chamáveis e reflexão
executável também são rejeitados. Esses recursos permanecem disponíveis por meio
do SDK Python.

O encerramento fecha canais existentes e aguarda os workers junto com todas as
gerações de tarefas que eles gerarem. Canais criados durante o encerramento já
iniciam fechados.

O programa gerado usa `VERO_JOIN_TIMEOUT_MS` para a espera limitada de
encerramento; o padrão é 30000 milissegundos. Um worker que chama `exit(n)`
falha essa tarefa em vez de encerrar o processo pai.

## Escolhendo entre Python AOT e o SDK Python

Use Python AOT quando um artefato de código-fonte Python autônomo e
inspecionável for o alvo de implantação. Use o [SDK Python](index.md) quando o
host precisar de execução VM ou JIT, carregamento dinâmico, vinculações de host,
reflexão, recarga a quente, chamáveis retidos ou operações de pacote em tempo de
execução.

A cadeia de ferramentas de código-fonte autônomas é separada deste backend: use o
[front-end Python](frontend.md) para inspecionar declarações Python tipadas, o
[Python BindGen](bindgen.md) para descrever APIs de host Python e o
[transpilador Python](transpiler.md) para converter Python tipado em VeroScript.

## Suporte a memória em tempo de execução

O AOT autônomo atualmente não suporta consultas, buffers, views nem tipos de
`std::memory`. Chamadas reais ou uso desses tipos produzem um erro explícito de
geração; importar `memory.vs` ou `core.vs` sem uso continua suportado.

[SDK de runtime](index.md)

O Python AOT autônomo suporta saída de texto de `std::console`, consultas de
capacidade e tamanho de terminal, cor, cursor e controles de linha. Saída
redirecionada relata ausência de capacidades de terminal, dimensões zero e
operações de controle sem sucesso; nomes, modos ou coordenadas inválidos ainda
relatam erros. Builtins de console desconhecidos são rejeitados com um
diagnóstico de código-fonte.

No Windows, cor, redefinição de estilo, limpeza e controles de cursor usam APIs
nativas de console sem habilitar o modo ANSI. Dimensões e coordenadas referem-se
à janela visível; a limpeza preserva o histórico de rolagem fora dessa janela.

## Exportação de código-fonte de atributos

A comparação de configuração de atributos é uma exceção builtin somente leitura
suportada: `has_same_configuration(other)` não introduz aliasing gravável.
`try_get()` é suportado; `try_get(output)` continua não suportado. Consulte a
referência de atributos para esses limites específicos de operação.

[std::attribute](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/attribute.md)

<a id="native-bundle-api"></a>

Usuários do SDK nativo incluem `VeroScriptPythonAot.h`. `FPythonAotSourceBundle`
carrega `Files` e `ManifestJson`; use `EmitPythonSourceBundleFromSource` /
`EmitPythonSourceBundleFromFile` e depois `WritePythonSourceBundle` para uma
substituição de diretório preparada. `BuildPythonSourceBundle` empacota Python
já gerado. A opção `veroscript_executable` do wrapper de controle Python
seleciona um executável de CLI ou diretório raiz/bin do SDK; a seleção omitida
usa `VEROSCRIPT_EXECUTABLE`, `VEROSCRIPT_SDK` e depois PATH. Esse wrapper de CLI
externa é separado do programa autônomo gerado.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/aot.md) · [de-DE](../de-DE/aot.md) · [es-ES](../es-ES/aot.md) · [fr-FR](../fr-FR/aot.md) · [it-IT](../it-IT/aot.md) · [ja-JP](../ja-JP/aot.md) · [ko-KR](../ko-KR/aot.md) · [pt-BR](aot.md) · [ru-RU](../ru-RU/aot.md) · [zh-CN](../zh-CN/aot.md) · [zh-TW](../zh-TW/aot.md)
