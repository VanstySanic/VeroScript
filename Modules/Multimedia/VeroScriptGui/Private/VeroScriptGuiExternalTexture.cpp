// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiExternalTexture.h"
#include <cstring>

namespace VeroScript::Gui
{
	std::shared_ptr<FExternalTextureSurface> FExternalTextureSurface::Create(const FExternalTextureOptions& Options)
	{
		FExternalTextureOptions Normalized = Options;
		if (Normalized.MaxQueuedFrames == 0) Normalized.MaxQueuedFrames = 1;
		if (Normalized.MaxWidth <= 0) Normalized.MaxWidth = 8192;
		if (Normalized.MaxHeight <= 0) Normalized.MaxHeight = 8192;
		return std::shared_ptr<FExternalTextureSurface>(new FExternalTextureSurface(Normalized));
	}

	FExternalTextureSurface::FExternalTextureSurface(FExternalTextureOptions InOptions)
	    : Options(InOptions), OwnerThread(std::this_thread::get_id())
	{
	}

	FExternalTextureSurface::~FExternalTextureSurface()
	{
		std::string Ignored;
		Unbind(Ignored);
	}

	bool FExternalTextureSurface::BindWidget(const std::shared_ptr<FWidget>& Widget,
	    const std::shared_ptr<Graphics::IDevice>& Device, std::string& Error)
	{
		Error.clear();
		if (!Widget || Widget->IsDisposed() || !Widget->IsMounted())
		{
			Error = "gui.external_texture_invalid_widget";
			return false;
		}
		const auto Context = Widget->GetContext();
		if (!Context || !Context->IsOpen())
		{
			Error = "gui.context_closed";
			return false;
		}
		if (!Device || !Device->IsOpen())
		{
			Error = "gui.external_texture_invalid_device";
			return false;
		}
		if (!Unbind(Error))
		{
			return false;
		}
		std::lock_guard<std::mutex> Lock(Mutex);
		OwnerThread = std::this_thread::get_id();
		BoundWidget = Widget;
		BoundContext = Context;
		BoundDevice = Device;
		BoundMountGeneration = Widget->GetMountGeneration();
		BoundDeviceGeneration = Device->GetGeneration();
		bBound = true;
		return true;
	}

	bool FExternalTextureSurface::Unbind(std::string& Error)
	{
		Error.clear();
		std::shared_ptr<Graphics::ITexture> OldTexture;
		{
			std::lock_guard<std::mutex> Lock(Mutex);
			bBound = false;
			BoundWidget.reset();
			BoundContext.reset();
			BoundDevice.reset();
			BoundMountGeneration = 0;
			BoundDeviceGeneration = 0;
			Queue.clear();
			OldTexture = std::move(Texture);
			TextureWidth = 0;
			TextureHeight = 0;
		}
		if (OldTexture && OldTexture->IsOpen())
		{
			if (!OldTexture->Close(Error))
			{
				if (Error.empty()) Error = "gui.external_texture_close_failed";
				return false;
			}
		}
		return true;
	}

	bool FExternalTextureSurface::IsBound() const noexcept
	{
		std::lock_guard<std::mutex> Lock(Mutex);
		return bBound;
	}

	std::uint64_t FExternalTextureSurface::GetBoundMountGeneration() const noexcept
	{
		std::lock_guard<std::mutex> Lock(Mutex);
		return BoundMountGeneration;
	}

	bool FExternalTextureSurface::ValidateFrame(const FExternalFrameData& Frame, std::string& Error) const
	{
		if (Frame.Width < 1 || Frame.Height < 1 || Frame.Width > Options.MaxWidth || Frame.Height > Options.MaxHeight)
		{
			Error = "gui.external_texture_invalid_dimensions";
			return false;
		}
		const std::uint64_t MinStride = static_cast<std::uint64_t>(Frame.Width) * 4u;
		if (Frame.StrideBytes < 0 || static_cast<std::uint64_t>(Frame.StrideBytes) < MinStride)
		{
			Error = "gui.external_texture_invalid_stride";
			return false;
		}
		const std::uint64_t RequiredBytes =
		    static_cast<std::uint64_t>(Frame.StrideBytes) * static_cast<std::uint64_t>(Frame.Height);
		if (Frame.Pixels.size() < RequiredBytes)
		{
			Error = "gui.external_texture_invalid_pixel_buffer";
			return false;
		}
		if (static_cast<std::uint8_t>(Frame.Format) > static_cast<std::uint8_t>(EExternalPixelFormat::Bgra8Premultiplied))
		{
			Error = "gui.external_texture_invalid_format";
			return false;
		}
		Error.clear();
		return true;
	}

	bool FExternalTextureSurface::SubmitFrame(FExternalFrameData Frame, std::string& Error)
	{
		if (!ValidateFrame(Frame, Error))
		{
			return false;
		}
		std::shared_ptr<FContext> ContextToWake;
		{
			std::lock_guard<std::mutex> Lock(Mutex);
			if (!bBound)
			{
				DroppedLateCount.fetch_add(1, std::memory_order_relaxed);
				Error.clear();
				return true;
			}
			if (Frame.MountGeneration != 0 && Frame.MountGeneration != BoundMountGeneration)
			{
				DroppedLateCount.fetch_add(1, std::memory_order_relaxed);
				Error.clear();
				return true;
			}
			if (Queue.size() >= Options.MaxQueuedFrames)
			{
				Queue.pop_front();
				DroppedBackpressureCount.fetch_add(1, std::memory_order_relaxed);
			}
			Queue.push_back(std::move(Frame));
			SubmittedCount.fetch_add(1, std::memory_order_relaxed);
			ContextToWake = BoundContext.lock();
		}
		if (ContextToWake && ContextToWake->IsOpen())
		{
			ContextToWake->RequestFrame();
		}
		Error.clear();
		return true;
	}

	bool FExternalTextureSurface::ConsumePendingFrame(bool& bUpdated, std::string& Error)
	{
		bUpdated = false;
		Error.clear();
		FExternalFrameData Latest;
		std::shared_ptr<Graphics::IDevice> Device;
		std::shared_ptr<FWidget> Widget;
		std::uint64_t ExpectedMountGen = 0;
		std::uint64_t ExpectedDeviceGen = 0;
		{
			std::lock_guard<std::mutex> Lock(Mutex);
			if (!bBound)
			{
				Error = "gui.external_texture_not_bound";
				return false;
			}
			if (OwnerThread != std::this_thread::get_id())
			{
				Error = "gui.wrong_thread";
				return false;
			}
			Widget = BoundWidget.lock();
			Device = BoundDevice.lock();
			ExpectedMountGen = BoundMountGeneration;
			ExpectedDeviceGen = BoundDeviceGeneration;
			if (!Widget || Widget->IsDisposed() || !Widget->IsMounted() ||
			    Widget->GetMountGeneration() != ExpectedMountGen)
			{
				DroppedLateCount.fetch_add(Queue.size(), std::memory_order_relaxed);
				Queue.clear();
				Error = "gui.external_texture_widget_unmounted";
				return false;
			}
			if (!Device || !Device->IsOpen() || Device->GetGeneration() != ExpectedDeviceGen)
			{
				Queue.clear();
				Error = "gui.external_texture_device_invalid";
				return false;
			}
			if (Queue.empty())
			{
				return true;
			}
			// Coalesce burst frames: drop older queued frames and upload the freshest one.
			if (Queue.size() > 1)
			{
				DroppedBackpressureCount.fetch_add(Queue.size() - 1, std::memory_order_relaxed);
			}
			Latest = std::move(Queue.back());
			Queue.clear();
		}

		// Convert to tightly packed premultiplied RGBA8 (RmlUi's Graphics::ITexture format).
		const std::size_t RowBytes = static_cast<std::size_t>(Latest.Width) * 4u;
		std::vector<std::uint8_t> Packed(RowBytes * static_cast<std::size_t>(Latest.Height));
		const bool bSwapRB = Latest.Format == EExternalPixelFormat::Bgra8Straight ||
		    Latest.Format == EExternalPixelFormat::Bgra8Premultiplied;
		const bool bPremultiply = Latest.Format == EExternalPixelFormat::Rgba8Straight ||
		    Latest.Format == EExternalPixelFormat::Bgra8Straight;

		for (std::int32_t Y = 0; Y < Latest.Height; ++Y)
		{
			const std::uint8_t* SrcRow = Latest.Pixels.data() + static_cast<std::size_t>(Y) * Latest.StrideBytes;
			std::uint8_t* DstRow = Packed.data() + static_cast<std::size_t>(Y) * RowBytes;
			if (!bSwapRB && !bPremultiply)
			{
				std::memcpy(DstRow, SrcRow, RowBytes);
				continue;
			}
			for (std::int32_t X = 0; X < Latest.Width; ++X)
			{
				const std::size_t Off = static_cast<std::size_t>(X) * 4u;
				std::uint8_t R = bSwapRB ? SrcRow[Off + 2] : SrcRow[Off + 0];
				std::uint8_t G = SrcRow[Off + 1];
				std::uint8_t B = bSwapRB ? SrcRow[Off + 0] : SrcRow[Off + 2];
				const std::uint8_t A = SrcRow[Off + 3];
				if (bPremultiply)
				{
					R = static_cast<std::uint8_t>((static_cast<unsigned>(R) * A + 127u) / 255u);
					G = static_cast<std::uint8_t>((static_cast<unsigned>(G) * A + 127u) / 255u);
					B = static_cast<std::uint8_t>((static_cast<unsigned>(B) * A + 127u) / 255u);
				}
				DstRow[Off + 0] = R;
				DstRow[Off + 1] = G;
				DstRow[Off + 2] = B;
				DstRow[Off + 3] = A;
			}
		}

		std::shared_ptr<Graphics::ITexture> TargetTexture;
		bool bNeedCreate = false;
		{
			std::lock_guard<std::mutex> Lock(Mutex);
			if (!Texture || !Texture->IsOpen() || TextureWidth != Latest.Width || TextureHeight != Latest.Height)
			{
				TargetTexture = std::move(Texture);
				TextureWidth = 0;
				TextureHeight = 0;
				bNeedCreate = true;
			}
			else
			{
				TargetTexture = Texture;
			}
		}
		if (bNeedCreate)
		{
			if (TargetTexture && TargetTexture->IsOpen())
			{
				std::string Ignored;
				TargetTexture->Close(Ignored);
			}
			Graphics::FTextureOptions TexOpts;
			TexOpts.Width = Latest.Width;
			TexOpts.Height = Latest.Height;
			TexOpts.Format = Graphics::ETextureFormat::Rgba8Unorm;
			TargetTexture = Device->CreateTexture(TexOpts, Error);
			if (!TargetTexture)
			{
				if (Error.empty()) Error = "gui.external_texture_create_failed";
				return false;
			}
			std::unique_lock<std::mutex> Lock(Mutex);
			if (!bBound)
			{
				Lock.unlock();
				std::string Ignored;
				TargetTexture->Close(Ignored);
				return false;
			}
			Texture = TargetTexture;
			TextureWidth = Latest.Width;
			TextureHeight = Latest.Height;
		}
		if (!Device->UpdateTexture(TargetTexture, 0, 0, Latest.Width, Latest.Height, Packed, Error))
		{
			if (Error.empty()) Error = "gui.external_texture_upload_failed";
			return false;
		}
		UploadedCount.fetch_add(1, std::memory_order_relaxed);
		bUpdated = true;
		return true;
	}

	std::shared_ptr<Graphics::ITexture> FExternalTextureSurface::GetTexture() const
	{
		std::lock_guard<std::mutex> Lock(Mutex);
		return Texture;
	}

	std::uint64_t FExternalTextureSurface::GetSubmittedCount() const noexcept
	{
		return SubmittedCount.load(std::memory_order_relaxed);
	}

	std::uint64_t FExternalTextureSurface::GetUploadedCount() const noexcept
	{
		return UploadedCount.load(std::memory_order_relaxed);
	}

	std::uint64_t FExternalTextureSurface::GetDroppedBackpressureCount() const noexcept
	{
		return DroppedBackpressureCount.load(std::memory_order_relaxed);
	}

	std::uint64_t FExternalTextureSurface::GetDroppedLateCount() const noexcept
	{
		return DroppedLateCount.load(std::memory_order_relaxed);
	}

	std::size_t FExternalTextureSurface::GetQueuedCount() const noexcept
	{
		std::lock_guard<std::mutex> Lock(Mutex);
		return Queue.size();
	}
} // namespace VeroScript::Gui
