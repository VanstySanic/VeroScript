# Padrões de desenvolvimento e contribuição do projeto VeroScript

Estes padrões são legíveis publicamente e **aplicam-se apenas ao desenvolvimento e às contribuições para o próprio projeto VeroScript**. Eles não são uma especificação da linguagem, um requisito de uso do SDK nem condições adicionais à licença MIT. Usar, integrar ou modificar o VeroScript em outros projetos não exige adotar o estilo de codificação deste projeto nem atribuir os direitos autorais do seu próprio código aos detentores de direitos deste projeto. Avisos de direitos autorais e licenças existentes continuam preservados conforme a [Licença MIT](../../../../LICENSE) e as licenças de terceiros aplicáveis.

Standards permanece no repositório de código-fonte e é publicado como material para desenvolvedores junto com a documentação completa `All`. A documentação de usuário `User`, a documentação de usuário em Resources e os pacotes de distribuição e instaladores de Runtime, SDK e extensões não incluem Standards.

Este conjunto de documentos mantém os **padrões de código e distribuição mantidos manualmente** deste projeto. As regras de código aplicam-se ao código-fonte próprio do repositório mantido manualmente, incluindo o núcleo do VeroScript, ferramentas, extensões de linguagem e outros módulos nativos e de aplicativo; [PACKAGING.md](PACKAGING.md) aplica-se à coleção oficial de lançamentos e sua aceitação.

A única fonte de manutenção dos padrões é `Resources/Docs/Standards/`. `zh-CN` é o original normativo que define as regras, e os demais idiomas são traduções equivalentes; traduções não adicionam nem alteram regras.
Os padrões são determinados por decisões explícitas do mantenedor do projeto, e não inferidos de código existente, convenções de terceiros ou comportamento padrão de ferramentas.
Padrões antigos são preservados pelo controle de versão para comparação; código novo ou substancialmente modificado adota apenas os padrões atualmente confirmados.

Os padrões atuais estão em construção contínua: regras já confirmadas devem ser seguidas diretamente; partes ainda não especificadas não devem ser estendidas arbitrariamente como requisitos obrigatórios. Ao adicionar novas regras, inclua-as no arquivo mais próximo de sua linguagem ou tópico aplicável.

## Termos normativos

- **Obrigatório**: código novo e código substancialmente modificado devem atender.
- **Recomendado**: adotado por padrão; ao divergir por limitações da linguagem, compatibilidade ou legibilidade, mantenha consistência local e explique o motivo.
- **Conforme necessário**: use apenas quando melhorar o reconhecimento estrutural, a manutenibilidade ou o entendimento do chamador; não crie boilerplate mecânico e repetitivo.
- **Provisório**: padrão recomendado atual, que o mantenedor pode complementar ou substituir a qualquer momento.

## Índice

| Arquivo | Conteúdo | Status |
|---|---|---|
| [GENERAL.md](GENERAL.md) | Princípios compartilhados de estrutura, comentários, quebras de linha e alteração para todas as linguagens | Estabelecido |
| [CPP.md](CPP.md) | Formatação, layout de tipos, ordem de declaração/implementação, macros e switch em C++ | Confirmado |
| [CSHARP.md](CSHARP.md) | Mapeamento dos princípios estruturais de C++ para C# e formatação provisória | Provisório, revisado |
| [PYTHON.md](PYTHON.md) | Layout de módulos, tipos e comentários em Python | Provisório, revisado |
| [WEB.md](WEB.md) | Layout de módulos e tipos em TypeScript/JavaScript | Provisório, revisado |
| [VEROSCRIPT.md](VEROSCRIPT.md) | Layout de código-fonte e tipos em VeroScript | Provisório, revisado |
| [PACKAGING.md](PACKAGING.md) | Empacotamento, artefatos compartilhados, configurações de destino, aceitação e reconstrução limpa | Adotado; diretórios e contratos estáticos implementados |

## Aplicabilidade e migração

- As regras de código aplicam-se ao código-fonte próprio do repositório mantido manualmente e aos comentários de código; empacotamento e distribuição seguem [PACKAGING.md](PACKAGING.md).
- `ThirdParty/`, diretórios gerados, arquivos gerados automaticamente e fixtures de entrada bruta usadas para testar analisadores não exigem migração obrigatória.
- Novos arquivos devem seguir integralmente o padrão correspondente; ao modificar arquivos existentes, priorize que o código novo e relacionado siga o padrão, sem reorganizar amplamente código não relacionado durante uma alteração funcional.
- Contratos válidos de linguagem, ABI, protocolo ou build têm precedência sobre regras de formatação. Em caso de conflito, preserve o contrato e documente a exceção no padrão correspondente.

## Manutenção

Alterações nos padrões devem ser pequenas e explícitas na documentação: declare a regra, o escopo de aplicação, exemplos necessários e exceções. Não promova automaticamente um padrão acidental de um único arquivo histórico a padrão global.

- Modifique primeiro o original em `zh-CN` e sincronize as traduções nos demais idiomas registrados na mesma alteração. Nível normativo, escopo, exceções e status "Provisório" devem permanecer consistentes.
- Mantenha o conteúdo no idioma correspondente deste diretório; revise os exemplos ao alterar padrões e não infira novas regras de código existente.
- Os padrões são mantidos em `Resources/Docs/Standards/<locale>`: `zh-CN` define as regras e as traduções dos idiomas registrados permanecem equivalentes. Após modificações, execute `python Resources/Tools/Packaging/veroscript_docs.py check` e `check-collection`. Os originais dos padrões entram apenas como material de desenvolvedor em `All`, não em `User` ou em pacotes funcionais de distribuição.
- Código, APIs, campos de protocolo, comandos e as duas linhas da declaração SPDX não são traduzidos; comentários em exemplos de código continuam em inglês.
