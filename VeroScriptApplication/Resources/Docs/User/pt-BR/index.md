# Contêineres e execução de aplicações

Use `.vsapp` para distribuir uma aplicação executável como um contêiner ZIP padrão. Ele contém `veroscript-app.json`, `veroscript-app.files.json` e, normalmente, a entrada compilada `program/entry.bin`; entradas em código-fonte também são suportadas. Um `.vslib` contém uma biblioteca compilada. Distribuições instaláveis `.vspkg/.zip` usam uma raiz separada `veroscript-package.json` e devem ser instaladas antes do uso.

```sh
veroscript /absolute/application.vsapp
veroscript --check /absolute/application.vsapp
veroscript-runtime /absolute/application.vsapp -- argument1
veroscript-runtime /absolute/release-directory
veroscript --application-options /absolute/host-options.json /absolute/protected.vsapp
```

O mesmo conteúdo de aplicação suporta um contêiner, diretório, ZIP de lançamento ou bootstrap PE/ELF opcional. Um EXE é opcional. Runtime e dependências podem ser externos ou empacotados independentemente. Apenas um ambiente fornecido explicitamente é usado; o carregamento não resolve dependências, não instala pacotes, não invoca ganchos de instalação nem varre `PATH`.

Para C++, use `CreateApplicationServices()`, configure opcionalmente um ambiente congelado/política de confiança/alvo e depois chame `FApplication::Open`, `Prepare` ou `VeroScriptSession::LoadApplication`. `VeroScriptSession::LoadFile` e `VeroScriptEngine::RunFile` reconhecem contêineres/diretórios. `ReadEntryPackage` inspeciona a imagem sem carregar fábricas nativas. A compilação de entrada em código-fonte usa o mesmo ambiente de módulo do Core; bibliotecas em memória e mapeamentos de código-fonte mantêm vivos os proprietários imutáveis de bytes.

Veja [SDK C++ — Ordem de integração](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/index.md#explicit-vm-selection).

A ABI C oferece `vs_interop_application_services_create`, `vs_interop_session_load_application` e `vs_interop_application_read`; libere identificadores opacos com a função destroy correspondente. O JSON de opções possui `cacheRoot`, `stdlibSearchPaths`, `cryptoLibrary`, `keyring` absolutos e os campos de confiança `requireSignature`, `minimumSignatures`, `requiredKeys`, `policyIdentity`. As APIs existentes de bytes de pacote aceitam ZIPs simples de aplicação. Wrappers de linguagem que usam essas APIs C compartilham o mesmo carregador em vez de implementar ZIP ou criptografia.

O inventário de conteúdo cobre cada arquivo armazenado, incluindo bytes de recursos/nativos/runtime/ambiente, descritor e modos executáveis. Arquivos extras, travessia de diretórios, colisões de maiúsculas/minúsculas, arquivos especiais, cabeçalhos ZIP locais inválidos, limites de tamanho/expansão e manifestos inválidos falham. Os caminhos de conteúdo são UTF-8, separados por barra e com no máximo 511 bytes (o limite de validação do cabeçalho do arquivo). Os bytes armazenados são verificados antes do uso. Caches graváveis são distintos do conteúdo da aplicação, contêm recibos de propriedade e usam concessões cooperativas de processo do mesmo usuário. Conteúdo corrompido de cache próprio é reparado; diretórios estrangeiros são recusados. Publicadores não podem substituir um diretório mantido por um consumidor cooperativo.

Criptografia opcional XChaCha20-Poly1305 IETF protege imagens de entrada compiladas, bibliotecas e blobs de recursos selecionados explicitamente. A raiz ZIP e os metadados permanecem legíveis; importações de código-fonte criptografadas e ZIPs de instalação criptografados não são suportados. O adaptador libsodium explícito carrega uma biblioteca nativa absoluta e retém sua concessão de módulo. O Core lê apenas texto simples autenticado após a verificação. Nenhuma biblioteca temporária em texto simples é criada.

Registros Ed25519 são arrays de 1–16 entradas com tipo, comprimento exato em bytes, SHA-256 e ID/versão da chave vinculados à mensagem de assinatura. Assinaturas internas de conteúdo usam `veroscript-app.files.json.sig.json`; registros autônomos de artefatos usam `<filename>.sig.json`. Chaves públicas confiáveis e limiares mínimos de chaves independentes vêm do consumidor. Remover uma assinatura não pode desativar a política de assinatura obrigatória de um consumidor. Aliases de chave não contam como signatários independentes. Registros desconhecidos/não confiáveis não podem satisfazer a política. Serviços obrigatórios ausentes ou com falha nunca acionam fallback para texto simples.

A assinatura de código da plataforma continua sendo uma etapa de compilação da plataforma. Acrescente conteúdo de arquivo único antes da assinatura Authenticode; use um wrapper externo apropriado da plataforma para formatos que selam o conteúdo do diretório. A delegação de runtime ocorre no máximo uma vez e passa configuração explícita de arquivo e argumentos de script, não callbacks nativos nem memória secreta. GUI, ciclo de vida móvel, aprovação em lojas de sistema operacional e assinatura específica de plataforma não são fornecidos por este serviço.

`VeroScriptSession::ReloadApplication` prepara o estado do script e o ambiente de conteúdo juntos e reverte ambos se a inicialização falhar. Um catálogo de vínculos nativos alterado exige `LoadApplication` e um novo tempo de vida da aplicação. Libere raízes externas de valores de script antes de substituir o código. Use o contrato existente de Sessão da thread proprietária; o cancelamento não pode interromper um callback bloqueante arbitrário do host.

Instale alvos do SDK com `find_package(VeroScriptApplication 0.8.1 EXACT CONFIG REQUIRED)` e vincule `VeroScript::VeroScriptApplication`. Serviços de runtime de pacotes e de compilação possuem pacotes CMake exportados separados. O descritor de componente de runtime identifica a compilação real do Core, sistema operacional, CPU, ambiente e ABI; ele é independente do descritor de raiz de componente da instalação de pacotes.

Entradas em código-fonte retêm padrões próprios de `compile` (definições, macros de função, caminhos seguros de importação implícita e sinalizadores de visibilidade). Use `FPreparedApplication::CompileSource` para a entrada comum de compilação; `VeroScriptSession::LoadApplication` o chama automaticamente. Assinaturas de aplicações em diretório e arquivo único usam escopo de conteúdo; a assinatura nativa da plataforma permanece separada.

Remontar uma aplicação assinada exige uma política de assinatura explícita para o novo conteúdo.

Aplicações GUI usam esse mesmo contêiner `.vsapp`. `gui-compile` fornece a imagem GUI consolidada e os recursos; verificação/pré-visualização GUI e inspeção/verificação/execução comuns da CLI consomem o mesmo arquivo. A execução exige um host habilitado para GUI e os provedores compatíveis selecionados explicitamente.

Regras unificadas de seleção automática, explícita e desativada estão documentadas em [Seleção de backend de serviço](../../../../../VeroScript/Resources/Docs/User/pt-BR/introduction.md#backend-selection).

## Opções de backend de execução do Runtime autônomo

Coloque as opções do host antes do caminho da aplicação e os argumentos da aplicação após `--`. `--vm-backend` e `--jit-backend` escolhem serviços de execução, separadamente dos provedores de plataforma/gráficos/GUI/imagem/fonte/layout de texto. Eles aceitam `auto`, `none`, arquivos/diretórios compatíveis ou IDs instalados quando um ambiente de pacotes fornece o resolvedor. A seleção automática de VM pode usar o fallback do produto distribuído; desativação explícita não é substituída. Os comandos abaixo verificam/preparam a aplicação sem chamar sua entrada e, em seguida, executam-na com JIT desativado. Contêineres GUI ainda exigem um host habilitado para GUI correspondente e seus provedores compatíveis.

```sh
veroscript-runtime --check --vm-backend auto --jit-backend none /absolute/application.vsapp
veroscript-runtime --vm-backend auto --jit-backend none /absolute/application.vsapp -- argument1
```

Caminhos de conteúdo de aplicação e de cache devem usar entradas físicas do sistema de arquivos. No macOS, os aliases de sistema de propriedade do root `/tmp`, `/var` e `/etc` são aceitos somente quando resolvem para `/private/tmp`, `/private/var` e `/private/etc`, respectivamente. Outros links simbólicos e entradas especiais continuam rejeitados; isso não permite links dentro do conteúdo da aplicação ou de caches.

O campo `requirements.coreVersion` do descritor de aplicação usa uma string numérica `major.minor.patch`. O esquema verifica seu formato. O carregador de aplicação exige correspondência exata com o Core instalado ao validar o descritor. Recompile uma aplicação para o Core selecionado em vez de alterar o campo de versão em um arquivo existente.

Aplicações desktop compiladas com `bundle.environment = {"mode": "external", "provision": "locked"}` suportam provisionamento de dependências externas travadas na primeira execução por meio de `VeroScriptApplication`: inicializações aquecidas abrem um instantâneo de concessão somente leitura sem adquirir o bloqueio de provisionamento, enquanto execuções frias ou de recuperação adquirem um bloqueio exclusivo privado à aplicação para instalar exatamente o ambiente travado.

## Fluxo de dependências externas travadas

Aplicações compiladas com `bundle.environment = {"mode": "external", "provision": "locked"}` vinculam sua identidade de trava em abrir, preparar, reabrir e na transferência de bootstrap para o Runtime (`APP-01`).

- `--check` e `--no-install` são estritamente somente leitura e nunca gravam em `--application-data-root`; em uma aplicação travada não provisionada, saem com código diferente de zero sem criar a raiz de dados.
- A inicialização fria instala o ambiente travado exato no `--application-data-root` gravável (adicione `--offline` quando arquivos fornecidos localmente estiverem empacotados). Inicializações aquecidas subsequentes reutilizam o instantâneo de concessão somente leitura e `--check` retorna `0`.
- Hosts Runtime puramente consumidores sem capacidade de instalador podem exportar o projeto travado e instalá-lo manualmente:

```sh
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp
veroscript-runtime --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --offline --no-install --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1

# Exportação manual e instalação travada para Runtime puramente consumidor:
veroscript-runtime --export-dependencies /absolute/export-dir /absolute/ext-locked.vsapp
veroscript install --path /absolute/export-dir --locked --offline
veroscript-runtime --path /absolute/export-dir /absolute/ext-locked.vsapp -- arg1
```

<!-- docs-navigation -->

---

[Documentação do usuário](../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
