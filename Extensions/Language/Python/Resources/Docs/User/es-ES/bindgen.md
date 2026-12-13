# Python BindGen

`VeroScriptPythonBindGen` convierte declaraciones del subconjunto tipado admitido de Python en JSON de Binding Catalog v1. Lee el código fuente de forma estática; no importa módulos, no ejecuta decoradores ni construye objetos de Python. El catálogo describe una superficie del host y no es una implementación en tiempo de ejecución.

## Declaraciones admitidas

La superficie inicial de enlaces incluye funciones públicas, clases, dataclasses, enumeraciones `IntEnum` e `IntFlag`, campos de instancia anotados, constructores, métodos de instancia/estáticos/de clase y propiedades. Las clases y dataclasses de Python se representan como clases del host porque las instancias de Python tienen semántica de referencia. Los campos anotados producen un getter en vivo y, salvo que la definición generada lo deshabilite, un setter de propiedad.

Las firmas dinámicas o sin tipos, parámetros variádicos, argumentos predeterminados, variables globales de módulo, herencia no admitida y anotaciones de tipo no representables fallan de forma cerrada. El catálogo generado debe contener cada enumeración referenciada y sus valores subyacentes. En tiempo de ejecución, `bind_module` y `bind_modules` exigen que la clase de enumeración suministrada herede de `IntEnum` o `IntFlag`; una `Enum` simple se rechaza. Los miembros y valores enteros de la enumeración en tiempo de ejecución deben coincidir exactamente con el catálogo. Los descriptores de miembros también deben coincidir con el catálogo: un método de instancia debe seguir siendo un método de instancia, y una declaración `staticMethod` debe seguir siendo un método estático o de clase. Las declaraciones obsoletas o discordantes fallan antes de modificar la sesión.

La implementación en tiempo de ejecución se registra por separado mediante las API del host de `VeroScriptPython`.

## Comando de un solo archivo

```powershell
python -m veroscript_python_bindgen host_api.py `
  --module-name host `
  --catalog host.bindings.json `
  --api-reference host.vs.txt `
  --validate `
  --veroscript veroscript
```

`--validate` solicita a la CLI de VeroScript que valide el catálogo generado. `--api-reference` emite una referencia legible para personas; no se compila como implementación. El catálogo sigue siendo obligatorio incluso cuando solo se solicita una referencia. `--timeout <seconds>` acota la validación externa y debe ser un número positivo finito.

## Comando de proyecto

```powershell
python -m veroscript_python_bindgen package/models.py package/service.py `
  --project-root . `
  --output-dir generated/bindings `
  --validate `
  --veroscript veroscript
```

`--output-dir` selecciona el modo proyecto, incluso para una sola entrada. Varias entradas lo requieren. `--project-root` y `--manifest` son válidos únicamente en modo proyecto; `--manifest` sobrescribe la ruta de salida del manifiesto. El modo proyecto no puede combinarse con `--catalog`, `--api-reference` ni `--module-name`. Las salidas se preparan juntas con reversión de mejor esfuerzo; mantén el manifiesto junto con su catálogo y referencias correspondientes.

El modo proyecto emite un `bindings.json` fusionado, una referencia de API por entrada y `bindgen.manifest.json` mediante escrituras preparadas con reversión de mejor esfuerzo. Las referencias tipadas entre módulos se resuelven contra el conjunto combinado de declaraciones antes de validar el catálogo. Usa el manifiesto con los mismos archivos generados; no trates las referencias por entrada como catálogos separados.

## Límite de la biblioteca y confianza

La API de la biblioteca incluye `generate_bindings`, `generate_bindings_from_source`, `generate_bindings_from_file`, `generate_binding_project`, `validate_catalog`, `bind_module` y `bind_modules`. Los dos auxiliares de enlace requieren módulos que la aplicación haya importado explícitamente; BindGen nunca importa la entrada analizada. Usa `bind_module` para un módulo fuente y `bind_modules` para un catálogo de proyecto fusionado. El enlace de proyecto verifica que cada propietario del catálogo tenga un módulo suministrado y luego registra todos los tipos del host antes de las firmas de miembros entre módulos. Revisa los diagnósticos devueltos antes de publicar artefactos. Un catálogo puede exponer nombres sintácticamente válidos que aun así fallen en tiempo de ejecución si el módulo suministrado no proporciona la implementación correspondiente. `bind_module` y `bind_modules` no importan módulos por ti: importa los módulos exactos en la aplicación y luego enlázalos explícitamente. `bind_modules` verifica la cobertura completa del proyecto antes de modificar la sesión.

Cuando los módulos del proyecto declaran el mismo nombre de tipo, usa anotaciones calificadas como `models.Item`. Se rechazan los nombres simples ambiguos, incluidos nombres de alias escalares como `Int8`. Los tipos declarados en el módulo actual tienen prioridad sobre los alias hoja del proyecto y los alias escalares.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/bindgen.md) · [de-DE](../de-DE/bindgen.md) · [es-ES](bindgen.md) · [fr-FR](../fr-FR/bindgen.md) · [it-IT](../it-IT/bindgen.md) · [ja-JP](../ja-JP/bindgen.md) · [ko-KR](../ko-KR/bindgen.md) · [pt-BR](../pt-BR/bindgen.md) · [ru-RU](../ru-RU/bindgen.md) · [zh-CN](../zh-CN/bindgen.md) · [zh-TW](../zh-TW/bindgen.md)
