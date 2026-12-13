# Finalización y ciclo de vida del programa

Las capturas de valores en script siguen las reglas de enlaces de solo lectura de Core. Para llamar a un método nativo mutador sobre un valor de host capturado, usa una lambda `mutable` o una captura por referencia de un enlace escribible. Las capturas con inicialización y las variables estáticas locales usan la semántica habitual de Core. Un contexto guardado en una variable estática local sigue perteneciendo a su generación de programa y se cierra cuando esa generación se retira.

VS::Network::operation, VS::Http::operation y VS::WebSocket::operation aceptan un on_complete(fn(operation)->void), mediante delegados, lambdas o métodos vinculados. Las raíces de generación de Core retienen funciones y capturas. Registrar después de la finalización sigue esperando un despacho explícito y nunca se invoca en línea. El callback recibe una operación de propiedad independiente que puede conservarse.

context.poll impulsa únicamente la E/S de HostDriven; ambos modos necesitan context.dispatch(max_callbacks) en el hilo de script creador. El recuento corresponde a los registros completados procesados en ese lote; 0 no ejecuta ninguno y el máximo es 1.048.576. Una operación terminal no demuestra que su registro de finalización ya esté en cola. Los nuevos registros creados desde callbacks esperan otro lote; la recursión sobre el mismo contexto falla. Un error en un callback hace fallar la llamada de script actual sin cambiar los resultados de red ni volver a ejecutarlo; se omiten los callbacks de script posteriores de ese lote, incluidos los fallos de argumentos, asignación o nativos. El estado de despacho se restablece para lotes posteriores. Los límites de trabajo, instrucciones, cancelación y plazo de la VM siguen siendo cooperativos y no pueden interrumpir callbacks C++ bloqueantes arbitrarios.

La E/S nativa no retiene ninguna VM, ScriptInvoker, Args ni direcciones de referencia prestadas. El despacho en el hilo propietario toma prestados únicamente los servicios válidos de la llamada actual; la limpieza entre hilos retira raíces en un punto seguro del propietario. Los retornos de funciones en Session persistente conservan los contextos y callbacks de la misma generación. El fin del nivel superior de una VM directa, el cierre de sesión o la entrada en reemplazo/recarga invalidan las raíces, cierran los contextos y cancelan el trabajo pendiente. Una compilación fallida antes del reemplazo conserva los callbacks anteriores; una reversión posterior de migración no revive el trabajo de red invalidado, así que vuelve a crear los contextos. Las referencias nativas externas no reviven los callbacks de script, y el registro o despacho de callbacks retirados informa errores de generación.

Los callbacks pueden apagar su contexto sin esperar sobre sí mismos. Shutdown descarta los callbacks en cola, retiene los resultados ya poseídos y rompe ciclos de captura mediante la limpieza de raíces. Las raíces de host exportadas habituales siguen bloqueando el reemplazo hasta liberarse; las raíces internas de finalización se invalidan activamente. Una inicialización fallida de estado persistente revoca las nuevas raíces antes de que desaparezcan los marcos temporales y las variables globales. Los errores de limpieza siguen siendo visibles, y la limpieza o destrucción no pueden registrar nuevas raíces asíncronas. Otros hosts o AOT necesitan su propio adaptador; no se implica ningún await a nivel de lenguaje.

## Ejemplos

```VeroScript
class CompletionFlag
{
public:
	bool done = false;
};
VS::Network::context context = VS::Network::create_context(false);
CompletionFlag flag = CompletionFlag();
VS::Network::operation operation = VS::Network::resolve(context, "localhost", 80, 5000);
operation.on_complete([flag](VS::Network::operation completed) mutable -> void
{
	assert(completed.done());
	print(completed.message_id());
	flag.done = true;
});
for (int round = 0; round < 10000 && !flag.done; ++round)
{
	context.dispatch(64);
	if (!flag.done)
	{
		std::this_thread::sleep(1);
	}
}
assert(flag.done);
context.shutdown();
```

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/completion.md) · [de-DE](../../de-DE/Reference/completion.md) · [es-ES](completion.md) · [fr-FR](../../fr-FR/Reference/completion.md) · [it-IT](../../it-IT/Reference/completion.md) · [ja-JP](../../ja-JP/Reference/completion.md) · [ko-KR](../../ko-KR/Reference/completion.md) · [pt-BR](../../pt-BR/Reference/completion.md) · [ru-RU](../../ru-RU/Reference/completion.md) · [zh-CN](../../zh-CN/Reference/completion.md) · [zh-TW](../../zh-TW/Reference/completion.md)
