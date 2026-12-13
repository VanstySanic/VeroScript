# SDK de Python

`VeroScriptPython` es el adaptador de CPython para la ABI de VeroScript Interop. Permite a una aplicación Python cargar y ejecutar VeroScript, llamar a funciones de script, exponer callbacks y clases tipadas de Python, inspeccionar metadatos y trabajar con paquetes y valores sin utilizar tipos privados de C++ del tiempo de ejecución.

El paquete admite ejecución VM, mixta y JIT; diagnósticos estructurados; valores escalares y contenedores tipados; funciones y clases del host; superposiciones de código fuente; recarga en caliente; política y estadísticas JIT; reflexión; operaciones de paquetes; invocables retenidos; serialización externa; eventos de mutación; y localización.

## Instalación y frontera de tiempo de ejecución

Instala el wheel publicado con:

```text
python -m pip install veroscript
```

La extensión requiere que la ABI nativa de Interop coincida exactamente: `0x00000102` (0.1.2). Una discrepancia lanza `ImportError` al importar `veroscript`. Mantén juntas las bibliotecas nativas del wheel; no reemplaces su biblioteca Interop por una de otra versión. Tras una importación exitosa, `veroscript.ABI_VERSION` informa de la ABI y `veroscript.RUNTIME_VERSION` informa de la versión del tiempo de ejecución.

El wheel contiene la extensión de Python, la biblioteca Interop correspondiente, los catálogos de tiempo de ejecución, la información de tipos y los archivos de la biblioteca estándar. El tiempo de ejecución de Python lo proporciona la aplicación host. La extensión nativa es específica de la versión menor de CPython, por lo que debes instalar un wheel que coincida con la versión de Python en ejecución y su arquitectura.

El paquete está tipado: `py.typed` y el contrato nativo `_veroscript.pyi` se incluyen para los comprobadores de tipos estáticos. Los callbacks del host en Python vuelven a adquirir el GIL; las excepciones de callbacks se notifican como `CallbackError` en lugar de propagarse a través de la ABI C.

Los wheels publicados admiten CPython estándar 3.11–3.15 con el GIL habilitado; los intérpretes de depuración y sin GIL (free-threaded) no son compatibles. Elige un wheel que coincida con tu sistema operativo, arquitectura de proceso y versión menor de CPython. Los wheels de Linux conservan su compatibilidad nativa de plataforma; no asumas que un wheel compilado en otra distribución de Linux funcionará en la tuya.

El módulo nativo en un archivo o instalador del SDK de Python coincide únicamente con la versión menor de CPython utilizada para ese paquete. Para usar otra versión menor compatible, instala su wheel correspondiente en el entorno de ese intérprete.

## Ejecución mínima

```Python
from veroscript import Backend, Session

source = """
int main(string[] args)
{
	print("arguments={}", len(args));
	return 0;
}
"""

with Session(backend=Backend.MIXED, script_args=("one", "two")) as session:
	result = session.load_source(source, "main.vs")
	if not result.success:
		raise RuntimeError(result.diagnostics)
	result = session.run()
	if not result.success:
		raise RuntimeError(result.diagnostics)
```

## Mapa de documentación

- [Sesiones y ejecución](session.md): configuración, carga, llamadas, resultados, backends, política JIT, recarga en caliente y concurrencia.
- [Valores y contenedores](values.md): valores escalares, contenedores tipados, canales, propiedad e invocables retenidos.
- [Enlaces del host](host-bindings.md): funciones tipadas, decoradores, clases de Python, callbacks y manejo de mutaciones.
- [Paquetes, reflexión y localización](packages.md): paquetes, metadatos, reflexión, serialización, referencias y catálogos de idiomas.
- [Python AOT](aot.md): generación de Python independiente, paquetes de código fuente, semántica admitida y exclusiones deliberadas.
- [Frontend de Python](frontend.md): análisis estático de Python tipado y el AST de declaraciones.
- [Python BindGen](bindgen.md): declaraciones de Python tipado hacia Binding Catalog v1 y artefactos de proyecto.
- [Transpilador de Python](transpiler.md): conversión estricta de código fuente Python tipado a VeroScript validado.

La referencia del lenguaje sigue siendo la fuente de verdad para la sintaxis y la semántica de VeroScript. Este módulo documenta la frontera de Python y no convierte la sintaxis de Python en sintaxis de VeroScript.

[Python en Android e iOS](mobile.md)

## Memoria administrada

API del host: `session.memory` / `current_memory()` / `set_memory_limits`. Consulta la referencia de [`std::memory`](../../../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/memory.md) para propiedad, cuotas, expiración de vistas y concesiones.

- [Memoria administrada desde el host](memory.md)

## variant

Consulta [SDK de Interop — variant](../../../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md#exported-value-lifetime).

```python
from veroscript import Session, Value
with Session() as session:
	payload = Value(42, kind="int32")
	box = session.variant("int", payload)
	assert box.variant_has_value()
	assert box.variant_type_name() == "int"
	extracted = box.variant_get()
	assert extracted.value == 42
```

Carga una aplicación con `Session.load_application(absolute_path, options=...)` y comprueba su resultado antes de llamar a `run()`. Las rutas en las opciones del host deben ser absolutas. Sigue el [contrato de carga de aplicaciones](../../../../../../../VeroScriptApplication/Resources/Docs/User/es-ES/index.md) para la configuración del entorno, firmas y confianza.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
