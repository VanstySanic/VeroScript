# Одноранговый обмен сообщениями (P2P)

Установите совместимые пакеты `vs-p2p` и `vs-datachannel` для вашей среды выполнения и целевой платформы в одном проекте. В их зависимости входит `vs-network`. См. [установку пакетов](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/ru-RU/index.md) для проектной и автономной установки. Нативная привязка предоставляет пространство имён `VS::P2P` скриптам этого проекта. Вызов `VS::P2P::create_peer("", options)` следует [правилам выбора сервисов проекта](../../../../../VeroScriptNetwork/Resources/Docs/User/ru-RU/index.md#backend-selection) для `p2p`. Если значение по умолчанию не задано, автоматически выбирается включённый совместимый бэкенд. Используйте `VS::P2P::create_peer("datachannel", options)` для явного запроса [бэкенда DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/ru-RU/index.md).

Для автономной установки перечислите пути к соответствующим файлам `.vspkg` пакетов `vs-network`, `vs-p2p` и `vs-datachannel` в файле `p2p-packages.txt`, по одному в строке. Из каталога проекта выполните `veroscript install -r p2p-packages.txt --offline`.

## Подключение и обмен сообщениями

1. Создайте оба узла (peers). На стороне инициатора откройте локальный канал перед вызовом `start_offer()`. Оффер инициирует только одна сторона. Другая сторона формирует ответ при применении оффера.
2. На каждом узле считывайте `next_signal()` до тех пор, пока он не вернёт `nullptr`. Передайте тип (`kind`), текст и идентификатор медиа (`mid`) другому узлу через сервис сигналинга вашего приложения и передайте их без изменений в `apply_signal(kind, text, mid)`. Типы сигналов: `0` (SDP-оффер), `1` (SDP-ответ) и `2` (ICE-кандидат). Идентификатор медиа пуст для SDP и обязателен для кандидата. Связывайте каждый сигнал с соответствующей попыткой подключения.
3. Опрашивайте `accept_channel()` на принимающем узле, пока он не вернёт канал. Дождитесь `is_open()` перед отправкой. Вызов `open_channel(label, protocol, true, -1, -1)` запрашивает упорядоченную надёжную доставку. Укажите `false` для неупорядоченной доставки. Можно задать один из пределов частичной надёжности от 0 до 65 535 (повторных передач или миллисекунд). Второй оставьте равным `-1`.
4. Используйте `send(data, false)` для текста и `send(data, true)` для бинарных байтов в строке. `receive()` возвращает `nullptr`, когда очередь пуста. Считывайте `data()` и `is_binary()` у полученного сообщения. Используйте `label()` и `protocol()` для идентификации каналов.

Сохраните этот однопроцессный пример с локальной петлёй как `main.vs` в проекте и выполните там `veroscript main.vs`. Он пересылает сигналы в памяти и завершается с кодом 0 после получения `"hello"`. Для отдельных процессов замените пересылку в памяти вашим транспортом сигналинга.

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

## Ограничения и восстановление

`make_peer_options()` создаётся без ICE-серверов, с отключённым режимом только ретрансляции, 30-секундным сроком согласования, лимитом сообщения 64 КиБ, лимитом буфера 1 МиБ на канал и очередью из 256 входящих сообщений на канал. `set_timeout_ms(ms)` принимает значения от 1 до 3 600 000. `set_limits(message_bytes, buffer_bytes, pending_messages)` принимает значения до 16 МиБ, 64 МиБ и 4096 соответственно. Каждое значение должно быть положительным, а буфер должен вмещать хотя бы одно сообщение максимального размера. `add_ice_server(url)` и `set_relay_only(bool)` настраивают ICE в пределах [ограничений бэкенда](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/ru-RU/index.md).

`send()` возвращает `true`, если сообщение локально принято к передаче. Если возвращается `false`, локальная ёмкость исчерпана и сообщение не было поставлено в очередь. Проверьте `buffered_bytes()` и повторите попытку, пока канал открыт. Отправка в неоткрытый или закрытый канал либо превышение фактического лимита размера сообщения вызывает диагностическую ошибку. Фактический лимит сообщения может быть меньше настроенного. DataChannel закрывает канал при переполнении очереди приёма и сообщает причину в `failure()`.

`state()` возвращает `0` (новый), `1` (подключение), `2` (подключён), `3` (отключён), `4` (сбой), `5` (закрыт) или `6` (таймаут). `path()` возвращает `0` (неизвестно), `1` (прямой) или `2` (ретранслируемый). Опрашивайте `state()` во время согласования и используйте `failure()` узла или канала для получения подробностей ошибки. Таймаут распространяется на согласование, начиная с оффера или обработки удалённого оффера. Установленные каналы остаются открытыми независимо от этого срока.

Используйте `close()` канала для закрытия одного канала или `close()` узла для завершения соединения и закрытия всех его каналов. Для переподключения приложение должно скоординировать обе стороны. Вызовите `restart()` или создайте новые узлы, затем откройте новый канал и обменяйтесь новыми сигналами. Успешный перезапуск сохраняет параметры, закрывает старые каналы и отбрасывает старые сигналы. Отбрасывайте устаревшие сигналы также в вашем сервисе сигналинга. При необходимости повторно отправьте данные приложения явно.

## C++ SDK

Подключите `<VeroScriptP2P.h>` и скомпонуйте `VeroScript::P2P` из `find_package(VeroScriptP2P CONFIG REQUIRED)`. Передайте совместимый `std::shared_ptr<const VeroScript::P2P::IService>` в `VeroScript::P2P::CreatePeer` с необязательными `FPeerOptions`. Следуйте той же последовательности оффера, сигналов и каналов с помощью `IPeer`, `FSignal` и `IChannel`. `NextSignal()` и `Receive()` возвращают пустые `optional`, когда их очереди пусты. `AcceptChannel()` возвращает нулевой указатель при отсутствии ожидающего канала. `TrySend()` использует тот же результат проверки ёмкости. Пример конкретного провайдера см. в [примере DataChannel SDK](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/ru-RU/index.md#cpp-sdk).

## Доступность необязательного мобильного SDK (0.6.1)

Помимо десктопных целей, P2P доступен как необязательный мобильный SDK для Android и iOS (`MOBILE-01`). Он остаётся отключённым по умолчанию в базовых мобильных SDK и подключается отдельно вместе с соответствующим мобильным SDK DataChannel.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
