# Extensiones de compilación de scripts

## Consultas de declaraciones

`context.declarations(target, module, owner)` filtra declaraciones por destino, ID de módulo e ID de propietario en su orden original. Una cadena vacía de módulo o propietario deja esa dimensión sin restringir. `context.has_top_level_function("::Example::run")` comprueba funciones de nivel superior en el módulo actual. Un procesador puede reemplazar un tipo y luego añadir declaraciones permitidas en la misma fase utilizando el ID de propietario original.

<a id="source-extension-activation"></a>

Utilice una extensión suministrada por su anfitrión o aplicación para procesar anotaciones o generar declaraciones antes de la comprobación normal. Active las extensiones fuente con `import compiler` al principio del archivo de entrada, tras los comentarios opcionales e importaciones de compilador anteriores. Un `import` ordinario no ejecuta el registro de extensiones.

## Extensión descriptiva

Guarde el primer archivo como `notes.vs` y el segundo como `main.vs`. Esta extensión solo documenta `@Note`; no genera comportamiento de negocio.

```VeroScript
import "compiler.vs";

export void register_extension(std::compiler::registration reg)
{
	std::compiler::annotation_definition note = std::compiler::annotation_definition();
	note.name = "@Note";
	std::compiler::configuration_value label = std::compiler::configuration("note.text");
	note.documentation = label.exists() ? label.value() : "A descriptive annotation.";
	note.targets = array<std::compiler::target>{std::compiler::target::class_type};
	reg.register_annotation(note);
}
```

```VeroScript
import compiler "notes.vs";

@Note class Message {};

int main()
{
	type<Message> info = type<Message>();
	print(info.annotation(0).definition().documentation());
	return 0;
}
```

```sh
veroscript --backend=vm --check main.vs
veroscript --backend=vm main.vs
```

El programa imprime `A descriptive annotation.`. La biblioteca estándar de Runtime debe incluir `compiler.vs`. `core.vs` no reexporta esta entrada exclusiva de compilación.

## Extensiones empaquetadas y límites

`compiler-package` produce una extensión `.vslib` sin ejecutar el registro. Para consumirla, guarde `consumer.vs` con el mismo programa de negocio pero omita `import compiler`, y luego seleccione `notes.vslib` explícitamente. No active juntas las copias fuente y empaquetada.

```sh
veroscript compiler-package notes.vs notes.vslib
veroscript --backend=vm --compiler-extension notes.vslib consumer.vs
```

Consulte [Herramienta de línea de comandos — Extensiones de compilación de scripts](../../../../../../VeroScriptCli/Resources/Docs/User/es-ES/index.md#cli-compiler-options).

```sh
veroscript --backend=vm --compiler-extension notes.vslib --compiler-config "note.text=Configured annotation." consumer.vs
```

```text
Configured annotation.
```

[Anotaciones](../language-basics/annotations.md)

El presupuesto total predeterminado de extensiones es de 1.000.000 de instrucciones de VM y 2.000 ms. Un valor cero desactiva el presupuesto correspondiente; los límites no interrumpen una devolución de llamada nativa bloqueante.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md) · [en-US](../../en-US/standard-library/compiler.md) · [de-DE](../../de-DE/standard-library/compiler.md) · [es-ES](compiler.md) · [fr-FR](../../fr-FR/standard-library/compiler.md) · [it-IT](../../it-IT/standard-library/compiler.md) · [ja-JP](../../ja-JP/standard-library/compiler.md) · [ko-KR](../../ko-KR/standard-library/compiler.md) · [pt-BR](../../pt-BR/standard-library/compiler.md) · [ru-RU](../../ru-RU/standard-library/compiler.md) · [zh-CN](../../zh-CN/standard-library/compiler.md) · [zh-TW](../../zh-TW/standard-library/compiler.md)
