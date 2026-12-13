# Padrões de código C++

Escopo de aplicação: [desenvolvimento e contribuição do projeto VeroScript](README.md).

Este arquivo é o padrão normativo atual para C++. Salvo quando explicitamente marcado como "Recomendado" ou "Conforme necessário", todas as regras deste arquivo são regras obrigatórias de formatação e estrutura.

## 1. Indentação, escopo e chaves

- Use um Tab de indentação por nível lógico; namespaces, tipos, métodos, condicionais, loops, lambdas e escopos locais devem todos aumentar um nível de indentação.
- A chave de abertura deve ocupar uma linha própria e ficar alinhada com sua declaração ou instrução de controle:

  ```cpp
  void Process(const FRequest& Request)
  {
  	if (Request.bEnabled)
  	{
  		Execute(Request);
  	}
  }
  ```

- Não é obrigatório deixar linha em branco após a chave de abertura nem antes da chave de fechamento; linhas em branco servem apenas para separar blocos lógicos distintos.
- A chave de fechamento fica alinhada com a chave de abertura correspondente. `else`, `else if`, `catch` e o `while` final de `do` devem começar em uma nova linha, alinhados à chave de fechamento correspondente; a chave de abertura da cláusula também ocupa uma linha própria:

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

- Todos os ramos de controle com corpo executável devem usar chaves e escopo independente, incluindo `if`, `else`, `for`, `while`, `do`, range `for` e cada `switch case`.
- A única exceção em que chaves podem ser omitidas é uma **cláusula de guarda em linha única cujo corpo contém apenas um `return` direto**:

  ```cpp
  if (!bInitialized) return;
  ```

  Esta exceção aplica-se apenas a `return;` ou `return <expressão>;`, e nunca pode ser combinada com cadeias `else`, limpeza, logs, atribuições, condições de macro ou lógica aninhada. `break`, `continue`, `throw`, `co_return` e qualquer ramo com múltiplas instruções não são exceções e devem usar escopo entre chaves.

## 2. Layout geral de tipos

Organize o conteúdo de um tipo na ordem abaixo. Blocos sem conteúdo não são escritos como blocos vazios.

1. No topo do tipo, coloque conforme necessário declarações `friend`, `using`, `typedef` e outras relações ou aliases;
2. Em seguida, coloque macros exigidas pelo tipo, como `DECLARE_XXX`;
3. As regiões de acesso aparecem na ordem fixa `public`, `protected`, `private`;
4. Dentro de cada região de acesso, coloque primeiro os métodos `override` herdados;
5. Em seguida, tipos internos;
6. Depois, os métodos próprios do tipo;
7. Por fim, variáveis membro.

Esqueleto sugerido:

```cpp
class FExample : public IBase, protected ISecondary
{
	friend class FExampleFactory;
	using FBase = IBase;

	DECLARE_EXAMPLE_TYPE(FExample)

public:
	//~ Begin IBase Interface
	virtual void Initialize() override;
	virtual void Shutdown() override;
	//~ End IBase Interface

	enum class EState
	{
		Idle,
		Running,
	};

	struct FOptions
	{
		bool bEnabled = false;
	};

	void Start(const FOptions& Options);

protected:
	//~ Begin ISecondary Interface
	virtual bool CanStart() const override;
	//~ End ISecondary Interface

	void NotifyStarted();

private:
	void ResetState();

	EState State = EState::Idle;
	FOptions Options;
};
```

### 2.1 Regiões de acesso

- `public`, `protected`, `private` devem seguir essa ordem.
- Dentro de um tipo, cada nível de acesso deve aparecer preferencialmente em uma única região contínua. Repita especificadores de acesso apenas quando linguagem, expansão de macros ou limites semânticos claros exigirem; mesmo ao repetir, a ordem geral não pode ser violada.
- Variáveis membro ficam ao final da região correspondente ao seu acesso real, nunca intercaladas entre métodos ou tipos internos.

### 2.2 Métodos herdados

- Em cada região de acesso, métodos `override` têm prioridade sobre métodos novos definidos pelo próprio tipo.
- Quando houver múltiplas classes base, agrupe na ordem da esquerda para a direita da lista de herança; dentro da mesma classe base, siga a ordem de declaração da interface dessa classe base.
- Quando um grupo de métodos herdados tiver mais de um método, a classe base não for óbvia ou houver risco de confusão com métodos adjacentes do próprio tipo, use marcadores em par:

  ```cpp
  //~ Begin ISerializable Interface
  virtual bool Serialize(FArchive& Archive) override;
  virtual bool Deserialize(FArchive& Archive) override;
  //~ End ISerializable Interface
  ```

- `Begin` e `End` devem aparecer em par com nomes exatamente iguais, usando o nome da classe base direta ou interface. Quando houver apenas um método `override` óbvio, omita o marcador conforme necessário; não adicione mecanicamente para cada função.

### 2.3 Tipos internos

Dentro de uma mesma região de acesso, tipos internos seguem a prioridade fixa:

1. `enum`, `enum class`;
2. `struct`;
3. Outras declarações de tipo, como `union`, aliases locais e tipos de objeto função;
4. `class`.

- Separe cada bloco de tipos internos com uma linha em branco; tipos internos da mesma categoria seguem uma ordem legível por dependência e nome.
- `using` e `typedef` comuns que pertencem ao topo do tipo não devem ser deixados sem motivo na região de tipos internos. Coloque um alias na posição "outras declarações de tipo" apenas quando ele depender de um tipo interno anterior.
- Se dependências de definição completa entrarem em conflito com esta ordem, use declarações antecipadas para quebrar a dependência; quando for realmente necessário quebrar a ordem, explique o motivo da dependência de tipo completo no local adjacente.

## 3. Arquivos de cabeçalho, declarações antecipadas e arquivos de implementação

### 3.1 Cabeçalhos e arquivos de implementação sob demanda

- Todo arquivo `.h` C++ próprio começa exatamente com: duas linhas da declaração SPDX de direitos autorais e licença, uma linha em branco e `#pragma once`. Após `#pragma once`, deixe uma linha em branco antes dos includes ou demais declarações.

  ```cpp
  // SPDX-FileCopyrightText: <copyright-holder>
  // SPDX-License-Identifier: MIT

  #pragma once

  #include <cstdint>
  ```

- `.inl` é um trecho de implementação incluído, não equivale a `.h`. Ele também deve começar com as duas linhas SPDX seguidas de uma linha em branco, mas por padrão **não** contém `#pragma once` e não exige `.cpp` correspondente; use `#pragma once` como em `.h` apenas se for confirmado que o arquivo só pode ser incluído uma vez por unidade de tradução.
- Um `.h` não exige um `.cpp` de mesmo nome. Organize `.cpp` por responsabilidade apenas quando a implementação ou o build realmente exigirem uma unidade de compilação independente; não crie arquivos de implementação vazios por contagem de arquivos ou simetria de diretórios.
- Cabeçalhos contendo apenas declarações, definições de tipo, constantes, templates ou definições `inline` podem existir de forma independente. Definições que precisam permanecer visíveis no cabeçalho continuam no cabeçalho e não são movidas apenas por divisão de arquivos.
- Quando um `.cpp` for realmente necessário, coloque-o no local de implementação do mesmo módulo e inclua explicitamente o cabeçalho que ele implementa. Sem separação `Public/`/`Private/`, geralmente fica no mesmo diretório; com separação, fica em um subdiretório semântico adequado de `Private/`, sem exigir espelhamento exato de caminho com `Public/`.
- Um `.cpp` com responsabilidade puramente de implementação pode existir sem `.h` homônimo.
- Ao limpar arquivos `.cpp` vazios existentes, verifique seu papel real de build, registro, instanciação explícita e plataforma, atualizando as referências de build em conjunto.
- Arquivos de terceiros e gerados automaticamente preservam sua organização de arquivos aplicável.

### 3.2 Ordem de declaração e definição

- Métodos declarados em `.h` e implementados em `.cpp` devem ser definidos em `.cpp` na mesma ordem em que foram declarados em `.h`.
- O agrupamento também deve permanecer consistente: a ordem relativa das implementações de interfaces herdadas e dos métodos públicos/protegidos/privados do tipo não pode ser embaralhada em `.cpp`.
- Funções auxiliares em namespace anônimo, constantes locais ao arquivo e tipos exclusivos de implementação em `.cpp` podem aparecer antes das definições de métodos; eles não alteram a ordem relativa das definições correspondentes às declarações do cabeçalho.
- Ao adicionar novas declarações, confirme ao mesmo tempo a posição da definição em `.cpp`, em vez de anexar todas as implementações ao final do arquivo.

### 3.3 Declarações antecipadas e múltiplos tipos no mesmo cabeçalho

- Todas as declarações antecipadas seguem a prioridade: `enum` → `struct` → outras declarações → `class`.
- Um `enum` declarado antecipadamente deve usar a forma opaque-enum válida em C++: `enum class EName;` ou `enum EName : std::uint8_t;` com tipo subjacente explícito. Nunca declare um `enum EName;` sem escopo e sem tipo subjacente.
- Um mesmo cabeçalho pode definir múltiplos tipos de nível superior; quando não houver restrição de dependência de tipo completo, eles também seguem: `enum` → `struct` → outras declarações → `class`.
- "Outras declarações de tipo" incluem `union`, aliases `using`/`typedef` e aliases de tipo de função. Templates de classe seguem a categoria `class`, e templates de struct seguem a categoria `struct`; não agrupe mecanicamente toda declaração `template` em "outras".
- Se dependências de tipo completo exigirem ordem diferente, tente primeiro declarações antecipadas; quando inevitável, a dependência tem precedência e deve receber uma breve explicação adjacente.

### 3.4 Valores padrão de variáveis membro e campos de bits booleanos

- Quando uma variável membro precisar de valor inicial e o estado padrão puder ser expresso de forma direta e clara na declaração, forneça o valor padrão na declaração.
- Valores que dependem de parâmetros do construtor, estado em tempo de execução ou resultados da inicialização de outros membros devem ser definidos na lista de inicializadores do construtor; não escreva valores padrão fixos enganosos apenas para seguir este item.
- Membros booleanos que representam apenas estados de alternância, adequados para armazenamento compacto e que não exigem tomada de endereço, referência, operações atômicas ou layout binário externo estável, usam preferencialmente campos de bits de 1 bit. Exemplo: `uint8 bEnabled : 1;` (ou `std::uint8_t bEnabled : 1;`). A largura de bits é escrita como `: 1`; `uint8` é o tipo de armazenamento, não a largura de bits.
- O padrão mínimo atual deste projeto é C++17. Campos de bits em C++17 não suportam inicializador padrão de membro dentro da classe; quando um campo de bits precisar de estado inicial diferente de zero ou explícito, inicialize-o na lista de inicializadores do construtor. Antes de atualizar para um padrão que suporte essa sintaxe, não escreva `uint8 bEnabled : 1 = true;`.

## 4. `switch` e ramos de execução

- Todo `switch` deve incluir `default`.
- `case` e `default` ficam alinhados ao nível de conteúdo do `switch`; as chaves do corpo sob o rótulo são indentadas um nível a mais, e as instruções dentro das chaves são indentadas mais um nível:

```cpp
switch (Kind)
{
case EKind::First:
	{
		HandleFirst();
		break;
	}
case EKind::Second:
	{
		HandleSecond();
		break;
	}
default:
	{
		HandleUnknown();
		break;
	}
}
```

- Um rótulo `case` cujo único caminho de execução seja um `return` ou `return <expressão>` que encerra diretamente o método atual pode reutilizar a exceção de cláusula de guarda em linha única da seção 1; esse rótulo não pode misturar logs, limpeza, declarações locais, condicionais ou outras instruções. Fora isso, todo `case` e `default` deve usar o escopo independente entre chaves acima.
- Mesmo quando `default` não executa nenhuma ação de negócio por design, ele ainda deve manter o escopo entre chaves e um `break` explícito. Adicione um breve comentário em inglês explicando a escolha apenas quando o motivo de não tratar não for óbvio pelo contexto.
- Não dependa de fallthrough implícito. Quando fallthrough for necessário, use o marcador explícito permitido pelo projeto e explique o motivo.
- Exceto pela exceção estrita de cláusula de guarda com `return` direto definida na seção 1, todos os ramos de execução usam chaves.

## 5. Macros de pré-processamento

- `#if`, `#ifdef`, `#ifndef`, `#elif`, `#else` e `#endif` são indentados no **mesmo nível lógico** do código que envolvem; condições de pré-processamento não adicionam um nível extra de indentação.
- O código envolvido por macros deve preservar seu nível original e legibilidade caso as macros sejam removidas:

  ```cpp
  void Initialize()
  {
  	#if WITH_DIAGNOSTICS
  	RegisterDiagnostics();
  	#endif

  	StartRuntime();
  }
  ```

- Macros condicionais devem cobrir preferencialmente blocos semânticos completos, sem fatiar uma única declaração ou expressão em fragmentos difíceis de ler.
- Macros pareadas devem manter a mesma indentação; `#endif` pode receber um breve comentário de condição conforme necessário para facilitar a leitura de blocos longos.
- Declarações geradas por macros continuam seguindo a ordem de layout de tipos deste arquivo.

## 6. Comentários e regiões

- Explicações de linha única usam `//`, posicionadas imediatamente acima da declaração ou bloco descrito; comentários curtos ao final da linha são usados apenas quando não prejudicarem a leitura.
- Semântica de API multilinha, propriedade, threads, condições de falha ou invariantes complexas usam comentários de documentação `/** ... */`.
- Não repita em comentários o que o nome já expressa claramente, como `// Gets the name` seguido de `GetName()`.
- Variáveis membro que exigem explicação devem priorizar unidades, propriedade, tempo de vida, restrições de thread, condições de invalidação de cache ou relação com outros campos.
- `//~ Begin <Name> Interface` / `//~ End <Name> Interface` servem apenas para blocos de interface herdada; não devem ser usados abusivamente como títulos de seções comuns de métodos.
- Outros blocos maiores podem usar comentários curtos explicativos, mas priorize deixar a estrutura autoexplicativa pelo layout fixo deste padrão.

## 7. Outras regras recomendadas

- Atualmente não se impõe ordem ou agrupamento de `#include` em `.cpp` ou `.h`; siga a legibilidade e as restrições de build do arquivo atual. O layout de declarações antecipadas continua seguindo a seção 3.3.
- Use `nullptr` para ponteiros nulos e conversões explícitas para conversões de tipo que possam perder informação.
- Propriedade de recursos, objetos que podem ser nulos e callbacks entre threads devem ser expressos claramente nos comentários de tipo ou método.
- Funções vazias, implementações padrão e parâmetros intencionalmente ignorados devem expressar a intenção da forma mais curta e legível possível; não crie variáveis locais sem sentido ou escopos vazios apenas por formalidade.

## 8. A complementar pelo mantenedor

Os seguintes tópicos ainda não possuem regras obrigatórias e serão complementados posteriormente conforme decisão do mantenedor: detalhes de nomenclatura, templates/concepts, política de exceções, política de ponteiros inteligentes, framework de testes, ferramentas de formatação e largura de linha. A ordem de `#include` é explicitamente não prescrita no momento.
