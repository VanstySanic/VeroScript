# Documentação técnica do instalador do VeroScript

`VeroScriptInstaller` contém a implementação multiplataforma de instalação, reparo, desinstalação, pacotes de distribuição (bundles) e layout de pacotes. Este documento destina-se a mantenedores e autores de ferramentas de lançamento. Para comandos voltados ao usuário final, consulte o [guia de instalação e distribuição](../../User/pt-BR/index.md).

## Responsabilidades do módulo

O módulo é dividido em quatro camadas:

- `Core/` é responsável pelos arquivos de bundle, manifestos, metadados de pacote, validação, segurança de caminhos, informações de plataforma, retentativas e pelo mecanismo de instalação.
- `App/` é responsável pela aplicação gráfica em Avalonia, relatório de progresso e localização da interface de usuário.
- `Tool/` é responsável pelo ponto de entrada de linha de comando para montagem de bundles e compilação.
- `Tests/` verifica os contratos do núcleo, da interface de usuário, de bundles e de empacotamento.

O núcleo deve permanecer utilizável sem a aplicação gráfica. Textos de interface, apresentação de progresso e integração de processos não devem ser necessários para validar um manifesto nem para executar uma operação segura no sistema de arquivos.

## Invariantes de bundle e manifesto

Arquivos de bundle, definições de produto, manifestos de pacote e manifestos do instalador devem ser validados antes da extração ou substituição. Os caminhos são validados em relação à raiz pretendida; travessia de diretórios, escape por caminho absoluto, conteúdo externo inesperado e entradas de pacote ambíguas devem falhar de modo seguro (fail closed). Operações retentáveis no sistema de arquivos não devem transformar uma operação parcial em um sucesso reportado.

Operações de instalação, reparo e desinstalação devem ser idempotentes onde o contrato público assim o prometer. Substituição atômica, limpeza, comportamento de reversão (rollback) e relatório de falhas devem ser documentados com base na implementação do núcleo e nos testes.

## Integração com a plataforma

As integrações de caminhos no Windows e no Unix são implementações separadas por trás da interface do núcleo. Atualizações de `PATH`, configuração de shell, permissões e descoberta de plataforma devem preservar as regras específicas de cada plataforma; não as normalize em uma única operação insegura de strings.

## Registro de instalação e detalhes de reversão

A instalação é preparada (staged) por componente e grava um registro de instalação que rastreia raízes de componentes, arquivos gerenciados, identidade do produto, impressão digital do manifesto e qualquer alteração no `PATH` do runtime. O reparo exige exatamente a mesma identidade de pacote do instalador, versão do produto, plataforma, arquitetura e impressão digital do manifesto descritas no registro. A desinstalação remove apenas arquivos registrados e entradas de `PATH` gerenciadas; arquivos que não pertencem à instalação são preservados.

As raízes de destino não podem se sobrepor ao payload protegido do instalador nem umas às outras, e os destinos gerenciados e seus ancestrais são verificados quanto à presença de links. A realocação valida o registro existente, registros irmãos, segurança do destino e propriedade antes de preparar a movimentação. Falhas antes do commit acionam reversão; falhas de limpeza após o commit mantêm os diários (journals) para uma tentativa posterior de limpeza sem reportar a instalação concluída como falha. `LoadRecordAsync` lê o registro de instalação e o estado da transação sem alterá-los. Selecione Recuperar instalação no assistente ou execute o comando `recover --record <path>` da ferramenta Tool do instalador para recuperar explicitamente uma transação pendente.

Os instaladores formais atuais contêm componentes funcionais; documentação e exemplos são distribuídos por meio de Resources. Manifestos e registros legados ainda podem conter componentes auxiliares para reparo/desinstalação, mas o assistente gráfico os exclui de novas seleções e rejeita seleções que dependam de componentes indisponíveis. Registre os componentes efetivamente instalados em vez de inferi-los a partir da árvore de código-fonte atual.

## Localização e ativos de lançamento

Os catálogos de origem da interface pertencem a este módulo em `App/Resources/Localization/<culture>/`. O instalador incorpora esses catálogos JSON ao assembly da aplicação. Os nomes de cultura devem ser tags BCP 47 canônicas e qualificadas. A seleção e o fallback para inglês são orientados pelos catálogos. Chaves de recurso, campos de protocolo, nomes de enumeração, opções de comando, caminhos, valores de versão e IDs de diagnóstico são identificadores técnicos e devem manter sua grafia original.

## Páginas detalhadas

- [Ciclo de vida e segurança do instalador](lifecycle-and-safety.md)
- [Contrato de compilação e bundle do instalador](build-and-bundle.md)
- [Procedimento de validação de lançamento](release-validation.md)

## Fonte de verdade

Use `Core/`, `App/`, `Tool/`, arquivos de projeto, testes de bundle/manifesto e testes rápidos (smoke tests) de empacotamento. Atualize este documento sempre que houver alterações no layout de arquivos compactados, esquema de manifesto, política de segurança de caminhos, comportamento de reversão, integração com a plataforma, ciclo de vida da instalação ou localização do instalador.

- [Automação do instalador](automation.md)

- [Layout de lançamento e regras de publicação](release-layout.md)

[Propriedade e recuperação de associações de arquivo](file-associations.md)

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
