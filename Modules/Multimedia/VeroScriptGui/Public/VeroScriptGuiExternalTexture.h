// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptGraphics.h"
#include "VeroScriptGuiContext.h"
#include <atomic>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace VeroScript::Gui
{
	enum class EExternalPixelFormat : std::uint8_t
	{
		Rgba8Straight,
		Rgba8Premultiplied,
		Bgra8Straight,
		Bgra8Premultiplied
	};

	struct FExternalFrameData
	{
		std::int32_t Width = 0;
		std::int32_t Height = 0;
		// Row stride in bytes; must be >= Width * 4.
		std::int32_t StrideBytes = 0;
		EExternalPixelFormat Format = EExternalPixelFormat::Rgba8Straight;
		std::vector<std::uint8_t> Pixels;
		// Optional mount generation for late-frame discard across unmount/remount cycles (0 = current).
		std::uint64_t MountGeneration = 0;
		std::uint64_t SequenceNumber = 0;
	};

	struct FExternalTextureOptions
	{
		std::size_t MaxQueuedFrames = 3;
		std::int32_t MaxWidth = 8192;
		std::int32_t MaxHeight = 8192;
	};

	/** Shared cross-thread external frame producer -> GPU texture consumer bridge (GUI-29).
	 * Used by Wave 4 Media (RGBA8) and CEF (BGRA8) GUI extensions.
	 * Validates device ownership, size, stride, pixel/alpha format, bounded cross-thread queuing,
	 * mount-generation discard of late frames, RequestFrame() + sleeping host-loop wakeup, and clean release. */
	class FExternalTextureSurface final : public std::enable_shared_from_this<FExternalTextureSurface>
	{
	public:
		static std::shared_ptr<FExternalTextureSurface> Create(const FExternalTextureOptions& Options = {});
		~FExternalTextureSurface();
		FExternalTextureSurface(const FExternalTextureSurface&) = delete;
		FExternalTextureSurface& operator=(const FExternalTextureSurface&) = delete;

		/** Owner-thread bind to a mounted widget and its Context's Graphics::IDevice. */
		bool BindWidget(const std::shared_ptr<FWidget>& Widget, const std::shared_ptr<Graphics::IDevice>& Device,
		                std::string& Error);
		/** Owner-thread unbind: discards pending frames and closes owned Graphics::ITexture cleanly. */
		bool Unbind(std::string& Error);
		bool IsBound() const noexcept;
		std::uint64_t GetBoundMountGeneration() const noexcept;

		/** Thread-safe producer entry: validates frame, drops stale mount-generation frames, enforces bounded
		 * queue depth, and triggers Context->RequestFrame() (waking any sleeping host loop). */
		bool SubmitFrame(FExternalFrameData Frame, std::string& Error);

		/** Owner-thread consumer entry: uploads the newest queued frame to the bound Graphics::ITexture. */
		bool ConsumePendingFrame(bool& bUpdated, std::string& Error);
		std::shared_ptr<Graphics::ITexture> GetTexture() const;

		std::uint64_t GetSubmittedCount() const noexcept;
		std::uint64_t GetUploadedCount() const noexcept;
		std::uint64_t GetDroppedBackpressureCount() const noexcept;
		std::uint64_t GetDroppedLateCount() const noexcept;
		std::size_t GetQueuedCount() const noexcept;

	private:
		explicit FExternalTextureSurface(FExternalTextureOptions Options);
		bool ValidateFrame(const FExternalFrameData& Frame, std::string& Error) const;

		FExternalTextureOptions Options;
		mutable std::mutex Mutex;
		std::thread::id OwnerThread;
		bool bBound = false;
		std::weak_ptr<FWidget> BoundWidget;
		std::weak_ptr<FContext> BoundContext;
		std::weak_ptr<Graphics::IDevice> BoundDevice;
		std::uint64_t BoundMountGeneration = 0;
		std::uint64_t BoundDeviceGeneration = 0;
		std::deque<FExternalFrameData> Queue;
		std::shared_ptr<Graphics::ITexture> Texture;
		std::int32_t TextureWidth = 0;
		std::int32_t TextureHeight = 0;
		std::atomic<std::uint64_t> SubmittedCount{0};
		std::atomic<std::uint64_t> UploadedCount{0};
		std::atomic<std::uint64_t> DroppedBackpressureCount{0};
		std::atomic<std::uint64_t> DroppedLateCount{0};
	};
} // namespace VeroScript::Gui
