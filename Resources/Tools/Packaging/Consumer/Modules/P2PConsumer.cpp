// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include <VeroScriptDataChannel.h>

int main()
{
	using namespace VeroScript;
	auto Peer = P2P::CreatePeer(DataChannel::CreateService());
	P2P::FChannelOptions Options;
	Options.Label = "native-sdk";
	auto Channel = Peer->OpenChannel(Options);
	if (!Channel || Channel->Label() != Options.Label)
	{
		return 1;
	}
	Peer->StartOffer();
	Peer->Close();
	return Peer->State() == P2P::EPeerState::Closed && Channel->IsClosed() ? 0 : 2;
}
