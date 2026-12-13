# Lançamentos por produto e versões independentes

Esta página segue o único [padrão de empacotamento e publicação](../../../../../Resources/Docs/Standards/pt-BR/PACKAGING.md). Não ofereça suporte nem converta layouts antigos. Remova saídas antigas de `Release` e candidatos obsoletos e, em seguida, recompile sob as novas regras. As versões dos produtos são definidas pelo registro de lançamentos.

Use a estrutura orientada por produto `Release/<business-route>/<target>/<version>/`. Classifique o conteúdo da versão por finalidade em `archives/`, `sdks/`, `packages/`, `installers/` e `symbols/`. Pacotes compartilhados usam `any`, SDKs WebAssembly usam `wasm32`, e programas nativos mantêm seu sistema operacional/arquitetura reais. O arquivo raiz `release-index.json` aponta para `indexes/<target>.json`; um produto de destino pode referenciar manifestos compartilhados e nativos em conjunto. O padrão define campos completos, propriedade, payload e limpeza de referências.

O registro compartilhado e os scripts de lançamento implementam rotas classificadas, verificações de formato e controle de aceitação. A distribuição exige uma compilação real bem-sucedida e aprovação nas auditorias de payload/inventário. Registre separadamente os resultados de execução no destino e do ciclo de vida do instalador, incluindo falhas ou verificações não executadas. Planejamento puro e verificações estáticas isoladas não fornecem evidência de aceitação de compilação ou de tempo de execução.

Limpe apenas saídas gerenciadas verificadas e dados temporários reproduzíveis sem usuários ativos, protegendo códigos-fonte, credenciais, toolchains úteis e discos. Alterações de formato não migram coleções antigas; atualizações de novas coleções válidas ainda exigem bloqueio, commits recuperáveis, fechamento de referências e hashes. Trabalhos exclusivos de padrões executam verificações de documentação sem empacotamento real.

```text
Release/
  release-index.json
  indexes/<target>.json
  <business-route>/<target>/<version>/
    archives/
    sdks/
    packages/
    installers/
    symbols/
    release-manifest.json
    checksums.txt
```

```text
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
```

Registre os destinos reais de payload em `supportedTargets` e os destinos de lançamento consumidores permitidos em `consumerTargets`. Um SDK `wasm32` pode ser referenciado por índices de hosts nativos. Artefatos compostos nativos/compartilhados mantêm versões reais correspondentes do ecossistema.

Lançamentos incrementais podem manter versões anteriores em um índice de destino ou como dependências de outro produto. Os manifestos de SDK desktop das famílias Json e Network registram o requisito de Core de seus Bindings opcionais como `bindingCoreVersion`. Para um manifesto anterior sem esse campo, o verificador lê o requisito exato de Core a partir da exportação CMake instalada. A publicação e a poda preservam o CoreSDK necessário para o mesmo destino. Quando um ID de build explícito estiver registrado, a verificação também confere esse build.

<a id="sdk-module-versions"></a>

## Versões de produto dos módulos SDK

Compilações desktop completas a partir do código-fonte passam as versões configuradas dos módulos SDK para o CMake. Compilações móveis a partir do código-fonte passam as versões dos módulos SDK selecionados e de suas dependências de módulos empacotadas.

`package-veroscript-modules.py --version` aplica-se aos produtos passados via `--business`, ou à seleção padrão quando `--business` é omitido. Dependências adicionadas automaticamente usam suas próprias entradas em `ReleaseVersions.json` ou o registro completo fornecido com `--versions-file`.

Reutilize apenas compilações produzidas com as versões selecionadas ao usar `--skip-build` ou ao preparar um SDK compilado de forma cruzada. Para configurar uma versão diferente de módulo, use `VS_VEROSCRIPT_<MODULE>_VERSION` com o ID de produto registrado em letras maiúsculas, por exemplo `VS_VEROSCRIPT_RMLUI_VERSION`. Consulte o [requisito de versão de Gui](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Developer/pt-BR/index.md#gui-release-version).

## Pontos de entrada de planejamento e implementação

Execute a partir da raiz do repositório. `configuration` lê versões registradas, rotas, cobertura de produtos e versões de formato; o plano usa as mesmas funções de roteamento sem compilar, preparar ou publicar artefatos. Repita `--target` e `--business` para restringir o plano. Seu campo `indexSelections` pode referenciar manifestos nativos e compartilhados; entradas opcionais e tags de wheel ainda precisam de saídas reais dos produtores.

Para entradas de código-fonte e comandos de compilação, consulte [compilação e bundle](build-and-bundle.md). Para a verificação final de inventário e seus limites, consulte [validação de lançamento](release-validation.md). Os comandos abaixo inspecionam apenas metadados; alterações exclusivas de padrões param após as verificações de documentação acima.

```text
python Resources/Tools/Packaging/veroscript_business_release.py configuration
python Resources/Tools/Packaging/veroscript_release_plan.py --target win-x64 --business Python --business Resources
```

<a id="rebuild-local-resources"></a>

## Recompilar Resources locais não publicados

Execute `veroscript_business_release.py publish` com `--business Resources --rebuild-local-resources`. Use `--candidate` para selecionar um candidato verificado e completo contendo apenas Resources. Passe `--shared-consumer` uma vez para cada outro índice desktop que referencie a versão substituída. O candidato fornece o destino primário.

A transação substitui o payload local e atualiza o índice `any` e os índices desktop consumidores com o novo hash do manifesto. Use uma nova versão de Resources para alterações de conteúdo após a distribuição.

<a id="release-qualification"></a>

## Registros de inventário e aceitação

O campo `complete` do índice de destino descreve o inventário obrigatório de produtos. `qualificationStatus` resume a aceitação registrada; `qualified` exige adicionalmente inventário completo e verificações obrigatórias satisfeitas. Falhas de tempo de execução ou de dispositivo e verificações não executadas não bloqueiam a distribuição de payloads compilados e verificados quanto à integridade. Leia o status registrado antes de afirmar a prontidão do destino; registros ausentes significam `not-recorded`.

Cada entrada de produto pode conter `qualification` com `schemaVersion` 1, vinculada aos caminhos e SHA-256 de seus `manifests[]`. `--records` fornece um objeto JSON mapeando IDs de produtos publicados para objetos com `checks`. Cada verificação tem um `status` real e um `reason` não vazio; `required` é `true` por padrão e `evidenceSha256` é opcional. Uma verificação `build` bem-sucedida e uma verificação `target-runtime` explicitamente obrigatória são indispensáveis. Use resultados reais, incluindo `failed` ou `not-run`; alterações de payload invalidam registros anteriores. O registrador atualiza o índice selecionado e o resumo (digest) raiz sob o bloqueio da coleção.

```text
python Resources/Tools/Packaging/veroscript_qualification.py --repo-root . --release-directory Release --target win-x64 --records .tmp/acceptance-records.json
```

## Verificação prévia de coleção existente

Antes da publicação, índices de destino existentes devem registrar `requiredBusinesses` exatamente conforme definido pelo registro de produtos atual. Se esse conjunto tiver mudado, escolha um novo diretório de saída dedicado e vazio em `.tmp` ou `dist` e recompile a coleção a partir do código-fonte. A saída padrão `Release` é verificada pela mesma checagem prévia. As pré-visualizações de plano incluem todos os destinos desktop e móveis registrados, inclusive `win-x86`, a menos que `--target` restrinja a seleção.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/release-layout.md) · [de-DE](../de-DE/release-layout.md) · [es-ES](../es-ES/release-layout.md) · [fr-FR](../fr-FR/release-layout.md) · [it-IT](../it-IT/release-layout.md) · [ja-JP](../ja-JP/release-layout.md) · [ko-KR](../ko-KR/release-layout.md) · [pt-BR](release-layout.md) · [ru-RU](../ru-RU/release-layout.md) · [zh-CN](../zh-CN/release-layout.md) · [zh-TW](../zh-TW/release-layout.md)
