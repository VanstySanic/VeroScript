# Módulo de caminhos

Arquivo do módulo: `path.vs`

Importe-o com:

```VeroScript
import "path.vs";
```

## Funções

| Função | Descrição |
| --- | --- |
| `std::filesystem::basename(string path)` | Retorna o nome após o separador de caminho final. |
| `std::filesystem::dirname(string path)` | Retorna o diretório antes do separador final; retorna `"."` quando não há separador. |
| `std::filesystem::join_path(string left, string right)` | Une dois componentes de caminho com um separador. |
| `std::filesystem::extension(string path)` | Retorna a extensão incluindo seu ponto, ou uma string vazia quando não houver extensão. |
| `std::filesystem::change_extension(string path, string new_ext)` | Substitui ou acrescenta uma extensão. |

O módulo de caminhos reconhece tanto `/` quanto `\` como separadores. `std::filesystem::join_path` lida com um separador existente no final do componente esquerdo e com um componente vazio em qualquer um dos lados.
`std::filesystem::dirname` preserva o separador de uma raiz de unidade do Windows: `std::filesystem::dirname("C:\\foo.txt")` retorna `C:\`.

`std::filesystem::change_extension` aceita uma nova extensão com ou sem ponto inicial; `"json"` e `".json"` produzem o mesmo resultado. Um ponto inicial em um nome de arquivo não é tratado como extensão por si só.
`std::filesystem::join_path` é léxico: um lado vazio retorna o outro lado; um lado direito começando com `/` ou `\\`, ou um prefixo de unidade ASCII como `C:`, substitui o lado esquerdo. Caso contrário, insere `/` a menos que o lado esquerdo já termine com um separador ou seja exatamente um prefixo de unidade (`C:` + `file` torna-se `C:file`). Ele não normaliza `.` ou `..` nem inspeciona o sistema de arquivos.


- [Fundação da biblioteca padrão](foundation.md)

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/standard-library/path.md) · [de-DE](../../de-DE/standard-library/path.md) · [es-ES](../../es-ES/standard-library/path.md) · [fr-FR](../../fr-FR/standard-library/path.md) · [it-IT](../../it-IT/standard-library/path.md) · [ja-JP](../../ja-JP/standard-library/path.md) · [ko-KR](../../ko-KR/standard-library/path.md) · [pt-BR](path.md) · [ru-RU](../../ru-RU/standard-library/path.md) · [zh-CN](../../zh-CN/standard-library/path.md) · [zh-TW](../../zh-TW/standard-library/path.md)
