# Python BindGen

`VeroScriptPythonBindGen` converte declarações do subconjunto tipado suportado
de Python em JSON do Binding Catalog v1. Ele lê o código-fonte estaticamente;
não importa módulos, não executa decoradores nem constrói objetos Python. O
catálogo descreve uma superfície de host e não é uma implementação em tempo de
execução.

## Declarações suportadas

A superfície inicial de vinculação inclui funções públicas, classes,
dataclasses, enums `IntEnum` e `IntFlag`, campos de instância anotados,
construtores, métodos de instância/estáticos/de classe e propriedades. Classes e
dataclasses Python são representadas como classes de host porque instâncias
Python têm semântica de referência. Campos anotados produzem um getter ativo e,
a menos que desabilitado pela definição gerada, um setter de propriedade.

Assinaturas dinâmicas ou sem tipagem, variádicos, argumentos padrão, globais de
módulo, herança não suportada e anotações de tipo não representáveis falham de
forma fechada. O catálogo gerado deve conter todo enum referenciado e seus
valores subjacentes. Em tempo de execução, `bind_module` e `bind_modules` exigem
que a classe enum fornecida derive de `IntEnum` ou `IntFlag`; um `Enum` comum é
rejeitado. Os membros e valores inteiros do enum em tempo de execução devem
corresponder exatamente ao catálogo. Descritores de membros também devem
corresponder ao catálogo: um método de instância deve continuar sendo um método
de instância, e uma declaração `staticMethod` deve continuar sendo um método
estático ou de classe. Declarações obsoletas ou incompatíveis falham antes que a
sessão seja modificada.

A implementação em tempo de execução é registrada separadamente por meio das
APIs de host de `VeroScriptPython`.

## Comando de arquivo único

```powershell
python -m veroscript_python_bindgen host_api.py `
  --module-name host `
  --catalog host.bindings.json `
  --api-reference host.vs.txt `
  --validate `
  --veroscript veroscript
```

`--validate` solicita à CLI do VeroScript que valide o catálogo gerado.
`--api-reference` emite uma referência legível para humanos; ela não é compilada
como implementação. O catálogo ainda é obrigatório mesmo quando apenas uma
referência é solicitada. `--timeout <seconds>` limita a validação externa e deve
ser um número positivo finito.

## Comando de projeto

```powershell
python -m veroscript_python_bindgen package/models.py package/service.py `
  --project-root . `
  --output-dir generated/bindings `
  --validate `
  --veroscript veroscript
```

`--output-dir` seleciona o modo de projeto, inclusive para uma única entrada.
Múltiplas entradas o exigem. `--project-root` e `--manifest` são válidos apenas
no modo de projeto; `--manifest` substitui o caminho de saída do manifesto. O
modo de projeto não pode ser combinado com `--catalog`, `--api-reference` ou
`--module-name`. As saídas são preparadas em conjunto com reversão de melhor
esforço; mantenha o manifesto com seu catálogo e referências correspondentes.

O modo de projeto emite um `bindings.json` mesclado, uma referência de API por
entrada e `bindgen.manifest.json` usando gravações preparadas com reversão de
melhor esforço. Referências tipadas entre módulos são resolvidas em relação ao
conjunto mesclado de declarações antes da validação do catálogo. Use o manifesto
com os mesmos arquivos gerados; não trate referências por entrada como catálogos
separados.

## Limite da biblioteca e confiança

A API da biblioteca inclui `generate_bindings`, `generate_bindings_from_source`,
`generate_bindings_from_file`, `generate_binding_project`, `validate_catalog`,
`bind_module` e `bind_modules`. Os dois auxiliares de vinculação exigem módulos
que o aplicativo tenha importado explicitamente; o BindGen nunca importa
entradas analisadas. Use `bind_module` para um módulo de origem e `bind_modules`
para um catálogo de projeto mesclado. A vinculação de projeto verifica se cada
proprietário do catálogo tem um módulo fornecido e, em seguida, registra todos
os tipos de host antes das assinaturas de membros entre módulos. Use os
diagnósticos retornados antes de publicar artefatos. Um catálogo pode expor
nomes sintaticamente válidos, mas ainda falhar em tempo de execução se o módulo
fornecido não prover a implementação correspondente. `bind_module` e
`bind_modules` não importam módulos para você: importe os módulos exatos no
aplicativo e vincule-os explicitamente. `bind_modules` verifica a cobertura
completa do projeto antes de alterar a sessão.

Quando módulos de projeto declaram o mesmo nome de tipo, use anotações
qualificadas como `models.Item`. Nomes simples ambíguos são rejeitados,
incluindo nomes de alias escalares como `Int8`. Tipos declarados no módulo atual
têm precedência sobre aliases folha do projeto e aliases escalares.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/bindgen.md) · [de-DE](../de-DE/bindgen.md) · [es-ES](../es-ES/bindgen.md) · [fr-FR](../fr-FR/bindgen.md) · [it-IT](../it-IT/bindgen.md) · [ja-JP](../ja-JP/bindgen.md) · [ko-KR](../ko-KR/bindgen.md) · [pt-BR](bindgen.md) · [ru-RU](../ru-RU/bindgen.md) · [zh-CN](../zh-CN/bindgen.md) · [zh-TW](../zh-TW/bindgen.md)
