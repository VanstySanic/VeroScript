# Introducción a VeroScript

VeroScript es un lenguaje de scripting multiplataforma diseñado para su uso integrado. Emplea una sintaxis familiar de estilo C++, pero cuenta con su propio sistema de tipos, sistema de módulos y tiempo de ejecución. Los archivos de código fuente utilizan la extensión `.vs`.

El tiempo de ejecución nativo y los SDK tienen como destino Windows, Linux y macOS. Los hosts de navegador y JavaScript utilizan el [SDK de WebAssembly](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/es-ES/index.md); Android e iOS utilizan los [adaptadores móviles experimentales](../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/es-ES/index.md). Los componentes, backends de ejecución y paquetes disponibles dependen del destino y de la versión del producto; consulte [Instalación y distribución](../../../../../VeroScriptInstaller/Resources/Docs/User/es-ES/index.md) y la guía del SDK correspondiente para conocer los requisitos de despliegue.

VeroScript resulta útil cuando parte de la lógica de una aplicación debe desarrollarse, comprobarse, ejecutarse y recargarse de forma independiente del programa host. Entre los casos habituales se encuentran la lógica de juegos, herramientas de edición, tareas de automatización y extensiones de aplicaciones.

VeroScript no es un subconjunto de C++, ni es un intérprete capaz de ejecutar código fuente C++ arbitrario. Su sintaxis y su modelo de objetos están influidos por C++, pero el lenguaje define su propia semántica de tipos, modelo de memoria y capacidades en tiempo de ejecución.

## Modelo de ejecución

Por lo general, un script sigue este recorrido desde el código fuente hasta su ejecución:

```text
.vs source file
  -> preprocessing
  -> lexical and syntactic analysis
  -> semantic analysis and compilation
  -> bytecode
  -> execution by the VeroScript VM
```

El preprocesador admite compilación condicional, macros de tipo objeto y de tipo función, conversión a cadena, concatenación de tokens e inclusión de archivos. El compilador realiza comprobación de tipos, resolución de sobrecargas, instanciación genérica, comprobaciones de herencia y otros análisis semánticos. Los módulos se organizan mediante `import` y `export`; el cargador de módulos resuelve las rutas de módulos, importaciones implícitas, dependencias de paquetes y ciclos de importación.

La ejecución normal se basa en la máquina virtual y utiliza de forma predeterminada el backend mixto. En plataformas compatibles puede emplearse un backend de ejecución más rápido, mientras la VM permanece disponible como respaldo. VeroScript también puede generar cachés de bytecode para reducir el trabajo de compilación en arranques posteriores.

Consulte [Herramienta de línea de comandos — Selección de backend](../../../../../VeroScriptCli/Resources/Docs/User/es-ES/index.md#cli-backend-policy).

El rendimiento depende de la carga de trabajo y del backend. Mida una ejecución representativa de tipo release, mantenga fijos los datos de entrada y el backend, y permita un calentamiento normal antes de extraer conclusiones. Las cachés de compilación reducen el coste de compilación al iniciar; no cambian el coste del trabajo real del script.

## Alcance del lenguaje

La siguiente tabla ofrece una visión rápida del lenguaje. La sintaxis y las reglas detalladas se encuentran en la referencia del lenguaje correspondiente.

| Área | Características principales |
| --- | --- |
| Valores primitivos | Enteros, valores de punto flotante, booleanos, cadenas, cadenas anchas, enumeraciones y `nullptr` |
| Estructuras de datos | Arreglos, mapas, conjuntos, colas, pilas, colas dobles, colas de prioridad y canales |
| Sistema de tipos | `struct`, `class`, `interface`, espacios de nombres, alias de tipos y control de acceso |
| Orientación a objetos | Herencia, interfaces, métodos virtuales, sobrescrituras, miembros estáticos, constructores y destructores |
| Genéricos y sobrecargas | Tipos y funciones genéricos, restricciones `where`, `requires` y `concept`, parámetros predeterminados de tipo/valor y sobrecarga de funciones, métodos y operadores |
| Funciones | Argumentos predeterminados, argumentos variádicos, parámetros por referencia, retornos por referencia, alias de referencia, valores de función, lambdas y capturas por referencia |
| Flujo de control | Condiciones, bucles, `foreach`, `switch`, saltos, etiquetas e instrucciones de retorno |
| Biblioteca estándar | Cadenas, rutas, matemáticas, formateo, archivos, entrada/salida y concurrencia |

Utilice `struct` para datos con semántica por valor y `class` para datos con identidad y ciclo de vida compartidos. Las interfaces, la herencia, el despacho virtual y los genéricos son los mecanismos principales para construir abstracciones reutilizables en scripts.

## Ejecución de un script

Utilice la herramienta de línea de comandos para ejecutar un script directamente:

```powershell
veroscript hello.vs
```

Algunos comandos habituales son:

```powershell
# Check without executing
veroscript --check hello.vs

# Start debugging mode
veroscript --debug hello.vs

# Package as a runnable application
veroscript --emit-package app.vsapp hello.vs
```

Un script debe proporcionar un punto de entrada `main`. El punto de entrada puede devolver `int` o `void`. Se recomienda `int main` porque su valor de retorno se convierte en el código de salida del proceso; `void main` sigue siendo compatible y se trata como una salida correcta. Las dos formas habituales son:

```VeroScript
int main()
{
	print("Hello, World!");
	return 0;
}
```

```VeroScript
int main(string[] args)
{
	print(len(args));
	return 0;
}
```

Los argumentos de la línea de comandos están disponibles mediante `args`; la ruta del propio script no se incluye en `args`.

VeroScript utiliza tres formatos de archivo habituales: `.vsapp` es un paquete de aplicación ejecutable, `.vslib` es un paquete de biblioteca importado por otros scripts y `.vsbc` es un archivo de caché de bytecode. Un paquete de biblioteca no puede ejecutarse directamente como aplicación.

## Integración en un host C++

Uno de los casos de uso principales de VeroScript es su integración en una aplicación C++. El host puede cargar o compilar scripts, invocar funciones, métodos y constructores de script y exponer funcionalidad del host a los scripts. Los enlaces disponibles incluyen funciones nativas, tipos del host, campos, métodos, operadores, tipos genéricos y alias de tipos.

`VeroScriptEngine` proporciona puntos de entrada de alto nivel para comprobar y ejecutar scripts. `VeroScriptSession` está pensado para integraciones que necesitan un control más fino sobre módulos, enlaces y estado en tiempo de ejecución. El host también puede recibir devoluciones de llamada de diagnóstico, salida y depuración, así como inspeccionar o modificar tipos, campos y variables globales de script.

Los hosts que no sean C++ pueden utilizar la ABI C11/C++17 `VeroScriptInterop`. Proporciona llamadas entre lenguajes, enlaces con el host, paquetes, JSON de reflexión, serialización y devoluciones de llamada mediante identificadores opacos de sesión y valor sin requerir diseños de objetos C++. Las integraciones de navegador y WebAssembly utilizan el SDK independiente `VeroScriptWebAssembly`, que proporciona un contenedor TypeScript, detección de catálogos de idioma, comprobación/ejecución de código fuente en memoria y archivos virtuales importados.

La recarga en caliente es opcional y está desactivada de forma predeterminada. Las variables globales, objetos, contenedores y cierres compatibles pueden migrar, incluido `this` capturado, cuando la identidad de la función y los nombres y tipos de captura siguen siendo compatibles. Los canales activos, los cambios de tipo incompatibles y los diseños de captura modificados se rechazan. Los efectos secundarios nativos del host quedan fuera de la transacción de estado del script.

## Herramientas y AOT

Las herramientas del lenguaje comparten las bases de preprocesamiento y análisis semántico del compilador. Pueden proporcionar diagnósticos, esquemas de documento, tokens semánticos, navegación, información al pasar el cursor, autocompletado, ayuda de firmas, búsqueda de referencias, renombrado y formateo. El depurador utiliza DAP y se ejecuta a través de la ruta de la VM.

Para despliegues que no necesitan carga dinámica, el backend AOT puede generar código fuente C++17 y pasar el resultado a un compilador nativo. La ejecución AOT y la ejecución en VM son opciones de despliegue distintas; la elección adecuada depende de los requisitos de compilación, distribución y depuración de la aplicación host.

## Notas de versión

Este documento describe las capacidades públicas actuales de VeroScript. Los scripts, cachés de bytecode, paquetes y enlaces con el host deben utilizar versiones compatibles.

VeroScript mantiene deliberadamente su propio límite de tiempo de ejecución. La versión actual no proporciona semántica de punteros en script; las cláusulas finales `requires (...)`, las declaraciones `concept`, las abreviaturas `template<Concept T>` (dentro del alcance v1 documentado), `__VA_OPT__` para macros variádicas, las capturas por referencia, los retornos por referencia y la reflexión en tiempo de ejecución son capacidades públicas sujetas a las reglas propias de tipos y ciclo de vida de VeroScript. Las interfaces gráficas de usuario quedan fuera del tiempo de ejecución del núcleo.

Comience por el [inicio de la documentación](../../../../../Resources/Docs/User/es-ES/index.md). Consulte [Fundamentos del lenguaje](language-basics/index.md) para sintaxis y semántica, [Referencia de la biblioteca estándar](standard-library/index.md) para las API de la biblioteca y [Cadena de herramientas](../../../../../Resources/Docs/User/es-ES/toolchain/index.md) para la línea de comandos, depuración, AOT, integración con el host, WebAssembly/WASM y los SDK de Interop.

<a id="backend-selection"></a>

## Selección de backend de servicio

Cuando un host o la CLI proporciona un entorno de módulos instalado o desplegado, un backend omitido hereda `services.<service>.backend` de ese entorno. Sin una opción configurada, `auto` prueba los candidatos habilitados en orden ascendente de identificador de backend y elige la primera factoría compatible que pueda crearse. Los identificadores explícitos, factorías y solicitudes de archivo o directorio tienen prioridad; un fallo no selecciona otro identificador. Los identificadores designan backends de servicio, como `asmjit`; los nombres de instalación designan paquetes, como `vs-asmjit`.

`auto` sobrescribe explícitamente un valor predeterminado del entorno. `none` desactiva un servicio; un valor de backend almacenado explícitamente como vacío también significa desactivado. Un valor omitido es distinto de un valor almacenado vacío. La VM ensamblada de un producto es un respaldo únicamente cuando la selección automática de paquetes no encuentra ningún intérprete utilizable. La ausencia de un JIT opcional deja a Mixed en la VM; un JIT forzado requiere un backend compatible disponible. Un servicio obligatorio informa de un fallo si ningún candidato funciona.

La selección se ejecuta durante la creación y preparación de la factoría, nunca mientras se ejecuta la lógica de negocio. No repite operaciones tras un error en tiempo de ejecución. Los dominios de intérprete permanecen fijos una vez iniciada la ejecución. Las cuotas, la cancelación, la limpieza acotada, la depuración y la recarga en caliente conservan sus reglas de ejecución existentes. Las factorías y las instancias conservan sus propietarios de módulo o entorno.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/introduction.md) · [de-DE](../de-DE/introduction.md) · [es-ES](introduction.md) · [fr-FR](../fr-FR/introduction.md) · [it-IT](../it-IT/introduction.md) · [ja-JP](../ja-JP/introduction.md) · [ko-KR](../ko-KR/introduction.md) · [pt-BR](../pt-BR/introduction.md) · [ru-RU](../ru-RU/introduction.md) · [zh-CN](../zh-CN/introduction.md) · [zh-TW](../zh-TW/introduction.md)
