# Paquetes y distribución

VeroScript utiliza formatos de paquete independientes para las aplicaciones ejecutables y las bibliotecas importadas por otros scripts:

| Formato | Propósito |
| --- | --- |
| `.vsapp` | Paquete de aplicación ejecutable. |
| `.vslib` | Paquete de biblioteca binaria importado por otros scripts. |
| `.vsbc` | Archivo de caché de bytecode, no es un paquete de distribución. |
| `.vspkg` / `.zip` | Distribución de instalación ZIP con un archivo raíz `veroscript-package.json`; ambos sufijos no distinguen mayúsculas de minúsculas. |

## Compilación de un paquete de aplicación

Utilice `--emit-package` para seleccionar el archivo de salida:

```powershell
veroscript --emit-package DemoApp.vsapp main.vs
```

Un paquete de aplicación contiene normalmente su módulo de entrada y sus dependencias de módulos. Ejecútelo con:

```powershell
veroscript DemoApp.vsapp
```

## Compilación de un paquete de biblioteca

El código fuente de una biblioteca debe exportar explícitamente su API pública y normalmente no proporciona un punto de entrada de aplicación:

```powershell
veroscript --emit-package DemoLibrary.vslib package_library.vs
```

Otros scripts importan la biblioteca con la sintaxis ordinaria de `import`:

```VeroScript
import "DemoLibrary.vslib";
```

Las declaraciones sin `export` permanecen privadas para el módulo y no forman parte de la API del paquete.

## Opciones de paquete

| Opción | Propósito |
| --- | --- |
| `--package-file <file>` | Añade un módulo fuente al paquete; repetible. |
| `--package-version <N>` | Establece la versión del paquete. |
| `--strip-package-debug` | Elimina la información de archivos fuente y tablas de líneas de depuración. |
| `package inspect <package>` | Inspecciona un paquete `.vsapp` o `.vslib`. |

```powershell
veroscript package inspect DemoLibrary.vslib
```

## Paquetes de código fuente y binarios

Importe módulos fuente `.vs` directamente durante el desarrollo y compile bibliotecas a `.vslib` para su distribución. Ambas formas utilizan las mismas reglas de visibilidad de módulos, pero un paquete binario debe permanecer compatible con el tiempo de ejecución y los enlaces que lo consumen.

## Instalación de paquetes de extensión

El gestor de paquetes opcional instala por defecto en el directorio del proyecto actual. `--path` selecciona otro proyecto; `--root` selecciona el Runtime/SDK de Core verificado de esta CLI, y `--root --path` selecciona otra raíz de componente verificada. Las rutas relativas usan el directorio de inicio del comando. Los paquetes de Runtime usan `Packages`; los paquetes de proyecto/SDK usan `.veroscript/packages`. Ejecutar, comprobar, evaluar y REPL descubren primero un proyecto y luego utilizan únicamente el componente en ejecución. No existe ámbito de instalación de usuario ni fusión implícita de entornos. AOT utiliza los mismos selectores dentro de sus capacidades admitidas.

Las distribuciones de extensión usan datos ZIP estándar con `.vspkg` o `.zip` (sin distinción entre mayúsculas y minúsculas). `pack` toma por defecto `<name>-<version>.vspkg`; se admite la salida explícita `.zip`. `install` y `publish` validan el mismo contenido de archivo y el `veroscript-package.json` raíz. Renombrar un archivo dañado o no válido no lo hace instalable. Las URL de descarga no necesitan sufijo de archivo; los hashes y la reutilización de la caché sin conexión siguen basándose en los bytes reales.

```sh
veroscript pack ./library
veroscript pack ./library --output ./library.zip
veroscript pack ./library --output ./library-0.1.1.vspkg
veroscript publish ./library-0.1.1.vspkg
veroscript install ./library.vspkg
veroscript install ./library.zip --path "./My App"
veroscript install ./library.vspkg --root
veroscript install ./library.vspkg --root --path "D:/VeroScript/SDK/Core/0.8.1"
veroscript --path "./My App" "./My App/main.vs"
```

[Instalar y gestionar paquetes de extensión](../../../../../VeroScriptPackageManager/Resources/Docs/User/es-ES/index.md)

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/packages.md) · [de-DE](../de-DE/packages.md) · [es-ES](packages.md) · [fr-FR](../fr-FR/packages.md) · [it-IT](../it-IT/packages.md) · [ja-JP](../ja-JP/packages.md) · [ko-KR](../ko-KR/packages.md) · [pt-BR](../pt-BR/packages.md) · [ru-RU](../ru-RU/packages.md) · [zh-CN](../zh-CN/packages.md) · [zh-TW](../zh-TW/packages.md)
