# Backend WebRTC DataChannel

El paquete opcional `vs-datachannel` proporciona el backend `datachannel` para [P2P](../../../../../../VeroScriptP2P/Resources/Docs/User/es-ES/index.md). Úsalo para canales de datos WebRTC de texto y binarios. Instálalo o habilítalo en el mismo proyecto que `vs-p2p` y sus dependencias. Si indicas `"datachannel"` explícitamente al crear pares, el proyecto debe tener habilitado un proveedor compatible.

## Señalización y rutas de conexión

La aplicación proporciona su propio servicio de señalización para intercambiar ofertas y respuestas SDP y candidatos ICE. Este servicio es independiente del canal de datos y de los servidores ICE. Configura cada par con `add_ice_server(url)` antes de crearlo, según la red de ese extremo.

Establece las URL ICE y la política de retransmisión en las opciones de cada par. El proveedor rechaza una configuración de servicio de proyecto que no esté vacía.

- **Directo.** Sin servidores ICE, el backend puede intentar una conexión directa usando las direcciones disponibles localmente. Que logre conectarse depende de las redes y los cortafuegos de los pares.
- **STUN.** Un servidor como `stun:stun.example:3478` ayuda a un par a descubrir su dirección pública para una posible ruta ICE directa. Los mensajes de la aplicación no viajan a través de STUN.
- **TURN.** Un servicio TURN operado de forma independiente y accesible retransmite datos cuando ICE selecciona una ruta retransmitida. Usa TURN autenticado sobre UDP, por ejemplo `turn:USER:PASSWORD@turn.example:3478`. Usa el host y las credenciales de tu despliegue. Para un comportamiento exclusivo de retransmisión, establece `set_relay_only(true)` y configura un servidor TURN en cada par al que se aplique la política.

Este backend acepta hasta un servidor STUN y dos servidores TURN. TURN sobre TCP y TLS no es compatible. Las URL ICE pueden tener hasta 2.048 bytes. El backend permite hasta 32 canales activos por par, contando los canales entrantes pendientes de aceptación. Limita la cola de señales locales y la cola de candidatos remotos tempranos a 256 entradas cada una. El SDP está limitado a 128 KiB, un candidato ICE a 2.048 bytes y su identificador multimedia a 256 bytes. El tamaño máximo de mensaje negociado puede reducir el límite de envío configurado.

Lee `path()` una vez establecida la conexión. Un valor de `1` significa directo (incluida una ruta directa encontrada con STUN), `2` significa retransmitido y `0` significa que la ruta es desconocida. Para la recuperación y el control de flujo, sigue la [guía de P2P](../../../../../../VeroScriptP2P/Resources/Docs/User/es-ES/index.md).

P2P y DataChannel se distribuyen como paquetes de escritorio, con SDK móviles opcionales para Android e iOS disponibles en 0.6.1 (véase más abajo). Las pruebas del módulo nativo y de consumidores del SDK se ejecutaron en Windows x64, Windows x86 bajo WoW64, AlmaLinux 9.6 x64 bajo WSL y macOS x64 (Intel). Los candidatos de Windows x64 y x86 también superaron las pruebas de instalación de paquetes, CLI y LSP. Windows ARM64 superó las pruebas de compilación cruzada, enlazado del SDK y archivado del SDK. La ejecución en destino en Windows ARM64, Apple Silicon y el resto de arquitecturas de escritorio está pendiente. Las pruebas de STUN y TURN usaron servicios locales. El despliegue tras NAT público aún no se ha verificado. Los resultados se aplican a las compilaciones concretas probadas.

<a id="cpp-sdk"></a>

## SDK nativo de C++

Usa el SDK compatible de DataChannel y sus dependencias P2P y Network. Haz visible el prefijo del SDK para CMake y enlaza tu objetivo ejecutable existente.

```cmake
find_package(VeroScriptDataChannel CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::DataChannel)
```

Pasa el proveedor concreto al módulo frontal P2P. Este ejemplo abre un canal local e inicia la oferta. Mantén los identificadores del par y del canal e intercambia los valores `FSignal` con el extremo remoto antes de enviar.

```cpp
#include <VeroScriptDataChannel.h>

int main()
{
	using namespace VeroScript;
	auto Peer = P2P::CreatePeer(DataChannel::CreateService());
	P2P::FChannelOptions Options;
	Options.Label = "native-sdk";
	auto Channel = Peer->OpenChannel(Options);
	Peer->StartOffer();

	// Keep Peer and Channel alive while exchanging signals and messages.
	Peer->Close();
}
```

El objetivo CMake incluye la dependencia del SDK de P2P. Al desplegar la aplicación, mantén disponibles para el proceso la biblioteca compartida DataChannel instalada y sus dependencias en tiempo de ejecución. Los componentes de enlaces de script solo son necesarios si el host también carga dichos enlaces.

## Disponibilidad del SDK móvil opcional (0.6.1)

DataChannel también está disponible como SDK móvil opcional para Android e iOS (`MOBILE-01`, deshabilitado por defecto en los SDK móviles base), incluidas las compilaciones ABI de tamaño de página de 16 KiB en Android y los segmentos para dispositivo y simulador en iOS.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
