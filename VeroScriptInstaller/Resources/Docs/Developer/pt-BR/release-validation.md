# Procedimento de validação de lançamento

Esta página segue o único [padrão de empacotamento e publicação](../../../../../Resources/Docs/Standards/pt-BR/PACKAGING.md). Não ofereça suporte nem converta layouts antigos. Remova saídas antigas de `Release` e candidatos obsoletos e, em seguida, recompile sob as novas regras. As versões dos produtos são definidas pelo registro de lançamentos.

<a id="release-source-preparation"></a>

## Preparar o código-fonte do lançamento

Antes de publicar, revise `git status --short` e `git diff --cached --stat`. Verifique se a revisão do código-fonte contém o código necessário, cabeçalhos públicos, recursos, testes, exemplos, documentação, scripts de compilação e empacotamento, fluxos de CI, arquivos de bloqueio de dependências (lockfiles), códigos-fonte terceirizados (vendored) e avisos de licença. O inventário do repositório está descrito em [Layout do código-fonte](../../../../../Resources/Docs/source-layout.md).

Use `.tmp/` para experimentos locais, `build/` para saídas de compilação e `Release/` para coleções de lançamento. Revise [.gitignore](../../../../../.gitignore) e o inventário rastreado porque regras de exclusão mantêm no Git arquivos que já estejam rastreados. Revise interfaces compartilhadas em conjunto com seus consumidores.

Compile e valide o lançamento a partir da mesma revisão confirmada (committed) do código-fonte. O Runtime, os SDKs, os módulos e os produtos de editor possuem versões independentes registradas. Use o [registro de versões](../../../../../Resources/Tools/Packaging/ReleaseVersions.json), o [layout de lançamento](release-layout.md) e as [ferramentas de empacotamento](../../../../../Resources/Tools/Packaging/README.md) para preparar o candidato. Distribua pacotes verificados por meio do GitHub Releases ou dos respectivos registros de pacotes.

## Etapas de validação

Comece a partir do código-fonte/configuração pretendidos e do perfil de destino selecionado. Use [compilação e bundle](build-and-bundle.md) para os pré-requisitos dos produtores. Valide o inventário do candidato e, em seguida, execute os consumidores obrigatórios do destino, aplicativos e verificações do ciclo de vida do instalador. Compilação cruzada por si só não constitui aprovação em tempo de execução. Vincule os resultados exatamente aos hashes finais dos artefatos após assinatura ou outras etapas que alterem bytes.

## Verificações de inventário e do código-fonte atual

Os exemplos a seguir auditam uma coleção existente a partir da raiz do repositório. Substitua `win-x64` pelo destino consumidor real. Um índice compartilhado `any`/`wasm32` isolado não pode comprovar a completude de um lançamento nativo ou móvel.

```text
python Resources/Tools/Packaging/verify-veroscript-release.py --release-directory Release --target win-x64 --require-complete --check-source
```

`--require-complete` verifica o conjunto obrigatório de produtos do destino e rejeita produtos parciais; ele não executa nem certifica aceitação de tempo de execução/dispositivo, interface gráfica, ciclo de vida do instalador, assinatura ou notarização. `--check-source` compara adicionalmente os payloads públicos de origem cobertos pelo verificador com os originais atuais; ele não prova que os binários foram recompilados a partir desse código-fonte. Omita-o apenas ao auditar o contrato registrado de uma coleção válida anterior no novo formato. `--version` exige que cada referência de produto selecionada tenha exatamente aquela versão; não se trata de uma versão comum da coleção.

```powershell
./Resources/Tools/Packaging/verify-veroscript-release.ps1 -ReleaseDirectory Release -Target win-x64 -RequireComplete -CheckSource
```

## Evidências de aceitação e revisão final

Registre `passed`, `failed`, `not-run` ou `not-applicable` com motivos, identidade do código-fonte, ferramentas, configuração, identidade do destino/dispositivo e resumos (digests) finais. Mantenha separados os resultados de linkagem cruzada, emulador/simulador, dispositivos físicos, AOT/trimming em C#, aplicativos Python e instalação/reparo/desinstalação do instalador. Ambientes ausentes e artefatos não assinados permanecem como lacunas explícitas. O wrapper para Windows pode impor adicionalmente Authenticode com `-RequireSignedInstallers`; ele não assina instaladores nem substitui verificações de ciclo de vida.

Antes de distribuir payloads, exija uma compilação real bem-sucedida e aprovação nas verificações de payload, identidade de destino, dependências, manifesto e hash. Execute a aceitação de tempo de execução no destino e do ciclo de vida do instalador sempre que disponível e registre falhas ou verificações não executadas como tais; essas lacunas não excluem artefatos válidos já compilados da distribuição. Inspecione os [registros de inventário e aceitação](release-layout.md#release-qualification) para distinguir `complete` de `qualified`. Após a distribuição, verifique novamente o inventário final e os digests; entradas alteradas invalidam as evidências afetadas. Edições exclusivas de padrões executam apenas as verificações de documentação abaixo, sem compilações nem empacotamento de produtos.

```text
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
```

<a id="installer-download-validation"></a>

## Validação estática de downloads do instalador

`veroscript_installer.py` verifica o nome do download selecionado e a arquitetura de destino, lê o bundle de arquivo único do .NET e compara suas partes de conteúdo incorporadas com o SHA-256 do bundle e a contagem de partes do assembly. A montagem cross-target também compara esse digest com o ZIP verificado durante a preparação (staging). A validação no Linux verifica o executável e suas permissões dentro do `.tar.gz`. A validação no macOS verifica o aplicativo e o payload incorporado dentro do `.dmg`. A inspeção de DMG no Windows ou Linux requer o 7-Zip por meio de `VEROSCRIPT_7ZIP` ou do `PATH`. Registre separadamente as verificações de tempo de execução no destino e do ciclo de vida de instalação. Para o layout externo no Linux, ele também exige um membro regular `VeroScriptInstaller.Payload.zip` com modo `0644`, verifica seu SHA-256 em relação ao assembly e valida seu manifesto e inventário.

A verificação estática de download também valida o esquema do `manifest.json` incorporado e confere se seu perfil, ID do produto, versão do produto, plataforma e arquitetura correspondem ao download selecionado.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/release-validation.md) · [de-DE](../de-DE/release-validation.md) · [es-ES](../es-ES/release-validation.md) · [fr-FR](../fr-FR/release-validation.md) · [it-IT](../it-IT/release-validation.md) · [ja-JP](../ja-JP/release-validation.md) · [ko-KR](../ko-KR/release-validation.md) · [pt-BR](release-validation.md) · [ru-RU](../ru-RU/release-validation.md) · [zh-CN](../zh-CN/release-validation.md) · [zh-TW](../zh-TW/release-validation.md)
