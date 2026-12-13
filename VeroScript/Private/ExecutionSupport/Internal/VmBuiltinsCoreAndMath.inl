// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

			case EBuiltinId::Print:
				{
					if (Arguments.size() != 1)
					{
						ReportError("print expects exactly 1 argument");
						return false;
					}
					if (!Runtime::WriteValueLine(OutputStream, Arguments.front()))
					{
						ReportError("print failed to write output");
						return false;
					}
					return true;
				}
			case EBuiltinId::Eprint:
				{
					if (Arguments.size() != 1)
					{
						ReportError("eprint expects exactly 1 argument");
						return false;
					}
					if (!Runtime::WriteValueLine(ErrorStream, Arguments.front()))
					{
						ReportError("eprint failed to write output");
						return false;
					}
					return true;
				}
			case EBuiltinId::ConsoleWrite:
				{
					if (Arguments.size() != 1)
					{
						ReportError("std::console::write expects exactly 1 argument");
						return false;
					}
					auto* ConsoleHost = dynamic_cast<Console::IHost*>(OutputStream.rdbuf());
					const bool bWritten = ConsoleHost && ConsoleHost->HasConsoleTextOutput()
					    ? (OutputStream.flush(), static_cast<bool>(OutputStream) && ConsoleHost->WriteConsoleText(Runtime::ValueToString(Arguments.front())))
					    : Runtime::WriteValue(OutputStream, Arguments.front());
					if (!bWritten)
					{
						ReportError("std::console::write failed to write output");
						return false;
					}
					return true;
				}
			case EBuiltinId::ConsoleError:
				{
					if (Arguments.size() != 1)
					{
						ReportError("std::console::error expects exactly 1 argument");
						return false;
					}
					if (!Runtime::WriteValue(ErrorStream, Arguments.front()))
					{
						ReportError("std::console::error failed to write output");
						return false;
					}
					return true;
				}
			case EBuiltinId::ConsoleFlush:
				{
					if (Arguments.size() != 0)
					{
						ReportError("std::console::flush expects no arguments");
						return false;
					}
					OutputStream.flush();
					auto* ConsoleHost = dynamic_cast<Console::IHost*>(OutputStream.rdbuf());
					if (!OutputStream || (ConsoleHost && !ConsoleHost->FlushConsoleText()))
					{
						ReportError("std::console::flush failed to flush output");
						return false;
					}
					return true;
				}
			case EBuiltinId::ConsoleClear:
				{
					if (Arguments.size() != 0)
					{
						ReportError("std::console::clear expects no arguments");
						return false;
					}
					Push(Runtime::ClearInteractiveOutput(OutputStream));
					return true;
				}
			case EBuiltinId::ConsoleIsInteractive:
				{
					if (Arguments.size() != 0)
					{
						ReportError("std::console::is_interactive expects no arguments");
						return false;
					}
					Push(
					    Runtime::IsInteractiveInput(InputStream) && Runtime::IsInteractiveOutput(OutputStream));
					return true;
				}
			case EBuiltinId::ConsoleSupportsColor:
			case EBuiltinId::ConsoleSupportsCursor:
			case EBuiltinId::ConsoleSupportsClear:
			case EBuiltinId::ConsoleIsOutputTerminal:
			case EBuiltinId::ConsoleSetColor:
			case EBuiltinId::ConsoleResetStyle:
			case EBuiltinId::ConsoleClearLine:
			case EBuiltinId::ConsoleMoveCursor:
			case EBuiltinId::ConsoleSetCursorVisible:
			case EBuiltinId::ConsoleWidth:
			case EBuiltinId::ConsoleHeight:
				{
					const auto* Descriptor = Builtins::LookupById(Builtin);
					if (!Descriptor || !Descriptor->AcceptsArgCount(static_cast<std::uint8_t>(Arguments.size())))
					{
						ReportError("std::console: invalid argument count");
						return false;
					}
					try
					{
						using Console::EOperation;
						if (Builtin == EBuiltinId::ConsoleSetColor || Builtin == EBuiltinId::ConsoleClearLine)
						{
							for (std::size_t Index = 0; Index < Arguments.size(); ++Index)
							{
								if (!std::holds_alternative<std::string>(Arguments[Index]))
								{
									ReportError("std::console: expected string argument");
									return false;
								}
							}

							const int First = Builtin == EBuiltinId::ConsoleSetColor
							    ? Console::ColorIndex(std::get<std::string>(Arguments[0]))
							    : Console::LineMode(std::get<std::string>(Arguments[0]));
							const int Second = Builtin == EBuiltinId::ConsoleSetColor
							    ? Console::ColorIndex(std::get<std::string>(Arguments[1]))
							    : 0;
							Push(Console::Execute(OutputStream, Builtin == EBuiltinId::ConsoleSetColor ? EOperation::SetColor : EOperation::ClearLine, First, Second));
							return true;
						}
						if (Builtin == EBuiltinId::ConsoleSetCursorVisible)
						{
							if (!std::holds_alternative<bool>(Arguments[0]))
							{
								ReportError("std::console::set_cursor_visible expects bool");
								return false;
							}
							Push(Console::Execute(OutputStream, EOperation::SetCursorVisible,
							    std::get<bool>(Arguments[0]) ? 1 : 0));
							return true;
						}
						if (Builtin == EBuiltinId::ConsoleMoveCursor)
						{
							std::int64_t Column = 0, Row = 0;
							if (!Runtime::TryGetInteger64(Arguments[0], Column) ||
							    !Runtime::TryGetInteger64(Arguments[1], Row) || Column < 0 || Row < 0 ||
							    Column > 32766 || Row > 32766)
							{
								ReportError("std::console::move_cursor expects integer coordinates in 0..32766");
								return false;
							}
							Push(Console::Execute(OutputStream, EOperation::MoveCursor,
							    static_cast<std::int32_t>(Column), static_cast<std::int32_t>(Row)));
							return true;
						}
						if (Builtin == EBuiltinId::ConsoleResetStyle)
						{
							Push(Console::Execute(OutputStream, EOperation::ResetStyle));
							return true;
						}
						const Console::FInfo Info = Console::Query(OutputStream);
						switch (Builtin)
						{
						case EBuiltinId::ConsoleWidth:
							{
								Push(Info.Width);
								break;
							}
						case EBuiltinId::ConsoleHeight:
							{
								Push(Info.Height);
								break;
							}
						case EBuiltinId::ConsoleSupportsColor:
							{
								Push(Info.bColor);
								break;
							}
						case EBuiltinId::ConsoleSupportsCursor:
							{
								Push(Info.bCursor);
								break;
							}
						case EBuiltinId::ConsoleSupportsClear:
							{
								Push(Info.bClear);
								break;
							}
						default:
							{
								Push(Info.bOutputTerminal);
								break;
							}
						}
						return true;
					}
					catch (const std::exception& Error)
					{
						ReportError(Error.what());
						return false;
					}
				}
			case EBuiltinId::ToString:
				{
					if (Arguments.size() != 1)
					{
						ReportError("to_string expects exactly 1 argument");
						return false;
					}
					Push(Runtime::ValueToString(Arguments.front()));
					return true;
				}
			case EBuiltinId::ArrayPrepareSort:
			case EBuiltinId::Len:
				{
					if (Arguments.size() != 1)
					{
						ReportError("len expects exactly 1 argument");
						return false;
					}
					const auto PushLength = [this](const std::uint64_t Length) -> bool
					{
						if (Length > static_cast<std::uint64_t>(
						                 std::numeric_limits<std::int64_t>::max()))
						{
							ReportError("len result exceeds int64 range");
							return false;
						}
						Push(static_cast<std::int64_t>(Length));
						return true;
					};
					if (const auto* StringValue = std::get_if<std::string>(&Arguments.front()))
					{
						return PushLength(StringValue->size());
					}
					if (const auto* WStringValue = std::get_if<std::u16string>(&Arguments.front()))
					{
						return PushLength(WStringValue->size());
					}
					if (const auto* NativeArray = std::get_if<FNativeArray>(&Arguments.front()))
					{
						return PushLength(NativeArray->Length());
					}
					if (const auto* DynamicArray = std::get_if<FDynamicArrayHandle>(&Arguments.front()))
					{
						if (!*DynamicArray)
						{
							ReportError("len expects non-null dynamic array");
							return false;
						}
						return PushLength((*DynamicArray)->HasScalarElements()
						        ? (*DynamicArray)->ScalarSize()
						        : (*DynamicArray)->Elements.size());
					}
					if (const auto* MapHandle = std::get_if<FMapHandle>(&Arguments.front()))
					{
						if (!*MapHandle)
						{
							ReportError("len expects non-null map");
							return false;
						}
						if ((*MapHandle)->StructEntries && (*MapHandle)->StructEntries->ActiveKeyProtocolDepth > 0)
						{
							ReportError("reentrant len() on struct-keyed map during key hash/equality evaluation");
							return false;
						}
						if ((*MapHandle)->StructEntries)
						{
							if (Runtime::IsMultiSetTypeName((*MapHandle)->TypeName))
							{
								constexpr std::uint64_t MaxLength = static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)());
								std::uint64_t Total = 0;
								for (const auto& Bucket : (*MapHandle)->StructEntries->Buckets)
								{
									for (const auto& Entry : Bucket.second)
									{
										if (Entry && Entry->ValueCell)
										{
											if (const auto* Values = std::get_if<FDynamicArrayHandle>(&Entry->ValueCell->Value); Values && *Values)
											{
												const std::size_t Count = (*Values)->ElementCount();
												if (Count > MaxLength - Total) return PushLength(MaxLength + 1);
												Total += Count;
											}
										}
									}
								}
								return PushLength(Total);
							}
							return PushLength((*MapHandle)->StructEntries->size());
						}
						if (Runtime::IsMultiSetTypeName((*MapHandle)->TypeName))
						{
							const auto TotalOccurrences = [&](const auto& Entries)
							{
								constexpr std::uint64_t MaxLength = static_cast<std::uint64_t>(
								    (std::numeric_limits<std::int64_t>::max)());
								std::uint64_t Total = 0;
								for (const auto& Entry : Entries)
								{
									if (const auto* Values =
									        std::get_if<FDynamicArrayHandle>(&Entry.second);
									    Values && *Values)
									{
										const std::size_t Count = (*Values)->HasScalarElements()
										    ? (*Values)->ScalarSize()
										    : (*Values)->Elements.size();
										// Accumulate in uint64 even when native size_t is only 32 bits.
										if (Count > MaxLength - Total)
										{
											return MaxLength + 1;
										}
										Total += Count;
									}
								}
								return Total;
							};
							const std::uint64_t Total = (*MapHandle)->KeyTypeName == "string"
							    ? TotalOccurrences((*MapHandle)->StrEntries)
							    : (*MapHandle)->KeyTypeName == "wstring"
							    ? TotalOccurrences((*MapHandle)->WStrEntries)
							    : (*MapHandle)->KeyTypeName == "int64"
							    ? TotalOccurrences((*MapHandle)->Int64Entries)
							    : (*MapHandle)->KeyTypeName == "uint64"
							    ? TotalOccurrences((*MapHandle)->UInt64Entries)
							    : (*MapHandle)->KeyTypeName == "unsigned int"
							    ? TotalOccurrences((*MapHandle)->UIntEntries)
							    : (!(*MapHandle)->EnumEntries.empty() || VmDetail::IsScopedEnumType(ActiveModule, (*MapHandle)->KeyTypeName))
							    ? TotalOccurrences((*MapHandle)->EnumEntries)
							    : VmDetail::IsSigned32KeyStorageType((*MapHandle)->KeyTypeName)
							    ? TotalOccurrences((*MapHandle)->IntEntries)
							    : (*MapHandle)->ObjectEntries
							    ? TotalOccurrences(*(*MapHandle)->ObjectEntries)
							    : TotalOccurrences((*MapHandle)->HostEntries);
							return PushLength(Total);
						}
						std::size_t Size = 0;
						if ((*MapHandle)->KeyTypeName == "string")
						{
							Size = (*MapHandle)->StrEntries.size();
						}
						else if ((*MapHandle)->KeyTypeName == "wstring")
						{
							Size = (*MapHandle)->WStrEntries.size();
						}
						else if ((*MapHandle)->KeyTypeName == "int64")
						{
							Size = (*MapHandle)->Int64Entries.size();
						}
						else if ((*MapHandle)->KeyTypeName == "uint64")
						{
							Size = (*MapHandle)->UInt64Entries.size();
						}
						else if ((*MapHandle)->KeyTypeName == "unsigned int")
						{
							Size = (*MapHandle)->UIntEntries.size();
						}
						else if (!(*MapHandle)->EnumEntries.empty() || VmDetail::IsScopedEnumType(ActiveModule, (*MapHandle)->KeyTypeName))
						{
							Size = (*MapHandle)->EnumEntries.size();
						}
						else if (!VmDetail::IsSigned32KeyStorageType((*MapHandle)->KeyTypeName))
						{
							Size = (*MapHandle)->HostEntries.size() + (*MapHandle)->ObjectEntries.size();
						}
						else
						{
							Size = (*MapHandle)->IntEntries.size();
						}
						return PushLength(Size);
					}
					if (const auto* SetHandle = std::get_if<FSetHandle>(&Arguments.front()))
					{
						if (!*SetHandle)
						{
							ReportError("len expects non-null set");
							return false;
						}
						if ((*SetHandle)->StructElements && (*SetHandle)->StructElements->ActiveKeyProtocolDepth > 0)
						{
							ReportError("reentrant len() on struct-keyed set during key hash/equality evaluation");
							return false;
						}
						if ((*SetHandle)->StructElements)
						{
							return PushLength((*SetHandle)->StructElements->size());
						}
						if ((*SetHandle)->ScalarElements.index() != 0)
						{
							const std::size_t Size = std::visit(
							    [](const auto& Elements) -> std::size_t
							{
								using TElements = std::decay_t<decltype(Elements)>;
								if constexpr (std::is_same_v<TElements, std::monostate>)
								{
									return 0;
								}
								else
								{
									return Elements.size();
								}
							},
							    (*SetHandle)->ScalarElements);
							return PushLength(Size);
						}
						const std::size_t Size =
						    (!(*SetHandle)->EnumElements.empty() || VmDetail::IsScopedEnumType(ActiveModule, (*SetHandle)->ElementTypeName))
						    ? (*SetHandle)->EnumElements.size()
						    : ((*SetHandle)->ElementTypeName == "string"
						              ? (*SetHandle)->StrElements.size()
						              : ((*SetHandle)->ElementTypeName == "wstring"
						                        ? (*SetHandle)->WStrElements.size()
						                        : ((*SetHandle)->ElementTypeName == "int64"
						                                  ? (*SetHandle)->Int64Elements.size()
						                                  : ((*SetHandle)->ElementTypeName == "uint64"
						                                            ? (*SetHandle)->UInt64Elements.size()
						                                            : ((*SetHandle)->ElementTypeName == "unsigned int"
						                                                      ? (*SetHandle)->UIntElements.size()
						                                                      : (VmDetail::IsSigned32KeyStorageType((*SetHandle)->ElementTypeName)
						                                                                ? (*SetHandle)->IntElements.size()
										                                                                : (*SetHandle)->HostElements.size() + (*SetHandle)->ObjectElements.size()))))));
						return PushLength(Size);
					}
					if (const auto* QueueHandle = std::get_if<FQueueHandle>(&Arguments.front()))
					{
						if (!*QueueHandle)
						{
							ReportError("len expects non-null queue");
							return false;
						}
						return PushLength((*QueueHandle)->Elements.size());
					}
					if (const auto* StackHandle = std::get_if<FStackHandle>(&Arguments.front()))
					{
						if (!*StackHandle)
						{
							ReportError("len expects non-null stack");
							return false;
						}
						return PushLength((*StackHandle)->Elements.size());
					}
					if (const auto* OrderedMapHandle = std::get_if<FOrderedMapHandle>(&Arguments.front()))
					{
						if (!*OrderedMapHandle)
						{
							ReportError("len expects non-null ordered_map");
							return false;
						}
						if ((*OrderedMapHandle)->StructEntries && (*OrderedMapHandle)->StructEntries->ActiveKeyProtocolDepth > 0)
						{
							ReportError("reentrant len() on struct-keyed ordered_map during key hash/equality evaluation");
							return false;
						}
						if ((*OrderedMapHandle)->StructEntries)
						{
							if (Runtime::IsOrderedMultiSetTypeName((*OrderedMapHandle)->TypeName))
							{
								constexpr std::uint64_t MaxLength = static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)());
								std::uint64_t Total = 0;
								for (const auto& Entry : (*OrderedMapHandle)->StructEntries->Order)
								{
									if (Entry && Entry->ValueCell)
									{
										if (const auto* Values = std::get_if<FDynamicArrayHandle>(&Entry->ValueCell->Value); Values && *Values)
										{
											const std::size_t Count = (*Values)->ElementCount();
											if (Count > MaxLength - Total) return PushLength(MaxLength + 1);
											Total += Count;
										}
									}
								}
								return PushLength(Total);
							}
							return PushLength((*OrderedMapHandle)->StructEntries->size());
						}
						if (Runtime::IsOrderedMultiSetTypeName((*OrderedMapHandle)->TypeName))
						{
							const auto TotalOccurrences = [&](const auto& Entries)
							{
								constexpr std::uint64_t MaxLength = static_cast<std::uint64_t>(
								    (std::numeric_limits<std::int64_t>::max)());
								std::uint64_t Total = 0;
								for (const auto& Entry : Entries)
								{
									if (const auto* Values =
									        std::get_if<FDynamicArrayHandle>(&Entry.second);
									    Values && *Values)
									{
										const std::size_t Count = (*Values)->HasScalarElements()
										    ? (*Values)->ScalarSize()
										    : (*Values)->Elements.size();
										if (Count > MaxLength - Total)
										{
											return MaxLength + 1;
										}
										Total += Count;
									}
								}
								return Total;
							};
							const std::uint64_t Total =
							    (*OrderedMapHandle)->KeyTypeName == "string"
							    ? TotalOccurrences((*OrderedMapHandle)->StrEntries)
							    : (*OrderedMapHandle)->KeyTypeName == "wstring"
							    ? TotalOccurrences((*OrderedMapHandle)->WStrEntries)
							    : (*OrderedMapHandle)->KeyTypeName == "int64"
							    ? TotalOccurrences((*OrderedMapHandle)->Int64Entries)
							    : (*OrderedMapHandle)->KeyTypeName == "uint64"
							    ? TotalOccurrences((*OrderedMapHandle)->UInt64Entries)
							    : (*OrderedMapHandle)->KeyTypeName == "unsigned int"
							    ? TotalOccurrences((*OrderedMapHandle)->UIntEntries)
							    : (!(*OrderedMapHandle)->EnumEntries.empty() || VmDetail::IsScopedEnumType(ActiveModule, (*OrderedMapHandle)->KeyTypeName))
							    ? TotalOccurrences((*OrderedMapHandle)->EnumEntries)
							    : VmDetail::IsSigned32KeyStorageType((*OrderedMapHandle)->KeyTypeName)
							    ? TotalOccurrences((*OrderedMapHandle)->IntEntries)
							    : (*OrderedMapHandle)->ObjectEntries
							    ? TotalOccurrences(*(*OrderedMapHandle)->ObjectEntries)
							    : TotalOccurrences(
							          (*OrderedMapHandle)->HostEntries);
							return PushLength(Total);
						}
						const std::size_t Size =
						    (!(*OrderedMapHandle)->EnumEntries.empty() || VmDetail::IsScopedEnumType(ActiveModule, (*OrderedMapHandle)->KeyTypeName))
						    ? (*OrderedMapHandle)->EnumEntries.size()
						    : ((*OrderedMapHandle)->KeyTypeName == "string"
						              ? (*OrderedMapHandle)->StrEntries.size()
						              : ((*OrderedMapHandle)->KeyTypeName == "wstring"
						                        ? (*OrderedMapHandle)->WStrEntries.size()
						                        : ((*OrderedMapHandle)->KeyTypeName == "int64"
						                                  ? (*OrderedMapHandle)->Int64Entries.size()
						                                  : ((*OrderedMapHandle)->KeyTypeName == "uint64"
						                                            ? (*OrderedMapHandle)->UInt64Entries.size()
						                                            : ((*OrderedMapHandle)->KeyTypeName == "unsigned int"
						                                                      ? (*OrderedMapHandle)->UIntEntries.size()
						                                                      : (VmDetail::IsSigned32KeyStorageType((*OrderedMapHandle)->KeyTypeName)
						                                                                ? (*OrderedMapHandle)->IntEntries.size()
										                                                                : (*OrderedMapHandle)->HostEntries.size() + (*OrderedMapHandle)->ObjectEntries.size()))))));
						return PushLength(Size);
					}
					if (const auto* DequeHandle = std::get_if<FDequeHandle>(&Arguments.front()))
					{
						if (!*DequeHandle)
						{
							ReportError("len expects non-null deque");
							return false;
						}
						return PushLength((*DequeHandle)->Elements.size());
					}
					ReportError("len expects string, wstring, array, or container");
					return false;
				}
			case EBuiltinId::StdHash:
				{
					if (Arguments.size() != 2)
					{
						ReportError("std::hash expects key and key type");
						return false;
					}
					const auto* KeyType = std::get_if<std::string>(&Arguments[1]);
					if (!KeyType)
					{
						ReportError("std::hash requires key type string");
						return false;
					}
					std::uint64_t Hash = 0;
					if (!ExecuteStdHash(Arguments[0], *KeyType, Hash, {}))
					{
						return false;
					}
					Push(Hash);
					return true;
				}
			case EBuiltinId::StdKeyEqual:
				{
					if (Arguments.size() != 3)
					{
						ReportError("std::key_equal expects two keys and key type");
						return false;
					}
					const auto* KeyType = std::get_if<std::string>(&Arguments[2]);
					if (!KeyType)
					{
						ReportError("std::key_equal requires key type string");
						return false;
					}
					bool bEqual = false;
					if (!ExecuteStdKeyEqual(Arguments[0], Arguments[1], *KeyType, bEqual, {}))
					{
						return false;
					}
					Push(bEqual);
					return true;
				}
			case EBuiltinId::ToInt:
				{
					if (Arguments.size() != 1)
					{
						ReportError("to_int expects exactly 1 argument");
						return false;
					}
					{
						FValue Converted = Arguments.front();
						std::string ConversionError;
						if (!Runtime::CoerceValueToPrimitiveTypeName(
						        "int", Converted, ConversionError))
						{
							ReportError(Runtime::IsNumericValue(Arguments.front()) || std::holds_alternative<bool>(Arguments.front())
							        ? "to_int overflow"
							        : "to_int expects numeric or bool argument");
							return false;
						}
						Push(std::move(Converted));
						return true;
					}
				}
			case EBuiltinId::ToDouble:
				{
					if (Arguments.size() != 1)
					{
						ReportError("to_double expects exactly 1 argument");
						return false;
					}
					if (Runtime::IsNumericValue(Arguments.front()))
					{
						Push(Runtime::ToDouble(Arguments.front()));
						return true;
					}
					if (const auto* BoolValue = std::get_if<bool>(&Arguments.front()))
					{
						Push(*BoolValue ? 1.0 : 0.0);
						return true;
					}
					ReportError("to_double expects numeric or bool argument");
					return false;
				}
			case EBuiltinId::ToFloat:
				{
					if (Arguments.size() != 1)
					{
						ReportError("to_float expects exactly 1 argument");
						return false;
					}
					if (const auto* BoolValue = std::get_if<bool>(&Arguments.front()))
					{
						Push(*BoolValue ? 1.0f : 0.0f);
						return true;
					}
					if (Runtime::IsNumericValue(Arguments.front()))
					{
						Push(Runtime::ToFloat(Arguments.front()));
						return true;
					}
					ReportError("to_float expects numeric or bool argument");
					return false;
				}
			case EBuiltinId::ToUnsigned:
				{
					if (Arguments.size() != 1)
					{
						ReportError("to_unsigned expects exactly 1 argument");
						return false;
					}
					if (const auto* UIntValue = std::get_if<std::uint32_t>(&Arguments.front()))
					{
						Push(*UIntValue);
						return true;
					}
					if (const auto* IntValue = std::get_if<std::int32_t>(&Arguments.front()))
					{
						if (*IntValue < 0)
						{
							ReportError("to_unsigned overflow");
							return false;
						}
						Push(static_cast<std::uint32_t>(*IntValue));
						return true;
					}
					if (const auto* UInt64Value = std::get_if<std::uint64_t>(&Arguments.front()))
					{
						if (*UInt64Value > std::numeric_limits<std::uint32_t>::max())
						{
							ReportError("to_unsigned overflow");
							return false;
						}
						Push(static_cast<std::uint32_t>(*UInt64Value));
						return true;
					}
					if (const auto* Int64Value = std::get_if<std::int64_t>(&Arguments.front()))
					{
						if (*Int64Value < 0 || static_cast<std::uint64_t>(*Int64Value) > std::numeric_limits<std::uint32_t>::max())
						{
							ReportError("to_unsigned overflow");
							return false;
						}
						Push(static_cast<std::uint32_t>(*Int64Value));
						return true;
					}
					if (const auto* DoubleValue = std::get_if<double>(&Arguments.front()))
					{
						if (!std::isfinite(*DoubleValue) || *DoubleValue < 0.0 || *DoubleValue >= 4294967296.0)
						{
							ReportError("to_unsigned overflow");
							return false;
						}
						Push(static_cast<std::uint32_t>(*DoubleValue));
						return true;
					}
					if (const auto* Value = std::get_if<std::uint8_t>(&Arguments.front()))
					{
						Push(static_cast<std::uint32_t>(*Value));
						return true;
					}
					if (const auto* Value = std::get_if<std::uint16_t>(&Arguments.front()))
					{
						Push(static_cast<std::uint32_t>(*Value));
						return true;
					}
					if (const auto* Value = std::get_if<std::int8_t>(&Arguments.front()))
					{
						if (*Value < 0)
						{
							ReportError("to_unsigned overflow");
							return false;
						}
						Push(static_cast<std::uint32_t>(*Value));
						return true;
					}
					if (const auto* Value = std::get_if<std::int16_t>(&Arguments.front()))
					{
						if (*Value < 0)
						{
							ReportError("to_unsigned overflow");
							return false;
						}
						Push(static_cast<std::uint32_t>(*Value));
						return true;
					}
					if (const auto* FloatValue = std::get_if<float>(&Arguments.front()))
					{
						if (!std::isfinite(*FloatValue) || *FloatValue < 0.0f || *FloatValue >= 4294967296.0f)
						{
							ReportError("to_unsigned overflow");
							return false;
						}
						Push(static_cast<std::uint32_t>(*FloatValue));
						return true;
					}
					if (const auto* BoolValue = std::get_if<bool>(&Arguments.front()))
					{
						Push(*BoolValue ? std::uint32_t{1} : std::uint32_t{0});
						return true;
					}
					ReportError("to_unsigned expects numeric or bool argument");
					return false;
				}
			case EBuiltinId::ToInt64:
				{
					if (Arguments.size() != 1)
					{
						ReportError("to_int64 expects exactly 1 argument");
						return false;
					}
					if (const auto* Value = std::get_if<std::int8_t>(&Arguments.front()))
					{
						Push(static_cast<std::int64_t>(*Value));
						return true;
					}
					if (const auto* Value = std::get_if<std::uint8_t>(&Arguments.front()))
					{
						Push(static_cast<std::int64_t>(*Value));
						return true;
					}
					if (const auto* Value = std::get_if<std::int16_t>(&Arguments.front()))
					{
						Push(static_cast<std::int64_t>(*Value));
						return true;
					}
					if (const auto* Value = std::get_if<std::uint16_t>(&Arguments.front()))
					{
						Push(static_cast<std::int64_t>(*Value));
						return true;
					}
					if (const auto* Value = std::get_if<std::int64_t>(&Arguments.front()))
					{
						Push(*Value);
						return true;
					}
					if (const auto* Value = std::get_if<std::int32_t>(&Arguments.front()))
					{
						Push(static_cast<std::int64_t>(*Value));
						return true;
					}
					if (const auto* Value = std::get_if<std::uint32_t>(&Arguments.front()))
					{
						Push(static_cast<std::int64_t>(*Value));
						return true;
					}
					if (const auto* Value = std::get_if<std::uint64_t>(&Arguments.front()))
					{
						if (*Value > static_cast<std::uint64_t>(
						                 std::numeric_limits<std::int64_t>::max()))
						{
							ReportError("to_int64 overflow");
							return false;
						}
						Push(static_cast<std::int64_t>(*Value));
						return true;
					}
					if (const auto* Value = std::get_if<double>(&Arguments.front()))
					{
						if (!std::isfinite(*Value) || *Value < static_cast<double>(std::numeric_limits<std::int64_t>::min()) || *Value >= 9223372036854775808.0)
						{
							ReportError("to_int64 overflow");
							return false;
						}
						Push(static_cast<std::int64_t>(*Value));
						return true;
					}
					if (const auto* Value = std::get_if<float>(&Arguments.front()))
					{
						const double Wide = static_cast<double>(*Value);
						if (!std::isfinite(*Value) || Wide < static_cast<double>(std::numeric_limits<std::int64_t>::min()) || Wide >= 9223372036854775808.0)
						{
							ReportError("to_int64 overflow");
							return false;
						}
						Push(static_cast<std::int64_t>(Wide));
						return true;
					}
					if (const auto* Value = std::get_if<bool>(&Arguments.front()))
					{
						Push(*Value ? std::int64_t{1} : std::int64_t{0});
						return true;
					}
					ReportError("to_int64 expects numeric or bool argument");
					return false;
				}
			case EBuiltinId::ToUInt64:
				{
					if (Arguments.size() != 1)
					{
						ReportError("to_uint64 expects exactly 1 argument");
						return false;
					}
					if (const auto* Value = std::get_if<std::uint8_t>(&Arguments.front()))
					{
						Push(static_cast<std::uint64_t>(*Value));
						return true;
					}
					if (const auto* Value = std::get_if<std::uint16_t>(&Arguments.front()))
					{
						Push(static_cast<std::uint64_t>(*Value));
						return true;
					}
					if (const auto* Value = std::get_if<std::int8_t>(&Arguments.front()))
					{
						if (*Value < 0)
						{
							ReportError("to_uint64 overflow");
							return false;
						}
						Push(static_cast<std::uint64_t>(*Value));
						return true;
					}
					if (const auto* Value = std::get_if<std::int16_t>(&Arguments.front()))
					{
						if (*Value < 0)
						{
							ReportError("to_uint64 overflow");
							return false;
						}
						Push(static_cast<std::uint64_t>(*Value));
						return true;
					}
					if (const auto* Value = std::get_if<std::uint64_t>(&Arguments.front()))
					{
						Push(*Value);
						return true;
					}
					if (const auto* Value = std::get_if<std::uint32_t>(&Arguments.front()))
					{
						Push(static_cast<std::uint64_t>(*Value));
						return true;
					}
					if (const auto* Value = std::get_if<std::int32_t>(&Arguments.front()))
					{
						if (*Value < 0)
						{
							ReportError("to_uint64 overflow");
							return false;
						}
						Push(static_cast<std::uint64_t>(*Value));
						return true;
					}
					if (const auto* Value = std::get_if<std::int64_t>(&Arguments.front()))
					{
						if (*Value < 0)
						{
							ReportError("to_uint64 overflow");
							return false;
						}
						Push(static_cast<std::uint64_t>(*Value));
						return true;
					}
					if (const auto* Value = std::get_if<double>(&Arguments.front()))
					{
						if (!std::isfinite(*Value) || *Value < 0.0 || *Value >= 18446744073709551616.0)
						{
							ReportError("to_uint64 overflow");
							return false;
						}
						Push(static_cast<std::uint64_t>(*Value));
						return true;
					}
					if (const auto* Value = std::get_if<float>(&Arguments.front()))
					{
						const double Wide = static_cast<double>(*Value);
						if (!std::isfinite(*Value) || Wide < 0.0 || Wide >= 18446744073709551616.0)
						{
							ReportError("to_uint64 overflow");
							return false;
						}
						Push(static_cast<std::uint64_t>(Wide));
						return true;
					}
					if (const auto* Value = std::get_if<bool>(&Arguments.front()))
					{
						Push(*Value ? std::uint64_t{1} : std::uint64_t{0});
						return true;
					}
					ReportError("to_uint64 expects numeric or bool argument");
					return false;
				}
			case EBuiltinId::ToInt8:
			case EBuiltinId::ToInt16:
				{
					if (Arguments.size() != 1)
					{
						ReportError("integer conversion expects exactly 1 argument");
						return false;
					}
					const bool bInt8 = Builtin == EBuiltinId::ToInt8;
					std::int64_t Converted = 0;
					if (!TryNarrowSignedInteger(
					        Arguments.front(),
					        bInt8 ? std::numeric_limits<std::int8_t>::min()
					              : std::numeric_limits<std::int16_t>::min(),
					        bInt8 ? std::numeric_limits<std::int8_t>::max()
					              : std::numeric_limits<std::int16_t>::max(),
					        Converted))
					{
						ReportError(bInt8 ? "char conversion overflow" : "short conversion overflow");
						return false;
					}
					if (bInt8)
					{
						Push(static_cast<std::int8_t>(Converted));
					}
					else
					{
						Push(static_cast<std::int16_t>(Converted));
					}
					return true;
				}
			case EBuiltinId::ToUInt8:
			case EBuiltinId::ToUInt16:
				{
					if (Arguments.size() != 1)
					{
						ReportError("unsigned integer conversion expects exactly 1 argument");
						return false;
					}
					const bool bUInt8 = Builtin == EBuiltinId::ToUInt8;
					std::uint64_t Converted = 0;
					if (!TryNarrowUnsignedInteger(
					        Arguments.front(),
					        bUInt8 ? std::numeric_limits<std::uint8_t>::max()
					               : std::numeric_limits<std::uint16_t>::max(),
					        Converted))
					{
						ReportError(bUInt8
						        ? "unsigned char conversion overflow"
						        : "unsigned short conversion overflow");
						return false;
					}
					if (bUInt8)
					{
						Push(static_cast<std::uint8_t>(Converted));
					}
					else
					{
						Push(static_cast<std::uint16_t>(Converted));
					}
					return true;
				}
			case EBuiltinId::ToWString:
				{
					if (Arguments.size() != 1)
					{
						ReportError("to_wstring expects exactly 1 argument");
						return false;
					}
					if (const auto* StringValue = std::get_if<std::string>(&Arguments.front()))
					{
						std::u16string Converted;
						std::string ConvertError;
						if (!Runtime::Utf8ToUtf16(*StringValue, Converted, &ConvertError))
						{
							if (ConvertError.empty())
							{
								ReportErrorId("diag.invalid_utf_8_sequence");
							}
							else
							{
								ReportError(std::move(ConvertError));
							}
							return false;
						}
						Push(std::move(Converted));
						return true;
					}
					if (const auto* WStringValue = std::get_if<std::u16string>(&Arguments.front()))
					{
						Push(*WStringValue);
						return true;
					}
					ReportError("to_wstring expects string or wstring argument");
					return false;
				}
			case EBuiltinId::Abs:
				{
					if (Arguments.size() != 1)
					{
						ReportError("abs expects exactly 1 argument");
						return false;
					}
					if (!Runtime::IsNumericValue(Arguments.front()))
					{
						ReportError("abs expects numeric argument");
						return false;
					}
					if (const auto* IntValue = std::get_if<std::int32_t>(&Arguments.front()))
					{
						if (*IntValue == std::numeric_limits<std::int32_t>::min())
						{
							ReportErrorId("diag.integer_overflow");
							return false;
						}
						Push(*IntValue < 0 ? -*IntValue : *IntValue);
						return true;
					}
					if (const auto* UIntValue = std::get_if<std::uint32_t>(&Arguments.front()))
					{
						Push(*UIntValue);
						return true;
					}
					if (const auto* Int64Value = std::get_if<std::int64_t>(&Arguments.front()))
					{
						if (*Int64Value == std::numeric_limits<std::int64_t>::min())
						{
							ReportErrorId("diag.integer_overflow");
							return false;
						}
						Push(*Int64Value < 0 ? -*Int64Value : *Int64Value);
						return true;
					}
					if (const auto* UInt64Value = std::get_if<std::uint64_t>(&Arguments.front()))
					{
						Push(*UInt64Value);
						return true;
					}
					if (const auto* Int8Value = std::get_if<std::int8_t>(&Arguments.front()))
					{
						if (*Int8Value == std::numeric_limits<std::int8_t>::min())
						{
							ReportErrorId("diag.integer_overflow");
							return false;
						}
						Push(static_cast<std::int8_t>(*Int8Value < 0 ? -*Int8Value : *Int8Value));
						return true;
					}
					if (const auto* UInt8Value = std::get_if<std::uint8_t>(&Arguments.front()))
					{
						Push(*UInt8Value);
						return true;
					}
					if (const auto* Int16Value = std::get_if<std::int16_t>(&Arguments.front()))
					{
						if (*Int16Value == std::numeric_limits<std::int16_t>::min())
						{
							ReportErrorId("diag.integer_overflow");
							return false;
						}
						Push(static_cast<std::int16_t>(*Int16Value < 0 ? -*Int16Value : *Int16Value));
						return true;
					}
					if (const auto* UInt16Value = std::get_if<std::uint16_t>(&Arguments.front()))
					{
						Push(*UInt16Value);
						return true;
					}
					if (const auto* FloatValue = std::get_if<float>(&Arguments.front()))
					{
						// Match the standard-library abs contract for floating values: clear
						// the sign bit for negative zero as well as finite negative values.
						Push(std::fabs(*FloatValue));
						return true;
					}
					{
						const double Value = std::get<double>(Arguments.front());
						Push(std::fabs(Value));
					}
					return true;
				}
			case EBuiltinId::Min:
			case EBuiltinId::Max:
				{
					if (Arguments.size() != 2)
					{
						ReportErrorId(
						    Builtin == EBuiltinId::Min
						        ? "diag.min_expects_exactly_2_arguments"
						        : "diag.max_expects_exactly_2_arguments");
						return false;
					}
					if (!Runtime::IsNumericValue(Arguments[0]) || !Runtime::IsNumericValue(Arguments[1]))
					{
						ReportErrorId(
						    Builtin == EBuiltinId::Min
						        ? "diag.min_expects_numeric_arguments"
						        : "diag.max_expects_numeric_arguments");
						return false;
					}
					if ((Runtime::IsSignedIntegerValue(Arguments[0]) && Runtime::IsUnsignedIntegerValue(Arguments[1])) || (Runtime::IsUnsignedIntegerValue(Arguments[0]) && Runtime::IsSignedIntegerValue(Arguments[1])))
					{
						ReportError("cannot mix signed and unsigned");
						return false;
					}
					if (Runtime::IsSignedIntegerValue(Arguments[0]) && Runtime::IsSignedIntegerValue(Arguments[1]))
					{
						const std::int64_t Left = Runtime::ToSignedInteger64(Arguments[0]);
						const std::int64_t Right = Runtime::ToSignedInteger64(Arguments[1]);
						const std::int64_t Result = Builtin == EBuiltinId::Min
						    ? (Left < Right ? Left : Right)
						    : (Left > Right ? Left : Right);
						Push(std::holds_alternative<std::int64_t>(Arguments[0]) || std::holds_alternative<std::int64_t>(Arguments[1])
						        ? FValue{Result}
						        : FValue{static_cast<std::int32_t>(Result)});
						return true;
					}
					if (Runtime::IsUnsignedIntegerValue(Arguments[0]) && Runtime::IsUnsignedIntegerValue(Arguments[1]))
					{
						const std::uint64_t Left = Runtime::ToUnsignedInteger64(Arguments[0]);
						const std::uint64_t Right = Runtime::ToUnsignedInteger64(Arguments[1]);
						const std::uint64_t Result = Builtin == EBuiltinId::Min
						    ? (Left < Right ? Left : Right)
						    : (Left > Right ? Left : Right);
						Push(std::holds_alternative<std::uint64_t>(Arguments[0]) || std::holds_alternative<std::uint64_t>(Arguments[1])
						        ? FValue{Result}
						        : FValue{static_cast<std::uint32_t>(Result)});
						return true;
					}
					if (!std::holds_alternative<double>(Arguments[0]) && !std::holds_alternative<double>(Arguments[1]) && (std::holds_alternative<float>(Arguments[0]) || std::holds_alternative<float>(Arguments[1])))
					{
						const float Left = Runtime::ToFloat(Arguments[0]);
						const float Right = Runtime::ToFloat(Arguments[1]);
						Push(Builtin == EBuiltinId::Min
						        ? (Left < Right ? Left : Right)
						        : (Left > Right ? Left : Right));
						return true;
					}
					{
						const double Left = Runtime::ToDouble(Arguments[0]);
						const double Right = Runtime::ToDouble(Arguments[1]);
						Push(Builtin == EBuiltinId::Min ? (Left < Right ? Left : Right) : (Left > Right ? Left : Right));
					}
					return true;
				}
			case EBuiltinId::Sqrt:
				{
					if (Arguments.size() != 1)
					{
						ReportError("__sqrt expects exactly 1 argument");
						return false;
					}
					if (!Runtime::IsNumericValue(Arguments.front()))
					{
						ReportError("__sqrt expects numeric argument");
						return false;
					}
					Push(std::sqrt(Runtime::ToDouble(Arguments.front())));
					return true;
				}
			case EBuiltinId::Sin:
				{
					if (Arguments.size() != 1)
					{
						ReportError("__sin expects exactly 1 argument");
						return false;
					}
					if (!Runtime::IsNumericValue(Arguments.front()))
					{
						ReportError("__sin expects numeric argument");
						return false;
					}
					Push(std::sin(Runtime::ToDouble(Arguments.front())));
					return true;
				}
			case EBuiltinId::Cos:
				{
					if (Arguments.size() != 1)
					{
						ReportError("__cos expects exactly 1 argument");
						return false;
					}
					if (!Runtime::IsNumericValue(Arguments.front()))
					{
						ReportError("__cos expects numeric argument");
						return false;
					}
					Push(std::cos(Runtime::ToDouble(Arguments.front())));
					return true;
				}
			case EBuiltinId::Tan:
				{
					if (Arguments.size() != 1)
					{
						ReportError("__tan expects exactly 1 argument");
						return false;
					}
					if (!Runtime::IsNumericValue(Arguments.front()))
					{
						ReportError("__tan expects numeric argument");
						return false;
					}
					Push(std::tan(Runtime::ToDouble(Arguments.front())));
					return true;
				}
			case EBuiltinId::Floor:
				{
					if (Arguments.size() != 1)
					{
						ReportError("__floor expects exactly 1 argument");
						return false;
					}
					if (!Runtime::IsNumericValue(Arguments.front()))
					{
						ReportError("__floor expects numeric argument");
						return false;
					}
					Push(std::floor(Runtime::ToDouble(Arguments.front())));
					return true;
				}
			case EBuiltinId::Ceil:
				{
					if (Arguments.size() != 1)
					{
						ReportError("__ceil expects exactly 1 argument");
						return false;
					}
					if (!Runtime::IsNumericValue(Arguments.front()))
					{
						ReportError("__ceil expects numeric argument");
						return false;
					}
					Push(std::ceil(Runtime::ToDouble(Arguments.front())));
					return true;
				}
			case EBuiltinId::Round:
			case EBuiltinId::Trunc:
			case EBuiltinId::Exp:
			case EBuiltinId::Log:
			case EBuiltinId::Log2:
			case EBuiltinId::Asin:
			case EBuiltinId::Acos:
				{
					if (Arguments.size() != 1 || !Runtime::IsNumericValue(Arguments.front()))
					{
						ReportError("numeric math builtin expects exactly one numeric argument");
						return false;
					}
					{
						const double Value = Runtime::ToDouble(Arguments.front());
						switch (Builtin)
						{
						case EBuiltinId::Round:
							{
								Push(std::round(Value));
								break;
							}
						case EBuiltinId::Trunc:
							{
								Push(std::trunc(Value));
								break;
							}
						case EBuiltinId::Exp:
							{
								Push(std::exp(Value));
								break;
							}
						case EBuiltinId::Log:
							{
								Push(std::log(Value));
								break;
							}
						case EBuiltinId::Log2:
							{
								Push(std::log2(Value));
								break;
							}
						case EBuiltinId::Asin:
							{
								Push(std::asin(Value));
								break;
							}
						case EBuiltinId::Acos:
							{
								Push(std::acos(Value));
								break;
							}
						default:
							{
								break;
							}
						}
					}
					return true;
				}
			case EBuiltinId::Pow:
			case EBuiltinId::Atan2:
				{
					if (Arguments.size() != 2 || !Runtime::IsNumericValue(Arguments[0]) || !Runtime::IsNumericValue(Arguments[1]))
					{
						ReportError("numeric math builtin expects exactly two numeric arguments");
						return false;
					}
					if (Builtin == EBuiltinId::Pow)
					{
						Push(std::pow(Runtime::ToDouble(Arguments[0]), Runtime::ToDouble(Arguments[1])));
					}
					else
					{
						Push(std::atan2(Runtime::ToDouble(Arguments[0]), Runtime::ToDouble(Arguments[1])));
					}
					return true;
				}
			case EBuiltinId::IsFinite:
			case EBuiltinId::IsNan:
				{
					if (Arguments.size() != 1 || !Runtime::IsNumericValue(Arguments.front()))
					{
						ReportError("numeric math builtin expects exactly one numeric argument");
						return false;
					}
					if (Builtin == EBuiltinId::IsFinite)
					{
						Push(std::isfinite(Runtime::ToDouble(Arguments.front())));
					}
					else
					{
						Push(std::isnan(Runtime::ToDouble(Arguments.front())));
					}
					return true;
				}
