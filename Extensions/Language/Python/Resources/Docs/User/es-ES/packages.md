# Paquetes, reflexión y localización en Python

## Paquetes

Consulta [SDK de Interop — Paquetes y recarga en caliente](../../../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md#package-container-format).

`Package.from_file(path)` analiza un paquete desde disco, y `package_kind` identifica si se trata de un paquete de aplicación o de biblioteca. La propiedad `canonical_signed_bytes` devuelve la secuencia exacta de bytes canónica a la que debe aplicarse una firma de editor. Una sesión puede cargar, recargar o compilar paquetes mediante `load_package`, `reload_package` y `build_package_file`.

Un `Package` analizado es una instantánea inmutable. Crea un nuevo objeto para leer bytes distintos; volver a llamar a `__init__` lanza `veroscript.Error`.

`Session.build_package_file` devuelve los bytes del paquete y un `RunResult`:

```Python
from veroscript import Package, PackageKind, Session

with Session() as builder:
	data, result = builder.build_package_file(
		"main.vs",
		kind=PackageKind.APPLICATION,
		package_name="example",
		package_version=1,
		metadata={"build": b"release"},
	)
	if not result.success:
		raise RuntimeError(result.diagnostics)

package = Package(data)
with Session() as runner:
	loaded = runner.load_package(package)
	if loaded.success:
		runner.run()
```

`PackageKind.APPLICATION` crea un paquete de aplicación ejecutable; `PackageKind.LIBRARY` crea un paquete de biblioteca. Un paquete analizado posee su identificador nativo y puede sobrevivir a la sesión que creó sus bytes. El análisis de paquetes valida la estructura del contenedor, no la autenticidad del editor. Verifica la firma del editor sobre los bytes firmados canónicos del paquete antes de cargar datos que no sean de confianza.

## Reflexión y metadatos de enlaces

`session.reflection()` devuelve el JSON de reflexión del tiempo de ejecución decodificado en mapeos de Python. `session.bindings()` devuelve metadatos de los enlaces del host registrados. Estos objetos describen declaraciones y metadatos de herramientas; no son la implementación en tiempo de ejecución de los tipos correspondientes.

Las superposiciones de código fuente son útiles con flujos de trabajo de reflexión y editores:

```Python
with Session(source_overlays={
	"virtual/helper.vs": "export int Answer() { return 42; }",
}) as session:
	session.load_source(
		'import "helper.vs"; int main() { print(Answer()); return 0; }',
		"virtual/main.vs",
	)
	metadata = session.reflection()
```

## Referencias de objetos

`enumerate_object_references(instance)` acepta un `Value` de objeto de script y debe llamarse en el hilo creador de la sesión mientras esta está inactiva. Devuelve una tupla de registros `ExternalReference`. Cada `kind` es `ExternalReferenceKind.SCRIPT_OBJECT` o `ExternalReferenceKind.HOST_OBJECT`; cada `value` posee un contenedor `Value` clonado. Esto copia la referencia preservando la identidad del objeto, no el grafo de objetos. La tupla y sus valores pueden retenerse después de la enumeración y no son vistas prestadas de callbacks. Siguen aplicándose las reglas normales de valores, sesión, liberación e hilos.

## Localización de diagnósticos

```Python
from veroscript import available_languages, get_language, set_language

print(available_languages())
set_language("zh-CN")
print(get_language())
```

La selección de idioma es a nivel de proceso. Los diagnósticos del tiempo de ejecución usan el catálogo seleccionado y recurren al texto autoritativo en inglés cuando falta un catálogo o una traducción. Usa `merge_catalog_directory(directory, override_existing=False)` para agregar catálogos de aplicación sin reemplazar el árbol de catálogos del tiempo de ejecución.

## Compatibilidad y rendimiento

`ABI_VERSION`, `RUNTIME_VERSION` y `CAPABILITIES` identifican el tiempo de ejecución nativo cargado. Comprueba las capacidades antes de depender de características opcionales como paquetes, reflexión, valores de contenedor, diagnósticos del JIT, recarga en caliente o gobierno de ejecución. El gobierno de ejecución cubre los límites cooperativos de instrucciones/tiempo, la cancelación y la política de capacidades de la biblioteca estándar.

Las estadísticas JIT exponen contadores de compilación, despacho, respaldo, presupuesto y rutas rápidas. El contador `direct_native_calls` registra llamadas JIT con ámbito de generación que alcanzaron otra entrada nativa sin pasar por el puente de valores de la VM. Estos valores son evidencia de diagnóstico para una sesión concreta, no una promesa de una aceleración fija. Para mediciones, usa una ejecución normal, una carga de trabajo representativa, un backend y entradas fijas y un calentamiento controlado.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/packages.md) · [de-DE](../de-DE/packages.md) · [es-ES](packages.md) · [fr-FR](../fr-FR/packages.md) · [it-IT](../it-IT/packages.md) · [ja-JP](../ja-JP/packages.md) · [ko-KR](../ko-KR/packages.md) · [pt-BR](../pt-BR/packages.md) · [ru-RU](../ru-RU/packages.md) · [zh-CN](../zh-CN/packages.md) · [zh-TW](../zh-TW/packages.md)
