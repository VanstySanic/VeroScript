# Manutenção da integração de editores

Este guia define a fronteira comum entre clientes de editores e hosts nativos de execução/protocolo. Implementações específicas de clientes e formatos de recursos permanecem nos guias de módulo abaixo.

Mantenha os clientes de editores responsáveis por configuração, transporte e apresentação na IDE; a semântica do compilador e os contratos LSP e DAP pertencem ao Tooling/Core nativo. Catálogos de vinculação nativos são metadados, nunca vinculações executáveis. Testes de domínio usam fixtures de protocolo; passar neles não valida pontos seguros reais da VM nem um host de aplicativo/UE. Instale a ponte de Session antes da execução; o host serializa seu único contexto de depuração ativo e controla o cancelamento. `jitCapability` do Core é um contrato de serviço; uma execução normal (Run) pode passar um caminho explícito de módulo compatível ou herdar a seleção do ambiente de módulos da CLI (não definido usa `auto` por padrão). LSP, Check e depuração local de VM não carregam JIT.

Mantenha todas as culturas de UI/documentação registradas juntas; preserve opções de comando, IDs de mensagem e valores de protocolo. Valide espaços reservados usando o formatador real do cliente. Guias User cobrem operações; guias Developer cobrem arquitetura do cliente, build e lançamento. Verifique a compatibilidade declarada de SDK, Runtime e plataforma em relação às versões selecionadas e às evidências reais de aceitação.

## Implementação específica por cliente

- [VS Code](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Docs/Developer/pt-BR/index.md)
- [JetBrains](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/Developer/pt-BR/index.md)
- [VS Code GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/Developer/pt-BR/index.md)
- [JetBrains GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/Developer/pt-BR/index.md)

<a id="vscode-localization"></a>

## Localização do VS Code

Mantenha `manifest.json` e `messages.json` em `Resources/Localization/<tag>/` de cada extensão, usando a tag de idioma do projeto. O catálogo de manifesto traduz comandos e configurações registrados. O catálogo de mensagens fornece as strings exibidas em tempo de execução.

O build verifica a [lista de idiomas de exibição do VS Code](../../../Tools/Packaging/VSCodeDisplayLocales.json), primeiro pela tag completa em minúsculas e depois pelo idioma primário. Ele gera `package.nls*.json` e `dist/l10n/bundle.l10n*.json`. Por exemplo, `fr-FR` mapeia para `fr`, `zh-CN` mapeia para `zh-cn` e `en-US` produz os arquivos sem sufixo. Um idioma de host ausente ou duas tags mapeando para o mesmo idioma de host interrompe o build. Arquivos VSIX carregam as traduções geradas. A verificação de arquivo verifica os catálogos padrão em inglês, conjuntos de idiomas correspondentes, chaves de mensagens e espaços reservados. Com o repositório disponível, também verifica os idiomas registrados e compara os bytes dos catálogos com suas fontes.

## Contratos nativos compartilhados

- [Tooling / LSP / DAP](../../../../VeroScriptTooling/Resources/Docs/Developer/pt-BR/workspace-and-debug.md)
- [C++ Session / DAP](../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/session-debugging.md)

<a id="acceptance-evidence"></a>

Para cada execução de aceitação, registre SO/arquitetura, versões do editor e do Runtime, identidade completa do código-fonte, hashes de pacotes, resultados reais e casos ignorados. A execução nativa precisa de sua própria aceitação de Runtime correspondente. Resultados históricos aplicam-se apenas aos artefatos e ao ambiente registrados.

<a id="editor-icon-inputs"></a>

## Entradas compartilhadas de ícones

O contorno mantido e suas famílias de saída são definidos por `Resources/Tools/Assets/generate-icons.cjs`. A arte do produto usa `#60A5FA`, as marcas de arquivo usam `#5D75AE` e os glifos de editor mantêm suas cores de tema e alinhamento nativo. A regeneração completa atualiza os recursos SVG, PNG, ICO e ICNS de produto/arquivo e os SVGs de editor. `--brand-only` atualiza a família do produto. Siga o [procedimento de regeneração de ativos](../../../Assets/icons/README.md#regeneration) para Node.js, `sharp` e `--sharp-module`. O empacotamento do Runtime consome os arquivos mantidos.

PNGs de exibição do VS Code são atualizados a partir do PNG do produto em cada build de extensão. SVGs com o símbolo V do JetBrains vêm do gerador compartilhado, e o Gradle coloca os ícones de lista de plugins em `META-INF` preservando outros recursos de ícone em `Icons`. Mantenha caminhos de ativos, sufixos de tema e referências de manifesto estáveis entre idiomas de UI. Textos e detalhes de empacotamento específicos de cada cliente pertencem aos guias dos módulos.

O VS Code empacota o README na raiz do módulo como sua página Details da extensão, enquanto o JetBrains usa os campos description e vendor do descritor do plugin. Mantenha a apresentação do produto concisa e vincule ao seletor de documentação localizada. Manuais públicos e procedimentos de manutenção mantêm seus originais e papéis de publicação existentes.

<!-- docs-navigation -->

---

[Manutenção da documentação](index.md)

[en-US](../en-US/editors.md) · [de-DE](../de-DE/editors.md) · [es-ES](../es-ES/editors.md) · [fr-FR](../fr-FR/editors.md) · [it-IT](../it-IT/editors.md) · [ja-JP](../ja-JP/editors.md) · [ko-KR](../ko-KR/editors.md) · [pt-BR](editors.md) · [ru-RU](../ru-RU/editors.md) · [zh-CN](../zh-CN/editors.md) · [zh-TW](../zh-TW/editors.md)
