# Tutoriales de VeroScript

Estas páginas están organizadas en torno a la realización de tareas. Cada tutorial parte de un objetivo pequeño, amplía el programa paso a paso y termina con ejercicios. Consulta la [documentación](../../User/es-ES/index.md) para conocer las reglas del lenguaje y todos los detalles de la API.

## Antes de empezar

Necesitas:

1. La herramienta de línea de comandos de VeroScript disponible mediante `veroscript --version`.
2. Un directorio de trabajo para los archivos de script.
3. Un editor capaz de guardar archivos de texto plano.

Las etiquetas de los bloques de código indican el lenguaje o el intérprete de comandos. Ejecuta los comandos `powershell` en PowerShell y los comandos `sh`/`bash` en el shell correspondiente; ajusta las rutas a tu sistema operativo. Los bloques `text` muestran la salida esperada. Los programas completos usan por lo general `int main` con un código de salida explícito; `void main` sigue siendo válido para ejemplos cortos que no necesitan devolver uno.

`--check` valida el programa sin invocar la función `main` de la aplicación. Las [extensiones de compilación en script](../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/compiler.md) activadas pueden ejecutarse bajo los límites y la política de capacidades del compilador.

## Ruta recomendada

### Etapa 1: ejecuta tu primer script

- [01: Tu primer script](getting-started/01-first-script.md)
- [02: Comprobar, ejecutar y leer argumentos](getting-started/02-cli-and-arguments.md)

### Etapa 2: aprende la estructura del lenguaje

- [03: Valores, condiciones y bucles](language/03-values-and-control-flow.md)
- [04: Funciones y colecciones](language/04-functions-and-collections.md)
- [05: Structs, clases e interfaces](language/05-structs-classes-and-interfaces.md)
- [06: Referencias, retornos por referencia y capturas de lambdas](language/06-references-and-captures.md)
- [07: Módulos, importaciones y el preprocesador](language/07-modules-and-preprocessor.md)

### Etapa 3: crea programas útiles

- [08: Cadenas, archivos y rutas](standard-library/08-strings-files-and-paths.md)
- [09: Concurrencia y eventos](standard-library/09-concurrency-and-events.md)
- [20: Leer y copiar un paquete binario](standard-library/20-managed-memory.md)
- [22: Formatear texto de aplicación y conservar una instantánea](standard-library/22-application-i18n.md)

### Etapa 4: distribuir e integrar

- [10: Compilar paquetes y distribuir una aplicación](toolchain/10-packages-and-distribution.md)
- [11: Depuración y generación AOT](toolchain/11-debugging-and-aot.md)
- [12: Enlaces del anfitrión e integración de scripts](advanced/12-host-bindings.md)
- [13: Reflexión en tiempo de ejecución](advanced/13-reflection.md)
- [16: Entrada interactiva en el SDK de WebAssembly](toolchain/16-web-interactive-input.md)
- [17: Valores opcionales, referencias débiles e identificadores compartidos de struct](advanced/17-value-utility-types.md)
- [18: Elegir y usar los módulos de la cadena de herramientas C++](cpp/index.md)
- [Herramientas de código fuente de Python](python/index.md)
- [Herramientas de código fuente de C#](csharp/index.md)
- [Flujo de trabajo con Tooling: conectar un editor y un depurador](toolchain/17-tooling-workflow.md)
- [19: Ejecutar un script en una aplicación móvil](toolchain/19-mobile-embedding.md)
- [21: Instalar un paquete de extensión local](toolchain/21-package-manager.md)
- [23: Compilar una biblioteca y una aplicación](toolchain/23-application-build.md)
- [24: Colecciones, navegación y diálogos](toolchain/24-gui-collections.md)

### Etapa 5: estandarizar un proyecto

- [14: Usar el espacio de nombres estándar `std`](advanced/14-standard-namespace.md)
- [15: Configurar un espacio de trabajo y la localización de diagnósticos](toolchain/15-workspace-and-localization.md)

## Cómo usar estos tutoriales

Completa las dos primeras etapas en orden. Los tutoriales de la Etapa 3 están orientados a tareas y pueden seleccionarse según tus necesidades; la Etapa 4 está pensada para scripts listos para entregarse o integrarse.

Cada tutorial puede leerse de forma independiente, pero no omitas `--check`: detecta problemas de sintaxis, tipos e importaciones antes de la ejecución. Haz los ejercicios aunque el cambio sea pequeño; modificar una entrada o añadir una rama basta para comprobar que has entendido el ejemplo.

## Referencias

- [Fundamentos del lenguaje](../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/index.md): sintaxis y semántica.
- [Referencia de la biblioteca estándar](../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/index.md): firmas de funciones y límites.
- [Cadena de herramientas](../../User/es-ES/toolchain/index.md): CLI, paquetes, depuración e integración con anfitriones.
- [Índice de ejemplos ejecutables](../../../../VeroScript/Resources/Docs/User/es-ES/examples.md): ejemplos distribuidos agrupados por tema.

<!-- docs-navigation -->

---

[Tutoriales](index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
