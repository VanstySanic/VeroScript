# Referencia de la biblioteca estándar

La biblioteca estándar de VeroScript proporciona módulos para algoritmos comunes, agregación numérica, estado aleatorio determinista, cadenas, matemáticas, archivos, rutas, concurrencia y eventos. Un script puede importar `core.vs` para obtener la biblioteca en tiempo de ejecución agregada o importar únicamente los módulos que necesite.

Utilice el espacio de nombres público completo al llamar a funciones pertenecientes a un módulo, como `std::strings::join` o `std::concurrent::spawn`. Las grafías globales sin calificar se rechazan. Los tipos básicos y las funciones directas como `array<T>` y `print` siguen aceptando sus nombres canónicos. Los alias de espacio de nombres no sustituyen la importación obligatoria del módulo. [std](../language-basics/standard-namespace.md).

## Índice de módulos

- [Funciones integradas](builtins.md): salida en tiempo de ejecución, conversiones, funciones numéricas y de entorno; los envoltorios de entrada requieren `io.vs`.
- [Punto de entrada principal](core.md): reexporta los módulos en tiempo de ejecución listados en esa referencia; `compiler.vs` requiere una importación explícita.
- [Cadenas](string.md): búsqueda, corte, división, unión, recorte, conversión de mayúsculas y minúsculas, reemplazo y formateo.
- [Matemáticas](math.md): trigonometría, raíces cuadradas, redondeo y acotación.
- [Algoritmos](algorithm.md): ordenación genérica de arreglos, inversión, búsqueda, conteo y búsqueda binaria.
- [Numérico](numeric.md): acumulación genérica, sumas y promedios.
- [Aleatorio](random.md): flujos pseudoaleatorios deterministas con estado independiente explícito.
- [E/S](io.md): archivos, directorios, entrada estándar y directorio de trabajo.
- [Rutas](path.md): nombres de archivo, nombres de directorio, extensiones y unión de rutas.
- [Concurrencia](concurrent.md): canales, tareas aisladas, espera de tareas y cancelación cooperativa.
- [Eventos](events.md): delegados unidifusión y multidifusión.
- [Memoria administrada](memory.md): identidad de referencia de `std::memory`, búferes binarios, orden de bytes y vistas compartidas.
- [Atributos y métodos invocables](attribute.md): valores observables `std::attribute<T>` y métodos invocables `std::bind_method<F>`.
- [Internacionalización de aplicaciones — std::i18n](i18n.md): catálogos de configuración regional de `std::i18n`, búsqueda de mensajes y formateo.
- [Rasgos de tipo en tiempo de compilación — std::traits](traits.md): consultas de tipos en tiempo de compilación y transformaciones `*_t` de `std::traits` (`traits.vs` / `core.vs`).
- [Fundamentos de la biblioteca estándar](foundation.md): utilidades fundamentales en tiempo de ejecución, auxiliares compartidos y convenciones básicas.
- [variant — Contenedor de valor dinámico](variant.md): contenedores de valores de tipado dinámico e inspección de tipos en tiempo de ejecución.
- [Extensiones de compilación](compiler.md): API de extensiones en tiempo de compilación (requiere un `import "compiler.vs";` explícito; no se reexporta mediante `core.vs`).

## Convenciones de importación

Importar la biblioteca completa:

```VeroScript
import "core.vs";
```

O importar módulos individuales:

```VeroScript
import "string.vs";
import "path.vs";
```

Las funciones de la biblioteca estándar suelen ser declaraciones exportadas. Sus tipos de parámetros y de retorno se definen mediante la implementación del módulo correspondiente; las operaciones que involucran archivos, hilos o el entorno anfitrión también pueden depender de los permisos en tiempo de ejecución y de la configuración del anfitrión.

Importe `compiler.vs` de forma explícita en una extensión de compilación. No se reexporta mediante `core.vs`, e importarlo en código ordinario en tiempo de ejecución no otorga autoridad de compilación.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/standard-library/index.md) · [de-DE](../../de-DE/standard-library/index.md) · [es-ES](index.md) · [fr-FR](../../fr-FR/standard-library/index.md) · [it-IT](../../it-IT/standard-library/index.md) · [ja-JP](../../ja-JP/standard-library/index.md) · [ko-KR](../../ko-KR/standard-library/index.md) · [pt-BR](../../pt-BR/standard-library/index.md) · [ru-RU](../../ru-RU/standard-library/index.md) · [zh-CN](../../zh-CN/standard-library/index.md) · [zh-TW](../../zh-TW/standard-library/index.md)
