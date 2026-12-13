# VSWML e VSWCSS

> Esta página descreve o carregador nativo `FMarkupProgram`. Para importações VS comuns, Schema de anotações, builders gerados, propriedades/eventos personalizados e factories tipadas, consulte o [guia do framework](Framework.md). As restrições do adaptador nativo abaixo aplicam-se a essa API de carregamento.

Use a API pública em `VeroScriptGuiMarkup.h` para carregar marcação em uma árvore `FWidget` com propriedades tipadas e eventos roteados e, em seguida, anexá-la a um contexto existente. Texto, fontes, imagens, desenho personalizado e controles básicos são suportados. O carregador nativo registra apenas `Widget` por padrão; use o caminho de compilação VS com reconhecimento de Schema para a biblioteca de controles embutida e suas propriedades/eventos tipados, ou forneça explicitamente factories de tipos nativos. O formato de marcação não exige um backend específico de layout ou gráficos.

## Carregamento

```cpp
#include "VeroScriptGuiMarkup.h"
#include <utility>

bool LoadMarkupUi(const std::string& Entry,
				  std::shared_ptr<VeroScript::Gui::FWidget>& OutRoot,
				  std::string& Error)
{
	using namespace VeroScript;
	Gui::FMarkupSource Source;
	Gui::FMarkupDiagnostic Diagnostic;
	if (!Gui::ReadMarkupFile({}, Entry, Source, Error))
	{
		return false;
	}
	Gui::FMarkupCompileOptions Options;
	Options.Read = Gui::ReadMarkupFile;
	auto Program = Gui::FMarkupProgram::Compile(Source, Options, Diagnostic);
	if (!Program)
	{
		Error = Diagnostic.Format();
		return false;
	}
	auto Root = Program->Create({}, Diagnostic);
	if (!Root)
	{
		Error = Diagnostic.Format();
		return false;
	}
	OutRoot = std::move(Root);
	Error.clear();
	return true;
}
```

Anexe a raiz retornada a um `FContext` existente com `SetRoot` e conclua uma chamada bem-sucedida a `Update` antes de renderizar. A função de carregamento em si não cria janela, dispositivo nem backend.

O host escolhe o caminho de entrada. Referências internas `src` são resolvidas em relação ao arquivo declarante, independentemente do diretório de trabalho. Um `FMarkupReader` personalizado pode usar identidades opacas de módulo/recurso. `GetDependencies` expõe instantâneos imutáveis de código-fonte lidos pelo frontend; importações VS transitivas continuam sendo responsabilidade do Core. A compilação não precisa de janela/GPU. Cada `Create` produz widgets e estado de script independentes. As instâncias sobrevivem ao Program compilado. O recarregamento/recompilação via `FMarkupProgram::Create` é explícito e não fornece recarregamento a quente automático nem migração de estado; para recarregamento a quente de `.vswcss` externo em múltiplos contextos sem recompilar scripts, use `FContext::SwitchResourceSnapshotAtomic`.

Caminhos do sistema de arquivos passados como strings estão em UTF-8. Quando fontes MSVC ou definições de macro geradas contêm caminhos não ASCII, compile esses fontes com `/utf-8`.

## Marcação e componentes

- UTF-8, uma única raiz, sintaxe estilo XML sensível a maiúsculas e minúsculas, atributos entre aspas, comentários, CDATA, cinco entidades XML nomeadas e entidades numéricas. `bind:` e `on:` são embutidos; não declare `xmlns`.
- Qualquer widget registrado pode ser a raiz de uma instância comum. Todo widget pode conter múltiplos filhos; tags pareadas e tags de fechamento automático são equivalentes.
- Diretivas na raiz: múltiplos `import`/`style`, no máximo um `script`. Importações `.vswml` devem conter componentes; importações `.vs` contêm script. Estilos aceitam `src` ou conteúdo em linha. Diretivas aninhadas dentro de widgets são rejeitadas.
- Nomes originais de propriedades e Marks funcionam, como `Width`/`width`, `HitTest`/`hit-test`; grafias duplicadas para uma mesma propriedade são rejeitadas. O ML reserva `id` e `class` em minúsculas; os valores diferenciam maiúsculas e minúsculas.
- Atributos comuns são literais fixos. `bind:gap="ReadGap"` ou `bind:gap="{ Count + 1 }"` instala um getter. `on:pointer-down="Increment"` ou `on:pointer-down="{ Count = Count + 1; }"` instala um manipulador. Código entre chaves usa expressões/instruções VS normais.

```xml
<Widget id="root">
    <import src="card.vswml" />
    <style src="page.vswcss" />
    <preview-card id="first"><Widget Height="20px" /></preview-card>
    <PreviewCard id="second" />
</Widget>
```

```xml
<!-- card.vswml -->
<component type="Demo::PreviewCard" mark="preview-card" base="Widget">
	<template><Widget id="content" Height="40px" /></template>
	<style>:root { padding: 8px; } #content { background-color: #4080c0; }</style>
</component>
```

`type` é o nome de tipo VS qualificado; seu nome curto e o `mark` opcional funcionam como tags. Um componente tem exatamente um `template`. `base` pode referenciar um componente ML importado ou uma factory nativa registrada. Templates/estilos expandem da base para o derivado; templates/heranças recursivas são rejeitados. Trata-se de herança de template no frontend, e não do protocolo completo de exportação/herança arbitrária de classes VS/ML.

Templates de componentes têm escopos privados de ID, estilo e script. Páginas veem as raízes dos componentes, não seus elementos internos. `FMarkupProgram::Find(componentRoot, "content")` consulta o escopo do componente. Filhos anexados no ponto de uso mantêm seu escopo declarante. Filhos internos existentes de factories nativas também são privados. Chamadas nativas arbitrárias a `AddChild` após a criação não adicionam automaticamente associação ao escopo ML. IDs duplicados falham, inclusive em alterações atômicas de ID.

## Estilos e propriedades

```css
:root { --space: 8px; layout: vertical; padding: 12px; gap: var(--space); }
preview-card { height: 80px; background-color: #203040; }
#first { padding: 10px 12px; }
Widget > .accent { width: 50%; }
preview-card:hover { background-color: #4080c0; }
```

Seletores: tipo original/Mark, `*`, `.class`, `#id`, compostos, descendente, `>`, listas separadas por vírgula; estados: `:root`, `:hover`, `:active`, `:focus`, `:focus-within`, `:disabled`, `:checked`, `:read-only`. Os estados são atualizados em `Update` após o despacho de entrada. Encaminhe eventos normalizados de cancelamento, foco/ciclo de vida e redefinição da Platform; a redefinição de entrada limpa o estado da GUI.

Precedência: padrão → tema → estilos de template → estilos de uso → literal/getter local. Dentro de um escopo, comparam-se especificidade de ID, classe/estado e tipo e, depois, ordem no código-fonte. A precedência de escopo prevalece sobre a especificidade entre escopos. `FMarkupProgram::SetTheme` define/remove o tema do runtime da instância. `SetClasses`/`SetId` têm efeito na próxima atualização. Apenas propriedades habilitadas para estilo são aceitas em CSS. Propriedades base expõem vinculações de getter. O compilador usa schemas GuiProperty para distinguir valores simples de propriedades Attribute vinculáveis em controles concretos.

| Nomes originais | Marks CSS | Permitido em CSS |
| --- | --- | --- |
| Width, Height, Padding, Gap | width, height, padding, gap | Sim |
| Layout, Visibility, Opacity, Background | layout, visibility, opacity, background-color | Sim |
| HitTest, Enabled, Focusable | hit-test, enabled, focusable | Não; apenas configuração ML/local |

Comprimentos aceitam números, `px`/`dp`, porcentagens e `auto`, sujeitos à validação da propriedade. Padding aceita de um a quatro comprimentos em pixels não negativos. Background aceita RGB/RGBA hexadecimal, `rgb`/`rgba` e cores nomeadas básicas, convertendo sRGB codificado para RGBA linear nativo. A análise não altera o locale do processo. Propriedades personalizadas herdam os valores computados do pai e suportam `var(--name, fallback)` com fallback aninhado. Variáveis ausentes, ciclos e tipos resultantes inválidos relatam localizações no código-fonte. A herança de variáveis ocorre dentro de um único runtime ML; árvores criadas separadamente não compartilham variáveis implicitamente. A tipografia é herdada conforme descrito abaixo; outras propriedades comuns não adquirem regras de herança HTML.

Seletores sem suporte, RCSS arbitrário, `!important`, regras `@` e `@keyframes`/animações CSS por keyframes são diagnosticados (o `transition` declarativo em VSWCSS é suportado na versão 0.6.1). Controles/propriedades/eventos desconhecidos e nós de texto bruto são erros. `Set` substitui um getter local; `Clear` remove a origem local, expondo o estilo atual ou o padrão sem restaurar um getter antigo. Erros em getters fazem a atualização falhar.

## Scripts VS opcionais

Compile com `-DVEROSCRIPT_GUI_SCRIPTING=ON` e vincule `VeroScript::GuiScript`. Ele reutiliza o alvo `VeroScriptCpp` do host ou localiza o C++ Runtime SDK correspondente via `CMAKE_PREFIX_PATH`. Marcação e estilos estáticos não precisam de dependência do Core. Configure `FMarkupScriptOptions.Engine` como em uma incorporação VS comum e passe `MakeMarkupScriptFactory(options)` para `Program->Create`.

```xml
<Widget>
    <script><![CDATA[
    public:
        int64 Count = 0;
        @GuiMethod(Mark = "increment")
        void Increment()
        {
            Count = Count + 1;
        }
    ]]></script>
    <Widget id="bar" Height="32px"
            bind:width="{ VS::Gui::Length::Percent(20 + cast&lt;double&gt;(Count % 8) * 10) }"
            on:pointer-down="increment" />
</Widget>
```

O script em linha contém membros de classe. Páginas recebem um objeto de estado independente; o estado de componente deriva de `VS::Gui::Widget`, referenciando a raiz nativa existente do componente. Construa a árvore inteira, construa o estado de script e então instale getters/eventos. Construtores podem consultar `elements` inicializados, mas o layout e a montagem ainda não foram concluídos. As vinculações são atualizadas a cada Update seguindo as regras normais de cache/dependência/somente leitura do Gui.

Uma página comum pode, em vez disso, usar `<script src="logic.vs" type="App::Logic" />`. O `context` gerado é uma instância dessa classe. Membros públicos não qualificados resolvem para ele, variáveis locais fazem sombreamento normalmente e as regras de acesso do VS continuam valendo. Expressões sem estado funcionam sem um bloco de script. Hosts podem fornecer um `IMarkupScriptContext` como terceiro argumento de Create em vez de um bloco de script; os dois não podem coexistir. Componentes usam seu próprio contexto.

Os nomes embutidos são `self`, `context`, `elements`; manipuladores também recebem `sender`, `event`, `arg0`/`arg1`. O contexto em linha é o estado atual; o `this` de um componente expõe os métodos base GetX/SetX/ClearX. `elements.Find(id)` pode retornar nulo; `Require(id)` falha quando ausente. Visualizações retêm widgets fracamente. Métodos getter/manipulador nomeados exigem `@GuiMethod`; tanto o nome original quanto o Mark opcional funcionam. Nomes de anotações GUI e nomes de suas opções ignoram maiúsculas/minúsculas ASCII. Nomes de anotações do Core continuam sensíveis a maiúsculas e minúsculas por padrão; a reflexão `find_arguments(name)` continua usando a grafia exata armazenada do argumento. Valores de Mark continuam sensíveis a maiúsculas e minúsculas. Manipuladores roteados aceitam nenhum argumento, Event, Widget sender ou sender mais Event; assinaturas incompatíveis ou ambíguas falham. Manipuladores roteados retornam void. Delegados GuiEvent personalizados preservam seus tipos declarados de parâmetro e retorno pelo caminho do compilador.

Event expõe Target/CurrentTarget, X/Y/DeltaX/DeltaY/Pressure, Type/Key/ScanCode/Button/Modifiers/Buttons, PointerId/DeviceId/WindowId/TimestampNanoseconds, Text/SelectionStart/SelectionLength, Repeat/Synthetic. Os valores numéricos seguem os contratos da Platform. StopPropagation, StopImmediatePropagation e PreventDefault são válidos apenas durante o despacho síncrono. Um evento retido mantém dados de entrada e referências fracas a widgets, não um frame de pilha nativo emprestado.

Expressões normais da biblioteca padrão funcionam: após importar `attribute.vs`, `{ Value.get() }` lê um `std::attribute<double>` e um evento pode chamar `Value.set(...)` para a próxima atualização. Localização e formatação usam chamadas VS comuns e os serviços do Core do host; Text e controles editáveis estão disponíveis; não há sintaxe implícita de chave de localização em ML. Vincule o texto a chamadas normais de localização/formatação do Core.

Diretivas de importação ML usam o leitor fornecido; ReadMarkupFile resolve apenas referências relativas ao sistema de arquivos. Para importar uma biblioteca padrão via ML, forneça um leitor que a resolva ou faça a importação normal do Core dentro de um arquivo VS externo. Configurações de busca de importação do Core não alteram implicitamente o leitor ML.

A configuração do Engine mantém seus requisitos normais de tempo de vida de incorporação. Catálogos ModuleEnvironment existentes são compostos com as vinculações do Gui sem modificar o ambiente publicado; conflitos de identidade/nome são erros. Compilação, criação, chamadas e destruição são operações da thread proprietária. Se o estado de script for finalmente liberado em outra thread, chame `CollectMarkupScripts` na thread de criação antes de encerrar o host.

Factories nativas devem retornar widgets novos na thread proprietária, incluindo todos os descendentes; nós inicializados ou já pertencentes ao ML são rejeitados. Em expressões/blocos de vinculação, `self`, `context`, `elements`, `sender`, `event`, `arg0` e `arg1` são reservados. Variáveis locais, parâmetros de lambda, vinculações de foreach/catch e aliases de tipo locais não podem redeclará-los.

## Escopo suportado

Schemas GuiWidget/GuiProperty/GuiEvent, builders, artefatos compilados (baked), importações diretas de ML e visualização via CLI estão disponíveis. Controles básicos, de coleção e de navegação são fornecidos, incluindo diálogos modais. Complementos opcionais de editor são documentados separadamente. A CLI com GUI habilitada registra gui-check/gui-compile/gui-preview; comandos e factories tipadas são descritos no [guia do framework](Framework.md). Funcionalidades sem suporte não fazem fallback silencioso para HTML/RML.

Use a [marcação de contador](../../../../Examples/Markup/counter.vswml), a [marcação de componente](../../../../Examples/Markup/card.vswml) e a [folha de estilos compartilhada](../../../../Examples/Markup/layout.vswcss) como entradas. Esses exemplos estão incluídos na documentação integrada em Resources; não presuma que um arquivo funcional de SDK contenha um diretório de exemplos.

## Validar um candidato ou substituir uma folha de estilos a partir de C++

<a id="native-gui-validation"></a>

Use um GUI SDK cujo `VeroScriptGuiContext.h` declare `ValidateCandidate` e `ReplaceStyleSheet`. Na thread proprietária ociosa da GUI, chame `ValidateCandidate` no `FContext` ativo. Prepare seu candidato em um contexto separado e chame `Update` nesse contexto para verificar seu layout. A árvore atual e suas assinaturas ficam somente leitura durante o callback. Leituras de propriedades na árvore ativa retornam valores confirmados, inclusive para propriedades herdadas. Uma propriedade sem valor confirmado relata `gui.binding_uninitialized`. Retornar false rejeita o candidato. Faça você mesmo a troca para o novo contexto após a validação ser bem-sucedida.

Para uma atualização somente de estilo, compile a substituição com `FStyleSheet::Compile` ou `CompileTyped`, conforme apropriado, usando a identidade de origem original. Chame `FContext::ReplaceStyleSheet(scope, sourceIdentity, replacement, error)` com o escopo de declaração do anexo. Para um escopo de marcação, obtenha-o da raiz via `GetDeclarationScope()`. O escopo e a identidade devem identificar exatamente uma folha anexada. O método valida a cascata de substituição antes de aceitá-la, portanto uma folha rejeitada mantém a atual em vigor. Após o sucesso, chame `Update` antes de renderizar. Os widgets existentes são reutilizados e as regras normais de layout e foco se aplicam.

## Texto, fontes, imagens e desenho

`Text` é UTF-8 literal, nunca interpretado como RML. Use `Text="..."` ou uma vinculação de atributo de string; texto bruto no corpo do ML e marcação mista em linha continuam sem suporte. Família/tamanho/peso/estilo da fonte, cor/alinhamento do texto, espaços em branco, reticências, altura da linha, espaçamento entre letras, direção e idioma são herdados do pai, salvo se configurados localmente. `Direction` define a direção base do parágrafo: auto/ltr/rtl. Auto usa o primeiro caractere forte de cada parágrafo, recorrendo a LTR como fallback; `Language` seleciona o idioma de modelagem (shaping) e não sobrescreve a direção auto. O RmlUi organiza trechos de direção mista preservando valores UTF-8 lógicos e deslocamentos de seleção por ponto de código. `Direction="auto" Language="ar"` no ML e `direction: auto; language: ar;` no CSS usam essas mesmas propriedades; o alinhamento left/right permanece físico.

Consulte [Contratos do framework GUI — Texto, fontes, imagens e desenho](Framework.md#image-resources).

Conteúdo embutido de imagem e texto precede widgets filhos no layout padrão, na ordem imagem/texto/filhos; alterar propriedades ou reconstruir a árvore preserva essa ordem.

Os getters de Image, BackgroundImage e MaskImage retornam identidades/URLs resolvidas tanto para valores literais quanto para valores vinculados, de modo que encaminhá-los para outro módulo preserva a origem do recurso.

Consulte [Contratos do framework GUI — Texto, fontes, imagens e desenho](Framework.md#compositor-properties).

[Framework](Framework.md)

| Propriedade | Mark CSS | Estilo |
| --- | --- | --- |
| Text, Image | text, image | Não |
| FontFamily, FontSize, FontWeight, FontStyle | font-family, font-size, font-weight, font-style | Sim |
| TextColor, TextAlign, WhiteSpace, TextOverflow | color, text-align, white-space, text-overflow | Sim |
| LineHeight, LetterSpacing, Direction, Language | line-height, letter-spacing, direction, language | Sim |
| CornerRadius, ClipContent | border-radius, clip-content | Sim |
| BorderWidth, BorderColor | border-width, border-color | Sim |
| Cursor | cursor | Sim |
| BackgroundImage, MaskImage, BoxShadow | background-image, mask-image, box-shadow | Sim |
| Transform, Filter, BackdropFilter | transform, filter, backdrop-filter | Sim |

Consulte [Contratos do framework GUI — Texto, fontes, imagens e desenho](Framework.md#native-resource-services).

Cursor: `VS::Gui::Cursor`; ML `Cursor="pointer"`; CSS `cursor: pointer`. É herdado e suporta vinculações de Attribute. `Auto` seleciona o comportamento do controle, `None` oculta o cursor. Consulte [Framework](Framework.md) para serviços de ponteiro e notificações de limite de janela.

## Coleções declarativas, transições e recarregamento a quente de CSS externo (0.6.1)

- **Coleções virtualizadas declarativas**: `ListView`, `TableView` e `TreeView` suportam os atributos declarativos ML de coleção `bind:items`, `item-template`, `row-height` e `overscan`, além de atributos de seleção múltipla (`selection-mode`, `selected-keys`, `on:selected-keys-changed`).
- **Foco, rótulos e atributos modais**: Widgets aceitam `label-for`, `tab-index` local e os atributos modais `initial-focus`, `default-action` e `cancel-action`. `Grid` aceita `column-tracks`, `row-tracks` e `breakpoints` em ML e VSWCSS.
- **Transições declarativas VSWCSS e recarregamento a quente de CSS externo**: VSWCSS suporta `transition` (`FStyleTransition`) para propriedades de apresentação animáveis (incluindo `transform` 2D). Folhas de estilo `.vswcss` externas referenciadas por `<style src="..." />` podem ser recompiladas e trocadas em um ou mais contextos via `FContext::SwitchResourceSnapshot` / `FContext::SwitchResourceSnapshotAtomic` sem recompilar scripts.

<!-- docs-navigation -->

---

[GUI](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/Markup.md) · [de-DE](../../de-DE/Reference/Markup.md) · [es-ES](../../es-ES/Reference/Markup.md) · [fr-FR](../../fr-FR/Reference/Markup.md) · [it-IT](../../it-IT/Reference/Markup.md) · [ja-JP](../../ja-JP/Reference/Markup.md) · [ko-KR](../../ko-KR/Reference/Markup.md) · [pt-BR](Markup.md) · [ru-RU](../../ru-RU/Reference/Markup.md) · [zh-CN](../../zh-CN/Reference/Markup.md) · [zh-TW](../../zh-TW/Reference/Markup.md)
