# VeroScript GUI para IDEs JetBrains

## Instalar e configurar

Instale primeiro o **VeroScript** e depois um plugin **VeroScript GUI** compatível. Use **Settings → Plugins → Install Plugin from Disk** e reinicie quando solicitado. Para builds de IDE compatíveis e configuração do Runtime, consulte o guia do plugin base abaixo.

Selecione um Runtime do VeroScript correspondente em **Languages & Frameworks → VeroScript** seguindo o
[guia do plugin base](../../../../../VeroScriptJetBrains/Resources/Docs/User/pt-BR/index.md).
Instale e habilite `vs-gui` no projeto. Para execução e pré-visualização, também instale
e habilite os pacotes de backend compatíveis de que a aplicação precisa. Os plugins da IDE
não instalam esses pacotes. O destaque local de marcação e estilo e as sugestões integradas
funcionam sem um Runtime.

## Editar marcação e estilos

As sugestões integradas cobrem todos os 53 controles GUI integrados — incluindo `ListView`,
`TreeView`, `TableView`, `TableGroupHeader`, `ComboBox`, `TabView`, `Menu`,
`Dialog`, `ImagePreview`, `FormField`, `DatePicker`, `TimePicker`, `ColorPicker`,
`RichText`, `ToolBar`, `StatusBar`, `DockPanel` e `DockWorkspace` — com
propriedades herdadas de seleção/popup, eventos personalizados e propriedades de estilo.
Configure dados de itens e virtualização pela API de script da GUI. Use uma
versão compatível de `vs-gui` que forneça esses controles.

`.vswml` usa a sintaxe nativa de GUI; `.vswcss` é a linguagem de estilo da GUI. Elas não
são HTML nem CSS irrestrito. `bind:` e `on:` não exigem declaração `xmlns`.
O preenchimento automático oferece controles integrados, propriedades herdadas, vínculos de getter,
eventos, propriedades de estilo e pseudoestados compatíveis. Ele respeita maiúsculas e minúsculas e
as configurações de seleção do primeiro item do Rider. Valores de diretiva `src` suportam navegação
flexível no sistema de arquivos e preenchimento de caminhos. Caminhos relativos usam o arquivo declarante;
caminhos reconhecidos como absolutos pelo SO em execução usam a raiz do sistema de arquivos.
Os separadores seguem esse SO; caracteres literais em nomes de arquivo como `?` permanecem intactos.
Identidades opacas de recursos de host e caminhos com espaços ao redor aparados pelo SDK ou escapes de entidade (`&...;`)
não são tratados como caminhos locais. Referências de caminhos simples participam das renomeações de
arquivos/pastas do Rider; os nomes inseridos recebem escape para marcação.

Aceite um atributo com `=` ou uma propriedade de estilo com `:` para inserir seu valor
sem duplicar a pontuação existente. Valores existentes são preservados. Tab
substitui o nome completo, incluindo nomes com hífen e prefixos `bind:`/`on:`.

Corpos embutidos de `<script>` e `<style>` possuem destaque léxico, incluindo
CDATA. Para edição semântica normal de VS, coloque o código em um arquivo `.vs` externo e
referencie-o por meio de `<script src="logic.vs" type="App::Logic" />`. Scripts externos
mantêm os recursos LSP do plugin base. A resolução da API GUI e a depuração
dependem das ferramentas nativas e do host configurados; o complemento não gera
vinculações executáveis para LSP/DAP. Semântica de script/vínculo embutido,
esquemas de widgets personalizados, formatação e diagnósticos automáticos do compilador não são
implementados por este complemento. Execute **Check GUI** para validação nativa.

Quando o Runtime suporta pacotes de projeto e `vs-gui` está instalado e habilitado,
o Rider envia alterações não salvas de `.vswml` ao servidor de linguagem que analisa os
arquivos `.vs` importadores. Isso atualiza a análise do script antes de salvar. A edição local de marcação
continua disponível com Runtimes mais antigos.

Exemplo de `page.vswml`:

```xml
<Stack Width="100%" Height="100%">
	<style src="page.vswcss" />
	<Text Text="Hello, VeroScript GUI!" />
</Stack>
```

Exemplo de `page.vswcss`:

```css
:root {
    padding: 16px;
    gap: 12px;
    color: #edf4fc;
    background-color: #101927;
    font-size: 18px;
}
```

Consulte o [guia do framework](../../../../../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/pt-BR/Reference/Framework.md) nativo
e o [Showcase](../../../../../../../../Modules/Multimedia/VeroScriptGui/Resources/Examples/Showcase/page.vswml).
Controles personalizados desconhecidos não são marcados como inválidos apenas por estarem ausentes
do catálogo de preenchimento automático integrado.

## Verificar, pré-visualizar e compilar (bake)

Clique com o botão direito em uma entrada local `.vswml`, `.vs` ou `.vsapp` e abra **VeroScript GUI**.
`.vswcss` é verificado por meio da sua entrada de marcação proprietária, não executado diretamente.

| Tarefa | Comportamento |
| --- | --- |
| Check GUI | Chama `gui-check`; verifica/compila sem chamar a entrada da aplicação nem abrir uma janela de pré-visualização. |
| Preview GUI | Chama `gui-preview`; executa a entrada em uma janela nativa separada. Pare pelo Rider ou feche a janela. |
| Configure GUI Application Baking | Abre uma configuração de compilação. Revise a saída `.vsapp` e os recursos e use Run para chamar `gui-compile`. |

Verificar ou compilar código-fonte pode executar processadores de compilação baseados em script. Use um Runtime
completo correspondente com sua VM e habilite o pacote `vs-gui` instalado no projeto.
Essas tarefas não exigem um provedor JIT de execução.

O seletor de execução pode criar uma configuração **VeroScript GUI**. Configurações produzidas pelo
contexto são oferecidas para `.vswml`; Run/Debug comum de `.vs` permanece com o
plugin base. Tarefas GUI atualmente fornecem **Run**, não uma inicialização DAP com suporte a GUI.
Para um domínio de depuração preparado pelo host, use o fluxo de anexação documentado do plugin base.
A pré-visualização é explícita e não há designer embutido no editor; o Runtime correspondente
suporta snapshots somente leitura do inspetor via `gui-preview --inspect` e
recarregamento a quente de `.vswcss` externo sem recompilação de script.

## Detalhes da configuração

- Ações de contexto herdam o modelo de configuração GUI e limpam opções que
  não se aplicam à tarefa/entrada escolhida. Uma saída de compilação personalizada aplicável é mantida.
- Runtime, idioma e opções de compilador do projeto são herdados. O JSON de compilador
  específico da execução não altera as configurações de edição. Caminhos herdados mantêm sua
  origem do projeto; substituições relativas da execução usam o diretório de trabalho.
- Entradas de contexto usam `$PROJECT_DIR$`. Deixe o diretório de trabalho em branco para usar a
  raiz do projeto. Referências relativas de arquivo dentro de ML/CSS usam seu arquivo declarante.
- **Package environment** seleciona `--path`. Campos de backend em branco omitem a
  substituição e herdam os padrões do Runtime/pacote. `auto` delega a seleção de provedor
  ao host nativo; `none` desativa o serviço. Desativar um serviço obrigatório de
  pré-visualização relata erro. Um valor de backend explicitamente vazio armazenado no
  ambiente nativo significa `none`, diferente de um campo em branco aqui. Instale e habilite
  os pacotes de backend compatíveis exigidos no ambiente de projeto selecionado.
- A fábrica padrão `Context` recorre a `rmlui` apenas quando o construtor,
  a invocação e os padrões da fábrica não fornecem escolha de GUI. Valores explícitos `auto` e
  `none` são preservados. Esses seis campos de backend cobrem serviços GUI; opções de execução
  VM/JIT são separadas.
- Check e Bake usam execução VM; Preview mantém os padrões nativos de execução.
- Caminhos de entrada armazenados normalizam apenas separadores nativos; barras invertidas em nomes de arquivo POSIX permanecem literais.
- Argumentos de pré-visualização seguem `--`. O limite opcional positivo `int64` de quadros aplica-se
  apenas a `.vswml`; em branco ou `0` significa ilimitado. Scripts e artefatos `.vsapp`
  controlam seus próprios loops de execução.
- A compilação (baking) recebe `.vswml` ou `.vs`, uma saída terminando em `.vsapp`, um nome opcional
  e um array JSON de recursos como `["assets/logo.png"]`. A saída não pode
  sobrescrever a entrada nem um recurso listado. A saída padrão da configuração fica
  em `.tmp/gui/`; altere-a para um artefato persistente.
  Um nome de pacote explícito começa com uma letra ASCII e tem no máximo 255 caracteres usando
  `A–Z`, `a–z`, `0–9`, `.`, `_` ou `-`.
- O ambiente é um objeto JSON de valores de string. A herança do ambiente pai
  é configurável. Erros nativos de código-fonte fornecem links de linha quando o arquivo existe
  localmente. Comandos de Runtime não suportados e falhas de provedor permanecem visíveis no
  console.

Com a herança do ambiente pai desativada no Linux ou macOS, defina um `XDG_CACHE_HOME` ou `HOME` absoluto no ambiente da configuração se o Runtime precisar de um diretório de cache de pacotes.

<!-- docs-navigation -->

---

[Documentação do usuário](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
