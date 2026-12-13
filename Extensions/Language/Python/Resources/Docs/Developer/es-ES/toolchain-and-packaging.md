# Cadena de herramientas y contrato de paquetes de Python

## Contrato estricto de las herramientas estáticas

El frontend informa `PYF0003` cuando una clase repite una declaración de campo, valor de enumeración, propiedad o método; solo se permite el establecedor de propiedad único correspondiente. El transpilador acepta `None` únicamente como retorno invocable, exige que cada constructor declare `-> None`, exige que el receptor de instancia sea un parámetro posicional obligatorio `self` y acepta únicamente `@staticmethod` como decorador de método.

Antes del enlace en tiempo de ejecución, BindGen también valida el Binding Catalog completo y los invocables reales de Python. Rechaza constructores duplicados o nombres de miembros visibles repetidos, firmas de campo/getter/setter que no coincidan y constructores, funciones, métodos y descriptores de acceso de propiedades cuya forma posicional obligatoria no coincida exactamente con el catálogo. Estos fallos no registran parcialmente los enlaces ni reemplazan los artefactos generados.

## Extensión nativa

`VeroScriptPython` es una extensión de CPython, no una distribución integrada de Python. CMake requiere un intérprete de CPython y `Development.Module` para Python 3.11 a 3.15. La implementación seleccionada debe ser CPython; cualquier otra implementación de Python se rechaza en lugar de producir silenciosamente una extensión incompatible.

La extensión enlaza `VeroScriptInterop`, usa el sufijo de ABI de CPython de la plataforma y coloca la biblioteca Interop junto al paquete importable. La compilación también despliega los árboles coincidentes `localization/` y `stdlib/` junto al paquete para que las pruebas y las importaciones locales no requieran cambios globales en PATH ni en las rutas de bibliotecas.

## Herramientas y componentes

Los paquetes Frontend, BindGen, Transpiler y Python AOT se instalan como componentes de herramientas de Python. Sus objetivos de CMake usan el intérprete seleccionado para las pruebas e instalan rutas relativas de site-packages para que un prefijo preparado siga siendo reubicable. El wheel de tiempo de ejecución contiene la extensión nativa, la biblioteca Interop, el código fuente Python, la información de tipos, la biblioteca estándar y los activos de catálogos.

## Verificación de la versión

La validación de distribución comprueba la importabilidad, la ubicación de la biblioteca nativa, la concordancia de versiones, el contenido del paquete, el comportamiento del wheel y de la distribución fuente, y la matriz admitida de intérpretes y plataformas. Un paquete que solo funcione desde el árbol fuente del repositorio no es un artefacto de publicación válido.

## Publicación de la matriz de wheels

La publicación completa del módulo de Python deriva su matriz de intérpretes de `Extensions/Language/Python/pyproject.toml`: `requires-python` y la selección de `cibuildwheel` deben coincidir, cubriendo actualmente CPython 3.11–3.15. Prepara los cinco intérpretes nativos para el sistema operativo y la arquitectura de destino; el descubrimiento utiliza comandos con versión y el lanzador `py` de Windows. La publicación completa en Windows acepta `-PythonExecutables`; Unix acepta argumentos `--python-executable` repetidos. `VEROSCRIPT_PYTHON_EXECUTABLES` es una lista alternativa, separada por `;` en Windows o `:` en Unix. Las versiones faltantes, compilaciones de depuración, intérpretes sin GIL y discrepancias de arquitectura fallan en la comprobación previa; los intérpretes no se instalan automáticamente.

Ejecuta lo siguiente desde la raíz del repositorio para comprobar el conjunto de intérpretes de Windows x64 sin compilar. Selecciona el destino que coincida con el host nativo; el punto de entrada independiente acepta argumentos `--python` repetidos para rutas explícitas.

```text
python Resources/Tools/Packaging/build-veroscript-python-wheels.py --target win-x64 --check-interpreters
```

La canalización crea una distribución fuente y compila cada wheel a partir de ella en un directorio fuente/compilación separado. Cada wheel se instala en un entorno nuevo con el intérprete correspondiente y luego se comprueba con todas las suites de paquete instalado seleccionadas por `Extensions/Language/Python/Resources/Tools/Packaging/test-wheel.py` y `pip check`. La publicación completa requiere el conjunto completo de ABI de wheels, la distribución fuente, etiquetas e identidades nativas coherentes y licencias empaquetadas. `pythonWheelVersions` en el manifiesto del módulo registra la matriz para auditorías sin una copia de trabajo; la publicación parcial de componentes sigue siendo parcial. Seleccionar Python sigue compilando y validando esta matriz con `-SkipBuild` o `--skip-build`.

El sdist de Python se almacena una sola vez en `Release/Extensions/Language/Python/any/<version>/packages/`; los wheels se seleccionan por sus etiquetas reales de plataforma/ABI y solo pueden compartir un manifiesto cuando esas etiquetas lo justifiquen. Los índices de destino hacen referencia conjunta a los manifiestos de sdist y wheel. Audita los miembros reales del sdist en busca de cachés `.cxx`, `.gradle` y `.externalNativeBuild` incluso cuando la copia de trabajo esté limpia; están explícitamente excluidos en `pyproject.toml` y son rechazados por la verificación de distribución fuente. Conserva los archivos fuente, encabezados, scripts de compilación, metadatos y avisos legales necesarios para compilar tras una extracción aislada.

Los módulos nativos del SDK/instalador conservan la única ABI de CPython de la compilación principal. Los wheels de Linux mantienen sus etiquetas nativas reales; la matriz no establece compatibilidad con `manylinux` ni `musllinux`.

## Mantenimiento de localización

Cada herramienta de Python posee sus propios catálogos `Resources/Localization/<culture>/`; solo los mensajes compartidos pertenecen al área de Python. El despliegue los combina sin ID `python_tools.*` duplicados. Los archivos deben ser objetos JSON UTF-8 con ID únicos y valores de cadena no vacíos. Una cultura corrupta se omite y se intenta con la siguiente cultura coincidente.

Los catálogos en inglés definen los ID de mensaje aceptados y el contrato de argumentos posicionales. Las traducciones pueden reordenar `{0}`, `{1}` y otros argumentos numerados, pero deben conservar su conjunto de índices; los campos con nombre y el acceso por atributo/índice no son compatibles. Escapa las llaves literales como `{{` y `}}`. Las plantillas faltantes o no válidas recurren al catálogo inglés efectivo y luego al inglés integrado si falla el formateo. Mantén pasando las pruebas de regresión de localización del frontend y las comprobaciones de despliegue localizado antes de publicar.

El JSON mal formado, los ID de mensaje duplicados, los valores que no sean cadenas o estén en blanco y el UTF-8 no válido rechazan la cultura afectada. Los ID presentes solo en traducciones se ignoran.

<a id="python-package"></a>

El grupo de Python es propietario del proyecto PEP 517 en `Extensions/Language/Python/pyproject.toml`. Desde la raíz del repositorio, los comandos siguientes compilan y auditan un candidato local de wheel/distribución fuente. Instalar desde la copia de trabajo usa `python -m pip install ./Extensions/Language/Python`. Las entradas nativas de la distribución fuente son autocontenidas; la compilación aún necesita los archivos de desarrollo de CPython seleccionados y la cadena de herramientas nativa. `VEROSCRIPT_PYTHON_INSTALL_DIR` es un destino de instalación relativo para que la preparación de CMake siga siendo reubicable. Ejecuta `cibuildwheel` desde la raíz del repositorio al producir la matriz configurada de wheels; sus compilaciones y el validador no suben una publicación. Los metadatos de versión derivan de `VeroScriptVersion.h` y deben coincidir con el tiempo de ejecución cargado.

```sh
python -m pip install build
python -m build Extensions/Language/Python --outdir .tmp/python-dist
python Extensions/Language/Python/VeroScriptPython/Resources/Tools/Packaging/validate_distribution.py .tmp/python-dist --expected-version 0.7.1
```

## Auditorías de metadatos de distribución

Los límites `Requires-Python` del wheel y de la distribución fuente deben coincidir con toda la matriz declarada, actualmente `>=3.11,<3.16`. Cada artefacto suministrado se comprueba incluso durante una publicación parcial. Los sufijos de extensión de Windows deben coincidir con `win32`, `win_amd64` o `win_arm64` y la ABI de CPython seleccionada. La etiqueta de versión mínima de un wheel de macOS debe cubrir el sistema operativo mínimo requerido tanto por su extensión como por la biblioteca Interop empaquetada. El ensamblaje cruzado preserva el compilador configurado, la cadena de herramientas, la plataforma del generador y los ajustes de despliegue, y comprueba los encabezados de CPython de destino antes de compilar la extensión.

Los wheels de escritorio y de compilación cruzada también incrustan `veroscript/interop-identity.json` (o `.dist-info/veroscript-interop.json`, `REL-05`) registrando `schemaVersion`, `abiVersion`, `nativeVersion`, `target` e `interopSha256`. La verificación de publicación comprueba que la ABI exportada, la versión nativa, el destino y el resumen SHA-256 del binario Interop empaquetado coincidan exactamente con estos metadatos.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/toolchain-and-packaging.md) · [de-DE](../de-DE/toolchain-and-packaging.md) · [es-ES](toolchain-and-packaging.md) · [fr-FR](../fr-FR/toolchain-and-packaging.md) · [it-IT](../it-IT/toolchain-and-packaging.md) · [ja-JP](../ja-JP/toolchain-and-packaging.md) · [ko-KR](../ko-KR/toolchain-and-packaging.md) · [pt-BR](../pt-BR/toolchain-and-packaging.md) · [ru-RU](../ru-RU/toolchain-and-packaging.md) · [zh-CN](../zh-CN/toolchain-and-packaging.md) · [zh-TW](../zh-TW/toolchain-and-packaging.md)
