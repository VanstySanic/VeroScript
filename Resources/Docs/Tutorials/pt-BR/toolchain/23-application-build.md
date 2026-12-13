# Compilar uma biblioteca e um aplicativo

Pré-requisitos: uma CLI correspondente com os serviços Build e Application, armazenamento gravável e o exemplo `hello` distribuído. Esta tarefa usa apenas conteúdo de script; nenhuma instalação de provedor nativo ou serviço de rede é necessária.

Substitua `/absolute/hello` por um caminho absoluto no seu sistema; no Windows, por exemplo, `C:/work/hello`.

1. Use o link do manifesto para localizar o exemplo `hello` e copie o diretório inteiro do exemplo para o caminho absoluto gravável escolhido. Mantenha `src` e `package`. Inspecione o plano primeiro e depois compile o destino `application` com o perfil `release`. O build inclui a dependência de biblioteca automaticamente.

   [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)

```sh
veroscript build --path /absolute/hello --profile release --target application --plan --json
veroscript build --path /absolute/hello --profile release --target application
veroscript /absolute/hello/dist/release/portable/application/sample.vsapp
```

2. O plano relata o grafo de dependências sem executar etapas personalizadas. Um build bem-sucedido cria `dist/release/portable/application/sample.vsapp` e o artefato da biblioteca. Executar o aplicativo imprime `result: 42` e retorna `0`. Um plano ou build com falha precisa ser corrigido antes da execução; a geração por si só não estabelece sucesso de execução.

3. Altere a resposta da biblioteca para `43`, obtenha um novo plano e recompile. A saída esperada passa a ser `result: 43`. Não edite o contêiner gerado; mantenha código-fonte e configuração de build como entradas.

[Build](../../../../../VeroScriptBuild/Resources/Docs/User/pt-BR/index.md) · [Application](../../../../../VeroScriptApplication/Resources/Docs/User/pt-BR/index.md)

## Entradas de código-fonte

- [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)
- [src/main.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/main.vs)
- [src/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/library.vs)
- [package/veroscript-package.json](../../../../../VeroScriptBuild/Resources/Examples/hello/package/veroscript-package.json)
- [package/scripts/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/package/scripts/library.vs)

## Fluxo de trabalho de dependências externas bloqueadas

Para empacotar um aplicativo desktop cujas dependências são instaladas na primeira execução a partir de um manifesto bloqueado:

1. Use um destino concreto não portável (`"platform": "host"`) em `veroscript-build.json`, mantenha `veroscript-project.json` e `veroscript.lock` na raiz do projeto e adicione um destino de pacote com `"environment": {"mode": "external", "provision": "locked"}`.
2. Compile o pacote (`veroscript build --path /absolute/project`).
3. Verifique o comportamento somente leitura antes da primeira inicialização (`--check` e `--no-install` encerram com código diferente de zero sem criar `--application-data-root`), depois execute inicialização a frio, inicialização aquecida e exportação manual para Runtime somente consumidor:

```sh
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp
veroscript-runtime --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --offline --no-install --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp

# Pure-consumer Runtime manual export:
veroscript-runtime --export-dependencies /absolute/export-dir /absolute/ext-locked.vsapp
veroscript install --path /absolute/export-dir --locked --offline
veroscript-runtime --path /absolute/export-dir /absolute/ext-locked.vsapp -- arg1
```

Resultados esperados: o primeiro `--check` encerra com código diferente de zero sem gravar em `/absolute/data-root`; a inicialização a frio provisiona o ambiente bloqueado exato e executa o aplicativo; a inicialização aquecida e o segundo `--check` têm êxito sem reinstalar; `--export-dependencies` grava `veroscript-project.json` e `veroscript.lock` para instalação bloqueada offline.

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/toolchain/23-application-build.md) · [de-DE](../../de-DE/toolchain/23-application-build.md) · [es-ES](../../es-ES/toolchain/23-application-build.md) · [fr-FR](../../fr-FR/toolchain/23-application-build.md) · [it-IT](../../it-IT/toolchain/23-application-build.md) · [ja-JP](../../ja-JP/toolchain/23-application-build.md) · [ko-KR](../../ko-KR/toolchain/23-application-build.md) · [pt-BR](23-application-build.md) · [ru-RU](../../ru-RU/toolchain/23-application-build.md) · [zh-CN](../../zh-CN/toolchain/23-application-build.md) · [zh-TW](../../zh-TW/toolchain/23-application-build.md)
