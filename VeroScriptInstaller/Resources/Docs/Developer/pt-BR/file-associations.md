# Implementação de associações de arquivo do instalador

O comportamento público voltado ao usuário é mantido no [guia de instalação](../../User/pt-BR/index.md#file-associations). `Core/FileAssociationModels.cs` declara `FileAssociationOptions`, `FileAssociationRecord` e registros de propriedade em nível de valor. `InstallOptions.FileAssociations` tem todos os campos definidos como `false` por padrão. `InstallerEngine.SupportsFileAssociations` e `GetSupportedFileAssociations(manifest)` expõem o adaptador de registro selecionado e as capacidades do pacote; a instalação exige o Runtime selecionado, um manifesto Windows e os executáveis/ícones declarados correspondentes.

`Core/FileAssociationRegistration.cs` planeja as alterações; `Core/Platform/IFileAssociationRegistry.cs` separa o acesso ao registro do planejamento. A implementação para Windows grava em `Classes` do usuário atual, em aplicativos registrados e em entradas de capacidade gerenciadas. As identidades de manipuladores têm escopo restrito à instalação. Ela não grava ProgIDs padrão de extensão nem `UserChoice`; `.vspkg` recebe apenas uma entrada `DefaultIcon` protegida. `Core/Platform/DefaultAppsSettings.cs` solicita a abertura da página de configurações, e sucesso significa apenas que a página foi solicitada.

O campo opcional `fileAssociations` do registro de instalação armazena opções, identidade do proprietário, valores e chaves criadas. Um campo ausente significa que não há associações registradas. Registre a intenção no diário antes de aplicar alterações, verifique novamente o valor anterior e o marcador de proprietário no momento da aplicação e faça reversão na ordem inversa. O reparo/atualização não deve reivindicar edições posteriores do usuário: marcadores de exclusão (tombstones) preservam a perda de propriedade. Remova apenas chaves gerenciadas vazias, preservando outros aplicativos e valores concorrentes.

O comando `install` da ferramenta Tool de bundle aceita as opções somente flag `--associate-vs`, `--associate-vsapp`, `--package-icon` e `--choose-defaults`; a última exige pelo menos uma das duas primeiras. Essas são flags da ferramenta Tool, não argumentos do instalador gráfico. `App` é responsável pela página opcional do assistente e por `App/Resources/Localization/<locale>/associations.json`; preserve as chaves e os marcadores de posição localizados e reporte falhas ao abrir as configurações separadamente do sucesso da instalação.

Quando a verificação em tempo de execução for permitida, cubra capacidades indisponíveis, Runtime desmarcado, proprietários existentes, edições de usuário, reparo/atualização, aplicação parcial, recuperação e desinstalação por meio de um adaptador/hive de registro isolado. Verifique separadamente o comportamento real do shell do Windows. Verificações estáticas de documentação não certificam efeitos no registro, atualização de ícones nem a interface de aplicativos padrão.

As comparações de chaves de registro e nomes de valores não diferenciam maiúsculas de minúsculas, enquanto os identificadores de propriedade preservam seu valor exato. A aplicação e a reversão são executadas fora da thread de interface. A reversão restaura os valores de registro antes dos arquivos gerenciados, suprime a notificação intermediária do shell e notifica somente depois que tanto as referências de registro quanto os caminhos originais dos ícones estiverem utilizáveis novamente.

<!-- docs-navigation -->

---

[Instalador](index.md)

[en-US](../en-US/file-associations.md) · [de-DE](../de-DE/file-associations.md) · [es-ES](../es-ES/file-associations.md) · [fr-FR](../fr-FR/file-associations.md) · [it-IT](../it-IT/file-associations.md) · [ja-JP](../ja-JP/file-associations.md) · [ko-KR](../ko-KR/file-associations.md) · [pt-BR](file-associations.md) · [ru-RU](../ru-RU/file-associations.md) · [zh-CN](../zh-CN/file-associations.md) · [zh-TW](../zh-TW/file-associations.md)
