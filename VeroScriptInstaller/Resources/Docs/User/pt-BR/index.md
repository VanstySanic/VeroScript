# Instalar e usar o VeroScript

Escolha o pacote correspondente ao seu sistema operacional e arquitetura. O Runtime executa scripts e inclui CLI, LSP e DAP; os produtos SDK permitem incorporar o VeroScript em um aplicativo host. Os instaladores instalam os componentes selecionados. Arquivos compactados portáteis podem ser extraídos para um diretório de sua escolha.

Os instaladores para Windows e os executáveis de manutenção empacotados preparados para o VeroScript 0.7.1 não são assinados.

## Escolher um produto

| Produto | Uso |
|---|---|
| Runtime | Executar scripts; CLI/LSP/DAP e biblioteca padrão |
| Core SDK | Núcleo em C++ e cabeçalhos, bibliotecas e pacote CMake de Tooling |
| Interop SDK | ABI em C para hosts nativos ou de outras linguagens |
| C++ SDK | Adaptador C++; requer o build correspondente do Core SDK |
| C# SDK | Adaptador .NET e runtime Interop nativo correspondente |
| Python SDK | Adaptador CPython e ferramentas Python |
| WebAssembly SDK | Runtime WebAssembly e API TypeScript para hosts JavaScript |

O Runtime não instala um SDK. O instalador oferece as ferramentas, AOT e símbolos incluídos em seu pacote. Obtenha a documentação e os exemplos separadamente em Resources. Os destinos de SDK incluem a versão por padrão, permitindo instalações paralelas. As versões dos produtos podem diferir; siga os requisitos de dependência e ABI de cada SDK.

Em `Release/<business-route>/<target>/<version>/`, escolha `installers` para instaladores desktop, `archives` para arquivos portáteis do Runtime ou de módulos, `sdks` para SDKs de desenvolvimento, `packages` para pacotes de ecossistema e extensões de editor, e `symbols` para símbolos de depuração. Distribuições compartilhadas usam `any`; o SDK WebAssembly portátil usa `wasm32`. Obtenha módulos opcionais separadamente; eles não possuem instaladores autônomos.

Para uma coleção de lançamento indexada, abra `release-index.json` e siga a entrada do seu destino até `indexes/<target>.json`. O índice de destino lista as versões disponíveis dos produtos e seus manifestos. Para a distribuição compartilhada Resources, siga `any` no índice raiz. Para o SDK WebAssembly portátil, siga `wasm32`. Escolha as versões e builds de dependência declarados pelo pacote que você pretende usar.

## Instalar, atualizar e realocar

No Windows, execute o instalador `.exe`. No Linux, extraia o `.tar.gz` e execute seu programa; no macOS, abra o `.dmg` e inicie o `.app`. Siga o assistente: escolha os componentes funcionais, escolha o destino, configure as associações de arquivo quando oferecidas, revise suas escolhas e instale. Use Avançar e Voltar para navegar entre as páginas; listas maiores de componentes usam páginas adicionais sem rolagem da janela. Documentação e exemplos não são opções de instalação. O instalador é autocontido: a máquina de destino não precisa ter o .NET Runtime instalado separadamente. A integração do Runtime ao `PATH` vem desativada por padrão; abra um novo terminal após ativá-la.

O instalador verifica as raízes selecionadas e padrão em busca de registros válidos pertencentes ao mesmo produto. O Windows também verifica os registros do VeroScript deste usuário e os caminhos locais do Runtime. Você pode procurar um registro `.veroscript-install.json`. Ele atualiza uma instalação correspondente no destino selecionado, incluindo um pacote recompilado da mesma versão. Atualizações preservam arquivos criados pelo usuário. Um conflito entre um novo arquivo do pacote e um arquivo do usuário resulta em falha; mova o arquivo conflitante antes de tentar novamente. Desmarcar um componente opcional instalado remove seus arquivos gerenciados, mas preserva os arquivos do usuário. Desmarcar a opção de `PATH` remove apenas entradas pertencentes ao registro de instalação.

Quando uma instalação existente é detectada, seu registro fornece padrões apenas para escolhas de componentes, `PATH` e associações de arquivo suportadas que você não tenha editado. As páginas de confirmação de atualização e desinstalação identificam explicitamente a remoção de uma entrada de `PATH` gerenciada.

A raiz de instalação é o diretório pai selecionado no assistente, não um diretório de componente como `SDK/Core/<version>`. Produtos integrados usam diretórios de componentes versionados: uma versão diferente do produto pode ser instalada lado a lado com uma mais antiga, mesmo sob a mesma raiz. Escolha uma instalação existente na página de localização para revisar sua substituição ou para abrir sua ação de desinstalação ou recuperação. Deixe essa opção desmarcada para manter uma versão diferente lado a lado com a nova. Mantenha um backup dos seus arquivos antes de alterar a raiz de instalação.

## Arquivos de runtime nativo no Windows

Pacotes para Windows incluem as DLLs de runtime do Visual C++ correspondentes ao lado dos programas e bibliotecas nativas. Extraia o arquivo compactado inteiro ou use o instalador, e mantenha essas DLLs e seu `licenses/MicrosoftVisualCpp/NOTICE.txt` junto ao programa ou biblioteca nativa correspondente ao implantá-lo. Copiar apenas o executável de um programa nativo, a DLL Interop ou a extensão Python pode deixar dependências obrigatórias para trás. O sistema operacional ainda deve fornecer o Universal CRT.

## Reparar e desinstalar

Cada raiz de componente instalada contém `.veroscript-install.json`, que registra todos os locais de componentes da instalação. Qualquer registro válido dentro de um componente pode ser usado. O exemplo a seguir pressupõe que a raiz do Runtime seja `D:\Apps\VeroScript`; substitua-a e o caminho do EXE pelos seus locais reais:

Escolha uma operação abaixo. Substitua os caminhos de exemplo do instalador e do registro pelos seus próprios. Cada comando abre sua respectiva janela e só é executado após confirmação.

Somente reparo:

```powershell
$installer = 'D:\Downloads\VeroScriptRuntimeInstaller-0.7.1-win-x64.exe'
$record = 'D:\Apps\VeroScript\Runtime\0.7.1\.veroscript-install.json'
& $installer --repair-record $record
```

Somente desinstalação:

```powershell
$installer = 'D:\Downloads\VeroScriptRuntimeInstaller-0.7.1-win-x64.exe'
$record = 'D:\Apps\VeroScript\Runtime\0.7.1\.veroscript-install.json'
& $installer --uninstall-record $record
```

O reparo deve usar o pacote original do produto: versão, plataforma, arquitetura e impressão digital do manifesto devem corresponder ao registro instalado. Guarde o instalador original. A desinstalação não relê o payload incorporado. Os modos de reparo e desinstalação não podem ser especificados juntos.

Novas instalações no Windows aparecem para o usuário atual em Configurações → Aplicativos → Aplicativos instalados. Essa entrada de desinstalação funciona offline. Para uma instalação mais antiga sem entrada, use o assistente ou o comando de registro acima.

A desinstalação remove apenas arquivos gerenciados, entradas de `PATH` pertencentes ao instalador e valores de associação/ícone ainda pertencentes a esta instalação; diretórios contendo arquivos do usuário são mantidos. Se uma operação foi interrompida, abra a página de localização do instalador, selecione a instalação afetada e escolha Recuperar instalação antes de tentar novamente. Não exclua manualmente arquivos `.veroscript-transaction-*.json`, diretórios de preparação (staging) ou diretórios de backup para contornar a recuperação.

<a id="older-installations"></a>

Faça a manutenção de instalações mais antigas com as ferramentas do lançamento original. O reparo também exige o pacote original do produto. Se sua transação ainda estiver pendente, escolha um diretório pai separado para a nova instalação, a menos que o novo instalador consiga verificar que o diário antigo protege apenas caminhos não relacionados.

<a id="retained-original-files"></a>

Se o instalador mantiver arquivos originais não gerenciados após concluir ou recuperar uma operação, o assistente exibirá o caminho absoluto do diretório de backup. Use esse caminho para encontrar os arquivos originais.

## Usar o Core SDK pelo CMake

Adicione a raiz do SDK extraído a `CMAKE_PREFIX_PATH`:

```cmake
find_package(VeroScript 0.7.1 CONFIG REQUIRED)
target_link_libraries(my_host PRIVATE VeroScript::VeroScript)
```

O alvo importado do Core SDK fornece diretórios de inclusão, o requisito de C++17 e dependências de linkagem do sistema. Use o alvo importado ao configurar seu host.

O Core SDK fornece `VeroScript::VeroScript` e `VeroScript::VeroScriptTooling`. Seus alvos importados propagam os requisitos de compilação dos cabeçalhos públicos. O backend JIT é um módulo separado; o Core não exporta `VeroScript::asmjit`. Bibliotecas C++/AOT pertencem ao produto C++ separado. Para um Core SDK implantado pelo instalador, adicione `<install-root>/SDK/Core/<version>` a `CMAKE_PREFIX_PATH`; `<install-root>` é o destino selecionado no assistente. Obtenha os exemplos separadamente; eles não estão incluídos no SDK portátil nem no instalador atual.

<a id="linux-package-manager-prerequisites"></a>

Ao usar o pacote CMake `VeroScriptPackageManager` instalado a partir da distribuição Linux do Core SDK, forneça os cabeçalhos de desenvolvimento e bibliotecas de linkagem do OpenSSL 3 para sua arquitetura de destino. Isso inclui o exemplo oficial `EmbedMinimal` quando ele habilita o alvo PackageManager. No AlmaLinux ou RHEL, instale `openssl-devel`. Para uma instalação do OpenSSL em um local não padrão, defina `OPENSSL_ROOT_DIR` para seu prefixo de instalação.

## Usar o C++ SDK pelo CMake

O C++ SDK é um produto separado, mas sua biblioteca estática e o Core SDK compartilham uma única ABI pública em C++. Adicione tanto a raiz correspondente do Core SDK quanto o diretório `Runtime` do produto C++ a `CMAKE_PREFIX_PATH`:

```cmake
find_package(VeroScriptCpp 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(my_host PRIVATE VeroScript::VeroScriptCpp)
```

`VeroScriptCppConfig.cmake` solicita a versão exata do Core SDK registrada quando o pacote C++ foi compilado e verifica o identificador de compilação SHA-256 da biblioteca Core. Essa versão do Core pode diferir da versão do produto C++. Use a dependência do Core registrada no manifesto de lançamento do C++; números de versão coincidentes por si sós não garantem compatibilidade de compilação. Adicione `<cpp-package>/Runtime` para um pacote portátil ou `<install-root>/SDK/Cpp/<version>/Runtime` para o layout padrão do instalador. Solicite `COMPONENTS Tools Aot` quando esses componentes opcionais estiverem instalados.

Use um conjunto compatível de Core SDK e C++ SDK por diretório de compilação do CMake. Ao trocar para outro build de SDK, configure um diretório de compilação limpo com os novos prefixos de SDK.

As ferramentas do Core SDK descobrem `assets/stdlib` e `assets/localization` empacotados relativamente a `bin`. Para executar um exemplo de uma distribuição Resources obtida separadamente, substitua o caminho absoluto abaixo pelo seu local real:

```powershell
.\bin\veroscript.exe --bc-cache=off 'D:\Packages\Resources\Scripts\examples\standard_library_algorithms.vs'
```

Quando o pacote C++ desktop inclui a biblioteca compartilhada opcional, o diretório `Runtime` de C++ também serve como prefixo para o [host C++ compartilhado](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/embedding.md#shared-cpp-host). Verifique no pacote a exportação CMake de host compartilhado antes de escolher esse caminho de integração.

## Documentação e exemplos offline

Obtenha separadamente a distribuição Resources correspondente. Abra `Resources/Docs/README.md`, escolha um idioma e siga os links relativos para a referência, tutoriais e notas de lançamento. Um ZIP autônomo de documentação usa `docs/README.md` dentro do pacote extraído. Resources também fornece exemplos de scripts em `Resources/Scripts/examples`. Arquivos de SDK e instaladores atuais não incluem componentes de documentação/exemplos. Referências online de código-fonte exigem acesso à rede; exemplos podem exigir o SDK correspondente e suas dependências.

## Idioma do instalador

O instalador oferece inglês, alemão, espanhol, francês, italiano, japonês, coreano, português, russo, chinês simplificado e chinês tradicional. Escolha um idioma na janela ou passe `--language` na inicialização. Inicialmente, ele segue o idioma da interface do sistema e usa inglês quando nenhum idioma compatível corresponde. Isso controla a interface do instalador; use `--lang` na CLI ou as APIs de idioma do SDK separadamente para diagnósticos de scripts. Neste exemplo para Windows, substitua o caminho e a versão do instalador pelo seu arquivo baixado:

```powershell
& 'D:\Downloads\VeroScriptRuntimeInstaller-0.7.1-win-x64.exe' --language en-US
```

## Instalação no Linux/macOS

No Linux, extraia o instalador `.tar.gz` correspondente a `linux-x64` ou `linux-arm64` e execute seu programa. No macOS, abra o `.dmg` correspondente a `macos-x64` ou `macos-arm64` e inicie o `.app` do instalador dentro dele. É necessário um ambiente gráfico de área de trabalho. Reparo e desinstalação aceitam as mesmas opções de registro que no Windows. Os exemplos abaixo usam Linux; no macOS, defina `installer` como o `<installer>.app/Contents/MacOS/VeroScriptInstaller` original e omita `chmod` para um aplicativo em uma imagem de disco somente leitura. Substitua todos os caminhos de exemplo pelos seus próprios. Preserve as permissões de execução ao extrair arquivos portáteis de Runtime/SDK. Extraia ambos os arquivos juntos caso o arquivo inclua `VeroScriptInstaller.Payload.zip`.

Escolha uma operação abaixo. Substitua os caminhos de exemplo do instalador e do registro pelos seus próprios. Cada comando abre sua respectiva janela e só é executado após confirmação.

Somente reparo:

```bash
installer="$HOME/Downloads/VeroScriptRuntimeInstaller-0.7.1-linux-x64"
record="$HOME/Apps/VeroScript/Runtime/0.7.1/.veroscript-install.json"
chmod +x "$installer"
"$installer" --repair-record "$record"
```

Somente desinstalação:

```bash
installer="$HOME/Downloads/VeroScriptRuntimeInstaller-0.7.1-linux-x64"
record="$HOME/Apps/VeroScript/Runtime/0.7.1/.veroscript-install.json"
chmod +x "$installer"
"$installer" --uninstall-record "$record"
```

## Avisos de licença

A [licença MIT](../../../../../LICENSE) completa do projeto está incluída nesta documentação. Os avisos de dependências do instalador estão disponíveis por meio do instalador baixado. Execute qualquer uma das opções de aviso isoladamente; ela imprime o aviso original e encerra sem abrir a janela de instalação. Substitua o caminho de exemplo pelo seu arquivo baixado. O texto do aviso mantém seu idioma original; `--language` seleciona separadamente o idioma da interface de instalação.

O exemplo usa UTF-8 temporariamente para que os caracteres do aviso sejam exibidos corretamente no Windows PowerShell 5.1 e, em seguida, restaura a codificação original do terminal.

```powershell
$installer = 'D:\Downloads\VeroScriptRuntimeInstaller-0.7.1-win-x64.exe'
$noticeEncoding = [Console]::OutputEncoding
try {
	[Console]::OutputEncoding = [Text.UTF8Encoding]::new($false)
	& $installer --license | Out-Host
	& $installer --third-party-licenses | Out-Host
}
finally
{
	[Console]::OutputEncoding = $noticeEncoding
}
```

<a id="file-associations"></a>

## Associações de arquivo no Windows

Quando um instalador para Windows inclui o Runtime e os ícones correspondentes, selecionar o Runtime habilita opções de associação de arquivo. Uma nova instalação as deixa desativadas. Registre `.vs` e/ou `.vsapp` para executar com esse Runtime, ou solicite apenas o ícone de `.vspkg`. Abrir um `.vs` ou `.vsapp` associado o executa; a opção `.vspkg` não executa nem instala um pacote.

O registro adiciona um manipulador por usuário e ícones. Escolha o aplicativo padrão você mesmo nas Configurações do Windows; registrar um manipulador não define o padrão do sistema. A ação opcional de configurações solicita essa página após uma instalação bem-sucedida, e a página de resultados informa se ela não pôde ser aberta ou se o registro ficou incompleto. O Windows pode exibir o ícone do aplicativo padrão selecionado por você.

Atualizações reutilizam as escolhas de associação registradas, a menos que você as edite. Desmarcar uma opção, reparar, reverter e desinstalar preservam registros não relacionados e edições posteriores do usuário; apenas valores inalterados pertencentes a esta instalação podem ser removidos ou restaurados. Outras plataformas e pacotes sem os arquivos obrigatórios do Runtime não oferecem essas opções.

O ícone de `.vspkg` só é adicionado quando nenhum ícone já está registrado. Desmarcar a opção de aplicativo padrão apenas cancela a solicitação de Configurações desta operação; ela não redefine uma escolha já confirmada no Windows. A desinstalação não edita registros protegidos de aplicativo padrão nem garante a restauração de um padrão anterior. Registros antigos sem propriedade de associação não executam limpeza de associações.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
