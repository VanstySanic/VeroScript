# Padrões de código Python (Provisório)

Escopo de aplicação: [desenvolvimento e contribuição do projeto VeroScript](README.md).

Python segue os princípios de estrutura, comentários e explicação mínima necessária de [GENERAL.md](GENERAL.md). Como Python não possui chaves nem modificadores de acesso, a ordem de declaração de módulos e classes expressa a hierarquia correspondente.

## Formatação

- Use um Tab real por nível lógico, com largura de exibição padrão de quatro colunas, seguindo as regras de indentação de [GENERAL.md](GENERAL.md).
- [O analisador do Python expande Tabs em limites de oito colunas](https://docs.python.org/3/reference/lexical_analysis.html#indentation), independentemente da largura de exibição do editor. A indentação hierárquica de blocos de código usa uniformemente Tab; durante migrações, preserve os limites originais de blocos de código, sem substituir mecanicamente pela largura visual em tela.
- O corpo de execução de cada `class`, `def`, condicional, loop, `try` e gerenciador de contexto deve ser corretamente indentado; não comprima lógica em instruções compostas de linha única.
- Corpos de execução de `if`, `for`, `while`, `try` e semelhantes devem usar blocos indentados independentes; Python não utiliza a exceção de cláusula de guarda `return` em linha única do C++.
- Ao usar `match` para ramificações estilo `switch`, inclua obrigatoriamente `case _` como ramo padrão; esse ramo deve tratar explicitamente entradas desconhecidas ou não suportadas.
- Importações condicionais ou ramos de versão permanecem na mesma região lógica do código que controlam, sem fragmentar um bloco semântico completo.

## Layout de módulos e tipos

Recomenda-se organizar módulos na seguinte ordem:

1. Docstring do módulo e importações `__future__`;
2. Importações da biblioteca padrão, de terceiros e deste projeto;
3. Constantes, aliases de tipo e protocolos;
4. `Enum`;
5. `dataclass` ou outros tipos de dados;
6. Outros tipos auxiliares;
7. Classes;
8. Funções de módulo e ponto de entrada de linha de comando.

Recomenda-se organizar classes na seguinte ordem:

1. Constantes de classe e tipos de nível de classe;
2. Métodos exigidos por herança/protocolo;
3. `Enum` interno, tipos de dados, outros tipos, classes;
4. `__init__`, construtores alternativos, métodos públicos e propriedades;
5. Métodos auxiliares protegidos e privados;
6. Variáveis de classe; o estado de instância é estabelecido centralmente em `__init__`, sem adicionar atributos dispersos entre métodos.

- Agrupe implementações de múltiplas classes base/protocolos na ordem da lista de herança; quando necessário, use comentários pareados no estilo `#~ Begin <Name> Interface` / `#~ End <Name> Interface` ou comentários curtos mais idiomáticos em Python.
- A nomenclatura segue as convenções do Python: `snake_case` para módulos/funções/variáveis, `PascalCase` para classes, `UPPER_SNAKE_CASE` para constantes e sublinhado inicial para detalhes internos.

## Comentários

- Contratos não óbvios de módulos, classes públicas e funções públicas usam docstrings.
- Explicações locais de motivo usam `#`, sem repetir comentários em variáveis ou funções cujo nome já é claro.
- Anotações de tipo expressam entradas públicas, saídas e estruturas de dados complexas; o nível de rigor pode ser complementado separadamente depois.

## A complementar

Posteriormente podem ser complementadas regras para exceções, E/S de arquivos, caminhos, fronteiras de segurança, framework de testes, ferramentas de formatação e verificação estática de tipos.
