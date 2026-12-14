# Contrato de compilação e bundle do instalador

## Produtos de compilação

O aplicativo e a ferramenta do Instalador têm como alvo o .NET 10 e consomem `VeroScriptInstaller.Core`. O aplicativo gráfico incorpora seus catálogos de localização como recursos e normalmente carrega o bundle como conteúdo autoextraível no executável. A ferramenta compila ou inspeciona o arquivo de bundle sem o host gráfico.

Todos os comandos abaixo são executados a partir da raiz do repositório. Compile e execute o executável de regressão do instalador com:

`VeroScriptInstaller/global.json` seleciona o SDK do .NET `10.0.100` com roll-forward `latestFeature`. Inicie os trechos a partir da raiz do repositório; o comando `Push-Location` faz a resolução do SDK usar o diretório do instalador.

```powershell
Push-Location VeroScriptInstaller
try
{
	dotnet build App/VeroScriptInstaller.csproj -c Release -warnaserror
	dotnet build Tool/VeroScriptInstaller.Tool.csproj -c Release -warnaserror
	dotnet run --project Tests/VeroScriptInstaller.Tests.csproj -c Release
}
finally
{
	Pop-Location
}
```

O projeto `Tests` é um executor de testes em console; use `dotnet run`, e não um resultado presumido de descoberta de `dotnet test`. Compilar apenas `App` não incorpora um payload de lançamento; use um script de empacotamento para gerar o instalador distribuível.

## Lançamento completo para Windows

O pipeline completo oferece suporte a `Release` para `win-x64` e `win-arm64`. Ele exige CMake, uma instalação compatível do MSVC, SDKs do .NET 8/9 para o conjunto completo de produtos, Node.js/npm, dependências de testes Web e Emscripten para recompilar WebAssembly. Prepare as dependências de testes Web com `npm ci` em `Extensions/Platform/WebAssembly/VeroScriptWebAssembly`; testes rápidos (smoke tests) de navegador também exigem um navegador disponível (por exemplo, Playwright Chromium).

```powershell
.\Resources\Tools\Packaging\package-veroscript-all.ps1 `
  -ConfigurePreset windows-msvc-vs2026 -Runtime win-x64
```

Para Windows ARM64, use `-Runtime win-arm64` com um preset correspondente, como `-ConfigurePreset windows-msvc-vs2026-arm64`, e instale as ferramentas MSVC ARM64 e o Windows SDK. A publicação completa executa verificações de execução nativa, incluindo a matriz de wheels Python, portanto use um host Windows ARM64 nativo com todos os interpretadores CPython ARM64 necessários. A compilação cruzada de artefatos nativos em x64 não conclui essas verificações. `win-arm64` denota ARM64 nativo, não ARM64EC nem x64 emulado.

Selecione o preset correspondente ao Visual Studio ou omita-o para seleção automática. `-OutRoot` usa `Release` como padrão. Consulte [lançamentos por produto](release-layout.md) para versões independentes, layout de saída, manifestos e publicação.

`-SkipBuild` pula a recompilação de saídas nativas e Web, mas ainda publica os aplicativos/instaladores gerenciados e valida o SDK WebAssembly preparado. Use-o apenas quando houver certeza de que essas saídas nativas/Web existentes correspondem ao código-fonte e à configuração pretendidos. Isso não constitui uma verificação de compilação limpa. O lançamento normal contém:

- Arquivos compactados e instaladores nos diretórios de versão separados de Runtime, CoreSDK, Interop, Cpp, CSharp, Python e WebAssembly.
- Símbolos nativos comuns em CoreSDK e recursos soltos em Resources.
- Manifestos/checksums de destino por produto e índices de coleção.

Os artefatos usam `Release/<business-route>/<target>/<version>/`, com `archives/`, `sdks/`, `packages/`, `installers/` e `symbols/` criados conforme necessário dentro de cada versão. Distribuições compartilhadas usam `any`; SDKs WebAssembly usam `wasm32`. Intermediários de compilação permanecem em `build/` e `.tmp/`. Consulte [regras de publicação](release-layout.md) para bloqueio, limpeza de versões e reversão.

## Dependências de runtime nativo no Windows

O empacotamento MSVC Release instala as DLLs redistribuíveis da toolchain selecionada por meio de `vs_install_windows_runtime`. O componente `VeroScriptWindowsRuntime` fornece a raiz do Runtime; Interop, ferramentas C++ e Python usam seus componentes de instalação correspondentes. A montagem do pacote também coloca as DLLs ao lado dos pontos de entrada nativos nos layouts de SDK e de runtime gerenciado. Use os arquivos redistribuíveis da toolchain, não DLLs copiadas de diretórios do sistema; debug CRT e Universal CRT não são empacotados.

O verificador de lançamento confere a arquitetura nativa e exige `msvcp140.dll` e `vcruntime140.dll` ao lado de cada ponto de entrada nativo distribuído, além de `vcruntime140_1.dll` para destinos x64. O ARM64 usa seu CRT nativo e exclui a `vcruntime140_1.dll` de x64 fornecida no componente redistribuível ARM64. Ele também exige `licenses/MicrosoftVisualCpp/NOTICE.txt` nesse diretório. Preserve o arquivo de origem `Resources/Tools/CMake/WindowsRuntimeNotice.txt` como um aviso de terceiros separado; a licença MIT do projeto não o substitui. Dependências ausentes falham a publicação, e redistribuíveis MSVC ausentes falham a configuração de wheels no Windows. O Universal CRT continua sendo um pré-requisito do sistema operacional.

## Pré-requisitos de publicação Python

Quando Python for selecionado para um lançamento completo, prepare toda a matriz de interpretadores CPython 3.11–3.15 antes de invocar o pipeline. `-SkipBuild` / `--skip-build` ainda compila e valida os wheels e a distribuição de código-fonte. Consulte o [contrato da matriz Python](../../../../../Extensions/Language/Python/Resources/Docs/Developer/pt-BR/toolchain-and-packaging.md) para seleção de interpretadores, verificação prévia e distinção entre ABIs de wheel e a ABI nativa única do SDK.

## Contrato de entrada de bundle

O manifesto do bundle é a fonte para identidade do produto, plataforma e arquitetura, IDs de componentes, caminhos relativos de arquivos, hashes e componentes selecionáveis do produto. O instalador não deve reconstruir o conteúdo do lançamento a partir da árvore atual do repositório durante a instalação ou o reparo.

Um bundle do instalador é um diretório expandido contendo `manifest.json` e `payload/`. Ele é diferente de um ZIP portátil de runtime/SDK. Compile, verifique e empacote-o com a ferramenta Tool; os nomes `--source-*` devem corresponder ao perfil selecionado:

```powershell
Push-Location VeroScriptInstaller
try
{
	$tool = 'Tool/VeroScriptInstaller.Tool.csproj'
	dotnet run --project $tool -c Release -- build-bundle --output ../.tmp/runtime-installer-bundle --version 0.8.1 --profile runtime --source-runtime D:/Packages/Runtime
	dotnet run --project $tool -c Release -- verify --bundle ../.tmp/runtime-installer-bundle
	dotnet run --project $tool -c Release -- pack-bundle --bundle ../.tmp/runtime-installer-bundle --output ../.tmp/runtime-installer-bundle.zip
}
finally
{
	Pop-Location
}
```

`D:/Packages/Runtime` acima é um espaço reservado para um payload de runtime preparado, incluindo CLI/LSP/DAP obrigatórios, biblioteca padrão e arquivos de localização. Consulte [definições de produto](../../../Examples/Products/README.md) para produtos personalizados e o publicador genérico de produto único.

## Transporte de bundle em arquivo único

`App/InstallerBundleContent.targets` divide `InstallerBundleArchive` em no máximo 32 partes de conteúdo, cada uma com no máximo 1 GiB, nomeadas `VeroScriptInstaller.EmbeddedBundle.zip.0000` e números subsequentes. O publicador de arquivo único inclui essas partes com `IncludeAllContentForSelfExtract`; elas não são downloads separados. Os metadados do assembly registram `VeroScriptInstaller.BundleSha256` para o ZIP completo e `VeroScriptInstaller.BundlePartCount`.

`EmbeddedInstallerBundle` abre as partes extraídas, rejeita links e contagens/tamanhos inválidos, verifica o SHA-256 do ZIP completo e expõe um fluxo com suporte a busca (seekable) sem carregar todo o arquivo em buffer nem copiá-lo para outro ZIP. No Linux, o bundle expandido usa `AppContext.BaseDirectory/VeroScriptInstaller.Unpack`; em outros sistemas, usa `Path.GetTempPath()/VeroScriptInstaller`. A extração do bundle e a validação do manifesto continuam sendo aplicadas. O destino de publicação rejeita um executável de arquivo único ausente ou vazio; essas proteções não comprovam que um instalador grande tenha passado na aceitação do destino.

Falhas normalmente removem o diretório de preparação (staging) pertencente ao lançamento. `-KeepFailedStage` no publicador completo para Windows ou `--keep-failed-stage` no publicador completo para Unix mantém um staging que falhou e imprime seu caminho para diagnóstico. Stagings bem-sucedidos continuam sendo removidos. Arquivos retidos são candidatos; verifique novamente código-fonte, configuração e hashes antes de qualquer reutilização.

## Verificação e assinatura opcional

Um bundle incorporado e um bundle externo devem passar pela mesma validação de manifesto, caminhos, hashes, componentes e plataforma. Uma alteração de compilação que modifique o layout do arquivo compactado, a impressão digital do manifesto ou o esquema do registro de instalação exige atualizar juntos os testes de reparo, realocação, desinstalação e empacotamento.

Alterações na API pública também devem atualizar o contrato de payload do componente. O componente Core atual exige os cabeçalhos públicos guarda-chuva (umbrella), JIT, value e VM; C++ exige seu cabeçalho de sessão e pacote CMake; e o runtime Python para Windows exige seu ponto de entrada de pacote, stub de tipos, marcador `py.typed` e DLL Interop. O verificador final de lançamento verifica adicionalmente os marcadores da API de cache de sessão nos arquivos Core/C++/Interop/Python e tanto nos assemblies soltos quanto nos contidos em NuGet para cada target framework em C#. Ele também exige cada pacote NuGet/símbolos de C#, além de ambas as variantes do SDK WebAssembly e declarações. Essas verificações falham intencionalmente um pacote montado a partir de saídas antigas anteriores à API.

O pipeline de empacotamento executa `--verify-localization` e `--verify-embedded-bundle` no executável produzido, inclusive após a etapa opcional de assinatura. Verifique os códigos de saída: essas opções executam autoverificações, não uma instalação interativa nem um teste manual de aceitação da interface gráfica.

A verificação de localização confere cada catálogo integrado registrado, cada perfil de produto e suas chaves de recurso de componentes, valores não vazios e marcadores de formato correspondentes. Ela também exercita sobreposições externas parciais, troca de idioma para progresso, resultados e falhas comuns, e fallback de escrita chinesa com um conjunto fixo de catálogos. Traduções integradas ausentes não podem passar silenciosamente recorrendo ao fallback para inglês.

As chaves de recurso de localização fazem parte da impressão digital do manifesto. Recompile bundles e executáveis do instalador juntos ao alterá-las. Mantenha o instalador original para reparar uma instalação existente: um pacote recompilado da mesma versão com uma impressão digital diferente é intencionalmente rejeitado para reparo. O modo de atualização normal oferece suporte à instalação do pacote recompilado sobre a mesma versão.

A assinatura é opcional para o lançamento atual. Sem um certificado configurado, os scripts para Windows emitem aviso e continuam. Para optar por assinatura obrigatória posteriormente, configure `VEROSCRIPT_SIGNING_CERTIFICATE_THUMBPRINT` e `VEROSCRIPT_TIMESTAMP_SERVER` e, em seguida, use `-RequireSignedInstallers` para o pipeline completo ou `-RequireSignature` para um script de produto único. Os checksums finais são gerados após a assinatura. O pipeline completo passa `-RequireSignedInstallers` ao verificador final de lançamento; use essa opção lá também ao verificar um lançamento preparado de forma independente. Ela exige que cada instalador publicado tenha status Authenticode igual a `Valid`.

Compile o lançamento completo para Windows manualmente com `Resources/Tools/Packaging/package-veroscript-all.ps1`. Para Linux/macOS, use `Resources/Tools/Packaging/package-veroscript-all.sh` em um host nativo correspondente e valide os diretórios de lançamento de produtos da plataforma selecionada. As verificações isoladas do Windows não certificam saídas Unix. Consulte o [procedimento de validação de lançamento](release-validation.md) para verificações obrigatórias e limites de plataforma, o [guia do usuário](../../User/pt-BR/index.md) para instalação gráfica, reparo e desinstalação, e [automação](automation.md) para comandos de instalação e realocação da ferramenta Tool.

## Lançamentos nativos para Linux/macOS

Lançamentos completos e componentes autônomos seguem as [regras de lançamento por produto](release-layout.md). Arquivos compactados nativos de Runtime/SDK preservam permissões de execução em `.tar.gz`; WebAssembly permanece em ZIP. Instaladores Linux usam `.tar.gz`; instaladores macOS usam `.dmg` contendo um `.app` padrão. Os instaladores são autocontidos. O Linux respeita uma variável `XDG_DATA_HOME` absoluta. A ABI Python e a compatibilidade com Linux dependem do ambiente de compilação registrado.

```bash
bash Resources/Tools/Packaging/package-veroscript-all.sh --target linux-x64
python3 Resources/Tools/Packaging/verify-veroscript-release.py \
  --release-directory Release --target linux-x64
```

`target`: `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`.

Para montagem cross-target de desktop, incluindo `win-x86`, use `Resources/Tools/Packaging/package-veroscript-desktop-cross.py --help` e forneça uma compilação real do destino com dependências correspondentes. A verificação de compilação/arquivo e a aceitação de tempo de execução no destino são registradas separadamente.

## Pacotes de documentação e visualizações integradas

Consulte [Manutenção de documentação — Validação e publicação](../../../../../Resources/Docs/Developer/pt-BR/index.md#integrated-publication-views).

Lançamentos completos publicam a visualização de Usuário por meio de Resources em `Resources/Docs/`, ao lado de `Resources/Scripts` e `Resources/Assets`. Arquivos compactados e instaladores atuais de Runtime/SDK/extensões omitem documentação autoral e exemplos. Leia `release-layout.md` no guia do desenvolvedor do Instalador para a política de payload.

Guias de entrada compartilhados, Visão Geral, Padrões e Tutoriais permanecem em `Resources/Docs`; originais detalhados ficam em `Resources/Docs` de cada módulo. A publicação monta e verifica uma coleção temporária `.tmp/docs-collection-*` e depois a remove. Nenhuma coleção gerada é mantida nos arquivos de origem de Docs.

## Avisos de licença incorporados

O projeto Core incorpora o arquivo completo `LICENSE` do repositório e `VeroScriptInstaller/Resources/Licenses/THIRD-PARTY-NOTICES.txt`. `App` e `Tool` aceitam `--license` ou `--third-party-licenses` como um único argumento autônomo e encerram antes da inicialização da interface gráfica ou do bundle. Esses avisos são texto original de recurso, não catálogos de localização; não os traduza nem os encurte. Os publicadores para Windows e Unix comparam as saídas de ambos os comandos com os avisos de origem antes de publicar um instalador. Atualize as [fontes de avisos e registro de manutenção](../../../Licenses/README.md) quando houver alterações de dependências, recompile o executável e execute novamente ambas as verificações de avisos. Um instalador mais antigo mantém seus avisos incorporados anteriores.

A criação de produtos personalizados usa a ferramenta Tool com `--definition`; o publicador PowerShell de produtos exige um nome de produto VeroScript configurado. `InstallerProductDefinition.ReleaseGroup` (JSON `releaseGroup`) igual a `Modules` rejeita a criação de novos instaladores/bundles. Consulte o guia de definição de produto para um exemplo completo de payload personalizado e a política separada de arquivos de módulos.

- [Layout de lançamento e regras de publicação](release-layout.md)

<a id="publication-paths"></a>

`veroscript_business_release.guard_tree` rejeita raízes e entradas de publicação que sejam links. Somente no macOS, permite `/tmp`, `/var` e `/etc` pertencentes ao root como ancestrais quando seus destinos resolvidos forem exatamente `/private/tmp`, `/private/var` e `/private/etc`. Isso permite caminhos temporários comuns de publicação sem permitir uma raiz de saída vinculada nem links dentro da coleção publicada. Preserve a distinção entre ancestral e raiz ao alterar verificações de caminhos.

## Downloads de instalador autônomo

Use `package-veroscript-installer.ps1` para um instalador Runtime do Windows e `package-veroscript-installer.sh` em um host Linux ou macOS correspondente. Com a saída gerenciada padrão, o arquivo de origem do Runtime é lido de `Release/Runtime/<target>/<version>/archives/`. Um payload expandido preparado pode ser fornecido por meio de `-RuntimePackageDir` ou `--runtime-package-dir`. Os nomes de download seguem `VeroScript<business>Installer-<version>-<target>` com `.exe` no Windows, `.tar.gz` no Linux e `.dmg` no macOS. O Linux publica um arquivo contendo o executável e o macOS publica uma imagem de disco contendo o aplicativo. Siga a [validação de downloads do instalador](release-validation.md#installer-download-validation) para a auditoria do payload incorporado. Downloads grandes no Linux podem adicionar o ZIP adjacente fixo, verificado em relação ao SHA-256 no assembly do instalador.

## Entradas de ícone de executáveis Windows

Compilações Windows de `veroscript`, `veroscript-runtime`, `veroscript-launcher`, `veroscript-lsp` e `veroscript-dap` incorporam `Resources/Assets/icons/veroscript-icon.ico` por meio do auxiliar CMake de origem `vs_use_product_icon`. As declarações de alvos CLI optam por isso com `PRODUCT_ICON`. Esses alvos executáveis exigem a linguagem RC e um compilador de recursos do Windows. O projeto raiz descobre e habilita RC quando disponível. Um projeto pai que reutilize o auxiliar de origem deve habilitar RC para seus alvos executáveis Windows. Perfis somente biblioteca podem configurar sem RC.

Alterações no ICO exigem recompilar os executáveis afetados. `VeroScriptProductIcon.rc.in` registra o SHA-256 do ícone para que alterações geradas na entrada RC também acionem recompilações incrementais no Visual Studio. Mantenha flags de C/C++ isoladas de RC. O aplicativo Instalador consome separadamente o ICO e o PNG de 256px por meio de seus recursos de projeto, e o bundle do instalador macOS usa ICNS. O [guia de ativos](../../../../../Resources/Assets/icons/README.md) detém os detalhes de geração e formato. `python Resources/Tools/Packaging/veroscript_icons.py check --require-tracked` verifica os arquivos de origem mantidos. Auditorias de lançamento podem ler grupos de ícones PE do Windows e comparar seus quadros com o ICO mantido em qualquer host de compilação, sem iniciar o executável de destino. Registre separadamente a apresentação real no shell e a aceitação na plataforma de destino.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/build-and-bundle.md) · [de-DE](../de-DE/build-and-bundle.md) · [es-ES](../es-ES/build-and-bundle.md) · [fr-FR](../fr-FR/build-and-bundle.md) · [it-IT](../it-IT/build-and-bundle.md) · [ja-JP](../ja-JP/build-and-bundle.md) · [ko-KR](../ko-KR/build-and-bundle.md) · [pt-BR](build-and-bundle.md) · [ru-RU](../ru-RU/build-and-bundle.md) · [zh-CN](../zh-CN/build-and-bundle.md) · [zh-TW](../zh-TW/build-and-bundle.md)
