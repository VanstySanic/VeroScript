# 22: Formatear texto de aplicación y conservar una instantánea

Este ejercicio utiliza el módulo estándar `i18n.vs` con ejecución en VM. El idioma de la aplicación es independiente de los diagnósticos del compilador. No se requiere ningún proveedor de recursos externo para texto literal y sustitución con nombre.

## 1. Guarda y ejecuta

Guarda el código como `application-text.vs` y ejecuta `veroscript --backend=vm application-text.vs`. La salida se muestra a continuación.

```VeroScript
import "i18n.vs";

void main()
{
	std::i18n::context app = std::i18n::context();
	std::i18n::arguments args = std::i18n::arguments();
	args.set("name", std::i18n::argument("Ada"));
	args.set("count", std::i18n::argument(18446744073709551615u64));
	auto captured = app.snapshot();
	print(captured.format("Hello {name}: {count}", args));
	print(captured.resolve(std::i18n::text("{literal}")));
	app.set_language("fr-FR");
	assert(app.version() != captured.version());
}
```

```text
Hello Ada: 18446744073709551615
{literal}
```

## 2. Observa y experimenta

El valor `uint64` se representa con exactitud. Las llaves literales se conservan. Cambiar `app.language` incrementa su versión, pero no modifica la instantánea capturada. Sustituye el texto literal por una clave de recurso solo después de que el anfitrión proporcione un resolvedor. Seleccionar un idioma por sí solo no traduce cadenas fijas en el código.

[Referencia](../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/i18n.md)

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/standard-library/22-application-i18n.md) · [de-DE](../../de-DE/standard-library/22-application-i18n.md) · [es-ES](22-application-i18n.md) · [fr-FR](../../fr-FR/standard-library/22-application-i18n.md) · [it-IT](../../it-IT/standard-library/22-application-i18n.md) · [ja-JP](../../ja-JP/standard-library/22-application-i18n.md) · [ko-KR](../../ko-KR/standard-library/22-application-i18n.md) · [pt-BR](../../pt-BR/standard-library/22-application-i18n.md) · [ru-RU](../../ru-RU/standard-library/22-application-i18n.md) · [zh-CN](../../zh-CN/standard-library/22-application-i18n.md) · [zh-TW](../../zh-TW/standard-library/22-application-i18n.md)
