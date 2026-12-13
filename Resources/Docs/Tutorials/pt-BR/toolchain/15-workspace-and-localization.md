# 15: Configurar opções do projeto e localização de diagnósticos

Use opções da CLI para selecionar caminhos de importação, definições e argumentos de script. Essas configurações da cadeia de ferramentas não alteram a semântica da linguagem VeroScript.

## Prepare os arquivos da lição

Use um Runtime correspondente com sua VM fornecida e recursos de localização. Crie um diretório de lição gravável contendo `main.vs` e os subdiretórios `src`/`shared`. Salve os três arquivos abaixo e execute todos os comandos a partir desse diretório de lição. Os caminhos de importação e definições valem por invocação; eles são repetidos em cada comando que verifica ou executa `main.vs`.

### main.vs

```VeroScript
import "score.vs";

int main(string[] args)
{
#ifdef FEATURE_SCORE
	print("score={}, argc={}", scoreValue(), len(args));
#else
	print("feature disabled");
#endif
	return 0;
}
```

### src/score.vs

```VeroScript
import "settings.vs";

export int scoreValue()
{
	return baseValue() + 2;
}
```

### shared/settings.vs

```VeroScript
export int baseValue()
{
	return 40;
}
```

Com `FEATURE_SCORE=1`, a execução com os argumentos `demo 42` imprime `score=42, argc=2` e retorna zero. Remover a definição seleciona o ramo `feature disabled`. Uma verificação bem-sucedida retorna zero sem chamar `main`.

## Passo 1: configure opções de compilação

Passe caminhos de importação com `-I` e definições com `-D`; repita essas opções para múltiplos valores. A CLI lê suas opções diretamente.

```powershell
veroscript --check -I src -I shared -D FEATURE_SCORE=1 main.vs
```

## Passo 2: escolha um backend de execução

Para esta lição, use a VM fornecida pelo Runtime para que nenhum pacote JIT opcional seja necessário. O comando abaixo passa `demo` e `42` para `main.vs` e preserva a saída comum e o resultado de saída do script. Outras políticas e a seleção de ambiente de módulos são descritas na [referência de backend da CLI](../../../../../VeroScriptCli/Resources/Docs/User/pt-BR/index.md#cli-backend-policy).

```powershell
veroscript --vm-backend=vs-bytecode --backend=vm -I src -I shared -D FEATURE_SCORE=1 main.vs demo 42
```

## Passo 3: verifique antes de executar

Verifique a entrada antes da execução:

```powershell
veroscript --check -I src -I shared -D FEATURE_SCORE=1 main.vs
veroscript -I src -I shared -D FEATURE_SCORE=1 main.vs demo 42
```

`main(string[] args)` recebe argumentos após o caminho do script; o próprio caminho não está em `args`. O código de saída do processo da CLI vem do resultado final de `int main`, `void main` ou `exit(n)`.

## Passo 4: escolha um idioma de diagnóstico

Use `--lang` para selecionar um idioma para uma invocação da CLI:

```powershell
veroscript --lang pt-BR --check -I src -I shared -D FEATURE_SCORE=1 main.vs
veroscript --lang en-US --check -I src -I shared -D FEATURE_SCORE=1 main.vs
```

Você também pode definir `VERO_LANG` para a sessão atual do PowerShell:

O exemplo de variável de ambiente restaura o `VERO_LANG` anterior após a verificação.

```powershell
$tutorialPreviousLanguage = $env:VERO_LANG
try
{
	$env:VERO_LANG = "pt-BR"
	veroscript --check -I src -I shared -D FEATURE_SCORE=1 main.vs
}
finally
{
	$env:VERO_LANG = $tutorialPreviousLanguage
}
```

Tags de idioma são descobertas a partir dos diretórios de catálogo implantados. Traduções ausentes recorrem ao inglês; um valor explícito de `--lang` não suportado é um erro de argumento.
Diagnósticos de declaração do analisador, incluindo declarações inválidas `static class` e `static struct`, usam os mesmos IDs estáveis e catálogos na CLI e no LSP. Use o ID de diagnóstico para lógica de ferramentas; trate a mensagem traduzida como texto de exibição.

## Passo 5: forneça um diretório de localização do projeto

Copie a árvore `localization/` completa da distribuição para o projeto e mantenha sua linha de base `en-US` completa. O layout abaixo mostra o catálogo de linguagem; mantenha também os demais arquivos de catálogo copiados.

```text
localization/
  en-US/
    language.json
    ...
  pt-BR/
    language.json
    ...
```

Selecione a árvore do projeto explicitamente com `VERO_LOCALIZATION_DIR`: catálogos ao lado do executável têm prioridade sobre a descoberta automática no diretório de trabalho. O exemplo restaura a configuração anterior após o comando.

```powershell
$tutorialPreviousLocalization = $env:VERO_LOCALIZATION_DIR
try {
    $env:VERO_LOCALIZATION_DIR = (Resolve-Path ./localization).Path
    veroscript --lang pt-BR --check -I src -I shared -D FEATURE_SCORE=1 main.vs
}
finally
{
    $env:VERO_LOCALIZATION_DIR = $tutorialPreviousLocalization
}
```

`en-US` define a linha de base completa. Outros diretórios BCP 47 canônicos qualificados podem conter apenas arquivos e IDs de mensagens presentes na árvore em inglês. Arquivos ou chaves traduzidas ausentes recorrem ao inglês. Os arquivos devem ser objetos JSON UTF-8 planos com valores string, sem chaves duplicadas e sem conteúdo extra ao final. Para adicionar um idioma, adicione seu diretório canônico e arquivos JSON a esta árvore selecionada.

## Exercícios

1. Remova `-D FEATURE_SCORE=1` de uma execução e observe `feature disabled`; restaure-o e confirme `score=42, argc=2` com `demo 42`.
2. Passe três argumentos para a entrada e imprima-os a partir de `main(string[] args)`.
3. Com a árvore do projeto selecionada, remova `diag.expected_expression` de `pt-BR/language.json`, execute o comando abaixo e confirme que "expected expression" aparece em inglês.

```powershell
$tutorialPreviousLocalization = $env:VERO_LOCALIZATION_DIR
try {
    $env:VERO_LOCALIZATION_DIR = (Resolve-Path ./localization).Path
    veroscript --lang pt-BR -e 'int main() { return +; }'
}
finally
{
    $env:VERO_LOCALIZATION_DIR = $tutorialPreviousLocalization
}
```

[Referência da CLI](../../../../../VeroScriptCli/Resources/Docs/User/pt-BR/index.md) · [Localização](../../../../../VeroScript/Resources/Docs/User/pt-BR/localization.md)

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/toolchain/15-workspace-and-localization.md) · [de-DE](../../de-DE/toolchain/15-workspace-and-localization.md) · [es-ES](../../es-ES/toolchain/15-workspace-and-localization.md) · [fr-FR](../../fr-FR/toolchain/15-workspace-and-localization.md) · [it-IT](../../it-IT/toolchain/15-workspace-and-localization.md) · [ja-JP](../../ja-JP/toolchain/15-workspace-and-localization.md) · [ko-KR](../../ko-KR/toolchain/15-workspace-and-localization.md) · [pt-BR](15-workspace-and-localization.md) · [ru-RU](../../ru-RU/toolchain/15-workspace-and-localization.md) · [zh-CN](../../zh-CN/toolchain/15-workspace-and-localization.md) · [zh-TW](../../zh-TW/toolchain/15-workspace-and-localization.md)
