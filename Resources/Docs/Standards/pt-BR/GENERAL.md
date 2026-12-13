# Padrões gerais de código

Escopo de aplicação: [desenvolvimento e contribuição do projeto VeroScript](README.md).

Este arquivo registra apenas regras compartilhadas por todas as linguagens. Indentação, chaves, layout de tipos e detalhes sintáticos específicos de cada linguagem seguem seus respectivos padrões.

## Estrutura e hierarquia

- Agrupe o código por responsabilidade; cada bloco deve expressar um único conceito fácil de nomear, como interfaces herdadas, tipos internos, métodos públicos, métodos auxiliares privados ou dados membros.
- Separe blocos com uma linha em branco. Não substitua uma estrutura clara por linhas em branco consecutivas, linhas divisórias longas ou títulos de região sem significado.
- Escopos aninhados, namespaces, tipos, métodos, condicionais e loops devem refletir a hierarquia real; não sacrifique a clareza hierárquica apenas para comprimir o número de linhas.
- Se uma regra não estiver definida, escolha o estilo consistente existente mais próximo no código, em vez de introduzir um novo estilo em uma alteração.

## Indentação

- Código-fonte próprio mantido manualmente, testes, exemplos e scripts de build/ferramentas usam uniformemente um Tab real por nível lógico, com largura de exibição padrão de quatro colunas; não use apenas espaços no lugar de indentação hierárquica.
- Tabs expressam níveis lógicos; quando quebras de linha exigirem alinhamento de colunas, espaços de alinhamento podem ser usados onde a sintaxe da linguagem permitir, sem misturá-los como indentação hierárquica de blocos de código.
- Requisitos sintáticos da linguagem ou do formato de arquivo têm precedência. [A indentação hierárquica do YAML deve usar espaços](https://yaml.org/spec/1.2.2/#61-indentation-spaces), constituindo uma exceção explícita a esta regra; as regras de análise do Python estão em [PYTHON.md](PYTHON.md).
- Preserve a estrutura documental do Markdown e indente o interior de blocos de código conforme o padrão da linguagem correspondente. Strings, entradas de teste, originais de terceiros e resultados gerados não sofrem conversão mecânica; a formatação de código gerado é ajustada conforme necessário pelo respectivo template.

## Quebras de linha de arquivos

- Arquivos de texto próprios deste repositório usam uniformemente LF (`\n`), incluindo código-fonte, código de teste, exemplos, documentação, configurações e scripts de build/ferramentas; Windows, Linux e macOS seguem a mesma regra no checkout e na edição. A regra de indentação com Tab permanece inalterada.
- `.editorconfig` e `.gitattributes` devem permanecer consistentes; ferramentas geradoras que mantêm arquivos deste repositório devem usar LF explicitamente. Converta apenas terminadores de linha reais, preservando codificação e BOM; preserve especialmente o BOM UTF-8 exigido pelo Windows PowerShell 5.1. Não reescreva escapes `\r\n` em strings, separadores de protocolo, entrada do usuário ou dados literais, nem reduza o suporte da linguagem e das ferramentas para entrada CRLF.
- Originais de terceiros, arquivos de licença/ferramentas de build importados externamente, recursos binários e fixtures sensíveis a bytes não participam de conversão mecânica, preservando seu conteúdo e sua estratégia própria ou existente de quebra de linha no Git; a navegação e notas de licença escritas pelo próprio projeto continuam usando LF. Não ignore código de teste comum apenas porque o nome do diretório contém `Tests`.
- Scripts de inicialização Windows `.bat` e `.cmd` usam CRLF. Outros literais multilinha ou fixtures dependentes de quebras de linha físicas devem preservar os bytes existentes por caminho específico e declarar exceções fundamentadas na configuração do Git e do editor; remova a exceção após confirmar que a dependência deixou de existir. Nunca altere entradas de teste, conteúdo de saída ou comportamento de execução apenas para satisfazer a regra LF.

## Nomenclatura

- Nomes devem descrever a responsabilidade, o estado ou o valor do objeto; não use nomes transitórios como `New`, `Old`, `Temp`, `Final` ou `v2`.
- Um mesmo conceito dentro do mesmo módulo deve ter apenas um nome estável; nomes de protocolo através de fronteiras de linguagem preservam a grafia original do contrato.
- Nomes booleanos devem expressar semântica afirmativa para que condições possam ser lidas diretamente.
- Novas abreviações devem ser facilmente compreensíveis no contexto local; abreviações públicas existentes preservam capitalização e grafia consistentes.

## Comentários

- Todos os comentários em código-fonte próprio mantido manualmente devem estar em inglês, incluindo comentários de linha única, comentários de bloco, comentários de documentação e comentários de região. Originais de protocolos externos, licenças de terceiros ou conteúdo gerado automaticamente não são traduzidos por esta regra.
- Comentários explicam **o porquê**, invariantes, limites, propriedade, requisitos de thread, compatibilidade ou escolhas não óbvias; não traduza linha por linha código evidente.
- Tipos, métodos membros e variáveis membro recebem comentários necessários conforme a necessidade. Superfícies públicas, estados complexos, propriedade de recursos e interfaces propensas a uso incorreto têm prioridade; membros simples cujo nome já expressa tudo não recebem comentários redundantes.
- Explicações de linha única usam a sintaxe idiomática de comentário de linha única da linguagem (por exemplo `//` em linguagens da família C, `#` em Python). Explicações contínuas, semântica de parâmetros/retorno ou documentação formatada usam comentários de documentação idiomáticos da linguagem.
- Comentários de bloco multilinha servem apenas para explicações que realmente precisem ser lidas em conjunto, licenças ou texto incorporado; não envolva código comum com eles.
- Mantenha comentários adjacentes ao código descrito; ao alterar o código, atualize ou remova comentários desatualizados.

## Cabeçalho de direitos autorais de arquivo

O modelo de declaração abaixo destina-se apenas ao código deste projeto com a correspondente titularidade de direitos autorais, sendo o titular exato definido pelo arquivo `LICENSE` na raiz; projetos externos devem escrever sua própria declaração conforme o titular real. Ao copiar ou distribuir código deste projeto, continue preservando os avisos de direitos autorais e licença existentes conforme a licença aplicável.

- Código-fonte próprio, mantido manualmente e licenciado sob MIT — incluindo código-fonte, testes, exemplos e scripts de build/ferramentas — usa uniformemente a declaração SPDX de duas linhas abaixo. Novos arquivos devem incluí-la; declarações próprias antigas são substituídas pelo novo formato durante migrações unificadas ou alterações relacionadas.
- Antes de usar o modelo, substitua `<copyright-holder>` pela grafia exata do titular de direitos em `LICENSE` na raiz; não inclua ano nem URL no cabeçalho. A ordem das duas linhas é fixa, e nomes de campos, titular e identificador de licença não são traduzidos.
- Linguagens da família C, C#, VeroScript, TypeScript/JavaScript, Java e Kotlin usam `//`:

```cpp
// SPDX-FileCopyrightText: <copyright-holder>
// SPDX-License-Identifier: MIT
```

- Python, CMake, PowerShell e scripts Shell usam `#`:

```python
# SPDX-FileCopyrightText: <copyright-holder>
# SPDX-License-Identifier: MIT
```

- Código-fonte XML, XAML e Avalonia `.axaml` usa duas linhas de comentário XML:

```xml
<!-- SPDX-FileCopyrightText: <copyright-holder> -->
<!-- SPDX-License-Identifier: MIT -->
```

- A declaração fica antes da primeira linha normal de código-fonte, seguida de uma linha em branco. Diretivas com posição obrigatória — como shebang, declaração de codificação, `#requires` do PowerShell ou declaração XML — permanecem antes, seguidas dessas duas linhas.
- Código-fonte e declarações de tipo gerados emitem a declaração conforme necessário por meio do respectivo template gerador; não edite manualmente saídas geradas para atender ao formato do cabeçalho.
- Código de terceiros ou importado externamente preserva suas declarações originais de direitos autorais e licença, sem substituí-las pelo nome deste projeto ou identificador MIT.
- Não é obrigatório adicionar cabeçalhos de código arquivo por arquivo em documentos Markdown, configurações JSON/YAML, imagens e outros recursos.
- A declaração SPDX de duas linhas não substitui o texto completo da licença. O `LICENSE` na raiz preserva o ano de direitos autorais, o texto integral MIT e o titular original; distribuições preservam o aviso completo de direitos autorais e licença conforme exigido pela licença.

## Quebras de linha e legibilidade

- Quebras de linha devem servir à hierarquia semântica, agrupamento de parâmetros e direção de leitura, não a ajustes mecânicos de largura de linha.
- Quando parâmetros, parâmetros de template, inicializadores ou condições forem longos demais, quebre a linha por unidades lógicas e deixe claro que a continuação pertence à mesma expressão.
- Não é obrigatório inserir uma linha em branco após cada chave de abertura ou antes de cada chave de fechamento; a presença de linha em branco depende do primeiro/último bloco lógico.
- Uma linha carrega apenas uma intenção principal. Se cláusulas de guarda simples, funções vazias ou abreviações idiomáticas são permitidas como exceção depende da especificação explícita do padrão da linguagem correspondente; quando não especificado, não use abreviações.
- Quando a linguagem suportar a sintaxe correspondente, `else`, `else if` (`elseif` no PowerShell), `catch`, `finally` e o `while` final de `do…while` devem começar em uma nova linha, alinhados à chave de fechamento do bloco anterior, nunca escritos na mesma linha como `} else`. Quando a cláusula tiver um corpo em bloco, sua chave de abertura também deve começar em uma nova linha alinhada à cláusula, com instruções internas e chave de fechamento em linhas próprias. Não reescreva strings, entradas de teste ou originais de terceiros para satisfazer mecanicamente a formatação; quebras de linha em macros devem preservar a semântica de continuação.
- Formatadores, templates de geração de código e exemplos na documentação atual também devem seguir esse layout de cláusulas; entradas de teste mantêm seu objetivo original de cobertura.

```cpp
if (bPrimary)
{
	HandlePrimary();
}
else
{
	HandleFallback();
}
```

## Princípios de alteração

- Altere apenas o que a tarefa atual exige; não exclua, sobrescreva nem reorganize modificações não relacionadas do usuário.
- Quando comportamento, interfaces públicas, formatos de serialização ou fronteiras entre linguagens mudarem, mantenha sincronizados declarações, implementações, chamadores e testes.
- Casos que exigem rejeição, recuperação ou degradação devem ser observáveis pelo chamador; nunca disfarce uma falha como sucesso.
- Entradas externas, caminhos de arquivo, argumentos de processo e ciclo de vida de recursos devem ser validados e limpos em suas respectivas fronteiras.

## Editores e plataformas embarcadas

O Core gerencia semântica da linguagem, serviços de execução e contratos genéricos de VM/JIT. O loop interpretador de bytecode pertence a `Modules/Execution/VeroScriptBytecodeVm`; compilação JIT concreta, IR, emissão nativa e dependências de backend de terceiros pertencem a `Modules/Execution`. Backends usam contratos públicos e mantêm a propriedade do módulo durante a existência de instâncias, threads de trabalho e código retido. A seleção dinâmica valida a ABI antes de invocar a fábrica; falhas preservam o backend anterior, e não é permitido trocar o backend nem alterar sua configuração durante a execução.

Clientes de editores gerenciam configurações e apresentação de protocolo. Adaptações Mobile/Android/iOS usam a ABI C pública, fornecem recursos explicitamente e registram a aceitação real na plataforma. Respeite propriedade da thread criadora, tempo de vida de callbacks e contratos de cancelamento/reset; cotas não podem ser descritas como sandbox completo. A nomenclatura e estrutura em Kotlin/Java seguem as convenções do módulo, e a indentação segue as regras unificadas deste arquivo; Objective-C/Objective-C++ seguem as convenções de propriedade da plataforma e regras de fronteira nativa. Identificadores de protocolo permanecem estáveis.

User concentra-se em tarefas, comportamento observável e uso de APIs públicas; Developer concentra-se em arquitetura de código-fonte, builds, critérios de teste e publicação; versões históricas e registros de aceitação de ambiente permanecem no controle de versão ou em evidências ignoradas e não fazem parte da documentação publicada. Alterações de interface sincronizam a documentação atual em todos os idiomas registrados, e validações de UI e diagnósticos são traduzidos por meio dos respectivos catálogos, preservando IDs, chaves de opção e espaços reservados. Verifique links de código-fonte e a publicação All/User; testes de plataforma ou IDE ignorados não sustentam certificação de lançamento.
