# Módulo de E/S

Arquivo do módulo: `io.vs`

Importe-o com:

```VeroScript
import "io.vs";
```

## Arquivos e diretórios

| Função | Descrição |
| --- | --- |
| `std::io::read_file(string path)` | Lê um arquivo de texto completo. |
| `std::io::write_file(string path, string content)` | Sobrescreve um arquivo de texto. |
| `std::io::append_file(string path, string content)` | Acrescenta texto e cria o arquivo quando ausente. |
| `std::io::read_bytes(string path)` | Lê o arquivo completo em um buffer de bytes próprio. |
| `std::io::read_bytes(string path, int64 max_bytes)` | Lê bytes com um máximo explícito; entrada excedente é um erro. |
| `std::io::write_bytes(string path, region source)` | Sobrescreve com bytes de um buffer ou visualização. |
| `std::io::append_bytes(string path, region source)` | Acrescenta bytes de um buffer ou visualização. |
| `std::filesystem::exists(string path)` | Testa se um caminho existe. |
| `std::filesystem::delete_file(string path)` | Exclui um arquivo. |
| `std::filesystem::is_file(string path)` | Testa se o caminho resolve para um arquivo regular. |
| `std::filesystem::is_directory(string path)` | Testa se o caminho resolve para um diretório. |
| `std::filesystem::remove_dir(string path)` | Remove um diretório vazio. |
| `std::filesystem::list_dir(string path)` | Retorna um array com os nomes das entradas do diretório. |
| `std::filesystem::mkdir(string path)` | Cria um diretório e seus diretórios pai. |
| `std::filesystem::cwd()` | Retorna o diretório de trabalho atual. |
| `std::filesystem::chdir(string path)` | Altera o diretório de trabalho atual. |

O escopo acessível do sistema de arquivos depende das permissões do host e do diretório de trabalho atual. Uma falha de leitura, gravação, exclusão, criação de diretório ou alteração de diretório é relatada em tempo de execução.
`std::filesystem::exists` retorna `false` apenas quando o caminho está ausente; erros de inspeção são relatados. `std::filesystem::delete_file` aceita arquivos e links simbólicos, mas rejeita diretórios reais. `std::filesystem::chdir` altera o diretório de trabalho do processo host, afetando outras sessões e o código do host. Ele exige permissões tanto de gravação de ambiente quanto de alteração de diretório do processo. Hosts C++ nativos definem `FScriptCapabilities::bAllowProcessDirectoryChange`; hosts C, C# e Python concedem `PROCESS_DIRECTORY_CHANGE` por meio da máscara de capacidades de script.

`std::filesystem::is_file` e `std::filesystem::is_directory` seguem links simbólicos, retornam `false` para caminhos ausentes e exigem permissão de leitura de arquivo. Outros erros de inspeção são relatados. `std::filesystem::remove_dir` exige permissão de exclusão de arquivo, retorna `false` para um caminho ausente e rejeita arquivos, diretórios não vazios e links simbólicos de diretório. Ele não remove conteúdos recursivamente.

## Entrada padrão

| Função | Descrição |
| --- | --- |
| `std::io::read_line()` | Lê uma linha sem sua nova linha final; retorna uma string vazia em EOF. |
| `std::io::try_read_line()` | Retorna um opcional vazio apenas em EOF normal. |
| `std::io::try_read_token()` | Retorna o próximo token ou um opcional vazio em EOF normal. |
| `std::io::pause()` | Aguarda uma linha de entrada; retorna imediatamente em EOF em um host não interativo. |
| `std::io::read_token()` | Lê o próximo token separado por espaços em branco. |
| `std::io::read_string()` | Lê um token de string. |
| `std::io::read_int()` | Lê um token inteiro. |
| `std::io::read_double()` | Lê um token de ponto flutuante. |
| `std::io::read_bool()` | Lê um token booleano. |

As funções de entrada de token consomem valores separados por espaços em branco. Use `std::io::read_line` quando a linha completa importar e uma função tipada `read_*` quando os valores precisarem ser lidos individualmente.


- [Fundação da biblioteca padrão](foundation.md)

`region` denota as sobrecargas `buffer`, `view` e `readonly_view`. Leituras de arquivo rejeitam diretórios, incluindo diretórios vazios. Limites de E/S de bytes, comportamento explícito de zero e contratos de EOF estão especificados na [referência da fundação](foundation.md#io-contract).

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/standard-library/io.md) · [de-DE](../../de-DE/standard-library/io.md) · [es-ES](../../es-ES/standard-library/io.md) · [fr-FR](../../fr-FR/standard-library/io.md) · [it-IT](../../it-IT/standard-library/io.md) · [ja-JP](../../ja-JP/standard-library/io.md) · [ko-KR](../../ko-KR/standard-library/io.md) · [pt-BR](io.md) · [ru-RU](../../ru-RU/standard-library/io.md) · [zh-CN](../../zh-CN/standard-library/io.md) · [zh-TW](../../zh-TW/standard-library/io.md)
