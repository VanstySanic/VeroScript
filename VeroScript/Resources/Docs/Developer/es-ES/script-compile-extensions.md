# Extensiones de compilación de scripts

Las extensiones de compilación son módulos ordinarios de VeroScript que utilizan `std::compiler` para registrar documentación de anotaciones y procesadores. Core los carga antes del procesamiento del código fuente de negocio. La ejecución en tiempo de ejecución utiliza el bytecode de negocio generado.

## Carga y registro

Coloque una importación literal de extensión al principio del punto de entrada de negocio, después de comentarios opcionales, espacios en blanco, BOM o importaciones anteriores de compilador:

```vs
import compiler "builder.vs";
```

Una importación ordinaria proporciona código auxiliar; `import compiler` ejecuta el registro y expresa dependencias de registro. Los ciclos se rechazan. Los módulos de negocio posteriores solo pueden usar extensiones ya cargadas por el punto de entrada o la configuración del host. Las extensiones no pueden depender de su propia sintaxis no registrada.

Los hosts proporcionan `FCompileOptions::ScriptCompileExtensions.Roots` (`Path` y `RegistrationEntry` opcional). El cargador, la `Session` de C++ y Codegen comparten esta configuración. `bAllowSourceImports=false` desactiva la activación desde código fuente mientras conserva las raíces configuradas. Las superposiciones de origen, las rutas de importación y las raíces de biblioteca estándar utilizan el cargador existente.

Una extensión importa `compiler.vs` y exporta su punto de entrada raíz de registro:

```vs
import "compiler.vs";
export void register_extension(std::compiler::registration reg) {}
```

Una factoría de procesador no toma argumentos y devuelve `fn(std::compiler::context,std::compiler::output)->void`. Cada tarea de compilación crea un estado de VM nuevo, registra una vez y crea sus factorías una vez. Las devoluciones de llamada conservan el estado de su tarea entre fases. Los procesadores nativos y de script comparten el orden y las comprobaciones de conflictos. El registro de documentación por sí solo no tiene comportamiento ejecutable.

## Servicios y propiedad

El contexto expone fase, evento, módulo, declaraciones, tipos, parámetros, valores predeterminados, modificadores, genéricos, anotaciones, comentarios y rangos de origen. La salida admite `add_declaration`, `edit_source`, `replace_declaration`, `complete_body`, `replace_body`, `set_metadata`, `report_diagnostic` y `submit_operation`. La operación completa transporta metadatos secundarios y correspondencias de origen. Sigue sometiéndose a las comprobaciones de permisos, instantáneas, conflictos y semántica del núcleo.

El registro, el acceso a servicios de contexto y la salida solo son válidos durante sus llamadas. Los valores propios de solo lectura pueden conservarse; los ámbitos obsoletos no pueden editar lotes posteriores. Los rangos de bytes UTF-8 no pueden dividir caracteres. Los genéricos se procesan una vez en el momento de la declaración y luego se sustituyen normalmente. Las implementaciones de usuario, las sobrescrituras virtuales y los cuerpos predeterminados siguen la canalización común.

La inicialización, el registro, las factorías y las devoluciones de llamada comparten un presupuesto total de instrucciones y tiempo y el control de cancelación. Las VM de compilación prohíben la consola, el acceso directo a archivos y entorno, las tareas, los cambios de directorio, las direcciones nativas y los relojes. Los hosts proporcionan explícitamente enlaces nativos adicionales; el no determinismo no declarado desactiva la reutilización de resultados preparados. Esto no constituye un entorno aislado completo para código nativo no confiable.

La configuración y `read_dependency` devuelven valores propios de solo lectura. Las rutas de recursos son relativas a la raíz de la extensión activa. El código fuente, los bytes de paquete, la configuración, los contratos de servicio y las dependencias presentes o ausentes participan en la validación de caché.

## Paquetes e integración

`CompileScriptCompileExtensionSource` compila una extensión sin ejecutar el registro. Compile un paquete de biblioteca y copie `CompileExtensionManifest` en las opciones del paquete. La carga valida el punto de entrada, la versión, la huella digital del servicio, los enlaces y las dependencias antes de la inicialización. Los paquetes de negocio con genéricos abiertos reproducen las operaciones generadas sin ejecutar la extensión productora.

Los hosts C++ utilizan las opciones `ScriptCompileExtensions`; C utiliza `vs_interop_session_set_script_compile_options`; C# utiliza `SetScriptCompileExtensions` y Python `set_script_compile_extensions`. Los cambios de configuración de sesión requieren una sesión inactiva en su hilo creador. La CLI admite `--compiler-extension`, `--compiler-config`, `--no-compiler-imports`, `--compiler-instructions`, `--compiler-timeout` y `compiler-package source.vs output.vslib`.

Las herramientas y el AOT desde código fuente comparten el programa preparado de Core; la salida independiente no conserva la VM de procesadores. JIT ejecuta el programa de negocio, mientras que las extensiones de compilación utilizan siempre la VM. Las cachés preparadas revalidan la configuración y las dependencias de procesamiento, así como la propia clave de origen/importación del host.

Para un arranque solo desde código fuente con evidencia completa de lecturas de origen e importaciones resueltas, la coincidencia de caché puede ignorar el contenido de superposiciones que el arranque no leyó. La reutilización sigue comprobando los orígenes leídos realmente y resolviendo de nuevo las importaciones registradas. Si la evidencia está incompleta o el arranque tiene dependencias binarias, todo el contenido de las superposiciones debe coincidir. Un acierto sigue cargando el trabajo de arranque al presupuesto actual de evaluación de constantes.

Ejemplos: [builder.vs](../../../Examples/ScriptCompileExtensions/builder.vs), [main.vs](../../../Examples/ScriptCompileExtensions/main.vs).

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/script-compile-extensions.md) · [de-DE](../de-DE/script-compile-extensions.md) · [es-ES](script-compile-extensions.md) · [fr-FR](../fr-FR/script-compile-extensions.md) · [it-IT](../it-IT/script-compile-extensions.md) · [ja-JP](../ja-JP/script-compile-extensions.md) · [ko-KR](../ko-KR/script-compile-extensions.md) · [pt-BR](../pt-BR/script-compile-extensions.md) · [ru-RU](../ru-RU/script-compile-extensions.md) · [zh-CN](../zh-CN/script-compile-extensions.md) · [zh-TW](../zh-TW/script-compile-extensions.md)
