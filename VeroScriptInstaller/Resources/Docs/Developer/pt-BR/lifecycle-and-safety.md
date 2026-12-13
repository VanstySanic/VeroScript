# Ciclo de vida e segurança do instalador

## Componentes e preparação (staging)

`Core/` é responsável pela validação de manifestos, arquivos de bundle, metadados de pacote, segurança de caminhos, informações de plataforma, retentativas e pelo mecanismo de instalação. `App/` é responsável pelo host gráfico e pelo progresso localizado. `Tool/` é responsável pelos pontos de entrada de bundle/compilação. O núcleo pode ser usado sem a aplicação gráfica.

A instalação prepara (stages) cada componente selecionado, verifica os arquivos copiados, grava um registro de instalação e confirma (commits) a transição. O registro rastreia a identidade do produto, raízes dos componentes, arquivos gerenciados, impressão digital do manifesto e alterações no `PATH` do runtime.

Antes que o `PATH` ou diretórios ativos de componentes sejam alterados, o mecanismo grava um diário de transação atômico ao lado de cada raiz de componente afetada e mantém um bloqueio exclusivo de transação por diretório pai.

`LoadRecordAsync` lê o registro de instalação e o estado da transação sem alterá-los. Selecione Recuperar instalação no assistente ou execute o comando `recover --record <path>` da ferramenta Tool do instalador para recuperar explicitamente uma transação pendente. Um bloqueio exclusivo protege cada diretório pai de componente afetado. Alterações de `PATH` no Windows também compartilham um bloqueio por usuário. A recuperação verifica novamente o diário selecionado sob os bloqueios. A reversão remove um destino ativo apenas quando seu marcador pertence àquela transação. A reversão de `PATH` no Windows compara o texto bruto e o tipo de registro e exige uma gravação registrada. A recuperação preserva edições posteriores e valores cuja gravação não possa ser confirmada. O marcador durável de commit governa a limpeza e é removido por último.

A instalação verifica tanto as raízes de destino selecionadas quanto, quando fornecido, a raiz que contém `ExistingInstallRecordPath` antes de carregar o registro antigo. Isso também trata a retentativa de uma realocação interrompida com um novo destino diferente. Os estados de transação são `prepared`, `committed` e `rolledback`; diários terminais são marcadores de limpeza e não devem reproduzir alterações anteriores de `PATH`.

## Limites de segurança

As raízes de destino não podem se sobrepor ao payload protegido nem umas às outras. Destinos gerenciados e seus ancestrais são verificados quanto a links. Caminhos relativos são resolvidos sob sua raiz pretendida; travessia de diretórios, escapes por caminho absoluto, entradas externas e propriedade ambígua falham de modo seguro (fail closed). Operações retentadas no sistema de arquivos não devem transformar uma operação parcial em sucesso.

## Reparo, realocação e desinstalação

O instalador compara arquivos de usuário copiados com os originais após mover a árvore antiga e novamente antes do commit durável. Qualquer diferença aborta a operação e a recuperação mantém os originais mais recentes. A limpeza após o commit remove apenas arquivos cobertos pelo registro de instalação antigo. Ela mantém originais não gerenciados no backup irmão e informa seu caminho, pois um programa externo ainda pode gravar por meio de um identificador (handle) aberto. O registro anterior em Aplicativos Instalados mantém seu marcador de propriedade até o commit para que a reversão possa restaurar seus campos gerenciados.

O reparo exige a mesma versão do produto, plataforma, arquitetura e impressão digital do manifesto registradas pela instalação. A realocação valida registros existentes e irmãos, propriedade, segurança do destino e caminhos preparados antes de mover. A desinstalação primeiro prepara todos os arquivos não gerenciados, depois remove a entrada de `PATH` gerenciada e confirma todos os componentes como uma única transação recuperável. Ela remove apenas arquivos registrados e entradas de `PATH` gerenciadas, preservando arquivos não gerenciados. Falhas antes do marcador durável de commit acionam reversão; uma reversão que falhe mantém seu diário e backups para uma tentativa subsequente de recuperação. Após o commit durável, falhas de limpeza de backup ou diário não reportam a instalação bem-sucedida como falha.

Não exclua manualmente diários de transação, diretórios de preparação ou backups enquanto uma operação estiver ativa ou aguardando recuperação. Reabra a mesma operação do produto usando o registro/raiz original. Se a recuperação ainda falhar, mantenha esses arquivos e inspecione o erro de sistema de arquivos/PATH reportado antes de tentar novamente.

## Segurança de perfis de shell Unix (`INSTALL-01`)

No Linux e no macOS, as atualizações de `PATH` em perfis de shell aplicam os seguintes contratos de transação:

- **Bloqueio por caminho real canônico**: Os caminhos de perfil são canonicalizados através de links simbólicos (por exemplo, `/var` -> `/private/var` no macOS) antes de adquirir o bloqueio por perfil e gravar, evitando bloqueios divididos ou escapes por link simbólico.
- **Logs persistentes de operação**: Diagnósticos de modificação de perfil e recuperação são descarregados em logs persistentes do instalador, em vez de permanecerem apenas na saída transitória do console.
- **Preservação de edições externas**: As atualizações releem e mesclam edições externas feitas fora do bloco gerenciado pelo instalador, em vez de sobrescrever personalizações do usuário.
- **Restauração na desinstalação entre mudanças de `$SHELL`**: A desinstalação localiza e restaura o caminho exato do perfil registrado no momento da instalação, em vez de depender apenas do `$SHELL` atual, removendo apenas o bloco de `PATH` pertencente ao instalador mesmo que o usuário tenha trocado de shell.

## Cobertura de regressão

A suíte de testes cobre instalação, atualização, realocação, remoção de componentes opcionais, reparo e desinstalação, incluindo preservação de arquivos do usuário e propriedade de `PATH`. Os casos de recuperação incluem reconciliação de diários com múltiplos diretórios pai, diários terminais obsoletos, carregamento de registro antes da inicialização da operação na interface gráfica e realocação retentada pela raiz do registro antigo. Siga o [procedimento de validação de lançamento](release-validation.md) para validar o candidato, registrar seus resultados e distinguir testes do mecanismo de testes manuais na interface gráfica.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/lifecycle-and-safety.md) · [de-DE](../de-DE/lifecycle-and-safety.md) · [es-ES](../es-ES/lifecycle-and-safety.md) · [fr-FR](../fr-FR/lifecycle-and-safety.md) · [it-IT](../it-IT/lifecycle-and-safety.md) · [ja-JP](../ja-JP/lifecycle-and-safety.md) · [ko-KR](../ko-KR/lifecycle-and-safety.md) · [pt-BR](lifecycle-and-safety.md) · [ru-RU](../ru-RU/lifecycle-and-safety.md) · [zh-CN](../zh-CN/lifecycle-and-safety.md) · [zh-TW](../zh-TW/lifecycle-and-safety.md)
