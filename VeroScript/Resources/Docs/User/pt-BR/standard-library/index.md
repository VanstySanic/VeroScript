# Referência da biblioteca padrão

A biblioteca padrão do VeroScript fornece módulos para algoritmos comuns, agregação numérica, estado pseudoaleatório determinístico, strings, matemática, arquivos, caminhos, concorrência e eventos. Um script pode importar `core.vs` para obter a biblioteca de tempo de execução agregada ou importar apenas os módulos de que precisa.

Use o namespace público completo ao chamar funções pertencentes a módulos, como `std::strings::join` ou `std::concurrent::spawn`. Grafias globais sem qualificação são rejeitadas. Tipos centrais e funções diretas como `array<T>` e `print` continuam aceitando seus nomes canônicos. Aliases de namespace não substituem a importação obrigatória do módulo. [std](../language-basics/standard-namespace.md).

## Índice de módulos

- [Funções integradas](builtins.md): saída em tempo de execução, conversões, funções numéricas e de ambiente; wrappers de entrada exigem `io.vs`.
- [Ponto de entrada principal](core.md): reexporta os módulos de tempo de execução listados nessa referência; `compiler.vs` exige importação explícita.
- [Strings](string.md): busca, fatiamento, divisão, junção, remoção de espaços, conversão de maiúsculas/minúsculas, substituição e formatação.
- [Matemática](math.md): trigonometria, raízes quadradas, arredondamento e limitação de intervalos.
- [Algoritmos](algorithm.md): ordenação genérica de arrays, inversão, busca, contagem e busca binária.
- [Numérico](numeric.md): acumulação genérica, somas e médias.
- [Aleatório](random.md): fluxos pseudoaleatórios determinísticos com estado independente explícito.
- [E/S](io.md): arquivos, diretórios, entrada padrão e diretório de trabalho.
- [Caminhos](path.md): nomes de arquivos, nomes de diretórios, extensões e junção de caminhos.
- [Concorrência](concurrent.md): canais, tarefas isoladas, espera de tarefas e cancelamento cooperativo.
- [Eventos](events.md): delegados unicast e multicast.
- [Memória gerenciada](memory.md): identidade de referência de `std::memory`, buffers binários, ordem de bytes e visualizações compartilhadas.
- [Atributos e chamáveis de método](attribute.md): valores observáveis `std::attribute<T>` e chamáveis de método `std::bind_method<F>`.
- [Internacionalização de aplicações — std::i18n](i18n.md): catálogos de localidade, consulta de mensagens e formatação de `std::i18n`.
- [Traits de tipo em tempo de compilação — std::traits](traits.md): consultas de tipo em tempo de compilação e transformações `*_t` de `std::traits` (`traits.vs` / `core.vs`).
- [Fundação da biblioteca padrão](foundation.md): utilitários fundamentais de tempo de execução, auxiliares compartilhados e convenções centrais.
- [variant — Contêiner de valor dinâmico](variant.md): contêineres de valor com tipagem dinâmica e inspeção de tipo em tempo de execução.
- [Extensões de compilação](compiler.md): APIs de extensão em tempo de compilação (exige `import "compiler.vs";` explícito; não é reexportado por `core.vs`).

## Convenções de importação

Importe a biblioteca completa:

```VeroScript
import "core.vs";
```

Ou importe módulos individuais:

```VeroScript
import "string.vs";
import "path.vs";
```

As funções da biblioteca padrão são normalmente declarações exportadas. Seus tipos de parâmetros e de retorno são definidos pela implementação do módulo correspondente; operações que envolvem arquivos, threads ou o ambiente do host também podem depender das permissões em tempo de execução e da configuração do host.

Importe `compiler.vs` explicitamente em uma extensão de compilação. Ele não é reexportado por `core.vs`, e importá-lo em código comum de tempo de execução não concede autoridade de compilação.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/standard-library/index.md) · [de-DE](../../de-DE/standard-library/index.md) · [es-ES](../../es-ES/standard-library/index.md) · [fr-FR](../../fr-FR/standard-library/index.md) · [it-IT](../../it-IT/standard-library/index.md) · [ja-JP](../../ja-JP/standard-library/index.md) · [ko-KR](../../ko-KR/standard-library/index.md) · [pt-BR](index.md) · [ru-RU](../../ru-RU/standard-library/index.md) · [zh-CN](../../zh-CN/standard-library/index.md) · [zh-TW](../../zh-TW/standard-library/index.md)
