# Módulo de E/S

Archivo de módulo: `io.vs`

Impórtelo con:

```VeroScript
import "io.vs";
```

## Archivos y directorios

| Función | Descripción |
| --- | --- |
| `std::io::read_file(string path)` | Lee un archivo de texto completo. |
| `std::io::write_file(string path, string content)` | Sobrescribe un archivo de texto. |
| `std::io::append_file(string path, string content)` | Añade texto al final y crea el archivo si no existe. |
| `std::io::read_bytes(string path)` | Lee el archivo completo en un búfer de bytes propio. |
| `std::io::read_bytes(string path, int64 max_bytes)` | Lee bytes con un máximo explícito; el exceso de entrada es un error. |
| `std::io::write_bytes(string path, region source)` | Sobrescribe con bytes procedentes de un búfer o vista. |
| `std::io::append_bytes(string path, region source)` | Añade bytes procedentes de un búfer o vista. |
| `std::filesystem::exists(string path)` | Comprueba si existe una ruta. |
| `std::filesystem::delete_file(string path)` | Elimina un archivo. |
| `std::filesystem::is_file(string path)` | Comprueba si la ruta se resuelve en un archivo regular. |
| `std::filesystem::is_directory(string path)` | Comprueba si la ruta se resuelve en un directorio. |
| `std::filesystem::remove_dir(string path)` | Elimina un directorio vacío. |
| `std::filesystem::list_dir(string path)` | Devuelve un arreglo con los nombres de las entradas del directorio. |
| `std::filesystem::mkdir(string path)` | Crea un directorio y sus directorios padre. |
| `std::filesystem::cwd()` | Devuelve el directorio de trabajo actual. |
| `std::filesystem::chdir(string path)` | Cambia el directorio de trabajo actual. |

El ámbito accesible del sistema de archivos depende de los permisos del anfitrión y del directorio de trabajo actual. Un fallo de lectura, escritura, eliminación, creación de directorio o cambio de directorio se notifica en tiempo de ejecución.
`std::filesystem::exists` devuelve `false` únicamente cuando la ruta no existe; los errores de inspección se notifican. `std::filesystem::delete_file` acepta archivos y enlaces simbólicos pero rechaza directorios reales. `std::filesystem::chdir` cambia el directorio de trabajo del proceso anfitrión, afectando a otras sesiones y al código del anfitrión. Requiere permisos tanto de escritura de entorno como de cambio de directorio del proceso. Los anfitriones nativos de C++ establecen `FScriptCapabilities::bAllowProcessDirectoryChange`; los anfitriones de C, C# y Python conceden `PROCESS_DIRECTORY_CHANGE` a través de su máscara de capacidades de script.

`std::filesystem::is_file` y `std::filesystem::is_directory` siguen enlaces simbólicos, devuelven `false` para rutas ausentes y requieren permiso de lectura de archivos. Otros errores de inspección se notifican. `std::filesystem::remove_dir` requiere permiso de eliminación de archivos, devuelve `false` para una ruta ausente y rechaza archivos, directorios no vacíos y enlaces simbólicos a directorios. No elimina el contenido de forma recursiva.

## Entrada estándar

| Función | Descripción |
| --- | --- |
| `std::io::read_line()` | Lee una línea sin su salto de línea final; devuelve una cadena vacía en EOF. |
| `std::io::try_read_line()` | Devuelve un opcional vacío únicamente en EOF normal. |
| `std::io::try_read_token()` | Devuelve el siguiente token, o un opcional vacío en EOF normal. |
| `std::io::pause()` | Espera una línea de entrada; regresa de inmediato en EOF en un anfitrión no interactivo. |
| `std::io::read_token()` | Lee el siguiente token separado por espacios en blanco. |
| `std::io::read_string()` | Lee un token de cadena. |
| `std::io::read_int()` | Lee un token entero. |
| `std::io::read_double()` | Lee un token de punto flotante. |
| `std::io::read_bool()` | Lee un token booleano. |

Las funciones de entrada de tokens consumen valores separados por espacios en blanco. Utilice `std::io::read_line` cuando importe la línea completa y una función tipada `read_*` cuando los valores deban leerse individualmente.


- [Fundamentos de la biblioteca estándar](foundation.md)

`region` designa las sobrecargas de `buffer`, `view` y `readonly_view`. Las lecturas de archivos rechazan directorios, incluidos directorios vacíos. Los límites de E/S de bytes, el comportamiento de cero explícito y los contratos de EOF se especifican en [la referencia de fundamentos](foundation.md#io-contract).

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/standard-library/io.md) · [de-DE](../../de-DE/standard-library/io.md) · [es-ES](io.md) · [fr-FR](../../fr-FR/standard-library/io.md) · [it-IT](../../it-IT/standard-library/io.md) · [ja-JP](../../ja-JP/standard-library/io.md) · [ko-KR](../../ko-KR/standard-library/io.md) · [pt-BR](../../pt-BR/standard-library/io.md) · [ru-RU](../../ru-RU/standard-library/io.md) · [zh-CN](../../zh-CN/standard-library/io.md) · [zh-TW](../../zh-TW/standard-library/io.md)
