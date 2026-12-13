# 01: Crear una canalización de herramientas de código fuente de Python

Requisitos previos: instala paquetes coincidentes de Python Frontend, BindGen y Transpiler y asegúrate de que `veroscript` esté disponible. Trabaja en un directorio con permisos de escritura que contenga tus archivos tipados admitidos `host_api.py`, `app.py`, `package/models.py` y `package/service.py`. Sustituye tus propias rutas de manera coherente. El enlace en tiempo de ejecución también requiere una `Session` configurada del SDK de Python; consulta la [guía del SDK de Python](../../../../../Extensions/Language/Python/Resources/Docs/User/es-ES/index.md).

En este tutorial pasarás un pequeño módulo tipado de Python por las tres herramientas de tiempo de compilación: el frontend, BindGen y el transpilador. El resultado es un AST de declaraciones para inspección, un catálogo de enlaces del anfitrión y código fuente VeroScript validado.

## Paso 1: analizar declaraciones

Empieza con un módulo tipado como `host_api.py`. Analízalo sin importar ni ejecutar el módulo:

```powershell
python -m veroscript_python_frontend host_api.py -o generated/host.python-ast.json
```

Abre el JSON e identifica el nombre del módulo, las funciones públicas, clases, campos y ubicaciones en el código fuente. Un fallo de análisis es un problema del modelo fuente, no un fallo de tiempo de ejecución.

## Paso 2: generar un contrato de anfitrión

Crea un catálogo y una referencia legible a partir de la misma entrada:

```powershell
python -m veroscript_python_bindgen host_api.py `
  --catalog generated/bindings.json `
  --api-reference generated/host.vs.txt `
  --validate --veroscript veroscript
```

Lee la referencia generada y compara una función del catálogo con el invocable de Python que registrará el anfitrión. El catálogo no ejecuta el invocable ni sustituye el código de registro del anfitrión.

## Paso 3: convertir código fuente Python

Convierte un módulo tipado de aplicación a VeroScript y conserva el mapa de código fuente:

```powershell
python -m veroscript_python_transpiler app.py `
  -o generated/app.vs `
  --source-map generated/app.vs.map.json `
  --veroscript veroscript
```

Ejecuta `veroscript --check generated/app.vs` antes de integrar la salida. El transpilador rechaza intencionadamente características de Python cuya semántica de enteros, importaciones, propiedades, asincronía o reflexión no puede preservarse.

## Paso 4: usar el modo proyecto

Cuando los módulos se importan entre sí, pasa todas las entradas juntas:

```powershell
python -m veroscript_python_bindgen package/models.py package/service.py `
  --project-root . --output-dir generated/bindings `
  --validate --veroscript veroscript

python -m veroscript_python_transpiler package/models.py package/service.py `
  --project-root . --output-dir generated/veroscript `
  --veroscript veroscript
```

Mantén el manifiesto y los mapas de código fuente generados junto con sus salidas correspondientes. No mezcles artefactos de conjuntos de entradas distintos.

En tiempo de ejecución, importa los módulos bajo control de la aplicación y enlaza el catálogo combinado en una sola operación:

El fragmento de enlace asume que `session` es una `Session` ya configurada, `models` y `service` son objetos de módulo `package.models`/`package.service` importados explícitamente y `project_bindings` es el mapeo analizado de `generated/bindings/bindings.json` o el resultado de `generate_binding_project`. Las herramientas de código fuente no importan estos módulos por ti.

```python
from veroscript_python_bindgen import bind_modules

bind_modules(session, (models, service), project_bindings)
```

El asistente comprueba la cobertura de módulos antes de modificar la sesión y registra todos los tipos del proyecto antes de adjuntar miembros que se referencian entre fronteras de módulos.

## Paso 5: verificar el enlace y los valores en tiempo de ejecución

Usa `IntEnum` o `IntFlag` para cualquier enumeración que vaya a registrarse en tiempo de ejecución; `enum.Enum` plano se rechaza. Los nombres de miembros y valores enteros de la enumeración en tiempo de ejecución deben coincidir exactamente con el catálogo generado. Del mismo modo, un método de instancia del catálogo debe seguir siendo un método de instancia al enlazar el módulo, y una entrada `staticMethod` debe seguir siendo estática o de clase.

El adaptador de valores representa ahora explícitamente el valor nulo de script:

```Python
from veroscript import Value

missing = Value(None)
urgent = Value.priority_queue("int", [3, 1, 2])
```

Asignar `None` a un valor tipado no anulable lanza `TypeError`. Mantén estas comprobaciones en la suite de pruebas del anfitrión para que un catálogo y su módulo en tiempo de ejecución no puedan divergir.

## Ejercicios

1. Añade un `IntEnum` a `host_api.py`. Repite el paso 2 y comprueba los nombres de miembros y valores en el catálogo.
2. Añade una nueva asignación local como `local_score = 1` dentro de una función en `app.py`. Repite el paso 3 y confirma que el transpilador informa de una anotación de tipo faltante. Cámbialo a `local_score: int = 1` y vuelve a ejecutar el mismo comando.
3. Crea una importación entre módulos, ejecuta el modo proyecto e inspecciona ambos manifiestos.
4. Carga el catálogo generado en un anfitrión Python y verifica que la implementación registrada coincide con la firma generada.

A continuación, lee [Python AOT](../../../../../Extensions/Language/Python/Resources/Docs/User/es-ES/aot.md) si el artefacto final debe ser Python independiente en lugar de código fuente VeroScript.

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/python/01-python-source-tools.md) · [de-DE](../../de-DE/python/01-python-source-tools.md) · [es-ES](01-python-source-tools.md) · [fr-FR](../../fr-FR/python/01-python-source-tools.md) · [it-IT](../../it-IT/python/01-python-source-tools.md) · [ja-JP](../../ja-JP/python/01-python-source-tools.md) · [ko-KR](../../ko-KR/python/01-python-source-tools.md) · [pt-BR](../../pt-BR/python/01-python-source-tools.md) · [ru-RU](../../ru-RU/python/01-python-source-tools.md) · [zh-CN](../../zh-CN/python/01-python-source-tools.md) · [zh-TW](../../zh-TW/python/01-python-source-tools.md)
