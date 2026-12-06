// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptDataChannel.h"
#include "DataChannelChannel.h"
#include <rtc/global.hpp>
#include <rtc/peerconnection.hpp>

#include <algorithm>
#include <deque>
#include <list>
#include <mutex>
#include <stdexcept>

namespace VeroScript::DataChannel
{
	namespace
	{
		using namespace P2P;
		using FClock = std::chrono::steady_clock;
		constexpr std::size_t MaxSignals = 256;
		constexpr std::size_t MaxChannels = 32;
		constexpr std::size_t MaxDescriptionBytes = 128 * 1024;
		constexpr std::size_t MaxCandidateBytes = 2048;
		constexpr std::size_t MaxMidBytes = 256;

		rtc::Configuration Configuration(const FPeerOptions& Options)
		{
			rtc::Configuration Result;
			Result.disableAutoNegotiation = true;
			Result.iceTransportPolicy = Options.bRelayOnly ? rtc::TransportPolicy::Relay : rtc::TransportPolicy::All;
			Result.maxMessageSize = Options.MaxMessageBytes;
			unsigned StunCount = 0, TurnCount = 0;
			for (const auto& Url : Options.IceServers)
			{
				if (Url.size() > MaxCandidateBytes || Url.find('\0') != std::string::npos ||
				    (Url.rfind("stun:", 0) != 0 && Url.rfind("turn:", 0) != 0 && Url.rfind("turns:", 0) != 0))
				{
					throw std::invalid_argument("Invalid P2P ICE server URL");
				}
				rtc::IceServer Server(Url);
				if (Server.type == rtc::IceServer::Type::Stun)
				{
					++StunCount;
				}
				else
				{
					++TurnCount;
					if (Server.username.empty() || Server.password.empty())
					{
						throw std::invalid_argument("P2P TURN server requires credentials");
					}
					if (Server.relayType != rtc::IceServer::RelayType::TurnUdp)
					{
						throw std::invalid_argument("This DataChannel backend supports TURN over UDP");
					}
				}
				Result.iceServers.push_back(std::move(Server));
			}
			if (StunCount > 1 || TurnCount > 2 || (Options.bRelayOnly && TurnCount == 0))
			{
				throw std::invalid_argument("DataChannel supports one STUN server and two TURN servers; relay-only requires TURN");
			}
			return Result;
		}

		struct FMailbox
		{
			void Push(FSignal Signal)
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				if (bClosed || !Error.empty()) return;
				if (Signals.size() == MaxSignals)
				{
					Error = "P2P signaling queue limit exceeded";
					return;
				}
				Signals.push_back(std::move(Signal));
			}

			// Channel inventory is accessed while Mutex is held.
			void PruneChannels()
			{
				Channels.erase(std::remove_if(Channels.begin(), Channels.end(),
				    [](const auto& Weak)
				{
					auto Channel = Weak.lock();
					return !Channel || Channel->IsClosed();
				}), Channels.end());
			}

			bool HasChannelSlot()
			{
				PruneChannels();
				return Channels.size() + ChannelReservations < MaxChannels;
			}

			std::mutex Mutex;
			std::deque<FSignal> Signals;
			std::list<std::shared_ptr<IChannel>> Incoming;
			std::vector<std::weak_ptr<IChannel>> Channels;
			std::size_t ChannelReservations = 0;
			std::string Error;
			bool bClosed = false;
		};

		class FRuntimeLease
		{
		public:
			FRuntimeLease()
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				if (Users == 0)
				{
					rtc::Preload();
				}
				++Users;
			}

			~FRuntimeLease()
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				if (--Users == 0)
				{
					rtc::Cleanup().wait();
				}
			}

			FRuntimeLease(const FRuntimeLease&) = delete;
			FRuntimeLease& operator=(const FRuntimeLease&) = delete;

		private:
			inline static std::mutex Mutex;
			inline static std::size_t Users = 0;
		};

		class FPeer final : public IPeerTransport
		{
		public:
			~FPeer() override
			{
				Close();
			}


			void StartOffer() override
			{
				RequireActive();
				{
					std::lock_guard<std::mutex> Lock(Mailbox->Mutex);
					Mailbox->PruneChannels();
					if (Negotiation != ENegotiation::Fresh || Mailbox->Channels.empty())
					{
						throw std::logic_error("P2P offer requires a fresh peer and a local channel");
					}
				}
				Negotiate([&]
				{
					Peer->setLocalDescription(rtc::Description::Type::Offer);
					Negotiation = ENegotiation::LocalOffer;
				});
			}
			void ApplySignal(const FSignal& Signal) override
			{
				RequireActive();
				if (Signal.Kind == ESignalKind::Candidate)
				{
					if (Signal.Text.empty() || Signal.Text.size() > MaxCandidateBytes || Signal.Mid.empty() ||
					    Signal.Mid.size() > MaxMidBytes || Signal.Text.find('\0') != std::string::npos ||
					    Signal.Mid.find('\0') != std::string::npos)
					{
						throw std::invalid_argument("Invalid P2P candidate");
					}
					rtc::Candidate Candidate(Signal.Text, Signal.Mid);
					if (Negotiation == ENegotiation::Negotiated)
					{
						Peer->addRemoteCandidate(std::move(Candidate));
					}
					else
					{
						if (EarlyCandidates.size() == MaxSignals)
						{
							throw std::length_error("P2P pending candidate limit exceeded");
						}
						EarlyCandidates.push_back(std::move(Candidate));
					}
					return;
				}
				const bool bOffer = Signal.Kind == ESignalKind::Offer;
				if ((!bOffer && Signal.Kind != ESignalKind::Answer) || Signal.Text.empty() ||
				    Signal.Text.size() > MaxDescriptionBytes || !Signal.Mid.empty() || Signal.Text.find('\0') != std::string::npos)
				{
					throw std::invalid_argument("Invalid P2P description");
				}
				if (Negotiation != (bOffer ? ENegotiation::Fresh : ENegotiation::LocalOffer))
				{
					throw std::logic_error("Unexpected P2P description for this negotiation");
				}
				auto Description = rtc::Description(Signal.Text, bOffer ? rtc::Description::Type::Offer : rtc::Description::Type::Answer);
				if (!Description.hasApplication() || Description.hasAudioOrVideo())
				{
					throw std::invalid_argument("P2P requires a data-only WebRTC description");
				}
				Negotiate([&]
				{
					Peer->setRemoteDescription(std::move(Description));
					for (auto& Candidate : EarlyCandidates)
					{
						Peer->addRemoteCandidate(std::move(Candidate));
					}
					EarlyCandidates.clear();
					if (bOffer)
					{
						Peer->setLocalDescription(rtc::Description::Type::Answer);
					}
					Negotiation = ENegotiation::Negotiated;
				});
			}
			std::optional<FSignal> NextSignal() override
			{
				Refresh();
				std::lock_guard<std::mutex> Lock(Mailbox->Mutex);
				if (Mailbox->Signals.empty()) return {};
				auto Result = std::move(Mailbox->Signals.front());
				Mailbox->Signals.pop_front();
				return Result;
			}
			std::shared_ptr<IChannel> OpenChannel(const FChannelOptions& Options) override
			{
				RequireActive();
				if (Options.Label.size() > MaxCandidateBytes || Options.Protocol.size() > MaxCandidateBytes ||
				    (Options.MaxRetransmits && Options.MaxLifetimeMs))
				{
					throw std::invalid_argument("Invalid P2P data channel options");
				}
				rtc::DataChannelInit Init;
				Init.protocol = Options.Protocol;
				Init.reliability.unordered = !Options.bOrdered;
				Init.reliability.maxRetransmits = Options.MaxRetransmits;
				if (Options.MaxLifetimeMs)
				{
					Init.reliability.maxPacketLifeTime = std::chrono::milliseconds(*Options.MaxLifetimeMs);
				}
				{
					std::lock_guard<std::mutex> Lock(Mailbox->Mutex);
					if (!Mailbox->HasChannelSlot())
					{
						throw std::length_error("P2P channel limit exceeded");
					}
					++Mailbox->ChannelReservations;
				}

				std::shared_ptr<IChannel> Channel;
				try
				{
					// An established peer can send the open frame during creation.
					Channel = WrapChannel(Peer->createDataChannel(Options.Label, std::move(Init)), Settings);
				}
				catch (...)
				{
					std::lock_guard<std::mutex> Lock(Mailbox->Mutex);
					--Mailbox->ChannelReservations;
					throw;
				}

				std::lock_guard<std::mutex> Lock(Mailbox->Mutex);
				--Mailbox->ChannelReservations;
				Mailbox->Channels.push_back(Channel);
				return Channel;
			}
			std::shared_ptr<IChannel> AcceptChannel() override
			{
				Refresh();
				std::lock_guard<std::mutex> Lock(Mailbox->Mutex);
				if (Mailbox->Incoming.empty()) return {};
				auto Channel = std::move(Mailbox->Incoming.front());
				Mailbox->Incoming.pop_front();
				return Channel;
			}
			EPeerState State() override
			{
				return Refresh();
			}
			EConnectionPath Path() override
			{
				if (Refresh() != EPeerState::Connected) return EConnectionPath::Unknown;
				rtc::Candidate Local, Remote;
				if (!Peer->getSelectedCandidatePair(&Local, &Remote)) return EConnectionPath::Unknown;
				return Local.type() == rtc::Candidate::Type::Relayed || Remote.type() == rtc::Candidate::Type::Relayed
				    ? EConnectionPath::Relay : EConnectionPath::Direct;
			}
			std::string Failure() override
			{
				Refresh();
				std::lock_guard<std::mutex> Lock(Mailbox->Mutex);
				return Mailbox->Error;
			}
			void Close() noexcept override
			{
				if (Peer)
				{
					Stop(EPeerState::Closed);
				}
			}

			FPeer(FPeerOptions Options, rtc::Configuration Config)
			    : Settings(std::move(Options)), Mailbox(std::make_shared<FMailbox>()),
			      Peer(std::make_unique<rtc::PeerConnection>(std::move(Config)))
			{
				std::weak_ptr<FMailbox> Weak = Mailbox;
				Peer->onLocalDescription([Weak](rtc::Description Description)
				{
					if (auto State = Weak.lock())
					{
						const auto Kind = Description.type() == rtc::Description::Type::Offer ? ESignalKind::Offer : ESignalKind::Answer;
						State->Push({Kind, std::string(Description), {}});
					}
				});
				Peer->onLocalCandidate([Weak](rtc::Candidate Candidate)
				{
					if (auto State = Weak.lock())
					{
						State->Push({ESignalKind::Candidate, Candidate.candidate(), Candidate.mid()});
					}
				});
				Peer->onDataChannel([Weak, ChannelSettings = Settings](std::shared_ptr<rtc::DataChannel> Incoming)
				{
					auto State = Weak.lock();
					if (!State) return;
					auto Channel = WrapChannel(std::move(Incoming), ChannelSettings);
					std::lock_guard<std::mutex> Lock(State->Mutex);
					if (State->bClosed || !State->Error.empty()) return;
					if (State->Incoming.size() >= MaxChannels || !State->HasChannelSlot())
					{
						State->Error = "P2P channel limit exceeded";
						return;
					}
					State->Channels.push_back(Channel);
					State->Incoming.push_back(std::move(Channel));
				});
			}

		private:
			enum class ENegotiation
			{
				Fresh,
				LocalOffer,
				Negotiated
			};

			template <class T>
			void Negotiate(T Work)
			{
				if (!Deadline)
				{
					Deadline = FClock::now() + Settings.Timeout;
				}
				try
				{
					Work();
				}
				catch (const std::exception& Error)
				{
					SetFailure(Error.what());
					Stop(EPeerState::Failed);
					throw;
				}
			}
			void SetFailure(const char* Error)
			{
				std::lock_guard<std::mutex> Lock(Mailbox->Mutex);
				if (Mailbox->Error.empty())
				{
					Mailbox->Error = Error;
				}
			}
			void RequireActive()
			{
				Refresh();
				if (!Peer)
				{
					throw std::logic_error("P2P connection is no longer active");
				}
			}
			EPeerState Refresh()
			{
				if (!Peer) return TerminalState;
				bool bFailed;
				{
					std::lock_guard<std::mutex> Lock(Mailbox->Mutex);
					bFailed = !Mailbox->Error.empty();
				}
				const auto Current = Peer->state();
				using S = rtc::PeerConnection::State;
				if (bFailed || Current == S::Failed)
				{
					SetFailure("P2P transport failed");
					Stop(EPeerState::Failed);
					return TerminalState;
				}
				if (Current == S::Closed)
				{
					Stop(EPeerState::Closed);
					return TerminalState;
				}
				if (Current == S::Connected)
				{
					Deadline.reset();
					return EPeerState::Connected;
				}
				if (Deadline && FClock::now() >= *Deadline)
				{
					SetFailure("P2P connection deadline elapsed");
					Stop(EPeerState::TimedOut);
					return TerminalState;
				}
				if (Current == S::Disconnected) return EPeerState::Disconnected;
				return Deadline ? EPeerState::Connecting : EPeerState::Fresh;
			}
			void Stop(EPeerState Terminal) noexcept
			{
				TerminalState = Terminal;
				std::list<std::shared_ptr<IChannel>> Pending;
				std::vector<std::weak_ptr<IChannel>> Channels;
				{
					std::lock_guard<std::mutex> Lock(Mailbox->Mutex);
					Mailbox->bClosed = true;
					Mailbox->Signals.clear();
					Pending.swap(Mailbox->Incoming);
					Channels.swap(Mailbox->Channels);
				}
				EarlyCandidates.clear();
				for (const auto& Weak : Channels)
				{
					if (auto Channel = Weak.lock())
					{
						Channel->Close();
					}
				}
				try
				{
					Peer->resetCallbacks();
					Peer->close();
				}
				catch (...)
				{
					// The upstream handle also closes its transport on destruction.
				}
				Peer.reset();
			}

			// RTC cleanup waits for all transports, so release the runtime after Peer.
			FRuntimeLease Runtime;
			FPeerOptions Settings;
			std::shared_ptr<FMailbox> Mailbox;
			std::unique_ptr<rtc::PeerConnection> Peer;
			std::vector<rtc::Candidate> EarlyCandidates;
			std::optional<FClock::time_point> Deadline;
			EPeerState TerminalState = EPeerState::Closed;
			ENegotiation Negotiation = ENegotiation::Fresh;
		};

		class FService final : public IService
		{
		public:
			std::unique_ptr<IPeerTransport> Create(const FPeerOptions& Options) const override
			{
				return std::make_unique<FPeer>(Options, Configuration(Options));
			}
		};
	}

	std::shared_ptr<const P2P::IService> CreateService()
	{
		return std::make_shared<FService>();
	}
}
