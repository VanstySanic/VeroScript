# Contratos do framework GUI

## Escopo

O framework inclui árvores de widgets nativas e de script, escopos de declaração, geração de Schema, compilação de ML/CSS, factories tipadas, vinculações/eventos, Context/Application, temas, animação básica de apresentação, instantâneos de frame i18n e compilação (baking) offline de aplicativos. Controles básicos, de coleção e de navegação são fornecidos, incluindo diálogos modais. Complementos opcionais de editor são documentados separadamente.

Esta referência acompanha o código-fonte atual do Gui. Ao usar um SDK instalado, escolha provedores compatíveis com o contrato GUI e a compilação desse SDK.

## Compilação de script

Registre vinculações nativas da GUI e configure o mecanismo antes da compilação. O framework é importado implicitamente. O nativo `VeroScript::Gui` e o de script `VS::Gui` são APIs separadas.

Uma CLI com GUI habilitada configura automaticamente as dependências do framework de script quando a compilação comum ou `--check` precisa de recursos da GUI. Programas GUI existentes não precisam de nenhum parâmetro adicional. Tarefas explícitas `gui-*` e a função nativa `ConfigureGuiScriptEngine` mantêm sua importação implícita do framework.

Uma variável, campo ou parâmetro chamado `Gui` por si só não importa o framework. Referências a namespaces, anotações GUI, macros e importações que não podem ser inspecionadas mantêm seu comportamento de importação obrigatório ou conservador.

```cpp
@GuiWidget(Mark="frame")
export class Frame : public VS::Gui::Widget
{
public:
	Frame()
	{
		part = VS::Gui::Widget::Create();
		AddInternalChild(part);
	}
	@GuiMethod(Mark="advance")
	void Advance()
	{
		SetAmount(GetAmount() + 1);
	}
private:
	void OnAmountChanged()
	{
		part.SetGap(GetAmount());
	}

	@GuiProperty(Style, Mark="amount")
	std::attribute<double> Amount = std::attribute<double>(2);
	VS::Gui::Widget part;
};

void main()
{
	Frame frame = Frame::Create().Amount(4)[{
		VS::Gui::Widget::Create().Id("content")
	}];
}
```

A GUI registra nomes de anotações para correspondência sem distinção entre maiúsculas e minúsculas ASCII; seu processador de compilação também reconhece nomes de parâmetros sem distinção de maiúsculas/minúsculas ASCII. Nomes de anotações do Core diferenciam maiúsculas e minúsculas por padrão. A reflexão por meio de `find_arguments(name)` continua correspondendo exatamente à grafia armazenada do parâmetro, inclusive para anotações GUI. Valores de Mark/Id, tags/atributos ML e identificadores CSS continuam sensíveis a maiúsculas e minúsculas. Nomes originais de declaração e valores opcionais de Mark funcionam ambos. O ML usa `id` e `class` em minúsculas.

Builders mantêm configurações independentes e capturam instantâneos dos arrays de filhos. A conversão cria um novo widget, aplica seu template, em seguida a configuração do chamador e depois a sincronização inicial. Construtores podem criar filhos internos. A avaliação de getters e os hooks de alteração são adiados até que a configuração seja concluída. Conteúdo externo substitui apenas filhos externos.

Cada tipo de widget declarante possui seu próprio escopo interno de nomes. `elements.Find`/`Require` resolvem dentro desse escopo. Escopos de componentes aninhados existentes permanecem privados. Páginas comuns possuem um estado interno de script separado e retornam o tipo raiz real da tag. `elements.Find("part")` retorna `nullptr` quando nenhum widget é encontrado; `elements.Require("part")` afirma que a busca seja bem-sucedida.

`AddInternalChildren(values)` adiciona filhos privados de componente em um único lote, na ordem de entrada. Use-o quando um componente cria vários widgets internos. `AddInternalChild` anexa um filho ao final e `PrependInternalChild` insere um antes dos demais filhos internos. Substituir o conteúdo autoral com `SetChildren` preserva os filhos internos. Faça alterações estruturais fora de getters de propriedades.

## ML e CSS compilados

`page.vswml` pode importar o tipo Frame mostrado acima:

```xml
<Widget Layout="Vertical">
    <import src="frame.vs" />
    <style src="page.vswcss" />
    <script><![CDATA[
    public:
        double Counter = 3;
        @GuiMethod(Mark="read-amount")
        double ReadAmount() const { return Counter; }
        @GuiMethod void Increment() { Counter++; }
    ]]></script>
    <frame id="card" class="card"
           bind:amount="read-amount"
           on:pointer-down="Increment">
        <Widget id="extra" Height="20px" />
    </frame>
</Widget>
```

`page.vswcss`:

```css
:root { padding: 12px; gap: 8px; }
.card { amount: 5; }
.card:hover { background-color: #335577; }
```

A vinculação tem prioridade sobre o valor amount do estilo. Elementos filhos permanecem como conteúdo normal. O evento modifica o estado da página; uma atualização posterior da GUI reavalia a vinculação. `bind:` e `on:` são prefixos embutidos sem declarações xmlns. Propriedades simples aceitam apenas literais fixos; propriedades Attribute também aceitam getters nomeados ou vinculações `{ expression }`.

Manipuladores nomeados usam GuiMethod; eventos de delegado personalizados usam GuiEvent. Manipuladores roteados nativos aceitam nenhum argumento, Event, um sender compatível ou sender mais Event. Eventos personalizados preservam seus tipos declarados de retorno e parâmetro. Blocos de eventos em linha usam `{ statements }`; atributos não reconhecidos e CSS sem suporte são diagnosticados.

## Propriedades, atualizações e ciclo de vida

As origens são padrões de tipo, estilos, valores/vinculações locais e uma apresentação de animação independente. SetX substitui uma vinculação local; ClearX remove a configuração local e revela o estilo/padrão atual. Um Getter opcional sem valor cede a vez à camada seguinte; exceções fazem a atualização falhar.

Getters são avaliados em rodadas seguras de sincronização e armazenados em cache por rodada/revisão. Fora dessas rodadas, propriedades vinculadas retornam o último valor confirmado. Recursão na mesma propriedade e mutação a partir de um Getter falham. Hooks personalizados de alteração confirmam seu cache somente após conclusão bem-sucedida.

A inicialização executa filhos antes dos pais e conclui uma vez por instância; a montagem executa pais antes dos filhos; a desmontagem executa filhos antes dos pais. Alterações de estado em hooks de montagem são sincronizadas antes do layout; alterações em hooks de layout são sincronizadas no próximo `Update`. Notificações de layout que falhem ou não sejam entregues permanecem pendentes para uma atualização posterior; notificações bem-sucedidas não se repetem sem nova alteração de layout. Callbacks de layout podem ler a geometria atual completa, enquanto entrada e renderização exigem uma atualização bem-sucedida.

Context.Update recebe segundos decorridos monotonicamente crescentes. Post é seguro para threads; callbacks aceitos e sua limpeza executam na thread proprietária, em lotes estáveis. Trabalho postado por outro trabalho executa em uma atualização posterior. Edições estruturais durante avaliação/ciclo de vida devem ser postadas.

O fechamento rejeita novas operações mesmo que a limpeza do backend precise de nova tentativa. Referências finais liberadas em outra thread são aposentadas; chame a coleta de Context/Application/adaptador na thread criadora antes do encerramento do host.

Application converte exceções de limpeza de provedores em erros e retém recursos não concluídos e sua concessão de bomba de eventos. Close explícito pode ser tentado novamente; falhas de limpeza durante a liberação final são tentadas novamente via CollectRetired na thread proprietária.

## Temas, animação e localização

Context.SetTheme aceita CSS tipado; ClearTheme o remove. Temas constituem a camada de estilo mais baixa dentro de cada escopo de declaração, inclusive em escopos sem folhas de estilo locais. Estilos locais e valores de Setter mantêm prioridade. Candidatos de estilo inválidos não publicam uma rodada parcial de estilos.

Os métodos nativos Animate/StopAnimation/GetPresentation e os de script AnimateX/StopXAnimation/GetPresentedX oferecem suporte a Width, Height, Padding, Gap, Opacity e Background. Extremos de comprimento devem compartilhar uma unidade não auto. AnimationOptions fornece Duration, Delay, MaxStep, Easing e HoldEnd. O tempo começa na próxima amostra; widgets desanexados pausam. A conclusão revela a base atual, a menos que HoldEnd esteja definido. GetX continua retornando a propriedade base.

Context.SetLocalization anexa um contexto i18n do Core. GetLocalizationSnapshot retorna a visualização imutável capturada uma vez no início do frame da GUI. Alterações de idioma/provedor tornam-se visíveis no próximo frame. Descrições de texto e argumentos tipados do Core são preservados; o Gui não analisa sintaxe ICU nem trata strings como chaves de localização.

## Factories e recursos

Importe um recurso ML antes de carregar sua factory:

```cpp
import "page.vswml";
using namespace VS::Gui;

void main()
{
	auto factory = VS::Gui::LoadFactory<VS::Gui::Widget>("page.vswml");
	VS::Gui::Widget page = factory.Create();
}
```

LoadFactory valida o tipo raiz solicitado antes da construção. Uma página não possui contexto, possui um contexto externo automático ou exige um contexto fornecido. Esses modos não podem ser combinados. Componentes usam a si mesmos como contexto. Contextos fornecidos são atualmente encaixotados (boxed) por seu tipo estático exato; faça upcast para o tipo declarado antes de passar um objeto derivado.

Um host pode declarar contextos de negócio obrigatórios e codecs de valor em FGuiCompilationConfiguration. Analisadores literais/de estilo são funções VS comuns visíveis de string para o tipo de valor declarado; o perfil imutável participa da identidade de compilação.

Referências do sistema de arquivos são relativas ao módulo ML/CSS/VS declarante. Identidades opacas de recursos do Core retêm provider/module/group/path e usam ReadResource. Elas nunca são normalizadas como caminhos do sistema de arquivos. Entradas ausentes participam do registro de dependências do Core.

`BakeGuiApplication` produz uma imagem interna de aplicativo do Core, preservando os metadados da GUI. Consumidores nativos de imagem usam `ReadPackage`, `RegisterGuiArtifactBindings` e `LoadPackage` da Session com essa imagem. O comando `gui-compile` utiliza adicionalmente o serviço Application para envolvê-la em um contêiner ZIP `.vsapp` padrão; carregue esse contêiner via `FApplication` ou `LoadApplication` da Session. A compilação e o carregamento de contêineres exigem suporte a Application. A verificação e a visualização de código-fonte continuam disponíveis sem esse serviço de contêiner.

`CompileGuiSource`/`CompileGuiFile` usam o compilador completo sem executar inicializadores do usuário nem criar janelas/dispositivos. Para carregamento direto de imagem nativa, chame `RegisterGuiArtifactBindings` antes de `LoadPackage` da Session. O manifesto de recursos preserva a busca relativa ao chamador após a remoção de código-fonte/depuração; scripts e estilos compilados (baked) não precisam de arquivos-fonte, enquanto ativos externos ainda exigem seus provedores.

A API nativa anterior FMarkupProgram continua suportada com perfis nativos e IMarkupScriptContext opcional. Use o caminho do compilador para tipos de componentes VS exportados, builders gerados e Schema personalizado de propriedades/eventos.

## Backends e entrada

Application aceita factories separadas de Platform, Graphics e Gui. Um host com janelas existentes usa Context diretamente. Uma origem de eventos possui uma bomba de eventos. MakeRegisteredServiceFactories pode criar essas factories a partir de provedores nativos correspondentes do Core; o provedor GUI retorna IBackendService.

O provedor RmlUi retém sua concessão de serviço pertencente ao Core enquanto existir um backend ou limpeza adiada. O host carregador é proprietário do Core. Recursos de backend nunca fecham o dispositivo ou alvo emprestado.

Visibility e HitTest são independentes. Hidden preserva o layout e oculta sua subárvore; Collapsed possui layout vazio. A entrada usa a mesma geometria confirmada e a mesma ordem que a renderização. O roteamento captura um instantâneo do caminho de ancestrais/ouvintes; ouvintes desconectados ou descartados são ignorados. Métodos de controle de eventos são válidos apenas durante o despacho; eventos retidos preservam instantâneos de entrada.

Coordenadas nativas usam unidades da GUI. SetWindowMetrics converte a entrada da janela por densidade/DisplayScale; o desenho usa DisplayScale. Atualize as métricas após alterações de tamanho em pixels ou escala de exibição. Não presuma que a densidade seja igual à escala da interface do usuário.

A validação em Windows/Linux não certifica a execução em macOS, Android, iOS ou navegador. Esses alvos exigem verificações próprias de runtime, renderização, fontes/entrada e implantação.

## CLI e tarefas do host

Use o Runtime correspondente em um projeto com `vs-gui` habilitado. Os comandos GUI disponíveis são `gui-check INPUT`, `gui-compile INPUT --output app.vsapp` e `gui-preview INPUT [--frames N] [--inspect] [-- SCRIPT_ARGS]`. Check/compile não executam inicializadores nem criam serviços de UI. Um limite de frames está disponível apenas para o laço de visualização ML gerado; entradas VS controlam seu próprio tempo de vida.

`--platform-backend`, `--graphics-backend` e `--gui-backend` precedem o comando/script e também se aplicam a aplicativos de script comuns. Opções explícitas de script sobrescrevem escolhas de invocação/ambiente. Uma opção vazia herda; `auto` pede à factory que selecione um provedor disponível; `none` desativa um serviço. Desativar plataforma, GUI ou gráficos enquanto a renderização estiver habilitada é um erro. Hosts nativos sem seleção padrão para um serviço mantêm sdl3/sdl3/rmlui como fallbacks convencionais. `--backend` mantém seu significado de VM/JIT.

Coloque as opções de backend da GUI antes das opções que carregam o ambiente de pacotes; a CLI rejeita uma seleção posterior de backend após esse ambiente ter sido preparado.

Hosts de incorporação usam `CreateCommandLineService`, retendo o Owner de registro até que os descritores emprestados não existam mais. SetEngineOptions/SetRuntimeServices fornecem entradas de invocação; RegisterBindings/ConfigureEngine preparam a execução comum e UseArtifact instala o manifesto de recursos compilado (baked). Evite armazenar um ambiente que possui esse registro de volta em seu próprio estado.

O módulo opcional VeroScriptGuiToolsModule apenas encaminha para a CLI do host e para os serviços tipados de tarefas GUI; ele nunca vincula outro Core. Sua consulta estática é veroscript_gui_tools_query. Uma CLI com comandos GUI embutidos já possui esse registro.

O Schema distingue delegados diretos de definições roteadas nativas, fases e ações padrão. Style não concede suporte a animação: os seis mapeamentos nativos de apresentação carregam identidades de interpolação, enquanto propriedades personalizadas não possuem interpolação implícita nem mapeamento de apresentação.

Escolhas de backend também devem preceder opções que carregam o ambiente de pacotes. O host as passa para a seleção de provedores de pacotes antes de publicar o ambiente. Check/preview aceitam entradas `.vsapp` de GUI compiladas (baked) além de código-fonte. Um adaptador que encontre HasHostRegistration reutiliza o registro de comandos do host.

Exemplo compartilhado de código-fonte: [main.vs](../../../../Examples/Framework/main.vs), [page.vswml](../../../../Examples/Framework/page.vswml), [page.vswcss](../../../../Examples/Framework/page.vswcss).

## Texto, fontes, imagens e desenho

Texto e fontes usam FreeType 2.13.3 e HarfBuzz 10.4.0. A fonte regular latina Lato embutida e não modificada está disponível como `Vero Sans`; sistemas de escrita adicionais exigem fontes e faces de fallback fornecidas pelo aplicativo. `Context.LoadFont(source, family)` carrega uma face antes de atualizar a árvore; a sobrecarga de seis argumentos adiciona peso, itálico, fallback e índice de face na coleção. Os bytes da fonte permanecem retidos até que o último contexto RmlUi seja encerrado.

`Text` é UTF-8 literal, nunca interpretado como RML. Use `Text="..."` ou uma vinculação de atributo de string; texto bruto no corpo do ML e marcação mista em linha continuam sem suporte. Família/tamanho/peso/estilo da fonte, cor/alinhamento do texto, espaços em branco, reticências, altura da linha, espaçamento entre letras, direção e idioma são herdados do pai, salvo se configurados localmente. `Direction` define a direção base do parágrafo: auto/ltr/rtl. Auto resolve o primeiro caractere forte de cada parágrafo, com LTR como fallback; `Language` seleciona apenas a modelagem (shaping) sensível ao idioma. O backend RmlUi resolve trechos bidirecionais Unicode antes da modelagem e reordena cada linha exibida. O texto armazenado permanece em sua ordem lógica UTF-8 original; o alinhamento left/right mantém seu significado físico.

<a id="image-resources"></a>

`Image` carrega uma imagem de conteúdo. `BackgroundImage` aceita `url(...)` e gradientes lineares/radiais/cônicos, incluindo gradientes repetitivos. Imagens relativas são resolvidas a partir de sua origem VS/ML/CSS, inclusive em getters de atributos adiados. Hosts nativos configuram `FResourceReader` e opcionalmente `FImageDecoder`; pixels decodificados usam sRGB RGBA8 com alfa reto (straight-alpha). Os formatos suportados dependem do [serviço Image](../../../../../../VeroScriptImage/Resources/Docs/User/pt-BR/index.md) selecionado; consulte [Stb](../../../../../../Backend/VeroScriptStb/Resources/Docs/User/pt-BR/index.md) para `image/stb`. SVG e imagens animadas exigem um decodificador/reprodutor adequado no host.

Conteúdo embutido de imagem e texto precede widgets filhos no layout padrão, na ordem imagem/texto/filhos; alterar propriedades ou reconstruir a árvore preserva essa ordem.

Os getters de Image, BackgroundImage e MaskImage retornam identidades/URLs resolvidas tanto para valores literais quanto para valores vinculados, de modo que encaminhá-los para outro módulo preserva a origem do recurso.

<a id="compositor-properties"></a>

`CornerRadius`, `ClipContent`, `Transform`, `Filter`, `BackdropFilter`, `MaskImage` e `BoxShadow` usam o mesmo caminho de propriedade/vinculação/estilo. O backend selecionado determina as operações de composição suportadas e os limites de recursos; consulte [Composição e recursos do RmlUi](../../../../../../Backend/VeroScriptRmlUi/Resources/Docs/User/pt-BR/index.md#composition-resources) para o provedor RmlUi.

Sobrescreva `OnPaint(PaintContext canvas)` para desenho local ao conteúdo após o plano de fundo do elemento e antes de seus filhos. FillRect, DrawLine, DrawImage, PushClip/PopClip e GetWidth/GetHeight estão disponíveis em VS; o nativo FPaintContext aceita adicionalmente malhas indexadas e transformações. Recortes (clips) usam coordenadas fixas de conteúdo; transformações de canvas afetam a geometria subsequente. O canvas expira ao retornar do callback e não pode ser retido nem usado para modificar propriedades/árvore da GUI. Recortes balanceados são obrigatórios. Malhas GPU gravadas são reutilizadas quando os comandos permanecem inalterados.

Para ativos portáteis, use FGuiAssetOptions com BakeGuiApplication ou repita `gui-compile main.vs --output app.vsapp --asset image.png --asset font.ttf`. Caminhos listados são resolvidos a partir do diretório de trabalho do comando; referências dentro de VS/ML/CSS permanecem relativas ao módulo. Ativos dinâmicos não listados ainda precisam de seu provedor no host. A instalação do SDK inclui avisos legais de FreeType, HarfBuzz, SheenBidi/Unicode, stb e Lato.

```cpp
@GuiWidget
export class CanvasView : public VS::Gui::Widget
{
protected:
	void OnPaint(VS::Gui::PaintContext canvas) override
	{
		canvas.FillRect(8, 8, 80, 24, VS::Gui::Color(0, 0.4, 1, 1));
		canvas.DrawLine(8, 40, 88, 40, 2, VS::Gui::Color(1, 1, 1, 1));
	}
};
// Getters de atributo de string podem chamar std::i18n usando o instantâneo de localização do frame.
VS::Gui::Widget title = VS::Gui::Widget::Create().Text("Hello, VeroScript!").FontSize(24);
```

```xml
<Widget>
    <style>
        .title { font-size: 24px; color: #ffffff; }
        .surface { border-radius: 12px; clip-content: true;
                   background-image: linear-gradient(90deg, #173b70, #438bd0); }
    </style>
    <Widget class="title" Text="Hello, VeroScript!" />
    <Widget class="surface" Width="240px" Height="80px" />
    <Widget Image="assets/logo.png" />
</Widget>
```

<a id="native-resource-services"></a>

VeroScriptImage e VeroScriptFont definem interfaces comuns de recursos. VeroScriptStb fornece `image/stb`; VeroScriptFontBackend fornece `font/font-backend` e o serviço separado `text-layout/font-backend`. Hosts GUI nativos injetam imagens e fontes por meio de `FBackendOptions.Images` / `Fonts` / `TextLayouts`. Use um conjunto de host e SDK que suporte os contratos selecionados de Font e text-layout; instale os pacotes de serviço/backend necessários com seus avisos legais.

`ApplicationOptions.FontBackend` e `TextLayoutBackend` selecionam os serviços de forma independente. Valores vazios herdam escolhas do host/CLI (`--font-backend`, `--text-layout-backend`); `auto` delega a seleção de provedor e `none` desativa esse serviço opcional. Hosts nativos sem seleção padrão para um serviço usam `font-backend` como fallback convencional. Hosts nativos fornecem `FApplicationFactories.Font`/`TextLayout` ou instâncias `Fonts`/`TextLayouts`. Selecione provedores compatíveis com a compilação instalada do Gui. Os contratos de serviço Font e `text-layout` neste código-fonte são `0.1.2` e `0.1.0`, respectivamente. Mantenha os serviços de fonte/layout ativos enquanto seus contextos existirem e feche todos os contextos antes de substituir a configuração compartilhada. Passe o serviço de layout selecionado como primeiro argumento para `FTextLayout::Create`.

## Controles básicos

ProgressBar, Slider e ScrollBar restringem GetActualValue aos limites configurados mais recentes antes de calcular GetNormalizedValue. Isso também cobre alterações de intervalo que ainda não foram sincronizadas; intervalos inválidos ainda fazem a sincronização falhar.

A biblioteca embutida `VS::Gui` inclui Text, Image, Border, Spacer, Separator, Stack, Overlay, Button, CheckBox, ToggleSwitch, ProgressBar, Slider, ScrollBar, ScrollView, TextBox e TextArea. Cada um permanece sendo um Widget com filhos externos. Stack usa Layout=Vertical/Horizontal; Overlay sobrepõe seus filhos. Border adiciona BorderWidth e BorderColor. TextBox/TextArea usam Value para texto editável; Text herdado permanece como conteúdo de exibição opcional.

Use os mesmos builders gerados, atributos, eventos e ML/CSS de widgets personalizados. Button expõe Clicked e Click; CheckBox/ToggleSwitch expõem Checked, CheckedChanged e Toggle. Controles numéricos expõem Value, Minimum, Maximum, Step, PageSize e Vertical. Step=0 é contínuo. Intervalos inválidos ou não finitos fazem a sincronização falhar. Valores não vinculados são normalizados dentro do intervalo; origens vinculadas permanecem intactas e GetActualValue retorna o valor normalizado renderizado. ProgressBar é somente leitura. Slider/ScrollBar relatam ValueChanged apenas para entrada do usuário.

A entrada do usuário atualiza uma propriedade não vinculada e emite seu evento tipado. Uma propriedade vinculada mantém seu Getter e emite o candidato pelo mesmo evento; o código do aplicativo atualiza seu modelo se aceitar esse candidato. Setters programáticos e atualizações comuns de vinculação não emitem eventos de alteração do usuário. Propriedades Attribute declaradas com @GuiProperty expõem IsXBound(). Eventos herdados de ToggleSwitch e TextArea mantêm suas assinaturas de sender CheckBox/TextBox. Callbacks devem reter outros widgets fracamente quando necessário para evitar ciclos de propriedade.

A ativação por mouse/toque exige uma liberação correspondente dentro do controle. Gestos capturados são cancelados em caso de redefinição, remoção, ocultação ou desativação. Botões suportam Espaço/Enter; Tab/Shift+Tab seguem a ordem elegível da árvore. Controles de intervalo suportam setas, Home/End e PageUp/PageDown. PreventDefault roteado suprime a ação padrão correspondente do controle. Estilos suportam :checked e :read-only além de hover/active/focus/disabled.

ScrollView suporta roda do mouse, deslocamento por toque e rolagem por teclado. ScrollX/ScrollY são deslocamentos lógicos solicitados; GetActualScrollX/Y e GetScrollWidth/Height leem a última geometria concluída. ScrollTo substitui vinculações locais explicitamente. Recorte, hit-testing e renderização usam a mesma geometria rolada. ScrollBar pode ser conectada via ValueChanged; a composição automática de barras de rolagem não é imposta.

A edição de texto usa o editor de texto real do backend, com seleção, navegação/edição por clusters de grafemas estendidos Unicode 17.0.0 UAX #29 (alinhada ao SheenBidi 3.0.0), deslocamentos lógicos de ponto de código UTF-8 em `Select(start,end)`, área de transferência, desfazer/refazer limitado (128 instantâneos, 8 MiB por histórico), edição em linha única/múltiplas linhas, modo somente leitura, placeholder e pré-edição/confirmação IME. TextChanged relata o texto confirmado; Submitted é enviado ao pressionar Enter em TextBox. Select(start,end) usa fim exclusivo e deslocamentos lógicos de ponto de código, mesmo quando uma seleção abrange vários intervalos visuais. Navegação por setas, hit-testing de ponteiro e posicionamento do cursor IME usam as mesmas linhas visuais dispostas; Backspace/Delete mantêm a ordem lógica de exclusão. Desfazer, mudanças de foco e reconstrução preservam o ponto final ativo da seleção e a afinidade visual do cursor. Cada valor de texto é limitado a 1 MiB em UTF-8. Application fornece seus serviços de janela/área de transferência; hosts de Context incorporado instalam FTextInputServices. Falhas na área de transferência são relatadas e a edição é revertida. IME físico, acessibilidade e plataformas-alvo adicionais exigem validação ou implementação separada.

Outros backends devem declarar capacidades de rolagem/edição de texto e implementar os contratos correspondentes antes de aceitar esses controles.

Exemplos executáveis: [ML/CSS](../../../../Examples/Controls/main.vs), [página](../../../../Examples/Controls/page.vswml), [estilos](../../../../Examples/Controls/page.vswcss), [construção em código](../../../../Examples/Controls/code.vs).

Checked, Value, limites/passo de intervalo, ReadOnly e deslocamentos de rolagem são propriedades de dados/configuração definidas em código ou ML. Estilos configuram aparência e orientação; seletores de estado apenas leem o estado do controle. TextBox remove quebras de linha/tabulações de valores não vinculados de linha única; GetActualValue lê o texto normalizado sem substituir uma origem vinculada.

Os extremos do intervalo permanecem alcançáveis quando Step não divide o intervalo exatamente. Arrastos por toque em Slider/ScrollBar têm precedência sobre a rolagem de ancestrais. Select usa índices de pontos de código UTF-8 confirmados; uma seleção sem foco é preservada até o foco, e uma seleção válida cancela a pré-edição. Substituir o texto ou alterar o tipo de editor limpa o histórico de desfazer/refazer mesmo durante uma reconstrução da árvore. A biblioteca completa de controles adiciona custo de compilação de código-fonte; use a compilação (baking) via gui-compile para evitar compilação de código-fonte na inicialização do aplicativo.

ScrollWidth/Height descrevem as extensões de conteúdo sem preenchimento (padding), portanto subtrair a janela de visualização de conteúdo fornece o intervalo real de rolagem do backend. Para UI de script incorporada, entre na sessão uma vez por frame e chame Context.Update ou Application.Tick/Run a partir dessa entrada de script. FScriptServices.Invoke é um fallback para callbacks individuais acionados pelo host e incorre em custo adicional de entrada na sessão. O caminho de Context somente nativo é independente dessa ponte de script.

```cpp
// Atribua gui durante a inicialização do aplicativo.
VS::Gui::Context gui = nullptr;
void UpdateGui(double elapsedSeconds)
{
	gui.Update(elapsedSeconds);
}
```

```cpp
auto result = session.CallFunction("UpdateGui", {elapsedSeconds});
```

Para entradas independentes de `VeroScriptSession::CallFunction`, habilite o estado persistente da sessão com `session.SetHotReloadEnabled(true)` antes da inicialização. Caso contrário, o C++ Runtime fornece a cada entrada globais de módulo novos. Executar Application.Run/Tick a partir de uma única entrada de script já compartilha o estado dessa entrada.

Quando um deslocamento de rolagem solicitado excede o intervalo de conteúdo atual, a entrada por roda do mouse, teclado e toque começa a partir do deslocamento limitado; múltiplos eventos antes do próximo layout ainda se acumulam. Remover o dispositivo de mouse ou toque que possui um arrasto de seleção de texto encerra esse arrasto sem cancelar o pressionamento ativo de outro dispositivo. A entrada da roda do mouse passa para um ancestral rolável quando o contêiner interno não pode se mover; um delta zero não emite alteração. A limpeza por remoção de dispositivo ainda libera a captura se o serviço de entrada de texto do host retornar erro ou lançar exceção, relatando essa falha.

## Layout, seleção, entrada numérica e controles flutuantes

`Grid` dispõe filhos em colunas de largura igual (`Columns`, int64, 1–4096), na ordem de declaração. `Gap` separa linhas e colunas. A largura do filho é determinada pela grade; a altura da linha segue o filho mais alto. Filhos com estado Collapsed não ocupam células. `Wrap` usa fluxo horizontal por padrão e quebra na largura do conteúdo; use Layout=Vertical com Height restrito para fluxo vertical. Esses contêineres reutilizam padding, propriedade de filhos e estilos de Widget. Além de colunas de largura igual (`Columns`), `Grid` oferece suporte na versão 0.6.1 a trilhas responsivas e extensões (`FGridTrack`, `FGridBreakpoint`, `column-tracks`/`row-tracks`, `breakpoints`, `ColumnSpan`/`RowSpan`).

`Splitter` aceita até dois filhos comuns. `Value` é a fração do primeiro painel na extensão disponível após subtrair `DividerSize` (padrão 6). Minimum/Maximum restringem essa fração em [0,1]; Step tem padrão 0.01. Vertical=false divide esquerda/direita; true divide topo/base. O eixo de divisão sobrescreve os tamanhos dos painéis e o eixo transversal preenche a janela de visualização de conteúdo. Arrastar o divisor por ponteiro/toque e controles de teclado de intervalo emitem ValueChanged(Splitter,double). ReadOnly impede alterações pelo usuário. Filhos flutuantes adicionais não contam como painéis.

`RadioGroup.SelectedKey` gerencia a seleção. Cada RadioButton descendente exige um `Key` não vazio, único dentro de seu RadioGroup mais próximo; grupos aninhados são independentes. Um SelectedKey vazio ou sem correspondência não seleciona nada. RadioButton expõe IsChecked(), Select(), Focus() e Selected(RadioButton); o grupo emite SelectionChanged(RadioGroup,string). Espaço/Enter e ativação por ponteiro selecionam uma opção; as setas movem o foco e a seleção entre opções elegíveis, dando a volta nas extremidades. Configuração programática não emite evento de usuário. Um SelectedKey vinculado permanece vinculado e recebe eventos candidatos.

`NumberBox` expõe Value/Minimum/Maximum/Step em double (padrões 0/0/100/1), ReadOnly, Placeholder, Focus(), Select(), GetActualValue(), ValueChanged(NumberBox,double) e Submitted(NumberBox,double). A edição preserva rascunhos incompletos. Enter ou mudança de foco confirma um número decimal/exponencial finito, aplica os limites e o Step; um rascunho inválido restaura o último valor aceito. Cima/Baixo altera o valor em Step (ou 1 quando Step=0); Escape descarta o rascunho. A análise e a exibição canônica usam ponto decimal independente de locale. Formate rótulos de exibição localizados separadamente por meio dos serviços de formatação existentes do Core. `PasswordBox` herda de TextBox, preservando Value, seleção, IME e os tipos de sender TextChanged/Submitted, enquanto o backend mascara os caracteres exibidos. GetValue/GetActualValue continuam retornando o texto real.

`Popup` é um filho flutuante não modal ancorado abaixo de seu pai lógico. Ele preserva propriedade lógica, vinculações e roteamento de eventos, mas seu elemento de backend é portado para a camada do documento, acima do conteúdo comum e fora do recorte de ancestrais. OffsetX/OffsetY ajustam a posição; o espaço disponível na viewport a restringe e pode posicioná-lo acima da âncora. Width/Height, padding, border, background e filhos usam estilos normais. Open tem padrão false. Escape fecha o popup elegível no topo; DismissOnOutside tem padrão true e consome o pressionamento de ponteiro que o dispensa. OpenChanged(Popup,bool) relata o fechamento pelo usuário; um Open vinculado mantém sua origem. O foco é explícito; o fechamento restaura o widget elegível anteriormente focado quando o foco estava dentro desse popup. Escape cancela primeiro uma composição IME ativa. Entrada modal e confinamento de foco são habilitados por Modal=true; Dialog fornece esse padrão.

`ToolTip` reutiliza o posicionamento de Popup, permanece não interativo e acompanha o hover sobre seu pai após Delay (padrão 0,5 segundo). AutoOpen tem padrão true; defina-o como false para controlar o Open herdado explicitamente. Sair do pai ou redefinir o estado do mouse oculta uma dica automática. Descendentes de Tooltip também são excluídos de entrada/foco. IsActuallyOpen() lê o estado mais recente do framework. Visibilidade, hit-testing e estado flutuante são combinados de forma consistente.

Os mesmos schemas @GuiWidget/@GuiProperty/@GuiEvent geram builders e suporte ML/CSS. Columns, DividerSize, Vertical, OffsetX/OffsetY e Delay são propriedades de estilo; valores, chaves, Open e política de vinculação são configurados em código/ML. Backends que implementam esses controles declaram `bExtendedControls=true`.

Exemplos: [entrada](../../../../Examples/AdditionalControls/main.vs), [ML](../../../../Examples/AdditionalControls/page.vswml), [CSS](../../../../Examples/AdditionalControls/page.vswcss).

Conteúdo literal de Image/Text participa como células antes dos filhos autorais. Splitter tem altura padrão de 120 unidades.

O divisor é restringido à extensão de divisão disponível quando o contêiner é menor que DividerSize. Callbacks de RadioGroup observam a seleção atualizada completa; um callback pode selecionar outra opção sem um evento Selected obsoleto da solicitação original. NumberBox também confirma seu rascunho quando o foco da janela ou o estado de entrada é perdido. Uma confirmação com falha preserva seu erro original mesmo se a limpeza de entrada do host também falhar; a limpeza é tentada novamente em um Update posterior assim que o host se recupera. A entrada numérica aceita no máximo um sinal inicial.

Ao substituir FTextInputServices, uma falha ao parar o serviço antigo preserva esse serviço e o foco lógico para nova tentativa. Mudanças de foco revalidam o contexto e o alvo após callbacks de confirmação numérica, já que esses callbacks podem fechar o contexto ou remover o alvo.

## Visibilidade de foco e erros de callback

Após o layout, Tab/Shift+Tab e Focus() usam a última geometria concluída para revelar o alvo nos ScrollViews ancestrais com o menor movimento necessário, de dentro para fora. Controles maiores que a viewport não oscilam entre as bordas. Conteúdo flutuante não rola seus ancestrais lógicos. Scrolled é emitido apenas quando um deslocamento precisa mudar; propriedades de rolagem vinculadas mantêm seu Getter e o aplicativo aceita deslocamentos candidatos por meio do evento. A geometria reflete a alteração no próximo Update. O foco por ponteiro não rola o contêiner, mantendo o controle pressionado estacionário sob o ponteiro.

Chamadas diretas a Activate/Focus e o despacho de entrada compartilham o tratamento de exceções de callback. Exceções padrão e outras exceções tornam-se erros gui.callback_exception em vez de escapar de uma interface que retorna erro. Valores já confirmados e efeitos colaterais do aplicativo não são revertidos; trate o erro antes de tentar novamente.

O framework retém as últimas coordenadas de janela de cada mouse e refaz o hit-test após o layout. Estilos de hover e ToolTips automáticos atualizam em um Update subsequente sem sintetizar eventos de entrada de ponteiro. Cancelamento, remoção de dispositivo, redefinição de entrada, perda de foco e fechamento descartam as posições correspondentes, evitando hover obsoleto quando controles se movem sob um mouse parado.

## Cursores de mouse e captura

`Cursor` é uma propriedade `VS::Gui::Cursor` herdada e habilitada para estilo. Builders de código e `SetCursor` aceitam um valor ou `std::attribute<VS::Gui::Cursor>`; ML aceita `Cursor="pointer"` e CSS aceita `cursor: pointer`. `ClearCursor()` expõe a origem herdada/de estilo. Um `Auto` explícito volta a selecionar o comportamento do controle.

Auto usa mão para botões, caixas de seleção, alternadores, botões de rádio, controles deslizantes e barras de rolagem; cursor de texto para entradas de texto/número/senha; e o cursor de redimensionamento apropriado apenas sobre o divisor de um Splitter. Conteúdo comum usa a seta. Controles desabilitados usam a seta, salvo se estilizados explicitamente, por exemplo `:disabled { cursor: not-allowed; }`. Conteúdo filho usa seu ancestral interativo; conteúdo portado não herda o cursor automático de sua âncora.

Valores: Auto, Default, Text, Wait, Crosshair, Progress, ResizeNWSE, ResizeNESW, ResizeEW, ResizeNS, Move, NotAllowed, Pointer, None. Marks CSS são auto, default, text, wait, crosshair, progress, nwse-resize, nesw-resize, ew-resize, ns-resize, move, not-allowed, pointer, none. None oculta o cursor. O gráfico do Showcase demonstra uma sobrescrita com crosshair.

Application conecta o cursor e a captura de mouse por meio das capacidades anunciadas pela Platform. Hosts incorporados podem fornecer `FContext::SetPointerServices(FPointerServices, Error)`; os callbacks executam na thread proprietária e não devem modificar o estado da GUI. Sem esses serviços opcionais, o layout e o roteamento interno de ponteiro continuam funcionando. Alterações de cursor são armazenadas em cache e começam somente após entrada de mouse; entrada por toque nunca solicita captura de mouse.

O arrasto com mouse retém seu cursor e a captura de janela fora da área cliente. Liberação, cancelamento, remoção de dispositivo, redefinição de foco/ciclo de vida e fechamento liberam o estado apropriado. Atualizações de layout/estilo também atualizam um cursor estacionário. `MouseEntered`/`MouseLeft` da Platform são notificações no nível da janela, expostas como eventos raiz `mouse-entered`/`mouse-left`; sair limpa o estado de hover e ToolTip sem cancelar um arrasto ou foco de teclado. Hosts externos encaminham essas notificações bem como eventos comuns de ponteiro.

Erros e exceções de serviço são retornados pela API normal de erros. Falhas na aquisição de captura revertem a captura lógica. Atualizações de cursor com falha são tentadas novamente por Update; substituição de serviço e Close preservam limpezas inacabadas para nova tentativa. Desanexar restaura um cursor padrão visível e libera a captura pertencente a este contexto.

A sincronização de captura executa antes da avaliação do cursor, de modo que um erro de cursor não possa impedir a liberação da captura nativa do mouse. Um host que fornece apenas SetMouseCapture não avalia Cursor para esse serviço. Operações públicas de ponteiro mantêm o contexto vivo durante callbacks do host, inclusive quando o host descarta sua última referência.

Se a janela nativa já tiver sido fechada, Application trata a desativação de entrada, a liberação de captura e a restauração do cursor padrão visível como limpeza concluída. Solicitações para ativar entrada ou aplicar outro cursor continuam falhando.

Application.Run trata WaitMilliseconds como o intervalo máximo de frame ocioso (16 ms por padrão), subtraindo o tempo anterior de atualização e renderização antes de aguardar; eventos pendentes ainda o acordam antes. Tick não adiciona espera e é agendado pelo host. Propriedades nativas não configuradas ignoram sondagem de script; atributos configurados mantêm sua semântica normal de sincronização. Valores diretos e Clear desconectam a vinculação correspondente.

`Run(beforeUpdate)` e `Tick(beforeUpdate)` invocam o callback antes da sincronização da GUI, normalmente após a entrega de entrada. Quando a raiz ainda não possui layout, uma atualização inicial antes da entrega de entrada também o invoca; o callback pode, portanto, ser executado duas vezes durante o primeiro passo. Use a sobrecarga de Run para atualizações de animação/modelo com o orçamento existente de espera de eventos; Tick permanece como um passo único sem cadência. Exceções propagam normalmente e a atualização da visualização raiz continua executando durante a limpeza.

Getters vinculados, incluindo leitores opcionais que não retornam valor, são avaliados em cada rodada de sincronização necessária. Setters diretos e Clear substituem ou removem a vinculação local. Notificações de alteração confirmam apenas após um hook bem-sucedido; hooks com falha podem ser tentados novamente em uma atualização posterior. Valores de propriedades personalizadas mantêm o comportamento normal de cópia da linguagem.

A GUI herda a configuração de execução do host. Use `--backend=vm` ou `--jit-backend="/path/to/Jit" --backend=jit`, colocando essas opções antes de `gui-preview`. Hosts C++ definem FEngineConfig.ExecutionBackend e JitBackendFactory (de LoadJitBackend). Execução Mixed sem factory JIT, depuração, inicialização retida e limpeza limitada usam a VM. Funções comuns em uma sessão persistente podem usar o backend JIT selecionado. Verifique o valor de retorno de `VeroScriptSession::ApplyConfig` e propague o motivo de rejeição antes de carregar código-fonte.

Os pacotes de lançamento são `vs-gui` e `vs-rmlui`. Selecione um conjunto compatível de pacotes para o seu alvo usando seus manifestos de lançamento. Gui fixa Platform/Graphics/Image/Font; RmlUi fixa Gui. Backends continuam selecionáveis. Consumidores nativos usam `find_package(VeroScriptGui)`; consumidores de script adicionam `COMPONENTS Bindings` e os prefixos correspondentes de Core/C++ Runtime. A entrada de compatibilidade `VeroScriptGuiFramework` continua disponível.

## Contratos de script e host

Tipos fechados de valores de propriedades e eventos preservam os argumentos de template de tipo e escalares do Core, incluindo bool, inteiros de largura fixa e enums. O código-fonte gerado retém o tipo inteiro e o intervalo exatos, decodifica tipos aninhados em contêineres embutidos, referências e assinaturas de função e preserva a ordem nativa das dimensões de arrays. GuiWidget exige uma classe fechada e não estática no escopo de namespace; declarações locais e aninhadas de widgets são rejeitadas. GuiMethod e hooks de alteração de propriedades também devem ser métodos de instância sem template; parâmetros de template de tipo ou de valor não são aceitos.

CompileGuiSource/File preservam FCompileOptions.ConstantEvaluationLimits e usam a avaliação constexpr do Core. Atributos dinâmicos continuam sendo amostrados pelas rodadas normais de sincronização da GUI.

Context.Post mantém callbacks postados e suas capturas vivos até a execução ou descarte. Objetos capturados podem permanecer vivos até que a limpeza adiada seja executada. Context.SetFocus entrega notificações de controle de forma síncrona.

TextArea retém CR, LF, CRLF, NEL (U+0085), separador de linha (U+2028) e separador de parágrafo (U+2029) lógicos; cada terminador cria uma quebra rígida exibida, e CRLF é consumido em conjunto por Backspace/Delete. Seleções por ponto de código e texto na área de transferência ainda contam e preservam a sequência original. Controles de linha única removem esses separadores. Tabulações mantêm seu comportamento de filtragem existente; espaços em branco de placeholder são normalizados para exibição sem alterar o valor.

A afinidade do cursor distingue posições visuais inicial/final em fronteiras direcionais. A navegação horizontal move-se por clusters de grafemas estendidos Unicode 17.0.0 UAX #29, cruza quebras suaves de linha na direção base do parágrafo e entra pela borda visual correspondente, inclusive em linhas que contenham apenas um trecho na direção oposta. Essa política não promete comportamento idêntico ao de todos os editores do sistema. Cursores internos exatos em ligaduras permanecem como capacidade separada.

Callbacks do serviço de entrada de texto do host podem consultar o estado da GUI. Mutações em Context e widgets montados, substituição de serviço e Close são rejeitados até que o callback retorne.

Recompile GuiScript e provedores nativos com os SDKs Core e C++ Runtime correspondentes após alterações na ABI pública do Core ou no layout de bytecode. Strings de versão de produto coincidentes por si só não garantem compatibilidade binária; bytecode empacotado deve ser regenerado para o layout correspondente.

O importador sob demanda da CLI inspeciona interfaces de macros de arquivos `.vslib` locais pequenos antes de adicionar o framework GUI. Declarações comuns de biblioteca e macros não GUI não exigem outra importação do framework; macros GUI e importações opacas mantêm o caminho conservador. Isso evita repetir uma declaração empacotada da biblioteca padrão.

## Vinculações por notificação e lotes

`Observable<T>.Get()/Set()` armazena dados observáveis. `Set` notifica apenas quando `==` detecta um valor alterado; chame o `Notify()` herdado após alterar o conteúdo de um objeto mutável. `ChangeSignal.Notify()` também representa entradas mantidas por outro serviço. Use `AsBinding()` para um observável, ou `Binding<T>(getter, inputs)` para um cálculo com um array explícito de sinais. Sinais não rastreiam automaticamente campos arbitrários de script. Chamadas repetidas a AsBinding reutilizam uma vinculação ativa por meio de um cache fraco, sem reter um ciclo origem/vinculação.

Getters de notificação devem ser somente leitura e listar cada entrada mutável. Os resultados são armazenados em cache pelas revisões de entrada, incluindo resultados opcionais vazios, e uma instância compartilhada de Binding calcula uma única vez para seus consumidores. `Binding<T>::FromAttribute(attribute, inputs)` opta explicitamente por incluir um atributo existente nesse contrato de notificação; dependências desconhecidas, tempo e expiração de proprietário fraco ainda precisam de sinais adequados. Vinculações diretas `std::attribute<T>` mantêm seu comportamento existente de sondagem e fallback.

Notificações repetidas são agrupadas em uma fila nativa de origens sujas; cada widget afetado é acordado uma vez por publicação. `BindingUpdates.Batch(work)` suporta aninhamento e adia o trabalho da GUI para a próxima atualização segura; os dados em si mudam imediatamente. Ele não reverte atribuições quando work lança exceção. Context.Update, Application.Tick e Application.Run não podem ser executados dentro de um lote. A construção de widgets mantém a ordem normal de inicialização e ciclo de vida filho/pai.

A fila é publicada depois que todos os serviços de frame capturaram seu instantâneo. A sincronização existente de widgets lê os atributos afetados; valores calculados inalterados não emitem hooks de alteração nem invalidam propriedades nativas. Entradas de instantâneo de frame precisam de sinais emitidos após a captura; dados de frame não observáveis devem usar atributos dinâmicos comuns. Atualizações programáticas não emitem eventos de entrada do usuário. SetX/ClearX desconectam a assinatura anterior e IsXBound mantém sua semântica de atributo. O descarte ou a liberação final desconecta assinaturas; desmontar preserva a configuração. Getters com falha preservam o último valor confirmado e usam o caminho existente de nova tentativa do ciclo de vida. FromAttribute captura a configuração do atributo fornecido; substituir o atributo original depois não substitui essa vinculação. FromAttribute mantém sondagem de fallback para que atributos padrão e estilos nativos possam mudar de forma independente; o resultado de seu getter fornecido ainda é armazenado em cache pelas revisões de notificação.

Os mesmos setters estão disponíveis em VS, builders gerados e código VS dentro de `.vswml`. Expressões `bind:` existentes mantêm sua semântica de sondagem; `.vswcss` continua sendo uma camada de estilo. Notificações e descargas pertencem à thread proprietária da GUI.

```cpp
auto amount = VS::Gui::Observable<double>(0.25);
VS::Gui::ProgressBar bar = VS::Gui::ProgressBar::Create().Value(amount.AsBinding());

// Setters precisam de captura de valor mutável; getters somente leitura não.
VS::Gui::BindingUpdates::Batch([amount]() mutable -> void
{
	amount.Set(0.4);
	amount.Set(0.6);
});
// O próximo Context.Update/Application.Tick confirma 0.6 uma única vez.

array<VS::Gui::ChangeSignal> inputs = {amount};
VS::Gui::Binding<string> caption = VS::Gui::Binding<string>([amount]() -> string
{
	return to_string(amount.Get());
}, inputs);
VS::Gui::Text label = VS::Gui::Text::Create().Text(caption);
```

## Coleções, navegação e diálogos

`ListView` aceita `ListItem`; `TreeView` aceita `TreeItem` aninhados. Ambos oferecem seleção única por meio da string `SelectedKey`, `GetActualSelectedKey()`, `FindItem(key)`, `Select(key)`, `Activate(key)` e dos eventos tipados `SelectionChanged` / `ItemActivated`. A chave `Key` do item recorre a `Id` e depois ao seu ordinal como fallback; use chaves estáveis explícitas para dados variáveis. Modelos vazios ou sem correspondência não selecionam nada. `Select` solicita uma seleção por chave; `Activate` exige adicionalmente um item interativo. Liberação de ponteiro ou Enter/Espaço ativam; setas e Home/End navegam. Em Tree, Esquerda/Direita recolhem/expandem ou entram/saem de um ramo. `Expanded` suporta atributos, `IsActuallyExpanded()` lê o candidato atual e `ExpandedChanged(TreeItem,bool)` relata solicitações. Recolher preserva instâncias filhas e suas próprias propriedades Visibility.

`TableView` usa `TableColumn` e `TableRow`. Uma coluna possui `Key`, `ColumnWidth` (pixels positivos) e `Sortable`; uma linha possui uma célula widget comum por coluna e uma chave estável. O código pode usar `SetColumns(array<TableColumn>)`, `SetRows(array<array<string>>)`, `GetCellText` / `SetCellText` e `SortBy(columnKey,ascending)`. A ordenação é estável, em ordem ordinal de texto UTF-8, preservando identidades/seleção de linhas; ela não infere regras numéricas nem de colação por locale. `AutoSort` tem padrão true para cliques em cabeçalhos. Os eventos incluem `ColumnClicked`, `Sorted`, `SelectionChanged` e `ItemActivated`. Trata-se de uma tabela de widgets de seleção única, com virtualização opcional de fonte de dados e sem edição em estilo planilha. Chamadas em lote `SetChildren` / `SetRows` evitam reconstruir o índice após cada inserção individual.

`ComboBox` aceita filhos `ListItem` e fornece `SelectedKey`, `Open`, `Placeholder`, `DropDownHeight`, `Select`, `SetItems`, `GetList`, `RequestOpen` e eventos de seleção/abertura. Ele gerencia seu próprio Text de exibição, usando o Text do item selecionado ou o Placeholder. `TabView` aceita páginas `TabItem` com Key/Title. Uma seleção inicial não vinculada escolhe a primeira página habilitada; `Select` a altera e dispara `SelectionChanged(TabView,string)`. As páginas permanecem montadas; o conteúdo inativo é suprimido separadamente da Visibility autoral. Os cabeçalhos suportam Esquerda/Direita/Home/End.

`Menu` contém `MenuItem`, cujos filhos formam submenus. `Command` identifica uma ação; `Checkable` / `Checked` suportam ações marcáveis. `Invoked` relata o comando no item e no menu. Submenus usam portais abaixo/à direita, navegação por teclado e Escape; um único pressionamento de ponteiro externo fecha toda a cadeia ativa e é consumido. `Invoke`, `OpenMenu` e `CloseMenu` reutilizam o mesmo caminho de interação. Menus nativos do sistema operacional e registro de aceleradores são responsabilidades separadas do host.

`Popup` permanece não modal por padrão. `Placement` aceita `below`, `right` ou `center`; `MatchAnchorWidth` é opcional. `DismissOnEscape` pode desativar o fechamento por Escape. `GetDismissReason()` lê `escape`, `outside` ou uma string vazia para solicitações explícitas. `Dialog` tem padrão Modal=true, posicionamento centralizado e DismissOnOutside=false. Use `Show()` e `Close(result)` no laço existente do aplicativo; `Closed(Dialog,string)` relata uma solicitação/resultado de fechamento. Ele bloqueia o foco de ponteiro/teclado em segundo plano, confina a navegação por Tab e restaura o foco anterior elegível. Ele não inicia um laço de eventos aninhado. Candidatos vinculados de Open mantêm sua origem e são restaurados pela sincronização subsequente.

Todos os controles usam os builders, atributos, eventos e ML/CSS existentes. Builders usam `.OnClicked(handler)`; instâncias usam `.AddClicked(handler)` e os métodos AddXxx correspondentes. `SetChildren` em widgets compostos atua sobre o conteúdo autoral; `GetChildren` / consultas de pai mantêm a árvore real, e `GetContentChildren` retorna o contêiner de conteúdo autoral. Alterações estruturais são feitas fora de getters/hooks de atualização ou via Context.Post. Consulte o [exemplo completo](../../../../Examples/CompositeControls/main.vs), seu [ML](../../../../Examples/CompositeControls/page.vswml) e [CSS](../../../../Examples/CompositeControls/page.vswcss). Grid usa colunas de largura igual por padrão via `Columns` e suporta na versão 0.6.1 trilhas responsivas e extensões (`FGridTrack`, `FGridBreakpoint`, `column-tracks`/`row-tracks`, `breakpoints`, `ColumnSpan`/`RowSpan`); larguras independentes de tabela usam TableColumn.ColumnWidth.

`MenuItem.IsActuallyChecked()` lê o candidato de entrada atual; solicitações consecutivas o alternam até que a sincronização restaure um modelo Checked vinculado. Dialog Closed usa um instantâneo de resultado obtido antes dos callbacks OpenChanged, inclusive callbacks que reabram o diálogo.

Listas e tabelas orientadas a dados suportam virtualização automática de altura fixa: `ListView.SetVirtualItems(labels, rowHeight=28, overscan=2)` e `TableView.SetVirtualRows(rows, rowHeight=28, overscan=2)` criam/reciclam apenas as linhas da viewport. `SetVirtualItemText(index,text)` e `SetCellText(key,column,text)` atualizam os dados armazenados, inclusive em linhas fora da tela. `SetVirtualSource(keys,rowHeight,factory,overscan=2)` suporta linhas personalizadas com chave: a factory recebe `(string key, CollectionItem recycled)` e retorna a mesma linha ou uma substituição não anexada (TableView exige TableRow). Ela deve redefinir completamente o estado pertencente à chave antiga. `RefreshVirtualItems()` revincula linhas visíveis; `SetVirtualOrder(keys)` preserva todas as chaves para ordenação externa. Tabelas virtuais embutidas mantêm ordenação estável de texto; origens personalizadas tratam ColumnClicked e fornecem sua própria ordem.

`GetItemCount()` conta linhas lógicas; `GetItems()`, `GetRealizedItemCount()` e `FindItem()` descrevem linhas realizadas. A seleção sobrevive à reciclagem; use `ScrollToItem(key)` para revelar uma chave fora da tela. Linhas focadas, pressionadas ou capturadas permanecem realizadas até o fim da posse da entrada. A realização ocorre na fase segura adiada de Context.Update; alterações descobertas primeiro durante o layout são realizadas na próxima atualização. As linhas têm altura border-box fixa e recortam seu conteúdo; o padding personalizado de linha deve caber nessa extensão. Chaves são não vazias/únicas, overscan varia de 0..256 e a extensão total de linhas é limitada a 16.777.216 pixels lógicos. Substituição/ordenação da origem não pode ocorrer dentro de sua factory ou de um getter. Falhas na factory propagam-se e podem ser tentadas novamente em uma atualização posterior; linhas retornadas transferem a propriedade para a visualização. Filhos autorais existentes, SetItems e SetRows mantêm seu comportamento original de tempo de vida de widget. Linhas virtuais de altura variável e virtualização em `TreeView` (`SetVirtualTree`) também são suportadas.

Uma solicitação ScrollToItem feita antes do primeiro layout é corrigida quando a viewport real é conhecida; uma rolagem explícita posterior tem precedência.

## Padrões de backend do Context

Para `VS::Gui::Context("", width, height)` usando a ponte padrão de factory de aplicativo, um backend explícito no construtor vence; caso contrário, usa-se a escolha da invocação e depois o padrão da factory de aplicativo/ambiente. Se nenhum deles fornecer uma escolha, a GUI recorre a `rmlui` como fallback. Um callback de consulta de backend do host que retorne string vazia deixa essa camada não especificada; ele não desativa o serviço. `auto` ou `none` explícitos permanecem explícitos e não são substituídos por `rmlui`. Uma configuração de ambiente que armazene um valor de backend vazio é normalizada para `none`, conforme descrito nas regras comuns de seleção. Uma factory personalizada de Context do host gerencia seu próprio tratamento de nomes de backend.

<a id="context-callback-reentrancy"></a>

## Restrições de callback do Context

Mantenha alterações de configuração do Context fora de callbacks invocados durante a substituição de temas, serviços de frame, serviços de ponteiro ou serviços de entrada de texto. Configuração recursiva do mesmo Context é rejeitada. Use `Post` para agendar trabalho posterior na thread proprietária.

## Interações de desktop, controles, múltiplas janelas e extensibilidade (0.6.1)

- **Pontos de entrada públicos, instantâneos de recursos e serviços de plataforma (`GUI-01..06`, `PLAT-01..12`)**:
  - **C++ e Host**: `FContext::SwitchResourceSnapshot` e `FContext::SwitchResourceSnapshotAtomic` pré-validam recursos obrigatórios e substituições de folhas de estilo antes de confirmar atomicamente (com reversão completa em caso de falha), viabilizando o recarregamento a quente de `.vswcss` externo sem recompilar scripts (`GUI-27`). `FContext::SetFileDialogServices` roteia diálogos assíncronos Abrir/Salvar/Pasta por geração do provedor, ID da janela, tipo de diálogo e `RequestId`, lidando de forma limpa com cancelamento, fechamento de janela e provedores indisponíveis. `MakeRegisteredServiceFactories` encaminha `ServiceConfiguration`/`ServiceResources` e respeita a prioridade de `ReadResource`. `FContext::RegisterCommand` impõe o tempo de vida do callback de comando e garante que um `Scope` fraco expirado nunca degrade para escopo global da janela.
  - **Script (`VS::Gui`)**: `Context::ShowFileDialog(FileDialogOptions, callback)` entrega `FileDialogResult` (`RequestId`, `Kind`, `Status`, `Paths`, `FilterIndex`, `Error`); widgets recebem `DropFiles` de múltiplos arquivos (com coordenadas lógicas opcionais, fallback na janela e escopo modal). `Context` também expõe `RegisterCommand`, `UnregisterCommand`, `ExecuteCommand`, `OpenContextMenu`, `GetContextMenuTarget` e consultas/ações de plataforma desktop (`HasClipboardFormat`, `SetClipboardFiles`/`GetClipboardFiles`, `GetWindowState`, `MaximizeWindow`, `RestoreWindow`, `SetWindowFullscreen`, `GetDisplayScale`, `GetSystemTheme`, `IsReducedMotionEnabled`/`IsHighContrastEnabled`, `OpenLocalFile`, `RevealLocalFile`, `GetSupportedPrintFormats`, `PrintFile`, `ShowNotification`, `DismissNotification`, `StartFileDragOut`, `CaptureInspectorSnapshotJson`).
- **Seleção múltipla verificada, foco, animações e controles de formulário (`GUI-07..12`)**:
  - `ListView`, `TableView` e `TreeView` expõem seleção múltipla virtualizada verificada (`SelectionMode` = `"single"`/`"multiple"`, `SelectedKeys`, `GetActualSelectedKeys()`, `SelectedKeysChanged`) apoiada por `FMultiSelectionModel` com chaves lógicas, preservando compatibilidade de seleção única com `SelectedKey`.
  - Widgets suportam `label-for` (`LabelFor`), `tab-index` local (`TabIndex`), atributos modais `initial-focus`/`default-action`/`cancel-action`, `ResolveDescription` e `ToolTip` por foco de teclado (`OpenOnFocus`). Os controles incluem `CheckBox` de três estados (`ThreeState`, `Indeterminate`, `IndeterminateChanged`), `ProgressBar` indeterminada (`Indeterminate`), `ComboBox` pesquisável (`Searchable`) e `FormField`. As animações suportam `OnComplete` (`AnimationOutcome::Completed` / `Cancelled` / `Replaced`).
- **Tabelas, virtualização, grade responsiva, gestos e workbench (`GUI-13..21`)**:
  - `TableView` adiciona redimensionamento/reordenação de colunas, edição de célula em linha (`Editable`, `TableCellEditEvent`), ordenação tipada, filtragem (`SetFilterText`, `SetRowFilter`, `ClearFilter`, `GetFilteredRowCount`), agrupamento (`GroupBy`, `TableGroupHeader`) e colunas fixadas (`Pinned`, `PinColumn`, `IsColumnPinned`, `GetPinnedColumns`).
  - A virtualização adiciona linhas de altura variável, virtualização em `TreeView` (`SetVirtualTree`, `VirtualTreeNode`, `VirtualTreeData`) e atributos declarativos ML de coleção (`bind:items`, `item-template`, `row-height`, `overscan`).
  - `Grid` adiciona trilhas responsivas e extensões (`FGridTrack`, `FGridBreakpoint`, `ColumnTracks`, `RowTracks`, `Breakpoints`, `ColumnSpan`/`RowSpan`).
  - Animações de transformação 2D (`FTransform2D`) incluem hit-testing inverso; `ImagePreview` suporta gestos táteis de pinça/rotação (`PinchGesture`); VSWCSS suporta `transition` declarativo (`FStyleTransition`). Controles adicionais incluem `DatePicker`, `TimePicker`, `ColorPicker`, `RichText` (`TextSpan`), `ToolBar`, `StatusBar`, `DockPanel` e `DockWorkspace` (`SerializeLayout`/`RestoreLayout`).
- **Múltiplas janelas, DnD, acessibilidade, ferramentas, imagens e extensões (`GUI-22..29`, `PLAT-03/05`, `IMG-01/02`)**:
  - `Gui::FApplication` com múltiplas janelas (`CreateWindow`, `CloseWindow`, `GetContext(windowId)`, `GetWindowCount`, `CreateTrayIcon`) e `Application::CreateWindow`/`CloseWindow`/`GetContextByWindowId` em script.
  - DnD por ponteiro/teclado na janela (`FInWindowDragDropSession`, `MoveItemByKey`) e migração de painéis entre janelas (`FCrossWindowPanelMigrator`).
  - Instantâneo semântico de acessibilidade (`FContext::CaptureAccessibilitySnapshot`, `PerformAccessibilityAction`) e ponte COM UI Automation para Win64 (`FWin32UiaBridge`, retornando `gui.uia_unavailable` fora do Windows).
  - Instantâneos somente leitura de inspetor (`FContext::CaptureInspectorSnapshot`, `gui-preview --inspect`) e gravação/reprodução determinística de regressão (`FGuiRecorder`, `FGuiReplayer`).
  - Ponte dinâmica de extensões `vs-gui-*` (`VeroScriptGuiExtensionBridge.h`: `FGuiExtensionHostBridge`, `FGuiExtensionRegistry`, `veroscript_gui_extension_query`), pintura de textura externa compartilhada (`VeroScriptGuiExternalTexture.h`: `FExternalTextureSurface`, `FPaintContext::DrawTexture`), despertar de laço de host adormecido (`FContext::SetWakeupCallback`), decodificação de SVG estático no host (`IMG-01`), relógio de reprodução de GIF animado (`FAnimatedImagePlayer`, `IMG-02`) e edição de clusters de grafemas Unicode 17.0.0 UAX #29 em O(1) (`FONT-01`).

<!-- docs-navigation -->

---

[GUI](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/Framework.md) · [de-DE](../../de-DE/Reference/Framework.md) · [es-ES](../../es-ES/Reference/Framework.md) · [fr-FR](../../fr-FR/Reference/Framework.md) · [it-IT](../../it-IT/Reference/Framework.md) · [ja-JP](../../ja-JP/Reference/Framework.md) · [ko-KR](../../ko-KR/Reference/Framework.md) · [pt-BR](Framework.md) · [ru-RU](../../ru-RU/Reference/Framework.md) · [zh-CN](../../zh-CN/Reference/Framework.md) · [zh-TW](../../zh-TW/Reference/Framework.md)
