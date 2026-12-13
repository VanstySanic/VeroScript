# 21: Instalar um pacote de extensão local

Use um Runtime desktop com gerenciamento de pacotes habilitado. Trabalhe em uma pasta de lição vazia. Este exercício permanece offline e não requer um registro.

## 1. Crie os arquivos

Salve o manifesto do pacote como `library/veroscript-package.json`, seu módulo como `library/scripts/math.vs`, o manifesto do projeto como `app/veroscript-project.json` e a entrada como `app/main.vs`. Mantenha a relação de diretórios mostrada pela dependência de arquivo.

### library/veroscript-package.json

```json
{
	"format": "veroscript-package",
	"formatVersion": "0.2.1",
	"name": "demo-math",
	"version": "0.1.1",
	"entries": {
		"modules": {
			"demo/math.vs": "scripts/math.vs"
		}
	}
}
```

### library/scripts/math.vs

```VeroScript
export int answer()
{
	return 42;
}
```

### app/veroscript-project.json

```json
{
	"format": "veroscript-project",
	"formatVersion": "0.1.1",
	"name": "demo-app",
	"version": "0.1.1",
	"dependencies": {
		"demo-math": {
			"version": "0.1.1",
			"archive": "../demo-math-0.1.1.vspkg"
		}
	}
}
```

### app/main.vs

```VeroScript
import "demo/math.vs";
int main()
{
	print(answer());
	return 0;
}
```

## 2. Empacote, instale e execute

Execute estes comandos a partir da pasta da lição. O script final imprime `42`; `install`/`list`/`verify` imprimem seus próprios resultados antes dele. O sufixo do arquivo identifica uma distribuição de instalação ZIP, não um `.vslib`.

```sh
veroscript pack ./library --output ./demo-math-0.1.1.vspkg
veroscript install --path ./app --offline
veroscript list --path ./app --json
veroscript verify --path ./app
veroscript --backend=vm --path ./app ./app/main.vs
```

## 3. Inspecione e altere

`pack` nunca sobrescreve uma saída existente. Mova o arquivo antigo da lição para outro nome antes de empacotar novamente no caminho original.

Altere `answer()` para `43` e empacote novamente. O snapshot imutável já instalado continua retornando `42` até você executar `install` novamente. `--locked` detecta um arquivo alterado em vez de aceitar novos bytes silenciosamente. Restaure ou gere novamente o lock pretendido ao alterar fontes.

## 4. Continue

Uma instalação bem-sucedida não importa módulos automaticamente: `main.vs` importa explicitamente `demo/math.vs`. Dependências exclusivas de compilação não pertencem à implantação em tempo de execução. Não exclua arquivos de recibo/lock nem edite conteúdo instalado para atualizar um pacote.

[Referência](../../../../../VeroScriptPackageManager/Resources/Docs/User/pt-BR/index.md)

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/toolchain/21-package-manager.md) · [de-DE](../../de-DE/toolchain/21-package-manager.md) · [es-ES](../../es-ES/toolchain/21-package-manager.md) · [fr-FR](../../fr-FR/toolchain/21-package-manager.md) · [it-IT](../../it-IT/toolchain/21-package-manager.md) · [ja-JP](../../ja-JP/toolchain/21-package-manager.md) · [ko-KR](../../ko-KR/toolchain/21-package-manager.md) · [pt-BR](21-package-manager.md) · [ru-RU](../../ru-RU/toolchain/21-package-manager.md) · [zh-CN](../../zh-CN/toolchain/21-package-manager.md) · [zh-TW](../../zh-TW/toolchain/21-package-manager.md)
