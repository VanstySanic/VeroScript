// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

export import "Widget.vs";
export import "Resources.vs";

namespace VS::Gui
{
	export enum class FileDialogKind
	{
		OpenFile,
		SaveFile,
		OpenFolder
	};

	export enum class FileDialogStatus
	{
		Success,
		Cancelled,
		Error,
		Unavailable
	};

	export struct FileDialogFilter
	{
		string Name = "";
		string Pattern = "";
	};

	export struct FileDialogOptions
	{
		FileDialogKind Kind = VS::Gui::FileDialogKind::OpenFile;
		string Title = "";
		string DefaultLocation = "";
		string AcceptLabel = "";
		string CancelLabel = "";
		array<FileDialogFilter> Filters = array<FileDialogFilter>();
		bool AllowMultiple = false;
	};

	export struct FileDialogResult
	{
		int64 RequestId = 0;
		FileDialogKind Kind = VS::Gui::FileDialogKind::OpenFile;
		FileDialogStatus Status = VS::Gui::FileDialogStatus::Error;
		array<string> Paths = array<string>();
		int FilterIndex = -1;
		string Error = "";
	};

	export struct Shortcut
	{
		int Key = 0;
		unsigned int Modifiers = 0;
		bool PrimaryModifier = false;
		bool AllowRepeat = false;
	};

	export class Context
	{
	public:
		Context(string backend, int64 width, int64 height, double scale)
		{
			handle = __NativeContext(backend, width, height, scale);
		}

		Context(string backend, int64 width, int64 height)
		{
			handle = __NativeContext(backend, width, height, 1);
		}

		Context(__NativeContext value)
		{
			handle = value;
		}

		void SetRoot(Widget value)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			if (value != nullptr)
			{
				value.Initialize();
			}
			try
			{
				if (value == nullptr)
				{
					handle.SetRoot(nullptr);
				}
				else
				{
					handle.SetRoot(value.__GetNativeHandle());
				}
			}
			finally
			{
				VsguiRefreshRoot();
			}
		}

		Widget GetRoot() const
		{
			return VS::Gui::Widget::VsguiWrap(handle.GetRoot());
		}
		Widget LoadWidget(string reference)
		{
			if (!IsOpen())
			{
				throw "GUI context is closed";
			}
			auto factory = VS::Gui::LoadFactory<Widget>(reference);
			return factory.Create();
		}
		__NativeContext __GetNativeHandle() const
		{
			return handle;
		}
		bool IsOpen() const
		{
			return handle.IsOpen();
		}
		void SetViewport(int64 width, int64 height, double scale)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			handle.SetViewport(width, height, scale);
		}

		void SetViewport(int64 width, int64 height)
		{
			SetViewport(width, height, 1);
		}

		void SetTheme(string styles)
		{
			SetTheme("<gui-theme>", styles);
		}
		void SetTheme(string identity, string styles)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			handle.SetTheme(identity, styles);
		}
		void ClearTheme()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			handle.ClearTheme();
		}

		void SetLocalization(std::i18n::context value)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			handle.SetLocalization([value]() -> std::i18n::context
			{
				return value;
			});
		}
		void LoadFont(string source, string family, int weight, bool italic, bool fallback, int faceIndex)
		{
			handle.LoadFont(VS::Gui::__NativeResources::Resolve(source), family, weight, italic, fallback, faceIndex);
		}
		void LoadFont(string source, string family)
		{
			LoadFont(source, family, 400, false, false, 0);
		}
		std::i18n::snapshot GetLocalizationSnapshot() const
		{
			optional<std::i18n::snapshot> result = optional<std::i18n::snapshot>();
			handle.ReadLocalizationSnapshot([&result](std::i18n::snapshot value) -> void
			{
				result = optional<std::i18n::snapshot>(value);
			});
			return result.get();
		}

		void Update(double elapsedSeconds)
		{
			VS::Gui::BindingUpdates::VsguiRequireBoundary();
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI update is not allowed in a getter");
			try
			{
				handle.Update(elapsedSeconds);
			}
			finally
			{
				VsguiRefreshRoot();
			}
		}

		bool ProcessEvent(__NativeEvent value)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI input is not allowed in a getter");
			return handle.ProcessEvent(value);
		}
		bool Render()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI rendering is not allowed in a getter");
			return handle.Render();
		}

		void SetFocus(Widget value)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			if (value == nullptr)
			{
				handle.SetFocus(nullptr);
			}
			else
			{
				handle.SetFocus(value.__GetNativeHandle());
			}
		}
		Widget GetFocus() const
		{
			return VS::Gui::Widget::VsguiWrap(handle.GetFocus());
		}
		void CapturePointer(Event input, Widget value)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			assert(value != nullptr, "Pointer capture requires a widget");
			handle.CapturePointer(input, value.__GetNativeHandle());
		}
		void ReleasePointer(Event input)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			handle.ReleasePointer(input);
		}
		void Post(fn() -> void work)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			handle.Post(work);
		}
		int64 ShowFileDialog(FileDialogOptions options, fn(FileDialogResult) -> void callback)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			array<string> filterNames = array<string>();
			array<string> filterPatterns = array<string>();
			for (FileDialogFilter filter : options.Filters)
			{
				filterNames.push(filter.Name);
				filterPatterns.push(filter.Pattern);
			}
			__NativeContext native = handle;
			return handle.ShowFileDialog(
				cast<int>(options.Kind),
				options.Title,
				options.DefaultLocation,
				options.AcceptLabel,
				options.CancelLabel,
				filterNames,
				filterPatterns,
				options.AllowMultiple,
				[native, callback](int64 requestId, int kind, int status, int filterIndex, string error, int64 pathCount) -> void
				{
					FileDialogResult result = FileDialogResult();
					result.RequestId = requestId;
					result.Kind = cast<FileDialogKind>(kind);
					result.Status = cast<FileDialogStatus>(status);
					result.FilterIndex = filterIndex;
					result.Error = error;
					for (int64 index = 0; index < pathCount; index++)
					{
						result.Paths.push(native.GetFileDialogResultPath(index));
					}
					callback(result);
				});
		}
		int64 RegisterCommand(string command, Shortcut shortcut, Widget scope, fn() -> bool canExecute, fn() -> void execute)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			__NativeWidget nativeScope = nullptr;
			if (scope != nullptr)
			{
				nativeScope = scope.__GetNativeHandle();
			}
			return handle.RegisterCommand(command, shortcut.Key, shortcut.Modifiers, shortcut.PrimaryModifier, shortcut.AllowRepeat, nativeScope, canExecute, execute);
		}
		int64 RegisterCommand(string command, Shortcut shortcut, fn() -> void execute)
		{
			return RegisterCommand(command, shortcut, nullptr, []() -> bool { return true; }, execute);
		}
		int64 RegisterCommand(string command, fn() -> void execute)
		{
			return RegisterCommand(command, Shortcut(), nullptr, []() -> bool { return true; }, execute);
		}
		void UnregisterCommand(int64 registrationId)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			handle.UnregisterCommand(registrationId);
		}
		void ExecuteCommand(string command)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			handle.ExecuteCommand(command);
		}
		void OpenContextMenu(Widget menuPopup, Widget target)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			__NativeWidget nativeMenu = nullptr;
			if (menuPopup != nullptr)
			{
				nativeMenu = menuPopup.__GetNativeHandle();
			}
			__NativeWidget nativeTarget = nullptr;
			if (target != nullptr)
			{
				nativeTarget = target.__GetNativeHandle();
			}
			handle.OpenContextMenu(nativeMenu, nativeTarget, false, 0.0, 0.0);
		}
		void OpenContextMenu(Widget menuPopup, Widget target, double x, double y)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			__NativeWidget nativeMenu = nullptr;
			if (menuPopup != nullptr)
			{
				nativeMenu = menuPopup.__GetNativeHandle();
			}
			__NativeWidget nativeTarget = nullptr;
			if (target != nullptr)
			{
				nativeTarget = target.__GetNativeHandle();
			}
			handle.OpenContextMenu(nativeMenu, nativeTarget, true, x, y);
		}
		Widget GetContextMenuTarget() const
		{
			return VS::Gui::Widget::VsguiWrap(handle.GetContextMenuTarget());
		}

		int64 GetWindowId() const
		{
			return handle.GetWindowId();
		}
		int GetWindowState() const
		{
			return handle.GetWindowState();
		}
		void MaximizeWindow()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			handle.MaximizeWindow();
		}
		void RestoreWindow()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			handle.RestoreWindow();
		}
		void SetWindowFullscreen(bool fullscreen)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			handle.SetWindowFullscreen(fullscreen);
		}
		double GetDisplayScale() const
		{
			return handle.GetDisplayScale();
		}
		int GetSystemTheme() const
		{
			return handle.GetSystemTheme();
		}
		bool IsReducedMotionEnabled() const
		{
			return handle.IsReducedMotionEnabled();
		}
		bool IsHighContrastEnabled() const
		{
			return handle.IsHighContrastEnabled();
		}
		void SetAccessibilityPreferencesOverride(bool highContrast, bool reducedMotion)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			handle.SetAccessibilityPreferencesOverride(highContrast, reducedMotion);
		}
		void ClearAccessibilityPreferencesOverride()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			handle.ClearAccessibilityPreferencesOverride();
		}
		bool HasClipboardFormat(int format) const
		{
			return handle.HasClipboardFormat(format);
		}
		void SetClipboardFiles(array<string> paths)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			handle.SetClipboardFiles(paths);
		}
		array<string> GetClipboardFiles() const
		{
			return handle.GetClipboardFiles();
		}
		void OpenLocalFile(string path)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			handle.OpenLocalFile(path);
		}
		void RevealLocalFile(string path)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			handle.RevealLocalFile(path);
		}
		array<string> GetSupportedPrintFormats() const
		{
			return handle.GetSupportedPrintFormats();
		}
		int PrintFile(string path, string jobName, int copies, bool showDialog, bool landscape)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			return handle.PrintFile(path, jobName, copies, showDialog, landscape);
		}
		int64 ShowNotification(string title, string body)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			return handle.ShowNotification(title, body);
		}
		void DismissNotification(int64 notificationId)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			handle.DismissNotification(notificationId);
		}
		int StartFileDragOut(array<string> paths, int allowedEffects)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			return handle.StartFileDragOut(paths, allowedEffects);
		}
		string CaptureInspectorSnapshotJson() const
		{
			return handle.CaptureInspectorSnapshotJson();
		}

		void Close()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			try
			{
				handle.Close();
			}

			finally
			{
				VsguiRefreshRoot();
			}
		}

		void VsguiRefreshRoot()
		{
			root = VS::Gui::Widget::VsguiWrap(handle.GetRoot());
		}

	private:
		__NativeContext handle;
		Widget root;
	};

	export struct ApplicationOptions
	{
		string Title = "VeroScript";
		int64 Width = 960;
		int64 Height = 640;
		string PlatformBackend = "";
		string GraphicsBackend = "";
		string GuiBackend = "";
		string ImageBackend = "";
		string FontBackend = "";
		string TextLayoutBackend = "";
		bool Rendering = true;
		int64 WaitMilliseconds = 16;
	};

	export class Application
	{
	public:
		Application(ApplicationOptions options)
		{
			handle = __NativeApplication(options.Title, options.Width, options.Height, options.PlatformBackend, options.GraphicsBackend, options.GuiBackend, options.Rendering, options.WaitMilliseconds, options.ImageBackend, options.FontBackend, options.TextLayoutBackend);
			context = Context(handle.GetContext());
		}

		Context GetContext() const
		{
			return context;
		}
		Context CreateWindow(string title, int64 width, int64 height)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			return Context(handle.CreateWindow(title, width, height));
		}
		void CloseWindow(int64 windowId)
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			handle.CloseWindow(windowId);
		}
		int64 GetWindowCount() const
		{
			return handle.GetWindowCount();
		}
		Context GetContextByWindowId(int64 windowId) const
		{
			__NativeContext found = handle.GetContextByWindowId(windowId);
			if (found == nullptr)
			{
				return nullptr;
			}
			return Context(found);
		}
		void SetRoot(Widget value)
		{
			context.SetRoot(value);
		}
		bool IsOpen() const
		{
			return handle.IsOpen();
		}

		void Tick()
		{
			Tick([]() -> void
			{
			});
		}

		void Tick(fn() -> void beforeUpdate)
		{
			VS::Gui::BindingUpdates::VsguiRequireBoundary();
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI update is not allowed in a getter");
			try
			{
				handle.Tick(beforeUpdate);
			}
			finally
			{
				context.VsguiRefreshRoot();
			}
		}

		void Run()
		{
			Run([]() -> void
			{
			});
		}

		void Run(fn() -> void beforeUpdate)
		{
			VS::Gui::BindingUpdates::VsguiRequireBoundary();
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI execution is not allowed in a getter");
			try
			{
				handle.Run(beforeUpdate);
			}
			finally
			{
				context.VsguiRefreshRoot();
			}
		}

		void RequestStop()
		{
			handle.RequestStop();
		}
		void Close()
		{
			assert(VS::Gui::PropertyEvaluation::Depth == 0, "GUI mutation is not allowed in a getter");
			try
			{
				handle.Close();
			}
			finally
			{
				context.VsguiRefreshRoot();
			}
		}

	private:
		__NativeApplication handle;
		Context context;
	};
} // namespace VS::Gui

namespace VS::Gui
{
	namespace Internal
	{
		export void DispatchWork(fn() -> void work)
		{
			work();
		}
		export void DispatchFileDialog(fn(int64, int, int, int, string, int64) -> void callback, int64 requestId, int kind, int status, int filterIndex, string error, int64 pathCount)
		{
			callback(requestId, kind, status, filterIndex, error, pathCount);
		}
		export bool DispatchCommandCanExecute(fn() -> bool callback)
		{
			return callback();
		}
		export void DispatchCommandExecute(fn() -> void callback)
		{
			callback();
		}
	}
} // namespace VS::Gui

namespace VS::Gui
{
	export Widget LoadWidget<TContext>(Context gui, string reference, TContext context)
	{
		if (!gui.IsOpen())
		{
			throw "GUI context is closed";
		}
		auto factory = VS::Gui::LoadFactory<Widget>(reference);
		return VS::Gui::Create(factory, context);
	}
} // namespace VS::Gui
