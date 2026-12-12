// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptSdl3Cocoa.h"

#if defined(__APPLE__)
#import <Cocoa/Cocoa.h>
#import <PDFKit/PDFKit.h>

#include <algorithm>
#include <cctype>
#include <filesystem>

namespace VeroScript::Sdl3
{
	namespace
	{
		bool HasPdfExtension(const std::string& Path)
		{
			const auto Dot = Path.find_last_of('.');
			if (Dot == std::string::npos)
			{
				return false;
			}
			std::string Ext = Path.substr(Dot + 1);
			std::transform(Ext.begin(), Ext.end(), Ext.begin(),
						   [](unsigned char Ch) { return static_cast<char>(std::tolower(Ch)); });
			return Ext == "pdf";
		}
	} // namespace

	bool GetCocoaAccessibilityPreferences(Platform::FAccessibilityPreferences& Result, std::string& Error)
	{
		@autoreleasepool
		{
			Result = {};
			NSWorkspace* Workspace = [NSWorkspace sharedWorkspace];
			if (Workspace)
			{
				Result.bHighContrast = [Workspace accessibilityDisplayShouldIncreaseContrast] ? true : false;
				Result.bReducedMotion = [Workspace accessibilityDisplayShouldReduceMotion] ? true : false;
			}
			Error.clear();
			return true;
		}
	}

	bool RevealCocoaLocalFile(const std::string& Path, std::string& Error)
	{
		@autoreleasepool
		{
			if (!Platform::ValidateLocalFilePath(Path, Error))
			{
				return false;
			}
			std::error_code FsError;
			if (!std::filesystem::exists(std::filesystem::u8path(Path), FsError) || FsError)
			{
				Error = "platform.path_not_found: target local path does not exist";
				return false;
			}
			NSString* NsPath = [NSString stringWithUTF8String:Path.c_str()];
			if (!NsPath)
			{
				Error = "platform.invalid_path: path is not valid UTF-8";
				return false;
			}
			NSURL* Url = [NSURL fileURLWithPath:NsPath];
			if (!Url)
			{
				Error = "sdl3.reveal_failed: unable to construct file URL";
				return false;
			}
			[[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:@[ Url ]];
			Error.clear();
			return true;
		}
	}

	bool IsCocoaPrintSupported() noexcept
	{
		return true;
	}

	void GetCocoaSupportedPrintFormats(std::vector<std::string>& Extensions)
	{
		Extensions = {"pdf"};
	}

	bool PrintCocoaPdfFile(SDL_Window* ParentWindow, const std::string& Path, const Platform::FPrintOptions& Options,
						   Platform::FPrintResult& Result, std::string& Error)
	{
		@autoreleasepool
		{
			Result = {};
			if (!Platform::ValidatePrintOptions(Path, Options, Error))
			{
				Result.Status = Platform::EPrintStatus::Failed;
				Result.Error = Error;
				return false;
			}
			if (!HasPdfExtension(Path))
			{
				Result.Status = Platform::EPrintStatus::UnsupportedFormat;
				Result.Error = "platform.unsupported_print_format: Cocoa print provider supports PDF files";
				Error = Result.Error;
				return false;
			}
			std::error_code FsError;
			if (!std::filesystem::exists(std::filesystem::u8path(Path), FsError) || FsError)
			{
				Result.Status = Platform::EPrintStatus::FileUnreadable;
				Result.Error = "platform.file_unreadable: PDF file does not exist";
				Error = Result.Error;
				return false;
			}
			NSString* NsPath = [NSString stringWithUTF8String:Path.c_str()];
			if (!NsPath)
			{
				Result.Status = Platform::EPrintStatus::FileUnreadable;
				Result.Error = "platform.invalid_path: path is not valid UTF-8";
				Error = Result.Error;
				return false;
			}
			NSURL* Url = [NSURL fileURLWithPath:NsPath];
			PDFDocument* Document = [[PDFDocument alloc] initWithURL:Url];
			if (!Document || [Document pageCount] == 0)
			{
				Result.Status = Platform::EPrintStatus::FileUnreadable;
				Result.Error = "platform.file_unreadable: unable to load PDF document";
				Error = Result.Error;
				return false;
			}

			NSPrintInfo* PrintInfo = [[NSPrintInfo sharedPrintInfo] copy];
			if (!PrintInfo)
			{
				Result.Status = Platform::EPrintStatus::Failed;
				Result.Error = "sdl3.print_failed: unable to allocate NSPrintInfo";
				Error = Result.Error;
				return false;
			}
			[[PrintInfo dictionary] setObject:@(Options.Copies) forKey:NSPrintCopies];
			[PrintInfo setOrientation:Options.bLandscape ? NSPaperOrientationLandscape : NSPaperOrientationPortrait];

			NSPrintOperation* Operation = [Document printOperationForPrintInfo:PrintInfo
																   scalingMode:kPDFPrintPageScaleToFit
																	autoRotate:YES];
			if (!Operation)
			{
				Result.Status = Platform::EPrintStatus::Failed;
				Result.Error = "sdl3.print_failed: unable to create NSPrintOperation";
				Error = Result.Error;
				return false;
			}
			[Operation setShowsPrintPanel:Options.bShowDialog ? YES : NO];
			[Operation setShowsProgressPanel:Options.bShowDialog ? YES : NO];
			if (!Options.JobName.empty())
			{
				NSString* JobTitle = [NSString stringWithUTF8String:Options.JobName.c_str()];
				if (JobTitle)
				{
					[Operation setJobTitle:JobTitle];
				}
			}
			static_cast<void>(ParentWindow);
			const BOOL bRan = [Operation runOperation];
			if (bRan)
			{
				Result.Status = Platform::EPrintStatus::Submitted;
				Result.Error.clear();
				Error.clear();
				return true;
			}
			Result.Status = Options.bShowDialog ? Platform::EPrintStatus::Cancelled : Platform::EPrintStatus::Failed;
			Result.Error = Options.bShowDialog ? "platform.print_cancelled: user cancelled print dialog"
											   : "sdl3.print_failed: NSPrintOperation did not complete";
			Error = Result.Error;
			return Options.bShowDialog;
		}
	}

	SDL_WindowID ResolveCocoaPinchWindowId() noexcept
	{
		@autoreleasepool
		{
			NSWindow* TargetWindow = [NSApp keyWindow];
			if (!TargetWindow)
			{
				TargetWindow = [NSApp mainWindow];
			}
			if (!TargetWindow)
			{
				return 0;
			}
			int Count = 0;
			SDL_Window** Windows = SDL_GetWindows(&Count);
			SDL_WindowID MatchedId = 0;
			if (Windows)
			{
				void* TargetPtr = (__bridge void*)TargetWindow;
				for (int Index = 0; Index < Count; ++Index)
				{
					const SDL_PropertiesID Props = SDL_GetWindowProperties(Windows[Index]);
					if (!Props)
					{
						continue;
					}
					void* CocoaPtr = SDL_GetPointerProperty(Props, SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
					if (CocoaPtr == TargetPtr)
					{
						MatchedId = SDL_GetWindowID(Windows[Index]);
						break;
					}
				}
				SDL_free(Windows);
			}
			return MatchedId;
		}
	}
} // namespace VeroScript::Sdl3
#endif
