# Front-end Python

`VeroScriptPythonFrontend` é o front-end estático de declarações compartilhado
pelo gerador de vinculações Python e pelo transpilador de Python para
VeroScript. Ele analisa código-fonte Python tipado sem importar nem executar o
módulo de entrada e emite um modelo de declarações estável pertencente ao
VeroScript.

## Limite e superfície suportada

O front-end registra localizações no código-fonte, informações de módulo e
importação, funções tipadas, classes, dataclasses, enums inteiros, campos
anotados, parâmetros, decoradores, documentação e anotações de tipo
normalizadas. Ele também preserva nomes qualificados e o layout de módulos
relativo ao projeto.

A entrada aceita é deliberadamente mais restrita que o Python. Execução de nível
superior, instruções executáveis não suportadas, instruções aninhadas no corpo
de classes, tipos dinâmicos ou não resolvidos e construções cuja semântica não
possa ser representada pelas ferramentas VeroScript posteriores produzem
diagnósticos. A entrada nunca é importada, portanto a análise não causa efeitos
colaterais no aplicativo.

## Comando de arquivo único

```powershell
python -m veroscript_python_frontend input.py -o input.python-ast.json
```

Use `--module-name` quando o nome lógico de módulo do arquivo-fonte precisar ser
explícito. `--lang` seleciona o idioma dos diagnósticos e `--version` imprime a
versão da ferramenta. A saída é UTF-8 e só é substituída após a análise ser
bem-sucedida.

## Comando de projeto

```powershell
python -m veroscript_python_frontend package/models.py package/service.py `
  --project-root . --output-dir generated/frontend
```

O modo de projeto analisa todas as entradas como um único conjunto de
declarações, preserva o layout de pacotes, resolve declarações entre arquivos e
grava um `*.python-ast.json` por entrada mais `frontend.manifest.json`. Entradas
duplicadas, nomes de módulo duplicados e arquivos fora de `--project-root`
falham antes que qualquer saída seja substituída. `--output-dir` não pode ser
combinado com `-o` ou `--module-name`.

## Limite da biblioteca

A API Python expõe `parse_source`, `parse_file` e `parse_files` junto com
registros de declarações e diagnósticos. Use o front-end quando outra ferramenta
precisar da estrutura; use o BindGen quando o resultado precisar se tornar um
catálogo de vinculações de host, ou o Transpiler quando o próprio código-fonte
precisar se tornar VeroScript.

Os diagnósticos preservam localizações no código-fonte e códigos de diagnóstico
estáveis. A localização usa os catálogos do VeroScript quando disponíveis e
recorre ao texto autoritativo em inglês.

## Fallback de diagnósticos

Use `--lang` para escolher o idioma dos diagnósticos; ele substitui `VERO_LANG`
e a localidade do sistema. Mensagens traduzidas ausentes ou inutilizáveis
recorrem ao inglês. Códigos de diagnóstico e localizações no código-fonte
permanecem iguais em todos os idiomas.

`--lang` aplica-se a mensagens de ferramentas apoiadas pelos catálogos do
VeroScript. Ele não traduz a ajuda ou os erros do analisador de argumentos
`argparse`, nem textos encaminhados pelo Python, pelo sistema operacional ou por
um compilador externo; esses mantêm seu próprio comportamento de idioma.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/frontend.md) · [de-DE](../de-DE/frontend.md) · [es-ES](../es-ES/frontend.md) · [fr-FR](../fr-FR/frontend.md) · [it-IT](../it-IT/frontend.md) · [ja-JP](../ja-JP/frontend.md) · [ko-KR](../ko-KR/frontend.md) · [pt-BR](frontend.md) · [ru-RU](../ru-RU/frontend.md) · [zh-CN](../zh-CN/frontend.md) · [zh-TW](../zh-TW/frontend.md)
