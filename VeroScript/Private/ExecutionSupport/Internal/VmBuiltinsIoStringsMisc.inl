// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			case EBuiltinId::ReadFile:
				return CallStandardLibraryBuiltin(Builtin, &Arguments[0], ArgumentCount);
			case EBuiltinId::WriteFile:
				return CallStandardLibraryBuiltin(Builtin, &Arguments[0], ArgumentCount);
			case EBuiltinId::AppendFile:
				return CallStandardLibraryBuiltin(Builtin, &Arguments[0], ArgumentCount);
			case EBuiltinId::DeleteFile:
				{
					if (Arguments.size() != 1)
					{
						ReportError("__delete_file expects exactly 1 argument");
						return false;
					}
					if (!Runtime::IsStringValue(Arguments.front()))
					{
						ReportError("__delete_file expects string path");
						return false;
					}
					if (std::get<std::string>(Arguments.front()).find('\0') != std::string::npos)
					{
						ReportError("__delete_file path contains NUL");
						return false;
					}
					{
						const std::filesystem::path FilePath =
						    PathUtil::FromUtf8(std::get<std::string>(Arguments.front()));
						std::error_code StatusError;
						const std::filesystem::file_status Status =
						    std::filesystem::symlink_status(FilePath, StatusError);
						if (StatusError && StatusError != std::errc::no_such_file_or_directory)
						{
							ReportError("cannot inspect file: " + std::get<std::string>(Arguments.front()));
							return false;
						}
						if (std::filesystem::is_directory(Status))
						{
							ReportError("delete_file cannot delete a directory");
							return false;
						}
						std::error_code RemoveError;
						const bool bRemoved = std::filesystem::remove(
						    FilePath,
						    RemoveError);
						if (RemoveError)
						{
							ReportError("cannot delete file: " + std::get<std::string>(Arguments.front()));
							return false;
						}
						Push(bRemoved);
					}
					return true;
				}
			case EBuiltinId::RemoveDir:
				{
					if (Arguments.size() != 1)
					{
						ReportErrorId("diag.name_expects_exactly_n_arguments", {},
						    {"__remove_dir", "1"});
						return false;
					}
					if (!Runtime::IsStringValue(Arguments.front()))
					{
						ReportErrorId("diag.expects_string_path", {}, {"__remove_dir"});
						return false;
					}
					if (std::get<std::string>(Arguments.front()).find('\0') != std::string::npos)
					{
						ReportError("__remove_dir path contains NUL");
						return false;
					}
					{
						const std::filesystem::path DirPath =
						    PathUtil::FromUtf8(std::get<std::string>(Arguments.front()));
						std::error_code StatusError;
						const std::filesystem::file_status Status =
						    std::filesystem::symlink_status(DirPath, StatusError);
						if (StatusError == std::errc::no_such_file_or_directory || StatusError == std::errc::not_a_directory || Status.type() == std::filesystem::file_type::not_found)
						{
							Push(false);
							return true;
						}
						if (StatusError)
						{
							ReportErrorId("diag.cannot_inspect_directory", {},
							    {std::get<std::string>(Arguments.front())});
							return false;
						}
						if (!std::filesystem::is_directory(Status))
						{
							ReportErrorId("diag.remove_dir_requires_directory");
							return false;
						}
						std::error_code RemoveError;
						const bool bRemoved = std::filesystem::remove(DirPath, RemoveError);
						if (RemoveError && RemoveError != std::errc::no_such_file_or_directory)
						{
							ReportErrorId("diag.cannot_remove_directory", {},
							    {std::get<std::string>(Arguments.front())});
							return false;
						}
						Push(bRemoved);
					}
					return true;
				}
			case EBuiltinId::Exists:
				{
					if (Arguments.size() != 1)
					{
						ReportError("__exists expects exactly 1 argument");
						return false;
					}
					if (!Runtime::IsStringValue(Arguments.front()))
					{
						ReportError("__exists expects string path");
						return false;
					}
					if (std::get<std::string>(Arguments.front()).find('\0') != std::string::npos)
					{
						ReportError("__exists path contains NUL");
						return false;
					}
					{
						std::error_code PathError;
						const bool bExists = std::filesystem::exists(
						    PathUtil::FromUtf8(std::get<std::string>(Arguments.front())),
						    PathError);
						if (PathError)
						{
							ReportError("cannot inspect path: " + std::get<std::string>(Arguments.front()));
							return false;
						}
						Push(bExists);
					}
					return true;
				}
			case EBuiltinId::IsFile:
				{
					// Both path predicates share validation and filesystem dispatch.
					[[fallthrough]];
				}
			case EBuiltinId::IsDirectory:
				{
					if (Arguments.size() != 1)
					{
						ReportErrorId("diag.name_expects_exactly_n_arguments", {},
						    {Builtin == EBuiltinId::IsFile ? "__is_file" : "__is_directory", "1"});
						return false;
					}
					if (!Runtime::IsStringValue(Arguments.front()))
					{
						ReportErrorId("diag.expects_string_path", {},
						    {Builtin == EBuiltinId::IsFile ? "__is_file" : "__is_directory"});
						return false;
					}
					if (std::get<std::string>(Arguments.front()).find('\0') != std::string::npos)
					{
						ReportError("filesystem predicate path contains NUL");
						return false;
					}
					{
						std::error_code StatusError;
						const std::filesystem::file_status Status = std::filesystem::status(
						    PathUtil::FromUtf8(std::get<std::string>(Arguments.front())),
						    StatusError);
						if (StatusError && StatusError != std::errc::no_such_file_or_directory && StatusError != std::errc::not_a_directory)
						{
							ReportErrorId("diag.cannot_inspect_path", {},
							    {std::get<std::string>(Arguments.front())});
							return false;
						}
						Push(!StatusError && (Builtin == EBuiltinId::IsFile ? std::filesystem::is_regular_file(Status) : std::filesystem::is_directory(Status)));
					}
					return true;
				}
			case EBuiltinId::ListDir:
				{
					if (Arguments.size() != 1)
					{
						ReportError("__list_dir expects exactly 1 argument");
						return false;
					}
					if (!Runtime::IsStringValue(Arguments.front()))
					{
						ReportError("__list_dir expects string path");
						return false;
					}
					if (std::get<std::string>(Arguments.front()).find('\0') != std::string::npos)
					{
						ReportError("__list_dir path contains NUL");
						return false;
					}
					{
						std::error_code DirError;
						const std::filesystem::path DirPath =
						    PathUtil::FromUtf8(std::get<std::string>(Arguments.front()));
						FDynamicArrayHandle Array = CreateDynamicArray("array<string>", {});
						if (!Array)
						{
							return false;
						}
						std::filesystem::directory_iterator Iterator(DirPath, DirError);
						const std::filesystem::directory_iterator End;
						while (!DirError && Iterator != End)
						{
							FValue Entry = PathUtil::ToUtf8(Iterator->path().filename());
							if (!Array->TryPushScalar(Entry))
							{
								Array->Elements.push_back(std::move(Entry));
							}
							Iterator.increment(DirError);
						}
						if (DirError)
						{
							ReportError("cannot list directory: " + std::get<std::string>(Arguments.front()));
							return false;
						}
						Push(std::move(Array));
					}
					return true;
				}
			case EBuiltinId::Substr:
				{
					if (Arguments.size() != 3)
					{
						ReportError("__substr expects exactly 3 arguments");
						return false;
					}
					if (!Runtime::IsStringValue(Arguments[0]) || !Runtime::IsIntegerValue(Arguments[1]) || !Runtime::IsIntegerValue(Arguments[2]))
					{
						ReportError("__substr expects (string, int64, int64)");
						return false;
					}
					{
						const std::string& Text = std::get<std::string>(Arguments[0]);
						std::size_t Start = 0;
						std::int64_t Count = 0;
						if (!Runtime::TryGetSizeValue(Arguments[1], Start) || !Runtime::TryGetInteger64(Arguments[2], Count) || Count < 0 || Start > Text.size())
						{
							ReportError("substr start/count out of range");
							return false;
						}
						const std::size_t MaxCount = Text.size() - static_cast<std::size_t>(Start);
						const std::uint64_t RequestedCount = static_cast<std::uint64_t>(Count);
						const std::size_t UseCount = RequestedCount < MaxCount
						    ? static_cast<std::size_t>(RequestedCount)
						    : MaxCount;
						const StandardLibrary::FServiceContext Context{StandardLibraryLimits, GetMemoryWork()};
						if (!ReportStandardLibraryResult(Context.CheckText(Text.size()))) return false;
						std::string Result;
						if (!ReportStandardLibraryResult(StandardLibrary::Repeat(std::string_view(Text).substr(Start, UseCount), 1, Result, Context))) return false;
						Push(std::move(Result));
					}
					return true;
				}
			case EBuiltinId::Find:
				{
					if (Arguments.size() != 2)
					{
						ReportError("__find expects exactly 2 arguments");
						return false;
					}
					if (!Runtime::IsStringValue(Arguments[0]) || !Runtime::IsStringValue(Arguments[1]))
					{
						ReportError("__find expects two string arguments");
						return false;
					}
					{
						const std::string& Haystack = std::get<std::string>(Arguments[0]);
						const std::string& Needle = std::get<std::string>(Arguments[1]);
						std::int64_t Position = -1;
						if (!ReportStandardLibraryResult(StandardLibrary::FirstFind(Haystack, Needle, Position,
						        {StandardLibraryLimits, GetMemoryWork()})))
						{
							return false;
						}
						Push(Position);
					}
					return true;
				}
			case EBuiltinId::CharCode:
				{
					if (Arguments.size() != 2)
					{
						ReportError("__char_code expects exactly 2 arguments");
						return false;
					}
					if (!Runtime::IsStringValue(Arguments[0]) || !Runtime::IsIntegerValue(Arguments[1]))
					{
						ReportError("__char_code expects (string, int64)");
						return false;
					}
					{
						const std::string& Text = std::get<std::string>(Arguments[0]);
						std::size_t Index = 0;
						if (!Runtime::TryGetSizeValue(Arguments[1], Index) || Index >= Text.size())
						{
							ReportError("char index out of range");
							return false;
						}
						Push(static_cast<std::int32_t>(
						    static_cast<unsigned char>(Text[static_cast<std::size_t>(Index)])));
					}
					return true;
				}
			case EBuiltinId::Split:
			case EBuiltinId::Join:
				return CallStandardLibraryBuiltin(Builtin, &Arguments[0], ArgumentCount);
			case EBuiltinId::ToLower:
			case EBuiltinId::ToUpper:
				{
					if (Arguments.size() != 1)
					{
						ReportError(
						    Builtin == EBuiltinId::ToLower
						        ? "__to_lower expects exactly 1 argument"
						        : "__to_upper expects exactly 1 argument");
						return false;
					}
					if (!Runtime::IsStringValue(Arguments.front()))
					{
						ReportError(
						    Builtin == EBuiltinId::ToLower
						        ? "__to_lower expects string argument"
						        : "__to_upper expects string argument");
						return false;
					}
					{
						const StandardLibrary::FServiceContext Context{StandardLibraryLimits, GetMemoryWork()};
						std::string Text;
						if (!ReportStandardLibraryResult(StandardLibrary::Repeat(std::get<std::string>(Arguments.front()), 1, Text, Context))) return false;
						std::size_t Index = 0;
						for (char& Ch : Text)
						{
							if (Index % 1024 == 0 && !ReportStandardLibraryResult(Context.Check(std::min<std::size_t>(1024, Text.size() - Index)))) return false;
							++Index;
							const unsigned char Byte = static_cast<unsigned char>(Ch);
							if (Builtin == EBuiltinId::ToLower && Byte >= 'A' && Byte <= 'Z')
							{
								Ch = static_cast<char>(Byte + ('a' - 'A'));
							}
							else if (Builtin == EBuiltinId::ToUpper && Byte >= 'a' && Byte <= 'z')
							{
								Ch = static_cast<char>(Byte - ('a' - 'A'));
							}
						}
						Push(std::move(Text));
					}
					return true;
				}
			case EBuiltinId::ReadLine:
				{
					std::optional<std::string> Line;
					if (!ReportStandardLibraryResult(StandardLibrary::ReadInput(InputStream, false, Line,
					        {StandardLibraryLimits, GetMemoryWork()})))
					{
						return false;
					}
					Push(Line ? std::move(*Line) : std::string{});
					return !bHasError;
				}
			case EBuiltinId::Exit:
				{
					if (ExecutionCleanup)
					{
						ReportErrorId("diag.execution_cleanup_failed");
						return false;
					}
					if (Arguments.size() != 1)
					{
						ReportError("exit expects exactly 1 argument");
						return false;
					}
					{
						const auto* const Signed = std::get_if<std::int32_t>(&Arguments.front());
						if (!Signed)
						{
							ReportError("exit expects int argument");
							return false;
						}
						bExitRequested = true;
						RequestedExitCode = *Signed;
						if (!DiscardExecutionAbove(0, 0, {}))
						{
							return false;
						}
					}
					return true;
				}
			case EBuiltinId::GetEnv:
				{
					if (Arguments.size() != 1)
					{
						ReportError("getenv expects exactly 1 argument");
						return false;
					}
					if (!Runtime::IsStringValue(Arguments.front()))
					{
						ReportError("getenv expects string argument");
						return false;
					}
					{
						const std::string& Name = std::get<std::string>(Arguments.front());
						if (Name.empty() || Name.find_first_of(std::string_view("=\0", 2)) != std::string::npos)
						{
							ReportError("getenv name must be non-empty");
							return false;
						}
						std::optional<std::string> Value;
						const StandardLibrary::FServiceContext Context{StandardLibraryLimits, GetMemoryWork()};
						if (!ReportStandardLibraryResult(Context.CheckText(Name.size()))) return false;
						if (!Environment::ReadUtf8(Name, Value)) return ReportStandardLibraryResult({StandardLibrary::EServiceStatus::IoError, 0});
						if (Value && !ReportStandardLibraryResult(Context.CheckText(Value->size()))) return false;
						Push(Value ? *Value : std::string{});
					}
					return true;
				}
			case EBuiltinId::MkDir:
				{
					if (Arguments.size() != 1)
					{
						ReportError("__mkdir expects exactly 1 argument");
						return false;
					}
					if (!Runtime::IsStringValue(Arguments.front()))
					{
						ReportError("__mkdir expects string path");
						return false;
					}
					if (std::get<std::string>(Arguments.front()).find('\0') != std::string::npos)
					{
						ReportError("__mkdir path contains NUL");
						return false;
					}
					{
						std::error_code DirError;
						std::filesystem::create_directories(
						    PathUtil::FromUtf8(std::get<std::string>(Arguments.front())),
						    DirError);
						if (DirError)
						{
							ReportError("cannot create directory: " + std::get<std::string>(Arguments.front()));
							return false;
						}
					}
					return true;
				}
			case EBuiltinId::Assert:
				{
					if (Arguments.size() < 1 || Arguments.size() > 2)
					{
						ReportErrorId(
						    "diag.name_expects_between_n_and_m_arguments",
						    {},
						    {"assert", "1", "2"});
						return false;
					}
					if (Arguments.size() == 2 && !Runtime::IsStringValue(Arguments[1]))
					{
						ReportErrorId("diag.assert_expects_string_message");
						return false;
					}
					if (!ExpectBool(Arguments.front(), {}))
					{
						return false;
					}
					if (!std::get<bool>(Arguments.front()))
					{
						if (Arguments.size() == 2 && !std::get<std::string>(Arguments[1]).empty())
						{
							ReportErrorId(
							    "diag.assertion_failed_with_message",
							    {},
							    {std::get<std::string>(Arguments[1])});
						}
						else
						{
							ReportErrorId("diag.assertion_failed");
						}
						return false;
					}
					return true;
				}
			case EBuiltinId::Sleep:
				{
					if (Arguments.size() != 1)
					{
						ReportError("sleep expects exactly 1 argument");
						return false;
					}
					{
						const auto* const Signed = std::get_if<std::int32_t>(&Arguments.front());
						if (!Signed)
						{
							ReportError("sleep expects int argument");
							return false;
						}
						if (*Signed < 0)
						{
							ReportError("sleep expects non-negative milliseconds");
							return false;
						}
						std::int32_t RemainingMilliseconds = *Signed;
						while (RemainingMilliseconds > 0)
						{
							const std::int32_t Slice = HasExecutionGovernance()
							    ? std::min<std::int32_t>(RemainingMilliseconds, 10)
							    : RemainingMilliseconds;
							std::this_thread::sleep_for(std::chrono::milliseconds(Slice));
							RemainingMilliseconds -= Slice;
							if (HasExecutionGovernance() && !CheckExecutionGovernance())
							{
								return false;
							}
						}
					}
					return true;
				}
			case EBuiltinId::Format:
			case EBuiltinId::FormatPrintf:
				{
					if (Arguments.size() != 2)
					{
						ReportError(
						    Builtin == EBuiltinId::FormatPrintf
						        ? "__format_printf expects exactly 2 arguments"
						        : "__format expects exactly 2 arguments");
						return false;
					}
					if (!Runtime::IsStringValue(Arguments[0]))
					{
						ReportError(
						    Builtin == EBuiltinId::FormatPrintf
						        ? "__format_printf expects (string, array<string>)"
						        : "__format expects (string, array<string>)");
						return false;
					}
					{
						const auto* DynamicArray = std::get_if<FDynamicArrayHandle>(&Arguments[1]);
						if (!DynamicArray || !*DynamicArray || (*DynamicArray)->TypeName != "array<string>" || (*DynamicArray)->ElementTypeName != "string")
						{
							ReportError(
							    Builtin == EBuiltinId::FormatPrintf
							        ? "__format_printf expects (string, array<string>)"
							        : "__format expects (string, array<string>)");
							return false;
						}
						const StandardLibrary::FServiceContext Context{StandardLibraryLimits, GetMemoryWork()};
						std::vector<std::string> Parts;
						Parts.reserve((*DynamicArray)->ElementCount());
						for (std::size_t Index = 0; Index < (*DynamicArray)->ElementCount(); ++Index)
						{
							if (!Context.Check(1)) return false;
							const std::string* const Part = (*DynamicArray)->BorrowString(Index);
							if (!Part)
							{
								ReportError(
								    Builtin == EBuiltinId::FormatPrintf
								        ? "__format_printf expects array<string> elements"
								        : "__format expects array<string> elements");
								return false;
							}
							std::string Copy;
							if (!ReportStandardLibraryResult(StandardLibrary::Repeat(*Part, 1, Copy, Context))) return false;
							Parts.push_back(std::move(Copy));
						}
						std::string Result;
						std::string FormatError;
						StandardLibrary::FServiceResult Failure;
						const bool bFormatted = Builtin == EBuiltinId::FormatPrintf
						    ? Runtime::TryPrintfFormatString(
						          std::get<std::string>(Arguments[0]),
						          Parts,
						          Result,
						          FormatError, &Context, &Failure)
						    : Runtime::TryFormatString(
						          std::get<std::string>(Arguments[0]),
						          Parts,
						          Result,
						          FormatError, &Context, &Failure);
						if (!bFormatted)
						{
							if (!Failure) return ReportStandardLibraryResult(Failure);
							if (FormatError.empty())
							{
								ReportErrorId("diag.format_failed");
							}
							else
							{
								ReportError(std::move(FormatError));
							}
							return false;
						}
						Push(std::move(Result));
					}
					return true;
				}
			case EBuiltinId::ReadToken:
			case EBuiltinId::ReadString:
				{
					auto Token = ReadNextToken();
					if (bHasError) return false;
					if (Token.empty())
					{
						ReportErrorId("diag.stdlib_eof");
						return false;
					}
					Push(std::move(Token));
					return !bHasError;
				}
			case EBuiltinId::ReadInt:
			case EBuiltinId::ReadDouble:
			case EBuiltinId::ReadBool:
				{
					const auto Token = ReadNextToken();
					if (bHasError) return false;
					if (Token.empty())
					{
						ReportErrorId(Builtin == EBuiltinId::ReadInt ? "diag.read_int_unexpected_eof"
						        : Builtin == EBuiltinId::ReadDouble  ? "diag.read_double_unexpected_eof"
						                                             : "diag.read_bool_unexpected_eof");
						return false;
					}
					FValue Value;
					const auto Type = Builtin == EBuiltinId::ReadInt ? "int" : Builtin == EBuiltinId::ReadDouble ? "double"
					                                                                                             : "bool";
					const auto Result = StandardLibrary::ParseScalar(Token, Type, 10, false, Value,
					    {StandardLibraryLimits, GetMemoryWork()});
					if (!ReportStandardLibraryResult(Result)) return false;
					Push(std::move(Value));
					return !bHasError;
				}
			case EBuiltinId::SetEnv:
				{
					if (Arguments.size() != 2)
					{
						ReportErrorId("diag.setenv_expects_exactly_2_arguments");
						return false;
					}
					if (!Runtime::IsStringValue(Arguments[0]) || !Runtime::IsStringValue(Arguments[1]))
					{
						ReportErrorId("diag.setenv_expects_string_string");
						return false;
					}
					{
						const std::string& Name = std::get<std::string>(Arguments[0]);
						const std::string& Value = std::get<std::string>(Arguments[1]);
						const StandardLibrary::FServiceContext Context{StandardLibraryLimits, GetMemoryWork()};
						if (!ReportStandardLibraryResult(Context.CheckText(Name.size())) || !ReportStandardLibraryResult(Context.CheckText(Value.size())))
						{
							return false;
						}
						if (Name.empty() || Name.find_first_of(std::string_view("=\0", 2)) != std::string::npos || Value.find('\0') != std::string::npos)
						{
							ReportErrorId("diag.setenv_name_must_be_non_empty_and_must_not_contain");
							return false;
						}
						if (!Environment::SetUtf8(Name, Value))
						{
							ReportErrorId("diag.setenv_failed", {}, {Name});
							return false;
						}
					}
					return true;
				}
			case EBuiltinId::Range:
				{
					if (Arguments.size() != 1)
					{
						ReportError("range expects exactly 1 argument");
						return false;
					}
					{
						std::int64_t Count = 0;
						if (!Runtime::IsIntegerValue(Arguments.front()) || !Runtime::TryGetInteger64(Arguments.front(), Count))
						{
							ReportError("range expects int64 argument");
							return false;
						}
						constexpr std::int32_t MaxRangeCount = 1000000;
						if (Count > MaxRangeCount)
						{
							ReportError("range count too large (max 1000000)");
							return false;
						}
						FDynamicArrayHandle Array = CreateDynamicArray("array<int>", {});
						if (!Array)
						{
							return false;
						}
						if (Count > 0)
						{
							auto* const Values = std::get_if<std::vector<std::int32_t>>(
							    &Array->ScalarElements);
							if (!Values)
							{
								ReportError("invalid scalar range storage");
								return false;
							}
							Values->reserve(static_cast<std::size_t>(Count));
							for (std::int32_t Index = 0; Index < Count; ++Index)
							{
								Values->push_back(Index);
							}
						}
						Push(std::move(Array));
					}
					return true;
				}
			case EBuiltinId::Cwd:
				{
					{
						std::error_code PathError;
						const std::filesystem::path Current = std::filesystem::current_path(PathError);
						if (PathError)
						{
							ReportError("cannot get current directory");
							return false;
						}
						Push(PathUtil::ToUtf8(Current));
					}
					return true;
				}
			case EBuiltinId::ChDir:
				{
					if (Arguments.size() != 1)
					{
						ReportError("__chdir expects exactly 1 argument");
						return false;
					}
					if (!Runtime::IsStringValue(Arguments.front()))
					{
						ReportError("__chdir expects string path");
						return false;
					}
					if (std::get<std::string>(Arguments.front()).find('\0') != std::string::npos)
					{
						ReportError("__chdir path contains NUL");
						return false;
					}
					{
						std::error_code PathError;
						std::filesystem::current_path(
						    PathUtil::FromUtf8(std::get<std::string>(Arguments.front())),
						    PathError);
						if (PathError)
						{
							ReportError("cannot change directory: " + std::get<std::string>(Arguments.front()));
							return false;
						}
					}
					return true;
				}
			case EBuiltinId::Now:
				{
					{
						using clock = std::chrono::system_clock;
						const auto Duration = clock::now().time_since_epoch();
						const double Seconds = std::chrono::duration<double>(Duration).count();
						Push(Seconds);
					}
					return true;
				}
			case EBuiltinId::SteadyNow:
				{
					{
						using clock = std::chrono::steady_clock;
						const auto Duration = clock::now().time_since_epoch();
						Push(std::chrono::duration<double>(Duration).count());
					}
					return true;
				}
