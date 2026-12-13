# Escopo

O escopo determina onde um nome é válido no código-fonte. Os escopos comuns no VeroScript incluem escopo de módulo, de namespace, de função, de bloco e de membro.

## Escopo de bloco

Chaves dentro de uma função ou instrução de fluxo de controle criam um bloco. Uma variável local é válida desde sua declaração até o final de seu bloco envolvente:

```VeroScript
int main()
{
	int outer = 1;

	if (outer > 0)
	{
		int inner = 2;
		print(outer);
		print(inner);
	}

	// inner is out of scope here.
	print(outer);
}
```

Um bloco interno pode acessar nomes já declarados em um bloco externo. Um bloco externo não pode acessar variáveis locais declaradas em um bloco interno.

## Escopo de função

Parâmetros de função e variáveis locais pertencem ao escopo da função. Funções diferentes podem usar o mesmo nome local; cada declaração é separada:

```VeroScript
void first()
{
	int value = 1;
	print(value);
}

void second()
{
	int value = 2;
	print(value);
}
```

## Escopo de módulo

Variáveis, funções e tipos declarados no nível superior pertencem ao módulo atual. Declarações que não são exportadas ficam normalmente disponíveis apenas dentro do módulo; declarações exportadas podem ser usadas por outros módulos de acordo com as regras de importação.

## Escopo de namespace

Um namespace coloca declarações em um espaço de nomes separado:

```VeroScript
namespace math
{
	int add(int left, int right)
	{
		return left + right;
	}
}

int main()
{
	print(math::add(1, 2));
}
```

Membros de namespace podem ser acessados com `.` ou `::`. Um namespace não substitui um módulo: módulos organizam importações de arquivos e pacotes, enquanto namespaces organizam nomes de declarações.

### Nomes qualificados pela raiz

Um `::` inicial inicia a busca no escopo global/raiz:

```VeroScript
int GlobalValue = 3;

namespace Feature
{
	int GlobalValue = 9;

	int read_root_value()
	{
		return ::GlobalValue;
	}
}
```

`::GlobalValue` não faz fallback para o namespace atual, um alias de tipo local nem uma diretiva `using namespace`. Use essa forma quando a declaração na raiz for intencional. A mesma qualificação pela raiz pode ser usada ao nomear um tipo ou namespace de nível raiz, e `using namespace ::Name` é válido.

## Escopo de membro

Campos e métodos em uma struct, classe ou interface pertencem ao escopo de membro do tipo. O acesso é restringido por `public`, `protected` e `private`:

```VeroScript
class Counter
{
private:
	int value = 0;

public:
	int get()
	{
		return value;
	}
};
```

Funções-membro podem usar `this` para acessar o objeto atual. Membros estáticos não dependem de uma instância de objeto específica e têm regras de acesso diferentes.

## Ocultação de nomes

Um escopo interno pode declarar o mesmo nome de um escopo externo. A declaração interna oculta então a declaração externa. Evite sombreamento desnecessário, pois ele torna a busca de nomes mais difícil de ler.

## Tipos aninhados e locais

Tipos podem declarar classes, structs, interfaces, enums e aliases de tipo aninhados. Use `Outer::Inner`; cada segmento genérico fornece seus próprios argumentos, por exemplo `Outer<int>::Inner<string>`. Um tipo aninhado público fica disponível por meio de um tipo externo exportado. Caminhos privados/protegidos e aliases públicos usam verificações normais de acesso.

Blocos executáveis podem declarar tipos locais. Seus nomes são visíveis da declaração até o final do bloco; outro bloco pode sombreá-los. Tipos locais podem usar tipos visíveis, aliases, constantes de enum e parâmetros genéricos. Eles não capturam variáveis envolventes nem um `this` externo. Passe um objeto explicitamente para acessar seus membros de instância. Membros estáticos mantêm um armazenamento por tipo concreto e instância de execução.

```VeroScript
class Outer<T>
{
public:
	struct Inner<U>
	{
		T key;
		U value;
	};
};

void main()
{
	Outer<int>::Inner<string> item = Outer<int>::Inner<string>();
	item.key = 7;
	item.value = "saved";
	struct Result
	{
		int count = 1;
	};
	Result result = Result();
	print("{} {} {}", item.key, item.value, result.count);
}
```

Métodos aninhados não locais podem ser definidos usando `T Outer<T>::Inner<U>::read() { ... }`, inclusive em um arquivo-fonte importado que forneça a definição correspondente. Tipos locais mantêm seus corpos de método dentro da declaração local ou do corpo gerado por processador. Declarações antecipadas independentes, reabertura de corpo de tipo e definições de métodos locais a partir de outro arquivo não são suportadas.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/scope.md) · [de-DE](../../de-DE/language-basics/scope.md) · [es-ES](../../es-ES/language-basics/scope.md) · [fr-FR](../../fr-FR/language-basics/scope.md) · [it-IT](../../it-IT/language-basics/scope.md) · [ja-JP](../../ja-JP/language-basics/scope.md) · [ko-KR](../../ko-KR/language-basics/scope.md) · [pt-BR](scope.md) · [ru-RU](../../ru-RU/language-basics/scope.md) · [zh-CN](../../zh-CN/language-basics/scope.md) · [zh-TW](../../zh-TW/language-basics/scope.md)
