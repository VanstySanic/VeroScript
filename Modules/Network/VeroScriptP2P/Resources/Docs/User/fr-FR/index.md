# Messagerie pair à pair

Installez dans le même projet les paquets `vs-p2p` et `vs-datachannel` compatibles avec votre Runtime et votre cible. Leurs dépendances comprennent `vs-network`. Consultez l’[installation des paquets](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/fr-FR/index.md) pour choisir un projet ou installer hors ligne. La liaison native rend `VS::P2P` accessible dans les scripts du projet. `VS::P2P::create_peer("", options)` suit la [sélection du service](../../../../../VeroScriptNetwork/Resources/Docs/User/fr-FR/index.md#backend-selection) `p2p` du projet. En l’absence de choix par défaut, un fournisseur activé et compatible est sélectionné automatiquement. Pour demander explicitement [DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/fr-FR/index.md), utilisez `VS::P2P::create_peer("datachannel", options)`.

Hors ligne, inscrivez les chemins des fichiers `.vspkg` compatibles de `vs-network`, `vs-p2p` et `vs-datachannel` dans `p2p-packages.txt`, à raison d’un chemin par ligne. Depuis le dossier du projet, lancez `veroscript install -r p2p-packages.txt --offline`.

## Établir la connexion et échanger des messages

1. Créez les deux pairs. Celui qui émet l’offre ouvre un canal local avant d’appeler `start_offer()`. Un seul pair lance l’offre. L’autre génère la réponse lorsqu’il applique l’offre reçue.
2. Pour chaque pair, lisez `next_signal()` jusqu’à obtenir `nullptr`. Transmettez au pair distant le type, le texte et l’identifiant de média via le service de signalisation de l’application. Le pair distant les passe tels quels à `apply_signal(kind, text, mid)`. Les types sont `0` (offre SDP), `1` (réponse SDP) et `2` (candidat ICE). L’identifiant de média est vide pour le SDP et obligatoire pour un candidat. Associez chaque signal à la bonne tentative de connexion.
3. Interrogez `accept_channel()` sur le pair récepteur jusqu’à obtenir un canal. Attendez que `is_open()` soit vrai avant d’envoyer. `open_channel(label, protocol, true, -1, -1)` demande une transmission ordonnée et fiable. Utilisez `false` pour une transmission sans garantie d’ordre. Pour limiter les retransmissions ou la durée de vie, fixez l’une des deux valeurs entre 0 et 65 535 (en retransmissions ou millisecondes) et laissez l’autre à `-1`.
4. Utilisez `send(data, false)` pour du texte et `send(data, true)` pour des octets binaires stockés dans une chaîne. `receive()` renvoie `nullptr` lorsque la file est vide. Lisez `data()` et `is_binary()` sur le message reçu. Identifiez les canaux avec `label()` et `protocol()`.

Enregistrez cet exemple local dans `main.vs` et lancez `veroscript main.vs` depuis le projet. Dans ce processus unique, les signaux sont transmis en mémoire et le programme se termine avec le code 0 après réception de `"hello"`. Pour des processus distincts, utilisez le transport de signalisation de votre application.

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

## Limites et rétablissement de la connexion

`make_peer_options()` initialise une liste vide de serveurs ICE, désactive le mode relais seul et fixe un délai de négociation de 30 secondes, une taille maximale de message de 64 Kio, une limite de tampon de 1 Mio par canal et une file de 256 messages entrants par canal. `set_timeout_ms(ms)` accepte une valeur de 1 à 3 600 000. Les paramètres de `set_limits(message_bytes, buffer_bytes, pending_messages)` sont positifs et plafonnés à 16 Mio, 64 Mio et 4 096, respectivement. Le tampon doit contenir au moins un message de taille maximale. `add_ice_server(url)` et `set_relay_only(bool)` respectent les [limites du fournisseur](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/fr-FR/index.md).

`send()` renvoie `true` lorsque le canal a accepté localement le message pour envoi. Si la fonction renvoie `false`, le tampon local est saturé et le message n’a pas été ajouté à la file. Vérifiez `buffered_bytes()` et réessayez tant que le canal est ouvert. L’envoi sur un canal fermé ou pas encore ouvert, ou le dépassement de la taille maximale effective, déclenche un diagnostic. La taille effective peut être inférieure à celle configurée. DataChannel ferme un canal dont la file de réception déborde et indique le motif dans `failure()`.

`state()` renvoie `0` (initial), `1` (en cours de connexion), `2` (connecté), `3` (déconnecté), `4` (en échec), `5` (fermé) ou `6` (délai dépassé). `path()` renvoie `0` (inconnu), `1` (direct) ou `2` (relayé). Interrogez `state()` pendant la négociation et consultez `failure()` sur le pair ou le canal pour le détail des erreurs. Le délai de négociation commence à l’émission ou au traitement d’une offre et cesse de s’appliquer une fois la connexion établie.

La méthode `close()` ferme le canal auquel elle est appliquée ou, sur un pair, la connexion et tous ses canaux. Pour rétablir la connexion, coordonnez les deux côtés. Appelez `restart()` ou créez de nouveaux pairs, puis ouvrez un nouveau canal et échangez de nouveaux signaux. Un redémarrage réussi conserve les options, ferme les anciens canaux et élimine les anciens signaux. Éliminez-les aussi dans le service de signalisation. Si un renvoi de données est nécessaire, l’application doit le faire explicitement.

## SDK C++

Incluez `<VeroScriptP2P.h>` et liez à `VeroScript::P2P`, fourni par `find_package(VeroScriptP2P CONFIG REQUIRED)`. Passez à `VeroScript::P2P::CreatePeer` un `std::shared_ptr<const VeroScript::P2P::IService>` compatible et, si nécessaire, des `FPeerOptions`. Effectuez les mêmes opérations d’offre, de signalisation et de canal avec `IPeer`, `FSignal` et `IChannel`. Lorsque les files sont vides, `NextSignal()` et `Receive()` renvoient des optionnels vides et `AcceptChannel()` renvoie un pointeur nul. Le résultat de `TrySend()` indique la même limite de capacité que dans le script. Voir l’[exemple du SDK DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/fr-FR/index.md#cpp-sdk).

## Disponibilité du SDK mobile optionnel (0.6.1)

En plus des cibles bureau, P2P est disponible en tant que SDK mobile optionnel pour Android et iOS (`MOBILE-01`). Il reste désactivé par défaut dans les SDK mobiles de base et s’active séparément avec le SDK mobile DataChannel correspondant.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
