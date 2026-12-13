# Mantenimiento de JSON

La capa de datos mantiene la semántica de DOM, texto y flujos. Schema usa jsoncons 1.10.0 con el parche privado registrado y la biblioteca independiente de expresiones regulares y Unicode QuickJS-ng 0.17.0, sin entorno de ejecución JavaScript. Conserva los adaptadores numéricos exactos. El mapeo nativo en C++ permanece independiente de Core; el mapeo de script pertenece al procesador del módulo. Los módulos pequeños de estructuras simples usan soporte generado reducido; las importaciones, genéricos, herencia, anotaciones, miembros ejecutables o valores predeterminados complejos requieren el conjunto de soporte completo. Conserva el orden de declaración, los ámbitos propietarios y las identidades de tipos cerrados.

Compila la capa de datos desde la entrada CMake del módulo. La integración raíz usa VEROSCRIPT_BUILD_JSON; VEROSCRIPT_JSON_BUILD_BINDINGS controla el registro estático y las compilaciones de extensiones dinámicas, y VEROSCRIPT_JSON_BUILD_SCHEMA (ON por defecto) controla el soporte de validación de JSON Schema a la vez que exporta VEROSCRIPT_JSON_HAS_SCHEMA=1/0 en VeroScript::Json (JSON-02). Un SDK de Core instalado compatible puede suministrar enlaces sin recompilar Core. Los consumidores usan VeroScript::Json, y COMPONENTS Bindings añade VeroScript::JsonBindings. El componente de instalación Bindings complementa el componente de datos y sus licencias; los módulos dinámicos se instalan en lib/veroscript/modules. Registra el código con una identidad de implementación, no solo con la versión del producto.

Consulta [Network: Propiedad del código fuente — Compilación y registro de módulos nativos](../../../../../VeroScriptNetwork/Resources/Docs/Developer/es-ES/index.md#network-execution-assembly).

Cuando se permita la ejecución, prueba por separado los datos nativos, el registro estático/dinámico, los módulos de código fuente y los consumidores de bibliotecas binarias. VEROSCRIPT_JSON_SCHEMA_CORPUS selecciona el JSON Schema Test Suite fijado, incluidas las aserciones de formato; los casos de formato desconocido usan el modo de anotación. VEROSCRIPT_JSON_NORMALIZATION_CORPUS selecciona Unicode 17 NormalizationTest.txt; VEROSCRIPT_JSON_CORPUS selecciona JSONTestSuite. Descárgalos únicamente mediante los auxiliares explícitos en Resources/Tools/Tests; las compilaciones normales no descargan corpus. Registra las identidades reales de corpus, fuentes y cadena de herramientas, así como los resultados reales. Los recuentos de aprobados antiguos no certifican el código actual, JIT/AOT, otros hosts ni destinos móviles o de navegador.

Mantén los catálogos json.json de todos los idiomas registrados, los IDs y recuentos de argumentos estables y la instalación en share/VeroScriptJson/Resources/Localization. El perfil de preparación (*staging*) json reemplaza el perfil de destino en lugar de superponerse de forma acumulativa. Genera las tablas Unicode con Resources/Tools/Unicode/generate_schema_unicode.py a partir de entradas fijadas; ningún entorno de ejecución de Python pasa a ser dependencia del producto. Conserva los avisos originales y los inventarios exactos de código fuente.

```sh
cmake -S Modules/Network/VeroScriptJson -B build/json -DCMAKE_BUILD_TYPE=Release
cmake --build build/json --config Release
ctest --test-dir build/json -C Release --output-on-failure
cmake --install build/json --config Release --prefix /absolute/sdk
```

[Usuario](../../User/es-ES/index.md) · [Estándares](../../../../../../../Resources/Docs/Standards/es-ES/GENERAL.md)
