# Desenvolvimento do complemento GUI para JetBrains

## Propriedade e dependência

O [descritor do plugin](../../../META-INF/plugin.xml) detém a identidade do plugin e a dependência obrigatória do plugin base. O projeto base VeroScript fornece a resolução do Runtime, as configurações do compilador e o destaque léxico de VS; suas classes não são reempacotadas. A [dependência de projeto localPlugin do Gradle](https://plugins.jetbrains.com/docs/intellij/tools-intellij-platform-gradle-plugin-dependencies-extension.html#local-plugin) fornece integração para desenvolvimento, testes e sandbox da IDE. Os dois ZIPs de instalação permanecem separados.

Use JDK/JVM 21, Gradle 9.5.0, Kotlin 2.4.0 e IntelliJ Platform Gradle plugin
2.19.0. SDK: Rider 2026.1.2, build mínimo `261.24374.151`, ramo superior
`262.*`. Outros ramos exigem verificação própria. Nenhum executável nativo ou
provedor é empacotado. A licença MIT raiz está incluída como `META-INF/LICENSE`;
os avisos do wrapper do Gradle ficam em `Resources/Licenses`.

## Design e contratos

`gui-compile` produz o contêiner de aplicação `.vsapp` padrão. Verificação (Check) e Pré-visualização (Preview)
passam o artefato para a CLI nativa, que lê o contêiner e o bytecode do Core.
Use em conjunto o Runtime, as bibliotecas da VM e os provedores GUI correspondentes.

- `language/`: analisadores léxicos independentes sensíveis a maiúsculas e minúsculas para marcação/estilo e PSI plana;
  sem inspeções de namespace XML nem semântica de CSS de navegador. O destaque em camadas
  reutiliza o analisador léxico base de VS para script embutido e o analisador léxico GUI para estilo embutido.
- `GuiMarkupModel`: dados estruturais em cache por arquivo para preenchimento automático, referências de
  código-fonte e documentação. Não realiza verificação de tipos. Nenhuma varredura recursiva de
  workspace, verificação nativa automática ou pré-visualização é iniciada durante a edição. Conveniências
  de digitação são ignoradas acima de 1 MiB e com múltiplos cursores.
- `Resources/Catalog/gui.json`: sugestões integradas geradas a partir dos metadados de origem da GUI.
  Regenere com `python Resources/Tools/update-catalog.py`; revise o diff gerado.
  Os hashes de origem expõem divergências; este catálogo não substitui `FGuiSchema`.
  Esquemas personalizados desconhecidos são validados pela ferramenta nativa, nunca rejeitados com base
  nesta lista finita. Preserve as grafias Original/Mark e os vínculos/eventos herdados.
  A extração segue importações locais a partir de `VeroScriptGui.vs`, incluindo arquivos de suporte
  transitivos. Valores Mark omitidos usam os nomes das declarações. Limites de classe e
  comentários/literais mascarados mantêm os metadados de cada declaração independentes.
  O esquema de catálogo 2 preserva o `qualifiedName` de cada declaração, incluindo
  escopos `VS::Gui::Internal`. A pesquisa e a documentação de widgets usam esse nome;
  nomes folha e aliases Mark continuam disponíveis. Gere e empacote o catálogo
  junto com seu consumidor.
- `run/`: herda as configurações base de Runtime/idioma/compilador e resolve cada caminho
  em relação à sua origem. A ordem da CLI é: opções globais do compilador/ambiente incluindo
  `--path`, opções de backend GUI, tarefa `gui-*`, opções da tarefa e, por fim, `--` e argumentos
  de script da pré-visualização. Preserve múltiplos `--asset` e limites de quadros `int64`.
- Verificação e compilação não executam a inicialização do script. A pré-visualização detém um processo nativo;
  o gerenciador de processos do Rider fornece parada/encerramento. IDs de backend são opcionais.
  Não há adaptador de inicialização DAP com suporte a GUI. A anexação a host preparado existente é
  responsabilidade do plugin base. Links de arquivo/linha no console não reinterpretam
  colunas de pontos de código ML nativos como deslocamentos UTF-16.

A extração de metadados aceita espaços em branco da linguagem entre `@` e os nomes de anotação, incluindo `@GuiWidget` e `@ GuiWidget`, com os mesmos resultados de propriedades/eventos e herança. Alterações no hash de origem ainda exigem atualizar e revisar o catálogo mesmo quando os tipos expostos não mudarem.

## Verificação e lançamento

Invariantes do editor: cada analisador léxico detém os tokens da sua linguagem e respeita intervalos de varredura
limitados, incluindo marcadores de fechamento parciais. Corpos embutidos param no próximo limite raw/CDATA
sem pesquisar repetidamente o restante do arquivo. Um caso de regressão de contagem de leituras de código-fonte
garante varredura linear independentemente do tempo da máquina.
O preenchimento automático consome confirmações `=`/`:`,
preserva valores existentes e substitui o nome inteiro com Tab. Referências locais simples de `src`
usam `GuiStringLiteralManipulator` para edições de renomeação/caminho; faça escape da marcação
inserida e preserve aspas não fechadas. Caminhos com escape de entidades permanecem fora da navegação
local. Caminhos nativos absolutos resolvem a partir da raiz do SO e são revinculados com o
prefixo nativo completo, em vez da semântica de raiz de projeto do SDK. Caminhos relativos
mantêm o contexto do arquivo declarante. A conversão de caminhos de raiz de projeto do SDK está desativada.
Normalize apenas separadores nativos, preservando barras invertidas literais em POSIX. A decodificação de
referências mantém caracteres `?` em nomes de arquivo e a normalização NFC do SDK no macOS.
A revinculação relativa mantém o comportamento do SDK: quando nenhum caminho relativo pode ser formado, o
texto da referência permanece inalterado. Movimentações entre volumes/sistemas de arquivos exigem revisão e
aceitação separadas; não são declaradas como suporte automático de migração.
Alvos de documentação rejeitam snapshots editados; a documentação de estilo
é restrita a tokens de propriedade. Ações de contexto limpam opções incompatíveis do modelo de tarefa/entrada
e preservam saídas personalizadas aplicáveis. O verificador estático
examina entradas próprias em vez de caches ou sandboxes do SDK do Gradle.

A partir do diretório deste módulo:

```sh
python -B Resources/Tests/test_catalog.py
python -B Resources/Tools/check-static.py
./gradlew :test :verifyPluginProjectConfiguration :verifyPluginStructure :buildPlugin
./gradlew :veroscript:buildPlugin
./gradlew :verifyPlugin
```

Windows: `gradlew.bat`; POSIX: `bash ./gradlew` se necessário. Um SDK instalado pode
ser selecionado com `-PlocalIdePath=/absolute/path/to/Rider`. Caminhos de tarefa raiz evitam
a seleção não intencional de todas as tarefas de teste irmãs. As saídas são os ZIPs separados
`VeroScriptGuiJetBrains-0.7.1.zip` e o ZIP do plugin base. O empacotador agregado de IDE
registra o GuiJetBrains de forma independente, compila seu plugin base e verifica ambos os
ZIPs locais juntos em relação às suas respectivas versões. Os comandos acima continuam
disponíveis para compilações autônomas de desenvolvimento.

Quando o plugin base não está publicado, `:verifyPlugin` sozinho não consegue resolver sua
dependência obrigatória no Marketplace. Valide ambos os ZIPs juntos com a CLI oficial do
Plugin Verifier: coloque seus caminhos absolutos em linhas separadas em `plugins.txt`
e execute o comando abaixo. Isso fornece o plugin base local para resolução de dependências;
valide ambos os resultados relatados antes de publicar.

```sh
java -jar /absolute/path/to/verifier-cli.jar check-plugin @/absolute/path/to/plugins.txt /absolute/path/to/Rider
```

Os testes cobrem reinicializações do analisador léxico e edições incompletas, herança/restrições de estilo
do catálogo, origens portáveis de caminho, validação de quadros/entrada, ordem de opções da CLI,
separação de argumentos, recursos, sobrescritas, persistência, registro e todos os pacotes de idioma registrados.
Testes de fixture do SDK não substituem a aceitação real no Rider. Teste Check/Compile/Preview
em um Runtime real com suporte a GUI para ML/VS/artefatos, realocação, provedores instalados,
caminhos com espaços/não ASCII, cancelamento/Stop e links de erro nativos em cada SO alvo.
Confirme destaque embutido, preenchimento/primeira seleção, aspas/tags, navegação `src`
e comportamento normal de `.vs` com ambos os plugins instalados.

Consulte [Manutenção da integração com editores](../../../../../../../../Resources/Docs/Developer/pt-BR/editors.md#acceptance-evidence).

Fixtures do editor inicializam soluções de pasta normais do Rider por meio de um módulo SDK empacotado
apenas para testes e usam arquivos locais reais. O ReSharper é desativado somente na
JVM de teste; a proteção contra danos às configurações do SDK usa os padrões inicializados do Rider.

A UI interativa do Rider, Pré-visualização/Stop em janela real, realocação, outros sistemas
operacionais e integração real com host ainda exigem aceitação separada. Esses
resultados aplicam-se ao ambiente testado e não comprovam esses casos restantes.

Mantenha os pacotes de UI localizados e as localidades paralelas de Usuário/Desenvolvedor juntos. O manifesto
do módulo está registrado no catálogo compartilhado; execute as verificações de publicação de documentação
ao atualizar a documentação.

[Guia do usuário](../../User/pt-BR/index.md) ·
[Padrões](../../../../../../../../Resources/Docs/Standards/pt-BR/GENERAL.md)

## Invocação de verificação/compilação e caminhos salvos

`GuiCommand.arguments()` antecede `--backend=vm` para `check` e `compile`, antes que `--path` possa preparar um ambiente de pacotes, de modo que a seleção de JIT de execução seja suprimida para essas tarefas. A pré-visualização não emite substituição de backend de execução nem de JIT e mantém os padrões nativos. Os campos de backend GUI permanecem seleções de serviço separadas. `GuiCommand.persist()` converte apenas `java.io.File.separatorChar` para `/` em caminhos armazenados relativos ao projeto; preserve barras invertidas literais em nomes de arquivo POSIX. Mantenha regressões para ordem de opções, provedores omitidos/auto/none/personalizados após persistência das configurações e ida e volta de nomes de arquivo nativos. Verifique o comportamento de caminhos em cada SO alvo; resultados no Windows não validam o comportamento em POSIX.

[Rider SDK](../../../../../VeroScriptJetBrains/Resources/Docs/Developer/pt-BR/index.md#rider-platform-sdk)

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](../../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
