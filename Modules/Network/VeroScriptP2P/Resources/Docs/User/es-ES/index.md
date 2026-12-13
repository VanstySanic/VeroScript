# Mensajería entre pares (P2P)

Instala paquetes compatibles de `vs-p2p` y `vs-datachannel` para tu Runtime y destino en el mismo proyecto. Sus dependencias incluyen `vs-network`. Consulta [instalación de paquetes](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/es-ES/index.md) para la instalación en proyectos y sin conexión. El enlace nativo expone `VS::P2P` a los scripts de ese proyecto. `VS::P2P::create_peer("", options)` sigue la [selección de servicios del proyecto](../../../../../VeroScriptNetwork/Resources/Docs/User/es-ES/index.md#backend-selection) para `p2p`. Sin un valor predeterminado configurado, selecciona automáticamente un backend compatible habilitado. Usa `VS::P2P::create_peer("datachannel", options)` para solicitar explícitamente el [backend DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/es-ES/index.md).

Para la instalación sin conexión, incluye en `p2p-packages.txt` las rutas a los archivos `.vspkg` correspondientes de `vs-network`, `vs-p2p` y `vs-datachannel`, uno por línea. Desde el directorio del proyecto, ejecuta `veroscript install -r p2p-packages.txt --offline`.

## Conectar e intercambiar mensajes

1. Crea ambos pares. En el oferente, abre un canal local antes de llamar a `start_offer()`. Solo un extremo inicia la oferta. El otro extremo genera la respuesta cuando aplica la oferta.
2. En cada par, drena `next_signal()` hasta que devuelva `nullptr`. Envía el tipo, texto e identificador multimedia al otro par a través del servicio de señalización de tu aplicación, y pásalos sin cambios a `apply_signal(kind, text, mid)`. Los tipos son `0` (oferta SDP), `1` (respuesta SDP) y `2` (candidato ICE). El identificador multimedia está vacío para SDP y es obligatorio para un candidato. Asocia cada señal con el intento de conexión correcto.
3. Sondea `accept_channel()` en el par receptor hasta que devuelva un canal. Espera a que `is_open()` sea verdadero antes de enviar. `open_channel(label, protocol, true, -1, -1)` solicita entrega ordenada y fiable. Usa `false` para entrega no ordenada. Cualquiera de los límites de fiabilidad parcial puede establecerse entre 0 y 65.535 (retransmisiones o milisegundos). Deja el otro en `-1`.
4. Usa `send(data, false)` para texto y `send(data, true)` para bytes binarios en una cadena. `receive()` devuelve `nullptr` cuando la cola está vacía. Lee `data()` e `is_binary()` en un mensaje recibido. Usa `label()` y `protocol()` para identificar canales.

Guarda este ejemplo de bucle local en un único proceso como `main.vs` en el proyecto y ejecuta `veroscript main.vs` allí. Reenvía la señalización en memoria y sale con código 0 tras recibir `"hello"`. Para procesos separados, sustituye el reenvío en memoria por tu transporte de señalización.

```cpp
void forward_signals(VS::P2P::peer source, VS::P2P::peer destination)
{
	for (int index = 0; index < 256; ++index)
	{
		VS::P2P::signal message = source.next_signal();
		if (message == nullptr)
		{
			return;
		}
		destination.apply_signal(message.kind(), message.text(), message.mid());
	}
}

int main()
{
	VS::P2P::peer_options options = VS::P2P::make_peer_options();
	options.set_timeout_ms(5000);
	VS::P2P::peer first = VS::P2P::create_peer("", options);
	VS::P2P::peer second = VS::P2P::create_peer("datachannel", options);
	VS::P2P::channel outgoing = first.open_channel("demo", "", true, -1, -1);
	first.start_offer();

	VS::P2P::channel incoming = nullptr;
	for (int attempt = 0; attempt < 5000; ++attempt)
	{
		forward_signals(first, second);
		forward_signals(second, first);
		if (incoming == nullptr)
		{
			incoming = second.accept_channel();
		}
		if (incoming != nullptr && incoming.is_open() && outgoing.is_open())
		{
			break;
		}
		std::this_thread::sleep(1);
	}
	assert(incoming != nullptr && incoming.is_open() && outgoing.is_open());

	bool sent = outgoing.send("hello", false);
	assert(sent);
	VS::P2P::message received = nullptr;
	for (int attempt = 0; attempt < 5000; ++attempt)
	{
		received = incoming.receive();
		if (received != nullptr)
		{
			break;
		}
		std::this_thread::sleep(1);
	}
	assert(received != nullptr && received.data() == "hello" && !received.is_binary());
	first.close();
	second.close();
	return 0;
}
```

## Límites y recuperación

`make_peer_options()` comienza sin servidores ICE, con el modo solo retransmisión desactivado, un plazo de negociación de 30 segundos, un límite de mensaje de 64 KiB, un límite de búfer por canal de 1 MiB y 256 mensajes entrantes en cola por canal. `set_timeout_ms(ms)` acepta de 1 a 3.600.000. `set_limits(message_bytes, buffer_bytes, pending_messages)` acepta hasta 16 MiB, 64 MiB y 4.096 respectivamente. Cada valor debe ser positivo y el búfer debe admitir al menos un mensaje de tamaño máximo. `add_ice_server(url)` y `set_relay_only(bool)` configuran ICE dentro de los [límites del backend](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/es-ES/index.md).

`send()` devuelve `true` cuando se acepta localmente para transmisión. Si devuelve `false`, la capacidad local se agotó y el mensaje nunca se encoló. Comprueba `buffered_bytes()` y reintenta mientras el canal esté abierto. Enviar por un canal no abierto o cerrado, o superar el límite efectivo de tamaño de mensaje, genera un diagnóstico. El límite real de mensaje puede ser menor que el límite configurado. DataChannel cierra un canal si se desborda la cola de recepción e informa el motivo en `failure()`.

`state()` devuelve `0` recién creado, `1` conectando, `2` conectado, `3` desconectado, `4` fallido, `5` cerrado o `6` tiempo de espera agotado. `path()` devuelve `0` desconocido, `1` directo o `2` retransmitido. Sondea `state()` durante la negociación y usa `failure()` del par o del canal para obtener detalles del error. El tiempo de espera cubre la negociación, comenzando al iniciar la oferta o al procesar una oferta remota. Los canales establecidos permanecen abiertos con independencia de ese plazo.

Usa `close()` del canal para cerrar un canal o `close()` del par para finalizar la conexión y cerrar sus canales. Para reconectar, haz que la aplicación coordine ambos extremos. Llama a `restart()` o crea pares nuevos, luego abre un nuevo canal e intercambia nuevas señales. Un reinicio exitoso conserva las opciones, cierra los canales antiguos y descarta las señales antiguas. Descarta también las señales obsoletas en tu servicio de señalización. Vuelve a enviar los datos de aplicación explícitamente si es necesario.

## SDK de C++

Incluye `<VeroScriptP2P.h>` y enlaza `VeroScript::P2P` desde `find_package(VeroScriptP2P CONFIG REQUIRED)`. Pasa un `std::shared_ptr<const VeroScript::P2P::IService>` compatible a `VeroScript::P2P::CreatePeer` con `FPeerOptions` opcional. Sigue la misma secuencia de oferta, señalización y canal con `IPeer`, `FSignal` e `IChannel`. `NextSignal()` y `Receive()` devuelven opcionales vacíos cuando sus colas están vacías. `AcceptChannel()` devuelve un puntero nulo cuando no hay ningún canal pendiente. `TrySend()` usa el mismo resultado de capacidad. Consulta el [ejemplo del SDK de DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/es-ES/index.md#cpp-sdk) para un proveedor concreto.

## Disponibilidad del SDK móvil opcional (0.6.1)

Además de los destinos de escritorio, P2P está disponible como SDK móvil opcional para Android e iOS (`MOBILE-01`). Permanece deshabilitado por defecto en los SDK móviles base y se habilita por separado junto con el SDK móvil de DataChannel correspondiente.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
