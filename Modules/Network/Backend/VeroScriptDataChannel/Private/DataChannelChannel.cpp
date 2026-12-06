// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "DataChannelChannel.h"
#include <rtc/datachannel.hpp>

#include <algorithm>
#include <deque>
#include <mutex>
#include <stdexcept>

namespace VeroScript::DataChannel
{
	namespace
	{
		struct FInbox
		{
			bool Push(rtc::message_variant In)
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				if (bClosed || !Error.empty()) return false;
				const auto Size = std::visit([](const auto& Data) { return Data.size(); }, In);
				if (Size > MaxMessageBytes || Size > MaxBufferedBytes - Bytes || Messages.size() >= MaxMessages)
				{
					Error = "P2P receive queue limit exceeded";
					return true;
				}
				P2P::FMessage Message;
				if (auto* Text = std::get_if<std::string>(&In))
				{
					Message.Data = std::move(*Text);
				}
				else
				{
					const auto& Binary = std::get<rtc::binary>(In);
					if (!Binary.empty())
					{
						Message.Data.assign(reinterpret_cast<const char*>(Binary.data()), Binary.size());
					}
					Message.bBinary = true;
				}
				Messages.push_back(std::move(Message));
				Bytes += Size;
				return false;
			}

			FInbox(const P2P::FPeerOptions& Options)
			    : MaxMessageBytes(Options.MaxMessageBytes), MaxBufferedBytes(Options.MaxBufferedBytes),
			      MaxMessages(Options.MaxPendingMessages)
			{
			}

			const std::size_t MaxMessageBytes, MaxBufferedBytes, MaxMessages;
			std::mutex Mutex;
			std::deque<P2P::FMessage> Messages;
			std::size_t Bytes = 0;
			std::string Error;
			bool bClosed = false;
		};

		class FChannel final : public P2P::IChannel
		{
		public:
			~FChannel() override
			{
				Close();
			}
			std::string Label() const override
			{
				return Channel->label();
			}
			std::string Protocol() const override
			{
				return Channel->protocol();
			}
			bool IsOpen() const override
			{
				std::lock_guard<std::mutex> Lock(Inbox->Mutex);
				return Channel->isOpen() && Inbox->Error.empty();
			}
			bool IsClosed() const override
			{
				std::lock_guard<std::mutex> Lock(Inbox->Mutex);
				return Channel->isClosed() || !Inbox->Error.empty();
			}
			std::size_t BufferedBytes() const override
			{
				return Channel->bufferedAmount();
			}
			bool TrySend(std::string_view Data, bool bBinary) override
			{
				std::lock_guard<std::mutex> Lock(SendMutex);
				if (!IsOpen())
				{
					throw std::runtime_error("P2P data channel is not open");
				}
				if (Data.size() > std::min(Inbox->MaxMessageBytes, Channel->maxMessageSize()))
				{
					throw std::length_error("P2P message exceeds the send limit");
				}
				const auto Buffered = Channel->bufferedAmount();
				const auto Cost = std::max(std::size_t{1}, Data.size());
				if (Buffered >= Inbox->MaxBufferedBytes || Cost > Inbox->MaxBufferedBytes - Buffered) return false;
				if (bBinary)
				{
					const auto* Bytes = reinterpret_cast<const rtc::byte*>(Data.empty() ? "" : Data.data());
					Channel->send(Bytes, Data.size());
				}
				else
				{
					Channel->send(std::string(Data));
				}
				// libdatachannel returns false for queued messages and throws on rejection.
				return true;
			}
			std::optional<P2P::FMessage> Receive() override
			{
				std::lock_guard<std::mutex> Lock(Inbox->Mutex);
				if (Inbox->Messages.empty()) return {};
				auto Message = std::move(Inbox->Messages.front());
				Inbox->Messages.pop_front();
				Inbox->Bytes -= Message.Data.size();
				return Message;
			}
			std::string Failure() const override
			{
				std::lock_guard<std::mutex> Lock(Inbox->Mutex);
				return Inbox->Error;
			}
			void Close() noexcept override
			{
				std::lock_guard<std::mutex> SendLock(SendMutex);
				{
					std::lock_guard<std::mutex> Lock(Inbox->Mutex);
					Inbox->bClosed = true;
					Inbox->Messages.clear();
					Inbox->Bytes = 0;
				}
				try
				{
					Channel->resetCallbacks();
					Channel->close();
				}
				catch (...)
				{
					// Termination also runs from the non-throwing destructor.
				}
			}

			FChannel(std::shared_ptr<rtc::DataChannel> InChannel, const P2P::FPeerOptions& Options)
			    : Inbox(std::make_shared<FInbox>(Options)), Channel(std::move(InChannel))
			{
				std::weak_ptr<FInbox> Weak = Inbox;
				Channel->onError([Weak](std::string Error)
				{
					if (auto State = Weak.lock())
					{
						std::lock_guard<std::mutex> Lock(State->Mutex);
						if (!State->bClosed && State->Error.empty())
						{
							State->Error = std::move(Error);
						}
					}
				});
				std::weak_ptr<rtc::DataChannel> WeakChannel = Channel;
				Channel->onMessage([Weak, WeakChannel](rtc::message_variant Message)
				{
					if (auto State = Weak.lock(); State && State->Push(std::move(Message)))
					{
						if (auto NativeChannel = WeakChannel.lock())
						{
							// Closing may clear the callback. The local handle owns the channel here.
							NativeChannel->close();
						}
					}
				});
			}

		private:
			std::shared_ptr<FInbox> Inbox;
			std::shared_ptr<rtc::DataChannel> Channel;
			std::mutex SendMutex;
		};
	}

	std::shared_ptr<P2P::IChannel> WrapChannel(std::shared_ptr<rtc::DataChannel> Channel, const P2P::FPeerOptions& Options)
	{
		return std::make_shared<FChannel>(std::move(Channel), Options);
	}
}
