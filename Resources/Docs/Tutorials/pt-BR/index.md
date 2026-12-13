# Tutoriais do VeroScript

Estas páginas são organizadas em torno da conclusão de tarefas. Cada tutorial começa com um objetivo pequeno, expande o programa passo a passo e termina com exercícios. Use a [documentação](../../User/pt-BR/index.md) para regras da linguagem e detalhes completos de API.

## Antes de começar

Você precisa de:

1. A ferramenta de linha de comando do VeroScript disponível por meio de `veroscript --version`.
2. Um diretório de trabalho para arquivos de script.
3. Um editor capaz de salvar arquivos de texto simples.

Rótulos de blocos de código identificam a linguagem ou o shell. Execute comandos `powershell` no PowerShell e comandos `sh`/`bash` no shell correspondente; ajuste os caminhos para o seu sistema operacional. Blocos `text` mostram a saída esperada. Programas completos geralmente usam `int main` e um status de saída explícito; `void main` continua válido para exemplos curtos que não precisam retornar um status.

`--check` valida o programa sem chamar a função `main` do aplicativo. [Extensões de compilação em script](../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/compiler.md) ativadas ainda podem executar sob os limites e a política de capacidades do compilador.

## Caminho recomendado

### Etapa 1: execute seu primeiro script

- [01: Seu primeiro script](getting-started/01-first-script.md)
- [02: Verificação, execução e leitura de argumentos](getting-started/02-cli-and-arguments.md)

### Etapa 2: aprenda a estrutura da linguagem

- [03: Valores, condições e loops](language/03-values-and-control-flow.md)
- [04: Funções e coleções](language/04-functions-and-collections.md)
- [05: Structs, classes e interfaces](language/05-structs-classes-and-interfaces.md)
- [06: Referências, retornos por referência e capturas de lambda](language/06-references-and-captures.md)
- [07: Módulos, importações e o pré-processador](language/07-modules-and-preprocessor.md)

### Etapa 3: construa programas úteis

- [08: Strings, arquivos e caminhos](standard-library/08-strings-files-and-paths.md)
- [09: Concorrência e eventos](standard-library/09-concurrency-and-events.md)
- [20: Ler e copiar um pacote binário](standard-library/20-managed-memory.md)
- [22: Formatar texto de aplicativo e reter um snapshot](standard-library/22-application-i18n.md)

### Etapa 4: distribua e integre

- [10: Compilando pacotes e distribuindo um aplicativo](toolchain/10-packages-and-distribution.md)
- [11: Depuração e geração AOT](toolchain/11-debugging-and-aot.md)
- [12: Vinculações de host e integração de scripts](advanced/12-host-bindings.md)
- [13: Reflexão em tempo de execução](advanced/13-reflection.md)
- [16: Entrada interativa no WebAssembly SDK](toolchain/16-web-interactive-input.md)
- [17: Valores opcionais, referências fracas e handles compartilhados de struct](advanced/17-value-utility-types.md)
- [18: Escolher e usar os módulos da cadeia de ferramentas C++](cpp/index.md)
- [Ferramentas de código-fonte Python](python/index.md)
- [Ferramentas de código-fonte C#](csharp/index.md)
- [Fluxo de trabalho de Tooling: conectar um editor e depurador](toolchain/17-tooling-workflow.md)
- [19: Executar um script em um aplicativo móvel](toolchain/19-mobile-embedding.md)
- [21: Instalar um pacote de extensão local](toolchain/21-package-manager.md)
- [23: Compilar uma biblioteca e um aplicativo](toolchain/23-application-build.md)
- [24: Coleções, navegação e diálogos](toolchain/24-gui-collections.md)

### Etapa 5: padronize um projeto

- [14: Usar o namespace padrão `std`](advanced/14-standard-namespace.md)
- [15: Configurar um workspace e localização de diagnósticos](toolchain/15-workspace-and-localization.md)

## Como usar estes tutoriais

Conclua as duas primeiras etapas em ordem. Os tutoriais da Etapa 3 são orientados a tarefas e podem ser escolhidos conforme necessário; a Etapa 4 destina-se a scripts prontos para entrega ou incorporação.

Cada tutorial pode ser lido de forma independente, mas não pule `--check`: ele encontra problemas de sintaxe, tipo e importação antes da execução. Faça os exercícios, mesmo que a alteração seja pequena; modificar uma entrada ou adicionar um ramo basta para verificar que você entendeu o exemplo.

## Referências

- [Fundamentos da linguagem](../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/index.md): sintaxe e semântica.
- [Referência da biblioteca padrão](../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/index.md): assinaturas de funções e limites.
- [Cadeia de ferramentas](../../User/pt-BR/toolchain/index.md): CLI, pacotes, depuração e integração de host.
- [Índice de exemplos executáveis](../../../../VeroScript/Resources/Docs/User/pt-BR/examples.md): os exemplos distribuídos agrupados por tópico.

<!-- docs-navigation -->

---

[Tutoriais](index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
