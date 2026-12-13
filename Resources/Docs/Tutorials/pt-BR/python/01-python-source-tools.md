# 01: Construir um pipeline de ferramentas de código-fonte Python

Pré-requisitos: instale os pacotes Python Frontend, BindGen e Transpiler correspondentes e disponibilize `veroscript`. Trabalhe em um diretório gravável contendo seus arquivos tipados suportados `host_api.py`, `app.py`, `package/models.py` e `package/service.py`. Substitua pelos seus próprios caminhos de forma consistente. A vinculação em tempo de execução também requer uma Session configurada do SDK Python; consulte o [guia do SDK Python](../../../../../Extensions/Language/Python/Resources/Docs/User/pt-BR/index.md).

Neste tutorial você levará um pequeno módulo Python tipado pelas três ferramentas de tempo de build: o frontend, o BindGen e o transpiler. O resultado é uma AST de declarações para inspeção, um catálogo de vinculação de host e código-fonte VeroScript validado.

## Passo 1: analise declarações

Comece com um módulo tipado como `host_api.py`. Analise-o sem importar nem executar o módulo:

```powershell
python -m veroscript_python_frontend host_api.py -o generated/host.python-ast.json
```

Abra o JSON e identifique o nome do módulo, funções públicas, classes, campos e localizações de código-fonte. Uma falha de análise é um problema do modelo de código-fonte; não é uma falha de tempo de execução.

## Passo 2: gere um contrato de host

Crie um catálogo e uma referência legível a partir da mesma entrada:

```powershell
python -m veroscript_python_bindgen host_api.py `
  --catalog generated/bindings.json `
  --api-reference generated/host.vs.txt `
  --validate --veroscript veroscript
```

Leia a referência gerada e compare uma função do catálogo com o chamável Python que o host registrará. O catálogo não executa o chamável e não substitui o código de registro do host.

## Passo 3: converta código-fonte Python

Converta um módulo de aplicativo tipado em VeroScript e mantenha o mapa de código-fonte:

```powershell
python -m veroscript_python_transpiler app.py `
  -o generated/app.vs `
  --source-map generated/app.vs.map.json `
  --veroscript veroscript
```

Execute `veroscript --check generated/app.vs` antes de integrar a saída. O transpiler rejeita intencionalmente recursos do Python cuja semântica de inteiros, importações, propriedades, async ou reflexão não pode ser preservada.

## Passo 4: use o modo de projeto

Quando módulos importam uns aos outros, passe todas as entradas juntas:

```powershell
python -m veroscript_python_bindgen package/models.py package/service.py `
  --project-root . --output-dir generated/bindings `
  --validate --veroscript veroscript

python -m veroscript_python_transpiler package/models.py package/service.py `
  --project-root . --output-dir generated/veroscript `
  --veroscript veroscript
```

Mantenha o manifesto gerado e os mapas de código-fonte com as saídas correspondentes. Não misture artefatos de conjuntos de entrada diferentes.

Em tempo de execução, importe os módulos sob controle do aplicativo e vincule o catálogo mesclado em uma única operação:

O trecho de vinculação assume que `session` é uma Session configurada existente, `models` e `service` são objetos de módulo `package.models`/`package.service` importados explicitamente e `project_bindings` é o mapeamento analisado de `generated/bindings/bindings.json` ou o resultado de `generate_binding_project`. As ferramentas de código-fonte não importam esses módulos por você.

```python
from veroscript_python_bindgen import bind_modules

bind_modules(session, (models, service), project_bindings)
```

O auxiliar verifica a cobertura de módulos antes de alterar a sessão e registra todos os tipos do projeto antes de anexar membros que fazem referência através de fronteiras de módulos.

## Passo 5: verifique vinculação e valores em tempo de execução

Use `IntEnum` ou `IntFlag` para um enum que será registrado em tempo de execução; `enum.Enum` simples é rejeitado. Os nomes dos membros do enum em tempo de execução e os valores inteiros devem corresponder exatamente ao catálogo gerado. Da mesma forma, um método de instância no catálogo deve continuar sendo um método de instância quando o módulo for vinculado, e uma entrada `staticMethod` deve continuar sendo estática ou baseada em classe.

O adaptador de valores agora representa explicitamente null de script:

```Python
from veroscript import Value

missing = Value(None)
urgent = Value.priority_queue("int", [3, 1, 2])
```

Atribuir `None` a um valor tipado não anulável gera `TypeError`. Mantenha essas verificações na suíte de testes do host para que um catálogo e seu módulo de runtime não divirjam.

## Exercícios

1. Adicione um `IntEnum` a `host_api.py`. Repita o passo 2 e verifique os nomes dos membros e valores no catálogo.
2. Adicione uma nova atribuição local como `local_score = 1` dentro de uma função em `app.py`. Repita o passo 3 e confirme que o Transpiler relata uma anotação de tipo ausente. Altere para `local_score: int = 1` e execute novamente o mesmo comando.
3. Faça uma importação entre módulos, execute o modo de projeto e inspecione ambos os manifestos.
4. Carregue o catálogo gerado em um host Python e verifique se a implementação registrada corresponde à assinatura gerada.

Em seguida, leia [Python AOT](../../../../../Extensions/Language/Python/Resources/Docs/User/pt-BR/aot.md) se o artefato final dever ser Python autônomo em vez de código-fonte VeroScript.

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/python/01-python-source-tools.md) · [de-DE](../../de-DE/python/01-python-source-tools.md) · [es-ES](../../es-ES/python/01-python-source-tools.md) · [fr-FR](../../fr-FR/python/01-python-source-tools.md) · [it-IT](../../it-IT/python/01-python-source-tools.md) · [ja-JP](../../ja-JP/python/01-python-source-tools.md) · [ko-KR](../../ko-KR/python/01-python-source-tools.md) · [pt-BR](01-python-source-tools.md) · [ru-RU](../../ru-RU/python/01-python-source-tools.md) · [zh-CN](../../zh-CN/python/01-python-source-tools.md) · [zh-TW](../../zh-TW/python/01-python-source-tools.md)
