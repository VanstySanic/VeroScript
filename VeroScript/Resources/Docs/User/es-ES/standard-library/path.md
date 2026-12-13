# Módulo de rutas

Archivo de módulo: `path.vs`

Impórtelo con:

```VeroScript
import "path.vs";
```

## Funciones

| Función | Descripción |
| --- | --- |
| `std::filesystem::basename(string path)` | Devuelve el nombre posterior al último separador de ruta. |
| `std::filesystem::dirname(string path)` | Devuelve el directorio anterior al último separador; devuelve `"."` cuando no hay separador. |
| `std::filesystem::join_path(string left, string right)` | Une dos componentes de ruta con un separador. |
| `std::filesystem::extension(string path)` | Devuelve la extensión incluido su punto, o una cadena vacía cuando no hay ninguna. |
| `std::filesystem::change_extension(string path, string new_ext)` | Reemplaza o añade una extensión. |

El módulo de rutas reconoce tanto `/` como `\` como separadores. `std::filesystem::join_path` gestiona un separador existente al final del componente izquierdo y un componente vacío en cualquiera de los dos lados.
`std::filesystem::dirname` preserva el separador de una raíz de unidad de Windows: `std::filesystem::dirname("C:\\foo.txt")` devuelve `C:\`.

`std::filesystem::change_extension` acepta una nueva extensión con o sin punto inicial; `"json"` y `".json"` producen el mismo resultado. Un punto inicial en un nombre de archivo no se trata como una extensión por sí solo.
`std::filesystem::join_path` es léxico: un lado vacío devuelve el otro lado; un lado derecho que empiece por `/` o `\\`, o un prefijo de unidad ASCII como `C:`, reemplaza el lado izquierdo. De lo contrario inserta `/` salvo que el lado izquierdo ya termine con un separador o sea exactamente un prefijo de unidad (`C:` + `file` pasa a ser `C:file`). No normaliza `.` ni `..` ni inspecciona el sistema de archivos.


- [Fundamentos de la biblioteca estándar](foundation.md)

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/standard-library/path.md) · [de-DE](../../de-DE/standard-library/path.md) · [es-ES](path.md) · [fr-FR](../../fr-FR/standard-library/path.md) · [it-IT](../../it-IT/standard-library/path.md) · [ja-JP](../../ja-JP/standard-library/path.md) · [ko-KR](../../ko-KR/standard-library/path.md) · [pt-BR](../../pt-BR/standard-library/path.md) · [ru-RU](../../ru-RU/standard-library/path.md) · [zh-CN](../../zh-CN/standard-library/path.md) · [zh-TW](../../zh-TW/standard-library/path.md)
