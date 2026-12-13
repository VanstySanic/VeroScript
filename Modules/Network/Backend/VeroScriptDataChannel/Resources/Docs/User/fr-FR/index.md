# Fournisseur WebRTC DataChannel

Le paquet facultatif `vs-datachannel` fournit le moteur `datachannel` de [P2P](../../../../../../VeroScriptP2P/Resources/Docs/User/fr-FR/index.md) pour les canaux de données WebRTC textuels et binaires. Installez ou activez ce paquet dans le même projet que `vs-p2p` et ses dépendances. Si vous indiquez explicitement `"datachannel"` à la création du pair, un fournisseur compatible doit être activé dans le projet.

## Signalisation et chemin de connexion

L’application fournit son propre service pour échanger les offres et réponses SDP et les candidats ICE. Ce service est distinct du canal de données et des serveurs ICE. Avant de créer les pairs, utilisez `add_ice_server(url)` pour les configurer en fonction du réseau de chacun.

Indiquez les URL ICE et la politique de relais dans les options de chaque pair. Le fournisseur refuse à cette fin une configuration de service non vide dans le projet.

- **Direct.** Sans serveur ICE, le fournisseur peut tenter une connexion directe aux adresses locales disponibles. Le résultat dépend des réseaux et pare-feu des deux pairs.
- **STUN.** Un serveur tel que `stun:stun.example:3478` aide un pair à connaître son adresse publique pour tenter un chemin ICE direct. Les messages de l’application ne transitent pas par STUN.
- **TURN.** Un service TURN accessible et exploité séparément transmet les données lorsque ICE sélectionne un chemin relayé. Utilisez TURN authentifié sur UDP, par exemple `turn:USER:PASSWORD@turn.example:3478`, en indiquant votre hôte et vos identifiants. Pour forcer le relais, appliquez `set_relay_only(true)` et configurez un serveur TURN sur chacun des pairs soumis à cette règle.

Le fournisseur accepte un serveur STUN et deux serveurs TURN au plus. TURN sur TCP ou TLS est indisponible. Chaque URL ICE est limitée à 2 048 octets. Chaque pair peut avoir jusqu’à 32 canaux actifs, y compris les canaux entrants en attente d’acceptation. Les files de signaux locaux et de candidats distants reçus avant le SDP sont limitées à 256 entrées chacune. Les limites sont de 128 Kio pour le SDP, 2 048 octets par candidat ICE et 256 octets pour son identifiant de média. La taille maximale négociée des messages peut réduire la limite d’envoi configurée.

Interrogez `path()` après établissement de la connexion. La valeur `1` indique un chemin direct, y compris un chemin découvert avec STUN. La valeur `2` indique un chemin relayé et `0` un chemin inconnu. Le [guide P2P](../../../../../../VeroScriptP2P/Resources/Docs/User/fr-FR/index.md) décrit le rétablissement de la connexion et la gestion de la capacité d’envoi.

P2P et DataChannel sont distribués comme paquets de bureau, avec des SDK mobiles optionnels pour Android et iOS disponibles en 0.6.1 (voir ci-dessous). Les tests des modules natifs et des programmes utilisant le SDK ont été exécutés sous Windows x64, Windows x86 via WoW64, AlmaLinux 9.6 x64 sous WSL et macOS x64 (Intel). Les paquets candidats Windows x64 et x86 ont aussi passé les tests d’installation, de CLI et de LSP. Pour Windows ARM64, la compilation croisée, l’édition de liens avec le SDK et la vérification de son archive ont réussi. Les essais d’exécution sur Windows ARM64, sur Apple Silicon et sur les autres architectures de bureau restent à faire. Les tests STUN et TURN ont utilisé des services locaux. Le déploiement derrière un NAT sur Internet reste à vérifier. Ces résultats s’appliquent aux builds effectivement testés.

<a id="cpp-sdk"></a>

## SDK C++ natif

Utilisez le SDK DataChannel compatible et ses dépendances P2P et Network. Rendez le préfixe du SDK visible à CMake et liez votre cible exécutable existante.

```cmake
find_package(VeroScriptDataChannel CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::DataChannel)
```

Passez le fournisseur concret à l’interface P2P. Cet exemple ouvre un canal local et démarre l’offre. Conservez les handles du pair et du canal, puis échangez des valeurs `FSignal` avec le pair distant avant d’envoyer des messages.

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

La cible CMake fournit la dépendance au SDK P2P. Au déploiement, rendez la bibliothèque partagée DataChannel et ses dépendances d’exécution accessibles au processus. Les composants de liaison script ne sont requis que si l’hôte charge également ces liaisons.

## Disponibilité du SDK mobile optionnel (0.6.1)

DataChannel est également disponible en tant que SDK mobile optionnel pour Android et iOS (`MOBILE-01`, désactivé par défaut dans les SDK mobiles de base), incluant les ABI Android 16 Kio et les tranches appareil/simulateur iOS.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
