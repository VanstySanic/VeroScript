# Manutenção do serviço de aplicação

## Arquitetura e fronteiras

`VeroScriptApplication` situa-se acima do Core. O Core codifica imagens compiladas e bibliotecas `.vslib`; o módulo Application é responsável por contêineres ZIP padrão `.vsapp`, descritores, inventários, preparação e tempos de vida de conteúdo. Mantenha ZIP, adaptadores nativos de criptografia e integração de GUI fora do Core. `VeroScriptApplicationPackages` adapta o `VeroScriptPackageRuntime` livre de HTTP a ambientes congelados explícitos; abrir uma aplicação não deve resolver nem instalar pacotes.

`BuildApplication` retorna arquivos de conteúdo selados; `WriteArchive` serializa o ZIP externo. Sua sobrecarga de imagem bruta deve preservar bytes e metadados da imagem consolidada. `FApplication::Open` valida o conteúdo armazenado. `ReadEntryPackage` inspeciona metadados compilados sem carregar provedores nem executar fábricas de ambiente. `Prepare` retém o ambiente e os proprietários dos bytes; `FPreparedApplication::CompileSource` aplica padrões portáveis próprios de código-fonte. O carregamento e o recarregamento de sessões devem usar esse caminho comum.

## Integridade, propriedade e política

Mantenha verificações de inventário, normalização de caminhos, cabeçalhos ZIP locais, modos de arquivo, limites de tamanho/expansão e hashes de conteúdo consistentes nas formas de diretório, ZIP e arquivo único. Rejeite arquivos extras, travessia de diretórios, colisões de maiúsculas/minúsculas e arquivos especiais. Caches graváveis retêm recibos de propriedade e concessões cooperativas de processo; diretórios estrangeiros falham e consumidores retêm concessões para conteúdo nativo materializado. O recarregamento prepara código e ambiente juntos e reverte ambos em caso de falha; catálogos nativos alterados exigem um novo tempo de vida da aplicação.

Os serviços de proteção autenticam o conteúdo armazenado antes que o Core receba texto simples. A verificação de assinatura usa confiança do consumidor e limiares de chaves independentes; serviços obrigatórios ausentes devem falhar sem fallback para texto simples. A remontagem de conteúdo assinado exige uma nova política de assinatura explícita. Retenha os proprietários de módulos nativos de criptografia, nunca serialize callbacks/chaves secretas e mantenha a assinatura de conteúdo separada da assinatura da plataforma. Entradas em código-fonte retêm padrões de compilação sem importar caminhos do sistema de arquivos exclusivos de desenvolvimento.

## Integração e verificação

A compilação raiz controla o módulo opcional; `CMakeLists.txt` exporta Application e seu adaptador de pacotes separadamente. Mantenha consistentes identidades do Core, exportações do SDK, esquemas em `Resources/Schemas`, adaptadores de Interop/linguagem, CLI e delegação de runtime. `VeroScriptApplicationTests` habilitado na raiz e o opcional `VeroScriptApplicationPackageServicesTests` cobrem contêiner/preparação e integração de ambiente. Revise corrupção, falhas de confiança, tempos de vida de proprietários, reversão, compilação de código-fonte, realocação e equivalência entre diretório/ZIP/arquivo único ao alterar esses caminhos. Bootstrap/assinatura de plataforma e execução real em dispositivo precisam de sua própria validação registrada; verificações estáticas de documentos não estabelecem esses resultados.

`BuildApplication` também aceita uma imagem de aplicação do Core já consolidada, preservando seus bytes e metadados de host. `FApplicationServices::PreparePackage` configura serviços de host para entradas compiladas depois que o ambiente está pronto e antes do carregamento da Sessão; a inspeção de imagem não o invoca. O callback opcional `ProvidersReady` em `ConfigurePackageApplicationServices` fornece provedores registrados, seu ambiente retido e um seletor de backend proprietário aos adaptadores de incorporação. O seletor preserva a precedência entre opção do host, serviço de aplicação e padrões do projeto, incluindo padrões de implantação empacotados e seleções explicitamente desativadas. A GUI usa esses ganchos para preparar o contêiner `.vsapp` padrão sem adicionar dependências de GUI ou ZIP ao Core. `PreparePackage` prepara apenas vínculos e recursos; não deve executar o programa de entrada.

<!-- docs-navigation -->

---

[Guia do usuário](../../User/pt-BR/index.md) · [Documentação do desenvolvedor](../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
