# Automação do instalador

Para mantenedores e autores de ferramentas de implantação. Execute os comandos da ferramenta Tool a partir de um checkout do código-fonte com o SDK do .NET 10. Um bundle do instalador não é um arquivo portátil do runtime. As operações de usuário final do instalador gráfico estão documentadas no [guia de instalação](../../User/pt-BR/index.md).

## Ponto de entrada para desenvolvimento e automação

A ferramenta Tool usa um bundle expandido do instalador contendo `manifest.json` e `payload/`, e não um arquivo ZIP comum do Runtime. O exemplo a seguir tem como alvo o perfil runtime; `--root` é a raiz do produto:

Este exemplo demonstra um ciclo de vida completo: verificação, instalação inicial, realocação, reparo e desinstalação. Execute apenas as etapas necessárias. Ele seleciona apenas `runtime`, portanto também funciona com um bundle preparado usando apenas `--source-runtime`. Adicione `examples` a `--components` somente se o manifesto do bundle incluir esse componente; durante uma atualização, componentes opcionais omitidos são removidos. `--root` é a raiz do produto, e o componente Runtime é instalado em seu subdiretório `Runtime`.

```powershell
$tool = '.\VeroScriptInstaller\Tool\VeroScriptInstaller.Tool.csproj'
$bundle = 'D:\Bundles\runtime-installer-bundle'
dotnet run --project $tool -c Release -- verify --bundle $bundle
dotnet run --project $tool -c Release -- install --bundle $bundle --root 'D:\Apps\VeroScript' --components runtime
dotnet run --project $tool -c Release -- install --bundle $bundle --root 'D:\Apps\VeroScriptMoved' --existing-record 'D:\Apps\VeroScript\Runtime\0.8.1\.veroscript-install.json' --components runtime
dotnet run --project $tool -c Release -- repair --bundle $bundle --record 'D:\Apps\VeroScriptMoved\Runtime\0.8.1\.veroscript-install.json'
dotnet run --project $tool -c Release -- uninstall --record 'D:\Apps\VeroScriptMoved\Runtime\0.8.1\.veroscript-install.json'
```

`--add-to-path` é uma opção sem valor da ferramenta Tool e deve ser fornecida explicitamente quando desejada. Omiti-la durante uma atualização ou realocação limpa a entrada de `PATH` pertencente à instalação anterior. Downgrades são rejeitados por padrão; adicione `--allow-downgrade` somente quando realmente necessário.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/automation.md) · [de-DE](../de-DE/automation.md) · [es-ES](../es-ES/automation.md) · [fr-FR](../fr-FR/automation.md) · [it-IT](../it-IT/automation.md) · [ja-JP](../ja-JP/automation.md) · [ko-KR](../ko-KR/automation.md) · [pt-BR](automation.md) · [ru-RU](../ru-RU/automation.md) · [zh-CN](../zh-CN/automation.md) · [zh-TW](../zh-TW/automation.md)
