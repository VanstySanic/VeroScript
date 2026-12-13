# Pacotes e distribuição

O VeroScript usa formatos de pacote separados para aplicações executáveis e bibliotecas importadas por outros scripts:

| Formato | Finalidade |
| --- | --- |
| `.vsapp` | Pacote de aplicação executável. |
| `.vslib` | Pacote de biblioteca binária importado por outros scripts. |
| `.vsbc` | Arquivo de cache de bytecode, não é um pacote de distribuição. |
| `.vspkg` / `.zip` | Distribuição de instalação ZIP com um `veroscript-package.json` na raiz; ambos os sufixos não diferenciam maiúsculas de minúsculas. |

## Compilando um pacote de aplicação

Use `--emit-package` para selecionar o arquivo de saída:

```powershell
veroscript --emit-package DemoApp.vsapp main.vs
```

Um pacote de aplicação normalmente contém seu módulo de entrada e suas dependências de módulo. Execute-o com:

```powershell
veroscript DemoApp.vsapp
```

## Compilando um pacote de biblioteca

Um código-fonte de biblioteca deve exportar explicitamente sua API pública e normalmente não fornece um ponto de entrada de aplicação:

```powershell
veroscript --emit-package DemoLibrary.vslib package_library.vs
```

Outros scripts importam a biblioteca com a sintaxe comum de `import`:

```VeroScript
import "DemoLibrary.vslib";
```

Declarações sem `export` permanecem privadas ao módulo e não fazem parte da API do pacote.

## Opções de pacote

| Opção | Finalidade |
| --- | --- |
| `--package-file <file>` | Adiciona um módulo-fonte ao pacote; repetível. |
| `--package-version <N>` | Define a versão do pacote. |
| `--strip-package-debug` | Remove informações de arquivo-fonte e tabela de linhas de depuração. |
| `package inspect <package>` | Inspeciona um pacote `.vsapp` ou `.vslib`. |

```powershell
veroscript package inspect DemoLibrary.vslib
```

## Pacotes de código-fonte e binários

Importe módulos-fonte `.vs` diretamente durante o desenvolvimento e compile bibliotecas para `.vslib` para distribuição. Ambas as formas usam as mesmas regras de visibilidade de módulo, mas um pacote binário deve permanecer compatível com o runtime e os vínculos que o consomem.

## Instalando pacotes de extensão

O gerenciador de pacotes opcional instala no diretório do projeto atual por padrão. `--path` seleciona outro projeto; `--root` seleciona o Runtime/Core SDK verificado desta CLI, e `--root --path` seleciona outra raiz de componente verificada. Caminhos relativos usam o diretório de inicialização do comando. Pacotes de Runtime usam `Packages`; pacotes de projeto/SDK usam `.veroscript/packages`. Executar/verificar/avaliar/REPL descobrem um projeto primeiro e então usam apenas o componente em execução. Não há escopo de instalação de usuário nem mesclagem implícita de ambiente. AOT usa os mesmos seletores dentro de suas capacidades suportadas.

Distribuições de extensão usam dados ZIP padrão com `.vspkg` ou `.zip` (sem diferenciação de maiúsculas/minúsculas). `pack` usa `<name>-<version>.vspkg` por padrão; saída explícita `.zip` é suportada. `install` e `publish` validam o mesmo conteúdo de arquivo e `veroscript-package.json` raiz. Renomear um arquivo corrompido ou inválido não o torna instalável. URLs de download não precisam de sufixo de arquivo; hashes e reutilização de cache offline continuam baseados nos bytes reais.

```sh
veroscript pack ./library
veroscript pack ./library --output ./library.zip
veroscript pack ./library --output ./library-0.1.1.vspkg
veroscript publish ./library-0.1.1.vspkg
veroscript install ./library.vspkg
veroscript install ./library.zip --path "./My App"
veroscript install ./library.vspkg --root
veroscript install ./library.vspkg --root --path "D:/VeroScript/SDK/Core/0.7.1"
veroscript --path "./My App" "./My App/main.vs"
```

[Instalar e gerenciar pacotes de extensão](../../../../../VeroScriptPackageManager/Resources/Docs/User/pt-BR/index.md)

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/packages.md) · [de-DE](../de-DE/packages.md) · [es-ES](../es-ES/packages.md) · [fr-FR](../fr-FR/packages.md) · [it-IT](../it-IT/packages.md) · [ja-JP](../ja-JP/packages.md) · [ko-KR](../ko-KR/packages.md) · [pt-BR](packages.md) · [ru-RU](../ru-RU/packages.md) · [zh-CN](../zh-CN/packages.md) · [zh-TW](../zh-TW/packages.md)
